/* UI theme adapter: the field's minimap (theme screens "field_minimap", the corner's, and "field_minimap_full"). The patched field pushes a
   NativeUiMinimap every frame the player has the controls (include/native_ui_minimap.h) and the ground of each new map; the map is drawn
   here, as image values of two looks a theme chooses from: minimap.pixel, the original's (a pixel a unit, the colours and the rings of the
   Tree Boots' radar), and minimap.smooth (three pixels a unit, smooth edges). The encounter sensor's pulse and the boots' hint are rings in it.
   Cardmon's zone is a disc with a card on its rim, or the card alone at the side while the zone is out of the corner's map. */
#include <SDL3/SDL.h>
#include <stddef.h>
#include "ui_game.h"
#include "ui_int.h"
#include "ui_cards.h"
#include "platform.h"
#include "card_back.h"
#include "../include/native_ui_minimap.h"

#define SHOW_MS 120  /* the screen outlives its last push by this */
#define HINT_MS 2000 /* the boots' hint, as the game's own (0x78 frames) */
#define SCALE 12.0f  /* the corner's: the field's pixels a unit */
#define K 3          /* the smooth look's pixels a unit */
#define BIT_L2 8

/* the map's window in units: the corner's, then the whole map's two widths */
enum { SMOOTH_W = 72, SMOOTH_H = 54, PIXEL_W = 70, PIXEL_H = 56, FULL_W = 214, FULL_WIDE = 280, FULL_H = 168 };

typedef struct { /* the ground drawn at some scale, a byte a pixel */
    int w, h;
    float s; /* the field's pixels one of its takes */
    float x0, y0;
    uint8_t *land, *edge;
} Raster;

typedef struct { /* an image being drawn */
    uint8_t *px;
    int w, h;      /* its pixels */
    int k;         /* pixels a unit */
    int lip;       /* pixels round the map (the smooth look's sensor line) */
    float f, x0, y0; /* a unit in the field's pixels; the field's place of its top left */
} View;

enum { SMOOTH, PIXEL, SMOOTH_FULL, PIXEL_FULL, IMAGES };
static struct {
    UiTex *tex;
    Raster r;
    int map;      /* the map r was made of */
    int tick;     /* drawn this tick of the pulse, with this push */
    NativeUiMinimap m;
    uint8_t *base; /* the whole smooth map without signs */
} s_img[IMAGES];

static NativeUiMinimap s_m;
static Uint64 s_at, s_hint_at, s_hint_start;
static int s_hint_level, s_hint_x, s_hint_y, s_up;
static uint8_t *s_ground;
static int s_gw, s_gh, s_map; /* s_map: counts the maps */
static int s_bx0, s_by0, s_bx1, s_by1; /* the ground's box, the field's pixels */
static int s_boxed;
static float s_phase; /* of the pulse, 0 to 1 */

/* a cycle in seconds: the rhythms of the Tree Boots' hint (a palette row of its ten each 12, 6 and 3 frames) */
static const float PERIOD[3] = {2.0f, 1.0f, 0.5f};

void native_ui_minimap(const NativeUiMinimap *m) {
    s_m = *m;
    s_at = SDL_GetTicks();
}

unsigned char *native_minimap_ground(int w, int h) {
    uint8_t *g = w > 0 && h > 0 ? SDL_calloc((size_t)w, (size_t)h) : NULL;

    SDL_free(s_ground);
    s_ground = g, s_gw = g != NULL ? w : 0, s_gh = g != NULL ? h : 0, s_boxed = 0;
    s_map++;
    s_hint_at = 0;
    return g;
}

static int up(void) {
    return s_at != 0 && SDL_GetTicks() - s_at < SHOW_MS && s_ground != NULL;
}

int native_minimap_hint(int level, int x, int y) {
    Uint64 now = SDL_GetTicks();

    if (!s_up) return 0;
    if (now - s_hint_at > 100 || x != s_hint_x || y != s_hint_y) s_hint_start = now;
    s_hint_at = now, s_hint_level = SDL_clamp(level, 0, 2), s_hint_x = x, s_hint_y = y;
    return 1;
}

static int hinting(void) {
    Uint64 now = SDL_GetTicks();

    return now - s_hint_at < 100 && now - s_hint_start < HINT_MS;
}

/* --- the ground --- */
static int ground(int x, int y) { /* in its 2 x 2 pixels */
    return x >= 0 && y >= 0 && x < s_gw && y < s_gh && s_ground[y * s_gw + x];
}

static void box(void) {
    int x, y;

    if (s_boxed) return;
    s_boxed = 1, s_bx0 = s_gw, s_by0 = s_gh, s_bx1 = 0, s_by1 = 0;
    for (y = 0; y < s_gh; y++) {
        for (x = 0; x < s_gw; x++) {
            if (s_ground[y * s_gw + x]) s_bx0 = SDL_min(s_bx0, x), s_bx1 = SDL_max(s_bx1, x), s_by0 = SDL_min(s_by0, y), s_by1 = SDL_max(s_by1, y);
        }
    }
    if (s_bx1 < s_bx0) s_bx0 = s_by0 = 0, s_bx1 = s_gw, s_by1 = s_gh;
    s_bx0 *= 2, s_bx1 = s_bx1 * 2 + 2, s_by0 *= 2, s_by1 = s_by1 * 2 + 2;
}

/* the whole map's scale (the field's pixels a unit) in a window w wide, with a margin round the ground */
static float full_scale(int w) {
    box();
    return SDL_max(3.2f, SDL_max((s_bx1 - s_bx0 + 150) / (float)w, (s_by1 - s_by0 + 150) / (float)FULL_H));
}

static int full_wide(void) {
    return full_scale(FULL_WIDE) < full_scale(FULL_W) * 0.93f;
}

