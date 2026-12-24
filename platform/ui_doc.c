/* The UI runtime's documents (ui_int.h): a theme folder read, checked and built into nodes once. Components are expanded where they
   are used (their parameters put into the strings), tokens ("$name") replaced, images and fonts loaded. Every error names the file,
   the element's path and the property; a theme with one is not used (ui_theme_load gives NULL). */
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "json.h"
#include "ui_int.h"

#define MAX_COMP 256
#define MAX_PARAM 16
#define MAX_ROOTS 512

const char *const UI_TYPES[] = {"group", "rect", "shape", "line", "image", "nine", "bar", "arc", "text", "number", "use", "repeat", NULL};
enum { T_USE = N_COUNT, T_REPEAT };

#define COMMON "id", "name", "type", "x", "y", "w", "h", "anchor", "stretch", "pivot", "rotation", "scale", "opacity", "visible", "z", "clip", "x_bind", "y_bind", \
               "states", "transition", "anim", "comment"
#define TEXTK "font", "size", "color", "align", "valign", "line_spacing", "tracking", "overflow", "shadow", "outline"
static const char *const K_GROUP[] = {COMMON, "children", "layout", "gap", "padding", "align_items", "cols", NULL};
static const char *const K_RECT[] = {COMMON, "children", "fill", "radius", "border", "shadow", "glow", NULL};
static const char *const K_SHAPE[] = {COMMON, "children", "points", "preset", "cut", "corners", "fill", "border", "shadow", "glow", NULL};
static const char *const K_LINE[] = {COMMON, "to", "width", "color", "dash", NULL};
static const char *const K_IMAGE[] = {COMMON, "src", "bind", "frame", "frames", "tint", "flip", "fit", "filter", "frame_anim", "cut", "corners", NULL};
static const char *const K_NINE[] = {COMMON, "children", "src", "slice", "hollow", "tile", "tint", "filter", "frame", "frames", "frame_anim", "text", "font", "size", "tracking", "max_w", NULL};
static const char *const K_BAR[] = {COMMON, "bind", "max", "dir", "fill", "track", "segments", "seg_gap", "trail", "thresholds", "radius", "border", NULL};
static const char *const K_ARC[] = {COMMON, "bind", "max", "start", "end", "thickness", "fill", "track", NULL};
static const char *const K_TEXT[] = {COMMON, "text", TEXTK, NULL};
static const char *const K_NUMBER[] = {COMMON, "bind", "digits", "sep", "roll", TEXTK, NULL};
static const char *const K_USE[] = {COMMON, "component", "params", "override", NULL};
static const char *const K_REPEAT[] = {COMMON, "list", "max", "component", "params", "layout", "gap", "padding", "align_items", "cols", NULL};
static const char *const *const KEYS[] = {K_GROUP, K_RECT, K_SHAPE, K_LINE, K_IMAGE, K_NINE, K_BAR, K_ARC, K_TEXT, K_NUMBER, K_USE, K_REPEAT};

const char *const *ui_type_keys(const char *type) {
    int i;

    for (i = 0; UI_TYPES[i] != NULL; i++) {
        if (strcmp(UI_TYPES[i], type) == 0) return KEYS[i];
    }
    return NULL;
}

void ui_err(UiErrors *e, int warning, const char *fmt, ...) {
    va_list ap;

    if (e == NULL) return;
    if (warning) e->warnings++;
    else e->errors++;
    if (e->n >= UI_MAX_ERRORS) return;
    e->item[e->n].warning = warning;
    va_start(ap, fmt);
    SDL_vsnprintf(e->item[e->n].text, sizeof e->item[0].text, fmt, ap);
    va_end(ap);
    e->n++;
}

UiTex *ui_tex_new(int w, int h) {
    UiTex *t = SDL_calloc(1, sizeof *t);

    if (t == NULL) return NULL;
    t->px = SDL_calloc((size_t)w * h, 4);
    if (t->px == NULL) {
        SDL_free(t);
        return NULL;
    }
    t->w = w, t->h = h, t->gen = 1, t->dy0 = h, t->dy1 = 0;
    return t;
}

/* A .uit: a picture as the PSX's TIM keeps one, its colours and then a byte a pixel, which goes to the card as it is.
   "UIT1", u16 width, u16 height, u16 colours (1 to 256), u16 0; the colours, RGBA 8888 with straight alpha; width x height indices.
   Little-endian. An index past the colours is a clear pixel. The UI Studio writes them (uiedit/uit.cpp) */
static UiTex *tex_uit(const char *path) {
    size_t n = 0;
    uint8_t *d = SDL_LoadFile(path, &n);
    UiTex *t = NULL;
    size_t size;
    int w, h, colours, i;

    if (d == NULL) return NULL;
    if (n < 12 || SDL_memcmp(d, "UIT1", 4) != 0) {
        SDL_SetError("not a .uit picture");
        return SDL_free(d), NULL;
    }
    w = d[4] | d[5] << 8, h = d[6] | d[7] << 8, colours = d[8] | d[9] << 8, size = (size_t)w * h;
    if (w < 1 || h < 1 || w > 4096 || h > 4096 || colours < 1 || colours > 256 || n != 12 + (size_t)colours * 4 + size) {
        SDL_SetError("a broken .uit picture: %dx%d, %d colours, %u bytes", w, h, colours, (unsigned)n);
        return SDL_free(d), NULL;
    }
    if ((t = SDL_calloc(1, sizeof *t)) != NULL && (t->pal = SDL_calloc(1, 256 * 4 + size)) != NULL) {
        for (i = 0; i < colours; i++) {
            const uint8_t *c = d + 12 + i * 4;
            unsigned a = c[3];

            t->pal[i] = (c[0] * a + 127) / 255 | ((c[1] * a + 127) / 255) << 8 | ((c[2] * a + 127) / 255) << 16 | a << 24;
        }
        t->ix = (uint8_t *)(t->pal + 256);
        SDL_memcpy(t->ix, d + 12 + colours * 4, size);
        t->w = w, t->h = h, t->gen = 1, t->dy0 = h, t->dy1 = 0, t->nearest = 1;
    } else {
        SDL_free(t), t = NULL;
    }
    SDL_free(d);
    return t;
}

typedef struct {
    UiTheme *t;
    UiErrors *e;
    char file[96];
    char path[256];
    Json *roots[MAX_ROOTS];
    int nroots;
    Json *tokens[8]; /* the theme's and those of the themes it requires */
    int ntok;
    struct {
        char name[48];
        Json *j;
    } comp[MAX_COMP];
    int ncomp;
    struct {
        const char *name;
        Json *v;
        char str[96]; /* a value given as text (index, item) */
        Json tmp;
    } par[MAX_PARAM];
    int npar;
    const char *stack[16];
    int nstack;
    int screen, nodes_in_screen;
    float cw, ch;
} Ctx;

#define ERR(c, ...) ui_err((c)->e, 0, __VA_ARGS__)
#define WARN(c, ...) ui_err((c)->e, 1, __VA_ARGS__)

/* "{side}.hp" with the component's parameters put in; other braces (a text's bindings) stay */
static const char *subst(Ctx *c, const char *s, char *buf, int n) {
    int o = 0;

    if (c->npar == 0 || strchr(s, '{') == NULL) return s;
    while (*s && o < n - 1) {
        if (*s == '{') {
            const char *e = strchr(s, '}');
            int i, done = 0;

            for (i = c->npar - 1; e != NULL && i >= 0; i--) {
                size_t l = strlen(c->par[i].name);

                if ((size_t)(e - s - 1) == l && strncmp(s + 1, c->par[i].name, l) == 0) {
                    Json *v = c->par[i].v;
                    char num[48];
                    const char *put = v == NULL ? "" : v->type == 's' ? v->str : num;

                    if (v != NULL && v->type != 's') SDL_snprintf(num, sizeof num, v->type == 'b' ? (v->num ? "true" : "false") : "%g", v->num);
                    o += SDL_snprintf(buf + o, (size_t)(n - o), "%s", put);
                    if (o > n - 1) o = n - 1;
                    s = e + 1, done = 1;
                    break;
                }
            }
            if (done) continue;
        }
        buf[o++] = *s++;
    }
    buf[o] = 0;
    return buf;
}

