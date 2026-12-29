/* extra_elements (platform/elements.c) over the shipped species mod (assets/mods/species/00-base): what switches it on, the three
   resistances of an enemy (its highest, lowest and middle one of the game's seven) and of a partner (by its species, its level and
   its Digimon's stage), the wheel of who is weak to what, a weakness a mod names, the stages of the game's Digimon, the looks and
   opposites borrowed, and the table of techniques. Run by tools/run_tests.py. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native.h"
#include "../include/native_dcb.h"

static char s_root[512];
const char *data_dir(void) { return s_root; }
int g_log, g_extra_elements;
void native_log(const char *fmt, ...) {}
const void *native_packs_text(int language) { return NULL; }
void native_ui_text(const unsigned char *raw, char *out, int cap) {}
const NativeMod *native_mod_by_id(int id) { return NULL; }

enum { KUMAMON = 2, MONMON, AGUMON, RENAMON = 7, HOOKMON = 10, GRIZZMON, ANGEMON = 16, DEVIMON, STINGMON, KUNEMON = 58 };
enum { MADE_UP = 251 };

static void three(const void *stats, int earth, int light, int nature) {
    int got[3] = {native_elements_resist(stats, 9), native_elements_resist(stats, 10), native_elements_resist(stats, 11)};

    if (got[0] != earth || got[1] != light || got[2] != nature) {
        fprintf(stderr, "%d %d %d, wanted %d %d %d\n", got[0], got[1], got[2], earth, light, nature);
        abort();
    }
}

static void enemy(int name_id, int earth, int light, int nature) {
    static const short ROW[7] = {60, 180, 92, 180, 92, 61, 93}; /* sorted: 60 61 92 92 93 180 180 */
    char stats;

    native_elements_enemy(&stats, name_id, ROW);
    three(&stats, earth, light, nature);
}

static void partner(int name_id, int level, int form, int stage, int more, int earth, int light, int nature) {
    char stats;

    native_elements_partner(&stats, name_id, level, form, stage, more);
    three(&stats, earth, light, nature);
}

