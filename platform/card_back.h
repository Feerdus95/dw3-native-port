/* The back of the cards: Digimon Digital Card Battle's, in the place of the game's green one (card_back.c) */
#ifndef DW3_CARD_BACK_H
#define DW3_CARD_BACK_H

#include <stdint.h>

#define CARD_BACK_W 40
#define CARD_BACK_H 46

void card_back_load(uint16_t *vram, int x, int y, int w, int h); /* the w x h image at (x, y) of a VRAM (1024 a row) just came: if it is a card screen's, its back is replaced */
uint32_t card_back_at(int x, int y);                             /* a texel, 0xRRGGBB; -1 at the cut corners */

#endif
