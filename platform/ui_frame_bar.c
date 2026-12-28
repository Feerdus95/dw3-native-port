/* The UI frame's bars and arcs (ui_frame_int.h): the track, the trail that lags behind, the fill and its thresholds. */
#include <SDL3/SDL.h>
#include <math.h>
#include "ui_frame_int.h"

static const UiPaint *bar_fill(const UiProps *p, float ratio) {
    int i;

    for (i = 0; i < p->nthr; i++) {
        if (ratio < p->thr[i].below) return &p->thr[i].fill;
    }
    return &p->fill;
}

/* the part of a bar's box between a and b of its length (0..1) along its direction */
static void bar_part(const UiProps *p, float w, float h, float a, float b, float r[4]) {
    if (p->dir == 0) r[0] = w * a, r[1] = 0, r[2] = w * (b - a), r[3] = h;
    else if (p->dir == 1) r[0] = w * (1 - b), r[1] = 0, r[2] = w * (b - a), r[3] = h;
    else if (p->dir == 2) r[0] = 0, r[1] = h * a, r[2] = w, r[3] = h * (b - a);
    else r[0] = 0, r[1] = h * (1 - b), r[2] = w, r[3] = h * (b - a);
}

static void bar_rect(Fr *f, const UiXf *xf, const float r[4], const UiProps *p, const UiPaint *paint, const float box[4], float sc) {
    float pts[64][2];
    int np;

    if (r[2] <= 0 || r[3] <= 0 || paint->kind == 0) return;
    np = ui_round_rect(r, p->radius, sc, pts, 64);
    ui_poly_fill(f->d, xf, (const float(*)[2])pts, np, paint, box, 1.0f);
}

void fr_draw_bar(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float ratio = n->ch_now[CH_VALUE], box[4] = {0, 0, w, h}, r[4], pts[64][2];
    float extent = p->dir < 2 ? w : h;
    int segs = p->segments > 1 ? SDL_min(p->segments, 64) : 1, i;

    if ((p->shadow.c >> 24) != 0 || (p->glow.c >> 24) != 0) {
        UiProps tmp;
        int np = ui_round_rect(box, p->radius, sc, pts, 64);

        SDL_memset(&tmp, 0, sizeof tmp);
        tmp.shadow = p->shadow, tmp.glow = p->glow;
        fr_fill_deco(f, xf, (const float(*)[2])pts, np, &tmp, box, sc, 1);
    }
    if (segs == 1) {
        bar_part(p, w, h, 0, 1, r);
        bar_rect(f, xf, r, p, &p->track, box, sc);
        if (p->trail_on && n->trail > ratio) {
            bar_part(p, w, h, ratio, n->trail, r);
            bar_rect(f, xf, r, p, &p->trail_fill, box, sc);
        }
        if (ratio > 0) {
            bar_part(p, w, h, 0, ratio, r);
            bar_rect(f, xf, r, p, bar_fill(p, ratio), box, sc);
        }
    } else {
        float sl = (extent - p->seg_gap * (segs - 1)) / segs;

        for (i = 0; i < segs; i++) {
            float a = (sl + p->seg_gap) * i / extent, b = (sl + p->seg_gap) * i / extent + sl / extent;
            float fill = clampf(ratio * segs - i, 0, 1), tr = clampf(n->trail * segs - i, 0, 1);
            const UiPaint *pf = bar_fill(p, ratio);

            bar_part(p, w, h, a, b, r);
            bar_rect(f, xf, r, p, &p->track, box, sc);
            if (p->trail_on && tr > fill) {
                bar_part(p, w, h, a + (b - a) * fill, a + (b - a) * tr, r);
                bar_rect(f, xf, r, p, &p->trail_fill, box, sc);
            }
            if (fill > 0) {
                bar_part(p, w, h, a, a + (b - a) * fill, r);
                bar_rect(f, xf, r, p, pf, box, sc);
            }
        }
    }
    if (p->border_w > 0) {
        float hb = p->border_w / 2, r2[4] = {hb, hb, w - p->border_w, h - p->border_w};
        int np = ui_round_rect(r2, p->radius, sc, pts, 64);

        ui_poly_stroke(f->d, xf, (const float(*)[2])pts, np, 1, p->border_w * sc, p->border_c, 1.0f);
    }
}

static void arc_line(Fr *f, const UiXf *xf, float cx, float cy, float rad, float a0, float a1, float width, uint32_t c) {
    float pts[128][2];
    int n = (int)ceilf(fabsf(a1 - a0) / 4) + 1, i;

    if (c == 0 || a1 == a0) return;
    if (n < 2) n = 2;
    if (n > 128) n = 128;
    for (i = 0; i < n; i++) {
        float a = (a0 + (a1 - a0) * i / (n - 1)) * 3.14159265f / 180;

        pts[i][0] = cx + cosf(a) * rad, pts[i][1] = cy + sinf(a) * rad;
    }
    ui_poly_stroke(f->d, xf, (const float(*)[2])pts, n, 0, width, c, 1.0f);
}

void fr_draw_arc(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float ratio = n->ch_now[CH_VALUE], rad = SDL_min(w, h) / 2 - p->thick / 2, cx = w / 2, cy = h / 2;
    const UiPaint *pf = bar_fill(p, ratio);

    if (rad <= 0) return;
    if (p->track.kind) arc_line(f, xf, cx, cy, rad, p->a0, p->a1, p->thick * sc, p->track.s[0].c);
    if (p->trail_on && n->trail > ratio) arc_line(f, xf, cx, cy, rad, p->a0 + (p->a1 - p->a0) * ratio, p->a0 + (p->a1 - p->a0) * n->trail, p->thick * sc, p->trail_fill.s[0].c);
    if (ratio > 0 && pf->kind) arc_line(f, xf, cx, cy, rad, p->a0, p->a0 + (p->a1 - p->a0) * ratio, p->thick * sc, pf->s[0].c);
}
