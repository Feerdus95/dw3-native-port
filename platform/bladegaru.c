/* BladeGarurumon as a partner's Digimon (the 45th: patches/src/main/game,
   stfgtrep): the DNA form, whose model (M469GARM) has no animations of its
   own, gets MetalGarurumon's (M196MGAR), retargeted node by node, and its
   signature Solar Laser: a model 471 of its own, with a record of its own in
   the fighters' file. Both are made at start from the player's files; the
   DNA keeps its 469 as it is.

   Retargeting (kb: battle_models): MetalGarurumon's rotation tracks on the
   nodes that match (both skeletons rest at rotation 0), BladeGarurumon's
   translations (its bones' lengths), the roots with MetalGarurumon's moves
   scaled by height; nodes without a match hold their rest pose. The timeline
   keeps BladeGarurumon's idle (to t 110), then MetalGarurumon's, plus the
   DNA's attack (t 230-469) moved past it to replace the signature's moves. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "../include/native.h"
#include "model_file.h"

#define FIGHTERS_FILE NATIVE_FIGHTERS_FILE
#define NEW_FID NATIVE_BLADEGARURUMON_FILE /* the Japanese MSAMTMAP, which the European game never reads */
#define NEW_MODEL 471
#define OLD_MODEL 469 /* BladeGarurumon's DNA form */
#define MG_MODEL 196  /* MetalGarurumon */
#define RECORD 196    /* a partner's FighterInfo, in bytes */
#define BG_SKEL 73
#define BG_ANIM 36
#define MG_SKEL 51
#define MG_ANIM 39
#define END 30000
#define IDLE_END 110 /* BladeGarurumon's idle, kept: motion 0, t 10-109 */
#define REF_T 10     /* both models' pose of reference: their idle's start */
#define ATK_FROM 230 /* the DNA's attack (motion 56), its nodes 29-34 the beam and blades */
#define ATK_TO 469
#define ATK_SHIFT 2000

static int s_launch_ready;

int native_bladegarurumon_launch_ready(void) {
    return s_launch_ready;
}

/* BladeGarurumon's node -> MetalGarurumon's, by shape and side */
static const int NODE_MAP[][2] = {{0, 0},   {2, 7},   {3, 8},   {4, 9},   {6, 1},   {7, 2},   {8, 3},
                                  {11, 4},  {12, 5},  {13, 6},  {16, 10}, {17, 14}, {18, 15}, {19, 16},
                                  {22, 11}, {23, 12}, {24, 13}, {27, 17}, {28, 18}};
/* the start of the motions' segments (sub 0): MetalGarurumon's signature's, the DNA attack's */
static const int16_t MG_SIG_SEGS[8] = {0, 10, 0, 0, 10, 51, 1450, 1500};
static const int16_t BG_ATK_SEGS[8] = {0, 15, 0, 0, 15, 50, 230, 279};
/* the record's cameras the DNA forms have at 0 (6, 7, 10, 11: the portrait,
   the views out of battle), in bytes: MetalGarurumon's, whose others match */
const int MODEL_CAM_FILL[MODEL_CAM_FILLS][2] = {{62, 74}, {86, 98}, {136, 146}, {158, 170}, {182, 186}, {190, 194}};

/* Action script 11, the signature: Solar Laser. The signatures' common start
   (the attacker close, sprites 1020 and 1009, the dark stage 55), then the
   DNA's attack (Growlmon's script 12: BladeGarurumon's motion 56, its camera
   cuts, sounds and hits). Its cameras are the DNA's, in the stage's
   coordinates: the script puts the attacker at the origin as the DNA does,
   and the common end puts it back. Opcodes (FIGHTSTG's battle scripts): 1
   damage, 2 actor, 3 effect, 4 stage, 5 camera, 7 fade, 10 sound, 11 wait */
#define CAM(ex, ey, ez, ax, ay, az, fov) 5, 0, 1, ex, ey, ez, ax, ay, az, 0, 0, 0, 0, 0, 0, 0, fov
static const int16_t SOLAR_LASER[] = {
    3, 1, 1020, 3, 1, 1009, 3, 1, 2, 3, 1, 65, 3, 1, 17, 4, 1, 55, /* preload */
    2, 2, 4,                                                         /* the target hidden */
    2, 3, 0, 0, 0, 0, 0,                                             /* the attacker at the origin */
    CAM(-2816, 1408, -5824, 448, 1728, -1600, 226),
    3, 0, 1020, 0, 0, -1, 11, 10, 3, 0, 1009, 0, 0, 32767,
    10, 28, 0, 10, 89, 0, 4, 0, 55, 1, 1, 11, 10,
    2, 0, 0, 50, /* motion 50: BladeGarurumon's 56 */
    CAM(-2816, 1408, -5824, 448, 1728, -1600, 226), 11, 50, 10, 15, 0, 11, 5,
    CAM(-3904, 576, 3264, 1344, 1920, -384, 226), 11, 15, 10, 62, 0, 11, 45,
    CAM(-2816, 1408, -5824, 448, 1728, -1600, 226), 11, 30,
    CAM(-3712, 1344, -5184, -192, 1408, -2240, 448), 10, 24, 0, 11, 55,
    CAM(-4480, 1472, -4160, -128, 1472, -1600, 226), 10, 53, 120, 11, 30,
    CAM(3712, 1024, -8192, -1600, 2048, -3520, 226), 11, 30,
    CAM(-4480, 2816, 3136, 448, 1472, -1024, 226), 11, 15,
    7, 0, 15, 11, 15, /* the hit, as the DNA's */
    5, 0, 0, 5, 2, 1, 4, 2, 2, 0, 7, 1, 30, 11, 30,
    3, 0, 2, 0, 0, 32767, 3, 0, 65, 0, 0, 32767, 3, 0, 17, 0, 0, 32767, 10, 99, 0, 1, 0, 11, 20,
    3, 0, 65, 0, 0, 32767, 3, 0, 17, 0, 0, 32767, 10, 64, 0, 11, 60,
    5, 0, 0, 0, 10, 91, 0, 2, 1, 0, 2, 7, 0, 0, 2, 0, 0, 1, 4, 0, 0, 15, 15, 11, 60, 255, /* the common end */
};

static uint32_t rd32(const uint8_t *p) {
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

/* --- a file of subs: u32 offsets, then the subs one after another --- */

int model_split(const uint8_t *b, long size, Blob **out) {
    uint32_t n = size >= 4 ? rd32(b) / 4 : 0, i, from, to;

    *out = native_must(calloc(n ? n : 1, sizeof(Blob)), "a model's entries");
    for (i = 0; i < n; i++) {
        uint32_t k = i + 1;

        from = rd32(b + 4 * i);
        if (from == 0) { /* a null entry */
            continue;
        }
        while (k < n && rd32(b + 4 * k) == 0) {
            k++;
        }
        to = k < n ? rd32(b + 4 * k) : (uint32_t)size;
        if (from > to || to > (uint32_t)size) {
            return -1;
        }
        (*out)[i].p = (uint8_t *)b + from;
        (*out)[i].n = to - from;
    }
    return (int)n;
}

uint8_t *model_join(const Blob *subs, int n, long *size) {
    uint32_t at = 4 * n;
    int i;
    uint8_t *out;

    for (i = 0; i < n; i++) {
        at += subs[i].n;
    }
    out = native_must(malloc(at), "a model file");
    *size = at;
    at = 4 * n;
    for (i = 0; i < n; i++) {
        wr32(out + 4 * i, at);
        memcpy(out + at, subs[i].p, subs[i].n);
        at += subs[i].n;
    }
    return out;
}

/* --- keyframe tracks: 4 sections (translation, rotation, scale, extra) of {x, y, z, t} --- */

void model_push(Keys *s, int x, int y, int z, int t) {
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 16;
        s->k = native_must(realloc(s->k, s->cap * sizeof(Key)), "a motion's keys");
    }
    s->k[s->n].v[0] = x, s->k[s->n].v[1] = y, s->k[s->n].v[2] = z, s->k[s->n].v[3] = t;
    s->n++;
}

