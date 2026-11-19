/* Custom battle Digimons: models of the player's own (a Cyber Sleuth conversion, say) kept in data/custom/<fid>.bin beside the
   disc's files, never in place of them. Each is read instead of the disc's file while its option is on (custom_digimons, the
   master, and one per Digimon: custom_agumon, custom_veemon), so the original model is a switch away. A user mod in
   data/mods/<fid>.bin still wins over both (files.c).
   The field's 3D Agumon (field_model3d) has a file of its own, data/custom/0499-field.bin, under a file id the disc doesn't use:
   its motions don't depend on the battle model, so the battle model can change freely. Without that file the field model is
   the battle model (custom or the disc's) in its idle motion. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include "platform.h"
#include "../include/native.h"

int g_custom_digimons = 1, g_custom_agumon = 1, g_custom_veemon = 1; /* a file only counts if it is in data/custom */

static const struct {
    int fid;
    int *on;
} MODELS[] = {{499, &g_custom_agumon}, {526, &g_custom_veemon}};

/* the path of the file a custom model stands for, or NULL when the disc's (or a mod's) is the one: the option is off, or fid isn't one */
const char *custom_model_path(int fid, char *buf, size_t size) {
    size_t i;

    if (fid == NATIVE_F3D_FID) {
        SDL_snprintf(buf, size, "%s/custom/%04d-field.bin", data_dir(), NATIVE_F3D_BATTLE_FID);
        return buf;
    }
    for (i = 0; g_custom_digimons && i < SDL_arraysize(MODELS); i++) {
        if (MODELS[i].fid == fid && *MODELS[i].on) {
            SDL_snprintf(buf, size, "%s/custom/%04d.bin", data_dir(), fid);
            return buf;
        }
    }
    return NULL;
}

/* The file id the field's 3D Agumon is made from: its own file when it is there (*own = 1, and then it carries the field motions),
   else the battle model's, in the idle motion (*own = 0) */
int native_f3d_fid(int *own) {
    static int have = -1;
    char path[1200];
    FILE *f;

    if (have < 0) {
        SDL_snprintf(path, sizeof path, "%s/custom/%04d-field.bin", data_dir(), NATIVE_F3D_BATTLE_FID);
        if ((f = fopen(path, "rb")) != NULL) {
            fclose(f);
        }
        have = f != NULL;
    }
    *own = have;
    return have ? NATIVE_F3D_FID : NATIVE_F3D_BATTLE_FID;
}
