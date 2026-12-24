/* The Digimon the port adds to a partner (BladeGarurumon, and the mods' forms), kept past the game's 44 by an identity
   that doesn't depend on which mods are installed or their order (include/native_forms.h).

   They are saved in two places. The side file saves/card1.dw3x (include/native_dw3x.h) holds them all, the partners'
   chosen forms (SELS), the gauges (GAUG) and the stats past the original's limits (TAMR), each slot's sections tied to the save they were written with by its crc.
   The memory card's own file keeps, in its last 0x800 bytes, which the game never reads or writes (kb/docs/save_flow.md,
   0x7800), one area of 680 bytes a save slot with the forms whose identity is a game id (<= 0xFFFF): what an older port
   reads. Nothing in the game's own sections changes, so the card is still a standard one and its checksums hold; a PSX or
   a port without this just doesn't see the forms.

   An area is   "DW3X"  u8 version  u8 flags  u16 count  u32 crc32(records)  [version 2: u32 crc32(the slot's save)]
                count x { u8 partner, u16 form, u8 level, u24 exp, u24 skills }
   Version 2 ties the area to the save it was written with: a save written since by something that doesn't know
   the areas (the original game, an emulator, an imported card) leaves the area STALE, and its forms aren't loaded.

   The game's state in this file is the store (the forms of the game being played, on the heap: a savestate doesn't
   have them); the card is where it is kept. A load stages its slot's area and side file sections, and commits them
   once the slot is in GAME (native_forms_commit); a save writes the store to both when the slot's data is. The pure
   part (encode, decode, the store) has no card or SDL in it: tools/test_forms.c and test_dw3x.c run it.

   Migration: a save from before the areas has its BladeGarurumon in the partners'
   pad bytes (main/game/partner.c's old storage): a load with no area for a form
   reads it from there (native_extra_loaded), so the first save writes it as a record.
   The pad bytes are left as they were. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "../include/native_forms.h"
#include "../include/native_dw3x.h"

#define AREA_VERSION 2
#define AREA_HEADER_V1 12
#define AREA_HEADER 16
#define RECORD_SIZE 10
#define SLOT_COUNT 3
#define AREA_SIZE 680 /* 3 areas in the 0x800 of the tail */

typedef struct Forms {
    NativeForm *f;
    int n, cap;
} Forms;

#define AREA_BLANK NATIVE_AREA_BLANK
#define AREA_OK NATIVE_AREA_OK
#define AREA_BAD NATIVE_AREA_BAD
#define AREA_NEWER NATIVE_AREA_NEWER
#define AREA_FOREIGN NATIVE_AREA_FOREIGN
#define AREA_STALE NATIVE_AREA_STALE

static Forms s_store, s_stage;
static NativeExtra s_extra, s_stage_extra;
#define TAMR_BYTES (DW3X_TAMR_SIZE + 4 + NTS_COUNT + 2 + (NATIVE_CARD_IDS + 1) / 2) /* a TAMR written now */
static NativeExtra s_older, s_stage_older; /* only the TAMR: the one before an EARLIER one */
static int s_staged;

#define crc32(p, n) dw3x_crc32(p, (size_t)(n))
#define get32 dw3x_get32
#define put32 dw3x_put32

static int all_same(const uint8_t *p, int n) {
    int i;

    for (i = 1; i < n; i++) {
        if (p[i] != p[0]) {
            return 0;
        }
    }
    return p[0] == 0x00 || p[0] == 0xFF;
}

/* what identifies a slot's save, for the areas of version 2 and the side file */
uint32_t native_slot_crc(const unsigned char *save) {
    return crc32(save, NATIVE_SAVE_BYTES);
}

/* --- the store --- */

static int find(const Forms *s, int partner, unsigned identity) {
    int i;

    for (i = 0; i < s->n; i++) {
        if (s->f[i].partner == partner && s->f[i].identity == identity) {
            return i;
        }
    }
    return -1;
}

/* F as a new record of S; 0 when there's no memory for it */
static int add(Forms *s, const NativeForm *f) {
    if (s->n == s->cap) {
        int cap = s->cap ? s->cap * 2 : 32;
        NativeForm *grown = realloc(s->f, (size_t)cap * sizeof *grown);

        if (grown == NULL) {
            return 0;
        }
        s->f = grown;
        s->cap = cap;
    }
    s->f[s->n] = *f;
    s->f[s->n].exp &= 0xFFFFFF;
    s->f[s->n].skills &= 0xFFFFFF;
    s->n++;
    return 1;
}

