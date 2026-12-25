/* WarGreymon's three Digital Card Battle attacks, from files the player makes from their own discs (none is shipped): the model with
   the motions and action scripts (data/custom/0506.bin) and an effect model an attack (data/mods/7130-7132.bin: effects 460-462, with
   the textures they scroll in an entry of their own, "SCRL"). On while the four are there and wargreymon_attacks isn't 0: Terra Force
   plays the new way, and Dramon Cutter (level 50) and Great Tornado (70) join its signatures (patches: digimon.c, tech_menu.c) */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "../include/native.h"

#define EFFECT 460
#define EFFECT_FILE 7130
#define EFFECTS 3
#define ROWS 8

int g_wargreymon_attacks = 1;

/* all four files are there; looked for once */
int native_wargreymon_ready(void) {
    static int ready = -1;
    char path[1200];
    int i;

    if (ready < 0) {
        SDL_snprintf(path, sizeof path, "%s/custom/0506.bin", data_dir());
        ready = SDL_GetPathInfo(path, NULL);
        for (i = 0; i < EFFECTS; i++) {
            SDL_snprintf(path, sizeof path, "%s/mods/%d.bin", data_dir(), EFFECT_FILE + i);
            ready = ready && SDL_GetPathInfo(path, NULL);
        }
    }
    return ready;
}

int native_wargreymon_on(void) {
    return g_wargreymon_attacks && native_wargreymon_ready();
}

/* Maildramon, Ebidramon, Devidramon, Shadramon and Machinedramon by nameId, the game's two of some: the dragons' family has the rest */
int native_wargreymon_dramon(int name_id) {
    static const uint8_t IDS[] = {98, 187, 130, 204, 144, 160, 163};
    size_t i;

    for (i = 0; i < sizeof IDS; i++) {
        if (IDS[i] == name_id) {
            return 1;
        }
    }
    return 0;
}

/* the file of effect model ID, when it is one of these */
int native_wargreymon_effect(int id, int *fid) {
    if (id < EFFECT || id >= EFFECT + EFFECTS || !native_wargreymon_on()) {
        return 0;
    }
    *fid = EFFECT_FILE + id - EFFECT;
    return 1;
}

/* the running effect's table: x, y, w, h (halfwords and rows of its image), dx, dy, period, and the ticks it starts and stops at */
static int16_t s_rows[ROWS][9];
static int s_count, s_age;

static uint32_t rd32(const uint8_t *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

int native_wargreymon_scroll_begin(int id) {
    uint8_t *f;
    long size, i;

    if (id < EFFECT || id >= EFFECT + EFFECTS) {
        return 0;
    }
    s_count = s_age = 0;
    size = native_read_raw(EFFECT_FILE + id - EFFECT, &f);
    for (i = 0; size >= 4 && i < (long)rd32(f) / 4 && 4 * i + 4 <= size; i++) {
        uint32_t at = rd32(f + 4 * i), n;

        if ((uint64_t)at + 8 <= (uint64_t)size && memcmp(f + at, "SCRL", 4) == 0) {
            n = rd32(f + at + 4);
            for (s_count = 0; s_count < ROWS && s_count < (int)n && at + 8 + 18 * (s_count + 1) <= (uint64_t)size; s_count++) {
                memcpy(s_rows[s_count], f + at + 8 + 18 * s_count, 18);
            }
            break;
        }
    }
    free(f);
    return 1;
}

/* once a tick while the effect runs: its image is at (X, Y) */
int native_wargreymon_scroll(int id, int x, int y) {
    int i;

    if (id < EFFECT || id >= EFFECT + EFFECTS) {
        return 0;
    }
    s_age++;
    for (i = 0; i < s_count; i++) {
        const int16_t *r = s_rows[i];

        if (s_age >= r[7] && s_age < r[8] && (s_age - r[7]) % (r[6] > 0 ? r[6] : 1) == 0) {
            native_vram_roll(x + r[0], y + r[1], r[2], r[3], r[4], r[5]);
        }
    }
    return 1;
}
