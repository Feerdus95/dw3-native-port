/* Little-endian words of the game's files, at any alignment */
#ifndef DW3_BYTES_H
#define DW3_BYTES_H

#include <stdint.h>

static inline uint32_t rd32(const uint8_t *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static inline int ru16(const uint8_t *p) {
    return p[0] | p[1] << 8;
}

static inline void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

#endif
