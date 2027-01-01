/* The impacts made by recipe (platform/fxrecipe.c) with the shipped pieces and recipes, beside the exe as run_tests.py puts them: which
   effects have one, that each case draws, differs and ends, and what a picture costs. With a folder, the pictures of every case go there:
     test_fxrecipe.exe --dump DIR      (DIR/<stage>_<case>_<picture>.png) */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"

int g_attack_lights = 1;
void lamp_picture(const SDL_Surface *s, float out[6]) { (void)s, SDL_memset(out, 0, 6 * sizeof *out); }

int native_effect_tint(int model, int element, int fighter, int edge, int *scale);
void native_effect_tint_colors(int tint, unsigned short *colors, int n);
int native_effect_recipe(int effect, int with, int element, int fighter, int critical, int edge, int *ticks);
void native_effect_ground(int set, int below, int above);
void perf_in(const char *name) {}
void perf_out(const char *name) {}
static const SDL_Surface *s_drawn;
static unsigned s_frame = 1000;
static int s_updates;

unsigned native_frame(void) { return s_frame; }
int gfx_image_update(const SDL_Surface *img, unsigned *tex) { *tex = 1, s_updates++; return 1; }
void gfx_image(const SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2) { s_drawn = img; }

static int lit(void) {
    const Uint32 *p = s_drawn->pixels;
    int i, n = 0;

    for (i = 0; i < s_drawn->w * s_drawn->h; i++) {
        assert(p[i] == 0 || p[i] >> 24 >= 20); /* drawn or not; the smoke is see-through */
        n += p[i] != 0;
    }
    return n;
}

static int draw(int set, int tick) {
    static unsigned s_shown = 1u << 30;
    const unsigned now = s_frame;

    s_drawn = NULL;
    s_frame = s_shown++; /* a frame of its own: only so many pictures are made in one */
    assert(native_recipe_draw(set, tick, 160, 120, 1, 0, 0, 319, 239) && s_drawn != NULL);
    s_frame = now;
    return lit();
}

/* the most of any picture of the effect */
static int most(int set, int ticks) {
    int t, n, best = 0;

    for (t = 0; t < ticks; t += 2) {
        n = draw(set, t);
        best = SDL_max(best, n);
    }
    return best;
}

#define TESTED 16

static const int FIGHTER[4] = {3, 5, 12, 213}; /* Agumon, Greymon, MetalGreymon, WarGreymon */
static const struct { const char *name; int critical, edge; } CASES[4] = {{"normal", 0, 0}, {"critical", 1, 0}, {"good", 0, 1}, {"bad", 0, -1}};

/* What isn't an impact of the seven elements (fxstates.h): each lasts what the game's own does, draws, is over by its end, and grows with the
   stage; an attack's is also another with the advantage, against it and in a critical hit. OWN: 1 for what isn't an attack, which is only sure
   to be larger at Mega than at Rookie (what it does changes with the stage), 2 for the stolen item's hand, the same at every stage */
