/* The memory the PSX had at fixed places: the heap and the two overlay areas.
   All of it static, so it sits in the exe's image, the heap below 16 MB: the
   GPU's ordering tables keep 24-bit addresses (main.c checks it at startup). */
#include "platform.h"
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "../include/native.h"

int getMode(void); /* engine/game/state.c */

/* HEAP_BASE..+NATIVE_HEAP_SIZE (the game's heap.h, patched) */
uint32_t HEAP_BASE[NATIVE_HEAP_SIZE / 4];

/* The sound banks' headers (engine/sound/sound.c, patched): after the heap, so their size takes nothing from what fits below 16 MB */
int native_sound_heads[3][NATIVE_SOUND_HEAD / 4];

/* native.h */
void native_limit(const char *what, int limit) {
    static const char *s_said[32];
    static int s_count;

    for (int i = 0; i < s_count; i++) {
        if (s_said[i] == what) {
            return;
        }
    }
    if (s_count < 32) {
        s_said[s_count++] = what;
    }
    LOG("limit: over %d %s (mode %04X)", limit, what, getMode());
}

/* The mode overlays load at OVERLAY_VRAM and the stages at STAGE_VRAM: only
   data now (the code is linked in), but the game still copies the files
   there. The largest PRO (CARDGAME) took 0x23130 bytes on the PSX. */
uint8_t OVERLAY_VRAM[512 * 1024];
uint8_t STAGE_VRAM[512 * 1024];

/* Each overlay's variables (.data and .bss) sit between these markers: the
   mode overlays in .data$dw3m1, the stages and WFIGHTMN/TS in .data$dw3s1
   (build.py's overlay_sections). The linker sorts .data$* by name, so with
   main's (.data$dw3g1, and the platform's SAVED) before them, game_vars_begin
   to ovl_sub_end is all of the game's state (state.c). */
__attribute__((section(".data$dw3g0"))) uint8_t game_vars_begin[1] = {1};
__attribute__((section(".data$dw3m0"))) uint8_t ovl_mode_begin[1] = {1};
__attribute__((section(".data$dw3m2"))) uint8_t ovl_mode_end[1] = {1};
__attribute__((section(".data$dw3s0"))) uint8_t ovl_sub_begin[1] = {1};
__attribute__((section(".data$dw3s2"))) uint8_t ovl_sub_end[1] = {1};
static uint8_t *s_initial[2];

/* native.h */
void native_heap_full(int size, int tag, const int *used, int biggest) {
    char text[400];

    snprintf(text, sizeof text, "The game's memory is full: %d KB more don't fit. The game can't go on.\n\n"
             "In use: %d KB by the screen, %d KB by loaded files, %d KB kept. Free: %d KB, %d KB in one piece.\n\n"
             "Big models or stages from mods are the usual cause.",
             (size + 1023) / 1024, used[2] / 1024, used[3] / 1024, used[4] / 1024, used[0] / 1024, biggest / 1024);
    LOG("heap: %d bytes of tag %d don't fit, mode %04X\n%s", size, tag, getMode(), text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Digimon World 2003", text, NULL);
    exit(1);
}

/* The initial values, before the game runs */
void native_snapshot_overlays(void) {
    s_initial[0] = native_must(malloc(ovl_mode_end - ovl_mode_begin), "the mode overlays' variables");
    memcpy(s_initial[0], ovl_mode_begin, ovl_mode_end - ovl_mode_begin);
    s_initial[1] = native_must(malloc(ovl_sub_end - ovl_sub_begin), "the stage overlays' variables");
    memcpy(s_initial[1], ovl_sub_begin, ovl_sub_end - ovl_sub_begin);
}

/* An overlay load: on the PSX the file is copied again, so the variables of
   the area's overlays (only one was there) go back to what the file has */
void native_reset_overlays(int sub) {
    if (getenv("DW3_NORESET") != NULL) { /* debug: is a bug the reset's? */
        return;
    }
    LOGC(LOG_OVL, "ovl: %s variables reset", sub ? "stage" : "mode overlay");
    if (sub) {
        memcpy(ovl_sub_begin, s_initial[1], ovl_sub_end - ovl_sub_begin);
    } else {
        memcpy(ovl_mode_begin, s_initial[0], ovl_mode_end - ovl_mode_begin);
    }
}
