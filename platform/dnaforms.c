/* Agunimon and AncientGreymon as partners' Digimon: the other two DNA forms, whose models (468, 470) have only their idle and the
   DNA's attack. Each gets another Digimon's motions, retargeted node by node, the battle scripts of a partner, and a signature made
   from the DNA's attack; the DNA keeps its models as they are. Everything is made at start from the player's files. They are two
   built-in Digimon mods (digimon_mods.c: entry, techniques, name, save identity).

   Retargeting: a mapped node turns in the world as the donor's does from its idle, over its own idle pose; a node without a match
   follows its parent. The timeline is the donor's, with the form's own attack moved past it */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "../include/native.h"
#include "model_file.h"

#define NODES 48
#define LEGS 4
#define NECK_MOST 0.45 /* radians */
#define TRAIL_SPEED 0.1 /* radians a tick */
#define TRAIL_RISE 0.5  /* and how far over the level the floor can turn it */
#define TRAIL_POINTS 512
#define REF_T 10    /* the models' pose of reference: their idle's start */
#define OWN_FROM 135 /* the form's own keys from here on: its attack and entrance */
#define MOTION_END 32767 /* a motion table's: the start of the segment that closes a motion */
#define SHIFT 2000   /* how far they move, past the donor's timeline */
#define TURN (6.283185307179586 / 4096)
#define SCRIPTS 18
#define SIGNATURE 11
#define DNA_SCRIPT 12
#define ALL_FORMS 2

typedef struct {
    int model, motions, scripts, cameras, partner; /* model ids: the DNA form, whose moves, scripts, views and DNA attack */
    int fid;                                       /* the file made for it, one the game doesn't use */
    int body;                                      /* the nodes before the attack's effects */
    int16_t portrait[2][7]; /* the portrait's views, idle and tired: eye, target, projection (the record's cameras 6 and 7) */
    uint64_t neck;  /* the nodes that turn less than the donor's, whose neck is longer: the head would go into the chest */
    uint64_t loose; /* the nodes that trail (hair, tail, wings): turned up where they'd go into the floor */
    uint64_t hair;  /* the nodes that may sink into the floor, as a mane does lying down: they don't hold the body up */
    signed char map[NODES]; /* its node -> the donor's, -1: none */
    signed char legs[LEGS][4]; /* each leg's nodes: thigh, shin, ankle, foot (0: no leg) */
    signed char arms[2][3];    /* each arm's: upper arm, forearm, hand (0: none) */
    signed char lock, back;    /* a long lock of hair (0: none) and the chest whose back it can't go through */
} Form;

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

