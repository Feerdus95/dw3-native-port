/* The software GPU's pixels: triangles, rectangles, lines and copies into the 1x VRAM (g_vram), at once */
#include <math.h>
#include <stdlib.h>
#include "gpu_int.h"

SAVED DrawState g_gpu; /* here, so that the pixels' loops reach it directly */

/* --- pixels --- */

static int blend(int back, int front, int mode) {
    int r, gg, b;
    int br = back & 31, bg = back >> 5 & 31, bb = back >> 10 & 31;
    int fr = front & 31, fg = front >> 5 & 31, fb = front >> 10 & 31;

    switch (mode) {
    case 0: r = (br + fr) >> 1; gg = (bg + fg) >> 1; b = (bb + fb) >> 1; break;
    case 1: r = br + fr; gg = bg + fg; b = bb + fb; break;
    case 2: r = br - fr; gg = bg - fg; b = bb - fb; break;
    default: r = br + (fr >> 2); gg = bg + (fg >> 2); b = bb + (fb >> 2); break;
    }
    r = r < 0 ? 0 : r > 31 ? 31 : r;
    gg = gg < 0 ? 0 : gg > 31 ? 31 : gg;
    b = b < 0 ? 0 : b > 31 ? 31 : b;
    return r | gg << 5 | b << 10;
}

/* Writes a pixel; semi: whether this one blends (bit 15 of the texel, or an untextured semi primitive) */
static void plot(int x, int y, int c, int semi) {
    uint16_t *p;

    if (x < g_gpu.x1 || x > g_gpu.x2 || y < g_gpu.y1 || y > g_gpu.y2) {
        return;
    }
    p = &g_vram[(y & 511) * VRAM_W + (x & 1023)];
    g_vram_dirty[(y & 511) >> 6] |= (uint16_t)(1u << ((x & 1023) >> 6));
    if (g_gpu.check_mask && (*p & 0x8000)) {
        return;
    }
    if (semi) {
        c = blend(*p, c, g_gpu.semi) | (c & 0x8000);
    }
    *p = (uint16_t)(c | (g_gpu.set_mask ? 0x8000 : 0));
}

/* The texel at (u, v) of the current page with the given CLUT; 0 = transparent */
static int texel(int u, int v, int clut) {
    int cx = (clut & 0x3F) << 4, cy = clut >> 6 & 0x1FF;
    uint16_t w;

    u &= 255;
    v &= 255;
    u = (u & ~g_gpu.tw_mask_x) | (g_gpu.tw_off_x & g_gpu.tw_mask_x);
    v = (v & ~g_gpu.tw_mask_y) | (g_gpu.tw_off_y & g_gpu.tw_mask_y);
    switch (g_gpu.depth) {
    case 0:
        w = g_vram[((g_gpu.ty + v) & 511) * VRAM_W + ((g_gpu.tx + u / 4) & 1023)];
        return g_vram[cy * VRAM_W + ((cx + (w >> (u % 4 * 4) & 15)) & 1023)];
    case 1:
        w = g_vram[((g_gpu.ty + v) & 511) * VRAM_W + ((g_gpu.tx + u / 2) & 1023)];
        return g_vram[cy * VRAM_W + ((cx + (w >> (u % 2 * 8) & 255)) & 1023)];
    default:
        return g_vram[((g_gpu.ty + v) & 511) * VRAM_W + ((g_gpu.tx + u) & 1023)];
    }
}

/* The GPU's 4x4 dither, added to 8-bit colors before they drop to 5 bits */
static const int8_t DITHER[4][4] = {{-4, 0, -3, 1}, {2, -2, 3, -1}, {-3, 1, -4, 0}, {3, -1, 2, -2}};
int g_dither_on = 1; /* native.ini: dither = 0 turns it off */

static int to5(int v, int d) {
    v += d;
    return v < 0 ? 0 : v > 255 ? 31 : v >> 3;
}

/* Texel times vertex color (128 = 1.0) at 8 bits, dithered by d, saturated */
static int modulate(int t, int r, int gg, int b, int d) {
    return to5((t & 31) * r >> 4, d) | to5((t >> 5 & 31) * gg >> 4, d) << 5 | to5((t >> 10 & 31) * b >> 4, d) << 10 | (t & 0x8000);
}

int gpu_rgb15(int r, int gg, int b, int d) {
    return to5(r, d) | to5(gg, d) << 5 | to5(b, d) << 10;
}

/* --- triangles --- */

/* Within a triangle the GPU draws (under 1024x512, see gpu_triangle) the edge
   functions stay under 2^20 and a colour or UV's weighted sum under 2^30:
   32 bits are enough, and on the 32-bit build a 64-bit division is a
   library call, five a pixel */
