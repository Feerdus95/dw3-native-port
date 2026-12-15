/* UI theme adapter: the card shop and the packs (screens "cards_shop", "cards_shop_buy", "cards_shop_packs"; docs/ui-cards-shop.md). The patched
   shop (patches/src/cardgame/card_packs: shop.c, buy.c, pack_open.c) pushes each of its parts every frame its task runs
   (include/native_ui_cards_shop.h); a screen shows while its part keeps coming, and the game's own panels and texts are not drawn. The
   cards, their cursor and the scrolling background stay the game's. */
#include <SDL3/SDL.h>
#include <stddef.h>
#include "ui_game.h"
#include "ui_int.h"
#include "ui_cards.h"
#include "platform.h"
#include "../include/native_ui_cards_shop.h"

#define SHOW_MS 80 /* a screen outlives its last push by this */

static NativeUiCardShop s_shop;
static NativeUiCardBuy s_buy;
static NativeUiCardPacks s_packs;
static Uint64 s_shop_at, s_buy_at, s_packs_at;
static char s_key[2][8]; /* L1 / R1 as the keys or pad in use name them (the text when there is no picture) */

void native_ui_cardshop(const NativeUiCardShop *s) {
    s_shop = *s;
    s_shop_at = SDL_GetTicks();
}

void native_ui_cardshop_buy(const NativeUiCardBuy *b) {
    s_buy = *b;
    s_buy_at = SDL_GetTicks();
}

void native_ui_cardshop_packs(const NativeUiCardPacks *p) {
    s_packs = *p;
    s_packs_at = SDL_GetTicks();
}

static int fresh(Uint64 at) {
    return at != 0 && SDL_GetTicks() - at < SHOW_MS;
}

/* The card on show: the buy screen's, else the opened pack's (the two never run together) */
static const NativeUiCardInfo *card(void) {
    return fresh(s_buy_at) || !fresh(s_packs_at) ? &s_buy.card : &s_packs.card;
}

/* The page and pages of whichever screen pages (the buy screen's stock, the bag's packs) */
static int page(int pages) {
    if (fresh(s_packs_at)) return pages ? s_packs.pages : s_packs.page;
    return pages ? s_buy.pages : s_buy.page;
}

/* The game's full-width letters of controls_shoulder_text (82 60+ upper case, 82 4F+ digits) as plain ones */
static const char *key_text(int k) {
    char raw[16];
    int o;

    controls_shoulder_text(10 + k, raw, sizeof raw);
    for (o = 0; raw[o] != 0 && raw[o + 1] != 0 && o < 14; o += 2) {
        unsigned char c = (unsigned char)raw[o + 1];

        s_key[k][o / 2] = c >= 0x60 ? (char)('A' + c - 0x60) : (char)('0' + c - 0x4F);
    }
    s_key[k][o / 2] = 0;
    return s_key[k];
}

enum { K_NUM, K_STR, K_OPTIONS, K_PACKS, K_CARD_NUM, K_CARD_STR, K_CUBE, K_PAGE, K_PAGES, K_HAS_PAGES, K_HAS_PREV, K_HAS_NEXT, K_KEY0, K_KEY1, K_HAS_KEY0,
       K_HAS_KEY1, K_KEY_TEXT0, K_KEY_TEXT1 };

