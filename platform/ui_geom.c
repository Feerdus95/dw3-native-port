/* The UI runtime's triangles (ui_int.h): convex polygons filled and polylines stroked with a feathered edge (anti-aliased, or soft for
   shadows), textured quads; all into a draw list that merges what shares a texture and a clip. Points come in design units and go
   through the node's transform to window pixels, where the feather is measured. */
#include <SDL3/SDL.h>
#include <math.h>
#include "ui_int.h"

static uint8_t s_white_px[4] = {255, 255, 255, 255};
static UiTex s_white = {.w = 1, .h = 1, .px = s_white_px, .gen = 1};

UiTex *ui_white(void) {
    return &s_white;
}

uint32_t ui_premul(uint32_t c, float a) {
    float al = ((c >> 24) & 255) / 255.0f * (a < 0 ? 0 : a > 1 ? 1 : a);
    uint32_t r = (uint32_t)((c & 255) * al + 0.5f), g = (uint32_t)(((c >> 8) & 255) * al + 0.5f), b = (uint32_t)(((c >> 16) & 255) * al + 0.5f);

    return r | g << 8 | b << 16 | (uint32_t)(al * 255 + 0.5f) << 24;
}

static UiVtx *tris(UiDrawList *d, UiTex *tex, const int clip[4], int n) {
    UiBatch *b = d->nb > 0 ? &d->b[d->nb - 1] : NULL;

    if (clip[2] <= 0 || clip[3] <= 0) return NULL;
    if (d->nv + n * 3 > d->cap_v) {
        d->overflow += n;
        return NULL;
    }
    if (b == NULL || b->tex != tex || SDL_memcmp(b->clip, clip, sizeof b->clip) != 0) {
        if (d->nb >= d->cap_b) {
            d->overflow += n;
            return NULL;
        }
        b = &d->b[d->nb++];
        b->first = d->nv, b->count = 0, b->tex = tex;
        SDL_memcpy(b->clip, clip, sizeof b->clip);
    }
    b->count += n * 3;
    d->nv += n * 3;
    return &d->v[d->nv - n * 3];
}

static void xf_pt(const UiXf *xf, float x, float y, float *ox, float *oy) {
    *ox = xf->m[0] * x + xf->m[1] * y + xf->m[2];
    *oy = xf->m[3] * x + xf->m[4] * y + xf->m[5];
}

static UiVtx vx(float x, float y, float u, float v, uint32_t c) {
    UiVtx r = {x, y, u, v, c};
    return r;
}

/* A gradient's coordinate for a point of the box: 0 at its start, 1 at its end, along the angle */
static float grad_t(const UiPaint *p, const float box[4], float x, float y) {
    float a = p->angle * 3.14159265f / 180, dx = cosf(a), dy = sinf(a);
    float ext = fabsf(box[2] * dx) + fabsf(box[3] * dy);
    float cx = box[0] + box[2] / 2, cy = box[1] + box[3] / 2;

    return ext > 0 ? ((x - cx) * dx + (y - cy) * dy) / ext + 0.5f : 0.5f;
}

