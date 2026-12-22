/* UI theme adapter: the field menu's screens (themes' "field_menu": the party's cards with a panel beside them, the title and help bands;
   "field_list": the item list; "field_inn": the inn). The patched screens (engine/menu/field_menu.c, inn.c and the menus/field_menu screens) push a NativeUiField every frame they
   are up (include/native_ui_field.h); a screen shows while the values keep coming, and the game's own text windows, sprites and
   cursors are not drawn. Bindings: docs/ui-field-menu.md. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_game.h"
#include "../include/native_ui.h"
#include "../include/native_ui_field.h"

#define SHOW_MS 80 /* a screen outlives its last push by this */
#define HIDE_MS 300 /* its data outlives the hide by this: the closing animation still draws it */

#define CLOSE_MS 240 /* a panel the game took away stays this long, closing */

static NativeUiField s_f, s_keep;
static char s_word[3][16]; /* the game's words for HP, MP and level, kept for the screens that follow the menu's (the status cards show them too) */
static Uint64 s_at[NUF_KINDS], s_hide_at, s_keep_at, s_close_at;
static const NativeUiField NONE;

/* the panel's own fields of a push, from another */
static void panel_from(NativeUiField *to, const NativeUiField *from) {
    to->panel = from->panel, to->nrows = from->nrows, to->row_sel = from->row_sel, to->row_locked = from->row_locked;
    memcpy(to->row_title, from->row_title, sizeof to->row_title);
    memcpy(to->row, from->row, sizeof to->row);
    memcpy(to->row_enabled, from->row_enabled, sizeof to->row_enabled);
    memcpy(to->row_cost, from->row_cost, sizeof to->row_cost);
    memcpy(to->row_icon, from->row_icon, sizeof to->row_icon);
    memcpy(to->chosen, from->chosen, sizeof to->chosen);
    to->chosen_icon = from->chosen_icon, to->equipped = from->equipped, to->owned = from->owned;
    memcpy(to->equipped_label, from->equipped_label, sizeof to->equipped_label);
    memcpy(to->owned_label, from->owned_label, sizeof to->owned_label);
    to->money = from->money, to->money_on = from->money_on;
    memcpy(to->money_label, from->money_label, sizeof to->money_label);
}

void native_ui_field(const NativeUiField *f) {
    Uint64 now = SDL_GetTicks();

    if (f->kind <= NUF_NONE || f->kind >= NUF_KINDS) return;
    s_f = *f;
    if (f->hp_label[0]) SDL_memcpy(s_word[0], f->hp_label, sizeof s_word[0]);
    if (f->mp_label[0]) SDL_memcpy(s_word[1], f->mp_label, sizeof s_word[1]);
    if (f->level_label[0]) SDL_memcpy(s_word[2], f->level_label, sizeof s_word[2]);
    if (f->kind != NUF_LIST) {
        if (f->panel != 0) {
            s_keep = *f, s_keep_at = now, s_close_at = 0;
        } else if (s_keep.panel != 0 && (s_close_at != 0 || now - s_keep_at <= SHOW_MS + 40)) { /* the game took the panel away: it closes, as a panel does */
            if (s_close_at == 0) s_close_at = now;
            if (now - s_close_at <= CLOSE_MS) panel_from(&s_f, &s_keep);
            else s_keep.panel = 0;
        }
    }
    s_at[f->kind] = now;
}

static int s_bg_scroll;
static Uint64 s_bg_at;

void native_ui_field_bg(int scroll) {
    s_bg_scroll = scroll;
    native_ui_log("status backdrop scroll %d", scroll);
    s_bg_at = SDL_GetTicks();
}

void native_ui_field_hide_windows(void) {
    s_hide_at = SDL_GetTicks();
}

int native_ui_field_windows_hidden(void) {
    return s_hide_at != 0 && SDL_GetTicks() - s_hide_at <= SHOW_MS;
}

