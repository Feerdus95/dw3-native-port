/* UI theme adapter: the field menu's Status screen and the two panels it opens (themes' "field_status": what to do with the party member,
   "field_digivolve": its Digimon, their stats and techniques, "field_equip": its equipment). The patched screens (patches/src/menus/field_menu:
   status_screen, digivolve_panel, equip_panel) push a NativeUiStatus every frame they are up (include/native_ui.h); the screen of its mode shows
   while the values keep coming. Bindings: docs/ui-field-menu.md, section "Status screen". */
#include <SDL3/SDL.h>
#include <stddef.h>
#include "ui_game.h"
#include "../include/native_ui.h"

#define SHOW_MS 80 /* a screen outlives its last push by this */

static NativeUiStatus s_st;
static Uint64 s_at;
static int s_species, s_element, s_attribute, s_health;

void native_ui_fstatus(const NativeUiStatus *s) {
    int who[7];

    s_st = *s;
    if (!s_st.help[0][0] && s_st.help[1][0]) { /* only the second line (the button hint): it goes where a lone line sits, centred in the band */
        SDL_memcpy(s_st.help[0], s_st.help[1], sizeof s_st.help[0]);
        s_st.help[1][0] = 0;
    }
    native_ui_who(who, s->name_id, s->level, 0);
    s_species = who[0], s_element = who[2], s_attribute = who[3];
    s_health = s->hp <= 0 ? 2 : s->hp < s->hp_max;
    s_at = SDL_GetTicks();
}

/* How a binding reads the pushed struct: a number or a text at an offset (a list's rows are STRIDE bytes apart), or something worked out */
enum { K_NUM, K_STR, K_ROWS, K_ITEMS, K_ONE, K_HLINES, K_SPECIES, K_ELEMENT, K_ATTRIBUTE, K_HEALTH, K_SHOWN };

