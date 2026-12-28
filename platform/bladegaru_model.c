/* BladeGarurumon's model 471, made from its DNA form's and MetalGarurumon's: the motions retargeted, its signature's script.

   Retargeting (kb: battle_models): MetalGarurumon's rotation tracks on the
   nodes that match (both skeletons rest at rotation 0), BladeGarurumon's
   translations (its bones' lengths), the roots with MetalGarurumon's moves
   scaled by height; nodes without a match hold their rest pose. The timeline
   keeps BladeGarurumon's idle (to t 110), then MetalGarurumon's, plus the
   DNA's attack (t 230-469) moved past it to replace the signature's moves. */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "bytes.h"
#include "bladegaru_int.h"

#define BG_ANIM 36
#define MG_SKEL 51
#define MG_ANIM 39
#define END 30000
#define ATK_FROM 230 /* the DNA's attack (motion 56), its nodes 29-34 the beam and blades */
#define ATK_TO 469

/* BladeGarurumon's node -> MetalGarurumon's, by shape and side */
static const int NODE_MAP[][2] = {{0, 0},   {2, 7},   {3, 8},   {4, 9},   {6, 1},   {7, 2},   {8, 3},
                                  {11, 4},  {12, 5},  {13, 6},  {16, 10}, {17, 14}, {18, 15}, {19, 16},
                                  {22, 11}, {23, 12}, {24, 13}, {27, 17}, {28, 18}};
/* the start of the motions' segments (sub 0): MetalGarurumon's signature's, the DNA attack's */
static const int16_t MG_SIG_SEGS[8] = {0, 10, 0, 0, 10, 51, 1450, 1500};
static const int16_t BG_ATK_SEGS[8] = {0, 15, 0, 0, 15, 50, 230, 279};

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
            model_push(&out, model_round(bref[0], m[0] - mref[0], scale), model_round(bref[1], m[1] - mref[1], scale),
                 model_round(bref[2], m[2] - mref[2], scale), m[3]);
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

/* The model 471: M469GARM's subs with the tracks, motions and scripts made anew */
uint8_t *bladegaru_build_model(const uint8_t *bgf, long bgsize, const uint8_t *mgf, long mgsize, long *size) {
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
    bladegaru_plant_legs(out, nb, bg[BG_SKEL]);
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
