/* The OpenGL and the Direct3D 12 renderers drawing the same scenes, their pictures compared: the stage's props (billboards,
   meshes, particles, leaves), what the stage and the fighters hide of them, the field models' triangles, an overlay kept from
   the frame before, an image let go and the interface's textures (filtered, not filtered, indexed). Needs a graphics card, so it is run by hand:
       python tools/run_tests.py --x64 renderers
   Each scene's two pictures are written beside the exe when the two differ (DW3_SHOTS=folder: always, there) */
#include <SDL3/SDL.h>
#include <stdio.h>
#include "d3d12/dx.h" /* (before platform.h: Windows has a RECT too) */
#undef DrawState
#include "platform.h"
#include "gfx.h"
#include "ui_game.h"
#include "scene.h"
#include "gpu_int.h"

int g_depth = 1, g_true_color = 1, g_perspective = 1, g_smooth_3d = 1, g_res_scale = 2, g_sharpen, g_brightness, g_gamma, g_saturation, g_scanlines,
    g_integer_scale, g_smaa, g_fsr, g_up_mode = 1, g_vsync, g_disp_on = 1, g_log, g_smooth_movies;
uint16_t g_vram_dirty[8];
uint16_t g_vram_[VRAM_W * VRAM_H], *g_vram = g_vram_;
DISPENV g_disp;
void (*ui_tex_freed)(UiTex *t);
static const UiDrawList *s_ui; /* the interface over this frame */
const UiDrawList *ui_game_frame(int w, int h, const int vp[4]) { (void)w, (void)h, (void)vp; return s_ui; }
void soft_all(void) {}
void soft_read(int x, int y, int w, int h) { (void)x, (void)y, (void)w, (void)h; }
void gte_motion_enable(void) {}
int gte_proj_h(void) { return 350; }
SDL_Surface *video_boot_picture(void) { return NULL; }
static int s_battle = 1;
int gte_in_battle(void) { return s_battle; }
int gte_widescreen(void) { return 0; }
void perf_begin(int s) { (void)s; }
void perf_end(int s) { (void)s; }
void perf_gpu(int s, double ms) { (void)s, (void)ms; }
int perf_on(void) { return 0; }
const StageFx *stagefx_current(float *b) { *b = 1; return NULL; }
void stagefx_frame(void) {}
static const struct Gfx *s_now; /* the one drawing: field_tiles.c draws through gfx_* */
int gfx_props_pixel(const SDL_Surface *img, unsigned *tex, int dirty, const PropVtx *v, int n, int x1, int y1, int x2, int y2) {
    return s_now->props_pixel(img, tex, dirty, v, n, x1, y1, x2, y2);
}
void native_field_tile_load(int slot, const unsigned short *clut, const unsigned char *pix, int w, int h);
void field_tile_draw(unsigned rgb, int slot, float x0, float y0, float x1, float y1, int u, int v, float w, float h, int cx1,
                     int cy1, int cx2, int cy2);
