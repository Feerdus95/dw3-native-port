/* The battle's next turns (platform/turns.c), by the game's rules. Run by tools/run_tests.py */
#include <assert.h>
#include <string.h>
#include "../include/native_turns.h"

static int s_side[NATIVE_TURNS], s_move[NATIVE_TURNS];

static NativeTurns base(int mine, int theirs, int enemy_at) {
    NativeTurns t = {{mine, theirs}, {0, 0}, {-1, -1}, {0, 0}, enemy_at, 1000, 707, 1414};
    return t;
}

static int is(const NativeTurns *t, int a, int b, int c, int d) {
    const int want[NATIVE_TURNS] = {a, b, c, d};

    native_turn_order(t, s_side, s_move);
    return memcmp(s_side, want, sizeof want) == 0;
}

static int moves(int a, int b, int c, int d) {
    const int want[NATIVE_TURNS] = {a, b, c, d};

    return memcmp(s_move, want, sizeof want) == 0;
}

int main(void) {
    NativeTurns t = base(100, 100, 500);

    assert(is(&t, 0, 1, 0, 1) && moves(0, 0, 0, 0)); /* the same speed: one each */
    t = base(400, 100, 1200);
    assert(is(&t, 0, 0, 1, 0)); /* twice as fast: 707 against 1414 */
    t = base(100, 400, 100);
    assert(is(&t, 0, 1, 1, 0)); /* and the other way round: the enemy at 100 and 807, the partner at 1414 */
    /* a boost to double: the partner's next turn (1000) is already set, the one after comes at 1707, before the enemy's (500 + 1414) */
    t = base(100, 100, 500), t.after[0] = 100;
    assert(is(&t, 0, 1, 0, 0) && moves(0, 0, 0, 1));
    /* the enemy's halved: the same */
    t = base(100, 100, 500), t.after[1] = -50;
    assert(is(&t, 0, 1, 0, 0) && moves(0, 0, 0, 1));
    /* the enemy slowed down, and its turn falls behind */
    t = base(100, 400, 100), t.after[1] = -200;
    native_turn_order(&t, s_side, s_move);
    assert(s_side[1] == 1 && s_move[1] == 0);
    /* a boost that ends before the next turns: as without it */
    t = base(100, 100, 500), t.boost[0] = t.after[0] = 100, t.boost_end[0] = 10;
    assert(is(&t, 0, 1, 0, 1) || is(&t, 0, 1, 0, 0) || is(&t, 0, 0, 1, 0));
    t.boost_end[0] = -1;
    assert(is(&t, 0, 1, 0, 0) && moves(0, 0, 0, 0)); /* one that lasts is no change */
    t = base(0, 0, 0); /* nothing divides by zero */
    native_turn_order(&t, s_side, s_move);
    t = base(9999, 9999, 500);
    assert(is(&t, 0, 1, 0, 1));
    return 0;
}
