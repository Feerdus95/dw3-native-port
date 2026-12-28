/* native.ini's options (platform/options.c): every one read, written back the same, kept in its limits, and named in
   native.ini.example. Run by tools/run_tests.py */
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "options.h"

#define OPTION(id, key, kind, var, def, min, max, step) int var;
#define OPTION_OWN(id, key, kind, def, min, max, step)
#include "options_list.h"
const char *const ICON_NAMES[ICONS_COUNT] = {ICON_KEY_LIST};
const char *const GAME_LANG_KEYS[8] = {GAME_LANG_KEY_LIST};

static const char *const KEYS[] = {
#define OPTION(id, key, kind, var, def, min, max, step) key,
#define OPTION_OWN(id, key, kind, def, min, max, step) key,
#include "options_list.h"
};

static int s_bad;

static void check(int ok, const char *what, const char *key) {
    if (!ok) {
        printf("FAIL %s: %s\n", what, key);
        s_bad++;
    }
}

/* KEY as a line of its own in TEXT, the file's options being commented out or not */
static int named(const char *text, const char *key) {
    const char *p = text;
    size_t n = SDL_strlen(key);

    while (p != NULL) {
        p += strspn(p, "#; ");
        if (SDL_strncmp(p, key, n) == 0 && p[n + strspn(p + n, " ")] == '=') {
            return 1;
        }
        if ((p = SDL_strchr(p, '\n')) != NULL) {
            p++;
        }
    }
    return 0;
}

int main(void) {
    char key[32], value[64], again[64];
    char *example = SDL_LoadFile(NATIVE_DIR "/native.ini.example", NULL);
    int i;

    for (i = 0; i < (int)SDL_arraysize(KEYS); i++) {
        check(example != NULL && named(example, KEYS[i]), "not in native.ini.example", KEYS[i]);
    }
#define OPTION(id, key, kind, var, def, min, max, step) \
    check(option_read(key, "99999") && (kind == K_BOOL ? var == 1 : kind == K_PERCENT ? var == 32767 : var <= max), "past its most", key); \
    check(option_read(key, "-99999") && (kind == K_BOOL || var >= (kind == K_PERCENT ? 0 : min)), "under its least", key);
#define OPTION_OWN(id, key, kind, def, min, max, step) check(!option_read(key, "1"), "read as a variable", key);
#include "options_list.h"
    for (i = 0; option_write(i, key, sizeof key, value, sizeof value); i++) { /* what is written reads back as it was */
        check(option_read(key, value) && option_write(i, key, sizeof key, again, sizeof again) && SDL_strcmp(value, again) == 0, "written and read", key);
    }
    option_read("icons", "switch"), option_read("renderer", "GL"), option_read("game_language", "es");
    check(g_icons == 8 && g_renderer == 2 && g_game_language == 5, "the words", "icons, renderer, game_language");
    option_read("icons", "nothing"), option_read("renderer", "nothing"), option_read("game_language", "nothing");
    check(g_icons == 8 && g_renderer == 0 && g_game_language == 0, "a word that isn't one", "icons, renderer, game_language");
    check(!option_read("nothing", "1"), "an unknown key", "nothing");
    if (s_bad == 0) {
        puts("options ok");
    }
    /* the Difficulty tab's lists (options.h): round both ways, a value off the list to the next one up */
    check(option_rate_step(K_ENCOUNTER, 100, 1) == 250 && option_rate_step(K_ENCOUNTER, 0, -1) == 500 && option_rate_step(K_ENCOUNTER, 500, 1) == 0, "rate list", "encounter_rate");
    check(option_rate_step(K_REWARD, 100, 1) == 110 && option_rate_step(K_REWARD, 100, -1) == 90 && option_rate_step(K_REWARD, 200, 1) == 250 &&
              option_rate_step(K_REWARD, 200, -1) == 190 && option_rate_step(K_REWARD, 125, 1) == 130 && option_rate_step(K_REWARD, 0, -1) == REWARD_MAX &&
              option_rate_step(K_REWARD, REWARD_MAX, 1) == 0 && option_rate_step(K_REWARD, REWARD_MAX, -1) == 9500, "rate steps", "exp_rate");
    return s_bad;
}
