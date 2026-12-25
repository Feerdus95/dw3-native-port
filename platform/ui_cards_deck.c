/* UI theme adapter: the card folders, the deck editor, the name entry and the album (theme screens "cards_deck_folders", "cards_deck_editor",
   "cards_deck_name", "cards_deck_album"; the duel's choice of a folder is the first one again). The patched card sources (deck_editor/screen.c,
   editor.c, name_entry.c, album/album.c, card_battle/deck_choice.c) push a NativeUiDeck every frame one of them is up
   (include/native_ui_cards_deck.h); its screen shows while the pushes keep coming. Bindings: docs/ui-cards-deck.md. */
#include <SDL3/SDL.h>
#include <stddef.h>
#include <string.h>
#include "ui_game.h"
#include "ui_int.h"
#include "ui_cards.h"
#include "platform.h"
#include "../include/native_ui_cards_deck.h"

#define SHOW_MS 80 /* a screen outlives its last push by this */

static NativeUiDeck s_d;
static Uint64 s_at;

void native_ui_deck(const NativeUiDeck *d) {
    s_d = *d;
    s_at = ui_ticks();
}

/* L1 (bit 10) / R1 (11) as the keys or pad in use name them, in plain letters: the game's full-width ones (82 60+ A..Z, 82 4F+ 0..9) decoded */
static void shoulder(int bit, char *out, int cap) {
    char raw[16];
    int i, o = 0;

    controls_shoulder_text(bit, raw, sizeof raw);
    for (i = 0; raw[i] != 0 && raw[i + 1] != 0 && o < cap - 1; i += 2) {
        unsigned char c = (unsigned char)raw[i + 1];

        out[o++] = c >= 0x60 ? (char)('A' + c - 0x60) : (char)('0' + c - 0x4F);
    }
    out[o] = 0;
}

/* "R1: Explain card" -> ": Explain card": the key's name is shown as its prompt before the rest. Every language starts these hints with
   the two letters (the shop texts 28 and 29) */
static const char *without_key(const char *s) {
    static char out[48];
    const char *p = s;

    while (*p == ' ') p++;
    if ((p[0] == 'L' || p[0] == 'R') && (p[1] == '1' || p[1] == '2')) p += 2;
    while (*p == ' ') p++;
    SDL_strlcpy(out, p, sizeof out);
    return out;
}

enum { K_NUM, K_NUM2, K_STR, K_LIST, K_IMG, K_HAS_IMG, K_SHOULDER, K_NOKEY, K_HAS_UP, K_HAS_DOWN, K_SCROLLS, K_CARD, K_ROW_CARD, K_SET, K_SHEET, K_CELL, K_GRID_SHEET, K_TILE_SHEET, K_FX, K_PIP };
enum { FX_CARD, FX_TILE, FX_BIG, FX_BADGE, FX_FLASH, FX_RAYS, FX_CHIP, FX_NEXT }; /* K_FX's (the offset's place) */
enum { C_COLOR, C_KIND, C_POINTS, C_AP, C_HP, C_STATS }; /* K_CARD / K_ROW_CARD: what of the card (the offset's place) */

/* The five Digimon cards that show their effect where the others show AP and HP (STCRDDEK_showEditorWindows) */
static int stats_shown(int id, const UiCardInfo *c) {
    return c->kind == 0 && id != 0x45 && id != 0x70 && id != 0x9B && id != 0xC6 && id != 0xF1;
}

static int card_value(int id, int what) {
    UiCardInfo c;

    if (!ui_card_info(id, &c)) return 0;
    switch (what) {
    case C_COLOR: return c.color;
    case C_KIND: return c.kind;
    case C_POINTS: return c.points;
    case C_AP: return c.ap;
    case C_HP: return c.hp;
    default: return stats_shown(id, &c);
    }
}

