/* The GPU, in software: GP0 packets (what the game's primitives already are)
   rasterised into the 1024x512 16-bit VRAM, as the PSX GPU draws them; the
   same primitives go to the graphics card (gl.c), which draws what the
   screen shows, finer. Reference: the PSX GPU as documented in psx-spx
   (nocash). */
#include <math.h>
#include "gpu_int.h"
#include "../include/native_ui.h"
#include "tween.h"

/* --- state --- */

static void gpu_set_tpage(uint32_t w) {
    g_gpu.tx = (w & 15) * 64;
    g_gpu.ty = (w >> 4 & 1) * 256;
    g_gpu.semi = w >> 5 & 3;
    g_gpu.depth = w >> 7 & 3;
    if (g_gpu.depth == 3) {
        g_gpu.depth = 2;
    }
}

static void gp0_env(uint32_t w) {
    switch (w >> 24) {
    case 0xE1: gpu_set_tpage(w); g_gpu.dither = w >> 9 & 1; break;
    case 0xE2:
        g_gpu.tw_mask_x = (w & 31) * 8;
        g_gpu.tw_mask_y = (w >> 5 & 31) * 8;
        g_gpu.tw_off_x = (w >> 10 & 31) * 8;
        g_gpu.tw_off_y = (w >> 15 & 31) * 8;
        break;
    case 0xE3: g_gpu.x1 = w & 1023; g_gpu.y1 = w >> 10 & 511; break;
    case 0xE4: g_gpu.x2 = w & 1023; g_gpu.y2 = w >> 10 & 511; break;
    case 0xE5:
        g_gpu.ox = (int)(w << 21) >> 21;
        g_gpu.oy = (int)(w << 10) >> 21;
        break;
    case 0xE6: g_gpu.set_mask = w & 1; g_gpu.check_mask = w >> 1 & 1; break;
    }
}

/* --- the card's copy --- */