#define SH(f) offsetof(NativeUiCardShop, f)
#define BU(f) offsetof(NativeUiCardBuy, f)
#define PA(f) offsetof(NativeUiCardPacks, f)
#define CA(f) offsetof(NativeUiCardInfo, f)
/* name, type, min, max, what it is, how it is read, the part (0 shop, 1 buy, 2 packs), offset, stride, rows */
#define BINDINGS(X) \
    X("cardshop.title", UI_T_STR, 0, 0, "The shop's name", K_STR, 0, SH(title), 0, 0) \
    X("cardshop.money_label", UI_T_STR, 0, 0, "The money's word (BIT)", K_STR, 0, SH(money_label), 0, 0) \
    X("cardshop.money", UI_T_NUM, 0, 9999999, "The player's money", K_NUM, 0, SH(money), 0, 0) \
    X("cardshop.top", UI_T_NUM, 0, 1, "1: the title's and the money's panels are open", K_NUM, 0, SH(top), 0, 0) \
    X("cardshop.menu", UI_T_NUM, 0, 1, "1: the options' panel is open", K_NUM, 0, SH(menu), 0, 0) \
    X("cardshop.option", UI_T_LIST, 0, 3, "The options: buy, open a pack, edit the folders", K_OPTIONS, 0, 0, 0, 0) \
    X("cardshop.option[].text", UI_T_STR, 0, 0, "An option's text", K_STR, 0, SH(option), sizeof s_shop.option[0], 3) \
    X("cardshop.cursor", UI_T_NUM, 0, 2, "The option under the cursor", K_NUM, 0, SH(cursor), 0, 0) \
    X("cardshop.grey", UI_T_NUM, 0, 1, "1: the cursor waits, grey (the message is up)", K_NUM, 0, SH(grey), 0, 0) \
    X("cardshop.notice", UI_T_NUM, 0, 1, "1: the message that the bag has no pack is up", K_NUM, 0, SH(notice), 0, 0) \
    X("cardshop.notice_text", UI_T_STR, 0, 0, "That message", K_STR, 0, SH(notice_text), 0, 0) \
    X("cardshop.help", UI_T_STR, 0, 0, "The help: the button to go back", K_STR, 0, SH(help), 0, 0) \
    X("cardshop.scroll", UI_T_NUM, 0, 95, "The scrolling background's offset, down and right (x_bind and y_bind of its tile)", K_NUM, 0, SH(scroll), 0, 0) \
    X("cardshop.info", UI_T_NUM, 0, 1, "Buying: 1 the card's panel is open", K_NUM, 1, BU(info), 0, 0) \
    X("cardshop.price_label", UI_T_STR, 0, 0, "Buying: the price's word (BIT)", K_STR, 1, BU(price_label), 0, 0) \
    X("cardshop.price", UI_T_NUM, 0, 9999999, "Buying: the card's price", K_NUM, 1, BU(price), 0, 0) \
    X("cardshop.dialog", UI_T_NUM, 0, 2, "Buying: 0 none, 1 the price with buy / no, 2 a message (not enough money, nine of it)", K_NUM, 1, BU(dialog), 0, 0) \
    X("cardshop.dialog_text", UI_T_STR, 0, 0, "Buying: the price, or the message", K_STR, 1, BU(dialog_text), 0, 0) \
    X("cardshop.yes", UI_T_STR, 0, 0, "Buying: the answer that buys", K_STR, 1, BU(yes), 0, 0) \
    X("cardshop.no", UI_T_STR, 0, 0, "Buying: the answer that does not", K_STR, 1, BU(no), 0, 0) \
    X("cardshop.choice", UI_T_NUM, 0, 1, "Buying: the answer under the cursor, 0 buy", K_NUM, 1, BU(choice), 0, 0) \
    X("cardshop.buy_help", UI_T_STR, 0, 0, "Buying: the help", K_STR, 1, BU(help), 0, 0) \
    X("cardshop.page", UI_T_NUM, 1, 50, "The page shown, from 1 (the stock's, the bag's packs)", K_PAGE, 0, 0, 0, 0) \
    X("cardshop.pages", UI_T_NUM, 1, 50, "How many pages", K_PAGES, 0, 0, 0, 0) \
    X("cardshop.has_pages", UI_T_NUM, 0, 1, "1: two pages or more (the arrows show)", K_HAS_PAGES, 0, 0, 0, 0) \
    X("cardshop.has_prev", UI_T_NUM, 0, 1, "1: there is a page before", K_HAS_PREV, 0, 0, 0, 0) \
    X("cardshop.has_next", UI_T_NUM, 0, 1, "1: there is a page after", K_HAS_NEXT, 0, 0, 0, 0) \
    X("cardshop.l1", UI_T_STR, 0, 0, "The key or button of the previous page (L1 on a pad)", K_KEY_TEXT0, 0, 0, 0, 0) \
    X("cardshop.r1", UI_T_STR, 0, 0, "The key or button of the next page (R1 on a pad)", K_KEY_TEXT1, 0, 0, 0, 0) \
    X("cardshop.l1_img", UI_T_IMG, 0, 0, "The previous page's prompt as a picture, the one of the rest of the menus", K_KEY0, 0, 0, 0, 0) \
    X("cardshop.r1_img", UI_T_IMG, 0, 0, "The next page's prompt as a picture", K_KEY1, 0, 0, 0, 0) \
    X("cardshop.has_l1_img", UI_T_NUM, 0, 1, "1: the previous page's prompt has a picture (else its text)", K_HAS_KEY0, 0, 0, 0, 0) \
    X("cardshop.has_r1_img", UI_T_NUM, 0, 1, "1: the next page's prompt has a picture (else its text)", K_HAS_KEY1, 0, 0, 0, 0) \
    X("cardshop.card.name", UI_T_STR, 0, 0, "The card under the cursor (buying, the opened pack): its name", K_CARD_STR, 0, CA(name), 0, 0) \
    X("cardshop.card.kind", UI_T_NUM, 0, 2, "0 a Digimon card, 1 and 2 the other kinds", K_CARD_NUM, 0, CA(kind), 0, 0) \
    X("cardshop.card.color", UI_T_NUM, 1, 6, "Its colour, 1..6", K_CARD_NUM, 0, CA(color), 0, 0) \
    X("cardshop.card.cube", UI_T_NUM, 0, 7, "Its mark, a frame of disc:shop/kinds: 0 and 1 the other kinds, 2..7 a Digimon card's colour cube", K_CUBE, 0, 0, 0, 0) \
    X("cardshop.card.points", UI_T_NUM, 0, 99, "A Digimon card's points to its colour", K_CARD_NUM, 0, CA(points), 0, 0) \
    X("cardshop.card.stats", UI_T_NUM, 0, 1, "1: its AP and HP are shown (else its text)", K_CARD_NUM, 0, CA(stats), 0, 0) \
    X("cardshop.card.ap", UI_T_NUM, 0, 99, "Its AP", K_CARD_NUM, 0, CA(ap), 0, 0) \
    X("cardshop.card.hp", UI_T_NUM, 0, 99, "Its HP", K_CARD_NUM, 0, CA(hp), 0, 0) \
    X("cardshop.card.ap_label", UI_T_STR, 0, 0, "The game's word for AP", K_CARD_STR, 0, CA(ap_label), 0, 0) \
    X("cardshop.card.hp_label", UI_T_STR, 0, 0, "The game's word for HP", K_CARD_STR, 0, CA(hp_label), 0, 0) \
    X("cardshop.card.lines", UI_T_NUM, 0, 2, "Its text's lines (an option card's, or a Digimon card with one)", K_CARD_NUM, 0, CA(lines), 0, 0) \
    X("cardshop.card.text1", UI_T_STR, 0, 0, "Its text, first line", K_CARD_STR, 0, CA(text), 0, 0) \
    X("cardshop.card.text2", UI_T_STR, 0, 0, "Its text, second line", K_CARD_STR, 0, CA(text[1]), 0, 0) \
    X("cardshop.card.owned", UI_T_NUM, 0, 9, "How many the player has", K_CARD_NUM, 0, CA(owned), 0, 0) \
    X("cardshop.card.x_label", UI_T_STR, 0, 0, "The game's count mark (X)", K_CARD_STR, 0, CA(x_label), 0, 0) \
    X("cardshop.list", UI_T_NUM, 0, 1, "Packs: 1 the page of packs is open", K_NUM, 2, PA(list), 0, 0) \
    X("cardshop.pack", UI_T_LIST, 0, NUCS_PACKS, "Packs: the page's packs", K_PACKS, 2, 0, 0, 0) \
    X("cardshop.pack[].name", UI_T_STR, 0, 0, "A pack's name", K_STR, 2, PA(pack), sizeof s_packs.pack[0], NUCS_PACKS) \
    X("cardshop.pack_sel", UI_T_NUM, -1, NUCS_PACKS - 1, "Packs: the one under the cursor on the page, -1 none", K_NUM, 2, PA(sel), 0, 0) \
    X("cardshop.chosen", UI_T_NUM, 0, 1, "Packs: 1 the chosen pack's panel is open", K_NUM, 2, PA(chosen), 0, 0) \
    X("cardshop.chosen_name", UI_T_STR, 0, 0, "Packs: the pack under the cursor", K_STR, 2, PA(chosen_name), 0, 0) \
    X("cardshop.chosen_count", UI_T_NUM, 0, 999, "Packs: how many of it the bag holds", K_NUM, 2, PA(chosen_count), 0, 0) \
    X("cardshop.pack_x_label", UI_T_STR, 0, 0, "Packs: the count mark (X)", K_STR, 2, PA(x_label), 0, 0) \
    X("cardshop.help_on", UI_T_NUM, 0, 1, "Packs: 1 the help's panel is open", K_NUM, 2, PA(help), 0, 0) \
    X("cardshop.help1", UI_T_STR, 0, 0, "Packs: the help's first line (which pack to open, or opened)", K_STR, 2, PA(help_text), 0, 0) \
    X("cardshop.help2", UI_T_STR, 0, 0, "Packs: its second line (the button to go back)", K_STR, 2, PA(help_text[1]), 0, 0) \
    X("cardshop.opened", UI_T_NUM, 0, 1, "Packs: 1 a pack's cards are out and their panel is open", K_NUM, 2, PA(opened), 0, 0) \
    X("cardshop.seen", UI_T_NUM, 0, 1, "Packs: 1 the card under the cursor has been seen (else nothing of it shows)", K_NUM, 2, PA(seen), 0, 0)

