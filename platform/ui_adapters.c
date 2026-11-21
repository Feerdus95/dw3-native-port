/* The adapters the HD UI reads the game through (ui_game.h): one per part of the game, listed here */
#include <stddef.h>
#include "ui_game.h"

extern const UiAdapter UI_BATTLE;

const UiAdapter *const UI_ADAPTERS[] = {&UI_BATTLE, NULL};
