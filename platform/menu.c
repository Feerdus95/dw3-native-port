/* The options menu: Esc, or Back on the gamepad. The game stops
   while it is open; what changes there goes to native.ini when it closes.
   Its categories, headings and rows are options_menu.h's (the launcher's too),
   with launcher/lang_*.c's names and descriptions in the game's language;
   L1 / R1 (Q / E, Page Up / Down) change category, X / Square (R) puts a row
   back to its default. menu_view.c draws it. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include "platform.h"
#include "menu_int.h"
#include "ui_game.h"
#include "tween.h"
#include "../include/native_ui_minimap.h"
#include "../include/native.h"
#include "../include/native_dcb.h"
#include "options.h"

extern int NTSC_MODE; /* the game's: 60 Hz (its NTSC mode) rather than 50 */
extern int32_t LANGUAGE; /* the game's: 3 French, 4 Italian, 5 German, 6 Spanish, else the launcher's English */
void SsSetTickMode(long mode);

/* the interfaces the menu offers, those whose folder is there; "classic" is the game's own */
static const char *const THEMES[] = {"classic", "classic-edit"};
static const char *const THEME_NAMES[] = {"Original", "Classic-edit"};

static const struct {
    short kind, id;
} ENTRIES[] = {
#define MENU_CAT(s) {E_CAT, s},
#define MENU_HEAD(s) {E_HEAD, s},
#define MENU_OPT(o) {E_ITEM, O_##o},
#define MENU_GAME(g) {E_ITEM, G_##g},
#define MENU_ACT(s)
#define MENU_BINDS
#define MENU_END
#include "options_menu.h"
};

static int s_open, s_cat, s_cursor[MENU_CATS], s_changed; /* s_cursor: among the category's rows shown */
static int s_quit_armed, s_quit_was; /* "Quit game" asks for a second press */
static int s_renderer_was = -1;      /* native.ini's renderer at start, once the menu changed it */

static void save(void);
static void change(int item, int dir);

const Lang *menu_lang(void) {
    switch (LANGUAGE) {
    case 3: return &LANG_FR;
    case 4: return &LANG_IT;
    case 5: return &LANG_DE;
    case 6: return &LANG_ES;
    default: return &LANG_EN;
    }
}

/* Upscaler mode sets FSR 3.1's and DLSS's render size alone: hidden with the others; so are the custom Digimons' rows and the minimap's with their master off,
   and the rows of the models the player doesn't have (custom_models.c) */
static int shown(int item) {
#ifndef _WIN64 /* the 32-bit build has OpenGL alone: no Renderer, no Upscaler mode (FSR 3.1 and DLSS are Direct3D 12's) */
    if (item == O_RENDERER || item == O_UP_MODE) {
        return 0;
    }
#endif
    if (item == O_ENCOUNTER_SENSOR || item == O_CARDMON_ZONE) {
        return g_minimap;
    }
    if (item == O_CUSTOM_AGUMON || item == O_CUSTOM_VEEMON) {
        return g_custom_digimons && custom_have(item == O_CUSTOM_AGUMON ? 499 : 526);
    }
    if (item == O_CUSTOM_DIGIMONS) {
        return custom_have(499) || custom_have(526);
    }
    if (item == O_FIELD_MODEL3D || item == O_FIELD_NPC3D) {
        return custom_have(item == O_FIELD_MODEL3D ? NATIVE_F3D_FID : 0);
    }
    if (item >= O_WARGREYMON && item <= O_DIABOROMON) { /* options_list.h has them in the order of native_dcb.h's rows */
        _Static_assert(O_DIABOROMON - O_WARGREYMON == NATIVE_DCB_COUNT - 1, "an option a row of NATIVE_DCB");
        return native_dcb_ready(item - O_WARGREYMON);
    }
    return item != O_UP_MODE || g_fsr >= 2;
}

