/* "disc:deck/..." pictures: the deck editor's and the album's sprite sheet (STCRDDEK's, the album draws the same frames), the name entry's
   keyboard sheet and the cards as those screens lay them out, composed from the player's own disc (ui_cards.h). Each picture loads the files it
   needs into a VRAM of its own, composes, and frees it (as ui_status.c does). Specs:
     bg                 the scrolling backdrop's tile (frame 8), one period of 96 x 96
     f/N[@R]            frame N cropped to its drawn box (R: the CLUT row, a palette of the frame's)
     s/A-B[@R0-R1]      frames A..B (and CLUT rows R0..R1) side by side in equal cells (the union of their boxes): an image with "frames"
     kb/A-B             the same from the keyboard's sheet (its word keys: A = 60 delete, 68 space, 76 end, + LANGUAGE)
     grid/K             cards 64K+1 .. 64K+64 as the editor's grid draws them (picture, then the colour's frame over it), 8 x 8 cells of 32 x 32
     tile/K             the same as the album draws them (the colour's card frame, picture, AP / HP or the program sign), 8 x 8 cells of 40 x 46 */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_int.h"
#include "ui_cards.h"

#define VW 1024
#define VH 512
enum { F_SPRITES = 0x63E, F_IMAGES = 0x642, F_KEY_SPRITES = 0x770, F_KEYBOARD = 0x771 }; /* STCRDDEK_FILE_* (the PAL disc) */

static uint32_t u32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static const uint8_t *entry(const uint8_t *f, size_t n, int i) {
    uint32_t off = (size_t)i * 4 + 4 <= n ? u32le(f + i * 4) : 0;

    return off && off < n ? f + off : NULL;
}

typedef struct {
    uint8_t *sheet, *keys; /* the two sprite sheets' files */
    size_t sheet_n, keys_n;
    uint16_t *vram, *saved;
    int swapped;
} Disc;

static void disc_close(Disc *d) {
    if (d->swapped) ui_disc_swap_vram(d->saved);
    SDL_free(d->vram), SDL_free(d->sheet), SDL_free(d->keys);
    SDL_memset(d, 0, sizeof *d);
}

/* STCRDDEK_loadFiles (the sheet's textures at 0x280, 0) and the name entry's (its keyboard at 0x280, 0x100) */
static int disc_open(Disc *d) {
    static const int TIMS[2][3] = {{F_IMAGES, 0x280, 0}, {F_KEYBOARD, 0x280, 0x100}};
    int i;

    SDL_memset(d, 0, sizeof *d);
    if (!ui_disc_ready()) return 0;
    d->sheet = ui_disc_file(F_SPRITES, &d->sheet_n);
    d->keys = ui_disc_file(F_KEY_SPRITES, &d->keys_n);
    d->vram = (uint16_t *)SDL_calloc(VW * VH, 2);
    if (!d->vram || !d->sheet || !d->keys) return disc_close(d), 0;
    d->saved = ui_disc_swap_vram(d->vram), d->swapped = 1;
    for (i = 0; i < 2; i++) {
        size_t n;
        uint8_t *f = ui_disc_file(TIMS[i][0], &n);
        const uint8_t *a = f ? entry(f, n, 0) : NULL;

        if (a != NULL) ui_disc_tims(a, f + n, TIMS[i][1], TIMS[i][2], 0, 0);
        SDL_free(f);
    }
    return 1;
}

/* Draws a frame of the sheet (keys: the keyboard's) with its origin at (ox, oy) of out; box (when not NULL) grows by its parts' extent */
static int draw(Disc *d, int keys, int frame, int row, int box[4], uint32_t *out, int stride, int rows, int ox, int oy) {
    const uint8_t *f = keys ? d->keys : d->sheet, *sh = entry(f, keys ? d->keys_n : d->sheet_n, 0);
    int local[4] = {32767, 32767, -32768, -32768};

    /* the first part ends on top, as the sprite drawer's ordering table leaves it */
    return sh != NULL && ui_disc_frame(sh, f + (keys ? d->keys_n : d->sheet_n), frame, 0x280, keys ? 0x100 : 0, row, box ? box : local, out, stride, rows, ox, oy, 1, -1, 0);
}

static uint32_t *new_px(int w, int h) {
    return w > 0 && h > 0 && w <= 4096 && h <= 4096 ? (uint32_t *)SDL_calloc((size_t)w * h, 4) : NULL;
}

static uint8_t *cropped(Disc *d, int frame, int row, int *w, int *h) {
    int box[4] = {32767, 32767, -32768, -32768};
    uint32_t *px;

    if (!draw(d, 0, frame, row, box, NULL, 0, 0, 0, 0) || box[2] <= box[0] || box[3] <= box[1] || !(px = new_px(box[2] - box[0], box[3] - box[1]))) return NULL;
    draw(d, 0, frame, row, NULL, px, box[2] - box[0], box[3] - box[1], -box[0], -box[1]);
    *w = box[2] - box[0], *h = box[3] - box[1];
    return (uint8_t *)px;
}

/* frames a..b over CLUT rows r0..r1, one cell each (rows first), every cell the union of the frames' boxes */
static uint8_t *strip(Disc *d, int keys, int a, int b, int r0, int r1, int *w, int *h) {
    int box[4] = {32767, 32767, -32768, -32768}, f, r, n, cw, ch, found = 0;
    uint32_t *px;

    if (b < a || b - a >= 64 || r1 < r0 || r1 - r0 >= 16) return NULL;
    for (f = a; f <= b; f++) found += draw(d, keys, f, r0, box, NULL, 0, 0, 0, 0);
    cw = box[2] - box[0], ch = box[3] - box[1], n = (b - a + 1) * (r1 - r0 + 1);
    if (!found || cw <= 0 || ch <= 0 || cw * n > 8192 || !(px = new_px(cw * n, ch))) return NULL;
    for (r = r0; r <= r1; r++) {
        for (f = a; f <= b; f++) draw(d, keys, f, r, NULL, px, cw * n, ch, ((r - r0) * (b - a + 1) + f - a) * cw - box[0], -box[1]);
    }
    *w = cw * n, *h = ch;
    return (uint8_t *)px;
}

