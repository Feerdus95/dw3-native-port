/* Equipment mods: data/mods/equipment/<folder>/equipment.json changes the game's weapons, armour and accessories, with no change to the
   port. The effects are data too (engine/game/items.c, patched), so any weapon can poison and any accessory give EXP:
     {"schema_version": 1, "enabled": true, "items": [
       {"id": 92, "name": "...", "attack": 40, "accuracy": 20, "effect": "poison", "chance": 32, "power": 10, "bonus": {"speed": 5}},
       {"id": 292, "effect": "element", "element": "fire", "power": 16}]}
   dw2003.exe --dump-equipment writes the player's own disc's in this form: ids, names and what each has. An entry changes only what it
   names; the folders are read in the order of their names, a later one's over an earlier one's. An entry with a mistake is left out
   whole and said why (--check-mods, the log). A new item isn't possible: the saves have room for the game's 402. */
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "json.h"
#include "../include/native.h"

const char *rando_text(int file, int index); /* rando.c: the English text of the disc's */
#define ITEM_NAMES 0x6C

static const char *const FIELDS[] = {"price", "sell", "charisma", "partners", "attack", "defense", "accuracy", "evasion", "effect", "chance",
                                     "power", "element"};
#define COMMON (1 << NEQ_PRICE | 1 << NEQ_SELL | 1 << NEQ_CHARISMA | 1 << NEQ_PARTNERS)
static const int HAS[3] = {
    COMMON | 1 << NEQ_ATTACK | 1 << NEQ_ACCURACY | 1 << NEQ_EFFECT | 1 << NEQ_CHANCE | 1 << NEQ_POWER,
    COMMON | 1 << NEQ_DEFENSE | 1 << NEQ_EVASION,
    COMMON | 1 << NEQ_EFFECT | 1 << NEQ_POWER | 1 << NEQ_ELEMENT,
};
static const struct {
    int min, max;
} RANGE[] = {{0, 65535}, {0, 65535}, {-999, 999}, {0, 255}, {0, 999}, {0, 999}, {0, 255}, {0, 255}, {0, 0}, {0, 128}, {0, 255}};
static const char *const PARTNERS[] = {"Kotemon", "Kumamon", "Monmon", "Agumon", "Veemon", "Guilmon", "Renamon", "Patamon"};
static const char *const WEAPON_EFFECTS[] = {"none", NULL, "poison", "paralysis", "confusion", NULL, "knock_out", NULL, "drain", NULL, NULL,
                                             "critical"};
static const char *const ACCESSORY_EFFECTS[NAE_COUNT] = {"none", "triple_hit", "critical", "counter", "run_guard", "auto_recovery", "exp",
                                                         "bits", "mp", "damage_cut", "steal", "gauge", "accuracy", "evasion", "run",
                                                         "training", "element"};
static const char *const ELEMENTS[] = {NULL, NULL, "fire", "water", "ice", "wind", "thunder", "machine", "dark"};
/* a bonus's stat; the last five, resistances to the statuses, only an accessory gives */
static const char *const STATS[] = {NULL, "strength", "defense", "spirit", "wisdom", "speed", "charisma", "all", "fire", "water", "ice",
                                    "wind", "thunder", "machine", "dark", NULL, NULL, "poison", "paralysis", "confusion", "sleep",
                                    "knock_out"};
#define LEN(list) ((int)(sizeof(list) / sizeof *(list)))

static int find(const char *const *list, int n, const char *s) {
    for (int i = 0; s != NULL && i < n; i++) {
        if (list[i] != NULL && strcmp(list[i], s) == 0) {
            return i;
        }
    }
    return -1;
}

static int whole(const Json *j, int min, int max) {
    return j->type == 'n' && j->num >= min && j->num <= max && j->num == (int)j->num;
}

/* The partners who can wear it, by their names, as the record's bits; -1 for anything else */
static int partners(const Json *list) {
    int mask = 0;

    if (list->type != '[') {
        return -1;
    }
    for (const Json *p = list->child; p != NULL; p = p->next) {
        int i = p->type == 's' ? find(PARTNERS, LEN(PARTNERS), p->str) : -1;

        if (i < 0) {
            return -1;
        }
        mask |= 1 << i;
    }
    return mask;
}

