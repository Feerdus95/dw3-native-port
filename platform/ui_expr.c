/* The UI runtime's conditions, number expressions and text formats (ui_int.h). A closed little grammar, read once at load:
     or  := and ('or' | '||') and ...      and := not ('and' | '&&') not ...     not := ('not' | '!') not | cmp
     cmp := sum [('==' | '!=' | '<' | '<=' | '>' | '>=') sum]      sum := term ('+' | '-') term ...
     term := unary ('*' | '/') unary ...      unary := '-' unary | atom
     atom := number | 'string' | true | false | binding | '(' or ')' | filled('image', cols, rows, sum)
   filled() is 1 when the cell of an image of the theme's (cut in a cols x rows grid, as an image's "frames") has anything
   drawn in it: a theme's local/ picture that isn't there, or a blank cell, is 0. A binding is a name of the provider's (ui_binding_parse), "tech.list[3].mp_cost". Nothing in it runs code or loops. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "ui_int.h"

typedef struct {
    UiTheme *t;
    const char *s;
    char *err;
    int nerr;
} P;

static int fail(P *p, const char *why) {
    if (p->err[0] == 0) SDL_snprintf(p->err, p->nerr, "%s at '%.20s'", why, p->s);
    return -1;
}

static int node(P *p, int op, int a, int b) {
    UiExpr *e;

    if (p->t->nexpr >= UI_MAX_EXPRS) return fail(p, "too many expressions");
    e = &p->t->expr[p->t->nexpr];
    SDL_memset(e, 0, sizeof *e);
    e->op = (uint8_t)op, e->a = a, e->b = b, e->bind = -1;
    return p->t->nexpr++;
}

static void ws(P *p) {
    while (*p->s == ' ' || *p->s == '\t') p->s++;
}

static int word(P *p, const char *w) {
    size_t n = strlen(w);

    ws(p);
    if (strncmp(p->s, w, n) == 0 && !SDL_isalnum((unsigned char)p->s[n]) && p->s[n] != '_') {
        p->s += n;
        return 1;
    }
    return 0;
}

static int sym(P *p, const char *w) {
    size_t n = strlen(w);

    ws(p);
    if (strncmp(p->s, w, n) == 0) {
        p->s += n;
        return 1;
    }
    return 0;
}

static int p_or(P *p);
static int p_sum(P *p);

/* filled('image', cols, rows, cell): the image's cells are worked out once the theme is read (ui_expr_cells) */
static int p_filled(P *p) {
    const char *q;
    char *end;
    double cols, rows;
    int e, a;

    sym(p, "(");
    ws(p);
    if (*p->s != '\'' || (q = strchr(p->s + 1, '\'')) == NULL) return fail(p, "filled('image', cols, rows, cell): the image's path expected");
    if ((e = node(p, E_FILLED, 0, 0)) < 0) return -1;
    p->t->expr[e].str = SDL_strndup(p->s + 1, (size_t)(q - p->s - 1));
    p->s = q + 1;
    if (!sym(p, ",")) return fail(p, "',' expected");
    ws(p), cols = SDL_strtod(p->s, &end), p->s = end;
    if (!sym(p, ",")) return fail(p, "',' expected");
    ws(p), rows = SDL_strtod(p->s, &end), p->s = end;
    if (cols < 1 || rows < 1 || cols != (int)cols || rows != (int)rows || cols * rows > 64) return fail(p, "filled(): a grid of whole cols x rows, at most 64 cells");
    if (!sym(p, ",")) return fail(p, "',' expected");
    if ((a = p_sum(p)) < 0) return -1;
    if (!sym(p, ")")) return fail(p, "')' expected");
    p->t->expr[e].a = a, p->t->expr[e].idx[0] = (int)cols, p->t->expr[e].idx[1] = (int)rows;
    return e;
}

