/* Turns and vectors for the DNA forms' motions (dnaforms*.c); inline: the retargeting asks for them millions of times */
#ifndef DNAFORMS_MAT_H
#define DNAFORMS_MAT_H
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "dnaforms_int.h"

#define TURN (6.283185307179586 / 4096)

static inline Mat mul(Mat a, Mat b) {
    Mat o;
    int i, j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            o.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        }
    }
    return o;
}

static inline Mat transposed(Mat a) {
    Mat o;
    int i, j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            o.m[i][j] = a.m[j][i];
        }
    }
    return o;
}

static inline Mat rotation(const int r[3]) { /* Rz * Ry * Rx */
    double cx = cos(r[0] * TURN), sx = sin(r[0] * TURN), cy = cos(r[1] * TURN), sy = sin(r[1] * TURN), cz = cos(r[2] * TURN),
           sz = sin(r[2] * TURN);
    Mat o = {{{cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx},
              {sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx},
              {-sy, cy * sx, cy * cx}}};

    return o;
}

static inline int wrap_turn(int a) {
    return ((a + 2048) % 4096 + 4096) % 4096 - 2048;
}

/* M's angles, of its two writings the one nearest REF, each within half a turn of it (a blend goes through the angles between) */
static inline void angles(Mat m, const int ref[3], int out[3]) {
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

/* the turn of ANGLE about the axis A */
static inline Mat about(const double a[3], double angle) {
    double len = sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]), x = len > 0 ? a[0] / len : 1, y = len > 0 ? a[1] / len : 0,
           z = len > 0 ? a[2] / len : 0, c = cos(angle), s = sin(angle), k = 1 - c;
    Mat r = {{{c + x * x * k, x * y * k - z * s, x * z * k + y * s},
              {y * x * k + z * s, c + y * y * k, y * z * k - x * s},
              {z * x * k - y * s, z * y * k + x * s, c + z * z * k}}};

    return r;
}

/* a node's origin, from its parent's */
static inline void origin(const double *parent, const Mat *turn, const int p[3], double at[3]) {
    int k;

    for (k = 0; k < 3; k++) {
        at[k] = parent ? parent[k] + turn->m[k][0] * p[0] + turn->m[k][1] * p[1] + turn->m[k][2] * p[2] : p[k];
    }
}

static inline double dot(const double a[3], const double b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static inline void cross(const double a[3], const double b[3], double out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1], out[1] = a[2] * b[0] - a[0] * b[2], out[2] = a[0] * b[1] - a[1] * b[0];
}

static inline double angle_of(const double a[3], const double b[3]) {
    return acos(fmin(fmax(dot(a, b) / fmax(sqrt(dot(a, a) * dot(b, b)), 1e-9), -1), 1));
}

#endif