#define O(f) offsetof(NativeUiStatus, f)
#define SZ(f) sizeof(((NativeUiStatus *)0)->f)
/* name, type, min, max, what it is, how it is read, offset, stride, rows */
#define BINDINGS(X) \
    X("field.status.mode", UI_T_NUM, 0, 3, "The screen: 1 the choice (Digivolution or Equipment), 2 the digivolution panel, 3 the equipment panel", K_NUM, O(mode), 0, 0) \
    X("field.status.state", UI_T_NUM, 0, 5, "Digivolution: 1 the partner's own entry, 2 a slot, 3 the question about a slot, 4 its answer, 5 its techniques. Equipment: 1 the slots, 2 the items for one", K_NUM, O(state), 0, 0) \
    X("field.status.partner", UI_T_NUM, 0, 7, "The party member's partner (STSTATUS_partnerAnims order): its picture, disc:status/portraits", K_NUM, O(partner), 0, 0) \
    X("field.status.sel", UI_T_NUM, -1, 9, "The row the cursor is on in the list being asked (the choice, a slot, the question, a technique, an equipment slot, an item); -1 none", K_NUM, O(sel), 0, 0) \
    X("field.status.sel2", UI_T_NUM, -1, 9, "The row chosen before it (the slot whose techniques or question it is, the equipment slot whose items); -1 none", K_NUM, O(sel2), 0, 0) \
    X("field.status.title", UI_T_STR, 0, 0, "The title band, in the game's language", K_STR, O(title), 0, 0) \
    X("field.status.help1", UI_T_STR, 0, 0, "The help band's first line (a description, an answer's message)", K_STR, O(help[0]), 0, 0) \
    X("field.status.help2", UI_T_STR, 0, 0, "Its second line (the button hint, a weapon's kind)", K_STR, O(help[1]), 0, 0) \
    X("field.status.help_lines", UI_T_NUM, 0, 2, "The help band: 0 none, 1 one line, 2 two", K_HLINES, 0, 0, 0) \
    X("field.status.exp", UI_T_NUM, 0, 9999999, "The partner's exp", K_NUM, O(exp), 0, 0) \
    X("field.status.tp", UI_T_NUM, 0, 9999, "The partner's PE (training points)", K_NUM, O(tp), 0, 0) \
    X("field.status.exp_label", UI_T_STR, 0, 0, "The game's word for exp", K_STR, O(exp_label), 0, 0) \
    X("field.status.tp_label", UI_T_STR, 0, 0, "The game's word for PE", K_STR, O(tp_label), 0, 0) \
    X("field.status.entry", UI_T_STR, 0, 0, "Digivolution: the Digimon whose stats and techniques are shown (also the question's heading)", K_STR, O(entry), 0, 0) \
    X("field.status.entry_level", UI_T_NUM, -1, 99, "Its level; -1 none (the partner's own entry)", K_NUM, O(entry_level), 0, 0) \
    X("field.status.level_label", UI_T_STR, 0, 0, "The game's word for a Digimon's level", K_STR, O(level_label), 0, 0) \
    X("field.status.mp_label", UI_T_STR, 0, 0, "The game's word for MP, by the technique under the cursor", K_STR, O(mp_label), 0, 0) \
    X("field.status.mp_cost", UI_T_NUM, -1, 9999, "The MP of the technique under the cursor; -1 none", K_NUM, O(mp_cost), 0, 0) \
    X("field.status.slot_label", UI_T_STR, 0, 0, "Equipment items: the game's word for the slot", K_STR, O(slot_label), 0, 0) \
    X("field.status.slot_name", UI_T_STR, 0, 0, "Equipment items: the slot's name (right hand, ...)", K_STR, O(slot_name), 0, 0) \
    X("field.status.slot_item", UI_T_STR, 0, 0, "Equipment items: what the slot holds now, or its name when empty", K_STR, O(slot_item), 0, 0) \
    X("field.status.slot_item_icon", UI_T_NUM, 0, 99, "Its category's icon (a frame of the menu sprites, disc:menu/72-99); 0 none", K_NUM, O(slot_item_icon), 0, 0) \
    X("field.status.more_up", UI_T_NUM, 0, 1, "Equipment items: 1 there are more above", K_NUM, O(more_up), 0, 0) \
    X("field.status.more_down", UI_T_NUM, 0, 1, "Equipment items: 1 there are more below", K_NUM, O(more_down), 0, 0) \
    X("field.status.card", UI_T_LIST, 0, 1, "The party member's card: always one, with the fields of field.card[]", K_ONE, 0, 0, 0) \
    X("field.status.card[].on", UI_T_NUM, 0, 1, "1: shown", K_ONE, 0, 0, 0) \
    X("field.status.card[].name", UI_T_STR, 0, 0, "The partner's name", K_STR, O(name), 0, 0) \
    X("field.status.card[].partner", UI_T_NUM, 0, 7, "The partner (STSTATUS_partnerAnims order), for its picture: disc:status/portraits", K_NUM, O(partner), 0, 0) \
    X("field.status.card[].species", UI_T_NUM, 0, 255, "The game's nameId of its Digimon, 0 unknown", K_SPECIES, 0, 0, 0) \
    X("field.status.card[].level", UI_T_NUM, 0, 99, "Level", K_NUM, O(level), 0, 0) \
    X("field.status.card[].hp", UI_T_NUM, 0, 30000, "HP", K_NUM, O(hp), 0, 0) \
    X("field.status.card[].max_hp", UI_T_NUM, 0, 30000, "Maximum HP", K_NUM, O(hp_max), 0, 0) \
    X("field.status.card[].mp", UI_T_NUM, 0, 30000, "MP", K_NUM, O(mp), 0, 0) \
    X("field.status.card[].max_mp", UI_T_NUM, 0, 30000, "Maximum MP", K_NUM, O(mp_max), 0, 0) \
    X("field.status.card[].element_id", UI_T_NUM, 0, 10, "Element: 1 fire .. 10 nature; 0 unknown", K_ELEMENT, 0, 0, 0) \
    X("field.status.card[].attribute_id", UI_T_NUM, 0, 5, "Attribute: 1 vaccine, 2 data, 3 virus, 4 free, 5 variable; 0 unknown", K_ATTRIBUTE, 0, 0, 0) \
    X("field.status.card[].health", UI_T_NUM, 0, 2, "0 well, 1 hurt, 2 down", K_HEALTH, 0, 0, 0) \
    X("field.status.stat", UI_T_LIST, 0, NUI_ST_STATS, "The stats: strength, defense, spirit, wisdom, speed, charisma, the 7 resistances, then 3 more elements", K_ROWS, 0, 0, NUI_ST_STATS) \
    X("field.status.stat[].value", UI_T_NUM, -1, 9999, "The value now; -1 none yet (the elements the game has no resistance for)", K_NUM, O(stat), sizeof(int), NUI_ST_STATS) \
    X("field.status.stat[].after", UI_T_NUM, -1, 9999, "Equipment: the value with the item under the cursor (the value now when nothing is tried)", K_NUM, O(after), sizeof(int), NUI_ST_STATS) \
    X("field.status.stat[].dir", UI_T_NUM, -1, 1, "Equipment: -1 the item lowers it, 0 the same, 1 raises it", K_NUM, O(dir), sizeof(int), NUI_ST_STATS) \
    X("field.status.stat[].cut", UI_T_NUM, 0, 1, "1: reduced (the original's purple)", K_NUM, O(cut), sizeof(int), NUI_ST_STATS) \
    X("field.status.stat[].shown", UI_T_NUM, -1, 9999, "What the cell shows: the value with the item when it changes it, else the value now", K_SHOWN, 0, 0, NUI_ST_STATS) \
    X("field.status.slot", UI_T_LIST, 0, 3, "The partner's three Digimon slots", K_ROWS, 0, 0, 3) \
    X("field.status.slot[].name", UI_T_STR, 0, 0, "The Digimon's name", K_STR, O(slot), SZ(slot[0]), 3) \
    X("field.status.slot[].level", UI_T_NUM, -1, 99, "Its level; -1 none", K_NUM, O(slot_level), sizeof(int), 3) \
    X("field.status.slot[].on", UI_T_NUM, 0, 1, "1: the slot holds a Digimon", K_NUM, O(slot_on), sizeof(int), 3) \
    X("field.status.slot[].active", UI_T_NUM, 0, 1, "1: the partner starts battles as it", K_NUM, O(slot_active), sizeof(int), 3) \
    X("field.status.option", UI_T_LIST, 0, 2, "The choice's rows (Digivolution, Equipment) or the question's (battle digivolution on or off, the explanation)", K_ROWS, 0, 0, 2) \
    X("field.status.option[].label", UI_T_STR, 0, 0, "The row's text", K_STR, O(option), SZ(option[0]), 2) \
    X("field.status.tech", UI_T_LIST, 0, 6, "The shown Digimon's six technique rows (a gap is a row that is off)", K_ROWS, 0, 0, 6) \
    X("field.status.tech[].label", UI_T_STR, 0, 0, "The technique's name", K_STR, O(tech), SZ(tech[0]), 6) \
    X("field.status.tech[].icon", UI_T_NUM, 0, 99, "Its icon (a frame of the menu sprites, disc:menu/55-61)", K_NUM, O(tech_icon), sizeof(int), 6) \
    X("field.status.tech[].kind", UI_T_NUM, 0, 2, "0 plain, 1 the Digimon's own (yellow), 2 one passed on (green)", K_NUM, O(tech_kind), sizeof(int), 6) \
    X("field.status.tech[].on", UI_T_NUM, 0, 1, "1: the row holds a technique", K_NUM, O(tech_on), sizeof(int), 6) \
    X("field.status.eq", UI_T_LIST, 0, 6, "The partner's six equipment slots: head, body, right hand, left hand, two accessories", K_ROWS, 0, 0, 6) \
    X("field.status.eq[].label", UI_T_STR, 0, 0, "What it holds, or the slot's name when empty", K_STR, O(eq), SZ(eq[0]), 6) \
    X("field.status.eq[].icon", UI_T_NUM, 0, 99, "Its category's icon (a frame of the menu sprites, disc:menu/72-99); 0 empty", K_NUM, O(eq_icon), sizeof(int), 6) \
    X("field.status.eq[].empty", UI_T_NUM, 0, 1, "1: nothing in it (the label is the slot's name)", K_NUM, O(eq_empty), sizeof(int), 6) \
    X("field.status.eq[].grey", UI_T_NUM, 0, 1, "1: the hand holds a two-handed weapon (the left hand's row)", K_NUM, O(eq_grey), sizeof(int), 6) \
    X("field.status.item", UI_T_LIST, 0, 8, "Equipment items: the rows shown (up to eight, the row that takes the item off first)", K_ITEMS, 0, 0, 8) \
    X("field.status.item[].label", UI_T_STR, 0, 0, "The item's name, or the game's word 'none' on the row that takes the item off", K_STR, O(item), SZ(item[0]), 8) \
    X("field.status.item[].icon", UI_T_NUM, 0, 99, "Its category's icon (disc:menu/72-99); 0 none", K_NUM, O(item_icon), sizeof(int), 8) \
    X("field.status.item[].qty", UI_T_NUM, 0, 99, "How many the player has", K_NUM, O(item_qty), sizeof(int), 8) \
    X("field.status.item[].ok", UI_T_NUM, 0, 1, "0: the partner can't equip it (grey)", K_NUM, O(item_ok), sizeof(int), 8) \
    X("field.status.item[].none", UI_T_NUM, 0, 1, "1: the row that takes the equipment off", K_NUM, O(item_none), sizeof(int), 8)

