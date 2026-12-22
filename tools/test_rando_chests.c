/* The randomizer's chests and auctions (platform/rando_chests.c) over made-up tables and texts: the same seed gives the same game in 32 and
   64 bits, and what must hold for any seed. Run by tools/run_tests.py */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../platform/rando_chests.c"

RandoRun g_rando;
Item ITEMS[402];
int32_t MONEY_REQUIRED[10], MONEY_LOSSES[10], MONEY_GAINS[8] = {100, 300, 600, 1000, 1600, 3000, 5000, 8500};
int32_t LANGUAGE = 2;
FieldState FIELDSTG_state;
StageEntry FIELDSTG_extraStages[1], FIELDSTG_stages[2];
AreaName FIELDSTG_areaNames[2];
static const int32_t PRICES_WERE[10] = {800, 1600, 2700, 4000, 6000, 8700, 11500, 17500, 24000, 32000};

#define CHESTS 300
#define FIRST_FLAG 0x200
static uint16_t s_codes[CHESTS + 4][8], s_closed[CHESTS + 4][3];
static FieldTalk s_talks[CHESTS + 4][2];
static FieldActorEntry s_actors[CHESTS + 4], *s_list[CHESTS + 5];
static int s_bad;

void *native_must(void *p, const char *what) { return p != NULL ? p : (exit(1), NULL); }
void rando_note(const char *section, const char *fmt, ...) {
    char line[512];
    va_list ap;

    va_start(ap, fmt);
    if (vsnprintf(line, sizeof line, fmt, ap) < 0) exit(1);
    va_end(ap);
}
const char *rando_place(void) {
    return "a place";
}

const char *rando_text(int file, int index) { return "a name of the game's"; }

/* a text file of N lines, in the game's glyphs: letters, digits, spaces, {1} and {2}, | for a line's end */
static int32_t *file_of(const char *const *lines, int n, long *size) {
    int32_t *f = calloc(1, 4 + 4 * n + 256 * n);
    uint8_t *o = (uint8_t *)(f + 1 + n);

    f[0] = n;
    for (int i = 0; i < n; i++) {
        f[1 + i] = (int32_t)(o - (uint8_t *)f);
        for (const char *s = lines[i]; *s; s++) {
            if (*s == '{') *o++ = 2, *o++ = 5, *o++ = (uint8_t)(s[1] - '0'), s += 2;
            else if (*s == '|') *o++ = 2, *o++ = 1;
            else if (*s == ' ') *o++ = 1, *o++ = 1;
            else *o++ = (uint8_t)(*s >= 'a' ? 0x28 + *s - 'a' : *s >= 'A' ? 0x0E + *s - 'A' : 4 + *s - '0');
        }
        *o++ = 0;
    }
    if (size != NULL) *size = o - (uint8_t *)f;
    return f;
}

static const char *shown(const void *text, int i) {
    static char out[512];
    int n = 0;

    for (const uint8_t *s = line_of(text, i); *s != 0; s += glyph_length(s)) {
        out[n++] = s[0] == 2 ? (s[1] == 1 ? '|' : '?') : s[0] == 1 ? ' ' : (char)(s[0] >= 0x28 ? 'a' + s[0] - 0x28 : s[0] >= 0x0E ? 'A' + s[0] - 0x0E : '0' + s[0] - 4);
    }
    out[n] = 0;
    return out;
}

const void *native_packs_text(int language) {
    static int32_t *f;

    if (f == NULL) {
        const char *lines[NATIVE_RANDO_TEXTS + 6];

        for (int i = 0; i < NATIVE_RANDO_TEXTS; i++) lines[i] = "";
        lines[NATIVE_RANDO_TEXTS] = "got|{1}";
        lines[NATIVE_RANDO_TEXTS + 1] = "got {2} BIT";
        lines[NATIVE_RANDO_TEXTS + 2] = "here {1} from {2} BIT";
        lines[NATIVE_RANDO_TEXTS + 3] = "sold {1} for {2} BIT";
        lines[NATIVE_RANDO_TEXTS + 4] = "oink {1} from {2} BIT";
        lines[NATIVE_RANDO_TEXTS + 5] = "oink {1} for {2} BIT";
        f = file_of(lines, NATIVE_RANDO_TEXTS + 6, NULL);
    }
    return f;
}

