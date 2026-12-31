/* Runs compared (tools/replay.py). DW3_TRACE=FILE writes a line for each of the game's frames: the vsync, the mode, where the random
   numbers go, and a hash of the game's state (GAME) and one of its picture (the 1x VRAM, drawn by the CPU: the card and its settings
   don't change it). The run doesn't wait for the clock then. And the random numbers of what is only seen (visual_random, native.h) */
#include <stdio.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native.h"

extern uint8_t GAME[];
extern int32_t RANDOM[]; /* engine/random.h: its first field is the index */
int getMode(void);
int VSync(int mode);

#define GAME_BYTES 0x26C0 /* what a save holds, short of the mode and the methods' addresses, which each build has its own */

int g_visual_random;
SAVED static uint32_t s_seed = 0x2003;

int native_visual_random(void) {
    s_seed ^= s_seed << 13;
    s_seed ^= s_seed >> 17;
    s_seed ^= s_seed << 5;
    return s_seed >> 8 & 0xFFF;
}

int trace_on(void) {
    static int on = -1;

    if (on < 0) {
        on = SDL_getenv("DW3_TRACE") != NULL;
    }
    return on;
}

static uint64_t hash(const void *p, size_t n) {
    const uint64_t *w = p;
    uint64_t h = 0xCBF29CE484222325ull;

    for (n /= 8; n > 0; n--) {
        h = (h ^ *w++) * 0x100000001B3ull;
        h ^= h >> 32;
    }
    return h;
}

void trace_frame(void) {
    static FILE *f;

    if (!trace_on()) {
        return;
    }
    if (f == NULL && (f = fopen(SDL_getenv("DW3_TRACE"), "w")) == NULL) {
        LOG("trace: can't create %s", SDL_getenv("DW3_TRACE"));
        exit(1);
    }
    soft_all();
    fprintf(f, "%d %04X %d %016llX %016llX\n", VSync(-1), getMode(), (int)RANDOM[0], (unsigned long long)hash(GAME, GAME_BYTES),
            (unsigned long long)hash(g_vram, VRAM_W * VRAM_H * 2));
}
