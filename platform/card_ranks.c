/* card_rarities: the look of a ranked card (R, SR, SSR, UR), drawn over the game's own card, which stays as it is. Each picture is made
   here, at the game's pixels and 5 bits a channel, and again when its step changes, 20 times a second; a loop is 48 steps. It is
   premultiplied: a pixel with alpha 0 is added to what is under it (the foil, the light), one with alpha is the frame's, a sparkle's.
   The game draws one with a primitive of its own (native_cards.h, gpu_draw.c), the interface themes as a picture
   (ui_cards_deck.c). docs/card-ranks.md */
#include <SDL3/SDL.h>
#include <string.h>
#include "platform.h"
#include "renderer.h"
#include "ui_game.h"
#include "../include/native_cards.h"

#define LOOP 48
#define MARGIN 8      /* round the card, for the glow and the sparks */
#define RAYS_MARGIN 44
#define MAX_W (40 + 2 * RAYS_MARGIN)
#define MAX_H (46 + 2 * RAYS_MARGIN)
#define SLOTS 64      /* the pictures kept: every rank at every phase, small ones and reveals too */

int g_card_rarities = 0; /* native_cards.h */
int g_card_shine = 0;    /* card_shine = 1: a soft sweep now and then over the folder editor's ranked cards */
#define SHINE_PERIOD 144 /* steps of 50 ms: one sweep every 7.2 s. A multiple of LOOP, so the ranks' looks don't jump */

/* UR's foil, over the card's picture: a bit a pixel, x from the lowest */
static const uint32_t CIRCUIT[32] = {
    0x00310600, 0x00310600, 0x00010000, 0x00010000, 0xF83FF83F, 0x04400440, 0x02800280, 0x01000100,
    0x028FE280, 0x34101046, 0x38200826, 0x10400410, 0x10800210, 0x11000110, 0x11000110, 0x11000110,
    0xF100011F, 0x11000110, 0x11000110, 0x11000110, 0x30800216, 0x30400416, 0x08200820, 0x04901240,
    0x030FE180, 0x03000180, 0x04800240, 0xF840043F, 0x003FF800, 0x00310600, 0x00310600, 0x00010000,
};
/* The ranks' metals (R, SR, SSR), 5 bits a channel, dark to light */
static const uint8_t RAMPS[3][5][3] = {
    {{8, 8, 10}, {15, 15, 18}, {21, 22, 24}, {27, 28, 29}, {31, 31, 31}},
    {{2, 4, 13}, {3, 10, 22}, {8, 18, 29}, {18, 26, 31}, {30, 31, 31}},
    {{10, 5, 0}, {19, 11, 1}, {28, 19, 3}, {31, 27, 9}, {31, 31, 24}},
};
static const uint8_t HUES[8][3] = {{31, 15, 23}, {27, 15, 31}, {18, 17, 31}, {12, 24, 31}, {12, 31, 26}, {21, 31, 15}, {31, 28, 12}, {31, 20, 14}};

typedef struct {
    float r, g, b, a;
} Px;

typedef struct {
    Px px[MAX_H][MAX_W];
    int w, h, margin;
} Canvas;

static Px metal(int rank, int tone) {
    const uint8_t *c = RAMPS[rank - 1][SDL_clamp(tone, 0, 4)];

    return (Px){c[0] / 31.0f, c[1] / 31.0f, c[2] / 31.0f, 1};
}

/* UR's colours: the 8 hues in 24 steps, round */
static Px hue(int step) {
    int i = ((step % 24) + 24) % 24, k = i % 3;
    const uint8_t *a = HUES[i / 3], *b = HUES[(i / 3 + 1) % 8];

    return (Px){SDL_roundf(a[0] + (b[0] - a[0]) * k / 3.0f) / 31.0f, SDL_roundf(a[1] + (b[1] - a[1]) * k / 3.0f) / 31.0f,
                SDL_roundf(a[2] + (b[2] - a[2]) * k / 3.0f) / 31.0f, 1};
}

