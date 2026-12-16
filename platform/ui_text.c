/* The UI runtime's text (ui_int.h): TTF/OTF fonts through stb_truetype, glyphs put into atlases on first use, one atlas set per
   font and pixel size (so text is rasterised at the size it is shown, never scaled). An atlas not used for a while goes. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_int.h"
#pragma clang diagnostic ignored "-Wunused-function"
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb/stb_truetype.h"

#define ATLAS 1024
#define GLYPHS 4096 /* a page's table, a power of two */
#define MAX_ATLAS 48

typedef struct {
    unsigned cp;
    int page;
    short x, y, w, h, xoff, yoff;
    float adv;
} Glyph;

typedef struct {
    const UiFont *font;
    int px, used, npage;
    float scale, ascent, descent, gap;
    UiTex *page[4];
    int sx, sy, sh; /* the shelf being filled, on the last page */
    Glyph g[GLYPHS];
    int ng;
} Atlas;

static Atlas *s_atlas[MAX_ATLAS];
int ui_text_new_glyphs, ui_text_new_atlases; /* made since the last frame's log (ui_game.c) */
static int s_frame;
void (*ui_tex_freed)(UiTex *t);
const uint8_t *(*ui_button_image)(int nn, int *w, int *h, int *pitch);

static void atlas_free(Atlas *a) {
    int i;

    for (i = 0; i < a->npage; i++) {
        if (ui_tex_freed) ui_tex_freed(a->page[i]);
        SDL_free(a->page[i]->px);
        SDL_free(a->page[i]);
    }
    SDL_free(a);
}

int ui_font_load(UiTheme *t, const char *id, const char *path, char *err, int nerr) {
    size_t size;
    UiFont *f;

    if (t->nfont >= UI_MAX_FONTS) return SDL_snprintf(err, nerr, "more than %d fonts", UI_MAX_FONTS), 0;
    f = &t->font[t->nfont];
    SDL_memset(f, 0, sizeof *f);
    SDL_strlcpy(f->id, id, sizeof f->id);
    if (strncmp(path, "disc:font/", 10) == 0) {
        f->disc = SDL_atoi(path + 10);
        f->pal = SDL_strchr(path, '@') ? SDL_atoi(SDL_strchr(path, '@') + 1) : 0;
        if (f->disc < 1 || f->disc > 3 || f->pal < 0 || f->pal > 7) return SDL_snprintf(err, nerr, "the game's fonts are disc:font/1 to 3, palettes @0 to @7"), 0;
        if (!ui_disc_font_ok()) return SDL_snprintf(err, nerr, "no game data (data/files and data/SLES_039.36 next to the program)"), 0;
        t->nfont++;
        return 1;
    }
    f->data = SDL_LoadFile(path, &size);
    if (f->data == NULL) return SDL_snprintf(err, nerr, "can't read '%s'", path), 0;
    f->info = SDL_calloc(1, sizeof(stbtt_fontinfo));
    if (f->info == NULL || stbtt_GetNumberOfFonts(f->data) < 1 || !stbtt_InitFont(f->info, f->data, stbtt_GetFontOffsetForIndex(f->data, 0))) {
        SDL_free(f->info);
        SDL_free(f->data);
        return SDL_snprintf(err, nerr, "'%s' is not a TrueType/OpenType font", path), 0;
    }
    t->nfont++;
    return 1;
}

void ui_fonts_free(UiTheme *t) {
    int i, j;

    for (i = 0; i < t->nfont; i++) {
        for (j = 0; j < MAX_ATLAS; j++) {
            if (s_atlas[j] != NULL && s_atlas[j]->font == &t->font[i]) {
                atlas_free(s_atlas[j]);
                s_atlas[j] = NULL;
            }
        }
        SDL_free(t->font[i].info);
        SDL_free(t->font[i].data);
    }
    t->nfont = 0;
}

