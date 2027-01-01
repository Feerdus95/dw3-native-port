/* The software GPU's own (gpu_draw.c and the other gpu_*.c): its state, and what its files ask of each other */
#ifndef GPU_INT_H
#define GPU_INT_H
#include <SDL3/SDL_stdinc.h>
#include "../include/native.h"
#include "../include/native_tag.h"
#include "platform.h"
#include "scene.h"

/* Drawing state (GP0 E1-E6) */
typedef struct {
    int tx, ty;        /* texture page base, in pixels */
    int semi;          /* semi-transparency mode 0-3 */
    int depth;         /* 0: 4 bpp, 1: 8 bpp, 2: 15 bpp */
    int dither;
    int tw_mask_x, tw_mask_y, tw_off_x, tw_off_y; /* texture window, in pixels */
    int x1, y1, x2, y2; /* drawing area, inclusive */
    int ox, oy;        /* drawing offset */
    int set_mask, check_mask;
} DrawState;
extern DrawState g_gpu; /* gpu_raster.c */

/* What a table's TAG links to, or NULL at its end */
static inline uint32_t *gpu_next(uint32_t tag) {
    return (tag & NATIVE_TAG_END) == NATIVE_TAG_END ? NULL : NATIVE_TAG_PTR(tag);
}

static inline int gpu_sx(uint32_t w) { return ((int)(w << 21) >> 21); }
static inline int gpu_sy(uint32_t w) { return ((int)(w << 5) >> 21); }

typedef struct {
    int x, y, r, g, b, u, v;
} Vtx;

/* gpu_raster.c: into g_vram, now */
int gpu_rgb15(int r, int gg, int b, int d);
void gpu_triangle(Vtx a, Vtx b, Vtx c, int flags, int clut);
void gpu_rect_px(int x, int y, int w, int h, int col, int textured, int raw, int semi, int u0, int v0, int clut, int soft);
void gpu_line_walk(int x0, int y0, int c0, int x1, int y1, int c1, int gouraud, int semi, int px);
void gpu_copy_px(int sx0, int sy0, int dx, int dy, int w, int h);

/* Where the queue writes or reads: 64x64 blocks, and 8x8 cells for when a
   block is shared (the CLUTs under the frame buffers) */
typedef struct {
    uint16_t block[8];
    uint8_t cell[64][16];
} Cells;
/* gpu_cells.c */
void gpu_mark(Cells *m, int x1, int y1, int x2, int y2);
int gpu_meets(const Cells *m, int x1, int y1, int x2, int y2);

/* gpu_queue.c: what g_vram gets when it is read */
void gpu_why(const char *what, int x, int y, int w, int h);
void gpu_soft_tri(Vtx a, Vtx b, Vtx c, int flags, int clut);
void gpu_soft_rect(int x, int y, int w, int h, int col, int textured, int raw, int semi, int u0, int v0, int clut, int soft);
void gpu_soft_copy(int sx0, int sy0, int dx, int dy, int w, int h);
void gpu_soft_line(int x0, int y0, int c0, int x1, int y1, int c1, int gouraud, int semi);

/* Widescreen battles' menus (DrawOTag): the x the card draws a packet at,
   x' = a + (x - a) * s, keeping a menu's shape on the 16:9 picture */
#define WIDE_PARTNER_LAYER 0x1009 /* fightstg/partner_view.c's, the partner's picture */
#define WIDE_MENUS_LAYER 0x1005 /* fightstg/types.h's BATTLE_LAYER_MENUS: the HUD, the menus, the messages */
typedef struct {
    float a, s, d;        /* x to a + (x - a) * s + d on the card (widescreen) */
    float clip_a, clip_s; /* and the drawing area's x to a + (x - a) * s */
    int field;            /* the field on the 16:9 picture: the game's 2D narrowed, its drawing area as it is (the whole picture) */
} GpuMap;
extern GpuMap g_gpu_map; /* gpu_card.c */

/* The drawing area for the card, as g_gpu_map places it */
#define GPU_CLIPX(x) ((int)(g_gpu_map.clip_a + ((x) - g_gpu_map.clip_a) * g_gpu_map.clip_s + 0.5f))
#define GPU_CLIP GPU_CLIPX(g_gpu.x1), g_gpu.y1, GPU_CLIPX(g_gpu.x2), g_gpu.y2

static inline float gpu_map_x(float x) {
    return g_gpu_map.a + (x - g_gpu_map.a) * g_gpu_map.s + g_gpu_map.d;
}

