/* "disc:status/..." pictures: the field menu's status sheet, backdrop and map, composed from the player's own disc as the original draws
   them (docs/ui-field-menu.md, "disc:status"). Each picture loads the files it needs into a VRAM of its own, composes, and frees it. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_int.h"
#include "../include/native_sewers_icon.h"

#define VW 1024
#define VH 512
enum { F_MENU_TEXTURES = 647, F_STATUS_SPRITES = 1028, F_STATUS_BG = 0x799 };
enum { SHEET_STATUS, SHEET_MAP, SHEET_TOWNS, SHEET_SPOTS };

/* STSTATUS_partnerAnims[p].frames, the rounds of 4 and of 6 repeated up to IDLE_STEPS */
#define IDLE_STEPS 12
static const uint8_t PARTNER_FRAMES[8][6] = {{7, 8, 9, 10, 9, 8}, {14, 15, 16, 15}, {11, 12, 13, 12}, {3, 4, 5, 6, 5, 4},
                                             {25, 26, 27, 28, 27, 26}, {0, 1, 2, 1}, {17, 18, 19, 20, 19, 18}, {21, 22, 23, 24, 23, 22}};

static int idle_frame(int p, int step) {
    return PARTNER_FRAMES[p][step % (PARTNER_FRAMES[p][4] ? 6 : 4)];
}

static uint32_t u32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* A file's entry (its offset table's n-th) */
static const uint8_t *entry(const uint8_t *f, size_t n, int i) {
    uint32_t off = (size_t)i * 4 + 4 <= n ? u32le(f + i * 4) : 0;

    return off && off < n ? f + off : NULL;
}

typedef struct {
    uint8_t *status, *bg_sheet, *bg_tex, *menu; /* the files (SDL_malloc'd) */
    size_t status_n, sheet_n, tex_n, menu_n;
    uint16_t *vram, *saved;
    int swapped;
} Disc;

static void disc_close(Disc *d) {
    if (d->swapped) ui_disc_swap_vram(d->saved);
    SDL_free(d->vram), SDL_free(d->status), SDL_free(d->bg_sheet), SDL_free(d->bg_tex), SDL_free(d->menu);
    SDL_memset(d, 0, sizeof *d);
}

/* half 0/1: the game's first or second half (its map); map: also its textures. As psxmenu's load(): STSTATUS_loadFiles and the map's */
static int disc_open(Disc *d, int half, int map) {
    const uint8_t *a;

    SDL_memset(d, 0, sizeof *d);
    if (!ui_disc_ready()) return 0;
    d->status = ui_disc_file(F_STATUS_SPRITES, &d->status_n);
    d->menu = ui_disc_file(F_MENU_TEXTURES, &d->menu_n);
    if (map) {
        d->bg_sheet = ui_disc_file(F_STATUS_BG + 2 * half, &d->sheet_n);
        d->bg_tex = ui_disc_file(F_STATUS_BG + 1 + 2 * half, &d->tex_n);
    }
    d->vram = (uint16_t *)SDL_calloc(VW * VH, 2);
    if (!d->vram || !d->status || !d->menu || (map && (!d->bg_sheet || !d->bg_tex))) return disc_close(d), 0;
    d->saved = ui_disc_swap_vram(d->vram), d->swapped = 1;
    if ((a = entry(d->menu, d->menu_n, 0)) != NULL) ui_disc_tims(a, d->menu + d->menu_n, 0x140, 0, 0, 0);
    /* STSTATUS_loadFiles loads FILE_STATUS_SPRITES + 1; the sheet is entry 0 of FILE_STATUS_SPRITES */
    {
        size_t n;
        uint8_t *tex = ui_disc_file(F_STATUS_SPRITES + 1, &n);

        if (tex == NULL) return disc_close(d), 0;
        if ((a = entry(tex, n, 0)) != NULL) ui_disc_tims(a, tex + n, 0x280, 0x100, 0, 0);
        SDL_free(tex);
    }
    if (map) {
        if ((a = entry(d->bg_tex, d->tex_n, 1)) != NULL) ui_disc_tims(a, d->bg_tex + d->tex_n, 0x380, 0x100, 0, 0);
        if ((a = entry(d->bg_tex, d->tex_n, 2)) != NULL) ui_disc_tims(a, d->bg_tex + d->tex_n, 0x300, 0x100, 0, 0);
        if ((a = entry(d->bg_tex, d->tex_n, 0)) != NULL) ui_disc_tims(a, d->bg_tex + d->tex_n, 0x280, 0, 0x140, 0x100);
    }
    return 1;
}

