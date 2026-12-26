/* "disc:shop/..." pictures of the card shop (ui_cards.h), composed from the player's own disc as STCRDSHP draws them: its sprite sheet
   (FILE_CARDSHOP_SPRITES, the deck editor's too) over its textures (FILE_CARDSHOP_IMAGES at 0x280, 0), in a VRAM of their own.
     kinds     the mark of a card's colour or kind beside its points (STCRDSHP_drawBuy): 8 cells of 34 x 16, frames 0x12..0x19 at their
               origin: 0 and 1 the other kinds' marks (CardDrawer.getKind 1, 2), 2..7 the colour cubes of colours 1..6
     owned     the mark beside how many of the card the player has (frame 0x10), 16 x 16
     bg        the scrolling background's tile (frame 8; it scrolls one period, 96, down and right), 96 x 96
     itembg    the item shop's background tile (frame 0x14 of FILE_SHOP_SPRITES), 96 x 96
     frame/<n> any frame of the sheet, cropped to what it draws */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_int.h"
#include "ui_cards.h"

#define VW 1024
#define VH 512
enum { F_SHEET = 0x63E, F_TEXTURES = 0x642, F_ITEM_SHEET = 0x402 }; /* the PAL disc's (card_packs.h, item_shop.h, VERSION_EU) */
#define TPX 0x280
#define TPY 0 /* the card shop's textures; the item shop's are at 0x100 */

static uint32_t u32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* A file's entry (its offset table's n-th) */
static const uint8_t *entry(const uint8_t *f, size_t n, int i) {
    uint32_t off = (size_t)i * 4 + 4 <= n ? u32le(f + i * 4) : 0;

    return off && off < n ? f + off : NULL;
}

typedef struct {
    uint8_t *sheet;
    size_t sheet_n;
    const uint8_t *sh;
    uint16_t *vram, *saved;
    int ty;
} Sheet;

static void sheet_close(Sheet *s) {
    if (s->saved != NULL || s->vram != NULL) ui_disc_swap_vram(s->saved);
    SDL_free(s->vram), SDL_free(s->sheet);
    SDL_memset(s, 0, sizeof *s);
}

/* STCRDSHP_loadFiles: the textures' archive at (0x280, 0); the sheet is entry 0 of its file */
static int sheet_open(Sheet *s, int sheet, int textures, int ty) {
    uint8_t *tex;
    size_t tex_n;
    const uint8_t *a;

    SDL_memset(s, 0, sizeof *s);
    if (!ui_disc_ready()) return 0;
    s->sheet = ui_disc_file(sheet, &s->sheet_n);
    tex = ui_disc_file(textures, &tex_n);
    s->ty = ty;
    s->vram = (uint16_t *)SDL_calloc(VW * VH, 2);
    if (s->sheet == NULL || tex == NULL || s->vram == NULL || (s->sh = entry(s->sheet, s->sheet_n, 0)) == NULL) {
        SDL_free(tex), SDL_free(s->vram), SDL_free(s->sheet);
        SDL_memset(s, 0, sizeof *s);
        return 0;
    }
    s->saved = ui_disc_swap_vram(s->vram);
    if ((a = entry(tex, tex_n, 0)) != NULL) ui_disc_tims(a, tex + tex_n, TPX, ty, 0, 0);
    SDL_free(tex);
    return 1;
}

/* A frame drawn with its origin at (ox, oy) of out; box (when not NULL) grows by its parts' extent */
static int draw(Sheet *s, int frame, int box[4], uint32_t *out, int stride, int rows, int ox, int oy) {
    int local[4] = {32767, 32767, -32768, -32768};

    return ui_disc_frame(s->sh, s->sheet + s->sheet_n, frame, TPX, s->ty, 0, box ? box : local, out, stride, rows, ox, oy, 1, -1, 0);
}

static uint32_t *new_px(int w, int h) {
    return w > 0 && h > 0 && w <= 4096 && h <= 4096 ? (uint32_t *)SDL_calloc((size_t)w * h, 4) : NULL;
}

/* count frames from first, each with its origin at the corner of a cell of cw x ch, side by side */
static uint8_t *strip(Sheet *s, int first, int count, int cw, int ch, int *w, int *h) {
    uint32_t *px = new_px(cw * count, ch);
    int i;

    for (i = 0; px && i < count; i++) draw(s, first + i, NULL, px, cw * count, ch, i * cw, 0);
    *w = cw * count, *h = ch;
    return (uint8_t *)px;
}

/* a frame cropped to its drawn box */
static uint8_t *cropped(Sheet *s, int frame, int *w, int *h) {
    int box[4] = {32767, 32767, -32768, -32768};
    uint32_t *px;

    if (!draw(s, frame, box, NULL, 0, 0, 0, 0) || box[2] <= box[0] || box[3] <= box[1] || !(px = new_px(box[2] - box[0], box[3] - box[1]))) return NULL;
    draw(s, frame, NULL, px, box[2] - box[0], box[3] - box[1], -box[0], -box[1]);
    *w = box[2] - box[0], *h = box[3] - box[1];
    return (uint8_t *)px;
}

/* the background's tile: frame 8 (it spans -96..336 x -96..240 from its origin) over black, one period from its origin */
static uint8_t *bg_tile(Sheet *s, int frame, int *w, int *h) {
    uint32_t *big = new_px(432, 336), *t = new_px(96, 96);
    int i, y;

    if (!big || !t) return SDL_free(big), SDL_free(t), NULL;
    for (i = 0; i < 432 * 336; i++) big[i] = 0xFF000000u;
    draw(s, frame, NULL, big, 432, 336, 96, 96);
    for (y = 0; y < 96; y++) SDL_memcpy(&t[y * 96], &big[(96 + y) * 432 + 96], 96 * 4);
    SDL_free(big);
    *w = *h = 96;
    return (uint8_t *)t;
}

uint8_t *ui_shop_image(const char *spec, int *w, int *h) {
    Sheet s;
    uint8_t *out = NULL;

    if (strcmp(spec, "itembg") == 0) { /* the item shop's background: frame 0x14 of its own sheet */
        if (!sheet_open(&s, F_ITEM_SHEET, F_ITEM_SHEET + 1, 0x100)) return NULL;
        out = bg_tile(&s, 0x14, w, h);
        sheet_close(&s);
        return out;
    }
    if (!sheet_open(&s, F_SHEET, F_TEXTURES, TPY)) return NULL;
    if (strcmp(spec, "kinds") == 0) out = strip(&s, 0x12, 8, 34, 16, w, h);
    else if (strcmp(spec, "owned") == 0) out = strip(&s, 0x10, 1, 16, 16, w, h);
    else if (strcmp(spec, "bg") == 0) out = bg_tile(&s, 8, w, h);
    else if (strncmp(spec, "frame/", 6) == 0 && SDL_atoi(spec + 6) >= 0 && SDL_atoi(spec + 6) < 255) out = cropped(&s, SDL_atoi(spec + 6), w, h);
    sheet_close(&s);
    return out;
}
