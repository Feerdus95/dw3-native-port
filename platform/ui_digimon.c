/* The battle HUD's and the Scan panel's species tags: attribute, element and weaknesses of a Digimon by the game's nameId, in the
   game's language (the port's strings: 222-226 attributes, 227-236 elements, 237 "Weak", 238-240 the match-up: advantage, even,
   disadvantage; 243-247 the Scan panel's labels).

   They are a data mod, data/mods/species/<folder>/species.json (tools/ui_digimon.py writes the shipped one, 00-base), read the first
   time anything asks:
     {"schema_version": 1, "enabled": true, "species": [{"nameId": 76, "name": "Airdramon", "attribute": "Vaccine", "element": "Viento",
      "weak": ["Oscuridad"]}, ...]}
   attribute is one of Vaccine, Data, Virus, Free, Variable; element and each weakness one of the ten elements below, by those names
   (null or missing: none, so the theme hides it); nameId 1 to 255 (a byte in the game); name is for whoever reads the file. An entry
   with anything else is left out and said why (--check-mods, the log); a file that isn't JSON, or a newer schema_version, is left out
   whole; "enabled": false (or 0) leaves the folder out. The folders are read in the order of their names, a later one's entry
   replacing an earlier one's for the same nameId. Without any, the HUD and the Scan panel show no attribute or element. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "json.h"
#include "../include/native.h"

const void *native_packs_text(int language);

static const char *const ATTRIBUTES[5] = {"Vaccine", "Data", "Virus", "Free", "Variable"};
static const char *const ELEMENTS[10] = {"Fuego", "Agua", "Hielo", "Viento", "Trueno", "M\xC3\xA1quina", "Oscuridad", "Tierra", "Luz", "Naturaleza"};

#define SPECIES_FOLDERS 32
#define SPECIES_BAD 64

static struct {
    unsigned char attribute, element; /* from 1, 0 none */
    unsigned short weak;              /* a bit per element */
} s_species[256];
static int s_read;
/* --check-mods: each folder, and the entries left out */
static struct {
    char folder[64];
    int status, entries; /* NATIVE_MOD_LOADED / DISABLED / REJECTED / SKIPPED (no species.json) */
    char why[160];
} s_folders[SPECIES_FOLDERS];
static struct {
    int folder, index;
    char name[32], why[96];
} s_bad[SPECIES_BAD];
static int s_nfolders, s_nbad, s_dropped;

/* The index of the name STR in LIST from 1, 0 for null; -1 for anything else */
static int named(Json *j, const char *const *list, int n) {
    if (j == NULL || j->type == 0) return 0;
    if (j->type == 's')
        for (int i = 0; i < n; i++)
            if (strcmp(j->str, list[i]) == 0) return i + 1;
    return -1;
}

static void left_out(int folder, int index, Json *e, const char *fmt, const char *what) {
    Json *name = json_get(e, "name");

    if (s_nbad == SPECIES_BAD) {
        s_dropped++;
        return;
    }
    s_bad[s_nbad].folder = folder, s_bad[s_nbad].index = index;
    SDL_strlcpy(s_bad[s_nbad].name, name != NULL && name->type == 's' ? name->str : "", sizeof s_bad[s_nbad].name);
    SDL_snprintf(s_bad[s_nbad].why, sizeof s_bad[s_nbad].why, fmt, what);
    LOG("species mod %s: species[%d] %s left out: %s", s_folders[folder].folder, index, s_bad[s_nbad].name, s_bad[s_nbad].why);
    s_nbad++;
}

/* One entry of folder F into the table: 1 if it went in */
static int take(int f, int index, Json *e) {
    Json *id = json_get(e, "nameId"), *weak = json_get(e, "weak");
    int attribute, element, mask = 0;

    if (e->type != '{') return left_out(f, index, e, "%s", "not an object"), 0;
    if (id == NULL || id->type != 'n' || id->num != (int)id->num || id->num < 1 || id->num > 255)
        return left_out(f, index, e, "%s", "nameId must be a whole number from 1 to 255"), 0;
    if ((attribute = named(json_get(e, "attribute"), ATTRIBUTES, 5)) < 0)
        return left_out(f, index, e, "attribute %s is not Vaccine, Data, Virus, Free, Variable or null", json_get(e, "attribute")->type == 's' ? json_get(e, "attribute")->str : "(not a text)"), 0;
    if ((element = named(json_get(e, "element"), ELEMENTS, 10)) < 0)
        return left_out(f, index, e, "element %s is not one of the ten elements or null", json_get(e, "element")->type == 's' ? json_get(e, "element")->str : "(not a text)"), 0;
    if (weak != NULL && weak->type != 0 && weak->type != '[') return left_out(f, index, e, "%s", "weak must be a list of elements"), 0;
    for (Json *w = weak != NULL && weak->type == '[' ? weak->child : NULL; w != NULL; w = w->next) {
        int k = named(w, ELEMENTS, 10);

        if (k <= 0) return left_out(f, index, e, "weak has %s, not one of the ten elements", w->type == 's' ? w->str : "(not a text)"), 0;
        mask |= 1 << (k - 1);
    }
    s_species[(int)id->num].attribute = (unsigned char)attribute;
    s_species[(int)id->num].element = (unsigned char)element;
    s_species[(int)id->num].weak = (unsigned short)mask;
    return 1;
}

