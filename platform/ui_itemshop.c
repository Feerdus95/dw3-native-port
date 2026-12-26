/* UI theme adapter: the item shop (screen "field_shop"; docs/ui-item-shop.md). The patched shop (patches/src/menus/item_shop: shop.c,
   item_list.c, info.c, trade.c) pushes each of its parts every frame it draws (include/native_ui_itemshop.h); a part shows while its pushes
   keep coming. The scrolling background stays the game's. */
#include <SDL3/SDL.h>
#include <stddef.h>
#include "ui_game.h"
#include "ui_int.h"
#include "ui_cards.h" /* ui_prompt_tex, ui_shoulder_text */
#include "platform.h"
#include "../include/native_ui_itemshop.h"

#define SHOW_MS 80 /* a part outlives its last push by this */

static NativeUiItemShop s_shop;
static NativeUiItemList s_list = {.sel = -1};
static NativeUiShopInfo s_info;
static NativeUiShopTrade s_trade = {.type_sel = -1, .choice = -1, .marker = -1};
static Uint64 s_at[4];

#define PUSH(fn, type, var, n) \
    void fn(const type *p) { var = *p, s_at[n] = ui_ticks(); }
PUSH(native_ui_itemshop, NativeUiItemShop, s_shop, 0)
PUSH(native_ui_itemshop_list, NativeUiItemList, s_list, 1)
PUSH(native_ui_itemshop_info, NativeUiShopInfo, s_info, 2)
PUSH(native_ui_itemshop_trade, NativeUiShopTrade, s_trade, 3)

enum { K_NUM, K_STR, K_ROWS, K_PARTY, K_KEY0, K_KEY1, K_HAS_KEY0, K_HAS_KEY1, K_KEY_TEXT0, K_KEY_TEXT1 };

