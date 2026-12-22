/* tamer_level's skill tree: what each skill costs, asks for and gives, the Tamer's level and the points. The ranks are the game's
   (engine/game/stats.c's patch) and go to the side file by their place in the list below (native_dw3x.h's TAMR), so a skill is
   only ever added at the end. Plain C, no SDL or game headers: tools/test_tamer.c runs it. */
#ifndef NATIVE_TAMER_TREE_H
#define NATIVE_TAMER_TREE_H

enum { NTB_COMBAT, NTB_TECHNIQUE, NTB_RAISING, NTB_EXPLORATION, NTB_TRADE, NTB_FISHING, NTB_COUNT };

/* id, branch, tier, ranks, what a rank adds, the skills it needs and their rank (of two, either) */
#define NATIVE_TAMER_TREE(S)                                                                  \
    S(STRENGTH, COMBAT, 1, 3, 2, NONE, 0, NONE, 0) /* % */                                    \
    S(SPIRIT, COMBAT, 1, 3, 2, NONE, 0, NONE, 0)                                              \
    S(DEFENSE, COMBAT, 1, 3, 2, NONE, 0, NONE, 0)                                             \
    S(WISDOM, COMBAT, 1, 3, 2, NONE, 0, NONE, 0)                                              \
    S(CRITICAL, COMBAT, 2, 3, 1, STRENGTH, 2, SPIRIT, 2) /* points of % */                    \
    S(SPEED, COMBAT, 2, 3, 3, NONE, 0, NONE, 0)                                               \
    S(VITALITY, COMBAT, 2, 3, 4, DEFENSE, 2, WISDOM, 2) /* % of max HP and MP */              \
    S(OFFENSE, COMBAT, 3, 3, 4, CRITICAL, 2, NONE, 0) /* % of strength and spirit */          \
    S(BULWARK, COMBAT, 3, 3, 4, VITALITY, 2, NONE, 0) /* % of defense and wisdom */           \
    S(LAST_BREATH, COMBAT, 4, 1, 1, NONE, 0, NONE, 0)                                         \
    S(FINISHING, COMBAT, 4, 1, 25, NONE, 0, NONE, 0) /* % of damage, under a quarter of HP */ \
    S(MP_SAVER, TECHNIQUE, 1, 3, 4, NONE, 0, NONE, 0) /* % off */                             \
    S(HEALING, TECHNIQUE, 1, 3, 8, NONE, 0, NONE, 0)                                          \
    S(BLAST, TECHNIQUE, 2, 3, 10, MP_SAVER, 2, NONE, 0)                                       \
    S(ELEMENTS, TECHNIQUE, 2, 3, 5, NONE, 0, NONE, 0) /* added to each resistance */          \
    S(STATUSES, TECHNIQUE, 2, 3, 5, HEALING, 2, NONE, 0)                                      \
    S(AFFINITY, TECHNIQUE, 3, 3, 5, ELEMENTS, 2, NONE, 0)                                     \
    S(INFLICT, TECHNIQUE, 3, 3, 5, STATUSES, 2, NONE, 0) /* points of % */                    \
    S(RESERVE, TECHNIQUE, 4, 1, 30, NONE, 0, NONE, 0) /* % of the gauge kept */               \
    S(OPENING, TECHNIQUE, 4, 1, 1, NONE, 0, NONE, 0)                                          \
    S(EXP, RAISING, 1, 3, 8, NONE, 0, NONE, 0)                                                \
    S(TP, RAISING, 1, 3, 1, NONE, 0, NONE, 0) /* TP more a level */                           \
    S(DV_EXP, RAISING, 2, 3, 1, EXP, 2, NONE, 0) /* steps of 0.4 */                           \
    S(GYM_ODDS, RAISING, 2, 3, 8, TP, 2, NONE, 0) /* points of % */                           \
    S(RECOVERY, RAISING, 2, 3, 5, NONE, 0, NONE, 0) /* % of max HP and MP */                  \
    S(DV_EXP_2, RAISING, 3, 2, 1, DV_EXP, 3, NONE, 0)                                         \
    S(GYM_GAINS, RAISING, 3, 3, 15, GYM_ODDS, 2, NONE, 0)                                     \
    S(BENCH, RAISING, 3, 3, 10, EXP, 3, NONE, 0) /* % of the battle's EXP */                  \
    S(MASTER, RAISING, 4, 1, 50, NONE, 0, NONE, 0) /* % of the DV EXP */                      \
    S(CATCH_UP, RAISING, 4, 1, 10, NONE, 0, NONE, 0) /* levels behind */                      \
    S(CHESTS, EXPLORATION, 1, 3, 25, NONE, 0, NONE, 0)                                        \
    S(ESCAPE, EXPLORATION, 1, 3, 8, NONE, 0, NONE, 0) /* points of % */                       \
    S(DROPS, EXPLORATION, 2, 3, 20, NONE, 0, NONE, 0)                                         \
    S(STEAL, EXPLORATION, 2, 3, 20, NONE, 0, NONE, 0)                                         \
    S(ITEMS, EXPLORATION, 2, 3, 10, NONE, 0, NONE, 0)                                         \
    S(SEEKER, EXPLORATION, 3, 3, 20, DROPS, 3, STEAL, 3)                                      \
    S(ALERTNESS, EXPLORATION, 3, 3, 30, ESCAPE, 2, NONE, 0) /* % off */                       \
    S(SECOND_ROLL, EXPLORATION, 4, 1, 1, NONE, 0, NONE, 0)                                    \
    S(QUICK_HANDS, EXPLORATION, 4, 1, 1, NONE, 0, NONE, 0)                                    \
    S(SHOPS, TRADE, 1, 3, 4, NONE, 0, NONE, 0) /* % off */                                    \
    S(BATTLE_BIT, TRADE, 1, 3, 12, NONE, 0, NONE, 0)                                          \
    S(SELLING, TRADE, 2, 3, 5, SHOPS, 2, NONE, 0)                                             \
    S(INN, TRADE, 2, 3, 20, NONE, 0, NONE, 0) /* % off */                                     \
    S(CARD_PACKS, TRADE, 2, 3, 8, NONE, 0, NONE, 0) /* % off */                               \
    S(RESPEC, TRADE, 3, 3, 25, NONE, 0, NONE, 0) /* % off */                                  \
    S(STREAK, TRADE, 3, 3, 10, BATTLE_BIT, 3, NONE, 0) /* the most % it gets to */            \
    S(FREE_INN, TRADE, 4, 1, 1, NONE, 0, NONE, 0)                                             \
    S(WHOLESALE, TRADE, 4, 1, 10, NONE, 0, NONE, 0) /* % off */                               \
    S(KEEN_EYE, FISHING, 1, 3, 1, NONE, 0, NONE, 0) /* pixels a side */                       \
    S(PATIENCE, FISHING, 1, 3, 8, NONE, 0, NONE, 0) /* tries */                               \
    S(STEADY_HAND, FISHING, 2, 3, 10, KEEN_EYE, 2, NONE, 0) /* % off the speed */             \
    S(NOSE, FISHING, 2, 3, 5, NONE, 0, NONE, 0) /* points of % */                             \
    S(LIVING_POND, FISHING, 2, 3, 1, PATIENCE, 2, NONE, 0) /* tries a win */                  \
    S(WIDE_NET, FISHING, 3, 3, 1, KEEN_EYE, 3, STEADY_HAND, 2) /* pixels a side; needs both */ \
    S(RARE_PACK, FISHING, 3, 3, 1, NOSE, 2, NONE, 0) /* times more */                         \
    S(ENDLESS_POND, FISHING, 4, 1, 1, NONE, 0, NONE, 0)                                       \
    S(PERFECT_CAST, FISHING, 4, 1, 1, NONE, 0, NONE, 0)                                       \
    S(GO_FAST, EXPLORATION, 1, 3, 10, NONE, 0, NONE, 0) /* % of the running speed */