static uint32_t rd32(const uint8_t *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

static int s16(const uint8_t *p) {
    return (int16_t)(p[0] | p[1] << 8);
}

/* --- the built-in mods --- */

static const struct {
    const char *name, *uid;
    int name_id; /* the game's own for its DNA form: its name in every language, and with it its portrait, attribute and element */
    int template, stats[5], resists[7], status[5], learn[6], known[5];
    struct {
        const char *name;
        int from, mp, power, element_power, element, script, help;
    } techs[6];
    int needs[2][4];
} DATA[ALL_FORMS] = {
    {"Agunimon",
     "port/agunimon", 53,
     21, /* GrapLeomon's growth */
     {55, 30, 35, 25, 55},
     {80, 20, 40, 40, 40, 40, 40},
     {20, 30, 20, 30, 20},
     {5, 15, 25, 40, 55, 70},
     {20, 35, 50, 70, 90},
     {{"Flame Ball", 137, 20, 100, 16, 2, 0, 1},
      {"Speed Up", 202, 48, 0, 0, 1, 0, 2},
      {"Burn Slash", 106, 32, 130, 64, 2, 0, 0},
      {"Triple Fire", 141, 25, 50, 16, 2, 0, 1},
      {"Rising Fire", 142, 60, 150, 32, 2, 0, 1},
      {"Pyro Tornado", 106, 55, 340, 64, 2, SIGNATURE, 0}},
     {{9, 40, 15, 40}, {10, 40, 12, 40}}}, /* the DNA's pairs: Dinohumon and Kyubimon, Hookmon and Greymon */
    {"AncientGreymon",
     "port/ancientgreymon", 55,
     35, /* WarGreymon's growth */
     {75, 65, 60, 35, 20},
     {99, 20, 30, 40, 40, 40, 50},
     {40, 40, 30, 30, 40},
     {10, 20, 30, 45, 60, 75},
     {25, 40, 55, 75, 95},
     {{"Flame Lance", 138, 48, 300, 32, 2, 0, 1},
      {"Soul Charge", 209, 19, 0, 0, 1, 0, 2},
      {"Giga Fire", 143, 90, 250, 48, 2, 0, 1},
      {"Flame Breath", 139, 72, 500, 48, 2, 0, 1},
      {"Flame Sphere", 140, 180, 700, 64, 2, 0, 1},
      {"Omega Burst", 139, 90, 550, 64, 2, SIGNATURE, 1}},
     {{0, 40, 23, 40}, {0, 0, 0, 0}}}, /* Agunimon (its entry is the mods' to give) and MetalGreymon */
};

static const char *const HELP[3][5] = {
    {"Fire. Physical attack.", "Feu. Attaque physique.", "Fuoco. Attacco fisico.", "Feuer. Angriff.", "Fuego. Ataque fisico."},
    {"Fire. Magic attack.", "Feu. Attaque magique.", "Fuoco. Attacco magico.", "Feuer. Magieattacke.", "Fuego. Ataque magico."},
    {"Raises a stat.", "Renforce une stat.", "Aumenta una statistica.", "Verbessert einen Wert.", "Sube una estadistica."},
};

/* Built-in mod I into M (its places in the tables are the loader's to give) */
static void native_dnaforms_mod(int i, NativeMod *m) {
    int k, l;

    memset(m, 0, sizeof *m);
    m->builtin = i + 1;
    m->fid = FORMS[i].fid;
    m->name_id = DATA[i].name_id;
    m->template = DATA[i].template;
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

/* --- the models' rigs --- */

typedef struct {
    Blob *subs;
    uint8_t *f;
    int nb, n, parent[NODES], track[NODES], geo[NODES];
    Keys keys[NODES][4];
} Rig;

/* the 3 (fid, entry) of MODEL's record in the fighters' file F (a partner's or an enemy's): its offset, or 0 */
static long record_of(const uint8_t *f, long size, int model) {
    uint32_t o2, o3, end;
    long k, at;

    if (size < 16) {
        return 0;
    }
    o2 = rd32(f + 8), o3 = rd32(f + 12);
    k = model_find_key(f, size, model, &end);
    if (k < 0) {
        return 0;
    }
    at = f[k + 3] < 0x3A ? (long)o2 + f[k + 2] * 196 : (long)o3 + f[k + 2] * 72;
    return at + 16 <= size ? at : 0;
}

static void rig_free(Rig *r) {
    int n;

    for (n = 0; n < NODES; n++) {
        model_free_keys(r->keys[n]);
    }
    free(r->subs);
    free(r->f);
}

/* the rig in the file F (taken: freed with it) whose skeleton is entry SKEL; 0 when it isn't one */
static int rig_read(Rig *r, uint8_t *f, long size, int skel) {
    int n, trk;

    memset(r, 0, sizeof *r);
    r->f = f;
    r->nb = f != NULL ? model_split(f, size, &r->subs) : -1;
    if (r->nb <= skel || r->subs[skel].n < 8) {
        return 0;
    }
    r->n = (int)rd32(r->subs[skel].p + 4);
    if (r->n < 1 || r->n > NODES) {
        return 0;
    }
    for (n = 0; n < r->n; n++) {
        r->parent[n] = model_skeleton(r->subs[skel], n, 0) - 1;
        r->geo[n] = model_skeleton(r->subs[skel], n, 1);
        trk = r->track[n] = model_skeleton(r->subs[skel], n, 2);
        if (r->parent[n] >= n || r->geo[n] < 0 || r->geo[n] >= r->nb || trk <= 0 || trk >= r->nb) {
            return 0;
        }
        if (!model_parse_track(r->subs[trk], r->keys[n]) || !r->keys[n][1].n || !r->keys[n][2].n) {
            int k;

            model_free_keys(r->keys[n]);
            memset(r->keys[n], 0, sizeof r->keys[n]);
            for (k = 0; k < 3; k++) { /* no track: at its parent */
                int v = k == 2 ? 4096 : 0;

                model_push(&r->keys[n][k], v, v, v, 0);
            }
        }
    }
    return 1;
}

/* MODEL's rig and, in SUB, its record's three entry numbers */
static int rig_of(Rig *r, const uint8_t *fighters, long size, int model, int sub[3]) {
    long at = record_of(fighters, size, model), n;
    uint8_t *f;
    int i, fid;

    memset(r, 0, sizeof *r);
    if (at == 0) {
        return 0;
    }
    fid = (int)(rd32(fighters + at) >> 16);
    for (i = 0; i < 3; i++) {
        sub[i] = (int)(rd32(fighters + at + 4 * i) & 0xFFFF);
    }
    n = native_read_raw(fid, &f);
    return rig_read(r, f, n, sub[0]) && sub[1] < r->nb && sub[2] < r->nb;
}

typedef struct {
    double m[3][3];
} Mat;

static Mat mul(Mat a, Mat b) {
    Mat o;
    int i, j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            o.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        }
    }
    return o;
}

static Mat transposed(Mat a) {
    Mat o;
    int i, j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            o.m[i][j] = a.m[j][i];
        }
    }
    return o;
}

static Mat rotation(const int r[3]) { /* Rz * Ry * Rx */
    double cx = cos(r[0] * TURN), sx = sin(r[0] * TURN), cy = cos(r[1] * TURN), sy = sin(r[1] * TURN), cz = cos(r[2] * TURN),
           sz = sin(r[2] * TURN);
    Mat o = {{{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx},
              {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx},
              {-sy, cy * sx, cy * cx}}};

    return o;
}

static int wrap_turn(int a) {
    return ((a + 2048) % 4096 + 4096) % 4096 - 2048;
}

