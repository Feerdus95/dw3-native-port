/* The DNA forms' motion table and battle scripts */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "dnaforms_int.h"

#define MOTION_END 32767 /* a motion table's: the start of the segment that closes a motion */
#define SCRIPTS 18

/* a motion table: u32 offsets by motion (0: none), each motion's segments {start, ticks, from, to} to a start of MOTION_END */
static int segments(Blob table, int motion) {
    uint32_t n = table.n >= 4 ? rd32(table.p) / 4 : 0, at = (uint32_t)motion < n ? rd32(table.p + 4 * motion) : 0, to;

    for (to = at; at != 0 && to + 8 <= table.n; to += 8) {
        if (s16(table.p + to) == MOTION_END) {
            return (int)(to + 8 - at);
        }
    }
    return 0;
}

/* DONOR's motion table; the motions SCRIPTS' has and it lacks played by the nearest of its own; 56-58, the attack's, OWN's */
Blob dnaforms_motion_table(Blob donor, Blob scripts, Blob own) {
    uint32_t n = donor.n >= 4 ? rd32(donor.p) / 4 : 0, at;
    Blob out;
    int m, i, len;

    out.p = native_must(calloc(1, donor.n + 3 * 64 + own.n), "a model's motion table");
    memcpy(out.p, donor.p, donor.n);
    at = donor.n;
    for (m = 0; m < (int)n && m < 56; m++) {
        int like = m >= 20 && m <= 36 && (m - 14) % 6 < 5 ? 14 + (m - 14) % 6 : m == 5 ? 4 : m == 13 ? 12 : m == 44 ? 39 : 0;

        if (!segments(donor, m) && segments(scripts, m) && segments(donor, like)) {
            wr32(out.p + 4 * m, rd32(out.p + 4 * like));
        }
    }
    for (m = 56; m < (int)n && m < 59; m++) {
        len = segments(own, m);
        wr32(out.p + 4 * m, len ? at : 0);
        if (len) {
            memcpy(out.p + at, own.p + rd32(own.p + 4 * m), len);
            for (i = 0; i + 8 <= len; i += 8) {
                if (s16(out.p + at + i) != MOTION_END && s16(out.p + at + i + 4) > 0) { /* a piece of the tracks, not a pause, a loop or the end */
                    int from = s16(out.p + at + i + 4) + SHIFT, to = s16(out.p + at + i + 6) + SHIFT;

                    out.p[at + i + 4] = (uint8_t)from, out.p[at + i + 5] = (uint8_t)(from >> 8);
                    out.p[at + i + 6] = (uint8_t)to, out.p[at + i + 7] = (uint8_t)(to >> 8);
                }
            }
            at += len;
        }
    }
    out.n = (at + 3) & ~3u;
    return out;
}

/* script K of the archive A */
Blob dnaforms_script(Blob a, int k) {
    Blob out = {NULL, 0};
    uint32_t from, to;

    if (a.n >= 4 * SCRIPTS && rd32(a.p) >= 4 * SCRIPTS) {
        from = rd32(a.p + 4 * k), to = k < SCRIPTS - 1 ? rd32(a.p + 4 * (k + 1)) : a.n;
        if (from <= to && to <= a.n) {
            out.p = a.p + from, out.n = to - from;
        }
    }
    return out;
}

/* The signature, from a partner's DNA script DNA: its preloads, the signatures' common start (the target hidden, the attacker at
   the origin, sprites 1020 and 1009, the dark stage 55), then the DNA form's attack as it is (the form is the script's model 3,
   here the attacker, 0) up to the stage's return, and the common end. Its cameras are the DNA's */
int dnaforms_signature(Blob dna, int16_t *out, int cap) {
    static const int16_t HIDE[] = {3, 1, 1020, 3, 1, 1009, 4, 1, 55, 2, 2, 4, 2, 3, 0, 0, 0, 0, 0};
    static const int16_t START[] = {3, 0, 1020, 0, 0, -1, 11, 10, 3, 0, 1009, 0, 0, 32767, 10, 28, 0, 10, 89, 0, 4, 0, 55, 1, 1, 11, 10};
    static const int16_t END[] = {5, 0, 0, 0, 10, 90, 0, 10, 91, 0, 2, 1, 0, 2, 7, 0, 0, 2, 0, 0, 1, 4, 0, 0, 15, 15, 11, 60, 255};
    const int16_t *v = (const int16_t *)(const void *)dna.p; /* little-endian s16, as the file's */
    int len = (int)(dna.n / 2), i, a = -1, b = -1, cam = -1, n = 0, pre;

    for (i = 0; i + 4 <= len && a < 0; i++) {
        a = v[i] == 2 && v[i + 1] == 0 && v[i + 2] == 3 && v[i + 3] == 56 ? i : -1;
    }
    for (i = a + 4; a >= 0 && i + 3 <= len && b < 0; i++) {
        b = v[i] == 4 && v[i + 1] == 0 && v[i + 2] == 0 ? i : -1;
    }
    for (i = a + 4; a >= 0 && i + 17 <= b && cam < 0; i++) {
        cam = v[i] == 5 && v[i + 1] == 0 && v[i + 2] == 1 ? i : -1;
    }
    for (pre = 0; pre + 3 <= len && (v[pre] == 3 || v[pre] == 4) && v[pre + 1] == 1; pre += 3) {
    }
    if (b < 0 || cam < 0 || pre + (b - a) + (int)(sizeof HIDE + sizeof START + sizeof END) / 2 + 17 > cap) {
        return 0;
    }
    memcpy(out, v, pre * 2), n = pre;
    memcpy(out + n, HIDE, sizeof HIDE), n += sizeof HIDE / 2;
    memcpy(out + n, v + cam, 17 * 2), n += 17;
    memcpy(out + n, START, sizeof START), n += sizeof START / 2;
    for (i = 0; i < b - a; i++, n++) {
        out[n] = v[a + i];
        if (i >= 2 && out[n] == 3 && out[n - 2] == 2 && out[n - 1] >= 0 && out[n - 1] <= 9) {
            out[n] = 0; /* "actor, command, who" */
        }
    }
    memcpy(out + n, END, sizeof END), n += sizeof END / 2;
    return n;
}

/* SCRIPTS' 18, with SIG (WORDS long) as the signature */
Blob dnaforms_archive(Blob scripts, const int16_t *sig, int words) {
    Blob out, part[SCRIPTS];
    uint32_t at = 4 * SCRIPTS;
    int i;

    out.n = at;
    for (i = 0; i < SCRIPTS; i++) {
        part[i] = dnaforms_script(scripts, i);
        if (i == SIGNATURE) {
            part[i].p = (uint8_t *)sig, part[i].n = 2 * words;
        }
        out.n += (part[i].n + 3) & ~3u;
    }
    out.p = native_must(calloc(1, out.n), "a model's scripts");
    for (i = 0; i < SCRIPTS; i++) {
        wr32(out.p + 4 * i, at);
        if (part[i].n) {
            memcpy(out.p + at, part[i].p, part[i].n);
        }
        at += (part[i].n + 3) & ~3u;
    }
    return out;
}