/* The category's rows shown, a heading before the first of each group that has any; their count */
int menu_lines(int cat, MenuLine *out) {
    int i, c = -1, head = -1, n = 0;

    for (i = 0; i < (int)SDL_arraysize(ENTRIES); i++) {
        if (ENTRIES[i].kind == E_CAT) {
            c++;
            head = -1;
        } else if (c != cat) {
            continue;
        } else if (ENTRIES[i].kind == E_HEAD) {
            head = ENTRIES[i].id;
        } else if (shown(ENTRIES[i].id) && n + 2 <= MENU_LINES) {
            if (head >= 0) {
                out[n++] = (MenuLine){1, head};
                head = -1;
            }
            out[n++] = (MenuLine){0, ENTRIES[i].id};
        }
    }
    return n;
}

int menu_cat_name(int cat) {
    int i;

    for (i = 0; i < (int)SDL_arraysize(ENTRIES); i++) {
        if (ENTRIES[i].kind == E_CAT && cat-- == 0) {
            return ENTRIES[i].id;
        }
    }
    return S_DISPLAY;
}

/* The category's nth row (headings aside), -1 past them; *count: how many it has */
static int item_at(int cat, int n, int *count) {
    MenuLine line[MENU_LINES];
    int i, k = 0, item = -1, lines = menu_lines(cat, line);

    for (i = 0; i < lines; i++) {
        if (!line[i].head) {
            if (k++ == n) {
                item = line[i].id;
            }
        }
    }
    if (count != NULL) {
        *count = k;
    }
    return item;
}

int menu_category(void) {
    return s_cat;
}

int menu_selected(void) {
    return item_at(s_cat, s_cursor[s_cat], NULL);
}

/* The row's variable, its kind and default; NULL for the rows without one */
static int *item_var(int item, int *kind, int *def) {
    if (item == G_SUBPIXEL || item == G_DEPTH) {
        *kind = K_BOOL, *def = 1;
        return item == G_SUBPIXEL ? &g_subpixel : &g_depth;
    }
    if (item < O_COUNT) {
        int *var = option_var(item, kind, def);

        if (var != NULL && *kind == K_TIMES && *def == 0) {
            *def = 1; /* the launcher's Auto: the game's own size */
        }
        return var;
    }
    return NULL;
}

const char *menu_name(int item) {
    const Lang *l = menu_lang();

    return item < O_COUNT ? l->option[item].name : l->s[S_G_SUBPIXEL + 2 * (item - O_COUNT)];
}

const char *menu_desc(int item) {
    const Lang *l = menu_lang();

    return item < O_COUNT ? l->option[item].desc : l->s[S_G_SUBPIXEL_D + 2 * (item - O_COUNT)];
}

int menu_active(void) {
    return s_open;
}

/* The game's 60 Hz mode: its clocks, the music's tempo and the vsync follow
   at once; a walking speed is set when the area loads */
void set_fps(int sixty) {
    NTSC_MODE = sixty;
    SsSetTickMode(sixty ? 0x1000 : 0x1000 | 50);
}

static int window_scale(void) {
    int w, h;

    SDL_GetWindowSize(video_window(), &w, &h);
    return SDL_clamp((h + 120) / 240, 1, 8);
}

/* The Graphics tab as a whole: the PlayStation's picture, the port's own defaults, and those with every extra on.
   Brightness, gamma and saturation are the screen's, and stay as they are, as do Sub-pixel 3D and the Depth buffer */
static int *const PRESET_VARS[] = {&g_perspective, &g_smooth_3d, &g_pixel_light, &g_attack_lights, &g_true_color, &g_dither_on, &g_soft_shadows,
                                   &g_battle_shadows, &g_battle_sky, &g_smaa, &g_fsr, &g_sharpen, &g_scanlines};
enum { PRESET_N = SDL_arraysize(PRESET_VARS), PRESETS = 3 };
static const signed char PRESET_VALUES[PRESETS][PRESET_N] = {
    {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
    {1, 1, 0, 1, 1, 1, 0, 1, 0, 0, 0, 0, 0},
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 3, 0},
};

/* The resolution a preset goes with: the PlayStation's, or a finer one (the one set, else the window's) */
static int preset_scale(int p) {
    return p == 0 ? 1 : g_res_scale > 1 ? g_res_scale : SDL_max(window_scale(), 2);
}