static void read_folder(const char *dir, const char *name) {
    char path[1400];
    JsonInfo ji;
    Json *root, *list, *on, *v;
    int f = s_nfolders++;

    SDL_strlcpy(s_folders[f].folder, name, sizeof s_folders[f].folder);
    SDL_snprintf(path, sizeof path, "%s/%s/species.json", dir, name);
    if ((root = json_load(path, &(const JsonLimits){1 << 20, 8}, &ji)) == NULL) {
        s_folders[f].status = ji.unopened ? NATIVE_MOD_SKIPPED : NATIVE_MOD_REJECTED;
        if (!ji.unopened) SDL_snprintf(s_folders[f].why, sizeof s_folders[f].why, "species.json: %s (line %d)", ji.msg, ji.line);
    } else if ((v = json_get(root, "schema_version")) != NULL && (v->type != 'n' || v->num != 1)) {
        s_folders[f].status = NATIVE_MOD_REJECTED;
        SDL_strlcpy(s_folders[f].why, "schema_version is not 1 (a newer one belongs to a newer port)", sizeof s_folders[f].why);
    } else if ((on = json_get(root, "enabled")) != NULL && (on->type == 'b' || on->type == 'n') && on->num == 0) {
        s_folders[f].status = NATIVE_MOD_DISABLED;
    } else if ((list = json_get(root, "species")) == NULL || list->type != '[') {
        s_folders[f].status = NATIVE_MOD_REJECTED;
        SDL_strlcpy(s_folders[f].why, "species is missing or isn't a list", sizeof s_folders[f].why);
    } else {
        int i = 0;

        s_folders[f].status = NATIVE_MOD_LOADED;
        for (Json *e = list->child; e != NULL; e = e->next, i++) s_folders[f].entries += take(f, i, e);
    }
    if (s_folders[f].why[0]) LOG("species mod %s: left out: %s", name, s_folders[f].why);
    json_free(root);
}

static int by_name(const void *a, const void *b) {
    return SDL_strcmp(*(char *const *)a, *(char *const *)b);
}

/* Every folder of data/mods/species, once, in the order of their names */
static void read_species(void) {
    char dir[1100], path[1300];
    char **names;
    int n = 0;

    if (s_read) return;
    s_read = 1;
    SDL_snprintf(dir, sizeof dir, "%s/mods/species", data_dir());
    if ((names = SDL_GlobDirectory(dir, "*", 0, &n)) == NULL) return;
    SDL_qsort(names, n, sizeof *names, by_name);
    for (int i = 0; i < n; i++) {
        SDL_PathInfo info;

        SDL_snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (SDL_strlen(names[i]) >= sizeof s_folders->folder || !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY) continue;
        if (s_nfolders == SPECIES_FOLDERS) {
            LOG("species mods: more than %d folders, the ones from %s on are left out", SPECIES_FOLDERS, names[i]);
            break;
        }
        read_folder(dir, names[i]);
    }
    SDL_free(names);
}

/* --check-mods: each folder of data/mods/species and the entries left out; how many of both */
int native_species_check(void) {
    static const char *const STATUS[] = {"loaded", "disabled", "REJECTED", "skipped"};
    int bad = 0, j = 0;

    read_species();
    for (int f = 0; f < s_nfolders; f++) {
        bad += s_folders[f].status == NATIVE_MOD_REJECTED;
        printf("%-9s species %-24s", STATUS[s_folders[f].status], s_folders[f].folder);
        if (s_folders[f].status == NATIVE_MOD_LOADED) printf(" (%d entries)", s_folders[f].entries);
        printf("%s\n", s_folders[f].status == NATIVE_MOD_SKIPPED ? " (no species.json)" : "");
        if (s_folders[f].why[0]) printf("          why: %s\n", s_folders[f].why);
        for (; j < s_nbad && s_bad[j].folder == f; j++) printf("REJECTED  species[%d] %s: %s\n", s_bad[j].index, s_bad[j].name, s_bad[j].why);
    }
    bad += s_nbad + s_dropped;
    if (s_dropped > 0) printf("%d more entries left out are not listed here\n", s_dropped);
    printf("%d species folders, %d rejected (folders and entries)\n", s_nfolders, bad);
    return bad;
}