void ui_poly_fill(UiDrawList *d, const UiXf *xf, const float (*p)[2], int n, const UiPaint *paint, const float box[4], float feather) {
    float q[64][2], nr[64][2], u[64], area = 0;
    uint32_t c, c0;
    UiTex *tex;
    UiVtx *v;
    int i;

    if (paint == NULL || paint->kind == 0 || n < 3 || n > 64 || xf->alpha <= 0) return;
    for (i = 0; i < n; i++) {
        xf_pt(xf, p[i][0], p[i][1], &q[i][0], &q[i][1]);
        u[i] = paint->kind == 2 ? grad_t(paint, box, p[i][0], p[i][1]) : 0.5f;
    }
    for (i = 0; i < n; i++) {
        area += q[i][0] * q[(i + 1) % n][1] - q[(i + 1) % n][0] * q[i][1];
    }
    if (fabsf(area) < 1e-4f) return;
    if (paint->kind == 2 && paint->tex != NULL) {
        tex = paint->tex, c = ui_premul(0xFFFFFFFFu, xf->alpha);
    } else {
        tex = &s_white, c = ui_premul(paint->s[0].c, xf->alpha);
    }
    c0 = 0;
    /* the outward normal at each point: the mean of its two edges', lengthened at sharp corners (up to 2) */
    for (i = 0; i < n; i++) {
        int a = (i + n - 1) % n, b = (i + 1) % n;
        float e0x = q[i][0] - q[a][0], e0y = q[i][1] - q[a][1], e1x = q[b][0] - q[i][0], e1y = q[b][1] - q[i][1];
        float l0 = sqrtf(e0x * e0x + e0y * e0y), l1 = sqrtf(e1x * e1x + e1y * e1y), mx, my, dd;
        float s = area > 0 ? 1.0f : -1.0f; /* the edges' outward side */

        if (l0 > 0) e0x /= l0, e0y /= l0;
        if (l1 > 0) e1x /= l1, e1y /= l1;
        mx = s * (e0y + e1y) / 2, my = -s * (e0x + e1x) / 2;
        dd = mx * mx + my * my;
        if (dd > 1e-6f) {
            float k = 1.0f / (dd < 0.25f ? 0.25f : dd);

            mx *= k, my *= k;
        }
        nr[i][0] = mx, nr[i][1] = my;
    }
    if (feather <= 0) feather = 1;
    v = tris(d, tex, xf->clip, (n - 2) + n * 2);
    if (v == NULL) return;
    for (i = 1; i + 1 < n; i++) {
        *v++ = vx(q[0][0] - nr[0][0] * feather / 2, q[0][1] - nr[0][1] * feather / 2, u[0], 0.5f, c);
        *v++ = vx(q[i][0] - nr[i][0] * feather / 2, q[i][1] - nr[i][1] * feather / 2, u[i], 0.5f, c);
        *v++ = vx(q[i + 1][0] - nr[i + 1][0] * feather / 2, q[i + 1][1] - nr[i + 1][1] * feather / 2, u[i + 1], 0.5f, c);
    }
    for (i = 0; i < n; i++) {
        int j = (i + 1) % n;
        UiVtx ai = vx(q[i][0] - nr[i][0] * feather / 2, q[i][1] - nr[i][1] * feather / 2, u[i], 0.5f, c);
        UiVtx aj = vx(q[j][0] - nr[j][0] * feather / 2, q[j][1] - nr[j][1] * feather / 2, u[j], 0.5f, c);
        UiVtx bi = vx(q[i][0] + nr[i][0] * feather / 2, q[i][1] + nr[i][1] * feather / 2, u[i], 0.5f, c0);
        UiVtx bj = vx(q[j][0] + nr[j][0] * feather / 2, q[j][1] + nr[j][1] * feather / 2, u[j], 0.5f, c0);

        *v++ = ai, *v++ = bi, *v++ = bj;
        *v++ = ai, *v++ = bj, *v++ = aj;
    }
}

