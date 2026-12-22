/* The randomizer's economy (rando.h): what the item shops sell and every item's price, the inns' prices, the card shops, the card packs and
   the starter deck; and by stage, the random battles' backdrops and the music.
   After dmw3-randomizer's rand/shops.rs, card_game.rs and maps.rs (markisha64, MIT), written anew. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "stage_tables.h"
#include "rando.h"

/* The game's tables, as dw3_decomp has them (game_state.h, item_shop.h, card_packs.h, inn.c) */
typedef struct {
    void *data;
    uint16_t price, sell; /* 0: not sold by the shops; not bought by them */
    uint8_t kind, type;
} Item;
typedef struct {
    int32_t count;
    int16_t *items; /* up to 0 */
} Shop;
typedef struct {
    int32_t mode;
    int16_t name, price;
} Inn;
typedef struct {
    int16_t card, price;
} CardPrice;
typedef struct {
    int32_t shop, count; /* the count is made as the shop opens */
    int16_t *cards;      /* up to 0 */
} CardShop;
typedef struct {
    int32_t item;
    int32_t *slots[6]; /* PACK_CARDS each, some of them more than once */
} CardPack;
extern Item ITEMS[]; /* from item 1 */
extern Shop STITSHOP_shops[];
extern int32_t STITSHOP_shopNames[];
extern Inn INNS[];                  /* up to mode 0 */
extern CardPrice STCRDSHP_prices[]; /* up to card 0 */
extern CardShop STCRDSHP_stocks[];  /* up to shop -1 */
extern CardPack STCRDSHP_packs[];   /* up to item 0 */
extern int32_t STARTER_DECK[];

#define ITEM_COUNT 402
#define SHOPS 30 /* the 31st is a list of the key items, no shop of the game's */
#define SHOP_MOST 40 /* the longest of the game's has 32; a shop keeps its length */
#define CARDS 314
#define PACK_CARDS 16
#define DECK 40
#define CARD_FILE 0x7F6 /* the first of five, CARD_FILE_CARDS records of CARD_BYTES each */
#define CARD_FILE_CARDS 64
#define CARD_BYTES 0x62C

/* What stays in its own shop, as the player would have no other way to it: the recovery items, the Fishing Pole's part (checkItemSet) and the
   parts of the five Epic Weapons, which the Digilog also names the shops of */
static int stays(int item) {
    static const uint8_t EPIC_PARTS[] = {0x63, 0x71, 0x7D, 0x8A, 0x96}; /* three of each: Mirage Hall's, the two cities', Wedge's */

    for (int i = 0; i < 5; i++) {
        if (item >= EPIC_PARTS[i] && item < EPIC_PARTS[i] + 3) {
            return 1;
        }
    }
    return (item >= 0x2B && item <= 0x2D) || item == 0xA7;
}

/* A bag of N different values: each comes out once before any does again, but for the ones the list being filled has already */
typedef struct {
    RandoRng rng;
    int *v, n, at;
} Bag;

static int in_list(const int16_t *list, int n, int value) {
    for (int i = 0; i < n; i++) {
        if (list[i] == value) {
            return 1;
        }
    }
    return 0;
}

/* The next value LIST (N long) doesn't have; 0 when it has them all */
static int draw(Bag *b, const int16_t *list, int n) {
    if (b->at >= b->n) {
        rando_shuffle(&b->rng, b->v, b->n);
        b->at = 0;
    }
    for (int i = b->at; i < b->n; i++) {
        int value = b->v[i];

        if (!in_list(list, n, value)) {
            b->v[i] = b->v[b->at];
            b->v[b->at++] = value;
            return value;
        }
    }
    /* the rest of the bag is all in the list: one that was out already */
    for (int i = 0, from = rando_below(&b->rng, b->n); i < b->n; i++) {
        int value = b->v[(from + i) % b->n];

        if (!in_list(list, n, value)) {
            return value;
        }
    }
    return 0;
}

/* PRICE at the run's least to most %, to tens from 100 on */
static int vary(RandoRng *r, int price, int most) {
    int p = price * rando_range(r, g_rando.range[RR_PRICE_MIN], g_rando.range[RR_PRICE_MAX]) / 100;

    if (p >= 100) {
        p -= p % 10;
    }
    return p < 1 ? 1 : p > most ? most : p;
}