/* The preset the options are at, PRESETS when at none */
static int preset(void) {
    int p, i;

    for (p = 0; p < PRESETS; p++) {
        for (i = 0; i < PRESET_N && *PRESET_VARS[i] == PRESET_VALUES[p][i]; i++) {
        }
        if (i == PRESET_N && g_res_scale == preset_scale(p)) {
            return p;
        }
    }
    return PRESETS;
}

void menu_value(int item, char *out, size_t size) {
    static const char *const LANGUAGES[] = {"English", "Français", "Deutsch", "Italiano", "Español", "Japanese", "RETRAD"};
    const Lang *l = menu_lang();
    int kind = -1, def = 0, *var = item_var(item, &kind, &def), v = var != NULL ? *var : 0, on = v != 0;

    switch (item) {
    case O_UI_THEME: {
        int i;

        for (i = 0; i < (int)SDL_arraysize(THEMES); i++) {
            if (SDL_strcmp(g_ui_theme, THEMES[i]) == 0) {
                SDL_snprintf(out, size, "%s", THEME_NAMES[i]);
                return;
            }
        }
        SDL_snprintf(out, size, "%s", g_ui_theme); /* another folder, from native.ini */
        return;
    }
    case O_JUNIOR_SKIN:
        if (v == 0 || v > native_junior_skins()) {
            SDL_snprintf(out, size, "%s", l->s[S_OFF]);
        } else {
            native_junior_skin_name(v, out, size);
        }
        return;
    case O_DV_INDICATOR: SDL_snprintf(out, size, "%s", l->s[v == 2 ? S_DV_NUMBER : v == 1 ? S_DV_BAR : S_DV_BOTH]); return;
    case O_GYM_ROULETTE: SDL_snprintf(out, size, "%s", l->s[v == 2 ? S_GYM_TIMING : v == 1 ? S_GYM_ROLL : S_OFF]); return;
    case O_RULES: SDL_snprintf(out, size, "%s", l->s[S_RULES_DEFAULT + SDL_clamp(v, 0, 3)]); return;
    case O_FPS: SDL_snprintf(out, size, NTSC_MODE ? "60 Hz" : "50 Hz"); return;
    case O_DISPLAY_FPS: { /* and what the screen takes of it */
        int locked, want = (int)(tween_rate(tween_screen_hz(), &locked) + 0.5);

        if (v == 0) {
            SDL_snprintf(out, size, "Original");
        } else if (v == 1) {
            SDL_snprintf(out, size, "%s (%d)", l->s[S_SCREEN], want);
        } else {
            SDL_snprintf(out, size, want < tween_asked() ? "%d (%d)" : "%d", tween_asked(), want);
        }
        return;
    }
    case O_RESOLUTION: {
        int k = gfx_scale_tied() ? gfx_scale() : v;

        SDL_snprintf(out, size, "%dx%d", 320 * k, 240 * k);
        return;
    }
    case O_WINDOW: SDL_snprintf(out, size, "%dx%d", video_window_width(window_scale()), 240 * window_scale()); return;
    case O_DEADZONE: SDL_snprintf(out, size, "%d%%", (v * 100 + 16383) / 32767); return;
    case O_ENCOUNTER_RATE:
        if (v == 0) {
            break;
        }
        SDL_snprintf(out, size, "%d%%", v);
        return;
    case O_EXP_RATE:
    case O_BIT_RATE: SDL_snprintf(out, size, v % 10 ? "x%d.%02d" : v % 100 ? "x%d.%d" : "x%d", v / 100, v % 10 ? v % 100 : v % 100 / 10); return;
    case O_DV_UNCAPPED:
        if (!v && g_exp_rate > 100) {
            SDL_snprintf(out, size, "%s (EXP)", l->s[S_ON]); /* the multiplier lifts it */
            return;
        }
        break;
    case G_FAST_FORWARD:
        if (g_ff_speed <= 1) {
            on = 0;
            break;
        }
        SDL_snprintf(out, size, "x%d", g_ff_speed);
        return;
    case O_ICONS: {
        static const char *SHOWN[ICONS_COUNT] = {"Auto", "PS1", "PS3", "PS4", "PS5", "Xbox 360", "Xbox One", "Xbox Series", "Switch", "Keyboard"};

        SDL_snprintf(out, size, "%s", v == 0 ? l->s[S_AUTO] : v == ICONS_COUNT - 1 ? l->s[S_KEYBOARD] : SHOWN[v]);
        return;
    }
    case O_INACTIVE: SDL_snprintf(out, size, "%s", l->s[v == 2 ? S_PAUSE : v == 1 ? S_MUTE : S_OFF]); return;
    case G_CONTROLS: SDL_snprintf(out, size, ">"); return;
    case O_SHARPEN:
    case O_SCANLINES:
        if (v == 0) {
            break;
        }
        SDL_snprintf(out, size, "%d", v);
        return;
    case G_PRESET: {
        const char *const names[PRESETS + 1] = {"Original", l->s[S_M_ENHANCED], "Remaster", l->s[S_M_CUSTOM]};

        SDL_snprintf(out, size, "%s", names[preset()]);
        return;
    }
    case O_FSR: {
        int st = gfx_fsr3_status(), sd = gfx_dlss_status();

        if (v == 0) {
            break;
        } else if (v == 3) {
            SDL_snprintf(out, size, sd < 0 ? l->s[S_M_NOT_HERE] : sd == 0 ? l->s[S_M_RESTART] : "%s", "DLSS");
        } else {
            SDL_snprintf(out, size, v == 2 && st == 0 ? l->s[S_M_RESTART] : "%s", v == 1 ? "FSR 1" : "FSR 3.1");
        }
        return;
    }
    case O_UP_MODE:
        if (gfx_fsr3_status() < 0 && gfx_dlss_status() < 0) { /* OpenGL running: kept for Direct3D 12 */
            SDL_snprintf(out, size, l->s[S_M_NOT_HERE], "-");
            return;
        }
        SDL_snprintf(out, size, "%s", v == 0 ? (g_fsr == 2 ? "Native AA" : "DLAA") : v == 1 ? "Quality" : v == 2 ? "Balanced" : "Performance");
        return;
    case O_BRIGHTNESS:
    case O_GAMMA:
    case O_SATURATION: SDL_snprintf(out, size, v ? "%+d" : "0", v); return;
    case G_QUIT_GAME: SDL_snprintf(out, size, "%s", s_quit_armed ? l->s[S_M_PRESS_AGAIN] : ">"); return;
    case O_RENDERER: { /* the one asked for, and what runs: Auto's pick, a restart pending, or OpenGL in its place */
        static const char *NAMES[3] = {"Auto", "D3D12", "OpenGL"};
        const char *name = v == 0 ? l->s[S_AUTO] : NAMES[v];

        if (s_renderer_was >= 0 && v != s_renderer_was) {
            SDL_snprintf(out, size, l->s[S_M_RESTART], name);
        } else if (v == 0) {
            SDL_snprintf(out, size, "%s (%s)", name, gfx_name());
        } else {
            SDL_snprintf(out, size, SDL_strcmp(NAMES[v], gfx_name()) != 0 ? l->s[S_M_NOT_HERE] : "%s", name);
        }
        return;
    }
    case O_FULLSCREEN: on = (SDL_GetWindowFlags(video_window()) & SDL_WINDOW_FULLSCREEN) != 0; break;
    case O_GAME_LANG:
        SDL_snprintf(out, size, "%s", v >= 1 && v <= 7 ? LANGUAGES[v - 1] : l->s[S_UNSET]);
        return;
    }
    SDL_snprintf(out, size, "%s", l->s[on ? S_ON : S_OFF]);
}

