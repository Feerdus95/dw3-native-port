/* What options_list.h's rows are made of, for the game and the launcher */
#ifndef OPTIONS_H
#define OPTIONS_H

/* An option's kind: how its value is written in native.ini and how the launcher shows it */
enum { K_BOOL, K_FPS, K_TIMES, K_ICONS, K_PERCENT, K_FOCUS, K_NUMBER, K_FSR, K_UPMODE, K_RENDERER, K_DVSTYLE, K_GAME_LANG, K_THEME, K_DISPFPS, K_RATE /* a percentage kept as it is */, K_ENCOUNTER, K_REWARD };

/* The kinds written as a word, in the order of their values */
#define ICON_KEY_LIST "auto", "ps1", "ps3", "ps4", "ps5", "xbox360", "xboxone", "xboxseries", "switch", "keyboard"
#define RENDERER_KEY_LIST "auto", "d3d12", "gl"
#define DISPFPS_KEY_LIST "original", "screen", "90", "120", "144"
#define GAME_LANG_KEY_LIST "unset", "en", "fr", "de", "it", "es", "ja", "retrad"

/* The kinds that are a percentage out of a short list: the random battles' rate, and a reward's multiplier (x1 to x20) */
/* The value after v in its kind's list, dir -1 or 1, round (a value off the list goes to the next one up) */
static inline int option_rate_step(int kind, int v, int dir) {
    static const int ENCOUNTER_RATES[] = {0, 50, 100, 250, 500}, REWARD_RATES[] = {100, 120, 200, 500, 2000};
    const int *list = kind == K_ENCOUNTER ? ENCOUNTER_RATES : REWARD_RATES;
    int i = 0;

    while (i < 4 && list[i] < v) {
        i++;
    }
    return list[(i + (dir < 0 ? 4 : 1)) % 5];
}

/* The variable of an option by its O_ id (launcher/lang.h), its kind and default; NULL for one without (options.c) */
int *option_var(int o, int *kind, int *def);

#endif