/* A value with the parameters and tokens resolved: "{mirror}" alone is the parameter's value, "$name" a token's */
static Json *val(Ctx *c, Json *v) {
    int guard;

    for (guard = 0; v != NULL && v->type == 's' && guard < 8; guard++) {
        const char *s = v->str;
        int i;

        if (s[0] == '{' && s[strlen(s) - 1] == '}' && strchr(s + 1, '{') == NULL) {
            for (i = c->npar - 1; i >= 0; i--) {
                if (strlen(c->par[i].name) == strlen(s) - 2 && strncmp(s + 1, c->par[i].name, strlen(s) - 2) == 0) break;
            }
            if (i >= 0) {
                v = c->par[i].v;
                continue;
            }
        }
        if (s[0] == '$') {
            Json *tv = NULL;

            for (i = c->ntok - 1; i >= 0 && tv == NULL; i--) tv = json_get(c->tokens[i], s + 1);
            if (tv == NULL) {
                ERR(c, "%s: %s: unknown token '%s'", c->file, c->path, s);
                return NULL;
            }
            v = tv;
            continue;
        }
        break;
    }
    return v;
}

static Json *get(Ctx *c, Json *o, const char *k) {
    return val(c, json_get(o, k));
}

static const char *gstr(Ctx *c, Json *v, char *buf, int n) {
    v = val(c, v);
    if (v == NULL || v->type != 's') return NULL;
    return subst(c, v->str, buf, n);
}

static int num(Ctx *c, Json *v, const char *k, float *out, uint8_t *pct) {
    v = val(c, v);
    if (v == NULL) return 0;
    if (v->type == 'n') {
        *out = (float)v->num;
        if (pct) *pct = 0;
        return 1;
    }
    if (v->type == 's' && pct != NULL) {
        char buf[64], *end;
        const char *s = subst(c, v->str, buf, sizeof buf);
        double d = SDL_strtod(s, &end);

        if (end != s && strcmp(end, "%") == 0) {
            *out = (float)d, *pct = 1;
            return 1;
        }
        if (end != s && *end == 0) {
            *out = (float)d, *pct = 0;
            return 1;
        }
    }
    ERR(c, "%s: %s: %s: a number%s expected", c->file, c->path, k, pct ? " or a percent" : "");
    return 0;
}

static int hexv(char ch) {
    return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
}

static int color(Ctx *c, Json *v, const char *k, uint32_t *out) {
    v = val(c, v);
    if (v != NULL && v->type == 's') {
        const char *s = v->str;
        size_t n = strlen(s), i;
        uint32_t r = 0;

        if (strcmp(s, "none") == 0) return *out = 0, 1;
        if (s[0] == '#' && (n == 7 || n == 9)) {
            for (i = 1; i < n; i++) {
                if (hexv(s[i]) < 0) break;
            }
            if (i == n) {
                int rr = hexv(s[1]) * 16 + hexv(s[2]), gg = hexv(s[3]) * 16 + hexv(s[4]), bb = hexv(s[5]) * 16 + hexv(s[6]);
                int aa = n == 9 ? hexv(s[7]) * 16 + hexv(s[8]) : 255;

                r = (uint32_t)rr | (uint32_t)gg << 8 | (uint32_t)bb << 16 | (uint32_t)aa << 24;
                return *out = r, 1;
            }
        }
    } else if (v != NULL && v->type == '[' && (json_len(v) == 3 || json_len(v) == 4)) {
        int ch[4] = {0, 0, 0, 255}, i;

        for (i = 0; i < json_len(v); i++) ch[i] = SDL_clamp(json_int(json_at(v, i)), 0, 255);
        return *out = (uint32_t)ch[0] | (uint32_t)ch[1] << 8 | (uint32_t)ch[2] << 16 | (uint32_t)ch[3] << 24, 1;
    }
    ERR(c, "%s: %s: %s: a colour (#RRGGBB, #RRGGBBAA, [r,g,b,a] or none) expected", c->file, c->path, k);
    return 0;
}

static int bake(UiTheme *t, UiPaint *p) {
    int i, s, g;

    for (g = 0; g < t->ngrad; g++) { /* the same stops: the same strip */
        if (t->gn[g] == p->n && SDL_memcmp(t->gstop[g], p->s, sizeof(UiStop) * p->n) == 0) return p->tex = t->grad[g], 1;
    }
    if (t->ngrad >= UI_MAX_GRAD) return 0;
    p->tex = ui_tex_new(256, 1);
    if (p->tex == NULL) return 0;
    t->grad[t->ngrad] = p->tex, t->gn[t->ngrad] = p->n, SDL_memcpy(t->gstop[t->ngrad], p->s, sizeof(UiStop) * p->n), t->ngrad++;
    for (i = 0; i < 256; i++) {
        float t = i / 255.0f, f;
        uint32_t a, b, r = 0;
        int ch;

        for (s = 0; s + 1 < p->n && p->s[s + 1].pos < t; s++) {
        }
        if (t <= p->s[0].pos || p->n == 1) r = p->s[0].c;
        else if (s + 1 >= p->n) r = p->s[p->n - 1].c;
        else {
            a = p->s[s].c, b = p->s[s + 1].c;
            f = p->s[s + 1].pos > p->s[s].pos ? (t - p->s[s].pos) / (p->s[s + 1].pos - p->s[s].pos) : 0;
            for (ch = 0; ch < 4; ch++) {
                r |= (uint32_t)(((a >> (ch * 8)) & 255) * (1 - f) + ((b >> (ch * 8)) & 255) * f + 0.5f) << (ch * 8);
            }
        }
        r = ui_premul(r, 1);
        SDL_memcpy(p->tex->px + i * 4, &r, 4);
    }
    return 1;
}

static int paint(Ctx *c, Json *v, const char *k, UiPaint *p) {
    Json *g;

    v = val(c, v);
    SDL_memset(p, 0, sizeof *p);
    if (v == NULL || v->type == 0) return 1;
    if (v->type == '{' && (g = get(c, v, "gradient")) != NULL && g->type == '[' && json_len(g) >= 2 && json_len(g) <= 4) {
        int i;

        p->kind = 2, p->n = (uint8_t)json_len(g);
        num(c, get(c, v, "angle"), "angle", &p->angle, NULL);
        for (i = 0; i < p->n; i++) {
            Json *st = val(c, json_at(g, i));

            if (st == NULL || st->type != '[' || json_len(st) != 2 || !num(c, json_at(st, 0), k, &p->s[i].pos, NULL) || !color(c, json_at(st, 1), k, &p->s[i].c)) {
                ERR(c, "%s: %s: %s: a gradient stop is [position 0..1, colour]", c->file, c->path, k);
                return 0;
            }
        }
        if (!bake(c->t, p)) {
            ERR(c, "%s: %s: %s: more than %d different gradients", c->file, c->path, k, UI_MAX_GRAD);
            return 0;
        }
        return 1;
    }
    if (!color(c, v, k, &p->s[0].c)) return 0;
    p->kind = p->s[0].c != 0 ? 1 : 0, p->n = 1;
    return 1;
}

static int shadow(Ctx *c, Json *v, const char *k, UiShadow *s) {
    v = val(c, v);
    if (v == NULL || v->type != '[' || json_len(v) != 4) {
        ERR(c, "%s: %s: %s: [dx, dy, blur, colour] expected", c->file, c->path, k);
        return 0;
    }
    return num(c, json_at(v, 0), k, &s->dx, NULL) && num(c, json_at(v, 1), k, &s->dy, NULL) && num(c, json_at(v, 2), k, &s->blur, NULL) &&
           color(c, json_at(v, 3), k, &s->c);
}

static int nums(Ctx *c, Json *v, const char *k, float *out, int n, int spread) {
    int i;

    v = val(c, v);
    if (v != NULL && v->type == 'n' && spread) {
        for (i = 0; i < n; i++) out[i] = (float)v->num;
        return 1;
    }
    if (v == NULL || v->type != '[' || json_len(v) != n) {
        ERR(c, "%s: %s: %s: %d numbers expected", c->file, c->path, k, n);
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (!num(c, json_at(v, i), k, &out[i], NULL)) return 0;
    }
    return 1;
}

static int pick(Ctx *c, Json *v, const char *k, const char *const *names, uint8_t *out) {
    int i;

    v = val(c, v);
    for (i = 0; v != NULL && v->type == 's' && names[i] != NULL; i++) {
        if (strcmp(names[i], v->str) == 0) return *out = (uint8_t)i, 1;
    }
    ERR(c, "%s: %s: %s: one of", c->file, c->path, k);
    for (i = 0; names[i] != NULL; i++) ui_err(c->e, 1, "  %s", names[i]), c->e->warnings--;
    return 0;
}