#define O(f) offsetof(NativeUiDeck, f)
#define SZ(f) sizeof(s_d.f[0])
/* name, type, min, max, what it is, how it is read, offset, stride, rows, stride of the second index */
#define BINDINGS(X) \
    X("deck.bg", UI_T_NUM, 0, 1, "1: the overlay's scrolling backdrop is drawn (the editor and the album; not in the duel)", K_NUM, O(bg), 0, 0, 0) \
    X("deck.bg_scroll", UI_T_NUM, 0, 95, "The backdrop's scroll, both ways", K_NUM, O(bg_scroll), 0, 0, 0) \
    X("deck.lang", UI_T_NUM, 0, 7, "The game's language (LANGUAGE): the frame of the keyboard's word keys", K_NUM, O(lang), 0, 0, 0) \
    X("deck.title", UI_T_STR, 0, 0, "The title band", K_STR, O(title), 0, 0, 0) \
    X("deck.title_on", UI_T_NUM, 0, 1, "1: the title band is open", K_NUM, O(title_on), 0, 0, 0) \
    X("deck.hint", UI_T_STR, 0, 0, "The help beside the title (back)", K_STR, O(hint), 0, 0, 0) \
    X("deck.battle", UI_T_NUM, 0, 1, "1: the duel's choice of a folder (no backdrop, no options)", K_NUM, O(battle), 0, 0, 0) \
    X("deck.folder", UI_T_LIST, 0, NUD_FOLDERS, "The three folders", K_LIST, 0, 0, 0, 0) \
    X("deck.folder[].name", UI_T_STR, 0, 0, "A folder's name", K_STR, O(folder), SZ(folder), NUD_FOLDERS, 0) \
    X("deck.folder[].count[]", UI_T_NUM, 0, 40, "How many of its cards are of a colour, 0 white .. 5 brown", K_NUM2, O(folder_count), SZ(folder_count), NUD_FOLDERS, sizeof(int)) \
    X("deck.folder[].open", UI_T_NUM, 0, 1, "1: its row is open", K_NUM, O(folder_open), sizeof(int), NUD_FOLDERS, 0) \
    X("deck.sel", UI_T_NUM, -1, 2, "The folder under the cursor, -1 none", K_NUM, O(sel), 0, 0, 0) \
    X("deck.chosen", UI_T_NUM, -1, 2, "The folder picked, -1 none", K_NUM, O(chosen), 0, 0, 0) \
    X("deck.options", UI_T_NUM, 0, 1, "1: the options (edit, rename) are up in place of the title", K_NUM, O(options), 0, 0, 0) \
    X("deck.option[]", UI_T_STR, 0, 0, "An option, 0 edit 1 rename", K_STR, O(option), SZ(option), 2, 0) \
    X("deck.option_sel", UI_T_NUM, 0, 1, "The option under the cursor", K_NUM, O(option_sel), 0, 0, 0) \
    X("deck.mode", UI_T_NUM, 0, 1, "The editor: 0 the deck's grid, 1 the list of the cards owned", K_NUM, O(mode), 0, 0, 0) \
    X("deck.open", UI_T_NUM, 0, 1, "1: the mode's panels are open", K_NUM, O(open), 0, 0, 0) \
    X("deck.name", UI_T_STR, 0, 0, "The deck's name", K_STR, O(name), 0, 0, 0) \
    X("deck.count[]", UI_T_NUM, 0, 40, "Its cards of a colour, 0 white .. 5 brown", K_NUM, O(count), sizeof(int), NUD_COLORS, 0) \
    X("deck.card", UI_T_LIST, 0, NUD_DECK, "The deck's cards laid out so far (one a frame)", K_LIST, 0, 0, 0, 0) \
    X("deck.card[].id", UI_T_NUM, 1, 315, "A card of the deck", K_NUM, O(card), sizeof(int), NUD_DECK, 0) \
    X("deck.card[].at", UI_T_NUM, -1, 4, "Its sheet of \"disc:deck/grid/K\" (64 cards a sheet)", K_SHEET, O(card), sizeof(int), NUD_DECK, 0) \
    X("deck.card[].cell", UI_T_NUM, 0, 63, "Its cell in that sheet", K_CELL, O(card), sizeof(int), NUD_DECK, 0) \
    X("deck.card[].sheet", UI_T_NUM, -1, 4, "The same as at, -1 on the grid's corners (0, 8, 36: drawn apart, cut to the panel)", K_GRID_SHEET, 0, 0, NUD_DECK, 0) \
    X("deck.cell", UI_T_NUM, 0, 39, "The grid's card under the cursor (9 a row)", K_NUM, O(cell), 0, 0, 0) \
    X("deck.cursor", UI_T_NUM, 0, 1, "1: the grid's cursor is shown", K_NUM, O(cursor), 0, 0, 0) \
    X("deck.info", UI_T_NUM, 0, 1, "1: the card's info panel (R1) is open", K_NUM, O(info), 0, 0, 0) \
    X("deck.hint_info", UI_T_STR, 0, 0, "R1's help without the key (shown after the key's prompt)", K_NOKEY, O(hint_info), 0, 0, 0) \
    X("deck.hint_sort", UI_T_STR, 0, 0, "Circle's help: sort", K_STR, O(hint_sort), 0, 0, 0) \
    X("deck.hint_back", UI_T_STR, 0, 0, "Triangle's help: back", K_STR, O(hint_back), 0, 0, 0) \
    X("deck.has_card", UI_T_NUM, 0, 1, "1: the card bindings below are set", K_NUM, O(has_card), 0, 0, 0) \
    X("deck.card_id", UI_T_NUM, 1, 315, "The card the panels show (the grid's or the list's under the cursor, the album's)", K_NUM, O(card_id), 0, 0, 0) \
    X("deck.card_color", UI_T_NUM, 1, 6, "Its colour, 1 white .. 6 brown", K_CARD, C_COLOR, 0, 0, 0) \
    X("deck.card_kind", UI_T_NUM, 0, 2, "0 a Digimon card, 1 a program card (C), 2 the other kind (LC)", K_CARD, C_KIND, 0, 0, 0) \
    X("deck.card_points", UI_T_NUM, 0, 9, "The points it adds to its colour (Digimon cards)", K_CARD, C_POINTS, 0, 0, 0) \
    X("deck.card_ap", UI_T_NUM, 0, 99, "Its AP", K_CARD, C_AP, 0, 0, 0) \
    X("deck.card_hp", UI_T_NUM, 0, 99, "Its HP", K_CARD, C_HP, 0, 0, 0) \
    X("deck.card_stats", UI_T_NUM, 0, 1, "1: AP and HP are shown, 0: its effect", K_CARD, C_STATS, 0, 0, 0) \
    X("deck.card_name", UI_T_STR, 0, 0, "Its name", K_STR, O(card_name), 0, 0, 0) \
    X("deck.card_effect1", UI_T_STR, 0, 0, "Its effect, first line", K_STR, O(card_effect[0]), 0, 0, 0) \
    X("deck.card_effect2", UI_T_STR, 0, 0, "Its effect, second line", K_STR, O(card_effect[1]), 0, 0, 0) \
    X("deck.ranks", UI_T_NUM, 0, 1, "1: card_rarities is on", K_NUM, O(ranks), 0, 0, 0) \
    X("deck.x_img", UI_T_IMG, 0, 0, "The cross's prompt as the rest of the menus show it", K_IMG, 14, 0, 0, 0) \
    X("deck.tri_img", UI_T_IMG, 0, 0, "The triangle's", K_IMG, 12, 0, 0, 0) \
    X("deck.card[].rank", UI_T_NUM, 0, 4, "Its rank (card_rarities): 0 none, 1 R, 2 SR, 3 SSR, 4 UR", K_NUM, O(rank), sizeof(int), NUD_DECK, 0) \
    X("deck.card[].rank_img", UI_T_IMG, 0, 0, "Its rank's look, over the grid's picture: 32 x 32, moving", K_FX, FX_CARD, 0, NUD_DECK, 0) \
    X("deck.tile[].rank", UI_T_NUM, 0, 4, "The rank of a slot's card, 0 none or not seen", K_NUM, O(tile_rank), sizeof(int), NUD_PAGE, 0) \
    X("deck.tile[].rank_img", UI_T_IMG, 0, 0, "Its look, over the slot's card: 56 x 62, 8 px round the card's 40 x 46", K_FX, FX_TILE, 0, NUD_PAGE, 0) \
    X("deck.card_rank", UI_T_NUM, 0, 4, "The rank of the card the panels show", K_NUM, O(card_rank), 0, 0, 0) \
    X("deck.card_rank_img", UI_T_IMG, 0, 0, "Its look: 56 x 62 as the slots', with nothing past the card's right side", K_FX, FX_BIG, 0, 0, 0) \
    X("deck.badge_img", UI_T_IMG, 0, 0, "The letters of its rank, 24 x 11", K_FX, FX_BADGE, 0, 0, 0) \
    X("deck.reveal", UI_T_NUM, 0, 15, "A fusion's light on the card under the cursor: its step, from 1; 0 none", K_NUM, O(reveal), 0, 0, 0) \
    X("deck.flash_img", UI_T_IMG, 0, 0, "The light over that card, 56 x 62 as its look", K_FX, FX_FLASH, 0, 0, 0) \
    X("deck.rays_img", UI_T_IMG, 0, 0, "Its rays, 128 x 134: 44 px round the card", K_FX, FX_RAYS, 0, 0, 0) \
    X("deck.tile[].fuse", UI_T_NUM, 0, 1, "1: the slot's card can be fused", K_NUM, O(tile_fuse), sizeof(int), NUD_PAGE, 0) \
    X("deck.tile[].fuse_img", UI_T_IMG, 0, 0, "The mark for it, 11 x 11: a green arrow that hops", K_FX, FX_CHIP, 0, NUD_PAGE, 0) \
    X("deck.fuse_on", UI_T_NUM, 0, 6, "The album's fusion: 0 none (the last rank), 1 too few copies, 2 cross asks, 3 it asks (cross, triangle), 4 done, 5 it asks for all, 6 showing what that fused", K_NUM, O(fuse_on), 0, 0, 0) \
    X("deck.can_all", UI_T_NUM, 0, 1, "1: square can fuse all the cards that have the copies", K_NUM, O(can_all), 0, 0, 0) \
    X("deck.fuse_all", UI_T_STR, 0, 0, "Its name", K_STR, O(fuse_all), 0, 0, 0) \
    X("deck.sq_img", UI_T_IMG, 0, 0, "The square's prompt", K_IMG, 15, 0, 0, 0) \
    X("deck.fuse", UI_T_STR, 0, 0, "By fuse_on: the last rank, how many are missing, cross's action, the question, the new rank", K_STR, O(fuse), 0, 0, 0) \
    X("deck.fuse_few", UI_T_NUM, 0, 1, "1: cross was pressed without enough copies, until the cursor moves", K_NUM, O(fuse_few), 0, 0, 0) \
    X("deck.fuse_title", UI_T_STR, 0, 0, "The fusion's name", K_STR, O(fuse_title), 0, 0, 0) \
    X("deck.fuse_keep", UI_T_STR, 0, 0, "That 4 copies always stay", K_STR, O(fuse_keep), 0, 0, 0) \
    X("deck.fuse_yes", UI_T_STR, 0, 0, "Yes", K_STR, O(fuse_yes), 0, 0, 0) \
    X("deck.fuse_no", UI_T_STR, 0, 0, "No", K_STR, O(fuse_no), 0, 0, 0) \
    X("deck.next_img", UI_T_IMG, 0, 0, "The letters of the next rank, 24 x 11", K_FX, FX_NEXT, 0, 0, 0) \
    X("deck.pip", UI_T_LIST, 0, 9, "The copies the next rank needs, one each", K_LIST, 0, 0, 0, 0) \
    X("deck.pip[].state", UI_T_NUM, 0, 2, "0 missing, 1 one of the 4 that stay, 2 one it takes", K_PIP, 0, 0, 9, 0) \
    X("deck.copies", UI_T_NUM, 0, 99, "The album: how many of it the player has", K_NUM, O(copies), 0, 0, 0) \
    X("deck.card_packs", UI_T_STR, 0, 0, "The album: the boosters it comes in, or that none has it", K_STR, O(card_packs), 0, 0, 0) \
    X("deck.x_label", UI_T_STR, 0, 0, "The game's 'X' before a count", K_STR, O(x_label), 0, 0, 0) \
    X("deck.ap_label", UI_T_STR, 0, 0, "The game's word for AP", K_STR, O(ap_label), 0, 0, 0) \
    X("deck.hp_label", UI_T_STR, 0, 0, "The game's word for HP", K_STR, O(hp_label), 0, 0, 0) \
    X("deck.list", UI_T_LIST, 0, NUD_ROWS, "The list's page of the cards owned and not in the deck", K_LIST, 0, 0, 0, 0) \
    X("deck.list[].id", UI_T_NUM, 1, 315, "A row's card", K_NUM, O(list_id), sizeof(int), NUD_ROWS, 0) \
    X("deck.list[].name", UI_T_STR, 0, 0, "Its name", K_STR, O(list_name), SZ(list_name), NUD_ROWS, 0) \
    X("deck.list[].count", UI_T_NUM, 0, 99, "How many are not in the deck", K_NUM, O(list_count), sizeof(int), NUD_ROWS, 0) \
    X("deck.list[].color", UI_T_NUM, 1, 6, "Its colour", K_ROW_CARD, C_COLOR, 0, NUD_ROWS, 0) \
    X("deck.list[].kind", UI_T_NUM, 0, 2, "0 a Digimon card (a cube), else a program card", K_ROW_CARD, C_KIND, 0, NUD_ROWS, 0) \
    X("deck.list_sel", UI_T_NUM, 0, 7, "The row under the cursor", K_NUM, O(list_sel), 0, 0, 0) \
    X("deck.list_top", UI_T_NUM, 0, 300, "The first row's place in the list", K_NUM, O(list_top), 0, 0, 0) \
    X("deck.list_total", UI_T_NUM, 0, 315, "The list's length", K_NUM, O(list_total), 0, 0, 0) \
    X("deck.list_scrolls", UI_T_NUM, 0, 1, "1: the list is longer than a page (L1 / R1 and the scroll bar)", K_SCROLLS, 0, 0, 0, 0) \
    X("deck.has_up", UI_T_NUM, 0, 1, "1: rows above the page", K_HAS_UP, 0, 0, 0, 0) \
    X("deck.has_down", UI_T_NUM, 0, 1, "1: rows below the page", K_HAS_DOWN, 0, 0, 0, 0) \
    X("deck.grey", UI_T_NUM, 0, 1, "1: the list's cursor is frozen grey (the message is up)", K_NUM, O(grey), 0, 0, 0) \
    X("deck.message", UI_T_NUM, 0, 1, "1: the four copies message is up", K_NUM, O(message), 0, 0, 0) \
    X("deck.msg1", UI_T_STR, 0, 0, "The message, first line", K_STR, O(msg[0]), 0, 0, 0) \
    X("deck.msg2", UI_T_STR, 0, 0, "Its second line", K_STR, O(msg[1]), 0, 0, 0) \
    X("deck.l1", UI_T_STR, 0, 0, "The key or button of L1 as text (when it has no picture)", K_SHOULDER, 10, 0, 0, 0) \
    X("deck.r1", UI_T_STR, 0, 0, "The key or button of R1 as text", K_SHOULDER, 11, 0, 0, 0) \
    X("deck.l1_img", UI_T_IMG, 0, 0, "L1's prompt as the rest of the menus show it", K_IMG, 10, 0, 0, 0) \
    X("deck.r1_img", UI_T_IMG, 0, 0, "R1's prompt", K_IMG, 11, 0, 0, 0) \
    X("deck.has_l1_img", UI_T_NUM, 0, 1, "1: L1's prompt has a picture (else its text)", K_HAS_IMG, 10, 0, 0, 0) \
    X("deck.has_r1_img", UI_T_NUM, 0, 1, "1: R1's prompt has a picture", K_HAS_IMG, 11, 0, 0, 0) \
    X("deck.slot", UI_T_LIST, 0, NUD_SLOTS, "The name's characters (as many as it may have)", K_LIST, 0, 0, 0, 0) \
    X("deck.slot[].ch", UI_T_STR, 0, 0, "A character of the name, a space when empty", K_STR, O(slot), SZ(slot), NUD_SLOTS, 0) \
    X("deck.name_cursor", UI_T_NUM, 0, 9, "The character the next key types", K_NUM, O(name_cursor), 0, 0, 0) \
    X("deck.key_a", UI_T_LIST, 0, 30, "The keyboard's first block (capitals), 5 a row", K_LIST, 0, 0, 0, 0) \
    X("deck.key_a[].ch", UI_T_STR, 0, 0, "A key", K_STR, O(key[0]), SZ(key), 30, 0) \
    X("deck.key_a[].on", UI_T_NUM, 0, 1, "1: there is a key there", K_SET, O(key[0]), SZ(key), 30, 0) \
    X("deck.key_b", UI_T_LIST, 0, 30, "The second block (small letters)", K_LIST, 0, 0, 0, 0) \
    X("deck.key_b[].ch", UI_T_STR, 0, 0, "A key", K_STR, O(key[30]), SZ(key), 30, 0) \
    X("deck.key_b[].on", UI_T_NUM, 0, 1, "1: there is a key there", K_SET, O(key[30]), SZ(key), 30, 0) \
    X("deck.key_c", UI_T_LIST, 0, 15, "The third block (digits, signs)", K_LIST, 0, 0, 0, 0) \
    X("deck.key_c[].ch", UI_T_STR, 0, 0, "A key", K_STR, O(key[60]), SZ(key), 15, 0) \
    X("deck.key_c[].on", UI_T_NUM, 0, 1, "1: there is a key there", K_SET, O(key[60]), SZ(key), 15, 0) \
    X("deck.key_sel", UI_T_NUM, -1, 79, "The key under the cursor: 0..74 the blocks' keys in order, 75 delete, 76 space, 77 left, 78 right, 79 end; -1 none", K_NUM, O(key_sel), 0, 0, 0) \
    X("deck.keyboard", UI_T_NUM, 0, 1, "1: the keyboard takes input", K_NUM, O(keyboard), 0, 0, 0) \
    X("deck.name_error", UI_T_NUM, 0, 1, "1: the name can't be used (the message is up)", K_NUM, O(name_error), 0, 0, 0) \
    X("deck.name_msg", UI_T_STR, 0, 0, "That message", K_STR, O(name_msg), 0, 0, 0) \
    X("deck.page", UI_T_NUM, 1, 27, "The album's page, from 1", K_NUM, O(page), 0, 0, 0) \
    X("deck.pages", UI_T_NUM, 1, 27, "How many pages", K_NUM, O(pages), 0, 0, 0) \
    X("deck.has_prev", UI_T_NUM, 0, 1, "1: there is a page before", K_NUM, O(has_prev), 0, 0, 0) \
    X("deck.has_next", UI_T_NUM, 0, 1, "1: there is a page after", K_NUM, O(has_next), 0, 0, 0) \
    X("deck.slash", UI_T_STR, 0, 0, "The game's '/' between the page and the pages", K_STR, O(slash), 0, 0, 0) \
    X("deck.tile", UI_T_LIST, 0, NUD_PAGE, "The page's slots", K_LIST, 0, 0, 0, 0) \
    X("deck.tile[].id", UI_T_NUM, 1, 315, "A slot's card", K_NUM, O(tile_id), sizeof(int), NUD_PAGE, 0) \
    X("deck.tile[].seen", UI_T_NUM, 0, 1, "1: the player has seen it (else its back)", K_NUM, O(tile_seen), sizeof(int), NUD_PAGE, 0) \
    X("deck.tile[].sheet", UI_T_NUM, -1, 4, "Its sheet of \"disc:deck/tile/K\", -1 not seen", K_TILE_SHEET, 0, 0, NUD_PAGE, 0) \
    X("deck.tile[].cell", UI_T_NUM, 0, 63, "Its cell in that sheet", K_CELL, O(tile_id), sizeof(int), NUD_PAGE, 0) \
    X("deck.card_sheet", UI_T_NUM, -1, 4, "The sheet of the card the panels show", K_SHEET, O(card_id), 0, 0, 0) \
    X("deck.card_cell", UI_T_NUM, 0, 63, "Its cell", K_CELL, O(card_id), 0, 0, 0) \
    X("deck.slot_sel", UI_T_NUM, -1, 11, "The album's slot under the cursor, -1 none", K_NUM, O(slot_sel), 0, 0, 0)