static int s_no_names;
long native_read_raw(int fid, uint8_t **out) {
    static char names[403][24];
    const char *lines[403];
    long size;

    if (fid != LANGUAGE + NAMES || s_no_names) {
        *out = NULL;
        return -1;
    }
    for (int i = 0; i < 403; i++) snprintf(names[i], sizeof names[i], "Item no%d", i), lines[i] = names[i];
    *out = (uint8_t *)file_of(lines, 403, &size);
    return size;
}

static void check(int ok, const char *what, int seed) {
    if (!ok) {
        printf("FAIL %s (seed %d)\n", what, seed);
        s_bad++;
    }
}

/* ids to 0x2A are key items, 0x15B-0x167 have no price at all */
static void tables(void) {
    memset(ITEMS, 0, sizeof ITEMS);
    for (int id = 1; id <= 402; id++) {
        Item *it = &ITEMS[id - 1];

        it->kind = id < 0x2B || id > 0x167 ? 1 : id < 0x5C ? 2 : id < 0xD7 ? 3 : id < 0x124 ? 4 : 5;
        if (it->kind != 1 && id < 0x15B) {
            it->sell = (uint16_t)(id * 7 % 90 * 100 + 50);
            it->price = (uint16_t)(id < 0x13C ? it->sell * 2 : 0);
        }
    }
    memcpy(MONEY_REQUIRED, PRICES_WERE, sizeof PRICES_WERE);
    memcpy(MONEY_LOSSES, PRICES_WERE, sizeof PRICES_WERE);
    memset(s_sold, 0, sizeof s_sold);
    for (int i = 0; i < CHESTS + 4; i++) {
        /* the last four stay: a key item, an Epic part, a person who gives an item, and one more reward than a line can tell */
        int gift = i == CHESTS ? 0x8029 : i == CHESTS + 1 ? 0x8466 : i % 5 == 1 && i < CHESTS ? 0x708B + i % 8 : 0x8200 + 0x2B + i % 20;
        const uint16_t codes[8] = {(uint16_t)(FIRST_FLAG + i), 1, (uint16_t)gift, 1, i == CHESTS + 3 ? 0x822C : 0x7013, 1, 0xFFFF, 0};
        const uint16_t closed[3] = {(uint16_t)(FIRST_FLAG + i), 0, 0xFFFF};

        memcpy(s_codes[i], codes, sizeof codes);
        memcpy(s_closed[i], closed, sizeof closed);
        s_talks[i][0] = (FieldTalk){NULL, s_codes[i], i};
        s_actors[i] = (FieldActorEntry){s_closed[i], s_talks[i], (int16_t)(i == CHESTS + 2 ? 235 : i % 12 == 0 ? 0x21 : 0x4C + i % 12)};
        s_list[i] = &s_actors[i];
    }
    FIELDSTG_state.actors = s_list;
}

static void apply(int seed, unsigned cats, int bits) {
    tables();
    g_rando = (RandoRun){1, (uint32_t)seed, cats, RANDO_USUAL_RANGES};
    g_rando.range[RR_CHEST_BITS] = bits;
    rando_chests_apply();
    rando_chests_stage("wstag200");
}

static uint64_t digest(void) {
    uint64_t h = 0xCBF29CE484222325ull;

#define ADD(v) (h = (h ^ (uint32_t)(v)) * 0x100000001B3ull)
    for (int i = 0; i < CHESTS + 4; i++) {
        for (int k = 0; k < 7; k++) ADD(s_codes[i][k]);
        ADD(s_talks[i][0].entry);
    }
    for (int i = 0; i < 16; i++) ADD(s_sold[i]);
    for (int i = 0; i < 10; i++) ADD(MONEY_REQUIRED[i]);
    return h;
}