/* whether A got further than B */
static int further(const NativeForm *a, const NativeForm *b) {
    return a->level > b->level || (a->level == b->level && a->exp > b->exp);
}

/* F into S: added, or kept over the record S has when it got further */
static int put_further(Forms *s, const NativeForm *f) {
    int i = find(s, f->partner, f->identity);

    if (i < 0) {
        return add(s, f);
    }
    if (further(f, &s->f[i])) {
        s->f[i] = *f;
        s->f[i].exp &= 0xFFFFFF;
        s->f[i].skills &= 0xFFFFFF;
    }
    return 1;
}

int native_form_get(int partner, unsigned identity, NativeForm *out) {
    int i = find(&s_store, partner, identity);

    if (i >= 0 && out != NULL) {
        *out = s_store.f[i];
    }
    return i >= 0;
}

int native_form_set(const NativeForm *f) {
    int i = find(&s_store, f->partner, f->identity);

    if (i < 0) {
        return add(&s_store, f);
    }
    s_store.f[i] = *f;
    s_store.f[i].exp &= 0xFFFFFF;
    s_store.f[i].skills &= 0xFFFFFF;
    return 1;
}

int native_form_list(int partner, unsigned *identities, int max) {
    int i, n = 0;

    for (i = 0; i < s_store.n && n < max; i++) {
        if (s_store.f[i].partner == partner) {
            identities[n++] = s_store.f[i].identity;
        }
    }
    return n;
}

/* A form kept the old way (BladeGarurumon in the partner's pad bytes, before the areas) as the slot just loaded has it: made the
   game's when it has no record, or got further than the record (a save played in an older port since); 1 when it was */
int native_form_merge_legacy(const NativeForm *old) {
    NativeForm now;

    if (native_form_get(old->partner, old->identity, &now) && !further(old, &now)) {
        return 0;
    }
    return native_form_set(old);
}

/* a new game: none */
void native_forms_reset(void) {
    s_store.n = 0;
    s_staged = 0;
    memset(&s_extra, 0, sizeof s_extra);
    memset(&s_older, 0, sizeof s_older);
}

void native_extra_get(NativeExtra *out) {
    *out = s_extra;
}

void native_extra_older(NativeExtra *out) {
    *out = s_older;
}

void native_extra_set(const NativeExtra *in) {
    s_extra = *in;
}

/* --- the card's areas: TAIL is the file's last 0x800 bytes --- */

/* AREA's records into OUT (up to NATIVE_AREA_FORMS; *N of them, which it may leave half filled when it isn't OK). SLOT_CRC is
   the slot's save now; a version 1 area has nothing to compare it with and is taken as it is (the next write makes it version 2) */
static int area_decode(const uint8_t *a, uint32_t slot_crc, NativeForm *out, int *count) {
    int n, i, header;
    uint32_t crc;

    *count = 0;
    if (memcmp(a, "DW3X", 4) != 0) {
        return all_same(a, AREA_SIZE) ? AREA_BLANK : AREA_FOREIGN;
    }
    if (a[4] > AREA_VERSION) {
        return AREA_NEWER;
    }
    n = a[6] | a[7] << 8;
    crc = get32(a + 8);
    header = a[4] == 1 ? AREA_HEADER_V1 : AREA_HEADER;
    if (a[4] == 0 || n > NATIVE_AREA_FORMS || crc32(a + header, n * RECORD_SIZE) != crc) {
        return AREA_BAD;
    }
    for (i = 0; i < n; i++) {
        const uint8_t *r = a + header + i * RECORD_SIZE;
        NativeForm *f = &out[i];

        f->partner = r[0];
        f->identity = (uint16_t)(r[1] | r[2] << 8);
        f->level = r[3];
        f->exp = (uint32_t)r[4] | (uint32_t)r[5] << 8 | (uint32_t)r[6] << 16;
        f->skills = (uint32_t)r[7] | (uint32_t)r[8] << 8 | (uint32_t)r[9] << 16;
    }
    *count = n;
    return a[4] >= 2 && get32(a + 12) != slot_crc ? AREA_STALE : AREA_OK;
}

