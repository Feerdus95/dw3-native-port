/* HD UI adapter: the battle HUD (screen "battle_hud"). FIGHTSTG_drawHud (patches/src/battle/battle_mode/hud.c) pushes the values every frame
   it draws; the screen shows while they keep coming. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_game.h"
#include "../include/native_ui.h"

#define HUD_MS 120
#define REP_MS 70 /* the report ends with its pictures: its dim must not outlast them */

static NativeUiBattle s_b;
static Uint64 s_at;

void native_ui_battle(const NativeUiBattle *b) {
    s_b = *b;
    s_at = SDL_GetTicks();
}

static NativeUiMenu s_menu[NUI_MENU_COUNT];
static Uint64 s_menu_at[NUI_MENU_COUNT];
static const char *const MENU_SCREEN[NUI_MENU_COUNT] = {"battle_commands", "battle_techs", "battle_items", "battle_switch", "battle_confused", "battle_digivolve", "battle_switch_in", "battle_pair", "battle_message"};

void native_ui_menu(int menu, const NativeUiMenu *m) {
    if (menu < 0 || menu >= NUI_MENU_COUNT) return;
    s_menu[menu] = *m;
    s_menu_at[menu] = SDL_GetTicks();
}

static NativeUiReport s_rep;
static NativeUiReportPartner s_rp[3];
static Uint64 s_rep_at, s_rp_at[3];

void native_ui_report(const NativeUiReport *r) {
    s_rep = *r;
    s_rep_at = SDL_GetTicks();
}

void native_ui_report_partner(int index, const NativeUiReportPartner *p) {
    if (index < 0 || index > 2) return;
    s_rp[index] = *p;
    s_rp_at[index] = SDL_GetTicks();
}

static NativeUiInfo s_info;
static Uint64 s_view_at; /* the partner view's frame was asked for */
void native_ui_view(void) {
    s_view_at = SDL_GetTicks();
}

static Uint64 s_info_at;

void native_ui_partner_info(const NativeUiInfo *i) {
    s_info = *i;
    s_info_at = SDL_GetTicks();
}

