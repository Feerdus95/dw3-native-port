/* Native port: what the patched card game sources (the card battle) tell the interface theme (platform/ui_cards_duel.c) and ask it. Plain types only:
   the platform never includes the decomp's headers. Included by native.h. Bindings and screens: docs/ui-cards-duel.md. */
#ifndef NATIVE_UI_CARDS_DUEL_H
#define NATIVE_UI_CARDS_DUEL_H

/* One side's panel (CardScreen.panels) */
typedef struct {
    int shown;                    /* the panel is in, or sliding in */
    int ap, hp, deck, hand, trash, wins;
    int points[5];                /* by colour, as the panel's five: white, blue, green, red, black */
    int blink[10];                /* CardPanel.flags: 0-4 the colours, 5 the trash, 6 the deck, 7 the hand, 8 AP, 9 HP */
    int pass;                     /* its Pass sign is up */
} NativeUiDuelSide;

/* The battle screen (CARDGAME_updateScreen), every frame it runs. Texts are the game's own bytes (its text files, its language): the
   adapter decodes them. NULL: none */
typedef struct {
    NativeUiDuelSide side[2];     /* 0 the player's (at the bottom), 1 the opponent's */
    int lang;                     /* LANGUAGE: the port's own labels (packs_text) */
    const unsigned char *ap_hp;   /* "AP" and "HP" on two lines (CARDGM 0x40) */
    const unsigned char *pass;    /* "Pass" (0x3F) */
    /* the message window (CardScreen.message), while it opens, is up or confirms */
    int slot_hl[12];              /* CardSprite.highlight of the slots (0-5 the player's, 6-11 the opponent's), 0 when hidden: the theme draws it over its frames */
    int msg, place, prompt, choice; /* prompt: 0 none, 1 yes / no, 2 the program card's two, 3 the same with the first grey */
    int kind;                     /* 0 its text, 1 the score, 2 a prize, 3 the challenger */
    const unsigned char *text;    /* the message (CARDGM; the prize's "Got a Booster Pack") */
    const unsigned char *text2;   /* the score's "Win" / "Loss", the prize's item, the challenger's name */
    int num[2];                   /* the score's wins (the player's, the opponent's); [0] the challenger's level */
    const unsigned char *options; /* the prompt's rows: "Yes\nNo" (0x18) or the program card's first (0x45) */
    const unsigned char *option2; /* the program card's second (0x46); NULL: the second line of options */
    /* window 5: a title (layout 5) or the hand's hint (layout 4), while it opens or is up */
    int banner, banner_id;        /* banner: 1 a title, 2 the hint; banner_id its CARDGM string */
    int banner_y;                 /* where the game puts it (window 5's y) */
    const unsigned char *banner_text;
    /* window 2 alone (no other card window): the name of the card being played, which the theme shows by the board */
    const unsigned char *tag;
    int tag_foe;                  /* 1: the opponent's card (top), 0 the player's */
    /* the card windows 0-4 (the hand, the piles, the table): while any of 0, 1, 3, 4 opens or is up */
    int info;
    const unsigned char *header;  /* window 0: "Your Hand"...; NULL none */
    const unsigned char *name;    /* window 2: the card's name */
    const unsigned char *level;   /* window 3: its level's word */
    int count_on, count, color;   /* window 1: its points and colour (0 white .. 5 brown) */
    int stats;                    /* window 4: 0 nothing, 1 AP and HP, 2 a text (an effect, "No cards.") */
    int ap, hp;
    const unsigned char *effect;  /* window 4's text */
    /* the battle menu (CardScreen.menuState), while it opens or is up */
    int menu, menu_row;
    const unsigned char *menu_text; /* its five rows (CARDGM 0x20) */
} NativeUiDuel;
void native_ui_cards_duel(const NativeUiDuel *d);
/* 1 while the theme draws the battle in its 16:9 layout: the patched sprite drawing then moves the card rows to the theme's slots */
int native_ui_duel_wide(void);
/* Called while the game reads a button that opens the battle menu (Circle, or Start): the theme says so on screen */
void native_card_menu_listen(void);
/* 1 while the battle menu has taken the board away (its Hand, Field and Trash rows, or the game's own drawing) */
extern int g_card_menu_hidden;

#endif
