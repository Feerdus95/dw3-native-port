/* A software rasteriser for the UI runtime's draw lists (platform/ui.h): the reference the tests compare against and the way a theme
   is looked at without a window. Premultiplied alpha over an RGBA8 buffer, bilinear or nearest sampling, a scissor per batch. */
#ifndef DW3_UI_RASTER_H
#define DW3_UI_RASTER_H

#include <math.h>
#include <SDL3/SDL.h>
#include "../platform/ui.h"

static void ui_rs_fetch(const UiTex *t, int x, int y, float out[4]) {
    const uint8_t *p;

    x = x < 0 ? 0 : x >= t->w ? t->w - 1 : x;
    y = y < 0 ? 0 : y >= t->h ? t->h - 1 : y;
    p = t->ix != NULL ? (const uint8_t *)&t->pal[t->ix[(size_t)y * t->w + x]] : t->px + ((size_t)y * t->w + x) * 4;
    out[0] = p[0] / 255.0f, out[1] = p[1] / 255.0f, out[2] = p[2] / 255.0f, out[3] = p[3] / 255.0f;
}

static void ui_rs_sample(const UiTex *t, float u, float v, float out[4]) {
    float fx = u * t->w - 0.5f, fy = v * t->h - 0.5f, a[4], b[4], c[4], d[4];
    int x = (int)floorf(fx), y = (int)floorf(fy), i;

    if (t->nearest || t->ix != NULL) {
        ui_rs_fetch(t, (int)floorf(u * t->w), (int)floorf(v * t->h), out);
        return;
    }
    fx -= x, fy -= y;
    ui_rs_fetch(t, x, y, a), ui_rs_fetch(t, x + 1, y, b), ui_rs_fetch(t, x, y + 1, c), ui_rs_fetch(t, x + 1, y + 1, d);
    for (i = 0; i < 4; i++) out[i] = (a[i] * (1 - fx) + b[i] * fx) * (1 - fy) + (c[i] * (1 - fx) + d[i] * fx) * fy;
}

/* px: w*h*4 bytes, drawn over (cleared by the caller) */
static void ui_rasterize(const UiDrawList *d, uint8_t *px, int w, int h) {
    int bi, i;

    for (bi = 0; bi < d->nb; bi++) {
        const UiBatch *b = &d->b[bi];
        int cx0 = b->clip[0] < 0 ? 0 : b->clip[0], cy0 = b->clip[1] < 0 ? 0 : b->clip[1];
        int cx1 = b->clip[0] + b->clip[2] > w ? w : b->clip[0] + b->clip[2], cy1 = b->clip[1] + b->clip[3] > h ? h : b->clip[1] + b->clip[3];

        for (i = b->first; i + 2 < b->first + b->count; i += 3) {
            const UiVtx *a = &d->v[i], *bb = &d->v[i + 1], *c = &d->v[i + 2];
            float minx = fminf(a->x, fminf(bb->x, c->x)), maxx = fmaxf(a->x, fmaxf(bb->x, c->x));
            float miny = fminf(a->y, fminf(bb->y, c->y)), maxy = fmaxf(a->y, fmaxf(bb->y, c->y));
            float den = (bb->y - c->y) * (a->x - c->x) + (c->x - bb->x) * (a->y - c->y);
            int x0 = (int)floorf(minx), x1 = (int)ceilf(maxx), y0 = (int)floorf(miny), y1 = (int)ceilf(maxy), x, y;

            if (fabsf(den) < 1e-9f) continue;
            if (x0 < cx0) x0 = cx0;
            if (y0 < cy0) y0 = cy0;
            if (x1 > cx1) x1 = cx1;
            if (y1 > cy1) y1 = cy1;
            for (y = y0; y < y1; y++) {
                for (x = x0; x < x1; x++) {
                    float pxl = x + 0.5f, pyl = y + 0.5f;
                    float l0 = ((bb->y - c->y) * (pxl - c->x) + (c->x - bb->x) * (pyl - c->y)) / den;
                    float l1 = ((c->y - a->y) * (pxl - c->x) + (a->x - c->x) * (pyl - c->y)) / den, l2 = 1 - l0 - l1;
                    float s[4], vc[4], o[4];
                    uint8_t *q;
                    int k;

                    if (l0 < -1e-4f || l1 < -1e-4f || l2 < -1e-4f) continue;
                    ui_rs_sample(b->tex, l0 * a->u + l1 * bb->u + l2 * c->u, l0 * a->v + l1 * bb->v + l2 * c->v, s);
                    for (k = 0; k < 4; k++) {
                        float ca = (float)((a->c >> (8 * k)) & 255), cb = (float)((bb->c >> (8 * k)) & 255), cc = (float)((c->c >> (8 * k)) & 255);

                        vc[k] = (l0 * ca + l1 * cb + l2 * cc) / 255.0f;
                    }
                    for (k = 0; k < 4; k++) o[k] = s[k] * vc[k];
                    q = px + ((size_t)y * w + x) * 4;
                    for (k = 0; k < 4; k++) {
                        float dst = q[k] / 255.0f, r = o[k] + dst * (1 - o[3]);

                        q[k] = (uint8_t)(r < 0 ? 0 : r > 1 ? 255 : r * 255 + 0.5f);
                    }
                }
            }
        }
    }
}

#endif
