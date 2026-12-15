/* "disc:duel/..." pictures of the card battle (ui_cards.h): CARDGAME's own sprites, composed from the player's disc as CARDGAME_drawPanel draws
   them. Spec: frames of its first sprite sheet (FILE_CARDGAME_TIMS entry 2, textures at 0x280) as a strip of equal cells, "<first>-<last>" or a
   list "<a>,<b>,...": "29,32,35,38,41,44" the six colour cubes, "6" the deck, "9" the hand, "49" the trash, "17-22" the wins (docs/ui-cards-duel.md).
   Each picture loads the file into a VRAM of its own (CARDGAME's 0x280,0 is where other screens keep their sprites), composes, and frees it. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_int.h"
#include "ui_cards.h"

#define VW 1024
#define VH 512
#define F_CARDGAME_TIMS 0x25D /* PAL (screen.h FILE_CARDGAME_TIMS) */
#define MAX_CELLS 16

static uint32_t u32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static const uint8_t *entry(const uint8_t *f, size_t n, int i) {
    uint32_t off = (size_t)i * 4 + 4 <= n ? u32le(f + i * 4) : 0;

    return off && off < n ? f + off : NULL;
}

uint8_t *ui_duel_image(const char *spec, int *w, int *h) {
    int frames[MAX_CELLS], n = 0, i, cw, ch, found = 0, box[4] = {32767, 32767, -32768, -32768};
    const char *s = spec;
    const uint8_t *a, *sh, *end;
    uint8_t *file;
    uint16_t *vram, *saved;
    uint32_t *px = NULL;
    size_t file_n;

    while (*s && n < MAX_CELLS) { /* "a,b,c" or "first-last" */
        char *next;
        long v = SDL_strtol(s, &next, 10);

        if (next == s || v < 0 || v > 255) return NULL;
        if (*next == '-') {
            long last = SDL_strtol(next + 1, &next, 10);

            for (; v <= last && n < MAX_CELLS; v++) frames[n++] = (int)v;
        } else frames[n++] = (int)v;
        s = *next == ',' ? next + 1 : next;
        if (*next != ',' && *next != 0) return NULL;
    }
    if (n == 0 || !ui_disc_ready() || (file = ui_disc_file(F_CARDGAME_TIMS, &file_n)) == NULL) return NULL;
    if ((vram = (uint16_t *)SDL_calloc(VW * VH, 2)) == NULL) return SDL_free(file), NULL;
    saved = ui_disc_swap_vram(vram);
    /* CARDGAME_loadTims: entry 0's TIMs at 0x280,0 and entry 1's at 0x340,0; entry 2 is the sheet the panels draw with */
    if ((a = entry(file, file_n, 0)) != NULL) ui_disc_tims(a, file + file_n, 0x280, 0, 0, 0);
    if ((a = entry(file, file_n, 1)) != NULL) ui_disc_tims(a, file + file_n, 0x340, 0, 0, 0);
    if ((sh = entry(file, file_n, 2)) != NULL) {
        end = file + file_n;
        for (i = 0; i < n; i++) found += ui_disc_frame(sh, end, frames[i], 0x280, 0, 0, box, NULL, 0, 0, 0, 0, 0, -1, 0);
        cw = box[2] - box[0], ch = box[3] - box[1];
        if (found && cw > 0 && ch > 0 && cw <= 256 && ch <= 256 && (px = (uint32_t *)SDL_calloc((size_t)cw * n * ch, 4)) != NULL) {
            /* every cell shares the union box, so a frame keeps its place against its origin as the game draws it */
            for (i = 0; i < n; i++) ui_disc_frame(sh, end, frames[i], 0x280, 0, 0, box, px, cw * n, ch, i * cw - box[0], -box[1], 0, -1, 0);
            *w = cw * n, *h = ch;
        }
    }
    ui_disc_swap_vram(saved);
    SDL_free(vram), SDL_free(file);
    return (uint8_t *)px;
}