/* the store's forms an area can name (identity <= 0xFFFF, up to NATIVE_AREA_FORMS), the rest only go to the side file */
static void area_encode(uint8_t *a, const Forms *in, uint32_t slot_crc) {
    int i, n = 0;
    uint32_t crc;

    memset(a, 0xFF, AREA_SIZE);
    memcpy(a, "DW3X", 4);
    a[4] = AREA_VERSION;
    a[5] = 0;
    for (i = 0; i < in->n && n < NATIVE_AREA_FORMS; i++) {
        uint8_t *r = a + AREA_HEADER + n * RECORD_SIZE;
        const NativeForm *f = &in->f[i];

        if (f->identity == 0 || f->identity > NATIVE_ID_LEGACY_MAX) {
            continue;
        }
        r[0] = f->partner;
        r[1] = (uint8_t)f->identity, r[2] = (uint8_t)(f->identity >> 8);
        r[3] = f->level;
        r[4] = (uint8_t)f->exp, r[5] = (uint8_t)(f->exp >> 8), r[6] = (uint8_t)(f->exp >> 16);
        r[7] = (uint8_t)f->skills, r[8] = (uint8_t)(f->skills >> 8), r[9] = (uint8_t)(f->skills >> 16);
        n++;
    }
    a[6] = (uint8_t)n;
    a[7] = (uint8_t)(n >> 8);
    crc = crc32(a + AREA_HEADER, n * RECORD_SIZE);
    put32(a + 8, crc);
    put32(a + 12, slot_crc);
}

/* What slot SLOT's area is, staging its records for the load that's reading the slot (the side file's come after it) */
int native_forms_stage(const unsigned char *tail, int slot, uint32_t slot_crc) {
    NativeForm recs[NATIVE_AREA_FORMS];
    int n, i, state = area_decode(tail + slot * AREA_SIZE, slot_crc, recs, &n);

    s_staged = 1;
    s_stage.n = 0;
    memset(&s_stage_extra, 0, sizeof s_stage_extra);
    memset(&s_stage_older, 0, sizeof s_stage_older);
    if (state == AREA_OK) {
        for (i = 0; i < n; i++) {
            put_further(&s_stage, &recs[i]);
        }
    }
    return state;
}

/* the load's slot is in GAME: its forms are the game's */
void native_forms_commit(void) {
    if (s_staged) {
        Forms old = s_store;

        s_store = s_stage;
        s_stage = old;
        s_stage.n = 0;
        s_extra = s_stage_extra;
        s_older = s_stage_older;
        s_staged = 0;
    }
}

/* the area to write for slot SLOT into TAIL: 0 written; -1 when what's there isn't ours (a newer version, or other data)
   and is left as it is */
int native_forms_write(unsigned char *tail, int slot, uint32_t slot_crc) {
    NativeForm recs[NATIVE_AREA_FORMS];
    int n, state = area_decode(tail + slot * AREA_SIZE, slot_crc, recs, &n);

    if (state == AREA_NEWER || state == AREA_FOREIGN) {
        return -1;
    }
    area_encode(tail + slot * AREA_SIZE, &s_store, slot_crc);
    return 0;
}

/* whether slot SLOT's area is one a write would change its state of (for the card's backup before the first one) */
int native_forms_area_state(const unsigned char *tail, int slot, uint32_t slot_crc) {
    NativeForm recs[NATIVE_AREA_FORMS];
    int n;

    return area_decode(tail + slot * AREA_SIZE, slot_crc, recs, &n);
}

/* --- the side file --- */

static int side_state(int header) {
    return header == DW3X_ABSENT ? AREA_BLANK : header == DW3X_NEWER ? AREA_NEWER : AREA_BAD;
}

static void read_sels(const Dw3xSection *s, NativeExtra *e) {
    int n, i, k;

    if (s->length < DW3X_PREFIX + 4) {
        return;
    }
    n = s->payload[DW3X_PREFIX];
    for (i = 0; i < n && i < 8 && DW3X_PREFIX + 4 + (uint32_t)(i + 1) * DW3X_SELS_ENTRY <= s->length; i++) {
        const uint8_t *p = s->payload + DW3X_PREFIX + 4 + i * DW3X_SELS_ENTRY;

        for (k = 0; k < 3; k++) {
            e->sel[i][k] = get32(p + 4 * k);
        }
        e->battle[i] = get32(p + 12);
    }
}