/* Draws frame of a sheet into out (stride x rows) with its drawn origin at (ox, oy); box (when not NULL) grows by its parts' extent */
static int draw(Disc *d, int sheet, int frame, int box[4], uint32_t *out, int stride, int rows, int ox, int oy) {
    const uint8_t *sh, *end;
    int tpx = 0x280, tpy = 0x100, altx = -1;
    int local[4] = {32767, 32767, -32768, -32768};

    if (sheet == SHEET_STATUS) sh = entry(d->status, d->status_n, 0), end = d->status + d->status_n;
    else {
        sh = entry(d->bg_sheet, d->sheet_n, sheet == SHEET_MAP ? 0 : sheet == SHEET_TOWNS ? 1 : 2), end = d->bg_sheet + d->sheet_n;
        tpx = sheet == SHEET_MAP ? 0x280 : sheet == SHEET_TOWNS ? 0x380 : 0x300;
        tpy = sheet == SHEET_MAP ? 0 : 0x100;
        altx = sheet == SHEET_MAP ? 0x140 : -1;
    }
    return sh != NULL && ui_disc_frame(sh, end, frame, tpx, tpy, 0, box ? box : local, out, stride, rows, ox, oy, sheet != SHEET_SPOTS, altx, 0); /* the spots' picture part is the last of its frame: it ends on top; the alt CLUT's row is the part's own (256..258) */
}

static uint32_t *new_px(int w, int h) {
    return w > 0 && h > 0 && w <= 4096 && h <= 4096 ? (uint32_t *)SDL_calloc((size_t)w * h, 4) : NULL;
}

/* count frames from first, each in a cell of cw x ch, side by side; a frame's drawn origin sits at (-bx, -by) of its cell */
static uint8_t *strip(Disc *d, int sheet, int first, int count, int bx, int by, int cw, int ch, int *w, int *h) {
    uint32_t *px = new_px(cw * count, ch);
    int i;

    for (i = 0; px && i < count; i++) draw(d, sheet, first + i, NULL, px, cw * count, ch, i * cw - bx, -by);
    *w = cw * count, *h = ch;
    return (uint8_t *)px;
}

/* a frame from its origin to the end of its drawn extent (nothing drawn to the left of or above it is kept) */
static uint8_t *from_origin(Disc *d, int sheet, int frame, int *w, int *h) {
    int box[4] = {32767, 32767, -32768, -32768};
    uint32_t *px;

    if (!draw(d, sheet, frame, box, NULL, 0, 0, 0, 0) || box[2] <= 0 || box[3] <= 0 || !(px = new_px(box[2], box[3]))) return NULL;
    draw(d, sheet, frame, NULL, px, box[2], box[3], 0, 0);
    *w = box[2], *h = box[3];
    return (uint8_t *)px;
}

/* a frame cropped to its drawn box */
static uint8_t *cropped(Disc *d, int sheet, int frame, int *w, int *h) {
    int box[4] = {32767, 32767, -32768, -32768};
    uint32_t *px;

    if (!draw(d, sheet, frame, box, NULL, 0, 0, 0, 0) || box[2] <= box[0] || box[3] <= box[1] || !(px = new_px(box[2] - box[0], box[3] - box[1]))) return NULL;
    draw(d, sheet, frame, NULL, px, box[2] - box[0], box[3] - box[1], -box[0], -box[1]);
    *w = box[2] - box[0], *h = box[3] - box[1];
    return (uint8_t *)px;
}

/* a step of a partner's idle round into a 34x38 cell: the first step's drawn pixels' box centred across, its top where the frame puts it (the
   origin is 1 down); the others keep its place, so they move as the game's do */
