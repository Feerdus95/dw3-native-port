/* BladeGarurumon's posed body over the floor: its nodes' matrices, how far a leg is under it */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "bladegaru_int.h"

const Leg BLADEGARU_LEGS[4] = {{{17, 18, 19}, {20, 21}}, {{22, 23, 24}, {25, 26}}, {{6, 7, 8}, {9, 10}}, {{11, 12, 13}, {14, 15}}};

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

/* NODE's matrix in POSE under its parents', the leg's joints turned by D (NULL: none) */
World bladegaru_world(const Body *body, const Pose *pose, int node, const Leg *leg, const int *d, Memo *memo) {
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
    up = bladegaru_world(body, pose, n->parent, leg, d, memo);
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
double bladegaru_low_of(const Body *body, const Pose *pose, const int *set, int n_set, const Leg *leg, const int *d, Memo *memo) {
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
        World w = bladegaru_world(body, pose, set[k], leg, d, memo);

        for (i = 0; i < count && 6 + 6 * (uint32_t)(i + 1) <= v.n; i++) {
            const uint8_t *p = v.p + 6 + 6 * i;
            double y = w.p[1] + w.m[1][0] * (int16_t)(p[0] | p[1] << 8) + w.m[1][1] * (int16_t)(p[2] | p[3] << 8) +
                       w.m[1][2] * (int16_t)(p[4] | p[5] << 8);

            low = y > low ? y : low;
        }
    }
    return low;
}

double bladegaru_lowest(const Body *body, const Pose *pose, const Leg *leg, int first, const int *d, Memo *memo) {
    const int set[5] = {leg->joint[0], leg->joint[1], leg->joint[2], leg->paw[0], leg->paw[1]};

    return bladegaru_low_of(body, pose, set + first, 5 - first, leg, d, memo);
}

/* how far the leg is under the floor at T with D: the lower leg and paw under FLOOR_Y, the thigh (it has a spur behind) under THIGH_Y */
double bladegaru_under(const Body *body, const Pose *pose, const Leg *leg, const int *d, double floor_y, double thigh_y, Memo *memo) {
    Memo mine;
    if (memo == NULL) {
        memo = &mine;
        memset(mine.has, 0, sizeof mine.has);
    }
    World w = bladegaru_world(body, pose, leg->joint[0], leg, d, memo);
    const Blob v = body->nodes[leg->joint[0]].verts;
    int count = v.n >= 6 ? v.p[0] | v.p[1] << 8 : 0, i;
    double over = bladegaru_lowest(body, pose, leg, 1, d, memo) - floor_y;

    for (i = 0; i < count && 6 + 6 * (uint32_t)(i + 1) <= v.n; i++) {
        const uint8_t *p = v.p + 6 + 6 * i;
        double y = w.p[1] + w.m[1][0] * (int16_t)(p[0] | p[1] << 8) + w.m[1][1] * (int16_t)(p[2] | p[3] << 8) +
                   w.m[1][2] * (int16_t)(p[4] | p[5] << 8);

        over = y - thigh_y > over ? y - thigh_y : over;
    }
    return over;
}

/* The body of a model's entries (SUBS, NB of them, BG's bone list SKEL), its rest pose read from the tracks into KEYS
   (NODES x 4); 0 when it isn't the model this is for */
int bladegaru_read_body(Body *body, Keys (*keys)[4], const Blob *subs, int nb, Blob skel) {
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
        double y = bladegaru_lowest(body, body->rest, &BLADEGARU_LEGS[i], 2, NULL, NULL); /* ankle and claws: what stands */

        body->floor_y = y > body->floor_y ? y : body->floor_y;
    }
    for (i = 0; i < 4; i++) { /* what dips at rest is the model's own */
        body->thigh_y[i] = fmax(body->floor_y, bladegaru_under(body, body->rest, &BLADEGARU_LEGS[i], NULL, 1e9, 0, NULL));
    }
    return 1;
}

/* The engine blends two poses into one of its own (FIGHTSTG_blendBone), which a leg can go through the floor on. MODEL's
   file as made, POSE its bones' positions, rotations and scales (node 0 is the model's first bone past the control block):
   how far the legs are under the floor in it */
int bladegaru_pose_depth(const uint8_t *model, long size, const Pose *pose, int count) {
    static Body body;
    static int ready;
    double depth = 0;
    int i;

    if (!ready) {
        Blob *subs = NULL;
        Keys (*keys)[4] = native_must(calloc(NODES, sizeof *keys), "a model's keys");
        int nb = model_split(model, size, &subs);

        ready = nb > BG_SKEL && bladegaru_read_body(&body, keys, subs, nb, subs[BG_SKEL]) ? 1 : -1;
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
        depth = fmax(depth, bladegaru_under(&body, pose, &BLADEGARU_LEGS[i], NULL, body.floor_y, body.thigh_y[i], NULL));
    }
    return (int)depth;
}