/* M's angles, of its two writings the one nearest REF, each within half a turn of it (a blend goes through the angles between) */
static void angles(Mat m, const int ref[3], int out[3]) {
    double y = asin(fmin(fmax(-m.m[2][0], -1), 1)), x, z;
    int a[2][3], i, k, off[2] = {0, 0};

    if (fabs(m.m[2][0]) < 0.9999) {
        x = atan2(m.m[2][1], m.m[2][2]), z = atan2(m.m[1][0], m.m[0][0]);
    } else { /* looking straight up or down: all of it in X */
        x = atan2(-m.m[1][2], m.m[1][1]), z = 0;
    }
    a[0][0] = (int)lround(x / TURN), a[0][1] = (int)lround(y / TURN), a[0][2] = (int)lround(z / TURN);
    a[1][0] = a[0][0] + 2048, a[1][1] = 2048 - a[0][1], a[1][2] = a[0][2] + 2048;
    for (i = 0; i < 2; i++) {
        for (k = 0; k < 3; k++) {
            a[i][k] = ref[k] + wrap_turn(a[i][k] - ref[k]);
            off[i] += abs(a[i][k] - ref[k]);
        }
    }
    memcpy(out, a[off[1] < off[0]], 3 * sizeof(int));
}

/* every node's turn in the world at T */
static void world_turns(const Rig *r, int t, Mat *w) {
    int n, a[3];

    for (n = 0; n < r->n; n++) {
        model_sample(&r->keys[n][1], t, a);
        w[n] = r->parent[n] < 0 ? rotation(a) : mul(w[r->parent[n]], rotation(a));
    }
}

/* the last tick of R's motions */
static int timeline(const Rig *r) {
    int n, k, i, last = REF_T;

    for (n = 0; n < r->n; n++) {
        for (k = 0; k < 2; k++) {
            for (i = 0; i < r->keys[n][k].n; i++) {
                int t = r->keys[n][k].k[i].v[3];

                last = t < MODEL_END && t > last ? t : last;
            }
        }
    }
    return last;
}

/* keys for the values of VALUE (a tick each, 0..LAST), then the form's own keys from OWN_FROM moved, then its rest */
static Keys keyed(int (*value)[3], int last, const Keys *own) {
    uint8_t *keep = native_must(calloc(last + 1, 1), "a motion's keys");
    int *one = native_must(malloc((last + 1) * sizeof(int)), "a motion's keys"), t, k, i, v[3];
    Keys out = {0};

    keep[0] = keep[last] = 1;
    for (k = 0; k < 3; k++) {
        for (t = 0; t <= last; t++) {
            one[t] = value[t][k];
        }
        model_keep_keys(one, keep, 0, last);
    }
    for (t = 0; t <= last; t++) {
        if (keep[t]) {
            model_push(&out, value[t][0], value[t][1], value[t][2], t);
        }
    }
    model_sample(own, OWN_FROM, v);
    model_push(&out, v[0], v[1], v[2], OWN_FROM + SHIFT);
    for (i = 0; i < own->n; i++) {
        if (own->k[i].v[3] > OWN_FROM && own->k[i].v[3] < MODEL_END) {
            model_push(&out, own->k[i].v[0], own->k[i].v[1], own->k[i].v[2], own->k[i].v[3] + SHIFT);
        }
    }
    model_sample(own, REF_T, v);
    model_push(&out, v[0], v[1], v[2], MODEL_END);
    free(one);
    free(keep);
    return out;
}

/* node N's lowest point (y is down) under its turn and size M, from its own origin, in LOW; 0 when it has none */
static int lowest(const Rig *r, int n, const Mat *m, double low[3]) {
    const Blob *geo = &r->subs[r->geo[n]];
    uint32_t from, to, c, count;
    int k, found = 0;

    if (geo->n < 8) {
        return 0;
    }
    from = rd32(geo->p), to = rd32(geo->p + 4);
    if (from >= to || to > geo->n || from + 6 > to) {
        return 0;
    }
    count = (uint32_t)s16(geo->p + from);
    for (c = 0; c < count && from + 6 + 6 * (c + 1) <= to; c++) {
        const uint8_t *q = geo->p + from + 6 + 6 * c;
        double v[3];

        for (k = 0; k < 3; k++) {
            v[k] = m->m[k][0] * s16(q) + m->m[k][1] * s16(q + 2) + m->m[k][2] * s16(q + 4);
        }
        if (!found || v[1] > low[1]) {
            memcpy(low, v, sizeof v), found = 1;
        }
    }
    return found;
}

/* the turn of ANGLE about the axis A */
static Mat about(const double a[3], double angle) {
    double len = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]), x = len > 0 ? a[0] / len : 1, y = len > 0 ? a[1] / len : 0,
           z = len > 0 ? a[2] / len : 0, c = cos(angle), s = sin(angle), k = 1 - c;
    Mat r = {{{c + x * x * k, x * y * k - z * s, x * z * k + y * s},
              {y * x * k + z * s, c + y * y * k, y * z * k - x * s},
              {z * x * k - y * s, z * y * k + x * s, c + z * z * k}}};

    return r;
}

/* a node's origin, from its parent's */
static void origin(const double *parent, const Mat *turn, const int p[3], double at[3]) {
    int k;

    for (k = 0; k < 3; k++) {
        at[k] = parent ? parent[k] + turn->m[k][0] * p[0] + turn->m[k][1] * p[1] + turn->m[k][2] * p[2] : p[k];
    }
}

static double dot(const double a[3], const double b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross(const double a[3], const double b[3], double out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1], out[1] = a[2] * b[0] - a[0] * b[2], out[2] = a[0] * b[1] - a[1] * b[0];
}

static double angle_of(const double a[3], const double b[3]) {
    return acos(fmin(fmax(dot(a, b) / fmax(sqrt(dot(a, a) * dot(b, b)), 1e-9), -1), 1));
}