static void portrait(Disc *d, int p, int step, uint32_t *cell, int stride) {
    uint32_t scratch[96 * 96];
    int x0 = 96, y0 = 96, x1 = 0, y1 = 0, x, y;

    SDL_memset(scratch, 0, sizeof scratch);
    draw(d, SHEET_STATUS, idle_frame(p, 0), NULL, scratch, 96, 96, 48, 48);
    for (y = 0; y < 96; y++) {
        for (x = 0; x < 96; x++) {
            if (scratch[y * 96 + x] >> 24 == 0) continue;
            x0 = SDL_min(x0, x), y0 = SDL_min(y0, y), x1 = SDL_max(x1, x + 1), y1 = SDL_max(y1, y + 1);
        }
    }
    if (step != 0) {
        SDL_memset(scratch, 0, sizeof scratch);
        draw(d, SHEET_STATUS, idle_frame(p, step), NULL, scratch, 96, 96, 48, 48);
    }
    for (y = 0; y < 96; y++) {
        for (x = 0; x < 96; x++) {
            int dx = (34 - (x1 - x0)) / 2 + x - x0, dy = SDL_max(0, y0 - 47) + y - y0;

            if (dx >= 0 && dx < 34 && dy >= 0 && dy < 38) cell[dy * stride + dx] = scratch[y * 96 + x];
        }
    }
}

/* the backdrop's tile: status sprite 0x1D over black, from its (0, 0) one period (96) each way */
static uint32_t *bg_tile(Disc *d) {
    uint32_t *big = new_px(432, 336), *t = new_px(96, 96);
    int i, y;

    if (!big || !t) return SDL_free(big), SDL_free(t), NULL;
    for (i = 0; i < 432 * 336; i++) big[i] = 0xFF000000u;
    draw(d, SHEET_STATUS, 0x1D, NULL, big, 432, 336, 96, 96);
    for (y = 0; y < 96; y++) SDL_memcpy(&t[y * 96], &big[(96 + y) * 432 + 96], 96 * 4);
    SDL_free(big);
    return t;
}

/* "spot/38": the Sewers' mark, the port's own */
static uint8_t *sewers_mark(int *w, int *h) {
    uint32_t *px = new_px(25, NATIVE_SEWERS_H);
    int i;

    for (i = 0; px && i < 25 * NATIVE_SEWERS_H; i++) {
        uint32_t c = NATIVE_SEWERS_CLUT[NATIVE_SEWERS_PIXELS[i / 25][i % 25]];

        if (c) px[i] = (c & 31) * 255 / 31 | (c >> 5 & 31) * 255 / 31 << 8 | (c >> 10 & 31) * 255 / 31 << 16 | 0xFF000000u;
    }
    *w = 25, *h = NATIVE_SEWERS_H;
    return (uint8_t *)px;
}