/* the backdrop: frame 8 over black, one period (96) each way from its (0, 0), as STCRDDEK_drawScreen scrolls it */
static uint8_t *backdrop(Disc *d, int *w, int *h) {
    uint32_t *big = new_px(432, 336), *t = new_px(96, 96);
    int i, y;

    if (!big || !t) return SDL_free(big), SDL_free(t), NULL;
    for (i = 0; i < 432 * 336; i++) big[i] = 0xFF000000u;
    draw(d, 0, 8, 0, NULL, big, 432, 336, 96, 96);
    for (y = 0; y < 96; y++) SDL_memcpy(&t[y * 96], &big[(96 + y) * 432 + 96], 96 * 4);
    SDL_free(big);
    *w = *h = 96;
    return (uint8_t *)t;
}

static void over(uint32_t *dst, uint32_t s) {
    uint32_t a = 255 - (s >> 24), r = 0;
    int k;

    if (s == 0) return;
    for (k = 0; k < 32; k += 8) r |= SDL_min(255u, (s >> k & 255) + (*dst >> k & 255) * a / 255) << k;
    *dst = r;
}

/* a card's picture (ui_cards.h) over a cell of out at (x, y) */
static void art(int id, uint32_t *out, int stride, int x, int y) {
    int w, h, i, j;
    uint32_t *px = (uint32_t *)ui_cards_image(SDL_itoa(id, (char[12]){0}, 10), &w, &h);

    for (j = 0; px && j < h; j++) {
        for (i = 0; i < w; i++) over(&out[(y + j) * stride + x + i], px[j * w + i]);
    }
    SDL_free(px);
}

/* 64 cards from 64k + 1 in an 8 x 8 sheet: the grid's (STCRDDEK_drawDeckCards: the picture, the colour's frame 0x52 + colour over it) or the
   album's (STCRDABM_drawCards: the frame colour - 1 under the picture at (4, 2), then AP "/" HP in the sheet's digits at y 33, or the
   program sign 0x1D) */
static uint8_t *cards(Disc *d, int k, int album, int *w, int *h) {
    int cw = album ? 40 : 32, ch = album ? 46 : 32, i;
    uint32_t *px = new_px(cw * 8, ch * 8);

    for (i = 0; px && i < 64; i++) {
        int id = k * 64 + i + 1, x = i % 8 * cw, y = i / 8 * ch;
        UiCardInfo c;

        if (id > UI_CARDS || !ui_card_info(id, &c) || c.color < 1 || c.color > 6) continue;
        if (!album) {
            art(id, px, cw * 8, x, y);
            draw(d, 0, 0x52 + c.color, 0, NULL, px, cw * 8, ch * 8, x, y);
            continue;
        }
        /* the frames and digits are drawn from their origin at the card's place (x + 0x23, y + 0x32 the frame; the picture at x + 0x27,
           y + 0x34): the cell starts at the frame's */
        draw(d, 0, c.color - 1, 0, NULL, px, cw * 8, ch * 8, x, y);
        art(id, px, cw * 8, x + 4, y + 2);
        if (c.kind != 0) draw(d, 0, 0x1D, 0, NULL, px, cw * 8, ch * 8, x + 4, y + 0x21);
        else {
            int v[2] = {c.ap, c.hp}, s, dx;

            for (s = 0; s < 2; s++) {
                dx = x + (s ? 0x17 : 4);
                if (v[s] / 10) draw(d, 0, 0x1E + v[s] / 10 % 10, 0, NULL, px, cw * 8, ch * 8, dx, y + 0x21);
                draw(d, 0, 0x1E + v[s] % 10, 0, NULL, px, cw * 8, ch * 8, dx + 7, y + 0x21);
            }
            draw(d, 0, 0x1C, 0, NULL, px, cw * 8, ch * 8, x + 0x12, y + 0x21);
        }
    }
    *w = cw * 8, *h = ch * 8;
    return (uint8_t *)px;
}

uint8_t *ui_deck_image(const char *spec, int *w, int *h) {
    const char *arg = strchr(spec, '/'), *at = strchr(spec, '@');
    int a = arg ? SDL_atoi(arg + 1) : 0, b = a, r0 = at ? SDL_atoi(at + 1) : 0, r1 = r0;
    uint8_t *out = NULL;
    Disc d;

    if (arg && strchr(arg, '-') && (!at || strchr(arg, '-') < at)) b = SDL_atoi(strchr(arg, '-') + 1);
    if (at && strchr(at, '-')) r1 = SDL_atoi(strchr(at, '-') + 1);
    if (!disc_open(&d)) return NULL;
    if (strcmp(spec, "bg") == 0) out = backdrop(&d, w, h);
    else if (strncmp(spec, "f/", 2) == 0) out = cropped(&d, a, r0, w, h);
    else if (strncmp(spec, "s/", 2) == 0) out = strip(&d, 0, a, b, r0, r1, w, h);
    else if (strncmp(spec, "kb/", 3) == 0) out = strip(&d, 1, a, b, r0, r1, w, h);
    else if (strncmp(spec, "grid/", 5) == 0 && a >= 0 && a < 5) out = cards(&d, a, 0, w, h);
    else if (strncmp(spec, "tile/", 5) == 0 && a >= 0 && a < 5) out = cards(&d, a, 1, w, h);
    disc_close(&d);
    return out;
}