int model_parse_track(Blob b, Keys out[4]) {
    uint32_t h[5], p;
    int k;

    memset(out, 0, 4 * sizeof(Keys));
    if (b.n < 16) {
        return 0;
    }
    for (k = 0; k < 4; k++) {
        h[k] = rd32(b.p + 4 * k);
    }
    h[4] = b.n;
    for (k = 0; k < 4; k++) {
        for (p = h[k]; p + 8 <= h[k + 1] && h[k + 1] <= b.n; p += 8) {
            model_push(&out[k], (int16_t)(b.p[p] | b.p[p + 1] << 8), (int16_t)(b.p[p + 2] | b.p[p + 3] << 8),
                 (int16_t)(b.p[p + 4] | b.p[p + 5] << 8), (int16_t)(b.p[p + 6] | b.p[p + 7] << 8));
        }
    }
    return out[0].n > 0;
}

Blob model_build_track(Keys secs[4]) {
    Blob b;
    uint32_t at = 16;
    int k, i, j;

    b.n = 16;
    for (k = 0; k < 4; k++) {
        b.n += 8 * secs[k].n;
    }
    b.p = native_must(malloc(b.n), "a motion track");
    for (k = 0; k < 4; k++) {
        wr32(b.p + 4 * k, at);
        for (i = 0; i < secs[k].n; i++, at += 8) {
            for (j = 0; j < 4; j++) {
                b.p[at + 2 * j] = (uint8_t)secs[k].k[i].v[j];
                b.p[at + 2 * j + 1] = (uint8_t)(secs[k].k[i].v[j] >> 8);
            }
        }
    }
    return b;
}

/* round(a + d * f) as the Python that made the PSX mod: each step a double
   (volatile: x87's longer ones rounded), the half to even */
static int to_int(int a, int d, double f) {
    volatile double prod = d * f, sum = a + prod;

    return (int)nearbyint(sum);
}

/* a section's value at t, between its keys */
void model_sample(const Keys *s, int t, int out[3]) {
    const Key *prev = &s->k[0];
    int i, j;

    for (i = 0; i < s->n; i++) {
        const Key *k = &s->k[i];

        if (k->v[3] == t) {
            memcpy(out, k->v, 3 * sizeof(int));
            return;
        }
        if (k->v[3] > t) {
            volatile double f = (double)(t - prev->v[3]) / (k->v[3] - prev->v[3] > 1 ? k->v[3] - prev->v[3] : 1);

            for (j = 0; j < 3; j++) {
                out[j] = to_int(prev->v[j], k->v[j] - prev->v[j], f);
            }
            return;
        }
        prev = k;
    }
    memcpy(out, s->k[s->n - 1].v, 3 * sizeof(int));
}

/* BladeGarurumon's idle, then MetalGarurumon's keys as a change from its pose of reference */
static Keys splice(const Keys *bg, const Keys *mg, double scale) {
    Keys out = {0};
    int bref[3], mref[3], i;

    model_sample(bg, REF_T, bref);
    model_sample(mg, REF_T, mref);
    for (i = 0; i < bg->n; i++) {
        if (bg->k[i].v[3] < IDLE_END) {
            model_push(&out, bg->k[i].v[0], bg->k[i].v[1], bg->k[i].v[2], bg->k[i].v[3]);
        }
    }
    for (i = 0; i < mg->n; i++) {
        const int *m = mg->k[i].v;

        if (m[3] >= IDLE_END) {
            model_push(&out, to_int(bref[0], m[0] - mref[0], scale), to_int(bref[1], m[1] - mref[1], scale),
                 to_int(bref[2], m[2] - mref[2], scale), m[3]);
        }
    }
    return out;
}

/* a node without a match: its idle, then its pose of reference */
static Keys hold(const Keys *bg) {
    Keys out = {0};
    int ref[3], i;

    model_sample(bg, REF_T, ref);
    for (i = 0; i < bg->n; i++) {
        if (bg->k[i].v[3] < IDLE_END) {
            model_push(&out, bg->k[i].v[0], bg->k[i].v[1], bg->k[i].v[2], bg->k[i].v[3]);
        }
    }
    model_push(&out, ref[0], ref[1], ref[2], IDLE_END);
    model_push(&out, ref[0], ref[1], ref[2], END);
    return out;
}

/* the DNA attack's own keys, moved past the timeline, before its end */
static Keys graft(const Keys *keys, const Keys *orig) {
    Keys out = {0};
    int v[3], i;

    for (i = 0; i < keys->n; i++) {
        if (keys->k[i].v[3] < END) {
            model_push(&out, keys->k[i].v[0], keys->k[i].v[1], keys->k[i].v[2], keys->k[i].v[3]);
        }
    }
    model_sample(orig, ATK_FROM, v);
    model_push(&out, v[0], v[1], v[2], ATK_FROM + ATK_SHIFT);
    for (i = 0; i < orig->n; i++) {
        if (orig->k[i].v[3] > ATK_FROM && orig->k[i].v[3] < ATK_TO) {
            model_push(&out, orig->k[i].v[0], orig->k[i].v[1], orig->k[i].v[2], orig->k[i].v[3] + ATK_SHIFT);
        }
    }
    model_sample(orig, ATK_TO, v);
    model_push(&out, v[0], v[1], v[2], ATK_TO + ATK_SHIFT);
    for (i = 0; i < keys->n; i++) {
        if (keys->k[i].v[3] >= END) {
            model_push(&out, keys->k[i].v[0], keys->k[i].v[1], keys->k[i].v[2], keys->k[i].v[3]);
        }
    }
    return out;
}

/* a skeleton's node: {parent + 1, geometry sub, track sub} */
int model_skeleton(Blob b, uint32_t node, int what) {
    uint32_t i = 2 + 3 * node + what;

    return b.n >= 8 && node < rd32(b.p + 4) && 4 * i + 4 <= b.n ? (int)rd32(b.p + 4 * i) : -1;
}

/* the motion table's 10 segments (4 s16 each) of the motion that starts with head */
static long segments(Blob b, const int16_t head[8]) {
    uint8_t pat[16];
    long at = -1, i;
    int j;

    for (j = 0; j < 8; j++) {
        pat[2 * j] = (uint8_t)head[j], pat[2 * j + 1] = (uint8_t)(head[j] >> 8);
    }
    for (i = 0; i + 80 <= (long)b.n; i += 2) {
        if (memcmp(b.p + i, pat, 16) == 0) {
            if (at >= 0) {
                return -1; /* not one: the files aren't the ones this was made for */
            }
            at = i;
        }
    }
    return at;
}

void model_free_keys(Keys k[4]) {
    int i;

    for (i = 0; i < 4; i++) {
        free(k[i].k);
    }
}