static int32_t edge(const Vtx *a, const Vtx *b, int x, int y) {
    return (b->x - a->x) * (y - a->y) - (b->y - a->y) * (x - a->x);
}

/* A triangle: flags bit 0 gouraud, 1 textured, 2 raw texture, 3 semi. The
   edge functions and the colours' and UVs' weighted sums go up by a fixed
   step a pixel; each value is its sum / area, as the barycentric weights give it */
void gpu_triangle(Vtx a, Vtx b, Vtx c, int flags, int clut) {
    int minx, maxx, miny, maxy, x, y;
    int32_t area = edge(&a, &b, c.x, c.y);
    Vtx t;

    if (area == 0) {
        return;
    }
    if (area < 0) { /* make it counter-clockwise in this orientation */
        t = b; b = c; c = t;
        area = -area;
    }
    minx = a.x < b.x ? a.x : b.x; if (c.x < minx) minx = c.x;
    maxx = a.x > b.x ? a.x : b.x; if (c.x > maxx) maxx = c.x;
    miny = a.y < b.y ? a.y : b.y; if (c.y < miny) miny = c.y;
    maxy = a.y > b.y ? a.y : b.y; if (c.y > maxy) maxy = c.y;
    if (maxx - minx >= 1024 || maxy - miny >= 512) {
        return; /* the GPU drops polygons this large */
    }
    if (minx < g_gpu.x1) minx = g_gpu.x1;
    if (miny < g_gpu.y1) miny = g_gpu.y1;
    if (maxx > g_gpu.x2 + 1) maxx = g_gpu.x2 + 1;
    if (maxy > g_gpu.y2 + 1) maxy = g_gpu.y2 + 1;
    if (minx >= maxx || miny >= maxy) {
        return;
    }
    {
        /* a step in x, in y, of each edge function */
        int32_t x0 = b.y - c.y, x1 = c.y - a.y, x2 = a.y - b.y, y0 = c.x - b.x, y1 = a.x - c.x, y2 = b.x - a.x;
        int32_t row0 = edge(&b, &c, minx, miny), row1 = edge(&c, &a, minx, miny), row2 = edge(&a, &b, minx, miny);
        /* the top-left rule: a pixel on an edge is drawn only on a top or left one */
        int tl0 = (c.y < b.y) || (c.y == b.y && c.x > b.x), tl1 = (a.y < c.y) || (a.y == c.y && a.x > c.x);
        int tl2 = (b.y < a.y) || (b.y == a.y && b.x > a.x);
        int dith = g_gpu.dither && g_dither_on && (flags & 1 || (flags & 6) == 2);
#define SUM(f, w0, w1, w2) ((w0) * a.f + (w1) * b.f + (w2) * c.f)
#define DIV(s) ((s) / area)

        int32_t dr = SUM(r, x0, x1, x2), dg = SUM(g, x0, x1, x2), db = SUM(b, x0, x1, x2);
        int32_t du = SUM(u, x0, x1, x2), dv = SUM(v, x0, x1, x2);

    for (y = miny; y < maxy; y++, row0 += y0, row1 += y1, row2 += y2) {
        /* the row's pixels inside all three edges: from lo to hi steps in */
        int32_t lo = 0, hi = maxx - minx - 1, w0, w1, w2, sr, sg, sb, su, sv;
        const int32_t wk[3] = {row0, row1, row2}, xk[3] = {x0, x1, x2};
        int k;

        for (k = 0; k < 3; k++) {
            if (xk[k] > 0 && wk[k] < 0) {
                lo = SDL_max(lo, (-wk[k] + xk[k] - 1) / xk[k]);
            } else if (xk[k] < 0) {
                hi = SDL_min(hi, wk[k] >= 0 ? wk[k] / -xk[k] : -1);
            } else if (xk[k] == 0 && wk[k] < 0) {
                hi = -1;
            }
        }
        if (lo > hi) {
            continue;
        }
        w0 = row0 + lo * x0, w1 = row1 + lo * x1, w2 = row2 + lo * x2;
        sr = SUM(r, w0, w1, w2), sg = SUM(g, w0, w1, w2), sb = SUM(b, w0, w1, w2);
        su = SUM(u, w0, w1, w2), sv = SUM(v, w0, w1, w2);

        for (x = minx + lo; x <= minx + hi; x++, w0 += x0, w1 += x1, w2 += x2, sr += dr, sg += dg, sb += db, su += du, sv += dv) {
            /* pixel centres, top-left rule: right and bottom edges are left out */
            int r, gg, bb, col, semi, d;

            if ((w0 | w1 | w2) < 0) {
                continue;
            }
            if ((w0 == 0 && !tl0) || (w1 == 0 && !tl1) || (w2 == 0 && !tl2)) {
                continue;
            }
            if (flags & 1) {
                r = DIV(sr);
                gg = DIV(sg);
                bb = DIV(sb);
            } else {
                r = a.r; gg = a.g; bb = a.b;
            }
            /* dithered: shaded or texture-blended polygons, while E1 asks for it */
            d = dith ? DITHER[y & 3][x & 3] : 0;
            semi = flags & 8;
            if (flags & 2) {
                int u = DIV(su);
                int v = DIV(sv);
                int tex = texel(u, v, clut);

                if (tex == 0) {
                    continue;
                }
                semi = semi && (tex & 0x8000);
                col = (flags & 4) ? tex : modulate(tex, r, gg, bb, d);
            } else {
                col = gpu_rgb15(r, gg, bb, d);
            }
            plot(x, y, col, semi);
        }
    }
#undef SUM
#undef DIV
    }
}