static Atlas *atlas(UiTheme *t, int font, float pxf) {
    int px = (int)(pxf + 0.5f), i, free_at = -1, old = -1;
    const UiFont *f;
    Atlas *a;
    int asc, desc, gap;

    if (font < 0 || font >= t->nfont || px < 1) return NULL;
    if (px > 512) px = 512;
    f = &t->font[font];
    for (i = 0; i < MAX_ATLAS; i++) {
        if (s_atlas[i] == NULL) {
            if (free_at < 0) free_at = i;
        } else if (s_atlas[i]->font == f && s_atlas[i]->px == px) {
            s_atlas[i]->used = s_frame;
            return s_atlas[i];
        } else if (old < 0 || s_atlas[i]->used < s_atlas[old]->used) {
            old = i;
        }
    }
    if (free_at < 0) { /* full: the one used longest ago makes room */
        atlas_free(s_atlas[old]);
        s_atlas[old] = NULL;
        free_at = old;
    }
    a = SDL_calloc(1, sizeof *a);
    if (a == NULL) return NULL;
    a->font = f, a->px = px, a->used = s_frame, ui_text_new_atlases++;
    if (f->disc) { /* size 12: one unit per original pixel; the lines are 14, 11 and 9 high */
        static const float LINE[4] = {0, 14, 11, 9};

        a->scale = px / 12.0f;
        a->ascent = 10 * a->scale, a->descent = (10 - LINE[f->disc]) * a->scale;
    } else {
        a->scale = stbtt_ScaleForPixelHeight(f->info, (float)px);
        stbtt_GetFontVMetrics(f->info, &asc, &desc, &gap);
        a->ascent = asc * a->scale, a->descent = desc * a->scale, a->gap = gap * a->scale;
    }
    s_atlas[free_at] = a;
    return a;
}

static UiTex *page_new(Atlas *a) {
    UiTex *tx;

    if (a->npage >= 4) return NULL;
    tx = ui_tex_new(ATLAS, ATLAS);
    if (tx == NULL) return NULL;
    a->page[a->npage++] = tx;
    a->sx = 1, a->sy = 1, a->sh = 0;
    return tx;
}

/* room for a w x h glyph on the atlas' shelves; NULL: no more pages */
static UiTex *shelf(Atlas *a, Glyph *g, int w, int h) {
    if (a->npage == 0 && page_new(a) == NULL) return NULL;
    if (a->sx + w + 1 > ATLAS) a->sx = 1, a->sy += a->sh + 1, a->sh = 0;
    if (a->sy + h + 1 > ATLAS && page_new(a) == NULL) return NULL;
    g->page = a->npage - 1, g->x = (short)a->sx, g->y = (short)a->sy, g->w = (short)w, g->h = (short)h;
    a->sx += w + 1;
    if (h > a->sh) a->sh = h;
    a->page[g->page]->gen++;
    {
        UiTex *p = a->page[g->page];

        p->dy0 = SDL_min(p->dy0, g->y), p->dy1 = SDL_max(p->dy1, g->y + h);
    }
    return a->page[g->page];
}

/* A button prompt's picture in an icon's place: square, as tall as the icon and centred on it (as gpu_draw.c), shrunk by
   averaging, premultiplied */
static const Glyph *button_glyph(Atlas *a, Glyph *g, const UiDiscGlyph *d, const uint8_t *img, int iw, int ih, int pitch) {
    const int side = (int)(d->h * a->scale + 0.5f);
    UiTex *pg;
    int x, y, i, j, k;

    g->xoff = (short)SDL_roundf((d->dx + (d->w - d->h) / 2.0f) * a->scale), g->yoff = (short)SDL_roundf(d->dy * a->scale - a->ascent);
    if (side <= 0 || side >= ATLAS || (pg = shelf(a, g, side, side)) == NULL) return g;
    for (y = 0; y < side; y++) {
        for (x = 0; x < side; x++) {
            const int x0 = x * iw / side, y0 = y * ih / side, x1 = SDL_max((x + 1) * iw / side, x0 + 1), y1 = SDL_max((y + 1) * ih / side, y0 + 1);
            unsigned sum[4] = {0, 0, 0, 0}, n = (unsigned)((x1 - x0) * (y1 - y0));
            uint8_t *out = pg->px + ((size_t)(g->y + y) * ATLAS + g->x + x) * 4;

            for (j = y0; j < y1; j++) {
                for (i = x0; i < x1; i++) {
                    const uint8_t *p = img + (size_t)j * pitch + i * 4;

                    for (k = 0; k < 3; k++) sum[k] += p[k] * p[3] / 255;
                    sum[3] += p[3];
                }
            }
            for (k = 0; k < 4; k++) out[k] = (uint8_t)(sum[k] / n);
        }
    }
    return g;
}

