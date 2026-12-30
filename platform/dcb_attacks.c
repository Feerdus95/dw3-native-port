/* Digital Card Battle attacks on the game's own Digimon (native_dcb.h's table: WarGreymon, Phoenixmon and seven more), from files the
   player makes from their own discs (none is shipped): the model with the motions and action scripts (data/custom/<model>.bin) and an
   effect model an attack (data/mods: WarGreymon's 7130-7132.bin are effects 460-462, Phoenixmon's 7133-7138.bin 463-468, and so on six
   a row up to 7180.bin, 510), with the textures they scroll in an entry of their own, "SCRL". A row is on while its files are all there
   and its option isn't 0 (wargreymon_attacks, phoenixmon_attacks...): its new signatures come with the Digimon's level (patches:
   digimon.c, tech_menu.c, report/partner.c) */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "../include/native.h"
#include "../include/native_dcb.h"

#define ROWS 8

int g_wargreymon_attacks = 1, g_phoenixmon_attacks = 1;
int g_imperialdramon_attacks = 1, g_omnimon_attacks = 1, g_metalgarurumon_attacks = 1, g_seraphimon_attacks = 1;
int g_rosemon_attacks = 1, g_grankuwagamon_attacks = 1, g_diaboromon_attacks = 1;

static int *const ON[NATIVE_DCB_COUNT] = { /* the options of NATIVE_DCB's rows */
    &g_wargreymon_attacks, &g_phoenixmon_attacks, &g_imperialdramon_attacks, &g_omnimon_attacks, &g_metalgarurumon_attacks,
    &g_seraphimon_attacks, &g_rosemon_attacks, &g_grankuwagamon_attacks, &g_diaboromon_attacks,
};
static int s_disc; /* native_dcb_read_disc is reading: no row's model stands for the disc's */

/* all the files of row K are there; looked for once */
int native_dcb_ready(int k) {
    static signed char ready[NATIVE_DCB_COUNT]; /* 0 not looked for yet, 1 there, -1 not */
    char path[1200];
    SDL_PathInfo made, mod;
    int i, all;

    if (k < 0 || k >= NATIVE_DCB_COUNT) {
        return 0;
    }
    if (ready[k] == 0) {
        SDL_snprintf(path, sizeof path, "%s/custom/%04d.bin", data_dir(), NATIVE_DCB[k].model);
        all = SDL_GetPathInfo(path, &made);
        for (i = 0; i < NATIVE_DCB[k].effects; i++) {
            SDL_snprintf(path, sizeof path, "%s/mods/%d.bin", data_dir(), NATIVE_DCB[k].effect_file + i);
            all = all && SDL_GetPathInfo(path, NULL);
        }
        /* a mod of the model (data/mods): the attacks are made on it and the file of data/custom is read in its place (install.py,
           files.c). One made before the mod was put there, or changed, has the other model: the row stays off until it is made again */
        SDL_snprintf(path, sizeof path, "%s/mods/%04d.bin", data_dir(), NATIVE_DCB[k].model);
        all = all && (!SDL_GetPathInfo(path, &mod) || made.modify_time >= mod.modify_time);
        ready[k] = all ? 1 : -1;
    }
    return ready[k] > 0;
}

static char s_on[NATIVE_DCB_COUNT];

/* A fight keeps what it began with: its loaded models have the attacks' action scripts or they don't, whatever the menu says now. So
   every row is looked at each frame until then (state_frame): one that nothing had asked about would be off in the fight */
void native_dcb_refresh(void) {
    int k;

    for (k = 0; k < NATIVE_DCB_COUNT && !gte_in_battle(); k++) {
        s_on[k] = *ON[k] && native_dcb_ready(k);
    }
}

int native_dcb_on(int k) {
    if (k < 0 || k >= NATIVE_DCB_COUNT) {
        return 0;
    }
    return gte_in_battle() ? s_on[k] : *ON[k] && native_dcb_ready(k);
}

/* the row of Digimon ID while it is on, else -1 */
int native_dcb_form(int id) {
    int k;

    for (k = 0; k < NATIVE_DCB_COUNT; k++) {
        if (NATIVE_DCB[k].id == id) {
            return native_dcb_on(k) ? k : -1;
        }
    }
    return -1;
}

/* FID is the battle model of a row that is on: its file of data/custom stands for the disc's (custom_models.c) */
int native_dcb_model(int fid) {
    int k;

    for (k = 0; k < NATIVE_DCB_COUNT && !s_disc; k++) {
        if (NATIVE_DCB[k].model == fid) {
            return native_dcb_on(k);
        }
    }
    return 0;
}

/* File FID whole as native_read_raw, but never a row's model of data/custom in its place: for the forms the port makes at start from
   another Digimon's motions (BladeGarurumon from MetalGarurumon's, AncientGreymon from Imperialdramon's: bladegaru.c, dnaforms_rig.c),
   which put their own keys past the disc's timeline. The attacks' frames are far past it: with them the tracks would be out of order */
long native_dcb_read_disc(int fid, uint8_t **out) {
    long size;

    if (!native_dcb_model(fid)) {
        return native_read_raw(fid, out);
    }
    native_files_changed(); /* files.c keeps each file's size: the other file's, before this and after */
    s_disc = 1;
    size = native_read_raw(fid, out);
    s_disc = 0;
    native_files_changed();
    return size;
}

/* the row effect model ID is of, or -1 */
static int effect_row(int id) {
    int k;

    for (k = 0; k < NATIVE_DCB_COUNT; k++) {
        if (id >= NATIVE_DCB[k].effect && id < NATIVE_DCB[k].effect + NATIVE_DCB[k].effects) {
            return k;
        }
    }
    return -1;
}

/* the file of effect model ID, when it is one of these */
int native_dcb_effect(int id, int *fid) {
    int k = effect_row(id);

    if (k < 0 || !native_dcb_on(k)) {
        return 0;
    }
    *fid = NATIVE_DCB[k].effect_file + id - NATIVE_DCB[k].effect;
    return 1;
}

/* effect model ID is one that plays over what is hit, of a row that has them fitted to it: the height it is made for, else 0 */
int native_dcb_struck(int id) {
    int k = effect_row(id);

    return k >= 0 && NATIVE_DCB[k].effects == 6 && id - NATIVE_DCB[k].effect >= 3 ? NATIVE_DCB[k].fit : 0;
}

/* the running effect's table: x, y, w, h (halfwords and rows of its image), dx, dy, period, and the ticks it starts and stops at */
static int16_t s_rows[ROWS][9];
static int s_count, s_age;

int native_dcb_scroll_begin(int id) {
    int k = effect_row(id);
    uint8_t *f;
    long size, i;

    if (k < 0) {
        return 0;
    }
    s_count = s_age = 0;
    size = native_read_raw(NATIVE_DCB[k].effect_file + id - NATIVE_DCB[k].effect, &f);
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
int native_dcb_scroll(int id, int x, int y) {
    int i;

    if (effect_row(id) < 0) {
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
