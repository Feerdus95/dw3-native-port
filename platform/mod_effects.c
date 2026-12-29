/* The techniques' effect models of the Digimon mods and of the Digital Card Battle attacks: their files, and their scrolling textures */
#include <stdlib.h>
#include "platform.h"
#include "bytes.h"
#include "../include/native.h"

/* The mods' effect models (native.h): their files hold the model's bones last. Flamedramon's: the rocket (450) and the dome (451), then Digital Card
   Battle's fire (dw2-extractor/flame_fx.py: the fire dome, two spirals and the burst of Fire Rocket, 452-455, the fist's flame, its glow and the
   fireball of Knuckle Fire, 456-458) */
int native_effect_model(int id, int *file, int *motionFile) {
    static struct {
        int fid, bones;
    } cache[128]; /* the Digital Card Battle rows have 51 between them (native_dcb.h), the mods theirs */
    static int n;
    int fid, i;

    if (!native_dcb_effect(id, &fid) && native_mod_for_effect(id, &fid) == NULL) {
        return 0;
    }
    for (i = 0; i < n && cache[i].fid != fid; i++) {
    }
    if (i == n && n < (int)(sizeof cache / sizeof cache[0])) {
        uint8_t *f;
        long size = native_read_raw(fid, &f);

        cache[n].fid = fid;
        cache[n].bones = size >= 4 && rd32(f) >= 8 ? (int)(rd32(f) / 4) - 1 : 0;
        free(f);
        n++;
    }
    if (i >= n || cache[i].bones == 0) {
        return 0;
    }
    *file = fid << 16 | cache[i].bones;
    *motionFile = fid << 16;
    return 1;
}

/* Digital Card Battle's scrolling textures (SUG_scrollTexture), for the fire of dw2-extractor/flame_fx.py: the image's 32x56 halfwords at the model's
   texture position roll STEP halfwords to the right every PERIOD ticks (the first on its first). A model DCB starts later than the one before it
   (the burst after the dome, the ball after the fist) shares the image the scroll has been rolling all along, so it starts START ticks in. The
   spirals and the glow go to the page next to the others': their images are not the dome's and the fist's, and one page holds one image */
static const struct {
    int id, step, period, start, page;
} SCROLLS[] = {
    {452, 3, 1, 0, 0x280}, {453, 0, 0, 0, 0x2C0}, {454, 0, 0, 0, 0x2C0}, {455, 3, 1, 43, 0x280},
    {456, 3, 1, 0, 0x280}, {457, 1, 2, 0, 0x2C0},  {458, 3, 1, 124, 0x280},
};
static int scroll_age[7];

static int scroll_of(int id) {
    int i;

    for (i = 0; i < 7; i++) {
        if (SCROLLS[i].id == id) {
            return i;
        }
    }
    return -1;
}

int native_effect_texture_x(int id) {
    int i = scroll_of(id);

    return i < 0 ? 0x280 : SCROLLS[i].page;
}

void native_effect_scroll_begin(int id) {
    int i = scroll_of(id);

    if (native_dcb_scroll_begin(id)) {
        return;
    }

    if (i >= 0) {
        scroll_age[i] = 0;
    }
}

/* once a tick while the model runs. Its image is loaded by the tick after it is made: the first roll is the one the model is late by */
void native_effect_scroll(int id, int x, int y) {
    int i = scroll_of(id), a;

    if (native_dcb_scroll(id, x, y)) {
        return;
    }
    if (i < 0 || SCROLLS[i].step == 0) {
        return;
    }
    a = ++scroll_age[i];
    if (a == 1) {
        native_vram_roll(x, y, 32, 56, SCROLLS[i].step * ((SCROLLS[i].start + SCROLLS[i].period - 1) / SCROLLS[i].period), 0);
    } else if ((a - 1) % SCROLLS[i].period == 0) {
        native_vram_roll(x, y, 32, 56, SCROLLS[i].step, 0);
    }
}