/* Bends and swings the limb of THIGH and SHIN, whose nodes are at AT with turns W, so that node END's origin gets to TO; END keeps its turn */
static void reach(int up, int down, int end, Mat *w, double at[][3], const double to[3]) {
    double thigh[3], shin[3], want[3], axis[3], now[3], a, b, far, bend;
    Mat turn;
    int k;

    for (k = 0; k < 3; k++) {
        thigh[k] = at[down][k] - at[up][k];
        shin[k] = at[end][k] - at[down][k];
        want[k] = to[k] - at[up][k];
    }
    a = sqrt(dot(thigh, thigh)), b = sqrt(dot(shin, shin));
    if (a < 1 || b < 1) {
        return;
    }
    far = fmin(fmax(sqrt(dot(want, want)), fabs(a - b) + 1), (a + b) * 0.998);
    bend = acos(fmin(fmax((far * far - a * a - b * b) / (2 * a * b), -1), 1)); /* how far the shin is from going on straight */
    cross(thigh, shin, axis);
    turn = about(axis, bend - angle_of(thigh, shin));
    for (k = 0; k < 3; k++) {
        now[k] = thigh[k] + turn.m[k][0] * shin[0] + turn.m[k][1] * shin[1] + turn.m[k][2] * shin[2];
    }
    w[down] = mul(turn, w[down]);
    cross(now, want, axis);
    turn = about(axis, angle_of(now, want));
    w[up] = mul(turn, w[up]), w[down] = mul(turn, w[down]);
}

/* where R's nodes are at T, with the turns W */
static void places(const Rig *r, int t, const Mat *w, double at[][3]) {
    int n, p[3];

    for (n = 0; n < r->n; n++) {
        model_sample(&r->keys[n][0], t, p);
        origin(r->parent[n] < 0 ? NULL : at[r->parent[n]], r->parent[n] < 0 ? NULL : &w[r->parent[n]], p, at[n]);
    }
}

/* the turn M held under NECK_MOST: the same axis, a small angle as it is */
static Mat eased(Mat m) {
    double axis[3] = {m.m[2][1] - m.m[1][2], m.m[0][2] - m.m[2][0], m.m[1][0] - m.m[0][1]};
    double angle = acos(fmin(fmax((m.m[0][0] + m.m[1][1] + m.m[2][2] - 1) / 2, -1), 1));

    return about(axis, NECK_MOST * tanh(angle / NECK_MOST));
}

/* is loose node C part of what trails from loose node N: N or, through loose nodes, under it */
static int trails(const Form *form, const Rig *own, int c, int n) {
    while (c != n && c >= 0 && form->loose >> c & 1) {
        c = own->parent[c];
    }
    return c == n;
}

/* The far half of what trails from node N, in OUT: its points from N's origin, by the nodes' turns W; how many. TIP: their middle */
static int trailing(const Form *form, const Rig *own, int n, Mat *w, const Mat *local, int (*pos)[3], double out[][3], double tip[3]) {
    double at[NODES][3], far = 0;
    int c, v, k, count = 0, kept = 0;

    at[n][0] = at[n][1] = at[n][2] = 0;
    for (c = n; c < own->n; c++) {
        const Blob *geo = &own->subs[own->geo[c]];
        double low[3];

        if (!trails(form, own, c, n)) {
            continue;
        }
        if (c != n) {
            origin(at[own->parent[c]], &w[own->parent[c]], pos[c], at[c]);
            if (form->map[c] < 0) {
                w[c] = mul(w[own->parent[c]], local[c]);
            }
        }
        if (!lowest(own, c, &w[c], low)) { /* it checks the shape's limits */
            continue;
        }
        for (v = 0; v < s16(geo->p + rd32(geo->p)) && rd32(geo->p) + 6 + 6 * (v + 1) <= geo->n && count < TRAIL_POINTS; v++, count++) {
            const uint8_t *q = geo->p + rd32(geo->p) + 6 + 6 * v;

            for (k = 0; k < 3; k++) {
                out[count][k] = at[c][k] + w[c].m[k][0] * s16(q) + w[c].m[k][1] * s16(q + 2) + w[c].m[k][2] * s16(q + 4);
            }
            far = fmax(far, dot(out[count], out[count]));
        }
    }
    tip[0] = tip[1] = tip[2] = 0;
    for (v = 0; v < count; v++) {
        if (dot(out[v], out[v]) >= far / 4) {
            for (k = 0; k < 3; k++) {
                tip[k] += out[v][k];
                out[kept][k] = out[v][k];
            }
            kept++;
        }
    }
    for (k = 0; k < 3 && kept; k++) {
        tip[k] /= kept;
    }
    return kept;
}

/* the lowest point of DONOR's nodes that move OWN's solid ones (SHOWN), at AT with turns W */
static double solid_lowest(const Form *form, const Rig *own, const Rig *donor, const uint8_t *shown, const Mat *w, double at[][3]) {
    double most = -1e9, low[3];
    int n;

    for (n = 0; n < own->n; n++) {
        int d = form->map[n];

        if (shown[n] && d >= 0 && d < donor->n && lowest(donor, d, &w[d], low)) {
            most = fmax(most, at[d][1] + low[1]);
        }
    }
    return most;
}

