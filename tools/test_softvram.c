/* The 1x VRAM drawn when read (platform/gpu_queue.c's queue) has to come out
   as drawing every primitive at once did: the same random frames (double
   buffered, covered by fills and opaque rectangles, drawing into a page that
   is then sampled, LoadImage and MoveImage over the queue, the mask bits)
   are drawn once with everything drawn after each packet and once queued,
   and the VRAM compared. Run from build/:
   i686-w64-mingw32-clang -I<SDL>/include -I../platform ../tools/test_softvram.c ../platform/gpu_draw.c ../platform/gpu_raster.c ../platform/gpu_cells.c ../platform/gpu_queue.c ../platform/gpu_card.c ../platform/gpu_hires.c ../platform/gpu_prims.c ../platform/gpu_packets.c ../platform/gpu_wide.c ../platform/gpu.c -L<SDL>/lib -lSDL3 -o test_softvram.exe
   ./test_softvram.exe */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "scene.h"
#include "gpu_int.h"

float g_flat_z; /* (no models by the card here: platform/scene.c) */
void scene_entry(const uint32_t *p) {}
void scene_table_end(void) {}
void scene_run(uint32_t draw, uint32_t serial) {}
int ResetGraph(int mode);
int LoadImage(RECT *r, uint32_t *p);
int MoveImage(RECT *r, int x, int y);
void native_vram_roll(int x, int y, int w, int h, int dx, int dy);
void native_vram_tint(int tint, int x, int y, int n);
void native_effect_tint_colors(int tint, unsigned short *colors, int n) { while (n-- > 0) colors[n] ^= (unsigned short)(tint * 0x421); }
void gpu_gp0(const uint32_t *p, int n);
void gpu_packet(const uint32_t *p, int n);

int g_depth, g_log;
int gfx_scale(void) { return 1; }
uint16_t g_vram_dirty[8];
void gfx_sync(int force) {}
void tween_packet(const void *p) {}
static int s_tri_n, s_shadow_at, s_shadow_x2; /* what test_shadows sees */
static float s_lo, s_hi; /* test_field's: the card's x range */
static int s_margin;     /* native_field_margin's */
int native_field_margin(void) { return s_margin; }
void field_tile_draw(unsigned rgb, int slot, float x0, float y0, float x1, float y1, int u, int v, float w, float h, int cx1,
                     int cy1, int cx2, int cy2) {}
