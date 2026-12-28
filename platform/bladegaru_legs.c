/* --- the paws on the floor --- */

/* MetalGarurumon's turns, added to BladeGarurumon's longer and more bent legs, fold them through the floor: in each tick of
   the retargeted timeline where a lower leg or a paw goes under its lowest point at rest, the leg's three joints are solved
   again (two bones to the ankle, lifted by that depth, the knee bent as at rest; the paw keeping its angle) */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bladegaru_int.h"

#define PLANT_END ATK_SHIFT /* past the retargeted motions: the DNA's own attack stays as it is */
#define TURNS 49            /* the hip turns weighed for a leg in a tick, HIP_STEP apart */
#define HIP_STEP 48
#define PLANT_SNAP 24       /* the turn from one tick to the next that costs as much as 10 units under the floor */
#define KO_FROM 555 /* the knockout motion's ticks: falling from KO_FROM, down by KO_DOWN, held at KO_END */
#define KO_DOWN 580
#define KO_END 640

static int wrap_turn(double a) {
    return (int)(a - 4096 * floor(a / 4096 + 0.5));
}

/* the turns (about X) that put the leg's paw back on the floor; 0 when it isn't under it */
static void plant_paw(const Body *body, const Leg *leg, int d[3]) {
    const Pose *now = body->now, *at_rest = body->rest;
    double floor_y = body->floor_y, depth = bladegaru_lowest(body, now, leg, 1, NULL, NULL) - floor_y, lift = depth, u, v, bend, at[3][2], rest[3][2];
    int i, k;

    d[0] = d[1] = d[2] = 0;
    if (depth <= 0) {
        return;
    }
    for (i = 0; i < 3; i++) { /* hip, knee and ankle, seen from the side: (y, z) */
        Memo of_now, of_rest;

        memset(of_now.has, 0, sizeof of_now.has), memset(of_rest.has, 0, sizeof of_rest.has);
        World a = bladegaru_world(body, now, leg->joint[i], leg, NULL, &of_now), b = bladegaru_world(body, at_rest, leg->joint[i], leg, NULL, &of_rest);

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
        over = bladegaru_lowest(body, now, leg, 1, d, NULL) - floor_y;
        if (over <= 6) {
            break;
        }
        lift += over;
    }
}

/* The turns a leg can take in a tick: the paw put back on the floor, and from that the hip turned a step at a time either
   way, the knee turning back (a thigh clear of the floor too). OVER: how far each leaves the leg under the floor */
static void candidates(const Body *body, int i, int d[TURNS][3], float over[TURNS]) {
    const Leg *leg = &BLADEGARU_LEGS[i];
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
        under_floor = bladegaru_under(body, body->now, leg, d[k], body->floor_y, body->thigh_y[i], &memo) - 8;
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
            double off = bladegaru_low_of(body, body->now, set, n_set, turned_leg, d, NULL) - body->floor_y;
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
            if (w <= 0 || bladegaru_low_of(body, body->now, set, n_set, turned_leg, d, NULL) <= body->floor_y + 6) {
                break;
            }
        }
        memcpy(want[t], d, sizeof d);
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

/* OUT's leg tracks solved again, BG's bone list SKEL */
void bladegaru_plant_legs(Blob *out, int nb, Blob skel) {
    Body *body = native_must(calloc(1, sizeof *body), "a model's nodes");
    Keys (*keys)[4] = native_must(calloc(NODES, sizeof *keys), "a model's keys");
    int n, i, k;

    if (!bladegaru_read_body(body, keys, out, nb, skel)) {
        goto done;
    }
    for (i = 0; i < 4; i++) {
        const Leg *leg = &BLADEGARU_LEGS[i];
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