static void read_gaug(const Dw3xSection *s, NativeExtra *e) {
    int i;

    for (i = 0; i < 8 && DW3X_PREFIX + (uint32_t)(i + 1) * 2 <= s->length; i++) {
        int g = (int16_t)(s->payload[DW3X_PREFIX + 2 * i] | s->payload[DW3X_PREFIX + 2 * i + 1] << 8);

        e->gauge[i] = (short)(g < 0 ? 0 : g > 1000 ? 1000 : g);
    }
    e->underground = s->length > DW3X_PREFIX + 16 && s->payload[DW3X_PREFIX + 16] <= 2 ? s->payload[DW3X_PREFIX + 16] : 0;
}

/* the cards' ranks at the end of a TAMR, after the Tamer's skills */
static void read_cards(const Dw3xSection *s, NativeExtra *e) {
    uint32_t at = DW3X_TAMR_SIZE + 4, n, i;

    if (s->length < at || s->length - at < s->payload[DW3X_TAMR_SIZE + 1] + 2u) {
        return;
    }
    at += s->payload[DW3X_TAMR_SIZE + 1];
    n = s->payload[at] | (uint32_t)s->payload[at + 1] << 8, at += 2;
    if (s->length - at < (n + 1) / 2) {
        return;
    }
    for (i = 0; i < n && i < NATIVE_CARD_IDS; i++) {
        e->cards[i] = s->payload[at + i / 2] >> i % 2 * 4 & 15;
    }
}

/* a TAMR's into E; 0 when it isn't whole, or its table is another size */
static int read_tamr(const Dw3xSection *s, NativeExtra *e) {
    const uint8_t *p = s->payload + DW3X_PREFIX;
    int i, k;

    if (s->length < DW3X_TAMR_SIZE || p[60] != 8 || p[61] != NATIVE_STATS) {
        return 0;
    }
    memcpy(e->name, p, NATIVE_NAME_SIZE);
    e->time = (int)get32(p + 24);
    for (i = 0; i < 8; i++) {
        e->exp[i] = (int)get32(p + 28 + 4 * i);
        for (k = 0; k < NATIVE_STATS; k++) {
            const uint8_t *o = s->payload + DW3X_TAMR_OVER + 2 * (i * NATIVE_STATS + k);

            e->over[i][k] = (short)(o[0] | o[1] << 8);
        }
    }
    memset(&e->tamer, 0, sizeof e->tamer);
    if (s->length >= DW3X_TAMR_SIZE + 4 && s->length - DW3X_TAMR_SIZE - 4 >= s->payload[DW3X_TAMR_SIZE + 1]) {
        p = s->payload + DW3X_TAMR_SIZE;
        e->tamer.streak = p[0], e->tamer.prizes = p[2], e->tamer.told = p[3];
        for (i = 0; i < p[1] && i < NTS_COUNT; i++) { /* a later port's may have more */
            e->tamer.ranks[i] = p[4 + i];
        }
    }
    memset(e->cards, 0, sizeof e->cards);
    read_cards(s, e);
    return 1;
}

static uint32_t put_tamr(uint8_t *p, const NativeExtra *e) {
    int i, k;

    memcpy(p + DW3X_PREFIX, e->name, NATIVE_NAME_SIZE);
    put32(p + DW3X_PREFIX + 24, (uint32_t)e->time);
    p[DW3X_PREFIX + 60] = 8, p[DW3X_PREFIX + 61] = NATIVE_STATS, p[DW3X_PREFIX + 62] = p[DW3X_PREFIX + 63] = 0;
    for (i = 0; i < 8; i++) {
        put32(p + DW3X_PREFIX + 28 + 4 * i, (uint32_t)e->exp[i]);
        for (k = 0; k < NATIVE_STATS; k++) {
            uint8_t *o = p + DW3X_TAMR_OVER + 2 * (i * NATIVE_STATS + k);

            o[0] = (uint8_t)e->over[i][k], o[1] = (uint8_t)((uint16_t)e->over[i][k] >> 8);
        }
    }
    p += DW3X_TAMR_SIZE;
    p[0] = e->tamer.streak, p[1] = NTS_COUNT, p[2] = e->tamer.prizes, p[3] = e->tamer.told;
    memcpy(p + 4, e->tamer.ranks, NTS_COUNT);
    p += 4 + NTS_COUNT;
    p[0] = NATIVE_CARD_IDS & 255, p[1] = NATIVE_CARD_IDS >> 8;
    memset(p + 2, 0, (NATIVE_CARD_IDS + 1) / 2);
    for (i = 0; i < NATIVE_CARD_IDS; i++) {
        p[2 + i / 2] |= (uint8_t)((e->cards[i] & 15) << i % 2 * 4);
    }
    return TAMR_BYTES;
}

