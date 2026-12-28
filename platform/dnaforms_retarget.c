/* A donor's motions retargeted to a DNA form (dnaforms.c).

   Retargeting: a mapped node turns in the world as the donor's does from its idle, over its own idle pose; a node without a match
   follows its parent. The timeline is the donor's, with the form's own attack moved past it */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "dnaforms_int.h"
#include "dnaforms_mat.h"

#define TRAIL_SPEED 0.1 /* radians a tick */
#define TRAIL_RISE 0.5  /* and how far over the level the floor can turn it */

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

/* OUT's tracks: OWN's nodes moved as DONOR's (MAP), its feet as far from the floor as the donor's */
void dnaforms_retarget(const Form *form, const Rig *own, const Rig *donor, Blob *out) {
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
    dnaforms_world_turns(own, REF_T, own_ref);
    dnaforms_world_turns(donor, REF_T, donor_ref);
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
        if (shown[n] && dnaforms_lowest(own, n, &own_ref[n], low) && at[n][1] + low[1] > floor_y) {
            floor_y = at[n][1] + low[1];
        }
    }
    memcpy(ref_at, at, sizeof ref_at);
    dnaforms_places(donor, REF_T, donor_ref, donor_ref_at);
    donor_floor = dnaforms_solid_lowest(form, own, donor, shown, donor_ref, donor_ref_at);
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
        sole[legs] = ref_at[foot][1] + (dnaforms_lowest(own, foot, &own_ref[foot], low) ? low[1] : 0);
        donor_sole[legs] = donor_ref_at[d][1] + (dnaforms_lowest(donor, d, &donor_ref[d], low) ? low[1] : 0);
    }
    for (t = 0; t <= last; t++) {
        double to[LEGS][3], off[3] = {0}, deep = -1e9;

        dnaforms_world_turns(donor, t, now);
        dnaforms_places(donor, t, now, donor_at);
        for (n = 0; n < own->n; n++) {
            int d = form->map[n] < donor->n ? form->map[n] : -1, p = own->parent[n];

            if (d < 0) {
                w[n] = p < 0 ? local_ref[n] : mul(w[p], local_ref[n]);
                memcpy(pos[t][n], ref_pos[n], sizeof a);
            } else {
                Mat moved = mul(now[d], transposed(donor_ref[d]));

                int p = own->parent[n];

                w[n] = mul(form->neck >> n & 1 ? dnaforms_eased(moved) : moved, own_ref[n]);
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
            double donor_low = donor_at[d][1] + (dnaforms_lowest(donor, d, &now[d], low) ? low[1] : 0);

            for (k = 0; k < 3; k++) {
                to[n][k] = ref_at[foot][k] + (donor_at[d][k] - donor_ref_at[d][k]) * scale;
            }
            to[n][1] = sole[n] + fmin(donor_low - donor_sole[n], 0) * scale - (dnaforms_lowest(own, foot, &w[foot], low) ? low[1] : 0);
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
            if (shown[n] && !limb && dnaforms_lowest(own, n, &w[n], low)) {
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
            dnaforms_reach(leg[0], leg[1], leg[2], w, at, from);
        }
        for (n = 0; n < 2 && form->arms[n][2] > 0; n++) { /* a hand on the floor (kneeling) isn't in it */
            int hand = form->arms[n][2];
            double high[3];

            if (dnaforms_lowest(own, hand, &w[hand], low) && at[hand][1] + low[1] > floor_y) {
                memcpy(high, at[hand], sizeof high);
                high[1] = floor_y - low[1];
                dnaforms_reach(form->arms[n][0], form->arms[n][1], hand, w, at, high);
            }
        }
        for (n = 0; n < own->n; n++) {
            int p = own->parent[n];

            origin(p < 0 ? NULL : at[p], p < 0 ? NULL : &w[p], pos[t][n], at[n]);
            if (shown[n] && dnaforms_lowest(own, n, &w[n], low)) {
                deep = fmax(deep, at[n][1] + low[1]);
            }
        }
        /* the whole body over the floor as much as the donor's, whatever it lies on, and never under it */
        deep = floor_y + fmin(dnaforms_solid_lowest(form, own, donor, shown, now, donor_at) - donor_floor, 0) * scale - deep;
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

                dnaforms_trailing(form, own, n, own_ref, local_ref, ref_pos, points, tip);
                for (k = 0; k < 3; k++) { /* how far behind the straight down it hangs, in the chest's sight: at rest, and now */
                    rest_fall[k] = own_ref[(int)form->back].m[k][1], rest_behind[k] = own_ref[(int)form->back].m[k][2];
                    fall[k] = w[(int)form->back].m[k][1], behind[k] = w[(int)form->back].m[k][2];
                }
                short_of = atan2(dot(tip, rest_behind), dot(tip, rest_fall));
                dnaforms_trailing(form, own, n, w, local_ref, pos[t], points, tip);
                short_of -= atan2(dot(tip, behind), dot(tip, fall));
                if (short_of > 0) {
                    cross(fall, behind, axis);
                    w[n] = mul(about(axis, short_of), w[n]);
                }
            }
            if (form->loose >> n & 1 && !(p >= 0 && form->loose >> p & 1)) { /* all that trails from here as one: joint by joint it would fold */
                int count = dnaforms_trailing(form, own, n, w, local_ref, pos[t], points, tip), c, v;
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
                    if (dnaforms_trails(form, own, c, n)) {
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