static int boolv(Ctx *c, Json *v, const char *k, uint8_t *out) {
    v = val(c, v);
    if (v == NULL || v->type != 'b') {
        ERR(c, "%s: %s: %s: true or false expected", c->file, c->path, k);
        return 0;
    }
    *out = (uint8_t)(v->num != 0);
    return 1;
}

/* An image of the theme's, loaded once whatever uses it */
static UiTex *image(Ctx *c, const char *rel, const char *k) {
    char path[1400];
    SDL_Surface *s, *r;
    UiTex *tx;
    int i;

    if (strncmp(rel, "disc:", 5) != 0 && (rel[0] == '/' || rel[0] == '\\' || strchr(rel, ':') != NULL || strstr(rel, "..") != NULL)) {
        ERR(c, "%s: %s: %s: '%s': paths are relative to the theme, without '..'", c->file, c->path, k, rel);
        return NULL;
    }
    for (i = 0; i < c->t->ntex; i++) {
        if (strcmp(c->t->tex_path[i], rel) == 0) return c->t->tex[i];
    }
    if (c->t->ntex >= UI_MAX_TEX) {
        ERR(c, "%s: more than %d images", c->file, UI_MAX_TEX);
        return NULL;
    }
    if (strncmp(rel, "disc:", 5) == 0) {
        int w, h;
        uint8_t *px = ui_disc_image(rel + 5, &w, &h);

        if (px == NULL || (tx = ui_tex_new(w, h)) == NULL) {
            SDL_free(px);
            ERR(c, "%s: %s: %s: '%s': no such picture in the game's data (data/files next to the program)", c->file, c->path, k, rel);
            return NULL;
        }
        memcpy(tx->px, px, (size_t)w * h * 4), SDL_free(px);
        tx->nearest = 1;
        c->t->tex[c->t->ntex] = tx;
        c->t->tex_path[c->t->ntex++] = SDL_strdup(rel);
        return tx;
    }
    SDL_snprintf(path, sizeof path, "%s/%s", c->t->dir, rel);
    if (strlen(rel) > 4 && strcmp(rel + strlen(rel) - 4, ".uit") == 0) {
        tx = tex_uit(path);
        if (tx == NULL && strncmp(rel, "portraits/", 10) == 0) { /* the Digimon's, which a theme without its own shares with classic-edit, beside it */
            SDL_snprintf(path, sizeof path, "%s/../classic-edit/%s", c->t->dir, rel);
            tx = tex_uit(path);
        }
        if (tx == NULL) {
            ERR(c, "%s: %s: %s: can't read '%s' (%s)", c->file, c->path, k, rel, SDL_GetError());
            return NULL;
        }
        c->t->tex[c->t->ntex] = tx;
        c->t->tex_path[c->t->ntex++] = SDL_strdup(rel);
        return tx;
    }
    s = SDL_LoadPNG(path);
    /* local/: pictures a theme's user makes and the port doesn't ship; missing, they are blank */
    if (s == NULL && strncmp(rel, "local/", 6) == 0) s = SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_RGBA32);
    if (s == NULL) {
        ERR(c, "%s: %s: %s: can't read '%s' (%s)", c->file, c->path, k, rel, SDL_GetError());
        return NULL;
    }
    if (s->w > 4096 || s->h > 4096) {
        ERR(c, "%s: %s: %s: '%s' is %dx%d, over 4096", c->file, c->path, k, rel, s->w, s->h);
        SDL_DestroySurface(s);
        return NULL;
    }
    tx = ui_tex_new(s->w, s->h);
    r = tx ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(s);
    if (r == NULL) return NULL;
    SDL_PremultiplyAlpha(r->w, r->h, r->format, r->pixels, r->pitch, SDL_PIXELFORMAT_RGBA32, tx->px, r->w * 4, false);
    SDL_DestroySurface(r);
    c->t->tex[c->t->ntex] = tx;
    c->t->tex_path[c->t->ntex++] = SDL_strdup(rel);
    return tx;
}

static int in_keys(const char *const *keys, const char *k) {
    for (; *keys != NULL; keys++) {
        if (strcmp(*keys, k) == 0) return 1;
    }
    return 0;
}

static int font_of(Ctx *c, Json *v, int *out) {
    char buf[64];
    const char *s = gstr(c, v, buf, sizeof buf);
    int i;

    for (i = 0; s != NULL && i < c->t->nfont; i++) {
        if (strcmp(c->t->font[i].id, s) == 0) return *out = i, 1;
    }
    ERR(c, "%s: %s: font: '%s' is not one of theme.json's fonts", c->file, c->path, s ? s : "?");
    return 0;
}

static float (*frames_pool(Ctx *c, int n))[4] {
    float(*f)[4] = SDL_calloc((size_t)n, sizeof *f);

    UiTheme *t = c->t;

    if (f != NULL && t->nfpool < UI_MAX_FPOOL) t->fpool[t->nfpool++] = f; /* the theme frees them */
    else if (f != NULL) SDL_free(f), f = NULL;
    return f;
}

static const char *const ANCHORS[] = {"tl", "tc", "tr", "cl", "c", "cr", "bl", "bc", "br", NULL};