int menu_has_default(int item) {
    return item != G_PRESET && item != G_CONTROLS && item != G_QUIT_GAME && item != G_FAST_FORWARD && item != O_WINDOW;
}

int menu_changed(int item) {
    int kind = -1, def = 0, *var = item_var(item, &kind, &def);

    switch (item) {
    case O_FPS: return NTSC_MODE != 0;
    case O_FULLSCREEN: return (SDL_GetWindowFlags(video_window()) & SDL_WINDOW_FULLSCREEN) != 0;
    case O_UI_THEME: return SDL_strcmp(g_ui_theme, THEMES[0]) != 0;
    case O_DEADZONE: return (*var * 100 + 16383) / 32767 != (def * 100 + 16383) / 32767;
    }
    return menu_has_default(item) && var != NULL && *var != def;
}

/* The default as the row would show it: the variable set to it for the text alone */
void menu_default_value(int item, char *out, size_t size) {
    int kind = -1, def = 0, *var = item_var(item, &kind, &def), was, mode = NTSC_MODE;

    if (item == O_FULLSCREEN) {
        SDL_snprintf(out, size, "%s", menu_lang()->s[S_OFF]);
    } else if (item == O_UI_THEME) {
        SDL_snprintf(out, size, "%s", THEME_NAMES[0]);
    } else if (item == O_FPS) {
        NTSC_MODE = 0;
        menu_value(item, out, size);
        NTSC_MODE = mode;
    } else if (var != NULL) {
        was = *var;
        *var = def;
        menu_value(item, out, size);
        *var = was;
    } else {
        out[0] = 0;
    }
}