/* C times K and W more on each channel, up to 1 */
static Px shade(Px c, float k, float w) {
    return (Px){SDL_min(c.r * k + w, 1), SDL_min(c.g * k + w, 1), SDL_min(c.b * k + w, 1), 1};
}

/* C over the picture at the card's X, Y, with that alpha */
static void put(Canvas *v, int x, int y, Px c, float a) {
    x += v->margin, y += v->margin;
    if (x >= 0 && y >= 0 && x < v->w && y < v->h) {
        v->px[y][x] = (Px){c.r * a, c.g * a, c.b * a, a};
    }
}

/* C times K added to what is under */
static void light(Canvas *v, int x, int y, Px c, float k) {
    Px *p = &v->px[y + v->margin][x + v->margin];

    p->r += c.r * k, p->g += c.g * k, p->b += c.b * k;
}

static unsigned roll(unsigned *seed, unsigned n) {
    *seed = *seed * 1103515245u + 12345u;
    return (*seed >> 16) % n;
}

/* a band of light WIDE along the 2:1 diagonal DG, FROM the sweep's place on */
static float band(int dg, float from, float wide, float k) {
    return dg >= from && dg < from + wide ? k : 0;
}

/* The rank over a card of W x H (40 x 46, or a folder's 32 x 32 picture alone), FRAME of the loop; HALO 0..4, a reveal's glow */
static void draw_rank(Canvas *v, int w, int h, int rank, int variant, int frame, int halo) {
    const Px white = {1, 1, 1, 1}, violet = {5 / 31.0f, 3 / 31.0f, 11 / 31.0f, 1};
    int small = w == 32, ax = small ? 0 : 4, ay = small ? 0 : 2; /* the card's picture begins there */
    int f = (frame + variant * 6) % LOOP, st = f / 2, x, y, i, k, dx, dy;
    float pos = -30 + f * 4.2f;
    unsigned seed = (unsigned)(variant * 7919 + rank * 104729 + 1);
    static uint8_t solid[62][56];

    for (y = -MARGIN; y < h + MARGIN; y++) {
        for (x = -MARGIN; x < w + MARGIN; x++) {
            int d = SDL_max(SDL_max(-x, x - (w - 1)), SDL_max(-y, y - (h - 1))); /* 0 the card's outline, 1 the pixel outside, < 0 inside */
            int cut = SDL_min(x, w - 1 - x) + SDL_min(y, h - 1 - y);             /* how far a corner is, along both sides */
            int top = y <= x && y <= w - 1 - x, left = x < y && x < h - 1 - y && x < w / 2;
            int bottom = y >= h / 2 && !left && h - 1 - y <= w - 1 - x; /* the game's bevel: light from the top right */
            int bev = !top && (left || bottom) ? 1 : 2;
            int round = top ? x : bev == 2 ? w + y : bottom ? 2 * w + h - 1 - x : 2 * (w + h) - 1 - y; /* along the outline */
            int dg = 2 * x + y, art = x >= ax && x < ax + 32 && y >= ay && y < ay + 32;
            float run = SDL_fmodf(round + 4.0f * (w + h) - st * (w + h) / 12.0f, (float)(w + h));
            int shine = run < 6 ? 2 : run < 12 ? 1 : 0, tone = SDL_clamp(bev + shine, 0, 4);
            Px ur = hue(SDL_max(round, 0) / 4 - st), met, lite, dark;

            if (d < 0 && cut >= 1 && y < ay + 32) { /* the light: never over the AP and HP */
                if (rank == 1) {
                    light(v, x, y, white, band(dg, pos, 16, .25f) + band(dg, pos + 4, 8, .25f) + band(dg, pos - 10, 4, .25f));
                } else if (rank == 2) {
                    light(v, x, y, metal(2, 2), (dg - f + LOOP) % 12 < 3 ? .25f : 0);
                    light(v, x, y, metal(2, 3), band(dg, pos, 18, .25f) + band(dg, pos - 12, 5, .4f) + band(dg, pos + 28, 4, .25f));
                    light(v, x, y, white, band(dg, pos + 4, 10, .35f));
                } else if (rank == 3) {
                    light(v, x, y, metal(3, 2), (art && ((x - y + 60) % 6 == 0 || (x + y) % 6 == 0) ? .25f : 0) + band(dg, pos - 6, 30, .25f));
                    light(v, x, y, metal(3, 4), band(dg, pos + 2, 12, .28f));
                    light(v, x, y, metal(3, 3), band(dg, pos - 14, 5, .4f));
                } else {
                    float c = art ? .22f : .3f;

                    if (art && CIRCUIT[y - ay] >> (x - ax) & 1) {
                        c += dg >= pos - 14 && dg < pos + 34 ? .42f : .12f;
                    }
                    light(v, x, y, hue(dg / 3 - st), c);
                    light(v, x, y, white, band(dg, pos, 16, .18f) + band(dg, pos + 4, 7, .2f));
                }
            }
            if (rank < 4) {
                met = metal(rank, tone), lite = metal(rank, tone + 1), dark = metal(rank, 0);
            } else {
                met = shade(ur, bev == 2 ? 1 : .72f, shine * .3f), lite = shade(ur, .6f, .4f + shine * .2f), dark = violet;
            }
            if (d == 0 && cut >= 1) {
                put(v, x, y, rank == 2 ? lite : met, 1);
            }
            if (rank >= 2) {
                int plate = rank == 2 ? 3 : 5, low = y >= h / 2; /* the corners' plates: the low ones only on the frame */

                if (d == 1 && cut >= 1 && !small) {
                    put(v, x, y, rank == 2 ? met : lite, 1);
                }
                if (rank >= 3 && d == -1 && cut < 9) {
                    put(v, x, y, dark, 1);
                }
                if (d <= 0 && cut < plate && cut >= 1 && (!low || d >= -1)) {
                    put(v, x, y, met, 1);
                }
                if (d < 0 && cut == plate && !low) {
                    put(v, x, y, dark, 1);
                }
            }
            solid[y + MARGIN][x + MARGIN] = (d <= 0 && cut >= 1) || (rank >= 2 && d == 1 && cut >= 1 && !small);
        }
    }
    for (y = 1; !small && rank >= 2 && y < h + 2 * MARGIN - 1; y++) { /* outside: UR's half-tone line, a reveal's glow in steps */
        for (x = 1; x < w + 2 * MARGIN - 1; x++) {
            int cx = x - MARGIN, cy = y - MARGIN, top = cy <= cx && cy <= w - 1 - cx;
            int out = SDL_max(SDL_max(-cx, cx - (w - 1)), SDL_max(-cy, cy - (h - 1)));
            float ox = (float)SDL_max(SDL_max(-cx - 1, cx - w), 0), oy = (float)SDL_max(SDL_max(-cy - 1, cy - h), 0);
            int round = top ? cx : cx >= w / 2 ? w + cy : 2 * (w + h) - 1 - cy;
            Px c = rank == 4 ? hue(SDL_max(round, 0) / 4 - st) : metal(rank, 3);
            int far = (int)(SDL_sqrtf(ox * ox + oy * oy) + 1.5f);

            if (solid[y][x] || out < 1) {
                continue;
            }
            if (rank == 4 && (solid[y - 1][x] || solid[y + 1][x] || solid[y][x - 1] || solid[y][x + 1])) {
                put(v, cx, cy, shade(c, f / 6 % 2 ? .9f : .65f, 0), .55f);
            }
            far = SDL_max(far, 2);
            if (halo > 0 && far <= 5 && 6 - far <= halo + 1) {
                put(v, cx, cy, c, (6 - far) / 4.0f * SDL_min(halo * .3f, 1));
            }
        }
    }
    for (i = 0; rank >= 3 && i < (rank == 3 ? 4 : 3); i++) { /* sparkles: a cross of 1, 5 and 13 pixels, and back */
        static const int8_t SIZE[11] = {1, 1, 2, 2, 3, 3, 3, 2, 2, 1, 1};
        int sx = 5 + (int)roll(&seed, (unsigned)w - 10), sy = 3 + (int)roll(&seed, 27);

        k = (f + (int)roll(&seed, LOOP)) % LOOP;
        for (dy = -3; k < 11 && dy <= 3; dy++) {
            for (dx = -3; dx <= 3; dx++) {
                if ((dx == 0 || dy == 0) && SDL_abs(dx + dy) < (SIZE[k] == 3 ? 4 : SIZE[k])) {
                    put(v, sx + dx, sy + dy, SDL_abs(dx + dy) < 2 ? white : rank == 3 ? metal(3, 3) : hue((i * 3 + st) * 3), 1);
                }
            }
        }
    }
    for (i = 0; rank == 4 && !small && i < 20; i++) { /* data coming off the card: squares of 1 and 2 pixels that go up */
        int r0 = (int)roll(&seed, 1000), p = (f + (int)roll(&seed, LOOP)) % LOOP, side = i % 3;
        int size = i % 4 == 0 && p < 26 ? 2 : 1, px, py;
        Px c = hue((i + st / 2) * 3);

        if (p > 38 && f % 4 < 2) {
            continue; /* it flickers out */
        }
        px = side == 0 ? -6 + r0 * 5 / 1000 : side == 1 ? 41 + r0 * 4 / 1000 : r0 * 40 / 1000;
        py = side < 2 ? 46 - p * (26000 + r0 * 24) / (LOOP * 1000) : -(p * 8 / LOOP);
        px += (p / 4 + i) % 6 == 0;
        if (side == 2 && py >= 0) {
            continue;
        }
        for (dy = 0; dy < size; dy++) {
            for (dx = 0; dx < size; dx++) {
                put(v, px + dx, py + dy, size == 1 ? c : shade(c, 1, .2f), 1);
            }
        }
    }
}

