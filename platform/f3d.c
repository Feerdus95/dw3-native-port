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

static uint16_t *s_sh; /* the copy of VRAM the models' images went to */
#define TRIS 8192
static PropVtx *s_v; /* malloc'd: a static one would push the game's memory past the GPU's 24-bit tags */
static int s_n, s_clip[4], s_cur = -1; /* s_cur: the atlas the waiting polygons are textured from */
static int s_zclamp, s_ztot, s_dbg; /* the skin batch's measurement: vertices that came with no depth */
static int s_out_all, s_out_any, s_tri, s_batch, s_big; /* and: how many of its triangles fall outside the
                                                           clip rect they are given, and how small the
                                                           batches get - a skin's polygons should arrive as
                                                           one run, not as fragments of a few triangles */
static unsigned s_gen[16]; /* per page: bumped by each load into it, its atlas is made again */

/* a model's image went to (r->x, r->y): each model has a page of its own (the texPos the field gives it), so its atlas is its own */
void f3d_load(const RECT *r, const uint16_t *src) {
    int y;

    if (s_sh == NULL && (s_sh = calloc(VRAM_W * VRAM_H, 2)) == NULL) {
        return;
    }
    for (y = 0; y < r->h && r->y + y < VRAM_H; y++) {
        memcpy(&s_sh[(r->y + y) * VRAM_W + r->x], src + y * r->w, (size_t)r->w * 2);
    }
    s_gen[(r->x / 64) & 15]++;
}

/* The atlases: one per page, a 256 x 256 image of the page seen through each CLUT in use, stacked, so that a model is one draw.
   The card's texture is made once per image: a CLUT that turns up later makes a new image */
#define SLOTS 24
static struct {
    int tp[SLOTS], clut[SLOTS], n;
    unsigned gen;
    SDL_Surface *img;
    unsigned tex;
} s_at[16];

