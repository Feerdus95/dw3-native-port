/* UI theme adapter: the card battle (theme screen "cards_duel"). The patched CARDGAME_updateScreen (patches/src/cardgame/card_battle/screen.c)
   pushes a NativeUiDuel every frame (include/native_ui_cards_duel.h) while the theme has the screen; the panels.c, message_window.c and
   windows.c patches skip the game's own drawing of the panels and windows. Texts come as the game's bytes and are decoded here.
   Bindings: docs/ui-cards-duel.md. */
#include <SDL3/SDL.h>
#include <stddef.h>
#include "ui_game.h"
#include "ui_int.h"
#include "ui_cards.h"
#include "../include/native_ui.h"
#include "../include/native_ui_cards_duel.h"

#define SHOW_MS 80 /* the screen outlives its last push by this */
#define PAD_BIT_START 3
#define PAD_BIT_TRIANGLE 12
#define PAD_BIT_CROSS 14
#define NATIVE_PACKS_BACK_TEXT 247
#define NATIVE_PACKS_ACCEPT_TEXT 502
#define NATIVE_PACKS_MENU_TEXT 563 /* "Menu", in native_packs_text */

typedef struct {
    int shown, ap, hp, deck, hand, trash, wins, pass;
    int points[5], blink[10];
} Side;

static struct {
    Side sd[2];
    char wide[100];
    char ap_label[16], hp_label[16], pass_label[16], me_name[24], foe_name[24], tag[48];
    int tag_on, msg_y, hint_on, q_x, q_kind, slot_hl[12];
    int top, rows, warn1, tag2, choice, grey1, place;
    char line[3][100], option[2][80];
    char header[48], hint[100], name[48], level[32], text[2][100];
    int count_on, count, color, stats, ap, hp;
    int menu, menu_row, menu_rows;
    char menu_label[5][32];
    int bar_on;
    char bar[140], bar_tail[32]; /* the button bar: what goes before Start's picture and after it */
    char accept_word[24], back_word[24], q_word[24]; /* beside their buttons' pictures: the menu's, and a question's in the bar */
} s;
static int s_menu_listen;
int g_card_menu_hidden;
static Uint64 s_at;

const void *native_packs_text(int language);

/* One of the port's own texts (tools/packs_text), by language */
static void own_text(int language, int index, char *out, int cap) {
    const unsigned char *own = (const unsigned char *)native_packs_text(language);

    native_ui_text(own + ((const uint32_t *)own)[1 + index], out, cap);
}

/* Line k of a text of the game (lines end at its code 02 01), as UTF-8; empty when it has fewer */
static void line_of(const unsigned char *raw, int k, char *out, int cap) {
    out[0] = 0;
    while (raw != NULL && *raw != 0 && k > 0) {
        if (raw[0] == 2 && raw[1] == 1) k--;
        raw += (raw[0] == 1 || raw[0] == 2) && raw[1] != 0 ? 2 : 1; /* a code of two bytes */
    }
    if (raw != NULL && k == 0) native_ui_utf8(raw, out, cap);
}

/* Appends a text's lines to the message's, up to three */
static void add_lines(const unsigned char *raw) {
    int k;

    for (k = 0; raw != NULL && s.rows < 3; k++) {
        line_of(raw, k, s.line[s.rows], sizeof s.line[0]);
        if (s.line[s.rows][0] == 0) break;
        s.rows++;
    }
}

void native_card_menu_listen(void) { s_menu_listen = 1; }