/* "portraits", "portraits_idle", "portrait/3", "bg", "bg/426x240", "map@1", "spot/5", "town/9", "frame/40": see docs/ui-field-menu.md */
uint8_t *ui_status_image(const char *spec, int *w, int *h) {
    char name[24];
    const char *arg = strchr(spec, '/'), *at = strchr(spec, '@');
    int half = at && at[1] == '1', n = arg ? SDL_atoi(arg + 1) : 0, len = (int)(arg ? arg - spec : at ? at - spec : (int)strlen(spec)), i;
    Disc d;
    uint8_t *out = NULL;
    int map;

    if (len <= 0 || len >= (int)sizeof name || (at && at[1] != '0' && at[1] != '1')) return NULL;
    SDL_memcpy(name, spec, len), name[len] = 0;
    map = strcmp(name, "map") == 0 || strcmp(name, "spots") == 0 || strcmp(name, "spot") == 0 || strcmp(name, "towns") == 0 || strcmp(name, "town") == 0 ||
          strcmp(name, "pointer") == 0 || strcmp(name, "cursor") == 0 || strcmp(name, "home") == 0 || strcmp(name, "home_left") == 0;
    if (strcmp(name, "spot") == 0 && n == NATIVE_SEWERS_SPRITE) return sewers_mark(w, h);
    if (!disc_open(&d, half, map)) return NULL;
    if (strcmp(name, "portraits") == 0 && !arg) {
        uint32_t *px = new_px(34 * 8, 38);

        for (i = 0; px && i < 8; i++) portrait(&d, i, 0, px + i * 34, 34 * 8);
        *w = 34 * 8, *h = 38, out = (uint8_t *)px;
    } else if (strcmp(name, "portraits_idle") == 0 && !arg) {
        uint32_t *px = new_px(34 * IDLE_STEPS, 38 * 8);

        for (i = 0; px && i < 8 * IDLE_STEPS; i++) portrait(&d, i / IDLE_STEPS, i % IDLE_STEPS, px + i / IDLE_STEPS * 38 * 34 * IDLE_STEPS + i % IDLE_STEPS * 34, 34 * IDLE_STEPS);
        *w = 34 * IDLE_STEPS, *h = 38 * 8, out = (uint8_t *)px;
    } else if (strcmp(name, "portrait") == 0 && arg && n >= 0 && n < 8) {
        uint32_t *px = new_px(34, 38);

        if (px) portrait(&d, n, 0, px, 34);
        *w = 34, *h = 38, out = (uint8_t *)px;
    } else if (strcmp(name, "bg") == 0) {
        uint32_t *t = bg_tile(&d);
        int bw = 96, bh = 96;

        if (arg && SDL_sscanf(arg + 1, "%dx%d", &bw, &bh) != 2) bw = 0;
        if (t && bw >= 1 && bh >= 1 && bw <= 1024 && bh <= 1024) {
            uint32_t *px = bw == 96 && bh == 96 ? t : new_px(bw, bh);
            int x, y;

            for (y = 0; px && px != t && y < bh; y++) {
                for (x = 0; x < bw; x++) px[y * bw + x] = t[(y % 96) * 96 + x % 96];
            }
            if (px != t) SDL_free(t);
            *w = bw, *h = bh, out = (uint8_t *)px;
        } else SDL_free(t);
    } else if (strcmp(name, "map") == 0) {
        int box[4] = {32767, 32767, -32768, -32768};

        if (draw(&d, SHEET_MAP, 0, box, NULL, 0, 0, 0, 0) && box[2] > box[0] && box[3] > box[1]) {
            uint32_t *px = new_px(box[2] - box[0], box[3] - box[1]);

            if (px) draw(&d, SHEET_MAP, 0, NULL, px, box[2] - box[0], box[3] - box[1], -box[0], -box[1]);
            *w = box[2] - box[0], *h = box[3] - box[1], out = (uint8_t *)px;
        }
    } else if (strcmp(name, "spots") == 0 && !arg) out = strip(&d, SHEET_SPOTS, 0, 38, 0, 0, 25, 25, w, h);
    else if (strcmp(name, "spot") == 0 && arg && n >= 1 && n <= 37) out = from_origin(&d, SHEET_SPOTS, n, w, h);
    else if (strcmp(name, "towns") == 0 && !arg) out = strip(&d, SHEET_TOWNS, 0, 22, 0, 0, 106, 97, w, h);
    else if (strcmp(name, "town") == 0 && arg && n >= 1 && n <= 22) out = from_origin(&d, SHEET_TOWNS, n - 1, w, h);
    else if (strcmp(name, "pointer") == 0 && !arg) out = strip(&d, SHEET_SPOTS, 0x32, 3, -2, 0, 13, 21, w, h);
    else if (strcmp(name, "cursor") == 0 && !arg) out = strip(&d, SHEET_SPOTS, 0x38, 3, -19, -15, 39, 31, w, h);
    else if (strcmp(name, "home") == 0 && !arg) out = strip(&d, SHEET_SPOTS, 0x35, 3, 3, -39, 30, 35, w, h);
    else if (strcmp(name, "home_left") == 0 && !arg) out = strip(&d, SHEET_SPOTS, 0x3B, 3, -33, -39, 30, 35, w, h);
    else if (strcmp(name, "frame") == 0 && arg && n >= 0 && n < 255) out = cropped(&d, SHEET_STATUS, n, w, h);
    disc_close(&d);
    return out;
}
