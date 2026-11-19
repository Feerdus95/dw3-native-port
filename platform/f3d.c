/* The field's 3D Agumon (field_model3d, native.h): its battle model's texture is kept here, in a copy of
   the port's own, never in the game's VRAM: while the model loads (g_f3d_capture) gpu.c's LoadImage hands
   the TIM to f3d_load. The model's polygons carry bit 15 of their tpage (g_f3d_tag, model_mesh.c);
   gpu_draw.c gives them to f3d_add instead of drawing them from VRAM, and they go to the graphics card
   as props textured with an image of the page and CLUT they name, in the ordering table's order */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "renderer.h"

int g_f3d_tag, g_f3d_capture;

static uint16_t *s_sh; /* the copy of VRAM the model's images went to */
static unsigned s_gen = 1; /* bumped by each load: the pages are looked at again */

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

/* A texture page seen through a CLUT, as the RGBA image it makes (colour 0 is clear). The card's texture
   is made once per image, so a page whose texels did not change keeps its own */
#define PAGES 32 /* the model's CLUT rows (4 a row) each make one */
static struct {
    int tp, clut;
    uint32_t hash;
    unsigned gen;
    SDL_Surface *img;
    unsigned tex;
} s_pg[PAGES];

static uint32_t page_hash(int x0, int y0, int w, int cx, int cy, int cn) {
    uint32_t h = 2166136261u;
    int i, j;

    for (j = 0; j < 256; j++) {
        for (i = 0; i < w; i++) {
            h = (h ^ s_sh[(y0 + j) * VRAM_W + x0 + i]) * 16777619u;
        }
    }
    for (i = 0; i < cn; i++) {
        h = (h ^ s_sh[cy * VRAM_W + cx + i]) * 16777619u;
    }
    return h;
}

static int page_for(int tp, int clut) {
    int mode = tp >> 7 & 3, x0 = (tp & 15) * 64, y0 = (tp >> 4 & 1) * 256, cx = (clut & 63) * 16, cy = clut >> 6;
    int w = mode == 0 ? 64 : 128, cn = mode == 0 ? 16 : 256, i, j, free_slot = -1;
    uint32_t h;
    uint32_t *out;

    if (s_sh == NULL || mode > 1 || x0 + w > VRAM_W || cx + cn > VRAM_W) {
        return -1;
    }
    h = page_hash(x0, y0, w, cx, cy, cn);
    for (i = 0; i < PAGES; i++) {
        if (s_pg[i].img == NULL) {
            free_slot = free_slot < 0 ? i : free_slot;
        } else if (s_pg[i].tp == (tp & 0x9F) && s_pg[i].clut == clut && s_pg[i].hash == h) {
            return i;
        }
    }
    if (free_slot < 0) { /* more pages than the model has: the first goes (its texture stays on the card) */
        free_slot = 0;
        SDL_DestroySurface(s_pg[0].img);
        s_pg[0].img = NULL;
    }
    i = free_slot;
    if ((s_pg[i].img = SDL_CreateSurface(256, 256, SDL_PIXELFORMAT_RGBA32)) == NULL) {
        return -1;
    }
    out = s_pg[i].img->pixels;
    for (j = 0; j < 256; j++) {
        int u;

        for (u = 0; u < 256; u++) {
            uint16_t px = s_sh[(y0 + j) * VRAM_W + x0 + (mode == 0 ? u >> 2 : u >> 1)];
            int idx = mode == 0 ? px >> ((u & 3) * 4) & 15 : px >> ((u & 1) * 8) & 255;
            uint16_t c = s_sh[cy * VRAM_W + cx + idx];

            out[j * 256 + u] = c == 0 ? 0 : (uint32_t)((c & 31) * 255 / 31) | (uint32_t)((c >> 5 & 31) * 255 / 31) << 8 | (uint32_t)((c >> 10 & 31) * 255 / 31) << 16 | 0xFF000000u;
        }
    }
    s_pg[i].tp = tp & 0x9F, s_pg[i].clut = clut, s_pg[i].hash = h, s_pg[i].tex = 0;
    if (SDL_getenv("DW3_F3D") != NULL) { /* a look at the page: f3d_<tpage>_<clut>.bmp */
        char name[64];

        SDL_snprintf(name, sizeof name, "f3d_%04x_%04x.bmp", tp, clut);
        SDL_SaveBMP(s_pg[i].img, name);
    }
    return i;
}