void gfx_triangles(const GVtx *v, int n, int x1, int y1, int x2, int y2, int semi) {
    s_tri_n++;
    for (int i = 0; i < n; i++) {
        s_lo = v[i].x < s_lo ? v[i].x : s_lo, s_hi = v[i].x > s_hi ? v[i].x : s_hi;
    }
    if (semi == 5) {
        s_shadow_at = s_tri_n, s_shadow_x2 = x2;
    }
}
void gfx_vram_dirty(int x, int y, int w, int h) {}
void gfx_shadows_resolve(void) {}
void gfx_depth_clear(void) {}
void gfx_refresh(int x, int y, int w, int h) {}
void gfx_copy(int sx, int sy, int w, int h, int dx, int dy) {}
void gfx_copy_to(int sx, int sy, int w, int h, float dx, int dy, float dw) {}
void gfx_depth_save(void) {}
void gfx_depth_models(void) {}
void gfx_image(const struct SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2) {}
void gfx_battle_fog(int r, int g, int b) {}
void native_effect_draw(unsigned key, float x, float y, float xs, int cx1, int cy1, int cx2, int cy2) {}
void native_number_draw(unsigned key, float x, float y, float xs, int cx1, int cy1, int cx2, int cy2) {}
int g_f3d_capture;
void f3d_load(const RECT *r, const uint16_t *src) {}
static int s_pending, s_flushed, s_hi_n, s_hi_slot, s_hi_u, s_hi_v, s_widescreen; /* what test_hires sees */
static float s_hi_x;
extern int g_draw_layer;
int f3d_pending(void) { return s_pending; }
void f3d_flush(void) { s_flushed++; }
void f3d_add(int tp, int clut, int nv, const float *x, const float *y, const float *z, const uint8_t (*uv)[2], const uint8_t (*c)[3], const int *clip) {}
void f3d_add16(int id, int nv, const float *x, const float *y, const float *z, const uint16_t (*uv)[2], const uint8_t (*c)[3], const int *clip) {
    s_hi_n++, s_hi_slot = id, s_hi_u = uv[0][0], s_hi_v = uv[2][1], s_hi_x = x[0];
}
static float s_fx_x, s_fx_narrow; /* test_field's: a card's rank */
void card_fx_draw(int fx, float x, float y, float sx, float sy, float narrow, int cx1, int cy1, int cx2, int cy2) {
    s_fx_x = x, s_fx_narrow = narrow;
}
void title_hd_draw(int id, float x0, float y0, float x1, float y1, int cx1, int cy1, int cx2, int cy2) {}
void postcard_draw(int mode, float x, float y, float w, float h, int cx1, int cy1, int cx2, int cy2) {}
static int s_fight; /* test_shadows' */
int gte_precise(const uint32_t *word, float *x, float *y, float *z) {
    *x = *y = 10, *z = 100;
    return s_fight;
}
int gte_precise_motion(const uint32_t *word, float *mx, float *my) { return 0; }
int gte_motion_on(void) { return 0; }
int gte_widescreen(void) { return s_widescreen; }
static int s_unseen; /* a fight's tick in fast forward that no vsync will show */
int gte_in_battle(void) { return s_unseen || s_fight; }
int gte_redraws_all(void) { return gte_in_battle(); }
int g_ff_speed = 1;
int native_next_real(void) { return !s_unseen; }
int native_ff_unbuilt(void) { return 0; }  void gfx_drawn(void) {}
void perf_begin(int s) {}
void perf_in(const char *name) {}
void perf_out(const char *name) {}
void perf_end(int s) {}
int perf_on(void) { return 0; }
void perf_note(const char *fmt, ...) {}
static double s_drawn; /* the primitives drawn into g_vram (perf PF_SOFT_N) */
void perf_gpu(int s, double ms) { s_drawn += s == PF_SOFT_N ? ms : 0; }
const StageFx *stagefx_current(float *bright) { return NULL; }
void stagefx_stage_drawn(int polygons) {}
void stagefx_draw(int ox, int oy, int x1, int y1, int x2, int y2) {}
int controls_glyph(int tx, int ty, int depth, int u, int v, int w, int h) { return -1; }
int controls_game_icon(int bit, struct SDL_Surface **img, unsigned **tex) { return 0; }

static uint32_t s_seed;
static int rnd(int n) {
    s_seed = s_seed * 1103515245u + 12345u;
    return (int)(s_seed >> 8) % n;
}
static int s_eager; /* the reference: everything drawn after each packet */

static void gp0(const uint32_t *p, int n) {
    gpu_gp0(p, n);
    if (s_eager) {
        soft_all();
    }
}

static void env(int tx, int ty, int depth, int semi, int x1, int y1, int x2, int y2, int mask) {
    uint32_t p[6] = {0xE1000000u | tx >> 6 | (ty >> 8) << 4 | semi << 5 | depth << 7 | 1u << 9,
                     0xE3000000u | x1 | y1 << 10, 0xE4000000u | x2 | y2 << 10, 0xE5000000u | x1 | y1 << 11,
                     0xE6000000u | mask, 0xE2000000u};
    int i;

    for (i = 0; i < 6; i++) {
        gp0(&p[i], 1);
    }
}

static uint32_t xy(int w, int h) { return (uint32_t)(rnd(w + 40) - 20) | (uint32_t)(rnd(h + 40) - 20) << 16; }
static uint32_t col(void) { return (uint32_t)rnd(0x1000000); }

/* A random primitive in a w x h area, textured ones from the page at 640, 0 (4 bpp, CLUT at 0, 240: in the
   frame buffer's 64x64 block, as the battle has them) */
