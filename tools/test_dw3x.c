/* The extra forms' side file, saves/card1.dw3x (platform/forms.c, include/native_dw3x.h), without a card or a game: its
   sections read and written, the merge with the card's areas, what a damaged, newer or cut file does. Run by tools/run_tests.py. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "../include/native_forms.h"
#include "../include/native_dw3x.h"

#define TAIL 0x800
#define AREA 680
#define DYN 0x80000000u

/* main/game/partner.c's, not linked here: the names the mods loaded now give */
static int s_named = 1;
const char *native_form_name(unsigned identity) {
    return !s_named ? NULL : identity == 471 ? "BladeGarurumon" : identity == (DYN | 1) ? "Flamedramon" : NULL;
}

static NativeForm form(int partner, unsigned identity, int level, unsigned exp, unsigned skills) {
    NativeForm f = {.identity = identity, .exp = exp, .skills = skills, .partner = (unsigned char)partner, .level = (unsigned char)level};
    return f;
}

static uint32_t save_crc(int seed) {
    static unsigned char save[NATIVE_SAVE_BYTES];

    memset(save, seed, sizeof save);
    return native_slot_crc(save);
}

/* slot SLOT of OLD written from the store: the new file (free it), its size and the old one's state */
static unsigned char *rewrite(const unsigned char *old, unsigned size, int slot, uint32_t old_crc, uint32_t new_crc, unsigned *out_size, int *state) {
    unsigned char *out = NULL;

    *state = native_dw3x_write(old, size, slot, old_crc, new_crc, &out, out_size);
    return out;
}

/* a load of slot SLOT: the area in TAIL, then the side file; their states, then the commit */
static void load(const unsigned char *tail, const unsigned char *side, unsigned size, int slot, uint32_t crc, int *tail_state, int *side_state) {
    int t = native_forms_stage(tail, slot, crc), s = native_dw3x_stage(side, size, slot, crc);

    if (tail_state) *tail_state = t;
    if (side_state) *side_state = s;
    native_forms_commit();
}

/* the sections of a slot written with the save CRC (tag: any of them when NULL) */
static int count_sections(const unsigned char *d, unsigned n, const char *tag, int slot, uint32_t crc) {
    Dw3xSection s;
    size_t pos = DW3X_HEADER;
    int c = 0;

    while (dw3x_next(d, n, &pos, &s) == DW3X_SECTION) {
        c += s.slot == slot && s.slot_crc == crc && (tag == NULL || !memcmp(s.tag, tag, 4));
    }
    return c;
}

static const unsigned char *find_bytes(const unsigned char *d, unsigned n, const void *what, unsigned len) {
    unsigned i;

    for (i = 0; i + len <= n; i++) {
        if (!memcmp(d + i, what, len)) {
            return d + i;
        }
    }
    return NULL;
}

/* a section of TAG with PAYLOAD at the end of D (*N bytes, room enough): its raw bytes */
static unsigned char *append(unsigned char *d, unsigned *n, const char *tag, const void *payload, uint32_t len, int good_crc) {
    unsigned char *at = d + *n;

    memcpy(at + DW3X_SECTION_HEAD, payload, len);
    *n += (unsigned)dw3x_seal(at, tag, len);
    if (!good_crc) {
        at[8] ^= 0xFF;
    }
    return at;
}

/* the file's GAUG section of SLOT, its payload rewritten with GAUGE and sealed again */
static void set_gauges(unsigned char *d, unsigned n, int slot, const short *gauge) {
    Dw3xSection s;
    size_t pos = DW3X_HEADER;
    int i;

    while (dw3x_next(d, n, &pos, &s) == DW3X_SECTION) {
        if (s.slot == slot && !memcmp(s.tag, "GAUG", 4)) {
            unsigned char *p = (unsigned char *)s.payload;

            for (i = 0; i < 8; i++) p[DW3X_PREFIX + 2 * i] = (unsigned char)gauge[i], p[DW3X_PREFIX + 2 * i + 1] = (unsigned char)((unsigned short)gauge[i] >> 8);
            dw3x_seal((unsigned char *)s.raw, "GAUG", s.length);
        }
    }
}

