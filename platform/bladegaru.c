/* BladeGarurumon as a partner's Digimon (the 45th: patches/src/main/game,
   stfgtrep): the DNA form, whose model (M469GARM) has no animations of its
   own, gets MetalGarurumon's (M196MGAR), retargeted node by node, and its
   signature Solar Laser: a model 471 of its own, with a record of its own in
   the fighters' file. Both are made at start from the player's files; the
   DNA keeps its 469 as it is.

   The pieces: bladegaru_model.c (the model 471), bladegaru_pose.c and bladegaru_legs.c (its legs on the floor),
   bladegaru_fighters.c (the records), bladegaru_texts.c (the texts). Here: the files the game asks for */
#include <stdlib.h>
#include "platform.h"
#include "../include/native.h"
#include "bladegaru_int.h"

#define FIGHTERS_FILE NATIVE_FIGHTERS_FILE

static int s_launch_ready;

int native_bladegarurumon_launch_ready(void) {
    return s_launch_ready;
}

#define SKILL_NAMES 0xA4 /* TEXT_FILE(TEXT_SKILL_NAMES) in English */
#define SKILL_INFO 0x9D  /* TEXT_FILE(TEXT_SKILL_INFO) */
#define SOLAR_LASER_TECH 444
#define DIGIMON_NAMES 0x4E /* DIGNAM: the files 78-84, of which the languages are some */

static uint8_t *model;
static long model_size;

int native_bladegarurumon_depth(const int (*pose)[3][3], int count) {
    return model != NULL ? bladegaru_pose_depth(model, model_size, (const Pose *)pose, count) : 0;
}

/* The fighters' file and model 471, made the first time either is read;
   NULL for the game's own (or when they can't be made: logged) */