/* OUT's tracks: OWN's nodes moved as DONOR's (MAP), its feet as far from the floor as the donor's */
static void retarget(const Form *form, const Rig *own, const Rig *donor, Blob *out) {
    int last = timeline(donor), n, t, k, (*pos)[NODES][3], (*turn)[NODES][3];
    Mat own_ref[NODES], donor_ref[NODES], local_ref[NODES], now[NODES], w[NODES];
    int ref_pos[NODES][3], ref_turn[NODES][3], donor_pos[NODES][3], a[3], root = 0;
    double scale, floor_y = -1e9, at[NODES][3], low[3], donor_floor;
    double donor_at[NODES][3], donor_ref_at[NODES][3], ref_at[NODES][3], sole[LEGS], donor_sole[LEGS], reach_of[LEGS], rest_leg[LEGS][3];
    double up[NODES] = {0}, rest_way[NODES][3], points[TRAIL_POINTS][3]; /* how far each trailing node is turned up, where it points at rest */
    uint8_t shown[NODES];
    int legs = 0;

    pos = native_must(calloc(last + 1, sizeof *pos), "a model's motions");
    turn = native_must(calloc(last + 1, sizeof *turn), "a model's motions");
    world_turns(own, REF_T, own_ref);
    world_turns(donor, REF_T, donor_ref);
    for (n = 0; n < own->n; n++) {
        model_sample(&own->keys[n][0], REF_T, ref_pos[n]);
        model_sample(&own->keys[n][1], REF_T, ref_turn[n]);
        local_ref[n] = rotation(ref_turn[n]);
        if (form->map[n] >= 0 && form->map[n] < donor->n) {
            model_sample(&donor->keys[(int)form->map[n]][0], REF_T, donor_pos[n]);
        }
    }
    model_sample(&donor->keys[root][0], REF_T, a);
    scale = a[1] != 0 ? (double)ref_pos[root][1] / a[1] : 1; /* the roots' heights */
    for (n = 0; n < own->n; n++) { /* the floor: the idle's lowest point */
        int p = own->parent[n];

        model_sample(&own->keys[n][2], REF_T, a);
        shown[n] = n < form->body && a[0] >= 2048;
        origin(p < 0 ? NULL : at[p], p < 0 ? NULL : &own_ref[p], ref_pos[n], at[n]);
        shown[n] = shown[n] && !((form->loose | form->hair) >> n & 1); /* what stands on the floor */
        if (shown[n] && lowest(own, n, &own_ref[n], low) && at[n][1] + low[1] > floor_y) {
            floor_y = at[n][1] + low[1];
        }
    }
    memcpy(ref_at, at, sizeof ref_at);
    places(donor, REF_T, donor_ref, donor_ref_at);
    donor_floor = solid_lowest(form, own, donor, shown, donor_ref, donor_ref_at);
    for (; legs < LEGS && form->legs[legs][3] > 0; legs++) { /* the feet's lowest points */
        int foot = form->legs[legs][3], d = form->map[foot], hip = form->legs[legs][0], dh = form->map[hip];
        double leg[3], donor_leg[3];

        for (k = 0; k < 3; k++) {
            leg[k] = ref_at[foot][k] - ref_at[hip][k], donor_leg[k] = donor_ref_at[d][k] - donor_ref_at[dh][k];
        }
        reach_of[legs] = sqrt(dot(leg, leg) / fmax(dot(donor_leg, donor_leg), 1));
        for (k = 0; k < 3; k++) {
            rest_leg[legs][k] = leg[k] - donor_leg[k] * reach_of[legs];
        }
        sole[legs] = ref_at[foot][1] + (lowest(own, foot, &own_ref[foot], low) ? low[1] : 0);
        donor_sole[legs] = donor_ref_at[d][1] + (lowest(donor, d, &donor_ref[d], low) ? low[1] : 0);
    }
    for (t = 0; t <= last; t++) {
        double to[LEGS][3], off[3] = {0}, deep = -1e9;

        world_turns(donor, t, now);
        places(donor, t, now, donor_at);
        for (n = 0; n < own->n; n++) {
            int d = form->map[n] < donor->n ? form->map[n] : -1, p = own->parent[n];

            if (d < 0) {
                w[n] = p < 0 ? local_ref[n] : mul(w[p], local_ref[n]);
                memcpy(pos[t][n], ref_pos[n], sizeof a);
            } else {
                Mat moved = mul(now[d], transposed(donor_ref[d]));

                int p = own->parent[n];

                w[n] = mul(form->neck >> n & 1 ? eased(moved) : moved, own_ref[n]);
                if (p >= 0 && form->neck >> p & 1 && !(form->neck >> n & 1)) { /* the jaw, from its head as the donor's from its own */
                    Mat head = mul(now[(int)form->map[p]], transposed(donor_ref[(int)form->map[p]]));

                    w[n] = mul(mul(mul(w[p], transposed(own_ref[p])), mul(transposed(head), moved)), own_ref[n]);
                }
                model_sample(&donor->keys[d][0], t, a);
                for (k = 0; k < 3; k++) {
                    pos[t][n][k] = ref_pos[n][k] + (int)lround((a[k] - donor_pos[n][k]) * scale);
                }
            }
            origin(p < 0 ? NULL : at[p], p < 0 ? NULL : &w[p], pos[t][n], at[n]);
        }
        for (n = 0; n < legs; n++) { /* where the donor's feet put these: over the floor as much, moved as much */
            int foot = form->legs[n][3], d = form->map[foot], hip = form->legs[n][0], dh = form->map[hip];
            double donor_low = donor_at[d][1] + (lowest(donor, d, &now[d], low) ? low[1] : 0);

            for (k = 0; k < 3; k++) {
                to[n][k] = ref_at[foot][k] + (donor_at[d][k] - donor_ref_at[d][k]) * scale;
            }
            to[n][1] = sole[n] + fmin(donor_low - donor_sole[n], 0) * scale - (lowest(own, foot, &w[foot], low) ? low[1] : 0);
            for (k = 0; k < 3; k++) { /* on two legs, the hip from the foot as the donor's, its leg as stretched or bent; on four, the feet's mean */
                off[k] += (legs == 2 ? to[n][k] - (donor_at[d][k] - donor_at[dh][k]) * reach_of[n] - rest_leg[n][k] - at[hip][k]
                                     : to[n][k] - at[foot][k]) / legs;
            }
        }
        for (n = 0; n < own->n; n++) { /* what of the body has no leg to keep it up isn't in the floor: lying down, it's on it */
            int limb = 0;

            for (k = 0; k < LEGS * 3; k++) {
                limb |= form->legs[k / 3][3] > 0 && form->legs[k / 3][1 + k % 3] == n;
            }
            for (k = 0; k < 2; k++) {
                limb |= form->arms[k][2] > 0 && (form->arms[k][1] == n || form->arms[k][2] == n);
            }
            if (shown[n] && !limb && lowest(own, n, &w[n], low)) {
                deep = fmax(deep, at[n][1] + off[1] + low[1]);
            }
        }
        off[1] -= fmax(deep - floor_y, 0);
        deep = -1e9;
        for (n = 0; n < own->n; n++) { /* the body where its own legs leave it, then each leg to its foot's place */
            for (k = 0; k < 3; k++) {
                at[n][k] += off[k];
                pos[t][n][k] += own->parent[n] < 0 && n < form->body ? (int)lround(off[k]) : 0;
            }
        }
        for (n = 0; n < legs; n++) {
            const signed char *leg = form->legs[n];
            double none[3] = {0}, from[3];

            /* the ankle as the foot, as at rest: with the shin, its heel would go into the floor */
            w[(int)leg[2]] = mul(mul(w[(int)leg[3]], transposed(own_ref[(int)leg[3]])), own_ref[(int)leg[2]]);
            origin(none, &w[(int)leg[2]], pos[t][(int)leg[3]], from);
            for (k = 0; k < 3; k++) {
                from[k] = to[n][k] - from[k];
            }
            reach(leg[0], leg[1], leg[2], w, at, from);
        }
        for (n = 0; n < 2 && form->arms[n][2] > 0; n++) { /* a hand on the floor (kneeling) isn't in it */
            int hand = form->arms[n][2];
            double high[3];

            if (lowest(own, hand, &w[hand], low) && at[hand][1] + low[1] > floor_y) {
                memcpy(high, at[hand], sizeof high);
                high[1] = floor_y - low[1];
                reach(form->arms[n][0], form->arms[n][1], hand, w, at, high);
            }
        }
        for (n = 0; n < own->n; n++) {
            int p = own->parent[n];

            origin(p < 0 ? NULL : at[p], p < 0 ? NULL : &w[p], pos[t][n], at[n]);
            if (shown[n] && lowest(own, n, &w[n], low)) {
                deep = fmax(deep, at[n][1] + low[1]);
            }
        }
        /* the whole body over the floor as much as the donor's, whatever it lies on, and never under it */
        deep = floor_y + fmin(solid_lowest(form, own, donor, shown, now, donor_at) - donor_floor, 0) * scale - deep;
        for (n = 0; n < own->n; n++) {
            at[n][1] += deep;
            pos[t][n][1] += own->parent[n] < 0 && n < form->body ? (int)lround(deep) : 0;
        }
        for (n = 0; n < own->n; n++) { /* then what trails, and the angles that make those turns */
            int p = own->parent[n];
            double way[3], tip[3];

            if (p >= 0) { /* a turned parent carries it */
                origin(at[p], &w[p], pos[t][n], at[n]);
                if (form->map[n] < 0) {
                    w[n] = mul(w[p], local_ref[n]);
                }
            }
            if (n == form->lock && n > 0) {
                double fall[3], behind[3], axis[3], rest_fall[3], rest_behind[3], short_of;

                trailing(form, own, n, own_ref, local_ref, ref_pos, points, tip);
                for (k = 0; k < 3; k++) { /* how far behind the straight down it hangs, in the chest's sight: at rest, and now */
                    rest_fall[k] = own_ref[(int)form->back].m[k][1], rest_behind[k] = own_ref[(int)form->back].m[k][2];
                    fall[k] = w[(int)form->back].m[k][1], behind[k] = w[(int)form->back].m[k][2];
                }
                short_of = atan2(dot(tip, rest_behind), dot(tip, rest_fall));
                trailing(form, own, n, w, local_ref, pos[t], points, tip);
                short_of -= atan2(dot(tip, behind), dot(tip, fall));
                if (short_of > 0) {
                    cross(fall, behind, axis);
                    w[n] = mul(about(axis, short_of), w[n]);
                }
            }
            if (form->loose >> n & 1 && !(p >= 0 && form->loose >> p & 1)) { /* all that trails from here as one: joint by joint it would fold */
                int count = trailing(form, own, n, w, local_ref, pos[t], points, tip), c, v;
                double axis[3], level, over, most;

                for (k = 0; k < 3; k++) { /* its rest's way in part: hanging straight down it has none, and would spin */
                    way[k] = tip[k] + (t ? rest_way[n][k] : tip[k]) / 2;
                    rest_way[n][k] = t ? rest_way[n][k] : tip[k];
                }
                level = hypot(way[0], way[2]);
                axis[0] = level > 1 ? way[2] : 1, axis[1] = 0, axis[2] = level > 1 ? -way[0] : 0;
                most = atan2(tip[1], hypot(tip[0], tip[2])) + TRAIL_RISE; /* y is down: how far it can turn up */
                for (over = 0; over < most; over += 0.01) { /* to the first turn that has its far half on the floor or over it */
                    Mat m = about(axis, over);

                    for (v = 0; v < count && at[n][1] + dot(m.m[1], points[v]) <= floor_y + 1; v++) {
                    }
                    if (v == count) {
                        break;
                    }
                }
                up[n] = t == 0 ? over : fmin(fmax(over, up[n] - TRAIL_SPEED), up[n] + TRAIL_SPEED); /* no leap from one tick to the next */
                for (c = n; c < own->n; c++) {
                    if (trails(form, own, c, n)) {
                        w[c] = mul(about(axis, up[n]), w[c]);
                    }
                }
            }
            if (form->map[n] < 0 && !(form->loose >> n & 1)) {
                memcpy(turn[t][n], ref_turn[n], sizeof a);
            } else {
                angles(p < 0 ? w[n] : mul(transposed(w[p]), w[n]), ref_turn[n], turn[t][n]);
            }
        }
    }
    for (n = 0; n < own->n; n++) {
        int (*value)[3] = native_must(malloc((last + 1) * sizeof *value), "a node's motions");
        Keys made[4];

        for (k = 0; k < 2; k++) {
            for (t = 0; t <= last; t++) {
                memcpy(value[t], k ? turn[t][n] : pos[t][n], sizeof *value);
            }
            made[k] = keyed(value, last, &own->keys[n][k]);
        }
        model_sample(&own->keys[n][2], REF_T, a); /* its size: the idle's (the effects stay hidden until the attack) */
        for (t = 0; t <= last; t++) {
            memcpy(value[t], a, sizeof *value);
        }
        made[2] = keyed(value, last, &own->keys[n][2]);
        made[3] = own->keys[n][3];
        out[own->track[n]] = model_build_track(made);
        for (k = 0; k < 3; k++) {
            free(made[k].k);
        }
        free(value);
    }
    free(pos);
    free(turn);
}