int main(void) {
    unsigned char tail[TAIL], *side, *side2, *big;
    unsigned size, size2, n;
    int state, ts, ss, i;
    NativeForm f, g;
    NativeExtra e;
    const uint32_t A = save_crc(1), B = save_crc(2), C = save_crc(3), D = save_crc(4);

    memset(tail, 0xFF, TAIL);
    assert(A != B && B != C && C != D);

    /* the card's areas as the cards out there have them (launcher/card.c's card_make): version 2, and version 1 with no save
       crc, decode as they always did */
    {
        unsigned char *a = tail + AREA;
        unsigned crc;

        memcpy(a, "DW3X", 4);
        a[4] = 2, a[5] = 0, a[6] = 1, a[7] = 0;
        memset(a + 16, 7, 10);
        crc = dw3x_crc32(a + 16, 10);
        memcpy(a + 8, &crc, 4), memcpy(a + 12, &B, 4);
        native_forms_reset();
        load(tail, NULL, 0, 1, B, &ts, &ss);
        assert(ts == NATIVE_AREA_OK && ss == NATIVE_AREA_BLANK);
        assert(native_form_get(7, 0x0707, &g) && g.level == 7 && g.exp == 0x070707 && g.skills == 0x070707);
        load(tail, NULL, 0, 1, C, &ts, NULL);
        assert(ts == NATIVE_AREA_STALE && !native_form_get(7, 0x0707, &g));
        a[4] = 1;
        memmove(a + 12, a + 16, 10);
        memset(a + 22, 0xFF, AREA - 22);
        load(tail, NULL, 0, 1, C, &ts, NULL);
        assert(ts == NATIVE_AREA_OK && native_form_get(7, 0x0707, &g) && g.level == 7);
        memset(tail, 0xFF, TAIL);
    }

    /* no side file: the area alone, no choices, gauges at 0 */
    native_forms_reset();
    f = form(2, 471, 30, 100, 1);
    native_form_set(&f);
    assert(native_forms_write(tail, 1, B) == 0);
    native_forms_reset();
    load(tail, NULL, 0, 1, B, &ts, &ss);
    assert(ts == NATIVE_AREA_OK && ss == NATIVE_AREA_BLANK && native_form_get(2, 471, &g) && g.level == 30);
    native_extra_get(&e);
    for (i = 0; i < 8; i++) assert(e.gauge[i] == 0 && e.battle[i] == 0 && e.sel[i][0] == 0);

    /* a round trip: forms of every kind, the choices and the gauges; the area gets only the ones with a game id */
    native_forms_reset();
    f = form(2, 471, 30, 100, 1);
    native_form_set(&f);
    f = form(2, DYN | 1, 20, 2000, 0x123456);
    native_form_set(&f);
    f = form(5, DYN | 2, 3, 30, 0);   /* a mod not installed now: no name, still kept */
    native_form_set(&f);
    memset(&e, 0, sizeof e);
    e.gauge[0] = 1000, e.gauge[7] = 1, e.underground = 2;
    e.sel[2][0] = DYN | 1, e.sel[2][2] = 471, e.battle[2] = DYN | 1;
    native_extra_set(&e);
    side = rewrite(NULL, 0, 1, A, B, &size, &state);
    assert(side && state == NATIVE_AREA_BLANK && dw3x_header(side, size) == DW3X_OK && size % 4 == 0);
    assert(count_sections(side, size, "FORM", 1, B) == 1 && count_sections(side, size, "SELS", 1, B) == 1 && count_sections(side, size, "GAUG", 1, B) == 1);
    assert(find_bytes(side, size, "Flamedramon", 11) && find_bytes(side, size, "BladeGarurumon", 14));
    memset(tail, 0xFF, TAIL);
    assert(native_forms_write(tail, 1, B) == 0);
    native_forms_reset();
    load(tail, side, size, 1, B, &ts, &ss);
    assert(ts == NATIVE_AREA_OK && ss == NATIVE_AREA_OK);
    assert(native_form_get(2, 471, &g) && g.level == 30 && g.exp == 100);
    assert(native_form_get(2, DYN | 1, &g) && g.level == 20 && g.exp == 2000 && g.skills == 0x123456);
    assert(native_form_get(5, DYN | 2, &g) && g.level == 3);
    native_extra_get(&e);
    assert(e.underground == 2 && e.gauge[0] == 1000 && e.gauge[7] == 1 && e.sel[2][0] == (DYN | 1) && e.sel[2][2] == 471 && e.battle[2] == (DYN | 1));
    /* what an older port reads, the area alone: 471 as always, nothing of the mods' new identities */
    native_forms_reset();
    load(tail, NULL, 0, 1, B, &ts, NULL);
    assert(native_form_get(2, 471, &g) && g.level == 30 && !native_form_get(2, DYN | 1, &g));
    /* another slot, or the slot with another save (STALE), doesn't get them */
    native_forms_reset();
    load(tail, side, size, 0, B, NULL, &ss);
    assert(ss == NATIVE_AREA_BLANK && !native_form_get(2, DYN | 1, &g));
    load(tail, side, size, 1, C, &ts, &ss);
    assert(ts == NATIVE_AREA_STALE && ss == NATIVE_AREA_STALE && !native_form_get(2, DYN | 1, &g) && !native_form_get(2, 471, &g));
    native_extra_get(&e);
    assert(e.gauge[0] == 0 && e.sel[2][0] == 0 && e.underground == 0);

    /* both have a form: the one that got further; even, the side file's (told apart by the skills) */
    native_forms_reset();
    f = form(2, 471, 31, 0, 9);  /* the area's, further */
    native_form_set(&f);
    f = form(6, 472, 1, 0, 0);   /* the area's only */
    native_form_set(&f);
    memset(tail, 0xFF, TAIL);
    assert(native_forms_write(tail, 1, B) == 0);
    native_forms_reset();
    load(tail, side, size, 1, B, NULL, &ss);
    assert(ss == NATIVE_AREA_OK && native_form_get(2, 471, &g) && g.level == 31 && g.skills == 9);
    assert(native_form_get(6, 472, &g) && native_form_get(2, DYN | 1, &g));
    native_forms_reset();
    f = form(2, 471, 30, 100, 7); /* even: the side file's (skills 1) */
    native_form_set(&f);
    memset(tail, 0xFF, TAIL);
    assert(native_forms_write(tail, 1, B) == 0);
    native_forms_reset();
    load(tail, side, size, 1, B, NULL, NULL);
    assert(native_form_get(2, 471, &g) && g.skills == 1);
    memset(tail, 0xFF, TAIL);
    native_forms_reset();
    load(tail, side, size, 1, B, NULL, NULL); /* the store as the side file had it, for what follows */

    /* sections this port doesn't know, other slots' and one with a bad crc are kept byte for byte; the names merged */
    {
        static unsigned char room[1 << 16], other[64], unknown[5] = {'h', 'e', 'l', 'l', 'o'};
        unsigned char nams[64], *zz, *sl0, *opaque;
        unsigned char zz_copy[32], sl0_copy[64], op_copy[32];
        size_t zz_n, sl0_n, op_n;
        unsigned len = 4;

        memcpy(room, side, size);
        n = size;
        zz = append(room, &n, "ZZZZ", unknown, sizeof unknown, 1);
        zz_n = DW3X_SECTION_HEAD + 8, memcpy(zz_copy, zz, zz_n);
        memset(other, 0x33, sizeof other);
        dw3x_put_prefix(other, 0, A);
        sl0 = append(room, &n, "FORM", other, 12, 1);
        sl0_n = DW3X_SECTION_HEAD + 12, memcpy(sl0_copy, sl0, sl0_n);
        opaque = append(room, &n, "FORM", other, 9, 0);
        op_n = DW3X_SECTION_HEAD + 12, memcpy(op_copy, opaque, op_n);
        dw3x_put32(nams, 1);
        dw3x_put32(nams + len, DYN | 0x99), nams[len + 4] = 5, memcpy(nams + len + 5, "Ghost", 5), len += 10;
        append(room, &n, "NAMS", nams, len, 1);
        s_named = 0; /* no mod loaded gives a name now: the file's stay */
        side2 = rewrite(room, n, 1, B, C, &size2, &state);
        s_named = 1;
        assert(side2 && state == NATIVE_AREA_OK);
        assert(find_bytes(side2, size2, zz_copy, (unsigned)zz_n) && find_bytes(side2, size2, sl0_copy, (unsigned)sl0_n) && find_bytes(side2, size2, op_copy, (unsigned)op_n));
        assert(find_bytes(side2, size2, "Ghost", 5) && find_bytes(side2, size2, "Flamedramon", 11));
        assert(count_sections(side2, size2, "FORM", 0, A) == 1);
        assert(count_sections(side2, size2, NULL, 1, B) == 4 && count_sections(side2, size2, NULL, 1, C) == 4);
        /* and again: the unknown ones still there, once */
        free(side);
        side = rewrite(side2, size2, 1, C, D, &size, &state);
        assert(side && state == NATIVE_AREA_OK);
        assert(find_bytes(side, size, zz_copy, (unsigned)zz_n) && find_bytes(side, size, op_copy, (unsigned)op_n));
        assert(find_bytes(side, size, zz_copy, (unsigned)zz_n) == find_bytes(side, size, "ZZZZ", 4));
        free(side2);
    }

    /* generations: the save before this write's and this one's are kept, older ones go; the same save again replaces its own */
    assert(count_sections(side, size, NULL, 1, B) == 0 && count_sections(side, size, NULL, 1, C) == 4 && count_sections(side, size, NULL, 1, D) == 4);
    side2 = rewrite(side, size, 1, D, D, &size2, &state); /* the same save: D replaced, C (the newest other) stays */
    assert(count_sections(side2, size2, NULL, 1, C) == 4 && count_sections(side2, size2, "FORM", 1, D) == 1);
    free(side2);
    /* a write that never reached the file (the card went from D to A without it): the next keeps D, the newest it has, beside
       the new one, and the one after drops it */
    {
        unsigned char *next, *after;
        unsigned next_size, after_size;

        next = rewrite(side, size, 1, A, B, &next_size, &state);
        assert(next && count_sections(next, next_size, "FORM", 1, D) == 1 && count_sections(next, next_size, "FORM", 1, B) == 1);
        assert(count_sections(next, next_size, NULL, 1, C) == 0); /* two generations at most */
        native_forms_reset();
        load(tail, next, next_size, 1, D, NULL, &ss);
        assert(ss == NATIVE_AREA_OK && native_form_get(2, DYN | 1, &g)); /* still there to be found */
        after = rewrite(next, next_size, 1, B, C, &after_size, &state);
        assert(count_sections(after, after_size, NULL, 1, D) == 0 && count_sections(after, after_size, "FORM", 1, B) == 1);
        free(next);
        free(after);
    }
    /* the card cut before its write (its save still C), the side file after: C's forms */
    native_forms_reset();
    f = form(2, DYN | 1, 21, 0, 0);
    native_form_set(&f);
    side2 = rewrite(side, size, 1, C, D, &size2, &state); /* C kept, D now level 21 */
    memset(tail, 0xFF, TAIL);
    native_forms_reset();
    load(tail, side2, size2, 1, C, NULL, &ss);
    assert(ss == NATIVE_AREA_OK && native_form_get(2, DYN | 1, &g) && g.level == 20);
    load(tail, side2, size2, 1, D, NULL, &ss);
    assert(ss == NATIVE_AREA_OK && native_form_get(2, DYN | 1, &g) && g.level == 21);
    free(side2);

    /* the gauges: 1000 kept, out of range ones held to 0..1000 */
    native_forms_reset();
    load(tail, side, size, 1, D, NULL, NULL);
    native_extra_get(&e);
    assert(e.gauge[0] == 1000);
    {
        const short wild[8] = {5000, -3, 1000, 0, 999, 1, 32767, -32768};
        set_gauges(side, size, 1, wild);
        native_forms_reset();
        load(tail, side, size, 1, D, NULL, &ss);
        native_extra_get(&e);
        assert(ss == NATIVE_AREA_OK && e.gauge[0] == 1000 && e.gauge[1] == 0 && e.gauge[2] == 1000 && e.gauge[4] == 999 && e.gauge[6] == 1000 && e.gauge[7] == 0);
    }

    /* a GAUG from before the underground's byte: the gauges, and not known */
    {
        static unsigned char room[1 << 16];
        unsigned char gaug[DW3X_PREFIX + 16] = {0};

        memcpy(room, side, size);
        n = size;
        dw3x_put_prefix(gaug, 1, D);
        gaug[DW3X_PREFIX] = 7;
        append(room, &n, "GAUG", gaug, sizeof gaug, 1);
        native_forms_reset();
        load(tail, room, n, 1, D, NULL, &ss);
        native_extra_get(&e);
        assert(ss == NATIVE_AREA_OK && e.gauge[0] == 7 && e.underground == 0);
    }

    /* TAMR: the stats past the original's limits, for the save they were written with; for a later one of the slot only as an
       EARLIER save's, the newest there is, whatever the forms are; another slot has none */
    {
        NativeExtra in;
        unsigned char *one, *two;
        unsigned one_size, two_size;

        native_forms_reset();
        memset(&in, 0, sizeof in);
        memcpy(in.name, "TAMER", 6);
        in.time = 360000, in.exp[7] = 999999;
        in.over[0][3] = 20001, in.over[7][18] = 9000;
        in.tamer.ranks[0] = 3, in.tamer.ranks[NTS_COUNT - 1] = 1, in.tamer.streak = 7, in.tamer.prizes = 5, in.tamer.told = 42;
        in.cards[1] = NCR_R, in.cards[2] = NCR_UR, in.cards[NATIVE_CARD_IDS - 1] = NCR_SSR;
        native_extra_set(&in);
        one = rewrite(NULL, 0, 1, A, B, &one_size, &state);
        in.over[0][3] = 20002;
        native_extra_set(&in);
        two = rewrite(one, one_size, 1, B, C, &two_size, &state);
        assert(one && two && count_sections(two, two_size, "TAMR", 1, B) == 1 && count_sections(two, two_size, "TAMR", 1, C) == 1);
        load(tail, two, two_size, 1, B, NULL, NULL);
        native_extra_get(&e);
        assert(e.over_from == NATIVE_OVER_SAVE && e.over[0][3] == 20001 && e.over[7][18] == 9000);
        assert(!memcmp(e.name, in.name, sizeof e.name) && e.time == 360000 && e.exp[7] == 999999);
        assert(!memcmp(&e.tamer, &in.tamer, sizeof e.tamer) && !memcmp(e.cards, in.cards, sizeof e.cards));
        { /* a TAMR from before the cards' ranks ends at the skills; one cut in the middle of them has none */
            static unsigned char room[DW3X_HEADER + DW3X_SECTION_HEAD + DW3X_TAMR_SIZE + 80], tamr[DW3X_TAMR_SIZE + 70];
            unsigned n;

            for (int cut = 0; cut < 2; cut++) {
                memset(tamr, 0, sizeof tamr);
                dw3x_put_prefix(tamr, 1, D);
                tamr[DW3X_PREFIX + 60] = 8, tamr[DW3X_PREFIX + 61] = NATIVE_STATS;
                tamr[DW3X_TAMR_SIZE + 1] = 54, tamr[DW3X_TAMR_SIZE + 4] = 2;
                tamr[DW3X_TAMR_SIZE + 58] = NATIVE_CARD_IDS & 255, tamr[DW3X_TAMR_SIZE + 59] = NATIVE_CARD_IDS >> 8;
                tamr[DW3X_TAMR_SIZE + 60] = 0x33;
                n = DW3X_HEADER;
                dw3x_put_header(room);
                append(room, &n, "TAMR", tamr, DW3X_TAMR_SIZE + 58 + cut * 12, 1);
                load(tail, room, n, 1, D, NULL, NULL);
                native_extra_get(&e);
                assert(e.tamer.ranks[0] == 2 && e.cards[0] == 0 && e.cards[1] == 0);
            }
        }
        { /* a TAMR from before the skills ends at over: none; one that says it has more of them than it does: none either */
            static unsigned char room[DW3X_HEADER + DW3X_SECTION_HEAD + DW3X_TAMR_SIZE + 8], tamr[DW3X_TAMR_SIZE + 4];
            unsigned n;

            for (int cut = 0; cut < 2; cut++) {
                memset(tamr, 0, sizeof tamr);
                dw3x_put_prefix(tamr, 1, D);
                tamr[DW3X_PREFIX + 60] = 8, tamr[DW3X_PREFIX + 61] = NATIVE_STATS;
                tamr[DW3X_TAMR_SIZE] = 5, tamr[DW3X_TAMR_SIZE + 1] = 54;
                n = DW3X_HEADER;
                dw3x_put_header(room);
                append(room, &n, "TAMR", tamr, DW3X_TAMR_SIZE + cut * 4, 1);
                load(tail, room, n, 1, D, NULL, NULL);
                native_extra_get(&e);
                assert(e.over_from == NATIVE_OVER_SAVE && e.tamer.streak == 0 && e.tamer.ranks[0] == 0 && e.tamer.prizes == 0);
            }
        }
        load(tail, two, two_size, 1, D, NULL, &ss);
        native_extra_get(&e);
        assert(ss == NATIVE_AREA_STALE && e.over_from == NATIVE_OVER_EARLIER && e.over[0][3] == 20002);
        native_extra_older(&e); /* and the one before it, for a card put back from a copy */
        assert(e.over_from == NATIVE_OVER_EARLIER && e.over[0][3] == 20001);
        load(tail, two, two_size, 0, C, NULL, NULL);
        native_extra_get(&e);
        assert(e.over_from == NATIVE_OVER_NONE && e.over[0][3] == 0);
        free(one);
        free(two);
    }
    /* the stats themselves (native_tamer.h): split for the card and joined back as they were */
    {
        short was[NATIVE_STATS] = {99, 350, 12000, 30000, 9999, 20000, 9999, 999, 1000, 5}, now[NATIVE_STATS], over[NATIVE_STATS];

        memcpy(now, was, sizeof was);
        native_excess_split(now, over);
        for (i = 0; i < NATIVE_STATS; i++) assert(now[i] <= native_stat_limit(i, 0));
        assert(over[0] == 0 && now[1] == 99 && over[1] == 251 && over[2] == 2001 && over[3] == 20001 && over[4] == 0 && over[6] == 9000 && over[7] == 0 && over[8] == 1);
        native_excess_join(now, over);
        assert(!memcmp(now, was, sizeof was));
        /* played on by the original: a battle's damage and a stat that went down don't get theirs, one at the limit does */
        native_excess_split(now, over);
        now[2] = 500, now[6] = 990;
        native_excess_filter(now, over);
        native_excess_join(now, over);
        assert(now[2] == 500 && now[3] == 30000 && now[6] == 990 && now[8] == 1000);
        /* never past the wide limits, nor the HP past its maximum */
        now[2] = 9999, now[3] = 9999, now[8] = 999;
        memset(over, 0, sizeof over);
        now[1] = 69; /* some spent without the option */
        over[1] = 251, over[2] = 32767, over[3] = 5, over[8] = 32767;
        native_excess_join(now, over);
        assert(now[1] == 320 && now[2] == 10004 && now[3] == 10004 && now[8] == NATIVE_STAT_WIDE);
    }

    /* damaged files: a bad magic or header crc is read as none (and a write starts over, its state BAD for the copy aside) */
    side2 = malloc(size);
    memcpy(side2, side, size);
    side2[0] = 'X';
    native_forms_reset();
    load(tail, side2, size, 1, D, NULL, &ss);
    assert(ss == NATIVE_AREA_BAD && !native_form_get(2, DYN | 1, &g));
    free(rewrite(side2, size, 1, D, D, &size2, &state));
    assert(state == NATIVE_AREA_BAD);
    memcpy(side2, side, size);
    side2[13] ^= 1;
    load(tail, side2, size, 1, D, NULL, &ss);
    assert(ss == NATIVE_AREA_BAD);
    /* a newer version's: not read, never written */
    memcpy(side2, side, size);
    side2[4] = 2;
    dw3x_put32(side2 + 12, dw3x_crc32(side2, 12));
    load(tail, side2, size, 1, D, NULL, &ss);
    assert(ss == NATIVE_AREA_NEWER && !native_form_get(2, DYN | 1, &g));
    assert(rewrite(side2, size, 1, D, D, &size2, &state) == NULL && state == NATIVE_AREA_NEWER);
    /* cut short: the sections before the cut are read; a write keeps them, and says BAD for the copy aside */
    load(tail, side, size - 3, 1, D, NULL, &ss);
    assert(ss == NATIVE_AREA_OK && native_form_get(2, DYN | 1, &g)); /* the cut fell in NAMS, the last */
    big = rewrite(side, size - 3, 0, A, A, &size2, &state);
    assert(big && state == NATIVE_AREA_BAD && count_sections(big, size2, "FORM", 1, D) == 1 && count_sections(big, size2, "FORM", 0, A) == 1);
    free(big);
    /* a section's payload damaged: not read, but kept as it is */
    memcpy(side2, side, size);
    {
        Dw3xSection s;
        size_t pos = DW3X_HEADER;
        unsigned char *raw = NULL, copy[64];

        while (dw3x_next(side2, size, &pos, &s) == DW3X_SECTION) {
            if (s.slot == 1 && s.slot_crc == D && !memcmp(s.tag, "FORM", 4)) raw = (unsigned char *)s.raw;
        }
        assert(raw);
        raw[DW3X_SECTION_HEAD + DW3X_PREFIX + 4] ^= 0x40;
        memcpy(copy, raw, sizeof copy);
        load(tail, side2, size, 1, D, NULL, &ss);
        assert(ss == NATIVE_AREA_STALE && !native_form_get(2, DYN | 1, &g)); /* its SELS and GAUG are there: the slot is seen */
        big = rewrite(side2, size, 2, A, A, &size2, &state);
        assert(big && find_bytes(big, size2, copy, sizeof copy)); /* another slot's write keeps it */
        free(big);
    }
    free(side2);
    free(side);

    /* 3000 forms round trip */
    native_forms_reset();
    for (i = 0; i < 3000; i++) {
        f = form(i % 8, DYN | (unsigned)(i + 10), i % 99 + 1, (unsigned)i * 3, (unsigned)i);
        assert(native_form_set(&f));
    }
    side = rewrite(NULL, 0, 2, A, B, &size, &state);
    assert(side && dw3x_header(side, size) == DW3X_OK);
    memset(tail, 0xFF, TAIL);
    native_forms_reset();
    load(tail, side, size, 2, B, NULL, &ss);
    assert(ss == NATIVE_AREA_OK);
    for (i = 0; i < 3000; i++) {
        assert(native_form_get(i % 8, DYN | (unsigned)(i + 10), &g) && g.level == i % 99 + 1 && g.exp == (unsigned)i * 3 && g.skills == (unsigned)i);
    }
    {
        unsigned ids[400];
        assert(native_form_list(3, ids, 400) == 375);
    }
    free(side);

    /* what a write may ask for: a file past 8 MiB is not made (the one there stays), and a NAMS of made-up names keeps a few */
    {
        unsigned char *huge = malloc(DW3X_FILE_MAX + 64), *out;
        unsigned hn = DW3X_HEADER, out_size;
        uint32_t len;

        assert(huge);
        dw3x_put_header(huge);
        while (DW3X_FILE_MAX - hn > DW3X_SECTION_HEAD) { /* unknown sections up to the limit */
            len = DW3X_FILE_MAX - hn - DW3X_SECTION_HEAD;
            len = len > DW3X_SECTION_MAX ? DW3X_SECTION_MAX : len & ~3u;
            memset(huge + hn + DW3X_SECTION_HEAD, 0x11, len);
            hn += (unsigned)dw3x_seal(huge + hn, "ZZZZ", len);
        }
        assert(dw3x_header(huge, hn) == DW3X_OK && hn <= DW3X_FILE_MAX);
        out = rewrite(huge, hn, 1, A, B, &out_size, &state);
        assert(out == NULL && state == NATIVE_AREA_OK);
        /* one NAMS of 1 MiB, every entry 5 bytes and a name of its own */
        hn = DW3X_HEADER;
        len = 4;
        for (i = 0; len + 5 <= DW3X_SECTION_MAX; i++) {
            dw3x_put32(huge + hn + DW3X_SECTION_HEAD + len, DYN | (unsigned)i);
            huge[hn + DW3X_SECTION_HEAD + len + 4] = 0;
            len += 5;
        }
        dw3x_put32(huge + hn + DW3X_SECTION_HEAD, (uint32_t)i);
        hn += (unsigned)dw3x_seal(huge + hn, "NAMS", len);
        out = rewrite(huge, hn, 1, A, B, &out_size, &state);
        assert(out && state == NATIVE_AREA_OK && out_size < 256 * 1024);
        free(out);
        free(huge);
    }

    printf("test_dw3x: ok\n");
    return 0;
}