/* Left / right (dir -1 / 1), or Enter / A (dir 0, as right) */
static void change(int item, int dir) {
    int kind = -1, def = 0, *var = item_var(item, &kind, &def), scale;

    if (var != NULL && kind == K_BOOL) {
        *var = !*var;
    }
    switch (item) {
    case O_UI_THEME: {
        int n = SDL_arraysize(THEMES), i = 0, k;

        while (i < n - 1 && SDL_strcmp(g_ui_theme, THEMES[i]) != 0) {
            i++;
        }
        for (k = 0; k < n; k++) { /* the next one that is there, in the direction asked */
            i = (i + (dir < 0 ? n - 1 : 1)) % n;
            if (i == 0 || ui_game_has_theme(THEMES[i])) {
                break;
            }
        }
        SDL_strlcpy(g_ui_theme, THEMES[i], sizeof g_ui_theme);
        ui_game_reload();
        break;
    }
    case O_JUNIOR_SKIN: { /* off, then each sheet there is */
        int n = native_junior_skins() + 1;

        g_junior_skin = (SDL_min(g_junior_skin, n - 1) + (dir < 0 ? n - 1 : 1)) % n;
        break;
    }
    case O_DV_INDICATOR: g_dv_indicator = (g_dv_indicator + (dir < 0 ? 2 : 1)) % 3; break;
    case O_GYM_ROULETTE: g_gym_roulette = (g_gym_roulette + (dir < 0 ? 2 : 1)) % 3; break;
    case O_RULES:
        g_rules = (g_rules + (dir < 0 ? 3 : 1)) % 4;
        native_rules_apply(0); /* at once, in a battle too */
        break;
    case O_FPS: set_fps(!NTSC_MODE); break;
    case O_DISPLAY_FPS: g_display_fps = (g_display_fps + (dir < 0 ? 4 : 1)) % 5; break;
    case O_RESOLUTION: g_res_scale = (g_res_scale + (dir < 0 ? 6 : 0)) % 8 + 1; break; /* 1-8, round */
    case O_WIDESCREEN: /* the window follows, unless fullscreen */
        if (!(SDL_GetWindowFlags(video_window()) & SDL_WINDOW_FULLSCREEN)) {
            video_resize(window_scale());
        }
        break;
    case O_FULLSCREEN: SDL_SetWindowFullscreen(video_window(), !(SDL_GetWindowFlags(video_window()) & SDL_WINDOW_FULLSCREEN)); break;
    case O_INACTIVE: g_inactive_window = (g_inactive_window + (dir < 0 ? 2 : 1)) % 3; break;
    case O_CUSTOM_DIGIMONS:
    case O_CUSTOM_AGUMON:
    case O_CUSTOM_VEEMON:
    case O_WARGREYMON:
    case O_PHOENIXMON:
    case O_IMPERIALDRAMON:
    case O_OMNIMON:
    case O_METALGARURUMON:
    case O_SERAPHIMON:
    case O_ROSEMON:
    case O_GRANKUWAGAMON:
    case O_DIABOROMON: native_files_changed(); break;
    case O_SHARPEN: g_sharpen = SDL_clamp(g_sharpen + (dir < 0 ? -1 : 1), 0, 10); break;
    case G_PRESET: { /* from Custom: right to the first, left to the last */
        int p = preset(), i;

        p = dir < 0 ? (p + PRESETS - 1) % PRESETS : (p + 1) % (p == PRESETS ? PRESETS + 1 : PRESETS);
        for (i = 0; i < PRESET_N; i++) {
            *PRESET_VARS[i] = PRESET_VALUES[p][i];
        }
        g_res_scale = preset_scale(p);
        break;
    }
    case O_FSR: { /* Off, FSR 1, and FSR 3.1 and DLSS where the renderer has them */
        int have[4] = {1, 1, gfx_fsr3_status() >= 0, gfx_dlss_status() >= 0}, k;

        for (k = 0; k < 4; k++) { /* the next one that is there, in the direction asked */
            g_fsr = (g_fsr + (dir < 0 ? 3 : 1)) % 4;
            if (have[g_fsr]) {
                break;
            }
        }
        break;
    }
    case O_UP_MODE: g_up_mode = (g_up_mode + (dir < 0 ? 3 : 1)) % 4; break;
    case O_ENCOUNTER_RATE: g_encounter_rate = option_rate_step(K_ENCOUNTER, g_encounter_rate, dir); break;
    case O_EXP_RATE: g_exp_rate = option_rate_step(K_REWARD, g_exp_rate, dir); break;
    case O_BIT_RATE: g_bit_rate = option_rate_step(K_REWARD, g_bit_rate, dir); break;
    case O_RENDERER:
        s_renderer_was = s_renderer_was < 0 ? g_renderer : s_renderer_was;
        g_renderer = (g_renderer + (dir < 0 ? 2 : 1)) % 3;
        break;
    case O_SCANLINES: g_scanlines = SDL_clamp(g_scanlines + (dir < 0 ? -1 : 1), 0, 10); break;
    case O_BRIGHTNESS: g_brightness = SDL_clamp(g_brightness + (dir < 0 ? -1 : 1), -10, 10); break;
    case O_GAMMA: g_gamma = SDL_clamp(g_gamma + (dir < 0 ? -1 : 1), -10, 10); break;
    case O_SATURATION: g_saturation = SDL_clamp(g_saturation + (dir < 0 ? -1 : 1), -10, 10); break;
    case G_FAST_FORWARD: ff_cycle(); return; /* not saved */
    case O_ICONS: g_icons = (g_icons + (dir < 0 ? ICONS_COUNT - 1 : 1)) % ICONS_COUNT; break;
    case O_GAME_LANG: g_game_language = (g_game_language + (dir < 0 ? 7 : 1)) % 8; break;
    case G_CONTROLS:
        if (dir >= 0) {
            controls_open();
        }
        return;
    case G_QUIT_GAME: /* the same exit as closing the window, after the menu's own changes are saved */
        if (dir >= 0) {
            if (!s_quit_was) {
                s_quit_armed = 1;
                return;
            }
            native_quit();
        }
        return;
    case O_WINDOW:
        scale = SDL_clamp(window_scale() + (dir < 0 ? -1 : 1), 1, 8);
        video_resize(scale);
        break;
    case O_DEADZONE: /* 5% steps, up to 50% */
        g_deadzone = SDL_clamp(((g_deadzone * 100 + 16383) / 32767 / 5 + (dir < 0 ? -1 : 1)) * 5, 0, 50) * 32767 / 100;
        break;
    }
    s_changed = 1;
}

