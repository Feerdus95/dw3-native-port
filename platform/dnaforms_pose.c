/* The DNA forms' poses: where the nodes are, a limb brought to a place, what trails, what stands on the floor */
#include <math.h>
#include <string.h>
#include "bytes.h"
#include "dnaforms_int.h"
#include "dnaforms_mat.h"

#define NECK_MOST 0.45 /* radians */

/* every node's turn in the world at T */
void dnaforms_world_turns(const Rig *r, int t, Mat *w) {
    int n, a[3];

    for (n = 0; n < r->n; n++) {
        model_sample(&r->keys[n][1], t, a);
        w[n] = r->parent[n] < 0 ? rotation(a) : mul(w[r->parent[n]], rotation(a));
    }
}

/* Bends and swings the limb of THIGH and SHIN, whose nodes are at AT with turns W, so that node END's origin gets to TO; END keeps its turn */
void dnaforms_reach(int up, int down, int end, Mat *w, double at[][3], const double to[3]) {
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
void dnaforms_places(const Rig *r, int t, const Mat *w, double at[][3]) {
    int n, p[3];

    for (n = 0; n < r->n; n++) {
        model_sample(&r->keys[n][0], t, p);
        origin(r->parent[n] < 0 ? NULL : at[r->parent[n]], r->parent[n] < 0 ? NULL : &w[r->parent[n]], p, at[n]);
    }
}

/* the turn M held under NECK_MOST: the same axis, a small angle as it is */
Mat dnaforms_eased(Mat m) {
    double axis[3] = {m.m[2][1] - m.m[1][2], m.m[0][2] - m.m[2][0], m.m[1][0] - m.m[0][1]};
    double angle = acos(fmin(fmax((m.m[0][0] + m.m[1][1] + m.m[2][2] - 1) / 2, -1), 1));

    return about(axis, NECK_MOST * tanh(angle / NECK_MOST));
}

/* is loose node C part of what trails from loose node N: N or, through loose nodes, under it */
int dnaforms_trails(const Form *form, const Rig *own, int c, int n) {
    while (c != n && c >= 0 && form->loose >> c & 1) {
        c = own->parent[c];
    }
    return c == n;
}

/* The far half of what trails from node N, in OUT: its points from N's origin, by the nodes' turns W; how many. TIP: their middle */
int dnaforms_trailing(const Form *form, const Rig *own, int n, Mat *w, const Mat *local, int (*pos)[3], double out[][3], double tip[3]) {
    double at[NODES][3], far = 0;
    int c, v, k, count = 0, kept = 0;

    at[n][0] = at[n][1] = at[n][2] = 0;
    for (c = n; c < own->n; c++) {
        const Blob *geo = &own->subs[own->geo[c]];
        double low[3];

        if (!dnaforms_trails(form, own, c, n)) {
            continue;
        }
        if (c != n) {
            origin(at[own->parent[c]], &w[own->parent[c]], pos[c], at[c]);
            if (form->map[c] < 0) {
                w[c] = mul(w[own->parent[c]], local[c]);
            }
        }
        if (!dnaforms_lowest(own, c, &w[c], low)) { /* it checks the shape's limits */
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
double dnaforms_solid_lowest(const Form *form, const Rig *own, const Rig *donor, const uint8_t *shown, const Mat *w, double at[][3]) {
    double most = -1e9, low[3];
    int n;

    for (n = 0; n < own->n; n++) {
        int d = form->map[n];

        if (shown[n] && d >= 0 && d < donor->n && dnaforms_lowest(donor, d, &w[d], low)) {
            most = fmax(most, at[d][1] + low[1]);
        }
    }
    return most;
}
