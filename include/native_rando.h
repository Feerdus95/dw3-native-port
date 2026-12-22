/* The randomizer's settings and a run's name: what platform/rando.c plays with and launcher/rando.c shows. Plain C, no SDL.
   A run is its seed, its categories and its ranges; it has a memory card of its own, saves/rando-<seed>-<id>.mcd, so card1.mcd is
   never touched. Based on dmw3-randomizer by markisha64 (MIT), written anew */
#ifndef NATIVE_RANDO_H
#define NATIVE_RANDO_H

#define RANDO_VERSION 1 /* raised when the same seed would give another game */

/* the categories, in the order of the run's id: new ones go last. X(its name here and in options_list.h, its option's) */
#define RANDO_CATEGORIES(X) \
    X(ENCOUNTERS, encounters) X(BOSSES, bosses) X(PARTNERS, partners) X(TECHS, techs) X(DIGIVOLUTIONS, digivolutions) X(SHOPS, shops) \
    X(CHESTS, chests) X(CARDS, cards) X(MUSIC, music) X(BACKDROPS, backdrops) \
    X(CARDMON, cardmon) X(STATS, stats) X(RESISTS, resists) X(VITALS, vitals) X(LEVELING, leveling) X(SIGNATURES, signatures) \
    X(PRICES, prices) X(INNS, inns) X(AUCTIONS, auctions) X(BOOSTERS, boosters) X(DECK, deck) X(BATTLE_MUSIC, battle_music)
#define RANDO_CATEGORY(up, low) RC_##up,
enum { RANDO_CATEGORIES(RANDO_CATEGORY) RC_COUNT };
#undef RANDO_CATEGORY

#define RC_FIRST_IDS 10 /* these are in every id; the others only when they aren't as in RC_USUAL */
#define RC_USUAL (((1u << RC_COUNT) - 1) & ~(1u << RC_MUSIC | 1u << RC_BATTLE_MUSIC)) /* the options' defaults */

/* the ranges, in the same way: X(name, option, as usual, the categories that read it) */
#define RANDO_RANGES(X) \
    X(CHEST_BITS, chest_bits, 25, 1u << RC_CHESTS) \
    X(PRICE_MIN, price_min, 50, 1u << RC_PRICES | 1u << RC_INNS | 1u << RC_AUCTIONS | 1u << RC_CARDS) \
    X(PRICE_MAX, price_max, 150, 1u << RC_PRICES | 1u << RC_INNS | 1u << RC_AUCTIONS | 1u << RC_CARDS) \
    X(GIFT_MIN, gift_min, 100, 1u << RC_CHESTS) X(GIFT_MAX, gift_max, 8500, 1u << RC_CHESTS) \
    X(HP_MIN, hp_min, 130, 1u << RC_VITALS) X(HP_MAX, hp_max, 180, 1u << RC_VITALS) \
    X(MP_MIN, mp_min, 10, 1u << RC_VITALS) X(MP_MAX, mp_max, 200, 1u << RC_VITALS)
#define RANDO_RANGE(up, low, usual, readers) RR_##up,
enum { RANDO_RANGES(RANDO_RANGE) RR_COUNT };
#undef RANDO_RANGE
#define RANDO_USUAL(up, low, usual, readers) usual,
#define RANDO_USUAL_RANGES { RANDO_RANGES(RANDO_USUAL) } /* for an int[RR_COUNT] */

/* the bits a chest may give, the game's own amounts (MONEY_GAINS) */
#define RANDO_GIFTS { 100, 300, 600, 1000, 1600, 3000, 5000, 8500 }

static __inline__ unsigned native_rando_hash(unsigned h, unsigned word) { /* FNV-1a 32 */
    int i;

    for (i = 0; i < 32; i += 8) h = (h ^ (word >> i & 0xFF)) * 0x01000193u;
    return h;
}

/* A run with all as usual has the id it had before the later categories and ranges were options. What nothing reads isn't counted */
static __inline__ unsigned native_rando_id(unsigned seed, unsigned cats, const int range[RR_COUNT]) {
    static const int USUAL[RR_COUNT] = RANDO_USUAL_RANGES;
#define RANDO_RANGE(up, low, usual, readers) readers,
    static const unsigned READERS[RR_COUNT] = {RANDO_RANGES(RANDO_RANGE)};
#undef RANDO_RANGE
    unsigned h = 0x811C9DC5u, more = (cats ^ RC_USUAL) >> RC_FIRST_IDS;
    int i, other = more != 0;

    h = native_rando_hash(h, seed);
    h = native_rando_hash(h, cats & ((1u << RC_FIRST_IDS) - 1));
    h = native_rando_hash(h, cats >> RC_CHESTS & 1 ? (unsigned)range[RR_CHEST_BITS] : 0);
    for (i = 1; i < RR_COUNT; i++) other |= (cats & READERS[i]) && range[i] != USUAL[i];
    if (other) {
        h = native_rando_hash(h, more);
        for (i = 1; i < RR_COUNT; i++) h = native_rando_hash(h, (unsigned)(cats & READERS[i] ? range[i] : USUAL[i]));
    }
    return h;
}

/* a least over its most, as only a hand in native.ini leaves them: the other way around */
static __inline__ void native_rando_order(int range[RR_COUNT]) {
    static const unsigned char LEAST[4] = {RR_PRICE_MIN, RR_GIFT_MIN, RR_HP_MIN, RR_MP_MIN}; /* each one's most is the next */
    int i;

    for (i = 0; i < 4; i++) {
        int *r = &range[LEAST[i]], t = r[0];

        if (t > r[1]) r[0] = r[1], r[1] = t;
    }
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