static int p_atom(P *p) {
    int e;

    ws(p);
    if (sym(p, "(")) {
        e = p_or(p);
        if (e < 0) return -1;
        return sym(p, ")") ? e : fail(p, "')' expected");
    }
    if (*p->s == '\'') {
        const char *q = strchr(p->s + 1, '\'');

        if (q == NULL) return fail(p, "unclosed string");
        if ((e = node(p, E_STR, 0, 0)) < 0) return -1;
        p->t->expr[e].str = SDL_strndup(p->s + 1, (size_t)(q - p->s - 1));
        p->s = q + 1;
        return e;
    }
    if (SDL_isdigit((unsigned char)*p->s) || (*p->s == '.' && SDL_isdigit((unsigned char)p->s[1]))) {
        char *end;
        double v = SDL_strtod(p->s, &end);

        if ((e = node(p, E_NUM, 0, 0)) < 0) return -1;
        p->t->expr[e].num = v;
        p->s = end;
        return e;
    }
    if (word(p, "true") || word(p, "false")) {
        if ((e = node(p, E_NUM, 0, 0)) < 0) return -1;
        p->t->expr[e].num = p->s[-1] == 'e' && p->s[-2] == 'u';
        return e;
    }
    if (SDL_isalpha((unsigned char)*p->s) || *p->s == '_') {
        char name[96];
        int n = 0, idx[2];

        while ((SDL_isalnum((unsigned char)*p->s) || (strchr("_.[]", *p->s) != NULL && *p->s)) && n < (int)sizeof name - 1) {
            name[n++] = *p->s++;
        }
        name[n] = 0;
        if (SDL_strcmp(name, "view.wide") == 0) return node(p, E_WIDE, 0, 0); /* 1 in a 16:9 view, 0 in 4:3 */
        if (SDL_strcmp(name, "filled") == 0 && (ws(p), *p->s == '(')) return p_filled(p);
        if ((e = node(p, E_BIND, 0, 0)) < 0) return -1;
        p->t->expr[e].bind = ui_binding_parse(&p->t->prov, name, idx);
        if (p->t->expr[e].bind < 0) {
            SDL_snprintf(p->err, p->nerr, "unknown binding '%s'", name);
            return -1;
        }
        p->t->expr[e].idx[0] = idx[0], p->t->expr[e].idx[1] = idx[1];
        return e;
    }
    return fail(p, "value expected");
}

static int p_unary(P *p) {
    int a;

    if (sym(p, "-")) return (a = p_unary(p)) < 0 ? -1 : node(p, E_NEG, a, 0);
    return p_atom(p);
}

static int p_term(P *p) {
    int a = p_unary(p), b;

    while (a >= 0) {
        int op = sym(p, "*") ? E_MUL : sym(p, "/") ? E_DIV : -1;

        if (op < 0) break;
        if ((b = p_unary(p)) < 0) return -1;
        a = node(p, op, a, b);
    }
    return a;
}

static int p_sum(P *p) {
    int a = p_term(p), b;

    while (a >= 0) {
        int op = sym(p, "+") ? E_ADD : (ws(p), p->s[0] == '-') ? (p->s++, E_SUB) : -1;

        if (op < 0) break;
        if ((b = p_term(p)) < 0) return -1;
        a = node(p, op, a, b);
    }
    return a;
}

static int p_cmp(P *p) {
    int a = p_sum(p), b, op;

    if (a < 0) return -1;
    op = sym(p, "==") ? E_EQ : sym(p, "!=") ? E_NE : sym(p, "<=") ? E_LE : sym(p, ">=") ? E_GE : sym(p, "<") ? E_LT : sym(p, ">") ? E_GT : -1;
    if (op < 0) return a;
    if ((b = p_sum(p)) < 0) return -1;
    return node(p, op, a, b);
}

static int p_not(P *p) {
    int a;

    if (word(p, "not") || (ws(p), p->s[0] == '!' && p->s[1] != '=' ? (p->s++, 1) : 0)) {
        return (a = p_not(p)) < 0 ? -1 : node(p, E_NOT, a, 0);
    }
    return p_cmp(p);
}

static int p_and(P *p) {
    int a = p_not(p), b;

    while (a >= 0 && (word(p, "and") || sym(p, "&&"))) {
        if ((b = p_not(p)) < 0) return -1;
        a = node(p, E_AND, a, b);
    }
    return a;
}

static int p_or(P *p) {
    int a = p_and(p), b;

    while (a >= 0 && (word(p, "or") || sym(p, "||"))) {
        if ((b = p_and(p)) < 0) return -1;
        a = node(p, E_OR, a, b);
    }
    return a;
}