void native_ui_cards_duel(const NativeUiDuel *d) {
    char a[48], b[48];
    int i, banner = d->banner == 1 && d->banner_id == 0x41 ? 0 : d->banner; /* "Choose a folder" is the folder screen's title (cards_deck_folders) */

    s_at = ui_ticks();
    for (i = 0; i < 2; i++) {
        const NativeUiDuelSide *p = &d->side[i];

        s.sd[i].shown = p->shown, s.sd[i].ap = p->ap, s.sd[i].hp = p->hp, s.sd[i].deck = p->deck, s.sd[i].hand = p->hand;
        s.sd[i].trash = p->trash, s.sd[i].wins = SDL_clamp(p->wins, 0, 2), s.sd[i].pass = p->pass;
        SDL_memcpy(s.sd[i].points, p->points, sizeof p->points), SDL_memcpy(s.sd[i].blink, p->blink, sizeof p->blink);
    }
    line_of(d->ap_hp, 0, s.ap_label, sizeof s.ap_label), line_of(d->ap_hp, 1, s.hp_label, sizeof s.hp_label);
    own_text(d->lang, 255, s.pass_label, sizeof s.pass_label); /* the game's own "Ps." is too short to read */
    own_text(d->lang, 254, s.me_name, sizeof s.me_name), own_text(d->lang, 253, s.foe_name, sizeof s.foe_name);
    SDL_memcpy(s.slot_hl, d->slot_hl, sizeof s.slot_hl);
    s.msg_y = !d->msg ? d->banner_y : d->place == 0 ? 138 : d->place == 2 ? 50 : 96; /* the game's message window places; a phase's title (window 5) is where the game puts it (66 or 110) (CARDGAME_messageWindowPositions) */
    s.tag_on = d->tag == NULL ? 0 : d->tag_foe ? 1 : 2;
    line_of(d->tag, 0, s.tag, sizeof s.tag);
    s.place = d->place, s.choice = d->choice, s.grey1 = d->prompt == 3;
    s.rows = s.warn1 = s.tag2 = s.top = 0;
    SDL_memset(s.line, 0, sizeof s.line), SDL_memset(s.option, 0, sizeof s.option);
    if (d->msg && d->prompt != 0) { /* a question: its title and two answers */
        s.top = 2;
        add_lines(d->text);
        s.rows = SDL_min(s.rows, 1);
        line_of(d->options, 0, s.option[0], sizeof s.option[0]);
        if (d->option2 != NULL) line_of(d->option2, 0, s.option[1], sizeof s.option[1]);
        else line_of(d->options, 1, s.option[1], sizeof s.option[1]);
    } else if (d->msg || banner == 1) {
        if (banner == 1) { /* a phase's title over its message */
            add_lines(d->banner_text);
            s.rows = SDL_min(s.rows, 1);
            s.warn1 = d->banner_id == 0x1F;
        }
        s.tag2 = banner == 1 || d->kind != 0;
        if (d->msg && d->kind == 1) { /* the score: its words with the wins */
            add_lines(d->text);
            line_of(d->text2, 0, a, sizeof a), line_of(d->text2, 1, b, sizeof b);
            if (s.rows < 3) SDL_snprintf(s.line[s.rows++], sizeof s.line[0], "%s %d    %s %d", a, d->num[0], b, d->num[1]);
        } else if (d->msg && d->kind == 3) { /* the challenger: level and name */
            line_of(d->text, 0, a, sizeof a), line_of(d->text2, 0, b, sizeof b);
            if (s.rows < 3) SDL_snprintf(s.line[s.rows++], sizeof s.line[0], "%s %d  %s", a, d->num[0], b);
        } else if (d->msg) {
            add_lines(d->text);
            add_lines(d->text2); /* the prize's item */
        }
        s.top = s.rows == 0 ? 0 : 1;
    } else if (d->info && !d->menu) s.top = 3; /* the menu opens over the card's windows: they give it their place */
    s.wide[0] = 0; /* the widest of the message's or question's lines, for a window that fits its text */
    for (i = 0; i < 3; i++) if (ui_game_text_width(s.line[i]) > ui_game_text_width(s.wide)) SDL_strlcpy(s.wide, s.line[i], sizeof s.wide);
    for (i = 0; i < 2; i++) if (ui_game_text_width(s.option[i]) + 14 > ui_game_text_width(s.wide)) SDL_strlcpy(s.wide, s.option[i], sizeof s.wide);
    s.header[0] = s.hint[0] = s.name[0] = s.level[0] = s.text[0][0] = s.text[1][0] = 0;
    if (d->info) {
        line_of(d->header, 0, s.header, sizeof s.header), line_of(d->name, 0, s.name, sizeof s.name), line_of(d->level, 0, s.level, sizeof s.level);
        if (banner == 2) line_of(d->banner_text, 0, s.hint, sizeof s.hint);
        s.count_on = d->count_on, s.count = d->count, s.color = SDL_clamp(d->color, 0, 5);
        s.stats = d->stats, s.ap = d->ap, s.hp = d->hp;
        line_of(d->effect, 0, s.text[0], sizeof s.text[0]), line_of(d->effect, 1, s.text[1], sizeof s.text[1]);
    }
    s.hint_on = s.hint[0] != 0;
    { /* a question's window fits its widest row (an answer has the cursor before it): its left edge for the rows and the cursor */
        float w = ui_game_text_width(s.line[0]), o0 = ui_game_text_width(s.option[0]) + 14, o1 = ui_game_text_width(s.option[1]) + 14;

        s.q_kind = o0 > w || o1 > w;
        w = SDL_max(w, SDL_max(o0, o1));
        s.q_x = (int)(213 - (w + 24) / 2 + 12 + 0.5f); /* the window is w + 24 wide, centred on the 426-unit view */
    }
    { /* one bar for the buttons: the hand's hint, then the battle menu's while the game reads it (it says so every frame it does) */
        int menu = s_menu_listen && !d->menu;
        char word[24];

        s_menu_listen = 0;
        own_text(d->lang, NATIVE_PACKS_MENU_TEXT, word, sizeof word);
        SDL_snprintf(s.bar, sizeof s.bar, "%s%s%s", s.hint, menu && s.hint[0] != 0 ? "  " : "",
                     menu && ui_prompt_tex(PAD_BIT_START) == NULL ? "Start" : "");
        SDL_snprintf(s.bar_tail, sizeof s.bar_tail, "%s%s", menu ? " " : "", menu ? word : "");
        s.bar_on = !d->menu && (menu || s.hint[0] != 0 || s.top == 2);
        own_text(d->lang, NATIVE_PACKS_BACK_TEXT, word, sizeof word);
        SDL_snprintf(s.back_word, sizeof s.back_word, " %s", word);
        own_text(d->lang, NATIVE_PACKS_ACCEPT_TEXT, word, sizeof word);
        SDL_snprintf(s.accept_word, sizeof s.accept_word, " %s", word);
        SDL_snprintf(s.q_word, sizeof s.q_word, "%s%s", s.top == 2 ? s.accept_word : "", s.top == 2 && menu ? "   " : "");
    }
    s.menu = d->menu, s.menu_rows = 0;
    if (d->menu_row != 3) s.menu_row = d->menu_row > 3 ? 3 : d->menu_row; /* 3 is Cancel, left out (Triangle closes the menu) */
    for (i = 0; i < 4; i++) {
        line_of(d->menu_text, i < 3 ? i : 4, s.menu_label[i], sizeof s.menu_label[0]);
        if (s.menu_label[i][0] != 0) s.menu_rows = i + 1;
    }
}

