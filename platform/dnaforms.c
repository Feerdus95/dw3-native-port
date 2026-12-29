/* Agunimon and AncientGreymon as partners' Digimon: the other two DNA forms, whose models (468, 470) have only their idle and the
   DNA's attack. Each gets another Digimon's motions, retargeted node by node, the battle scripts of a partner, and a signature made
   from the DNA's attack; the DNA keeps its models as they are. Everything is made at start from the player's files. They are two
   built-in Digimon mods (digimon_mods.c: entry, techniques, name, save identity).

   The pieces: dnaforms_rig.c (the models read), dnaforms_pose.c and dnaforms_retarget.c (the motions), dnaforms_scripts.c (the motion
   table and the battle scripts). Here: the two forms, their mods, their files */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "../include/native.h"
#include "dnaforms_int.h"
#include "dnaforms_mat.h"

#define DNA_SCRIPT 12
#define ALL_FORMS 2

static const Form FORMS[ALL_FORMS] = {
    /* Agunimon: GrapLeomon's moves; the DNA attack is Dinohumon's */
    {468, 391, 391, 391, 386, NATIVE_AGUNIMON_FILE, 27, {{-1588, 1534, 3200, 0, 2197, 5094, 280}, {-1603, 805, 3064, -15, 1468, 4958, 260}}, 0,
     1ULL << 14 | 1ULL << 15, 1ULL << 13,
     {0, -1, 1, 2, 4, -1, -1, -1, 5, 6, 8, -1, -1, 9, -1, -1, -1, -1, 13, 14, 15, 17, 18, 22, 23, 25, 26, -1, -1, -1, -1},
     {{19, 20, 21, 22}, {23, 24, 25, 26}},
     {{2, 3, 4}, {8, 9, 10}},
     14, 0},
    /* AncientGreymon: Imperialdramon's (Dragon Mode); the DNA attack is Imperialdramon Paladin's */
    {470, 148, 148, 148, 381, NATIVE_ANCIENTGREYMON_FILE, 31,
     {{-6008, 4278, -342, 0, 3650, 6330, 226}, {-6008, 3578, -492, 0, 2950, 6180, 226}}, 7ULL << 20,
     1ULL << 1 | 1ULL << 2 | 1ULL << 3 | 7ULL << 17 | 7ULL << 28, 0,
     {16, 17, 18, 18, 20, 21, 22, 22, 23, 24, 25, 25, 0, 10, 11, 12, 12, 4, 5, -1, 1, 1, 2, 3, 13, 14, 15, 15, 8, -1, 7, -1, -1, -1},
     {{4, 5, 6, 7}, {8, 9, 10, 11}, {13, 14, 15, 16}, {24, 25, 26, 27}},
     {{0}}},
};

static struct {
    uint8_t *file, rec[196];
    long size;
    int kind;
} s_made[ALL_FORMS];

/* --- the built-in mods --- */