/* Back to the default, a change() at a time, so that its side effects happen */
static void restore(int item) {
    int kind = -1, def = 0, *var = item_var(item, &kind, &def), k;

    for (k = 0; k < 64 && menu_changed(item); k++) {
        change(item, var != NULL && *var > def ? -1 : 1);
    }
}

/* native.ini's "key = value" lines get the new values; missing keys are
   added, the bindings' only when not the default */
static void save(void) {
    enum { ALL = 192 }; /* options_list.h's, the four below and the bindings' 32 */
    char path[1100], tmp[1110], line[1200], key[32], names[ALL][32], vals[ALL][64];
    int done[ALL] = {0}, i, n = 0, ok = 0;
    size_t len = 0;
    char *out = SDL_malloc(65536);
    FILE *f;

    if (out == NULL) {
        return;
    }
    SDL_strlcpy(names[n], "fps", 32), SDL_snprintf(vals[n++], 64, "%d", NTSC_MODE ? 60 : 50);
    SDL_strlcpy(names[n], "fullscreen", 32), SDL_snprintf(vals[n++], 64, "%d", (SDL_GetWindowFlags(video_window()) & SDL_WINDOW_FULLSCREEN) != 0);
    SDL_strlcpy(names[n], "scale", 32), SDL_snprintf(vals[n++], 64, "%d", window_scale());
    SDL_strlcpy(names[n], "ui_theme", 32), SDL_strlcpy(vals[n++], g_ui_theme, 64);
    for (i = 0; n < ALL - 32 && option_write(i, names[n], sizeof names[n], vals[n], sizeof vals[n]); i++) {
        n++;
    }
    for (i = 0; i < 32; i++, n++) {
        done[n] = !pad_bind_line(i, names[n], vals[n], sizeof vals[n]); /* the default: not added */
    }
    SDL_snprintf(path, sizeof path, "%snative.ini", SDL_GetBasePath());
    out[0] = 0;
    if ((f = fopen(path, "r")) != NULL) {
        while (fgets(line, sizeof line, f) != NULL && len < 60000) {
            for (i = 0; i < n; i++) {
                if (line[0] != '#' && line[0] != ';' && SDL_sscanf(line, " %31[^= ] =", key) == 1 && SDL_strcasecmp(key, names[i]) == 0) {
                    SDL_snprintf(line, sizeof line, "%s = %s\n", names[i], vals[i]);
                    done[i] = 1;
                }
            }
            len += SDL_strlcpy(out + len, line, 65536 - len);
        }
        fclose(f);
    }
    for (i = 0; i < n; i++) {
        if (!done[i]) {
            len += SDL_snprintf(out + len, 65536 - len, "%s = %s\n", names[i], vals[i]);
        }
    }
    SDL_snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if ((f = fopen(tmp, "w")) != NULL) {
        ok = fwrite(out, 1, len, f) == len;
        ok = fclose(f) == 0 && ok;
    }
    if (!ok || !SDL_RenamePath(tmp, path)) { /* never a half-written file over a good one */
        LOG("menu: can't write %s", path);
        SDL_RemovePath(tmp);
    }
    SDL_free(out);
}