static int raster(Raster *r, int w, int h, float s, float x0, float y0, int pixel) {
    int n = SDL_clamp((int)SDL_ceilf(s / 2), 2, 8), x, y, i, j;
    size_t size = (size_t)w * h;
    uint8_t *p = SDL_calloc(size, 2);

    SDL_free(r->land);
    r->land = p, r->edge = p != NULL ? p + size : NULL;
    r->w = p != NULL ? w : 0, r->h = p != NULL ? h : 0, r->s = s, r->x0 = x0, r->y0 = y0;
    if (p == NULL) return 0;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            int c = 0;

            for (j = 0; j < n; j++) {
                for (i = 0; i < n; i++) {
                    c += ground((int)SDL_floorf((x0 + (x + (i + 0.5f) / n) * s) / 2), (int)SDL_floorf((y0 + (y + (j + 0.5f) / n) * s) / 2));
                }
            }
            c = c * 255 / (n * n);
            p[y * w + x] = (uint8_t)(pixel ? (c >= 128 ? 255 : 0) : c);
        }
    }
    for (y = 0; y < h; y++) { /* its rim: the land without what is a pixel in */
        for (x = 0; x < w; x++) {
            int c = p[y * w + x], m = c;

            for (j = -1; j <= 1 && c; j++) {
                for (i = -1; i <= 1; i++) {
                    int X = x + i, Y = y + j;

                    if (pixel && i && j) continue;
                    m = SDL_min(m, X < 0 || Y < 0 || X >= w || Y >= h ? 0 : p[Y * w + X]);
                }
            }
            r->edge[y * w + x] = (uint8_t)(c - m);
        }
    }
    return 1;
}

/* --- drawing: straight colours and alpha, premultiplied at the end --- */
typedef struct {
    uint8_t r, g, b;
} Col;

static void blend(uint8_t *p, Col c, int a) { /* a 0-255; what is drawn over glass is solid */
    p[0] = (uint8_t)(p[0] + (c.r - p[0]) * a / 255);
    p[1] = (uint8_t)(p[1] + (c.g - p[1]) * a / 255);
    p[2] = (uint8_t)(p[2] + (c.b - p[2]) * a / 255);
    p[3] = (uint8_t)SDL_max(p[3], a);
}

static int in_tri(const float *t, float x, float y) {
    float a = (t[2] - t[0]) * (y - t[1]) - (t[3] - t[1]) * (x - t[0]), b = (t[4] - t[2]) * (y - t[3]) - (t[5] - t[3]) * (x - t[2]),
          c = (t[0] - t[4]) * (y - t[5]) - (t[1] - t[5]) * (x - t[4]);

    return (a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0);
}

enum { DISC, DIAMOND, TRIS };
/* A shape round X, Y (units from the map's corner), r its reach; TRIS: n triangles of 6 numbers each in tri, units too */
static void shape(const View *v, int kind, float X, float Y, float r, const float *tri, int n, Col c) {
    int x0 = (int)SDL_floorf((X - r) * v->k) + v->lip, x1 = (int)SDL_ceilf((X + r) * v->k) + v->lip, y0 = (int)SDL_floorf((Y - r) * v->k) + v->lip,
        y1 = (int)SDL_ceilf((Y + r) * v->k) + v->lip, x, y, i, t;

    for (y = SDL_max(y0, v->lip); y < SDL_min(y1, v->h - v->lip); y++) {
        for (x = SDL_max(x0, v->lip); x < SDL_min(x1, v->w - v->lip); x++) {
            int in = 0;

            for (i = 0; i < 16; i++) {
                float ux = (x - v->lip + (i % 4 + 0.5f) / 4) / v->k, uy = (y - v->lip + (i / 4 + 0.5f) / 4) / v->k, dx = ux - X, dy = uy - Y;

                if (kind == DISC) in += dx * dx + dy * dy <= r * r;
                else if (kind == DIAMOND) in += SDL_fabsf(dx) + SDL_fabsf(dy) <= r;
                else for (t = 0; t < n; t++) {
                    if (in_tri(tri + t * 6, ux, uy)) {
                        in++;
                        break;
                    }
                }
            }
            if (in) blend(v->px + ((size_t)y * v->w + x) * 4, c, in * 255 / 16);
        }
    }
}

static float unit_x(const View *v, int x) {
    return ((float)x - v->x0) / v->f;
}

static float unit_y(const View *v, int y) {
    return ((float)y - v->y0) / v->f;
}

/* A place out of the window (or within m of its sides) goes to the side, on the line from the middle; 1: it was in */
static int clamp_to(const View *v, float *X, float *Y, float m) {
    float hw = (v->w - 2 * v->lip) / 2.0f / v->k, hh = (v->h - 2 * v->lip) / 2.0f / v->k, dx = *X - hw, dy = *Y - hh, q;

    if (SDL_fabsf(dx) <= hw - m && SDL_fabsf(dy) <= hh - m) return 1;
    q = SDL_min(dx != 0 ? (hw - m) / SDL_fabsf(dx) : 1e9f, dy != 0 ? (hh - m) / SDL_fabsf(dy) : 1e9f);
    *X = hw + dx * q, *Y = hh + dy * q;
    return 0;
}

/* in a w x h box with its corners cut by a stair of cut units (tools/ui_frames.py's) */
static int inside(int x, int y, int w, int h, int cut) {
    return x >= 0 && y >= 0 && x < w && y < h && SDL_min(x, w - 1 - x) + SDL_min(y, h - 1 - y) >= cut;
}

/* Cardmon's card: on top of its zone, or at the side (m from it) while that is out of the window. 1: the zone's middle, Zx Zy, is in sight */
static int card_at(const View *v, const NativeUiMinimap *m, float margin, float out, float *X, float *Y, float *Zx, float *Zy) {
    float x, y;
    int in;

    x = *Zx = unit_x(v, m->cardmon_x), y = *Zy = unit_y(v, m->cardmon_y);
    in = clamp_to(v, &x, &y, 0);
    *X = *Zx, *Y = in ? *Zy - NUI_MM_ZONE / v->f : *Zy;
    clamp_to(v, X, Y, in ? margin : out);
    return in;
}

/* what pulses: the boots' tree or the sensor, 0 for nothing. level 0-2, phase 0-1 and the place */
static int pulse(const NativeUiMinimap *m, int *level, float *phase, int *x, int *y) {
    if (hinting()) {
        float t = (float)(SDL_GetTicks() - s_hint_start) / 1000.0f / PERIOD[s_hint_level];

        *level = s_hint_level, *phase = t - SDL_floorf(t), *x = s_hint_x, *y = s_hint_y;
        return 2;
    }
    if (m->level <= 0) return 0;
    *level = SDL_min(m->level, 3) - 1, *phase = s_phase, *x = m->x, *y = m->y;
    return 1;
}

