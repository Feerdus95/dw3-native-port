/* The impacts made by recipe (platform/fxrecipe.c) with the shipped pieces and recipes, beside the exe as run_tests.py puts them: which
   effects have one, that each case draws, differs and ends, and what a picture costs. With a folder, the pictures of every case go there:
     test_fxrecipe.exe --dump DIR      (DIR/<stage>_<case>_<picture>.png) */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"

int native_effect_recipe(int effect, int with, int fighter, int critical, int edge, int *ticks);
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
        assert(p[i] == 0 || p[i] >> 24 >= 100); /* drawn or not; the smoke is see-through */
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

int main(int argc, char **argv) {
    static const int FIGHTER[4] = {3, 5, 12, 213}; /* Agumon, Greymon, MetalGreymon, WarGreymon */
    static const struct { const char *name; int critical, edge; } CASES[4] = {{"normal", 0, 0}, {"critical", 1, 0}, {"good", 0, 1}, {"bad", 0, -1}};
    static Uint32 keep[4][800 * 576];
    int ticks = 0, set, i, j, k, t, n, last = 0, kind;
    Uint64 t0, worst[TESTED] = {0};

    assert(native_effect_recipe(5, 0, 5, 0, 0, &ticks) == -1); /* off */
    assert(native_recipe_warm() == 1);                         /* and nothing to read ahead */
    g_effect_recipes = 1;
    assert(native_recipe_warm() == 0); /* read ahead of the first impact: the files, then a run's picture a vsync */
    for (i = 0; i < 8 && !native_recipe_warm(); i++) {
    }
    assert(i < 8 && native_recipe_warm() == 1);
    assert(native_effect_recipe(12, 0, 5, 0, 0, &ticks) == -1 && native_effect_recipe(-1, 0, 5, 0, 0, &ticks) == -1); /* no recipe: the game's */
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
            set = native_effect_recipe(kind > 3 ? ELEMENT[kind].id : kind == 3 ? 3 : kind ? 2 : i < 2 ? 4 : 5, kind != 1 ? 5 : 2, FIGHTER[i], CASES[k].critical, CASES[k].edge, &ticks);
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
        set = native_effect_recipe(5, 0, 5, 0, 1, &ticks);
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
    set = native_effect_recipe(5, 0, 0, 0, 0, &ticks); /* a fighter with no level: the effect's own stage */
    draw(set, 20);
    i = s_updates;
    draw(set, 20);
    assert(s_updates == i);
    /* hits in a row: smaller; and more at once than there is room for don't crash */
    last = most(set, ticks);
    s_frame += 10;
    assert(most(native_effect_recipe(5, 0, 0, 0, 0, &ticks), ticks) < last);
    /* the hit that starts with it doesn't make it one of a row; three hits are, and shorter */
    s_frame += 1000;
    native_effect_recipe(2, 5, 0, 0, 0, &ticks);
    assert(ticks == 22 && most(native_effect_recipe(5, 0, 0, 0, 0, &ticks), ticks) > last * 9 / 10);
    s_frame += 20;
    native_effect_recipe(2, 5, 0, 0, 0, &ticks);
    assert(ticks == 14);
    for (i = 0; i < 20; i++) {
        draw(native_effect_recipe(i & 1 ? 5 : 2, 5, 213, 1, 1, &ticks), i * 3);
    }
    printf("ok: the costliest picture of each, ms: fire %.1f, hit %.1f and %.1f, pillars %.1f\n", (double)worst[0] / 1e6, (double)worst[1] / 1e6, (double)worst[2] / 1e6, (double)worst[3] / 1e6);
    printf("    the other elements':");
    for (i = 4; i < TESTED; i++) {
        printf(" %.1f", (double)worst[i] / 1e6);
    }
    printf("\n");
    return 0;
}
