/* The randomizer (randomizer = 1), a reimplementation in C of markisha64's dmw3-randomizer (MIT). rando.c has the run: its settings,
   its card, its spoiler. Each rando_<system>.c changes its own tables, and only the game's own entries, never the mods'.
   The same seed gives the same game in the 32 and 64-bit builds: integers only, and a generator for each thing drawn */
#ifndef RANDO_H
#define RANDO_H
#include <stdint.h>
#include "../include/native_rando.h"

/* the run, fixed as the game starts (the options' variables may change later: they don't reach it) */
typedef struct {
    int on;
    uint32_t seed;
    unsigned cats;  /* 1 << RC_* */
    int range[RR_COUNT]; /* RR_*, a least never over its most */
} RandoRun;
extern RandoRun g_rando;
extern int g_rando_exp, g_rando_dv_exp, g_rando_bits; /* % of a battle's EXP, digivolution EXP and bits; 100 the game's. Read as they are now, not part of the run's id */

/* CAT is drawn in this run */
static inline int rando_has(int cat) {
    return g_rando.on && (g_rando.cats >> cat & 1);
}

/* xoshiro256**, seeded by splitmix64 from the run's seed and TAG: what one thing draws never moves another's */
typedef struct {
    uint64_t s[4];
} RandoRng;

static inline uint64_t rando_mix(uint64_t *x) {
    uint64_t z = (*x += 0x9E3779B97F4A7C15ull);

    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ z >> 27) * 0x94D049BB133111EBull;
    return z ^ z >> 31;
}

static inline void rando_seed(RandoRng *r, uint32_t seed, const char *tag) {
    uint64_t h = 0xCBF29CE484222325ull;
    int i;

    for (; *tag; tag++) h = (h ^ (uint8_t)*tag) * 0x100000001B3ull;
    h ^= (uint64_t)seed << 32 | seed;
    for (i = 0; i < 4; i++) r->s[i] = rando_mix(&h);
}

static inline uint32_t rando_next(RandoRng *r) {
    uint64_t *s = r->s, v = s[1] * 5, t = s[1] << 17;

    v = (v << 7 | v >> 57) * 9;
    s[2] ^= s[0], s[3] ^= s[1], s[1] ^= s[2], s[0] ^= s[3], s[2] ^= t;
    s[3] = s[3] << 45 | s[3] >> 19;
    return (uint32_t)(v >> 32);
}

/* 0 to N - 1 (0 for N < 1) */
static inline int rando_below(RandoRng *r, int n) {
    return n < 1 ? 0 : (int)((uint64_t)rando_next(r) * (uint32_t)n >> 32);
}

/* LO to HI, both included */
static inline int rando_range(RandoRng *r, int lo, int hi) {
    return lo + rando_below(r, hi - lo + 1);
}

static inline void rando_shuffle(RandoRng *r, int *v, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = rando_below(r, i + 1), t = v[i];

        v[i] = v[j], v[j] = t;
    }
}

/* a generator for one thing of a table that is made again and again (a stage's): by its tag, its stage and its place there, so
   it draws the same every time the stage is entered */
static inline void rando_seed_at(RandoRng *r, uint32_t seed, const char *tag, const char *stage, int index) {
    char t[64];
    int n = 0, i;

    for (; *tag && n < 24; tag++) t[n++] = *tag;
    t[n++] = '/';
    for (; *stage && n < 44; stage++) t[n++] = *stage;
    t[n++] = '/';
    for (i = 12; i >= 0; i -= 4) t[n++] = (char)('a' + (index >> i & 15));
    t[n] = 0;
    rando_seed(r, seed, t);
}

/* --- rando.c --- */
void native_rando_ini(const char *key, const char *value); /* a line of native.ini, read before the game's tables are made */
void native_rando_apply(int off);  /* the tables, as the game starts and before the overlays' first values are kept; OFF: a tool's run */
void native_rando_ready(void);     /* the stages were all set up once: the spoiler is whole */
void native_rando_stage(void);     /* a stage was set up (stagemods.c), the field editor's changes in */
const uint8_t *rando_file(int fid, long *size); /* a file made anew (mods.c's made_file), or NULL */
/* a line of the spoiler, under the heading SECTION; nothing while no spoiler is being written */
void rando_note(const char *section, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
/* string INDEX of a text file (the RT_*) in English, plain ASCII, for the spoiler; one of 8 buffers in turn */
enum { RT_CARDS = 0x18, RT_DIGIMON = 0x50, RT_INNS = 0x5E, RT_ITEMS = 0x6C, RT_SHOPS = 0x96, RT_TECHS = 0xA4, RT_AREAS = 0xAB, RT_STAGES = 0xB9 };
const char *rando_text(int file, int index);
/* the name of the stage that is set up, as its banner has it, for the spoiler */
const char *rando_place(void);

/* --- the systems: each does nothing unless rando_has its category --- */
/* (the stage hooks change stage_tables.h's FIELDSTG_state) */
/* rando_battle.c: encounters and their scaling, bosses; FIELDSTG_enemies, FIELDSTG_encounters and the battle table's file */
void rando_battle_apply(void);
const uint8_t *rando_battle_file(int fid, long *size);
/* rando_party.c: partners, techniques, digivolutions */
void rando_party_apply(void);
/* rando_economy.c: shops, inns, cards; and by stage, the battles' backdrops and the music */
void rando_economy_apply(void);
void rando_economy_stage(const char *stage);
/* rando_chests.c: chests by stage, and the auctions */
void rando_chests_apply(void);
void rando_chests_stage(const char *stage);

#endif
