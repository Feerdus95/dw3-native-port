/* The randomizer's battles (rando.h): which Digimon stand in the random encounters and in the event battles, as strong as the ones
   they replace, and the battle table (file 0x1CF) those Digimon read.
   Species trade places, so a map keeps one Digimon where it had one. A slot keeps its level, HP, MP, reward and rules (the game
   knows the escape, no-damage and last battles by their number); only its fighter and its strength change.
   Based on dmw3-randomizer by markisha64 (MIT), written anew */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "rando.h"

enum {
    BATTLE_TABLE = 0x1CF, /* a row for each species, up to id 0 */
    ENEMIES = 523, ENCOUNTERS = 335, SPECIES = 512, /* the European tables' lengths; the ids stay under SPECIES */
    KIND_RANDOM = 1, KIND_EVENT = 2, KIND_EVENT_2 = 3, KIND_CARDMON = 5, /* 4 is the Arena's: never drawn */
    ZANBAMON = 337, GALACTICMON = 442, GALACTICMON_2 = 466, GALACTICMON_3 = 467, /* the story's: never drawn */
    TRICERAMON = 203, /* the one species that drops TNT Balls */
    ELEMENTS = 7,
    ACT_ATTACK = 1, ACT_FLEE = 4, IF_KIND = 13, /* BattleTableAction's */
    ONE = 256, /* a strength's sixteenth, in the sums below */
    FINE = 8 * ONE /* the least strength whose rounding doesn't show */
};

/* game_state.h's BattleEnemy, field_mode.h's Encounter and battle.h's BattleTableEntry */
typedef struct {
    int32_t fighter;
    int16_t level, hp, mp, strength; /* its stats and techniques' power, in 16ths */
} Enemy;
typedef struct {
    Enemy *enemies[3];
    uint8_t ambush, kind, blocks[12];
} Encounter;
typedef struct {
    uint8_t target, condition;
    int16_t arg;
} Action;
typedef struct {
    int16_t id, item, item_chance, name, techs[3], stats[5], resist[12]; /* stats[0]: attack */
    uint8_t family, pad;
    Action actions[4], counter; /* the first of three whose condition holds, or the fourth */
} Row;
_Static_assert(sizeof(Enemy) == 12 && sizeof(Row) == 0x46, "the game's layouts");

extern Enemy FIELDSTG_enemies[];
extern Encounter FIELDSTG_encounters[];

typedef struct {
    Row *row[SPECIES];
    int level[SPECIES];    /* where its row's stats are right: its strength is 16 there */
    int to[2][SPECIES];    /* who takes a species' slots: the encounters', the event battles' */
    int slot[ENEMIES];     /* whose the slot was */
    int pool[ENEMIES];     /* 0 or 1, by to; -1: never drawn */
    int power[ENEMIES];    /* the strength its new fighter needs, by ONE */
} Work;

static uint8_t *s_file;
static long s_size;

/* The game sets an enemy's strength so that its stats and power go by 40 + 10 a level: this is the same, in tens */
static int worth(int level) {
    return level + 4;
}

