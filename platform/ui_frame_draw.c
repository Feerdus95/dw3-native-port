/* The UI frame's drawing (ui_frame_int.h): rectangles, shapes, lines, images and nine-slices into triangles. */
#include <SDL3/SDL.h>
#include <math.h>
#include "ui_frame_int.h"

/* --- drawing helpers --- */
void fr_clip_and(int clip[4], float x0, float y0, float x1, float y1) {
    int ax = (int)floorf(x0), ay = (int)floorf(y0), bx = (int)ceilf(x1), by = (int)ceilf(y1);
    int cx0 = SDL_max(clip[0], ax), cy0 = SDL_max(clip[1], ay);
    int cx1 = SDL_min(clip[0] + clip[2], bx), cy1 = SDL_min(clip[1] + clip[3], by);

    clip[0] = cx0, clip[1] = cy0, clip[2] = SDL_max(cx1 - cx0, 0), clip[3] = SDL_max(cy1 - cy0, 0);
}

static UiPaint solid(uint32_t c) {
    UiPaint p;

    SDL_memset(&p, 0, sizeof p);
    p.kind = (c >> 24) != 0, p.n = 1, p.s[0].c = c;
    return p;
}

/* fill a polygon with the node's shadow and glow behind it */
void fr_fill_deco(Fr *f, const UiXf *xf, const float (*pts)[2], int n, const UiProps *p, const float box[4], float sc, int with_fx) {
    float sh[64][2];
    int i;

    if (with_fx) {
        const UiShadow *fx[2] = {&p->shadow, &p->glow};
        int k;

        for (k = 0; k < 2; k++) {
            UiPaint sp;

            if ((fx[k]->c >> 24) == 0) continue;
            for (i = 0; i < n; i++) sh[i][0] = pts[i][0] + fx[k]->dx, sh[i][1] = pts[i][1] + fx[k]->dy;
            sp = solid(fx[k]->c);
            ui_poly_fill(f->d, xf, sh, n, &sp, box, SDL_max(1.0f, fx[k]->blur * sc));
        }
    }
    ui_poly_fill(f->d, xf, pts, n, &p->fill, box, 1.0f);
}

void fr_draw_rect(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float r[4] = {0, 0, w, h}, pts[64][2];
    int np;

    if (n->type == N_GROUP && p->fill.kind == 0 && p->border_w <= 0 && (p->shadow.c >> 24) == 0 && (p->glow.c >> 24) == 0) return;
    np = ui_round_rect(r, p->radius, sc, pts, 64);
    fr_fill_deco(f, xf, (const float(*)[2])pts, np, p, r, sc, 1);
    if (p->border_w > 0) {
        float hb = p->border_w / 2, r2[4] = {hb, hb, w - p->border_w, h - p->border_w}, rad[4];
        int i, n2;

        for (i = 0; i < 4; i++) rad[i] = SDL_max(p->radius[i] - hb, 0);
        n2 = ui_round_rect(r2, rad, sc, pts, 64);
        ui_poly_stroke(f->d, xf, (const float(*)[2])pts, n2, 1, p->border_w * sc, p->border_c, 1.0f);
    }
}

static int shape_pts(const UiProps *p, float w, float h, float (*o)[2]) {
    float c = p->cut;
    int n = 0;

    switch (p->preset) {
    case 1: { /* cut-corner: all four unless corners says */
        int cr = p->corners ? p->corners : 15;

        if (cr & 1) o[n][0] = 0, o[n++][1] = c, o[n][0] = c, o[n++][1] = 0;
        else o[n][0] = 0, o[n++][1] = 0;
        if (cr & 2) o[n][0] = w - c, o[n++][1] = 0, o[n][0] = w, o[n++][1] = c;
        else o[n][0] = w, o[n++][1] = 0;
        if (cr & 4) o[n][0] = w, o[n++][1] = h - c, o[n][0] = w - c, o[n++][1] = h;
        else o[n][0] = w, o[n++][1] = h;
        if (cr & 8) o[n][0] = c, o[n++][1] = h, o[n][0] = 0, o[n++][1] = h - c;
        else o[n][0] = 0, o[n++][1] = h;
        return n;
    }
    case 2: /* chevron, pointing right */
        o[0][0] = 0, o[0][1] = 0, o[1][0] = w - c, o[1][1] = 0, o[2][0] = w, o[2][1] = h / 2;
        o[3][0] = w - c, o[3][1] = h, o[4][0] = 0, o[4][1] = h, o[5][0] = c, o[5][1] = h / 2;
        return 6;
    case 3: /* parallelogram */
        o[0][0] = c, o[0][1] = 0, o[1][0] = w, o[1][1] = 0, o[2][0] = w - c, o[2][1] = h, o[3][0] = 0, o[3][1] = h;
        return 4;
    default:
        SDL_memcpy(o, p->pts, sizeof(float) * 2 * p->npts);
        return p->npts;
    }
}

