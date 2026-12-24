/* Native port: what the patched card shop (patches/src/cardgame/card_packs: shop.c, buy.c, pack_open.c) tells the interface theme
   (platform/ui_cards_shop.c, screens "cards_shop", "cards_shop_buy" and "cards_shop_packs"). Plain types only: the platform never includes
   the decomp's headers. Included by native.h. Each part is pushed every frame its task runs; a screen shows while its pushes keep coming.
   Texts are UTF-8 from the game's own text files (its language). docs/ui-cards-shop.md */
#ifndef NATIVE_UI_CARDS_SHOP_H
#define NATIVE_UI_CARDS_SHOP_H

#define NUCS_PACKS 8 /* a page of the bag's card packs */

/* The card under a cursor (the buy screen's, the opened pack's) */
typedef struct {
    int id;                        /* 1..314; 0 none */
    char name[40];
    int kind;                      /* 0 a Digimon card, 1 and 2 the other kinds (CardDrawer.getKind) */
    int color;                     /* 1..6 */
    int points;                    /* what a Digimon card adds to its colour */
    int stats;                     /* 1: its AP and HP are shown (a Digimon card without a text) */
    int ap, hp;
    int lines;                     /* its text's lines (0..2): an option card's, or one of the five Digimon cards that have one */
    char text[2][72];
    int owned;                     /* how many the player has (GAME.cards) */
    char x_label[8], ap_label[8], hp_label[8]; /* the game's "X", "AP", "HP" (TEXT_CARD_SHOP 8, 0x11, 0x12) */
} NativeUiCardInfo;

/* The shop's own task (STCRDSHP_drawShop): the title, the money and the three options */
typedef struct {
    char title[48];                /* the shop's name (TEXT_SHOP_NAMES) */
    char money_label[16];          /* "BIT" */
    int money;
    int top;                       /* 1: the title's and the money's panels are open */
    int menu;                      /* 1: the options' panel is open, with its texts */
    int options;                   /* 3, or 4 with sell_cards */
    char option[4][40];            /* buy, (sell,) open a pack, edit the folders */
    int cursor;                    /* 0..options - 1 */
    int grey;                      /* 1: the cursor waits, grey (the message below is up) */
    int notice;                    /* 1: "no packs" is up */
    char notice_text[48];
    char help[64];                 /* "[triangle] Button: Back" */
    int leaving;                   /* 1: the screen fades to black (to the deck editor or the field) */
    int scroll;                    /* the scrolling background's offset, 0..95, down and right (the theme fills the sides of a 16:9 view with it) */
} NativeUiCardShop;
void native_ui_cardshop(const NativeUiCardShop *s);

/* The screen to buy cards (STCRDSHP_drawBuy) */
typedef struct {
    int info;                      /* 1: the card's panel is open, with its texts */
    NativeUiCardInfo card;
    char price_label[16];          /* "BIT" */
    int price;
    int page, pages;               /* from 1; the stock's pages of six */
    int dialog;                    /* 0 none, 1 the price with buy / no, 2 a message (not enough money, nine of it already) */
    char dialog_text[48];
    char yes[16], no[16];
    int choice;                    /* 0 buy, 1 no */
    char help[64];
} NativeUiCardBuy;
void native_ui_cardshop_buy(const NativeUiCardBuy *b);

/* The screen to open a pack (STCRDSHP_drawPackOpen) */
typedef struct {
    int list;                      /* 1: the page of packs is open */
    int count;                     /* the page's packs */
    char pack[NUCS_PACKS][40];     /* their names (TEXT_ITEM_NAMES) */
    int sel;                       /* the one under the cursor on the page, -1 none */
    int page, pages;               /* from 1 */
    int chosen;                    /* 1: the pack under the cursor's panel is open */
    char chosen_name[40];
    int chosen_count;              /* how many the bag holds */
    char x_label[8];
    int help;                      /* 1: the help's panel is open */
    char help_text[2][64];         /* "Open which booster?" or "Opened booster.", then "[triangle] Button: Back" */
    int opened;                    /* 1: a pack's six cards are out and their panel is open */
    int seen;                      /* 1: the card under the cursor has been seen (else the game shows nothing of it) */
    int rank;                      /* its rank (native_cards.h), 0 none */
    NativeUiCardInfo card;
} NativeUiCardPacks;
void native_ui_cardshop_packs(const NativeUiCardPacks *p);

#endif