/* The plain properties of obj into p (a state's set uses the same, over a copy of the base) */
static int props(Ctx *c, Json *obj, int type, UiProps *p) {
    Json *m;
    int ok = 1;

    for (m = obj->child; m != NULL; m = m->next) {
        const char *k = m->key;
        Json *v = val(c, m);
        uint8_t b;

        if (!in_keys(KEYS[type], k)) {
            ERR(c, "%s: %s: unknown property '%s' for a %s", c->file, c->path, k, UI_TYPES[type]);
            ok = 0;
            continue;
        }
        if (v == NULL) continue;
#define IS(s) (strcmp(k, s) == 0)
        if (IS("x")) ok &= num(c, v, k, &p->x, &p->xpct);
        else if (IS("y")) ok &= num(c, v, k, &p->y, &p->ypct);
        else if (IS("w")) ok &= num(c, v, k, &p->w, &p->wpct);
        else if (IS("h")) ok &= num(c, v, k, &p->h, &p->hpct);
        else if (IS("anchor")) ok &= pick(c, v, k, ANCHORS, &p->anchor);
        else if (IS("stretch")) {
            static const char *const S[] = {"none", "x", "y", "xy", NULL};

            ok &= pick(c, v, k, S, &b);
            p->stretch_x = b & 1, p->stretch_y = (b >> 1) & 1;
        } else if (IS("pivot")) ok &= nums(c, v, k, p->pivot, 2, 0);
        else if (IS("rotation")) ok &= num(c, v, k, &p->rot, NULL);
        else if (IS("scale")) ok &= nums(c, v, k, p->scale, 2, 1);
        else if (IS("opacity")) ok &= num(c, v, k, &p->opacity, NULL);
        else if (IS("visible")) {
            if (v->type == 'b') p->visible = (uint8_t)(v->num != 0);
        } else if (IS("z")) {
            float z;
            ok &= num(c, v, k, &z, NULL);
            p->z = (int)z;
        } else if (IS("clip")) ok &= boolv(c, v, k, &p->clip);
        else if (IS("fill")) ok &= paint(c, v, k, &p->fill);
        else if (IS("track")) ok &= paint(c, v, k, &p->track);
        else if (IS("radius")) ok &= nums(c, v, k, p->radius, 4, 1);
        else if (IS("border")) {
            if (v->type != '[' || json_len(v) != 2) ok = 0, ERR(c, "%s: %s: border: [width, colour] expected", c->file, c->path);
            else ok &= num(c, json_at(v, 0), k, &p->border_w, NULL) && color(c, json_at(v, 1), k, &p->border_c);
        } else if (IS("shadow") && type != N_TEXT && type != N_NUMBER) ok &= shadow(c, v, k, &p->shadow);
        else if (IS("shadow")) ok &= shadow(c, v, k, &p->tshadow);
        else if (IS("glow")) ok &= shadow(c, v, k, &p->glow);
        else if (IS("layout")) {
            static const char *const L[] = {"none", "row", "column", "grid", "stack", NULL};
            ok &= pick(c, v, k, L, &p->layout);
        } else if (IS("align_items")) {
            static const char *const A[] = {"start", "center", "end", NULL};
            ok &= pick(c, v, k, A, &p->lalign);
        } else if (IS("gap")) ok &= num(c, v, k, &p->gap, NULL);
        else if (IS("padding")) ok &= nums(c, v, k, p->pad, 4, 1);
        else if (IS("cols")) {
            float f;
            ok &= num(c, v, k, &f, NULL);
            p->cols = (int)f;
        } else if (IS("points")) {
            int i, n = json_len(v);

            if (v->type != '[' || n < 3 || n > UI_MAX_PTS) {
                ERR(c, "%s: %s: points: 3 to %d [x, y] expected", c->file, c->path, UI_MAX_PTS);
                ok = 0;
            } else {
                for (i = 0; i < n; i++) ok &= nums(c, json_at(v, i), k, p->pts[i], 2, 0);
                p->npts = n, p->preset = 0;
            }
        } else if (IS("preset")) {
            static const char *const P[] = {"polygon", "cut-corner", "chevron", "parallelogram", NULL};
            ok &= pick(c, v, k, P, &p->preset);
        } else if (IS("cut")) ok &= num(c, v, k, &p->cut, NULL);
        else if (IS("corners")) {
            char buf[16];
            const char *s = gstr(c, v, buf, sizeof buf);

            p->corners = 0;
            if (s == NULL) ok = 0;
            else {
                if (strstr(s, "tl")) p->corners |= 1;
                if (strstr(s, "tr")) p->corners |= 2;
                if (strstr(s, "br")) p->corners |= 4;
                if (strstr(s, "bl")) p->corners |= 8;
            }
        } else if (IS("to")) ok &= nums(c, v, k, p->to, 2, 0);
        else if (IS("width")) ok &= num(c, v, k, &p->line_w, NULL);
        else if (IS("dash")) ok &= nums(c, v, k, p->dash, 2, 0);
        else if (IS("color")) ok &= color(c, v, k, &p->color);
        else if (IS("src")) {
            char buf[256];
            const char *s = gstr(c, v, buf, sizeof buf);

            if (s == NULL) ok = 0, ERR(c, "%s: %s: src: a path expected", c->file, c->path);
            else if ((p->img = image(c, s, k)) == NULL) ok = 0;
            else if (strncmp(s, "disc:", 5) == 0) p->nearest = 1;
        } else if (IS("frame") && v->type == 'n') p->frame = (int)v->num;
        else if (IS("frame")) {
        } else if (IS("frames")) {
            Json *gr = v->type == '{' ? get(c, v, "grid") : NULL;

            if (gr != NULL) {
                float cr[2];
                int i, cols, rows;

                if (!nums(c, gr, k, cr, 2, 0) || p->img == NULL || cr[0] < 1 || cr[1] < 1 || cr[0] * cr[1] > UI_MAX_FRAMES) {
                    ERR(c, "%s: %s: frames: grid [cols, rows] needs src first and at most %d cells", c->file, c->path, UI_MAX_FRAMES);
                    ok = 0;
                } else {
                    cols = (int)cr[0], rows = (int)cr[1];
                    p->nframes = cols * rows;
                    p->frames = frames_pool(c, p->nframes);
                    for (i = 0; p->frames && i < p->nframes; i++) {
                        p->frames[i][0] = (float)(i % cols) * p->img->w / cols, p->frames[i][1] = (float)(i / cols) * p->img->h / rows;
                        p->frames[i][2] = (float)p->img->w / cols, p->frames[i][3] = (float)p->img->h / rows;
                    }
                }
            } else if (v->type == '[' && json_len(v) >= 1 && json_len(v) <= UI_MAX_FRAMES) {
                int i;

                p->nframes = json_len(v);
                p->frames = frames_pool(c, p->nframes);
                for (i = 0; p->frames && i < p->nframes; i++) ok &= nums(c, json_at(v, i), k, p->frames[i], 4, 0);
            } else {
                ERR(c, "%s: %s: frames: {\"grid\": [cols, rows]} or a list of [x, y, w, h]", c->file, c->path);
                ok = 0;
            }
        } else if (IS("tint")) ok &= color(c, v, k, &p->tint);
        else if (IS("flip")) {
            static const char *const F[] = {"none", "x", "y", "xy", NULL};

            if (v->type == 'b') p->flip_x = (uint8_t)(v->num != 0);
            else {
                ok &= pick(c, v, k, F, &b);
                p->flip_x = b & 1, p->flip_y = (b >> 1) & 1;
            }
        } else if (IS("fit")) {
            static const char *const F[] = {"stretch", "contain", "cover", "none", NULL};
            ok &= pick(c, v, k, F, &p->fit);
        } else if (IS("filter")) {
            static const char *const F[] = {"linear", "nearest", NULL};
            ok &= pick(c, v, k, F, &p->nearest);
        } else if (IS("frame_anim")) {
            float f[2];

            ok &= nums(c, v, k, f, 2, 0);
            p->frame_count = (int)f[0], p->frame_fps = f[1];
        } else if (IS("slice")) ok &= nums(c, v, k, p->slice, 4, 1);
        else if (IS("hollow")) ok &= boolv(c, v, k, &p->hollow);
        else if (IS("tile")) ok &= boolv(c, v, k, &p->tile);
        else if (IS("dir")) {
            static const char *const D[] = {"ltr", "rtl", "ttb", "btt", NULL};
            ok &= pick(c, v, k, D, &p->dir);
        } else if (IS("segments")) {
            float f;
            ok &= num(c, v, k, &f, NULL);
            p->segments = (int)f;
        } else if (IS("seg_gap")) ok &= num(c, v, k, &p->seg_gap, NULL);
        else if (IS("trail")) {
            if (v->type != '{') ok = 0, ERR(c, "%s: %s: trail: {delay, time, fill} expected", c->file, c->path);
            else {
                p->trail_on = 1, p->trail_delay = 0.3f, p->trail_time = 0.4f;
                num(c, get(c, v, "delay"), k, &p->trail_delay, NULL);
                num(c, get(c, v, "time"), k, &p->trail_time, NULL);
                ok &= paint(c, get(c, v, "fill"), k, &p->trail_fill);
            }
        } else if (IS("thresholds")) {
            int i, n = json_len(v);

            if (v->type != '[' || n > 4) ok = 0, ERR(c, "%s: %s: thresholds: up to 4 {below, fill}", c->file, c->path);
            else {
                p->nthr = n;
                for (i = 0; i < n; i++) {
                    Json *th = val(c, json_at(v, i));

                    ok &= th != NULL && th->type == '{' && num(c, get(c, th, "below"), k, &p->thr[i].below, NULL) && paint(c, get(c, th, "fill"), k, &p->thr[i].fill);
                }
            }
        } else if (IS("start")) ok &= num(c, v, k, &p->a0, NULL);
        else if (IS("end")) ok &= num(c, v, k, &p->a1, NULL);
        else if (IS("thickness")) ok &= num(c, v, k, &p->thick, NULL);
        else if (IS("font")) ok &= font_of(c, v, &p->font);
        else if (IS("size")) ok &= num(c, v, k, &p->size, NULL);
        else if (IS("max_w")) ok &= num(c, v, k, &p->maxw, NULL);
        else if (IS("align")) {
            static const char *const A[] = {"left", "center", "right", NULL};
            ok &= pick(c, v, k, A, &p->align);
        } else if (IS("valign")) {
            static const char *const A[] = {"top", "center", "bottom", NULL};
            ok &= pick(c, v, k, A, &p->valign);
        } else if (IS("overflow")) {
            static const char *const O[] = {"visible", "clip", "wrap", "marquee", NULL};
            ok &= pick(c, v, k, O, &p->overflow);
        } else if (IS("line_spacing")) ok &= num(c, v, k, &p->line_sp, NULL);
        else if (IS("tracking")) ok &= num(c, v, k, &p->tracking, NULL);
        else if (IS("outline")) {
            if (v->type != '[' || json_len(v) != 2) ok = 0, ERR(c, "%s: %s: outline: [width, colour] expected", c->file, c->path);
            else ok &= num(c, json_at(v, 0), k, &p->outline_w, NULL) && color(c, json_at(v, 1), k, &p->outline_c);
        } else if (IS("digits")) {
            float f;
            ok &= num(c, v, k, &f, NULL);
            p->digits = (int)f;
        } else if (IS("sep")) ok &= boolv(c, v, k, &p->sep);
        else if (IS("roll")) ok &= num(c, v, k, &p->roll, NULL);
#undef IS
    }
    return ok;
}

