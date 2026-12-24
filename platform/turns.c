/* turn_order: who acts next in a battle, and how a command that changes a speed would move it. The game only queues each side's next
   turn (dw3_decomp events.c, FIGHTSTG_getEventDelay's default case); the ones after are worked out here the same way. */
#include <stddef.h>
#include "../include/native_turns.h"

/* The time from a turn to the same side's next one, with both speeds */
static int turn_delay(const NativeTurns *t, int own, int other) {
    int square, root = 999, delay, i;

    own = own < 1 ? 1 : own, other = other < 1 ? 1 : other;
    square = own * other;
    for (i = 0; i < 10; i++) root = (root + square / root) / 2;
    delay = t->div * other / (root < 1 ? 1 : root);
    return delay < t->min ? t->min : delay > t->max ? t->max : delay;
}

/* SIDE's speed at a time: a boost counts until its end; the end of one the command gives is drawn at random, and is left out */
static int speed_at(const NativeTurns *t, const int *after, int side, int at) {
    if (after != NULL && after[side] != t->boost[side]) return t->speed[side] + after[side];
    return t->speed[side] + (t->boost_end[side] >= 0 && at >= t->boost_end[side] ? 0 : t->boost[side]);
}

/* The sides of the next N turns, the partner's now first. AFTER: the boosts once this turn's command is done, NULL as they are. The
   partner's next turn is queued as the command is picked, before it does anything */
static void sequence(const NativeTurns *t, const int *after, int *side, int n) {
    int next[2], i, s;

    next[0] = turn_delay(t, speed_at(t, NULL, 0, 0), speed_at(t, NULL, 1, 0));
    next[1] = t->enemy_at;
    side[0] = 0;
    for (i = 1; i < n; i++) {
        s = next[1] < next[0];
        side[i] = s;
        next[s] += turn_delay(t, speed_at(t, after, s, next[s]), speed_at(t, after, !s, next[s]));
    }
}

void native_turn_order(const NativeTurns *t, int side[NATIVE_TURNS], int move[NATIVE_TURNS]) {
    int now[NATIVE_TURNS * 3], seen[2] = {0, 0}, i, j, k; /* at most two turns to one: the four's own places are within */

    sequence(t, NULL, now, NATIVE_TURNS * 3);
    sequence(t, t->after, side, NATIVE_TURNS);
    for (i = 0; i < NATIVE_TURNS; i++) {
        for (j = 0, k = seen[side[i]]++; j < NATIVE_TURNS * 3 && (now[j] != side[i] || k-- > 0); j++) {
        }
        move[i] = j > i ? 1 : j < i ? -1 : 0;
    }
}
