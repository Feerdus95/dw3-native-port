/* The fighters' file's records for BladeGarurumon's model 471 and for the folders' Digimon mods */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "bladegaru_int.h"

#define OLD_MODEL 469 /* BladeGarurumon's DNA form */
#define MG_MODEL 196  /* MetalGarurumon */

/* SMDLDATA with model 471: a key past the list's last and a partner's record
   past the partners' table (469's, its files 1's, and MetalGarurumon's
   cameras where the DNA forms have none). The records' face pointers past
   the keys move with the 4 bytes inserted */
uint8_t *bladegaru_build_fighters(const uint8_t *f, long size, long *out_size, int *bg_fid, int *mg_fid) {
    uint32_t o1, o2, o3, end;
    long old, donor;
    uint8_t rec[MODEL_RECORD];
    int i;

    if (size < 16) {
        return NULL;
    }
    o1 = rd32(f + 4), o2 = rd32(f + 8), o3 = rd32(f + 12);
    old = model_find_key(f, size, OLD_MODEL, &end);
    donor = model_find_key(f, size, MG_MODEL, &end);
    if (o1 >= o2 || o2 >= o3 || o3 > (uint32_t)size || old < 0 || donor < 0 || model_find_key(f, size, NEW_MODEL, &end) >= 0) {
        return NULL;
    }
    if (o2 + (f[old + 2] + 1) * MODEL_RECORD > o3 || o2 + (f[donor + 2] + 1) * MODEL_RECORD > o3) {
        return NULL;
    }
    memcpy(rec, f + o2 + f[old + 2] * MODEL_RECORD, MODEL_RECORD);
    for (i = 0; i < MODEL_CAM_FILLS; i++) {
        memcpy(rec + MODEL_CAM_FILL[i][0], f + o2 + f[donor + 2] * MODEL_RECORD + MODEL_CAM_FILL[i][0], MODEL_CAM_FILL[i][1] - MODEL_CAM_FILL[i][0]);
    }
    *bg_fid = (int)(rd32(rec) >> 16);
    *mg_fid = (int)(rd32(f + o2 + f[donor + 2] * MODEL_RECORD) >> 16);
    for (i = 0; i < 3; i++) { /* its skeleton, motions and effects: (fid, sub) */
        wr32(rec + 4 * i, NEW_FID << 16 | (rd32(rec + 4 * i) & 0xFFFF));
    }
    return model_insert_record(f, size, out_size, NEW_MODEL, rec, f[old + 3]);
}

/* The key of MODEL in the fighters' file F when a whole partner's record is there for it (what a mod's "like" copies), else -1 */
static long partner_key(const uint8_t *f, long size, int model) {
    uint32_t o2, o3, end;
    long k;

    if (f == NULL || size < 16) {
        return -1;
    }
    o2 = rd32(f + 8), o3 = rd32(f + 12);
    k = model_find_key(f, size, model, &end);
    return k >= 0 && o3 <= (uint32_t)size && (uint64_t)o2 + (f[k + 2] + 1) * MODEL_RECORD <= o3 ? k : -1;
}

/* For the manifest's check (digimon_mods.c): is MODEL a partner of the fighters' file F? 471 is the port's own, added after the file is read */
int native_fighter_has_record(const uint8_t *f, long size, int model) {
    return model == NEW_MODEL || partner_key(f, size, model) >= 0;
}

/* A Digimon mod (native.h): a partner's record for its id, that of its "like" model (ExVeemon's: cameras, face, distance) with the file the
   model is in and the entries its manifest names (dw2-extractor's converter puts them there). NULL when it can't be made */
uint8_t *bladegaru_add_mod(const uint8_t *f, long size, long *out_size, const NativeMod *mod) {
    long ex = partner_key(f, size, mod->like);
    uint8_t rec[MODEL_RECORD], *out;
    uint32_t o3;
    int i;

    if (ex < 0) {
        return NULL;
    }
    o3 = rd32(f + 12);
    memcpy(rec, f + rd32(f + 8) + f[ex + 2] * MODEL_RECORD, MODEL_RECORD);
    for (i = 0; i < 3; i++) {
        wr32(rec + 4 * i, (uint32_t)mod->fid << 16 | mod->subs[i]);
    }
    /* the portrait cameras (6 and 7) are the like model's, whose head may lean back where this one's is level: the cameras' eye and
       target both move portrait_dz along the facing to keep it in the middle of the frame (Flamedramon's is 380) */
    for (i = 6; i < 8 && mod->portrait_dz != 0; i++) {
        int at;

        for (at = 0x1A + 6 * i + 4; at < 0x62 + 6 * i + 5; at += 0x62 - 0x1A) {
            int16_t z = (int16_t)(rec[at] | rec[at + 1] << 8) + mod->portrait_dz;

            rec[at] = (uint8_t)z, rec[at + 1] = (uint8_t)(z >> 8);
        }
    }
    out = model_insert_record(f, size, out_size, mod->id, rec, f[ex + 3]);
    if (out != NULL && mod->face_n > 0) {
        /* the like model's face parts are rectangles of its own image: over this model's they would paint the wrong place. The mod's own
           face (Flamedramon's is its eyes, dw2-extractor's blink.py: a part of the model's image with the open, half shut and shut frames
           beside it) is the table's end mark's before, past the file's end */
        uint8_t *g = realloc(out, *out_size + 20);

        if (g == NULL) {
            free(out);
            return NULL;
        }
        memset(g + *out_size, 0, 20);
        memcpy(g + *out_size, mod->face, mod->face_n);
        g[*out_size + mod->face_n] = 0xFF;
        wr32(g + o3 + 4 + 12, rd32(g) + (uint32_t)*out_size);
        *out_size += 20;
        out = g;
    }
    return out;
}
