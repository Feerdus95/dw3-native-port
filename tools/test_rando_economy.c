/* The randomizer's economy (platform/rando_economy.c) over made-up tables: the same seed gives the same game in 32 and 64 bits, and what
   must hold for any seed. Run by tools/run_tests.py */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "../platform/rando_economy.c"

RandoRun g_rando;
Item ITEMS[402];
Shop STITSHOP_shops[31];
int32_t STITSHOP_shopNames[30];
Inn INNS[4];
CardPrice STCRDSHP_prices[21];
CardShop STCRDSHP_stocks[5];
CardPack STCRDSHP_packs[4];
int32_t STARTER_DECK[40];
FieldState FIELDSTG_state;
StageEntry FIELDSTG_extraStages[1], FIELDSTG_stages[2];
AreaName FIELDSTG_areaNames[2];

static int16_t s_goods[31][64], s_cards[4][8];
static int32_t s_slots[17][16];
static Battle s_battles[4][8];
static BattleList s_lists[4];
static FieldBattles s_places;
static int s_bad, s_no_cards;

void *native_must(void *p, const char *what) { return p != NULL ? p : (exit(1), NULL); }
void rando_note(const char *section, const char *fmt, ...) {
    char line[2048];
    va_list ap;

    va_start(ap, fmt);
    if (vsnprintf(line, sizeof line, fmt, ap) < 0) exit(1);
    va_end(ap);
}
const char *rando_place(void) {
    return "a place";
}

const char *rando_text(int file, int index) { return "a name of the game's"; }

static int card_colour(int card) { return card % 6 + 1; }
static int card_level(int card) { return card % 5; }

long native_read_raw(int fid, uint8_t **out) {
    if (s_no_cards) {
        *out = NULL;
        return -1;
    }
    *out = calloc(CARD_FILE_CARDS, CARD_BYTES);
    for (int i = 0; i < CARD_FILE_CARDS; i++) {
        int card = (fid - CARD_FILE) * CARD_FILE_CARDS + i + 1;

        (*out)[i * CARD_BYTES] = (uint8_t)card_colour(card);
        (*out)[i * CARD_BYTES + 6] = (uint8_t)card_level(card);
    }
    return CARD_FILE_CARDS * CARD_BYTES;
}

static void check(int ok, const char *what, int seed) {
    if (!ok) {
        printf("FAIL %s (seed %d)\n", what, seed);
        s_bad++;
    }
}

/* ids 1-0x2A key items; the rest priced at twice what they sell for, but for 300 on, only found */
static void tables(void) {
    memset(ITEMS, 0, sizeof ITEMS);
    for (int id = 0x2B; id <= 360; id++) {
        ITEMS[id - 1].sell = (uint16_t)(id < 40 ? 3 : id * 80);
        ITEMS[id - 1].price = (uint16_t)(id < 300 ? ITEMS[id - 1].sell * 2 : 0);
    }
    for (int s = 0; s < 31; s++) {
        int n = s == 4 ? 2 : s == 18 ? 32 : 10 + s % 12;

        for (int i = 0; i < n; i++) s_goods[s][i] = (int16_t)(s == 30 ? i + 1 : i < 2 && s % 6 == 4 ? 0x2B + i : 0x50 + (s * 13 + i) % 220);
        s_goods[s][n] = 0;
        STITSHOP_shops[s] = (Shop){n, s_goods[s]};
    }
    s_goods[25][0] = 0x63, s_goods[26][3] = 0x97, s_goods[0][5] = 0xA7;
    for (int i = 0; i < 3; i++) INNS[i] = (Inn){0x20A + i, (int16_t)i, (int16_t)(8 + i * 40)};
    INNS[3] = (Inn){0, 1, 1};
    for (int i = 0; i < 20; i++) STCRDSHP_prices[i] = (CardPrice){(int16_t)(i * 7 + 3), (int16_t)(500 + i * 640)};
    STCRDSHP_prices[20] = (CardPrice){0, 1};
    for (int s = 0; s < 4; s++) {
        for (int i = 0; i < 8; i++) s_cards[s][i] = (int16_t)(i < 6 ? (s + i) * 7 + 3 : 0);
        STCRDSHP_stocks[s] = (CardShop){49 + s, 0, s_cards[s]};
    }
    STCRDSHP_stocks[4] = (CardShop){-1, 0, NULL};
    for (int s = 0; s < 17; s++) {
        for (int i = 0; i < 16; i++) s_slots[s][i] = 1 + (s * 5 + i * i % 11) % 314;
    }
    for (int p = 0; p < 3; p++) {
        STCRDSHP_packs[p].item = 361 + p;
        for (int s = 0; s < 6; s++) STCRDSHP_packs[p].slots[s] = s_slots[p == 2 && s == 5 ? 0 : p * 6 + s]; /* the last one is the first's */
    }
    STCRDSHP_packs[3].item = 0;
    for (int i = 0; i < 40; i++) STARTER_DECK[i] = 20 + i / 2 * 9;
}