static void read_tables(Work *w) {
    long at;

    for (at = 0; at + (long)sizeof(Row) <= s_size; at += sizeof(Row)) {
        Row *r = (Row *)(s_file + at);

        if (r->id == 0) {
            break;
        }
        if (r->id > 0 && r->id < SPECIES) {
            w->row[r->id] = r;
        }
    }
    for (int e = 0; e < ENEMIES; e++) {
        w->pool[e] = -1;
    }
    for (int i = 0; i < ENCOUNTERS; i++) {
        int kind = FIELDSTG_encounters[i].kind;

        for (int k = 0; k < 3; k++) {
            int e = (int)(FIELDSTG_encounters[i].enemies[k] - FIELDSTG_enemies), id = FIELDSTG_enemies[e].fighter;

            if (id <= 0 || id >= SPECIES || w->row[id] == NULL || id == ZANBAMON || id == GALACTICMON || id == GALACTICMON_2 || id == GALACTICMON_3) {
                continue;
            }
            if (kind == KIND_RANDOM || (kind == KIND_CARDMON && rando_has(RC_CARDMON))) {
                w->pool[e] = 0;
            } else if (kind == KIND_EVENT || kind == KIND_EVENT_2) {
                w->pool[e] = 1;
            }
        }
    }
    for (int e = 0; e < ENEMIES; e++) {
        const Enemy *n = &FIELDSTG_enemies[e];
        int id = n->fighter;

        w->slot[e] = id = id > 0 && id < SPECIES ? id : 0;
        if (n->strength == 16 && (w->level[id] == 0 || n->level < w->level[id])) {
            w->level[id] = n->level;
        }
    }
    for (int e = 0; e < ENEMIES; e++) { /* the Arena's alone have no such slot: from any other */
        const Enemy *n = &FIELDSTG_enemies[e];

        if (w->level[w->slot[e]] == 0) {
            int level = worth(n->level) * 16 / (n->strength > 0 ? n->strength : 16) - 4;

            w->level[w->slot[e]] = level > 1 ? level : 1;
        }
    }
}

static const char *name_of(const Work *w, int id) {
    return rando_text(RT_DIGIMON, w->row[id]->name);
}

/* The species of a pool, each to another one's slots */
static void draw(Work *w, int pool, const char *tag) {
    int from[SPECIES], to[SPECIES], n = 0;
    uint8_t seen[SPECIES] = {0};
    RandoRng r;

    for (int e = 0; e < ENEMIES; e++) {
        int id = w->slot[e];

        if (w->pool[e] == pool && !seen[id]) {
            seen[id] = 1;
            from[n] = to[n] = id;
            n++;
        }
    }
    rando_seed(&r, g_rando.seed, tag);
    rando_shuffle(&r, to, n);
    if (pool == 0) {
        rando_note("Encounters", "(the new one fights at the level of the place; the level shown is its own in the original game)");
    }
    for (int i = 0; i < n; i++) {
        w->to[pool][from[i]] = to[i];
    }
    for (int i = 0; i < n && pool == 0; i++) {
        rando_note("Encounters", "%s (Lv %d) -> %s (Lv %d)", name_of(w, from[i]), w->level[from[i]], name_of(w, to[i]), w->level[to[i]]);
    }
}

/* Its slots' new fighters, and how strong each has to be */
static void place(Work *w) {
    for (int e = 1; e < ENEMIES; e++) {
        Enemy *n = &FIELDSTG_enemies[e];
        int was = w->slot[e], pool = w->pool[e];

        if (pool >= 0 && w->to[pool][was] != 0) {
            n->fighter = w->to[pool][was];
        }
        if (was != 0) {
            w->power[e] = n->strength * ONE * worth(w->level[was]) / worth(w->level[n->fighter]);
        }
    }
}

/* A species far under its level needs a strength of 1 or 2, too coarse a step: its row takes the rest. Its attack takes it twice,
   as a hit is the technique's power by the attack and the power, shared with others' rows, stays. Its resistances, which strength
   doesn't touch, go by its new level */