static void decode(int a, int slot, int tp, int clut) {
    int mode = tp >> 7 & 3, x0 = (tp & 15) * 64, y0 = (tp >> 4 & 1) * 256, cx = (clut & 63) * 16, cy = clut >> 6;
    uint32_t *out = (uint32_t *)s_at[a].img->pixels + slot * 256 * 256;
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

/* Hi-res skins (DWSK v2): a full-res atlas of the port's own, outside VRAM, addressed with 16-bit texels.
   The PSX 256-page path above is untouched; a v2 skin draws through f3d_add16 instead of GP0 packets. */
#define HIRES 4
static struct {
    int w, h;
    SDL_Surface *img;
    unsigned tex;
    int used;
} s_hi[HIRES];

void f3d_load_hires(int id, int w, int h, const uint32_t *rgba) {
    if (id < 0 || id >= HIRES || w <= 0 || h <= 0) {
        return;
    }
    f3d_flush();
    if (s_hi[id].img != NULL) {
        SDL_DestroySurface(s_hi[id].img);
        s_hi[id].img = NULL;
        s_hi[id].tex = 0;
    }
    s_hi[id].img = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (s_hi[id].img == NULL) {
        return;
    }
    memcpy(s_hi[id].img->pixels, rgba, (size_t)w * h * 4);
    s_hi[id].w = w;
    s_hi[id].h = h;
    s_hi[id].used = 1;
}

void f3d_add16(int id, int nv, const float *x, const float *y, const float *z, const uint16_t (*uv)[2], const uint8_t (*c)[3], const int *clip) {
    static const int T[2][3] = {{0, 1, 2}, {1, 2, 3}};
    int t, k;

    if (id < 0 || id >= HIRES || !s_hi[id].used || s_hi[id].img == NULL) {
        return;
    }
    if (s_n > 0 && (memcmp(clip, s_clip, sizeof s_clip) != 0 || s_cur != -(id + 1))) {
        f3d_flush();
    }
    if (s_v == NULL && (s_v = malloc(TRIS * 3 * sizeof *s_v)) == NULL) {
        return;
    }
    if (s_n >= TRIS - 2) {
        f3d_flush();
    }
    memcpy(s_clip, clip, sizeof s_clip);
    s_cur = -(id + 1);
    for (t = 0; t < (nv == 4 ? 2 : 1); t++) {
        for (k = 0; k < 3; k++) {
            PropVtx *v = &s_v[s_n * 3 + k];
            int a = T[t][k];

            v->x = x[a], v->y = y[a], v->z = z[a] > 0 ? z[a] : 1.0f;
            s_ztot++;
            s_zclamp += z[a] <= 0;
            v->u = uv[a][0] / (float)s_hi[id].w;
            v->v = uv[a][1] / (float)s_hi[id].h;
            v->r = (uint8_t)SDL_min(255, c[a][0] * 2);
            v->g = (uint8_t)SDL_min(255, c[a][1] * 2);
            v->b = (uint8_t)SDL_min(255, c[a][2] * 2);
            v->a = 255;
        }
        { /* is this triangle inside the clip rect it is handed? if the model's own polygons get another
             layer's rect, they are drawn and then thrown away by the scissor */
            int j;
            float mnx = x[0], mxx = x[0], mny = y[0], mxy = y[0];

            for (j = 1; j < nv; j++) {
                if (x[j] < mnx) mnx = x[j];
                if (x[j] > mxx) mxx = x[j];
                if (y[j] < mny) mny = y[j];
                if (y[j] > mxy) mxy = y[j];
            }
            s_tri++;
            if (mxx < clip[0] || mnx > clip[2] || mxy < clip[1] || mny > clip[3]) {
                s_out_all++; /* wholly outside the rect: the scissor discards it */
            } else if (mnx < clip[0] || mxx > clip[2] || mny < clip[1] || mxy > clip[3]) {
                s_out_any++; /* it crosses the rect: part of it is lost */
            }
        }
        s_n++;
    }
}

/* the blink: copy a rect of the hi-res atlas onto another (src frame -> dest), as the game does in VRAM */
void f3d_hires_stamp(int id, int sx, int sy, int dx, int dy, int w, int h) {
    int x, y;
    uint32_t *px;

    if (id < 0 || id >= HIRES || !s_hi[id].used || s_hi[id].img == NULL) {
        return;
    }
    px = (uint32_t *)s_hi[id].img->pixels;
    for (y = 0; y < h; y++) {
        int syy = sy + y, dyy = dy + y;

        if (syy < 0 || syy >= s_hi[id].h || dyy < 0 || dyy >= s_hi[id].h) {
            continue;
        }
        for (x = 0; x < w; x++) {
            int sxx = sx + x, dxx = dx + x;

            if (sxx < 0 || sxx >= s_hi[id].w || dxx < 0 || dxx >= s_hi[id].w) {
                continue;
            }
            px[dyy * s_hi[id].w + dxx] = px[syy * s_hi[id].w + sxx];
        }
    }
    s_hi[id].tex = 0; /* the card's copy is stale: gfx_props remakes it next flush */
}

static int slot_for(int tp, int clut) {
    int mode = tp >> 7 & 3, x0 = (tp & 15) * 64, cx = (clut & 63) * 16, i, a = tp & 15;
    int w = mode == 0 ? 64 : 128, cn = mode == 0 ? 16 : 256;

    if (s_sh == NULL || mode > 1 || x0 + w > VRAM_W || cx + cn > VRAM_W) {
        return -1;
    }
    if (s_at[a].img != NULL && s_at[a].gen != s_gen[a]) { /* a new load: what was seen is stale */
        f3d_flush();
        SDL_DestroySurface(s_at[a].img);
        s_at[a].img = NULL, s_at[a].n = 0;
    }
    for (i = 0; i < s_at[a].n; i++) {
        if (s_at[a].tp[i] == (tp & 0x9F) && s_at[a].clut[i] == clut) {
            return i;
        }
    }
    if (s_at[a].n >= SLOTS) {
        return -1;
    }
    if (s_at[a].img == NULL || s_at[a].tex != 0) { /* a new image: the old one's texture is on the card already */
        f3d_flush();
        SDL_Surface *img = SDL_CreateSurface(256, 256 * SLOTS, SDL_PIXELFORMAT_RGBA32);

        if (img == NULL) {
            return -1;
        }
        if (s_at[a].img != NULL) {
            memcpy(img->pixels, s_at[a].img->pixels, (size_t)256 * 256 * 4 * s_at[a].n);
            SDL_DestroySurface(s_at[a].img);
        }
        s_at[a].img = img, s_at[a].tex = 0, s_at[a].gen = s_gen[a];
    }
    s_at[a].tp[s_at[a].n] = tp & 0x9F, s_at[a].clut[s_at[a].n] = clut;
    decode(a, s_at[a].n, tp, clut);
    return s_at[a].n++;
}

/* The polygons waiting to go together */

int f3d_pending(void) {
    return s_n > 0;
}

typedef struct { float z; int i; } Key;

static int by_far(const void *a, const void *b) { /* the triangles' mean depth, far first: without a depth buffer, a painter's order. Equal depths (a face over a coplanar copy of itself, as the eyes) keep the order they came in, the ordering table's, as qsort alone would pick one at random */
    const Key *x = a, *y = b;

    return x->z < y->z ? 1 : x->z > y->z ? -1 : x->i - y->i;
}

/* DW_F3D_DUMP=file: the triangles of each flush in drawing order (page, then x y z u v of each corner), for finding order glitches */
static void f3d_dump(void) {
    static FILE *fp;
    static int left = 4000, tried;
    int i, k;

    if (!tried) {
        const char *p = getenv("DW_F3D_DUMP");

        tried = 1, fp = p != NULL ? fopen(p, "w") : NULL;
    }
    if (fp == NULL || left-- <= 0) {
        return;
    }
    fprintf(fp, "F %d %d\n", s_cur, s_n);
    for (i = 0; i < s_n; i++) {
        for (k = 0; k < 3; k++) {
            const PropVtx *v = &s_v[i * 3 + k];

            fprintf(fp, "%.2f %.2f %.2f %.4f %.4f ", v->x, v->y, v->z, v->u, v->v);
        }
        fputc('\n', fp);
    }
    fflush(fp);
}

void f3d_flush(void) {
    static Key *key;
    static PropVtx *tmp;
    int i;

    SDL_Surface *img = s_cur >= 0 ? (s_at[s_cur].img) : (s_cur < 0 ? s_hi[-s_cur - 1].img : NULL);
    unsigned *tex = s_cur >= 0 ? &s_at[s_cur].tex : (s_cur < 0 ? &s_hi[-s_cur - 1].tex : NULL);

    if (s_n > 0 && img != NULL) {
        if (s_cur < 0) { /* a hi-res skin's atlas is a pixel texture: point sampling, no mip chain
                            (gl/images.c's gl_tex_pixel). Made here rather than in props, which builds
                            every port image with linear filtering and mipmaps. */
            static int logged;

            if (!logged) {
                logged = 1;
                nativeBattleLog("F3D hires pixel path: atlas %dx%d sampled nearest, no mip chain\n",
                                img->w, img->h);
            }
            gfx_tex_pixel(img, tex);
        }
        if (key == NULL) {
            key = malloc(TRIS * sizeof *key), tmp = malloc(TRIS * 3 * sizeof *tmp);
        }
        if (key != NULL && tmp != NULL) {
            for (i = 0; i < s_n; i++) {
                key[i].z = s_v[i * 3].z + s_v[i * 3 + 1].z + s_v[i * 3 + 2].z, key[i].i = i;
            }
            if (s_cur >= 0) { /* a field card's run: the game queued these without a per-polygon depth to
                                 trust, so the painter's order has to be made here, by mean vertex depth */
                qsort(key, (size_t)s_n, sizeof *key, by_far);
                for (i = 0; i < s_n; i++) {
                    memcpy(&tmp[i * 3], &s_v[key[i].i * 3], sizeof(PropVtx) * 3);
                }
                memcpy(s_v, tmp, (size_t)s_n * sizeof(PropVtx) * 3);
            }
            /* a hi-res skin's run keeps the order it arrived in. The ordering table already placed every
               polygon where the game's own path would rasterize it; re-sorting by the mean depth of the
               three vertices swaps armour plates with the body they belong behind, and that is what made
               the model read as broken geometry and wrong surfaces while every position stayed put. */
        }
        if (s_cur < 0) {
            s_batch++;
            if (s_n > s_big) {
                s_big = s_n;
            }
            if ((s_dbg++ % 60) == 0) {
                nativeBattleLog("F3D batch tris=%d big=%d runs=%d outside=%d/%d cross=%d zclamp=%d/%d "
                                "clip=%d,%d,%d,%d\n", s_tri, s_big, s_batch, s_out_all, s_tri, s_out_any,
                                s_zclamp, s_ztot, s_clip[0], s_clip[1], s_clip[2], s_clip[3]);
                s_zclamp = s_ztot = s_tri = s_out_all = s_out_any = s_batch = s_big = 0;
            }
        }
        f3d_dump();
        gfx_props(img, tex, s_v, s_n * 3, s_clip[0], s_clip[1], s_clip[2], s_clip[3], NULL);
    }
    s_n = 0;
}

/* A textured polygon of NV points (3 or 4): positions in VRAM pixels with their view depth, texels, colour
   (128 as the texture is) */
void f3d_add(int tp, int clut, int nv, const float *x, const float *y, const float *z, const uint8_t (*uv)[2], const uint8_t (*c)[3], const int *clip) {
    static const int T[2][3] = {{0, 1, 2}, {1, 2, 3}};
    int slot, t, k, a;

    if (s_n > 0 && (memcmp(clip, s_clip, sizeof s_clip) != 0 || s_cur != (tp & 15))) { /* another clip, or another model's atlas */
        f3d_flush();
    }
    slot = slot_for(tp, clut);
    s_cur = tp & 15;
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
