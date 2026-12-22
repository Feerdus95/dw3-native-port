/* What options_list.h's rows are made of, for the game and the launcher */
#ifndef OPTIONS_H
#define OPTIONS_H

/* An option's kind: how its value is written in native.ini and how the launcher shows it */
enum { K_BOOL, K_FPS, K_TIMES, K_ICONS, K_PERCENT, K_FOCUS, K_NUMBER, K_FSR, K_UPMODE, K_RENDERER, K_DVSTYLE, K_GAME_LANG, K_THEME, K_DISPFPS, K_RATE /* a percentage kept as it is */ };

/* The kinds written as a word, in the order of their values */
#define ICON_KEY_LIST "auto", "ps1", "ps3", "ps4", "ps5", "xbox360", "xboxone", "xboxseries", "switch", "keyboard"
#define RENDERER_KEY_LIST "auto", "d3d12", "gl"
#define DISPFPS_KEY_LIST "original", "screen", "90", "120", "144"
#define GAME_LANG_KEY_LIST "unset", "en", "fr", "de", "it", "es", "ja", "retrad"

#endif