static void scale(Work *w, int id) {
    int least = 0, level = 0, moved = 0, whole;
    Row *row = w->row[id];

    for (int e = 1; e < ENEMIES; e++) {
        if (FIELDSTG_enemies[e].fighter == id) {
            moved |= w->slot[e] != id;
            least = least == 0 || w->power[e] < least ? w->power[e] : least;
            level = level == 0 || FIELDSTG_enemies[e].level < level ? FIELDSTG_enemies[e].level : level;
        }
    }
    if (least == 0 || row == NULL) {
        return;
    }
    whole = (least + ONE / 2) / ONE;
    whole = whole > 0 ? whole : 1;
    if (least >= FINE) {
        least = whole * ONE;
    }
    for (int e = 1; e < ENEMIES; e++) {
        Enemy *n = &FIELDSTG_enemies[e];

        if (n->fighter == id) {
            int strength = (int)(((int64_t)w->power[e] * whole + least / 2) / least);

            n->strength = (int16_t)(strength < 1 ? 1 : strength > 32767 ? 32767 : strength);
        }
    }
    if (!moved) {
        return;
    }
    for (int i = 0; i < 5; i++) {
        int64_t part = whole * ONE, v = row->stats[i];

        for (int k = i == 0 ? 2 : 1; k > 0; k--) {
            v = v * least;
        }
        part = i == 0 ? part * part : part;
        v = (v + part / 2) / part;
        row->stats[i] = (int16_t)(v < 1 ? 1 : v > 32767 ? 32767 : v);
    }
    for (int i = 0; i < ELEMENTS; i++) {
        int v = row->resist[i] * (50 + level) / (50 + w->level[id]);

        row->resist[i] = (int16_t)(v > 999 ? 999 : v);
    }
}

/* Some enemies run away, and an event waits for its battle to be won. They only do it in the random ones, as the game's own rows
   for both have it */
static void stay(Row *row) {
    const Action gate[2] = {{ACT_ATTACK, IF_KIND, KIND_EVENT}, {ACT_ATTACK, IF_KIND, KIND_EVENT_2}};

    for (int i = 0; i < 4; i++) {
        Action flee = row->actions[i];

        if (flee.target == ACT_FLEE && !(flee.condition == IF_KIND && flee.arg == KIND_RANDOM)) {
            row->actions[0] = gate[0];
            row->actions[1] = gate[1];
            row->actions[2] = flee;
            row->actions[3] = (Action){ACT_ATTACK, 0, 0};
            return;
        }
    }
}

static void note_bosses(const Work *w) {
    for (int i = 0; i < ENCOUNTERS; i++) {
        for (int k = 0; k < 3; k++) {
            int e = (int)(FIELDSTG_encounters[i].enemies[k] - FIELDSTG_enemies);

            if (w->pool[e] == 1) {
                rando_note("Event battles", "Battle %d, Lv %d: %s -> %s", i, FIELDSTG_enemies[e].level, name_of(w, w->slot[e]),
                           name_of(w, FIELDSTG_enemies[e].fighter));
            }
        }
    }
}

void rando_battle_apply(void) {
    Work *w;

    if (!rando_has(RC_ENCOUNTERS) && !rando_has(RC_BOSSES)) {
        return;
    }
    s_size = native_read_raw(BATTLE_TABLE, &s_file);
    if (s_file == NULL || s_size < (long)sizeof(Row)) {
        LOG("randomizer: no battle table, the battles stay as they are");
        free(s_file);
        s_file = NULL;
        return;
    }
    w = native_must(calloc(1, sizeof *w), "the randomizer's battles");
    read_tables(w);
    if (rando_has(RC_ENCOUNTERS)) {
        draw(w, 0, "encounters");
    }
    if (rando_has(RC_BOSSES)) {
        draw(w, 1, "bosses");
    }
    place(w);
    for (int id = 1; id < SPECIES; id++) {
        scale(w, id);
        if (w->to[1][id] != 0) { /* TO is a permutation: these are the event battles' fighters */
            stay(w->row[id]);
        }
    }
    if (w->to[0][TRICERAMON] != 0) { /* its drop stays on its maps, with who stands there now */
        Row *a = w->row[TRICERAMON], *b = w->row[w->to[0][TRICERAMON]];
        int16_t item = a->item, chance = a->item_chance;

        a->item = b->item, a->item_chance = b->item_chance;
        b->item = item, b->item_chance = chance;
        rando_note("Encounters", "%s is dropped by %s", rando_text(RT_ITEMS, item), name_of(w, b->id));
    }
    if (rando_has(RC_BOSSES)) {
        note_bosses(w);
    }
    free(w);
}

const uint8_t *rando_battle_file(int fid, long *size) {
    if (fid != BATTLE_TABLE || s_file == NULL) {
        return NULL;
    }
    *size = s_size;
    return s_file;
}