void native_quit(void) {
    if (s_changed) {
        save();
    }
    exit(0);
}

void menu_toggle(void) {
    s_open = !s_open;
    s_quit_armed = 0;
    if (!s_open && s_changed) {
        save();
        s_changed = 0;
    }
}

static void move(int up, int down, int left, int right, int ok, int tab, int back) {
    int n, *c;

    s_quit_was = s_quit_armed;
    s_quit_armed = 0;
    if (tab) s_cat = (s_cat + tab + MENU_CATS) % MENU_CATS;
    c = &s_cursor[s_cat];
    item_at(s_cat, 0, &n);
    if (n == 0) return;
    if (up) *c = (*c + n - 1) % n;
    if (down) *c = (*c + 1) % n;
    if (left || right || ok) change(item_at(s_cat, *c, NULL), left ? -1 : 1);
    if (back) restore(item_at(s_cat, *c, NULL));
    item_at(s_cat, 0, &n);
    *c = SDL_clamp(*c, 0, n - 1); /* a row hidden by the change (Preset, Upscaling) */
}

static int s_stick[2]; /* the left stick, as its events tell it */

/* The left stick in the menu: a push presses its direction; held up or down, it goes on. Once a frame */
void menu_tick(Uint64 now) {
    static Uint64 next;
    static int last;
    int x = s_stick[0], y = s_stick[1], dir = 0;

    if (SDL_max(SDL_abs(x), SDL_abs(y)) > 16000) { /* half way: a push, not a lean */
        dir = SDL_abs(y) >= SDL_abs(x) ? (y < 0 ? 1 : 2) : (x < 0 ? 3 : 4);
    }
    if (dir != 0 && s_open && !controls_active() && (dir != last || (dir < 3 && now >= next))) {
        move(dir == 1, dir == 2, dir == 3, dir == 4, 0, 0, 0);
        next = now + (dir != last ? 350 : 90); /* the wait, then the pace */
    }
    last = dir; /* held as the menu opens: nothing until it is let go */
}