const uint8_t *bladegaru_file(int fid, long *size) {
    static uint8_t *fighters, *texts[20];
    static long fighters_size, texts_size[20];
    static int tried, made[20];
    int t = fid >= SKILL_NAMES && fid < SKILL_NAMES + 5 ? fid - SKILL_NAMES
          : fid >= SKILL_INFO && fid < SKILL_INFO + 5 ? 5 + fid - SKILL_INFO
          : fid >= DIGIMON_NAMES && fid < DIGIMON_NAMES + 7 ? 10 + fid - DIGIMON_NAMES : -1;

    if (t >= 0) {
        if (!made[t]) {
            int mods = native_mods_count(), i, k, n = 0;
            Add *add = native_must(calloc(2 + 6 * mods + NATIVE_WARGREYMON_TECHS, sizeof *add), "the mods' texts");
            uint8_t (*buf)[220] = native_must(calloc(2 + 6 * mods + NATIVE_WARGREYMON_TECHS, sizeof *buf), "the mods' texts"); /* two bytes a glyph, a space or a stop three */

            made[t] = 1;
            if (t >= 10) { /* the Digimon mods' names */
                for (k = 0; k < mods; k++) {
                    if (!native_mod_at(k)->builtin) { /* those have the game's */
                        add[n].index = native_mod_at(k)->name_id, add[n].text = bladegaru_glyphs(native_mod_at(k)->name, buf[n]);
                        n++;
                    }
                }
            } else {
                if (t >= 5 && native_wargreymon_on()) { /* Terra Force's help, over the game's: fire now (first: its index is low) */
                    static const char *const TF[5] = {"Hurl a huge sphere of fire.", "Lance une énorme boule de feu.",
                                                      "Lancia un'enorme sfera di fuoco.", "Wirft eine riesige Feuerkugel.",
                                                      "Lanza una enorme esfera de fuego."};

                    add[n].index = 88, add[n].over = 1, add[n].text = bladegaru_glyphs(TF[t - 5], buf[n]);
                    n++;
                }
                add[n].index = SOLAR_LASER_TECH, add[n++].text = t < 5 ? BLADEGARU_LASER_NAME : BLADEGARU_LASER_HELP[t - 5];
                for (k = 0; k < mods; k++) { /* and their techniques': names, then helps in the languages' order */
                    for (i = 0; i < 6; i++, n++) {
                        const NativeModTech *x = &native_mod_at(k)->techs[i];

                        add[n].index = native_mod_at(k)->tech + i;
                        add[n].text = bladegaru_glyphs(t < 5 ? x->name : x->help[t - 5], buf[n]);
                    }
                }
                for (k = 0; native_wargreymon_ready() && k < NATIVE_WARGREYMON_TECHS; k++, n++) {
                    static const char *const WG[NATIVE_WARGREYMON_TECHS][6] = {
                        /* name, then help: English, French, Italian, German, Spanish */
                        {"Dramon Cutter", "Claws that tear dragons apart.", "Des griffes tueuses de dragons.", "Artigli che squarciano i draghi.",
                         "Klauen, die Drachen zerfetzen.", "Garras que destrozan dragones."},
                        {"Great Tornado", "Charge as a whirling tornado.", "Charge en tornade tournoyante.", "Carica roteando come un tornado.",
                         "Rast als Wirbelsturm ins Ziel.", "Embiste girando como un tornado."},
                    };

                    add[n].index = native_wargreymon_tech() + k;
                    add[n].text = bladegaru_glyphs(WG[k][t < 5 ? 0 : t - 4], buf[n]);
                }
            }
            texts[t] = bladegaru_with_strings(fid, add, n, &texts_size[t]);
            free(add);
            free(buf);
        }
        *size = texts_size[t];
        return texts[t];
    }
    if (fid != FIGHTERS_FILE && fid != NEW_FID && fid != NATIVE_AGUNIMON_FILE && fid != NATIVE_ANCIENTGREYMON_FILE) {
        return NULL;
    }
    if (!tried) {
        uint8_t *f, *bg, *mg;
        long fsize = native_read_raw(FIGHTERS_FILE, &f), bgsize, mgsize;
        int bg_fid = 0, mg_fid = 0;

        tried = 1;
        fighters = bladegaru_build_fighters(f, fsize, &fighters_size, &bg_fid, &mg_fid);
        if (fighters != NULL) {
            int donor_prepared = native_launch_generated_source(mg_fid);

            bgsize = native_read_raw(bg_fid, &bg);
            mgsize = native_read_raw(mg_fid, &mg);
            model = bladegaru_build_model(bg, bgsize, mg, mgsize, &model_size);
            s_launch_ready = model != NULL && donor_prepared;
            free(bg);
            free(mg);
        }
        if (model == NULL) { /* the record without its model would crash a battle */
            free(fighters);
            fighters = NULL;
            LOG("bladegarurumon: the fighters' file stays the game's");
        }
        for (int k = 0; fsize > 0 && k < native_mods_count(); k++) { /* and the Digimon mods', past BladeGarurumon's */
            long gsize;
            const NativeMod *m = native_mod_at(k);
            const uint8_t *now = fighters != NULL ? fighters : f;
            long now_size = fighters != NULL ? fighters_size : fsize;
            uint8_t *g = m->builtin ? native_dnaforms_record(f, fsize, now, now_size, &gsize, m) : bladegaru_add_mod(now, now_size, &gsize, m);

            if (g != NULL) {
                free(fighters);
                fighters = g, fighters_size = gsize;
            } else {
                LOG("digimon mod %s: its record can't be added to the fighters' file", m->name);
            }
        }
        free(f);
    }
    if (fid == FIGHTERS_FILE) {
        *size = fighters_size;
        return fighters;
    }
    if (fid != NEW_FID) {
        return native_dnaforms_file(fid, size);
    }
    *size = model_size;
    return model;
}

/* Made as the game starts: the legs' solve takes long enough to stall the first battle's transition */
void native_bladegarurumon_prepare(void) {
    long size;

    bladegaru_file(FIGHTERS_FILE, &size);
}