/* --- the paws on the floor --- */

/* MetalGarurumon's turns, added to BladeGarurumon's longer and more bent legs, fold them through the floor: in each tick of
   the retargeted timeline where a lower leg or a paw goes under its lowest point at rest, the leg's three joints are solved
   again (two bones to the ankle, lifted by that depth, the knee bent as at rest; the paw keeping its angle) */
#define PLANT_END ATK_SHIFT /* past the retargeted motions: the DNA's own attack stays as it is */
#define PLANT_TOL 4         /* how far a written turn may be from the solved one, in 4096ths of a turn */
#define TURN (6.283185307179586 / 4096)
#define TURNS 49            /* the hip turns weighed for a leg in a tick, HIP_STEP apart */
#define HIP_STEP 48
#define PLANT_SNAP 24       /* the turn from one tick to the next that costs as much as 10 units under the floor */
#define NODES NATIVE_BLADEGARURUMON_NODES
#define KO_FROM 555 /* the knockout motion's ticks: falling from KO_FROM, down by KO_DOWN, held at KO_END */
#define KO_DOWN 580
#define KO_END 640

typedef struct {
    int joint[3], paw[2]; /* skeleton nodes: hip, knee, ankle, and the ankle's claws */
} Leg;

static const Leg LEGS[4] = {{{17, 18, 19}, {20, 21}}, {{22, 23, 24}, {25, 26}}, {{6, 7, 8}, {9, 10}}, {{11, 12, 13}, {14, 15}}};

typedef struct {
    int parent; /* skeleton node, -1 for the control block */
    Blob verts; /* the mesh's first entry: s16 count, then from byte 6 the vertices, 3 s16 each */
} Node;

typedef int Pose[3][3]; /* a node's position, rotation and scale */

/* what a leg is solved against: the nodes, their pose at rest, and the pose to solve */
typedef struct {
    Node nodes[NODES];
    Pose rest[NODES], now[NODES];
    int count;
    double floor_y, thigh_y[4];
} Body;

typedef struct {
    double m[3][3], p[3];
} World;

/* cos and sin of an angle in 4096ths of a turn, from a table: the legs' solve asks millions of times, as the battle starts */
static const double *turn_of(int a) {
    static double(*table)[2];

    if (table == NULL) {
        table = native_must(malloc(4096 * sizeof *table), "the turns");
        for (int i = 0; i < 4096; i++) {
            table[i][0] = cos(i * TURN), table[i][1] = sin(i * TURN);
        }
    }
    return table[a & 4095];
}

/* The matrices already worked out for one pose and D */
typedef struct {
    World w[NODES];
    char has[NODES];
} Memo;

/* NODE's matrix in POSE under its parents', the leg's joints turned by D (NULL: none) */
static World world(const Body *body, const Pose *pose, int node, const Leg *leg, const int *d, Memo *memo) {
    const Node *n = &body->nodes[node];
    const int *pos = pose[node][0], *scale = pose[node][2];
    World w, up;
    int rot[3], i, j;
    double cx, sx, cy, sy, cz, sz;

    if (memo->has[node]) {
        return memo->w[node];
    }
    memo->has[node] = 1;
    memcpy(rot, pose[node][1], sizeof rot);
    for (i = 0; d != NULL && i < 3; i++) {
        rot[0] += leg->joint[i] == node ? d[i] : 0;
    }
    cx = turn_of(rot[0])[0], sx = turn_of(rot[0])[1], cy = turn_of(rot[1])[0], sy = turn_of(rot[1])[1];
    cz = turn_of(rot[2])[0], sz = turn_of(rot[2])[1];
    {
        double r[3][3] = {{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx}, /* Rz * Ry * Rx */
                          {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx},
                          {-sy, cy * sx, cy * cx}};

        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                w.m[i][j] = r[i][j] * scale[j] / 4096;
            }
            w.p[i] = pos[i];
        }
    }
    if (n->parent < 0) {
        return memo->w[node] = w;
    }
    up = world(body, pose, n->parent, leg, d, memo);
    {
        World out;

        for (i = 0; i < 3; i++) {
            for (j = 0; j < 3; j++) {
                out.m[i][j] = up.m[i][0] * w.m[0][j] + up.m[i][1] * w.m[1][j] + up.m[i][2] * w.m[2][j];
            }
            out.p[i] = up.p[i] + up.m[i][0] * w.p[0] + up.m[i][1] * w.p[1] + up.m[i][2] * w.p[2];
        }
        return memo->w[node] = out;
    }
}

/* the lowest point (y points down) of the leg's meshes from FIRST on: 0 the thigh, 1 the lower bone, then ankle and claws */
static double low_of(const Body *body, const Pose *pose, const int *set, int n_set, const Leg *leg, const int *d, Memo *memo) {
    double low = -1e9;
    int k, i;
    Memo mine;

    if (memo == NULL) {
        memo = &mine;
        memset(mine.has, 0, sizeof mine.has);
    }

    for (k = 0; k < n_set; k++) {
        const Blob v = body->nodes[set[k]].verts;
        int count = v.n >= 6 ? v.p[0] | v.p[1] << 8 : 0;
        World w = world(body, pose, set[k], leg, d, memo);

        for (i = 0; i < count && 6 + 6 * (uint32_t)(i + 1) <= v.n; i++) {
            const uint8_t *p = v.p + 6 + 6 * i;
            double y = w.p[1] + w.m[1][0] * (int16_t)(p[0] | p[1] << 8) + w.m[1][1] * (int16_t)(p[2] | p[3] << 8) +
                       w.m[1][2] * (int16_t)(p[4] | p[5] << 8);

            low = y > low ? y : low;
        }
    }
    return low;
}

static double lowest(const Body *body, const Pose *pose, const Leg *leg, int first, const int *d, Memo *memo) {
    const int set[5] = {leg->joint[0], leg->joint[1], leg->joint[2], leg->paw[0], leg->paw[1]};

    return low_of(body, pose, set + first, 5 - first, leg, d, memo);
}

static int wrap_turn(double a) {
    return (int)(a - 4096 * floor(a / 4096 + 0.5));
}

/* how far the leg is under the floor at T with D: the lower leg and paw under FLOOR_Y, the thigh (it has a spur behind) under THIGH_Y */
static double under(const Body *body, const Pose *pose, const Leg *leg, const int *d, double floor_y, double thigh_y, Memo *memo) {
    Memo mine;
    if (memo == NULL) {
        memo = &mine;
        memset(mine.has, 0, sizeof mine.has);
    }
    World w = world(body, pose, leg->joint[0], leg, d, memo);
    const Blob v = body->nodes[leg->joint[0]].verts;
    int count = v.n >= 6 ? v.p[0] | v.p[1] << 8 : 0, i;
    double over = lowest(body, pose, leg, 1, d, memo) - floor_y;

    for (i = 0; i < count && 6 + 6 * (uint32_t)(i + 1) <= v.n; i++) {
        const uint8_t *p = v.p + 6 + 6 * i;
        double y = w.p[1] + w.m[1][0] * (int16_t)(p[0] | p[1] << 8) + w.m[1][1] * (int16_t)(p[2] | p[3] << 8) +
                   w.m[1][2] * (int16_t)(p[4] | p[5] << 8);

        over = y - thigh_y > over ? y - thigh_y : over;
    }
    return over;
}