/* One price an item in every shop, and half of it to sell, as the game's: buying to sell never pays */
static void item_prices(void) {
    RandoRng r;

    rando_seed(&r, g_rando.seed, "item prices");
    for (int i = 0; i < ITEM_COUNT; i++) {
        Item *it = &ITEMS[i];

        if (it->price != 0) {
            it->price = (uint16_t)vary(&r, it->price, 65000);
            it->sell = it->sell != 0 ? it->price / 2 : 0;
        } else if (it->sell != 0) { /* only found or dropped */
            it->sell = (uint16_t)vary(&r, it->sell, 32500);
        }
    }
}

static void item_shops(void) {
    Bag bag = {.v = native_must(malloc(ITEM_COUNT * sizeof(int)), "the shops' goods")};
    uint8_t seen[ITEM_COUNT + 1] = {0};

    /* the goods: all that the game's own shops sell, so no key item nor a one-time reward */
    for (int s = 0; s < SHOPS; s++) {
        for (int i = 0; i < STITSHOP_shops[s].count; i++) {
            int item = STITSHOP_shops[s].items[i];

            if (item > 0 && item <= ITEM_COUNT && ITEMS[item - 1].price != 0 && !stays(item)) {
                seen[item] = 1;
            }
        }
    }
    for (int item = 1; item <= ITEM_COUNT; item++) {
        if (seen[item]) {
            bag.v[bag.n++] = item;
        }
    }
    bag.at = bag.n; /* shuffled at the first one drawn */
    rando_seed(&bag.rng, g_rando.seed, "item shops");
    for (int s = 0; s < SHOPS; s++) {
        Shop *shop = &STITSHOP_shops[s];
        int16_t list[SHOP_MOST];
        char name[64]; /* a copy: rando_text keeps one file at a time, so all the items' come after it */
        int n = 0, most = shop->count < SHOP_MOST ? shop->count : SHOP_MOST;

        for (int i = 0; i < shop->count && n < most; i++) {
            if (stays(shop->items[i])) {
                list[n++] = shop->items[i];
            }
        }
        while (n < most) {
            int item = draw(&bag, list, n);

            if (item == 0) {
                break;
            }
            list[n++] = (int16_t)item;
        }
        /* in the game's order, by id: weapons with weapons */
        for (int i = 1; i < n; i++) {
            for (int j = i; j > 0 && list[j - 1] > list[j]; j--) {
                int16_t t = list[j];

                list[j] = list[j - 1], list[j - 1] = t;
            }
        }
        if (n == 0) {
            continue;
        }
        memcpy(shop->items, list, n * sizeof *list);
        shop->items[n] = 0;
        shop->count = n;
        SDL_strlcpy(name, rando_text(RT_SHOPS, STITSHOP_shopNames[s]), sizeof name);
        for (int i = 0; i < n; i++) {
            rando_note("Item shops", "%s (%d): %s, %d bits", name, s, rando_text(RT_ITEMS, list[i]), ITEMS[list[i] - 1].price);
        }
    }
    free(bag.v);
}

static void inns(void) {
    RandoRng r;

    rando_seed(&r, g_rando.seed, "inns");
    for (Inn *inn = INNS; inn->mode != 0; inn++) {
        inn->price = (int16_t)vary(&r, inn->price, 9999);
        rando_note("Inns", "%s (%03X): %d bits for each partner", rando_text(RT_INNS, inn->name), (unsigned)inn->mode, inn->price);
    }
}

/* 1 to CARDS, shuffled */
static int *all_cards(RandoRng *r, const char *tag) {
    int *v = native_must(malloc(CARDS * sizeof(int)), "the cards");

    for (int i = 0; i < CARDS; i++) {
        v[i] = i + 1;
    }
    rando_seed(r, g_rando.seed, tag);
    rando_shuffle(r, v, CARDS);
    return v;
}

/* As many cards on sale as in the game, each with a price: STCRDSHP_getPrice knows no other */
static void card_shops(void) {
    RandoRng r;
    int n = 0, *cards = all_cards(&r, "card prices");
    Bag bag = {.v = cards};

    for (CardPrice *p = STCRDSHP_prices; p->card != 0 && n < CARDS; p++) {
        p->card = (int16_t)cards[n++];
        p->price = (int16_t)vary(&r, p->price, 30000);
    }
    bag.n = bag.at = n;
    rando_seed(&bag.rng, g_rando.seed, "card shops");
    for (CardShop *s = STCRDSHP_stocks; s->shop != -1; s++) {
        for (int i = 0; s->cards[i] != 0; i++) {
            int card = draw(&bag, s->cards, i);

            if (card == 0) {
                s->cards[i] = 0; /* fewer cards on sale than the shop has room for */
                break;
            }
            s->cards[i] = (int16_t)card;
            for (CardPrice *p = STCRDSHP_prices; p->card != 0; p++) {
                if (p->card == card) {
                    rando_note("Card shops", "Card shop %d: %s, %d bits", s->shop, rando_text(RT_CARDS, card), p->price);
                }
            }
        }
    }
    free(cards);
}