void ui_poly_stroke(UiDrawList *d, const UiXf *xf, const float (*p)[2], int n, int closed, float w, uint32_t col, float feather) {
    float q[130][2], nr[130][2];
    uint32_t c = ui_premul(col, xf->alpha), c0 = 0;
    int i, segs = closed ? n : n - 1;
    UiVtx *v;

    if (n < 2 || n > 128 || w <= 0 || xf->alpha <= 0 || ((col >> 24) & 255) == 0) return;
    if (feather <= 0) feather = 1;
    for (i = 0; i < n; i++) {
        xf_pt(xf, p[i][0], p[i][1], &q[i][0], &q[i][1]);
    }
    for (i = 0; i < n; i++) {
        int a = closed ? (i + n - 1) % n : i > 0 ? i - 1 : i, b = closed ? (i + 1) % n : i + 1 < n ? i + 1 : i;
        float e0x = q[i][0] - q[a][0], e0y = q[i][1] - q[a][1], e1x = q[b][0] - q[i][0], e1y = q[b][1] - q[i][1];
        float l0 = sqrtf(e0x * e0x + e0y * e0y), l1 = sqrtf(e1x * e1x + e1y * e1y), mx, my, dd;

        if (l0 > 0) e0x /= l0, e0y /= l0;
        if (l1 > 0) e1x /= l1, e1y /= l1;
        if (l0 == 0) e0x = e1x, e0y = e1y;
        if (l1 == 0) e1x = e0x, e1y = e0y;
        mx = -(e0y + e1y) / 2, my = (e0x + e1x) / 2;
        dd = mx * mx + my * my;
        if (dd > 1e-6f) {
            float k = 1.0f / (dd < 0.25f ? 0.25f : dd);

            mx *= k, my *= k;
        }
        nr[i][0] = mx, nr[i][1] = my;
    }
    if (w < 1) { /* thinner than a pixel: a pixel, fainter */
        c = ui_premul(col, xf->alpha * w);
        w = 1;
    }
    v = tris(d, &s_white, xf->clip, segs * 6);
    if (v == NULL) return;
    for (i = 0; i < segs; i++) {
        int j = (i + 1) % n;
        float hw = w / 2, hf = w / 2 + feather;
        UiVtx ip = vx(q[i][0] + nr[i][0] * hw, q[i][1] + nr[i][1] * hw, .5f, .5f, c), in = vx(q[i][0] - nr[i][0] * hw, q[i][1] - nr[i][1] * hw, .5f, .5f, c);
        UiVtx jp = vx(q[j][0] + nr[j][0] * hw, q[j][1] + nr[j][1] * hw, .5f, .5f, c), jn = vx(q[j][0] - nr[j][0] * hw, q[j][1] - nr[j][1] * hw, .5f, .5f, c);
        UiVtx fip = vx(q[i][0] + nr[i][0] * hf, q[i][1] + nr[i][1] * hf, .5f, .5f, c0), fin = vx(q[i][0] - nr[i][0] * hf, q[i][1] - nr[i][1] * hf, .5f, .5f, c0);
        UiVtx fjp = vx(q[j][0] + nr[j][0] * hf, q[j][1] + nr[j][1] * hf, .5f, .5f, c0), fjn = vx(q[j][0] - nr[j][0] * hf, q[j][1] - nr[j][1] * hf, .5f, .5f, c0);

        *v++ = ip, *v++ = in, *v++ = jn;
        *v++ = ip, *v++ = jn, *v++ = jp;
        *v++ = fip, *v++ = ip, *v++ = jp;
        *v++ = fip, *v++ = jp, *v++ = fjp;
        *v++ = in, *v++ = fin, *v++ = fjn;
        *v++ = in, *v++ = fjn, *v++ = jn;
    }
}

void ui_quad_tex(UiDrawList *d, const UiXf *xf, const float r[4], const float uv[4], UiTex *tex, uint32_t col) {
    float x[4], y[4];
    uint32_t c = ui_premul(col, xf->alpha);
    UiVtx *v;

    if (r[2] == 0 || r[3] == 0 || xf->alpha <= 0) return;
    xf_pt(xf, r[0], r[1], &x[0], &y[0]);
    xf_pt(xf, r[0] + r[2], r[1], &x[1], &y[1]);
    xf_pt(xf, r[0] + r[2], r[1] + r[3], &x[2], &y[2]);
    xf_pt(xf, r[0], r[1] + r[3], &x[3], &y[3]);
    if (xf->m[1] == 0 && xf->m[3] == 0) { /* not turned: whole pixels, so edges stay sharp */
        x[0] = x[3] = SDL_roundf(x[0]), x[1] = x[2] = SDL_roundf(x[1]);
        y[0] = y[1] = SDL_roundf(y[0]), y[2] = y[3] = SDL_roundf(y[2]);
    }
    v = tris(d, tex ? tex : &s_white, xf->clip, 2);
    if (v == NULL) return;
    *v++ = vx(x[0], y[0], uv[0], uv[1], c), *v++ = vx(x[1], y[1], uv[2], uv[1], c), *v++ = vx(x[2], y[2], uv[2], uv[3], c);
    *v++ = vx(x[0], y[0], uv[0], uv[1], c), *v++ = vx(x[2], y[2], uv[2], uv[3], c), *v++ = vx(x[3], y[3], uv[0], uv[3], c);
}