#define DEF(name, type, lo, hi, desc, kind, off, stride, rows, stride2) {name, type, lo, hi, desc},
#define META(name, type, lo, hi, desc, kind, off, stride, rows, stride2) {kind, off, stride, rows, stride2},
static const UiBindingDef DEFS[] = {BINDINGS(DEF)};
static const struct {
    int kind;
    size_t off, stride;
    int rows;
    size_t stride2;
} META[] = {BINDINGS(META)};

/* how many items a list binding has now */
static int list_len(const char *name) {
    if (strcmp(name, "deck.folder") == 0) return NUD_FOLDERS;
    if (strcmp(name, "deck.card") == 0) return SDL_clamp(s_d.dealt, 0, NUD_DECK);
    if (strcmp(name, "deck.list") == 0) return SDL_clamp(s_d.list_n, 0, NUD_ROWS);
    if (strcmp(name, "deck.slot") == 0) return SDL_clamp(s_d.name_max, 0, NUD_SLOTS);
    if (strcmp(name, "deck.key_a") == 0 || strcmp(name, "deck.key_b") == 0) return 30;
    if (strcmp(name, "deck.key_c") == 0) return 15;
    if (strcmp(name, "deck.pip") == 0) return SDL_clamp(s_d.fuse_need, 0, 9);
    if (strcmp(name, "deck.tile") == 0) return SDL_clamp(s_d.tiles, 0, NUD_PAGE);
    return 0;
}

