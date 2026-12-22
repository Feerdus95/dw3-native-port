/* Stats past the original's limits, for tamer_level: the battle stats and the resistances up to 9999, the TP up to 999, HP and MP up to 30000 (they
   still fit the game's 16 bits). GAME holds the real values while the option is on. A save's data on the card never does: what
   is past an original limit goes to the side file (native_dw3x.h's TAMR), and the card stays one the original game loads.
   Plain C, no SDL or game headers: engine/game/stats.c's patch uses it, and tools/test_dw3x.c runs it. */
#ifndef NATIVE_TAMER_H
#define NATIVE_TAMER_H
#include "native_tamer_tree.h"

#define NATIVE_STATS 19 /* a partner's: 0 level, 1 TP, 2 HP, 3 max HP, 4 MP, 5 max MP, 6-11 battle stats, 12-18 resistances */
#define NATIVE_STAT_WIDE 9999
#define NATIVE_VITAL_WIDE 30000

/* a stat's limit in the original, and with tamer_level; the level has only the one */
static inline int native_stat_limit(int stat, int wide) {
    return stat < 2 ? (stat == 1 && wide ? 999 : 99) : stat < 6 ? (wide ? NATIVE_VITAL_WIDE : 9999) : wide ? NATIVE_STAT_WIDE : 999;
}

/* STATS held to the original's limits, and what was past them in OVER */
static inline void native_excess_split(short *stats, short *over) {
    int i, top;

    for (i = 0; i < NATIVE_STATS; i++) {
        top = native_stat_limit(i, 0);
        over[i] = (short)(i >= 1 && stats[i] > top ? stats[i] - top : 0);
        if (over[i] != 0) {
            stats[i] = (short)top;
        }
    }
}

/* OVER added back to STATS. A stat lowered meanwhile keeps what it lost; the current HP and MP get theirs only when still at
   the limit, as anything else is what a battle left */
static inline void native_excess_join(short *stats, const short *over) {
    int i, v;

    for (i = 1; i < NATIVE_STATS; i++) {
        if (i != 2 && i != 4 && over[i] > 0) {
            v = stats[i] + over[i];
            stats[i] = (short)(v > native_stat_limit(i, 1) ? native_stat_limit(i, 1) : v);
        }
    }
    for (i = 2; i < 6; i += 2) {
        if (over[i] > 0 && stats[i] == native_stat_limit(i, 0)) {
            v = stats[i] + over[i];
            stats[i] = (short)(v > stats[i + 1] ? stats[i + 1] : v);
        }
    }
}

/* OVER, of an earlier save of the same game that something else (the original, an emulator) has played on since: only the stats
   still at the original's limit keep theirs */
static inline void native_excess_filter(const short *stats, short *over) {
    int i;

    for (i = 0; i < NATIVE_STATS; i++) {
        if (stats[i] != native_stat_limit(i, 0)) {
            over[i] = 0;
        }
    }
}

#endif