/* --- rectangles and lines --- */

/* A rectangle into the 1x VRAM */
void gpu_rect_px(int x, int y, int w, int h, int col, int textured, int raw, int semi, int u0, int v0, int clut, int soft) {
    int i, j;
    int r = col & 255, gg = col >> 8 & 255, b = col >> 16 & 255;

    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            int c, s = semi;

            if (soft && textured) { /* the card's ellipse (gl.c), for the copy a battle's transition shows */
                float dx = (i + 0.5f - w * 0.484f) / (w * 0.42f), dy = (j + 0.5f - h * 0.469f) / (h * 0.4f);
                float d = sqrtf(dx * dx + dy * dy), k = (d - 0.6f) / 0.4f;
                int tex = texel(u0 + (int)(w * 0.484f), v0 + (int)(h * 0.469f), clut);

                if (d >= 1.0f || tex == 0) {
                    continue;
                }
                k = k <= 0 ? 1.0f : 1.0f - k * k * (3.0f - 2.0f * k);
                c = raw ? tex : modulate(tex, r, gg, b, 0);
                c = ((int)((c & 31) * k + 0.5f)) | ((int)((c >> 5 & 31) * k + 0.5f)) << 5 | ((int)((c >> 10 & 31) * k + 0.5f)) << 10;
                plot(x + i, y + j, c, 1);
                continue;
            }
            if (textured) {
                int tex = texel(u0 + i, v0 + j, clut);

                if (tex == 0) {
                    continue;
                }
                s = semi && (tex & 0x8000);
                c = raw ? tex : modulate(tex, r, gg, b, 0);
            } else {
                c = gpu_rgb15(r, gg, b, 0);
            }
            plot(x + i, y + j, c, s);
        }
    }
}

/* A line's pixels: into the 1x VRAM (px), or to the card */
void gpu_line_walk(int x0, int y0, int c0, int x1, int y1, int c1, int gouraud, int semi, int px) {
    int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    int i;

    if (n >= 1024) {
        return;
    }
    for (i = 0; i <= n; i++) {
        int x = n ? x0 + dx * i / n : x0, y = n ? y0 + dy * i / n : y0;
        int c = c0, d = gouraud && g_gpu.dither && g_dither_on ? DITHER[y & 3][x & 3] : 0;

        if (gouraud && n) {
            int r = (c0 & 255) + ((c1 & 255) - (c0 & 255)) * i / n;
            int gg = (c0 >> 8 & 255) + ((c1 >> 8 & 255) - (c0 >> 8 & 255)) * i / n;
            int b = (c0 >> 16 & 255) + ((c1 >> 16 & 255) - (c0 >> 16 & 255)) * i / n;
            c = r | gg << 8 | b << 16;
        }
        if (px) {
            plot(x, y, gpu_rgb15(c & 255, c >> 8 & 255, c >> 16 & 255, d), semi);
        } else {
            gpu_gl_rect(x, y, 1, 1, c & 255, c >> 8 & 255, c >> 16 & 255, semi ? 8 : 0, 0, 0, 0);
        }
    }
}

/* A VRAM to VRAM copy (GP0 80), wrapping at the edges */
void gpu_copy_px(int sx0, int sy0, int dx, int dy, int w, int h) {
    static uint16_t *tmp;
    int i, j;

    if (tmp == NULL && (tmp = malloc(VRAM_W * VRAM_H * 2)) == NULL) {
        return;
    }
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            tmp[j * w + i] = g_vram[((sy0 + j) & 511) * VRAM_W + ((sx0 + i) & 1023)];
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            g_vram[((dy + j) & 511) * VRAM_W + ((dx + i) & 1023)] = tmp[j * w + i];
    gfx_vram_dirty(dx, dy, w, h);
}