/* A vertex for the card with the drawing state; flags as gpu_triangle()'s */
static inline GVtx gpu_gvtx(float x, float y, int r, int gg, int b, int u, int v, int clut, int flags, int dither) {
    GVtx o;

    o.x = gpu_map_x(x);
    o.y = y;
    o.u = (float)u;
    o.v = (float)v;
    o.r = (uint8_t)r;
    o.g = (uint8_t)gg;
    o.b = (uint8_t)b;
    o.a = 0;
    o.clut_x = (uint16_t)((clut & 0x3F) << 4);
    o.clut_y = (uint16_t)(clut >> 6 & 0x1FF);
    o.tx = (uint16_t)g_gpu.tx;
    o.ty = (uint16_t)g_gpu.ty;
    o.umin = o.vmin = 0;
    o.umax = o.vmax = 255;
    o.twmx = (uint16_t)g_gpu.tw_mask_x;
    o.twmy = (uint16_t)g_gpu.tw_mask_y;
    o.twox = (uint16_t)g_gpu.tw_off_x;
    o.twoy = (uint16_t)g_gpu.tw_off_y;
    o.z = g_flat_z; /* a 2D packet among the card's models: hidden by what is nearer than its place in the table (scene.c) */
    o.w = 0;
    o.mx = o.my = 0;
    o.mode = (uint32_t)((flags & 2) | (flags & 6) | (flags & 8) | (flags & 512) | (flags & 1024) | (flags & 2048) | g_gpu.depth << 4 | (dither ? 64 : 0) | (g_gpu.set_mask ? 256 : 0) | (g_flat_z > 0 ? 4096 : 0));
    return o;
}

/* A rectangle for the card: the texels from (u0, v0), one per VRAM pixel */
static inline void gpu_gl_rect(int x, int y, int w, int h, int r, int gg, int b, int flags, int u0, int v0, int clut) {
    GVtx q[6];
    int i;

    for (i = 0; i < 6; i++) {
        static const int CX[6] = {0, 1, 0, 1, 1, 0}, CY[6] = {0, 0, 1, 0, 1, 1};

        q[i] = gpu_gvtx((float)(x + CX[i] * w), (float)(y + CY[i] * h), r, gg, b, u0 + CX[i] * w, v0 + CY[i] * h, clut, flags, 0);
        q[i].umin = (uint16_t)u0, q[i].vmin = (uint16_t)v0;
        q[i].umax = (uint16_t)(u0 + w - 1), q[i].vmax = (uint16_t)(v0 + h - 1);
    }
    gfx_triangles(q, 6, GPU_CLIP, flags & 512 ? 4 : g_gpu.semi); /* a soft shadow darkens by multiplying */
}

/* gpu_card.c */
extern int g_gpu_far;
int gpu_too_big(const Vtx *a, const Vtx *b, const Vtx *c);
void gpu_gl_tri(GVtx a, GVtx b, GVtx c);
int gpu_precise(const uint32_t *w, float *x, float *y, float *z);
void gpu_line_3d(float x0, float y0, int c0, float x1, float y1, int c1, int semi);

/* gpu_hires.c */
int gpu_hires_find(const uint32_t *p, const uint16_t **uv);

/* gpu_prims.c: a packet each */
void gpu_prim_polygon(const uint32_t *p, int hi_slot, const uint16_t *hi_uv);
void gpu_prim_tile(const uint32_t *p);
void gpu_prim_title(const uint32_t *p);
void gpu_prim_shadow(const uint32_t *p);
void gpu_prim_postcard(const uint32_t *p);
void gpu_prim_rank(const uint32_t *p);
void gpu_prim_effect(const uint32_t *p);
void gpu_prim_number(const uint32_t *p);
void gpu_prim_background(const uint32_t *p);
void gpu_prim_rect(const uint32_t *p);
void gpu_prim_line(const uint32_t *p, int n);
void gpu_prim_fill(const uint32_t *p);
void gpu_prim_copy(const uint32_t *p);

/* gpu_packets.c */
extern int g_gpu_soft_off; /* the packet is one only the card draws (gpu_soft_skip) */
void gpu_set_tpage(uint32_t w);
int gpu_cmd_words(const uint32_t *p);
void gpu_packet(const uint32_t *p, int n);

/* gpu_wide.c */
void gpu_wide_plan(uint32_t *p);
int gpu_wide_place(int k);

#endif