/* A glyph of one of the game's fonts, scaled up without filtering, in its own colours */
static const Glyph *disc_glyph(Atlas *a, Glyph *g, unsigned cp) {
    UiDiscGlyph d;
    UiTex *pg;
    int w, h, x, y;

    if (!ui_disc_glyph(a->font->disc, a->font->pal, cp, &d)) {
        if (cp != ' ') return NULL;
        memset(&d, 0, sizeof d), d.advance = 4;
    }
    g->cp = cp, g->page = -1, a->ng++, ui_text_new_glyphs++;
    g->adv = d.advance * a->scale;
    if (cp > UI_ICON && cp <= UI_ICON + 0x3A && ui_button_image != NULL) {
        int iw, ih, pitch;
        const uint8_t *img = ui_button_image((int)(cp - UI_ICON), &iw, &ih, &pitch);

        if (img != NULL) return button_glyph(a, g, &d, img, iw, ih, pitch);
    }
    w = (int)(d.w * a->scale + 0.5f), h = (int)(d.h * a->scale + 0.5f);
    g->xoff = (short)SDL_roundf(d.dx * a->scale), g->yoff = (short)SDL_roundf(d.dy * a->scale - a->ascent);
    if (cp == ' ' || w <= 0 || h <= 0 || w >= ATLAS || h >= ATLAS || (pg = shelf(a, g, w, h)) == NULL) return g;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint32_t c = d.px[(y * d.h / h) * UI_DISC_CELL + x * d.w / w];

            memcpy(pg->px + ((size_t)(g->y + y) * ATLAS + g->x + x) * 4, &c, 4);
        }
    }
    return g;
}

static const Glyph *glyph(Atlas *a, unsigned cp) {
    unsigned h = (cp * 2654435761u) & (GLYPHS - 1);
    stbtt_fontinfo *info = a->font->info;
    int x0, y0, x1, y1, w, hh, adv, lsb, gi;
    Glyph *g;
    UiTex *pg;

    while (a->g[h].cp != 0) {
        if (a->g[h].cp == cp) return &a->g[h];
        h = (h + 1) & (GLYPHS - 1);
    }
    if (a->ng >= GLYPHS * 3 / 4) return NULL;
    g = &a->g[h];
    if (a->font->disc) return disc_glyph(a, g, cp);
    gi = stbtt_FindGlyphIndex(info, (int)cp);
    if (gi == 0 && cp != ' ') return NULL;
    SDL_memset(g, 0, sizeof *g);
    g->cp = cp, g->page = -1;
    stbtt_GetGlyphHMetrics(info, gi, &adv, &lsb);
    g->adv = adv * a->scale;
    stbtt_GetGlyphBitmapBox(info, gi, a->scale, a->scale, &x0, &y0, &x1, &y1);
    w = x1 - x0, hh = y1 - y0;
    a->ng++, ui_text_new_glyphs++;
    if (w <= 0 || hh <= 0) return g; /* a space */
    if ((pg = shelf(a, g, w, hh)) == NULL) return g;
    {
        unsigned char *bm = SDL_malloc((size_t)w * hh);
        int x, y;

        if (bm == NULL) return g;
        stbtt_MakeGlyphBitmap(info, bm, w, hh, w, a->scale, a->scale, gi);
        for (y = 0; y < hh; y++) {
            for (x = 0; x < w; x++) {
                uint8_t v = bm[y * w + x], *p = pg->px + ((size_t)(g->y + y) * ATLAS + g->x + x) * 4;

                p[0] = p[1] = p[2] = p[3] = v;
            }
        }
        SDL_free(bm);
    }
    g->xoff = (short)x0, g->yoff = (short)y0;
    return g;
}

static unsigned utf8(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c = *p;
    int n = c < 0x80 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3, i;

    if (n) c &= 0x3F >> n;
    for (i = 1; i <= n; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            *s += i;
            return 0xFFFD;
        }
        c = c << 6 | (p[i] & 0x3F);
    }
    *s += n + 1;
    return c;
}

