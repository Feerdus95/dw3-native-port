/* extra_elements (platform/elements.c) over the shipped species mod (assets/mods/species/00-base): what switches it on, the three
   resistances of an enemy (its highest, lowest and middle one of the game's seven, the first and the last no more than twice the
   middling enemy's of its level) and of a partner (by its species, its level and its Digimon's stage), the wheel of who is weak to
   what, a weakness a mod names, what one of light loses to dark, the stages of the game's Digimon, the looks and opposites
   borrowed, and the table of techniques. Run by tools/run_tests.py. */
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

    native_elements_enemy(&stats, name_id, 20, ROW);
    three(&stats, earth, light, nature);
}

/* ...of an enemy of the game's row at its level, with what it resists dark by */
static void row(int name_id, int level, int r0, int r1, int r2, int r3, int r4, int r5, int r6, int earth, int light, int nature, int dark) {
    const short of[7] = {(short)r0, (short)r1, (short)r2, (short)r3, (short)r4, (short)r5, (short)r6};
    char stats;
    int got = native_elements_enemy(&stats, name_id, level, of);

    three(&stats, earth, light, nature);
    if (got != dark) {
        fprintf(stderr, "dark %d, wanted %d\n", got, dark);
        abort();
    }
}

static void swap_is(int tech, int power, int effect_power) {
    int i;

    for (i = 0; i < native_elements_swaps(); i++) {
        if (native_elements_swap(i)->tech == tech) {
            assert(native_elements_swap(i)->power == power && native_elements_swap(i)->effect_power == effect_power);
            return;
        }
    }
    abort();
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
    SDL_snprintf(s_root, sizeof s_root, "%selements_data", SDL_GetBasePath() /* its own: test_species leaves a broken mod in data */);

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
    /* its own and the middle one no more than twice the middling enemy's of its level (93, 106, 112, 117), a weakness as it is;
       and one of light resists dark by its lowest: the game's rows of Taomon, MagnaAngemon, VenomMyotismon, Galacticmon,
       Minotarumon, Woodmon and Tapirmon */
    row(RENAMON, 29, 104, 104, 104, 104, 300, 60, 60, 104, 212, 104, 60);
    row(ANGEMON, 28, 103, 103, 103, 103, 103, 103, 295, 103, 212, 103, 103);
    row(ANGEMON, 60, 103, 103, 103, 103, 103, 103, 295, 103, 234, 103, 103);
    row(DEVIMON, 57, 430, 430, 430, 430, 430, 430, 430, 234, 430, 234, 430);
    row(MONMON, 65, 480, 122, 480, 122, 122, 480, 480, 122, 234, 234, 480);
    row(KUMAMON, 9, 60, 92, 92, 180, 92, 92, 92, 180, 92, 60, 92);
    row(STINGMON, 12, 60, 180, 92, 180, 92, 60, 92, 92, 92, 180, 92);
    row(RENAMON, 1, 60, 90, 90, 90, 90, 90, 160, 90, 160, 90, 60);
    row(AGUMON, 20, 500, 500, 500, 500, 500, 500, 500, 186, 186, 186, 500);
    row(AGUMON, 21, 500, 500, 500, 500, 500, 500, 500, 212, 212, 212, 500);
    row(AGUMON, 42, 500, 500, 500, 500, 500, 500, 500, 212, 212, 212, 500);
    row(AGUMON, 43, 500, 500, 500, 500, 500, 500, 500, 224, 224, 224, 500);
    row(AGUMON, 56, 500, 500, 500, 500, 500, 500, 500, 224, 224, 224, 500);
    row(AGUMON, 57, 500, 500, 500, 500, 500, 500, 500, 234, 234, 234, 500);
    row(0, 30, 60, 110, 160, 210, 260, 310, 360, 210, 210, 210, 360); /* no species: its row's dark */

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

    /* what a partner of light loses to dark: what it has of its own over 60 and half a point a level up to 40, and what a Digimon
       of light adds */
    assert(native_elements_dark(RENAMON, 10, 111, 0, 0) == 47);
    assert(native_elements_dark(RENAMON, 10, 64, 0, 0) == 0 && native_elements_dark(RENAMON, 1, 61, 0, 0) == 1);
    assert(native_elements_dark(RENAMON, 40, 80, 0, 0) == 1 && native_elements_dark(RENAMON, 99, 80, 0, 0) == 1);
    assert(native_elements_dark(RENAMON, 60, 138, ANGEMON, 60) == 119); /* 198 in all: 79 are left */
    assert(native_elements_dark(AGUMON, 60, 198, ANGEMON, 100) == 100); /* only its Digimon is of light */
    assert(native_elements_dark(AGUMON, 60, 198, 0, 100) == 0 && native_elements_dark(AGUMON, 60, 198, DEVIMON, 100) == 0);
    assert(native_elements_dark(RENAMON, 10, 60, ANGEMON, -20) == 0 && native_elements_dark(RENAMON, 10, 60, DEVIMON, 80) == 0);

    /* never under 1 or over the port's limit */
    native_elements_enemy(&a, AGUMON, 1, LOW);
    three(&a, 1, 1, 1);
    native_elements_enemy(&a, DEVIMON, 99, HIGH);
    three(&a, 234, 9999, 234);

    /* each set of stats its own, the game's own elements and unknown stats left alone, and the menu's hold */
    native_elements_enemy(&a, KUMAMON, 99, HIGH);
    native_elements_partner(&b, AGUMON, 1, 0, 0, 0);
    three(&a, 234, 234, 9999);
    three(&b, 100, 100, 100);
    three(&i, 100, 100, 100);
    assert(native_elements_resist(&a, 8) == 100 && native_elements_resist(&a, 12) == 100 && native_elements_resist(&a, 0) == 100);
    native_elements_hold(0);
    native_elements_partner(&a, AGUMON, 1, 0, 0, 0);
    three(&a, 100, 100, 100);
    native_elements_hold(1);
    three(&a, 234, 234, 9999);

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
        assert(native_elements_impact(x->tech) == (native_elements_active ? x->impact : 0)); /* the game's have one, Card Battle's their own */
        assert(x->tech != 0 ? x->impact == 4 || x->impact == 5 || (x->tech == 61 && x->impact == -1) : x->impact == 0);
        seen[x->element - 9]++;
    }
    assert(seen[0] == 3 && seen[1] == 14 && seen[2] == 6);
    /* the common ones lose power for their element, the signatures of 400 and less keep theirs; Final Purification answers by 64 */
    swap_is(55, 80, 0), swap_is(61, 90, 0), swap_is(63, 0, 0), swap_is(70, 180, 0), swap_is(85, 0, 0), swap_is(92, 0, 0);
    swap_is(94, 0, 0), swap_is(99, 0, 0), swap_is(102, 450, 0), swap_is(90, 0, 64);
    puts("elements OK");
    return 0;
}
