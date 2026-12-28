/* The UI runtime's documents (ui_int.h): a theme folder read, checked and built into nodes once. Components are expanded where they
   are used (their parameters put into the strings), tokens ("$name") replaced, images and fonts loaded. Every error names the file,
   the element's path and the property; a theme with one is not used (ui_theme_load gives NULL).
   Here the load itself; ui_doc_value.c reads the values, ui_doc_tex.c the pictures (and the .uit format), ui_doc_props.c an element's
   properties, ui_doc_node.c the elements, ui_doc_state.c their bindings, animations and states. */
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <string.h>
#include "ui_doc_int.h"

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

        if (json_get(theme, "canvas")) doc_nums(c, json_get(theme, "canvas"), "canvas", cv, 2, 0);
        c->cw = cv[0], c->ch = cv[1];
        if (json_get(theme, "safe")) doc_nums(c, json_get(theme, "safe"), "safe", c->t->safe, 4, 1);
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
        if (json_get(j, "canvas")) doc_nums(c, json_get(j, "canvas"), "canvas", cv, 2, 0);
        s->cw = cv[0], s->ch = cv[1];
        c->screen = t->nscreen, c->nodes_in_screen = 0, c->path[0] = 0;
        s->root = doc_new_node(c, N_GROUP, s->name, -1);
        if (s->root < 0) {
            ok = 0;
            break;
        }
        t->node[s->root].base.w = s->cw, t->node[s->root].base.h = s->ch, t->node[s->root].base.wpct = t->node[s->root].base.hpct = 0;
        ok &= doc_elements(c, json_get(j, "elements"), s->root);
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