/* the turns (about X) that put the leg's paw back on the floor; 0 when it isn't under it */
static void plant_paw(const Body *body, const Leg *leg, int d[3]) {
    const Pose *now = body->now, *at_rest = body->rest;
    double floor_y = body->floor_y, depth = lowest(body, now, leg, 1, NULL, NULL) - floor_y, lift = depth, u, v, bend, at[3][2], rest[3][2];
    int i, k;

    d[0] = d[1] = d[2] = 0;
    if (depth <= 0) {
        return;
    }
    for (i = 0; i < 3; i++) { /* hip, knee and ankle, seen from the side: (y, z) */
        Memo of_now, of_rest;

        memset(of_now.has, 0, sizeof of_now.has), memset(of_rest.has, 0, sizeof of_rest.has);
        World a = world(body, now, leg->joint[i], leg, NULL, &of_now), b = world(body, at_rest, leg->joint[i], leg, NULL, &of_rest);

        at[i][0] = a.p[1], at[i][1] = a.p[2];
        rest[i][0] = b.p[1], rest[i][1] = b.p[2];
    }
    bend = (rest[1][0] - rest[0][0]) * (rest[2][1] - rest[1][1]) - (rest[1][1] - rest[0][1]) * (rest[2][0] - rest[1][0]) < 0 ? -1 : 1;
    u = hypot(at[1][0] - at[0][0], at[1][1] - at[0][1]);
    v = hypot(at[2][0] - at[1][0], at[2][1] - at[1][1]);
    if (u < 1 || v < 1) {
        return;
    }
    for (k = 0; k < 6; k++) {
        double ty = at[2][0] - lift - at[0][0], tz = at[2][1] - at[0][1], to = atan2(tz, ty);
        double r = fmin(fmax(hypot(ty, tz), fabs(u - v) * 1.02 + 1), (u + v) * 0.999);
        double hip = to - bend * acos(fmin(fmax((u * u + r * r - v * v) / (2 * u * r), -1), 1));
        double knee = atan2(r * sin(to) - u * sin(hip), r * cos(to) - u * cos(hip)), over;

        d[0] = wrap_turn((hip - atan2(at[1][1] - at[0][1], at[1][0] - at[0][0])) / TURN);
        d[1] = wrap_turn((knee - atan2(at[2][1] - at[1][1], at[2][0] - at[1][0])) / TURN - d[0]);
        d[2] = wrap_turn(-d[0] - d[1]); /* the paw keeps the angle the pose gives it */
        over = lowest(body, now, leg, 1, d, NULL) - floor_y;
        if (over <= 6) {
            break;
        }
        lift += over;
    }
}

/* The turns a leg can take in a tick: the paw put back on the floor, and from that the hip turned a step at a time either
   way, the knee turning back (a thigh clear of the floor too). OVER: how far each leaves the leg under the floor */
static void candidates(const Body *body, int i, int d[TURNS][3], float over[TURNS]) {
    const Leg *leg = &LEGS[i];
    int k, j, paw[3];
    Memo memo; /* the body above the hip stays put from one turn of the leg to the next */

    memset(memo.has, 0, sizeof memo.has);
    plant_paw(body, leg, paw);
    for (k = 0; k < TURNS; k++) {
        int turn = (k - TURNS / 2) * HIP_STEP; /* TURNS is odd: the middle one is the paw solve */
        double under_floor;

        d[k][0] = wrap_turn(paw[0] + turn), d[k][1] = wrap_turn(paw[1] - turn), d[k][2] = wrap_turn(paw[2]);
        for (j = 0; j < 3; j++) {
            memo.has[leg->joint[j]] = 0;
        }
        memo.has[leg->paw[0]] = memo.has[leg->paw[1]] = 0;
        under_floor = under(body, body->now, leg, d[k], body->floor_y, body->thigh_y[i], &memo) - 8;
        over[k] = (float)(under_floor > 0 ? under_floor : 0);
    }
}

/* HIT[FROM..LAST]: each tick's turns, chosen over the whole line (Viterbi): a leg out of the floor, its hip turned as little
   as it can be, no joint snapping from one tick to the next */
static void plant_line(Body *body, int i, Keys (*keys)[4], int from, int last, int (*hit)[3]) {
    int ticks = last - from + 1, t, k, j, n, c;
    int (*d)[TURNS][3] = native_must(malloc(ticks * sizeof *d), "a leg's turns");
    uint8_t (*back)[TURNS] = native_must(malloc(ticks * sizeof *back), "a leg's turns");
    float over[TURNS], cost[TURNS], before[TURNS];

    for (t = 0; t < ticks; t++) {
        for (n = 0; n < body->count; n++) {
            for (k = 0; k < 3; k++) {
                model_sample(&keys[n][k], from + t, body->now[n][k]);
            }
        }
        candidates(body, i, d[t], over);
        for (k = 0; k < TURNS; k++) {
            float off = (float)(k - (TURNS / 2)), best = t ? 1e30f : 0;

            for (j = 0; t && j < TURNS; j++) {
                float snap = 0;

                for (c = 0; c < 3; c++) {
                    float turn = (float)wrap_turn(d[t][k][c] - d[t - 1][j][c]) / PLANT_SNAP;

                    snap += turn * turn;
                }
                if (before[j] + snap < best) {
                    best = before[j] + snap, back[t][k] = (uint8_t)j;
                }
            }
            cost[k] = best + over[k] * over[k] / 100 + off * off;
        }
        memcpy(before, cost, sizeof before);
    }
    for (k = TURNS / 2, j = 0; j < TURNS; j++) {
        k = before[j] < before[k] ? j : k;
    }
    for (t = ticks - 1; t >= 0; t--) {
        memcpy(hit[from + t], d[t][k], sizeof d[t][k]);
        k = t ? back[t][k] : 0;
    }
    free(d);
    free(back);
}

static void sample_pose(Body *body, Keys (*keys)[4], int t) {
    int n, k;

    for (n = 0; n < body->count; n++) {
        for (k = 0; k < 3; k++) {
            model_sample(&keys[n][k], t, body->now[n][k]);
        }
    }
}

/* MetalGarurumon's knockout leaves BladeGarurumon's front paws and head in the air: the turns (about X) of TURNED's first
   joint (and its second, the third keeping the paw's angle, when KNEE) that lay SET on the floor in the motion's last
   pose, added to WANT over the fall, less where that would go through it */
static void knock_down(Body *body, Keys (*keys)[4], const Leg *turned_leg, const int *set, int n_set, int knee, int (*want)[3]) {
    int ko[3] = {0}, a, b, t, k;
    double best = 1e30;

    sample_pose(body, keys, KO_END);
    for (a = -1024; a <= 1024; a += 16) {
        for (b = knee ? -640 : 0; b <= (knee ? 640 : 0); b += 32) {
            int d[3] = {want[KO_END][0] + a, want[KO_END][1] + b, want[KO_END][2] - (knee ? a + b : 0)};
            double off = low_of(body, body->now, set, n_set, turned_leg, d, NULL) - body->floor_y;
            double cost = off * off + ((double)a * a + (double)b * b) / 40;

            if (cost < best) {
                best = cost, ko[0] = a, ko[1] = b, ko[2] = knee ? -a - b : 0;
            }
        }
    }
    for (t = KO_FROM; t <= KO_END; t++) {
        double w = fmin((double)(t - KO_FROM) / (KO_DOWN - KO_FROM), 1);
        int d[3];

        sample_pose(body, keys, t);
        for (;; w -= 1.0 / 16) {
            for (k = 0; k < 3; k++) {
                d[k] = want[t][k] + (int)(ko[k] * fmax(w, 0));
            }
            if (w <= 0 || low_of(body, body->now, set, n_set, turned_leg, d, NULL) <= body->floor_y + 6) {
                break;
            }
        }
        memcpy(want[t], d, sizeof d);
    }
}