enum { B_HP, B_HP_MAX, B_FOE_HP, B_FOE_HP_MAX, B_MP, B_MP_MAX, B_FOE_MP, B_FOE_MP_MAX, B_LEVEL, B_FOE_LEVEL, B_GAUGE, B_GAUGE_FULL, B_NAME, B_FOE_NAME, B_ALLY, B_ALLY_STATE, B_ALLY_ACTIVE, B_FOE, B_FOE_STATE, B_FOE_ACTIVE, B_TAGS, B_ATTRIBUTE, B_ELEMENT, B_WEAKS, B_WEAK, B_WEAK_LABEL, B_FOE_TAGS, B_FOE_ATTRIBUTE, B_FOE_ELEMENT, B_FOE_WEAKS, B_FOE_WEAK, B_FOE_WEAK_LABEL, B_MATCHUP, B_MATCHUP_LABEL, B_ELEMENT_ID, B_FOE_ELEMENT_ID, B_ATTRIBUTE_ID, B_FOE_ATTRIBUTE_ID, B_SPECIES, B_FOE_SPECIES, B_INFO_PAGE, B_INFO_PAGES, B_INFO_LEVEL, B_INFO_STAT, B_INFO_CUT = B_INFO_STAT + 13, B_INFO_TECHS = B_INFO_CUT + 3, B_INFO_TECH_COUNT, B_INFO_TECH_LABEL, B_INFO_TECH_KIND, B_INFO_TECH_ICON, B_INFO_LV_LABEL, B_REP, B_REP_HEADER = B_REP, B_REP_FOOTER, B_REP_GAIN, B_REP_GAIN_ON, B_REP_EXP_LABEL, B_REP_LV_LABEL, B_REP_DV_GAIN, B_REP_DV_MIXED, B_REP_DV_STYLE, B_REP_PARTNER, B_REP_P, B_MENUS = B_REP_P + 32 };
/* The report's partner fields, in the order of B_REP_P + n: name, type, min, max, what it is */
#define REP_FIELDS(X) \
    X("fade", UI_T_NUM, 0, 1000, "How far the panel is faded in; 0 it is not there") \
    X("name", UI_T_STR, 0, 0, "The partner's name") \
    X("level", UI_T_STR, 0, 0, "The partner's level") \
    X("exp", UI_T_STR, 0, 0, "Its exp, the number as it rolls") \
    X("level_blink", UI_T_NUM, 0, 11, "The level went up: the flash's step, 1..11 (holds the last), 0 none") \
    X("selected", UI_T_NUM, 0, 1, "1: the cursor is on this panel") \
    X("slot_sel", UI_T_NUM, -1, 2, "The Digimon the cursor is on, -1 none") \
    X("slot0_name", UI_T_STR, 0, 0, "The first Digimon's name") X("slot0_level", UI_T_STR, 0, 0, "Its level") X("slot0_on", UI_T_NUM, 0, 1, "1: it is there") X("slot0_blink", UI_T_NUM, 0, 11, "Its level went up: the flash's step, 1..11, 0 none") \
    X("slot1_name", UI_T_STR, 0, 0, "The second Digimon's name") X("slot1_level", UI_T_STR, 0, 0, "Its level") X("slot1_on", UI_T_NUM, 0, 1, "1: it is there") X("slot1_blink", UI_T_NUM, 0, 11, "Its level went up: the flash's step, 1..11, 0 none") \
    X("slot2_name", UI_T_STR, 0, 0, "The third Digimon's name") X("slot2_level", UI_T_STR, 0, 0, "Its level") X("slot2_on", UI_T_NUM, 0, 1, "1: it is there") X("slot2_blink", UI_T_NUM, 0, 11, "Its level went up: the flash's step, 1..11, 0 none") \
    X("portrait", UI_T_NUM, 0, 28, "The partner's picture now (a frame of the report's sprites)") \
    X("slot0_dv_left", UI_T_STR, 0, 0, "DV exp left to the first Digimon's next level; empty at 99") X("slot0_dv_fill", UI_T_NUM, 0, 1000, "That level's progress, 0..1000") \
    X("slot1_dv_left", UI_T_STR, 0, 0, "DV exp left to the second Digimon's next level; empty at 99") X("slot1_dv_fill", UI_T_NUM, 0, 1000, "That level's progress, 0..1000") \
    X("slot2_dv_left", UI_T_STR, 0, 0, "DV exp left to the third Digimon's next level; empty at 99") X("slot2_dv_fill", UI_T_NUM, 0, 1000, "That level's progress, 0..1000") \
    X("slot0_dv_gain", UI_T_NUM, 0, 1, "1: this report gives that Digimon DV exp") X("slot1_dv_gain", UI_T_NUM, 0, 1, "1: this report gives that Digimon DV exp") X("slot2_dv_gain", UI_T_NUM, 0, 1, "1: this report gives that Digimon DV exp") \
    X("slot0_dv_next", UI_T_NUM, 0, 1000, "Where this report's DV exp, still to come, takes the progress; 0 none") X("slot1_dv_next", UI_T_NUM, 0, 1000, "The same, second Digimon") X("slot2_dv_next", UI_T_NUM, 0, 1000, "The same, third Digimon")

/* what of a NativeUiMenu a binding reads */
enum { F_COUNT, F_SEL, F_LOCKED, F_PAGE, F_PAGES, F_ROWS, F_LABEL, F_ENABLED, F_KIND, F_V0, F_V1, F_V2, F_V3, F_INFO0, F_INFO1, F_DESC, F_ICON, F_TAG0, F_TAG1 };

#define INFO_STATS(S) \
    S("strength", "Strength") S("defense", "Defense") S("spirit", "Spirit") S("wisdom", "Wisdom") S("speed", "Speed") S("charisma", "Charisma") \
    S("resist1", "Resistance 1 (the original's fire icon)") S("resist2", "Resistance 2 (water)") S("resist3", "Resistance 3 (ice)") S("resist4", "Resistance 4 (wind)") \
    S("resist5", "Resistance 5 (thunder)") S("resist6", "Resistance 6 (steel)") S("resist7", "Resistance 7 (dark)")