static void chests(int seed, int bits) {
    int gains = 0;
    uint64_t was;

    for (int i = 0; i < CHESTS; i++) {
        int code = s_codes[i][2], item = item_of(code);
        char want[64];
        void *text = native_rando_talk(s_talks[i][0].entry);

        gains += is_gain(code);
        check(is_gain(code) || (ITEMS[item - 1].kind > 1 && ITEMS[item - 1].sell != 0 && !is_story(item)), "a chest gives an item one may give", seed);
        check(s_codes[i][0] == FIRST_FLAG + i && s_codes[i][1] == 1 && s_codes[i][3] == 1 && s_codes[i][4] == 0x7013 && s_codes[i][6] == 0xFFFF, "its flag stays", seed);
        check(s_closed[i][0] == FIRST_FLAG + i, "its condition stays", seed);
        if (is_gain(code)) snprintf(want, sizeof want, "got %d BIT", (int)MONEY_GAINS[code - GAIN_CODE]);
        else snprintf(want, sizeof want, "got|Item no%d", item);
        check(text != NULL && *(int32_t *)text == 1 && strcmp(shown(text, 0), want) == 0, "its line tells what it gives", seed);
    }
    check(gains >= CHESTS * bits / 100 - 30 && gains <= CHESTS * bits / 100 + 30, "the share of bits", seed);
    check(s_codes[CHESTS][2] == 0x8029 && s_codes[CHESTS + 1][2] == 0x8466 && s_codes[CHESTS + 2][2] == 0x8200 + 0x2B + (CHESTS + 2) % 20 &&
              s_codes[CHESTS + 3][4] == 0x822C && s_talks[CHESTS][0].entry == CHESTS && s_talks[CHESTS + 3][0].entry == CHESTS + 3,
          "key items, parts and people's gifts stay", seed);
    was = digest();
    rando_chests_stage("wstag200");
    check(digest() == was, "set up twice, the same", seed);
}

static void auctions(int seed) {
    static const char *const INTRO[6] = {"", "the old item from 400 BIT", "500 BIT", "600 BIT", "700BIT", "hm 800 BIT"};
    static const char *const SALE[6] = {"", "I say 800", "800 or 700 BIT", "the old item sold", "the old item", "bye 12"};
    int32_t *intro = file_of(INTRO, 6, NULL), *sale = file_of(SALE, 6, NULL), *t;
    char want[64];
    int item = s_sold[0], now = MONEY_REQUIRED[0], bid[6];

    for (int i = 0; i < 16; i++) {
        check(ITEMS[s_sold[i] - 1].kind >= 3 && ITEMS[s_sold[i] - 1].price != 0 && !is_story(s_sold[i]), "an auction sells equipment", seed);
        check(i == 0 || ITEMS[s_sold[i] - 1].price >= ITEMS[s_sold[i - 1] - 1].price, "the later the dearer", seed);
        check(native_rando_auction(i, 0x8B19) == (0x8000 | s_sold[i]), "and gives it", seed);
        for (int j = 0; j < i; j++) check(s_sold[i] != s_sold[j], "each one its own", seed);
    }
    for (int i = 0; i < 10; i++) {
        check(MONEY_REQUIRED[i] == MONEY_LOSSES[i] && MONEY_REQUIRED[i] % 100 == 0 && MONEY_REQUIRED[i] * 2 >= PRICES_WERE[i] && MONEY_REQUIRED[i] * 2 <= PRICES_WERE[i] * 3 + 100,
              "the price asked is the price paid", seed);
    }
    t = native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16, intro);
    snprintf(want, sizeof want, "here Item no%d from %d BIT", item, 400 * now / 800);
    check(t != intro && t[0] == 6 && strcmp(shown(t, 1), want) == 0, "the opening", seed);
    bid[1] = 400 * now / 800;
    for (int i = 2; i < 6; i++) {
        bid[i] = atoi(shown(t, i) + (i == 5 ? 3 : 0));
        check(bid[i] > bid[i - 1], "the bids rise", seed);
    }
    check(bid[5] == now, "to the price", seed);
    check(native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16, intro) == t, "made once", seed);
    t = native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16 | 1, sale);
    snprintf(want, sizeof want, "%d or %d BIT", now, now);
    check(strcmp(shown(t, 2), want) == 0, "every amount of a sale is the price", seed);
    snprintf(want, sizeof want, "sold Item no%d for %d BIT", item, now);
    check(strcmp(shown(t, 3), want) == 0, "the sale", seed);
    snprintf(want, sizeof want, "got|Item no%d", item);
    check(strcmp(shown(t, 4), want) == 0 && strcmp(shown(t, 5), "bye 12") == 0, "the item won", seed);
    t = native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16 | 62, sale);
    snprintf(want, sizeof want, "oink Item no%d for %d BIT", s_sold[15], (int)MONEY_REQUIRED[9]);
    check(strcmp(shown(t, 3), want) == 0, "the last one's sale", seed);
    check(native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16 | 3, sale) == sale && native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16 | 64, sale) == sale &&
              native_rando_event(0x200 << 16, sale) == sale && native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16, NULL) == NULL,
          "the other texts stay", seed);
    free(intro), free(sale);
}