int main(void) {
    static const short LOW[7] = {0, -5, 0, 0, 0, 0, 0}, HIGH[7] = {30000, 30000, 30000, 30000, 30000, 30000, 30000};
    size_t size;
    char *shipped = SDL_LoadFile(NATIVE_DIR "/assets/mods/species/00-base/species.json", &size), p[800], a, b;
    int i, j, seen[3] = {0, 0, 0};

    assert(shipped != NULL);
    SDL_snprintf(s_root, sizeof s_root, "%sdata", SDL_GetBasePath());

    SDL_snprintf(p, sizeof p, "%s/mods/species/00-base", s_root);
    assert(SDL_CreateDirectory(p));
    SDL_strlcat(p, "/species.json", sizeof p);
    assert(SDL_SaveFile(p, shipped, size));
    SDL_snprintf(p, sizeof p, "%s/mods/species/a", s_root);
    assert(SDL_CreateDirectory(p));
    SDL_strlcat(p, "/species.json", sizeof p);
    shipped = "{\"species\": [{\"nameId\": 251, \"element\": \"Fuego\", \"weak\": [\"Luz\", \"Hielo\"]}]}";
    assert(SDL_SaveFile(p, shipped, strlen(shipped)));
    assert(native_species_check() == 0);
    /* off without the option (and without a species mod that names elements: the mod is read once, so not here) */
    g_extra_elements = 0;
    native_elements_start();
    assert(!native_elements_active);
    enemy(DEVIMON, 92, 60, 92); /* the three are worked out all the same: it is the reads that the switch turns */
    g_extra_elements = 1;
    native_elements_start();
    assert(native_elements_active == 1);

    /* an enemy: its highest to its own, its lowest to one it is weak to, the middle one to the rest */
    enemy(KUMAMON, 180, 92, 60);  /* earth: nature hits it hard */
    enemy(RENAMON, 92, 180, 92);  /* light */
    enemy(STINGMON, 92, 92, 180); /* nature */
    enemy(DEVIMON, 92, 60, 92);   /* dark: light */
    enemy(KUNEMON, 60, 92, 92);   /* thunder: earth */
    enemy(MONMON, 60, 92, 92);    /* machine: earth */
    enemy(HOOKMON, 92, 92, 60);   /* water: nature */
    enemy(AGUMON, 92, 92, 92);    /* fire: none of them */
    enemy(0, 92, 92, 92);         /* no species */
    enemy(MADE_UP, 92, 60, 92);   /* fire, with a weakness to light its mod names */

    /* a partner by its level: 115, 60 or 100, and 7, 2 or 5 quarters a level up to 40 */
    partner(AGUMON, 1, 0, 0, 0, 100, 100, 100);
    partner(AGUMON, 40, 0, 0, 0, 148, 148, 148);
    partner(AGUMON, 99, 0, 0, 0, 148, 148, 148);
    partner(KUMAMON, 1, 0, 0, 0, 115, 100, 60);
    partner(KUMAMON, 40, 0, 0, 0, 183, 148, 79);
    partner(RENAMON, 21, 0, 0, 0, 125, 150, 125);
    partner(RENAMON, 21, 0, 0, 15, 140, 165, 140); /* and the Tamer's skill on all three */
    /* plus its Digimon's, by its stage: 45, 60 or 100 its own, nothing where it is weak, 30, 40 or 60 else */
    partner(AGUMON, 1, GRIZZMON, 1, 0, 145, 130, 100);
    partner(AGUMON, 1, GRIZZMON, 2, 0, 160, 140, 100);
    partner(AGUMON, 1, GRIZZMON, 3, 0, 200, 160, 100);
    partner(AGUMON, 1, ANGEMON, 1, 0, 130, 145, 130);
    partner(AGUMON, 1, DEVIMON, 3, 0, 160, 100, 160);
    partner(KUMAMON, 40, STINGMON, 1, 0, 213, 178, 124);

    /* never under 1 or over the port's limit */
    native_elements_enemy(&a, AGUMON, LOW);
    three(&a, 1, 1, 1);
    native_elements_enemy(&a, AGUMON, HIGH);
    three(&a, 9999, 9999, 9999);

    /* each set of stats its own, the game's own elements and unknown stats left alone, and the menu's hold */
    native_elements_enemy(&a, KUMAMON, HIGH);
    native_elements_partner(&b, AGUMON, 1, 0, 0, 0);
    three(&a, 9999, 9999, 9999);
    three(&b, 100, 100, 100);
    three(&i, 100, 100, 100);
    assert(native_elements_resist(&a, 8) == 100 && native_elements_resist(&a, 12) == 100 && native_elements_resist(&a, 0) == 100);
    native_elements_hold(0);
    native_elements_partner(&a, AGUMON, 1, 0, 0, 0);
    three(&a, 100, 100, 100);
    native_elements_hold(1);
    three(&a, 9999, 9999, 9999);

    /* the stages: Champions, Ultimates and Megas in runs, but Kabuterimon and Digitamamon; the DNA forms by name; a partner none */
    for (i = 0; i < 60; i++) {
        int want = i < 8 || i > 51 ? 0 : i == 30 ? 1 : i == 31 ? 2 : i < 18 ? 1 : i < 30 ? 2 : 3;

        assert(native_elements_stage(i, 0) == want);
    }
    assert(native_elements_stage(52, 54) == 2 && native_elements_stage(60, 53) == 1 && native_elements_stage(61, 55) == 3);

    /* borrowed for now: a look of the game's seven, and the boost that weakens each */
    for (i = 9; i < 12; i++) {
        assert(native_elements_look(i) >= 2 && native_elements_look(i) <= 8);
        assert(native_elements_opposed(i) >= 2 && native_elements_opposed(i) <= 8);
    }
    assert(native_elements_look(4) == 4 && native_elements_look(10) == 6 && native_elements_opposed(10) == 8);

    /* the table: 14 of light, 6 of nature, 3 of earth, each technique once */
    for (i = 0; i < native_elements_swaps(); i++) {
        const NativeElementSwap *x = native_elements_swap(i);

        assert(x->element >= 9 && x->element <= 11 && x->element_power >= 32 && x->element_power <= 72 && x->power >= 0);
        assert(x->tech != 0 ? x->tech > 0 && x->tech <= NATIVE_SOLAR_LASER
                            : x->dcb < NATIVE_DCB_COUNT && x->slot < NATIVE_DCB[x->dcb].techs);
        assert(!(x->power != 0 && x->effect_power != 0)); /* one of them is what the technique deals by */
        for (j = 0; j < i; j++) {
            const NativeElementSwap *y = native_elements_swap(j);

            assert(x->tech != y->tech || (x->tech == 0 && (x->dcb != y->dcb || x->slot != y->slot)));
        }
        seen[x->element - 9]++;
    }
    assert(seen[0] == 3 && seen[1] == 14 && seen[2] == 6);
    puts("elements OK");
    return 0;
}