/* Each slot's cards for others, one for one: a card that was in it three times is still three times as likely */
static void card_packs(void) {
    RandoRng r;
    int *cards = all_cards(&r, "card packs");

    for (CardPack *p = STCRDSHP_packs; p->item != 0; p++) {
        for (int s = 0; s < 6; s++) {
            int32_t was[PACK_CARDS], *slot = p->slots[s];
            int kinds = 0, done = 0;

            for (CardPack *q = STCRDSHP_packs; q <= p && !done; q++) { /* a list two slots share changes once */
                for (int k = 0; k < (q == p ? s : 6); k++) {
                    done |= q->slots[k] == slot;
                }
            }
            if (done) {
                continue;
            }
            memcpy(was, slot, sizeof was);
            rando_shuffle(&r, cards, CARDS);
            for (int i = 0; i < PACK_CARDS; i++) {
                int j = 0;

                while (was[j] != was[i]) {
                    j++;
                }
                slot[i] = j < i ? slot[j] : cards[kinds++];
            }
        }
    }
    free(cards);
    for (CardPack *p = STCRDSHP_packs; p->item != 0; p++) {
        char name[64], line[PACK_CARDS * 72];

        SDL_strlcpy(name, rando_text(RT_ITEMS, p->item), sizeof name);
        for (int s = 0; s < 6; s++) {
            line[0] = 0;
            for (int i = 0; i < PACK_CARDS; i++) {
                int times = 0, first = 1;

                for (int j = 0; j < PACK_CARDS; j++) {
                    times += p->slots[s][j] == p->slots[s][i];
                    first &= j >= i || p->slots[s][j] != p->slots[s][i];
                }
                if (first) {
                    size_t at = strlen(line);

                    SDL_snprintf(line + at, sizeof line - at, "%s%s %d/16", at ? ", " : "", rando_text(RT_CARDS, p->slots[s][i]), times);
                }
            }
            rando_note("Card packs", "%s, card %d: %s", name, s + 1, line);
        }
    }
}

/* The deck's cards for others of the same colour and level (0 for an option card), so it can still be played: a card costs points of its
   colour, which the deck's own cards give */
static void starter_deck(void) {
    RandoRng r;
    int *cards = all_cards(&r, "starter deck");
    uint16_t group[CARDS + 1] = {0};
    int32_t was[DECK];
    int known = 0;

    for (int f = 0; f * CARD_FILE_CARDS < CARDS; f++) {
        uint8_t *data = NULL;
        long size = native_read_raw(CARD_FILE + f, &data);

        for (int i = 0; i < CARD_FILE_CARDS && f * CARD_FILE_CARDS + i < CARDS && (i + 1L) * CARD_BYTES <= size; i++) {
            group[f * CARD_FILE_CARDS + i + 1] = (uint16_t)(data[i * CARD_BYTES] << 8 | data[i * CARD_BYTES + 6]);
            known++;
        }
        free(data);
    }
    memcpy(was, STARTER_DECK, sizeof was);
    for (int i = 0; i < DECK && known == CARDS; i++) {
        int j = 0, k = 0;

        while (was[j] != was[i]) {
            j++;
        }
        if (j < i) {
            STARTER_DECK[i] = STARTER_DECK[j];
            continue;
        }
        while (k < CARDS && (cards[k] == 0 || group[cards[k]] != group[was[i]])) {
            k++;
        }
        if (k < CARDS) { /* there is always one: the card itself is in its group, and each is taken once */
            STARTER_DECK[i] = cards[k];
            cards[k] = 0;
        }
    }
    free(cards);
    for (int i = 1; i < DECK; i++) { /* by number, as the game's */
        for (int j = i; j > 0 && STARTER_DECK[j - 1] > STARTER_DECK[j]; j--) {
            int32_t t = STARTER_DECK[j];

            STARTER_DECK[j] = STARTER_DECK[j - 1], STARTER_DECK[j - 1] = t;
        }
    }
    for (int i = 0; i < DECK; i++) {
        rando_note("Starter deck", "%s", rando_text(RT_CARDS, STARTER_DECK[i]));
    }
}