/* a motion table: u32 offsets by motion (0: none), each motion's segments {start, ticks, from, to} to a start of MOTION_END */
static int segments(Blob table, int motion) {
    uint32_t n = table.n >= 4 ? rd32(table.p) / 4 : 0, at = (uint32_t)motion < n ? rd32(table.p + 4 * motion) : 0, to;

    for (to = at; at != 0 && to + 8 <= table.n; to += 8) {
        if (s16(table.p + to) == MOTION_END) {
            return (int)(to + 8 - at);
        }
    }
    return 0;
}

/* DONOR's motion table; the motions SCRIPTS' has and it lacks played by the nearest of its own; 56-58, the attack's, OWN's */
static Blob motion_table(Blob donor, Blob scripts, Blob own) {
    uint32_t n = donor.n >= 4 ? rd32(donor.p) / 4 : 0, at;
    Blob out;
    int m, i, len;

    out.p = native_must(calloc(1, donor.n + 3 * 64 + own.n), "a model's motion table");
    memcpy(out.p, donor.p, donor.n);
    at = donor.n;
    for (m = 0; m < (int)n && m < 56; m++) {
        int like = m >= 20 && m <= 36 && (m - 14) % 6 < 5 ? 14 + (m - 14) % 6 : m == 5 ? 4 : m == 13 ? 12 : m == 44 ? 39 : 0;

        if (!segments(donor, m) && segments(scripts, m) && segments(donor, like)) {
            wr32(out.p + 4 * m, rd32(out.p + 4 * like));
        }
    }
    for (m = 56; m < (int)n && m < 59; m++) {
        len = segments(own, m);
        wr32(out.p + 4 * m, len ? at : 0);
        if (len) {
            memcpy(out.p + at, own.p + rd32(own.p + 4 * m), len);
            for (i = 0; i + 8 <= len; i += 8) {
                if (s16(out.p + at + i) != MOTION_END && s16(out.p + at + i + 4) > 0) { /* a piece of the tracks, not a pause, a loop or the end */
                    int from = s16(out.p + at + i + 4) + SHIFT, to = s16(out.p + at + i + 6) + SHIFT;

                    out.p[at + i + 4] = (uint8_t)from, out.p[at + i + 5] = (uint8_t)(from >> 8);
                    out.p[at + i + 6] = (uint8_t)to, out.p[at + i + 7] = (uint8_t)(to >> 8);
                }
            }
            at += len;
        }
    }
    out.n = (at + 3) & ~3u;
    return out;
}

