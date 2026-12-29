/* Every option native.ini saves, read from it and written back when changed. Only what changed is written. */
#include "launcher.h"
#include "options.h"
#include "../platform/junior_skins.h"

static const struct { const char *key; Uint8 kind; short def, min, max, step; } DEF[O_COUNT] = {
#define OPTION(id, key, kind, var, def, min, max, step) {key, kind, def, min, max, step},
#define OPTION_OWN(id, key, kind, def, min, max, step) {key, kind, def, min, max, step},
#include "options_list.h"
};
static const char *const ICON_KEYS[] = {ICON_KEY_LIST};
static const char *const RENDERER_KEYS[] = {RENDERER_KEY_LIST};
static const char *const DISPFPS_KEYS[] = {DISPFPS_KEY_LIST};
static const char *const RULES_KEYS[] = {RULES_KEY_LIST};
static const char *const THEME_KEYS[] = {"classic", "classic-edit"};
static const char *const GAME_LANG_KEYS[] = {GAME_LANG_KEY_LIST};
static const char *const GAME_LANG_NAMES[] = {NULL, "English", "Français", "Deutsch", "Italiano", "Español", "Japanese", "RETRAD"};
static const char *const ICON_NAMES[] = {NULL, "PS1", "PS3", "PS4", "PS5", "Xbox 360", "Xbox One", "Xbox Series", "Switch", NULL};

static short s_value[O_COUNT];
static bool s_dirty[O_COUNT];

void options_load(void)
{
    char v[32];
    binds_load();
    rando_load();
    for (int o = 0; o < O_COUNT; o++) {
        s_value[o] = DEF[o].def;
        s_dirty[o] = false;
        if (!ini_get("native.ini", DEF[o].key, v, sizeof v)) {
            /* an older file's extra_elements = 1 is rules' elements alone */
            if (DEF[o].kind == K_RULES && ini_get("native.ini", "extra_elements", v, sizeof v) && SDL_atoi(v) != 0) {
                s_value[o] = 2;
            }
            continue;
        }
        switch (DEF[o].kind) {
        case K_BOOL: s_value[o] = SDL_atoi(v) != 0; break;
        case K_FPS: s_value[o] = SDL_atoi(v) == 60 ? 60 : 50; break;
        case K_TIMES: s_value[o] = (short)SDL_clamp(SDL_atoi(v), 0, 8); break;
        case K_FOCUS: case K_DVSTYLE: case K_ROULETTE: s_value[o] = (short)SDL_clamp(SDL_atoi(v), 0, 2); break;
        case K_UPMODE: case K_FSR: s_value[o] = (short)SDL_clamp(SDL_atoi(v), 0, 3); break;
        case K_THEME: s_value[o] = !SDL_strcasecmp(v, "classic-edit"); break;
        case K_RENDERER: s_value[o] = !SDL_strcasecmp(v, "d3d12") ? 1 : !SDL_strcasecmp(v, "gl") ? 2 : 0; break;
        case K_DISPFPS:
            for (int i = 0; i < (int)SDL_arraysize(DISPFPS_KEYS); i++) {
                if (!SDL_strcasecmp(v, DISPFPS_KEYS[i])) {
                    s_value[o] = (short)i;
                }
            }
            break;
        case K_RULES:
            for (int i = 0; i < (int)SDL_arraysize(RULES_KEYS); i++) {
                if (!SDL_strcasecmp(v, RULES_KEYS[i])) {
                    s_value[o] = (short)i;
                }
            }
            break;
        case K_GAME_LANG:
            for (int i = 0; i < (int)SDL_arraysize(GAME_LANG_KEYS); i++) {
                if (!SDL_strcasecmp(v, GAME_LANG_KEYS[i])) {
                    s_value[o] = (short)i;
                }
            }
            break;
        case K_NUMBER: case K_RATE: case K_ENCOUNTER: case K_REWARD: s_value[o] = (short)SDL_clamp(SDL_atoi(v), DEF[o].min, DEF[o].max); break;
        case K_PERCENT: s_value[o] = (short)SDL_clamp((SDL_atoi(v) * 100 + 16383) / 32767, 0, 100); break;
        default:
            for (int i = 0; i < (int)SDL_arraysize(ICON_KEYS); i++) {
                if (!SDL_strcasecmp(v, ICON_KEYS[i])) {
                    s_value[o] = (short)i;
                }
            }
            break;
        }
    }
}