enum { K_NUM, K_STR, K_ROWS, K_START, K_ACCEPT, K_BACK, K_Q };

#define O(f) offsetof(__typeof__(s), f)
/* name, type, min, max, what it is, how it is read, offset, stride, rows */
#define BINDINGS(X) \
    X("cardgame.me.shown", UI_T_NUM, 0, 1, "1: the player's (bottom) panel is in, or sliding in", K_NUM, O(sd[0].shown), 0, 0) \
    X("cardgame.me.ap", UI_T_NUM, 0, 999, "Its AP total", K_NUM, O(sd[0].ap), 0, 0) \
    X("cardgame.me.hp", UI_T_NUM, -999, 999, "Its HP total", K_NUM, O(sd[0].hp), 0, 0) \
    X("cardgame.me.deck", UI_T_NUM, 0, 99, "Cards in its deck", K_NUM, O(sd[0].deck), 0, 0) \
    X("cardgame.me.hand", UI_T_NUM, 0, 99, "Cards in its hand", K_NUM, O(sd[0].hand), 0, 0) \
    X("cardgame.me.trash", UI_T_NUM, 0, 99, "Cards in its trash", K_NUM, O(sd[0].trash), 0, 0) \
    X("cardgame.me.wins", UI_T_NUM, 0, 2, "Rounds it has won", K_NUM, O(sd[0].wins), 0, 0) \
    X("cardgame.me.pass", UI_T_NUM, 0, 1, "1: its Pass sign is up", K_NUM, O(sd[0].pass), 0, 0) \
    X("cardgame.me.points[]", UI_T_NUM, 0, 99, "Its points by colour: 0 white, 1 blue, 2 green, 3 red, 4 black", K_NUM, O(sd[0].points), sizeof(int), 5) \
    X("cardgame.me.blink[]", UI_T_NUM, 0, 1, "1: a part blinks (0-4 the colours, 5 trash, 6 deck, 7 hand, 8 AP, 9 HP)", K_NUM, O(sd[0].blink), sizeof(int), 10) \
    X("cardgame.foe.shown", UI_T_NUM, 0, 1, "1: the opponent's (top) panel is in, or sliding in", K_NUM, O(sd[1].shown), 0, 0) \
    X("cardgame.foe.ap", UI_T_NUM, 0, 999, "Its AP total", K_NUM, O(sd[1].ap), 0, 0) \
    X("cardgame.foe.hp", UI_T_NUM, -999, 999, "Its HP total", K_NUM, O(sd[1].hp), 0, 0) \
    X("cardgame.foe.deck", UI_T_NUM, 0, 99, "Cards in its deck", K_NUM, O(sd[1].deck), 0, 0) \
    X("cardgame.foe.hand", UI_T_NUM, 0, 99, "Cards in its hand", K_NUM, O(sd[1].hand), 0, 0) \
    X("cardgame.foe.trash", UI_T_NUM, 0, 99, "Cards in its trash", K_NUM, O(sd[1].trash), 0, 0) \
    X("cardgame.foe.wins", UI_T_NUM, 0, 2, "Rounds it has won", K_NUM, O(sd[1].wins), 0, 0) \
    X("cardgame.foe.pass", UI_T_NUM, 0, 1, "1: its Pass sign is up", K_NUM, O(sd[1].pass), 0, 0) \
    X("cardgame.foe.points[]", UI_T_NUM, 0, 99, "Its points by colour: 0 white, 1 blue, 2 green, 3 red, 4 black", K_NUM, O(sd[1].points), sizeof(int), 5) \
    X("cardgame.foe.blink[]", UI_T_NUM, 0, 1, "1: a part blinks (0-4 the colours, 5 trash, 6 deck, 7 hand, 8 AP, 9 HP)", K_NUM, O(sd[1].blink), sizeof(int), 10) \
    X("cardgame.ap_label", UI_T_STR, 0, 0, "The game's word for AP", K_STR, O(ap_label), 0, 0) \
    X("cardgame.hp_label", UI_T_STR, 0, 0, "The game's word for HP", K_STR, O(hp_label), 0, 0) \
    X("cardgame.pass_label", UI_T_STR, 0, 0, "The word for Pass (the port's text 255)", K_STR, O(pass_label), 0, 0) \
    X("cardgame.me.name", UI_T_STR, 0, 0, "The player's block title (the port's text 254)", K_STR, O(me_name), 0, 0) \
    X("cardgame.foe.name", UI_T_STR, 0, 0, "The opponent's block title (the port's text 253)", K_STR, O(foe_name), 0, 0) \
    X("cardgame.slot_hl[]", UI_T_NUM, 0, 7, "A slot's card highlight: 0 none, bit 0 the cursor, 1 picked, 2 glowing (0-5 the player's, 6-11 the opponent's)", K_NUM, O(slot_hl), sizeof(int), 12) \
    X("cardgame.msg_y", UI_T_NUM, 0, 240, "Where the game puts its message window (its top edge, in the 240 rows)", K_NUM, O(msg_y), 0, 0) \
    X("cardgame.wide", UI_T_STR, 0, 0, "The longest line of the message or question, to size its window", K_STR, O(wide), 0, 0) \
    X("cardgame.hint_on", UI_T_NUM, 0, 1, "1: the hand has a button hint", K_NUM, O(hint_on), 0, 0) \
    X("cardgame.q_x", UI_T_NUM, 0, 426, "A question: where its rows start (left edge of its content)", K_NUM, O(q_x), 0, 0) \
    X("cardgame.q_kind", UI_T_NUM, 0, 1, "A question: 1 when an answer, not its title, is the widest row", K_NUM, O(q_kind), 0, 0) \
    X("cardgame.tag_on", UI_T_NUM, 0, 2, "The name of the card being played: 0 none, 1 the opponent's (top), 2 the player's", K_NUM, O(tag_on), 0, 0) \
    X("cardgame.tag", UI_T_STR, 0, 0, "That card's name", K_STR, O(tag), 0, 0) \
    X("cardgame.top", UI_T_NUM, 0, 3, "The top window: 0 none (the opponent's panel), 1 a message, 2 a question, 3 a card's info", K_NUM, O(top), 0, 0) \
    X("cardgame.rows", UI_T_NUM, 0, 3, "A message's lines", K_NUM, O(rows), 0, 0) \
    X("cardgame.line[]", UI_T_STR, 0, 0, "A message's line (a question: its title in line[0])", K_STR, O(line), sizeof(s.line[0]), 3) \
    X("cardgame.warn1", UI_T_NUM, 0, 1, "1: the first line is the challenge's title (yellow)", K_NUM, O(warn1), 0, 0) \
    X("cardgame.tag2", UI_T_NUM, 0, 1, "1: the lines after the first are details (a title's text, the score, a prize, the challenger)", K_NUM, O(tag2), 0, 0) \
    X("cardgame.option[]", UI_T_STR, 0, 0, "A question's two answers", K_STR, O(option), sizeof(s.option[0]), 2) \
    X("cardgame.choice", UI_T_NUM, 0, 1, "The answer the cursor is on", K_NUM, O(choice), 0, 0) \
    X("cardgame.grey1", UI_T_NUM, 0, 1, "1: the first answer can't be chosen (no playable cards)", K_NUM, O(grey1), 0, 0) \
    X("cardgame.place", UI_T_NUM, 0, 3, "Where the game puts its message window (L1/R1 move a question between 0 and 2)", K_NUM, O(place), 0, 0) \
    X("cardgame.header", UI_T_STR, 0, 0, "The card info's title (Your Hand...); empty none", K_STR, O(header), 0, 0) \
    X("cardgame.hint", UI_T_STR, 0, 0, "The hand's button hint (prompts as icons); empty none", K_STR, O(hint), 0, 0) \
    X("cardgame.name", UI_T_STR, 0, 0, "The card's name", K_STR, O(name), 0, 0) \
    X("cardgame.level", UI_T_STR, 0, 0, "Its level's word; empty none", K_STR, O(level), 0, 0) \
    X("cardgame.count_on", UI_T_NUM, 0, 1, "1: its points and colour are shown", K_NUM, O(count_on), 0, 0) \
    X("cardgame.count", UI_T_NUM, 0, 15, "Its points", K_NUM, O(count), 0, 0) \
    X("cardgame.color", UI_T_NUM, 0, 5, "Its colour: 0 white, 1 blue, 2 green, 3 red, 4 black, 5 brown", K_NUM, O(color), 0, 0) \
    X("cardgame.stats", UI_T_NUM, 0, 2, "0 nothing, 1 AP and HP, 2 a text (an effect, No cards.)", K_NUM, O(stats), 0, 0) \
    X("cardgame.ap", UI_T_NUM, 0, 999, "Its AP", K_NUM, O(ap), 0, 0) \
    X("cardgame.hp", UI_T_NUM, 0, 999, "Its HP", K_NUM, O(hp), 0, 0) \
    X("cardgame.text[]", UI_T_STR, 0, 0, "Its effect, two lines", K_STR, O(text), sizeof(s.text[0]), 2) \
    X("cardgame.menu", UI_T_NUM, 0, 1, "1: the battle menu is up", K_NUM, O(menu), 0, 0) \
    X("cardgame.menu_row", UI_T_NUM, 0, 4, "The menu row the cursor is on", K_NUM, O(menu_row), 0, 0) \
    X("cardgame.menu_item", UI_T_LIST, 0, 5, "The menu's rows", K_ROWS, 0, 0, 0) \
    X("cardgame.menu_item[].label", UI_T_STR, 0, 0, "A row: Hand, Field, Trash, Surrender", K_STR, O(menu_label), sizeof(s.menu_label[0]), 5) \
    X("cardgame.bar_on", UI_T_NUM, 0, 1, "1: the button bar is up (the hand's hint, the battle menu's button)", K_NUM, O(bar_on), 0, 0) \
    X("cardgame.bar", UI_T_STR, 0, 0, "The bar up to Start's picture: the hand's hint, and Start's name when it has no picture", K_STR, O(bar), 0, 0) \
    X("cardgame.bar_tail", UI_T_STR, 0, 0, "The bar after Start's picture: the word for Menu; empty when the menu can't be opened", K_STR, O(bar_tail), 0, 0) \
    X("cardgame.accept_word", UI_T_STR, 0, 0, "The menu's accept button's word", K_STR, O(accept_word), 0, 0) \
    X("cardgame.accept_img", UI_T_IMG, 0, 0, "Cross's prompt as a picture", K_ACCEPT, 0, 0, 0) \
    X("cardgame.back_word", UI_T_STR, 0, 0, "The menu's close button's word", K_STR, O(back_word), 0, 0) \
    X("cardgame.back_img", UI_T_IMG, 0, 0, "Triangle's prompt as a picture", K_BACK, 0, 0, 0) \
    X("cardgame.q_word", UI_T_STR, 0, 0, "A question: the accept word at the bar's start; empty otherwise", K_STR, O(q_word), 0, 0) \
    X("cardgame.q_img", UI_T_IMG, 0, 0, "A question: Cross's picture; none otherwise", K_Q, 0, 0, 0) \
    X("cardgame.start_img", UI_T_IMG, 0, 0, "Start's prompt as a picture, the one of the rest of the menus", K_START, 0, 0, 0)