/* A reveal: the whole card in the rank's light, LEVEL twelfths of it */
static void draw_flash(Canvas *v, int rank, int frame, int level) {
    int x, y;

    for (y = 0; y < 46; y++) {
        for (x = 0; x < 40; x++) {
            if (SDL_min(x, 39 - x) + SDL_min(y, 45 - y) >= 1) {
                put(v, x, y, rank == 4 ? shade(hue((x + y) / 3 + frame / 2), .55f, .5f) : metal(rank, 4), level / 12.0f);
            }
        }
    }
}

/* A reveal's short rays, LEVEL 0..4 as they go out; never over what is under the card */
static void draw_rays(Canvas *v, int rank, int level) {
    int i, m;

    for (i = 0; i < 12; i++) {
        float an = i * SDL_PI_F / 6 + .13f;

        for (m = 8 + level * 5; m < 14 + level * 7; m++) {
            int x = (int)(20 + SDL_cosf(an) * (20 + m)), y = (int)(23 + SDL_sinf(an) * (23 + m));

            if ((x < -1 || x > 40 || y < -1 || y > 46) && y <= 50 && x >= -RAYS_MARGIN && y >= -RAYS_MARGIN && x < 40 + RAYS_MARGIN) {
                light(v, x, y, rank == 4 ? hue((i + m / 4) * 3) : metal(rank, 3), .6f);
            }
        }
    }
}