static void stage(void) {
    FIELDSTG_state = (FieldState){.soundBank = 4, .music = MUSIC(4, 0), .battles = &s_places};
    s_places = (FieldBattles){7, 3, 0, {&s_lists[0], &s_lists[1], &s_lists[2], &s_lists[3]}};
    for (int a = 0; a < 4; a++) {
        for (int k = 0; k < 8; k++) {
            s_battles[a][k] = (Battle){a == 1 ? 0 : a * 8 + k + 1, a == 1 ? 0 : a == 3 ? 19 : 10, a == 1 ? MUSIC(1, 0) : MUSIC(a == 3 ? 0x22 : 2, 0)};
            s_lists[a].battles[k] = &s_battles[a][k];
        }
    }
    s_lists[2].battles[7] = &s_battles[3][0]; /* an event's battle among the random ones */
}

static uint64_t digest(void) {
    uint64_t h = 0xCBF29CE484222325ull;

#define ADD(v) (h = (h ^ (uint32_t)(v)) * 0x100000001B3ull)
    for (int i = 0; i < 402; i++) ADD(ITEMS[i].price), ADD(ITEMS[i].sell);
    for (int s = 0; s < 31; s++) {
        ADD(STITSHOP_shops[s].count);
        for (int i = 0; i < STITSHOP_shops[s].count; i++) ADD(s_goods[s][i]);
    }
    for (int i = 0; i < 3; i++) ADD(INNS[i].price);
    for (int i = 0; i < 20; i++) ADD(STCRDSHP_prices[i].card), ADD(STCRDSHP_prices[i].price);
    for (int s = 0; s < 4; s++) for (int i = 0; i < 8; i++) ADD(s_cards[s][i]);
    for (int s = 0; s < 17; s++) for (int i = 0; i < 16; i++) ADD(s_slots[s][i]);
    for (int i = 0; i < 40; i++) ADD(STARTER_DECK[i]);
    ADD(FIELDSTG_state.music), ADD(FIELDSTG_state.soundBank);
    for (int a = 0; a < 4; a++) for (int k = 0; k < 8; k++) ADD(s_battles[a][k].encounter), ADD(s_battles[a][k].stage), ADD(s_battles[a][k].music);
    return h;
}

static uint64_t play(uint32_t seed, unsigned cats) {
    g_rando = (RandoRun){1, seed, cats, RANDO_USUAL_RANGES};
    tables();
    stage();
    rando_economy_apply();
    rando_economy_stage("WSTAG200");
    return digest();
}

static int sold(int shop, int item) {
    return in_list(STITSHOP_shops[shop].items, STITSHOP_shops[shop].count, item);
}

