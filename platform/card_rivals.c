/* card_rebalance: Netska's decks for the six last card duellists (Duel Island, LV 87-92). Only the cards that change are
   here: the rest of each deck, its draw order, level and prize are the disc's (file 1956, FILE_CARDGAME_OPPONENTS) */
#include <string.h>

extern int g_card_rebalance;

static const struct {
    unsigned char entry, slot;
    unsigned short card; /* the id plus one, as in the file */
    unsigned char kind;  /* how the computer plays it (CardDeckCard.kind) */
} SWAPS[] = {
    /* Keith */
    {145, 4, 2, 3}, {145, 5, 190, 2}, {145, 7, 35, 1}, {145, 21, 194, 2}, {145, 25, 40, 3},
    /* Tamer Poemy */
    {149, 6, 38, 1}, {149, 28, 38, 1}, {149, 29, 38, 1}, {149, 30, 61, 2}, {149, 35, 61, 2},
    /* Tamer Bomujii */
    {153, 2, 190, 2}, {153, 8, 190, 2}, {153, 11, 40, 3}, {153, 14, 40, 3}, {153, 17, 40, 3},
    /* Tamer Haruka */
    {157, 5, 67, 2}, {157, 15, 40, 3}, {157, 24, 40, 3}, {157, 30, 40, 3}, {157, 31, 5, 1}, {157, 32, 5, 1}, {157, 33, 67, 2}, {157, 34, 63, 2}, {157, 39, 63, 2},
    /* Tamer Alice */
    {159, 12, 40, 3}, {159, 15, 40, 3}, {159, 23, 29, 1}, {159, 28, 29, 1}, {159, 38, 30, 3},
    /* Tamer Pierre */
    {161, 2, 105, 2}, {161, 18, 40, 3}, {161, 19, 40, 3}, {161, 21, 105, 2}, {161, 30, 11, 1}, {161, 33, 11, 1}, {161, 34, 106, 2}, {161, 35, 11, 1},
};

/* The opponent of entry `entry` as the battle loads it: the file's own, or a copy with Netska's cards */
const void *native_card_rivals(const void *opponent, int entry) {
    static unsigned char s_copy[0xD0]; /* sizeof(CardOpponent) */
    unsigned i;

    if (!g_card_rebalance) {
        return opponent;
    }
    memcpy(s_copy, opponent, sizeof s_copy);
    for (i = 0; i < sizeof SWAPS / sizeof SWAPS[0]; i++) {
        if (SWAPS[i].entry == entry) {
            unsigned char *c = s_copy + SWAPS[i].slot * 4;

            c[0] = (unsigned char)SWAPS[i].card, c[1] = (unsigned char)(SWAPS[i].card >> 8), c[3] = SWAPS[i].kind;
        }
    }
    return s_copy;
}