/* 1 when the event was the menu's */
int menu_event(const SDL_Event *e) {
    controls_note(e);
    if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) {
        s_stick[e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY] = e->gaxis.value;
    }
    if (e->type == SDL_EVENT_GAMEPAD_REMOVED) {
        s_stick[0] = s_stick[1] = 0;
    }
    if (s_open && controls_active()) {
        if (controls_event(e)) {
            s_changed = 1;
        }
        return e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e->type == SDL_EVENT_MOUSE_WHEEL ||
               e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && e->key.key == SDLK_ESCAPE && !e->key.repeat) {
        menu_toggle();
        return 1;
    }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        int b = e->gbutton.button;

        if (b == SDL_GAMEPAD_BUTTON_BACK || (s_open && b == SDL_GAMEPAD_BUTTON_EAST)) {
            menu_toggle();
            return 1;
        }
        if (s_open) {
            move(b == SDL_GAMEPAD_BUTTON_DPAD_UP, b == SDL_GAMEPAD_BUTTON_DPAD_DOWN, b == SDL_GAMEPAD_BUTTON_DPAD_LEFT,
                 b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT, b == SDL_GAMEPAD_BUTTON_SOUTH,
                 (b == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) - (b == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER), b == SDL_GAMEPAD_BUTTON_WEST);
        }
    }
    if (s_open && e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Keycode k = e->key.key;

        move(k == SDLK_UP, k == SDLK_DOWN, k == SDLK_LEFT, k == SDLK_RIGHT, k == SDLK_RETURN || k == SDLK_Z || k == SDLK_SPACE,
             (k == SDLK_E || k == SDLK_PAGEDOWN) - (k == SDLK_Q || k == SDLK_PAGEUP), k == SDLK_R);
    }
    if (s_open && e->type == SDL_EVENT_MOUSE_WHEEL && e->wheel.y != 0) {
        float y = e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y;
        move(y > 0, y < 0, 0, 0, 0, 0, 0);
    }
    return s_open && (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                      e->type == SDL_EVENT_MOUSE_WHEEL);
}

/* --menu-shot's: every row changed and put back to its default, and the rows that don't come back */
int menu_selftest(void) {
    int cat, n, i, k, bad = 0;
    char was[64], now[64];

    for (cat = 0; cat < MENU_CATS; cat++) {
        for (i = 0; (n = item_at(cat, i, NULL)) >= 0; i++) { /* a change may hide or show rows below it */
            int item = n;

            if (!menu_has_default(item) || item == O_FULLSCREEN || item == O_WIDESCREEN) {
                continue; /* they need the window */
            }
            restore(item);
            menu_default_value(item, was, sizeof was);
            for (k = -1; k <= 1; k += 2) {
                change(item, k);
                restore(item);
                menu_value(item, now, sizeof now);
                if (menu_changed(item) || SDL_strcmp(was, now) != 0) {
                    LOG("menu: %d %s: %s after restore, default %s", item, menu_name(item), now, was);
                    bad++;
                }
            }
        }
    }
    {
        SDL_Event e = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION, .axis = SDL_GAMEPAD_AXIS_LEFTY, .value = 32767}};

        s_open = 1, s_cat = 0, s_cursor[0] = 0;
        menu_event(&e);
        menu_tick(1000);
        menu_tick(1100); /* still waiting */
        k = s_cursor[0];
        menu_tick(1400);
        e.gaxis.value = 0;
        menu_event(&e);
        menu_tick(1500);
        if (k != 1 || s_cursor[0] != 2) {
            LOG("menu: the stick went to %d then %d, not 1 then 2", k, s_cursor[0]);
            bad++;
        }
        s_open = 0, s_cursor[0] = 0;
    }
    s_changed = 0; /* nothing of this is the player's */
    return bad;
}

void menu_show(int cat, int row) {
    s_open = 1;
    s_cat = cat;
    s_cursor[cat] = row;
}