static void check_states(const char *dir) {
    static const struct { const char *name; int id, element, ticks, own; } CASE[] = {
        {"quake", 6, 9, 60}, {"boulders", 7, 9, 60}, {"rays", 6, 10, 60}, {"halo", 7, 10, 60}, {"leaves", 13, 11, 60}, {"vines", 14, 11, 60}, {"spray", 9, 0, 56},
        {"pixels", 0, 0, 10}, {"spokes", 1, 0, 11}, {"poison", 19, 0, 65}, {"turn", 51, 0, 49}, {"jolts", 20, 0, 21}, {"daze", 21, 0, 45}, {"sleep", 22, 0, 85}, {"doom", 26, 0, 85},
        {"hp", 28, 0, 32}, {"mp", 58, 0, 32}, {"chains", 23, 0, 60, 1}, {"doll", 24, 0, 60, 1}, {"runes", 27, 0, 84}, {"ghost", 32, 0, 49}, {"hand", 31, 0, 40, 2}, {"sparkles", 25, 0, 30}, {"small", 50, 0, 28},
        {"heal", 33, 0, 57, 1}, {"cure", 34, 0, 58, 1}, {"both", 35, 0, 57, 1}, {"field", 47, 0, 64, 1}, {"up0", 36, 0, 72, 1}, {"down0", 37, 0, 72, 1}, {"up1", 38, 0, 72, 1}, {"down1", 39, 0, 72, 1}, {"up2", 40, 0, 72, 1},
        {"down2", 41, 0, 72, 1}, {"wings", 42, 0, 56, 1}, {"lock", 43, 0, 60, 1}, {"flurry", 44, 0, 85, 1}, {"sword", 45, 0, 56, 1}, {"rise", 2021, 9, 16, 1}, {"fall", 2022, 9, 16, 1}, {"last", 2023, 9, 20, 1}, {"claws", 2013, 9, 42}, {"cast", 46, 0, 36, 1}, {"launch", 1012, 2, 42, 1}, {"plain", 1012, 0, 42, 1},
        {"fire", 1013, 0, 28, 1}, {"ice", 1014, 0, 28, 1}, {"smoke", 1017, 0, 26, 1},
    };
    static Uint32 keep[4][800 * 576];
    int c, i, k, t, ticks, set, peak[4], last, first, bad = 0;

    printf("    the states', the help's and the launches':");
    for (c = 0; c < (int)SDL_arraysize(CASE); c++) {
        Uint64 worst = 0;

        for (i = 0, last = 0, first = 0; i < 4; i++) {
            for (k = 0; k < (CASE[c].own ? 1 : 4); k++) {
                s_frame += 1000;
                set = native_effect_recipe(CASE[c].id, 0, CASE[c].element, FIGHTER[i], CASES[k].critical, CASES[k].edge, &ticks);
                assert(set >= 0xF00 && ticks == CASE[c].ticks);
                native_effect_ground(set, i < 2 ? 45 : 80, 0);
                for (t = 1; dir != NULL && t < 32; t += 3) {
                    char path[1000];

                    draw(set, (t * ticks + 31) / 32);
                    SDL_snprintf(path, sizeof path, "%s/%s%d_%s_%02d.png", dir, CASE[c].name, i, CASES[k].name, t);
                    assert(SDL_SavePNG((SDL_Surface *)s_drawn, path));
                }
                draw(set, ticks / 2);
                memcpy(keep[k], s_drawn->pixels, sizeof keep[k]);
                for (t = 0, peak[k] = 0; t < ticks; t += 2) {
                    const Uint64 t0 = SDL_GetTicksNS();
                    int n = draw(set, t);

                    worst = SDL_max(worst, SDL_GetTicksNS() - t0);
                    peak[k] = SDL_max(peak[k], n);
                    for (n = 0; n < 800 * 576; n++) { /* premultiplied: no colour over its alpha */
                        const Uint32 p = ((const Uint32 *)s_drawn->pixels)[n], a = p >> 24;

                        assert((p & 255) <= a && (p >> 8 & 255) <= a && (p >> 16 & 255) <= a);
                    }
                }
                if (peak[k] < 200 || draw(set, 4095) >= peak[k] * 6 / 10) {
                    printf("\n    %s%d %s: peak %d, last %d", CASE[c].name, i, CASES[k].name, peak[k], lit()), bad = 1;
                }
            }
            if (!CASE[c].own && (!memcmp(keep[0], keep[1], sizeof keep[0]) || !memcmp(keep[0], keep[2], sizeof keep[0]) || !memcmp(keep[0], keep[3], sizeof keep[0]) || peak[3] >= peak[0])) {
                printf("\n    %s%d: its cases are alike (%d %d %d %d)", CASE[c].name, i, peak[0], peak[1], peak[2], peak[3]), bad = 1;
            }
            if (CASE[c].own == 2 ? i > 0 && abs(peak[0] - first) > first / 20 : CASE[c].own ? i == 3 && peak[0] <= first : peak[0] <= last) {
                printf("\n    %s%d: not of the size its stage has (%d, %d, %d)", CASE[c].name, i, first, last, peak[0]), bad = 1;
            }
            last = peak[0], first = i == 0 ? peak[0] : first;
        }
        printf(" %s %.1f", CASE[c].name, (double)worst / 1e6);
    }
    printf("\n");
    fflush(stdout); /* what failed, before the assert ends it */
    assert(!bad);
}