/* The rank's letters, for a panel */
static void draw_badge(Canvas *v, int rank, int frame) {
    static const char *const NAME[] = {"", "R", "SR", "SSR", "UR"};
    static const uint8_t S[7] = {0x3E, 0x03, 0x03, 0x1E, 0x30, 0x30, 0x1F}, R[7] = {0x1F, 0x33, 0x33, 0x1F, 0x1B, 0x33, 0x33},
                         U[7] = {0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x1E}; /* a bit a pixel, x from the lowest */
    int i, x, y, dx, dy, pass;

    for (pass = 0; pass < 2; pass++) {
        for (i = 0; NAME[rank][i] != 0; i++) {
            const uint8_t *g = NAME[rank][i] == 'S' ? S : NAME[rank][i] == 'R' ? R : U;

            for (y = 0; y < 7; y++) {
                for (x = 0; x < 6; x++) {
                    int px = 2 + i * 7 + x, py = 2 + y;

                    if (!(g[y] >> x & 1)) {
                        continue;
                    }
                    if (pass == 1) {
                        put(v, px, py, rank == 4 ? hue((px / 2 + py / 2 + LOOP - frame / 6) * 3) : metal(rank, py < 4 ? 4 : py < 7 ? 3 : 2), 1);
                        continue;
                    }
                    for (dy = -1; dy <= 1; dy++) {
                        for (dx = -1; dx <= 1; dx++) {
                            put(v, px + dx, py + dy, (Px){0, 0, 1 / 31.0f, 1}, 1);
                        }
                    }
                }
            }
        }
    }
}

