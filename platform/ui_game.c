/* The game's side of the HD UI (ui_game.h): picks and loads the theme, merges the adapters' bindings into the one table themes are
   checked against, and makes the frame the renderers draw. With the theme "classic" none of it runs. */
#include <SDL3/SDL.h>
#include <string.h>
#include <stdio.h>
#include "platform.h"
#include "ui_game.h"

#define MAX_ADAPTERS 16
#define MAX_DEFS 512

char g_ui_theme[32] = "classic";

extern const UiAdapter *const UI_ADAPTERS[]; /* ui_adapters.c, NULL-terminated */

static UiTheme *s_theme;
static UiBindingDef s_defs[MAX_DEFS];
static int s_ndefs, s_first[MAX_ADAPTERS + 1], s_nad;
static UiProvider s_prov;
static UiDrawList s_dl;
static char s_loaded[32];
static int s_failed, s_reload;
static Uint64 s_last;

static int get(void *ctx, int id, const int idx[2], UiValue *out) {
    int a;

    (void)ctx;
    for (a = 0; a < s_nad; a++) {
        if (id < s_first[a + 1]) return UI_ADAPTERS[a]->get(id - s_first[a], idx, out);
    }
    return 0;
}

static void merge(void) {
    int a;

    if (s_ndefs > 0) return;
    for (a = 0; UI_ADAPTERS[a] != NULL && a < MAX_ADAPTERS; a++) {
        const UiAdapter *ad = UI_ADAPTERS[a];

        s_first[a] = s_ndefs;
        if (s_ndefs + ad->ndefs > MAX_DEFS) break;
        SDL_memcpy(&s_defs[s_ndefs], ad->defs, sizeof(UiBindingDef) * ad->ndefs);
        s_ndefs += ad->ndefs;
        s_nad = a + 1;
    }
    s_first[s_nad] = s_ndefs;
    s_prov.defs = s_defs, s_prov.ndefs = s_ndefs, s_prov.get = get, s_prov.ctx = NULL;
}

static const char *wanted(void) {
    const char *e = SDL_getenv("DW3_UI_THEME");

    return e != NULL && e[0] ? e : g_ui_theme;
}

static int active_name(const char *n) {
    return n[0] != 0 && strcmp(n, "classic") != 0;
}

static void drop(void) {
    if (s_theme != NULL) ui_theme_free(s_theme);
    s_theme = NULL, s_loaded[0] = 0;
}

static int try_load(const char *name) {
    char dir[512];
    UiErrors e;
    int i;

    merge();
    if (strchr(name, '/') || strchr(name, '\\') || strstr(name, "..")) {
        SDL_Log("ui: theme '%s': not a folder name", name);
        return 0;
    }
    SDL_snprintf(dir, sizeof dir, "%sui/%s", data_dir(), name);
    s_theme = ui_theme_load(dir, &s_prov, &e);
    for (i = 0; i < e.n; i++) SDL_Log("ui: %s: %s%s", name, e.item[i].warning ? "warning: " : "", e.item[i].text);
    if (s_theme == NULL) {
        SDL_Log("ui: theme '%s' not loaded (%d errors): the original interface is used", name, e.errors);
        return 0;
    }
    SDL_strlcpy(s_loaded, name, sizeof s_loaded);
    if (s_dl.v == NULL) ui_drawlist_init(&s_dl, 1 << 18, 1024);
    s_last = SDL_GetTicksNS();
    SDL_Log("ui: theme '%s' loaded, %d screens", name, ui_screen_count(s_theme));
    return 1;
}

void ui_game_reload(void) {
    s_reload = 1;
}

static void sync_theme(void) {
    const char *w = wanted();

    if (s_reload || (s_theme != NULL && strcmp(s_loaded, w) != 0)) {
        drop();
        s_failed = 0, s_reload = 0;
    }
    if (s_theme == NULL && !s_failed && active_name(w)) s_failed = !try_load(w);
}

const UiDrawList *ui_game_frame(int win_w, int win_h, const int vp[4]) {
    UiView v;
    Uint64 now = SDL_GetTicksNS();
    int a;

    sync_theme();
    if (s_theme == NULL) return NULL;
    for (a = 0; a < s_nad; a++) {
        if (UI_ADAPTERS[a]->update) UI_ADAPTERS[a]->update();
    }
    v.x = (float)vp[0], v.y = (float)vp[1], v.w = (float)vp[2], v.h = (float)vp[3];
    v.win_w = win_w, v.win_h = win_h, v.wide = gte_widescreen();
    ui_frame(s_theme, &v, (float)((now - s_last) / 1e9), &s_dl);
    s_last = now;
    return s_dl.nv > 0 ? &s_dl : NULL;
}

int ui_game_replaces(const char *screen) {
    sync_theme();
    return s_theme != NULL && ui_screen_find(s_theme, screen) >= 0;
}

void ui_game_show(const char *screen, int on) {
    int s;

    if (s_theme != NULL && (s = ui_screen_find(s_theme, screen)) >= 0) ui_screen_show(s_theme, s, on);
}

int ui_game_dump_bindings(char *out, int n) {
    int i, o = 0;
    static const char *const T[] = {"?", "number", "text", "image", "list"};

    merge();
    for (i = 0; i < s_ndefs && o < n; i++) {
        o += SDL_snprintf(out + o, (size_t)(n - o), "%s\t%s\t%g\t%g\t%s\n", s_defs[i].name, T[s_defs[i].type & 7 ? s_defs[i].type : 0], s_defs[i].lo, s_defs[i].hi,
                          s_defs[i].desc ? s_defs[i].desc : "");
    }
    return o;
}

int ui_game_check(const char *dir, void (*print)(const char *line)) {
    UiErrors e;
    UiTheme *t;
    char line[320];
    int i;

    merge();
    t = ui_theme_load(dir, &s_prov, &e);
    for (i = 0; i < e.n; i++) {
        SDL_snprintf(line, sizeof line, "%s%s", e.item[i].warning ? "warning: " : "error: ", e.item[i].text);
        print(line);
    }
    if (t != NULL) {
        SDL_snprintf(line, sizeof line, "ok: theme '%s', %d screens, %d warnings", ui_theme_id(t), ui_screen_count(t), e.warnings);
        print(line);
        ui_theme_free(t);
    }
    return e.errors;
}

void ui_game_shutdown(void) {
    drop();
    ui_drawlist_free(&s_dl);
}