static void prim(int w, int h) {
    uint32_t p[12], tp = 640 >> 6 | 1u << 9, clut = 240u << 6;

    switch (rnd(6)) {
    case 0: /* textured triangle */
        p[0] = 0x24000000u | col(), p[1] = xy(w, h), p[2] = (uint32_t)rnd(65536) | clut << 16, p[3] = xy(w, h);
        p[4] = (uint32_t)rnd(65536) | tp << 16, p[5] = xy(w, h), p[6] = (uint32_t)rnd(65536);
        gp0(p, 7);
        break;
    case 1: /* gouraud quad */
        p[0] = 0x38000000u | col(), p[1] = xy(w, h), p[2] = col(), p[3] = xy(w, h), p[4] = col(), p[5] = xy(w, h), p[6] = col(), p[7] = xy(w, h);
        gp0(p, 8);
        break;
    case 2: /* semi-transparent triangle */
        p[0] = 0x22000000u | col(), p[1] = xy(w, h), p[2] = xy(w, h), p[3] = xy(w, h);
        gp0(p, 4);
        break;
    case 3: /* textured semi-transparent rectangle */
        p[0] = 0x66000000u | col(), p[1] = xy(w, h), p[2] = (uint32_t)rnd(65536) | clut << 16, p[3] = (uint32_t)(rnd(64) | rnd(64) << 16);
        gp0(p, 4);
        break;
    case 4: /* gouraud line */
        p[0] = 0x50000000u | col(), p[1] = xy(w, h), p[2] = col(), p[3] = xy(w, h);
        gp0(p, 4);
        break;
    default: /* opaque rectangle */
        p[0] = 0x60000000u | col(), p[1] = xy(w, h), p[2] = (uint32_t)(rnd(80) | rnd(80) << 16);
        gp0(p, 3);
        break;
    }
}

static void run(uint16_t *out) {
    static uint16_t data[256 * 256];
    RECT r;
    int f, i;

    s_seed = 1;
    memset(g_vram, 0, VRAM_W * VRAM_H * 2);
    soft_discard();
    for (i = 0; i < 256 * 256; i++) {
        data[i] = (uint16_t)rnd(65536);
    }
    r = (RECT){640, 0, 64, 256}, LoadImage(&r, (uint32_t *)data);
    r = (RECT){0, 240, 16, 1}, LoadImage(&r, (uint32_t *)data);
    for (f = 0; f < 40; f++) {
        int x0 = f % 2 * 320;
        uint32_t p[3];

        soft_age(); /* a vsync */
        env(640, 0, 0, rnd(4), x0, 0, x0 + 319, 239, f % 7 == 3 ? 3 : 0);
        if (f >= 32) {
            /* the last frames: no background and nothing read, as on the title: only soft_age draws what is old */
            for (i = 0; i < 60; i++) {
                prim(320, 240);
            }
            continue;
        } else if (f % 3 == 0) { /* the frame's background: a fill, or an opaque rectangle */
            p[0] = 0x02000000u | col(), p[1] = (uint32_t)x0, p[2] = 320u | 240u << 16;
            gp0(p, 3);
        } else {
            p[0] = 0x60000000u | col(), p[1] = 0, p[2] = 320u | 240u << 16;
            gp0(p, 3);
        }
        for (i = 0; i < 60; i++) {
            prim(320, 240);
        }
        /* drawn into 768, 256 and then sampled there as a 15-bit page */
        env(640, 0, 0, 0, 768, 256, 831, 319, 0);
        for (i = 0; i < 8; i++) {
            prim(64, 64);
        }
        if ((f % 6 == 0 && f > 0) || f == 39) { /* read back at once, while last frame's sprite that read it is
                                                     still queued (on the last frame nothing covers that sprite) */
            r = (RECT){768, 256, 64, 64}, MoveImage(&r, 896, 128);
            if (s_eager) soft_all();
        }
        env(768, 256, 2, 1, x0, 0, x0 + 319, 239, 0);
        p[0] = 0x64000000u | col(), p[1] = xy(320, 240), p[2] = 0; /* u, v 0: what was just drawn */
        {
            uint32_t q[4] = {p[0], p[1], p[2], 64u | 64u << 16};
            gp0(q, 4);
        }
        { /* a face's part, page to page, and the cursor's bar, page to this buffer (DR_MOVE) */
            uint32_t m[4] = {0x80000000u, 640u | 16u << 16, 704u | 16u << 16, 16u | 16u << 16};
            uint32_t b[4] = {0x80000000u, 640u | 32u << 16, (uint32_t)(x0 + 100) | 100u << 16, 32u | 8u << 16};

            gp0(m, 4);
            gp0(b, 4);
        }
        /* a face's parts inside the page the queued ones sample, two over each other, then more that samples it */
        for (i = 0; i < 2; i++) {
            uint32_t m[4] = {0x80000000u, (uint32_t)(640 + rnd(24)) | (uint32_t)rnd(128) << 16, (uint32_t)(664 + rnd(24)) | (uint32_t)(128 + rnd(60)) << 16, 9u | 64u << 16};

            env(640, 0, 0, 0, x0, 0, x0 + 319, 239, 0);
            gp0(m, 4);
            prim(320, 240), prim(320, 240);
        }
        native_vram_roll(640, 200, 64, 56, 3 + f % 5, 0); /* an effect's texture rolled in that page, under the parts and over them */
        if (s_eager) soft_all();
        prim(320, 240);
        if (f % 6 == 4) { /* and a row of it in other colours, as when an effect starts */
            native_vram_tint(f % 4 + 1, 640, 210, 64);
            if (s_eager) soft_all();
            prim(320, 240);
        }
        /* each case on frames of its own, the last ones left uncovered at the end */
        if (f % 6 == 1) { /* a move out of this buffer, to where nothing reads */
            r = (RECT){x0 + 10, 20, 64, 64}, MoveImage(&r, 896, 64);
            if (s_eager) soft_all();
        }
        if (f % 6 == 2) { /* the page cleared while the sprite that read it is still queued */
            p[0] = 0x02000000u | col(), p[1] = 768u | 256u << 16, p[2] = 64u | 64u << 16;
            gp0(p, 3);
        }
        if (f % 6 == 3) { /* a load over part of what this frame drew */
            r = (RECT){x0 + 40, 50, 100, 100}, LoadImage(&r, (uint32_t *)data);
            if (s_eager) soft_all();
        }
    }
    { /* a sprite reads the page, the page is drawn again and read back: the
         sprite has to be drawn before it (nothing covers it after) */
        uint32_t q[4] = {0x64000000u | col(), 10u | 10u << 16, 0, 64u | 64u << 16};

        env(768, 256, 2, 1, 0, 0, 319, 239, 0);
        gp0(q, 4);
        env(640, 0, 0, 0, 768, 256, 831, 319, 0);
        for (i = 0; i < 8; i++) {
            prim(64, 64);
        }
        r = (RECT){768, 256, 64, 64}, MoveImage(&r, 896, 192);
    }
    soft_all();
    memcpy(out, g_vram, VRAM_W * VRAM_H * 2);
}

