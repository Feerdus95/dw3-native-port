/* Widescreen field: the map streamer's tiles past the VRAM's 12 (the 16:9 view meets 5 columns by 3 rows). The patched
   stream.c hands their 8 bpp image and CLUT here instead of loading them, and draws their sprites as NATIVE_PRIM_TILE,
   which gpu_draw.c sends back to be drawn from this atlas */
#include <SDL3/SDL.h>
#include "platform.h"
#include "renderer.h"
#include "../include/native.h"

#define SLOTS 3
#define W 256
#define H 128

/* ponytail: not in a save state (a loaded one shows these slots' last tiles until the map streams them again) */
static uint32_t (*s_px)[W]; /* allocated at the first tile: the exe's statics must stay under 16 MB */
static SDL_Surface *s_img;
static unsigned s_tex;
static int s_dirty;

/* A tile's TIM: its CLUT and its image (w in halfwords) */
void native_field_tile_load(int slot, const unsigned short *clut, const unsigned char *pix, int w, int h) {
    int x, y;

    if (slot < 0 || slot >= SLOTS || clut == NULL || pix == NULL ||
        (s_px == NULL && (s_px = SDL_calloc(SLOTS * H, sizeof *s_px)) == NULL)) {
        return;
    }
    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            unsigned c = x < w * 2 && y < h ? clut[pix[y * w * 2 + x]] : 0;
            unsigned r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;

            s_px[slot * H + y][x] = c == 0 ? 0 : 0xFF000000u | (b << 3 | b >> 2) << 16 | (g << 3 | g >> 2) << 8 | (r << 3 | r >> 2);
        }
    }
    s_dirty = 1;
}

/* A sprite of SLOT's image (u, v, w, h) to (x0, y0)-(x1, y1), modulated by RGB (128: as it is) */
void field_tile_draw(unsigned rgb, int slot, float x0, float y0, float x1, float y1, int u, int v, float w, float h, int cx1,
                     int cy1, int cx2, int cy2) {
    static const int CX[6] = {0, 1, 0, 1, 1, 0}, CY[6] = {0, 0, 1, 0, 1, 1};
    int i;
    PropVtx q[6];

    if (slot < 0 || slot >= SLOTS || s_px == NULL ||
        (s_img == NULL && (s_img = SDL_CreateSurfaceFrom(W, SLOTS * H, SDL_PIXELFORMAT_RGBA32, s_px, W * 4)) == NULL)) {
        return;
    }
    for (i = 0; i < 6; i++) {
        q[i].x = CX[i] ? x1 : x0, q[i].y = CY[i] ? y1 : y0;
        q[i].z = PROP_FLAT_Z; /* the props' shader multiplies by it: 0 draws nothing; far, so that the field's 3D models go over */
        q[i].u = (u + CX[i] * w) / W, q[i].v = (slot * H + v + CY[i] * h) / (SLOTS * H);
        q[i].r = (uint8_t)rgb, q[i].g = (uint8_t)(rgb >> 8), q[i].b = (uint8_t)(rgb >> 16), q[i].a = 255;
    }
    if (gfx_props_pixel(s_img, &s_tex, s_dirty, q, 6, cx1, cy1, cx2, cy2)) {
        s_dirty = 0;
    }
}