/* marks in KEEP the ticks between LO and HI that a straight line can't give within PLANT_TOL */
void model_keep_keys(const int *value, uint8_t *keep, int lo, int hi) {
    double worst = PLANT_TOL, error;
    int t, at = 0;

    for (t = lo + 1; t < hi; t++) {
        error = fabs(value[t] - (value[lo] + (double)(value[hi] - value[lo]) * (t - lo) / (hi - lo)));
        if (error > worst) {
            worst = error, at = t;
        }
    }
    if (at) {
        keep[at] = 1;
        model_keep_keys(value, keep, lo, at);
        model_keep_keys(value, keep, at, hi);
    }
}

/* a joint's turns with the corrections WANT[t][which] added over [IDLE_END, last] */
static Keys turned(const Keys *old, int (*want)[3], int which, int last) {
    int *value = native_must(calloc(last + 1, sizeof(int)), "a leg's turns"), v[3], i, t, from = IDLE_END;
    uint8_t *keep = native_must(calloc(last + 1, 1), "a leg's keys");
    Keys out = {0};
    int rest[3];

    model_sample(old, REF_T, rest);
    for (t = IDLE_END; t <= last; t++) {
        model_sample(old, t, v);
        /* the same pose, written within half a turn of the rest's: a blend goes from one pose to another through the
           angles between them, so never round the back of the joint and through the floor */
        value[t] = rest[0] + wrap_turn(v[0] + want[t][which] - rest[0]);
    }
    keep[IDLE_END] = keep[last] = 1;
    for (i = 0; i < old->n; i++) {
        if (old->k[i].v[3] >= IDLE_END && old->k[i].v[3] <= last) {
            keep[old->k[i].v[3]] = 1;
        }
    }
    for (t = IDLE_END + 1; t <= last; t++) {
        if (keep[t]) {
            model_keep_keys(value, keep, from, t);
            from = t;
        }
    }
    for (i = 0; i < old->n; i++) {
        if (old->k[i].v[3] < IDLE_END) {
            model_push(&out, old->k[i].v[0], old->k[i].v[1], old->k[i].v[2], old->k[i].v[3]);
        }
    }
    for (t = IDLE_END; t <= last; t++) {
        if (keep[t]) {
            model_sample(old, t, v);
            model_push(&out, value[t], v[1], v[2], t);
        }
    }
    for (i = 0; i < old->n; i++) {
        if (old->k[i].v[3] > last) {
            model_push(&out, old->k[i].v[0], old->k[i].v[1], old->k[i].v[2], old->k[i].v[3]);
        }
    }
    free(value);
    free(keep);
    return out;
}

/* The body of a model's entries (SUBS, NB of them, BG's bone list SKEL), its rest pose read from the tracks into KEYS
   (NODES x 4); 0 when it isn't the model this is for */
static int read_body(Body *body, Keys (*keys)[4], const Blob *subs, int nb, Blob skel) {
    int n, i;

    for (n = 0; n < NODES && model_skeleton(skel, n, 2) >= 0; n++) {
        int parent = model_skeleton(skel, n, 0), geo = model_skeleton(skel, n, 1), trk = model_skeleton(skel, n, 2);

        body->count = n + 1;
        body->nodes[n].parent = parent - 1;
        if (parent > n || geo <= 0 || geo >= nb || trk <= 0 || trk >= nb || !model_parse_track(subs[trk], keys[n]) || !keys[n][1].n ||
            !keys[n][2].n) {
            return 0;
        }
        for (i = 0; i < 3; i++) {
            model_sample(&keys[n][i], REF_T, body->rest[n][i]);
        }
        if (subs[geo].n >= 8 && rd32(subs[geo].p) < rd32(subs[geo].p + 4) && rd32(subs[geo].p + 4) <= subs[geo].n) {
            body->nodes[n].verts.p = subs[geo].p + rd32(subs[geo].p);
            body->nodes[n].verts.n = rd32(subs[geo].p + 4) - rd32(subs[geo].p);
        }
    }
    if (body->count <= 26) {
        return 0;
    }
    body->floor_y = -1e9;
    for (i = 0; i < 4; i++) {
        double y = lowest(body, body->rest, &LEGS[i], 2, NULL, NULL); /* ankle and claws: what stands */

        body->floor_y = y > body->floor_y ? y : body->floor_y;
    }
    for (i = 0; i < 4; i++) { /* what dips at rest is the model's own */
        body->thigh_y[i] = fmax(body->floor_y, under(body, body->rest, &LEGS[i], NULL, 1e9, 0, NULL));
    }
    return 1;
}

/* OUT's leg tracks solved again, BG's bone list SKEL */
static void plant_legs(Blob *out, int nb, Blob skel) {
    Body *body = native_must(calloc(1, sizeof *body), "a model's nodes");
    Keys (*keys)[4] = native_must(calloc(NODES, sizeof *keys), "a model's keys");
    int n, i, k;

    if (!read_body(body, keys, out, nb, skel)) {
        goto done;
    }
    for (i = 0; i < 4; i++) {
        const Leg *leg = &LEGS[i];
        int (*want)[3], last = KO_END;
        Keys now[3];

        for (k = 0; k < 3; k++) {
            const Keys *s = &keys[leg->joint[k]][1];

            for (n = 0; n < s->n; n++) {
                last = s->k[n].v[3] < PLANT_END && s->k[n].v[3] > last ? s->k[n].v[3] : last;
            }
        }
        want = native_must(calloc(last + 1, sizeof *want), "a leg's poses");
        plant_line(body, i, keys, IDLE_END, last, want);
        if (i >= 2) { /* the front legs */
            const int paw[3] = {leg->joint[2], leg->paw[0], leg->paw[1]};

            knock_down(body, keys, leg, paw, 3, 1, want);
        }
        for (k = 0; k < 3; k++) {
            now[k] = turned(&keys[leg->joint[k]][1], want, k, last);
        }
        for (k = 0; k < 3; k++) {
            Keys *s = &keys[leg->joint[k]][1];

            free(s->k), *s = now[k];
            out[model_skeleton(skel, leg->joint[k], 2)] = model_build_track(keys[leg->joint[k]]);
        }
        free(want);
    }
    { /* and the neck, its head (3) and jaw (4) */
        static const Leg neck = {{2, -1, -1}, {-1, -1}};
        static const int head[2] = {3, 4};
        const Keys *s = &keys[2][1];
        int last = s->n && s->k[s->n - 1].v[3] < PLANT_END ? s->k[s->n - 1].v[3] : PLANT_END - 1;
        int (*want)[3] = native_must(calloc(last + 1 > KO_END ? last + 1 : KO_END + 1, sizeof *want), "the neck's poses");
        Keys now;

        last = last > KO_END ? last : KO_END;
        knock_down(body, keys, &neck, head, 2, 0, want);
        now = turned(&keys[2][1], want, 0, last);
        free(keys[2][1].k), keys[2][1] = now;
        out[model_skeleton(skel, 2, 2)] = model_build_track(keys[2]);
        free(want);
    }
done:
    for (n = 0; n < NODES; n++) {
        model_free_keys(keys[n]);
    }
    free(keys);
    free(body);
}

