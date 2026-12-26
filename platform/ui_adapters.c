/* The adapters the UI themes read the game through (ui_game.h): one per part of the game, listed here */
#include <stddef.h>
#include "ui_game.h"

extern const UiAdapter UI_BATTLE;
extern const UiAdapter UI_FIELD_MAP;
extern const UiAdapter UI_FIELD_MENU;
extern const UiAdapter UI_FIELD_STATUS;
extern const UiAdapter UI_FIELD_JOURNAL;
extern const UiAdapter UI_FIELD_TAMER;
extern const UiAdapter UI_CARDS_DECK;
extern const UiAdapter UI_CARDS_SHOP;
extern const UiAdapter UI_CARDS_DUEL;
extern const UiAdapter UI_MINIMAP;
extern const UiAdapter UI_ITEMSHOP;
extern const UiAdapter UI_BANNER;
extern const UiAdapter UI_PROMPTS;

const UiAdapter *const UI_ADAPTERS[] = {&UI_BATTLE, &UI_FIELD_MAP, &UI_FIELD_MENU, &UI_FIELD_STATUS, &UI_FIELD_JOURNAL, &UI_FIELD_TAMER, &UI_CARDS_DECK, &UI_CARDS_SHOP, &UI_CARDS_DUEL, &UI_MINIMAP, &UI_ITEMSHOP, &UI_BANNER, &UI_PROMPTS, NULL};
