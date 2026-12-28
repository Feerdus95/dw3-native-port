/* What the software GPU gives the graphics card: where its vertices go, triangles and 3D lines */
#include <math.h>
#include "gpu_int.h"

/* --- the card's copy --- */

int gpu_too_big(const Vtx *a, const Vtx *b, const Vtx *c) {
    int minx = a->x < b->x ? a->x : b->x, maxx = a->x > b->x ? a->x : b->x;
    int miny = a->y < b->y ? a->y : b->y, maxy = a->y > b->y ? a->y : b->y;

    if (c->x < minx) minx = c->x;
    if (c->x > maxx) maxx = c->x;
    if (c->y < miny) miny = c->y;
    if (c->y > maxy) maxy = c->y;
    return maxx - minx >= 1024 || maxy - miny >= 512;
}

GpuMap g_gpu_map = {.s = 1, .clip_s = 1};

int g_draw_layer;

void native_wide_side(int edge) {
    if (gte_widescreen()) {
        g_gpu_map.a = (float)edge, g_gpu_map.s = 0.75f; /* the frame buffers start at x 0 */
    }
}

/* Three vertices, their texture coordinates kept between theirs (the card
   samples finer: past the edge it would reach the next texel) */
void gpu_gl_tri(GVtx a, GVtx b, GVtx c) {
    GVtx t[3] = {a, b, c};
    int i, umin = 255, vmin = 255, umax = 0, vmax = 0;

    for (i = 0; i < 3; i++) {
        umin = t[i].u < umin ? (int)t[i].u : umin;
        vmin = t[i].v < vmin ? (int)t[i].v : vmin;
        umax = t[i].u > umax ? (int)t[i].u : umax;
        vmax = t[i].v > vmax ? (int)t[i].v : vmax;
    }
    for (i = 0; i < 3; i++) {
        t[i].umin = (uint16_t)umin, t[i].vmin = (uint16_t)vmin, t[i].umax = (uint16_t)umax, t[i].vmax = (uint16_t)vmax;
    }
    gfx_triangles(t, 3, GPU_CLIP, g_gpu.semi);
}

/* A vertex word where the card puts it: with the GTE's fraction, when it
   made that word; g_gpu_far: how many were a stage's painted horizon's
   (gte_precise_far) */
int g_gpu_far;

int gpu_precise(const uint32_t *w, float *x, float *y, float *z) {
    /* a battle's menus are 2D: a point there that matched a 3D one by its
       value took that one's fraction, and the enemy's HP bar wobbled */
    int known = !(gte_in_battle() && g_draw_layer == WIDE_MENUS_LAYER) && gte_precise(w, x, y, z);

    if (!known) {
        *z = 0;
        *x = (float)gpu_sx(*w);
        *y = (float)gpu_sy(*w);
    }
    if (*z < 0) {
        *z = -*z;
        g_gpu_far++;
    }
    *x += (float)g_gpu.ox;
    *y += (float)g_gpu.oy;
    return known;
}

/* A 3D line for the card: one thin quad along it, square ends so a polyline's
   corners close. Its width in VRAM pixels (at least one of the card's), so
   that it looks the same at every render scale */
#define LINE_3D_WIDTH 0.4f

void gpu_line_3d(float x0, float y0, int c0, float x1, float y1, int c1, int semi) {
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy), half = SDL_max(LINE_3D_WIDTH, 1.0f / gfx_scale()) / 2;
    float px[4], py[4];
    GVtx q[6];
    int i;

    if (fabsf(dx) >= 1024 || fabsf(dy) >= 1024) {
        return;
    }
    if (len < 0.001f) {
        dx = len = 1;
        dy = 0;
    }
    dx *= half / len;
    dy *= half / len;
    px[0] = x0 - dx - dy, py[0] = y0 - dy + dx;
    px[1] = x0 - dx + dy, py[1] = y0 - dy - dx;
    px[2] = x1 + dx - dy, py[2] = y1 + dy + dx;
    px[3] = x1 + dx + dy, py[3] = y1 + dy - dx;
    for (i = 0; i < 6; i++) {
        static const int CORNER[6] = {0, 1, 2, 1, 3, 2};
        int k = CORNER[i], c = k < 2 ? c0 : c1;

        q[i] = gpu_gvtx(px[k], py[k], c & 255, c >> 8 & 255, c >> 16 & 255, 0, 0, 0, semi ? 8 : 0, 0);
    }
    gfx_triangles(q, 6, GPU_CLIP, g_gpu.semi);
}