#define DEF(name, type, lo, hi, desc, kind, off, stride, rows) {name, type, lo, hi, desc},
#define META(name, type, lo, hi, desc, kind, off, stride, rows) {kind, off, stride, rows},
static const UiBindingDef DEFS[] = {BINDINGS(DEF)};
static const struct {
    int kind;
    size_t off, stride;
    int rows;
} META[] = {BINDINGS(META)};

static int get(int id, const int idx[2], UiValue *o) {
    const char *base = (const char *)&s_st;
    int rows = META[id].rows ? META[id].rows : 1, r = idx[0] < 0 ? 0 : idx[0] >= rows ? rows - 1 : idx[0];

    o->type = DEFS[id].type == UI_T_STR ? UI_T_STR : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM: o->num = *(const int *)(base + META[id].off + (size_t)r * META[id].stride); return 1;
    case K_STR: o->str = base + META[id].off + (size_t)r * META[id].stride; return 1;
    case K_ROWS: o->num = META[id].rows; return 1;
    case K_ITEMS: o->num = s_st.item_count; return 1;
    case K_ONE: o->num = 1; return 1;
    case K_HLINES: o->num = s_st.help[1][0] ? 2 : s_st.help[0][0] ? 1 : 0; return 1;
    case K_SPECIES: o->num = s_species; return 1;
    case K_ELEMENT: o->num = s_element; return 1;
    case K_ATTRIBUTE: o->num = s_attribute; return 1;
    case K_HEALTH: o->num = s_health; return 1;
    case K_SHOWN: o->num = s_st.dir[r] != 0 ? s_st.after[r] : s_st.stat[r]; return 1;
    }
    return 0;
}

static void update(void) {
    int fresh = SDL_GetTicks() - s_at < SHOW_MS;

    ui_game_show("field_status", fresh && s_st.mode == 1);
    ui_game_show("field_digivolve", fresh && s_st.mode == 2);
    ui_game_show("field_equip", fresh && s_st.mode == 3);
}

const UiAdapter UI_FIELD_STATUS = {"field_status", DEFS, (int)SDL_arraysize(DEFS), get, update};
