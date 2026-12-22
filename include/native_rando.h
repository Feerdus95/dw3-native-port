/* The randomizer's settings and a run's name: what platform/rando.c plays with and launcher/rando.c shows. Plain C, no SDL.
   A run is its seed, its categories and the share of bits in the chests; it has a memory card of its own, saves/rando-<seed>-<id>.mcd,
   so card1.mcd is never touched. Based on dmw3-randomizer by markisha64 (MIT), written anew */
#ifndef NATIVE_RANDO_H
#define NATIVE_RANDO_H

#define RANDO_VERSION 1 /* raised when the same seed would give another game */

/* the categories, in the order of options_list.h's rows and of the run's id: new ones go last */
enum { RC_ENCOUNTERS, RC_BOSSES, RC_PARTNERS, RC_TECHS, RC_DIGIVOLUTIONS, RC_SHOPS, RC_CHESTS, RC_CARDS, RC_MUSIC, RC_BACKDROPS, RC_COUNT };

static __inline__ unsigned native_rando_id(unsigned seed, unsigned cats, int chest_bits) { /* FNV-1a 32 */
    unsigned w[3], h = 0x811C9DC5u;
    int i;

    w[0] = seed, w[1] = cats, w[2] = cats >> RC_CHESTS & 1 ? (unsigned)chest_bits : 0;
    for (i = 0; i < 12; i++) {
        h = (h ^ (w[i / 4] >> i % 4 * 8 & 0xFF)) * 0x01000193u;
    }
    return h;
}

/* "rando-<seed>-<id>", the base of the run's files in saves/. OUT has room for 32 */
static __inline__ void native_rando_base(char *out, unsigned seed, unsigned id) {
    static const char HEX[] = "0123456789ABCDEF", PRE[] = "rando-";
    int i, n = 0;

    for (i = 0; PRE[i]; i++) out[n++] = PRE[i];
    for (i = 28; i >= 0; i -= 4) out[n++] = HEX[seed >> i & 15];
    out[n++] = '-';
    for (i = 28; i >= 0; i -= 4) out[n++] = HEX[id >> i & 15];
    out[n] = 0;
}

#endif
