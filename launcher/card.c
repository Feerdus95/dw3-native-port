/* A memory card image (128 KB): this game's file in it, its three slots, and whether each slot's extra Digimon (the port's DW3X
   area and its side file card1.dw3x, platform/forms.c) still belong to the save they sit beside. Read only. */
#define NATIVE_CARD_NAMES
#include "launcher.h"
#include "../include/native_cardname.h"
#include "../include/native_dw3x.h"

enum {
    BLOCK = 0x2000, FRAME = 128, SLOT_START = 0x300, SLOT_SIZE = 0x2700, SAVE_BYTES = 0x26C4, SUM_BYTES = 9920, TAIL = 0x7800,
    AREA = 680, G_TIME = 0x4C
};

#define crc32(p, n) dw3x_crc32(p, (size_t)(n))

static int s16(const Uint8 *p) { return (Sint16)(p[0] | p[1] << 8); }
static Uint32 u32(const Uint8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (Uint32)p[3] << 24; }

/* the file's first block in the directory, or 0 */
static int first_block(const Uint8 *d)
{
    for (int f = 1; f < 16; f++) {
        if ((d[f * FRAME] & 0xF0) == 0x50 && !SDL_strncmp((const char *)d + f * FRAME + 10, "BESLES-03936DMW3-EUR", 20)) {
            return f;
        }
    }
    return 0;
}

/* N bytes of the file from OFS, following its blocks */
static bool file_read(const Uint8 *d, int block, int ofs, Uint8 *out, int n)
{
    while (n > 0) {
        for (; block && ofs >= BLOCK; ofs -= BLOCK) {
            const int next = d[block * FRAME + 8] | d[block * FRAME + 9] << 8;
            block = next == 0xFFFF ? 0 : next + 1;
        }
        const int part = SDL_min(n, BLOCK - ofs);
        if (!block) {
            return false;
        }
        SDL_memcpy(out, d + block * BLOCK + ofs, part);
        out += part, ofs += part, n -= part;
    }
    return true;
}

/* the extra Digimon area of a slot against the save it sits beside (version 2 holds a crc of the save) */
static void forms_of(const Uint8 *a, const Uint8 *g, SlotInfo *s)
{
    int header = 16, i = 0;
    s->forms = F_NONE;
    s->count = 0;
    for (; i < AREA && a[i] == a[0]; i++) {}
    if (i == AREA && (a[0] == 0 || a[0] == 0xFF)) {
        return;
    }
    if (SDL_memcmp(a, "DW3X", 4) != 0) {
        s->forms = F_BAD;
    } else if (a[4] > 2) {
        s->forms = F_NEWER;
    } else {
        const int n = a[6] | a[7] << 8;
        header = a[4] == 1 ? 12 : 16;
        s->count = n;
        s->forms = a[4] == 0 || n > (AREA - header) / 10 || crc32(a + header, n * 10) != u32(a + 8) ? F_BAD
                 : a[4] >= 2 && u32(a + 12) != crc32(g, SAVE_BYTES) ? F_STALE : F_READY;
    }
}

/* the side file's part in a slot, as the game reads it: its forms when it has the slot's save's, with those only the area has */
static void side_of(const Uint8 *side, size_t side_size, const Uint8 *a, const Uint8 *g, SlotInfo *s, int k)
{
    const int header = dw3x_header(side, side_size);
    Dw3xSection form;
    s->side = header == DW3X_ABSENT ? F_NONE : header == DW3X_NEWER ? F_NEWER : header == DW3X_CORRUPT ? F_BAD : F_NONE;
    if (header != DW3X_OK) {
        return;
    }
    const int state = dw3x_slot_state(side, side_size, k, crc32(g, SAVE_BYTES), &form);
    s->side = state == DW3X_SLOT_OK ? F_READY : state == DW3X_SLOT_STALE ? F_STALE : F_NONE;
    if (state != DW3X_SLOT_OK) {
        return;
    }
    const Uint32 n = dw3x_form_count(&form);
    int count = (int)n;
    if (s->forms == F_READY) { /* the area's records the side file hasn't */
        const int header_size = a[4] == 1 ? 12 : 16;
        for (int i = 0; i < s->count; i++) {
            const Uint8 *r = a + header_size + i * 10;
            bool found = false;
            for (Uint32 j = 0; j < n && !found; j++) {
                const Uint8 *f = dw3x_form_record(&form, j);
                found = f[4] == r[0] && dw3x_get32(f) == (Uint32)(r[1] | r[2] << 8);
            }
            count += !found;
        }
    }
    s->forms = F_READY;
    s->count = count;
}

void card_file(int at, char *name, int size)
{
    native_card_name(name, (size_t)size, rando_card(), at / NATIVE_CARD_PAGES, at % NATIVE_CARD_PAGES);
}

int card_newest(const char *dir)
{
    SDL_Time newest = 0;
    int best = 0;
    for (int at = 0; at < CARD_COUNT; at++) {
        char name[64], path[1300];
        SDL_PathInfo info;
        card_file(at, name, sizeof name);
        SDL_snprintf(path, sizeof path, "%s/%s.mcd", dir, name);
        if (SDL_GetPathInfo(path, &info) && info.modify_time > newest) {
            newest = info.modify_time;
            best = at;
        }
    }
    return best;
}