/* The text of a window of up to two lines: the raw bytes are split at control code 02 01 (a code of two bytes: 01 nn an icon, 02 nn
   a code, 02 05 nn a text buffer put in), each part as UTF-8 */
void native_ui_field_lines(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *l1, char *l2, int cap) {
    unsigned char buf[2][192];
    int len[2] = {0, 0}, line = 0, n, k;

    l1[0] = l2[0] = 0;
    while (raw != NULL && *raw != 0) {
        unsigned char b = *raw;

        if (b == 2 && raw[1] == 1) { /* the line break */
            if (++line > 1) break;
            raw += 2;
            continue;
        }
        if (b == 2 && raw[1] == 3) break; /* the page's end */
        if (len[line] > (int)sizeof buf[0] - 8) break;
        n = (b == 1 || b == 2) ? (b == 2 && raw[1] == 5 ? 3 : 2) : 1;
        for (k = 0; k < n && raw[k] != 0; k++) buf[line][len[line]++] = raw[k];
        raw += k;
    }
    buf[0][len[0]] = 0, buf[1][len[1]] = 0;
    native_ui_text_sub(buf[0], sub, sublen, l1, cap);
    native_ui_text_sub(buf[1], sub, sublen, l2, cap);
}

/* the bindings, in the order of the enum */
enum {
    B_PANEL, B_HELP_LINES, B_SEL, B_FIRST, B_ARROW, B_TITLE, B_HELP1, B_HELP2, B_NOTE,
    B_CARD, B_CARD_ON, B_CARD_NAME, B_CARD_PARTNER, B_CARD_SPECIES, B_CARD_LEVEL, B_CARD_HP, B_CARD_MAX_HP, B_CARD_MP, B_CARD_MAX_MP,
    B_CARD_ELEMENT, B_CARD_ATTRIBUTE, B_CARD_HEALTH,
    B_ROW, B_ROW_LABEL, B_ROW_ENABLED, B_ROW_COST, B_ROW_ICON, B_ROW_SEL, B_ROW_LOCKED, B_ROW_TITLE,
    B_MONEY, B_MONEY_ON, B_MONEY_LABEL, B_HP_LABEL, B_MP_LABEL, B_LEVEL_LABEL,
    B_ITEM, B_ITEM_NAME, B_ITEM_ICON, B_ITEM_COUNT, B_ITEM_SEL, B_PAGE, B_PAGES, B_HAS_PREV, B_HAS_NEXT,
    B_CHOSEN, B_CHOSEN_ICON, B_EQUIPPED, B_OWNED, B_EQUIPPED_LABEL, B_OWNED_LABEL, B_ASK, B_TITLE_BAND, B_BG, B_BG_SCROLL, B_PANEL_CLOSING,
    B_PRICE, B_PRICE_LABEL, B_TOTAL
};

