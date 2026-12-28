/* The UI frame's values and sizes (ui_frame_int.h): what an element shows now, how large that makes it, and where a layout puts it. */
#include <SDL3/SDL.h>
#include <math.h>
#include "ui_frame_int.h"

/* --- values --- */
int fr_vis(UiTheme *t, const UiNode *n) {
    return n->cur.visible && (n->vis_expr < 0 || ui_expr_num(t, n->vis_expr) != 0);
}

static float ratio_of(UiTheme *t, const UiNode *n) {
    double v, m = 1;

    if (n->val_expr < 0) return 1;
    v = ui_expr_num(t, n->val_expr);
    if (n->max_expr >= 0) m = ui_expr_num(t, n->max_expr);
    return m > 0 ? clampf((float)(v / m), 0, 1) : 0;
}

void fr_update_value(Fr *f, UiNode *n, int first) {
    UiTheme *t = f->t;
    const UiProps *p = &n->cur;

    if (n->type == N_BAR || n->type == N_ARC) {
        float r = fr_chan(n, CH_VALUE, ratio_of(t, n), f->dt, first);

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

int fr_node_text(Fr *f, UiNode *n, char *buf, int nbuf, UiTex **imgs, int *at, int *nimg) {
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

UiTex *fr_node_img(Fr *f, UiNode *n) {
    if (n->img_expr >= 0) {
        UiValue v;

        SDL_memset(&v, 0, sizeof v);
        ui_expr_val(f->t, n->img_expr, &v);
        return v.type == UI_T_IMG ? v.img : NULL;
    }
    return n->cur.img;
}

void fr_frame_rect(Fr *f, UiNode *n, UiTex *tx, float r[4]) {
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
void fr_size_of(Fr *f, UiNode *n, float pw, float ph, float *w, float *h) {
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

        fr_node_text(f, n, buf, sizeof buf, im, at, &ni);
        *w += ui_text_width(f->t, p->font, px, buf, p->tracking * f->t->k) / f->t->k + ni * ui_text_line_h(f->t, p->font, px) / f->t->k * p->line_sp; /* its inline images too */
        if (p->maxw > 0 && *w > p->maxw) *w = p->maxw;
    } else if ((*w <= 0 || *h <= 0) && n->type == N_IMAGE) {
        UiTex *tx = fr_node_img(f, n);

        if (tx != NULL) {
            float r[4];

            fr_frame_rect(f, n, tx, r);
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
        fr_node_text(f, n, buf, sizeof buf, im, at, &ni);
        if (*w <= 0) *w = ui_text_width(f->t, p->font, px, buf, p->tracking * f->t->k) / f->t->k + ni * p->size;
        if (*h <= 0) *h = ui_text_line_h(f->t, p->font, px) / f->t->k * p->line_sp;
    }
    if (*w < 0) *w = 0;
    if (*h < 0) *h = 0;
}

void fr_layout_slots(Fr *f, UiNode *g, float cw, float chh) {
    const UiProps *p = &g->cur;
    int c, i = 0;
    float cx = p->pad[0], cy = p->pad[1], mw = 0, mh = 0, cur = 0;

    if (p->layout == 3) { /* grid: cells as large as the largest child */
        for (c = g->child; c >= 0; c = f->t->node[c].next) {
            float w, h;

            if (!fr_vis(f->t, &f->t->node[c])) continue;
            fr_size_of(f, &f->t->node[c], cw, chh, &w, &h);
            mw = SDL_max(mw, w), mh = SDL_max(mh, h);
        }
    }
    for (c = g->child; c >= 0; c = f->t->node[c].next) {
        UiNode *ch = &f->t->node[c];
        float w, h;

        if (!fr_vis(f->t, ch)) continue;
        fr_size_of(f, ch, cw, chh, &w, &h);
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
