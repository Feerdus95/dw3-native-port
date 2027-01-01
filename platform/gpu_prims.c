/* The primitives, a handler each (gpu_gp0 calls them): into the 1x VRAM's queue and to the graphics card */
#include "gpu_int.h"
#include "../include/native_ui.h"

#define FIELD_SIDE 54 /* native_field_margin() */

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

/* A polygon (GP0 20-3F); HI_SLOT, HI_UV: a hi-res skin's and its texels, slot -1 for any other */
void gpu_prim_polygon(const uint32_t *p, int hi_slot, const uint16_t *hi_uv) {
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
            if (known) {
                gv[k].z = deep ? fz[k] : 0, gv[k].w = fz[k], gv[k].mode &= ~4096u;
            }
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
void gpu_prim_tile(const uint32_t *p) {
    float x = (float)(gpu_sx(p[1]) + g_gpu.ox), y = (float)(gpu_sy(p[1]) + g_gpu.oy), w = (float)(p[3] & 0x3FF), h = (float)(p[3] >> 16 & 0x1FF);

    field_tile_draw(p[0] & 0xFFFFFF, p[2] >> 16, gpu_map_x(x), y, gpu_map_x(x + w), y + h, p[2] & 0xFF, p[2] >> 8 & 0xFF, w, h, GPU_CLIP);
}

/* A remastered picture of the title (title_hd.c): the card alone */
void gpu_prim_title(const uint32_t *p) {
    float x = (float)(gpu_sx(p[1]) + g_gpu.ox), y = (float)(gpu_sy(p[1]) + g_gpu.oy);

    title_hd_draw(p[0] & 0xFFFFFF, gpu_map_x(x), y, gpu_map_x(x + (float)(p[2] & 0x3FF)), y + (float)(p[2] >> 16 & 0x1FF), GPU_CLIP);
}

/* A battle shadow's triangle (native.h): the card alone, by the depth
   buffer, where every point has its depth */
void gpu_prim_shadow(const uint32_t *p) {
    GVtx gv[3];
    int k;
    float fx, fy, fz;

    for (k = 0; k < 3; k++) {
        gpu_precise(&p[1 + k], &fx, &fy, &fz);
        if (fz <= 0 || !g_depth) {
            return;
        }
        gv[k] = gpu_gvtx(fx, fy, 0, 0, 0, 0, 0, 0, 8 | 1024, 0);
        gv[k].z = gv[k].w = fz, gv[k].mode &= ~4096u;
    }
    gfx_triangles(gv, 3, GPU_CLIP, 5);
}

/* The journal's picture of a field (native.h): the card alone */
void gpu_prim_postcard(const uint32_t *p) {
    postcard_draw(p[0] & 0xFFFF, gpu_map_x((float)(gpu_sx(p[1]) + g_gpu.ox)), (float)(gpu_sy(p[1]) + g_gpu.oy), (float)(p[2] & 0x3FF) * g_gpu_map.s,
                  (float)(p[2] >> 16 & 0x1FF), GPU_CLIP);
}

/* A card's rank (native_cards.h): the card alone */
void gpu_prim_rank(const uint32_t *p) {
    card_fx_draw(p[0] & 0xFFFFFF, g_gpu_map.a + (gpu_sx(p[1]) + g_gpu.ox - g_gpu_map.a) * g_gpu_map.s + g_gpu_map.d, (float)(gpu_sy(p[1]) + g_gpu.oy),
                 (int16_t)p[2] / 4096.0f * g_gpu_map.s, (int16_t)(p[2] >> 16) / 4096.0f, g_gpu_map.s, GPU_CLIP);
}

/* An effect's own image (native.h): the card alone */
void gpu_prim_effect(const uint32_t *p) {
    native_effect_draw(p[0] & 0xFFFFFF, g_gpu_map.a + (gpu_sx(p[1]) + g_gpu.ox - g_gpu_map.a) * g_gpu_map.s, (float)(gpu_sy(p[1]) + g_gpu.oy), g_gpu_map.s,
                       GPU_CLIP);
}

/* A battle's damage or healing (numbers.c): the card alone */
void gpu_prim_number(const uint32_t *p) {
    native_number_draw(p[0] & 0xFFFFFF, g_gpu_map.a + (gpu_sx(p[1]) + g_gpu.ox - g_gpu_map.a) * g_gpu_map.s, (float)(gpu_sy(p[1]) + g_gpu.oy), g_gpu_map.s,
                       GPU_CLIP);
}

/* A drawing area's background (gpu.c's SetDrawEnv), a TILE; in a
   battle, the screen's, by the stage's profile (stagefx.c), also a
   sky on the card: darker toward the top (or its sky_top), the
   stage's colour at the horizon */
void gpu_prim_background(const uint32_t *p) {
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
void gpu_prim_rect(const uint32_t *p) {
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
void gpu_prim_line(const uint32_t *p, int n) {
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
void gpu_prim_fill(const uint32_t *p) {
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
void gpu_prim_copy(const uint32_t *p) {
    int sx0 = p[1] & 1023, sy0 = p[1] >> 16 & 511, dx = p[2] & 1023, dy = p[2] >> 16 & 511;
    int w = p[3] & 0xFFFF, h = p[3] >> 16;

    if (w == 0) w = 0x400;
    if (h == 0) h = 0x200;
    gpu_soft_copy(sx0, sy0, dx, dy, w, h);
    /* a menu's highlight, placed with it; not a copy from texture to texture */
    gfx_copy_to(sx0, sy0, w, h, dx < 320 ? gpu_map_x((float)dx) : (float)dx, dy, dx < 320 ? w * g_gpu_map.s : (float)w);
}