static void defaults(UiProps *p, int type) {
    SDL_memset(p, 0, sizeof *p);
    p->visible = 1, p->opacity = 1, p->scale[0] = p->scale[1] = 1, p->pivot[0] = p->pivot[1] = 0.5f;
    p->tint = p->color = 0xFFFFFFFFu, p->size = 10, p->line_sp = 1, p->line_w = 1, p->thick = 4, p->a1 = 360;
    if (type == N_GROUP || type == N_RECT || type == N_SHAPE || type == N_NINE || type == N_BAR || type == N_ARC || type >= N_COUNT) {
        p->w = p->h = 100, p->wpct = p->hpct = 1;
    }
    if (type == N_BAR) p->fill.kind = 1, p->fill.n = 1, p->fill.s[0].c = 0xFF3EC800u;
    if (type == N_ARC) p->fill.kind = 1, p->fill.n = 1, p->fill.s[0].c = 0xFFFFFFFFu, p->a0 = -90, p->a1 = 270;
}

static int new_node(Ctx *c, int type, const char *id, int parent) {
    UiTheme *t = c->t;
    UiNode *n;

    if (t->nnode >= UI_MAX_NODES || ++c->nodes_in_screen > 2048) {
        ERR(c, "%s: more than %d elements", c->file, t->nnode >= UI_MAX_NODES ? UI_MAX_NODES : 2048);
        return -1;
    }
    n = &t->node[t->nnode];
    SDL_memset(n, 0, sizeof *n);
    n->type = type, n->parent = parent, n->child = n->next = -1, n->screen = c->screen;
    n->vis_expr = n->val_expr = n->max_expr = n->frame_expr = n->img_expr = n->xb_expr = n->yb_expr = -1;
    n->depth = parent >= 0 ? t->node[parent].depth + 1 : 0;
    SDL_strlcpy(n->id, id, sizeof n->id);
    defaults(&n->base, type);
    if (parent >= 0) { /* last among its siblings */
        int *at = &t->node[parent].child;

        while (*at >= 0) at = &t->node[*at].next;
        *at = t->nnode;
    }
    return t->nnode++;
}

static int expr(Ctx *c, Json *v, const char *k) {
    char buf[512], err[160];
    const char *s;
    int e;

    v = val(c, v);
    if (v == NULL) return -1;
    if (v->type == 'n' || v->type == 'b') {
        SDL_snprintf(buf, sizeof buf, "%g", v->num);
        s = buf;
    } else if ((s = gstr(c, v, buf, sizeof buf)) == NULL) {
        ERR(c, "%s: %s: %s: a binding or condition expected", c->file, c->path, k);
        return -2;
    }
    e = ui_expr_parse(c->t, s, err, sizeof err);
    if (e < 0) ERR(c, "%s: %s: %s: %s", c->file, c->path, k, err);
    return e < 0 ? -2 : e;
}

static int elements(Ctx *c, Json *list, int parent);
static int element(Ctx *c, Json *e, int parent);

static Json *component(Ctx *c, const char *name) {
    int i;

    for (i = c->ncomp - 1; i >= 0; i--) {
        if (strcmp(c->comp[i].name, name) == 0) return c->comp[i].j;
    }
    return NULL;
}

/* the node with id under root (itself for ""), nearest first */
static int find_in(UiTheme *t, int root, const char *id) {
    int q[512], h = 0, n = 0;

    if (id[0] == 0) return root;
    q[n++] = root;
    while (h < n) {
        int i = q[h++], ch;

        if (i != root && strcmp(t->node[i].id, id) == 0) return i;
        for (ch = t->node[i].child; ch >= 0 && n < 512; ch = t->node[ch].next) q[n++] = ch;
    }
    return -1;
}

/* A state: its set's properties over a copy of each target's base, the changed bytes kept */
static int state(Ctx *c, int root, const char *cond_src, int cond, Json *set, int whole) {
    Json *m;
    int ok = 1;

    for (m = whole ? NULL : set->child; whole || m != NULL; m = m->next) {
        int target = whole ? root : find_in(c->t, root, m->key);
        Json *obj = whole ? set : val(c, m);
        UiState *s;
        const uint8_t *a, *b;
        size_t i, n = sizeof(UiProps);

        if (target < 0) {
            ERR(c, "%s: %s: states: '%s' is no element of this one", c->file, c->path, m->key);
            ok = 0;
        } else if (obj == NULL || obj->type != '{') {
            ERR(c, "%s: %s: states: the properties to set are an object", c->file, c->path);
            ok = 0;
        } else if (c->t->nstate >= UI_MAX_STATES) {
            ERR(c, "%s: more than %d states", c->file, UI_MAX_STATES);
            return 0;
        } else {
            s = &c->t->state[c->t->nstate];
            SDL_memset(s, 0, sizeof *s);
            s->node = target, s->cond = cond;
            s->patched = c->t->node[target].base;
            if (props(c, obj, c->t->node[target].type, &s->patched)) {
                a = (const uint8_t *)&c->t->node[target].base, b = (const uint8_t *)&s->patched;
                for (i = 0; i < n;) {
                    size_t j;

                    if (a[i] == b[i]) {
                        i++;
                        continue;
                    }
                    for (j = i; j < n && (a[j] != b[j] || (j + 1 < n && a[j + 1] != b[j + 1]) || (j + 2 < n && a[j + 2] != b[j + 2])); j++) {
                    }
                    if (s->nr >= 24) {
                        WARN(c, "%s: %s: state '%s' changes too much; part of it is left out", c->file, c->path, cond_src);
                        break;
                    }
                    s->r[s->nr].off = (uint16_t)i, s->r[s->nr].len = (uint16_t)(j - i), s->nr++;
                    i = j;
                }
                c->t->nstate++;
            } else ok = 0;
        }
        if (whole) break;
    }
    return ok;
}

static const char *const EASES[] = {"linear", "sine", "cubic", "back", NULL};
static const char *const CHANNELS[] = {"x", "y", "opacity", "scale", "value", NULL};

static int extras(Ctx *c, Json *e, int id) {
    UiNode *n = &c->t->node[id];
    Json *v;
    int ok = 1;

    if ((v = get(c, e, "visible")) != NULL && v->type == 's') ok &= (n->vis_expr = expr(c, v, "visible")) != -2;
    if ((v = get(c, e, "frame")) != NULL && v->type == 's') ok &= (n->frame_expr = expr(c, v, "frame")) != -2;
    if ((v = get(c, e, "x_bind")) != NULL) ok &= (n->xb_expr = expr(c, v, "x_bind")) != -2;
    if ((v = get(c, e, "y_bind")) != NULL) ok &= (n->yb_expr = expr(c, v, "y_bind")) != -2;
    if ((v = get(c, e, "bind")) != NULL) {
        if (n->type == N_IMAGE) ok &= (n->img_expr = expr(c, v, "bind")) != -2;
        else ok &= (n->val_expr = expr(c, v, "bind")) != -2;
    }
    if ((v = get(c, e, "max")) != NULL) ok &= (n->max_expr = expr(c, v, "max")) != -2;
    if ((v = get(c, e, "text")) != NULL) {
        char buf[512], err[160];
        const char *s = gstr(c, v, buf, sizeof buf);

        if (s == NULL) ok = 0, ERR(c, "%s: %s: text: a string expected", c->file, c->path);
        else if (ui_format_parse(c->t, s, &n->seg0, &n->nseg, err, sizeof err) < 0) ok = 0, ERR(c, "%s: %s: text: %s", c->file, c->path, err);
    }
    if ((v = get(c, e, "transition")) != NULL) {
        Json *pr = get(c, v, "props");
        uint8_t b;
        int i;

        n->trans_dur = 0.25f;
        num(c, get(c, v, "dur"), "transition", &n->trans_dur, NULL);
        if (get(c, v, "ease") != NULL) ok &= pick(c, get(c, v, "ease"), "transition.ease", EASES, &b), n->trans_ease = b;
        else n->trans_ease = 1;
        for (i = 0; pr != NULL && i < json_len(pr); i++) {
            if (pick(c, json_at(pr, i), "transition.props", CHANNELS, &b)) n->trans_mask |= 1 << b;
            else ok = 0;
        }
    }
    if ((v = get(c, e, "anim")) != NULL) {
        int i;

        for (i = 0; i < json_len(v); i++) {
            Json *a = val(c, json_at(v, i)), *keys;
            UiAnim *an;
            uint8_t b;
            static const char *const ON[] = {"always", "show", "hide", "when", "change", NULL};
            int k;

            if (c->t->nanim >= UI_MAX_ANIMS) {
                ERR(c, "%s: more than %d animations", c->file, UI_MAX_ANIMS);
                return 0;
            }
            an = &c->t->anim[c->t->nanim];
            SDL_memset(an, 0, sizeof *an);
            an->node = id, an->dur = 1, an->expr = -1, an->ease = 0;
            if (a == NULL || a->type != '{') {
                ok = 0;
                continue;
            }
            if (get(c, a, "on") != NULL && pick(c, get(c, a, "on"), "anim.on", ON, &b)) an->trigger = b;
            if (an->trigger == TR_WHEN || an->trigger == TR_CHANGE) {
                an->expr = expr(c, get(c, a, an->trigger == TR_WHEN ? "when" : "change"), "anim");
                if (an->expr < 0) {
                    ERR(c, "%s: %s: anim: on %s needs '%s'", c->file, c->path, ON[an->trigger], an->trigger == TR_WHEN ? "when" : "change");
                    ok = 0;
                    continue;
                }
            }
            if (get(c, a, "loop") != NULL) {
                uint8_t lp;
                boolv(c, get(c, a, "loop"), "anim.loop", &lp);
                an->loop = lp;
            } else an->loop = an->trigger == TR_ALWAYS || an->trigger == TR_WHEN;
            num(c, get(c, a, "dur"), "anim.dur", &an->dur, NULL);
            num(c, get(c, a, "out"), "anim.out", &an->out, NULL);
            if (get(c, a, "ease") != NULL && pick(c, get(c, a, "ease"), "anim.ease", EASES, &b)) an->ease = b;
            keys = get(c, a, "keys");
            for (k = 0; keys != NULL && k < json_len(keys) && k < 8; k++) {
                Json *kk = val(c, json_at(keys, k));

                if (kk == NULL || kk->type != '{') continue;
                num(c, get(c, kk, "t"), "anim.t", &an->k[k].t, NULL);
                if (num(c, get(c, kk, "dx"), "anim.dx", &an->k[k].dx, NULL)) an->k[k].mask |= 1;
                if (num(c, get(c, kk, "dy"), "anim.dy", &an->k[k].dy, NULL)) an->k[k].mask |= 2;
                if (num(c, get(c, kk, "opacity"), "anim.opacity", &an->k[k].opacity, NULL)) an->k[k].mask |= 4;
                if (num(c, get(c, kk, "scale"), "anim.scale", &an->k[k].scale, NULL)) an->k[k].mask |= 8;
                if (num(c, get(c, kk, "rot"), "anim.rot", &an->k[k].rot, NULL)) an->k[k].mask |= 16;
                if (num(c, get(c, kk, "sx"), "anim.sx", &an->k[k].sx, NULL)) an->k[k].mask |= 32;
                if (num(c, get(c, kk, "sy"), "anim.sy", &an->k[k].sy, NULL)) an->k[k].mask |= 64;
            }
            an->nk = k;
            if (an->nk < 2) {
                ERR(c, "%s: %s: anim: at least 2 keys", c->file, c->path);
                ok = 0;
                continue;
            }
            c->t->nanim++;
        }
    }
    return ok;
}

