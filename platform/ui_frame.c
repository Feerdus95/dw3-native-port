/* The UI runtime's frame (ui_int.h): the built theme walked once a frame, no allocation. States are applied, animations stepped,
   boxes laid out (anchors, stacks, grids), and every shown element turned into triangles. Also the theme's API glue: lifetime,
   screens, hit testing, binding names. */
#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>
#include "ui_int.h"

typedef struct {
    UiTheme *t;
    UiDrawList *d;
    UiView v;
    float dt;
    int seq;
} Fr;

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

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

/* --- matrices: x' = m0 x + m1 y + m2, y' = m3 x + m4 y + m5 --- */
static void mat_mul(const float a[6], const float b[6], float o[6]) {
    float r[6];

    r[0] = a[0] * b[0] + a[1] * b[3], r[1] = a[0] * b[1] + a[1] * b[4], r[2] = a[0] * b[2] + a[1] * b[5] + a[2];
    r[3] = a[3] * b[0] + a[4] * b[3], r[4] = a[3] * b[1] + a[4] * b[4], r[5] = a[3] * b[2] + a[4] * b[5] + a[5];
    SDL_memcpy(o, r, sizeof r);
}

static float mat_scale(const float m[6]) {
    float det = fabsf(m[0] * m[4] - m[1] * m[3]);

    return sqrtf(det);
}