/* The engine blends two poses into one of its own (FIGHTSTG_blendBone), which a leg can go through the floor on. MODEL's
   file as made, POSE its bones' positions, rotations and scales (node 0 is the model's first bone past the control block):
   how far the legs are under the floor in it */
static int pose_depth(const uint8_t *model, long size, const Pose *pose, int count) {
    static Body body;
    static int ready;
    double depth = 0;
    int i;

    if (!ready) {
        Blob *subs = NULL;
        Keys (*keys)[4] = native_must(calloc(NODES, sizeof *keys), "a model's keys");
        int nb = model_split(model, size, &subs);

        ready = nb > BG_SKEL && read_body(&body, keys, subs, nb, subs[BG_SKEL]) ? 1 : -1;
        for (i = 0; i < NODES; i++) {
            model_free_keys(keys[i]);
        }
        free(keys);
        free(subs);
    }
    if (ready < 0 || count != body.count) {
        return 0;
    }
    for (i = 0; i < 4; i++) {
        depth = fmax(depth, under(&body, pose, &LEGS[i], NULL, body.floor_y, body.thigh_y[i], NULL));
    }
    return (int)depth;
}

/* The model 471: M469GARM's subs with the tracks, motions and scripts made anew */
static uint8_t *build_model(const uint8_t *bgf, long bgsize, const uint8_t *mgf, long mgsize, long *size) {
    Blob *bg = NULL, *mg = NULL, *out = NULL, ev, scripts;
    int nb = model_split(bgf, bgsize, &bg), nm = model_split(mgf, mgsize, &mg), node, i, k, mapped;
    uint8_t *made = NULL;
    long mi, bi;
    double scale;
    volatile double height;
    Keys t0[4], m0[4];

    if (nb <= BG_SKEL || nm <= MG_SKEL || nb <= BG_ANIM || nm <= MG_ANIM) {
        goto done;
    }
    if (!model_parse_track(bg[model_skeleton(bg[BG_SKEL], 0, 2)], t0) || !model_parse_track(mg[model_skeleton(mg[MG_SKEL], 0, 2)], m0) ||
        m0[0].k[0].v[1] == 0) {
        goto done;
    }
    height = (double)t0[0].k[0].v[1] / m0[0].k[0].v[1]; /* the roots' heights, a double */
    scale = height;
    model_free_keys(t0), model_free_keys(m0);
    out = native_must(calloc(nb, sizeof(Blob)), "BladeGarurumon's model");
    memcpy(out, bg, nb * sizeof(Blob));
    for (node = 0; model_skeleton(bg[BG_SKEL], node, 2) >= 0; node++) {
        int trk = model_skeleton(bg[BG_SKEL], node, 2);
        Keys orig[4], now[4], m[4], g[4];

        if (trk <= 0 || trk >= nb || !model_parse_track(bg[trk], orig)) {
            goto done;
        }
        model_parse_track(bg[trk], now);
        for (mapped = -1, i = 0; i < (int)(sizeof NODE_MAP / sizeof NODE_MAP[0]); i++) {
            if (NODE_MAP[i][0] == node) {
                mapped = NODE_MAP[i][1];
            }
        }
        if (mapped >= 0) {
            int mtrk = model_skeleton(mg[MG_SKEL], mapped, 2);
            Keys spliced;

            if (mtrk <= 0 || mtrk >= nm || !model_parse_track(mg[mtrk], m)) {
                goto done;
            }
            if (node == 0 || node == 16) { /* the roots */
                spliced = splice(&now[0], &m[0], scale);
                free(now[0].k), now[0] = spliced;
            }
            spliced = splice(&now[1], &m[1], 1.0);
            free(now[1].k), now[1] = spliced;
            model_free_keys(m);
        } else {
            /* scale too: the DNA's effect nodes (29-34) are hidden at t 10 and only show in its attack */
            for (k = 0; k < 3; k++) {
                Keys h = hold(&now[k]);

                free(now[k].k), now[k] = h;
            }
        }
        for (k = 0; k < 3; k++) {
            g[k] = graft(&now[k], &orig[k]);
        }
        g[3] = now[3];
        out[trk] = model_build_track(g);
        for (k = 0; k < 3; k++) {
            free(g[k].k), free(now[k].k);
        }
        free(now[3].k);
        model_free_keys(orig);
    }
    /* the motions: MetalGarurumon's table, with BladeGarurumon's idle (motion 0)
       and its DNA attack, moved, in place of the signature's segments */
    ev.n = mg[0].n;
    ev.p = native_must(malloc(ev.n), "BladeGarurumon's motions");
    memcpy(ev.p, mg[0].p, ev.n);
    if (rd32(ev.p) + 24 > ev.n || rd32(bg[0].p) + 24 > bg[0].n) {
        goto done;
    }
    memcpy(ev.p + rd32(ev.p), bg[0].p + rd32(bg[0].p), 24);
    mi = segments(ev, MG_SIG_SEGS);
    bi = segments(bg[0], BG_ATK_SEGS);
    if (mi < 0 || bi < 0) {
        free(ev.p);
        goto done;
    }
    for (i = 0; i < 40; i += 4) {
        int16_t s[4];

        memcpy(s, bg[0].p + bi + 2 * i, 8);
        if (s[2] > 0) { /* a real segment's t0 and t1 (not a loop, the end or a pause) */
            s[2] += ATK_SHIFT, s[3] += ATK_SHIFT;
        }
        memcpy(ev.p + mi + 2 * i, s, 8);
    }
    out[0] = ev;
    plant_legs(out, nb, bg[BG_SKEL]);
    /* MetalGarurumon's 18 action scripts, with Solar Laser as 11 */
    {
        Blob parts[18];
        uint32_t at = 18 * 4, code = sizeof SOLAR_LASER, pad = (4 - code % 4) % 4;
        Blob src = mg[MG_ANIM];

        if (src.n < 72) {
            goto done;
        }
        for (i = 0; i < 18; i++) {
            uint32_t from = rd32(src.p + 4 * i), to = i < 17 ? rd32(src.p + 4 * (i + 1)) : src.n;

            parts[i].p = src.p + from, parts[i].n = to - from;
        }
        scripts.n = at;
        for (i = 0; i < 18; i++) {
            scripts.n += i == 11 ? code + pad : parts[i].n;
        }
        scripts.p = native_must(calloc(1, scripts.n), "BladeGarurumon's scripts");
        for (i = 0; i < 18; i++) {
            wr32(scripts.p + 4 * i, at);
            if (i == 11) {
                memcpy(scripts.p + at, SOLAR_LASER, code); /* little-endian s16, as the file's */
                at += code + pad;
            } else {
                memcpy(scripts.p + at, parts[i].p, parts[i].n);
                at += parts[i].n;
            }
        }
        out[BG_ANIM] = scripts;
    }
    made = model_join(out, nb, size);
done:
    if (made == NULL) {
        LOG("bladegarurumon: its model can't be made from M469GARM and M196MGAR");
    }
    free(bg);
    free(mg);
    free(out); /* ponytail: the made tracks leak once, at start; nothing to free them for */
    return made;
}