#define DEF(name, type, lo, hi, desc, kind, off, stride, rows) {name, type, lo, hi, desc},
#define META(name, type, lo, hi, desc, kind, off, stride, rows) {kind, off, stride, rows},
static const UiBindingDef DEFS[] = {BINDINGS(DEF)};
static const struct {
    int kind;
    size_t off, stride;
    int rows;
} META[] = {BINDINGS(META)};

static int get(int id, const int idx[2], UiValue *o) {
    const char *base = (const char *)&s;
    int rows = META[id].rows ? META[id].rows : 1, r = idx[0] < 0 ? 0 : idx[0] >= rows ? rows - 1 : idx[0];

    o->type = DEFS[id].type == UI_T_STR || DEFS[id].type == UI_T_IMG ? DEFS[id].type : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM: o->num = *(const int *)(base + META[id].off + (size_t)r * META[id].stride); return 1;
    case K_STR: o->str = base + META[id].off + (size_t)r * META[id].stride; return 1;
    case K_ROWS: o->num = s.menu_rows; return 1;
    case K_START: o->img = s.bar_tail[0] != 0 ? ui_prompt_tex(PAD_BIT_START) : NULL; return 1; /* never without its word */
    case K_ACCEPT: o->img = ui_prompt_tex(PAD_BIT_CROSS); return 1;
    case K_BACK: o->img = ui_prompt_tex(PAD_BIT_TRIANGLE); return 1;
    case K_Q: o->img = s.top == 2 ? ui_prompt_tex(PAD_BIT_CROSS) : NULL; return 1;
    }
    return 0;
}

static void update(void) {
    ui_game_show("cards_duel", ui_ticks() - s_at < SHOW_MS);
}

const UiAdapter UI_CARDS_DUEL = {"cards_duel", DEFS, (int)SDL_arraysize(DEFS), get, update};
