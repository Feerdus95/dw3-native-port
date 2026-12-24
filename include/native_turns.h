/* turn_order (platform/turns.c): the battle's next turns */
#ifndef NATIVE_TURNS_H
#define NATIVE_TURNS_H

#define NATIVE_TURNS 4 /* the turns shown, the one now included */

typedef struct {
    int speed[2];       /* the partner's and the enemy's, without their boosts */
    int boost[2];       /* what each boost adds */
    int boost_end[2];   /* how long until it ends, -1 never */
    int after[2];       /* the boosts once the command under the cursor is done; as BOOST when it changes none */
    int enemy_at;       /* how long until the enemy's queued turn */
    int div, min, max;  /* the game's range of a turn's delay (FIGHTSTG_eventDelays[0]) */
} NativeTurns;

/* In the partner's turn: SIDE of each turn, 0 the partner's, 1 the enemy's; MOVE 1 sooner than without the command, -1 later, 0 the same */
void native_turn_order(const NativeTurns *t, int side[NATIVE_TURNS], int move[NATIVE_TURNS]);

#endif
