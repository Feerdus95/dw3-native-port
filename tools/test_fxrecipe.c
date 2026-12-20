/* The impacts made by recipe (platform/fxrecipe.c) with the shipped pieces and recipes, beside the exe as run_tests.py puts them: which
   effects have one, that each case draws, differs and ends, and what a picture costs. With a folder, the pictures of every case go there:
     test_fxrecipe.exe --dump DIR      (DIR/<stage>_<case>_<picture>.png) */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"

int native_effect_recipe(int effect, int fighter, int critical, int edge, int *ticks);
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
        assert(p[i] == 0 || p[i] >> 24 == 255 || p[i] >> 24 == 112); /* drawn or not; the smoke is see-through */
        n += p[i] != 0;
    }
    return n;
}

static int draw(int set, int tick) {
    s_drawn = NULL;
    assert(native_recipe_draw(set, tick, 160, 120, 1, 0, 0, 319, 239) && s_drawn != NULL);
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

int main(int argc, char **argv) {
    static const int FIGHTER[4] = {3, 5, 12, 213}; /* Agumon, Greymon, MetalGreymon, WarGreymon */
    static const struct { const char *name; int critical, edge; } CASES[4] = {{"normal", 0, 0}, {"critical", 1, 0}, {"good", 0, 1}, {"bad", 0, -1}};
    static Uint32 keep[4][800 * 576];
    int ticks = 0, set, i, k, t, last = 0;
    Uint64 t0, worst = 0;

    assert(native_effect_recipe(5, 5, 0, 0, &ticks) == -1); /* off */
    g_effect_recipes = 1;
    assert(native_effect_recipe(2, 5, 0, 0, &ticks) == -1 && native_effect_recipe(-1, 5, 0, 0, &ticks) == -1); /* no recipe: the game's */
    assert(!native_recipe_draw(3, 0, 0, 0, 1, 0, 0, 1, 1)); /* a set of PNGs isn't one */
    for (i = 0; i < 4; i++) {
        int peak[4];

        for (k = 0; k < 4; k++) {
            s_frame += 1000;
            set = native_effect_recipe(i < 2 ? 4 : 5, FIGHTER[i], CASES[k].critical, CASES[k].edge, &ticks);
            assert(set >= 0xF00 && set < 0x1000 && ticks == (i < 2 ? 54 : 62));
            if (argc > 2) {
                for (t = 0; t < 32; t++) {
                    char path[1000];

                    draw(set, (t * ticks + 31) / 32);
                    SDL_snprintf(path, sizeof path, "%s/%d_%s_%02d.png", argv[2], i, CASES[k].name, t);
                    assert(SDL_SavePNG((SDL_Surface *)s_drawn, path));
                }
            }
            draw(set, ticks / 3);
            memcpy(keep[k], s_drawn->pixels, sizeof keep[k]);
            peak[k] = most(set, ticks);
            assert(peak[k] > 200);
            assert(draw(set, ticks - 1) < peak[k] / 4 && draw(set, 4095) < peak[k] / 4); /* spent by its end */
            for (t = 0; t < ticks; t += 2) {
                t0 = SDL_GetTicksNS();
                draw(set, t);
                worst = SDL_max(worst, SDL_GetTicksNS() - t0);
            }
        }
        assert(memcmp(keep[0], keep[1], sizeof keep[0]) && memcmp(keep[0], keep[2], sizeof keep[0]) && memcmp(keep[0], keep[3], sizeof keep[0]));
        assert(peak[2] > peak[0] && peak[3] < peak[0]);
        assert(peak[0] > last); /* each stage over the one before */
        last = peak[0];
    }
    /* the same picture isn't made twice */
    s_frame += 1000;
    set = native_effect_recipe(5, 0, 0, 0, &ticks); /* a fighter with no level: the effect's own stage */
    draw(set, 20);
    i = s_updates;
    draw(set, 20);
    assert(s_updates == i);
    /* hits in a row: smaller; and more at once than there is room for don't crash */
    last = most(set, ticks);
    s_frame += 10;
    assert(most(native_effect_recipe(5, 0, 0, 0, &ticks), ticks) < last);
    for (i = 0; i < 20; i++) {
        draw(native_effect_recipe(5, 213, 1, 1, &ticks), i * 3);
    }
    printf("ok: the costliest picture %.1f ms\n", (double)worst / 1e6);
    return 0;
}