/* gpu_draw.c logs through the HD UI debug log; the test links without it */
int native_ui_sample(void) { return 0; }
void native_ui_log(const char *fmt, ...) { (void)fmt; }

/* Hi-res skins' texels (gpu_hires_*), found by packet address: 40 chunks drawn on two layers (80 runs), the caller's
   arrays reused by every draw, and the packets walked backwards, as an ordering table by depth does. A packet
   of the skin's buffer with no texels ends the pending batch */
static void test_hires(void) {
    enum { CHUNKS = 40, POLYS = 3, WORDS = 7 }; /* an FT3: 7 words */
    static uint32_t pk[2 * CHUNKS * POLYS * WORDS];
    static uint16_t tab[CHUNKS][POLYS * 3 * 2];
    uint16_t of[POLYS], base[POLYS];
    int slot = gpu_hires_open(), d, c, i, k;

    assert(slot >= 0);
    gpu_hires_begin(slot, 0);
    for (c = 0; c < CHUNKS; c++) {
        for (k = 0; k < POLYS * 3; k++) {
            tab[c][2 * k] = (uint16_t)(c * 100 + k), tab[c][2 * k + 1] = (uint16_t)(c * 100 + k + 50);
        }
    }
    for (d = 0; d < 2; d++) { /* the second layer culls its first polygon: other entries than the first's */
        for (c = 0; c < CHUNKS; c++) {
            uint32_t *lo = &pk[(d * CHUNKS + c) * POLYS * WORDS];
            int n = POLYS - d;

            for (i = 0; i < n; i++) {
                uint32_t *p = &lo[i * WORDS];

                p[0] = 0x24808080u, p[1] = 0, p[2] = 0, p[3] = 8, p[4] = 0, p[5] = 8u << 16, p[6] = 0;
                of[i] = (uint16_t)(i * WORDS * 4), base[i] = (uint16_t)((i + d) * 3);
            }
            gpu_hires_run(slot, 0, lo, lo + n * WORDS, tab[c], of, base, n);
        }
    }
    s_pending = 1;
    for (d = 1; d >= 0; d--) {
        for (c = CHUNKS - 1; c >= 0; c--) {
            for (i = POLYS - d - 1; i >= 0; i--) {
                int seen = s_hi_n, flushed = s_flushed, corner = (i + d) * 3;

                gpu_gp0(&pk[((d * CHUNKS + c) * POLYS + i) * WORDS], WORDS);
                assert(s_hi_n == seen + 1 && s_flushed == flushed && s_hi_slot == slot);
                assert(s_hi_u == c * 100 + corner && s_hi_v == c * 100 + corner + 2 + 50);
            }
        }
    }
    { /* inside the runs' span but no run's packet (the room the second layer's first chunk left): not hi-res, and
         the pending batch is drawn first */
        uint32_t *other = &pk[(CHUNKS * POLYS + POLYS - 1) * WORDS];
        int seen = s_hi_n, flushed = s_flushed;

        other[0] = 0x24808080u, other[3] = 8, other[5] = 8u << 16;
        gpu_gp0(other, WORDS);
        assert(s_hi_n == seen && s_flushed == flushed + 1);
    }
    { /* widescreen's partner picture (layer 0x1009): the skin moves right with the rest of it */
        static uint32_t one[1 + WORDS];
        uint16_t at = 4, first = 0;

        one[0] = (uint32_t)WORDS << 24 | 0xFFFFFF, one[1] = 0x24808080u, one[4] = 8, one[6] = 8u << 16;
        gpu_hires_begin(slot, 1);
        gpu_hires_run(slot, 1, one, one + 1 + WORDS, tab[0], &at, &first, 1);
        s_widescreen = 1, g_draw_layer = 0x1009;
        DrawOTag(one);
        assert(s_hi_x == (320 - 0x102) * 0.25f);
        s_widescreen = 0, g_draw_layer = 0;
    }
    s_pending = 0;
    gpu_hires_close(slot);
}