/* --- the fighters' file: an entry and a partner's record for 471 --- */

/* the key {s16 model, u8 index, u8 kind} of a model, its offset, or -1; *end: the list's end */
long model_find_key(const uint8_t *f, long size, int model, uint32_t *end) {
    uint32_t at = rd32(f + 4);
    long found = -1;

    for (; (uint64_t)at + 4 <= (uint64_t)size && (f[at] | f[at + 1] << 8) != 0; at += 4) {
        if ((int16_t)(f[at] | f[at + 1] << 8) == model) {
            found = at;
        }
    }
    *end = at;
    return found;
}

/* The fighters' file with a partner's record for MODEL, REC, past the partners' table, and a key for it
   past the list's last. The records' face pointers past the keys move with the 4 bytes inserted */
uint8_t *model_insert_record(const uint8_t *f, long size, long *out_size, int model, const uint8_t *rec, int kind) {
    uint32_t base = rd32(f), o2 = rd32(f + 8), o3 = rd32(f + 12), end, off, ptr, n_player = (o3 - o2) / RECORD;
    uint8_t *out;
    int i;

    if (model_find_key(f, size, model, &end) >= 0 || n_player > 255) { /* a key's record index is a byte */
        return NULL;
    }
    *out_size = size + 4 + RECORD;
    out = native_must(malloc(*out_size), "the fighters' file");
    memcpy(out, f, end);
    out[end] = (uint8_t)model, out[end + 1] = model >> 8, out[end + 2] = (uint8_t)n_player, out[end + 3] = (uint8_t)kind;
    memcpy(out + end + 4, f + end, o3 - end);
    memcpy(out + o3 + 4, rec, RECORD);
    memcpy(out + o3 + 4 + RECORD, f + o3, size - o3);
    wr32(out + 8, o2 + 4);
    wr32(out + 12, o3 + 4 + RECORD);
    for (i = 0; i < 2; i++) { /* the partners' records, then the enemies' */
        uint32_t from = i ? o3 + 4 + RECORD : o2 + 4, to = i ? (uint32_t)*out_size : o3 + 4 + RECORD;

        for (off = from; off < to && off + 16 <= (uint32_t)*out_size; off += i ? 72 : RECORD) {
            ptr = rd32(out + off + 12);
            if (ptr >= base && ptr - base >= end && ptr - base < o2) {
                wr32(out + off + 12, ptr + 4);
            }
        }
    }
    return out;
}

/* SMDLDATA with model 471: a key past the list's last and a partner's record
   past the partners' table (469's, its files 1's, and MetalGarurumon's
   cameras where the DNA forms have none). The records' face pointers past
   the keys move with the 4 bytes inserted */
static uint8_t *build_fighters(const uint8_t *f, long size, long *out_size, int *bg_fid, int *mg_fid) {
    uint32_t o1, o2, o3, end;
    long old, donor;
    uint8_t rec[RECORD];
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
    if (o2 + (f[old + 2] + 1) * RECORD > o3 || o2 + (f[donor + 2] + 1) * RECORD > o3) {
        return NULL;
    }
    memcpy(rec, f + o2 + f[old + 2] * RECORD, RECORD);
    for (i = 0; i < MODEL_CAM_FILLS; i++) {
        memcpy(rec + MODEL_CAM_FILL[i][0], f + o2 + f[donor + 2] * RECORD + MODEL_CAM_FILL[i][0], MODEL_CAM_FILL[i][1] - MODEL_CAM_FILL[i][0]);
    }
    *bg_fid = (int)(rd32(rec) >> 16);
    *mg_fid = (int)(rd32(f + o2 + f[donor + 2] * RECORD) >> 16);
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
    return k >= 0 && o3 <= (uint32_t)size && (uint64_t)o2 + (f[k + 2] + 1) * RECORD <= o3 ? k : -1;
}

/* For the manifest's check (digimon_mods.c): is MODEL a partner of the fighters' file F? 471 is the port's own, added after the file is read */
int native_fighter_has_record(const uint8_t *f, long size, int model) {
    return model == NEW_MODEL || partner_key(f, size, model) >= 0;
}

/* A Digimon mod (native.h): a partner's record for its id, that of its "like" model (ExVeemon's: cameras, face, distance) with the file the
   model is in and the entries its manifest names (dw2-extractor's converter puts them there). NULL when it can't be made */