#define SH(f) offsetof(NativeUiItemShop, f)
#define LI(f) offsetof(NativeUiItemList, f)
#define IN(f) offsetof(NativeUiShopInfo, f)
#define TR(f) offsetof(NativeUiShopTrade, f)
/* name, type, min, max, what it is, how it is read, the part (0 shop, 1 list, 2 details, 3 dialog), offset, stride, rows */
#define BINDINGS(X) \
    X("itemshop.title", UI_T_STR, 0, 0, "The shop's name", K_STR, 0, SH(title), 0, 0) \
    X("itemshop.money_label", UI_T_STR, 0, 0, "The money's word", K_STR, 0, SH(money_label), 0, 0) \
    X("itemshop.money", UI_T_STR, 0, 0, "The player's money", K_STR, 0, SH(money), 0, 0) \
    X("itemshop.buy", UI_T_STR, 0, 0, "The option to buy", K_STR, 0, SH(buy), 0, 0) \
    X("itemshop.sell", UI_T_STR, 0, 0, "The option to sell", K_STR, 0, SH(sell), 0, 0) \
    X("itemshop.help", UI_T_STR, 0, 0, "The help: the button to go back", K_STR, 0, SH(help), 0, 0) \
    X("itemshop.choice", UI_T_NUM, -1, 1, "The option under the cursor, 0 buy; -1 none", K_NUM, 0, SH(choice), 0, 0) \
    X("itemshop.scroll", UI_T_NUM, 0, 95, "The scrolling background's offset", K_NUM, 0, SH(scroll), 0, 0) \
    X("itemshop.list", UI_T_NUM, 0, 1, "1: the item list is open", K_NUM, 1, LI(open), 0, 0) \
    X("itemshop.selling", UI_T_NUM, 0, 1, "1: the list is the bag's (selling)", K_NUM, 1, LI(selling), 0, 0) \
    X("itemshop.item", UI_T_LIST, 0, 14, "The items of the page", K_ROWS, 1, 0, 0, 0) \
    X("itemshop.item[].name", UI_T_STR, 0, 0, "An item's name", K_STR, 1, LI(name), sizeof s_list.name[0], 14) \
    X("itemshop.item[].icon", UI_T_NUM, 0, 255, "Its category's frame of the menu sprites", K_NUM, 1, LI(icon), sizeof(int), 14) \
    X("itemshop.sel", UI_T_NUM, -1, 13, "The item under the cursor on the page, -1 none", K_NUM, 1, LI(sel), 0, 0) \
    X("itemshop.grey", UI_T_NUM, 0, 1, "1: the list's cursor waits", K_NUM, 1, LI(grey), 0, 0) \
    X("itemshop.page", UI_T_STR, 0, 0, "The page shown", K_STR, 1, LI(page), 0, 0) \
    X("itemshop.slash", UI_T_STR, 0, 0, "The page counter's separator", K_STR, 1, LI(slash), 0, 0) \
    X("itemshop.pages", UI_T_STR, 0, 0, "How many pages", K_STR, 1, LI(pages), 0, 0) \
    X("itemshop.has_prev", UI_T_NUM, 0, 1, "1: there is a page before", K_NUM, 1, LI(has_prev), 0, 0) \
    X("itemshop.has_next", UI_T_NUM, 0, 1, "1: there is a page after", K_NUM, 1, LI(has_next), 0, 0) \
    X("itemshop.info", UI_T_NUM, 0, 1, "1: the item's details are open", K_NUM, 2, IN(open), 0, 0) \
    X("itemshop.desc_open", UI_T_NUM, 0, 1, "1: the description is open", K_NUM, 2, IN(desc_open), 0, 0) \
    X("itemshop.stats_open", UI_T_NUM, 0, 1, "1: the partners' page is open", K_NUM, 2, IN(stats_open), 0, 0) \
    X("itemshop.icon", UI_T_NUM, 0, 255, "The item's category frame", K_NUM, 2, IN(icon), 0, 0) \
    X("itemshop.name", UI_T_STR, 0, 0, "The item's name", K_STR, 2, IN(name), 0, 0) \
    X("itemshop.eq_label", UI_T_STR, 0, 0, "Equipped", K_STR, 2, IN(eq_label), 0, 0) \
    X("itemshop.eq", UI_T_STR, 0, 0, "How many are equipped", K_STR, 2, IN(eq), 0, 0) \
    X("itemshop.own_label", UI_T_STR, 0, 0, "In the bag", K_STR, 2, IN(own_label), 0, 0) \
    X("itemshop.own", UI_T_STR, 0, 0, "How many the bag holds", K_STR, 2, IN(own), 0, 0) \
    X("itemshop.price_label", UI_T_STR, 0, 0, "The price's word", K_STR, 2, IN(price_label), 0, 0) \
    X("itemshop.price", UI_T_STR, 0, 0, "The price", K_STR, 2, IN(price), 0, 0) \
    X("itemshop.desc1", UI_T_STR, 0, 0, "The description, first line", K_STR, 2, IN(desc1), 0, 0) \
    X("itemshop.desc2", UI_T_STR, 0, 0, "Second line", K_STR, 2, IN(desc2), 0, 0) \
    X("itemshop.kind", UI_T_STR, 0, 0, "A weapon's kind", K_STR, 2, IN(kind), 0, 0) \
    X("itemshop.hint", UI_T_STR, 0, 0, "The button to turn the page", K_STR, 2, IN(hint), 0, 0) \
    X("itemshop.partner", UI_T_LIST, 0, 3, "The party", K_PARTY, 2, 0, 0, 0) \
    X("itemshop.partner[].name", UI_T_STR, 0, 0, "A partner's name", K_STR, 2, IN(partner[0].name), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].grey", UI_T_NUM, 0, 1, "1: cannot equip the item", K_NUM, 2, IN(partner[0].grey), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].arrow0", UI_T_STR, 0, 0, "Between the first stat's values", K_STR, 2, IN(partner[0].arrow[0]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].arrow1", UI_T_STR, 0, 0, "Between the second's", K_STR, 2, IN(partner[0].arrow[1]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v0", UI_T_STR, 0, 0, "Stat value 0", K_STR, 2, IN(partner[0].value[0]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c0", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[0]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v1", UI_T_STR, 0, 0, "Stat value 1", K_STR, 2, IN(partner[0].value[1]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c1", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[1]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v2", UI_T_STR, 0, 0, "Stat value 2", K_STR, 2, IN(partner[0].value[2]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c2", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[2]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v3", UI_T_STR, 0, 0, "Stat value 3", K_STR, 2, IN(partner[0].value[3]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c3", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[3]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v4", UI_T_STR, 0, 0, "Stat value 4", K_STR, 2, IN(partner[0].value[4]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c4", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[4]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v5", UI_T_STR, 0, 0, "Stat value 5", K_STR, 2, IN(partner[0].value[5]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c5", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[5]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v6", UI_T_STR, 0, 0, "Stat value 6", K_STR, 2, IN(partner[0].value[6]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c6", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[6]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].v7", UI_T_STR, 0, 0, "Stat value 7", K_STR, 2, IN(partner[0].value[7]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].c7", UI_T_NUM, 0, 7, "Its palette", K_NUM, 2, IN(partner[0].color[7]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].i0", UI_T_NUM, 0, 255, "Stat icon 0, 0 none", K_NUM, 2, IN(partner[0].icon[0]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].i1", UI_T_NUM, 0, 255, "Stat icon 1, 0 none", K_NUM, 2, IN(partner[0].icon[1]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].i2", UI_T_NUM, 0, 255, "Stat icon 2, 0 none", K_NUM, 2, IN(partner[0].icon[2]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].i3", UI_T_NUM, 0, 255, "Stat icon 3, 0 none", K_NUM, 2, IN(partner[0].icon[3]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].i4", UI_T_NUM, 0, 255, "Stat icon 4, 0 none", K_NUM, 2, IN(partner[0].icon[4]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.partner[].i5", UI_T_NUM, 0, 255, "Stat icon 5, 0 none", K_NUM, 2, IN(partner[0].icon[5]), sizeof(NativeUiShopPartner), 3) \
    X("itemshop.type0", UI_T_STR, 0, 0, "Selling: kind of items 0", K_STR, 3, TR(type[0]), 0, 0) \
    X("itemshop.type1", UI_T_STR, 0, 0, "Selling: kind of items 1", K_STR, 3, TR(type[1]), 0, 0) \
    X("itemshop.type2", UI_T_STR, 0, 0, "Selling: kind of items 2", K_STR, 3, TR(type[2]), 0, 0) \
    X("itemshop.type3", UI_T_STR, 0, 0, "Selling: kind of items 3", K_STR, 3, TR(type[3]), 0, 0) \
    X("itemshop.type_sel", UI_T_NUM, -1, 3, "The kind under the cursor, -1 none", K_NUM, 3, TR(type_sel), 0, 0) \
    X("itemshop.qty_label", UI_T_STR, 0, 0, "The quantity's question", K_STR, 3, TR(qty_label), 0, 0) \
    X("itemshop.times", UI_T_STR, 0, 0, "The count mark", K_STR, 3, TR(times), 0, 0) \
    X("itemshop.qty", UI_T_STR, 0, 0, "The quantity", K_STR, 3, TR(qty), 0, 0) \
    X("itemshop.up", UI_T_NUM, 0, 1, "1: the quantity can go up", K_NUM, 3, TR(up), 0, 0) \
    X("itemshop.down", UI_T_NUM, 0, 1, "1: it can go down", K_NUM, 3, TR(down), 0, 0) \
    X("itemshop.total", UI_T_STR, 0, 0, "The total's question, or a message", K_STR, 3, TR(total), 0, 0) \
    X("itemshop.yes", UI_T_STR, 0, 0, "The answer that confirms", K_STR, 3, TR(yes), 0, 0) \
    X("itemshop.no", UI_T_STR, 0, 0, "The one that does not", K_STR, 3, TR(no), 0, 0) \
    X("itemshop.answer", UI_T_NUM, -1, 1, "The answer under the cursor, -1 none", K_NUM, 3, TR(choice), 0, 0) \
    X("itemshop.message", UI_T_STR, 0, 0, "Selling: a message", K_STR, 3, TR(message), 0, 0) \
    X("itemshop.marker", UI_T_NUM, -1, 2, "The partner to equip on, -1 none", K_NUM, 3, TR(marker), 0, 0) \
    X("itemshop.l1", UI_T_STR, 0, 0, "The previous page's key", K_KEY_TEXT0, 0, 0, 0, 0) \
    X("itemshop.r1", UI_T_STR, 0, 0, "The next page's key", K_KEY_TEXT1, 0, 0, 0, 0) \
    X("itemshop.l1_img", UI_T_IMG, 0, 0, "The prompt as a picture", K_KEY0, 0, 0, 0, 0) \
    X("itemshop.r1_img", UI_T_IMG, 0, 0, "The prompt as a picture", K_KEY1, 0, 0, 0, 0) \
    X("itemshop.has_l1_img", UI_T_NUM, 0, 1, "1: the prompt has a picture", K_HAS_KEY0, 0, 0, 0, 0) \
    X("itemshop.has_r1_img", UI_T_NUM, 0, 1, "1: the prompt has a picture", K_HAS_KEY1, 0, 0, 0, 0)