static int own_states(Ctx *c, Json *e, int id) {
    Json *v = get(c, e, "states"), *s;
    int ok = 1;

    if (v == NULL) return 1;
    if (v->type != '[') {
        ERR(c, "%s: %s: states: a list of {when, set}", c->file, c->path);
        return 0;
    }
    for (s = v->child; s != NULL; s = s->next) {
        Json *w = get(c, s, "when"), *set = get(c, s, "set");
        int cond = expr(c, w, "states.when");
        char buf[128];

        if (cond < 0 || set == NULL || set->type != '{') {
            if (cond == -1) ERR(c, "%s: %s: states: each needs 'when' and 'set'", c->file, c->path);
            ok = 0;
            continue;
        }
        ok &= state(c, id, gstr(c, w, buf, sizeof buf) ? buf : "?", cond, set, 1);
    }
    return ok;
}

static int params_push(Ctx *c, Json *decl, Json *given, const char *comp) {
    Json *m;
    int ok = 1;

    for (m = given != NULL ? given->child : NULL; m != NULL; m = m->next) {
        if (decl == NULL || json_get(decl, m->key) == NULL) {
            ERR(c, "%s: %s: params: '%s' is not a parameter of %s", c->file, c->path, m->key, comp);
            ok = 0;
        }
    }
    for (m = decl != NULL ? decl->child : NULL; m != NULL; m = m->next) {
        Json *v = given != NULL ? json_get(given, m->key) : NULL;

        if (c->npar >= MAX_PARAM) {
            ERR(c, "%s: %s: too many parameters", c->file, c->path);
            return 0;
        }
        if (v == NULL) v = json_get(m, "default");
        if (v == NULL) {
            ERR(c, "%s: %s: %s needs the parameter '%s'", c->file, c->path, comp, m->key);
            ok = 0;
        }
        c->par[c->npar].name = m->key;
        c->par[c->npar].v = val(c, v);
        c->npar++;
    }
    return ok;
}

/* "use": the component's tree under a group that takes the use's own placement */
static int use(Ctx *c, Json *e, int parent, const char *name, Json *extra_params, int index, const char *item) {
    Json *comp = component(c, name), *size, *states, *ov, *m;
    char idbuf[48];
    int id, i, save = c->npar, ok = 1;

    if (comp == NULL) {
        ERR(c, "%s: %s: component: no component '%s'", c->file, c->path, name);
        return 0;
    }
    for (i = 0; i < c->nstack; i++) {
        if (strcmp(c->stack[i], name) == 0) {
            ERR(c, "%s: %s: component '%s' uses itself", c->file, c->path, name);
            return 0;
        }
    }
    if (c->nstack >= 16) {
        ERR(c, "%s: %s: components nested deeper than 16", c->file, c->path);
        return 0;
    }
    {
        char b2[48];
        const char *eid = gstr(c, json_get(e, "id"), b2, sizeof b2);

        if (index >= 0) SDL_snprintf(idbuf, sizeof idbuf, "%s%d", eid ? eid : "item", index);
        else SDL_strlcpy(idbuf, eid ? eid : name, sizeof idbuf);
    }
    id = new_node(c, N_GROUP, idbuf, parent);
    if (id < 0) return 0;
    if ((size = json_get(comp, "size")) != NULL) {
        float s[2];

        if (nums(c, size, "size", s, 2, 0)) c->t->node[id].base.w = s[0], c->t->node[id].base.h = s[1], c->t->node[id].base.wpct = c->t->node[id].base.hpct = 0;
    }
    if (index < 0) { /* a repeat's items are placed by its layout */
        Json tmp = *e;

        tmp.child = NULL;
        for (m = e->child; m != NULL; m = m->next) {
            if (strcmp(m->key, "component") && strcmp(m->key, "params") && strcmp(m->key, "override") && strcmp(m->key, "type") && strcmp(m->key, "id") &&
                strcmp(m->key, "states") && strcmp(m->key, "transition") && strcmp(m->key, "anim") && strcmp(m->key, "comment")) {
                Json one = *m;

                one.next = NULL;
                tmp.child = &one;
                ok &= props(c, &tmp, N_GROUP, &c->t->node[id].base);
            }
        }
    }
    /* the parameters: index and item first, so the given ones can use them */
    if (index >= 0) {
        c->par[c->npar].name = "index";
        SDL_memset(&c->par[c->npar].tmp, 0, sizeof(Json));
        c->par[c->npar].tmp.type = 'n', c->par[c->npar].tmp.num = index;
        c->par[c->npar].v = &c->par[c->npar].tmp;
        c->npar++;
        c->par[c->npar].name = "item";
        SDL_strlcpy(c->par[c->npar].str, item, sizeof c->par[0].str);
        SDL_memset(&c->par[c->npar].tmp, 0, sizeof(Json));
        c->par[c->npar].tmp.type = 's', c->par[c->npar].tmp.str = c->par[c->npar].str;
        c->par[c->npar].v = &c->par[c->npar].tmp;
        c->npar++;
    }
    {
        int base = c->npar;

        ok &= params_push(c, json_get(comp, "params"), extra_params, name);
        (void)base;
    }
    c->stack[c->nstack++] = name;
    ok &= elements(c, json_get(comp, "elements"), id);
    /* the component's states, by its elements' ids */
    if ((states = json_get(comp, "states")) != NULL) {
        for (m = states->child; m != NULL; m = m->next) {
            Json *w = get(c, m, "when"), *set = get(c, m, "set");
            int cond = expr(c, w, "states.when");

            if (cond < 0 || set == NULL || set->type != '{') {
                ERR(c, "%s: %s: state '%s' needs 'when' and 'set'", c->file, c->path, m->key ? m->key : "?");
                ok = 0;
                continue;
            }
            ok &= state(c, id, m->key, cond, set, 0);
        }
    }
    c->nstack--;
    c->npar = save;
    /* the user's overrides of the instance's elements */
    if (index < 0 && (ov = get(c, e, "override")) != NULL) {
        for (m = ov->child; m != NULL; m = m->next) {
            int target = find_in(c->t, id, m->key);
            Json *o = val(c, m);

            if (target < 0 || o == NULL || o->type != '{') {
                ERR(c, "%s: %s: override: '%s' is no element of %s", c->file, c->path, m->key, name);
                ok = 0;
            } else ok &= props(c, o, c->t->node[target].type, &c->t->node[target].base);
        }
    }
    if (index < 0) {
        ok &= extras(c, e, id);
        ok &= own_states(c, e, id);
    }
    return ok;
}

