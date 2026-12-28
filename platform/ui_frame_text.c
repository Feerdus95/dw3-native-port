/* The UI frame's texts (ui_frame_int.h): lines broken, aligned, scrolled, with their shadow, outline and inline images. */
#include <SDL3/SDL.h>
#include "ui_frame_int.h"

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

void fr_draw_text(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc) {
    UiTheme *t = f->t;
    const UiProps *p = &n->cur;
    char buf[512];
    UiTex *im[4];
    int at[4], ni, nl, i, clip[4];
    float px = p->size * sc, lh, asc, W = w * sc, H = h * sc, x0 = xf->m[2], y0 = xf->m[5], track = p->tracking * sc, ytop;
    Line ln[16];
    uint32_t col;

    if (t->nfont == 0 || px < 1) return;
    fr_node_text(f, n, buf, sizeof buf, im, at, &ni);
    if (buf[0] == 0 && ni == 0) return;
    SDL_memcpy(clip, xf->clip, sizeof clip);
    if (p->overflow == 1 || p->overflow == 3) fr_clip_and(clip, x0, y0, x0 + W, y0 + H);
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