/* --- the smooth look --- */
static const Col NIGHT = {8, 10, 48}, RIM = {142, 214, 255}, DARK = {0, 0, 41}, WHITE = {255, 255, 255}, GOLD = {255, 216, 74}, GOAL = {255, 112, 40}, CARDMON = {255, 118, 222};
static const Col SENSOR[3] = {{52, 240, 168}, {255, 216, 74}, {255, 55, 13}};
static const Col CLIMB = {64, 226, 196}, DROP = {186, 140, 255};

static void smooth_ground(const View *v, const Raster *r, int ox, int oy) {
    int x, y;

    for (y = v->lip; y < v->h - v->lip; y++) {
        int q = (y - v->lip) * 255 / (v->h - 2 * v->lip);
        Col land = {(uint8_t)(58 - 24 * q / 255), (uint8_t)(110 - 36 * q / 255), (uint8_t)(214 - 44 * q / 255)};

        for (x = v->lip; x < v->w - v->lip; x++) {
            uint8_t *p = v->px + ((size_t)y * v->w + x) * 4;
            int X = x - v->lip + ox, Y = y - v->lip + oy, in = X >= 0 && Y >= 0 && X < r->w && Y < r->h, a = in ? r->land[Y * r->w + X] : 0,
                e = in ? r->edge[Y * r->w + X] : 0;

            p[0] = NIGHT.r, p[1] = NIGHT.g, p[2] = NIGHT.b, p[3] = 0;
            if (a) blend(p, land, a);
            if (e) blend(p, RIM, e);
            p[3] = (uint8_t)(205 + a * 30 / 255);
        }
    }
}

static void smooth_rings(const View *v, float X, float Y, int level, float phase) {
    uint8_t al[35 * K + 1]; /* by the distance in pixels */
    int x, y, i, k, R = 35 * K, cx = (int)(X * v->k) + v->lip, cy = (int)(Y * v->k) + v->lip;

    for (i = 0; i <= R; i++) {
        float d = (float)i / K, a = 0;

        for (k = 0; k < 2; k++) { /* two, half a cycle apart */
            float z = phase + k * 0.5f, r, e;

            z -= SDL_floorf(z), r = 3 + z * 31, e = (d - r) / 0.8f;
            a = SDL_max(a, SDL_expf(-e * e) * SDL_powf(1 - z, 0.8f) * 0.95f);
            if (d < r) a = SDL_max(a, SDL_expf((d - r) / 7) * (1 - z) * 0.38f);
        }
        al[i] = (uint8_t)(a * 255);
    }
    for (y = SDL_max(cy - R, v->lip); y <= SDL_min(cy + R, v->h - v->lip - 1); y++) {
        for (x = SDL_max(cx - R, v->lip); x <= SDL_min(cx + R, v->w - v->lip - 1); x++) {
            int d = (int)(SDL_sqrtf((float)((x - cx) * (x - cx) + (y - cy) * (y - cy))) + 0.5f);

            if (d <= R && al[d]) blend(v->px + ((size_t)y * v->w + x) * 4, SENSOR[level], al[d]);
        }
    }
}

static void smooth_zone(const View *v, const NativeUiMinimap *m) {
    float R = NUI_MM_ZONE / v->f * v->k, X = unit_x(v, m->cardmon_x) * v->k + v->lip, Y = unit_y(v, m->cardmon_y) * v->k + v->lip;
    int x, y;

    for (y = SDL_max((int)(Y - R) - 2, v->lip); y < SDL_min((int)(Y + R) + 3, v->h - v->lip); y++) {
        for (x = SDL_max((int)(X - R) - 2, v->lip); x < SDL_min((int)(X + R) + 3, v->w - v->lip); x++) {
            float dx = x + 0.5f - X, dy = y + 0.5f - Y, d = SDL_sqrtf(dx * dx + dy * dy), q = d / R,
                  rim = SDL_clamp(1.6f - SDL_fabsf(d - R), 0, 1) * 0.95f, a = SDL_max(rim, d < R ? 0.2f + 0.16f * q * q : 0);

            if (a > 0) blend(v->px + ((size_t)y * v->w + x) * 4, CARDMON, (int)(a * 255));
        }
    }
}

/* the player: an arrowhead with a notch, two triangles */
static void smooth_arrow(const View *v, float X, float Y, int dir, float tip, float wing, float notch, Col c) {
    float a = SDL_PI_F / 2 + (dir & 7) * SDL_PI_F / 4, w = 2.45f, t[12];
    float p[4][2] = {{X + SDL_cosf(a) * tip, Y + SDL_sinf(a) * tip},
                     {X + SDL_cosf(a + w) * wing, Y + SDL_sinf(a + w) * wing},
                     {X - SDL_cosf(a) * notch, Y - SDL_sinf(a) * notch},
                     {X + SDL_cosf(a - w) * wing, Y + SDL_sinf(a - w) * wing}};
    int i;

    for (i = 0; i < 2; i++) {
        t[i] = p[0][i], t[2 + i] = p[1][i], t[4 + i] = p[2][i];
        t[6 + i] = p[0][i], t[8 + i] = p[2][i], t[10 + i] = p[3][i];
    }
    shape(v, TRIS, X, Y, SDL_max(tip, wing) + 0.5f, t, 2, c);
}

static void smooth_box(const View *v, float x0, float y0, float x1, float y1, Col c) {
    float t[12] = {x0, y0, x1, y0, x1, y1, x0, y0, x1, y1, x0, y1};

    shape(v, TRIS, (x0 + x1) / 2, (y0 + y1) / 2, SDL_max(x1 - x0, y1 - y0) / 2 + 0.5f, t, 2, c);
}

