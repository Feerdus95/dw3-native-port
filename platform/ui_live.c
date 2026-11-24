/* The live link (docs/ui-hd/05, section 7), the game's side: with ui_live = 1 the game shows the theme the UI Studio writes to
   data/ui/.live/theme/ (it reloads when editor.json changes) and gives it back the values of its bindings, ten times a second, in
   data/ui/.live/state.json. The editor's simulation then follows the game. Files only: written through a temp file and a rename. */
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "platform.h"
#include "ui_game.h"

int g_ui_live;

static void live_path(char *o, size_t n, const char *name) {
    SDL_snprintf(o, n, "%sui/.live/%s", data_dir(), name);
}

/* the theme the editor pushed, when the link is on and there is one */
int ui_live_theme_dir(char *dir, size_t n) {
    char f[600];

    if (!g_ui_live) return 0;
    live_path(dir, n, "theme");
    SDL_snprintf(f, sizeof f, "%s/theme.json", dir);
    return SDL_GetPathInfo(f, NULL) ? 1 : 0;
}

/* the editor wrote a new version since the last call (looked at four times a second) */
int ui_live_changed(void) {
    static SDL_Time seen;
    static Uint64 t;
    SDL_PathInfo pi;
    char f[600];
    Uint64 now = SDL_GetTicks();

    if (!g_ui_live || now - t < 250) return 0;
    t = now;
    live_path(f, sizeof f, "editor.json");
    if (!SDL_GetPathInfo(f, &pi) || pi.modify_time == seen) return 0;
    {
        int first = seen == 0;

        seen = pi.modify_time;
        return !first;
    }
}

typedef struct {
    char buf[1 << 16];
    int n, any;
} Out;

static void put(Out *o, const char *fmt, ...) {
    va_list ap;

    if (o->n >= (int)sizeof o->buf - 1) return;
    va_start(ap, fmt);
    o->n += SDL_vsnprintf(o->buf + o->n, sizeof o->buf - (size_t)o->n, fmt, ap);
    va_end(ap);
    if (o->n > (int)sizeof o->buf - 1) o->n = (int)sizeof o->buf - 1;
}

static void put_str(Out *o, const char *s) {
    put(o, "\"");
    for (; s != NULL && *s && o->n < (int)sizeof o->buf - 8; s++) {
        if (*s == '"' || *s == '\\') put(o, "\\%c", *s);
        else if ((unsigned char)*s < 32) put(o, " ");
        else put(o, "%c", *s);
    }
    put(o, "\"");
}

/* the name with each [] made [i] */
static void key_of(char *out, size_t cap, const char *name, const int idx[2]) {
    int u = 0;
    size_t k = 0;

    for (; *name && k + 12 < cap; name++) {
        if (name[0] == '[' && name[1] == ']' && u < 2) k += (size_t)SDL_snprintf(out + k, cap - k, "[%d]", idx[u++]), name++;
        else out[k++] = *name;
    }
    out[k] = 0;
}

static int brackets(const char *s) {
    int n = 0;

    for (; s[0] && s[1]; s++) n += s[0] == '[' && s[1] == ']';
    return n;
}

static int find_def(const UiProvider *p, const char *name, size_t len) {
    int i;

    for (i = 0; i < p->ndefs; i++) {
        if (strlen(p->defs[i].name) == len && strncmp(p->defs[i].name, name, len) == 0 && p->defs[i].type == UI_T_LIST) return i;
    }
    return -1;
}

static void one(Out *o, const UiProvider *p, int id, const int idx[2]) {
    UiValue v = {0};
    char key[160];

    if (!p->get(p->ctx, id, idx, &v) || v.type == 0 || v.type == UI_T_IMG) return;
    key_of(key, sizeof key, p->defs[id].name, idx);
    put(o, "%s", o->any ? "," : ""), o->any = 1;
    put_str(o, key);
    put(o, ":");
    if (v.type == UI_T_STR) put_str(o, v.str);
    else put(o, "%.10g", v.num);
}

/* the count of the list a name with [] sits in: the part up to its last [] */
static int count_of(const UiProvider *p, const char *name, int depth, const int idx[2]) {
    const char *at = name;
    int k, li;
    UiValue v = {0};

    for (k = 0; k < depth; k++) at = strstr(at, "[]") + 2;
    li = find_def(p, name, (size_t)(at - name - 2));
    if (li < 0 || !p->get(p->ctx, li, idx, &v)) return 0;
    return v.num < 0 ? 0 : v.num > 16 ? 16 : (int)v.num;
}

/* every binding the game has now, at ten times a second, to data/ui/.live/state.json */
void ui_live_write(const UiProvider *p) {
    static Uint64 t;
    static Out o;
    Uint64 now = SDL_GetTicks();
    int id;
    char f[600], tmp[620];

    if (!g_ui_live || p == NULL || p->ndefs <= 0 || now - t < 100) return;
    t = now;
    o.n = 0, o.any = 0;
    put(&o, "{\"values\":{");
    for (id = 0; id < p->ndefs; id++) {
        int idx[2] = {0, 0}, b = brackets(p->defs[id].name);

        if (b == 0) one(&o, p, id, idx);
        else {
            int n0 = count_of(p, p->defs[id].name, 1, idx), i, j;

            for (i = 0; i < n0; i++) {
                idx[0] = i, idx[1] = 0;
                if (b == 1) one(&o, p, id, idx);
                else {
                    int n1 = count_of(p, p->defs[id].name, 2, idx);

                    for (j = 0; j < n1; j++) idx[1] = j, one(&o, p, id, idx);
                }
            }
        }
    }
    put(&o, "}}");
    live_path(f, sizeof f, "state.json");
    SDL_snprintf(tmp, sizeof tmp, "%s.tmp", f);
    live_path(tmp, sizeof tmp, "");
    SDL_CreateDirectory(tmp); /* the editor makes it too; with only the game running there is nobody to read it anyway */
    SDL_snprintf(tmp, sizeof tmp, "%s.tmp", f);
    if (SDL_SaveFile(tmp, o.buf, (size_t)o.n)) SDL_RenamePath(tmp, f);
}