/* Slot SLOT's sections of the side file, for the load native_forms_stage began: when one is the slot's save's (OK), the side
   file's forms are the slot's, with those only the area has added, and where both have a form, the one that got further
   (the side file's when even); its choices and gauges too. Otherwise the area's stay as they were staged.
   The TAMR is taken by itself: the save's, or else the newest of the slot's, told apart by over_from */
int native_dw3x_stage(const unsigned char *side, unsigned size, int slot, uint32_t slot_crc) {
    Forms got = {0};
    NativeExtra extra;
    Dw3xSection s;
    size_t pos = DW3X_HEADER;
    int header = dw3x_header(side, size), seen = 0, ok = 0, i;

    if (header != DW3X_OK) {
        return side_state(header);
    }
    memset(&extra, 0, sizeof extra);
    while (dw3x_next(side, size, &pos, &s) == DW3X_SECTION) {
        if (s.slot != slot) {
            continue;
        }
        seen = 1;
        if (!memcmp(s.tag, "TAMR", 4) && (s.slot_crc == slot_crc || extra.over_from != NATIVE_OVER_SAVE)) {
            NativeExtra before = extra;

            if (read_tamr(&s, &extra)) {
                s_stage_older = before;
                extra.over_from = s.slot_crc == slot_crc ? NATIVE_OVER_SAVE : NATIVE_OVER_EARLIER;
            }
        }
        if (s.slot_crc != slot_crc) {
            continue;
        }
        if (!memcmp(s.tag, "FORM", 4)) {
            uint32_t n = dw3x_form_count(&s), k;

            ok = 1;
            for (k = 0; k < n; k++) {
                const uint8_t *r = dw3x_form_record(&s, k);
                NativeForm f;

                f.identity = get32(r);
                f.partner = r[4];
                f.level = r[5];
                f.exp = get32(r + 8) & 0xFFFFFF;
                f.skills = get32(r + 12) & 0xFFFFFF;
                if (!put_further(&got, &f)) {
                    break;
                }
            }
        } else if (!memcmp(s.tag, "SELS", 4)) {
            read_sels(&s, &extra);
        } else if (!memcmp(s.tag, "GAUG", 4)) {
            read_gaug(&s, &extra);
        }
    }
    if (!ok) {
        memset(extra.gauge, 0, sizeof extra.gauge), memset(extra.sel, 0, sizeof extra.sel), memset(extra.battle, 0, sizeof extra.battle);
        extra.underground = 0;
        s_stage_extra = extra;
        free(got.f);
        return seen ? AREA_STALE : AREA_BLANK;
    }
    for (i = 0; i < s_stage.n; i++) {
        int j = find(&got, s_stage.f[i].partner, s_stage.f[i].identity);

        if (j < 0) {
            add(&got, &s_stage.f[i]);
        } else if (further(&s_stage.f[i], &got.f[j])) {
            got.f[j] = s_stage.f[i];
        }
    }
    free(s_stage.f);
    s_stage = got;
    s_stage_extra = extra;
    s_staged = 1;
    return AREA_OK;
}

typedef struct Name {
    unsigned identity;
    const char *s;
    int len;
} Name;

#define NAMS_MAX 8192 /* names a file's NAMS give that are kept: a made-up one can't ask for more */

/* NAME as the one of its identity in NAMES (*N of them): replaces the one there or is added, while there's room (MAX) */
static void name_put(Name *names, int *n, int max, unsigned identity, const char *s, int len) {
    int i;

    for (i = 0; i < *n && names[i].identity != identity; i++) {}
    if (i == *n && *n >= max) {
        return;
    }
    names[i].identity = identity, names[i].s = s, names[i].len = len;
    if (i == *n) {
        (*n)++;
    }
}