static void reset(int from, int to)
{
    for (int o = from; o < to; o++) {
        s_dirty[o] |= s_value[o] != DEF[o].def;
        s_value[o] = DEF[o].def;
    }
}

void options_reset(void)
{
    binds_reset();
    reset(0, O_RANDOMIZER);
    reset(O_RANDO_BITS + 1, O_COUNT);
}

void options_reset_rando(void) { reset(O_RANDOMIZER, O_RANDO_BITS + 1); } /* its rows are together in options_list.h */

bool options_save(void)
{
    static char text[O_COUNT][16];
    IniEdit edits[O_COUNT + 1];
    int n = 0;
    if (!binds_save()) {
        return false;
    }
    for (int o = 0; o < O_COUNT; o++) {
        if (s_dirty[o]) {
            const int v = s_value[o];
            const char *value = text[o];
            if (DEF[o].kind == K_ICONS) {
                value = ICON_KEYS[v];
            } else if (DEF[o].kind == K_THEME) {
                value = THEME_KEYS[v];
            } else if (DEF[o].kind == K_RENDERER) {
                value = RENDERER_KEYS[v];
            } else if (DEF[o].kind == K_DISPFPS) {
                value = DISPFPS_KEYS[v];
            } else if (DEF[o].kind == K_GAME_LANG) {
                value = GAME_LANG_KEYS[v];
            } else if (DEF[o].kind == K_RULES) {
                value = RULES_KEYS[v];
            } else if (DEF[o].kind == K_TIMES && v == 0) {
                value = NULL;
            } else {
                SDL_snprintf(text[o], sizeof text[o], "%d", DEF[o].kind == K_PERCENT ? v * 32767 / 100 : v);
            }
            edits[n++] = (IniEdit){DEF[o].key, value, false};
        }
    }
    n += rando_edit(&edits[n]);
    if (n == 0) {
        return true;
    }
    if (!ini_write("native.ini", edits, n)) {
        return false;
    }
    SDL_memset(s_dirty, 0, sizeof s_dirty);
    rando_saved();
    return true;
}

void option_step(int o, int dir)
{
    s_dirty[o] = true;
    if (DEF[o].kind == K_BOOL) {
        s_value[o] = !s_value[o];
        if (o == O_RANDOMIZER && s_value[o]) {
            rando_need_seed();
        }
        return;
    }
    if (DEF[o].kind == K_ENCOUNTER || DEF[o].kind == K_REWARD) { /* their lists (options.h) */
        s_value[o] = (short)option_rate_step(DEF[o].kind, s_value[o], dir);
        return;
    }
    if (o == O_FSR) { /* FSR 3.1 and DLSS are offered once their files are there */
        const bool have[4] = {true, true, game_x64() && fsr_dll_have(), game_x64() && dlss_dll_have()};
        int f = s_value[o];
        do {
            f = (f + (dir < 0 ? 3 : 1)) % 4;
        } while (!have[f]);
        s_value[o] = (short)f;
        return;
    }
    char name[256];
    /* junior_skin: off, then each sheet there is */
    const int v = s_value[o] + dir * DEF[o].step, max = o == O_JUNIOR_SKIN ? junior_skin(path_data(), 0, name, sizeof name) : DEF[o].max;
    s_value[o] = (short)(v > max ? DEF[o].min : v < DEF[o].min ? max : v);
}

