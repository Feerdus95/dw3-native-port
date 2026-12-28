/* The UI frame's movement (ui_frame_int.h): the easings, the channels eased toward their targets, and the animation tracks. */
#include <SDL3/SDL.h>
#include <math.h>
#include "ui_frame_int.h"

static float ease(int kind, float t) {
    t = clampf(t, 0, 1);
    switch (kind) {
    case 1: return 0.5f - 0.5f * cosf(t * 3.14159265f);
    case 2: return t < 0.5f ? 4 * t * t * t : 1 - powf(-2 * t + 2, 3) / 2;
    case 3: {
        float u = t - 1;
        return 1 + 2.70158f * u * u * u + 1.70158f * u * u;
    }
    default: return t;
    }
}

/* --- channels eased toward their targets (transition) --- */
float fr_chan(UiNode *n, int c, float target, float dt, int first) {
    if (first) {
        n->ch_from[c] = n->ch_to[c] = n->ch_now[c] = target;
        n->ch_t[c] = 1e9f;
        return target;
    }
    if (target != n->ch_to[c]) {
        n->ch_from[c] = n->ch_now[c], n->ch_to[c] = target, n->ch_t[c] = 0;
    }
    n->ch_t[c] += dt;
    if (n->trans_mask >> c & 1) {
        float d = n->trans_dur > 0 ? n->trans_dur : 0.0001f;

        n->ch_now[c] = n->ch_from[c] + (n->ch_to[c] - n->ch_from[c]) * ease(n->trans_ease, n->ch_t[c] / d);
    } else {
        n->ch_now[c] = n->ch_to[c];
    }
    return n->ch_now[c];
}

/* --- animation --- */
static float kval(const UiAnim *a, int i, int ch) {
    switch (ch) {
    case 0: return a->k[i].dx;
    case 1: return a->k[i].dy;
    case 2: return a->k[i].opacity;
    case 3: return a->k[i].scale;
    case 5: return a->k[i].sx;
    case 6: return a->k[i].sy;
    default: return a->k[i].rot;
    }
}

static int sample(const UiAnim *a, int ch, float tn, float *out) {
    int i, lo = -1, hi = -1;

    for (i = 0; i < a->nk; i++) {
        if (!(a->k[i].mask >> ch & 1)) continue;
        if (a->k[i].t <= tn) lo = i;
        else {
            hi = i;
            break;
        }
    }
    if (lo < 0 && hi < 0) return 0;
    if (lo < 0) *out = kval(a, hi, ch);
    else if (hi < 0) *out = kval(a, lo, ch);
    else {
        float u = a->k[hi].t > a->k[lo].t ? (tn - a->k[lo].t) / (a->k[hi].t - a->k[lo].t) : 1;

        u = ease(a->ease, u);
        *out = kval(a, lo, ch) + (kval(a, hi, ch) - kval(a, lo, ch)) * u;
    }
    return 1;
}

void fr_anim_run(UiTheme *t, UiAnim *a, int shown, int hiding, float dt) {
    UiNode *n = &t->node[a->node];
    float tn, v;

    switch (a->trigger) {
    case TR_ALWAYS: a->running = 1; break;
    case TR_SHOW:
        if (!shown) a->running = 0;
        break;
    case TR_HIDE:
        if (!hiding) a->running = 0;
        break;
    case TR_WHEN: {
        int c = a->expr >= 0 && ui_expr_num(t, a->expr) != 0;

        if (a->out > 0 && !a->loop) { /* played back from where it was */
            if (!c) {
                a->time = SDL_min(a->time, a->dur) - dt * a->dur / a->out;
                a->running = n->closing = a->time > 0;
                if (!a->running) a->time = 0;
                dt = 0;
            } else a->running = 1;
            a->was = c;
            break;
        }
        if (c && !a->was) a->time = 0;
        a->running = c, a->was = c;
        break;
    }
    case TR_CHANGE: {
        double cur = a->expr >= 0 ? ui_expr_num(t, a->expr) : 0;

        if (a->was && cur != a->last) a->time = 0, a->running = 1;
        a->last = cur, a->was = 1;
        break;
    }
    }
    if (!a->running) return;
    a->time += dt;
    tn = a->dur > 0 ? a->time / a->dur : 1;
    tn = a->loop ? tn - floorf(tn) : clampf(tn, 0, 1);
    if (sample(a, 0, tn, &v)) n->anim_dx += v;
    if (sample(a, 1, tn, &v)) n->anim_dy += v;
    if (sample(a, 2, tn, &v)) n->anim_op *= v;
    if (sample(a, 3, tn, &v)) n->anim_sc *= v;
    if (sample(a, 4, tn, &v)) n->anim_rot += v;
    if (sample(a, 5, tn, &v)) n->anim_sx *= v;
    if (sample(a, 6, tn, &v)) n->anim_sy *= v;
}