/* The menus' bindings: menu, name, type, min, max, what it is, field */
#define MENU_BINDINGS(X) \
    X(NUI_MENU_TECHS, "techs.row[].icon", UI_T_NUM, 55, 99, "The original's icon (a frame of the menu sprites)", F_ICON) \
    X(NUI_MENU_TECHS, "techs.mp_label", UI_T_STR, 0, 0, "The game's word for MP", F_TAG0) \
    X(NUI_MENU_TECHS, "techs.mp_text", UI_T_STR, 0, 0, "A temporary Digimon's text in place of its MP (++)", F_TAG1) \
    X(NUI_MENU_ITEMS, "items.row[].icon", UI_T_NUM, 55, 99, "The original's icon (a frame of the menu sprites)", F_ICON) \
    X(NUI_MENU_ITEMS, "items.count_label", UI_T_STR, 0, 0, "The game's word by the count", F_TAG0) \
    X(NUI_MENU_SWITCH, "switch.hp_label", UI_T_STR, 0, 0, "The game's word for HP", F_TAG0) \
    X(NUI_MENU_SWITCH, "switch.mp_label", UI_T_STR, 0, 0, "The game's word for MP", F_TAG1) \
    X(NUI_MENU_PAIR, "pair.mp_label", UI_T_STR, 0, 0, "The game's word for MP", F_TAG0) \
    X(NUI_MENU_COMMANDS, "commands.count", UI_T_NUM, 0, 8, "The command menu's rows", F_COUNT) \
    X(NUI_MENU_COMMANDS, "commands.sel", UI_T_NUM, 0, 7, "The row the cursor is on", F_SEL) \
    X(NUI_MENU_COMMANDS, "commands.locked", UI_T_NUM, 0, 1, "1: a command was picked", F_LOCKED) \
    X(NUI_MENU_COMMANDS, "commands.row", UI_T_LIST, 0, 8, "The command rows", F_ROWS) \
    X(NUI_MENU_COMMANDS, "commands.row[].label", UI_T_STR, 0, 0, "The row's text, in the game's language", F_LABEL) \
    X(NUI_MENU_COMMANDS, "commands.row[].enabled", UI_T_NUM, 0, 1, "0: greyed out (asleep, no digivolve)", F_ENABLED) \
    X(NUI_MENU_COMMANDS, "commands.desc", UI_T_STR, 0, 0, "What the command under the cursor does, in the game's language", F_DESC) \
    X(NUI_MENU_TECHS, "techs.count", UI_T_NUM, 0, 6, "The techniques on the page", F_COUNT) \
    X(NUI_MENU_TECHS, "techs.sel", UI_T_NUM, 0, 5, "The row the cursor is on", F_SEL) \
    X(NUI_MENU_TECHS, "techs.locked", UI_T_NUM, 0, 1, "1: a technique was picked", F_LOCKED) \
    X(NUI_MENU_TECHS, "techs.page", UI_T_NUM, 0, 9, "The page shown, from 1", F_PAGE) \
    X(NUI_MENU_TECHS, "techs.pages", UI_T_NUM, 0, 10, "How many pages there are", F_PAGES) \
    X(NUI_MENU_TECHS, "techs.mp", UI_T_NUM, -1, 9999, "The fighter's MP; -1 for a temporary Digimon, which spends none", F_INFO0) \
    X(NUI_MENU_TECHS, "techs.max_mp", UI_T_NUM, -1, 9999, "The fighter's maximum MP", F_INFO1) \
    X(NUI_MENU_TECHS, "techs.desc", UI_T_STR, 0, 0, "The description of the technique under the cursor", F_DESC) \
    X(NUI_MENU_TECHS, "techs.row", UI_T_LIST, 0, 6, "The techniques on the page", F_ROWS) \
    X(NUI_MENU_TECHS, "techs.row[].label", UI_T_STR, 0, 0, "The technique's name", F_LABEL) \
    X(NUI_MENU_TECHS, "techs.row[].cost", UI_T_NUM, 0, 9999, "The MP it costs", F_V0) \
    X(NUI_MENU_TECHS, "techs.row[].enabled", UI_T_NUM, 0, 1, "0: the fighter lacks the MP", F_ENABLED) \
    X(NUI_MENU_TECHS, "techs.row[].kind", UI_T_NUM, 0, 3, "0 plain, 2 the Digimon's signature one, 3 one passed on", F_KIND) \
    X(NUI_MENU_ITEMS, "items.count", UI_T_NUM, 0, 7, "The items on the page", F_COUNT) \
    X(NUI_MENU_ITEMS, "items.sel", UI_T_NUM, 0, 6, "The row the cursor is on", F_SEL) \
    X(NUI_MENU_ITEMS, "items.locked", UI_T_NUM, 0, 1, "1: an item was picked", F_LOCKED) \
    X(NUI_MENU_ITEMS, "items.page", UI_T_NUM, 0, 9, "The page shown, from 1", F_PAGE) \
    X(NUI_MENU_ITEMS, "items.pages", UI_T_NUM, 0, 10, "How many pages there are", F_PAGES) \
    X(NUI_MENU_ITEMS, "items.desc", UI_T_STR, 0, 0, "The description of the item under the cursor", F_DESC) \
    X(NUI_MENU_ITEMS, "items.row", UI_T_LIST, 0, 7, "The items on the page", F_ROWS) \
    X(NUI_MENU_ITEMS, "items.row[].label", UI_T_STR, 0, 0, "The item's name", F_LABEL) \
    X(NUI_MENU_ITEMS, "items.row[].qty", UI_T_NUM, 0, 99, "How many the player has", F_V0) \
    X(NUI_MENU_SWITCH, "switch.count", UI_T_NUM, 0, 2, "The partners that can come in", F_COUNT) \
    X(NUI_MENU_SWITCH, "switch.sel", UI_T_NUM, 0, 1, "The row the cursor is on", F_SEL) \
    X(NUI_MENU_SWITCH, "switch.locked", UI_T_NUM, 0, 1, "1: a partner was picked", F_LOCKED) \
    X(NUI_MENU_SWITCH, "switch.row", UI_T_LIST, 0, 2, "The partners that can come in", F_ROWS) \
    X(NUI_MENU_SWITCH, "switch.row[].name", UI_T_STR, 0, 0, "The partner's name", F_LABEL) \
    X(NUI_MENU_SWITCH, "switch.row[].hp", UI_T_NUM, 0, 9999, "Its HP", F_V0) \
    X(NUI_MENU_SWITCH, "switch.row[].max_hp", UI_T_NUM, 0, 9999, "Its maximum HP", F_V1) \
    X(NUI_MENU_SWITCH, "switch.row[].mp", UI_T_NUM, 0, 9999, "Its MP", F_V2) \
    X(NUI_MENU_SWITCH, "switch.row[].max_mp", UI_T_NUM, 0, 9999, "Its maximum MP", F_V3) \
    X(NUI_MENU_SWITCH, "switch.row[].enabled", UI_T_NUM, 0, 1, "0: knocked out, it can't come in", F_ENABLED) \
    X(NUI_MENU_SWITCH, "switch.row[].pair", UI_T_NUM, 0, 1, "1: it has a pair technique with the fighter in front", F_KIND) \
    X(NUI_MENU_DIGIVOLVE, "digivolve.count", UI_T_NUM, 0, 4, "The Digimon the partner can digivolve into, with its own", F_COUNT) \
    X(NUI_MENU_DIGIVOLVE, "digivolve.sel", UI_T_NUM, 0, 3, "The row the cursor is on", F_SEL) \
    X(NUI_MENU_DIGIVOLVE, "digivolve.locked", UI_T_NUM, 0, 1, "1: one was picked", F_LOCKED) \
    X(NUI_MENU_DIGIVOLVE, "digivolve.row", UI_T_LIST, 0, 4, "The Digimon", F_ROWS) \
    X(NUI_MENU_DIGIVOLVE, "digivolve.row[].label", UI_T_STR, 0, 0, "The Digimon's name", F_LABEL) \
    X(NUI_MENU_DIGIVOLVE, "digivolve.row[].enabled", UI_T_NUM, 0, 1, "0: the form it already has", F_ENABLED) \
    X(NUI_MENU_SWITCHIN, "switch_in.count", UI_T_NUM, 0, 4, "The incoming partner's Digimon", F_COUNT) \
    X(NUI_MENU_SWITCHIN, "switch_in.sel", UI_T_NUM, 0, 3, "The row the cursor is on", F_SEL) \
    X(NUI_MENU_SWITCHIN, "switch_in.locked", UI_T_NUM, 0, 1, "1: one was picked", F_LOCKED) \
    X(NUI_MENU_SWITCHIN, "switch_in.row", UI_T_LIST, 0, 4, "The Digimon", F_ROWS) \
    X(NUI_MENU_SWITCHIN, "switch_in.row[].label", UI_T_STR, 0, 0, "The Digimon's name", F_LABEL) \
    X(NUI_MENU_PAIR, "pair.count", UI_T_NUM, 0, 2, "The choices: switch, and the pair technique when there is one", F_COUNT) \
    X(NUI_MENU_PAIR, "pair.sel", UI_T_NUM, 0, 1, "The choice the cursor is on", F_SEL) \
    X(NUI_MENU_PAIR, "pair.locked", UI_T_NUM, 0, 1, "1: one was picked", F_LOCKED) \
    X(NUI_MENU_PAIR, "pair.digimon", UI_T_STR, 0, 0, "The Digimon coming in", F_DESC) \
    X(NUI_MENU_PAIR, "pair.mp", UI_T_NUM, 0, 9999, "The fighter in front's MP", F_INFO0) \
    X(NUI_MENU_PAIR, "pair.max_mp", UI_T_NUM, 0, 9999, "The fighter in front's maximum MP", F_INFO1) \
    X(NUI_MENU_PAIR, "pair.row", UI_T_LIST, 0, 2, "The choices", F_ROWS) \
    X(NUI_MENU_PAIR, "pair.row[].label", UI_T_STR, 0, 0, "The choice's text", F_LABEL) \
    X(NUI_MENU_PAIR, "pair.row[].cost", UI_T_NUM, 0, 9999, "The MP the pair technique costs both fighters", F_V0) \
    X(NUI_MENU_PAIR, "pair.row[].enabled", UI_T_NUM, 0, 1, "0: it can't be done now", F_ENABLED) \
    X(NUI_MENU_MESSAGE, "message.count", UI_T_NUM, 0, 2, "The lines of the message shown so far", F_COUNT) \
    X(NUI_MENU_MESSAGE, "message.arrow", UI_T_NUM, 0, 1, "1: all its lines are out and it waits for the button", F_LOCKED) \
    X(NUI_MENU_MESSAGE, "message.row", UI_T_LIST, 0, 2, "The lines shown", F_ROWS) \
    X(NUI_MENU_MESSAGE, "message.row[].label", UI_T_STR, 0, 0, "The line's text, names and numbers included", F_LABEL) \
    X(NUI_MENU_CONFUSED, "confused.count", UI_T_NUM, 0, 8, "The confused partner's lines", F_COUNT) \
    X(NUI_MENU_CONFUSED, "confused.sel", UI_T_NUM, 0, 7, "The line the cursor is on", F_SEL) \
    X(NUI_MENU_CONFUSED, "confused.locked", UI_T_NUM, 0, 1, "1: a line was picked", F_LOCKED) \
    X(NUI_MENU_CONFUSED, "confused.row", UI_T_LIST, 0, 8, "The lines, shuffled", F_ROWS) \
    X(NUI_MENU_CONFUSED, "confused.row[].label", UI_T_STR, 0, 0, "The line's text", F_LABEL)

