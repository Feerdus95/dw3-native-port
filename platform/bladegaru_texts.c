/* The texts BladeGarurumon and the Digimon mods add to the game's files */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "bladegaru_int.h"

/* Solar Laser, technique 444 (past the game's 443: NATIVE_SOLAR_LASER), in
   the techniques' texts, a copy a language from English to Spanish: its
   name (SKLNAM, by technique) and its help (SKLINF, which has strings up to
   219: the ones between are empty, as they read now). A file that has it
   already, a translation's, stays */
const uint8_t BLADEGARU_LASER_NAME[] = {0x20, 0x36, 0x33, 0x28, 0x39, 0x01, 0x01, 0x19, 0x28, 0x3A, 0x2C, 0x39, 0x00};
const uint8_t *const BLADEGARU_LASER_HELP[5] = {
    /* Solar laser. Magic attack. */
    (const uint8_t[]){0x20, 0x36, 0x33, 0x28, 0x39, 0x01, 0x01, 0x33, 0x28, 0x3A, 0x2C, 0x39, 0x01, 0x05, 0x01, 0x01, 0x1A, 0x28,
                      0x2E, 0x30, 0x2A, 0x01, 0x01, 0x28, 0x3B, 0x3B, 0x28, 0x2A, 0x32, 0x01, 0x05, 0x00},
    /* Atq magique, laser solaire. */
    (const uint8_t[]){0x0E, 0x3B, 0x38, 0x01, 0x01, 0x34, 0x28, 0x2E, 0x30, 0x38, 0x3C, 0x2C, 0x01, 0x04, 0x01, 0x01, 0x33,
                      0x28, 0x3A, 0x2C, 0x39, 0x01, 0x01, 0x3A, 0x36, 0x33, 0x28, 0x30, 0x39, 0x2C, 0x01, 0x05, 0x00},
    /* Laser solare, attacco magico. */
    (const uint8_t[]){0x19, 0x28, 0x3A, 0x2C, 0x39, 0x01, 0x01, 0x3A, 0x36, 0x33, 0x28, 0x39, 0x2C, 0x01, 0x04, 0x01, 0x01, 0x28,
                      0x3B, 0x3B, 0x28, 0x2A, 0x2A, 0x36, 0x01, 0x01, 0x34, 0x28, 0x2E, 0x30, 0x2A, 0x36, 0x01, 0x05, 0x00},
    /* Sonnenlaser. Magieattacke. */
    (const uint8_t[]){0x20, 0x36, 0x35, 0x35, 0x2C, 0x35, 0x33, 0x28, 0x3A, 0x2C, 0x39, 0x01, 0x05, 0x01, 0x01, 0x1A, 0x28, 0x2E,
                      0x30, 0x2C, 0x28, 0x3B, 0x3B, 0x28, 0x2A, 0x32, 0x2C, 0x01, 0x05, 0x00},
    /* Láser solar. Ataque mágico. */
    (const uint8_t[]){0x19, 0x01, 0x5F, 0x3A, 0x2C, 0x39, 0x01, 0x01, 0x3A, 0x36, 0x33, 0x28, 0x39, 0x01, 0x05, 0x01, 0x01, 0x0E,
                      0x3B, 0x28, 0x38, 0x3C, 0x2C, 0x01, 0x01, 0x34, 0x01, 0x5F, 0x2E, 0x30, 0x2A, 0x36, 0x01, 0x05, 0x00},
};

/* a text file with the strings ADD names (past its last, in order of their indices), the ones between empty; NULL when it has
   them already (a translation's file stays) */
uint8_t *bladegaru_with_strings(int fid, const Add *add, int n_add, long *size) {
    uint8_t *f, *out;
    long fsize = native_read_raw(fid, &f);
    uint32_t n = fsize >= 4 ? rd32(f) : 0, count = 0, i, at, room = 0;
    int k, next = 0;

    for (k = 0; k < n_add; k++) {
        count = add[k].index + 1 > count ? add[k].index + 1 : count;
        room += (uint32_t)strlen((const char *)add[k].text) + 1;
    }
    if (n == 0 || n >= count || 4 + 4 * n > (uint32_t)fsize) { /* not a text file, or it has them */
        free(f);
        return NULL;
    }
    room += (uint32_t)fsize + 4 * count + 2 + count;
    out = native_must(calloc(1, room + 2048), "a text file");
    wr32(out, count);
    at = 4 + 4 * count;
    for (i = 0; i < count; i++) {
        const uint8_t *str = (const uint8_t *)"";
        size_t len;

        while (next < n_add && add[next].index < i) {
            next++;
        }
        if (next < n_add && add[next].index == i) {
            str = add[next].text;
        }
        if (i < n && !(next < n_add && add[next].index == i && add[next].over)) {
            str = f + rd32(f + 4 + 4 * i);
            len = strnlen((const char *)str, fsize - (str - f)) + 1;
        } else {
            len = strlen((const char *)str) + 1;
        }
        wr32(out + 4 + 4 * i, at);
        memcpy(out + at, str, len);
        at += len;
    }
    *size = (at + 2047) / 2048 * 2048;
    free(f);
    return out;
}

/* ASCII (letters, space, comma, full stop, apostrophe, hyphen) and á é í ñ ó (UTF-8) in the game's glyphs: A-Z from 0x0E, a-z from
   0x28, and a prefix 0x01 before the rest; 0 ends. Into OUT (room for 2 bytes a character) */
uint8_t *bladegaru_glyphs(const char *s, uint8_t *out) {
    uint8_t *w = out;

    for (; *s; s++) {
        if (*s >= 'A' && *s <= 'Z') {
            *w++ = 0x0E + *s - 'A';
        } else if (*s >= 'a' && *s <= 'z') {
            *w++ = 0x28 + *s - 'a';
        } else if ((uint8_t)*s == 0xC3 && s[1]) {
            uint8_t c = (uint8_t)*++s;

            *w++ = 0x01, *w++ = c == 0xA1 ? 0x5F : c == 0xA9 ? 0x51 : c == 0xAD ? 0x60 : c == 0xB1 ? 0x57 : 0x61;
        } else {
            *w++ = 0x01, *w++ = *s == ',' ? 0x04 : *s == '.' ? 0x05 : *s == '\'' ? 0x13 : *s == '-' ? 0x1A : 0x01;
        }
    }
    *w = 0;
    return out;
}