/* a memory card image with this game's file: its slots; false when it is anything else. SIDE is its side file, NULL if none */
bool card_parse(const Uint8 *d, size_t size, const Uint8 *side, size_t side_size, Card *c)
{
    static Uint8 g[SLOT_SIZE];
    const int block = size == CARD_SIZE && d[0] == 'M' && d[1] == 'C' ? first_block(d) : 0;
    bool any = false;
    if (!block) {
        return false;
    }
    for (int k = 0; k < SAVE_SLOTS; k++) {
        Uint8 area[AREA], x = 0;
        SlotInfo *s = &c->slot[k];
        *s = (SlotInfo){0};
        if (!file_read(d, block, SLOT_START + k * SLOT_SIZE, g, SLOT_SIZE) || !file_read(d, block, TAIL + k * AREA, area, AREA)) {
            return false;
        }
        for (int i = 4; i < 4 + SUM_BYTES; i++) {
            x ^= g[i];
        }
        bool zero = true;
        for (int i = 0; i < FRAME; i++) {
            zero = zero && g[i] == 0;
        }
        s->state = zero ? SL_EMPTY : x == g[0] ? SL_OK : SL_DAMAGED;
        s->hours = s16(g + G_TIME), s->minutes = s16(g + G_TIME + 2);
        if (s->state == SL_OK) {
            forms_of(area, g, s);
            side_of(side, side_size, area, g, s, k);
        }
        any = any || s->state == SL_OK;
    }
    return any;
}

/* a card as the game makes it: its file of 4 blocks, slot 1 (the second) saved, with an area of version 2 and one record */
void card_make(Uint8 *d)
{
    SDL_memset(d, 0, CARD_SIZE);
    d[0] = 'M', d[1] = 'C';
    for (int f = 1; f <= 4; f++) {
        d[f * FRAME] = f == 1 ? 0x51 : 0x52;
        d[f * FRAME + 8] = f == 4 ? 0xFF : f, d[f * FRAME + 9] = f == 4 ? 0xFF : 0;
    }
    SDL_memcpy(d + FRAME + 10, "BESLES-03936DMW3-EUR", 20);
    Uint8 *g = d + BLOCK + SLOT_START + SLOT_SIZE;
    g[8] = 1;
    for (int i = 4; i < 4 + SUM_BYTES; i++) {
        g[0] ^= g[i];
    }
    Uint8 *a = d + BLOCK + TAIL + AREA;
    SDL_memset(a, 0xFF, AREA);
    SDL_memcpy(a, "DW3X", 4);
    a[4] = 2, a[5] = 0, a[6] = 1, a[7] = 0;
    SDL_memset(a + 16, 7, 10);
    const Uint32 records = crc32(a + 16, 10), save = crc32(g, SAVE_BYTES);
    SDL_memcpy(a + 8, &records, 4), SDL_memcpy(a + 12, &save, 4);
}

/* a side file for the card card_make makes: slot 1's forms, N of them (identities 0x80000000 + i, partner 3), for its save as it
   is now; SIZE gets its size (at most 16 + 12 + 12 + 16 * N + 3) */
void card_side_make(const Uint8 *d, Uint8 *out, size_t *size, int n)
{
    const Uint8 *g = d + BLOCK + SLOT_START + SLOT_SIZE;
    Uint8 *p = out + DW3X_HEADER + DW3X_SECTION_HEAD;
    dw3x_put_header(out);
    dw3x_put_prefix(p, 1, crc32(g, SAVE_BYTES));
    dw3x_put32(p + DW3X_PREFIX, (Uint32)n);
    for (int i = 0; i < n; i++) {
        Uint8 *r = p + DW3X_PREFIX + 4 + i * DW3X_FORM_RECORD;
        SDL_memset(r, 0, DW3X_FORM_RECORD);
        dw3x_put32(r, 0x80000000u + (Uint32)i);
        r[4] = 3, r[5] = 1;
    }
    *size = DW3X_HEADER + dw3x_seal(out + DW3X_HEADER, "FORM", DW3X_PREFIX + 4 + (Uint32)n * DW3X_FORM_RECORD);
}

/* the card made above, then a slot saved by someone else, an area of version 1 and one of a newer version; and its side file */
int card_selftest(void)
{
    static Uint8 d[CARD_SIZE];
    Uint8 side[256];
    size_t side_size;
    Card c;
    int bad = 0;
    card_make(d);
    card_side_make(d, side, &side_size, 2);
    Uint8 *g = d + BLOCK + SLOT_START + SLOT_SIZE, *a = d + BLOCK + TAIL + AREA;
    bad += !card_parse(d, sizeof d, NULL, 0, &c) || c.slot[0].state != SL_EMPTY || c.slot[1].state != SL_OK || c.slot[1].forms != F_READY || c.slot[1].count != 1;
    bad += c.slot[1].side != F_NONE;
    /* the side file OK: its two and the area's one */
    bad += !card_parse(d, sizeof d, side, side_size, &c) || c.slot[1].forms != F_READY || c.slot[1].side != F_READY || c.slot[1].count != 3;
    side[2] ^= 1; /* a damaged one is as none */
    bad += !card_parse(d, sizeof d, side, side_size, &c) || c.slot[1].side != F_BAD || c.slot[1].count != 1;
    side[2] ^= 1;
    d[FRAME] = 0; /* no file of the game's */
    bad += card_parse(d, sizeof d, NULL, 0, &c);
    d[FRAME] = 0x51;
    g[SAVE_BYTES - 1] ^= 1, g[0] ^= 1; /* saved since by someone else (its checksum kept): the area's save is no longer the slot's */
    bad += !card_parse(d, sizeof d, side, side_size, &c) || c.slot[1].forms != F_STALE || c.slot[1].side != F_STALE;
    a[4] = 1; /* version 1 has nothing to compare */
    SDL_memmove(a + 12, a + 16, 10);
    SDL_memset(a + 22, 0xFF, AREA - 22);
    bad += !card_parse(d, sizeof d, NULL, 0, &c) || c.slot[1].forms != F_READY;
    a[4] = 3;
    bad += !card_parse(d, sizeof d, NULL, 0, &c) || c.slot[1].forms != F_NEWER;
    return bad;
}
