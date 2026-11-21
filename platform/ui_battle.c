/* HD UI adapter: the battle HUD (screen "battle_hud"). FIGHTSTG_drawHud (patches/src/battle/battle_mode/hud.c) pushes the values every frame
   it draws; the screen shows while they keep coming. */
#include <SDL3/SDL.h>
#include "ui_game.h"
#include "../include/native_ui.h"

#define HUD_MS 120

static NativeUiBattle s_b;
static Uint64 s_at;

void native_ui_battle(const NativeUiBattle *b) {
    s_b = *b;
    s_at = SDL_GetTicks();
}

static NativeUiMenu s_menu[NUI_MENU_COUNT];
static Uint64 s_menu_at[NUI_MENU_COUNT];
static const char *const MENU_SCREEN[NUI_MENU_COUNT] = {"battle_commands"};

void native_ui_menu(int menu, const NativeUiMenu *m) {
    if (menu < 0 || menu >= NUI_MENU_COUNT) return;
    s_menu[menu] = *m;
    s_menu_at[menu] = SDL_GetTicks();
}

enum { B_HP, B_HP_MAX, B_FOE_HP, B_FOE_HP_MAX, B_GAUGE, B_GAUGE_FULL, B_NAME, B_FOE_NAME, B_ALLY, B_ALLY_STATE, B_ALLY_ACTIVE, B_FOE, B_FOE_STATE, B_FOE_ACTIVE, B_CMD_COUNT, B_CMD_SEL, B_CMD_LOCKED, B_CMD_ROWS, B_CMD_LABEL, B_CMD_ENABLED };

static const UiBindingDef DEFS[] = {
    {"player.hp", UI_T_NUM, 0, 9999, "The partner's HP on screen (it eases to the real value)"},
    {"player.max_hp", UI_T_NUM, 0, 9999, "The partner's maximum HP"},
    {"enemy.hp", UI_T_NUM, 0, 9999, "The enemy's HP on screen"},
    {"enemy.max_hp", UI_T_NUM, 0, 9999, "The enemy's maximum HP"},
    {"gauge", UI_T_NUM, 0, 1000, "The technique gauge; full at 1000"},
    {"gauge_full", UI_T_NUM, 0, 1, "1 when the technique gauge is full"},
    {"player.name", UI_T_STR, 0, 0, "The partner's name"},
    {"enemy.name", UI_T_STR, 0, 0, "The enemy's name"},
    {"player.slot", UI_T_LIST, 0, 3, "The player's side's fighters (3 slots)"},
    {"player.slot[].state", UI_T_NUM, -1, 3, "-1 nobody, 0 well, 1 hurt, 2 down, 3 with a status"},
    {"player.slot[].active", UI_T_NUM, 0, 1, "1: the fighter in front"},
    {"enemy.slot", UI_T_LIST, 0, 3, "The enemy's side's fighters (3 slots)"},
    {"enemy.slot[].state", UI_T_NUM, -1, 3, "-1 nobody, 0 well, 1 hurt, 2 down, 3 with a status"},
    {"enemy.slot[].active", UI_T_NUM, 0, 1, "1: the fighter in front"},
    {"commands.count", UI_T_NUM, 0, 8, "The command menu's rows"},
    {"commands.sel", UI_T_NUM, 0, 7, "The row the cursor is on"},
    {"commands.locked", UI_T_NUM, 0, 1, "1: a command was picked"},
    {"commands.row", UI_T_LIST, 0, 8, "The command rows"},
    {"commands.row[].label", UI_T_STR, 0, 0, "The row's text, in the game's language"},
    {"commands.row[].enabled", UI_T_NUM, 0, 1, "0: greyed out (asleep, no digivolve)"},
};

static int get(int id, const int idx[2], UiValue *o) {
    int r = idx[0] < 0 ? 0 : idx[0] > 7 ? 7 : idx[0], i = r > 2 ? 2 : r;

    o->type = UI_T_NUM;
    switch (id) {
    case B_HP: o->num = s_b.hp[0]; break;
    case B_HP_MAX: o->num = s_b.hp_max[0]; break;
    case B_FOE_HP: o->num = s_b.hp[1]; break;
    case B_FOE_HP_MAX: o->num = s_b.hp_max[1]; break;
    case B_GAUGE: o->num = s_b.gauge; break;
    case B_GAUGE_FULL: o->num = s_b.gauge >= 1000; break;
    case B_NAME: o->type = UI_T_STR, o->str = s_b.name[0]; break;
    case B_FOE_NAME: o->type = UI_T_STR, o->str = s_b.name[1]; break;
    case B_ALLY: o->num = 3; break;
    case B_ALLY_STATE: o->num = s_b.slots[0][i]; break;
    case B_ALLY_ACTIVE: o->num = s_b.active[0] == i; break;
    case B_FOE: o->num = 3; break;
    case B_FOE_STATE: o->num = s_b.slots[1][i]; break;
    case B_FOE_ACTIVE: o->num = s_b.active[1] == i; break;
    case B_CMD_COUNT: o->num = s_menu[0].count; break;
    case B_CMD_SEL: o->num = s_menu[0].sel; break;
    case B_CMD_LOCKED: o->num = s_menu[0].locked; break;
    case B_CMD_ROWS: o->num = s_menu[0].count; break;
    case B_CMD_LABEL: o->type = UI_T_STR, o->str = s_menu[0].label[r]; break;
    case B_CMD_ENABLED: o->num = s_menu[0].enabled[r]; break;
    default: return 0;
    }
    return 1;
}

static void update(void) {
    int m;

    ui_game_show("battle_hud", SDL_GetTicks() - s_at < HUD_MS);
    for (m = 0; m < NUI_MENU_COUNT; m++) ui_game_show(MENU_SCREEN[m], SDL_GetTicks() - s_menu_at[m] < HUD_MS);
}

const UiAdapter UI_BATTLE = {"battle", DEFS, (int)SDL_arraysize(DEFS), get, update};
