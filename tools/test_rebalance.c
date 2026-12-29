/* rules (platform/rebalance.c, platform/options.c): each of the four turns on what it says, the word native.ini has for it and an
   older file's extra_elements; and the rebalance's table of techniques against the simulator's "Rebalance" set, alone and with the
   elements' (tools/test_rebalance.inc, written by tools/test_rebalance_gen.js): every cost, power, element and chance, the 27 of
   them. Run by tools/run_tests.py. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "options.h"
#include "../include/native.h"
#include "../include/native_dcb.h"

#define OPTION(id, key, kind, var, def, min, max, step) int var;
#define OPTION_OWN(id, key, kind, def, min, max, step)
#include "options_list.h"
const char *const ICON_NAMES[ICONS_COUNT] = {ICON_KEY_LIST};
const char *const GAME_LANG_KEYS[8] = {GAME_LANG_KEY_LIST};
int g_log, g_extra_elements;
void native_log(const char *fmt, ...) {}
int native_species(int name_id, int *attribute, int *element, int *weak) { return 0; }

/* Agunimon's and Flamedramon's, as mods; Card Battle's rows from 500, all there but WarGreymon's while s_wargreymon is 0 */
static NativeMod s_mods[2] = {{.tech = 445, .techs = {{.name = "Flame Ball"}, {.name = "Pyro Tornado"}}}, {.tech = 452, .techs = {[5] = {.name = "Express Claw"}}}};
static int s_mod_count = 2, s_wargreymon = 1;
int native_mods_count(void) { return s_mod_count; }
const NativeMod *native_mod_at(int k) { return &s_mods[k]; }
int native_dcb_tech(int k) { return 500 + 3 * k; }
int native_dcb_on(int k) { return k != NATIVE_DCB_WARGREYMON || s_wargreymon; }

typedef struct {
    int mp, power, element, element_power, effect_chance;
} Values;
static const struct {
    const char *name;
    Values was, rebalance, both; /* the port's, with the rebalance, with it and the elements */
} WANT[] = {
#include "test_rebalance.inc"
};

static void rules(const char *word, int elements, int rebalance) {
    assert(option_read("rules", word));
    native_rules_start();
    if (g_extra_elements != elements || native_rebalance_active != rebalance) {
        fprintf(stderr, "rules = %s: elements %d, rebalance %d\n", word, g_extra_elements, native_rebalance_active);
        abort();
    }
}

/* the row of the table that is technique NAME */
static const NativeRebalanceTech *row(const char *name) {
    int i;

    for (i = 0; i < native_rebalance_techs(); i++) {
        const NativeRebalanceTech *x = native_rebalance_tech(i);

        if (strcmp(x->mod != NULL ? x->mod : x->tech != 0 ? "Terra Force (port)" : NATIVE_DCB[x->dcb].tech[x->slot].name, name) == 0) {
            return x;
        }
    }
    fprintf(stderr, "%s: no row\n", name);
    abort();
}

static void same(const char *name, const char *what, Values got, Values want) {
    if (memcmp(&got, &want, sizeof got) != 0) {
        fprintf(stderr, "%s, %s: %d %d %d %d %d, wanted %d %d %d %d %d\n", name, what, got.mp, got.power, got.element, got.element_power,
                got.effect_chance, want.mp, want.power, want.element, want.element_power, want.effect_chance);
        abort();
    }
}

int main(void) {
    char key[32], value[64];
    int i, k, n = 0;

    /* an older file's extra_elements = 1, where nothing says rules yet, is the elements alone */
    assert(g_rules == NATIVE_RULES_DEFAULT);
    assert(option_read("extra_elements", "0") && g_rules == NATIVE_RULES_DEFAULT);
    assert(option_read("extra_elements", "1") && g_rules == NATIVE_RULES_DEFAULT_ELEMENTS);
    /* the four, by their words; one that isn't a word is the first */
    rules("default", 0, 0), rules("rebalance", 0, 1), rules("default_elements", 1, 0), rules("rebalance_elements", 1, 1);
    rules("Rebalance", 0, 1), rules("nothing", 0, 0);
    /* written as its word */
    g_rules = NATIVE_RULES_REBALANCE_ELEMENTS;
    for (i = 0; option_write(i, key, sizeof key, value, sizeof value); i++) {
        n += strcmp(key, "rules") == 0 && strcmp(value, "rebalance_elements") == 0;
    }
    assert(n == 1);
    /* and once rules is read it has the last word, wherever the older line is */
    g_rules = NATIVE_RULES_DEFAULT;
    assert(option_read("extra_elements", "1") && g_rules == NATIVE_RULES_DEFAULT);
    assert(native_rebalance_techs() == (int)SDL_arraysize(WANT) && native_rebalance_techs() == 27);

    for (i = 0; i < (int)SDL_arraysize(WANT); i++) {
        const NativeRebalanceTech *x = row(WANT[i].name);
        Values got = WANT[i].was, both;

        /* the row's own numbers over the port's are the simulator's with the rebalance */
        got.mp = x->mp >= 0 ? x->mp : got.mp;
        got.power = native_rebalance_power(x, 0) >= 0 ? native_rebalance_power(x, 0) : got.power;
        got.element_power = x->element_power >= 0 ? x->element_power : got.element_power;
        got.effect_chance = x->effect_chance >= 0 ? x->effect_chance : got.effect_chance;
        same(WANT[i].name, "rebalance", got, WANT[i].rebalance);
        /* and over what the elements' table makes of the technique, the simulator's with both */
        both = got;
        for (k = 0; x->tech == 0 && x->mod == NULL && k < native_elements_swaps(); k++) {
            const NativeElementSwap *s = native_elements_swap(k);

            if (s->tech == 0 && s->dcb == x->dcb && s->slot == x->slot) {
                both.element = s->element, both.element_power = s->element_power;
                both.power = native_rebalance_power(x, 1) >= 0 ? native_rebalance_power(x, 1) : s->power != 0 ? s->power : WANT[i].was.power;
            }
        }
        same(WANT[i].name, "rebalance and elements", both, WANT[i].both);
    }
    /* the five the elements cut, by hand */
    assert(native_rebalance_power(row("Shining Blade"), 1) == 280 && native_rebalance_power(row("Transcendent Sword"), 1) == 498);
    assert(native_rebalance_power(row("Divine Breaker"), 1) == 298 && native_rebalance_power(row("Rose Spear"), 1) == 242);
    assert(native_rebalance_power(row("X-Scissor Claw"), 1) == 611 && native_rebalance_power(row("Rising Halo"), 1) == 500);
    assert(native_rebalance_power(row("Seventh Heaven"), 1) == -1 && native_rebalance_power(row("Thorn Whipping"), 1) == -1);

    /* where each is in the game's table: Card Battle's by its row, a mod's by its name, Terra Force while WarGreymon's row is on */
    assert(native_rebalance_id(row("Great Tornado")) == 501 && native_rebalance_id(row("Inferno Missile")) == 500 + 3 * NATIVE_DCB_DIABOROMON + 2);
    assert(native_rebalance_id(row("Pyro Tornado")) == 446 && native_rebalance_id(row("Express Claw")) == 457);
    assert(native_rebalance_id(row("Terra Force (port)")) == 88);
    s_wargreymon = 0, s_mod_count = 1;
    assert(native_rebalance_id(row("Terra Force (port)")) == 0 && native_rebalance_id(row("Express Claw")) == 0);
    puts("rebalance OK");
    return 0;
}
