/* native.ini's options that are a variable (options_list.h): read into it, and written from it */
#include <SDL3/SDL.h>
#include "platform.h"
#include "../include/native_ui_minimap.h"
#include "options.h"

static const struct {
    const char *key;
    int kind, min, max, *var;
} OPT[] = {
#define OPTION(id, key, kind, var, def, min, max, step) {key, kind, min, max, &var},
#define OPTION_OWN(id, key, kind, def, min, max, step)
#include "options_list.h"
};

static const char *const RENDERERS[] = {RENDERER_KEY_LIST}, *const DISPFPS[] = {DISPFPS_KEY_LIST};

/* The words a kind is written as, NULL for a number */
static const char *const *words(int kind, int *n) {
    switch (kind) {
    case K_ICONS: *n = ICONS_COUNT; return ICON_NAMES;
    case K_RENDERER: *n = SDL_arraysize(RENDERERS); return RENDERERS;
    case K_DISPFPS: *n = SDL_arraysize(DISPFPS); return DISPFPS;
    case K_GAME_LANG: *n = 8; return GAME_LANG_KEYS;
    }
    return NULL;
}

int option_read(const char *key, const char *value) {
    const char *const *w;
    int i, k, n, v = SDL_atoi(value);

    for (i = 0; i < (int)SDL_arraysize(OPT); i++) {
        if (SDL_strcasecmp(key, OPT[i].key) == 0) {
            break;
        }
    }
    if (i == SDL_arraysize(OPT)) {
        return 0;
    }
    if ((w = words(OPT[i].kind, &n)) != NULL) {
        for (k = 0; k < n && SDL_strcasecmp(value, w[k]) != 0; k++) {
        }
        if (k < n) {
            *OPT[i].var = k;
        } else if (OPT[i].kind != K_ICONS) { /* a word that isn't one: the first, but the icons stay */
            *OPT[i].var = 0;
        }
    } else if (OPT[i].kind == K_BOOL) {
        *OPT[i].var = v != 0;
    } else if (OPT[i].kind == K_PERCENT) { /* kept as 0-32767, the percentage is the menus' */
        *OPT[i].var = SDL_clamp(v, 0, 32767);
    } else {
        *OPT[i].var = SDL_clamp(v, OPT[i].kind == K_TIMES ? 1 : OPT[i].min, OPT[i].max);
    }
    return 1;
}

int option_write(int i, char *key, size_t ksize, char *value, size_t vsize) {
    const char *const *w;
    int n;

    if (i < 0 || i >= (int)SDL_arraysize(OPT)) {
        return 0;
    }
    SDL_strlcpy(key, OPT[i].key, ksize);
    if ((w = words(OPT[i].kind, &n)) != NULL) {
        SDL_strlcpy(value, w[*OPT[i].var >= 0 && *OPT[i].var < n ? *OPT[i].var : 0], vsize);
    } else {
        SDL_snprintf(value, vsize, "%d", *OPT[i].var);
    }
    return 1;
}