/* A convex polygon (design units) textured from the box r, whose corners take the uv rectangle: a picture with its corners cut */
void ui_poly_tex(UiDrawList *d, const UiXf *xf, const float (*p)[2], int n, const float r[4], const float uv[4], UiTex *tex, uint32_t col) {
    UiVtx a[16];
    uint32_t c = ui_premul(col, xf->alpha);
    UiVtx *v;
    int i;

    if (n < 3 || n > 16 || r[2] == 0 || r[3] == 0 || xf->alpha <= 0) return;
    for (i = 0; i < n; i++) {
        float x, y;

        xf_pt(xf, p[i][0], p[i][1], &x, &y);
        if (xf->m[1] == 0 && xf->m[3] == 0) x = SDL_roundf(x), y = SDL_roundf(y); /* not turned: whole pixels */
        a[i] = vx(x, y, uv[0] + (p[i][0] - r[0]) / r[2] * (uv[2] - uv[0]), uv[1] + (p[i][1] - r[1]) / r[3] * (uv[3] - uv[1]), c);
    }
    v = tris(d, tex ? tex : &s_white, xf->clip, n - 2);
    if (v == NULL) return;
    for (i = 1; i < n - 1; i++) *v++ = a[0], *v++ = a[i], *v++ = a[i + 1];
}

void ui_quad_px(UiDrawList *d, const int clip[4], float x0, float y0, float x1, float y1, const float uv[4], UiTex *tex, uint32_t c) {
    UiVtx *v = tris(d, tex, clip, 2);

    if (v == NULL) return;
    *v++ = vx(x0, y0, uv[0], uv[1], c), *v++ = vx(x1, y0, uv[2], uv[1], c), *v++ = vx(x1, y1, uv[2], uv[3], c);
    *v++ = vx(x0, y0, uv[0], uv[1], c), *v++ = vx(x1, y1, uv[2], uv[3], c), *v++ = vx(x0, y1, uv[0], uv[3], c);
}

/* A rectangle's outline with its corners rounded (radii tl, tr, br, bl), clockwise on screen; k = pixels a unit, for how many points */
int ui_round_rect(const float r[4], const float rad[4], float k, float (*out)[2], int max) {
    static const float cx[4] = {0, 1, 1, 0}, cy[4] = {0, 0, 1, 1}, a0[4] = {180, 270, 0, 90};
    int n = 0, c, i;

    for (c = 0; c < 4; c++) {
        float rr = rad[c], lim = (r[2] < r[3] ? r[2] : r[3]) / 2;
        float ox, oy;
        int steps;

        if (rr > lim) rr = lim;
        if (rr < 0) rr = 0;
        ox = r[0] + cx[c] * r[2] + (cx[c] > 0 ? -rr : rr);
        oy = r[1] + cy[c] * r[3] + (cy[c] > 0 ? -rr : rr);
        steps = rr * k < 1 ? 0 : (int)SDL_ceilf(rr * k / 2);
        if (steps > 12) steps = 12;
        if (steps == 0) {
            if (n < max) out[n][0] = r[0] + cx[c] * r[2], out[n][1] = r[1] + cy[c] * r[3], n++;
            continue;
        }
        for (i = 0; i <= steps && n < max; i++) {
            float a = (a0[c] + 90.0f * i / steps) * 3.14159265f / 180;

            out[n][0] = ox + cosf(a) * rr, out[n][1] = oy + sinf(a) * rr, n++;
        }
    }
    return n;
}