#define DEF(name, type, lo, hi, desc, kind, part, off, stride, rows) {name, type, lo, hi, desc},
#define META(name, type, lo, hi, desc, kind, part, off, stride, rows) {kind, part, off, stride, rows},
static const UiBindingDef DEFS[] = {BINDINGS(DEF)};
static const struct {
    int kind, part;
    size_t off, stride;
    int rows;
} META[] = {BINDINGS(META)};

static int get(int id, const int idx[2], UiValue *o) {
    static const char *const BASE[4] = {(const char *)&s_shop, (const char *)&s_list, (const char *)&s_info, (const char *)&s_trade};
    const char *base = BASE[META[id].part];
    int rows = META[id].rows ? META[id].rows : 1, r = idx[0] < 0 ? 0 : idx[0] >= rows ? rows - 1 : idx[0];

    o->type = DEFS[id].type == UI_T_STR || DEFS[id].type == UI_T_IMG ? DEFS[id].type : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM: o->num = *(const int *)(base + META[id].off + (size_t)r * META[id].stride); return 1;
    case K_STR: o->str = base + META[id].off + (size_t)r * META[id].stride; return 1;
    case K_ROWS: o->num = s_list.count; return 1;
    case K_PARTY: o->num = s_info.party; return 1;
    case K_KEY0: case K_KEY1: o->img = ui_prompt_tex(10 + META[id].kind - K_KEY0); return 1;
    case K_HAS_KEY0: case K_HAS_KEY1: o->num = ui_prompt_tex(10 + META[id].kind - K_HAS_KEY0) != NULL; return 1;
    case K_KEY_TEXT0: case K_KEY_TEXT1: o->str = ui_shoulder_text(META[id].kind - K_KEY_TEXT0); return 1;
    }
    return 0;
}

static void update(void) {
    void *const part[4] = {&s_shop, &s_list, &s_info, &s_trade};
    static const size_t size[4] = {sizeof s_shop, sizeof s_list, sizeof s_info, sizeof s_trade};
    Uint64 now = ui_ticks();
    int i, up = s_at[0] != 0 && now - s_at[0] < SHOW_MS;

    for (i = 1; i < 4; i++) {
        if (s_at[i] != 0 && now - s_at[i] >= SHOW_MS) {
            SDL_memset(part[i], 0, size[i]), s_at[i] = 0;
            if (i == 1) s_list.sel = -1;
            if (i == 3) s_trade.type_sel = s_trade.choice = s_trade.marker = -1;
        }
    }
    ui_game_show("field_shop", up);
}

const UiAdapter UI_ITEMSHOP = {"field_shop", DEFS, (int)SDL_arraysize(DEFS), get, update};