/* a ladder from its foot (X, Y) up h units (no shorter than a sign), or a ledge's triangle down */
static void smooth_step(const View *v, float X, float Y, float h, int kind) {
    if (kind == NUI_MM_LADDER) {
        float L = SDL_max(h, 4.5f), y0 = Y - (h + L) / 2, y1 = y0 + L;
        int n = SDL_max(2, (int)(L / 1.5f + 0.5f)), j;

        smooth_box(v, X - 2.5f, y0 - 0.7f, X + 2.5f, y1 + 0.7f, DARK);
        smooth_box(v, X - 1.8f, y0, X - 0.95f, y1, CLIMB), smooth_box(v, X + 0.95f, y0, X + 1.8f, y1, CLIMB);
        for (j = 0; j < n; j++) smooth_box(v, X - 1.8f, y0 + (j + 0.5f) * L / n - 0.35f, X + 1.8f, y0 + (j + 0.5f) * L / n + 0.35f, CLIMB);
    } else {
        float t[6];
        int j;

        for (j = 0; j < 2; j++) {
            float r = j ? 2.5f : 3.6f;

            t[0] = X, t[1] = Y + r, t[2] = X - r, t[3] = Y - r * 0.75f, t[4] = X + r, t[5] = Y - r * 0.75f;
            shape(v, TRIS, X, Y, r + 0.5f, t, 1, j ? DROP : DARK);
        }
    }
}

/* Cardmon's card: the back of the cards (card_back.c), w x h units round X, Y, in a dark rim. Narrower than the picture, which the card
   game's own cards widen: a real card is 92 x 127 */
static void card(const View *v, float X, float Y, float w, float h, float rim) {
    enum { N = 6 }; /* takes a pixel, each way */
    float hw = w / 2 + rim, hh = h / 2 + rim;
    int x0 = (int)SDL_floorf((X - hw) * v->k) + v->lip, x1 = (int)SDL_ceilf((X + hw) * v->k) + v->lip, y0 = (int)SDL_floorf((Y - hh) * v->k) + v->lip,
        y1 = (int)SDL_ceilf((Y + hh) * v->k) + v->lip, x, y, i;

    for (y = SDL_max(y0, v->lip); y < SDL_min(y1, v->h - v->lip); y++) {
        for (x = SDL_max(x0, v->lip); x < SDL_min(x1, v->w - v->lip); x++) {
            int n = 0, all = 0, r = 0, g = 0, b = 0;

            for (i = 0; i < N * N; i++) {
                float dx = (x - v->lip + (i % N + 0.5f) / N) / v->k - X, dy = (y - v->lip + (i / N + 0.5f) / N) / v->k - Y;
                int u = (int)SDL_floorf((dx / w + 0.5f) * CARD_BACK_W), t = (int)SDL_floorf((dy / h + 0.5f) * CARD_BACK_H);
                uint32_t c = u >= 0 && t >= 0 && u < CARD_BACK_W && t < CARD_BACK_H ? card_back_at(u, t) : 0xFFFFFFFFu;
                int q;

                if (SDL_fabsf(dx) > hw || SDL_fabsf(dy) > hh) continue;
                if (c == 0xFFFFFFFFu) c = (uint32_t)(DARK.r << 16 | DARK.g << 8 | DARK.b);
                q = c >> 16 > (c & 255) ? 3 : 1; /* the logo's yellow counts more: it is what is left of it at this size */
                n++, all += q, r += (int)(c >> 16) * q, g += (int)(c >> 8 & 255) * q, b += (int)(c & 255) * q;
            }
            if (n) blend(v->px + ((size_t)y * v->w + x) * 4, (Col){(uint8_t)(r / all), (uint8_t)(g / all), (uint8_t)(b / all)}, n * 255 / (N * N));
        }
    }
}

static void smooth_signs(const View *v, const NativeUiMinimap *m) {
    float X, Y, b = 0.5f + 0.5f * SDL_sinf((float)(SDL_GetTicks() % 1000) / 1000.0f * 2 * SDL_PI_F);
    int i;

    for (i = 0; i < m->nsteps; i++) smooth_step(v, unit_x(v, m->step[i].x), unit_y(v, m->step[i].y), m->step[i].h / v->f, m->step[i].kind);

    for (i = 0; i < m->npeople; i++) {
        X = unit_x(v, m->person[i].x), Y = unit_y(v, m->person[i].y);
        shape(v, DISC, X, Y, 1.8f, NULL, 0, DARK), shape(v, DISC, X, Y, 1.2f, NULL, 0, WHITE);
    }
    for (i = 0; i < m->nexits; i++) {
        if (m->exit[i].goal) continue;
        X = unit_x(v, m->exit[i].x), Y = unit_y(v, m->exit[i].y);
        shape(v, DIAMOND, X, Y, 3.3f, NULL, 0, DARK), shape(v, DIAMOND, X, Y, 2.3f, NULL, 0, GOLD);
    }
    for (i = 0; i < m->nexits; i++) {
        float X0, Y0;

        if (!m->exit[i].goal) continue;
        X = X0 = unit_x(v, m->exit[i].x), Y = Y0 = unit_y(v, m->exit[i].y);
        if (!clamp_to(v, &X, &Y, 6)) { /* out of sight: at the side, with a tip toward it */
            float a = SDL_atan2f(Y0 - Y, X0 - X), t[6] = {X + SDL_cosf(a) * 5.6f, Y + SDL_sinf(a) * 5.6f, X + SDL_cosf(a + 1.1f) * 3.4f,
                                                           Y + SDL_sinf(a + 1.1f) * 3.4f, X + SDL_cosf(a - 1.1f) * 3.4f, Y + SDL_sinf(a - 1.1f) * 3.4f};

            shape(v, TRIS, X, Y, 6, t, 1, DARK);
            t[0] = X + SDL_cosf(a) * 4.9f, t[1] = Y + SDL_sinf(a) * 4.9f, t[2] = X + SDL_cosf(a + 0.9f) * 3, t[3] = Y + SDL_sinf(a + 0.9f) * 3;
            t[4] = X + SDL_cosf(a - 0.9f) * 3, t[5] = Y + SDL_sinf(a - 0.9f) * 3;
            shape(v, TRIS, X, Y, 6, t, 1, GOAL);
        }
        shape(v, DISC, X, Y, 3.7f, NULL, 0, DARK), shape(v, DISC, X, Y, 3, NULL, 0, GOAL), shape(v, DISC, X, Y, 1.1f + 0.5f * b, NULL, 0, WHITE);
    }
    if (m->cardmon) {
        float Zx, Zy;

        if (!card_at(v, m, 5.5f, 9, &X, &Y, &Zx, &Zy)) { /* a tip toward it, clear of the card's corners */
            float a = SDL_atan2f(Zy - Y, Zx - X), c = SDL_cosf(a), s = SDL_sinf(a), t[6];
            static const float TIP[2][3] = {{8.8f, 3.4f, 4.2f}, {7.8f, 3.4f, 2.9f}}; /* its point, its foot and half the foot's width */
            int j;

            for (j = 0; j < 2; j++) {
                const float *q = TIP[j];

                t[0] = X + c * q[0], t[1] = Y + s * q[0], t[2] = X + c * q[1] - s * q[2], t[3] = Y + s * q[1] + c * q[2];
                t[4] = X + c * q[1] + s * q[2], t[5] = Y + s * q[1] - c * q[2];
                shape(v, TRIS, X, Y, 9, t, 1, j ? CARDMON : DARK);
            }
        }
        card(v, X, Y, 5.8f, 8, 0.5f);
    }
    X = unit_x(v, m->x), Y = unit_y(v, m->y);
    smooth_arrow(v, X, Y, m->dir, 5.4f, 4.7f, 1.7f, DARK), smooth_arrow(v, X, Y, m->dir, 4.1f, 3.4f, 1, WHITE);
}

