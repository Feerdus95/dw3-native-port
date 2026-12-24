/* The extra forms' side file, saves/card1.dw3x: what platform/forms.c writes it with and launcher/card.c reads it with.
   Plain C, no SDL; every function is static inline, so each file that includes this has its own copy.

   File      "DW3F"  u16 version (1)  u16 header size (16)  u32 flags (0)  u32 crc32 of the 12 bytes before
   Section   tag[4]  u32 length  u32 crc32(payload)  payload[length], then zeros to the next multiple of 4 (not in the crc)
   A slot's sections (FORM, SELS, GAUG, TAMR) start with   u8 slot (0..2)  u8 reserved[3]  u32 crc32 of the slot's save they belong to
   FORM      prefix  u32 count  count x { u32 identity, u8 partner, u8 level, u16 flags (0), u32 exp (24 bits), u32 skills (24 bits) }
   SELS      prefix  u8 n (8)  u8 pad[3]  n x { u32 slot[3], u32 battle }: the partners' chosen forms, as identities (0: none)
   GAUG      prefix  s16 gauge[8]  u8 underground (0 not known, 1 normal, 2 the extra chapter's; a file from before it ends at the gauges)
   TAMR      prefix  char name[24]  u32 seconds played  s32 exp[8]  u8 partners (8)  u8 stats (19)  u8 pad[2]  s16 over[8][19]:
             what the partners' stats pass the original's limits by (native_tamer.h), and what tells their game from another.
             u8 streak  u8 skills  u8 prizes  u8 told  u8 rank[skills]: the Tamer's (native_tamer_tree.h), by their place in the tree; a file
             from before them ends at over. Then u16 cards (316)  u8 rank[(cards + 1) / 2]: the cards' ranks (native_cards.h), by id, 4 bits
             each from the lowest; a file from before them ends there. More may follow; a port from before it keeps it as one it doesn't know
   NAMS      u32 count  count x { u32 identity, u8 len, char name[len] }: the forms' names, for a launcher without their mods
   All little-endian. A reader goes from section to section by their lengths and keeps the ones it doesn't know as they are. */
#ifndef NATIVE_DW3X_H
#define NATIVE_DW3X_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define DW3X_VERSION 1
#define DW3X_HEADER 16
#define DW3X_SECTION_HEAD 12
#define DW3X_PREFIX 8
#define DW3X_FORM_RECORD 16
#define DW3X_SELS_ENTRY 16
#define DW3X_TAMR_OVER (DW3X_PREFIX + 24 + 4 + 8 * 4 + 4) /* where over begins */
#define DW3X_TAMR_SIZE (DW3X_TAMR_OVER + 8 * 19 * 2) /* the least; the skills are from here on */
#define DW3X_SECTION_MAX (1u << 20) /* past these a file is read as far as they go */
#define DW3X_FILE_MAX (8u << 20)

enum { DW3X_ABSENT, DW3X_OK, DW3X_CORRUPT, DW3X_NEWER };      /* the file, by its header */
enum { DW3X_END, DW3X_SECTION, DW3X_TRUNCATED };              /* dw3x_next */
enum { DW3X_SLOT_BLANK, DW3X_SLOT_OK, DW3X_SLOT_STALE };      /* a slot in the file: none of its sections, one for its save, only others */

typedef struct Dw3xSection {
    char tag[5];
    const uint8_t *raw;     /* the whole section, its head and padding: what is kept byte for byte */
    size_t raw_size;
    const uint8_t *payload;
    uint32_t length;
    int crc_ok;
    int slot;               /* a slot's section with a good crc: its slot, and the crc of the save it belongs to; -1 otherwise */
    uint32_t slot_crc;
} Dw3xSection;

static inline uint32_t dw3x_crc32(const uint8_t *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    size_t i;
    int k;

    for (i = 0; i < n; i++) {
        c ^= p[i];
        for (k = 0; k < 8; k++) {
            c = c >> 1 ^ (0xEDB88320u & -(c & 1));
        }
    }
    return ~c;
}

static inline uint32_t dw3x_get32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline void dw3x_put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

static inline int dw3x_slot_tag(const char *tag) {
    return !memcmp(tag, "FORM", 4) || !memcmp(tag, "SELS", 4) || !memcmp(tag, "GAUG", 4) || !memcmp(tag, "TAMR", 4);
}

/* what the file is by its header: a bad magic, crc or size is CORRUPT (read as absent), a later version NEWER */
static inline int dw3x_header(const uint8_t *d, size_t n) {
    if (d == NULL || n == 0) {
        return DW3X_ABSENT;
    }
    if (n < DW3X_HEADER || n > DW3X_FILE_MAX || memcmp(d, "DW3F", 4) != 0 || dw3x_crc32(d, 12) != dw3x_get32(d + 12)) {
        return DW3X_CORRUPT;
    }
    if ((d[4] | d[5] << 8) > DW3X_VERSION) {
        return DW3X_NEWER;
    }
    return (d[6] | d[7] << 8) == DW3X_HEADER ? DW3X_OK : DW3X_CORRUPT;
}