/* The mark of a card that can be fused: a green arrow up that hops, whatever the rank, so that none of their looks hides it */
static void draw_chip(Canvas *v, int frame) {
    static const uint8_t ARROW[6] = {0x04, 0x0E, 0x1F, 0x0E, 0x0E, 0x0E}; /* a bit a pixel */
    const Px dark = {0, 3 / 31.0f, 4 / 31.0f, 1}, green = {1 / 31.0f, 17 / 31.0f, 9 / 31.0f, 1}, rim = {14 / 31.0f, 1, 20 / 31.0f, 1}, white = {1, 1, 1, 1};
    int hop = frame % 24 < 6, x, y;

    for (y = 0; y < 11; y++) {
        for (x = 0; x < 11; x++) {
            int cut = SDL_min(x, 10 - x) + SDL_min(y, 10 - y), side = SDL_min(SDL_min(x, 10 - x), SDL_min(y, 10 - y));

            if (cut >= 1) {
                put(v, x, y, side == 0 || cut == 2 ? dark : side == 1 || cut == 3 ? rim : green, 1);
            }
        }
    }
    for (y = 0; y < 6; y++) {
        for (x = 0; x < 5; x++) {
            if (ARROW[y] >> x & 1) {
                put(v, x + 3, y + 3 - hop, white, 1);
            }
        }
    }
}

/* card_shine: a soft diagonal band that crosses a folder's picture in a second, then nothing for six: no flashes */
static void draw_shine(Canvas *v, int t) {
    const Px white = {1, 1, 1, 1};
    int x, y;

    for (y = 1; t < 20 && y < 31; y++) {
        for (x = 1; x < 31; x++) {
            light(v, x, y, white, band(2 * x + y, -16 + t * 6.0f, 20, .2f));
        }
    }
}

void card_fx_size(int fx, int *w, int *h, int *margin) {
    int kind = NATIVE_CARD_FX_KIND(fx);

    *margin = kind == NCF_RAYS ? RAYS_MARGIN : kind == NCF_BADGE || kind == NCF_CHIP || kind == NCF_SMALL ? 0 : MARGIN;
    *w = (kind == NCF_SMALL ? 32 : kind == NCF_BADGE ? 24 : kind == NCF_CHIP ? 11 : 40) + 2 * *margin;
    *h = (kind == NCF_SMALL ? 32 : kind == NCF_BADGE || kind == NCF_CHIP ? 11 : 46) + 2 * *margin;
}