/* The window's cut corners, the sensor's line round it, and the colours times their alpha */
static void smooth_finish(const View *v, int sensor, int level, float phase) {
    int x, y, w = (v->w - 2 * v->lip) / v->k, h = (v->h - 2 * v->lip) / v->k, q = (int)(255 * (0.22f + 0.78f * SDL_powf(1 - phase, 1.3f)));

    for (y = 0; y < v->h; y++) {
        int Y0 = (y - v->lip + v->k) / v->k - 1, mid = Y0 >= 3 && Y0 < h - 3; /* no cut corner in this row */

        for (x = 0; x < v->w; x++) {
            uint8_t *p = v->px + ((size_t)y * v->w + x) * 4;

            if (mid && x >= v->lip && x < v->w - v->lip) {
                p[0] = (uint8_t)(p[0] * p[3] / 255), p[1] = (uint8_t)(p[1] * p[3] / 255), p[2] = (uint8_t)(p[2] * p[3] / 255);
                continue;
            }
            int X = (x - v->lip + v->k) / v->k - 1, Y = (y - v->lip + v->k) / v->k - 1, i;

            if (!inside(X, Y, w, h, 3)) {
                Col c = SENSOR[level];

                p[0] = p[1] = p[2] = p[3] = 0;
                if (sensor && inside(X + 1, Y + 1, w + 2, h + 2, 4)) p[0] = (uint8_t)(c.r * q / 255), p[1] = (uint8_t)(c.g * q / 255), p[2] = (uint8_t)(c.b * q / 255), p[3] = 255;
                continue;
            }
            for (i = 0; i < 3; i++) p[i] = (uint8_t)(p[i] * p[3] / 255);
        }
    }
}

/* --- the original's look: the radar's colours, whole pixels --- */
static const Col P_BACK = {132, 33, 214}, P_GRID = {148, 66, 231}, P_LAND = {189, 107, 181}, P_RIM = {239, 181, 231};
enum { ARROW_N = 7 };
static const char *const ARROW_DOWN[ARROW_N] = {"kkkkkkk", "kcccccK", ".kccck.", "..kck..", "...k...", ".......", "......."};
static const char *const ARROW_DIAG[ARROW_N] = {"kkkkkk.", "kcccck.", ".kccck.", "..kcck.", "...kck.", "....kk.", "......."}; /* up and right */
static const char *const G_PERSON[] = {"kkkk", "kwwk", "kwwk", "kkkk"};
static const char *const G_EXIT[] = {"..k..", ".kyk.", "kyyyk", ".kyk.", "..k.."};
static const char *const G_GOAL[2][7] = {{"..kkk..", ".krrrk.", "krwwwrk", "krwwwrk", "krwwwrk", ".krrrk.", "..kkk.."},
                                         {".......", "..kkk..", ".krrrk.", ".krwrk.", ".krrrk.", "..kkk..", "......."}};

static const char *const G_DROP[] = {".....", "kkkkk", "kvvvk", ".kvk.", "..k.."};

static void dot(const View *v, int x, int y, char c) {
    static const Col INK = {24, 8, 57}, CYAN = {90, 255, 255}, YELLOW = {255, 222, 0}, RED = {222, 0, 0}, BLUE = {0, 148, 206}, GREEN = {0, 230, 160},
                     VIOLET = {190, 120, 255};

    if (c == '.' || x < 0 || y < 0 || x >= v->w || y >= v->h) return;
    blend(v->px + ((size_t)y * v->w + x) * 4, c == 'c' ? CYAN : c == 'w' ? WHITE : c == 'y' ? YELLOW : c == 'r' ? RED : c == 'b' ? BLUE : c == 'g' ? GREEN : c == 'v' ? VIOLET : INK, 255);
}

static void glyph(const View *v, float X, float Y, const char *const *rows, int n) {
    int x0 = (int)SDL_floorf(X + 0.5f) - n / 2, y0 = (int)SDL_floorf(Y + 0.5f) - n / 2, i, j;

    for (j = 0; j < n; j++) {
        for (i = 0; i < n; i++) dot(v, x0 + i, y0 + j, rows[j][i]);
    }
}

static void pixel_arrow(const View *v, float X, float Y, int dir) {
    int x0 = (int)SDL_floorf(X + 0.5f), y0 = (int)SDL_floorf(Y + 0.5f), i, j;

    dir &= 7;
    for (j = 0; j < ARROW_N; j++) {
        for (i = 0; i < ARROW_N; i++) {
            if (dir & 1) { /* 1 down left, 3 up left, 5 up right, 7 down right; the glyph is 6 x 6 */
                char c = ARROW_DIAG[j][i];

                if (j < 6 && i < 6) dot(v, x0 - 3 + (dir == 1 || dir == 3 ? 5 - i : i), y0 - 3 + (dir == 1 || dir == 7 ? 5 - j : j), c);
            } else {
                char c = ARROW_DOWN[j][i]; /* 7 x 5, its middle at 3, 2 */
                int a = i - 3, b = j - 2;

                dot(v, x0 + (dir == 0 ? a : dir == 4 ? a : dir == 2 ? -b : b), y0 + (dir == 0 ? b : dir == 4 ? -b : a), c);
            }
        }
    }
}