/* The colours: an element's own impact is used only for it, a launch takes its technique's, and so do the models every element shares */
static void check_tints(void) {
    static const unsigned short BALL[16] = {0, 0x9802, 0xB404, 0xCC07, 0xE009, 0xF40D, 0xCCA9, 0xF870, 0xFCD4, 0xFD36, 0xFDB9, 0xFE1A, 0xFE9B, 0xFF5C, 0xFF9D, 0xFFFF}; /* the magic's, pink */
    unsigned short c[16];
    int ticks, scale = 7, i, k, last = -1, tint;

    for (k = 0; k < 4; k++) { /* fire's is red and water's blue: a launch and a hit */
        static const int ID[2] = {1012, 2};
        long red = 0, blue = 0;

        s_frame += 1000;
        draw(native_effect_recipe(ID[k / 2], 0, 2 + k % 2, 5, 0, 0, &ticks), 10);
        for (i = 0; i < 800 * 576; i++) {
            red += ((const Uint8 *)s_drawn->pixels)[i * 4], blue += ((const Uint8 *)s_drawn->pixels)[i * 4 + 2];
        }
        assert(k % 2 ? blue > red * 11 / 10 : red > blue * 11 / 10);
    }
    assert(native_effect_recipe(1000, 0, 2, 5, 0, 0, &ticks) == -1 && native_effect_recipe(2059, 0, 9, 5, 0, 0, &ticks) == -1);
    assert(native_effect_tint(301, 2, 5, 0, &scale) == 0 && scale == 7); /* a Digimon's own model is left alone */
    assert(native_effect_tint(39, 0, 213, 0, &scale) == 0 && scale > 0x1000);
    tint = native_effect_tint(205, 3, 3, 0, &scale);
    assert(tint > 0 && scale < 0x1000 && native_effect_tint(205, 3, 3, 1, &scale) != tint);
    memcpy(c, BALL, sizeof c);
    native_effect_tint_colors(0, c, 16);
    assert(!memcmp(c, BALL, sizeof c));
    native_effect_tint_colors(tint, c, 16); /* water: blue leads until it is white, and what was brighter still is */
    assert(c[0] == 0 && c[15] == 0xFFFF);
    for (i = 1; i < 16; i++) {
        const int r = c[i] & 31, g = c[i] >> 5 & 31, b = c[i] >> 10 & 31;

        assert((c[i] & 0x8000) == (BALL[i] & 0x8000) && (c[i] & 0x7FFF) != 0 && b >= g && g >= r);
        if (i != 6) { /* the one of the row that is out of its order */
            assert(r + g + b >= last), last = r + g + b;
        }
    }
}