/* script K of the archive A */
static Blob script(Blob a, int k) {
    Blob out = {NULL, 0};
    uint32_t from, to;

    if (a.n >= 4 * SCRIPTS && rd32(a.p) >= 4 * SCRIPTS) {
        from = rd32(a.p + 4 * k), to = k < SCRIPTS - 1 ? rd32(a.p + 4 * (k + 1)) : a.n;
        if (from <= to && to <= a.n) {
            out.p = a.p + from, out.n = to - from;
        }
    }
    return out;
}

/* The signature, from a partner's DNA script DNA: its preloads, the signatures' common start (the target hidden, the attacker at
   the origin, sprites 1020 and 1009, the dark stage 55), then the DNA form's attack as it is (the form is the script's model 3,
   here the attacker, 0) up to the stage's return, and the common end. Its cameras are the DNA's */
static int signature(Blob dna, int16_t *out, int cap) {
    static const int16_t HIDE[] = {3, 1, 1020, 3, 1, 1009, 4, 1, 55, 2, 2, 4, 2, 3, 0, 0, 0, 0, 0};
    static const int16_t START[] = {3, 0, 1020, 0, 0, -1, 11, 10, 3, 0, 1009, 0, 0, 32767, 10, 28, 0, 10, 89, 0, 4, 0, 55, 1, 1, 11, 10};
    static const int16_t END[] = {5, 0, 0, 0, 10, 90, 0, 10, 91, 0, 2, 1, 0, 2, 7, 0, 0, 2, 0, 0, 1, 4, 0, 0, 15, 15, 11, 60, 255};
    const int16_t *v = (const int16_t *)(const void *)dna.p; /* little-endian s16, as the file's */
    int len = (int)(dna.n / 2), i, a = -1, b = -1, cam = -1, n = 0, pre;

    for (i = 0; i + 4 <= len && a < 0; i++) {
        a = v[i] == 2 && v[i + 1] == 0 && v[i + 2] == 3 && v[i + 3] == 56 ? i : -1;
    }
    for (i = a + 4; a >= 0 && i + 3 <= len && b < 0; i++) {
        b = v[i] == 4 && v[i + 1] == 0 && v[i + 2] == 0 ? i : -1;
    }
    for (i = a + 4; a >= 0 && i + 17 <= b && cam < 0; i++) {
        cam = v[i] == 5 && v[i + 1] == 0 && v[i + 2] == 1 ? i : -1;
    }
    for (pre = 0; pre + 3 <= len && (v[pre] == 3 || v[pre] == 4) && v[pre + 1] == 1; pre += 3) {
    }
    if (b < 0 || cam < 0 || pre + (b - a) + (int)(sizeof HIDE + sizeof START + sizeof END) / 2 + 17 > cap) {
        return 0;
    }
    memcpy(out, v, pre * 2), n = pre;
    memcpy(out + n, HIDE, sizeof HIDE), n += sizeof HIDE / 2;
    memcpy(out + n, v + cam, 17 * 2), n += 17;
    memcpy(out + n, START, sizeof START), n += sizeof START / 2;
    for (i = 0; i < b - a; i++, n++) {
        out[n] = v[a + i];
        if (i >= 2 && out[n] == 3 && out[n - 2] == 2 && out[n - 1] >= 0 && out[n - 1] <= 9) {
            out[n] = 0; /* "actor, command, who" */
        }
    }
    memcpy(out + n, END, sizeof END), n += sizeof END / 2;
    return n;
}

