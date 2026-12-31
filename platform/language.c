/* The language screen (CNTY_SEL) with two more languages than the five of the European disc:
   Japanese (LANGUAGE 0), whose text files the disc has in full, and RETRAD, the Spanish copy with
   the corrections of tools/text_sheet.py (data/retrad, files.c), Mexico's flag marked "RETRAD.".
   The disc's sprite bank has Japan's flag (a hidden second column used it) but not Mexico's, which
   is drawn here; the label NIHONGO is made of the other labels' letters, RETRAD's is ESPANOL's.
   The panel shows five rows as the disc's and scrolls to the highlighted one; arrows at its right,
   bobbing, say there are more above or below. */
#include <SDL3/SDL.h>
#include <stdint.h>
#include <string.h>
#include "platform.h"
#include "ui_game.h"
#include "options.h"

int LoadImage(RECT *r, uint32_t *p); /* gpu.c */
const void *native_cnty_bank(const void *bank);
void native_cnty_upload(void);
void native_cnty_select(int selection);
void native_set_retrad(int on); /* files.c */

/* The screen's sprite bank (CNTY_SEL_SPRITES): s32 offsets to its parts, its frame ids and
   each frame; a part is 7 s16 (u, v, w, h, clutX, clutY, mode), a frame its count, CLUT row
   and blending, then a part, x and y per piece */
#define BANK_MAX 4096
#define FRAMES_MAX 16
#define PANEL 2         /* the right panel: flags, their shadows and labels */
#define OPTION 4        /* the highlight of option 0 (around the flag, the label); 5 options, then the hidden two */
#define ROWS 7
#define VISIBLE 5
#define TOP 50          /* row r's flag at 52 + 34 r, its shadow 3 lower, its label 7 */
#define STEP 34
#define ROW_PIECES 12
#define FLAG_JP 17      /* the hidden column's flags: 17 Japan, 18 the USA */
#define SHADOW 19
#define LABEL_ES 9
#define LABEL_X 73
#define LABEL_DY 7
#define ARROW_X 159     /* in the panel, right of the labels and their highlight */
#define BOB_MS 400

static const struct {
    int16_t u, v, w, h, advance;
} LETTERS[] = {
    /* N, I and H of ENGLISH, O of ITALIANO, G of ENGLISH */
    {9, 136, 9, 14, 9}, {39, 136, 6, 14, 6}, {54, 136, 10, 14, 9}, {212, 120, 10, 14, 9},
    {9, 136, 9, 14, 9}, {18, 136, 10, 14, 10}, {212, 120, 10, 14, 9},
};
#define N_LETTERS ((int)(sizeof LETTERS / sizeof LETTERS[0]))
#define LETTER_CLUT_X 32
#define LETTER_CLUT_Y 255

/* Mexico's flag, 44 x 28 at 4 bits a pixel (two columns clear, as the others'), and the arrows
   (12 x 14: down, then up from row 8), with their CLUT: beside the screen's image (640, 0, 64
   halfwords wide), at (704, 0) and (716, 0), the CLUT under the flag */
#define MX_X 704
#define ARROW_VX 716
#define MX_CLUT_Y 28
static const uint8_t MX_PIXELS[28 * 22] = {
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x52, 0x25, 0x52, 0x25, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x45, 0x54, 0x52, 0x54, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x45, 0x44, 0x45, 0x54, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x52, 0x44, 0x44, 0x25, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x45, 0x54, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x52, 0x44, 0x54, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x45, 0x44, 0x54, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x45, 0x44, 0x44, 0x25, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x52, 0x25, 0x55, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x62, 0x26, 0x66, 0x26, 0x66, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x66, 0x66, 0x66, 0x26, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x92, 0x99, 0x99, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x72, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x72, 0x88, 0x77, 0x88, 0x78, 0x88, 0x78, 0x88, 0x77, 0x87, 0x77, 0x88, 0x77, 0x77, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x72, 0x78, 0x78, 0x78, 0x77, 0x87, 0x77, 0x78, 0x78, 0x78, 0x78, 0x78, 0x78, 0x77, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x72, 0x88, 0x77, 0x88, 0x77, 0x87, 0x77, 0x88, 0x77, 0x88, 0x78, 0x78, 0x78, 0x77, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x72, 0x78, 0x78, 0x78, 0x77, 0x87, 0x77, 0x78, 0x78, 0x78, 0x78, 0x78, 0x78, 0x77, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x72, 0x78, 0x78, 0x88, 0x78, 0x87, 0x77, 0x78, 0x78, 0x78, 0x78, 0x88, 0x77, 0x78, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x72, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x77, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
    0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x00,
};
static const uint8_t ARROWS[14 * 6] = {
    0x22, 0x22, 0x22, 0x22, 0x02, 0x00,
    0x20, 0x22, 0x22, 0x22, 0x77, 0x00,
    0x00, 0x22, 0x22, 0x72, 0x07, 0x00,
    0x00, 0x20, 0x22, 0x77, 0x00, 0x00,
    0x00, 0x00, 0x72, 0x07, 0x00, 0x00,
    0x00, 0x00, 0x70, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
    0x00, 0x20, 0x22, 0x00, 0x00, 0x00,
    0x00, 0x22, 0x22, 0x02, 0x00, 0x00,
    0x20, 0x22, 0x22, 0x22, 0x00, 0x00,
    0x22, 0x22, 0x22, 0x22, 0x02, 0x00,
    0x70, 0x77, 0x77, 0x77, 0x77, 0x00,
};
static const uint16_t MX_CLUT[16] = {
    0x0000, 0x1100, 0x7FFF, 0x1057, 0x0D2F, 0x0488, 0x0DC5, 0x1063, 0x7FFF, 0x5186,
};

