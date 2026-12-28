/* The UI documents' values (ui_doc_int.h): parameters and tokens resolved, then numbers, colours, paints, shadows, names. Each says
   what was expected when the value is no such thing. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_doc_int.h"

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
Json *doc_val(Ctx *c, Json *v) {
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

Json *doc_get(Ctx *c, Json *o, const char *k) {
    return doc_val(c, json_get(o, k));
}

const char *doc_gstr(Ctx *c, Json *v, char *buf, int n) {
    v = doc_val(c, v);
    if (v == NULL || v->type != 's') return NULL;
    return subst(c, v->str, buf, n);
}

int doc_num(Ctx *c, Json *v, const char *k, float *out, uint8_t *pct) {
    v = doc_val(c, v);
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

int doc_color(Ctx *c, Json *v, const char *k, uint32_t *out) {
    v = doc_val(c, v);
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

int doc_paint(Ctx *c, Json *v, const char *k, UiPaint *p) {
    Json *g;

    v = doc_val(c, v);
    SDL_memset(p, 0, sizeof *p);
    if (v == NULL || v->type == 0) return 1;
    if (v->type == '{' && (g = doc_get(c, v, "gradient")) != NULL && g->type == '[' && json_len(g) >= 2 && json_len(g) <= 4) {
        int i;

        p->kind = 2, p->n = (uint8_t)json_len(g);
        doc_num(c, doc_get(c, v, "angle"), "angle", &p->angle, NULL);
        for (i = 0; i < p->n; i++) {
            Json *st = doc_val(c, json_at(g, i));

            if (st == NULL || st->type != '[' || json_len(st) != 2 || !doc_num(c, json_at(st, 0), k, &p->s[i].pos, NULL) || !doc_color(c, json_at(st, 1), k, &p->s[i].c)) {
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
    if (!doc_color(c, v, k, &p->s[0].c)) return 0;
    p->kind = p->s[0].c != 0 ? 1 : 0, p->n = 1;
    return 1;
}

int doc_shadow(Ctx *c, Json *v, const char *k, UiShadow *s) {
    v = doc_val(c, v);
    if (v == NULL || v->type != '[' || json_len(v) != 4) {
        ERR(c, "%s: %s: %s: [dx, dy, blur, colour] expected", c->file, c->path, k);
        return 0;
    }
    return doc_num(c, json_at(v, 0), k, &s->dx, NULL) && doc_num(c, json_at(v, 1), k, &s->dy, NULL) && doc_num(c, json_at(v, 2), k, &s->blur, NULL) &&
           doc_color(c, json_at(v, 3), k, &s->c);
}

int doc_nums(Ctx *c, Json *v, const char *k, float *out, int n, int spread) {
    int i;

    v = doc_val(c, v);
    if (v != NULL && v->type == 'n' && spread) {
        for (i = 0; i < n; i++) out[i] = (float)v->num;
        return 1;
    }
    if (v == NULL || v->type != '[' || json_len(v) != n) {
        ERR(c, "%s: %s: %s: %d numbers expected", c->file, c->path, k, n);
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (!doc_num(c, json_at(v, i), k, &out[i], NULL)) return 0;
    }
    return 1;
}

int doc_pick(Ctx *c, Json *v, const char *k, const char *const *names, uint8_t *out) {
    int i;

    v = doc_val(c, v);
    for (i = 0; v != NULL && v->type == 's' && names[i] != NULL; i++) {
        if (strcmp(names[i], v->str) == 0) return *out = (uint8_t)i, 1;
    }
    ERR(c, "%s: %s: %s: one of", c->file, c->path, k);
    for (i = 0; names[i] != NULL; i++) ui_err(c->e, 1, "  %s", names[i]), c->e->warnings--;
    return 0;
}

int doc_boolv(Ctx *c, Json *v, const char *k, uint8_t *out) {
    v = doc_val(c, v);
    if (v == NULL || v->type != 'b') {
        ERR(c, "%s: %s: %s: true or false expected", c->file, c->path, k);
        return 0;
    }
    *out = (uint8_t)(v->num != 0);
    return 1;
}