static const UiBindingDef DEFS[] = {
    {"field.panel", UI_T_NUM, 0, 4, "What stands beside the cards: 0 nothing, 1 rows (the field menu, the item lists, the quit question), 2 the techniques, 3 the item in use, 4 a two-way choice"},
    {"field.help_lines", UI_T_NUM, 0, 2, "The help band: 0 none, 1 one line, 2 two"},
    {"field.sel", UI_T_NUM, -1, 2, "The card the cursor is on, -1 none"},
    {"field.first", UI_T_NUM, -1, 2, "The order screen: the card picked first, -1 none"},
    {"field.arrow", UI_T_NUM, 0, 3, "The order screen's swap arrow: 0 none, 1 between cards 1 and 2, 2 between 2 and 3, 3 between 1 and 3"},
    {"field.title", UI_T_STR, 0, 0, "The title band, in the game's language"},
    {"field.help1", UI_T_STR, 0, 0, "The help band's first line (an item's description, the quit question's answers' help, a message)"},
    {"field.help2", UI_T_STR, 0, 0, "Its second line (the button hint, a weapon's kind)"},
    {"field.note", UI_T_STR, 0, 0, "Right of the second line: a technique's MP"},
    {"field.card", UI_T_LIST, 0, 3, "The party's cards (the count is the party's size)"},
    {"field.card[].on", UI_T_NUM, 0, 1, "1: the card's page is in"},
    {"field.card[].name", UI_T_STR, 0, 0, "The partner's name"},
    {"field.card[].partner", UI_T_NUM, 0, 7, "The partner (STSTATUS_partnerAnims order), for its picture: disc:status/portraits"},
    {"field.card[].species", UI_T_NUM, 0, 255, "The game's nameId of its Digimon, 0 unknown"},
    {"field.card[].level", UI_T_NUM, 0, 99, "Level"},
    {"field.card[].hp", UI_T_NUM, 0, 30000, "HP"},
    {"field.card[].max_hp", UI_T_NUM, 0, 30000, "Maximum HP"},
    {"field.card[].mp", UI_T_NUM, 0, 30000, "MP"},
    {"field.card[].max_mp", UI_T_NUM, 0, 30000, "Maximum MP"},
    {"field.card[].element_id", UI_T_NUM, 0, 10, "Element: 1 fire .. 10 nature (1..7 have the menu sprites' icons 50-56, 8..10 icons/elements_8-10.png); 0 unknown"},
    {"field.card[].attribute_id", UI_T_NUM, 0, 5, "Attribute: 1 vaccine, 2 data, 3 virus, 4 free, 5 variable; 0 unknown"},
    {"field.card[].health", UI_T_NUM, 0, 2, "0 well, 1 hurt, 2 down"},
    {"field.row", UI_T_LIST, 0, 10, "The panel's rows"},
    {"field.row[].label", UI_T_STR, 0, 0, "The row's text"},
    {"field.row[].enabled", UI_T_NUM, 0, 1, "0: greyed out"},
    {"field.row[].cost", UI_T_NUM, 0, 9999, "A technique's MP"},
    {"field.row[].icon", UI_T_NUM, 0, 99, "A technique's icon (a frame of the menu sprites, disc:menu/55-99); 0 none"},
    {"field.row_sel", UI_T_NUM, 0, 9, "The row the cursor is on"},
    {"field.row_locked", UI_T_NUM, 0, 1, "1: a pick was made, the cursor stops"},
    {"field.row_title", UI_T_STR, 0, 0, "The techniques' and the choice's heading"},
    {"field.money", UI_T_NUM, 0, 9999999, "The player's BIT"},
    {"field.money_on", UI_T_NUM, 0, 1, "1: the BIT panel is in"},
    {"field.money_label", UI_T_STR, 0, 0, "The game's word for BIT"},
    {"field.hp_label", UI_T_STR, 0, 0, "The game's word for HP"},
    {"field.mp_label", UI_T_STR, 0, 0, "The game's word for MP"},
    {"field.level_label", UI_T_STR, 0, 0, "The game's word for level"},
    {"field.item", UI_T_LIST, 0, 16, "The item list's page"},
    {"field.item[].name", UI_T_STR, 0, 0, "The item's name"},
    {"field.item[].icon", UI_T_NUM, 72, 99, "Its category's icon (a frame of the menu sprites)"},
    {"field.item[].count", UI_T_NUM, 0, 99, "How many the player has (not equipped)"},
    {"field.item_sel", UI_T_NUM, -1, 15, "The item the cursor is on, in the page's order (two columns of eight), -1 none"},
    {"field.page", UI_T_NUM, 1, 9, "The page shown, from 1"},
    {"field.pages", UI_T_NUM, 1, 9, "How many pages there are"},
    {"field.has_prev", UI_T_NUM, 0, 1, "1: there is a page before"},
    {"field.has_next", UI_T_NUM, 0, 1, "1: there is a page after"},
    {"field.chosen", UI_T_STR, 0, 0, "The item in use: its name"},
    {"field.chosen_icon", UI_T_NUM, 72, 99, "Its category's icon"},
    {"field.equipped", UI_T_NUM, 0, 99, "How many of the item under the cursor are equipped"},
    {"field.owned", UI_T_NUM, 0, 99, "How many the player has"},
    {"field.equipped_label", UI_T_STR, 0, 0, "The game's word for equipped"},
    {"field.owned_label", UI_T_STR, 0, 0, "The game's word for the item count"},
    {"field.ask", UI_T_NUM, 0, 1, "1: the list's band asks a question; its answers are field.row"},
    {"field.title_band", UI_T_NUM, 0, 2, "The title band: 0 no title, 1 a short one, 2 a long one (over 22 letters: the band widens)"},
    {"field.bg", UI_T_NUM, 0, 1, "1: the status mode's scrolling backdrop is up (after an option of the field menu; the menu's first opening, over the field, has none)"},
    {"field.bg_scroll", UI_T_NUM, 0, 95, "The backdrop's scroll in pixels, down and right, one every other frame (x_bind and y_bind of the tile)"},
    {"field.panel_closing", UI_T_NUM, 0, 1, "1: the game took the panel away and it is still shown for a moment: its closing animation runs (field.panel is the panel's)"},
    {"field.price", UI_T_NUM, 0, 99, "The inn: a night's price for each Digimon"},
    {"field.price_label", UI_T_STR, 0, 0, "Its words (Each Digimon)"},
    {"field.total", UI_T_NUM, 0, 297, "The price for the whole party"},
};