static int s_top; /* the first row shown */

/* After the screen's images: Mexico's flag, the arrows and their CLUT into VRAM; the list at its top */
void native_cnty_upload(void) {
    RECT image = {MX_X, 0, 11, 28}, arrows = {ARROW_VX, 0, 3, 14}, clut = {MX_X, MX_CLUT_Y, 16, 1};

    LoadImage(&image, (uint32_t *)(void *)MX_PIXELS);
    LoadImage(&arrows, (uint32_t *)(void *)ARROWS);
    LoadImage(&clut, (uint32_t *)(void *)MX_CLUT);
    s_top = 0;
}

/* The highlighted option: the list scrolls to show it */
void native_cnty_select(int selection) {
    if (selection < s_top) {
        s_top = selection;
    } else if (selection >= s_top + VISIBLE) {
        s_top = selection - VISIBLE + 1;
    }
}

static int32_t rd(const uint8_t *p) {
    int32_t v;

    memcpy(&v, p, 4);
    return v;
}

static int16_t rd16(const uint8_t *p) {
    int16_t v;

    memcpy(&v, p, 2);
    return v;
}

/* The pieces that move with their row: the flags, their shadows and the labels */
static int on_a_row(int part) {
    return part == SHADOW || (part >= 5 && part <= 9) || (part >= 12 && part <= 16);
}

/* A piece into a frame's list */
static void put(int16_t *dst, int *n, int part, int x, int y) {
    dst[3 + 3 * *n] = (int16_t)part, dst[4 + 3 * *n] = (int16_t)x, dst[5 + 3 * *n] = (int16_t)y;
    (*n)++;
}

/* A part into the bank */
static uint8_t *add(uint8_t *o, int u, int v, int w, int h, int clutX, int clutY) {
    const int16_t p[7] = {(int16_t)u, (int16_t)v, (int16_t)w, (int16_t)h, (int16_t)clutX, (int16_t)clutY, 0};

    memcpy(o, p, 14);
    return o + 14;
}