static int gpu_too_big(const Vtx *a, const Vtx *b, const Vtx *c) {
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

#define FIELD_SIDE 54 /* native_field_margin() */

/* Three vertices, their texture coordinates kept between theirs (the card
   samples finer: past the edge it would reach the next texel) */
static void gpu_gl_tri(GVtx a, GVtx b, GVtx c) {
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
static int g_gpu_far;

/* Hi-res skins (DWSK v2). The game's own drawMesh emits and projects the polygons, so lighting, the draw offset,
   the fractions and GPU_CLIP stay the game's; only the texels are swapped for the skin's 16-bit table. A packet is
   known by its address: the game emits none for a polygon it culls, and the ordering table walks them by depth,
   in no order of the buffer's. One run per draw of a chunk (a chunk is drawn once per layer), as many as come;
   a run's entries are copied here, so the caller's arrays are free for its next draw */
struct HireRun {
    const uint32_t *lo, *hi;
    const uint16_t *tab;
    int first, n; /* its entries in Hire.ent */
};
static struct Hire {
    struct HireRun *run;
    uint16_t (*ent)[2]; /* a packet's byte offset from lo (ascending in a run), its first corner in tab */
    const uint32_t *lo, *hi; /* around all the runs */
    int n, cap, nent, entcap, used;
} s_hire[HIRES_SLOTS][2];

int gpu_hires_open(void) {
    int i;

    for (i = 0; i < HIRES_SLOTS; i++) {
        if (!s_hire[i][0].used) {
            s_hire[i][0].used = s_hire[i][1].used = 1;
            return i;
        }
    }
    return -1;
}

void gpu_hires_close(int slot) {
    int b;

    if (slot >= 0 && slot < HIRES_SLOTS) {
        for (b = 0; b < 2; b++) {
            SDL_free(s_hire[slot][b].run);
            SDL_free(s_hire[slot][b].ent);
        }
        SDL_memset(s_hire[slot], 0, sizeof s_hire[slot]);
    }
}

/* this display buffer starts a frame's packets: the runs are filled from the beginning again */
void gpu_hires_begin(int slot, int buf) {
    if (slot >= 0 && slot < HIRES_SLOTS && buf >= 0 && buf <= 1) {
        s_hire[slot][buf].n = s_hire[slot][buf].nent = 0;
    }
}

void gpu_hires_run(int slot, int buf, const void *lo, const void *hi, const uint16_t *tab,
                   const uint16_t *of, const uint16_t *base, int n) {
    struct Hire *h;
    struct HireRun *r;
    int i;

    if (slot < 0 || slot >= HIRES_SLOTS || buf < 0 || buf > 1 || tab == NULL || of == NULL ||
        base == NULL || lo >= hi || n <= 0) {
        return;
    }
    h = &s_hire[slot][buf];
    if (h->n == h->cap) { /* no memory: the run's polygons keep the page's texels */
        void *p = SDL_realloc(h->run, (size_t)(h->cap * 2 + 64) * sizeof *h->run);

        if (p == NULL) {
            return;
        }
        h->run = p, h->cap = h->cap * 2 + 64;
    }
    if (h->nent + n > h->entcap) {
        void *p = SDL_realloc(h->ent, (size_t)(h->nent + n) * 2 * sizeof *h->ent);

        if (p == NULL) {
            return;
        }
        h->ent = p, h->entcap = (h->nent + n) * 2;
    }
    r = &h->run[h->n];
    r->lo = lo, r->hi = hi, r->tab = tab, r->first = h->nent, r->n = n;
    for (i = 0; i < n; i++) {
        h->ent[h->nent][0] = of[i];
        h->ent[h->nent++][1] = base[i];
    }
    if (h->n == 0 || r->lo < h->lo) {
        h->lo = r->lo;
    }
    if (h->n == 0 || r->hi > h->hi) {
        h->hi = r->hi;
    }
    h->n++;
}

/* a packet's texels, a pair per corner, and its skin's slot; -1 for any other packet */
static int gpu_hires_find(const uint32_t *p, const uint16_t **uv) {
    int s, b, i;

    for (s = 0; s < HIRES_SLOTS; s++) {
        for (b = 0; b < 2; b++) {
            const struct Hire *h = &s_hire[s][b];

            if (h->n == 0 || p < h->lo || p >= h->hi) {
                continue;
            }
            for (i = 0; i < h->n; i++) {
                const struct HireRun *r = &h->run[i];
                size_t off;
                int a, z;

                if (p < r->lo || p >= r->hi) {
                    continue;
                }
                off = (size_t)((const uint8_t *)p - (const uint8_t *)r->lo);
                for (a = r->first, z = r->first + r->n - 1; a <= z;) {
                    int m = (a + z) / 2;

                    if (h->ent[m][0] < off) {
                        a = m + 1;
                    } else if (h->ent[m][0] > off) {
                        z = m - 1;
                    } else {
                        *uv = r->tab + 2 * h->ent[m][1];
                        return s;
                    }
                }
                return -1;
            }
        }
    }
    return -1;
}

static int gpu_precise(const uint32_t *w, float *x, float *y, float *z) {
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

/* Packet buffers only the card draws (gpu_soft_skip): the one-piece skinned
   meshes' (model_mesh.c), whose pixels nothing reads back. Out of the 1x
   VRAM, a face's texture copy (DR_MOVE) no longer has to rasterise thousands
   of their polygons first */
#define SOFT_SKIP_MAX 16
static const char *s_skip[SOFT_SKIP_MAX][2];
static int g_gpu_soft_off;

void gpu_soft_skip(const void *lo, const void *hi, int on) {
    int i;

    for (i = 0; i < SOFT_SKIP_MAX; i++) {
        if (on ? s_skip[i][0] == NULL : s_skip[i][0] == lo) {
            s_skip[i][0] = on ? lo : NULL;
            s_skip[i][1] = on ? hi : NULL;
            return;
        }
    }
}

static void rect(int x, int y, int w, int h, int col, int textured, int raw, int semi, int u0, int v0, int clut, int soft) {
    int bit;
    struct SDL_Surface *img;
    unsigned *tex;

    if (textured && x >= 0 && x < 70 && y >= 30 && y < 200 && native_ui_sample()) {
        native_ui_log("rect %d,%d %dx%d uv %d,%d clut %x page %d,%d depth %d tw mask %d,%d off %d,%d semi %d/%d", x, y, w, h, u0, v0, clut, g_gpu.tx, g_gpu.ty, g_gpu.depth,
                      g_gpu.tw_mask_x, g_gpu.tw_mask_y, g_gpu.tw_off_x, g_gpu.tw_off_y, semi, g_gpu.semi);
    }
    /* a face button in the game's text, as the icons chosen (controls.c):
       square, centred where the glyph was */
    if (w > 0 && h > 0 && textured && (bit = controls_glyph(g_gpu.tx, g_gpu.ty, g_gpu.depth, u0, v0, w, h)) >= 0 &&
        controls_game_icon(bit, &img, &tex)) {
        float c = g_gpu_map.a + (x + w / 2.0f - g_gpu_map.a) * g_gpu_map.s + g_gpu_map.d;

        float half = h * g_gpu_map.s / 2.0f; /* as narrow as the text around it in widescreen */

        gfx_image(img, tex, c - half, (float)y, c + half, (float)(y + h), 0, GPU_CLIP);
    } else if (w > 0 && h > 0) {
        gpu_gl_rect(x, y, w, h, col & 255, col >> 8 & 255, col >> 16 & 255,
                (textured ? 2 : 0) | (textured && raw ? 4 : 0) | (semi ? 8 : 0) | (soft ? 512 : 0), u0, v0, clut);
    }
    if (w <= 0 || h <= 0) {
        return;
    }
    gpu_soft_rect(x, y, w, h, col, textured, raw, semi, u0, v0, clut, soft);
}

/* A 3D line for the card: one thin quad along it, square ends so a polyline's
   corners close. Its width in VRAM pixels (at least one of the card's), so
   that it looks the same at every render scale */
#define LINE_3D_WIDTH 0.4f

static void gpu_line_3d(float x0, float y0, int c0, float x1, float y1, int c1, int semi) {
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

/* --- packets --- */

/* A polygon (GP0 20-3F); HI_SLOT, HI_UV: a hi-res skin's and its texels, slot -1 for any other */
static void gpu_prim_polygon(const uint32_t *p, int hi_slot, const uint16_t *hi_uv) {
    uint32_t cmd = p[0] >> 24;
    int gouraud = cmd & 0x10, quad = cmd & 8, tex = cmd & 4, semi = cmd & 2, raw = cmd & 1;
    int nv = quad ? 4 : 3, i, k = 0, clut = 0, tpg = 0;
    Vtx v[4];
    float fx[4], fy[4], fz[4], fmx[4] = {0, 0, 0, 0}, fmy[4] = {0, 0, 0, 0};
    uint32_t color = p[k++] & 0xFFFFFF;

    g_gpu_far = 0;
    for (i = 0; i < nv; i++) {
        if (i > 0 && gouraud) {
            color = p[k++] & 0xFFFFFF;
        }
        v[i].r = color & 255;
        v[i].g = color >> 8 & 255;
        v[i].b = color >> 16 & 255;
        v[i].x = gpu_sx(p[k]) + g_gpu.ox;
        v[i].y = gpu_sy(p[k]) + g_gpu.oy;
        if (gpu_precise(&p[k], &fx[i], &fy[i], &fz[i])) {
            gte_precise_motion(&p[k], &fmx[i], &fmy[i]);
        }
        k++;
        if (tex) {
            v[i].u = p[k] & 255;
            v[i].v = p[k] >> 8 & 255;
            if (i == 0) {
                clut = p[k] >> 16;
            } else if (i == 1) {
                tpg = p[k] >> 16;
                gpu_set_tpage(tpg & 0x7FFF);
            }
            k++;
        } else {
            v[i].u = v[i].v = 0;
        }
    }
    if (g_gpu_map.field && !tex) { /* a fade or a flash over the whole screen: over the sides too */
        float lo = fx[0], hi = fx[0];

        for (i = 1; i < nv; i++) {
            lo = SDL_min(lo, fx[i]), hi = SDL_max(hi, fx[i]);
        }
        for (i = 0; lo <= 0 && hi >= 319 && i < nv; i++) {
            fx[i] += fx[i] <= 0 ? -FIELD_SIDE : fx[i] >= 319 ? FIELD_SIDE : 0;
        }
    }
    if (tex && (tpg & 0x8000)) { /* field_model3d's (model_mesh.c): the card alone, from the port's own texture (f3d.c) */
        uint8_t uv[4][2], col[4][3];
        int clip[4] = { GPU_CLIP };

        for (i = 0; i < nv; i++) {
            uv[i][0] = v[i].u, uv[i][1] = v[i].v;
            col[i][0] = v[i].r, col[i][1] = v[i].g, col[i][2] = v[i].b;
            fx[i] = gpu_map_x(fx[i]);
        }
        f3d_add(tpg & 0x7FFF, clut, nv, fx, fy, fz, uv, col, clip);
        return;
    }
    if (hi_slot >= 0) { /* a hi-res skin's poly (DWSK v2): the game's projection above, the port's 16-bit
                           texels in place of the packet's; drawn once, by f3d, never into the 1x VRAM */
        uint16_t uv16[4][2];
        uint8_t col[4][3];
        int clip[4] = { GPU_CLIP };

        for (i = 0; i < nv; i++) {
            uv16[i][0] = hi_uv[2 * i];
            uv16[i][1] = hi_uv[2 * i + 1];
            col[i][0] = v[i].r, col[i][1] = v[i].g, col[i][2] = v[i].b;
            fx[i] = gpu_map_x(fx[i]); /* widescreen, as gpu_gvtx */
        }
        f3d_add16(hi_slot, nv, fx, fy, fz, uv16, col, clip);
        return;
    }
    i = (gouraud ? 1 : 0) | (tex ? 2 : 0) | (raw ? 4 : 0) | (semi ? 8 : 0);
    if (!tex && semi) {
        i |= 8;
    }
    if (!g_gpu_soft_off) {
        gpu_soft_tri(v[0], v[1], v[2], i, clut);
        if (quad) {
            gpu_soft_tri(v[1], v[2], v[3], i, clut);
        }
    }
    {
        int dither = g_gpu.dither && g_dither_on && (gouraud || (tex && !raw));
        GVtx gv[4];

        /* by the depth buffer when the GTE gave every point its depth */
        int known = fz[0] > 0 && fz[1] > 0 && fz[2] > 0 && (!quad || fz[3] > 0), deep = g_depth && known;

        for (k = 0; k < nv; k++) {
            gv[k] = gpu_gvtx(fx[k], fy[k], v[k].r, v[k].g, v[k].b, v[k].u, v[k].v, clut, i | (g_gpu_far == nv ? 2048 : 0), dither);
            gv[k].z = deep ? fz[k] : 0;
            gv[k].w = known ? fz[k] : 0;
            gv[k].mx = fmx[k] * g_gpu_map.s, gv[k].my = fmy[k];
        }
        if (!gpu_too_big(&v[0], &v[1], &v[2])) {
            gpu_gl_tri(gv[0], gv[1], gv[2]);
        }
        if (quad && !gpu_too_big(&v[1], &v[2], &v[3])) {
            gpu_gl_tri(gv[1], gv[2], gv[3]);
        }
    }
}

/* A field tile the VRAM has no room for (field_tiles.c): the card alone */
static void gpu_prim_tile(const uint32_t *p) {
    float x = (float)(gpu_sx(p[1]) + g_gpu.ox), y = (float)(gpu_sy(p[1]) + g_gpu.oy), w = (float)(p[3] & 0x3FF), h = (float)(p[3] >> 16 & 0x1FF);

    field_tile_draw(p[0] & 0xFFFFFF, p[2] >> 16, gpu_map_x(x), y, gpu_map_x(x + w), y + h, p[2] & 0xFF, p[2] >> 8 & 0xFF, w, h, GPU_CLIP);
}

/* A remastered picture of the title (title_hd.c): the card alone */
static void gpu_prim_title(const uint32_t *p) {
    float x = (float)(gpu_sx(p[1]) + g_gpu.ox), y = (float)(gpu_sy(p[1]) + g_gpu.oy);

    title_hd_draw(p[0] & 0xFFFFFF, gpu_map_x(x), y, gpu_map_x(x + (float)(p[2] & 0x3FF)), y + (float)(p[2] >> 16 & 0x1FF), GPU_CLIP);
}

/* A battle shadow's triangle (native.h): the card alone, by the depth
   buffer, where every point has its depth */
static void gpu_prim_shadow(const uint32_t *p) {
    GVtx gv[3];
    int k;
    float fx, fy, fz;

    for (k = 0; k < 3; k++) {
        gpu_precise(&p[1 + k], &fx, &fy, &fz);
        if (fz <= 0 || !g_depth) {
            return;
        }
        gv[k] = gpu_gvtx(fx, fy, 0, 0, 0, 0, 0, 0, 8 | 1024, 0);
        gv[k].z = gv[k].w = fz;
    }
    gfx_triangles(gv, 3, GPU_CLIP, 5);
}

/* The journal's picture of a field (native.h): the card alone */
static void gpu_prim_postcard(const uint32_t *p) {
    postcard_draw(p[0] & 0xFFFF, gpu_map_x((float)(gpu_sx(p[1]) + g_gpu.ox)), (float)(gpu_sy(p[1]) + g_gpu.oy), (float)(p[2] & 0x3FF) * g_gpu_map.s,
                  (float)(p[2] >> 16 & 0x1FF), GPU_CLIP);
}

/* A card's rank (native_cards.h): the card alone */
static void gpu_prim_rank(const uint32_t *p) {
    card_fx_draw(p[0] & 0xFFFFFF, g_gpu_map.a + (gpu_sx(p[1]) + g_gpu.ox - g_gpu_map.a) * g_gpu_map.s + g_gpu_map.d, (float)(gpu_sy(p[1]) + g_gpu.oy),
                 (int16_t)p[2] / 4096.0f * g_gpu_map.s, (int16_t)(p[2] >> 16) / 4096.0f, g_gpu_map.s, GPU_CLIP);
}

/* An effect's own image (native.h): the card alone */
static void gpu_prim_effect(const uint32_t *p) {
    native_effect_draw(p[0] & 0xFFFFFF, g_gpu_map.a + (gpu_sx(p[1]) + g_gpu.ox - g_gpu_map.a) * g_gpu_map.s, (float)(gpu_sy(p[1]) + g_gpu.oy), g_gpu_map.s,
                       GPU_CLIP);
}

/* A battle's damage or healing (numbers.c): the card alone */
static void gpu_prim_number(const uint32_t *p) {
    native_number_draw(p[0] & 0xFFFFFF, g_gpu_map.a + (gpu_sx(p[1]) + g_gpu.ox - g_gpu_map.a) * g_gpu_map.s, (float)(gpu_sy(p[1]) + g_gpu.oy), g_gpu_map.s,
                       GPU_CLIP);
}

/* A drawing area's background (gpu.c's SetDrawEnv), a TILE; in a
   battle, the screen's, by the stage's profile (stagefx.c), also a
   sky on the card: darker toward the top (or its sky_top), the
   stage's colour at the horizon */
static void gpu_prim_background(const uint32_t *p) {
    int x = gpu_sx(p[1]) + g_gpu.ox, y = gpu_sy(p[1]) + g_gpu.oy, w = p[2] & 0x3FF, h = p[2] >> 16 & 0x1FF, k;
    int c[3] = {p[0] & 255, p[0] >> 8 & 255, p[0] >> 16 & 255};
    float bright;
    const StageFx *fx = w >= 256 && h >= 200 ? stagefx_current(&bright) : NULL;

    if (g_gpu_map.field && w >= 320) { /* the field's: the sides are cleared too (the 1x VRAM's drawing area cuts them) */
        rect(x - FIELD_SIDE, y, w + 2 * FIELD_SIDE, h, p[0] & 0xFFFFFF, 0, 0, 0, 0, 0, 0, 0);
    } else {
        rect(x, y, w, h, p[0] & 0xFFFFFF, 0, 0, 0, 0, 0, 0, 0);
    }
    if (fx != NULL && fx->sky) {
        static const int CX[6] = {0, 1, 0, 1, 1, 0}, CY[6] = {0, 0, 1, 0, 1, 1};
        GVtx q[6];
        int top[3], i;

        for (i = 0; i < 3; i++) {
            top[i] = fx->sky_top[i] >= 0 ? (int)(fx->sky_top[i] * bright) : c[i] * 45 / 100;
        }
        for (k = 0; k < 6; k++) {
            const int *t = CY[k] ? c : top;

            q[k] = gpu_gvtx((float)(x + CX[k] * w), (float)(y + CY[k] * h), t[0], t[1], t[2], 0, 0, 0, 0, g_dither_on);
        }
        gfx_triangles(q, 6, GPU_CLIP, g_gpu.semi);
    }
    if (fx != NULL) {
        gfx_battle_fog(c[0], c[1], c[2]);
    }
}

/* A rectangle (GP0 60-7F) */
static void gpu_prim_rect(const uint32_t *p) {
    uint32_t cmd = p[0] >> 24;
    int size = cmd >> 3 & 3, tex = cmd & 4, semi = cmd & 2, raw = cmd & 1;
    int k = 1, x = gpu_sx(p[1]) + g_gpu.ox, y = gpu_sy(p[1]) + g_gpu.oy, u = 0, vv = 0, clut = 0, w, h, soft = 0;

    k++;
    if (tex) {
        u = p[k] & 255;
        vv = p[k] >> 8 & 255;
        clut = p[k] >> 16;
        k++;
    }
    if (size == 0) {
        w = p[k] & 0x3FF;
        h = p[k] >> 16 & 0x1FF;
        soft = tex && semi && p[k] >> 31; /* NATIVE_SOFT_SHADOW (native.h), for the card */
    } else {
        w = h = size == 1 ? 1 : size == 2 ? 8 : 16;
    }
    rect(x, y, w, h, p[0] & 0xFFFFFF, tex, raw, semi, u, vv, clut, soft);
}

/* A line or a polyline (GP0 40-5F), n words at most */
static void gpu_prim_line(const uint32_t *p, int n) {
    uint32_t cmd = p[0] >> 24;
    int gouraud = cmd & 0x10, poly = cmd & 8, semi = cmd & 2, k = 0;
    int c0 = p[k++] & 0xFFFFFF, x0 = gpu_sx(p[k]) + g_gpu.ox, y0 = gpu_sy(p[k]) + g_gpu.oy, c1, x1, y1, known0, known1;
    float fx0, fy0, fx1, fy1, fz;

    known0 = gpu_precise(&p[k], &fx0, &fy0, &fz);
    k++;
    for (;;) {
        if (k >= n || (poly && (p[k] & 0xF000F000) == 0x50005000)) {
            break;
        }
        c1 = gouraud ? (int)(p[k++] & 0xFFFFFF) : c0;
        if (k >= n) {
            break;
        }
        x1 = gpu_sx(p[k]) + g_gpu.ox;
        y1 = gpu_sy(p[k]) + g_gpu.oy;
        known1 = gpu_precise(&p[k], &fx1, &fy1, &fz);
        k++;
        if (known0 && known1) { /* projected by the GTE: 3D, thin at the render scale */
            gpu_line_3d(fx0, fy0, c0, fx1, fy1, c1, semi);
        } else { /* 2D (a menu's): its VRAM pixels, as drawn */
            gpu_line_walk(x0, y0, c0, x1, y1, c1, gouraud, semi, 0);
        }
        gpu_soft_line(x0, y0, c0, x1, y1, c1, gouraud, semi);
        x0 = x1; y0 = y1; c0 = c1;
        fx0 = fx1; fy0 = fy1; known0 = known1;
        if (!poly) {
            break;
        }
    }
}

/* Fill, no clip or offset; x in steps of 16 */
static void gpu_prim_fill(const uint32_t *p) {
    int x = p[1] & 0x3F0, y = p[1] >> 16 & 0x1FF, w = ((p[2] & 0x3FF) + 15) & ~15, h = p[2] >> 16 & 0x1FF, i, j;
    int c = gpu_rgb15(p[0] & 255, p[0] >> 8 & 255, p[0] >> 16 & 255, 0);

    if (x + w > VRAM_W || y + h > VRAM_H) {
        gpu_why("a wrapping fill", x, y, w, h), soft_all(); /* wraps: it covers what it covers */
    } else {
        soft_write(x, y, w, h);
    }
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            g_vram[((y + j) & 511) * VRAM_W + ((x + i) & 1023)] = (uint16_t)c;
        }
    }
    gfx_vram_dirty(x, y, w, h);
    gfx_refresh(x, y, w, h);
}

/* VRAM to VRAM (GP0 80-9F) */
static void gpu_prim_copy(const uint32_t *p) {
    int sx0 = p[1] & 1023, sy0 = p[1] >> 16 & 511, dx = p[2] & 1023, dy = p[2] >> 16 & 511;
    int w = p[3] & 0xFFFF, h = p[3] >> 16;

    if (w == 0) w = 0x400;
    if (h == 0) h = 0x200;
    gpu_soft_copy(sx0, sy0, dx, dy, w, h);
    /* a menu's highlight, placed with it; not a copy from texture to texture */
    gfx_copy_to(sx0, sy0, w, h, dx < 320 ? gpu_map_x((float)dx) : (float)dx, dy, dx < 320 ? w * g_gpu_map.s : (float)w);
}

/* One GP0 packet of n words; returns how many it used */
void gpu_gp0(const uint32_t *p, int n) {
    uint32_t cmd = p[0] >> 24;
    int tagged = cmd >= 0x34 && cmd < 0x40 && (cmd & 0x34) == 0x34 && n >= 6 && (p[5] >> 16 & 0x8000);
    const uint16_t *hi_uv = NULL;
    int hi_slot = !tagged && cmd >= 0x20 && cmd < 0x40 && (cmd & 4) ? gpu_hires_find(p, &hi_uv) : -1;

    /* field_model3d's polygons wait to go together (f3d.c), and so do a hi-res skin's: anything else, the
       skin's own packets that have no hi-res texels included, ends the run */
    if (f3d_pending() && !tagged && hi_slot < 0) {
        f3d_flush();
    }

    if (cmd >= 0x20 && cmd < 0x40) {
        gpu_prim_polygon(p, hi_slot, hi_uv);
    } else if (cmd == NATIVE_PRIM_TILE) {
        gpu_prim_tile(p);
    } else if (cmd == NATIVE_PRIM_TITLE) {
        gpu_prim_title(p);
    } else if (cmd == 0x1C) {
        gpu_prim_shadow(p);
    } else if (cmd == 0x1B) {
        gpu_prim_postcard(p);
    } else if (cmd == 0x1A) {
        gpu_prim_rank(p);
    } else if (cmd == 0x1D) {
        gpu_prim_effect(p);
    } else if (cmd == NATIVE_PRIM_NUMBER) {
        gpu_prim_number(p);
    } else if (cmd == 0x1E) {
        gpu_prim_background(p);
    } else if (cmd >= 0x60 && cmd < 0x80) {
        gpu_prim_rect(p);
    } else if (cmd >= 0x40 && cmd < 0x60) {
        gpu_prim_line(p, n);
    } else if (cmd == 0x02) {
        gpu_prim_fill(p);
    } else if (cmd >= 0x80 && cmd < 0xA0) {
        gpu_prim_copy(p);
    } else if (cmd >= 0xE1 && cmd <= 0xE6) {
        gp0_env(p[0]);
    } else if (cmd > 0x02) {
        LOGC(LOG_GPU, "gpu: GP0 %02X not drawn", cmd);
    }
    /* 0x00 nop, 0x01 cache flush, 0x1F irq: nothing to do */
}

/* A packet of n words can hold several commands (DR_ENV, DR_MOVE): split them */
static int gpu_cmd_words(const uint32_t *p) {
    uint32_t cmd = p[0] >> 24;

    if (cmd >= 0x20 && cmd < 0x40) {
        int nv = (cmd & 8) ? 4 : 3;
        return 1 + nv * (1 + ((cmd & 4) ? 1 : 0)) + ((cmd & 0x10) ? nv - 1 : 0);
    }
    if (cmd >= 0x60 && cmd < 0x80) return 2 + ((cmd & 4) ? 1 : 0) + (((cmd >> 3 & 3) == 0) ? 1 : 0);
    if (cmd == 0x02) return 3;
    if (cmd == NATIVE_PRIM_TITLE) return 3; /* the title's remastered picture (native.h) */
    if (cmd == 0x1C) return 4; /* a battle shadow's triangle (native.h) */
    if (cmd == NATIVE_PRIM_TILE) return 4; /* a field tile (native.h) */
    if (cmd == 0x1B) return 3; /* the journal's picture of a field (native.h) */
    if (cmd == 0x1A) return 3; /* a card's rank (native_cards.h) */
    if (cmd == NATIVE_PRIM_NUMBER) return 2; /* a battle's number (native.h) */
    if (cmd == 0x1D) return 2; /* an effect's own image (native.h) */
    if (cmd == 0x1E) return 3; /* a drawing area's background (gpu.c) */
    if (cmd >= 0x80 && cmd < 0xA0) return 4;
    return 1;
}

void gpu_packet(const uint32_t *p, int n) {
    int i;

    g_gpu_soft_off = 0;
    for (i = 0; i < SOFT_SKIP_MAX; i++) {
        if (s_skip[i][0] != NULL && (const char *)p >= s_skip[i][0] && (const char *)p < s_skip[i][1]) {
            g_gpu_soft_off = 1;
        }
    }
    while (n > 0) {
        uint32_t cmd = p[0] >> 24;
        int k = (cmd >= 0x40 && cmd < 0x60) ? n : gpu_cmd_words(p); /* lines take the rest */

        if (k > n) {
            k = n;
        }
        gpu_gp0(p, k);
        p += k;
        n -= k;
    }
}

/* --- widescreen battles' menus --- */

#define WIDE_MAX 4096
#define WMIN(a, b) ((a) < (b) ? (a) : (b))
#define WMAX(a, b) ((a) > (b) ? (a) : (b))
static struct {
    int box[4]; /* x0, y0, x1, y1 on screen, from the drawing area's corner */
    int root;   /* its menu: union-find */
    float a, s;
} s_wide[WIDE_MAX];
static int s_wide_n;

static int wide_root(int i) {
    while (s_wide[i].root != i) {
        i = s_wide[i].root = s_wide[s_wide[i].root].root;
    }
    return i;
}

/* A packet's box on screen (its polygons and rectangles), 0 if it has none;
   *ox, *x1 and *y1 follow its offset and drawing area */
static int packet_box(const uint32_t *p, int n, int *ox, int *oy, int *x1, int *y1, int box[4]) {
    int found = 0;

    while (n > 0) {
        uint32_t cmd = p[0] >> 24;
        int k = (cmd >= 0x40 && cmd < 0x60) ? n : gpu_cmd_words(p), i, xs[4], ys[4], nv = 0;

        if (k > n) {
            k = n;
        }
        cmd = cmd == 0x1E ? 0x60 : cmd; /* a background: a TILE */
        if (cmd >= 0x20 && cmd < 0x40) {
            int gouraud = cmd & 0x10, tex = cmd & 4, w = 1;

            nv = (cmd & 8) ? 4 : 3;
            for (i = 0; i < nv; i++) {
                xs[i] = gpu_sx(p[w]) + *ox - *x1;
                ys[i] = gpu_sy(p[w]) + *oy - *y1;
                w += 1 + (tex ? 1 : 0) + (gouraud && i < nv - 1 ? 1 : 0);
            }
        } else if (cmd >= 0x60 && cmd < 0x80) {
            int size = cmd >> 3 & 3, wh = 2 + ((cmd & 4) ? 1 : 0);
            int w = size == 0 ? (int)(p[wh] & 0x3FF) : size == 1 ? 1 : size == 2 ? 8 : 16;
            int h = size == 0 ? (int)(p[wh] >> 16 & 0x1FF) : w;

            xs[0] = gpu_sx(p[1]) + *ox - *x1, ys[0] = gpu_sy(p[1]) + *oy - *y1;
            xs[1] = xs[0] + w, ys[1] = ys[0] + h;
            nv = 2;
        } else if (cmd >= 0x80 && cmd < 0xA0) { /* a copy within VRAM: where it goes (the cursor's bar) */
            xs[0] = (int)(p[2] & 1023) - *x1, ys[0] = (int)(p[2] >> 16 & 511) - *y1;
            xs[1] = xs[0] + (int)(p[3] & 0xFFFF), ys[1] = ys[0] + (int)(p[3] >> 16);
            nv = ys[0] >= 0 && ys[0] < 240 ? 2 : 0; /* the other buffer's copy goes with the first's */
        } else if (cmd == 0xE3) {
            *x1 = p[0] & 1023, *y1 = p[0] >> 10 & 511;
        } else if (cmd == 0xE5) {
            *ox = (int)(p[0] << 21) >> 21, *oy = (int)(p[0] << 10) >> 21;
        }
        for (i = 0; i < nv; i++) {
            if (!found) {
                box[0] = box[2] = xs[i], box[1] = box[3] = ys[i];
                found = 1;
            }
            box[0] = xs[i] < box[0] ? xs[i] : box[0];
            box[1] = ys[i] < box[1] ? ys[i] : box[1];
            box[2] = xs[i] > box[2] ? xs[i] : box[2];
            box[3] = ys[i] > box[3] ? ys[i] : box[3];
        }
        p += k;
        n -= k;
    }
    return found;
}

/* Each packet of the menus' table its place on the 16:9 picture: packets
   that touch are one menu; a menu on the left keeps its shape against the
   left edge, one on the right against the right edge; the HUD at the top,
   the partner's picture and what spans the screen (the messages) stay
   stretched with the picture */
static void gpu_wide_plan(uint32_t *p) {
    int ox = g_gpu.ox, oy = g_gpu.oy, x1 = g_gpu.x1, y1 = g_gpu.y1, guard = 0, i, j, r;
    static int menu[WIDE_MAX][4];

    s_wide_n = 0;
    while (p != NULL && guard++ < 1000000 && s_wide_n < WIDE_MAX) {
        uint32_t tag = *p;
        int n = tag >> 24;

        if (n) {
            if (!packet_box(p + 1, n, &ox, &oy, &x1, &y1, s_wide[s_wide_n].box)) {
                s_wide[s_wide_n].box[0] = 1 << 20; /* none: touches nothing */
                s_wide[s_wide_n].box[2] = -(1 << 20);
            }
            s_wide[s_wide_n].root = s_wide_n;
            s_wide_n++;
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
    /* ponytail: O(n^2) over the menus' packets, a few hundred a frame */
    for (i = 0; i < s_wide_n; i++) {
        for (j = i + 1; j < s_wide_n; j++) {
            int *a = s_wide[i].box, *b = s_wide[j].box;

            if (a[3] < 0x4A || b[3] < 0x4A) {
                continue; /* the HP panels at the top join no menu: a menu opening under them took them along */
            }
            if (a[0] <= b[2] + 2 && b[0] <= a[2] + 2 && a[1] <= b[3] + 2 && b[1] <= a[3] + 2) {
                s_wide[wide_root(i)].root = wide_root(j);
            }
        }
    }
    for (i = 0; i < s_wide_n; i++) {
        menu[i][0] = 1 << 20, menu[i][1] = 1 << 20, menu[i][2] = -(1 << 20), menu[i][3] = -(1 << 20);
    }
    for (i = 0; i < s_wide_n; i++) {
        int *b = s_wide[i].box;

        r = wide_root(i);
        if (b[0] <= b[2]) {
            menu[r][0] = WMIN(menu[r][0], b[0]), menu[r][1] = WMIN(menu[r][1], b[1]);
            menu[r][2] = WMAX(menu[r][2], b[2]), menu[r][3] = WMAX(menu[r][3], b[3]);
        }
    }
    /* each keeps its shape (3/4 across the 16:9 picture): a menu against
       the side its middle is on, as the HP panels at the top each by its
       own place (a gap opens between them), the partner's picture and its
       frame on the right with the gauge; the messages, across the screen,
       in its middle */
    for (i = 0; i < s_wide_n; i++) {
        int *m = menu[wide_root(i)], *b = s_wide[i].box;
        int hud = b[3] < 0x4A || m[3] < 0x4A;                             /* the HP panels, at the top */
        int wide = m[2] - m[0] > 200;                                      /* the messages */
        int mid = hud ? (b[0] + b[2]) / 2 : (m[0] + m[2]) / 2;

        if (m[0] > m[2] && !hud) {
            s_wide[i].a = 0, s_wide[i].s = 1;
        } else {
            s_wide[i].a = (float)(x1 + (wide && !hud ? 160 : mid < 160 ? 0 : 320)), s_wide[i].s = 0.75f;
        }
    }
}

/* Packet K of the table planned: the map its place; 0 when it has none (more packets than WIDE_MAX) */
static int gpu_wide_place(int k) {
    if (k >= s_wide_n) {
        return 0;
    }
    g_gpu_map.a = s_wide[k].a, g_gpu_map.s = s_wide[k].s;
    return 1;
}

/* The copies from texture to texture (a DR_MOVE) of a table that isn't drawn: a face sends its eyes' only when they change
   (face.c), so one left out kept them shut or open until the next. Those onto the screen's buffers (the cursor's bar, x below
   320) are drawn again each tick */
static void copies_only(const uint32_t *p) {
    int guard = 0;

    while (p != NULL && guard++ < 1000000) {
        uint32_t tag = *p;

        if (tag >> 24 == 5 && p[1] == 0x01000000 && p[2] >> 24 == 0x80 && (p[4] & 1023) >= 320) {
            gfx_sync(0);
            gpu_packet(p + 1, 5);
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (const uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
}

/* The battle shadows of a table (GP0 1C) before anything else of it: the ground is the stage's, already drawn, so the fighters and
   the effects go over them (they come last in the table, and darkened an effect's flames). 1 if it has any */
static int shadows_first(const uint32_t *p) {
    int guard = 0, any = 0;

    while (p != NULL && guard++ < 1000000) {
        uint32_t tag = *p;

        if (tag >> 24 && p[1] >> 24 == 0x1C) {
            tween_packet(p + 1);
            gpu_packet(p + 1, tag >> 24);
            any = 1;
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (const uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
    if (any) {
        gfx_shadows_resolve();
    }
    return any;
}

/* Walks an ordering table: each tag is {next address: 24, words: 8}, then the words */
void DrawOTag(uint32_t *p) {
    int guard = 0, wide = gte_widescreen() && g_draw_layer == WIDE_MENUS_LAYER, k = 0, drawn = 0, shadows;

    if (g_ff_speed > 1 && gte_redraws_all() && !native_next_real()) {
        copies_only(p);
        return; /* fast forward: a frame no vsync will show isn't drawn */
    }
    perf_begin(PF_DRAW);
    gfx_sync(0);
    gfx_depth_clear();
    if (native_field_margin()) { /* the field on the 16:9 picture: all of it narrowed about the middle (the frame buffers start at x 0) */
        g_gpu_map.a = 160, g_gpu_map.s = 0.75f;
        g_gpu_map.field = 1;
    }
    if (wide) {
        gpu_wide_plan(p);
    }
    if (gte_widescreen() && g_draw_layer == WIDE_PARTNER_LAYER) {
        /* the partner's picture (fightstg/partner_view.c: x 0xD0-0x133, its
           middle 0x102), by its frame on the right edge: the GTE already
           drew its 3D 3/4 as wide about that middle, so it only moves, and
           its area narrows about the edge (the frame buffers start at x 0) */
        g_gpu_map.d = (320 - 0x102) * 0.25f;
        g_gpu_map.clip_a = 320, g_gpu_map.clip_s = 0.75f;
    }
    shadows = gte_in_battle() && g_draw_layer == 0x1004 ? -1 : 0; /* BATTLE_LAYER_MODELS: -1, its shadows not drawn yet */
    while (p != NULL && guard++ < 1000000) {
        uint32_t tag = *p;
        int n = tag >> 24;

        if (shadows < 0 && n && p[1] >> 24 != 0xE3) { /* after the table's own drawing area (SetDrawEnv), its first packet */
            shadows = shadows_first(p);
        }
        if (n && !(shadows && p[1] >> 24 == 0x1C)) {
            if (wide && gpu_wide_place(k)) {
                k++;
            }
            tween_packet(p + 1);
            gpu_packet(p + 1, n);
            drawn++;
        }
        if ((tag & 0xFFFFFF) == 0xFFFFFF) {
            break;
        }
        p = (uint32_t *)(uintptr_t)(tag & 0xFFFFFF);
    }
    f3d_flush(); /* field_model3d's last polygons (f3d.c) */
    g_gpu_map.a = 0, g_gpu_map.s = 1, g_gpu_map.d = 0;
    g_gpu_map.clip_a = 0, g_gpu_map.clip_s = 1, g_gpu_map.field = 0;
    if (gte_in_battle() && g_draw_layer == 0x1002) { /* BATTLE_LAYER_STAGE: its depth, for the props (stagefx.c) */
        stagefx_stage_drawn(drawn);
        gfx_depth_save();
    }
    if (gte_in_battle() && g_draw_layer == 0x1004) { /* fightstg/types.h's BATTLE_LAYER_MODELS */
        perf_begin(PF_PROPS);
        gfx_depth_models();
        stagefx_draw(g_gpu.ox, g_gpu.oy, GPU_CLIP);
        perf_end(PF_PROPS);
    }
    perf_end(PF_DRAW);
}
