/* The light of the attacks on the Digimon (attack_lights): a few lamps in the stage, each with its colour, how far it gets and how big it is, that
   the models' pixels add to the game's three lights (scene_shader.c's lamps). Two kinds of things give it, and what each gives is taken
   from its own pixels, so that it grows and goes out with them:
     a 2D effect     the recipe's picture, or the folder's image, that is being shown (native_effect_light, sprite_effect.c's patch);
                     one of the game's own, by its technique's element;
     a 3D one        the parts of an effect's model that add to what is behind them, by their palettes (lamp_model, from native_scene_mesh).
   What is only matter (rock, leaves, water, poison) gives none: GLOWS in fxrecipe.c for the recipes, ELEMENT here for the others.
   A lamp whose source stops goes out in a few frames. They are kept from a frame to the next, so that display_fps finds where each was */
#include <math.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "scene.h"
#include "../include/native.h"

int g_attack_lights = 1;

#define FULL 300.0f  /* a lamp's brightest: 128 is the texture's own colour */
#define CLOSE 0.55f  /* how much is left of one a frame after its source stopped */

typedef struct {
    const void *id; /* whose it is; NULL: a model's */
    float at[3], reach, rgb[3], size, was[4]; /* was: where it was in the last frame, and how bright by what it is now */
    int fresh, on;
} Lamp;
static Lamp s_lamp[SL_LAMPS];

static float most(const float c[3]) {
    return SDL_max(c[0], SDL_max(c[1], c[2]));
}

void lamps_reset(void) {
    memset(s_lamp, 0, sizeof s_lamp);
}

/* A frame begins: what nothing lights again in it goes out */
void lamps_begin(void) {
    int i, k;

    for (i = 0; i < SL_LAMPS; i++) {
        Lamp *l = &s_lamp[i];

        if (!l->on) {
            continue;
        }
        memcpy(l->was, l->at, sizeof l->at);
        l->was[3] = 1 / CLOSE;
        for (k = 0; k < 3; k++) {
            l->rgb[k] *= CLOSE;
        }
        l->fresh = 0, l->on = g_attack_lights && most(l->rgb) > 3;
    }
}

/* The one of ID, or of a model's near AT; else a free one, or the dimmest of those going out */
static Lamp *take(const void *id, const float at[3], float size) {
    Lamp *best = NULL;
    float near = 0;
    int i;

    for (i = 0; i < SL_LAMPS; i++) {
        Lamp *l = &s_lamp[i];
        float x = l->at[0] - at[0], y = l->at[1] - at[1], z = l->at[2] - at[2], d = sqrtf(x * x + y * y + z * z);

        if (!l->on || l->id != id || (id == NULL && d > (l->fresh ? size + l->size : 1500))) {
            continue;
        }
        d -= l->fresh ? 1e6f : 0;
        if (best == NULL || d < near) {
            best = l, near = d;
        }
    }
    for (i = 0; best == NULL && i < SL_LAMPS; i++) {
        best = !s_lamp[i].on ? &s_lamp[i] : NULL;
    }
    for (i = 0; best == NULL && i < SL_LAMPS; i++) {
        best = !s_lamp[i].fresh ? &s_lamp[i] : NULL;
    }
    if (best != NULL && (!best->on || best->id != id)) {
        memset(best, 0, sizeof *best);
        best->id = id, best->on = 1;
        memcpy(best->was, at, sizeof best->at);
    }
    return best;
}

/* RGB: its colour, 1 the brightest */
static void put(const void *id, const float at[3], float size, const float rgb[3]) {
    Lamp *l = take(id, at, size);
    float before, u, hue[3];
    int k;

    if (l == NULL || most(rgb) <= 0) {
        return;
    }
    for (k = 0; k < 3; k++) { /* deeper: a white heart takes the colour out of a picture that still reads as a fire */
        hue[k] = powf(rgb[k] / most(rgb), 1.7f) * most(rgb) * FULL;
    }
    before = most(l->rgb) * l->was[3];
    u = l->fresh ? size / (size + l->size) : 1; /* another part of the same model */
    for (k = 0; k < 3; k++) {
        l->at[k] += (at[k] - l->at[k]) * u;
        l->rgb[k] = l->fresh ? SDL_max(l->rgb[k], hue[k]) : hue[k];
    }
    l->size = l->fresh ? SDL_max(l->size, size) : size;
    l->reach = SDL_clamp(l->size * 6, 900.0f, 5000.0f);
    l->was[3] = SDL_min(before / most(l->rgb), 2.0f);
    l->fresh = 1;
}

/* A part of an effect's model that adds to what is behind it: its middle in the world, how big it is, and its palettes' colour */
void lamp_model(const float at[3], float size, const float rgb[3]) {
    float k = SDL_min(size / 250, 1.0f), c[3] = {rgb[0] * k, rgb[1] * k, rgb[2] * k};

    if (g_attack_lights) {
        put(NULL, at, SDL_clamp(size, 60.0f, 900.0f), c);
    }
}

/* The colour that N colours of VRAM from (X, Y) shine with, the brightest counting the most; how many there were */
void lamp_palette(int x, int y, int n, float sum[4]) {
    int i;

    for (i = 0; i < n && g_vram != NULL; i++) {
        const int p = g_vram[(y & 511) * 1024 + ((x + i) & 1023)];
        const float c[3] = {(float)(p & 31) / 31, (float)(p >> 5 & 31) / 31, (float)(p >> 10 & 31) / 31}, w = most(c);

        if (p & 0x7FFF) {
            sum[0] += c[0] * w, sum[1] += c[1] * w, sum[2] += c[2] * w, sum[3] += w;
        }
    }
}