static int element(Ctx *c, Json *e, int parent) {
    char idb[48], tb[24], pathsave[256];
    const char *id, *ty;
    int type, n, ok = 1;

    e = val(c, e);
    if (e == NULL || e->type != '{') {
        ERR(c, "%s: %s: an element is an object", c->file, c->path);
        return 0;
    }
    ty = gstr(c, json_get(e, "type"), tb, sizeof tb);
    id = gstr(c, json_get(e, "id"), idb, sizeof idb);
    for (type = 0; ty != NULL && UI_TYPES[type] != NULL && strcmp(UI_TYPES[type], ty) != 0; type++) {
    }
    SDL_strlcpy(pathsave, c->path, sizeof pathsave);
    if (strlen(c->path) + (id ? strlen(id) : 1) + 2 < sizeof c->path) {
        if (c->path[0]) SDL_strlcat(c->path, "/", sizeof c->path);
        SDL_strlcat(c->path, id ? id : "?", sizeof c->path);
    }
    if (ty == NULL || UI_TYPES[type] == NULL) {
        ERR(c, "%s: %s: type: '%s' is not one of the element types", c->file, c->path, ty ? ty : "(none)");
        ok = 0;
    } else if (id == NULL || id[0] == 0) {
        ERR(c, "%s: %s: an element needs an id", c->file, c->path);
        ok = 0;
    } else if (parent >= 0 && c->t->node[parent].depth + 1 > UI_MAX_DEPTH) {
        ERR(c, "%s: %s: nested deeper than %d", c->file, c->path, UI_MAX_DEPTH);
        ok = 0;
    } else {
        int sib;

        for (sib = parent >= 0 ? c->t->node[parent].child : -1; sib >= 0; sib = c->t->node[sib].next) {
            if (strcmp(c->t->node[sib].id, id) == 0) {
                ERR(c, "%s: %s: the id '%s' is used twice here", c->file, c->path, id);
                ok = 0;
                break;
            }
        }
    }
    if (ok && type == T_USE) {
        char cb[48];
        const char *cn = gstr(c, json_get(e, "component"), cb, sizeof cb);
        Json *m;

        for (m = e->child; m != NULL; m = m->next) {
            if (!in_keys(K_USE, m->key)) ERR(c, "%s: %s: unknown property '%s' for a use", c->file, c->path, m->key), ok = 0;
        }
        ok = ok && cn != NULL && use(c, e, parent, cn, get(c, e, "params"), -1, NULL);
    } else if (ok && type == T_REPEAT) {
        char lb[96], cb[48];
        const char *list = gstr(c, json_get(e, "list"), lb, sizeof lb), *cn = gstr(c, json_get(e, "component"), cb, sizeof cb);
        float max = 16;
        int g, i, idx[2];
        Json tmp = *e, *m, *keep = NULL, **at = &keep;

        num(c, get(c, e, "max"), "max", &max, NULL);
        if (list == NULL || cn == NULL || ui_binding_parse(&c->t->prov, list, idx) < 0 || c->t->prov.defs[ui_binding_parse(&c->t->prov, list, idx)].type != UI_T_LIST) {
            ERR(c, "%s: %s: repeat needs 'list' (a list binding) and 'component'", c->file, c->path);
            ok = 0;
        } else if (max < 1 || max > 128) {
            ERR(c, "%s: %s: max: 1 to 128", c->file, c->path);
            ok = 0;
        } else if ((g = new_node(c, N_GROUP, id, parent)) >= 0) {
            Json copies[24];
            int nc = 0;

            for (m = e->child; m != NULL && nc < 24; m = m->next) { /* its own placement and layout, as a group's */
                if (in_keys(K_GROUP, m->key) && strcmp(m->key, "type") && strcmp(m->key, "id") && strcmp(m->key, "states") && strcmp(m->key, "transition") &&
                    strcmp(m->key, "anim") && strcmp(m->key, "visible")) {
                    copies[nc] = *m, copies[nc].next = NULL;
                    *at = &copies[nc], at = &copies[nc].next, nc++;
                }
            }
            tmp.child = keep;
            ok &= props(c, &tmp, N_GROUP, &c->t->node[g].base);
            if (c->t->node[g].base.layout == 0) c->t->node[g].base.layout = 2;
            for (i = 0; i < (int)max && ok; i++) {
                char item[96], cond[128];
                int inst;

                SDL_snprintf(item, sizeof item, "%s[%d]", list, i);
                ok &= use(c, e, g, cn, get(c, e, "params"), i, item);
                inst = c->t->nnode - 1;
                while (inst >= 0 && c->t->node[inst].parent != g) inst = c->t->node[inst].parent;
                if (inst >= 0) {
                    char err[120];

                    SDL_snprintf(cond, sizeof cond, "%s > %d", list, i);
                    c->t->node[inst].vis_expr = ui_expr_parse(c->t, cond, err, sizeof err);
                }
            }
            ok &= extras(c, e, g);
            ok &= own_states(c, e, g);
        }
    } else if (ok) {
        n = new_node(c, type, id, parent);
        if (n < 0) ok = 0;
        else {
            ok &= props(c, e, type, &c->t->node[n].base);
            if (type == N_IMAGE && c->t->node[n].base.img == NULL && json_get(e, "bind") == NULL) {
                ERR(c, "%s: %s: an image needs 'src' or 'bind'", c->file, c->path);
                ok = 0;
            }
            if (type == N_NINE && c->t->node[n].base.img == NULL) ERR(c, "%s: %s: a nine needs 'src'", c->file, c->path), ok = 0;
            if ((type == N_BAR || type == N_ARC || type == N_NUMBER) && json_get(e, "bind") == NULL) ERR(c, "%s: %s: a %s needs 'bind'", c->file, c->path, ty), ok = 0;
            if (!c->t->node[n].base.wpct && json_get(e, "w") != NULL && (c->t->node[n].base.w < 0 || c->t->node[n].base.w > c->cw * 4)) ERR(c, "%s: %s: w: out of range", c->file, c->path), ok = 0;
            if (!c->t->node[n].base.hpct && json_get(e, "h") != NULL && (c->t->node[n].base.h < 0 || c->t->node[n].base.h > c->ch * 4)) ERR(c, "%s: %s: h: out of range", c->file, c->path), ok = 0;
            ok &= extras(c, e, n);
            if (json_get(e, "children") != NULL) ok &= elements(c, json_get(e, "children"), n);
            ok &= own_states(c, e, n);
        }
    }
    SDL_strlcpy(c->path, pathsave, sizeof c->path);
    return ok;
}

static int elements(Ctx *c, Json *list, int parent) {
    Json *e;
    int ok = 1;

    list = val(c, list);
    if (list == NULL) return 1;
    if (list->type != '[') {
        ERR(c, "%s: %s: elements: a list expected", c->file, c->path);
        return 0;
    }
    for (e = list->child; e != NULL; e = e->next) ok &= element(c, e, parent);
    return ok;
}

char *(*ui_read_hook)(const char *path, long *len);
char **(*ui_list_hook)(const char *dir, int *n);

static Json *load(Ctx *c, const char *path, const char *shown) {
    JsonInfo info;
    long len = 0;
    char *mem = ui_read_hook != NULL ? ui_read_hook(path, &len) : NULL;
    Json *j = mem != NULL ? json_parse(mem, len, &(const JsonLimits){4 << 20, 48}, &info) : json_load(path, &(const JsonLimits){4 << 20, 48}, &info);

    SDL_free(mem);

    if (j == NULL) {
        ERR(c, "%s: line %d: %s", shown, info.line, info.msg);
        return NULL;
    }
    if (c->nroots < MAX_ROOTS) c->roots[c->nroots++] = j;
    if (json_get(j, "schema") != NULL && json_int(json_get(j, "schema")) != UI_SCHEMA) {
        ERR(c, "%s: schema %d; this game reads schema %d", shown, json_int(json_get(j, "schema")), UI_SCHEMA);
        return NULL;
    }
    return j;
}

