/* Native port: what the patched card game sources (the card folders, the deck editor, the name entry, the album, the duel's folder choice) tell
   the interface theme (platform/ui_cards_deck.c) and ask it. Plain types only: the platform never includes the decomp's headers. Included by
   native.h. The patches push one NativeUiDeck every frame one of the screens is up; the theme screen shows while they keep coming and the game's
   own panels, cards and windows are not drawn. Docs: docs/ui-cards-deck.md. */
#ifndef NATIVE_UI_CARDS_DECK_H
#define NATIVE_UI_CARDS_DECK_H

#define NUD_FOLDERS 3 /* the three decks (GAME.decks) */
#define NUD_COLORS 6  /* the card colours */
#define NUD_DECK 40   /* a deck's cards */
#define NUD_ROWS 8    /* the editor list's page */
#define NUD_SLOTS 10  /* the name entry's characters */
#define NUD_KEYS 75   /* the keyboard's character keys: three blocks of 5 x 6 (the third 5 x 3) */
#define NUD_PAGE 12   /* the album's page */

/* The theme screen a push asks for */
enum { NUD_NONE, NUD_FOLDERS_SCREEN, NUD_EDITOR, NUD_NAME, NUD_ALBUM, NUD_SCREENS };

/* The keyboard's keys past the characters (NativeUiDeck.key_sel) */
enum { NUD_KEY_DELETE = NUD_KEYS, NUD_KEY_SPACE, NUD_KEY_LEFT, NUD_KEY_RIGHT, NUD_KEY_END };

typedef struct {
    int screen;                           /* NUD_* */
    int bg, bg_scroll;                    /* the overlays' scrolling backdrop (1 the deck editor's and album's, 0 in the duel), 0..95 */
    int lang;                             /* LANGUAGE: the keyboard's word keys are pictures per language */
    char title[48], hint[48];             /* the title band and the help beside it (UTF-8, the game's texts) */
    int title_on;                         /* the title band is open */

    /* the folders (STCRDDEK's first screen, and the duel's choice before it starts) */
    int battle;                           /* 1: the duel's choice */
    char folder[NUD_FOLDERS][24];         /* the decks' names */
    int folder_count[NUD_FOLDERS][NUD_COLORS]; /* how many cards of each colour */
    int folder_open[NUD_FOLDERS];         /* the row is open */
    int sel, chosen;                      /* the row the cursor is on, the one picked (-1 none) */
    int options;                          /* the two options' panel is up */
    char option[2][32];                   /* edit, change the name */
    int option_sel;

    /* the editor */
    int mode;                             /* 0 the deck's grid, 1 the list of the cards owned */
    int open;                             /* the mode's panels are open */
    char name[24];                        /* the deck's name */
    int count[NUD_COLORS];                /* its cards by colour */
    int card[NUD_DECK];                   /* its cards' ids */
    int dealt;                            /* the cards laid out so far (one a frame as their pictures load) */
    int cell, cursor;                     /* the grid's cell under the cursor, the cursor is shown */
    int info;                             /* the info panel (R1) is open */
    char hint_info[40];                   /* R1's text ("R1: Explain card"): the theme shows it without the key, after the key's prompt */
    char hint_sort[40], hint_back[40];
    int has_card;                         /* the card below is set */
    int card_id;                          /* the card the panels show: the grid's or the list's under the cursor, the album's (its colour,
                                             kind and numbers come from the disc: ui_card_info) */
    char card_name[40];
    char card_effect[2][80];
    char card_packs[192];                 /* the album: the boosters it comes in ("Booster 02a, 3b"), or that none has it */
    int copies;                           /* the album: how many the player has */
    /* card_rarities (native_cards.h) */
    int ranks;                            /* the option */
    int rank[NUD_DECK], tile_rank[NUD_PAGE], card_rank; /* the ranks of card, tile_id and card_id */
    int tile_fuse[NUD_PAGE];              /* 1: the slot's card can be fused */
    int fuse_on;                          /* the album's fusion: 0 none (the last rank), 1 too few copies, 2 it can be done, 3 it asks, 4 done,
                                             5 it asks for all of them, 6 showing what that fused */
    int can_all;                          /* square can fuse all */
    char fuse_all[32];                    /* its name */
    int fuse_need;                        /* the copies the next rank needs, those that stay too */
    int fuse_few;                         /* cross was pressed without enough of them, until the cursor moves */
    char fuse[64];                        /* what is missing, cross's action, the question or the news, by fuse_on */
    char fuse_title[32], fuse_keep[48], fuse_yes[16], fuse_no[16];
    int reveal;                           /* the card under the cursor has just been fused: the reveal's step + 1, 0 none */
    char x_label[8], ap_label[8], hp_label[8];
    int list_n;                           /* the list's page: its rows */
    int list_id[NUD_ROWS], list_count[NUD_ROWS];
    char list_name[NUD_ROWS][40];
    int list_sel, list_top, list_total;   /* the row under the cursor, the first row's place in the list, the list's length */
    int grey;                             /* the cursor is frozen (the message is up) */
    int message;                          /* the four copies message is up */
    char msg[2][64];

    /* the name entry */
    char slot[NUD_SLOTS][8];              /* the name's characters */
    int name_cursor, name_max;
    char key[NUD_KEYS][8];                /* the character keys, by block, row and column */
    int key_sel;                          /* 0..74 a character key, NUD_KEY_* the others, -1 none */
    int keyboard;                         /* the keyboard takes input */
    int name_error;                       /* "that name can't be used" is up */
    char name_msg[64];

    /* the album */
    int page, pages;                      /* from 1 */
    int has_prev, has_next;
    char slash[8];
    int tile_id[NUD_PAGE], tile_seen[NUD_PAGE];
    int tiles;                            /* the page's slots with a card (the last page has fewer) */
    int slot_sel;                         /* the slot under the cursor, -1 none */
} NativeUiDeck;

void native_ui_deck(const NativeUiDeck *d);


#endif