_Static_assert(SDL_arraysize(DEFS) == B_TOTAL + 1, "a binding per enum");

static int get(int id, const int idx[2], UiValue *o) {
    const NativeUiField *f = &s_f;
    int c = SDL_clamp(idx[0], 0, NUF_CARDS - 1), r = SDL_clamp(idx[0], 0, NUF_ROWS - 1), i = SDL_clamp(idx[0], 0, NUF_PAGE - 1);

    if (SDL_GetTicks() - s_at[f->kind] > SHOW_MS + HIDE_MS) f = &NONE;
    o->type = UI_T_NUM;
    switch (id) {
    case B_BG: o->num = SDL_GetTicks() - s_bg_at <= SHOW_MS + HIDE_MS; break;
    case B_BG_SCROLL: o->num = s_bg_scroll; break;
    case B_PANEL_CLOSING: o->num = f != &NONE && s_close_at != 0 && s_keep.panel != 0 && f->panel == s_keep.panel && f->kind != NUF_LIST; break;
    case B_PRICE: o->num = f->price; break;
    case B_PRICE_LABEL: o->type = UI_T_STR, o->str = f->price_label; break;
    case B_TOTAL: o->num = f->price * f->ncards; break;
    case B_PANEL: o->num = f->panel; break;
    case B_HELP_LINES: o->num = f->help_lines; break;
    case B_SEL: o->num = f->sel; break;
    case B_FIRST: o->num = f->first; break;
    case B_ARROW: o->num = f->arrow; break;
    case B_TITLE: o->type = UI_T_STR, o->str = f->title; break;
    case B_HELP1: o->type = UI_T_STR, o->str = f->help[0]; break;
    case B_HELP2: o->type = UI_T_STR, o->str = f->help[1]; break;
    case B_NOTE: o->type = UI_T_STR, o->str = f->note; break;
    case B_CARD: o->num = f->ncards; break;
    case B_CARD_ON: o->num = f->card[c].on; break;
    case B_CARD_NAME: o->type = UI_T_STR, o->str = f->card[c].name; break;
    case B_CARD_PARTNER: o->num = f->card[c].partner; break;
    case B_CARD_SPECIES: o->num = f->card[c].species; break;
    case B_CARD_LEVEL: o->num = f->card[c].level; break;
    case B_CARD_HP: o->num = f->card[c].hp; break;
    case B_CARD_MAX_HP: o->num = f->card[c].max_hp; break;
    case B_CARD_MP: o->num = f->card[c].mp; break;
    case B_CARD_MAX_MP: o->num = f->card[c].max_mp; break;
    case B_CARD_ELEMENT: o->num = f->card[c].element; break;
    case B_CARD_ATTRIBUTE: o->num = f->card[c].attribute; break;
    case B_CARD_HEALTH: o->num = f->card[c].health; break;
    case B_ROW: o->num = f->nrows; break;
    case B_ROW_LABEL: o->type = UI_T_STR, o->str = f->row[r]; break;
    case B_ROW_ENABLED: o->num = f->row_enabled[r]; break;
    case B_ROW_COST: o->num = f->row_cost[r]; break;
    case B_ROW_ICON: o->num = f->row_icon[r]; break;
    case B_ROW_SEL: o->num = f->row_sel; break;
    case B_ROW_LOCKED: o->num = f->row_locked; break;
    case B_ROW_TITLE: o->type = UI_T_STR, o->str = f->row_title; break;
    case B_MONEY: o->num = f->money; break;
    case B_MONEY_ON: o->num = f->money_on; break;
    case B_MONEY_LABEL: o->type = UI_T_STR, o->str = f->money_label; break;
    case B_HP_LABEL: o->type = UI_T_STR, o->str = f->hp_label[0] ? f->hp_label : s_word[0]; break;
    case B_MP_LABEL: o->type = UI_T_STR, o->str = f->mp_label[0] ? f->mp_label : s_word[1]; break;
    case B_LEVEL_LABEL: o->type = UI_T_STR, o->str = f->level_label[0] ? f->level_label : s_word[2]; break;
    case B_ITEM: o->num = f->nitems; break;
    case B_ITEM_NAME: o->type = UI_T_STR, o->str = f->item_name[i]; break;
    case B_ITEM_ICON: o->num = f->item_icon[i]; break;
    case B_ITEM_COUNT: o->num = f->item_count[i]; break;
    case B_ITEM_SEL: o->num = f->item_sel; break;
    case B_PAGE: o->num = f->page; break;
    case B_PAGES: o->num = f->pages; break;
    case B_HAS_PREV: o->num = f->has_prev; break;
    case B_HAS_NEXT: o->num = f->has_next; break;
    case B_CHOSEN: o->type = UI_T_STR, o->str = f->chosen; break;
    case B_CHOSEN_ICON: o->num = f->chosen_icon; break;
    case B_EQUIPPED: o->num = f->equipped; break;
    case B_OWNED: o->num = f->owned; break;
    case B_EQUIPPED_LABEL: o->type = UI_T_STR, o->str = f->equipped_label; break;
    case B_OWNED_LABEL: o->type = UI_T_STR, o->str = f->owned_label; break;
    case B_ASK: o->num = f->ask; break;
    case B_TITLE_BAND: {
        int n = 0;

        for (const char *p = f->title; *p != 0; p++) n += (*p & 0xC0) != 0x80; /* the letters, not the bytes */
        o->num = n == 0 ? 0 : n > 22 ? 2 : 1;
        break;
    }
    default: return 0;
    }
    return 1;
}

static void update(void) {
    Uint64 now = SDL_GetTicks();

    int menu = now - s_at[NUF_MENU] < SHOW_MS, list = now - s_at[NUF_LIST] < SHOW_MS;

    ui_game_show("field_menu", menu);
    ui_game_show("field_list", list);
    ui_game_show("field_inn", now - s_at[NUF_INN] < SHOW_MS);
    if (list && !menu) ui_game_cut("field_menu"); /* the list takes the menu's place: no closing animation in between */
    if (menu && !list) ui_game_cut("field_list");
}

const UiAdapter UI_FIELD_MENU = {"field_menu", DEFS, (int)SDL_arraysize(DEFS), get, update};
