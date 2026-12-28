/* Custom battle Digimons: models of the player's own (a Cyber Sleuth conversion, say) kept in data/custom/<fid>.bin beside the
   disc's files, never in place of them. Each is read instead of the disc's file while its option is on (custom_digimons, the
   master, and one per Digimon: custom_agumon, custom_veemon), so the original model is a switch away. A user mod in
   data/mods/<fid>.bin still wins over both (files.c).
   The field's 3D Agumon (field_model3d) has a file of its own, data/custom/0499-field.bin, under a file id the disc doesn't use:
   its motions don't depend on the battle model, so the battle model can change freely. Without that file there is no field model.
   None of these files is shipped: the options show only with the files that make them do something (custom_have). */
#include <SDL3/SDL.h>
#include <stdio.h>
#include "platform.h"
#include "../include/native.h"

int g_custom_digimons = 1, g_custom_agumon = 1, g_custom_veemon = 1; /* a file only counts if it is in data/custom */

static const struct {
    int fid;
    int *on;
} MODELS[] = {{499, &g_custom_agumon}, {526, &g_custom_veemon}};

/* The field NPCs that can be drawn as a 3D model (npc3d): the character (the stage's actor id) and the file made by tools/dw2_npc.py */
static const struct {
    int key1, fid;
} NPC3D[] = {{22, 8180}, {20, 8181}, {121, 8181}, {183, 8182}, {24, 8183},
                                                  {34, 8184}, {226, 8184}, {227, 8184}, {365, 8184}, {35, 8185}, {41, 8186}, {42, 8187}, {62, 8202}, {66, 8188}, {371, 8188}, {405, 8188}, {105, 8189}, {27, 8190}, {21, 8191}, {97, 8193}, {98, 8193}, {193, 8194}, {298, 8194}, {123, 8195}, {124, 8196}, {134, 8197}, {135, 8198}, {136, 8199}, {151, 8200}, {165, 8201}, {140, 8203}, {90, 8204}, {137, 8205}, {100, 8206}, {61, 8207}, {29, 8208}, {91, 8208}, {92, 8208}, {93, 8208}, {94, 8208}, {95, 8208}, {96, 8208}, {206, 8208}, {295, 8208}, {296, 8208}, {320, 8208}, {321, 8208}, {322, 8208}, {361, 8208}, {362, 8208}, {64, 8209}, {231, 8209}, {232, 8209}, {369, 8209}, {370, 8209}, {243, 8210}, {244, 8210}, {245, 8210}, {246, 8210}, {247, 8210}, {248, 8210}, {249, 8210}, {250, 8210}, {182, 8211}, {237, 8211}, {238, 8211}, {375, 8211}, {376, 8211}, {180, 8212}, {241, 8212}, {242, 8212}, {378, 8212}, {379, 8212}, {380, 8212}, {128, 8213}, {181, 8214}, {239, 8214}, {240, 8214}, {127, 8215}, {59, 8216}, {65, 8217}, {235, 8217}, {236, 8217}, {373, 8217}, {374, 8217}, {404, 8217}, {169, 8218}, {125, 8219}, {133, 8220}, {126, 8221}, {129, 8222}, {150, 8223}, {192, 8224}, {139, 8225}, {377, 8214}, {171, 8226},
    /* the other ids with the same sprite file (characters.json animFiles): variants and event copies */
    {120, 8181}, {366, 8184}, {228, 8185}, {229, 8185}, {233, 8188}, {234, 8188}, {372, 8188}, {285, 8189}, {345, 8189}, {346, 8189}, {348, 8189}, {349, 8189}, {350, 8189}, {184, 8193}, {185, 8193}, {186, 8193}, {187, 8193}, {188, 8193}, {189, 8193}, {190, 8193}, {191, 8193}, {297, 8193}, {323, 8193}, {324, 8193}, {325, 8193}, {363, 8193}, {364, 8193}, {387, 8193}, {388, 8193}, {207, 8194}, {286, 8200}}; /* Wizardmon, Gatomon, Gomamon, Piximon, then the DW2 Digimon of the rest (Airdramon, asleep, is the DW1 one: tools/dw1_npc.py; Magnamon is the Cyber Sleuth one, Master Tyrannomon the DW3 battle model, Panjyamon Leomon's motion, and the other DW3 battle models and two DCB ones: tools/dw1_idle.py) (ids from the stage tables), then the ids that share their sprites */