/* a NAMS section's names into NAMES (*N, up to MAX) */
static void nams_merge(const Dw3xSection *s, Name *names, int *n, int max) {
    uint32_t count, at = 4, i;

    if (s->length < 4) {
        return;
    }
    count = get32(s->payload);
    for (i = 0; i < count && *n < max && at + 5 <= s->length && at + 5 + s->payload[at + 4] <= s->length; i++) {
        name_put(names, n, max, get32(s->payload + at), (const char *)s->payload + at + 5, s->payload[at + 4]);
        at += 5 + s->payload[at + 4];
    }
}

static int by_partner(const void *a, const void *b) {
    const NativeForm *x = a, *y = b;

    if (x->partner != y->partner) {
        return x->partner < y->partner ? -1 : 1;
    }
    return x->identity < y->identity ? -1 : x->identity > y->identity;
}

/* The side file rewritten for a save of slot SLOT: what isn't the slot's is copied byte for byte (other slots, sections this
   port doesn't know or whose crc is bad); of the slot's own, those of the save it had before (OLD_CRC: if this write never
   reaches the card, its save still finds them), or, when the file has none of those (a write of it that failed), its newest
   generation, so at most two stay; then the store and the extra as the save it has now (NEW_CRC), and the names. Nothing to
   write (*OUT NULL) past DW3X_FILE_MAX: the file there is kept */