static const struct {
    const char *name, *uid;
    int name_id; /* the game's own for its DNA form: its name in every language, and with it its portrait, attribute and element */
    int template, fight, stats[5], resists[7], status[5], learn[6], known[5];
    struct {
        const char *name;
        int from, mp, power, element_power, element, script, help;
    } techs[6];
    int needs[2][4];
} DATA[ALL_FORMS] = {
    {"Agunimon",
     "port/agunimon", 53,
     21, 0, /* GrapLeomon's growth, the common plain attack */
     {20, 0, 10, 10, 50}, /* a Champion's in all: as fast as the fastest, no defense */
     {80, 0, 25, 25, 25, 25, 25},
     {15, 25, 15, 25, 20},
     {5, 15, 25, 40, 55, 60},
     {20, 35, 50, 70, 90},
     {{"Heat Cutter", 105, 18, 90, 32, 2, 0, 0},
      {"Speed Up", 202, 48, 0, 0, 1, 0, 2},
      {"Burn Slash", 106, 32, 130, 64, 2, 0, 0},
      {"Triple Fire", 141, 25, 50, 16, 2, 0, 1},
      {"Rising Fire", 142, 60, 150, 32, 2, 0, 1},
      {"Pyro Tornado", 106, 40, 200, 48, 2, SIGNATURE, 0}},
     {{9, 40, 15, 40}, {10, 40, 12, 40}}}, /* the DNA's pairs: Dinohumon and Kyubimon, Hookmon and Greymon */
    {"AncientGreymon",
     "port/ancientgreymon", 55,
     35, 36, /* WarGreymon's growth and its plain attack */
     {75, 60, 20, 15, 30}, /* a Mega's in all: the strongest, slow and no mage */
     {99, 20, 30, 40, 40, 40, 50},
     {25, 20, 15, 15, 25},
     {10, 20, 35, 50, 70, 85},
     {25, 40, 55, 75, 95},
     {{"Burn Slash", 106, 32, 130, 64, 2, 0, 0},
      {"Soul Charge", 209, 19, 0, 0, 1, 0, 2},
      {"Flame Breath", 139, 72, 500, 48, 2, 0, 1},
      {"Impact Rush", 124, 60, 240, 1, 1, 0, 3},
      {"Giga Fire", 143, 90, 250, 48, 2, 0, 1},
      {"Omega Burst", 106, 150, 360, 48, 2, SIGNATURE, 0}}, /* physical: Soul Charge is for it */
     {{0, 40, 23, 40}, {0, 0, 0, 0}}}, /* Agunimon (its entry is the mods' to give) and MetalGreymon */
};

static const char *const HELP[4][5] = {
    {"Fire. Physical attack.", "Feu. Attaque physique.", "Fuoco. Attacco fisico.", "Feuer. Angriff.", "Fuego. Ataque fisico."},
    {"Fire. Magic attack.", "Feu. Attaque magique.", "Fuoco. Attacco magico.", "Feuer. Magieattacke.", "Fuego. Ataque magico."},
    {"Raises a stat.", "Renforce une stat.", "Aumenta una statistica.", "Verbessert einen Wert.", "Sube una estadistica."},
    {"Physical attack.", "Attaque physique.", "Attacco fisico.", "Angriff.", "Ataque fisico."},
};

/* Built-in mod I into M (its places in the tables are the loader's to give) */
static void native_dnaforms_mod(int i, NativeMod *m) {
    int k, l;

    memset(m, 0, sizeof *m);
    m->builtin = i + 1;
    m->fid = FORMS[i].fid;
    m->name_id = DATA[i].name_id;
    m->template = DATA[i].template;
    m->fight = DATA[i].fight;
    m->hp_permille = m->mp_permille = 1000;
    m->signatures = 1;
    snprintf(m->name, sizeof m->name, "%s", DATA[i].name);
    snprintf(m->uid, sizeof m->uid, "%s", DATA[i].uid);
    m->identity = native_uid_identity(m->uid);
    memcpy(m->stats, DATA[i].stats, sizeof m->stats);
    memcpy(m->resists, DATA[i].resists, sizeof m->resists);
    memcpy(m->status, DATA[i].status, sizeof m->status);
    memcpy(m->learn, DATA[i].learn, sizeof m->learn);
    memcpy(m->known, DATA[i].known, sizeof m->known);
    memcpy(m->needs, DATA[i].needs[0], sizeof m->needs);
    memcpy(m->needs2, DATA[i].needs[1], sizeof m->needs2);
    for (k = 0; k < 6; k++) {
        NativeModTech *x = &m->techs[k];

        x->from = DATA[i].techs[k].from, x->mp = DATA[i].techs[k].mp, x->power = DATA[i].techs[k].power;
        x->element_power = DATA[i].techs[k].element_power, x->element = DATA[i].techs[k].element, x->script = DATA[i].techs[k].script;
        snprintf(x->name, sizeof x->name, "%s", DATA[i].techs[k].name);
        for (l = 0; l < 5; l++) {
            snprintf(x->help[l], sizeof x->help[l], "%s", HELP[DATA[i].techs[k].help][l]);
        }
    }
}

