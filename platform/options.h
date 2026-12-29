/* What options_list.h's rows are made of, for the game and the launcher */
#ifndef OPTIONS_H
#define OPTIONS_H

/* An option's kind: how its value is written in native.ini and how the launcher shows it */
enum { K_BOOL, K_FPS, K_TIMES, K_ICONS, K_PERCENT, K_FOCUS, K_NUMBER, K_FSR, K_UPMODE, K_RENDERER, K_DVSTYLE, K_GAME_LANG, K_THEME, K_DISPFPS, K_RATE /* a percentage kept as it is */, K_ENCOUNTER, K_REWARD, K_ROULETTE /* off, the game's roll, the player's timing */, K_RULES /* the battle rules' four sets */ };

/* The kinds written as a word, in the order of their values */
#define ICON_KEY_LIST "auto", "ps1", "ps3", "ps4", "ps5", "xbox360", "xboxone", "xboxseries", "switch", "keyboard"
#define RENDERER_KEY_LIST "auto", "d3d12", "gl"
#define DISPFPS_KEY_LIST "original", "screen", "90", "120", "144"
#define RULES_KEY_LIST "default", "rebalance", "default_elements", "rebalance_elements" /* native.h's NATIVE_RULES_ */
#define GAME_LANG_KEY_LIST "unset", "en", "fr", "de", "it", "es", "ja", "retrad"

/* The random battles' rate (a short list) and a reward's multiplier (x0 to x100, in steps that grow with it) */
#define REWARD_MAX 10000
/* The value after v, dir -1 or 1, round (a value off the list or the steps goes to the next one) */
static inline int option_rate_step(int kind, int v, int dir) {
    static const int ENCOUNTER_RATES[] = {0, 50, 100, 250, 500};
    int i = 0, at, step;

    if (kind == K_REWARD) {
        at = dir < 0 ? v - 1 : v; /* the step of the stretch it moves through */
        step = at < 200 ? 10 : at < 1000 ? 50 : at < 2000 ? 100 : 500;
        if (dir < 0) {
            return v <= 0 ? REWARD_MAX : (v - 1) / step * step;
        }
        return v >= REWARD_MAX ? 0 : (v / step + 1) * step;
    }
    while (i < 4 && ENCOUNTER_RATES[i] < v) {
        i++;
    }
    return ENCOUNTER_RATES[(i + (dir < 0 ? 4 : 1)) % 5];
}

/* The variable of an option by its O_ id (launcher/lang.h), its kind and default; NULL for one without (options.c) */
int *option_var(int o, int *kind, int *def);

#endif