static void pixel_ground(const View *v, const Raster *r, int ox, int oy) {
    int x, y;

    for (y = 0; y < v->h; y++) {
        for (x = 0; x < v->w; x++) {
            uint8_t *p = v->px + ((size_t)y * v->w + x) * 4;
            int X = x + ox, Y = y + oy, in = X >= 0 && Y >= 0 && X < r->w && Y < r->h && r->land[Y * r->w + X];
            Col c = in ? (r->edge[Y * r->w + X] ? P_RIM : P_LAND) : (x - v->w / 2) % 12 == 0 || (y - v->h / 2) % 12 == 0 ? P_GRID : P_BACK;

            p[0] = c.r, p[1] = c.g, p[2] = c.b, p[3] = 255;
        }
    }
}

/* The radar's own sprite, read where the field loads it in VRAM (file 0x160's entry 3 at 0x240, 0x100): frames 0x50 to 0x52 of its sheet, 4 bits
   a pixel, added to what is under it; its ten palette rows are the rings moving */
static void pixel_rings(const View *v, float X, float Y, int level, float phase) {
    static const uint8_t U[3] = {56, 104, 152}, CX[3] = {0, 16, 32};
    int x0 = (int)SDL_floorf(X + 0.5f) - 22, y0 = (int)SDL_floorf(Y + 0.5f) - 20, row = SDL_clamp((int)(phase * 10), 0, 9), x, y, i, dim = level ? 6 : 8;

    if (g_vram == NULL) return;
    for (y = 0; y < 41; y++) {
        for (x = 0; x < 44; x++) {
            int u = U[level] + x, ix = g_vram[(0x100 + y) * VRAM_W + 0x240 + u / 4] >> (u & 3) * 4 & 15,
                c = g_vram[(0x100 + 246 + row) * VRAM_W + 0x240 + CX[level] + ix];
            uint8_t *p;

            if (c == 0 || x0 + x < 0 || y0 + y < 0 || x0 + x >= v->w || y0 + y >= v->h) continue;
            p = v->px + ((size_t)(y0 + y) * v->w + x0 + x) * 4;
            for (i = 0; i < 3; i++) {
                int q = c >> i * 5 & 31;

                p[i] = (uint8_t)SDL_min(255, p[i] * dim / 10 + (q << 3 | q >> 2));
            }
        }
    }
}

/* Cardmon's: a rim, and a chequer that moves with the map */
static void pixel_zone(const View *v, const NativeUiMinimap *m) {
    static const Col CYAN = {90, 255, 255};
    float R = NUI_MM_ZONE / v->f;
    int X = (int)SDL_floorf(unit_x(v, m->cardmon_x) + 0.5f), Y = (int)SDL_floorf(unit_y(v, m->cardmon_y) + 0.5f), n = (int)R + 1, i, j;

    for (j = SDL_max(-n, -Y); j <= SDL_min(n, v->h - 1 - Y); j++) {
        for (i = SDL_max(-n, -X); i <= SDL_min(n, v->w - 1 - X); i++) {
            float d = SDL_sqrtf((float)(i * i + j * j));

            if (d > R || (d <= R - 1.15f && (i + j) & 1)) continue;
            blend(v->px + ((size_t)(Y + j) * v->w + X + i) * 4, CYAN, d > R - 1.15f ? 255 : 140);
        }
    }
}

/* a ladder from its foot up h pixels (5 at least): rails and a rung every other row, in ink */
static void pixel_ladder(const View *v, float X, float Y, float h) {
    int L = SDL_max(5, (int)(h + 0.5f)), x0 = (int)SDL_floorf(X + 0.5f), y0 = (int)SDL_floorf(Y - (h + L) / 2 + 0.5f), x, y;

    for (y = -1; y <= L; y++) {
        for (x = -2; x <= 2; x++) dot(v, x0 + x, y0 + y, y < 0 || y == L || x == -2 || x == 2 || (x == 0 && y % 2 == 0) ? 'k' : 'g');
    }
}

static void pixel_signs(const View *v, const NativeUiMinimap *m) {
    float X, Y;
    int i;

    for (i = 0; i < m->nsteps; i++) {
        X = unit_x(v, m->step[i].x), Y = unit_y(v, m->step[i].y);
        if (m->step[i].kind == NUI_MM_LADDER) pixel_ladder(v, X, Y, m->step[i].h / v->f);
        else glyph(v, X, Y, G_DROP, 5);
    }
    for (i = 0; i < m->npeople; i++) glyph(v, unit_x(v, m->person[i].x), unit_y(v, m->person[i].y), G_PERSON, 4);
    for (i = 0; i < m->nexits; i++) {
        if (!m->exit[i].goal) glyph(v, unit_x(v, m->exit[i].x), unit_y(v, m->exit[i].y), G_EXIT, 5);
    }
    for (i = 0; i < m->nexits; i++) {
        if (!m->exit[i].goal) continue;
        X = unit_x(v, m->exit[i].x), Y = unit_y(v, m->exit[i].y);
        clamp_to(v, &X, &Y, 5);
        glyph(v, X, Y, G_GOAL[SDL_GetTicks() / 500 % 2], 7);
    }
    if (m->cardmon) {
        float Zx, Zy;

        card_at(v, m, 5, 5, &X, &Y, &Zx, &Zy);
        card(v, SDL_floorf(X) + 0.5f, SDL_floorf(Y) + 0.5f, 5, 7, 1); /* whole pixels */
    }
    pixel_arrow(v, unit_x(v, m->x), unit_y(v, m->y), m->dir);
}