void rando_economy_apply(void) {
    if (rando_has(RC_PRICES)) {
        item_prices();
    }
    if (rando_has(RC_SHOPS)) {
        item_shops();
    }
    if (rando_has(RC_INNS)) {
        inns();
    }
    if (rando_has(RC_CARDS)) {
        card_shops();
    }
    if (rando_has(RC_BOOSTERS)) {
        card_packs();
    }
    if (rando_has(RC_DECK)) {
        starter_deck();
    }
}

/* --- by stage --- */

/* dw3_decomp's MUSIC(bank, n): track n of a sound bank */
#define MUSIC(bank, n) (0x60000000 | (bank) << 18 | (n))
#define MUSIC_BANK(music) ((music) >> 18 & 0x7F)

typedef struct {
    int32_t music;
    const char *name; /* where the game plays it (sound.h) */
} Tune;

/* The fields' (but the crises', MUSIC(0x1F, 0): field.c's post-game looks for it to put the city's own back) */
static const Tune FIELD_TUNES[] = {
    {MUSIC(0x04, 0), "Asuka City"},       {MUSIC(0x05, 0), "Admin Center"},      {MUSIC(0x06, 0), "Sewers"},
    {MUSIC(0x07, 0), "Inns and shops"},   {MUSIC(0x08, 0), "Lamb Chop"},         {MUSIC(0x09, 0), "Central Park"},
    {MUSIC(0x0A, 0), "Duel Island"},      {MUSIC(0x0B, 0), "Protocol Ruins"},    {MUSIC(0x0C, 0), "Seiryu City"},
    {MUSIC(0x0D, 0), "Undersea Base"},    {MUSIC(0x0E, 0), "Stations"},          {MUSIC(0x0F, 0), "Shaman House"},
    {MUSIC(0x10, 0), "Reliability Spot"}, {MUSIC(0x11, 0), "Jungle Shrine"},     {MUSIC(0x12, 0), "Suzaku City"},
    {MUSIC(0x13, 0), "Bug Maze"},         {MUSIC(0x14, 0), "Badlands"},          {MUSIC(0x15, 0), "Secret Room"},
    {MUSIC(0x16, 0), "Mirage Hall"},      {MUSIC(0x17, 0), "Byakko City"},       {MUSIC(0x18, 0), "Legendary Gym"},
    {MUSIC(0x19, 0), "Dungeons"},         {MUSIC(0x1A, 0), "Genbu City"},        {MUSIC(0x1B, 0), "Online Center"},
    {MUSIC(0x1C, 0), "Gunslinger"},       {MUSIC(0x1D, 0), "Seabed"},            {MUSIC(0x1E, 0), "Circuit Board"},
    {MUSIC(0x29, 0), "Street Corner"},    {MUSIC(0x29, 1), "Street Corner 2"},   {MUSIC(0x29, 2), "Street Corner 3"},
    {MUSIC(0x29, 3), "Street Corner 4"},  {MUSIC(0x2A, 0), "A.o.A Headquarters"}, {MUSIC(0x2B, 0), "Control Room"},
    {MUSIC(0x2C, 0), "Water Tunnel"},     {MUSIC(0x2D, 0), "Wire Forest"},       {MUSIC(0x2E, 0), "Wind Prairie"},
    {MUSIC(0x2F, 0), "Tyranno Valley"},   {MUSIC(0x30, 0), "Gale Tower"},        {MUSIC(0x31, 0), "Forest Inn's basement"},
    {MUSIC(0x32, 0), "Protocol Forest"},  {MUSIC(0x33, 0), "Digimon Lab"},       {MUSIC(0x34, 0), "Swamps"},
    {MUSIC(0x35, 0), "Ether Jungle"},     {MUSIC(0x36, 0), "Shell Beach"},       {MUSIC(0x37, 0), "UG Lake"},
    {MUSIC(0x38, 0), "Deserts"},          {MUSIC(0x39, 0), "Dum Dum Factory"},   {MUSIC(0x3A, 0), "West Sector's sewers"},
    {MUSIC(0x3B, 0), "Storage Room"},     {MUSIC(0x3C, 0), "Underground Cave"},  {MUSIC(0x3D, 0), "Boot Mountain"},
    {MUSIC(0x3E, 0), "Freeze Mountain"},  {MUSIC(0x3F, 0), "Kulon Pit"},         {MUSIC(0x40, 1), "Chamber Rooms"},
    {MUSIC(0x41, 0), "Pelche Oasis"},     {MUSIC(0x42, 2), "Cargo Tower"},
};
static const Tune BATTLE_TUNES[] = {
    {MUSIC(0x02, 0), "Battle"},     {MUSIC(0x03, 0), "Arena battle"}, {MUSIC(0x22, 0), "Boss"},           {MUSIC(0x23, 0), "Arena boss"},
    {MUSIC(0x24, 0), "Last boss"},  {MUSIC(0x25, 0), "Last boss 2"},  {MUSIC(0x26, 0), "Last boss 3"},
};
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))