/* a rank's picture; the card just fused keeps the one it had until the light covers it */
static UiTex *rank_tex(int what, int r) {
    int step = s_d.reveal > 0 ? s_d.reveal - 1 : NATIVE_REVEAL_STEPS, fresh = what == FX_TILE ? r == s_d.slot_sel : what != FX_CARD;
    int rank = what == FX_CARD ? s_d.rank[r] : what == FX_TILE || what == FX_CHIP ? s_d.tile_rank[r] : s_d.card_rank;

    if (what == FX_CHIP || what == FX_NEXT) return rank < NCR_UR ? ui_card_fx(NATIVE_CARD_FX(what == FX_CHIP ? NCF_CHIP : NCF_BADGE, rank + 1, 0, 0)) : NULL;

    if (fresh && step < 4 && what <= FX_BADGE) rank--;
    if (rank <= NCR_NONE) return NULL;
    switch (what) {
    case FX_CARD: return ui_card_fx(NATIVE_CARD_FX(NCF_SMALL, rank, r, 0));
    case FX_TILE: return ui_card_fx(NATIVE_CARD_FX(NCF_CARD, rank, r, fresh ? native_reveal_halo(step) : 0));
    case FX_BIG: return ui_card_fx(NATIVE_CARD_FX(NCF_CARD, rank, 0, native_reveal_halo(step)) | NCF_NARROW);
    case FX_BADGE: return ui_card_fx(NATIVE_CARD_FX(NCF_BADGE, rank, 0, 0));
    case FX_FLASH: return native_reveal_flash(step) ? ui_card_fx(NATIVE_CARD_FX(NCF_FLASH, rank, 0, native_reveal_flash(step))) : NULL;
    default: return step >= 4 && step < 9 && rank >= NCR_SR ? ui_card_fx(NATIVE_CARD_FX(NCF_RAYS, rank, 0, step - 4)) : NULL;
    }
}