enum {
#define NATIVE_TAMER_ID(id, branch, tier, ranks, step, need1, rank1, need2, rank2) NTS_##id,
    NATIVE_TAMER_TREE(NATIVE_TAMER_ID)
#undef NATIVE_TAMER_ID
    NTS_COUNT,
    NTS_NONE = 0xFF
};

typedef struct NativeTamerSkill {
    unsigned char branch, tier, ranks, step;
    unsigned char need[2], rank[2]; /* NTS_NONE: no need */
} NativeTamerSkill;

static const NativeTamerSkill NATIVE_TAMER_SKILLS[NTS_COUNT] = {
#define NATIVE_TAMER_ROW(id, branch, tier, ranks, step, need1, rank1, need2, rank2) \
    {NTB_##branch, tier, ranks, step, {NTS_##need1, NTS_##need2}, {rank1, rank2}},
    NATIVE_TAMER_TREE(NATIVE_TAMER_ROW)
#undef NATIVE_TAMER_ROW
};

/* what a game keeps of it, and its save's side file */
typedef struct NativeTamerSave {
    unsigned char ranks[NTS_COUNT];
    unsigned char streak; /* battles won since the inn, up to NATIVE_TAMER_STREAK */
    unsigned char prizes; /* those given, a bit each */
    unsigned char told;   /* the last rank told, 0 or 1 to 4 */
} NativeTamerSave;
#define NATIVE_TAMER_STREAK 10

/* by tier: what a rank costs, the points already in its branch it asks for, and the GAME.progress that opens it (the badges) */
static const unsigned char NATIVE_TAMER_COST[4] = {1, 1, 3, 5}, NATIVE_TAMER_NEED[4] = {0, 4, 10, 18}, NATIVE_TAMER_BADGE[4] = {0, 0x05, 0x11, 0x1F};

#define NATIVE_TAMER_LEVELS 99

/* the levels with a prize and a title: an item and how many. Chips for the gym, rare card packs and
   the two adapters */
#define NATIVE_TAMER_PRIZES 7
static const unsigned char NATIVE_TAMER_PRIZE_LEVEL[NATIVE_TAMER_PRIZES] = {10, 25, 40, 55, 70, 85, 99};
static const struct {
    unsigned short item, count;
} NATIVE_TAMER_PRIZE[NATIVE_TAMER_PRIZES] = {{0x3E, 3}, {0x186, 1}, {0x41, 1}, {0x188, 1}, {0x142, 1}, {0x41, 3}, {0x141, 1}};

/* the Tamer's level, by the EXP of all the partners together: 3 * level^3 */
static inline int native_tamer_level_of(int exp) {
    int n = 1;

    while (n < NATIVE_TAMER_LEVELS && 3 * (n + 1) * (n + 1) * (n + 1) <= exp) {
        n++;
    }
    return n;
}

/* the tiers PROGRESS opens, 1 to 4; the Tamer's rank too: Rookie, Champion, Ultimate, Mega */
static inline int native_tamer_tiers(int progress) {
    int n = 1;

    while (n < 4 && progress >= NATIVE_TAMER_BADGE[n]) {
        n++;
    }
    return n;
}

/* the points in BRANCH, or in all of them (-1) */
static inline int native_tamer_spent(const unsigned char *ranks, int branch) {
    int i, n = 0;

    for (i = 0; i < NTS_COUNT; i++) {
        if (branch < 0 || NATIVE_TAMER_SKILLS[i].branch == branch) {
            n += ranks[i] * NATIVE_TAMER_COST[NATIVE_TAMER_SKILLS[i].tier - 1];
        }
    }
    return n;
}

static inline int native_tamer_needs_met(const unsigned char *ranks, int id) {
    const NativeTamerSkill *s = &NATIVE_TAMER_SKILLS[id];
    int a = s->need[0] == NTS_NONE || ranks[s->need[0]] >= s->rank[0];
    int b = s->need[1] == NTS_NONE || ranks[s->need[1]] >= s->rank[1];

    return s->need[1] == NTS_NONE || id == NTS_WIDE_NET ? a && b : a || b;
}

/* the branch's other last skill is taken: only one of the two is */
static inline int native_tamer_other_taken(const unsigned char *ranks, int id) {
    int i;

    for (i = 0; i < NTS_COUNT; i++) {
        if (i != id && ranks[i] != 0 && NATIVE_TAMER_SKILLS[i].tier == 4 && NATIVE_TAMER_SKILLS[i].branch == NATIVE_TAMER_SKILLS[id].branch) {
            return NATIVE_TAMER_SKILLS[id].tier == 4;
        }
    }
    return 0;
}

/* whether ID can go up a rank, with POINTS free and TIERS open, or the first thing that keeps it from it */
enum { NTC_YES, NTC_FULL, NTC_OTHER, NTC_BADGE, NTC_BRANCH, NTC_SKILL, NTC_POINTS };
static inline int native_tamer_can(const unsigned char *ranks, int id, int points, int tiers) {
    const NativeTamerSkill *s = &NATIVE_TAMER_SKILLS[id];

    return ranks[id] >= s->ranks                                                    ? NTC_FULL
           : native_tamer_other_taken(ranks, id)                                    ? NTC_OTHER
           : s->tier > tiers                                                        ? NTC_BADGE
           : native_tamer_spent(ranks, s->branch) < NATIVE_TAMER_NEED[s->tier - 1] ? NTC_BRANCH
           : !native_tamer_needs_met(ranks, id)                                     ? NTC_SKILL
           : points < NATIVE_TAMER_COST[s->tier - 1]                                ? NTC_POINTS
                                                                                    : NTC_YES;
}

/* whether RANKS, a file's, can be a game's with POINTS in all */
static inline int native_tamer_valid(const unsigned char *ranks, int points) {
    int i;

    for (i = 0; i < NTS_COUNT; i++) {
        if (ranks[i] > NATIVE_TAMER_SKILLS[i].ranks || (ranks[i] != 0 && (!native_tamer_needs_met(ranks, i) || native_tamer_other_taken(ranks, i)))) {
            return 0;
        }
    }
    return native_tamer_spent(ranks, -1) <= points;
}

/* whether RANKS without ID's are still ranks that can be bought one after the other: nothing left asks for it or for its points in the branch */
static inline int native_tamer_removable(const unsigned char *ranks, int id) {
    unsigned char built[NTS_COUNT] = {0};
    int i, left = native_tamer_spent(ranks, -1) - ranks[id] * NATIVE_TAMER_COST[NATIVE_TAMER_SKILLS[id].tier - 1], went = 1;

    while (went) {
        went = 0;
        for (i = 0; i < NTS_COUNT; i++) {
            while (i != id && built[i] < ranks[i] && native_tamer_can(built, i, left, 4) == NTC_YES) {
                built[i]++, went = 1;
                left -= NATIVE_TAMER_COST[NATIVE_TAMER_SKILLS[i].tier - 1];
            }
        }
    }
    return left == 0;
}

/* the BIT one skill's POINTS cost to take back, with PRICE for all of the TOTAL the Tamer has: their part of it */
static inline int native_tamer_part_cost(int price, int points, int total) {
    return total > 0 ? (price * points + total - 1) / total : 0;
}

/* the BIT it costs to take every point back: dearer with the level, OFF percent less */
static inline int native_tamer_respec_cost(int level, int off) {
    return 50 * level * (100 - off) / 100;
}

/* PERCENT as a chance in the battle's 128ths */
#define NATIVE_IN_128(percent) (((percent) * 128 + 50) / 100)

/* VALUE and PERCENT of it more (less, below 0), to the nearest */
static inline int native_percent(int value, int percent) {
    int n = value * percent;

    return value + (n + (n < 0 ? -50 : 50)) / 100;
}

/* the fishing gauge's row CELLS (48 of 2 bits, the first in the low bits: 1 is the yellow of a Cardmon) into OUT, a cell a byte, with
   the yellow WIDER pixels more on each side; a row with none gets one of twice that in its middle */
#define NATIVE_GAUGE_CELLS 48
static inline void native_gauge_widen(const unsigned char *cells, int wider, unsigned char *out) {
    int i, k, any = 0;

    for (i = 0; i < NATIVE_GAUGE_CELLS; i++) {
        out[i] = cells[i >> 2] >> (i & 3) * 2 & 3;
        any |= out[i] == 1;
    }
    for (i = 0; i < NATIVE_GAUGE_CELLS; i++) {
        for (k = i - wider; k <= i + wider; k++) {
            if (any && k >= 0 && k < NATIVE_GAUGE_CELLS && (cells[k >> 2] >> (k & 3) * 2 & 3) == 1) {
                out[i] = 1;
            }
        }
        if (!any && i >= NATIVE_GAUGE_CELLS / 2 - wider && i < NATIVE_GAUGE_CELLS / 2 + wider) {
            out[i] = 1;
        }
    }
}

/* whether cell AT is in the middle of its yellow: the third of it in the centre, two cells at least */
static inline int native_gauge_centre(const unsigned char *row, int at) {
    int lo = at, hi = at, off;

    if (row[at] != 1) {
        return 0;
    }
    while (lo > 0 && row[lo - 1] == 1) {
        lo--;
    }
    while (hi < NATIVE_GAUGE_CELLS - 1 && row[hi + 1] == 1) {
        hi++;
    }
    off = 2 * at - lo - hi;
    off = off < 0 ? -off : off;
    return off <= 1 || 3 * off <= hi - lo + 1;
}

#endif