static const UiBindingDef DEFS[] = {
    {"player.hp", UI_T_NUM, 0, 9999, "The partner's HP on screen (it eases to the real value)"},
    {"player.max_hp", UI_T_NUM, 0, 9999, "The partner's maximum HP"},
    {"enemy.hp", UI_T_NUM, 0, 9999, "The enemy's HP on screen"},
    {"enemy.max_hp", UI_T_NUM, 0, 9999, "The enemy's maximum HP"},
    {"player.mp", UI_T_NUM, -1, 9999, "The partner's MP; -1 for a temporary Digimon, which spends none"},
    {"player.max_mp", UI_T_NUM, -1, 9999, "The partner's maximum MP; -1 for a temporary Digimon"},
    {"enemy.mp", UI_T_NUM, -1, 9999, "The enemy's MP"},
    {"enemy.max_mp", UI_T_NUM, -1, 9999, "The enemy's maximum MP"},
    {"player.level", UI_T_NUM, 0, 99, "The partner's level"},
    {"enemy.level", UI_T_NUM, 0, 99, "The enemy's level"},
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
#define SPECIES(p, who) \
    {p ".tags", UI_T_NUM, 0, 2, "2 when " who " species is in the port's list, else 0"}, \
    {p ".attribute", UI_T_STR, 0, 0, "Its attribute (Vaccine, Data, Virus...)"}, \
    {p ".element", UI_T_STR, 0, 0, "Its element"}, \
    {p ".weaks", UI_T_NUM, 0, 3, "How many elements it is weak to"}, \
    {p ".weak", UI_T_STR, 0, 0, "The elements it is weak to"}, \
    {p ".weak_label", UI_T_STR, 0, 0, "The word for weak"},
    SPECIES("player", "the partner's")
    SPECIES("enemy", "the enemy's")
#undef SPECIES
    {"matchup", UI_T_NUM, 0, 3, "The partner against the enemy by element: 0 unknown, 1 advantage, 2 even, 3 disadvantage"},
    {"matchup_label", UI_T_STR, 0, 0, "The word for it"},
    {"player.element_id", UI_T_NUM, 0, 10, "The partner's element: 1 fire .. 7 dark have a game icon, 8 earth, 9 light, 10 nature; 0 unknown"},
    {"enemy.element_id", UI_T_NUM, 0, 10, "The enemy's element, the same way"},
    {"player.attribute_id", UI_T_NUM, 0, 5, "The partner's attribute: 1 vaccine, 2 data, 3 virus, 4 free, 5 variable; 0 unknown"},
    {"enemy.attribute_id", UI_T_NUM, 0, 5, "The enemy's attribute, the same way"},
    {"player.species", UI_T_NUM, 0, 255, "The partner's species, the game's number for its name (a cell of the portraits); 0 unknown"},
    {"enemy.species", UI_T_NUM, 0, 255, "The enemy's species, the same way"},
    {"partner_info.page", UI_T_NUM, 1, 3, "The page shown: 1 stats, 2 the Digimon's techniques, 3 those the others can pass on"},
    {"partner_info.pages", UI_T_NUM, 3, 3, "How many pages there are"},
    {"partner_info.level", UI_T_NUM, -1, 99, "Techniques pages: the Digimon's level; -1 for none"},
#define S(n, d) {"partner_info." n, UI_T_NUM, 0, 999, d},
    INFO_STATS(S)
#undef S
    {"partner_info.strength_cut", UI_T_NUM, 0, 1, "1: strength is reduced"},
    {"partner_info.defense_cut", UI_T_NUM, 0, 1, "1: defense is reduced"},
    {"partner_info.speed_cut", UI_T_NUM, 0, 1, "1: speed is reduced"},
    {"partner_info.tech", UI_T_LIST, 0, 6, "The techniques of the page"},
    {"partner_info.tech_count", UI_T_NUM, 0, 6, "How many techniques the page has"},
    {"partner_info.tech[].label", UI_T_STR, 0, 0, "The technique's name"},
    {"partner_info.tech[].kind", UI_T_NUM, 0, 3, "2 the Digimon's own, 3 one passed on"},
    {"partner_info.tech[].icon", UI_T_NUM, 55, 99, "The original's icon (a frame of the menu sprites); 0 none"},
    {"partner_info.level_label", UI_T_STR, 0, 0, "The game's word for level"},
    {"report.header", UI_T_NUM, 0, 1000, "The report's header band, faded in 0..1000"},
    {"report.footer", UI_T_NUM, 0, 1000, "The report's footer band, faded in 0..1000"},
    {"report.gain", UI_T_NUM, 0, 99999, "The exp the partner on show gets"},
    {"report.gain_on", UI_T_NUM, 0, 1, "1: that exp is on show"},
    {"report.exp_label", UI_T_STR, 0, 0, "The game's word for exp"},
    {"report.lv_label", UI_T_STR, 0, 0, "The game's word for level"},
    {"report.dv_gain", UI_T_STR, 0, 0, "The DV exp the partner on show's Digimon get (\"10\", \"10 / 50\"), as long as the header is up; empty none"},
    {"report.dv_mixed", UI_T_NUM, 0, 1, "1: report.dv_gain has two amounts, for a theme to give them room"},
    {"report.dv_style", UI_T_NUM, 0, 2, "The player's DV EXP display: 0 number and bar, 1 bar, 2 number"},
    {"report.partner", UI_T_LIST, 0, 3, "The party's panels"},
#define X(n, type, lo, hi, doc) {"report.partner[]." n, type, lo, hi, doc},
    REP_FIELDS(X)
#undef X
#define X(m, name, type, lo, hi, doc, f) {name, type, lo, hi, doc},
    MENU_BINDINGS(X)
#undef X
};

