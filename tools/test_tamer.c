/* tamer_level's tree (include/native_tamer_tree.h): the table against the design's totals, the level, the points and what can be
   bought, and the fishing gauge's wider yellow. run_tests.py builds and runs it */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "native_tamer_tree.h"

int main(void) {
    static const int TOTAL[NTB_COUNT] = {44, 38, 44, 41, 38, 38}; /* a branch in full, with one of its two last skills */
    unsigned char ranks[NTS_COUNT], row[NATIVE_GAUGE_CELLS];
    int b, i, n;

    for (b = 0; b < NTB_COUNT; b++) {
        int last = 0;

        memset(ranks, 0, sizeof ranks);
        for (i = 0; i < NTS_COUNT; i++) {
            const NativeTamerSkill *s = &NATIVE_TAMER_SKILLS[i];

            if (s->branch == b) {
                ranks[i] = s->ranks;
                last += s->tier == 4;
                assert(s->tier >= 1 && s->tier <= 4 && s->ranks >= 1 && s->ranks * s->step <= 100);
                for (n = 0; n < 2; n++) { /* a need is of the same branch, of a tier no higher, and can be met */
                    assert(s->need[n] == NTS_NONE || (NATIVE_TAMER_SKILLS[s->need[n]].branch == b && NATIVE_TAMER_SKILLS[s->need[n]].tier <= s->tier
                                                      && NATIVE_TAMER_SKILLS[s->need[n]].ranks >= s->rank[n]));
                }
            }
        }
        assert(last == 2 && native_tamer_spent(ranks, b) - 5 == TOTAL[b] && !native_tamer_valid(ranks, 999));
    }

    assert(native_tamer_level_of(0) == 1 && native_tamer_level_of(23) == 1 && native_tamer_level_of(24) == 2);
    assert(native_tamer_level_of(3 * 98 * 98 * 98) == 98 && native_tamer_level_of(8 * 999999) == 99);
    assert(native_tamer_tiers(0) == 1 && native_tamer_tiers(5) == 2 && native_tamer_tiers(0x10) == 2 && native_tamer_tiers(0x11) == 3 && native_tamer_tiers(0x2D) == 4);

    /* bought one by one as the game does, every skill can be reached; and what is bought is valid at just its price */
    for (b = 0; b < 2; b++) {
        int left = 243, went = 1;

        memset(ranks, 0, sizeof ranks);
        while (went) {
            went = 0;
            for (n = 0; n < NTS_COUNT; n++) {
                i = b ? NTS_COUNT - 1 - n : n; /* the other last skill of each branch the second time */
                if (native_tamer_can(ranks, i, left, 4) == NTC_YES) {
                    ranks[i]++, went = 1;
                    left -= NATIVE_TAMER_COST[NATIVE_TAMER_SKILLS[i].tier - 1];
                }
            }
        }
        assert(left == 0 && native_tamer_spent(ranks, -1) == 243 && native_tamer_valid(ranks, 243) && !native_tamer_valid(ranks, 242));
        for (i = 0; i < NTS_COUNT; i++) {
            assert(native_tamer_can(ranks, i, 99, 4) == (ranks[i] ? NTC_FULL : NTC_OTHER));
        }
    }
    memset(ranks, 0, sizeof ranks);
    assert(native_tamer_can(ranks, NTS_STRENGTH, 0, 1) == NTC_POINTS && native_tamer_can(ranks, NTS_SPEED, 9, 1) == NTC_BADGE);
    assert(native_tamer_can(ranks, NTS_SPEED, 9, 2) == NTC_BRANCH);
    ranks[NTS_DEFENSE] = 3, ranks[NTS_WISDOM] = 1;
    assert(native_tamer_can(ranks, NTS_SPEED, 9, 2) == NTC_YES && native_tamer_can(ranks, NTS_CRITICAL, 9, 2) == NTC_SKILL);
    assert(native_tamer_can(ranks, NTS_VITALITY, 9, 2) == NTC_YES); /* either */
    memset(ranks, 0, sizeof ranks);
    ranks[NTS_KEEN_EYE] = 3, ranks[NTS_PATIENCE] = 3, ranks[NTS_STEADY_HAND] = 1, ranks[NTS_NOSE] = 3;
    assert(native_tamer_can(ranks, NTS_WIDE_NET, 9, 4) == NTC_SKILL); /* both */
    ranks[NTS_STEADY_HAND] = 2;
    assert(native_tamer_can(ranks, NTS_WIDE_NET, 9, 4) == NTC_YES);
    ranks[NTS_NOSE] = 4;
    assert(!native_tamer_valid(ranks, 99));

    memset(ranks, 0, sizeof ranks); /* one skill taken back: not while another needs it, or its points in the branch */
    ranks[NTS_DEFENSE] = 3, ranks[NTS_WISDOM] = 1, ranks[NTS_SPEED] = 1;
    assert(native_tamer_removable(ranks, NTS_SPEED) && !native_tamer_removable(ranks, NTS_DEFENSE) && !native_tamer_removable(ranks, NTS_WISDOM));
    ranks[NTS_STRENGTH] = 1;
    assert(native_tamer_removable(ranks, NTS_WISDOM) && !native_tamer_removable(ranks, NTS_DEFENSE));
    memset(ranks, 0, sizeof ranks);
    ranks[NTS_KEEN_EYE] = 3, ranks[NTS_PATIENCE] = 3, ranks[NTS_STEADY_HAND] = 1;
    assert(!native_tamer_removable(ranks, NTS_KEEN_EYE) && native_tamer_removable(ranks, NTS_STEADY_HAND) && !native_tamer_removable(ranks, NTS_PATIENCE));
    assert(native_tamer_part_cost(2700, 3, 60) == 135 && native_tamer_part_cost(2700, 1, 69) == 40 && native_tamer_part_cost(2700, 69, 69) == 2700);

    assert(native_tamer_respec_cost(54, 0) == 2700 && native_tamer_respec_cost(54, 75) == 675);
    assert(native_percent(100, 6) == 106 && native_percent(10, -4) == 10 && native_percent(50, -12) == 44 && native_percent(999, 18) == 1179);

    { /* the game's rows 0 (three yellow), 6 (none) and 7 (six), as in fieldstg.c */
        static const unsigned char ROW0[12] = {0, 0, 0, 0, 0, 0, 0xAA, 0xAA, 0x95, 0xAA, 0x0A, 0}, ROW6[12] = {0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0x2A, 0, 0xA8, 0xAA};
        static const unsigned char ROW7[12] = {0, 0, 0, 0, 0x55, 0xA5, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA};

        native_gauge_widen(ROW0, 0, row);
        assert(row[31] == 2 && row[32] == 1 && row[34] == 1 && row[35] == 2 && row[23] == 0);
        native_gauge_widen(ROW0, 2, row);
        assert(row[29] == 2 && row[30] == 1 && row[36] == 1 && row[37] == 2);
        assert(native_gauge_centre(row, 33) && native_gauge_centre(row, 34) && !native_gauge_centre(row, 30) && !native_gauge_centre(row, 29));
        native_gauge_widen(ROW6, 0, row);
        for (i = n = 0; i < NATIVE_GAUGE_CELLS; i++) {
            n += row[i] == 1;
        }
        assert(n == 0);
        native_gauge_widen(ROW6, 6, row);
        assert(row[17] == 2 && row[18] == 1 && row[29] == 1 && row[30] == 2 && native_gauge_centre(row, 23) && native_gauge_centre(row, 24));
        native_gauge_widen(ROW7, 1, row);
        assert(row[14] == 0 && row[15] == 1 && row[22] == 1 && row[23] == 2);
    }
    puts("tamer: ok");
    return 0;
}