/* {"speed": 5, ...} over the bonuses it had */
static int bonus(NativeEquip *e, const Json *j) {
    int at = NEQ_STAT1, end = e->kind == NEQ_ACCESSORY ? NEQ_STAT2 : NEQ_FIELDS;

    if (j->type != '{') {
        return 0;
    }
    memset(&e->v[NEQ_STAT1], 0, 4 * sizeof *e->v);
    for (const Json *b = j->child; b != NULL; b = b->next, at += 2) {
        int stat = find(STATS, e->kind == NEQ_ACCESSORY ? LEN(STATS) : 15, b->key);

        if (stat < 0 || at >= end || !whole(b, -999, 999)) {
            return 0;
        }
        e->v[at] = stat, e->v[at + 1] = (int)b->num;
    }
    return 1;
}

/* One entry into the game's records; 0 with WHY when it is left out */
static int take(Json *j, char *why, size_t size) {
    static const char *const KINDS[] = {"a weapon", "armour", "an accessory"};
    const Json *id = j->type == '{' ? json_get(j, "id") : NULL;
    NativeEquip e;

    if (id == NULL || !whole(id, 1, NATIVE_ITEMS) || !native_equip_get((int)id->num, &e)) {
        return SDL_snprintf(why, size, "id is not a weapon's, an armour's or an accessory's number (--dump-equipment lists them)"), 0;
    }
    for (Json *f = j->child; f != NULL; f = f->next) {
        int k = find(FIELDS, LEN(FIELDS), f->key), v;

        if (strcmp(f->key, "id") == 0 || strcmp(f->key, "name") == 0) {
            continue;
        }
        if (strcmp(f->key, "bonus") == 0) {
            if (!bonus(&e, f)) {
                return SDL_snprintf(why, size, "bonus must be up to %d of the stats, each with a whole number from -999 to 999",
                                    e.kind == NEQ_ACCESSORY ? 1 : 2), 0;
            }
            continue;
        }
        if (k < 0 || !(HAS[e.kind] >> k & 1)) {
            return SDL_snprintf(why, size, "%s has no \"%s\"", KINDS[e.kind], f->key), 0;
        }
        if (k == NEQ_PARTNERS) {
            v = partners(f);
        } else if (k == NEQ_EFFECT) {
            v = f->type != 's' ? -1 : e.kind == NEQ_WEAPON ? find(WEAPON_EFFECTS, LEN(WEAPON_EFFECTS), f->str) : find(ACCESSORY_EFFECTS, NAE_COUNT, f->str);
        } else if (k == NEQ_ELEMENT) {
            v = f->type == 's' ? find(ELEMENTS, LEN(ELEMENTS), f->str) : -1;
        } else if (!whole(f, RANGE[k].min, RANGE[k].max)) {
            return SDL_snprintf(why, size, "%s must be a whole number from %d to %d", f->key, RANGE[k].min, RANGE[k].max), 0;
        } else {
            e.v[k] = (int)f->num;
            continue;
        }
        if (v < 0) {
            return SDL_snprintf(why, size, "%s is not one of the names it can have", f->key), 0;
        }
        e.v[k] = v;
    }
    if (e.kind == NEQ_ACCESSORY && e.v[NEQ_EFFECT] != NAE_NONE) {
        if (e.v[NEQ_STAT1] != 0) {
            return SDL_snprintf(why, size, "an accessory gives a bonus or an effect, not both (\"bonus\": {} or \"effect\": \"none\")"), 0;
        }
        if (e.v[NEQ_EFFECT] == NAE_ELEMENT && e.v[NEQ_ELEMENT] == 0) {
            return SDL_snprintf(why, size, "the effect \"element\" needs an element"), 0;
        }
    }
    native_equip_set((int)id->num, &e);
    return 1;
}

static int by_name(const void *a, const void *b) {
    return SDL_strcmp(*(char *const *)a, *(char *const *)b);
}