int ui_expr_parse(UiTheme *t, const char *src, char *err, int nerr) {
    P p = {t, src, err, nerr};
    int e;

    err[0] = 0;
    e = p_or(&p);
    if (e < 0) return -1;
    ws(&p);
    if (*p.s != 0) return fail(&p, "unexpected text");
    return e;
}

int ui_expr_val(UiTheme *t, int i, UiValue *v) {
    const UiExpr *e = &t->expr[i];
    UiValue a, b;

    SDL_memset(v, 0, sizeof *v);
    v->type = UI_T_NUM;
    switch (e->op) {
    case E_NUM: v->num = e->num; return 1;
    case E_WIDE: v->num = t->wide; return 1;
    case E_FILLED: {
        int cell = (int)ui_expr_num(t, e->a);

        v->num = cell >= 0 && cell < e->idx[0] * e->idx[1] && (e->cells >> cell & 1);
        return 1;
    }
    case E_STR: v->type = UI_T_STR, v->str = e->str; return 1;
    case E_BIND:
        if (t->prov.get == NULL || !t->prov.get(t->prov.ctx, e->bind, e->idx, v) || v->type == 0) {
            SDL_memset(v, 0, sizeof *v);
            v->type = UI_T_NUM; /* no value now: 0 */
            return 0;
        }
        if (v->type == UI_T_LIST) v->type = UI_T_NUM; /* a list's value is its count */
        return 1;
    case E_NOT: v->num = ui_expr_num(t, e->a) == 0; return 1;
    case E_NEG: v->num = -ui_expr_num(t, e->a); return 1;
    case E_AND: v->num = ui_expr_num(t, e->a) != 0 && ui_expr_num(t, e->b) != 0; return 1;
    case E_OR: v->num = ui_expr_num(t, e->a) != 0 || ui_expr_num(t, e->b) != 0; return 1;
    default: break;
    }
    ui_expr_val(t, e->a, &a);
    ui_expr_val(t, e->b, &b);
    if ((e->op == E_EQ || e->op == E_NE) && (a.type == UI_T_STR || b.type == UI_T_STR)) {
        int same = a.type == b.type && SDL_strcmp(a.str ? a.str : "", b.str ? b.str : "") == 0;

        v->num = e->op == E_EQ ? same : !same;
        return 1;
    }
    switch (e->op) {
    case E_EQ: v->num = a.num == b.num; break;
    case E_NE: v->num = a.num != b.num; break;
    case E_LT: v->num = a.num < b.num; break;
    case E_LE: v->num = a.num <= b.num; break;
    case E_GT: v->num = a.num > b.num; break;
    case E_GE: v->num = a.num >= b.num; break;
    case E_ADD: v->num = a.num + b.num; break;
    case E_SUB: v->num = a.num - b.num; break;
    case E_MUL: v->num = a.num * b.num; break;
    case E_DIV: v->num = b.num != 0 ? a.num / b.num : 0; break;
    default: break;
    }
    return 1;
}

void ui_expr_cells(UiTheme *t, UiErrors *err) {
    int i, k, x, y;

    for (i = 0; i < t->nexpr; i++) {
        UiExpr *e = &t->expr[i];
        const UiTex *tx = NULL;

        if (e->op != E_FILLED) continue;
        for (k = 0; k < t->ntex && tx == NULL; k++) {
            if (SDL_strcmp(t->tex_path[k], e->str) == 0) tx = t->tex[k];
        }
        if (tx == NULL) {
            if (err) ui_err(err, 1, "filled('%s'): no image of the theme's has that path (an element must show it)", e->str);
            continue;
        }
        for (k = 0; k < e->idx[0] * e->idx[1]; k++) {
            int c = k % e->idx[0], r = k / e->idx[0];
            int x0 = c * tx->w / e->idx[0], x1 = (c + 1) * tx->w / e->idx[0], y0 = r * tx->h / e->idx[1], y1 = (r + 1) * tx->h / e->idx[1];

            for (y = y0; y < y1 && !(e->cells >> k & 1); y++) {
                for (x = x0; x < x1; x++) {
                    size_t at = (size_t)y * tx->w + x;

                    if (tx->ix != NULL ? tx->pal[tx->ix[at]] >> 24 != 0 : tx->px[at * 4 + 3] != 0) {
                        e->cells |= (uint64_t)1 << k;
                        break;
                    }
                }
            }
        }
    }
}

