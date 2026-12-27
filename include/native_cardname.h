/* The save screen's pages: each memory card slot has NATIVE_CARD_PAGES card files of three saves each. The game
   (platform/memcard.c) and the launcher name them from here */
#ifndef NATIVE_CARDNAME_H
#define NATIVE_CARDNAME_H
#define NATIVE_CARD_PAGES 5

#ifdef NATIVE_CARD_NAMES
#include <stdio.h>
#include <string.h>

/* slot PORT's card PAGE, without .mcd: BASE, BASE-2, ... and card2, card2-2, ... (BASE-slot2 for a randomizer run's BASE) */
static inline void native_card_name(char *name, size_t n, const char *base, int port, int page) {
    int card1 = strcmp(base, "card1") == 0;
    const char *first = port != 0 && card1 ? "card2" : base, *slot2 = port != 0 && !card1 ? "-slot2" : "";

    if (page == 0) {
        snprintf(name, n, "%s%s", first, slot2);
    } else {
        snprintf(name, n, "%s%s-%d", first, slot2, page + 1);
    }
}
#endif
#endif