/* The banks that also hold sounds of their places (a door, a lift, an entrance: field_mode.h's and stage.h's SOUND_*): these keep their
   music, as another bank would leave them mute */
static int has_sounds(int bank) {
    static const uint8_t BANKS[] = {0x0D, 0x0F, 0x11, 0x13, 0x15, 0x19, 0x1C, 0x29, 0x2E, 0x33, 0x3A, 0x3B, 0x40, 0x42, 0x43, 0x44};

    return memchr(BANKS, bank, sizeof BANKS) != NULL;
}

/* The fight stages of the game's own random battles; the others are its events' */
static const uint8_t BACKDROPS[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 24, 25, 26, 27};

static int in_area(const BattleList *l, const Battle *b) {
    for (int k = 0; l != NULL && k < 8; k++) {
        if (l->battles[k] == b) {
            return 1;
        }
    }
    return 0;
}

/* Drawn by the stage, the place in it, the area and the battle, never from what is there: a stage is set up each time it is entered, and
   what its overlay had may be there or not */
void rando_economy_stage(const char *stage) {
    FieldState *st = &FIELDSTG_state;
    FieldBattles *places = st->battles;
    const char *place;
    RandoRng r;

    if (!rando_has(RC_MUSIC) && !rando_has(RC_BATTLE_MUSIC) && !rando_has(RC_BACKDROPS)) {
        return;
    }
    place = rando_place();
    if (rando_has(RC_MUSIC) && st->music != 0 && !has_sounds(MUSIC_BANK(st->music))) {
        rando_seed_at(&r, g_rando.seed, "music", stage, 0);
        const Tune *t = &FIELD_TUNES[rando_below(&r, COUNT(FIELD_TUNES))];

        st->music = t->music;
        st->soundBank = MUSIC_BANK(t->music);
        rando_note("Music and backdrops", "%s (%s): music of %s", place, stage, t->name);
    }
    if (places == NULL) {
        return;
    }
    for (int a = 0; a < 4; a++) { /* the fourth area's battles are the events', bosses and all: one tune each, their own backdrops */
        BattleList *l = places->battles[a];

        for (int k = 0, noted = 0; l != NULL && k < 8; k++) {
            Battle *b = l->battles[k];
            int at = places->id << 5 | a << 3 | (a == 3 ? k : 0);

            if (b == NULL || b->encounter == 0) { /* an empty place of the list */
                continue;
            }
            if (rando_has(RC_BATTLE_MUSIC)) {
                rando_seed_at(&r, g_rando.seed, "battle music", stage, at);
                const Tune *t = &BATTLE_TUNES[rando_below(&r, COUNT(BATTLE_TUNES))];

                b->music = t->music;
                if (a == 3 || !noted) {
                    rando_note("Music and backdrops", "%s (%s), %s %d: music %s", place, stage, a == 3 ? "event battle" : "area",
                               a == 3 ? k + 1 : a + 1, t->name);
                }
            }
            if (rando_has(RC_BACKDROPS) && a < 3 && !in_area(places->battles[3], b)) {
                rando_seed_at(&r, g_rando.seed, "backdrop", stage, at);
                b->stage = BACKDROPS[rando_below(&r, COUNT(BACKDROPS))];
                if (!noted) {
                    rando_note("Music and backdrops", "%s (%s), area %d: backdrop %d", place, stage, a + 1, (int)b->stage);
                }
            }
            noted = 1;
        }
    }
}