#define DEF(name, type, lo, hi, desc, kind, part, off, stride, rows) {name, type, lo, hi, desc},
#define META(name, type, lo, hi, desc, kind, part, off, stride, rows) {kind, part, off, stride, rows},
static const UiBindingDef DEFS[] = {BINDINGS(DEF)};
static const struct {
    int kind, part;
    size_t off, stride;
    int rows;
} META[] = {BINDINGS(META)};

static int get(int id, const int idx[2], UiValue *o) {
    static const char *const BASE[3] = {(const char *)&s_shop, (const char *)&s_buy, (const char *)&s_packs};
    const char *base = BASE[META[id].part];
    const NativeUiCardInfo *c = card();
    int rows = META[id].rows ? META[id].rows : 1, r = idx[0] < 0 ? 0 : idx[0] >= rows ? rows - 1 : idx[0];

    o->type = DEFS[id].type == UI_T_STR || DEFS[id].type == UI_T_IMG ? DEFS[id].type : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM: o->num = *(const int *)(base + META[id].off + (size_t)r * META[id].stride); return 1;
    case K_STR: o->str = base + META[id].off + (size_t)r * META[id].stride; return 1;
    case K_OPTIONS: o->num = 3; return 1;
    case K_PACKS: o->num = s_packs.count; return 1;
    case K_CARD_NUM: o->num = *(const int *)((const char *)c + META[id].off); return 1;
    case K_CARD_STR: o->str = (const char *)c + META[id].off; return 1;
    case K_CUBE: o->num = c->kind == 1 ? 0 : c->kind == 2 ? 1 : SDL_clamp(c->color, 1, 6) + 1; return 1;
    case K_PAGE: o->num = page(0); return 1;
    case K_PAGES: o->num = page(1); return 1;
    case K_HAS_PAGES: o->num = page(1) >= 2; return 1;
    case K_HAS_PREV: o->num = page(0) > 1; return 1;
    case K_HAS_NEXT: o->num = page(0) < page(1); return 1;
    case K_KEY0: case K_KEY1: o->img = ui_prompt_tex(10 + META[id].kind - K_KEY0); return 1;
    case K_HAS_KEY0: case K_HAS_KEY1: o->num = ui_prompt_tex(10 + META[id].kind - K_HAS_KEY0) != NULL; return 1;
    case K_KEY_TEXT0: case K_KEY_TEXT1: o->str = key_text(META[id].kind - K_KEY_TEXT0); return 1;
    }
    return 0;
}

static void update(void) {
    int up = fresh(s_shop_at) && !s_shop.leaving;

    ui_game_show("cards_shop", up);
    ui_game_show("cards_shop_buy", up && fresh(s_buy_at));
    ui_game_show("cards_shop_packs", up && fresh(s_packs_at));
}

const UiAdapter UI_CARDS_SHOP = {"cards_shop", DEFS, (int)SDL_arraysize(DEFS), get, update};