static inline void dw3x_put_header(uint8_t *out) {
    memcpy(out, "DW3F", 4);
    out[4] = DW3X_VERSION, out[5] = 0;
    out[6] = DW3X_HEADER, out[7] = 0;
    dw3x_put32(out + 8, 0);
    dw3x_put32(out + 12, dw3x_crc32(out, 12));
}

/* the section at *POS into S, and *POS past it: DW3X_END at the end, DW3X_TRUNCATED when what's left isn't a whole section */
static inline int dw3x_next(const uint8_t *d, size_t n, size_t *pos, Dw3xSection *s) {
    size_t at = *pos, left, pad;
    uint32_t len;

    if (at >= n) {
        return DW3X_END;
    }
    left = n - at;
    if (left < DW3X_SECTION_HEAD) {
        return DW3X_TRUNCATED;
    }
    len = dw3x_get32(d + at + 4);
    pad = (4 - len % 4) % 4;
    if (len > DW3X_SECTION_MAX || len > left - DW3X_SECTION_HEAD || pad > left - DW3X_SECTION_HEAD - len) {
        return DW3X_TRUNCATED;
    }
    memcpy(s->tag, d + at, 4);
    s->tag[4] = 0;
    s->raw = d + at;
    s->raw_size = DW3X_SECTION_HEAD + len + pad;
    s->payload = d + at + DW3X_SECTION_HEAD;
    s->length = len;
    s->crc_ok = dw3x_crc32(s->payload, len) == dw3x_get32(d + at + 8);
    s->slot = -1;
    s->slot_crc = 0;
    if (s->crc_ok && dw3x_slot_tag(s->tag) && len >= DW3X_PREFIX && s->payload[0] < 3) {
        s->slot = s->payload[0];
        s->slot_crc = dw3x_get32(s->payload + 4);
    }
    *pos = at + s->raw_size;
    return DW3X_SECTION;
}

/* a FORM section's records (bounded by its length) */
static inline uint32_t dw3x_form_count(const Dw3xSection *s) {
    uint32_t n;

    if (s->length < DW3X_PREFIX + 4) {
        return 0;
    }
    n = dw3x_get32(s->payload + DW3X_PREFIX);
    return n <= (s->length - DW3X_PREFIX - 4) / DW3X_FORM_RECORD ? n : (s->length - DW3X_PREFIX - 4) / DW3X_FORM_RECORD;
}

static inline const uint8_t *dw3x_form_record(const Dw3xSection *s, uint32_t i) {
    return s->payload + DW3X_PREFIX + 4 + i * DW3X_FORM_RECORD;
}

/* SLOT in the file against the save it has now (SLOT_CRC); FORM gets the slot's FORM section when it is OK */
static inline int dw3x_slot_state(const uint8_t *d, size_t n, int slot, uint32_t slot_crc, Dw3xSection *form) {
    Dw3xSection s;
    size_t pos = DW3X_HEADER;
    int seen = 0;

    if (dw3x_header(d, n) != DW3X_OK) {
        return DW3X_SLOT_BLANK;
    }
    while (dw3x_next(d, n, &pos, &s) == DW3X_SECTION) {
        if (s.slot != slot) {
            continue;
        }
        seen = 1;
        if (s.slot_crc == slot_crc && !memcmp(s.tag, "FORM", 4)) {
            if (form != NULL) {
                *form = s;
            }
            return DW3X_SLOT_OK;
        }
    }
    return seen ? DW3X_SLOT_STALE : DW3X_SLOT_BLANK;
}

/* a section at OUT whose payload (LEN bytes) is already at OUT + DW3X_SECTION_HEAD: its head and padding; its whole size */
static inline size_t dw3x_seal(uint8_t *out, const char *tag, uint32_t len) {
    size_t pad = (4 - len % 4) % 4;

    memcpy(out, tag, 4);
    dw3x_put32(out + 4, len);
    dw3x_put32(out + 8, dw3x_crc32(out + DW3X_SECTION_HEAD, len));
    memset(out + DW3X_SECTION_HEAD + len, 0, pad);
    return DW3X_SECTION_HEAD + len + pad;
}

static inline void dw3x_put_prefix(uint8_t *p, int slot, uint32_t slot_crc) {
    p[0] = (uint8_t)slot, p[1] = p[2] = p[3] = 0;
    dw3x_put32(p + 4, slot_crc);
}

#endif
