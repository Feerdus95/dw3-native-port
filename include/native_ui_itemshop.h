/* Native port: what the patched item shop (patches/src/menus/item_shop: shop.c, item_list.c, info.c, trade.c) tells the interface theme
   (platform/ui_itemshop.c, screen "field_shop"). Plain types only: the platform never includes the decomp's headers. Included by native.h.
   Each part is pushed every frame its task draws; it shows while its pushes keep coming. Texts are what the game's own text windows hold
   (UTF-8), empty when the window is not shown. docs/ui-item-shop.md */
#ifndef NATIVE_UI_ITEMSHOP_H
#define NATIVE_UI_ITEMSHOP_H

/* 1: the theme draws the shop on the 16:9 canvas: the partners' comparison is always up there, and its button does nothing */
int native_ui_itemshop_wide(void);

#define NUIS_ROWS 14 /* a page of the item list: 8 buying, 14 selling */

/* The shop's own task: the title, the money and buy / sell */
typedef struct {
    char title[48], money_label[16], money[16], buy[32], sell[32], help[64];
    int choice; /* 0 buy, 1 sell; -1 no cursor */
    int scroll; /* the scrolling background's offset, 0..95 */
} NativeUiItemShop;
void native_ui_itemshop(const NativeUiItemShop *s);

/* The item list */
typedef struct {
    int open, selling, count; /* the page's items */
    char name[NUIS_ROWS][40];
    int icon[NUIS_ROWS];      /* the category's frame of the menu sprites */
    int sel, grey;            /* the one under the cursor on the page (-1 none); 1: the cursor waits */
    char page[8], slash[4], pages[8];
    int has_prev, has_next;
} NativeUiItemList;
void native_ui_itemshop_list(const NativeUiItemList *l);

/* A partner's column of the details' second page */
typedef struct {
    char name[24];
    int grey;          /* 1: cannot equip the item */
    char arrow[2][8];  /* between the two changes of the slot's own stats */
    char value[8][8];  /* as the game's: 0 and 1 now, 2 and 3 with the item, 4..7 the other stats it changes */
    int color[8];      /* their palettes: 0 white, 1 better, 5 worse, 6 under a penalty */
    int icon[6];       /* the stats' icons (frames of the menu sprites), 0 none */
} NativeUiShopPartner;

/* The details of the item under the cursor */
typedef struct {
    int open, desc_open, stats_open, icon, party;
    char name[40], eq_label[24], eq[8], own_label[24], own[8], price_label[12], price[16];
    char desc1[80], desc2[80], kind[32], hint[64];
    NativeUiShopPartner partner[3];
} NativeUiShopInfo;
void native_ui_itemshop_info(const NativeUiShopInfo *i);

/* The buying and the selling dialogs */
typedef struct {
    char type[4][32];  /* selling: the four kinds of items */
    int type_sel;      /* -1 none */
    char qty_label[64], times[8], qty[8];
    int up, down;      /* the quantity can go up, down */
    char total[96], yes[24], no[24];
    int choice;        /* 0 yes, 1 no; -1 no cursor */
    char message[64];  /* selling's */
    int marker;        /* the partner to equip on; -1 none */
} NativeUiShopTrade;
void native_ui_itemshop_trade(const NativeUiShopTrade *t);

#endif