static uint8_t *add_mod(const uint8_t *f, long size, long *out_size, const NativeMod *mod) {
    long ex = partner_key(f, size, mod->like);
    uint8_t rec[RECORD], *out;
    uint32_t o3;
    int i;

    if (ex < 0) {
        return NULL;
    }
    o3 = rd32(f + 12);
    memcpy(rec, f + rd32(f + 8) + f[ex + 2] * RECORD, RECORD);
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

/* The mods' effect models (native.h): their files hold the model's bones last. Flamedramon's: the rocket (450) and the dome (451), then Digital Card
   Battle's fire (dw2-extractor/flame_fx.py: the fire dome, two spirals and the burst of Fire Rocket, 452-455, the fist's flame, its glow and the
   fireball of Knuckle Fire, 456-458) */
int native_effect_model(int id, int *file, int *motionFile) {
    static struct {
        int fid, bones;
    } cache[32];
    static int n;
    int fid, i;

    if (!native_wargreymon_effect(id, &fid) && native_mod_for_effect(id, &fid) == NULL) {
        return 0;
    }
    for (i = 0; i < n && cache[i].fid != fid; i++) {
    }
    if (i == n && n < 32) {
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

    if (native_wargreymon_scroll_begin(id)) {
        return;
    }

    if (i >= 0) {
        scroll_age[i] = 0;
    }
}

/* once a tick while the model runs. Its image is loaded by the tick after it is made: the first roll is the one the model is late by */
void native_effect_scroll(int id, int x, int y) {
    int i = scroll_of(id), a;

    if (native_wargreymon_scroll(id, x, y)) {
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

/* Solar Laser, technique 444 (past the game's 443: NATIVE_SOLAR_LASER), in
   the techniques' texts, a copy a language from English to Spanish: its
   name (SKLNAM, by technique) and its help (SKLINF, which has strings up to
   219: the ones between are empty, as they read now). A file that has it
   already, a translation's, stays */
#define SKILL_NAMES 0xA4 /* TEXT_FILE(TEXT_SKILL_NAMES) in English */
#define SKILL_INFO 0x9D  /* TEXT_FILE(TEXT_SKILL_INFO) */
#define SOLAR_LASER_TECH 444
static const uint8_t SOLAR_LASER_NAME[] = {0x20, 0x36, 0x33, 0x28, 0x39, 0x01, 0x01, 0x19, 0x28, 0x3A, 0x2C, 0x39, 0x00};
static const uint8_t *const SOLAR_LASER_HELP[5] = {
    /* Solar laser. Magic attack. */
    (const uint8_t[]){0x20, 0x36, 0x33, 0x28, 0x39, 0x01, 0x01, 0x33, 0x28, 0x3A, 0x2C, 0x39, 0x01, 0x05, 0x01, 0x01, 0x1A, 0x28,
                      0x2E, 0x30, 0x2A, 0x01, 0x01, 0x28, 0x3B, 0x3B, 0x28, 0x2A, 0x32, 0x01, 0x05, 0x00},
    /* Atq magique, laser solaire. */
    (const uint8_t[]){0x0E, 0x3B, 0x38, 0x01, 0x01, 0x34, 0x28, 0x2E, 0x30, 0x38, 0x3C, 0x2C, 0x01, 0x04, 0x01, 0x01, 0x33,
                      0x28, 0x3A, 0x2C, 0x39, 0x01, 0x01, 0x3A, 0x36, 0x33, 0x28, 0x30, 0x39, 0x2C, 0x01, 0x05, 0x00},
    /* Laser solare, attacco magico. */
    (const uint8_t[]){0x19, 0x28, 0x3A, 0x2C, 0x39, 0x01, 0x01, 0x3A, 0x36, 0x33, 0x28, 0x39, 0x2C, 0x01, 0x04, 0x01, 0x01, 0x28,
                      0x3B, 0x3B, 0x28, 0x2A, 0x2A, 0x36, 0x01, 0x01, 0x34, 0x28, 0x2E, 0x30, 0x2A, 0x36, 0x01, 0x05, 0x00},
    /* Sonnenlaser. Magieattacke. */
    (const uint8_t[]){0x20, 0x36, 0x35, 0x35, 0x2C, 0x35, 0x33, 0x28, 0x3A, 0x2C, 0x39, 0x01, 0x05, 0x01, 0x01, 0x1A, 0x28, 0x2E,
                      0x30, 0x2C, 0x28, 0x3B, 0x3B, 0x28, 0x2A, 0x32, 0x2C, 0x01, 0x05, 0x00},
    /* Láser solar. Ataque mágico. */
    (const uint8_t[]){0x19, 0x01, 0x5F, 0x3A, 0x2C, 0x39, 0x01, 0x01, 0x3A, 0x36, 0x33, 0x28, 0x39, 0x01, 0x05, 0x01, 0x01, 0x0E,
                      0x3B, 0x28, 0x38, 0x3C, 0x2C, 0x01, 0x01, 0x34, 0x01, 0x5F, 0x2E, 0x30, 0x2A, 0x36, 0x01, 0x05, 0x00},
};

typedef struct {
    uint32_t index;
    const uint8_t *text;
    int over; /* in place of the file's own string */
} Add;

/* a text file with the strings ADD names (past its last, in order of their indices), the ones between empty; NULL when it has
   them already (a translation's file stays) */
static uint8_t *with_strings(int fid, const Add *add, int n_add, long *size) {
    uint8_t *f, *out;
    long fsize = native_read_raw(fid, &f);
    uint32_t n = fsize >= 4 ? rd32(f) : 0, count = 0, i, at, room = 0;
    int k, next = 0;

    for (k = 0; k < n_add; k++) {
        count = add[k].index + 1 > count ? add[k].index + 1 : count;
        room += (uint32_t)strlen((const char *)add[k].text) + 1;
    }
    if (n == 0 || n >= count || 4 + 4 * n > (uint32_t)fsize) { /* not a text file, or it has them */
        free(f);
        return NULL;
    }
    room += (uint32_t)fsize + 4 * count + 2 + count;
    out = native_must(calloc(1, room + 2048), "a text file");
    wr32(out, count);
    at = 4 + 4 * count;
    for (i = 0; i < count; i++) {
        const uint8_t *str = (const uint8_t *)"";
        size_t len;

        while (next < n_add && add[next].index < i) {
            next++;
        }
        if (next < n_add && add[next].index == i) {
            str = add[next].text;
        }
        if (i < n && !(next < n_add && add[next].index == i && add[next].over)) {
            str = f + rd32(f + 4 + 4 * i);
            len = strnlen((const char *)str, fsize - (str - f)) + 1;
        } else {
            len = strlen((const char *)str) + 1;
        }
        wr32(out + 4 + 4 * i, at);
        memcpy(out + at, str, len);
        at += len;
    }
    *size = (at + 2047) / 2048 * 2048;
    free(f);
    return out;
}

/* ASCII (letters, space, comma, full stop, apostrophe) and á é í ñ ó (UTF-8) in the game's glyphs: A-Z from 0x0E, a-z from
   0x28, and a prefix 0x01 before the rest; 0 ends. Into OUT (room for 2 bytes a character) */
static uint8_t *glyphs(const char *s, uint8_t *out) {
    uint8_t *w = out;

    for (; *s; s++) {
        if (*s >= 'A' && *s <= 'Z') {
            *w++ = 0x0E + *s - 'A';
        } else if (*s >= 'a' && *s <= 'z') {
            *w++ = 0x28 + *s - 'a';
        } else if ((uint8_t)*s == 0xC3 && s[1]) {
            uint8_t c = (uint8_t)*++s;

            *w++ = 0x01, *w++ = c == 0xA1 ? 0x5F : c == 0xA9 ? 0x51 : c == 0xAD ? 0x60 : c == 0xB1 ? 0x57 : 0x61;
        } else {
            *w++ = 0x01, *w++ = *s == ',' ? 0x04 : *s == '.' ? 0x05 : *s == '\'' ? 0x13 : 0x01;
        }
    }
    *w = 0;
    return out;
}

#define DIGIMON_NAMES 0x4E /* DIGNAM: the files 78-84, of which the languages are some */

static uint8_t *model;
static long model_size;

int native_bladegarurumon_depth(const int (*pose)[3][3], int count) {
    return model != NULL ? pose_depth(model, model_size, (const Pose *)pose, count) : 0;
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
                        add[n].index = native_mod_at(k)->name_id, add[n].text = glyphs(native_mod_at(k)->name, buf[n]);
                        n++;
                    }
                }
            } else {
                if (t >= 5 && native_wargreymon_on()) { /* Terra Force's help, over the game's: fire now (first: its index is low) */
                    static const char *const TF[5] = {"Hurl a huge sphere of fire.", "Lance une énorme boule de feu.",
                                                      "Lancia un'enorme sfera di fuoco.", "Wirft eine riesige Feuerkugel.",
                                                      "Lanza una enorme esfera de fuego."};

                    add[n].index = 88, add[n].over = 1, add[n].text = glyphs(TF[t - 5], buf[n]);
                    n++;
                }
                add[n].index = SOLAR_LASER_TECH, add[n++].text = t < 5 ? SOLAR_LASER_NAME : SOLAR_LASER_HELP[t - 5];
                for (k = 0; k < mods; k++) { /* and their techniques': names, then helps in the languages' order */
                    for (i = 0; i < 6; i++, n++) {
                        const NativeModTech *x = &native_mod_at(k)->techs[i];

                        add[n].index = native_mod_at(k)->tech + i;
                        add[n].text = glyphs(t < 5 ? x->name : x->help[t - 5], buf[n]);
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
                    add[n].text = glyphs(WG[k][t < 5 ? 0 : t - 4], buf[n]);
                }
            }
            texts[t] = with_strings(fid, add, n, &texts_size[t]);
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
        fighters = build_fighters(f, fsize, &fighters_size, &bg_fid, &mg_fid);
        if (fighters != NULL) {
            int donor_prepared = native_launch_generated_source(mg_fid);

            bgsize = native_read_raw(bg_fid, &bg);
            mgsize = native_read_raw(mg_fid, &mg);
            model = build_model(bg, bgsize, mg, mgsize, &model_size);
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
            uint8_t *g = m->builtin ? native_dnaforms_record(f, fsize, now, now_size, &gsize, m) : add_mod(now, now_size, &gsize, m);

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