/* The one lookup of a Digimon's attribute and element by the game's nameId: 1 when the species mod knows something of it */
int native_species(int name_id, int *attribute, int *element, int *weak) {
    read_species();
    *attribute = *element = *weak = 0;
    if (name_id < 1 || name_id > 255) return 0;
    *attribute = s_species[name_id].attribute;
    *element = s_species[name_id].element;
    *weak = s_species[name_id].weak;
    return *attribute || *element || *weak;
}

static void own_text(int language, int index, char *out, int cap) {
    const unsigned char *own = (const unsigned char *)native_packs_text(language);

    native_ui_text(own + ((const uint32_t *)own)[1 + index], out, cap);
}

void native_ui_species(NativeUiBattle *b, int side, int name_id, int language) {
    int i, e, attribute, element, weak;

    b->tags[side] = b->weaks[side] = b->element_id[side] = b->attribute_id[side] = 0;
    b->attribute[side][0] = b->element[side][0] = b->weak[side][0] = 0;
    own_text(language, 237, b->weak_label, sizeof b->weak_label);
    b->species[side] = name_id > 0 && name_id < 256 ? name_id : 0; /* a byte in the game */
    if (!native_species(name_id, &attribute, &element, &weak)) return;
    b->tags[side] = 2;
    b->element_id[side] = element;
    b->attribute_id[side] = attribute;
    if (attribute) own_text(language, 221 + attribute, b->attribute[side], sizeof b->attribute[side]);
    if (element) own_text(language, 226 + element, b->element[side], sizeof b->element[side]);
    for (i = 0; i < 10; i++) {
        if (!(weak >> i & 1)) continue;
        e = (int)strlen(b->weak[side]);
        if (b->weaks[side]++ && e + 4 < (int)sizeof b->weak[side]) strcpy(b->weak[side] + e, " / "), e += 3;
        own_text(language, 227 + i, b->weak[side] + e, (int)sizeof b->weak[side] - e);
    }
}

/* The flag bits of BattleFighter.flags (dw3_decomp battle.h) in the order they are shown, and the status they give */
int native_ui_status(int flags) {
    static const unsigned char ORDER[6][2] = {{8, 4}, {2, 2}, {4, 3}, {1, 1}, {0x10, 5}, {0x20, 6}};
    int i;

    for (i = 0; i < 6; i++) {
        if (flags & ORDER[i][0]) return ORDER[i][1];
    }
    return 0;
}

void native_ui_who(int who[7], int name_id, int level, int state) {
    int weak;

    who[0] = name_id > 0 && name_id < 256 ? name_id : 0; /* a byte in the game */
    who[1] = level;
    native_species(who[0], &who[3], &who[2], &weak);
    who[4] = state;
    who[5] = 0;
    who[6] = state >= 0 && state < 3 ? state : 0; /* the HP alone; with a status (3) the caller knows better */
}

/* The Scan panel's tags and labels (243-247 and 275 the port's scan labels, 237 "Weak") */
void native_ui_scan_tags(NativeUiScan *s, int name_id, int language) {
    int weak;

    s->attribute[0] = s->element[0] = 0;
    native_species(name_id, &s->attribute_id, &s->element_id, &weak);
    if (s->attribute_id) own_text(language, 221 + s->attribute_id, s->attribute, sizeof s->attribute);
    if (s->element_id) own_text(language, 226 + s->element_id, s->element, sizeof s->element);
    own_text(language, 243, s->stats_label, sizeof s->stats_label);
    own_text(language, 244, s->elements_label, sizeof s->elements_label);
    own_text(language, 237, s->weak_label, sizeof s->weak_label);
    own_text(language, 245, s->resist_label, sizeof s->resist_label);
    own_text(language, 246, s->drop_label, sizeof s->drop_label);
    own_text(language, 247, s->back_label, sizeof s->back_label);
    own_text(language, 275, s->steal_label, sizeof s->steal_label);
}

/* The partner against the enemy, by the elements: it has the advantage when its element is one the enemy is weak to, the
   disadvantage the other way round; both or neither are even; unknown unless both elements are known */
void native_ui_matchup(NativeUiBattle *b, int name_id, int foe_id, int language) {
    int a, mine, my_weak, foe, foe_weak, good, bad;

    b->matchup = 0;
    b->matchup_label[0] = 0;
    native_species(name_id, &a, &mine, &my_weak);
    native_species(foe_id, &a, &foe, &foe_weak);
    if (mine == 0 || foe == 0) return;
    good = foe_weak >> (mine - 1) & 1;
    bad = my_weak >> (foe - 1) & 1;
    b->matchup = good == bad ? 2 : good ? 1 : 3;
    own_text(language, 237 + b->matchup, b->matchup_label, sizeof b->matchup_label);
}