/* SCRIPTS' 18, with SIG (WORDS long) as the signature */
static Blob archive(Blob scripts, const int16_t *sig, int words) {
    Blob out, part[SCRIPTS];
    uint32_t at = 4 * SCRIPTS;
    int i;

    out.n = at;
    for (i = 0; i < SCRIPTS; i++) {
        part[i] = script(scripts, i);
        if (i == SIGNATURE) {
            part[i].p = (uint8_t *)sig, part[i].n = 2 * words;
        }
        out.n += (part[i].n + 3) & ~3u;
    }
    out.p = native_must(calloc(1, out.n), "a model's scripts");
    for (i = 0; i < SCRIPTS; i++) {
        wr32(out.p + 4 * i, at);
        if (part[i].n) {
            memcpy(out.p + at, part[i].p, part[i].n);
        }
        at += (part[i].n + 3) & ~3u;
    }
    return out;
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
    long cam = record_of(f, size, form->cameras), at = record_of(f, size, form->model);
    int16_t sig[1024];
    uint32_t end;

    if (cam && at && rig_of(own, f, size, form->model, sub[0]) && rig_of(donor, f, size, form->motions, sub[1]) &&
        rig_of(scripts, f, size, form->scripts, sub[2]) && rig_of(partner, f, size, form->partner, sub[3]) &&
        (words = signature(script(partner->subs[sub[3][2]], DNA_SCRIPT), sig, 1024)) > 0) {
        Blob *out = native_must(calloc(own->nb, sizeof *out), "a model's entries");

        memcpy(out, own->subs, own->nb * sizeof *out);
        retarget(form, own, donor, out);
        out[sub[0][1]] = motion_table(donor->subs[sub[1][1]], scripts->subs[sub[2][1]], own->subs[sub[0][1]]);
        out[sub[0][2]] = archive(scripts->subs[sub[2][2]], sig, words);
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
        rig_free(&r[c]);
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
        ready[i] = rig_read(&rig[i], copy, s_made[i].size, sub) ? 1 : -1;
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
            if (n >= FORMS[i].body || (FORMS[i].loose | FORMS[i].hair) >> n & 1 || s[0] < 2048 || !lowest(r, n, &w[n], deep)) {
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