int native_dw3x_write(const unsigned char *old, unsigned old_size, int slot, uint32_t old_crc, uint32_t new_crc,
                      unsigned char **out, unsigned *out_size) {
    Dw3xSection s;
    size_t pos = DW3X_HEADER, size, at;
    int header = dw3x_header(old, old_size), state = side_state(header), nnames = 0, maxnames, i, k = DW3X_END, has_old = 0, has_keep = 0;
    uint32_t keep_crc = 0;
    const uint8_t *keep_from = old;
    Name *names;
    NativeForm *sorted;
    uint8_t *d;

    *out = NULL;
    *out_size = 0;
    if (header == DW3X_NEWER) {
        return AREA_NEWER;
    }
    if (header == DW3X_OK) {
        state = AREA_OK;
    } else {
        old_size = 0; /* nothing of a damaged one is kept: its copy aside is the caller's */
        keep_from = NULL;
    }
    /* the sizes: what's kept, the slot's four sections, the names; and the slot's generation that stays */
    size = DW3X_HEADER;
    maxnames = NAMS_MAX + s_store.n;
    while (keep_from != NULL && (k = dw3x_next(old, old_size, &pos, &s)) == DW3X_SECTION) {
        size += s.raw_size; /* a NAMS's names take no more than it did */
        if (s.slot == slot && s.slot_crc != new_crc) {
            has_old = has_old || s.slot_crc == old_crc;
            keep_crc = s.slot_crc, has_keep = 1; /* the newest, the last written */
        }
    }
    if (has_old) {
        keep_crc = old_crc;
    }
    if (keep_from != NULL && k == DW3X_TRUNCATED) {
        state = AREA_BAD; /* cut short: what's before is kept, and the file as it was goes aside first */
    }
    size += DW3X_SECTION_HEAD + DW3X_PREFIX + 4 + (size_t)s_store.n * DW3X_FORM_RECORD + 3;
    size += DW3X_SECTION_HEAD + DW3X_PREFIX + 4 + 8 * DW3X_SELS_ENTRY + 3;
    size += DW3X_SECTION_HEAD + DW3X_PREFIX + 17 + 3;
    size += DW3X_SECTION_HEAD + TAMR_BYTES + 3;
    size += DW3X_SECTION_HEAD + 4 + (size_t)s_store.n * (5 + 255) + 3;
    if (size > 2 * (size_t)DW3X_FILE_MAX) {
        return state; /* past what a side file can be, whatever is left out of it: not asked for */
    }
    d = malloc(size);
    names = malloc((size_t)(maxnames + 1) * sizeof *names);
    sorted = malloc((size_t)(s_store.n + 1) * sizeof *sorted);
    if (d == NULL || names == NULL || sorted == NULL) {
        free(d), free(names), free(sorted);
        return state;
    }
    dw3x_put_header(d);
    at = DW3X_HEADER;
    pos = DW3X_HEADER;
    while (keep_from != NULL && dw3x_next(old, old_size, &pos, &s) == DW3X_SECTION) {
        if (s.crc_ok && !memcmp(s.tag, "NAMS", 4)) {
            nams_merge(&s, names, &nnames, NAMS_MAX);
            continue;
        }
        if (s.slot == slot && (!has_keep || s.slot_crc != keep_crc)) {
            continue; /* an older generation of the slot's, or the one this write replaces */
        }
        memcpy(d + at, s.raw, s.raw_size);
        at += s.raw_size;
    }

    /* FORM: the store, by partner and identity */
    memcpy(sorted, s_store.f, (size_t)s_store.n * sizeof *sorted);
    qsort(sorted, (size_t)s_store.n, sizeof *sorted, by_partner);
    {
        uint8_t *p = d + at + DW3X_SECTION_HEAD;

        dw3x_put_prefix(p, slot, new_crc);
        put32(p + DW3X_PREFIX, (uint32_t)s_store.n);
        for (i = 0; i < s_store.n; i++) {
            uint8_t *r = p + DW3X_PREFIX + 4 + i * DW3X_FORM_RECORD;

            put32(r, sorted[i].identity);
            r[4] = sorted[i].partner, r[5] = sorted[i].level, r[6] = r[7] = 0;
            put32(r + 8, sorted[i].exp & 0xFFFFFF);
            put32(r + 12, sorted[i].skills & 0xFFFFFF);
        }
        at += dw3x_seal(d + at, "FORM", DW3X_PREFIX + 4 + (uint32_t)s_store.n * DW3X_FORM_RECORD);
    }
    /* SELS, GAUG and TAMR: the extra */
    {
        uint8_t *p = d + at + DW3X_SECTION_HEAD;

        dw3x_put_prefix(p, slot, new_crc);
        p[DW3X_PREFIX] = 8, p[DW3X_PREFIX + 1] = p[DW3X_PREFIX + 2] = p[DW3X_PREFIX + 3] = 0;
        for (i = 0; i < 8; i++) {
            uint8_t *e = p + DW3X_PREFIX + 4 + i * DW3X_SELS_ENTRY;

            for (k = 0; k < 3; k++) {
                put32(e + 4 * k, s_extra.sel[i][k]);
            }
            put32(e + 12, s_extra.battle[i]);
        }
        at += dw3x_seal(d + at, "SELS", DW3X_PREFIX + 4 + 8 * DW3X_SELS_ENTRY);
        p = d + at + DW3X_SECTION_HEAD;
        dw3x_put_prefix(p, slot, new_crc);
        for (i = 0; i < 8; i++) {
            p[DW3X_PREFIX + 2 * i] = (uint8_t)s_extra.gauge[i];
            p[DW3X_PREFIX + 2 * i + 1] = (uint8_t)((uint16_t)s_extra.gauge[i] >> 8);
        }
        p[DW3X_PREFIX + 16] = s_extra.underground;
        at += dw3x_seal(d + at, "GAUG", DW3X_PREFIX + 17);
        p = d + at + DW3X_SECTION_HEAD;
        dw3x_put_prefix(p, slot, new_crc);
        at += dw3x_seal(d + at, "TAMR", put_tamr(p, &s_extra));
    }
    /* NAMS: the names the file had, with those of the store's forms the mods loaded now give */
    for (i = 0; i < s_store.n; i++) {
        const char *name = native_form_name(s_store.f[i].identity);

        if (name != NULL && name[0] != 0) {
            size_t len = strlen(name);

            name_put(names, &nnames, maxnames, s_store.f[i].identity, name, len > 255 ? 255 : (int)len);
        }
    }
    if (nnames > 0) {
        uint8_t *p = d + at + DW3X_SECTION_HEAD;
        uint32_t len = 4;

        put32(p, (uint32_t)nnames);
        for (i = 0; i < nnames; i++) {
            put32(p + len, names[i].identity);
            p[len + 4] = (uint8_t)names[i].len;
            memmove(p + len + 5, names[i].s, (size_t)names[i].len);
            len += 5 + (uint32_t)names[i].len;
        }
        at += dw3x_seal(d + at, "NAMS", len);
    }
    free(names);
    free(sorted);
    if (at > DW3X_FILE_MAX) {
        free(d);
        return state;
    }
    *out = d;
    *out_size = (unsigned)at;
    return state;
}