/* --- the images --- */
static UiTex *image(int id) {
    int pixel = id == PIXEL || id == PIXEL_FULL, full = id >= SMOOTH_FULL, k = pixel ? 1 : K, lip = pixel ? 0 : K, ox = 0, oy = 0,
        w = full ? (full_wide() ? FULL_WIDE : FULL_W) : pixel ? PIXEL_W : SMOOTH_W, h = full ? FULL_H : pixel ? PIXEL_H : SMOOTH_H, level = 0, x, y, what,
        tick = (int)(SDL_GetTicks() / 33);
    float f = full ? full_scale(w) : SCALE, phase = 0;
    UiTex *t = s_img[id].tex;
    View v = {NULL, w * k + 2 * lip, h * k + 2 * lip, k, lip, f, 0, 0};
    size_t bytes = (size_t)v.w * v.h * 4;

    if (s_ground == NULL) return NULL;
    if (t != NULL && s_img[id].map == s_map && s_img[id].tick == tick && SDL_memcmp(&s_img[id].m, &s_m, sizeof s_m) == 0) return t;
    if (t != NULL && (t->w != v.w || t->h != v.h)) { /* the whole map's other width */
        if (ui_tex_freed != NULL) ui_tex_freed(t);
        SDL_free(t->px), SDL_free(t);
        t = s_img[id].tex = NULL;
    }
    if (t == NULL && (t = s_img[id].tex = ui_tex_new(v.w, v.h)) == NULL) return NULL;
    v.px = t->px;
    if (full) v.x0 = (s_bx0 + s_bx1) / 2.0f - w * f / 2, v.y0 = (s_by0 + s_by1) / 2.0f - h * f / 2;
    if (s_img[id].map != s_map || s_img[id].r.land == NULL) {
        Raster *r = &s_img[id].r;

        if (full ? !raster(r, w * k, h * k, f / k, v.x0, v.y0, pixel)
                 : !raster(r, (int)(s_gw * 2 * k / SCALE) + 2, (int)(s_gh * 2 * k / SCALE) + 2, SCALE / k, 0, 0, pixel)) return NULL;
        s_img[id].map = s_map;
        SDL_free(s_img[id].base), s_img[id].base = NULL;
    }
    if (!full) { /* the player in the middle, by whole pixels of the map's drawing, so that it scrolls without boiling */
        float s = SCALE / k;

        ox = (int)SDL_floorf(s_m.x / s) - w * k / 2, oy = (int)SDL_floorf(s_m.y / s) - h * k / 2;
        v.x0 = ox * s, v.y0 = oy * s;
    }
    if (full && s_img[id].base != NULL) {
        SDL_memcpy(v.px, s_img[id].base, bytes);
    } else {
        (pixel ? pixel_ground : smooth_ground)(&v, &s_img[id].r, ox, oy);
        if (full && (s_img[id].base = SDL_malloc(bytes)) != NULL) SDL_memcpy(s_img[id].base, v.px, bytes);
    }
    what = pulse(&s_m, &level, &phase, &x, &y);
    if (what) (pixel ? pixel_rings : smooth_rings)(&v, unit_x(&v, x), unit_y(&v, y), level, phase);
    if (s_m.cardmon) (pixel ? pixel_zone : smooth_zone)(&v, &s_m);
    (pixel ? pixel_signs : smooth_signs)(&v, &s_m);
    if (!pixel) smooth_finish(&v, what == 1, level, phase);
    t->gen++, t->dy0 = 0, t->dy1 = t->h;
    s_img[id].tick = tick, s_img[id].m = s_m;
    return t;
}

enum { B_SMOOTH, B_PIXEL, B_SMOOTH_FULL, B_PIXEL_FULL, B_WIDE, B_LEVEL, B_NAME, B_EXIT, B_PERSON, B_GOAL, B_HAS_GOAL, B_HIDE, B_HIDE_W, B_KEY, B_HAS_KEY, B_KEY_TEXT, B_HAS_CARDMON, B_CARDMON, B_LEGEND_X, B_LEGEND_Y, B_LEGEND_ROWS, B_HAS_CLIMB, B_CLIMB, B_HAS_DROP, B_DROP, B_CARDMON_PACK, B_CARDMON_W };
static const UiBindingDef DEFS[] = { /* get() reads them by place */
    {"minimap.smooth", UI_T_IMG, 0, 0, "The map round the player, 72 x 54 units and a unit round it for the sensor's line, smooth (222 x 168 pixels)"},
    {"minimap.pixel", UI_T_IMG, 0, 0, "The map round the player in the Tree Boots' radar's look, 70 x 56 units, a pixel each"},
    {"minimap.smooth_full", UI_T_IMG, 0, 0, "The whole map, smooth: 168 units high, 214 wide (280 when minimap.wide), and a unit round it"},
    {"minimap.pixel_full", UI_T_IMG, 0, 0, "The whole map in the radar's look: 214 x 168 units (280 wide when minimap.wide)"},
    {"minimap.wide", UI_T_NUM, 0, 1, "1: the whole map takes the wide window"},
    {"minimap.level", UI_T_NUM, 0, 3, "The encounter sensor: 0 nothing here or off, 1 far, 2 near, 3 at hand"},
    {"minimap.name", UI_T_STR, 0, 0, "The place's name"},
    {"minimap.exit_label", UI_T_STR, 0, 0, "The legend's word for an exit"},
    {"minimap.person_label", UI_T_STR, 0, 0, "The legend's word for a person"},
    {"minimap.goal_label", UI_T_STR, 0, 0, "The legend's word for the exit to the story's next step"},
    {"minimap.has_goal", UI_T_NUM, 0, 1, "1: an exit of this map leads to the story's next step"},
    {"minimap.hide_label", UI_T_STR, 0, 0, "What L2 does in the whole map: hides it"},
    {"minimap.hide_w", UI_T_NUM, 0, 120, "That label's width in units"},
    {"minimap.key", UI_T_IMG, 0, 0, "L2's prompt as a picture, as the keys or pad in use show it"},
    {"minimap.has_key", UI_T_NUM, 0, 1, "1: L2's prompt has a picture (else its text)"},
    {"minimap.key_text", UI_T_STR, 0, 0, "L2's key or button as text"},
    {"minimap.has_cardmon", UI_T_NUM, 0, 1, "1: Cardmon is in a tree of this map, and the player has the Tree Boots"},
    {"minimap.cardmon_label", UI_T_STR, 0, 0, "The legend's word for Cardmon's zone"},
    {"minimap.legend_x[]", UI_T_NUM, 0, 290, "Where the legend's entries start, by their words: 0 exit, 1 person, 2 objective, 3 Cardmon, 4 ladder, 5 drop"},
    {"minimap.legend_y[]", UI_T_NUM, -4, 11, "How far the entry is moved down: 0 in one row; -4 and 11 for the first and second of two, when they don't fit in one"},
    {"minimap.legend_rows", UI_T_NUM, 1, 2, "The legend's rows: 2 when its entries don't fit in one (the panel is 10 units taller, 5 higher)"},
    {"minimap.has_climb", UI_T_NUM, 0, 1, "1: the map has ladders (a foot: a triangle up, a top: a triangle down)"},
    {"minimap.climb_label", UI_T_STR, 0, 0, "The legend's word for a ladder"},
    {"minimap.has_drop", UI_T_NUM, 0, 1, "1: the map has ledges to jump down from"},
    {"minimap.drop_label", UI_T_STR, 0, 0, "The legend's word for a ledge to jump down from"},
    {"minimap.cardmon_pack", UI_T_STR, 0, 0, "The booster Cardmon gives in this map, by its number: 9b"},
    {"minimap.cardmon_w", UI_T_NUM, 0, 120, "The width in units of minimap.cardmon_label and a space: where the booster goes after it"},
};