double ui_expr_num(UiTheme *t, int e) {
    UiValue v;

    if (e < 0) return 0;
    ui_expr_val(t, e, &v);
    return v.type == UI_T_STR ? (v.str != NULL && v.str[0] != 0) : v.num;
}

/* "HP {player.hp}/{player.max_hp:04}", "{img:icons.button[0]}"; {{ and }} are a brace */
int ui_format_parse(UiTheme *t, const char *src, int *seg0, int *nseg, char *err, int nerr) {
    char lit[512];
    int n = 0;

    *seg0 = t->nseg, *nseg = 0;
    err[0] = 0;
    while (1) {
        if (*src == 0 || (*src == '{' && src[1] != '{')) {
            if (n > 0) {
                if (t->nseg >= UI_MAX_SEGS) return SDL_snprintf(err, nerr, "too many text pieces"), -1;
                SDL_memset(&t->seg[t->nseg], 0, sizeof t->seg[0]);
                lit[n] = 0;
                t->seg[t->nseg].lit = SDL_strdup(lit);
                t->nseg++, (*nseg)++, n = 0;
            }
            if (*src == 0) return 0;
            {
                const char *end = strchr(src, '}');
                char inner[160], *colon;
                UiSeg *s;
                int img = 0;

                if (end == NULL || end - src - 1 >= (int)sizeof inner) return SDL_snprintf(err, nerr, "unclosed '{' in '%.40s'", src), -1;
                SDL_memcpy(inner, src + 1, (size_t)(end - src - 1));
                inner[end - src - 1] = 0;
                src = end + 1;
                if (strncmp(inner, "img:", 4) == 0) {
                    img = 1;
                    SDL_memmove(inner, inner + 4, strlen(inner + 4) + 1);
                }
                if (t->nseg >= UI_MAX_SEGS) return SDL_snprintf(err, nerr, "too many text pieces"), -1;
                s = &t->seg[t->nseg];
                SDL_memset(s, 0, sizeof *s);
                s->kind = img ? 2 : 1, s->prec = -1;
                colon = img ? NULL : strrchr(inner, ':');
                if (colon != NULL) {
                    *colon++ = 0;
                    if (*colon == '0') s->zero = 1;
                    s->width = SDL_atoi(colon);
                    if (strchr(colon, '.') != NULL) s->prec = SDL_atoi(strchr(colon, '.') + 1);
                }
                if ((s->expr = ui_expr_parse(t, inner, err, nerr)) < 0) return -1;
                t->nseg++, (*nseg)++;
            }
            continue;
        }
        if ((*src == '{' || *src == '}') && src[1] == *src) src++;
        if (n < (int)sizeof lit - 1) lit[n++] = *src;
        src++;
    }
}

/* The text now, UTF-8; an image piece puts its texture in imgs and the byte it sits at in img_at */
int ui_format_text(UiTheme *t, int seg0, int nseg, char *out, int n, UiTex **imgs, int *img_at, int maximg, int *nimg) {
    int len = 0, i;

    *nimg = 0;
    out[0] = 0;
    for (i = 0; i < nseg; i++) {
        const UiSeg *s = &t->seg[seg0 + i];
        char buf[256];

        buf[0] = 0;
        if (s->kind == 0) {
            SDL_strlcpy(buf, s->lit, sizeof buf);
        } else {
            UiValue v;

            ui_expr_val(t, s->expr, &v);
            if (s->kind == 2) {
                if (v.type == UI_T_IMG && v.img != NULL && *nimg < maximg) {
                    imgs[*nimg] = v.img, img_at[*nimg] = len, (*nimg)++;
                }
                continue;
            }
            if (v.type == UI_T_STR) {
                SDL_strlcpy(buf, v.str ? v.str : "", sizeof buf);
            } else if (s->prec >= 0) {
                SDL_snprintf(buf, sizeof buf, s->zero ? "%0*.*f" : "%*.*f", s->width, s->prec, v.num);
            } else {
                SDL_snprintf(buf, sizeof buf, s->zero ? "%0*lld" : "%*lld", s->width, (long long)(v.num < 0 ? v.num - 0.5 : v.num + 0.5));
            }
        }
        len += SDL_snprintf(out + len, len < n ? (size_t)(n - len) : 0, "%s", buf);
        if (len >= n) {
            len = n - 1;
            break;
        }
    }
    return len;
}
