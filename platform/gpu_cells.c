/* Which parts of the VRAM a set of rectangles touches (Cells), for the queue (gpu_queue.c) */
#include "gpu_int.h"

void gpu_mark(Cells *m, int x1, int y1, int x2, int y2) {
    int r, c;

    x1 = SDL_max(x1, 0), y1 = SDL_max(y1, 0), x2 = SDL_min(x2, VRAM_W - 1), y2 = SDL_min(y2, VRAM_H - 1);
    for (r = y1 >> 6; r <= y2 >> 6; r++) {
        for (c = x1 >> 6; c <= x2 >> 6; c++) {
            m->block[r] |= (uint16_t)(1u << c);
        }
    }
    for (r = y1 >> 3; r <= y2 >> 3; r++) {
        for (c = x1 >> 3; c <= x2 >> 3; c++) {
            m->cell[r][c >> 3] |= (uint8_t)(1u << (c & 7));
        }
    }
}

int gpu_meets(const Cells *m, int x1, int y1, int x2, int y2) {
    int r, c, hit = 0;

    x1 = SDL_max(x1, 0), y1 = SDL_max(y1, 0), x2 = SDL_min(x2, VRAM_W - 1), y2 = SDL_min(y2, VRAM_H - 1);
    for (r = y1 >> 6; r <= y2 >> 6 && !hit; r++) {
        for (c = x1 >> 6; c <= x2 >> 6 && !hit; c++) {
            hit = m->block[r] >> c & 1;
        }
    }
    for (r = y1 >> 3; r <= y2 >> 3 && hit; r++) {
        for (c = x1 >> 3; c <= x2 >> 3; c++) {
            if (m->cell[r][c >> 3] >> (c & 7) & 1) {
                return 1;
            }
        }
    }
    return 0;
}