void option_value(int o, const Lang *l, char *out, int size)
{
    const int v = s_value[o];
    if (o == O_JUNIOR_SKIN) { /* the file's name, without .png */
        char name[256];
        junior_skin(path_data(), v, name, sizeof name);
        char *dot = SDL_strrchr(name, '.');
        if (dot) {
            *dot = 0;
        }
        SDL_snprintf(out, size, "%.20s", name[0] ? name : l->s[S_OFF]);
        return;
    }
    switch (DEF[o].kind) {
    case K_BOOL: SDL_snprintf(out, size, "%s", l->s[v ? S_ON : S_OFF]); break;
    case K_FPS: SDL_snprintf(out, size, "%d", v); break;
    case K_TIMES:
        if (v == 0) {
            SDL_snprintf(out, size, "%s", l->s[S_AUTO]);
        } else {
            SDL_snprintf(out, size, "%dx (%dx%d)", v, 320 * v, 240 * v);
        }
        break;
    case K_FOCUS: SDL_snprintf(out, size, "%s", l->s[v == 2 ? S_PAUSE : v == 1 ? S_MUTE : S_OFF]); break;
    case K_PERCENT: case K_RATE: SDL_snprintf(out, size, "%d%%", v); break;
    case K_ENCOUNTER:
        if (v == 0) {
            SDL_snprintf(out, size, "%s", l->s[S_OFF]);
        } else {
            SDL_snprintf(out, size, "%d%%", v);
        }
        break;
    case K_REWARD: SDL_snprintf(out, size, v % 10 ? "x%d.%02d" : v % 100 ? "x%d.%d" : "x%d", v / 100, v % 10 ? v % 100 : v % 100 / 10); break;
    case K_DVSTYLE: SDL_snprintf(out, size, "%s", l->s[v == 2 ? S_DV_NUMBER : v == 1 ? S_DV_BAR : S_DV_BOTH]); break;
    case K_ROULETTE: SDL_snprintf(out, size, "%s", l->s[v == 2 ? S_GYM_TIMING : v == 1 ? S_GYM_ROLL : S_OFF]); break;
    case K_RULES: SDL_snprintf(out, size, "%s", l->s[S_RULES_DEFAULT + v]); break;
    case K_UPMODE: SDL_snprintf(out, size, "%s", v == 0 ? "DLAA" : v == 1 ? "Quality" : v == 2 ? "Balanced" : "Performance"); break;
    case K_THEME: SDL_snprintf(out, size, "%s", v == 1 ? "Classic-edit" : "Original"); break;
    case K_RENDERER: SDL_snprintf(out, size, "%s", v == 1 ? "Direct3D 12" : v == 2 ? "OpenGL" : l->s[S_AUTO]); break;
    case K_DISPFPS: SDL_snprintf(out, size, "%s", v == 0 ? "Original" : v == 1 ? l->s[S_SCREEN] : DISPFPS_KEYS[v]); break;
    case K_GAME_LANG: SDL_snprintf(out, size, "%s", v == 0 ? l->s[S_UNSET] : GAME_LANG_NAMES[v]); break;
    case K_FSR: SDL_snprintf(out, size, "%s", v == 3 ? "DLSS" : v == 2 ? "FSR 3.1" : v == 1 ? "FSR 1" : l->s[S_OFF]); break;
    case K_NUMBER: /* from 0: off or a level; around 0: signed */
        if (v == 0) {
            SDL_snprintf(out, size, "%s", DEF[o].min == 0 ? l->s[S_OFF] : "0");
        } else {
            SDL_snprintf(out, size, DEF[o].min >= 0 ? "%d" : "%+d", v);
        }
        break;
    default: SDL_snprintf(out, size, "%s", v == 0 ? l->s[S_AUTO] : v == 9 ? l->s[S_KEYBOARD] : ICON_NAMES[v]); break;
    }
}

void option_set(int o, int v)
{
    v = SDL_clamp(v, DEF[o].min, DEF[o].max);
    s_dirty[o] |= s_value[o] != v;
    s_value[o] = (short)v;
}

bool option_is_switch(int o) { return DEF[o].kind == K_BOOL; }
int option_unit(int o) { return DEF[o].step; }
bool option_is_off(int o) { return (DEF[o].kind == K_BOOL && !s_value[o]); }
int option_int(int o) { return s_value[o]; }
bool option_changed(int o) { return s_value[o] != DEF[o].def; }