int stagefx_uses_depth(void) { return 1; }
int g_vrr;
/* the models from tables (platform/scene.c): what it asks of the port */
int g_subpixel = 1, g_dither_on, g_f3d_tag;
DrawState g_gpu = {.x2 = 319, .y2 = 239};
GpuMap g_gpu_map = {0, 1, 0, 0, 1};
const struct Gfx *gfx_now(void) { return s_now; }
void gfx_scene(const SceneData *data, const SceneDraw *d) { s_now->scene(data, d); }
void gfx_depth_clear(void) { s_now->depth_clear(); }
void gfx_shadows_resolve(void) { s_now->shadows_resolve(); }
int native_ff_built(void) { return 1; }
unsigned native_frame(void) { return 1; }
int native_stage_wind(float o[3]) { (void)o; return 0; }
int native_stage_drift(float *c, float *s) { (void)c, (void)s; return 0; }
float native_stage_horizon(void) { return 0; }
struct SDL_Surface *const *f3d_scene_page(int tp, int clut, unsigned **tex, float off[4]) { (void)tp, (void)clut, (void)tex, (void)off; return NULL; }
struct SDL_Surface *const *f3d_scene_hires(int slot, unsigned **tex, int **dirty);
void gte_scene_view(float r[SV_ROWS][4]) {
    static const float V[3][4] = {{0.9f, 0, 0.43f, 0}, {0.1f, 0.9f, -0.3f, 300}, {-0.4f, 0.3f, 0.86f, 3000}};

    SDL_memset(r, 0, SV_ROWS * sizeof *r), SDL_memcpy(r, V, sizeof V);
    r[SV_PROJ][0] = 350, r[SV_PROJ][1] = 160, r[SV_PROJ][2] = 120, r[SV_PROJ][3] = 1;
    r[SV_DIR][2] = -1 / 4096.0f, r[SV_DIR + 1][1] = -1 / 4096.0f, r[SV_DIR + 2][0] = 1 / 4096.0f;
    r[SV_COL][0] = r[SV_COL + 1][1] = r[SV_COL + 2][2] = 90, r[SV_COL][3] = r[SV_COL + 1][3] = r[SV_COL + 2][3] = 60; /* red, green and blue, and some of each everywhere */
}
int tween_on(void) { return 0; }
float tween_step(void) { return 1; }

static SDL_Surface *s_img, *s_white, *s_menu;
static unsigned s_hires;
static int s_hires_dirty;
struct SDL_Surface *const *f3d_scene_hires(int slot, unsigned **tex, int **dirty) { (void)slot, *tex = &s_hires, *dirty = &s_hires_dirty; return &s_img; }

/* An image with a hole: opaque halves of two colours, a clear corner */
static SDL_Surface *picture(int w, int h, int plain) {
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    int x, y;

    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            Uint8 *p = (Uint8 *)s->pixels + y * s->pitch + x * 4;

            p[0] = plain ? 255 : x * 255 / w, p[1] = plain ? 255 : y * 255 / h, p[2] = plain ? 255 : 90, p[3] = !plain && x < w / 4 && y < h / 4 ? 0 : 255;
        }
    }
    return s;
}

static void poly(const struct Gfx *g, float x0, float y0, float x1, float y1, float z, int c) {
    GVtx v[6];
    int i;

    SDL_zeroa(v);
    for (i = 0; i < 6; i++) {
        int k = "012132"[i] - '0';

        v[i].x = k & 1 ? x1 : x0, v[i].y = k >> 1 ? y1 : y0, v[i].z = z;
        v[i].r = (uint8_t)c, v[i].g = (uint8_t)(c / 2), v[i].b = 60;
    }
    g->triangles(v, 6, 0, 0, 319, 239, -1);
}

/* the same picture three times: filtered, not filtered and indexed; then a colour over it, and clear pixels */
static const UiDrawList *ui_list(void) {
    static UiVtx v[18];
    static UiBatch b[3];
    static UiTex t[3];
    static uint32_t px[16 * 12], pal[256];
    static uint8_t ix[16 * 12];
    static const UiDrawList l = {.v = v, .nv = 18, .b = b, .nb = 3};
    int i, k;

    if (b[0].count != 0) {
        return &l;
    }
    for (i = 0; i < 256; i++) {
        unsigned a = i == 0 ? 0 : i % 3 ? 255 : 128;

        pal[i] = (uint32_t)(i * a / 255 | (255 - i) * a / 255 << 8 | (i * 7 & 255) * a / 255 << 16 | a << 24);
    }
    for (i = 0; i < 16 * 12; i++) {
        ix[i] = (uint8_t)(i % 16 < 3 ? 0 : i + 60), px[i] = pal[ix[i]];
    }
    for (k = 0; k < 3; k++) {
        UiTex x = {.w = 16, .h = 12, .px = k < 2 ? (uint8_t *)px : NULL, .ix = k < 2 ? NULL : ix, .pal = k < 2 ? NULL : pal, .gen = 1, .dy0 = 12, .nearest = k > 0};

        t[k] = x;
        for (i = 0; i < 6; i++) {
            int c = "012132"[i] - '0';
            UiVtx p = {20.0f + k * 205 + (c & 1) * 190, 100.0f + (c >> 1) * 200, (float)(c & 1), (float)(c >> 1), c == 3 ? 0xFF8080FFu : 0xFFFFFFFFu};

            v[k * 6 + i] = p;
        }
        b[k] = (UiBatch){k * 6, 6, &t[k], {0, 0, 640, 480}};
    }
    return &l;
}