/* Both as built-in mods, once the folders' are loaded and before the tables are made (main.c); AncientGreymon is learnt with
   Agunimon, whose entry the loader gave */
void native_dnaforms_register(void) {
    NativeMod m;
    int slot;

    native_dnaforms_mod(0, &m);
    slot = native_mods_append(&m);
    native_dnaforms_mod(1, &m);
    m.needs[0] = slot + 1;
    native_mods_append(&m);
}

/* Is built-in mod BUILTIN (1 or 2) there to be learnt: its option on and its model made */
int native_dnaforms_on(int builtin) {
    return (builtin == 1 ? g_agunimon : g_ancientgreymon) && s_made[builtin - 1].file != NULL;
}

/* the portrait's views in REC: camPos, camRef and camProj 6 and 7 of the game's FighterInfo */
static void portrait_views(uint8_t *rec, const int16_t view[2][7]) {
    int i;

    for (i = 0; i < 2; i++) { /* little-endian s16, as the file's */
        memcpy(rec + 0x1A + 6 * (6 + i), view[i], 6);
        memcpy(rec + 0x62 + 6 * (6 + i), view[i] + 3, 6);
        memcpy(rec + 0xAA + 2 * (6 + i), view[i] + 6, 2);
    }
}

/* Form I's file and record from the fighters' file F */
static void build(int i, const uint8_t *f, long size) {
    const Form *form = &FORMS[i];
    Rig *r = native_must(calloc(4, sizeof *r), "a model's rigs"), *own = &r[0], *donor = &r[1], *scripts = &r[2], *partner = &r[3];
    int sub[4][3], words, c;
    long cam = dnaforms_record_of(f, size, form->cameras), at = dnaforms_record_of(f, size, form->model);
    int16_t sig[1024];
    uint32_t end;

    if (cam && at && dnaforms_rig_of(own, f, size, form->model, sub[0]) && dnaforms_rig_of(donor, f, size, form->motions, sub[1]) &&
        dnaforms_rig_of(scripts, f, size, form->scripts, sub[2]) && dnaforms_rig_of(partner, f, size, form->partner, sub[3]) &&
        (words = dnaforms_signature(dnaforms_script(partner->subs[sub[3][2]], DNA_SCRIPT), sig, 1024)) > 0) {
        Blob *out = native_must(calloc(own->nb, sizeof *out), "a model's entries");

        memcpy(out, own->subs, own->nb * sizeof *out);
        dnaforms_retarget(form, own, donor, out);
        out[sub[0][1]] = dnaforms_motion_table(donor->subs[sub[1][1]], scripts->subs[sub[2][1]], own->subs[sub[0][1]]);
        out[sub[0][2]] = dnaforms_archive(scripts->subs[sub[2][2]], sig, words);
        s_made[i].file = model_join(out, own->nb, &s_made[i].size);
        memcpy(s_made[i].rec, f + at, sizeof s_made[i].rec);
        for (c = 0; c < MODEL_CAM_FILLS; c++) { /* the views the DNA forms have at 0 */
            memcpy(s_made[i].rec + MODEL_CAM_FILL[c][0], f + cam + MODEL_CAM_FILL[c][0], MODEL_CAM_FILL[c][1] - MODEL_CAM_FILL[c][0]);
        }
        portrait_views(s_made[i].rec, form->portrait);
        for (c = 0; c < 3; c++) {
            wr32(s_made[i].rec + 4 * c, (uint32_t)form->fid << 16 | sub[0][c]);
        }
        s_made[i].kind = f[model_find_key(f, size, form->model, &end) + 3];
        free(out); /* ponytail: the made entries leak once, at start */
    }
    if (s_made[i].file == NULL) {
        LOG("%s: its model can't be made from the disc's files", DATA[i].name);
    }
    for (c = 0; c < 4; c++) {
        dnaforms_rig_free(&r[c]);
    }
    free(r);
}

