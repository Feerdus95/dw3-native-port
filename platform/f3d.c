/* The field's 3D Agumon (field_model3d, native.h): its battle model's texture is kept here, in a copy of
   the port's own, never in the game's VRAM: while the model loads (g_f3d_capture) gpu.c's LoadImage hands
   the TIM to f3d_load. The model's polygons carry bit 15 of their tpage (g_f3d_tag, model_mesh.c);
   gpu_draw.c gives them to f3d_add instead of drawing them from VRAM, and they go to the graphics card
   in one draw, as props textured with an atlas of the pages and CLUTs they name, in the ordering table's order */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "renderer.h"

int g_f3d_tag, g_f3d_capture;

static uint16_t *s_sh; /* the copy of VRAM the model's images went to */
#define TRIS 8192
static PropVtx *s_v; /* malloc'd: a static one would push the game's memory past the GPU's 24-bit tags */
static int s_n, s_clip[4];
static unsigned s_gen = 1; /* bumped by each load: the atlas is made again */

void f3d_load(const RECT *r, const uint16_t *src) {
    int y;

    if (s_sh == NULL && (s_sh = calloc(VRAM_W * VRAM_H, 2)) == NULL) {
        return;
    }
    for (y = 0; y < r->h && r->y + y < VRAM_H; y++) {
        memcpy(&s_sh[(r->y + y) * VRAM_W + r->x], src + y * r->w, (size_t)r->w * 2);
    }
    s_gen++;
}

/* The atlas: a 256 x 256 image of each page seen through each CLUT in use, stacked, so that the whole model is
   one draw. The card's texture is made once per image: a CLUT that turns up later makes a new image */
#define SLOTS 8
static struct {
    int tp[SLOTS], clut[SLOTS], n;
    unsigned gen;
    SDL_Surface *img;
    unsigned tex;
} s_at;

static void decode(int slot, int tp, int clut) {
    int mode = tp >> 7 & 3, x0 = (tp & 15) * 64, y0 = (tp >> 4 & 1) * 256, cx = (clut & 63) * 16, cy = clut >> 6;
    uint32_t *out = (uint32_t *)s_at.img->pixels + slot * 256 * 256;
    int j, u;

    for (j = 0; j < 256; j++) {
        for (u = 0; u < 256; u++) {
            uint16_t px = s_sh[(y0 + j) * VRAM_W + x0 + (mode == 0 ? u >> 2 : u >> 1)];
            int idx = mode == 0 ? px >> ((u & 3) * 4) & 15 : px >> ((u & 1) * 8) & 255;
            uint16_t c = s_sh[cy * VRAM_W + cx + idx];

            out[j * 256 + u] = c == 0 ? 0 : (uint32_t)((c & 31) * 255 / 31) | (uint32_t)((c >> 5 & 31) * 255 / 31) << 8 | (uint32_t)((c >> 10 & 31) * 255 / 31) << 16 | 0xFF000000u;
        }
    }
}

void f3d_flush(void);

static int slot_for(int tp, int clut) {
    int mode = tp >> 7 & 3, x0 = (tp & 15) * 64, cx = (clut & 63) * 16, i;
    int w = mode == 0 ? 64 : 128, cn = mode == 0 ? 16 : 256;

    if (s_sh == NULL || mode > 1 || x0 + w > VRAM_W || cx + cn > VRAM_W) {
        return -1;
    }
    if (s_at.img != NULL && s_at.gen != s_gen) { /* a new load: what was seen is stale */
        f3d_flush();
        SDL_DestroySurface(s_at.img);
        s_at.img = NULL, s_at.n = 0;
    }
    for (i = 0; i < s_at.n; i++) {
        if (s_at.tp[i] == (tp & 0x9F) && s_at.clut[i] == clut) {
            return i;
        }
    }
    if (s_at.n >= SLOTS) {
        return -1;
    }
    if (s_at.img == NULL || s_at.tex != 0) { /* a new image: the old one's texture is on the card already */
        f3d_flush();
        SDL_Surface *img = SDL_CreateSurface(256, 256 * SLOTS, SDL_PIXELFORMAT_RGBA32);

        if (img == NULL) {
            return -1;
        }
        if (s_at.img != NULL) {
            memcpy(img->pixels, s_at.img->pixels, (size_t)256 * 256 * 4 * s_at.n);
            SDL_DestroySurface(s_at.img);
        }
        s_at.img = img, s_at.tex = 0, s_at.gen = s_gen;
    }
    s_at.tp[s_at.n] = tp & 0x9F, s_at.clut[s_at.n] = clut;
    decode(s_at.n, tp, clut);
    return s_at.n++;
}

/* The polygons waiting to go together */

int f3d_pending(void) {
    return s_n > 0;
}

static int by_far(const void *a, const void *b) { /* the triangles' mean depth, far first: without a depth buffer, a painter's order */
    const PropVtx *x = a, *y = b;
    float dx = x[0].z + x[1].z + x[2].z, dy = y[0].z + y[1].z + y[2].z;

    return dx < dy ? 1 : dx > dy ? -1 : 0;
}

void f3d_flush(void) {
    if (s_n > 0 && s_at.img != NULL) {
        qsort(s_v, (size_t)s_n, sizeof(PropVtx) * 3, by_far);
        gfx_props(s_at.img, &s_at.tex, s_v, s_n * 3, s_clip[0], s_clip[1], s_clip[2], s_clip[3], NULL);
    }
    s_n = 0;
}

/* A textured polygon of NV points (3 or 4): positions in VRAM pixels with their view depth, texels, colour
   (128 as the texture is) */
void f3d_add(int tp, int clut, int nv, const float *x, const float *y, const float *z, const uint8_t (*uv)[2], const uint8_t (*c)[3], const int *clip) {
    static const int T[2][3] = {{0, 1, 2}, {1, 2, 3}};
    int slot, t, k, a;

    if (s_n > 0 && memcmp(clip, s_clip, sizeof s_clip) != 0) {
        f3d_flush();
    }
    slot = slot_for(tp, clut);
    if (slot < 0 || (s_v == NULL && (s_v = malloc(TRIS * 3 * sizeof *s_v)) == NULL)) {
        return;
    }
    if (s_n >= TRIS - 2) {
        f3d_flush();
    }
    memcpy(s_clip, clip, sizeof s_clip);
    for (t = 0; t < (nv == 4 ? 2 : 1); t++) {
        for (k = 0; k < 3; k++) {
            PropVtx *v = &s_v[s_n * 3 + k];

            a = T[t][k];
            v->x = x[a], v->y = y[a], v->z = z[a] > 0 ? z[a] : 1.0f;
            v->u = uv[a][0] / 256.0f, v->v = (slot * 256 + uv[a][1]) / (256.0f * SLOTS);
            v->r = (uint8_t)SDL_min(255, c[a][0] * 2), v->g = (uint8_t)SDL_min(255, c[a][1] * 2), v->b = (uint8_t)SDL_min(255, c[a][2] * 2);
            v->a = 255;
        }
        s_n++;
    }
}