int main(int argc, char **argv) {
    static Uint32 keep[4][800 * 576];
    int ticks = 0, set, i, j, k, t, n, last = 0, kind;
    Uint64 t0, worst[TESTED] = {0};

    assert(native_effect_recipe(5, 0, 0, 5, 0, 0, &ticks) == -1); /* off */
    assert(native_recipe_warm() == 1);                         /* and nothing to read ahead */
    g_effect_recipes = 1;
    assert(native_recipe_warm() == 0); /* read ahead of the first impact: the files, then a run's picture a vsync */
    for (i = 0; i < 8 && !native_recipe_warm(); i++) {
    }
    assert(i < 8 && native_recipe_warm() == 1);
    assert(native_effect_recipe(12, 0, 0, 5, 0, 0, &ticks) == -1 && native_effect_recipe(-1, 0, 0, 5, 0, 0, &ticks) == -1); /* no recipe: the game's */
    assert(!native_recipe_draw(3, 0, 0, 0, 1, 0, 0, 1, 1)); /* a set of PNGs isn't one */
    for (j = 0; j < 4 * TESTED; j++) { /* the fire, the hit alone, the hit under the fire, the pillars, the other elements': their four stages */
        static const char *const KIND[TESTED] = {"fire", "hit", "under", "pillar", "splash", "spires", "frost", "whirls", "blades", "strikes", "orbs", "blasts", "scrap", "dark", "needles", "beams"};
        static const struct { int id, ticks; } ELEMENT[TESTED] = {[4] = {8, 60}, {10, 60}, {11, 60}, {13, 60}, {14, 60}, {15, 60}, {16, 58}, {18, 60}, {17, 60}, {6, 54}, {62, 60}, {63, 60}};
        static const int HIT[4] = {18, 22, 26, 30};
        int peak[4];

        kind = j / 4, i = j % 4;
        last = i == 0 ? 0 : last;

        for (k = 0; k < 4; k++) {
            s_frame += 1000;
            set = native_effect_recipe(kind > 3 ? ELEMENT[kind].id : kind == 3 ? 3 : kind ? 2 : i < 2 ? 4 : 5, kind != 1 ? 5 : 2, 0, FIGHTER[i], CASES[k].critical, CASES[k].edge, &ticks);
            assert(set >= 0xF00 && set < 0x1000 && ticks == (kind > 3 ? ELEMENT[kind].ticks : kind == 3 ? 60 : kind ? HIT[i] : i < 2 ? 54 : 62));
            native_effect_ground(set, i < 2 ? 45 : 88, 0);
            if (argc > 2) {
                for (t = 0; t < 32; t++) {
                    char path[1000];

                    draw(set, (t * ticks + 31) / 32);
                    SDL_snprintf(path, sizeof path, "%s/%s%d_%s_%02d.png", argv[2], KIND[kind], i, CASES[k].name, t);
                    assert(SDL_SavePNG((SDL_Surface *)s_drawn, path));
                }
            }
            draw(set, kind == 1 || kind == 2 ? 6 : ticks / 3);
            memcpy(keep[k], s_drawn->pixels, sizeof keep[k]);
            peak[k] = most(set, ticks);
            assert(peak[k] > 200);
            assert(draw(set, ticks - 1) < peak[k] / (kind > 3 ? 2 : 3) && draw(set, 4095) < peak[k] / 3); /* spent by its end */
            for (t = 0; t < ticks; t += 2) {
                t0 = SDL_GetTicksNS();
                draw(set, t);
                worst[kind] = SDL_max(worst[kind], SDL_GetTicksNS() - t0);
            }
        }
        assert(memcmp(keep[0], keep[1], sizeof keep[0]) && memcmp(keep[0], keep[2], sizeof keep[0]) && memcmp(keep[0], keep[3], sizeof keep[0]));
        assert(peak[2] > peak[0] && peak[3] < peak[0]);
        assert(peak[0] > last); /* each stage over the one before */
        last = peak[0];
    }
    /* the advantage's column stands on the ground, as far down as it is */
    for (i = 30; i <= 90; i += 30) {
        s_frame += 1000;
        set = native_effect_recipe(5, 0, 0, 5, 0, 1, &ticks);
        native_effect_ground(set, i, 0);
        draw(set, 14);
        for (t = s_drawn->h / 2 + (i - 6) * 2, n = 0; t < s_drawn->h / 2 + (i + 2) * 2; t++) {
            for (k = s_drawn->w / 2 - 40; k < s_drawn->w / 2 + 40; k++) {
                n += ((const Uint32 *)((const Uint8 *)s_drawn->pixels + t * s_drawn->pitch))[k] != 0;
            }
        }
        assert(n > 400);
    }
    /* the same picture isn't made twice */
    s_frame += 1000;
    set = native_effect_recipe(5, 0, 0, 0, 0, 0, &ticks); /* a fighter with no level: the effect's own stage */
    draw(set, 20);
    i = s_updates;
    draw(set, 20);
    assert(s_updates == i);
    /* hits in a row: smaller; and more at once than there is room for don't crash */
    last = most(set, ticks);
    s_frame += 10;
    assert(most(native_effect_recipe(5, 0, 0, 0, 0, 0, &ticks), ticks) < last);
    /* the hit that starts with it doesn't make it one of a row; three hits are, and shorter */
    s_frame += 1000;
    native_effect_recipe(2, 5, 0, 0, 0, 0, &ticks);
    assert(ticks == 22 && most(native_effect_recipe(5, 0, 0, 0, 0, 0, &ticks), ticks) > last * 9 / 10);
    s_frame += 20;
    native_effect_recipe(2, 5, 0, 0, 0, 0, &ticks);
    assert(ticks == 14);
    for (i = 0; i < 20; i++) {
        draw(native_effect_recipe(i & 1 ? 5 : 2, 5, 0, 213, 1, 1, &ticks), i * 3);
    }
    check_tints();
    check_states(argc > 2 ? argv[2] : NULL);
    printf("ok: the costliest picture of each, ms: fire %.1f, hit %.1f and %.1f, pillars %.1f\n", (double)worst[0] / 1e6, (double)worst[1] / 1e6, (double)worst[2] / 1e6, (double)worst[3] / 1e6);
    printf("    the other elements':");
    for (i = 4; i < TESTED; i++) {
        printf(" %.1f", (double)worst[i] / 1e6);
    }
    printf("\n");
    return 0;
}