/* NAME is in data/custom */
static int file_there(const char *name) {
    char path[1200];
    FILE *f;

    SDL_snprintf(path, sizeof path, "%s/custom/%s", data_dir(), name);
    if ((f = fopen(path, "rb")) != NULL) {
        fclose(f);
    }
    return f != NULL;
}

/* Whether the player has the model of FID: Agumon's or Veemon's battle one, the field Agumon's (NATIVE_F3D_FID), or any of the
   field NPCs' (0). Looked for once */
int custom_have(int fid) {
    static signed char have[4]; /* 0 unknown, 1 there, -1 not */
    int k = fid == NATIVE_F3D_FID ? 2 : fid == 0 ? 3 : fid == MODELS[1].fid, yes = 0;
    char name[32];
    size_t i;

    if (have[k] == 0) {
        for (i = 0; k == 3 && i < SDL_arraysize(NPC3D) && !yes; i++) {
            SDL_snprintf(name, sizeof name, "%04d.bin", NPC3D[i].fid);
            yes = file_there(name);
        }
        if (k != 3) {
            SDL_snprintf(name, sizeof name, k == 2 ? "%04d-field.bin" : "%04d.bin", k == 2 ? NATIVE_F3D_BATTLE_FID : fid);
            yes = file_there(name);
        }
        have[k] = yes ? 1 : -1;
    }
    return have[k] > 0;
}

/* the path of the file a custom model stands for, or NULL when the disc's (or a mod's) is the one: the option is off, or fid isn't one */
const char *custom_model_path(int fid, char *buf, size_t size) {
    size_t i;

    for (i = 0; i < SDL_arraysize(NPC3D); i++) { /* a field NPC's model (npc3d): never in place of a disc file, its id is the port's */
        if (NPC3D[i].fid == fid) {
            SDL_snprintf(buf, size, "%s/custom/%04d.bin", data_dir(), fid);
            return buf;
        }
    }
    if (fid == NATIVE_F3D_FID) {
        SDL_snprintf(buf, size, "%s/custom/%04d-field.bin", data_dir(), NATIVE_F3D_BATTLE_FID);
        return buf;
    }
    if (native_dcb_model(fid)) { /* a Digimon with Digital Card Battle attacks, while they are on (dcb_attacks.c) */
        SDL_snprintf(buf, size, "%s/custom/%04d.bin", data_dir(), fid);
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

/* The file of a field NPC's 3D model: 0 when the option is off, the character has none, or its file is not in data/custom (checked once) */
int native_npc3d_fid(int key1) {
    static signed char have[SDL_arraysize(NPC3D)]; /* 0 unknown, 1 there, -1 not */
    char name[32];
    size_t i;

    if (!g_field_npc3d) {
        return 0;
    }
    for (i = 0; i < SDL_arraysize(NPC3D); i++) {
        if (NPC3D[i].key1 == key1) {
            if (have[i] == 0) {
                SDL_snprintf(name, sizeof name, "%04d.bin", NPC3D[i].fid);
                have[i] = file_there(name) ? 1 : -1;
            }
            return have[i] > 0 ? NPC3D[i].fid : 0;
        }
    }
    return 0;
}

/* The file id the field's 3D Agumon is made from, or 0: its file (the model with its field motions) is not in data/custom */
int native_f3d_fid(void) {
    return custom_have(NATIVE_F3D_FID) ? NATIVE_F3D_FID : 0;
}