/* The fighters' file F with the record of built-in mod M (bladegaru.c adds it with the mods'), its model made now; NULL when it can't */
uint8_t *native_dnaforms_record(const uint8_t *game, long game_size, const uint8_t *f, long size, long *out_size, const NativeMod *m) {
    int i = m->builtin - 1;
    uint8_t rec[sizeof s_made[0].rec];

    if (s_made[i].file == NULL) {
        build(i, game, game_size);
    }
    if (s_made[i].file == NULL) {
        return NULL;
    }
    /* its face's place is the game's file's: F has the keys of the records added before, 4 bytes each */
    memcpy(rec, s_made[i].rec, sizeof rec);
    wr32(rec + 12, rd32(rec + 12) + rd32(f + 8) - rd32(game + 8));
    return model_insert_record(f, size, out_size, m->id, rec, s_made[i].kind);
}

const uint8_t *native_dnaforms_file(int fid, long *size) {
    int i;

    for (i = 0; i < ALL_FORMS; i++) {
        if (FORMS[i].fid == fid && s_made[i].file != NULL) {
            *size = s_made[i].size;
            return s_made[i].file;
        }
    }
    return NULL;
}

/* --- the floor --- */

/* How far the lowest point of the posed body is under the floor (the lowest one of its idle), in model FID's units: POSE its bones'
   positions, rotations and scales (node 0 is the model's first bone past the control block) */
int native_dnaforms_depth(int fid, const int (*pose)[3][3], int count) {
    static Rig rig[ALL_FORMS];
    static double floor_y[ALL_FORMS];
    static int ready[ALL_FORMS];
    Mat w[NODES];
    double at[NODES][3], low = -1e9, idle_low = -1e9;
    int i = fid == FORMS[0].fid ? 0 : 1, n, v, k, rest, a[3], p[3], s[3];

    if (s_made[i].file == NULL) {
        return 0;
    }
    if (!ready[i]) {
        uint8_t *copy = native_must(malloc(s_made[i].size), "a model's rig");
        int sub = (int)(rd32(s_made[i].rec) & 0xFFFF);

        memcpy(copy, s_made[i].file, s_made[i].size);
        ready[i] = dnaforms_rig_read(&rig[i], copy, s_made[i].size, sub) ? 1 : -1;
    }
    if (ready[i] < 0 || count != rig[i].n) {
        return 0;
    }
    for (rest = ready[i] == 1; rest >= 0; rest--) { /* the idle once, for the floor; then the pose */
        for (n = 0; n < rig[i].n; n++) {
            const Rig *r = &rig[i];
            int par = r->parent[n];
            double deep[3];
            Mat m;

            if (rest) {
                model_sample(&r->keys[n][0], REF_T, p), model_sample(&r->keys[n][1], REF_T, a), model_sample(&r->keys[n][2], REF_T, s);
            } else {
                memcpy(p, pose[n][0], sizeof p), memcpy(a, pose[n][1], sizeof a), memcpy(s, pose[n][2], sizeof s);
            }
            m = rotation(a);
            for (v = 0; v < 3; v++) {
                for (k = 0; k < 3; k++) {
                    m.m[v][k] *= s[k] / 4096.0;
                }
            }
            w[n] = par < 0 ? m : mul(w[par], m);
            origin(par < 0 ? NULL : at[par], par < 0 ? NULL : &w[par], p, at[n]);
            /* the effects, the hidden and what trails don't stand on it: a tail's tip would take the feet off the floor */
            if (n >= FORMS[i].body || (FORMS[i].loose | FORMS[i].hair) >> n & 1 || s[0] < 2048 || !dnaforms_lowest(r, n, &w[n], deep)) {
                continue;
            }
            if (rest) {
                idle_low = at[n][1] + deep[1] > idle_low ? at[n][1] + deep[1] : idle_low;
            } else {
                low = at[n][1] + deep[1] > low ? at[n][1] + deep[1] : low;
            }
        }
        if (rest) {
            floor_y[i] = idle_low;
            ready[i] = 2;
        }
    }
    return low > floor_y[i] ? (int)(low - floor_y[i]) : 0;
}