/* The polygons waiting, of one page, to go to the card together */
#define TRIS 1024
static PropVtx *s_v; /* malloc'd: a static one would push the game's memory past the GPU's 24-bit tags */
static int s_n, s_page = -1, s_clip[4], s_tp, s_clut;

int f3d_pending(void) {
    return s_n > 0;
}

static int by_far(const void *a, const void *b) { /* the triangles' mean depth, far first: without a depth buffer, a painter's order */
    const PropVtx *x = a, *y = b;
    float dx = x[0].z + x[1].z + x[2].z, dy = y[0].z + y[1].z + y[2].z;

    return dx < dy ? 1 : dx > dy ? -1 : 0;
}

void f3d_flush(void) {
    if (s_n > 0 && s_page >= 0 && s_pg[s_page].img != NULL) {
        qsort(s_v, (size_t)s_n, sizeof(PropVtx) * 3, by_far);
        gfx_props(s_pg[s_page].img, &s_pg[s_page].tex, s_v, s_n * 3, s_clip[0], s_clip[1], s_clip[2], s_clip[3], NULL);
    }
    s_n = 0;
}

/* A textured polygon of NV points (3 or 4): positions in VRAM pixels with their view depth, texels, colour
   (128 as the texture is) */
void f3d_add(int tp, int clut, int nv, const float *x, const float *y, const float *z, const uint8_t (*uv)[2], const uint8_t (*c)[3], const int *clip) {
    static const int T[2][3] = {{0, 1, 2}, {1, 2, 3}};
    int pg, t, k, a;

    if (s_n > 0 && (tp != s_tp || clut != s_clut)) { /* its page may be the one a new image takes the place of */
        f3d_flush();
    }
    s_tp = tp, s_clut = clut;
    pg = page_for(tp, clut);
    if (pg < 0 || (s_v == NULL && (s_v = malloc(TRIS * 3 * sizeof *s_v)) == NULL)) {
        return;
    }
    if (s_n > 0 && (pg != s_page || memcmp(clip, s_clip, sizeof s_clip) != 0 || s_n >= TRIS - 2)) {
        f3d_flush();
    }
    s_page = pg;
    if (SDL_getenv("DW3_F3D") != NULL) { /* the first polygons seen: page, CLUT, texels, colours, depth */
        static FILE *log;
        static int n;

        if (log == NULL) {
            log = fopen("f3d_log.txt", "w");
        }
        if (log != NULL && n++ < 400) {
            fprintf(log, "tp %04x clut %04x nv %d", tp, clut, nv);
            for (k = 0; k < nv; k++) {
                fprintf(log, " | uv %d,%d c %d,%d,%d z %.0f xy %.1f,%.1f", uv[k][0], uv[k][1], c[k][0], c[k][1], c[k][2], z[k], x[k], y[k]);
            }
            fprintf(log, "\n");
            fflush(log);
        }
    }
    memcpy(s_clip, clip, sizeof s_clip);
    for (t = 0; t < (nv == 4 ? 2 : 1); t++) {
        for (k = 0; k < 3; k++) {
            PropVtx *v = &s_v[s_n * 3 + k];

            a = T[t][k];
            v->x = x[a], v->y = y[a], v->z = z[a] > 0 ? z[a] : 1.0f;
            v->u = uv[a][0] / 256.0f, v->v = uv[a][1] / 256.0f;
            v->r = (uint8_t)SDL_min(255, c[a][0] * 2), v->g = (uint8_t)SDL_min(255, c[a][1] * 2), v->b = (uint8_t)SDL_min(255, c[a][2] * 2);
            v->a = 255;
        }
        s_n++;
    }
}