/* The bank with the seven rows, five shown from s_top, or the bank as it is when it isn't the one expected */
const void *native_cnty_bank(const void *bank) {
    static int32_t words[BANK_MAX / 4]; /* aligned for the s16 */
    static const void *s_from;
    static int s_built = -1;
    static struct {
        int16_t part, x, dy;
    } row[ROWS][ROW_PIECES];
    static int pieces[ROWS];
    uint8_t *out = (uint8_t *)words, *o;
    const uint8_t *in = bank, *p0;
    int32_t parts, ids, frame[FRAMES_MAX];
    int nparts, nframes, i, at, f, r, letters, mexico, arrows, bob, key;

    if (in == NULL) {
        return bank;
    }
    bob = (int)(ui_ticks() / BOB_MS % 2);
    key = s_top * 2 + bob;
    if (bank == s_from && key == s_built) {
        return out;
    }
    parts = rd(in);
    ids = rd(in + 4);
    for (nframes = 0; nframes < FRAMES_MAX && in[ids + nframes] != 0xFF; nframes++) {
        if (in[ids + nframes] != nframes) {
            return bank;
        }
    }
    nparts = (ids - parts) / 14;
    if (nframes != 12 || parts != 8 + 4 * nframes || nparts != 23) {
        return bank;
    }
    for (f = 0; f < nframes; f++) {
        frame[f] = rd(in + 8 + 4 * f);
    }
    /* the header; the parts, then the new ones: the letters, Mexico's flag, the arrows; the ids */
    o = out + 8 + 4 * nframes;
    memcpy(o, in + parts, nparts * 14), o += nparts * 14;
    letters = nparts;
    for (i = 0; i < N_LETTERS; i++) {
        o = add(o, LETTERS[i].u, LETTERS[i].v, LETTERS[i].w, LETTERS[i].h, LETTER_CLUT_X, LETTER_CLUT_Y);
    }
    mexico = letters + N_LETTERS; /* u past 255: the next texture page, 704 */
    o = add(o, 256, 0, 44, 28, MX_X - 640, MX_CLUT_Y);
    arrows = mexico + 1; /* down, up */
    o = add(o, 256 + 4 * (ARROW_VX - MX_X), 0, 10, 6, MX_X - 640, MX_CLUT_Y);
    o = add(o, 256 + 4 * (ARROW_VX - MX_X), 8, 10, 6, MX_X - 640, MX_CLUT_Y);
    at = (int)(o - out);
    memcpy(out, &(int32_t){8 + 4 * nframes}, 4);
    memcpy(out + 4, &at, 4);
    memcpy(out + at, in + ids, nframes + 1);
    at = (at + nframes + 1 + 3) & ~3;
    /* the rows' pieces, at their offset from their flag's top: the disc's five, Japan's, Mexico's */
    memset(pieces, 0, sizeof pieces);
    p0 = in + frame[PANEL];
    for (i = 0; i < rd16(p0); i++) {
        int part = rd16(p0 + 6 + 6 * i), y = rd16(p0 + 10 + 6 * i);

        r = (y - TOP) / STEP;
        if (on_a_row(part) && r >= 0 && r < VISIBLE && pieces[r] < ROW_PIECES) {
            row[r][pieces[r]].part = (int16_t)part, row[r][pieces[r]].x = rd16(p0 + 8 + 6 * i);
            row[r][pieces[r]++].dy = (int16_t)(y - (TOP + 2 + STEP * r));
        }
    }
    row[5][0].part = SHADOW, row[5][0].x = 22, row[5][0].dy = 3;
    row[5][1].part = FLAG_JP, row[5][1].x = 20, row[5][1].dy = 0;
    for (i = 0, f = LABEL_X; i < N_LETTERS; f += LETTERS[i].advance, i++) {
        row[5][2 + i].part = (int16_t)(letters + i), row[5][2 + i].x = (int16_t)f, row[5][2 + i].dy = LABEL_DY;
    }
    pieces[5] = 2 + N_LETTERS;
    row[6][0] = row[5][0];
    row[6][1].part = (int16_t)mexico, row[6][1].x = 20, row[6][1].dy = 0;
    row[6][2].part = LABEL_ES, row[6][2].x = LABEL_X, row[6][2].dy = LABEL_DY;
    pieces[6] = 3;
    for (f = 0; f < nframes; f++) {
        const uint8_t *src = in + frame[f];
        int count = rd16(src), n = 0, k;
        int16_t *dst;

        if (at + 6 + (count + 16) * 6 > BANK_MAX) {
            return bank;
        }
        memcpy(out + 8 + 4 * f, &at, 4);
        dst = (int16_t *)(out + at);
        dst[1] = rd16(src + 2), dst[2] = rd16(src + 4);
        if (f >= OPTION && f < OPTION + ROWS) { /* option f - OPTION's highlight, on its row if shown */
            const uint8_t *first = in + frame[OPTION];

            r = f - OPTION - s_top;
            for (k = 0; k < rd16(first) && r >= 0 && r < VISIBLE; k++) {
                put(dst, &n, rd16(first + 6 + 6 * k), rd16(first + 8 + 6 * k), rd16(first + 10 + 6 * k) + STEP * r);
            }
        } else {
            /* the panel's tiles, then the rows shown, on top; the arrows */
            for (k = 0; k < count; k++) {
                int part = rd16(src + 6 + 6 * k);

                if (f != PANEL || !on_a_row(part)) {
                    put(dst, &n, part, rd16(src + 8 + 6 * k), rd16(src + 10 + 6 * k));
                }
            }
            for (r = 0; f == PANEL && r < VISIBLE; r++) {
                for (k = 0; k < pieces[s_top + r]; k++) {
                    put(dst, &n, row[s_top + r][k].part, row[s_top + r][k].x, TOP + 2 + STEP * r + row[s_top + r][k].dy);
                }
            }
            if (f == PANEL && s_top > 0) {
                put(dst, &n, arrows + 1, ARROW_X, TOP + 2 - bob);
            }
            if (f == PANEL && s_top + VISIBLE < ROWS) {
                put(dst, &n, arrows, ARROW_X, TOP + 2 + STEP * (VISIBLE - 1) + 22 + bob);
            }
        }
        dst[0] = (int16_t)n;
        at += 6 + 6 * n;
    }
    s_from = bank, s_built = key;
    return out;
}

int g_game_language = 0; /* 0 = unset, 1 = en, 2 = fr, 3 = de, 4 = it, 5 = es, 6 = ja, 7 = retrad */
const char *const GAME_LANG_KEYS[8] = {GAME_LANG_KEY_LIST};

/* Maps g_game_language (0..7) to the game's LANGUAGE constant, or -1 when unset. RETRAD is Spanish with data/retrad's
   files, as the language screen's seventh row: choosing it here turns them on, as the screen does. */
int native_game_language(void) {
    static const int MAP[] = {-1, 2, 3, 5, 4, 6, 0, 6};
    int ok = g_game_language >= 0 && g_game_language <= 7;

    if (ok && MAP[g_game_language] >= 0) {
        native_set_retrad(g_game_language == 7);
    }
    return ok ? MAP[g_game_language] : -1;
}