/* The widescreen field: the 2D narrowed to 3/4 about x 160, a flat quad across the whole screen stretched over the sides
   first (a fade), one that isn't only narrowed */
static void test_field(void) {
    static uint32_t fade[6], part[6];

    fade[0] = 5u << 24 | 0xFFFFFF, fade[1] = 0x28000000u, fade[2] = 0, fade[3] = 320, fade[4] = 240u << 16, fade[5] = 240u << 16 | 320;
    memcpy(part, fade, sizeof part), part[3] = 100, part[5] = 240u << 16 | 100;
    s_margin = 54;
    s_lo = 1e9f, s_hi = -1e9f;
    DrawOTag(fade);
    assert(s_lo == -0.5f && s_hi == 320.5f);
    s_lo = 1e9f, s_hi = -1e9f;
    DrawOTag(part);
    assert(s_lo == 40 && s_hi == 115);
    { /* a card's rank is told how narrow the card is, to turn about its middle */
        static uint32_t rank[4] = {3u << 24 | 0xFFFFFF, 0x1A000000u, 100, 0x10001000u};

        DrawOTag(rank);
        assert(s_fx_x == 115 && s_fx_narrow == 0.75f);
    }
    s_margin = 0;
}

/* Fast forward in a fight: a tick that isn't shown draws nothing, but the eyes' copy (face.c sends it once, when they
   change) is done: a fighter's eyes stayed shut. The cursor's bar, onto the screen's buffers, is drawn each tick: not then */
static void test_unseen(void) {
    static uint32_t tile[4], eyes[6], bar[6];
    RECT r = {700, 300, 9, 24}, b = {0, 244, 12, 12};

    g_vram[300 * VRAM_W + 700] = 0x1234, g_vram[323 * VRAM_W + 708] = 0x2345, g_vram[244 * VRAM_W] = 0x3456;
    g_vram[330 * VRAM_W + 640] = g_vram[353 * VRAM_W + 648] = g_vram[60 * VRAM_W + 30] = g_vram[10 * VRAM_W + 10] = 0;
    SetDrawMove(eyes, &r, 640, 330), SetDrawMove(bar, &b, 30, 60);
    tile[0] = 3u << 24, tile[1] = 0x600000FFu, tile[2] = 10u << 16 | 10, tile[3] = 4u << 16 | 4;
    tile[0] |= 0xFFFFFF, bar[0] |= 0xFFFFFF, eyes[0] |= 0xFFFFFF; /* a table each */
    s_unseen = 1, g_ff_speed = 2;
    DrawOTag(tile), DrawOTag(bar), DrawOTag(eyes);
    s_unseen = 0, g_ff_speed = 1;
    soft_all();
    assert(g_vram[330 * VRAM_W + 640] == 0x1234 && g_vram[353 * VRAM_W + 648] == 0x2345);
    assert(g_vram[60 * VRAM_W + 30] == 0 && g_vram[10 * VRAM_W + 10] == 0);
}