void fr_draw_shape(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float pts[UI_MAX_PTS + 8][2], box[4] = {0, 0, w, h};
    int np = shape_pts(p, w, h, pts);

    if (np < 3) return;
    fr_fill_deco(f, xf, (const float(*)[2])pts, np, p, box, sc, 1);
    if (p->border_w > 0) ui_poly_stroke(f->d, xf, (const float(*)[2])pts, np, 1, p->border_w * sc, p->border_c, 1.0f);
}

void fr_draw_line(Fr *f, UiNode *n, const UiXf *xf, float sc) {
    const UiProps *p = &n->cur;
    float a[2][2] = {{0, 0}, {p->to[0], p->to[1]}}, len = sqrtf(p->to[0] * p->to[0] + p->to[1] * p->to[1]);

    if (p->dash[0] > 0 && len > 0) {
        float on = p->dash[0], off = p->dash[1], s;
        int cnt = 0;

        for (s = 0; s < len && cnt < 128; s += on + off, cnt++) {
            float e = SDL_min(s + on, len), seg[2][2];

            seg[0][0] = p->to[0] * s / len, seg[0][1] = p->to[1] * s / len;
            seg[1][0] = p->to[0] * e / len, seg[1][1] = p->to[1] * e / len;
            ui_poly_stroke(f->d, xf, (const float(*)[2])seg, 2, 0, p->line_w * sc, p->color, 1.0f);
        }
        return;
    }
    ui_poly_stroke(f->d, xf, (const float(*)[2])a, 2, 0, p->line_w * sc, p->color, 1.0f);
}

void fr_draw_image(Fr *f, UiNode *n, const UiXf *xf, float w, float h) {
    const UiProps *p = &n->cur;
    UiTex *tx = fr_node_img(f, n);
    float fr[4], uv[4], dw, dh, d[4], iw, ih;

    if (tx == NULL || tx->w <= 0 || w <= 0 || h <= 0) return;
    if (n->img_expr < 0) tx->nearest = p->nearest;
    fr_frame_rect(f, n, tx, fr);
    iw = fr[2], ih = fr[3];
    if (iw <= 0 || ih <= 0) return;
    uv[0] = fr[0] / tx->w, uv[1] = fr[1] / tx->h, uv[2] = (fr[0] + fr[2]) / tx->w, uv[3] = (fr[1] + fr[3]) / tx->h;
    switch (p->fit) {
    case 1: dw = dh = SDL_min(w / iw, h / ih), dw *= iw, dh *= ih; break;
    case 2: dw = dh = SDL_max(w / iw, h / ih), dw *= iw, dh *= ih; break;
    case 3: dw = iw, dh = ih; break;
    default: dw = w, dh = h; break;
    }
    d[0] = (w - dw) / 2, d[1] = (h - dh) / 2, d[2] = dw, d[3] = dh;
    if (d[0] < 0) { /* wider than the box: crop the picture */
        float cut = -d[0] / dw * (uv[2] - uv[0]);

        uv[0] += cut, uv[2] -= cut, d[2] = w, d[0] = 0;
    }
    if (d[1] < 0) {
        float cut = -d[1] / dh * (uv[3] - uv[1]);

        uv[1] += cut, uv[3] -= cut, d[3] = h, d[1] = 0;
    }
    if (p->flip_x) SDL_memcpy(&dw, &uv[0], 4), uv[0] = uv[2], uv[2] = dw;
    if (p->flip_y) SDL_memcpy(&dh, &uv[1], 4), uv[1] = uv[3], uv[3] = dh;
    if (p->cut > 0) { /* corners cut off the picture (cut px, "corners": "tl,tr,br,bl", all by default): it keeps inside a container with cut corners */
        float c = SDL_min(p->cut, SDL_min(d[2], d[3]) / 2), x0 = d[0], y0 = d[1], x1 = d[0] + d[2], y1 = d[1] + d[3], pts[8][2];
        int cr = p->corners ? p->corners : 15, np = 0;

        if (cr & 1) pts[np][0] = x0, pts[np++][1] = y0 + c, pts[np][0] = x0 + c, pts[np++][1] = y0;
        else pts[np][0] = x0, pts[np++][1] = y0;
        if (cr & 2) pts[np][0] = x1 - c, pts[np++][1] = y0, pts[np][0] = x1, pts[np++][1] = y0 + c;
        else pts[np][0] = x1, pts[np++][1] = y0;
        if (cr & 4) pts[np][0] = x1, pts[np++][1] = y1 - c, pts[np][0] = x1 - c, pts[np++][1] = y1;
        else pts[np][0] = x1, pts[np++][1] = y1;
        if (cr & 8) pts[np][0] = x0 + c, pts[np++][1] = y1, pts[np][0] = x0, pts[np++][1] = y1 - c;
        else pts[np][0] = x0, pts[np++][1] = y1;
        ui_poly_tex(f->d, xf, (const float(*)[2])pts, np, d, uv, tx, p->tint);
        return;
    }
    ui_quad_tex(f->d, xf, d, uv, tx, p->tint);
}

