/* The damage shown on the hit (platform/hits.c). Run by tools/run_tests.py */
#include <assert.h>
#include <stddef.h>
#include "../include/native.h"

int g_ff_speed = 1;

static int values(int now) {
    int i, age, sum = 0;

    for (i = 0; i < NATIVE_NUMBERS; i++) {
        const NativeNumber *n = native_number_get(i, now, &age);

        sum += n != NULL ? n->value : 0;
    }
    return sum;
}

int main(void) {
    const int three[3] = {10, 20, 30};

    /* each hit gives its number and takes it off the HP shown; the message finds it told */
    native_hits_expect(1, 3, three);
    assert(native_hits_hp(1, 0, 100) == 100 && values(0) == 0);
    native_hits_land(1, 0, 0, 100, 0);
    assert(native_hits_hp(1, 0, 100) == 90 && values(0) == 10);
    native_hits_land(1, 0, 0, 100, 1);
    assert(native_hits_hp(1, 0, 100) == 70 && native_hits_hp(0, 0, 100) == 100);
    assert(native_hits_told(1, 2) == 1 && values(2) == 60); /* the third hit the animation hadn't */
    assert(native_hits_hp(1, 0, 40) == 40 && native_hits_hp(1, 0, 100) == 100); /* the game took it: forgotten */
    assert(values(500) == 0);

    /* a knockout's hit gives all that is left, and the bar stops at 0 */
    native_hits_expect(0, 3, three);
    native_hits_land(0, 1, 2, 25, 600);
    assert(values(600) == 60 && native_hits_hp(0, 2, 25) == 0);

    /* nothing expected, or a miss: the message tells it as before */
    native_hits_expect(0, 0, three);
    native_hits_land(0, 0, 0, 100, 900);
    assert(values(900) == 0 && native_hits_told(0, 900) == 0);
    /* fast forward: a number lives as long on the player's clock */
    native_number_add(0, 7, 0, 2000);
    g_ff_speed = 3;
    assert(values(2000 + 3 * NATIVE_NUMBER_TICKS - 1) == 7 && values(2000 + 3 * NATIVE_NUMBER_TICKS) == 0);
    return 0;
}
