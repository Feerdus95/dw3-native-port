/* rules = default | rebalance | default_elements | rebalance_elements (native.ini; the Battle tab's one choice of rules): which of
   the port's two sets of battle rules are on, read at start and again on every change from the menu.

     elements    extra_elements (platform/elements.c): earth, light and nature as elements of battle
     rebalance   what docs/simulador's "Rebalance" set changes of the game's formulas and of the added techniques:
                   a turn waits 816 to 1225 (707 to 1414 in the game): the faster side acts 1.5 times to 1 at most, not 2
                   a physical hit gains a point of accuracy in 128 for 16 of speed over the target's, not 8
                   magic deals power x (75 x spirit / the target's spirit + 25) / 100, not (50 x ... + 50): spirit weighs more
                   the Tamer's Speed skill adds 2% a rank, not 3
                   and the costs and powers of the table below, for Card Battle's techniques and the added Digimon's

   The formulas are the game's own code, which reads the macros of native.h; the techniques are set over the other setups
   (engine/game/digimon.c, patched). With both on, a technique the elements' table gives less power keeps the rebalance's cost and
   loses the same share of the rebalance's power. tools/test_rebalance.c and tools/test_rebalance_game.c hold all of it to the
   simulator's numbers (tools/test_rebalance_gen.js). */
#include <string.h>
#include "platform.h"
#include "../include/native.h"
#include "../include/native_dcb.h"

int native_rebalance_active;

#define K (-1) /* as it is */
#define DCB(row, slot) 0, NATIVE_DCB_##row, slot, NULL
#define MOD(name) 0, 0, 0, name
static const NativeRebalanceTech TABLE[] = {
    /* the technique, its cost, power, element's power and effect's chance */
    {88, NATIVE_DCB_WARGREYMON, 0, NULL, K, 320, K, K}, /* Terra Force, while WarGreymon's row makes it fire */
    {DCB(WARGREYMON, 1), 90, 280, K, K},                /* Great Tornado */
    {DCB(PHOENIXMON, 1), 60, 300, K, K},                /* Life Force */
    {DCB(PHOENIXMON, 2), 140, 560, K, K},               /* Starlight Explosion */
    {DCB(IMPERIALDRAMON, 0), 80, 460, K, K},            /* Eternal Zeal */
    {DCB(IMPERIALDRAMON, 1), 90, 400, K, K},            /* Shining Blade */
    {DCB(IMPERIALDRAMON, 2), 150, 560, K, K},           /* Mega Fire */
    {DCB(OMNIMON, 0), 90, 560, K, K},                   /* Garuru Cannon */
    {DCB(OMNIMON, 1), 95, 240, K, K},                   /* Double Shot: a hit of its two */
    {DCB(OMNIMON, 2), 150, 640, K, K},                  /* Transcendent Sword */
    {DCB(METALGARURUMON, 0), K, 420, K, K},             /* Garuru Tomahawk */
    {DCB(METALGARURUMON, 1), 80, 190, K, K},            /* Giga Cross Freezer */
    {DCB(METALGARURUMON, 2), 130, 520, K, K},           /* Metal Wolf Claw */
    {DCB(SERAPHIMON, 0), 75, 500, K, K},                /* Rising Halo */
    {DCB(SERAPHIMON, 1), 85, 340, K, K},                /* Divine Breaker */
    {DCB(SERAPHIMON, 2), 150, K, K, K},                 /* Seventh Heaven */
    {DCB(ROSEMON, 0), 70, 300, K, K},                   /* Rose Spear */
    {DCB(ROSEMON, 1), 70, 320, K, K},                   /* Fascination */
    {DCB(ROSEMON, 2), 140, K, K, K},                    /* Thorn Whipping */
    {DCB(GRANKUWAGAMON, 0), 85, K, K, K},               /* Grand Darkness */
    {DCB(GRANKUWAGAMON, 1), 110, 640, K, K},            /* Z Black Hole */
    {DCB(GRANKUWAGAMON, 2), 140, 640, K, K},            /* X-Scissor Claw */
    {DCB(DIABOROMON, 0), 90, 560, K, K},                /* Tentacle Bug */
    {DCB(DIABOROMON, 1), K, K, K, 48},                  /* Lost Paradise: 48 in 128 to knock out, not 80 */
    {DCB(DIABOROMON, 2), 180, 640, K, K},               /* Inferno Missile */
    {MOD("Pyro Tornado"), 80, K, 32, K},                /* Agunimon's */
    {MOD("Express Claw"), K, 120, K, K},                /* Flamedramon's, when its mod is there */
};

int native_rebalance_techs(void) { return (int)(sizeof TABLE / sizeof *TABLE); }
const NativeRebalanceTech *native_rebalance_tech(int i) { return &TABLE[i]; }

/* The two sets by the option; before the techniques are set (native_rules_apply) */
void native_rules_start(void) {
    g_extra_elements = g_rules == NATIVE_RULES_DEFAULT_ELEMENTS || g_rules == NATIVE_RULES_REBALANCE_ELEMENTS;
    native_rebalance_active = g_rules == NATIVE_RULES_REBALANCE || g_rules == NATIVE_RULES_REBALANCE_ELEMENTS;
    native_log("rules: %s%s\n", native_rebalance_active ? "rebalance" : "default", g_extra_elements ? ", elements" : "");
}

/* The technique of row X in the game's table, 0 while it has none: a Digimon mod that isn't there, Terra Force as the game has it */
int native_rebalance_id(const NativeRebalanceTech *x) {
    int k, i;

    if (x->mod == NULL) {
        return x->tech == 0 ? native_dcb_tech(x->dcb) + x->slot : native_dcb_on(x->dcb) ? x->tech : 0;
    }
    for (k = 0; k < native_mods_count(); k++) {
        for (i = 0; i < 6; i++) {
            if (strcmp(native_mod_at(k)->techs[i].name, x->mod) == 0) {
                return native_mod_at(k)->tech + i;
            }
        }
    }
    return 0;
}

/* Row X's power, -1 as it is. With ELEMENTS, one of Card Battle's that their table gives less power for its element loses the
   same share of this one, to the nearest */
int native_rebalance_power(const NativeRebalanceTech *x, int elements) {
    int i, was;

    for (i = 0; elements && x->power >= 0 && x->tech == 0 && x->mod == NULL && i < native_elements_swaps(); i++) {
        const NativeElementSwap *s = native_elements_swap(i);

        if (s->tech == 0 && s->dcb == x->dcb && s->slot == x->slot && s->power != 0) {
            was = NATIVE_DCB[x->dcb].tech[x->slot].power;
            return (2 * x->power * s->power + was) / (2 * was);
        }
    }
    return x->power;
}
