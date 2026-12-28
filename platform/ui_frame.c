/* The UI runtime's frame (ui_int.h): the built theme walked once a frame, no allocation. States are applied, animations stepped,
   boxes laid out (anchors, stacks, grids), and every shown element turned into triangles.
   Here the frame and its walk; ui_frame_anim.c steps the animations, ui_frame_layout.c has the values and sizes, ui_frame_draw.c,
   ui_frame_bar.c and ui_frame_text.c draw. */
#include <SDL3/SDL.h>
#include <math.h>
#include "ui_frame_int.h"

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

static void to_px(const float m[6], float x, float y, float *ox, float *oy) {
    *ox = m[0] * x + m[1] * y + m[2];
    *oy = m[3] * x + m[4] * y + m[5];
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
    if (n->depth > UI_MAX_DEPTH || (!fr_vis(t, n) && !n->closing)) return;
    fr_update_value(f, n, first);
    if (inset) {
        pw -= t->safe[0] + t->safe[2], ph -= t->safe[1] + t->safe[3];
        ox = t->safe[0], oy = t->safe[1];
    }
    fr_size_of(f, n, pw, ph, &w, &h);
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
    bx = fr_chan(n, CH_X, bx, f->dt, first), by = fr_chan(n, CH_Y, by, f->dt, first);
    op = fr_chan(n, CH_OPACITY, p->opacity, f->dt, first) * n->anim_op;
    sx = fr_chan(n, CH_SCALE, p->scale[0], f->dt, first) * n->anim_sc;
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
        if (p->clip) fr_clip_and(clip, x0, y0, x1, y1);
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
    case N_RECT: fr_draw_rect(f, n, &xf, w, h, sc); break;
    case N_SHAPE: fr_draw_shape(f, n, &xf, w, h, sc); break;
    case N_LINE: fr_draw_line(f, n, &xf, sc); break;
    case N_IMAGE: fr_draw_image(f, n, &xf, w, h); break;
    case N_NINE: fr_draw_nine(f, n, &xf, w, h); break;
    case N_BAR: fr_draw_bar(f, n, &xf, w, h, sc); break;
    case N_ARC: fr_draw_arc(f, n, &xf, w, h, sc); break;
    case N_TEXT:
    case N_NUMBER: fr_draw_text(f, n, &xf, w, h, sc); break;
    default: break;
    }
    if (n->child >= 0) {
        cw = w, chh = h;
        if (p->layout) {
            cw = w - p->pad[0] - p->pad[2], chh = h - p->pad[1] - p->pad[3];
            fr_layout_slots(f, n, cw, chh);
        }
        walk_children(f, n, m, p->layout ? cw : w, p->layout ? chh : h, clip, alpha, p->layout != 0, n->parent < 0, &s_sp);
    }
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
        act[s] = (uint8_t)fr_screen_active(t, s);
        if (!act[s]) continue;
        t->screen[s].show_t += dt;
        fr_screen_range(t, s, &a, &b);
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

        if (act[sc]) fr_anim_run(t, &t->anim[i], t->screen[sc].shown, !t->screen[sc].shown, dt);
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