#define CARDMON_LABEL "Cardmon" /* the game's name for it, in every language a theme can show */

static int has_goal(void) {
    int i;

    for (i = 0; i < s_m.nexits; i++) {
        if (s_m.exit[i].goal) return 1;
    }
    return 0;
}

static int has_step(int drop) { /* 0 a ladder, 1 a ledge */
    int i;

    for (i = 0; i < s_m.nsteps; i++) {
        if ((s_m.step[i].kind == NUI_MM_DROP) == drop) return 1;
    }
    return 0;
}

/* The legend's entry n (a sign of 9 and its word): at fixed places with the first three alone; by their words with more, for them to fit
   the narrow window; in two rows when they don't fit in one. *row: 0, or -1 and 1 for the rows of two */
static int legend_at(int n, int *row) {
    char cardmon[sizeof CARDMON_LABEL + 1 + sizeof s_m.cardmon_pack];
    const char *word[6] = {s_m.exit_label, s_m.person_label, has_goal() ? s_m.goal_label : NULL, s_m.cardmon ? cardmon : NULL,
                           has_step(0) ? s_m.climb_label : NULL, has_step(1) ? s_m.drop_label : NULL};
    int room = (s_ground != NULL && full_wide() ? FULL_WIDE : FULL_W) + 20 - 2 * 8, w = 0, count = 0, i, gap, x;

    SDL_snprintf(cardmon, sizeof cardmon, CARDMON_LABEL " %s", s_m.cardmon_pack);
    *row = 0;
    if (word[3] == NULL && word[4] == NULL && word[5] == NULL) return 12 + 66 * n;
    for (i = 0; i < 6; i++) {
        if (word[i] != NULL) w += 9 + (int)ui_game_text_width(word[i]), count++;
    }
    if (room - w >= 6 * (count - 1)) {
        gap = SDL_min((room - w) / (count - 1), 14);
        for (i = 0, x = 8 + SDL_clamp((room - w - gap * (count - 1)) / 2, 0, 4); i < n; i++) {
            if (word[i] != NULL) x += 9 + (int)ui_game_text_width(word[i]) + gap;
        }
        return x;
    }
    for (i = 0, x = 12, *row = -1; i <= n; i++) { /* two rows: as many as fit in the first */
        int e = word[i] != NULL ? 9 + (int)ui_game_text_width(word[i]) : 0;

        if (e && *row < 0 && x + e > room + 8) x = 12, *row = 1;
        if (i < n && e) x += e + 10;
    }
    return x;
}

static int get(int id, const int idx[2], UiValue *o) {
    o->type = DEFS[id].type;
    switch (id) {
    case B_SMOOTH: case B_PIXEL: case B_SMOOTH_FULL: case B_PIXEL_FULL: o->img = image(id - B_SMOOTH); return 1;
    case B_WIDE: o->num = s_ground != NULL && full_wide(); return 1;
    case B_LEVEL: o->num = s_m.level; return 1;
    case B_NAME: o->str = s_m.name; return 1;
    case B_EXIT: o->str = s_m.exit_label; return 1;
    case B_PERSON: o->str = s_m.person_label; return 1;
    case B_GOAL: o->str = s_m.goal_label; return 1;
    case B_HAS_GOAL: o->num = has_goal(); return 1;
    case B_HAS_CARDMON: o->num = s_m.cardmon; return 1;
    case B_CARDMON: o->str = CARDMON_LABEL; return 1;
    case B_CARDMON_PACK: o->str = s_m.cardmon_pack; return 1;
    case B_CARDMON_W: o->num = ui_game_text_width(CARDMON_LABEL " "); return 1;
    case B_LEGEND_X: case B_LEGEND_Y: {
        int row, x = legend_at(SDL_clamp(idx[0], 0, 5), &row);

        o->num = id == B_LEGEND_X ? x : row < 0 ? -4 : row > 0 ? 11 : 0;
        return 1;
    }
    case B_LEGEND_ROWS: {
        int row;

        legend_at(5, &row);
        o->num = row != 0 ? 2 : 1;
        return 1;
    }
    case B_HAS_CLIMB: o->num = has_step(0); return 1;
    case B_CLIMB: o->str = s_m.climb_label; return 1;
    case B_HAS_DROP: o->num = has_step(1); return 1;
    case B_DROP: o->str = s_m.drop_label; return 1;
    case B_HIDE: o->str = s_m.hide_label; return 1;
    case B_HIDE_W: o->num = ui_game_text_width(s_m.hide_label); return 1;
    case B_KEY: o->img = ui_prompt_tex(BIT_L2); return 1;
    case B_HAS_KEY: o->num = ui_prompt_tex(BIT_L2) != NULL; return 1;
    case B_KEY_TEXT: o->str = ui_shoulder_text(2); return 1;
    }
    return 0;
}

static void update(void) {
    static Uint64 last;
    Uint64 now = SDL_GetTicks();

    if (s_up && menu_active()) s_at = now; /* the game stands still behind the options menu: the map stays */
    s_up = up();
    if (s_m.level > 0) { /* by steps, so that a change of rhythm doesn't jump */
        s_phase += SDL_min(now - last, 100) / 1000.0f / PERIOD[SDL_min(s_m.level, 3) - 1];
        s_phase -= SDL_floorf(s_phase);
    }
    last = now;
    ui_game_show("field_minimap", s_up && s_m.size == 0);
    ui_game_show("field_minimap_full", s_up && s_m.size == 1);
}

const UiAdapter UI_MINIMAP = {"minimap", DEFS, (int)SDL_arraysize(DEFS), get, update};