/* a rectangle of the nine-slice: one stretched quad, or repeated copies of its source (tile) */
static void nine_cell(Fr *f, const UiXf *xf, UiTex *tx, float x0, float y0, float x1, float y1, float sx0, float sy0, float sx1, float sy1, int tile, uint32_t tint) {
    float tw = sx1 - sx0, th = sy1 - sy0, iw = 1.0f / tx->w, ih = 1.0f / tx->h;
    float uv[4], r[4];
    float x, y;
    int nx, ny;

    if (x1 <= x0 || y1 <= y0 || tw <= 0 || th <= 0) return;
    nx = tile ? (int)ceilf((x1 - x0) / tw) : 1, ny = tile ? (int)ceilf((y1 - y0) / th) : 1;
    if (nx > 64 || ny > 64) nx = ny = 1, tile = 0;
    for (y = y0; y < y1 - 0.001f; y += tile ? th : y1 - y0) {
        for (x = x0; x < x1 - 0.001f; x += tile ? tw : x1 - x0) {
            float cw = tile ? SDL_min(tw, x1 - x) : x1 - x, chh = tile ? SDL_min(th, y1 - y) : y1 - y;

            r[0] = x, r[1] = y, r[2] = cw, r[3] = chh;
            uv[0] = sx0 * iw, uv[1] = sy0 * ih;
            uv[2] = (sx0 + (tile ? cw : tw)) * iw, uv[3] = (sy0 + (tile ? chh : th)) * ih;
            ui_quad_tex(f->d, xf, r, uv, tx, tint);
        }
    }
}

void fr_draw_nine(Fr *f, UiNode *n, const UiXf *xf, float w, float h) {
    const UiProps *p = &n->cur;
    UiTex *tx = p->img;
    float l = p->slice[0], t = p->slice[1], r = p->slice[2], b = p->slice[3];
    float xs[4], ys[4], su[4], sv[4], k, fr[4];

    if (tx == NULL || w <= 0 || h <= 0) return;
    tx->nearest = p->nearest;
    fr_frame_rect(f, n, tx, fr); /* the slice is of the frame on show */
    k = l + r > w ? w / (l + r) : 1;
    l *= k, r *= k;
    k = t + b > h ? h / (t + b) : 1;
    t *= k, b *= k;
    xs[0] = 0, xs[1] = l, xs[2] = w - r, xs[3] = w;
    ys[0] = 0, ys[1] = t, ys[2] = h - b, ys[3] = h;
    su[0] = fr[0], su[1] = fr[0] + p->slice[0], su[2] = fr[0] + fr[2] - p->slice[2], su[3] = fr[0] + fr[2];
    sv[0] = fr[1], sv[1] = fr[1] + p->slice[1], sv[2] = fr[1] + fr[3] - p->slice[3], sv[3] = fr[1] + fr[3];
    {
        int i, j;

        for (j = 0; j < 3; j++) {
            for (i = 0; i < 3; i++) {
                int edge = (i == 1) + (j == 1);

                if (i == 1 && j == 1 && p->hollow) continue;
                nine_cell(f, xf, tx, xs[i], ys[j], xs[i + 1], ys[j + 1], su[i], sv[j], su[i + 1], sv[j + 1], p->tile && (edge > 0 || (l + r + t + b) == 0), p->tint);
            }
        }
    }
}