/* Every folder into the game's records, once at start; with TELL, --check-mods's list. How many folders and entries were left out */
int native_equipment_load(int tell) {
    char dir[1100], path[1400], why[200];
    char **names;
    int n = 0, folders = 0, bad = 0;

    native_equipment_start();
    SDL_snprintf(dir, sizeof dir, "%s/mods/equipment", data_dir());
    names = SDL_GlobDirectory(dir, "*/equipment.json", SDL_GLOB_CASEINSENSITIVE, &n);
    if (names != NULL) {
        SDL_qsort(names, n, sizeof *names, by_name);
    }
    for (int f = 0; names != NULL && f < n; f++) {
        JsonInfo ji;
        Json *root, *list = NULL, *v;
        int took = 0, i = 0;

        SDL_snprintf(path, sizeof path, "%s/%s", dir, names[f]);
        folders++;
        why[0] = 0;
        if ((root = json_load(path, &(const JsonLimits){1 << 20, 8}, &ji)) == NULL) {
            SDL_snprintf(why, sizeof why, "%s (line %d)", ji.msg, ji.line);
        } else if ((v = json_get(root, "schema_version")) != NULL && (v->type != 'n' || v->num != 1)) {
            SDL_strlcpy(why, "schema_version is not 1 (a newer one belongs to a newer port)", sizeof why);
        } else if ((v = json_get(root, "enabled")) != NULL && (v->type == 'b' || v->type == 'n') && v->num == 0) {
            if (tell) {
                printf("disabled  equipment %s\n", names[f]);
            }
            json_free(root);
            continue;
        } else if ((list = json_get(root, "items")) == NULL || list->type != '[') {
            SDL_strlcpy(why, "items is missing or isn't a list", sizeof why);
        }
        if (why[0]) {
            bad++;
            LOG("equipment mod %s: left out: %s", names[f], why);
            if (tell) {
                printf("REJECTED  equipment %s\n          why: %s\n", names[f], why);
            }
            json_free(root);
            continue;
        }
        for (Json *e = list->child; e != NULL; e = e->next, i++) {
            if (take(e, why, sizeof why)) {
                took++;
                continue;
            }
            bad++;
            LOG("equipment mod %s: items[%d] left out: %s", names[f], i, why);
            if (tell) {
                printf("REJECTED  equipment %s items[%d]: %s\n", names[f], i, why);
            }
        }
        LOG("equipment mod %s: %d items", names[f], took);
        if (tell) {
            printf("loaded    equipment %s (%d items)\n", names[f], took);
        }
        json_free(root);
    }
    SDL_free(names);
    if (tell) {
        printf("%d equipment folders, %d rejected (folders and entries)\n", folders, bad);
    }
    return bad;
}

/* --dump-equipment: the disc's equipment in the mods' form, to start one from */
void native_equipment_dump(void) {
    const char *comma = "";

    native_equipment_start();
    printf("{\"schema_version\": 1, \"enabled\": true, \"items\": [");
    for (int id = 1; id <= NATIVE_ITEMS; id++) {
        NativeEquip e;

        if (!native_equip_get(id, &e)) {
            continue;
        }
        printf("%s\n  {\"id\": %d, \"name\": \"%s\"", comma, id, rando_text(ITEM_NAMES, id));
        comma = ",";
        for (int k = 0; k < LEN(FIELDS); k++) {
            const char *name = k == NEQ_ELEMENT ? ELEMENTS[e.v[k]] : k != NEQ_EFFECT ? NULL : e.kind == NEQ_WEAPON ? WEAPON_EFFECTS[e.v[k]] : ACCESSORY_EFFECTS[e.v[k]];

            if (!(HAS[e.kind] >> k & 1) || (k == NEQ_ELEMENT && name == NULL)) {
                continue;
            }
            printf(", \"%s\": ", FIELDS[k]);
            if (k == NEQ_PARTNERS) {
                const char *sep = "";

                printf("[");
                for (int p = 0; p < LEN(PARTNERS); p++) {
                    if (e.v[k] >> p & 1) {
                        printf("%s\"%s\"", sep, PARTNERS[p]);
                        sep = ", ";
                    }
                }
                printf("]");
            } else if (name != NULL) {
                printf("\"%s\"", name);
            } else {
                printf("%d", e.v[k]);
            }
        }
        printf(", \"bonus\": {");
        for (int s = NEQ_STAT1; s < NEQ_FIELDS; s += 2) {
            if (e.v[s] != 0) {
                printf("%s\"%s\": %d", s != NEQ_STAT1 && e.v[NEQ_STAT1] != 0 ? ", " : "", STATS[e.v[s]], e.v[s + 1]);
            }
        }
        printf("}}");
    }
    printf("\n]}\n");
}