/* What a picture of RGBA gives: {r, g, b: 1 the brightest, its middle in parts of its sides, and how wide the bright of it is, in parts of its height} */
void lamp_picture(const SDL_Surface *s, float out[6]) {
    float sum[3] = {0}, mx = 0, my = 0, all = 0;
    int x, y, k;

    memset(out, 0, 6 * sizeof *out);
    for (y = 2; s != NULL && y < s->h; y += 4) {
        const Uint8 *p = (const Uint8 *)s->pixels + y * s->pitch;

        for (x = 2; x < s->w; x += 4) {
            const Uint8 *q = p + 4 * x;
            const int m = SDL_max(q[0], SDL_max(q[1], q[2]));
            const float w = (float)(q[3] * m * m) / (255.0f * 255 * 255);

            if (w > 0) {
                all += w, mx += w * (float)x, my += w * (float)y;
                for (k = 0; k < 3; k++) {
                    sum[k] += w * (float)q[k];
                }
            }
        }
    }
    if (all > 0) {
        const float top = most(sum);

        for (k = 0; k < 3; k++) {
            out[k] = sum[k] / top;
        }
        out[3] = mx / all / (float)s->w, out[4] = my / all / (float)s->h;
        out[5] = sqrtf(all * 16 / 3.1416f) / (float)s->h;
    }
}

/* The elements that shine, by TechData.element, and how much (the game's own sprites, and the folders' images) */
static const float ELEMENT[12][4] = {
    {0}, {0}, {1, 0.5f, 0.15f, 1}, {0}, {0.6f, 0.85f, 1, 0.35f}, {0}, {0.6f, 0.8f, 1, 1}, {1, 0.6f, 0.25f, 0.8f}, {0.65f, 0.3f, 1, 0.7f}, {0}, {1, 0.95f, 0.7f, 1}, {0},
};
static const float WHITE[4] = {1, 0.95f, 0.8f, 0.6f}; /* the hit's */

/* A 2D effect of a fight is at (SX, SY) of the screen, as deep as the point AT of the world. SET and TICK: what it is drawn from, -1 the game's sprites */
void native_effect_light(const void *id, int effect, int set, int tick, int element, int sx, int sy, const int at[3]) {
    const float *of = element > 1 && element < 12 && ELEMENT[element][3] > 0 ? ELEMENT[element] : effect == 2 ? WHITE : NULL;
    float v[SV_ROWS][4], g[6], e[3], p[3], rgb[3], z, size, k;
    int i, own = 0; /* the picture's own colour; it says by itself whether it shines */

    if (!g_attack_lights || !scene_on()) {
        return;
    }
    g[0] = g[1] = g[2] = 1, g[3] = g[4] = 0, g[5] = 36;
    if (set >= 0 && (own = native_effect_glow(set, tick, g)) == 0) {
        return;
    }
    if (own != 1 && (of == NULL || (set < 0 && effect >= 1000))) { /* (from 1000 on they are a charge's dressing, of no colour of its technique's) */
        return;
    }
    k = own == 1 ? 1 : of[3];
    for (i = 0; i < 3; i++) {
        rgb[i] = (own ? g[i] : of[i]) * k * SDL_min(g[5] / 36, 1.0f);
    }
    gte_scene_view(v);
    z = v[2][0] * (float)at[0] + v[2][1] * (float)at[1] + v[2][2] * (float)at[2] + v[2][3];
    if (z < 64 || v[SV_PROJ][0] <= 0) {
        return;
    }
    size = g[5] * z / v[SV_PROJ][0];
    e[0] = ((float)sx + g[3] * v[SV_PROJ][3] - v[SV_PROJ][1]) * z / (v[SV_PROJ][0] * v[SV_PROJ][3]), e[1] = ((float)sy + g[4] - v[SV_PROJ][2]) * z / v[SV_PROJ][0];
    e[2] = SDL_max(z - 350 - size * 0.5f, 64.0f); /* before the body it is over, not in it */
    for (i = 0; i < 3; i++) {
        e[i] -= v[i][3];
    }
    for (i = 0; i < 3; i++) { /* (the camera's rows are a turn: its inverse is its columns) */
        p[i] = v[0][i] * e[0] + v[1][i] * e[1] + v[2][i] * e[2];
    }
    put(id, p, SDL_clamp(size, 60.0f, 900.0f), rgb);
}

/* The frame's: {how many}, then of each {x, y, z, reach}, {r, g, b, size}, {where it was, how bright} */
int lamps_rows(float (*row)[4]) {
    int i, n = 0;

    for (i = 0; i < SL_LAMPS; i++) {
        const Lamp *l = &s_lamp[i];

        if (l->on && g_attack_lights) {
            float (*r)[4] = row + 1 + 3 * n++;

            memcpy(r[0], l->at, sizeof l->at), r[0][3] = SDL_max(l->reach, 1.0f);
            memcpy(r[1], l->rgb, sizeof l->rgb), r[1][3] = l->size;
            memcpy(r[2], l->was, sizeof l->was);
        }
    }
    row[0][0] = (float)n, row[0][1] = row[0][2] = row[0][3] = 0;
    return n;
}