static int glob_sorted(const char *dir, char ***out) {
    int n = 0, i, j;
    char **l = ui_list_hook != NULL ? ui_list_hook(dir, &n) : NULL;

    if (l == NULL) l = SDL_GlobDirectory(dir, "*.json", 0, &n);

    for (i = 1; l != NULL && i < n; i++) { /* the same order everywhere */
        for (j = i; j > 0 && strcmp(l[j - 1], l[j]) > 0; j--) {
            char *t = l[j];
            l[j] = l[j - 1], l[j - 1] = t;
        }
    }
    *out = l;
    return l != NULL ? n : 0;
}

/* tokens and components of a theme folder (a required one first) */
static int library(Ctx *c, const char *dir, int depth) {
    char path[1400];
    Json *theme, *req, *tok, *m;
    char **files;
    int n, i, ok = 1;

    SDL_snprintf(path, sizeof path, "%s/theme.json", dir);
    SDL_snprintf(c->file, sizeof c->file, "theme.json");
    theme = load(c, path, path);
    if (theme == NULL) return 0;
    if (depth == 0) {
        float cv[2] = {320, 240};

        if (json_get(theme, "canvas")) nums(c, json_get(theme, "canvas"), "canvas", cv, 2, 0);
        c->cw = cv[0], c->ch = cv[1];
        if (json_get(theme, "safe")) nums(c, json_get(theme, "safe"), "safe", c->t->safe, 4, 1);
        if (json_get(theme, "id") && json_get(theme, "id")->type == 's') SDL_strlcpy(c->t->id, json_get(theme, "id")->str, sizeof c->t->id);
        else ERR(c, "theme.json: id: the theme's id expected"), ok = 0;
    }
    req = json_get(json_get(theme, "requires"), "themes");
    for (i = 0; req != NULL && i < json_len(req); i++) {
        Json *r = json_at(req, i);
        char sub[1200];

        if (r == NULL || r->type != 's' || strchr(r->str, '/') || strchr(r->str, '\\') || strstr(r->str, "..")) {
            ERR(c, "theme.json: requires: a theme id expected"), ok = 0;
            continue;
        }
        if (depth >= 4) {
            ERR(c, "theme.json: requires: deeper than 4"), ok = 0;
            continue;
        }
        SDL_snprintf(sub, sizeof sub, "%s/../%s", dir, r->str);
        if (!SDL_GetPathInfo(sub, NULL)) {
            ERR(c, "theme.json: requires: no theme '%s' beside this one", r->str), ok = 0;
            continue;
        }
        ok &= library(c, sub, depth + 1);
    }
    /* fonts, the first theme's (the required ones' too) */
    for (m = json_get(theme, "fonts") ? json_get(theme, "fonts")->child : NULL; m != NULL; m = m->next) {
        char err[200], fp[1400];

        if (m->type == 's' && strncmp(m->str, "disc:font/", 10) == 0) {
            if (!ui_font_load(c->t, m->key, m->str, err, sizeof err)) ERR(c, "theme.json: fonts: %s: %s", m->key, err), ok = 0;
            continue;
        }
        if (m->type != 's' || m->str[0] == '/' || strstr(m->str, "..") || strchr(m->str, ':')) {
            ERR(c, "theme.json: fonts: %s: a path relative to the theme", m->key), ok = 0;
            continue;
        }
        SDL_snprintf(fp, sizeof fp, "%s/%s", dir, m->str);
        if (!ui_font_load(c->t, m->key, fp, err, sizeof err)) ERR(c, "theme.json: fonts: %s: %s", m->key, err), ok = 0;
    }
    SDL_snprintf(path, sizeof path, "%s/tokens.json", dir);
    if (SDL_GetPathInfo(path, NULL)) {
        SDL_snprintf(c->file, sizeof c->file, "tokens.json");
        tok = load(c, path, "tokens.json");
        if (tok == NULL) ok = 0;
        else if (c->ntok < 8) c->tokens[c->ntok++] = json_get(tok, "tokens") ? json_get(tok, "tokens") : tok;
    }
    SDL_snprintf(path, sizeof path, "%s/components", dir);
    n = glob_sorted(path, &files);
    for (i = 0; i < n; i++) {
        char fp[1400];
        Json *j, *nm;

        SDL_snprintf(fp, sizeof fp, "%s/components/%s", dir, files[i]);
        SDL_snprintf(c->file, sizeof c->file, "components/%s", files[i]);
        j = load(c, fp, c->file);
        if (j == NULL) {
            ok = 0;
            continue;
        }
        nm = json_get(j, "component");
        if (nm == NULL || nm->type != 's' || c->ncomp >= MAX_COMP) {
            ERR(c, "%s: component: its name expected", c->file), ok = 0;
            continue;
        }
        SDL_strlcpy(c->comp[c->ncomp].name, nm->str, sizeof c->comp[0].name);
        c->comp[c->ncomp++].j = j;
    }
    SDL_free(files);
    return ok;
}

UiTheme *ui_theme_load(const char *dir, const UiProvider *p, UiErrors *err) {
    Ctx *c = SDL_calloc(1, sizeof *c);
    UiTheme *t = SDL_calloc(1, sizeof *t);
    char path[1400], **files;
    int ok, n, i;

    if (err) SDL_memset(err, 0, sizeof *err);
    if (c == NULL || t == NULL) {
        SDL_free(c), SDL_free(t);
        return NULL;
    }
    t->node = SDL_calloc(UI_MAX_NODES, sizeof *t->node);
    t->expr = SDL_calloc(UI_MAX_EXPRS, sizeof *t->expr);
    t->seg = SDL_calloc(UI_MAX_SEGS, sizeof *t->seg);
    t->state = SDL_calloc(UI_MAX_STATES, sizeof *t->state);
    t->anim = SDL_calloc(UI_MAX_ANIMS, sizeof *t->anim);
    SDL_strlcpy(t->dir, dir, sizeof t->dir);
    if (p) t->prov = *p;
    c->t = t, c->e = err;
    if (!t->node || !t->expr || !t->seg || !t->state || !t->anim) {
        ui_theme_free(t);
        SDL_free(c);
        return NULL;
    }
    ok = library(c, dir, 0);
    SDL_snprintf(path, sizeof path, "%s/screens", dir);
    n = glob_sorted(path, &files);
    for (i = 0; i < n && t->nscreen < UI_MAX_SCREENS; i++) {
        char fp[1400];
        Json *j, *nm;
        UiScreen *s;
        float cv[2];

        SDL_snprintf(fp, sizeof fp, "%s/screens/%s", dir, files[i]);
        SDL_snprintf(c->file, sizeof c->file, "screens/%s", files[i]);
        j = load(c, fp, c->file);
        if (j == NULL) {
            ok = 0;
            continue;
        }
        nm = json_get(j, "screen");
        if (nm == NULL || nm->type != 's') {
            ERR(c, "%s: screen: the game screen's name expected", c->file), ok = 0;
            continue;
        }
        s = &t->screen[t->nscreen];
        SDL_strlcpy(s->name, nm->str, sizeof s->name);
        cv[0] = c->cw, cv[1] = c->ch;
        if (json_get(j, "canvas")) nums(c, json_get(j, "canvas"), "canvas", cv, 2, 0);
        s->cw = cv[0], s->ch = cv[1];
        c->screen = t->nscreen, c->nodes_in_screen = 0, c->path[0] = 0;
        s->root = new_node(c, N_GROUP, s->name, -1);
        if (s->root < 0) {
            ok = 0;
            break;
        }
        t->node[s->root].base.w = s->cw, t->node[s->root].base.h = s->ch, t->node[s->root].base.wpct = t->node[s->root].base.hpct = 0;
        ok &= elements(c, json_get(j, "elements"), s->root);
        t->nscreen++;
    }
    SDL_free(files);
    if (t->nscreen == 0 && ok) ERR(c, "screens/: no screen"), ok = 0;
    for (i = 0; i < c->nroots; i++) json_free(c->roots[i]);
    SDL_free(c);
    if (!ok) {
        ui_theme_free(t);
        return NULL;
    }
    for (i = 0; i < t->nnode; i++) t->node[i].cur = t->node[i].base;
    ui_expr_cells(t, err);
    return t;
}