enum { SC_TRI, SC_INST, SC_FIXED, SC_MODEL, SC_PART, SC_LEAF, SC_HIDDEN, SC_TRODDEN, SC_FOG, SC_FIELD, SC_FREED, SC_KEPT, SC_UI, SC_TILE, SC_SEAM, SC_SCENE, SC_WIRE, SC_SKIN, SC_FLAT, SC_N };
static const char *const NAMES[SC_N] = {"triangles", "billboards", "flat", "model", "particles", "leaves", "hidden", "trodden", "fog", "field", "freed", "kept", "interface", "tile", "seam", "tables", "wire", "skin", "depth of 2D"};

/* Models through platform/scene.c as the game hands them over: a box under the lights with a texture of VRAM and its shadow, and a pane of
   each blending before it; the box's edges; a box of two bones with an image of its own; the box again with 2D before and behind it */
static void tables(const struct Gfx *g, int sc) {
    typedef struct { int16_t m[3][3], pad; int32_t t[3]; } Place;
    static int16_t v[1 + 2 + 3 * 24], n[3 * 7] = {6, 0, 0, 0, 0, -4096, 0, 0, 4096, 0, -4096, 0, 0, 4096, 0, -4096, 0, 0, 4096, 0, 0};
    static uint8_t cmd[1024], bones[24][8];
    static uint16_t uv[2 * 4 * 32];
    static uint32_t ot[4096], prims[256];
    static const uint8_t F[6][4] = {{0, 1, 2, 3}, {5, 4, 7, 6}, {4, 5, 0, 1}, {2, 3, 6, 7}, {4, 0, 6, 2}, {1, 5, 3, 7}};
    Place at[2] = {{{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, 0, {0, 0, 0}}, {{{2896, -2896, 0}, {2896, 2896, 0}, {0, 0, 4096}}, 0, {-300, -350, 0}}};
    NativeSceneMesh m = {.vertices = (void *)v, .normals = (void *)n, .commands = (void *)cmd, .id = v, .place = (void *)at, .count = 1, .color = -1, .hires = -1, .x = 512};
    uint32_t *prim = prims, *p;
    uint8_t *c = cmd;
    int i, k;

    v[0] = 24, n[0] = 6;
    for (i = 0; i < 8; i++) { /* the box, standing on the ground */
        v[3 + 3 * i] = i & 1 ? 500 : -500, v[4 + 3 * i] = i & 2 ? 0 : -900, v[5 + 3 * i] = i & 4 ? 500 : -500;
        bones[i][0] = 0, bones[i][1] = 1, bones[i][4] = i & 2 ? 255 : 0, bones[i][5] = i & 2 ? 0 : 255;
    }
    for (i = 0; i < 16; i++) { /* the panes */
        v[27 + 3 * i] = (int16_t)(-900 + (i >> 2) * 450 + (i & 1) * 350), v[28 + 3 * i] = i & 2 ? -200 : -700, v[29 + 3 * i] = -900;
    }
    *c++ = 0x81, *c++ = 0x91, *c++ = 0xC1, *c++ = 0xD0, *c++ = 0xE0;
    *c++ = 1, *c++ = 0, *c++ = 0, *c++ = 0, *c++ = 0, *c++ = 240, *c++ = 0;
    for (i = 0; i < 12; i++) { /* each face both ways round: one is its back */
        *c++ = 0;
        for (k = 0; k < 4; k++) {
            *c++ = F[i >> 1][k ^ (i & 1)];
        }
        for (k = 0; k < 4; k++) {
            *c++ = (uint8_t)(i >> 1);
        }
        for (k = 0; k < 4; k++) {
            *c++ = (uint8_t)((k ^ (i & 1)) & 1 ? 63 : 0), *c++ = (uint8_t)((k ^ (i & 1)) & 2 ? 63 : 0);
            uv[(i * 4 + k) * 2] = (uint16_t)((k ^ (i & 1)) & 1 ? 64 : 0), uv[(i * 4 + k) * 2 + 1] = (uint16_t)((k ^ (i & 1)) & 2 ? 64 : 0);
        }
    }
    if (sc == SC_SCENE) {
        *c++ = 0x90, *c++ = 0xC0;
        for (i = 0; i < 8; i++) {
            *c++ = (uint8_t)(0xE1 + (i >> 1));
            *c++ = 1, *c++ = 0, *c++ = 0, *c++ = 0, *c++ = 0, *c++ = 240, *c++ = 0;
            *c++ = 2, *c++ = 200, *c++ = 120, *c++ = 40;
            *c++ = 0;
            for (k = 0; k < 4; k++) {
                *c++ = (uint8_t)(8 + (i >> 1) * 4 + (k ^ (i & 1)));
            }
        }
    }
    *c = 0xFF;
    m.shadow = sc == SC_SCENE, m.wire = sc == SC_WIRE;
    if (sc == SC_SKIN) {
        m.bones = (void *)bones, m.count = 2, m.uv = uv, m.hires = 0;
    }
    for (i = 0; i < 4096; i++) {
        ot[i] = i ? (uint32_t)(uintptr_t)&ot[i - 1] & 0xFFFFFF : 0xFFFFFF;
    }
    scene_reset(), native_scene_start(), native_scene_begin();
    if (!native_scene_mesh(&m, ot, 12)) {
        printf("%s: not taken\n", g->name);
    }
    native_scene_flush(ot, 12, 0, &prim, prims + 256);
    native_scene_end();
    poly(g, 0, 0, 319, 239, 0, 90); /* the ground */
    for (p = prims; p < prim; p += 3) {
        scene_run(p[1] & 0xFFFFFF, p[2]);
    }
    if (sc == SC_FLAT) { /* the table's walk at two depths, one on each side of the box */
        unsigned tex = 0;

        scene_entry(&ot[3600 / 64]), g->image(s_white, &tex, 60, 80, 150, 110, 0, 0, 0, 319, 239);
        scene_entry(&ot[1500 / 64]), g->image(s_white, &tex, 150, 130, 260, 160, 0, 0, 0, 319, 239);
        g->image_free(&tex);
    }
    scene_table_end();
}

static void scene(const struct Gfx *g, int sc) {
    static const float FOG[5] = {200, 40, 40, 1, -0.5f};
    unsigned tex = 0, tex2 = 0, buf;
    PCam cam = {{{1, 0, 0, 0}, {0, 0.9f, 0.3f, 300}, {0, -0.3f, 0.9f, 3000}}, 350, 160, 120, 1, 1234, 1, 0, 0, {9, 5}};
    PInst in[12];
    int i;

    s_battle = sc != SC_FIELD;
    g->sync(0);
    g->depth_clear();
    if (sc == SC_HIDDEN || sc == SC_FIELD) {
        poly(g, 60, 0, 150, 239, 1500, 200); /* a wall of the stage's before half of them */
    }
    if (sc >= SC_SCENE) {
        tables(g, sc);
        return;
    }
    if (sc == SC_TILE) { /* the widescreen field's own tiles (field_tiles.c), over a flat 2D ground as the game's */
        static unsigned char pix[128 * 128];
        unsigned short clut[256] = {0, 0x001F, 0x03E0};

        poly(g, 0, 0, 319, 239, 0, 40);
        SDL_memset(pix, 1, sizeof pix / 2), SDL_memset(pix + sizeof pix / 2, 2, sizeof pix / 2);
        for (i = 0; i < 3; i++) { /* the three slots */
            native_field_tile_load(i, clut, pix, 64, 128);
            field_tile_draw(0x808080, i, 10 + i * 100.0f, 40, 100 + i * 100.0f, 200, 0, 0, 128, 128, 0, 0, 319, 239);
        }
        return;
    }
    if (sc == SC_SEAM) { /* such a tile beside one of the game's own, their edge inside a pixel, under an upscaler's jitter: no gap between */
        static unsigned char pix[128 * 128];
        unsigned short clut[256] = {0, 0x001F};

        DXS.jit_px[0] = 0.45f, DXS.jit_px[1] = 0;
        SDL_memset(pix, 1, sizeof pix);
        native_field_tile_load(0, clut, pix, 64, 128);
        poly(g, 0, 0, 319, 239, 0, 40);
        poly(g, 10, 40, 100.2f, 200, 0, 220);
        field_tile_draw(0x808080, 0, 100.2f, 40, 200, 200, 0, 0, 128, 128, 0, 0, 319, 239);
        DXS.jit_px[0] = 0;
        return;
    }
    poly(g, 0, 0, 319, 239, 20000, 40);
    g->depth_save();
    g->depth_clear();
    if (sc == SC_TRODDEN) {
        poly(g, 120, 100, 210, 160, 3000, 220); /* a fighter among the grass */
    }
    g->depth_models();
    for (i = 0; i < 12; i++) {
        PInst p = {{(float)(i % 4) * 500 - 800, 0, (float)(i / 4) * 600 - 500}, 260, 420, i % 3 * 0.8f, i * 25.0f, sc == SC_FIXED, {200, (Uint8)(150 + i * 8), 180, 255}};

        in[i] = p;
    }
    if (sc == SC_TRI || sc == SC_FIELD) {
        PropVtx v[6];

        for (i = 0; i < 6; i++) {
            int k = "012132"[i] - '0';
            PropVtx p = {k & 1 ? 260.0f : 40.0f, k >> 1 ? 200.0f : 30.0f, 2500, (float)(k & 1), (float)(k >> 1), 255, 220, 200, 255};

            v[i] = p;
        }
        g->props(s_img, &tex, v, 6, 10, 10, 300, 220, NULL);
    } else if (sc == SC_MODEL) {
        float m[36 * 8];
        PModel t[3] = {{{-700, 0, 0}, 4, 30, 1, 1, 0, {1, 0.8f, 0.6f, 1}}, {{0, 0, 300}, 5, 75, 0, 1, 0, {0.7f, 1, 0.8f, 1}}, {{700, 0, -300}, 3, 10, 0.5f, 1, 0, {1, 1, 1, 1}}};
        GMesh mesh = {0};

        for (i = 0; i < 36; i++) { /* a box */
            int f = i / 6, k = "012132"[i % 6] - '0', ax = f / 2, s = f % 2 ? 1 : -1;
            float p[3], n[3] = {0, 0, 0};

            p[ax] = s * 50.0f, p[(ax + 1) % 3] = k & 1 ? 50 : -50, p[(ax + 2) % 3] = k >> 1 ? 50 : -50, n[ax] = (float)s;
            SDL_memcpy(&m[i * 8], p, 12), m[i * 8 + 3] = (float)(k & 1), m[i * 8 + 4] = (float)(k >> 1), SDL_memcpy(&m[i * 8 + 5], n, 12);
        }
        g->mesh_make(&mesh, m, 36);
        buf = g->buf_make(t, sizeof t);
        g->props_model(s_img, &tex, &mesh, -50, 100, buf, 0, 1, &cam, 0, 0, 319, 239, NULL);
        g->props_model(s_img, &tex, &mesh, -50, 100, buf, 1, 2, &cam, 0, 0, 319, 239, NULL); /* from the middle of the table */
        g->inst_free(buf);
    } else if (sc == SC_PART || sc == SC_LEAF) {
        PPart p = {{0, 0, 0}, 1500, 2000, 1, 0.5f, 300, {120, 240}, 20, {255, 180, 120}, 1, 80, sc == SC_LEAF};

        g->props_part(sc == SC_LEAF ? s_white : s_img, &tex, &p, &cam, 0, 0, 319, 239, NULL);
    } else {
        if (sc == SC_FREED) { /* its texture's place is taken by another image's */
            g->image(s_white, &tex, 0, 0, 20, 20, 0, 0, 0, 319, 239);
            g->image_free(&tex);
            if (tex != 0) {
                printf("%s: image_free left %u\n", g->name, tex);
            }
        }
        buf = g->inst_make(in, 12);
        g->props_inst(s_img, &tex, buf, 0, 5, &cam, 0, 0, 319, 239, sc == SC_FOG ? FOG : NULL);
        g->props_inst(s_img, &tex, buf, 5, 7, &cam, 0, 0, 319, 239, sc == SC_FOG ? FOG : NULL);
        g->image(s_white, &tex2, 280, 10, 310, 40, 0, 0, 0, 319, 239);
        if (sc == SC_FREED) { /* a picture that changes as it shows: each draw has the pixels it was given last */
            SDL_Surface *pic = SDL_CreateSurface(5, 4, SDL_PIXELFORMAT_RGBA32);
            unsigned tex3 = 0;
            int k, p;

            for (k = 0; k < 2; k++) {
                for (p = 0; p < 20; p++) {
                    ((Uint32 *)pic->pixels)[p] = (p + k) % 3 == 0 ? 0 : p % 5 == 0 ? 0x70A0A0A0 : k ? 0xFF20C0FF : 0xFFFF8040; /* none, see-through, solid */
                }
                if (!g->image_update(pic, &tex3)) {
                    printf("%s: image_update failed\n", g->name);
                }
                g->image(pic, &tex3, 20 + k * 60, 150, 70 + k * 60, 190, 0, 0, 0, 319, 239);
            }
            g->image_free(&tex3);
            SDL_DestroySurface(pic);
        }
        g->inst_free(buf);
    }
    g->image_free(&tex), g->image_free(&tex2);
}

static SDL_Surface *s_shot[2][SC_N];

static int draw_all(const struct Gfx *g, int which) {
    SDL_Window *w = SDL_CreateWindow(g->name, 640, 480, g->window_flags() | SDL_WINDOW_BORDERLESS | SDL_WINDOW_HIDDEN);
    int sc, i;

    s_now = g, s_hires = 0;
    if (w == NULL || !g->init(w)) {
        printf("%s: not here: %s\n", g->name, SDL_GetError());
        return 0;
    }
    g->sync(1);
    for (sc = 0; sc < SC_N; sc++) {
        for (i = 0; i < 3; i++) { /* both frames in flight */
            SDL_Event e;

            while (SDL_PollEvent(&e)) {
            }
            scene(g, sc);
            s_ui = sc == SC_UI ? ui_list() : NULL;
            g->present(sc == SC_KEPT ? s_menu : NULL, i == 0, i == 2 ? &s_shot[which][sc] : NULL);
        }
    }
    return 1;
}

int main(int argc, char **argv) {
    const char *dir = SDL_getenv("DW3_SHOTS");
    int sc, bad = 0;

    (void)argc, (void)argv;
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("no video: %s\n", SDL_GetError());
        return 1;
    }
    g_disp.disp.w = 320, g_disp.disp.h = 240;
    for (sc = 0; sc < 16; sc++) { /* a texture of 16 colours at 512,0 and its CLUT at 512,240: checks of 8 */
        g_vram[240 * VRAM_W + 512 + sc] = (uint16_t)(sc * 2 | (31 - sc) << 5 | 12 << 10 | (sc == 15 ? 0x8000 : 0)); /* (half of the checks are see-through) */
    }
    for (sc = 0; sc < 64 * 16; sc++) {
        g_vram[(sc >> 4) * VRAM_W + 512 + (sc & 15)] = (uint16_t)(((sc >> 7 ^ sc >> 1) & 1 ? 0xFFFF : 0x1111) & ((sc & 15) == 0 ? 0xFFF7 : 0xFFFF));
    }
    s_img = picture(64, 64, 0), s_white = picture(1, 1, 1);
    s_menu = SDL_CreateSurface(1280, 960, SDL_PIXELFORMAT_ABGR8888);
    SDL_FillSurfaceRect(s_menu, &(SDL_Rect){100, 100, 300, 200}, 0xFF20C0F0u);
    if (!dx_available() || !draw_all(&GFX_GL, 0) || !draw_all(&GFX_D3D12, 1)) {
        puts("the two renderers are not here");
        return 1;
    }
    for (sc = 0; sc < SC_N; sc++) {
        SDL_Surface *a = s_shot[0][sc] ? SDL_ConvertSurface(s_shot[0][sc], SDL_PIXELFORMAT_RGBA32) : NULL, *b = s_shot[1][sc] ? SDL_ConvertSurface(s_shot[1][sc], SDL_PIXELFORMAT_RGBA32) : NULL;
        int x, y, c, off = 0, drawn = 0, ok;

        if (a == NULL || b == NULL || a->w != b->w || a->h != b->h) {
            printf("FAIL %s: no pictures\n", NAMES[sc]), bad++;
            continue;
        }
        for (y = 0; y < a->h; y++) {
            for (x = 0; x < a->w; x++) {
                const Uint8 *p = (Uint8 *)a->pixels + y * a->pitch + x * 4, *q = (Uint8 *)b->pixels + y * b->pitch + x * 4, *o = (Uint8 *)a->pixels + a->pitch + 4;
                int d = 0, e = 0;

                for (c = 0; c < 3; c++) {
                    d = SDL_max(d, SDL_abs(p[c] - q[c])), e = SDL_max(e, SDL_abs(p[c] - o[c]));
                }
                off += d > 24, drawn += e > 24;
            }
        }
        /* edges may fall a pixel apart: under 0.5%; and something over the ground (the pixel at 1, 1), the same in both renderers or not */
        ok = off * 200 < a->w * a->h && drawn * 100 > a->w * a->h;
        for (c = 0; sc == SC_TILE && c < 6; c++) { /* each slot's tile there, its top red and its bottom green */
            const Uint8 *p = (Uint8 *)a->pixels + (c < 3 ? 80 : 160) * a->h / 240 * a->pitch + (55 + c % 3 * 100) * a->w / 320 * 4;

            ok &= p[c < 3 ? 0 : 1] > 200 && p[c < 3 ? 1 : 0] < 60;
        }
        for (x = a->w * 90 / 320; sc == SC_SEAM && x < a->w * 110 / 320; x++) {
            ok &= ((Uint8 *)a->pixels)[a->h / 2 * a->pitch + x * 4] > 150 && ((Uint8 *)b->pixels)[b->h / 2 * b->pitch + x * 4] > 150;
        }
        printf("%s %s: %.2f%% of the pixels differ, %.1f%% drawn\n", ok ? "ok  " : "FAIL", NAMES[sc], off * 100.0 / (a->w * a->h), drawn * 100.0 / (a->w * a->h));
        bad += !ok;
        if (!ok || dir != NULL) {
            char path[1100];

            SDL_snprintf(path, sizeof path, "%s/%s_gl.png", dir ? dir : ".", NAMES[sc]), SDL_SavePNG(a, path);
            SDL_snprintf(path, sizeof path, "%s/%s_dx.png", dir ? dir : ".", NAMES[sc]), SDL_SavePNG(b, path);
        }
    }
    return bad;
}
