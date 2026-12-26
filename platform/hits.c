/* battle_quick_messages: the damage shows on the hit, not after the animation. The game has it worked out before the animation
   starts and takes the HP after it: what each hit does is told here at the start (native_hits_expect), the script's hit command
   gives it out (native_hits_land) as a number and off the HP on screen, and the message that follows finds it told
   (native_hits_told). The game's HP isn't touched. */
#include <string.h>
#include "../include/native.h"

static struct {
    int n, next, told, amount[8];
} s_due[2]; /* by the side that takes it */
static struct {
    int index, base, shown;
} s_bar[2]; /* the HP on screen: what was shown of fighter index's HP while it is still base */
static NativeNumber s_num[NATIVE_NUMBERS];
static int s_at;

void native_number_add(int side, int value, int colour, int since) {
    int i, place = 0;

    for (i = 0; i < NATIVE_NUMBERS; i++) {
        place += s_num[i].used && s_num[i].side == side && since - s_num[i].since < NATIVE_NUMBER_TICKS;
    }
    s_num[s_at] = (NativeNumber){1, side, value, colour, place, since};
    s_at = (s_at + 1) % NATIVE_NUMBERS;
}

const NativeNumber *native_number_get(int i, int now, int *age) {
    NativeNumber *n = &s_num[i];

    *age = (now - n->since) / g_ff_speed;
    if (*age >= NATIVE_NUMBER_TICKS || *age < -NATIVE_NUMBER_TICKS) { /* done, or left by a clock that started over */
        n->used = 0;
    }
    return n->used && *age >= 0 ? n : NULL;
}

void native_hits_expect(int side, int n, const int *amount) {
    memset(s_due, 0, sizeof s_due);
    s_due[side].n = n > 8 ? 8 : n;
    memcpy(s_due[side].amount, amount, s_due[side].n * sizeof *amount);
}

static int due(int side) { return s_due[side].next < s_due[side].n ? s_due[side].amount[s_due[side].next++] : 0; }

void native_hits_land(int side, int last, int index, int hp, int now) {
    int value;

    if (s_due[side].next >= s_due[side].n) {
        return;
    }
    value = due(side);
    while (last && s_due[side].next < s_due[side].n) { /* the knockout's hit: nothing comes after it */
        value += due(side);
    }
    s_due[side].told = 1;
    native_number_add(side, value, 0, now);
    if (s_bar[side].shown == 0 || s_bar[side].index != index || s_bar[side].base != hp) {
        s_bar[side].index = index, s_bar[side].base = hp, s_bar[side].shown = 0;
    }
    s_bar[side].shown += value;
}

int native_hits_hp(int side, int index, int hp) {
    if (s_bar[side].shown != 0 && s_bar[side].index == index && s_bar[side].base == hp) {
        return hp > s_bar[side].shown ? hp - s_bar[side].shown : 0;
    }
    s_bar[side].shown = 0; /* the game took it, or healed, or another is out */
    return hp;
}

int native_hits_told(int side, int now) {
    int told = s_due[side].told, rest = 0;

    while (told && s_due[side].next < s_due[side].n) { /* an animation with fewer hits than the technique */
        rest += due(side);
    }
    if (rest != 0) {
        native_number_add(side, rest, 0, now);
    }
    memset(&s_due[side], 0, sizeof s_due[side]);
    return told;
}
