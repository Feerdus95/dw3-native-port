/* Card games for the UI themes (ui_cards.h): the cards' headers and pictures from the disc's five card files (also in the UI editor). */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_int.h"
#include "ui_cards.h"

#define REC 1580   /* sizeof CardImage: a 12-byte header and the card's TIM */
#define F_CARDS 2038 /* CARD_IMAGE_FILES (the PAL disc), 64 cards a file */

static const int8_t KIND[17] = {0, 1, 1, 1, 2, 1, 1, 2, 2, 1, 1, 2, 1, 1, 2, 0, 0}; /* CARD_KINDS */

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static unsigned le16(const uint8_t *p) { return (unsigned)(p[0] | p[1] << 8); }

/* A card's record in its file (the files stay loaded) */
static const uint8_t *record(int id) {
    static uint8_t *file[5];
    static size_t len[5];
    int f = (id - 1) >> 6, o = ((id - 1) & 63) * REC;

    if (id < 1 || id > UI_CARDS) return NULL;
    if (file[f] == NULL && (file[f] = ui_disc_file(F_CARDS + f, &len[f])) == NULL) return NULL;
    return (size_t)(o + REC) <= len[f] ? file[f] + o : NULL;
}

int ui_card_info(int id, UiCardInfo *o) {
    const uint8_t *r = record(id);

    if (r == NULL) return 0;
    o->color = r[0], o->ap = r[1], o->hp = r[2], o->kind = r[3] < 17 ? KIND[r[3]] : -1;
    o->points = r[5], o->level = r[6], o->rank = (int16_t)le16(r + 8);
    return 1;
}

/* The card's 32x32 8-bit TIM through its CLUT: premultiplied RGBA, transparent where the colour is 0 */
static int decode(const uint8_t *r, uint32_t *px) {
    const uint8_t *t = r + 12, *end = r + REC, *pal, *q;
    unsigned cn, iw, ih, x, y;

    if (!(le32(t + 4) & 8)) return 0; /* a TIM with a CLUT */
    q = t + 8;
    cn = le16(q + 8) * le16(q + 10), pal = q + 12;
    q += le32(q);
    iw = le16(q + 8) * 2, ih = le16(q + 10);
    if (iw != 32 || ih != 32 || q + 12 + iw * ih > end || pal + cn * 2 > end) return 0;
    for (y = 0; y < ih; y++) {
        for (x = 0; x < iw; x++) {
            unsigned i = q[12 + y * iw + x], c = i < cn ? le16(pal + i * 2) : 0;

            px[y * 32 + x] = c == 0 ? 0 : ((c & 31) * 255 / 31) | (((c >> 5) & 31) * 255 / 31) << 8 | (((c >> 10) & 31) * 255 / 31) << 16 | 0xFF000000u;
        }
    }
    return 1;
}

UiTex *ui_card_art(int id) {
    static UiTex *art[UI_CARDS + 1];
    const uint8_t *r;

    if (id < 1 || id > UI_CARDS) return NULL;
    if (art[id] != NULL) return art[id];
    if ((r = record(id)) == NULL) return NULL;
    if ((art[id] = ui_tex_new(32, 32)) == NULL) return NULL;
    decode(r, (uint32_t *)art[id]->px); /* a card that does not decode stays blank (none of the 315 does) */
    art[id]->nearest = 1, art[id]->gen++, art[id]->dy0 = art[id]->h, art[id]->dy1 = 0;
    return art[id];
}

uint8_t *ui_cards_image(const char *spec, int *w, int *h) {
    const uint8_t *r = record(SDL_atoi(spec));
    uint32_t *px;

    if (r == NULL || (px = (uint32_t *)SDL_calloc(32 * 32, 4)) == NULL) return NULL;
    if (!decode(r, px)) return SDL_free(px), NULL;
    *w = *h = 32;
    return (uint8_t *)px;
}