/* the font that has cp: the asked one, or a theme font marked as fallback (id starting with "fallback") */
static Atlas *for_cp(UiTheme *t, int font, float px, unsigned cp, const Glyph **g) {
    Atlas *a = atlas(t, font, px);
    int i;

    if (a != NULL && (*g = glyph(a, cp)) != NULL) return a;
    for (i = 0; i < t->nfont; i++) {
        if (i != font && strncmp(t->font[i].id, "fallback", 8) == 0 && (a = atlas(t, i, px)) != NULL && (*g = glyph(a, cp)) != NULL) return a;
    }
    *g = NULL;
    return NULL;
}

int ui_font_has(UiTheme *t, int font, unsigned cp) {
    const Glyph *g;

    return for_cp(t, font, 16, cp, &g) != NULL;
}

float ui_text_line_h(UiTheme *t, int font, float px) {
    Atlas *a = atlas(t, font, px);

    return a != NULL ? a->ascent - a->descent + a->gap : px;
}

float ui_text_ascent(UiTheme *t, int font, float px) {
    Atlas *a = atlas(t, font, px);

    return a != NULL ? a->ascent : px * 0.8f;
}

float ui_text_width(UiTheme *t, int font, float px, const char *s, float tracking) {
    float w = 0;
    unsigned prev = 0;
    Atlas *pa = NULL;

    while (*s) {
        unsigned cp = utf8(&s);
        const Glyph *g;
        Atlas *a = for_cp(t, font, px, cp, &g);

        if (a == NULL) continue;
        if (pa == a && prev && !a->font->disc) w += stbtt_GetCodepointKernAdvance(a->font->info, (int)prev, (int)cp) * a->scale;
        w += SDL_roundf(g->adv) + tracking;
        prev = cp, pa = a;
    }
    return w;
}

void ui_text_draw(UiDrawList *d, UiTheme *t, int font, float px, const char *s, float x, float y, uint32_t c, float tracking, const int clip[4]) {
    unsigned prev = 0;
    Atlas *pa = NULL;

    x = SDL_roundf(x), y = SDL_roundf(y);
    while (*s) {
        unsigned cp = utf8(&s);
        const Glyph *g;
        Atlas *a = for_cp(t, font, px, cp, &g);

        if (a == NULL) continue;
        if (pa == a && prev && !a->font->disc) x += SDL_roundf(stbtt_GetCodepointKernAdvance(a->font->info, (int)prev, (int)cp) * a->scale);
        if (g->page >= 0 && x + g->xoff < clip[0] + clip[2] && x + g->xoff + g->w > clip[0]) {
            const float inv = 1.0f / ATLAS;
            float uv[4] = {g->x * inv, g->y * inv, (g->x + g->w) * inv, (g->y + g->h) * inv};

            ui_quad_px(d, clip, x + g->xoff, y + g->yoff, x + g->xoff + g->w, y + g->yoff + g->h, uv, a->page[g->page], c);
        }
        x += SDL_roundf(g->adv) + tracking;
        prev = cp, pa = a;
    }
}

void ui_text_flush(void) {
    int i;

    for (i = 0; i < MAX_ATLAS; i++) {
        if (s_atlas[i] != NULL) atlas_free(s_atlas[i]);
        s_atlas[i] = NULL;
    }
}

void ui_text_frame(void) {
    int i;

    s_frame++;
    for (i = 0; i < MAX_ATLAS; i++) {
        if (s_atlas[i] != NULL && s_frame - s_atlas[i]->used > 600) {
            atlas_free(s_atlas[i]);
            s_atlas[i] = NULL;
        }
    }
}

/* A line's width in theme units in the theme's font f1 at size 12 (an estimate before the first frame or without that font) */
float ui_text_width_f1(UiTheme *t, const char *s) {
    int i;

    if (t->k > 0) {
        for (i = 0; i < t->nfont; i++) {
            if (SDL_strcmp(t->font[i].id, "f1") == 0) return ui_text_width(t, i, 12 * t->k, s, 0) / t->k;
        }
    }
    return (float)SDL_strlen(s) * 6.2f;
}
