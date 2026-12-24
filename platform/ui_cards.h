/* Card games for the UI themes: the cards' data and pictures read from the player's disc, and the key / button prompts every card screen
   shows. The three adapters (ui_cards_deck.c: folders, deck editor, name, album; ui_cards_shop.c: the shop and the packs; ui_cards_duel.c: the
   card battle) share it. Pictures: images "disc:cards/<id>" (32x32) in a theme, UiTex values in a binding. */
#ifndef DW3_UI_CARDS_H
#define DW3_UI_CARDS_H

#include "ui.h"
#include "../include/native_cards.h"

#define UI_CARDS 315 /* card ids run 1..315 (the files hold 320 images) */

/* A card's header (CardImage of the decomp, gfx.h) */
typedef struct {
    int color;  /* 1..6 */
    int ap, hp; /* Digimon cards */
    int kind;   /* CARD_KINDS[CardImage.kind]: 0 a Digimon card, 1 and 2 the other kinds (see decomp/engine/gfx/card_drawer.c, card_battle) */
    int points; /* what it adds to its colour */
    int level;  /* a Digimon's, 2-5; 0 on the other cards */
    int rank;   /* by strength, from 1 the strongest */
} UiCardInfo;

int ui_card_info(int id, UiCardInfo *out); /* 0: no such card, or no disc data */
UiTex *ui_card_art(int id);                /* its picture, 32x32, made once; NULL: none. Transparent where the game's CLUT is 0 */
UiTex *ui_prompt_tex(int bit);             /* the prompt of a pad bit (8 L2, 9 R2, 10 L1, 11 R1, 12 triangle, 13 circle, 14 cross, 15 square) as the keys or pad
                                              in use show it, 48x48 (the same the rest of the menus draw); NULL: none, use controls_shoulder_text */
UiTex *ui_card_fx(int fx);                 /* a ranked card's look (native_cards.h) as it is now; NULL for rank 0 */
const char *ui_shoulder_text(int k);       /* L1 (0), R1 (1), L2 (2) or R2 (3) as the keys or pad in use name it */

/* "disc:<kind>/<spec>" pictures (ui_disc.c asks): cards/<id>, and the three card screens' own sprites */
uint8_t *ui_cards_image(const char *spec, int *w, int *h); /* SDL_free it */
uint8_t *ui_deck_image(const char *spec, int *w, int *h);  /* "disc:deck/...": ui_cards_deck_disc.c */
uint8_t *ui_shop_image(const char *spec, int *w, int *h);  /* "disc:shop/...": ui_cards_shop_disc.c */
uint8_t *ui_duel_image(const char *spec, int *w, int *h);  /* "disc:duel/...": ui_cards_duel_disc.c */

#endif