static const struct {
    unsigned char menu, field;
} MB[] = {
#define X(m, name, type, lo, hi, doc, f) {m, f},
    MENU_BINDINGS(X)
#undef X
};

static int get(int id, const int idx[2], UiValue *o) {
    int r = idx[0] < 0 ? 0 : idx[0] > 7 ? 7 : idx[0], i = r > 2 ? 2 : r;

    o->type = UI_T_NUM;
    if (id >= B_REP && id < B_MENUS) {
        static const NativeUiReportPartner NONE;
        const NativeUiReportPartner *p = &s_rp[r > 2 ? 2 : r];
        int n = id - B_REP_P, s = (n - 7) / 4, k = (n - 7) % 4;

        switch (id) {
        case B_REP_HEADER: o->num = s_rep.header; return 1;
        case B_REP_FOOTER: o->num = s_rep.footer; return 1;
        case B_REP_GAIN: o->num = s_rep.gain; return 1;
        case B_REP_GAIN_ON: o->num = s_rep.gain_on; return 1;
        case B_REP_EXP_LABEL: o->type = UI_T_STR, o->str = s_rep.exp_label; return 1;
        case B_REP_LV_LABEL: o->type = UI_T_STR, o->str = s_rep.lv_label; return 1;
        case B_REP_DV_GAIN: o->type = UI_T_STR, o->str = s_rep.dv_gain; return 1;
        case B_REP_DV_MIXED: o->num = strchr(s_rep.dv_gain, '/') != NULL; return 1;
        case B_REP_DV_STYLE: o->num = g_dv_indicator; return 1;
        case B_REP_PARTNER: o->num = 3; return 1;
        }
        if (n < 0 || n >= 32) return 0;
        if (SDL_GetTicks() - s_rp_at[r > 2 ? 2 : r] > HUD_MS) p = &NONE;
        if (n >= 29) {
            o->num = p->slot_dv_next[n - 29];
            return 1;
        }
        if (n >= 26) {
            o->num = p->slot_dv_gain[n - 26];
            return 1;
        }
        if (n >= 20) { /* a slot's DV progress: left, fill */
            if (n & 1) o->num = p->slot_dv_fill[(n - 20) / 2];
            else o->type = UI_T_STR, o->str = p->slot_dv_left[(n - 20) / 2];
            return 1;
        }
        switch (n) {
        case 19: o->num = p->portrait; break;
        case 0: o->num = p->fade; break;
        case 1: o->type = UI_T_STR, o->str = p->name; break;
        case 2: o->type = UI_T_STR, o->str = p->level; break;
        case 3: o->type = UI_T_STR, o->str = p->exp; break;
        case 4: o->num = p->level_blink; break;
        case 5: o->num = p->selected; break;
        case 6: o->num = p->slot_sel; break;
        default:
            if (k == 0) o->type = UI_T_STR, o->str = p->slot_name[s];
            else if (k == 1) o->type = UI_T_STR, o->str = p->slot_level[s];
            else o->num = k == 2 ? p->slot_on[s] : p->slot_blink[s];
        }
        return 1;
    }
    if (id >= B_INFO_PAGE && id < B_MENUS) {
        switch (id) {
        case B_INFO_PAGE: o->num = s_info.page + 1; break;
        case B_INFO_PAGES: o->num = 3; break;
        case B_INFO_LEVEL: o->num = s_info.level; break;
        case B_INFO_TECHS: case B_INFO_TECH_COUNT: o->num = s_info.tech_count; break;
        case B_INFO_TECH_LABEL: o->type = UI_T_STR, o->str = s_info.tech[r > 5 ? 5 : r]; break;
        case B_INFO_TECH_KIND: o->num = s_info.tech_kind[r > 5 ? 5 : r]; break;
        case B_INFO_TECH_ICON: o->num = s_info.tech_icon[r > 5 ? 5 : r]; break;
        case B_INFO_LV_LABEL: o->type = UI_T_STR, o->str = s_info.level_label; break;
        default:
            if (id >= B_INFO_CUT) o->num = s_info.cut[id - B_INFO_CUT];
            else o->num = s_info.stat[id - B_INFO_STAT];
        }
        return 1;
    }
    if (id >= B_MENUS) {
        const NativeUiMenu *m = &s_menu[MB[id - B_MENUS].menu];

        switch (MB[id - B_MENUS].field) {
        case F_COUNT: case F_ROWS: o->num = m->count; break;
        case F_SEL: o->num = m->sel; break;
        case F_LOCKED: o->num = m->locked; break;
        case F_PAGE: o->num = m->page + 1; break;
        case F_PAGES: o->num = m->pages; break;
        case F_LABEL: o->type = UI_T_STR, o->str = m->label[r]; break;
        case F_ENABLED: o->num = m->enabled[r]; break;
        case F_KIND: o->num = m->kind[r]; break;
        case F_V0: case F_V1: case F_V2: case F_V3: o->num = m->val[r][MB[id - B_MENUS].field - F_V0]; break;
        case F_INFO0: case F_INFO1: o->num = m->info[MB[id - B_MENUS].field - F_INFO0]; break;
        case F_DESC: o->type = UI_T_STR, o->str = m->desc; break;
        case F_ICON: o->num = m->icon[r]; break;
        case F_TAG0: case F_TAG1: o->type = UI_T_STR, o->str = m->tag[MB[id - B_MENUS].field - F_TAG0]; break;
        default: return 0;
        }
        return 1;
    }
    switch (id) {
    case B_HP: o->num = s_b.hp[0]; break;
    case B_HP_MAX: o->num = s_b.hp_max[0]; break;
    case B_FOE_HP: o->num = s_b.hp[1]; break;
    case B_FOE_HP_MAX: o->num = s_b.hp_max[1]; break;
    case B_MP: o->num = s_b.mp[0]; break;
    case B_MP_MAX: o->num = s_b.mp_max[0]; break;
    case B_FOE_MP: o->num = s_b.mp[1]; break;
    case B_FOE_MP_MAX: o->num = s_b.mp_max[1]; break;
    case B_LEVEL: o->num = s_b.level[0]; break;
    case B_FOE_LEVEL: o->num = s_b.level[1]; break;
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
    case B_TAGS: case B_FOE_TAGS: o->num = s_b.tags[id == B_FOE_TAGS]; break;
    case B_ATTRIBUTE: case B_FOE_ATTRIBUTE: o->type = UI_T_STR, o->str = s_b.attribute[id == B_FOE_ATTRIBUTE]; break;
    case B_MATCHUP: o->num = s_b.matchup; break;
    case B_ELEMENT_ID: case B_FOE_ELEMENT_ID: o->num = s_b.element_id[id == B_FOE_ELEMENT_ID]; break;
    case B_ATTRIBUTE_ID: case B_FOE_ATTRIBUTE_ID: o->num = s_b.attribute_id[id == B_FOE_ATTRIBUTE_ID]; break;
    case B_SPECIES: case B_FOE_SPECIES: o->num = s_b.species[id == B_FOE_SPECIES]; break;
    case B_MATCHUP_LABEL: o->type = UI_T_STR, o->str = s_b.matchup_label; break;
    case B_ELEMENT: case B_FOE_ELEMENT: o->type = UI_T_STR, o->str = s_b.element[id == B_FOE_ELEMENT]; break;
    case B_WEAKS: case B_FOE_WEAKS: o->num = s_b.weaks[id == B_FOE_WEAKS]; break;
    case B_WEAK: case B_FOE_WEAK: o->type = UI_T_STR, o->str = s_b.weak[id == B_FOE_WEAK]; break;
    case B_WEAK_LABEL: case B_FOE_WEAK_LABEL: o->type = UI_T_STR, o->str = s_b.weak_label; break;
    default: return 0;
    }
    return 1;
}

static void update(void) {
    int m;

    ui_game_show("battle_hud", SDL_GetTicks() - s_at < HUD_MS);
    ui_game_show("battle_back", SDL_GetTicks() - s_rep_at < REP_MS);
    ui_game_show("battle_report", SDL_GetTicks() - s_rep_at < REP_MS);
    ui_game_show("battle_view", SDL_GetTicks() - s_view_at < HUD_MS);
    ui_game_show("battle_partner_info", SDL_GetTicks() - s_info_at < HUD_MS);
    for (m = 0; m < NUI_MENU_COUNT; m++) ui_game_show(MENU_SCREEN[m], SDL_GetTicks() - s_menu_at[m] < HUD_MS);
}

const UiAdapter UI_BATTLE = {"battle", DEFS, (int)SDL_arraysize(DEFS), get, update};