/* The tables' links (native_tag.h): each end, and a table past the 16 MB of the exe a PSX address reached */
static void test_links(void) {
    static uint32_t pad[24 << 18], near_[2];
    uint32_t *ot = pad + (sizeof pad / 4 - 4);

    ClearOTagR(ot, 4);
    assert((char *)ot - native_image > 0x1000000 && gpu_next(ot[3]) == ot + 2 && gpu_next(ot[1]) == ot && gpu_next(ot[0]) == NULL);
    ClearOTag(near_, 2);
    assert(gpu_next(near_[0]) == near_ + 1 && gpu_next(near_[1]) == NULL);
    assert(gpu_next(5u << 24 | NATIVE_TAG(ot)) == ot); /* a packet's length is no part of it */
}

/* A battle's shadows come before the rest of the fighters' table but in its own drawing area: the table before it (the
   wireframes') keeps an empty one after a Digimon change, and they were lost */
static void test_shadows(void) {
    static uint32_t env[4], poly[8], shadow[5];

    gpu_gp0((uint32_t[]){0xE3000000u | 240 << 10}, 1), gpu_gp0((uint32_t[]){0xE4000000u | 240 << 10}, 1);
    env[0] = 3u << 24 | NATIVE_TAG(poly), env[1] = 0xE3000000u, env[2] = 0xE4000000u | 239 << 10 | 319, env[3] = 0xE5000000u;
    poly[0] = 4u << 24 | NATIVE_TAG(shadow), poly[1] = 0x200000FFu, poly[3] = 8, poly[4] = 8u << 16;
    shadow[0] = 4u << 24 | 0xFFFFFF, shadow[1] = 0x1C000000u;
    s_fight = g_depth = 1, g_draw_layer = 0x1004, s_tri_n = s_shadow_at = 0;
    DrawOTag(env);
    assert(s_shadow_at == 1 && s_tri_n == 2 && s_shadow_x2 >= 319);
    s_fight = g_depth = g_draw_layer = 0;
}

/* the cards' back (card_back.c): replaced in a texture with the game's palette in its place, and in no other */
static void test_card_back(void) {
    static const uint16_t GREEN[16] = {0, 0x1C20, 0x24A2, 0x2880, 0x1903, 0x3923, 0x1586, 0x49A4, 0x1DE8, 0x1228, 0x5A08, 0x2A8D, 0x4ED2, 0x52D4, 0x5F37, 0x6F9C};
    static uint16_t tex[256 * 64];
    RECT r = {0x280, 0, 64, 256};
    int i, n = 0;

    memset(tex, 0x11, sizeof tex);
    LoadImage(&r, (uint32_t *)tex);
    for (i = 0; i < 256 * 64; i++) n += g_vram[i / 64 * VRAM_W + 0x280 + i % 64] != tex[i];
    assert(n == 0);
    memcpy(&tex[244 * 64], GREEN, sizeof GREEN); /* the album's */
    LoadImage(&r, (uint32_t *)tex);
    for (i = 0; i < 256 * 64; i++) {
        int x = i % 64, y = i / 64, back = x >= 47 && x < 57 && y < 46, clut = x > 0 && x < 16 && y >= 244 && y <= 246;

        n += g_vram[y * VRAM_W + 0x280 + x] != tex[i];
        assert(back || clut || g_vram[y * VRAM_W + 0x280 + x] == tex[i]);
    }
    assert(n > 400);
}

/* The boxes' page (gpu.c's native_vram_keep): a load is kept, a MoveImage or a drawn primitive over it is put back */
static void test_keep(void) {
    static uint16_t px[64 * 2], junk[4];
    static const uint32_t env[] = {0xE3000000, 0xE4000000 | 511 << 10 | 1023, 0xE5000000, 0x02FFFFFF, 40 << 16 | 320, 16 << 16 | 16};
    extern uint16_t *g_vram;
    char note[96];
    RECT page = {320, 100, 64, 2}, src = {600, 0, 1, 4};
    int i;

    for (i = 0; i < 64 * 2; i++) px[i] = 0x1234;
    for (i = 0; i < 4; i++) junk[i] = 0x7FFF;
    LoadImage(&page, (uint32_t *)px);
    LoadImage(&src, (uint32_t *)junk);
    assert(!native_vram_keep(note, sizeof note));
    MoveImage(&src, 327, 100);
    assert(g_vram[100 * VRAM_W + 327] == 0x7FFF);
    assert(native_vram_keep(note, sizeof note));
    assert(g_vram[100 * VRAM_W + 327] == 0x1234 && g_vram[102 * VRAM_W + 327] == 0);
    gpu_gp0(env, 1), gpu_gp0(env + 1, 1), gpu_gp0(env + 2, 1), gpu_gp0(env + 3, 3); /* a fill, a draw's */
    assert(native_vram_keep(note, sizeof note) && g_vram[40 * VRAM_W + 320] == 0);
    assert(!native_vram_keep(note, sizeof note));
    src = (RECT){327, 100, 1, 4}; /* a partial load there is noted once, however often the game repeats it */
    LoadImage(&src, (uint32_t *)junk);
    assert(native_vram_keep(note, sizeof note));
    LoadImage(&src, (uint32_t *)px);
    assert(!native_vram_keep(note, sizeof note));
}