void card_fx_pixels(int fx, int step, unsigned char *rgba, int pitch) {
    static Canvas *v;
    int rank = fx & 7, variant = fx >> 3 & 7, level = fx >> 6 & 15, frame = step % LOOP, x, y, w, h, off;

    if (v == NULL && (v = SDL_malloc(sizeof *v)) == NULL) {
        return;
    }
    memset(v, 0, sizeof *v);
    card_fx_size(fx, &w, &h, &v->margin);
    off = NATIVE_CARD_FX_KIND(fx) == NCF_SMALL ? MARGIN : 0; /* drawn with one, which is left out */
    v->margin += off, v->w = w + 2 * off, v->h = h + 2 * off;
    if (rank >= NCR_R && rank <= NCR_UR) {
        switch (NATIVE_CARD_FX_KIND(fx)) {
        case NCF_CARD: draw_rank(v, 40, 46, rank, variant, frame, level); break;
        case NCF_SMALL:
            draw_rank(v, 32, 32, rank, variant, frame, 0);
            if (g_card_shine) draw_shine(v, step % SHINE_PERIOD);
            break;
        case NCF_FLASH: draw_flash(v, rank, frame, level); break;
        case NCF_RAYS: draw_rays(v, rank, level); break;
        case NCF_BADGE: draw_badge(v, rank, frame); break;
        case NCF_CHIP: draw_chip(v, frame); break;
        }
    }
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            Px p = v->px[y + off][x + off];
            uint8_t *o = rgba + y * pitch + x * 4;

            if (fx & NCF_NARROW && x - v->margin >= 43) {
                p = (Px){0, 0, 0, 0};
            }
            o[0] = (uint8_t)(SDL_roundf(SDL_min(p.r, 1) * 31) * 255 / 31), o[1] = (uint8_t)(SDL_roundf(SDL_min(p.g, 1) * 31) * 255 / 31);
            o[2] = (uint8_t)(SDL_roundf(SDL_min(p.b, 1) * 31) * 255 / 31), o[3] = (uint8_t)(p.a * 255 + .5f);
        }
    }
}

int card_fx_step(void) {
    return (int)(ui_ticks() / 50 % SHINE_PERIOD);
}

/* The picture of FX as it is now, on the card, over the drawing area: X, Y the card's own corner, scaled about its middle as the game's
   card sprites are */
void card_fx_draw(int fx, float x, float y, float sx, float sy, float narrow, int cx1, int cy1, int cx2, int cy2) {
    static struct {
        int fx, step;
        unsigned tex;
        Uint64 used;
        SDL_Surface *img;
    } *slots;
    static Uint64 clock;
    int step = card_fx_step(), i, at = 0, w, h, margin;
    int whole = NATIVE_CARD_FX_KIND(fx) != NCF_BADGE && NATIVE_CARD_FX_KIND(fx) != NCF_CHIP;
    float px = whole ? 20 * narrow : 0, py = whole ? 23 : 0;

    if (slots == NULL && (slots = SDL_calloc(SLOTS, sizeof *slots)) == NULL) {
        return;
    }
    for (i = 0; i < SLOTS; i++) {
        if (slots[i].img != NULL && slots[i].fx == fx) {
            at = i;
            break;
        }
        if (slots[i].used < slots[at].used) {
            at = i;
        }
    }
    card_fx_size(fx, &w, &h, &margin);
    if (i == SLOTS) {
        if (slots[at].img != NULL && (slots[at].img->w != w || slots[at].img->h != h)) {
            gfx_image_free(&slots[at].tex);
            SDL_DestroySurface(slots[at].img);
            slots[at].img = NULL;
        }
        if (slots[at].img == NULL && (slots[at].img = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32)) == NULL) {
            return;
        }
        slots[at].fx = fx, slots[at].step = -1;
    }
    slots[at].used = ++clock;
    if (slots[at].step != step) {
        card_fx_pixels(fx, step, slots[at].img->pixels, slots[at].img->pitch);
        if (!gfx_image_update(slots[at].img, &slots[at].tex)) {
            return;
        }
        slots[at].step = step;
    }
    x += px - ((whole ? 20 : 0) + margin) * sx, y += py - (py + margin) * sy;
    gfx_image(slots[at].img, &slots[at].tex, x, y, x + w * sx, y + h * sy, 0, cx1, cy1, cx2, cy2);
}