int main(void) {
    const uint64_t golden = 0x5CF237D7E40D4709ull;
    const unsigned both = 1u << RC_CHESTS | 1u << RC_AUCTIONS;
    uint64_t first, off;
    int32_t text[3] = {1, 8, 0};

    apply(7, 0, 25);
    off = digest();
    tables();
    check(digest() == off && native_rando_auction(3, 0x8B20) == 0x8B20 && native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16, text) == text &&
              native_rando_talk(0) == NULL && native_rando_talk(1107) == NULL && native_rando_talk(-1) == NULL,
          "nothing drawn, nothing changed", 7);
    apply(7, both, 25);
    first = digest();
    apply(8, both, 25);
    check(digest() != first, "another seed, another game", 8);
    apply(7, both, 25);
    check(digest() == first, "the same seed, the same game", 7);
    if (first != golden) {
        printf("FAIL the digest: 0x%016llX\n", (unsigned long long)first);
        s_bad++;
    }
    for (int seed = 0; seed < 200 && s_bad < 20; seed++) {
        apply(seed * 7919, both, seed % 3 == 0 ? 25 : seed % 3 == 1 ? 0 : 100);
        chests(seed, seed % 3 == 0 ? 25 : seed % 3 == 1 ? 0 : 100);
        native_rando_event((LANGUAGE + AUCTION_TEXTS) << 16 | 4, file_of((const char *const[]){"", "1", "2"}, 3, NULL)); /* another text in between */
        auctions(seed);
    }
    tables(); /* the amounts of a range */
    g_rando.range[RR_GIFT_MIN] = MONEY_GAINS[2] < MONEY_GAINS[4] ? MONEY_GAINS[2] : MONEY_GAINS[4];
    g_rando.range[RR_GIFT_MAX] = MONEY_GAINS[2] < MONEY_GAINS[4] ? MONEY_GAINS[4] : MONEY_GAINS[2];
    g_rando.range[RR_CHEST_BITS] = 100;
    rando_chests_stage("wstag200");
    for (int i = 0; i < CHESTS; i++) {
        int amount = MONEY_GAINS[s_codes[i][2] - GAIN_CODE];

        check(amount >= g_rando.range[RR_GIFT_MIN] && amount <= g_rando.range[RR_GIFT_MAX], "the bits are in their range", i);
    }
    s_no_names = 1;
    check(strcmp(shown(native_rando_talk(CHEST_ENTRY | 0x8064), 0), "got|") == 0, "no names, no crash", 0);
    { /* tamer_level's CHESTS: only the amount changes */
        const char *lines[2] = {"no", "Found|1000 BIT x2"};

        check(strcmp(shown(native_gain_line(file_of(lines, 2, NULL), 1, 1750), 0), "Found|1750 BIT x2") == 0, "a gift's line", 0);
        lines[1] = "Found|1 600 BIT";
        check(strcmp(shown(native_gain_line(file_of(lines, 2, NULL), 1, 2000), 0), "Found|2000 BIT") == 0, "a gift's line in French", 0);
    }
    puts(s_bad ? "FAILED" : "ok");
    return s_bad != 0;
}