/* A field left by its right edge: the view closes about a player at 326, 168, its area past the screen and nothing wide
   (FIELDSTG_closeField). It drew a column of the field over the fonts and icons, which stay from x 320 on */
static void test_empty_area(void) {
    struct {
        RECT clip;
        int16_t ofs[2];
        RECT tw;
        uint16_t tpage;
        uint8_t dtd, dfe, isbg, r0, g0, b0;
        uint32_t dr_env[16];
    } de;
    void *SetDefDrawEnv(void *env, int x, int y, int w, int h);
    void SetDrawEnv(uint32_t *dr, void *env);
    static const RECT AREA[] = {{321, 157, -1, 23}, {326, 168, 0, 0}, {0, 100, 0, 50}, {10, 0, 50, 0}, {100, 100, 50, 0}, {10, 20, 1, 1}};
    int i, j, n;

    for (i = 0; i < (int)(sizeof AREA / sizeof AREA[0]); i++) {
        uint32_t dr[17], tile[3] = {0x600000FFu, 0, 1023u | 511u << 16};

        ClearImage(&(RECT){0, 0, VRAM_W, VRAM_H}, 0, 0, 0);
        SetDefDrawEnv(&de, AREA[i].x, AREA[i].y, AREA[i].w, AREA[i].h);
        de.isbg = 1, de.r0 = de.g0 = de.b0 = 8, de.ofs[0] = de.ofs[1] = 0;
        SetDrawEnv(dr, &de);
        s_tri_n = 0;
        gpu_packet(dr + 1, (int)(dr[0] >> 24));
        gpu_gp0(tile, 3);
        soft_all();
        for (j = n = 0; j < VRAM_W * VRAM_H; j++) n += g_vram[j] != 0;
        assert(n == (AREA[i].w > 0 && AREA[i].h > 0));
        assert((s_tri_n != 0) == (n != 0)); /* nor on the card */
    }
}

int main(int argc, char **argv) {
    static uint16_t eager[VRAM_W * VRAM_H], queued[VRAM_W * VRAM_H];
    int i, diff = 0;
    double all;

    setvbuf(stdout, NULL, _IONBF, 0);
    test_hires();
    ResetGraph(0);
    test_card_back();
    ClearImage(&(RECT){0, 0, VRAM_W, VRAM_H}, 0, 0, 0);
    test_unseen();
    test_field();
    test_links();
    test_shadows();
    ResetGraph(0);
    test_keep();
    test_empty_area();
    ClearImage(&(RECT){0, 0, VRAM_W, VRAM_H}, 0, 0, 0);
    s_eager = 1, run(eager);
    printf("drawn at once: %.0f primitives\n", s_drawn);
    all = s_drawn, s_drawn = 0;
    s_eager = 0, run(queued);
    printf("queued: %.0f drawn\n", s_drawn);
    for (i = 0; i < VRAM_W * VRAM_H; i++) {
        diff += eager[i] != queued[i];
    }
    printf("%d pixels differ\n", diff);
    if (argc > 1) { /* the VRAM, to compare two builds of the rasteriser */
        FILE *f = fopen(argv[1], "wb");

        fwrite(eager, 2, VRAM_W * VRAM_H, f);
        fclose(f);
    }
    assert(diff == 0);
    /* the covered frames dropped, not drawn (a CLUT in the frame buffer's
       block kept them all once); this test reads back far more than a frame does */
    assert(s_drawn > 0 && s_drawn < all * 0.85);
    return 0;
}