static int get(int id, const int idx[2], UiValue *o) {
    const char *base = (const char *)&s_d;
    int rows = META[id].rows ? META[id].rows : 1, r = idx[0] < 0 ? 0 : idx[0] >= rows ? rows - 1 : idx[0];
    int c = idx[1] < 0 ? 0 : idx[1] >= NUD_COLORS ? NUD_COLORS - 1 : idx[1];
    static char sh[2][8];

    o->type = DEFS[id].type == UI_T_STR || DEFS[id].type == UI_T_IMG ? DEFS[id].type : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM: o->num = *(const int *)(base + META[id].off + (size_t)r * META[id].stride); return 1;
    case K_NUM2: o->num = *(const int *)(base + META[id].off + (size_t)r * META[id].stride + (size_t)c * META[id].stride2); return 1;
    case K_STR: o->str = base + META[id].off + (size_t)r * META[id].stride; return 1;
    case K_SHEET: /* the "disc:deck/grid/K" or "tile/K" sheet holding the card, 64 a sheet; -1 none */
        r = *(const int *)(base + META[id].off + (size_t)r * META[id].stride), o->num = r > 0 ? (r - 1) / 64 : -1;
        return 1;
    case K_CELL: r = *(const int *)(base + META[id].off + (size_t)r * META[id].stride), o->num = r > 0 ? (r - 1) % 64 : 0; return 1;
    case K_GRID_SHEET: /* the grid's corner cards are drawn on their own, cut to the panel's corners: -1 here */
        o->num = r == 0 || r == 8 || r == 36 || s_d.card[r] <= 0 ? -1 : (s_d.card[r] - 1) / 64;
        return 1;
    case K_TILE_SHEET: o->num = s_d.tile_seen[r] && s_d.tile_id[r] > 0 ? (s_d.tile_id[r] - 1) / 64 : -1; return 1;
    case K_FX: o->img = rank_tex((int)META[id].off, r); return 1;
    case K_PIP: o->num = r >= s_d.copies ? 0 : r < NATIVE_CARD_KEEP ? 1 : 2; return 1;
    case K_SET: o->num = base[META[id].off + (size_t)r * META[id].stride] != 0; return 1;
    case K_NOKEY: o->str = without_key(base + META[id].off); return 1;
    case K_LIST: o->num = list_len(DEFS[id].name); return 1;
    case K_IMG: o->img = ui_prompt_tex((int)META[id].off); return 1;
    case K_HAS_IMG: o->num = ui_prompt_tex((int)META[id].off) != NULL; return 1;
    case K_SHOULDER: shoulder((int)META[id].off, sh[META[id].off & 1], sizeof sh[0]), o->str = sh[META[id].off & 1]; return 1;
    case K_HAS_UP: o->num = s_d.list_top > 0; return 1;
    case K_HAS_DOWN: o->num = s_d.list_top < s_d.list_total - NUD_ROWS; return 1;
    case K_SCROLLS: o->num = s_d.list_total > NUD_ROWS; return 1;
    case K_CARD: o->num = card_value(s_d.card_id, (int)META[id].off); return 1;
    case K_ROW_CARD: o->num = card_value(s_d.list_id[r], (int)META[id].off); return 1;
    }
    return 0;
}

static void update(void) {
    static const char *const SCREEN[NUD_SCREENS] = {NULL, "cards_deck_folders", "cards_deck_editor", "cards_deck_name", "cards_deck_album"};
    int up = ui_ticks() - s_at < SHOW_MS, i;

    for (i = 1; i < NUD_SCREENS; i++) ui_game_show(SCREEN[i], up && s_d.screen == i);
}

const UiAdapter UI_CARDS_DECK = {"cards_deck", DEFS, (int)SDL_arraysize(DEFS), get, update};
