/* The title screen's pictures remastered (data/title_hd, the player's own; none ship): a PNG stands for a
   sprite frame of STDWTITL's sheets, drawn by the graphics card from a primitive of its own, in the frame's
   place among the game's (patches: engine/gfx/sprite_drawer.c). A frame without a PNG is drawn as the
   original. fondo.png stands for the background's three sheets; <file>_<frame>_<clut row>.png for the others,
   as big as the box around the frame's parts */
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native.h"

#define COUNT 128

static struct {
    int key; /* file << 16 | frame << 8 | row; 0 free */
    SDL_Surface *img;
    unsigned tex;
} s_pic[COUNT];

int native_title_hd(int file, int frame, int row) {
    char path[1200], name[32];
    int key = file << 16 | (frame & 255) << 8 | (row & 255), i;
    SDL_Surface *png;

    for (i = 0; i < COUNT && s_pic[i].key != 0; i++) {
        if (s_pic[i].key == key) {
            return s_pic[i].img != NULL ? i : -1;
        }
    }
    if (i == COUNT) {
        return -1;
    }
    s_pic[i].key = key;
    if (file == NATIVE_TITLE_BG_FILE) {
        SDL_strlcpy(name, "fondo.png", sizeof name);
    } else {
        SDL_snprintf(name, sizeof name, "%03X_%d_%d.png", file, frame, row);
    }
    SDL_snprintf(path, sizeof path, "%s/title_hd/%s", data_dir(), name);
    if ((png = SDL_LoadPNG(path)) != NULL) {
        s_pic[i].img = SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32);
        SDL_DestroySurface(png);
    }
    return s_pic[i].img != NULL ? i : -1;
}

void title_hd_draw(int id, float x0, float y0, float x1, float y1, int cx1, int cy1, int cx2, int cy2) {
    if (id >= 0 && id < COUNT && s_pic[id].img != NULL) {
        gfx_image(s_pic[id].img, &s_pic[id].tex, x0, y0, x1, y1, 0, cx1, cy1, cx2, cy2);
    }
}