int main(void) {
    static int32_t slots0[17][16], deck0[40];
    static int16_t goods0[31][64];
    const unsigned all = (1u << RC_COUNT) - 1;
    uint64_t none, golden;

    g_rando.on = 0;
    tables(), stage(), none = digest();
    memcpy(slots0, s_slots, sizeof slots0), memcpy(deck0, STARTER_DECK, sizeof deck0), memcpy(goods0, s_goods, sizeof goods0);
    check(play(1, 0) == none, "nothing changes without its categories", 1);
    check(play(1, all) == play(1, all), "the same seed, the same game", 1);
    check(play(1, all) != play(2, all), "another seed, another game", 1);

    for (int seed = 1; seed <= 200; seed++) {
        int seen[403] = {0}, was[403] = {0};

        play((uint32_t)seed, all);
        for (int i = 0; i < 402; i++) {
            check(ITEMS[i].price == 0 || ITEMS[i].sell * 2 <= ITEMS[i].price, "selling never beats buying", seed);
        }
        check(ITEMS[4].price == 0 && ITEMS[4].sell == 0 && ITEMS[310].price == 0 && ITEMS[310].sell > 0, "what isn't sold still isn't", seed);
        for (int s = 0; s < 30; s++) {
            int n = STITSHOP_shops[s].count;

            check(n == (s == 4 ? 2 : s == 18 ? 32 : 10 + s % 12) && s_goods[s][n] == 0, "a shop's length", seed);
            for (int i = 0; i < n; i++) {
                int id = s_goods[s][i];

                check(id > 0x2A && ITEMS[id - 1].price > 0, "a shop's item has a price", seed);
                check(!in_list(s_goods[s], i, id), "no item twice in a shop", seed);
                check(id > 0x2D || in_list(goods0[s], 32, id), "the recovery items stay", seed);
                seen[id]++;
            }
            for (int i = 0; goods0[s][i] != 0; i++) was[goods0[s][i]]++;
        }
        for (int id = 1; id < 403; id++) check(!was[id] == !seen[id], "every item sold in the game is sold somewhere, and no other", seed);
        check(sold(25, 0x63) && sold(26, 0x97) && sold(0, 0xA7) && seen[0x63] == was[0x63] && sold(4, 0x2B) && sold(4, 0x2C), "what the story needs", seed);
        check(memcmp(s_goods[30], goods0[30], sizeof goods0[30]) == 0, "the list of key items is left alone", seed);
        for (int i = 0; i < 3; i++) check(INNS[i].price >= 4 && INNS[i].price <= 132, "an inn's price", seed);
        check(INNS[3].price == 1, "the inns' end", seed);

        for (int s = 0; s < 4; s++) {
            for (int i = 0; i < 6; i++) {
                int priced = 0;

                for (int p = 0; p < 20; p++) priced |= STCRDSHP_prices[p].card == s_cards[s][i] && STCRDSHP_prices[p].price > 0;
                check(priced && !in_list(s_cards[s], i, s_cards[s][i]), "a card on sale has a price, and is there once", seed);
            }
            check(s_cards[s][6] == 0, "a card shop's end", seed);
        }
        for (int s = 0; s < 17; s++) {
            for (int i = 0; i < 16; i++) {
                check(s_slots[s][i] >= 1 && s_slots[s][i] <= CARDS, "a pack's card", seed);
                for (int j = 0; j < i; j++) check((s_slots[s][i] == s_slots[s][j]) == (slots0[s][i] == slots0[s][j]), "a pack's odds", seed);
            }
        }
        int colours[7][5] = {0};
        for (int i = 0; i < 40; i++) {
            colours[card_colour(STARTER_DECK[i])][card_level(STARTER_DECK[i])]++;
            colours[card_colour(deck0[i])][card_level(deck0[i])]--;
            check(STARTER_DECK[i] >= 1 && STARTER_DECK[i] <= CARDS && (i < 2 || STARTER_DECK[i] != STARTER_DECK[i - 2]), "the deck's copies", seed);
        }
        for (int i = 0; i < 35; i++) check(colours[i / 5][i % 5] == 0, "the deck's colours and levels", seed);

        check(FIELDSTG_state.soundBank == MUSIC_BANK(FIELDSTG_state.music) && FIELDSTG_state.music != MUSIC(0x1F, 0), "the field's music", seed);
        for (int k = 0; k < 8; k++) {
            check(s_battles[3][k].stage == 19, "an event's battle keeps its backdrop", seed);
            check(s_battles[1][k].stage == 0 && s_battles[1][k].music == MUSIC(1, 0), "an empty place stays empty", seed);
            check(memchr(BACKDROPS, s_battles[0][k].stage, sizeof BACKDROPS) != NULL && s_battles[0][k].stage == s_battles[0][0].stage, "a backdrop", seed);
        }
        uint64_t once = digest();
        rando_economy_stage("WSTAG200");
        check(digest() == once, "a stage set up again", seed);
        stage(), rando_economy_stage("WSTAG200");
        check(digest() == once, "a stage made anew", seed);
    }

    play(1, all);
    FIELDSTG_state.soundBank = 0x33, FIELDSTG_state.music = MUSIC(0x33, 0);
    rando_economy_stage("WSTAG200");
    check(FIELDSTG_state.music == MUSIC(0x33, 0), "a place with sounds of its own keeps its music", 1);
    s_places.battles[0] = NULL, rando_economy_stage("WSTAG200"); /* no crash */
    FIELDSTG_state.battles = NULL, rando_economy_stage("WSTAG200");
    s_no_cards = 1, play(1, all), s_no_cards = 0;
    check(memcmp(STARTER_DECK, deck0, sizeof deck0) == 0, "without the cards' files the deck is the game's", 1);

    play(3, 1u << RC_PRICES); /* prices alone: what each shop sells is the game's */
    for (int s = 0; s < 30; s++) {
        check(memcmp(s_goods[s], goods0[s], sizeof goods0[s]) == 0, "the prices don't move the stock", s);
    }
    golden = play(0x12345678, all);
    if (golden != 0x3E44EF58ABF56C39ull) {
        printf("FAIL golden: %08X%08X\n", (unsigned)(golden >> 32), (unsigned)golden);
        s_bad++;
    }
    return s_bad != 0;
}