/* --- channels eased toward their targets (transition) --- */
static float chan(UiNode *n, int c, float target, float dt, int first) {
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

/* --- values --- */
static int vis(UiTheme *t, const UiNode *n) {
    return n->cur.visible && (n->vis_expr < 0 || ui_expr_num(t, n->vis_expr) != 0);
}

static float ratio_of(UiTheme *t, const UiNode *n) {
    double v, m = 1;

    if (n->val_expr < 0) return 1;
    v = ui_expr_num(t, n->val_expr);
    if (n->max_expr >= 0) m = ui_expr_num(t, n->max_expr);
    return m > 0 ? clampf((float)(v / m), 0, 1) : 0;
}

static void update_value(Fr *f, UiNode *n, int first) {
    UiTheme *t = f->t;
    const UiProps *p = &n->cur;

    if (n->type == N_BAR || n->type == N_ARC) {
        float r = chan(n, CH_VALUE, ratio_of(t, n), f->dt, first);

        if (first || r >= n->trail) {
            n->trail = r, n->trail_hold = p->trail_delay;
        } else if (n->trail_hold > 0) {
            n->trail_hold -= f->dt;
        } else {
            n->trail = SDL_max(r, n->trail - f->dt / SDL_max(p->trail_time, 0.01f));
        }
    } else if (n->type == N_NUMBER) {
        float v = n->val_expr >= 0 ? (float)ui_expr_num(t, n->val_expr) : 0;

        if (first || p->roll <= 0 || fabsf(v - n->roll_now) < 0.5f) n->roll_now = v;
        else n->roll_now += (v - n->roll_now) * (1 - expf(-4 * f->dt / p->roll));
    }
}

static void fmt_number(const UiProps *p, float v, char *out, int n) {
    char dg[40], tmp[64];
    long long iv = (long long)(v < 0 ? v - 0.5f : v + 0.5f);
    int len, i, o = 0, neg = iv < 0;

    if (neg) iv = -iv;
    SDL_snprintf(dg, sizeof dg, "%lld", iv);
    len = (int)SDL_strlen(dg);
    if (p->digits > len) {
        SDL_memmove(dg + (p->digits - len), dg, len + 1);
        SDL_memset(dg, '0', p->digits - len);
        len = p->digits;
    }
    if (neg) tmp[o++] = '-';
    for (i = 0; i < len && o < 60; i++) {
        if (p->sep && i > 0 && (len - i) % 3 == 0) tmp[o++] = ',';
        tmp[o++] = dg[i];
    }
    tmp[o] = 0;
    SDL_strlcpy(out, tmp, n);
}

static int node_text(Fr *f, UiNode *n, char *buf, int nbuf, UiTex **imgs, int *at, int *nimg) {
    *nimg = 0;
    if (n->type == N_NUMBER) {
        fmt_number(&n->cur, n->roll_now, buf, nbuf);
        return (int)SDL_strlen(buf);
    }
    if (n->nseg <= 0) {
        buf[0] = 0;
        return 0;
    }
    return ui_format_text(f->t, n->seg0, n->nseg, buf, nbuf, imgs, at, 4, nimg);
}

static UiTex *node_img(Fr *f, UiNode *n) {
    if (n->img_expr >= 0) {
        UiValue v;

        SDL_memset(&v, 0, sizeof v);
        ui_expr_val(f->t, n->img_expr, &v);
        return v.type == UI_T_IMG ? v.img : NULL;
    }
    return n->cur.img;
}

static void frame_rect(Fr *f, UiNode *n, UiTex *tx, float r[4]) {
    const UiProps *p = &n->cur;
    int idx = p->frame;

    if (n->frame_expr >= 0) idx = (int)ui_expr_num(f->t, n->frame_expr);
    if (p->frame_fps > 0 && p->frame_count > 0) idx += (int)(f->t->time * p->frame_fps) % p->frame_count;
    if (p->nframes > 0 && p->frames != NULL) {
        idx %= p->nframes;
        if (idx < 0) idx += p->nframes;
        SDL_memcpy(r, p->frames[idx], 4 * sizeof(float));
    } else {
        r[0] = r[1] = 0, r[2] = (float)tx->w, r[3] = (float)tx->h;
    }
}

/* --- sizes --- */
static void size_of(Fr *f, UiNode *n, float pw, float ph, float *w, float *h) {
    const UiProps *p = &n->cur;

    *w = p->wpct ? p->w * pw / 100 : p->w;
    *h = p->hpct ? p->h * ph / 100 : p->h;
    if (p->stretch_x) *w = pw - (p->xpct ? p->x * pw / 100 : p->x) - (p->wpct ? p->w * pw / 100 : p->w);
    if (p->stretch_y) *h = ph - (p->ypct ? p->y * ph / 100 : p->y) - (p->hpct ? p->h * ph / 100 : p->h);
    if (n->type == N_NINE && n->nseg > 0 && f->t->nfont > 0) { /* a nine with a text hugs it: its 'w' is the room around the text */
        char buf[512];
        UiTex *im[4];
        int at[4], ni;
        float px = p->size * f->t->k;

        node_text(f, n, buf, sizeof buf, im, at, &ni);
        *w += ui_text_width(f->t, p->font, px, buf, p->tracking * f->t->k) / f->t->k + ni * ui_text_line_h(f->t, p->font, px) / f->t->k * p->line_sp; /* its inline images too */
        if (p->maxw > 0 && *w > p->maxw) *w = p->maxw;
    } else if ((*w <= 0 || *h <= 0) && n->type == N_IMAGE) {
        UiTex *tx = node_img(f, n);

        if (tx != NULL) {
            float r[4];

            frame_rect(f, n, tx, r);
            if (*w <= 0 && *h <= 0) *w = r[2], *h = r[3];
            else if (*w <= 0) *w = r[3] > 0 ? *h * r[2] / r[3] : 0;
            else *h = r[2] > 0 ? *w * r[3] / r[2] : 0;
        }
    } else if ((*w <= 0 || *h <= 0) && (n->type == N_TEXT || n->type == N_NUMBER) && f->t->nfont > 0) {
        char buf[512];
        UiTex *im[4];
        int at[4], ni, k100 = f->t->k > 0 ? 1 : 0;
        float px = p->size * f->t->k;

        (void)k100;
        node_text(f, n, buf, sizeof buf, im, at, &ni);
        if (*w <= 0) *w = ui_text_width(f->t, p->font, px, buf, p->tracking * f->t->k) / f->t->k + ni * p->size;
        if (*h <= 0) *h = ui_text_line_h(f->t, p->font, px) / f->t->k * p->line_sp;
    }
    if (*w < 0) *w = 0;
    if (*h < 0) *h = 0;
}

static void layout_slots(Fr *f, UiNode *g, float cw, float chh) {
    const UiProps *p = &g->cur;
    int c, i = 0;
    float cx = p->pad[0], cy = p->pad[1], mw = 0, mh = 0, cur = 0;

    if (p->layout == 3) { /* grid: cells as large as the largest child */
        for (c = g->child; c >= 0; c = f->t->node[c].next) {
            float w, h;

            if (!vis(f->t, &f->t->node[c])) continue;
            size_of(f, &f->t->node[c], cw, chh, &w, &h);
            mw = SDL_max(mw, w), mh = SDL_max(mh, h);
        }
    }
    for (c = g->child; c >= 0; c = f->t->node[c].next) {
        UiNode *ch = &f->t->node[c];
        float w, h;

        if (!vis(f->t, ch)) continue;
        size_of(f, ch, cw, chh, &w, &h);
        if (p->layout == 1) {
            float y = p->lalign == 0 ? cy : p->lalign == 1 ? cy + (chh - h) / 2 : cy + chh - h;

            ch->slot[0] = cx + cur, ch->slot[1] = y;
            cur += w + p->gap;
        } else if (p->layout == 2) {
            float x = p->lalign == 0 ? cx : p->lalign == 1 ? cx + (cw - w) / 2 : cx + cw - w;

            ch->slot[0] = x, ch->slot[1] = cy + cur;
            cur += h + p->gap;
        } else if (p->layout == 4) {
            ch->slot[0] = cx, ch->slot[1] = cy;
        } else {
            int cols = p->cols > 0 ? p->cols : 1;

            ch->slot[0] = cx + (i % cols) * (mw + p->gap), ch->slot[1] = cy + (i / cols) * (mh + p->gap);
        }
        i++;
    }
}

/* --- drawing helpers --- */
static void to_px(const float m[6], float x, float y, float *ox, float *oy) {
    *ox = m[0] * x + m[1] * y + m[2];
    *oy = m[3] * x + m[4] * y + m[5];
}

static void clip_and(int clip[4], float x0, float y0, float x1, float y1) {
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
static void fill_deco(Fr *f, const UiXf *xf, const float (*pts)[2], int n, const UiProps *p, const float box[4], float sc, int with_fx) {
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

static void draw_rect(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float r[4] = {0, 0, w, h}, pts[64][2];
    int np;

    if (n->type == N_GROUP && p->fill.kind == 0 && p->border_w <= 0 && (p->shadow.c >> 24) == 0 && (p->glow.c >> 24) == 0) return;
    np = ui_round_rect(r, p->radius, sc, pts, 64);
    fill_deco(f, xf, (const float(*)[2])pts, np, p, r, sc, 1);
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

static void draw_shape(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float pts[UI_MAX_PTS + 8][2], box[4] = {0, 0, w, h};
    int np = shape_pts(p, w, h, pts);

    if (np < 3) return;
    fill_deco(f, xf, (const float(*)[2])pts, np, p, box, sc, 1);
    if (p->border_w > 0) ui_poly_stroke(f->d, xf, (const float(*)[2])pts, np, 1, p->border_w * sc, p->border_c, 1.0f);
}

static void draw_line(Fr *f, UiNode *n, const UiXf *xf, float sc) {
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

static void draw_image(Fr *f, UiNode *n, const UiXf *xf, float w, float h) {
    const UiProps *p = &n->cur;
    UiTex *tx = node_img(f, n);
    float fr[4], uv[4], dw, dh, d[4], iw, ih;

    if (tx == NULL || tx->w <= 0 || w <= 0 || h <= 0) return;
    if (n->img_expr < 0) tx->nearest = p->nearest;
    frame_rect(f, n, tx, fr);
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

static void draw_nine(Fr *f, UiNode *n, const UiXf *xf, float w, float h) {
    const UiProps *p = &n->cur;
    UiTex *tx = p->img;
    float l = p->slice[0], t = p->slice[1], r = p->slice[2], b = p->slice[3];
    float xs[4], ys[4], su[4], sv[4], k, fr[4];

    if (tx == NULL || w <= 0 || h <= 0) return;
    tx->nearest = p->nearest;
    frame_rect(f, n, tx, fr); /* the slice is of the frame on show */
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

static void draw_bar(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float ratio = n->ch_now[CH_VALUE], box[4] = {0, 0, w, h}, r[4], pts[64][2];
    float extent = p->dir < 2 ? w : h;
    int segs = p->segments > 1 ? SDL_min(p->segments, 64) : 1, i;

    if ((p->shadow.c >> 24) != 0 || (p->glow.c >> 24) != 0) {
        UiProps tmp;
        int np = ui_round_rect(box, p->radius, sc, pts, 64);

        SDL_memset(&tmp, 0, sizeof tmp);
        tmp.shadow = p->shadow, tmp.glow = p->glow;
        fill_deco(f, xf, (const float(*)[2])pts, np, &tmp, box, sc, 1);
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

static void draw_arc(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    const UiProps *p = &n->cur;
    float ratio = n->ch_now[CH_VALUE], rad = SDL_min(w, h) / 2 - p->thick / 2, cx = w / 2, cy = h / 2;
    const UiPaint *pf = bar_fill(p, ratio);

    if (rad <= 0) return;
    if (p->track.kind) arc_line(f, xf, cx, cy, rad, p->a0, p->a1, p->thick * sc, p->track.s[0].c);
    if (p->trail_on && n->trail > ratio) arc_line(f, xf, cx, cy, rad, p->a0 + (p->a1 - p->a0) * ratio, p->a0 + (p->a1 - p->a0) * n->trail, p->thick * sc, p->trail_fill.s[0].c);
    if (ratio > 0 && pf->kind) arc_line(f, xf, cx, cy, rad, p->a0, p->a0 + (p->a1 - p->a0) * ratio, p->thick * sc, pf->s[0].c);
}

/* --- text --- */
typedef struct {
    int off, len;
    float w;
} Line;

static float width_of(Fr *f, const UiProps *p, float px, const char *s, int len) {
    char tmp[512];

    len = SDL_min(len, (int)sizeof tmp - 1);
    SDL_memcpy(tmp, s, len), tmp[len] = 0;
    return ui_text_width(f->t, p->font, px, tmp, p->tracking * px / SDL_max(p->size, 0.01f));
}

static int make_lines(Fr *f, const UiProps *p, float px, const char *s, float maxw, int wrap, Line *ln, int max) {
    int n = 0, i = 0, len = (int)SDL_strlen(s);

    while (n < max) {
        int start = i, end = i, last_sp = -1;

        while (end < len && s[end] != '\n') {
            if (s[end] == ' ') last_sp = end;
            if (wrap && maxw > 0 && end > start && width_of(f, p, px, s + start, end + 1 - start) > maxw) {
                if (last_sp > start) end = last_sp;
                break;
            }
            end++;
        }
        ln[n].off = start, ln[n].len = end - start, ln[n].w = width_of(f, p, px, s + start, end - start);
        n++;
        if (end >= len) break;
        i = end + 1;
        if (i >= len && s[end] != '\n') break;
        if (i >= len) {
            if (n < max) ln[n].off = len, ln[n].len = 0, ln[n].w = 0, n++;
            break;
        }
    }
    return n;
}

static void draw_text(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    UiTheme *t = f->t;
    const UiProps *p = &n->cur;
    char buf[512];
    UiTex *im[4];
    int at[4], ni, nl, i, clip[4];
    float px = p->size * sc, lh, asc, W = w * sc, H = h * sc, x0 = xf->m[2], y0 = xf->m[5], track = p->tracking * sc, ytop;
    Line ln[16];
    uint32_t col;

    if (t->nfont == 0 || px < 1) return;
    node_text(f, n, buf, sizeof buf, im, at, &ni);
    if (buf[0] == 0 && ni == 0) return;
    SDL_memcpy(clip, xf->clip, sizeof clip);
    if (p->overflow == 1 || p->overflow == 3) clip_and(clip, x0, y0, x0 + W, y0 + H);
    lh = ui_text_line_h(t, p->font, px) * p->line_sp;
    asc = ui_text_ascent(t, p->font, px);
    nl = make_lines(f, p, px, buf, W, p->overflow == 2, ln, 16);
    ytop = p->valign == 0 ? y0 : p->valign == 1 ? y0 + (H - lh * nl) / 2 : y0 + H - lh * nl;
    col = ui_premul(p->color, xf->alpha);
    for (i = 0; i < nl; i++) {
        float lw = ln[i].w + (nl == 1 ? ni * lh : 0), x = p->align == 0 ? x0 : p->align == 1 ? x0 + (W - lw) / 2 : x0 + W - lw;
        float y = ytop + lh * i + asc - (lh - ui_text_line_h(t, p->font, px)) / 2;
        char line[512];
        int pass, copies = 1;

        if (p->overflow == 3 && lw > W) { /* marquee: scrolls, twice so it wraps around */
            float gap = 24 * sc, cyc = lw + gap;

            n->marquee_t += f->dt * 30 * sc;
            if (n->marquee_t > cyc) n->marquee_t -= cyc;
            x = x0 - n->marquee_t, copies = 2;
        }
        SDL_memcpy(line, buf + ln[i].off, ln[i].len), line[ln[i].len] = 0;
        for (pass = 0; pass < copies; pass++) {
            float xx = x + (lw + 24 * sc) * pass;
            int step;

            if ((p->tshadow.c >> 24) != 0) ui_text_draw(f->d, t, p->font, px, line, xx + p->tshadow.dx * sc, y + p->tshadow.dy * sc, ui_premul(p->tshadow.c, xf->alpha), track, clip);
            if (p->outline_w > 0 && (p->outline_c >> 24) != 0) {
                static const int D[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
                float o = SDL_max(1.0f, SDL_roundf(p->outline_w * sc));

                for (step = 0; step < 8; step++) ui_text_draw(f->d, t, p->font, px, line, xx + D[step][0] * o, y + D[step][1] * o, ui_premul(p->outline_c, xf->alpha), track, clip);
            }
            if (nl == 1 && ni > 0) { /* inline images split the line into runs */
                int b = 0, k;
                float cx = xx;

                for (k = 0; k <= ni; k++) {
                    int e = k < ni ? at[k] : (int)SDL_strlen(line);
                    char run[512];

                    SDL_memcpy(run, line + b, e - b), run[e - b] = 0;
                    ui_text_draw(f->d, t, p->font, px, run, cx, y, col, track, clip);
                    cx += ui_text_width(t, p->font, px, run, track);
                    if (k < ni) {
                        static const float UV[4] = {0, 0, 1, 1};

                        ui_quad_px(f->d, clip, cx, y - asc, cx + lh, y - asc + lh, UV, im[k], ui_premul(0xFFFFFFFFu, xf->alpha));
                        cx += lh;
                    }
                    b = e;
                }
            } else {
                ui_text_draw(f->d, t, p->font, px, line, xx, y, col, track, clip);
            }
        }
    }
}

/* --- the walk --- */
static int *order_stack; /* UI_MAX_NODES * 2, on the heap: the 32-bit exe has little room for statics */

static void walk(Fr *f, int ni, const float pm[6], float pw, float ph, const int pclip[4], float alpha, int forced, int inset);

static void walk_children(Fr *f, UiNode *n, const float m[6], float cw, float chh, const int clip[4], float alpha, int forced, int inset, int *sp) {
    UiTheme *t = f->t;
    int base = *sp, cnt = 0, c, i, j;

    if (!order_stack && !(order_stack = (int *)SDL_malloc(UI_MAX_NODES * 2 * sizeof *order_stack))) return;
    for (c = n->child; c >= 0; c = t->node[c].next) {
        int z = t->node[c].cur.z;

        if (base + cnt >= UI_MAX_NODES * 2) break;
        for (i = cnt; i > 0 && t->node[order_stack[base + i - 1]].cur.z > z; i--) order_stack[base + i] = order_stack[base + i - 1];
        order_stack[base + i] = c;
        cnt++;
    }
    *sp = base + cnt;
    for (j = 0; j < cnt; j++) walk(f, order_stack[base + j], m, cw, chh, clip, alpha, forced, inset);
    *sp = base;
}

static int s_sp;

static void walk(Fr *f, int ni, const float pm[6], float pw, float ph, const int pclip[4], float alpha, int forced, int inset) {
    UiTheme *t = f->t;
    UiNode *n = &t->node[ni];
    UiProps *p = &n->cur;
    float w, h, bx, by, op, sx, sy, rot, pivx, pivy, m[6], local[6], sc, ox = 0, oy = 0, cw, chh;
    float c4[4][2];
    int first = !n->ch_init, clip[4], i;
    UiXf xf;

    n->shown = 0;
    if (n->depth > UI_MAX_DEPTH || (!vis(t, n) && !n->closing)) return;
    update_value(f, n, first);
    if (inset) {
        pw -= t->safe[0] + t->safe[2], ph -= t->safe[1] + t->safe[3];
        ox = t->safe[0], oy = t->safe[1];
    }
    size_of(f, n, pw, ph, &w, &h);
    {
        float xo = p->xpct ? p->x * pw / 100 : p->x, yo = p->ypct ? p->y * ph / 100 : p->y;
        float ax = (p->anchor % 3) * 0.5f, ay = (p->anchor / 3) * 0.5f;

        if (forced) bx = n->slot[0] + xo, by = n->slot[1] + yo;
        else {
            bx = p->stretch_x ? xo : pw * ax - w * ax + xo;
            by = p->stretch_y ? yo : ph * ay - h * ay + yo;
        }
        bx += ox, by += oy;
    }
    bx = chan(n, CH_X, bx, f->dt, first), by = chan(n, CH_Y, by, f->dt, first);
    op = chan(n, CH_OPACITY, p->opacity, f->dt, first) * n->anim_op;
    sx = chan(n, CH_SCALE, p->scale[0], f->dt, first) * n->anim_sc;
    sy = p->scale[1] * (p->scale[0] != 0 ? sx / (p->scale[0] * n->anim_sc) * n->anim_sc : n->anim_sc) * n->anim_sy;
    sx *= n->anim_sx;
    rot = (p->rot + n->anim_rot) * 3.14159265f / 180;
    bx += n->anim_dx, by += n->anim_dy;
    if (n->xb_expr >= 0) bx += (float)ui_expr_num(t, n->xb_expr);
    if (n->yb_expr >= 0) by += (float)ui_expr_num(t, n->yb_expr);
    n->ch_init = 1;

    pivx = p->pivot[0] * w, pivy = p->pivot[1] * h;
    {
        float cs = cosf(rot), sn = sinf(rot);

        local[0] = cs * sx, local[1] = -sn * sy, local[3] = sn * sx, local[4] = cs * sy;
        local[2] = bx + pivx - (local[0] * pivx + local[1] * pivy);
        local[5] = by + pivy - (local[3] * pivx + local[4] * pivy);
    }
    mat_mul(pm, local, m);
    sc = mat_scale(m);
    {
        float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;

        to_px(m, 0, 0, &c4[0][0], &c4[0][1]), to_px(m, w, 0, &c4[1][0], &c4[1][1]);
        to_px(m, w, h, &c4[2][0], &c4[2][1]), to_px(m, 0, h, &c4[3][0], &c4[3][1]);
        for (i = 0; i < 4; i++) {
            x0 = SDL_min(x0, c4[i][0]), y0 = SDL_min(y0, c4[i][1]), x1 = SDL_max(x1, c4[i][0]), y1 = SDL_max(y1, c4[i][1]);
        }
        n->box[0] = x0, n->box[1] = y0, n->box[2] = x1 - x0, n->box[3] = y1 - y0;
        SDL_memcpy(clip, pclip, sizeof clip);
        if (p->clip) clip_and(clip, x0, y0, x1, y1);
    }
    {
        const UiNode *par = n->parent >= 0 ? &t->node[n->parent] : NULL;

        n->lbox[0] = (par ? par->lbox[0] : 0) + bx, n->lbox[1] = (par ? par->lbox[1] : 0) + by, n->lbox[2] = w, n->lbox[3] = h;
    }
    n->drawn = t->frame, n->shown = 1, n->seq = ++f->seq;
    alpha *= clampf(op, 0, 1);
    if (alpha <= 0) return;
    SDL_memcpy(xf.m, m, sizeof m);
    SDL_memcpy(xf.clip, clip, sizeof clip);
    xf.alpha = alpha;
    switch (n->type) {
    case N_GROUP:
    case N_RECT: draw_rect(f, n, &xf, w, h, sc); break;
    case N_SHAPE: draw_shape(f, n, &xf, w, h, sc); break;
    case N_LINE: draw_line(f, n, &xf, sc); break;
    case N_IMAGE: draw_image(f, n, &xf, w, h); break;
    case N_NINE: draw_nine(f, n, &xf, w, h); break;
    case N_BAR: draw_bar(f, n, &xf, w, h, sc); break;
    case N_ARC: draw_arc(f, n, &xf, w, h, sc); break;
    case N_TEXT:
    case N_NUMBER: draw_text(f, n, &xf, w, h, sc); break;
    default: break;
    }
    if (n->child >= 0) {
        cw = w, chh = h;
        if (p->layout) {
            cw = w - p->pad[0] - p->pad[2], chh = h - p->pad[1] - p->pad[3];
            layout_slots(f, n, cw, chh);
        }
        walk_children(f, n, m, p->layout ? cw : w, p->layout ? chh : h, clip, alpha, p->layout != 0, n->parent < 0, &s_sp);
    }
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

static void anim_run(UiTheme *t, UiAnim *a, int shown, int hiding, float dt) {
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

static void screen_range(const UiTheme *t, int s, int *a, int *b) {
    *a = t->screen[s].root;
    *b = s + 1 < t->nscreen ? t->screen[s + 1].root : t->nnode;
}

static int screen_active(const UiTheme *t, int s) {
    return t->screen[s].shown || t->screen[s].show_t < t->screen[s].hide_dur;
}

void ui_frame(UiTheme *t, const UiView *view, float dt, UiDrawList *out) {
    t->wide = view->wide;
    Fr f;
    int s, i, a, b;
    uint8_t act[UI_MAX_SCREENS];

    out->nv = out->nb = out->overflow = 0;
    if (dt < 0) dt = 0;
    if (dt > 0.25f) dt = 0.25f;
    SDL_memset(&f, 0, sizeof f);
    f.t = t, f.d = out, f.v = *view, f.dt = dt;
    t->time += dt, t->frame++;
    ui_text_frame();
    for (s = 0; s < t->nscreen; s++) {
        act[s] = (uint8_t)screen_active(t, s);
        if (!act[s]) continue;
        t->screen[s].show_t += dt;
        screen_range(t, s, &a, &b);
        for (i = a; i < b; i++) {
            UiNode *n = &t->node[i];

            n->cur = n->base, n->closing = 0;
            n->anim_dx = n->anim_dy = n->anim_rot = 0, n->anim_op = n->anim_sc = n->anim_sx = n->anim_sy = 1;
        }
    }
    for (i = 0; i < t->nstate; i++) {
        const UiState *st = &t->state[i];
        int sc = t->node[st->node].screen;

        if (!act[sc] || (st->cond >= 0 && ui_expr_num(t, st->cond) == 0)) continue;
        for (s = 0; s < st->nr; s++) {
            SDL_memcpy((uint8_t *)&t->node[st->node].cur + st->r[s].off, (const uint8_t *)&st->patched + st->r[s].off, st->r[s].len);
        }
    }
    for (i = 0; i < t->nanim; i++) {
        int sc = t->node[t->anim[i].node].screen;

        if (act[sc]) anim_run(t, &t->anim[i], t->screen[sc].shown, !t->screen[sc].shown, dt);
    }
    for (s = 0; s < t->nscreen; s++) {
        const UiScreen *sr = &t->screen[s];
        UiNode *root = &t->node[sr->root];
        float k, m[6];
        int clip[4];

        if (!act[s] || sr->ch <= 0 || view->h <= 0) continue;
        k = view->h / sr->ch;
        t->k = k;
        m[0] = k, m[1] = 0, m[2] = view->x, m[3] = 0, m[4] = k, m[5] = view->y;
        root->cur.x = root->cur.y = 0, root->cur.xpct = root->cur.ypct = 0, root->cur.anchor = 0;
        root->cur.w = view->w / k, root->cur.h = sr->ch, root->cur.wpct = root->cur.hpct = 0;
        root->cur.stretch_x = root->cur.stretch_y = 0;
        clip[0] = clip[1] = 0, clip[2] = view->win_w, clip[3] = view->win_h;
        s_sp = 0;
        walk(&f, sr->root, m, root->cur.w, root->cur.h, clip, 1.0f, 0, 0);
        /* the nodes below keep walking with their own stacks */
    }
}

/* --- lifetime and screens --- */
void ui_drawlist_init(UiDrawList *d, int cap_v, int cap_b) {
    SDL_memset(d, 0, sizeof *d);
    d->v = SDL_malloc(sizeof *d->v * cap_v);
    d->b = SDL_malloc(sizeof *d->b * cap_b);
    d->cap_v = d->v ? cap_v : 0, d->cap_b = d->b ? cap_b : 0;
}

void ui_drawlist_free(UiDrawList *d) {
    SDL_free(d->v);
    SDL_free(d->b);
    SDL_memset(d, 0, sizeof *d);
}

static void tex_free(UiTex *tx) {
    if (tx == NULL) return;
    if (ui_tex_freed) ui_tex_freed(tx);
    SDL_free(tx->px);
    SDL_free(tx->pal); /* (and ix) */
    SDL_free(tx);
}

void ui_theme_free(UiTheme *t) {
    int i;

    if (t == NULL) return;
    for (i = 0; i < t->nexpr; i++) SDL_free(t->expr[i].str);
    for (i = 0; i < t->nseg; i++) SDL_free(t->seg[i].lit);
    for (i = 0; i < t->ntex; i++) tex_free(t->tex[i]), SDL_free(t->tex_path[i]);
    for (i = 0; i < t->ngrad; i++) tex_free(t->grad[i]);
    for (i = 0; i < t->nfpool; i++) SDL_free(t->fpool[i]);
    ui_fonts_free(t);
    SDL_free(t->node);
    SDL_free(t->expr);
    SDL_free(t->seg);
    SDL_free(t->state);
    SDL_free(t->anim);
    SDL_free(t);
}

const char *ui_theme_id(const UiTheme *t) {
    return t->id;
}

int ui_screen_count(const UiTheme *t) {
    return t->nscreen;
}

const char *ui_screen_name(const UiTheme *t, int i) {
    return i >= 0 && i < t->nscreen ? t->screen[i].name : "";
}

int ui_screen_find(const UiTheme *t, const char *name) {
    int i;

    for (i = 0; i < t->nscreen; i++) {
        if (strcmp(t->screen[i].name, name) == 0) return i;
    }
    return -1;
}

/* ends a hide at once: the screen is hidden without playing its hide animations (another screen takes its place) */
void ui_screen_cut(UiTheme *t, int s) {
    int i, a, b;

    if (s < 0 || s >= t->nscreen || !screen_active(t, s)) return;
    ui_screen_show(t, s, 0);
    t->screen[s].hide_dur = 0;
    screen_range(t, s, &a, &b);
    for (i = 0; i < t->nanim; i++) {
        if (t->anim[i].node >= a && t->anim[i].node < b && t->anim[i].trigger == TR_HIDE) t->anim[i].running = 0;
    }
}

/* shown, or still playing its hide animations */
int ui_screen_active(const UiTheme *t, int s) {
    return s >= 0 && s < t->nscreen && screen_active(t, s);
}

int ui_screen_shown(const UiTheme *t, int s) {
    return s >= 0 && s < t->nscreen && t->screen[s].shown;
}

void ui_screen_show(UiTheme *t, int s, int on) {
    UiScreen *sr;
    int i, a, b;

    if (s < 0 || s >= t->nscreen) return;
    sr = &t->screen[s];
    on = on != 0;
    if (sr->shown == on) return;
    sr->shown = on, sr->show_t = 0;
    screen_range(t, s, &a, &b);
    if (on) {
        for (i = a; i < b; i++) t->node[i].ch_init = 0;
        sr->hide_dur = 0;
    }
    for (i = 0; i < t->nanim; i++) {
        UiAnim *an = &t->anim[i];

        if (an->node < a || an->node >= b) continue;
        if (an->trigger == TR_SHOW) an->running = on, an->time = 0;
        if (an->trigger == TR_WHEN && an->out > 0 && on) an->time = 0;
        if (an->trigger == TR_HIDE) {
            an->running = !on, an->time = 0;
            if (!on && an->dur > sr->hide_dur) sr->hide_dur = an->dur;
        }
    }
}

void ui_view_from_window(int win_w, int win_h, int wide, int integer_scale, UiView *v) {
    float aspect = wide ? 16.0f / 9.0f : 4.0f / 3.0f, w, h;

    if (win_h <= 0 || win_w <= 0) {
        SDL_memset(v, 0, sizeof *v);
        return;
    }
    if ((float)win_w / win_h > aspect) h = (float)win_h, w = h * aspect;
    else w = (float)win_w, h = w / aspect;
    if (integer_scale && h >= 240) {
        float s = floorf(h / 240);

        h = 240 * s, w = h * aspect;
    }
    v->w = w, v->h = h, v->x = floorf((win_w - w) / 2), v->y = floorf((win_h - h) / 2);
    v->win_w = win_w, v->win_h = win_h, v->wide = wide;
}

/* --- the editor's --- */
int ui_hit(const UiTheme *t, int screen, float px, float py, UiHit *hits, int max) {
    int a, b, i, n = 0;

    if (screen < 0 || screen >= t->nscreen) return 0;
    screen_range(t, screen, &a, &b);
    for (i = a; i < b; i++) {
        const UiNode *nd = &t->node[i];
        int j, at;

        if (nd->drawn != t->frame || !nd->shown) continue;
        if (px < nd->box[0] || py < nd->box[1] || px >= nd->box[0] + nd->box[2] || py >= nd->box[1] + nd->box[3]) continue;
        for (at = 0; at < n && t->node[hits[at].node].seq > nd->seq; at++) { /* drawn last = on top = first */
        }
        if (at >= max) continue;
        for (j = SDL_min(n, max - 1); j > at; j--) hits[j] = hits[j - 1];
        hits[at].node = i, SDL_memcpy(hits[at].box, nd->box, sizeof hits[at].box);
        if (n < max) n++;
    }
    return n;
}

int ui_node_box(const UiTheme *t, int node, float box[4]) {
    if (node < 0 || node >= t->nnode || t->node[node].drawn != t->frame || !t->node[node].shown) return 0;
    SDL_memcpy(box, t->node[node].box, 4 * sizeof(float));
    return 1;
}

const char *ui_node_path(const UiTheme *t, int node, char *buf, int n) {
    int chain[UI_MAX_DEPTH + 2], d = 0, i, o = 0;

    buf[0] = 0;
    if (node < 0 || node >= t->nnode) return buf;
    for (i = node; i >= 0 && t->node[i].parent >= 0 && d < UI_MAX_DEPTH + 2; i = t->node[i].parent) chain[d++] = i;
    while (d-- > 0) o += SDL_snprintf(buf + o, o < n ? (size_t)(n - o) : 0, "%s%s", o ? "/" : "", t->node[chain[d]].id);
    return buf;
}

int ui_node_find(const UiTheme *t, int screen, const char *path) {
    int n, i = 0;

    if (screen < 0 || screen >= t->nscreen) return -1;
    n = t->screen[screen].root;
    while (*path != 0) {
        char id[64];
        int l = 0, c;

        while (*path != 0 && *path != '/' && l < (int)sizeof id - 1) id[l++] = *path++;
        id[l] = 0;
        if (*path == '/') path++;
        for (c = t->node[n].child; c >= 0 && strcmp(t->node[c].id, id) != 0; c = t->node[c].next) {
        }
        if (c < 0) return -1;
        n = c, i++;
    }
    return i > 0 ? n : -1;
}

float ui_screen_canvas_h(const UiTheme *t, int screen) {
    return screen >= 0 && screen < t->nscreen ? t->screen[screen].ch : 240;
}

/* "tech.list[3].name" -> the def "tech.list[].name" and idx {3} */
int ui_binding_parse(const UiProvider *p, const char *name, int idx[2]) {
    char g[160];
    int o = 0, ni = 0, i;

    idx[0] = idx[1] = 0;
    for (; *name && o < (int)sizeof g - 3; name++) {
        if (*name == '[') {
            char *end;
            long v = SDL_strtol(name + 1, &end, 10);

            if (end == name + 1 || *end != ']' || ni >= 2) return -1;
            idx[ni++] = (int)v;
            g[o++] = '[', g[o++] = ']';
            name = end;
        } else {
            g[o++] = *name;
        }
    }
    g[o] = 0;
    for (i = 0; p != NULL && i < p->ndefs; i++) {
        if (strcmp(p->defs[i].name, g) == 0) return i;
    }
    return -1;
}
