/* The randomizer's chests and auctions (rando.h): what each chest gives, what each of the sixteen auctions sells and for how much, and
   the lines that name them, in the game's language.
   After dmw3-randomizer's rand/maps.rs (markisha64, MIT), written anew */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "stage_tables.h"
#include "../include/native.h"
#include "rando.h"

/* The game's tables, as dw3_decomp has them (game_state.h) */
typedef struct {
    void *data;
    uint16_t price, sell; /* 0: not sold by the shops; not bought by them */
    uint8_t kind, type;
} Item;
extern Item ITEMS[]; /* from item 1 */
extern int32_t MONEY_REQUIRED[], MONEY_LOSSES[], MONEY_GAINS[]; /* the first two are the auctions' alone */
extern int32_t LANGUAGE;

enum {
    ITEM_COUNT = 402,
    KIND_KEY = 1, KIND_USABLE = 2, KIND_WEAPON = 3, KIND_ACCESSORY = 5,
    ITEM_CODE = 0x8000, GAIN_CODE = 0x708B, GAINS = 8, /* an action's code: an item (its group doesn't matter), MONEY_GAINS */
    CHEST_ENTRY = 0x40000000, /* a changed chest's line: this and what it gives */
    USABLE_SHARE = 40, /* % of the items that are of use, the others equipment */
    AUCTIONS = 16, OINK = 15, /* the last one, where all speak in oinks */
    PRICES = 10,
    NAMES = 0x6A, AUCTION_TEXTS = 0x119, /* with LANGUAGE, the items' names and the story events' texts */
    NAME_MOST = 64,
    LINE_CHEST = 0, LINE_BITS, LINE_INTRO, LINE_SOLD, LINE_OINK_INTRO, LINE_OINK_SOLD, LINE_WON = LINE_CHEST /* from NATIVE_RANDO_TEXTS */
};

static const uint8_t PRICE_OF[AUCTIONS] = {0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 7, 8, 9};
static int s_was[PRICES];     /* the game's own prices, as its texts have them */
static int s_sold[AUCTIONS];  /* the items, once drawn */

/* What a stage's conditions ask for or its actions take, besides the key items: the parts, the bases and the weapons of the five Epic
   Weapons' trades, the Fishing Pole's parts (checkItemSet) and the TNT Ball. No chest loses one and none has a second, so whether a
   chest is open (a flag of its own, and these items in three stages) is always told right */
static int is_story(int item) {
    static const uint8_t EPIC[][2] = {{0x63, 0x69}, {0x71, 0x77}, {0x7D, 0x83}, {0x8A, 0x90}, {0x96, 0x9C}};

    if (item < 1 || item > ITEM_COUNT || ITEMS[item - 1].kind == KIND_KEY) {
        return 1;
    }
    for (int i = 0; i < 5; i++) {
        if (item >= EPIC[i][0] && item <= EPIC[i][1]) {
            return 1;
        }
    }
    return item == 0x59 || item == 0x5A || item == 0xA7;
}

/* An item to draw of kinds LO to HI. Without a price of either kind: the card packs and what the game doesn't give */
static int is_prize(int item, int lo, int hi) {
    const Item *it = &ITEMS[item - 1];

    return it->kind >= lo && it->kind <= hi && (it->price != 0 || it->sell != 0) && !is_story(item);
}

static int draw_item(RandoRng *r) {
    int usable = rando_below(r, 100) < USABLE_SHARE, lo = usable ? KIND_USABLE : KIND_WEAPON, hi = usable ? KIND_USABLE : KIND_ACCESSORY;
    int n = 0, k;

    for (int i = 1; i <= ITEM_COUNT; i++) {
        n += is_prize(i, lo, hi);
    }
    k = rando_below(r, n);
    for (int i = 1; i <= ITEM_COUNT; i++) {
        if (is_prize(i, lo, hi) && k-- == 0) {
            return i;
        }
    }
    return 0;
}

/* --- the auctions --- */

void rando_chests_apply(void) {
    RandoRng r;
    int *pool, n = 0;

    if (!rando_has(RC_AUCTIONS)) {
        return;
    }
    pool = native_must(malloc(ITEM_COUNT * sizeof(int)), "the auctions' items");
    for (int i = 1; i <= ITEM_COUNT; i++) {
        if (is_prize(i, KIND_WEAPON, KIND_ACCESSORY) && ITEMS[i - 1].price != 0) {
            pool[n++] = i;
        }
    }
    rando_seed(&r, g_rando.seed, "auctions");
    rando_shuffle(&r, pool, n);
    n = n < AUCTIONS ? n : AUCTIONS;
    for (int i = 1; i < n; i++) { /* the dearer auctions, the later ones, have the better items */
        for (int j = i; j > 0 && ITEMS[pool[j - 1] - 1].price > ITEMS[pool[j] - 1].price; j--) {
            int t = pool[j];

            pool[j] = pool[j - 1], pool[j - 1] = t;
        }
    }
    rando_seed(&r, g_rando.seed, "auction prices");
    for (int i = 0; i < PRICES; i++) {
        s_was[i] = MONEY_REQUIRED[i];
        int price = (s_was[i] * rando_range(&r, g_rando.range[RR_PRICE_MIN], g_rando.range[RR_PRICE_MAX]) / 100 + 50) / 100 * 100;

        MONEY_REQUIRED[i] = MONEY_LOSSES[i] = price < 100 ? 100 : price; /* the texts' amounts are told from 100 on */
    }
    for (int i = 0; i < n; i++) {
        s_sold[i] = pool[i];
        rando_note("Auctions", "Auction %d: %s, %d bits", i + 1, rando_text(RT_ITEMS, pool[i]), (int)MONEY_REQUIRED[PRICE_OF[i]]);
    }
    free(pool);
}

int native_rando_auction(int n, int item) {
    return n >= 0 && n < AUCTIONS && s_sold[n] != 0 ? ITEM_CODE | s_sold[n] : item;
}

/* --- the chests --- */

static int is_chest(int id) {
    return id == 0x21 || (id >= 0x4D && id <= 0x57) || (id >= 0x154 && id <= 0x158) || id == 0x15B;
}

/* Items' groups are 0x80 to 0x8E */
static int item_of(int code) {
    return code >= ITEM_CODE && code < 0x8F00 ? code & 0x1FF : 0;
}

static int is_gain(int code) {
    return code >= GAIN_CODE && code < GAIN_CODE + GAINS;
}

/* One of the game's amounts of bits within the run's range; any, when it has none */
static int draw_gain(RandoRng *r) {
    int in[GAINS], n = 0;

    for (int i = 0; i < GAINS; i++) {
        if (MONEY_GAINS[i] >= g_rando.range[RR_GIFT_MIN] && MONEY_GAINS[i] <= g_rando.range[RR_GIFT_MAX]) {
            in[n++] = i;
        }
    }
    return GAIN_CODE + (n > 0 ? in[rando_below(r, n)] : rando_below(r, GAINS));
}

static void describe(char *out, size_t size, int code) {
    if (is_gain(code)) {
        snprintf(out, size, "%d bits", (int)MONEY_GAINS[code - GAIN_CODE]);
    } else {
        snprintf(out, size, "%s", rando_text(RT_ITEMS, item_of(code)));
    }
}

/* A chest is its flag, no other has it: drawn by it, the field editor may move one and it gives the same. What is drawn is again
   something a chest may lose, so a stage set up twice, its tables as they were left, ends the same */
void rando_chests_stage(const char *stage) {
    FieldActorEntry **list = FIELDSTG_state.actors;

    if (!rando_has(RC_CHESTS) || list == NULL) {
        return;
    }
    for (int i = 0; list[i] != NULL; i++) {
        if (!is_chest(list[i]->id) || list[i]->talks == NULL) {
            continue;
        }
        for (FieldTalk *t = list[i]->talks;; t++) {
            uint16_t *gift = NULL;
            int gifts = 0, flag = 0, code;
            char was[64], is[64];
            RandoRng r;

            for (uint16_t *a = t->actions; a != NULL && a[0] != 0xFFFF; a += 2) {
                if (a[1] != 0 && (item_of(a[0]) != 0 || is_gain(a[0]))) {
                    gift = a;
                    gifts++;
                } else if (a[1] != 0 && a[0] < 0x2000) {
                    flag = a[0];
                }
            }
            if (gifts == 1 && flag != 0 && (is_gain(*gift) || !is_story(item_of(*gift)))) {
                rando_seed_at(&r, g_rando.seed, "chest", "", flag);
                if (rando_below(&r, 100) < g_rando.range[RR_CHEST_BITS]) {
                    code = draw_gain(&r);
                } else {
                    code = ITEM_CODE | draw_item(&r);
                }
                if (code != ITEM_CODE) {
                    describe(was, sizeof was, *gift);
                    describe(is, sizeof is, code);
                    rando_note("Chests", "%s (%s): %s -> %s", rando_place(), stage, was, is);
                    *gift = (uint16_t)code;
                    t->entry = CHEST_ENTRY | code;
                }
            }
            if (t->conditions == NULL) {
                break;
            }
        }
    }
}

/* --- the texts: a count, each string's offset, the strings (tools/packs_text.py) --- */

/* A character's length: a symbol, a control code (font.c's FONT_CODE_LENGTHS) or a glyph */
static int glyph_length(const uint8_t *s) {
    static const uint8_t CODES[10] = {1, 2, 3, 2, 5, 3, 3, 2, 3, 2};

    return s[0] == 2 ? (s[1] < 10 ? CODES[s[1]] : 2) : s[0] == 1 || s[0] == 3 ? 2 : 1;
}

/* The item's name in the game's language and its glyphs */
static void item_name(uint8_t out[NAME_MOST], int item) {
    uint8_t *text = NULL;
    long size = native_read_raw(LANGUAGE + NAMES, &text);
    uint32_t n = 0, at = 0;
    int len = 0;

    if (text != NULL && size >= 4) {
        memcpy(&n, text, 4);
        if ((uint32_t)item < n && 8 + 4L * item <= size) {
            memcpy(&at, text + 4 + 4 * item, 4);
        }
    }
    while (at != 0 && at + 1 < (uint32_t)size && text[at] != 0) {
        int k = glyph_length(text + at);

        if (len + k >= NAME_MOST || at + k >= (uint32_t)size) {
            break;
        }
        memcpy(out + len, text + at, k);
        len += k, at += k;
    }
    out[len] = 0;
    free(text);
}

static uint8_t *put_number(uint8_t *o, int v) {
    uint8_t digits[12];
    int n = 0;

    do {
        digits[n++] = (uint8_t)(4 + v % 10);
        v /= 10;
    } while (v > 0);
    while (n > 0) {
        *o++ = digits[--n];
    }
    return o;
}

/* An amount of the text at S, the bytes it takes; 0 when it isn't there. Under 100 it is no price. The French one has some as "1 600" */
static int amount_at(const uint8_t *s, int *digits) {
    int v = 0, n = 0;

    for (; s[n] >= 4 && s[n] <= 13 && n < 6; n++) {
        v = v * 10 + s[n] - 4;
    }
    if (n >= 1 && n <= 3 && s[n] == 1 && s[n + 1] == 1) {
        int k, more = 0;

        for (k = 0; k < 4 && s[n + 2 + k] >= 4 && s[n + 2 + k] <= 13; k++) {
            more = more * 10 + s[n + 2 + k] - 4;
        }
        if (k == 3) {
            v = v * 1000 + more, n += 5;
        }
    }
    *digits = n;
    return v;
}

/* Line S to O, its end too, with NAME for its {1} and AMOUNT for its {2}. An amount it has in digits changes as WAS did to NOW, in
   tens so that the bids still rise; ALL: they are all NOW, as only the last bid is told (the Spanish text has some wrong) */
static uint8_t *put_line(uint8_t *o, const uint8_t *s, const uint8_t *name, int amount, int was, int now, int all) {
    while (*s != 0) {
        int k = glyph_length(s), digits, v = amount_at(s, &digits);

        if (s[0] == 2 && s[1] == 5 && s[2] == 1) {
            size_t len = strlen((const char *)name);

            memcpy(o, name, len);
            o += len;
        } else if (s[0] == 2 && s[1] == 5 && s[2] == 2) {
            o = put_number(o, amount);
        } else if (digits > 0) {
            o = put_number(o, v < 100 || was == 0 ? v : all || v == was ? now : v * now / was / 10 * 10);
            k = digits;
        } else {
            memcpy(o, s, k);
            o += k;
        }
        s += k;
    }
    *o++ = 0;
    return o;
}

/* The bytes put_line may need, at most */
static size_t line_room(const uint8_t *s) {
    size_t n = 0;

    while (s[n] != 0) {
        n += glyph_length(s + n);
    }
    return n * 6 + NAME_MOST + 16; /* a digit may become five */
}

static const uint8_t *line_of(const void *text, int i) {
    return (const uint8_t *)text + ((const int32_t *)text)[1 + i];
}

static const uint8_t *own_line(int i) {
    return line_of(native_packs_text(LANGUAGE), NATIVE_RANDO_TEXTS + i);
}

void *native_rando_talk(int entry) {
    static int32_t *text; /* the last chest's: one is read at a time */
    int code = entry & 0xFFFF;
    const uint8_t *s;
    uint8_t name[NAME_MOST] = {0};

    if (!(entry & CHEST_ENTRY) || entry < 0) {
        return NULL;
    }
    s = own_line(is_gain(code) ? LINE_BITS : LINE_CHEST);
    if (!is_gain(code)) {
        item_name(name, item_of(code));
    }
    free(text);
    text = native_must(malloc(8 + line_room(s)), "a chest's line");
    text[0] = 1, text[1] = 8;
    put_line((uint8_t *)(text + 2), s, name, is_gain(code) ? MONEY_GAINS[code - GAIN_CODE] : 0, 0, 0, 0);
    return text;
}

/* Line ENTRY of TEXT with NOW for its amount: what a chest or a person gives with tamer_level's CHESTS */
void *native_gain_line(const void *text, int entry, int now) {
    static int32_t *made; /* the last one's, as above */
    const uint8_t *s = line_of(text, entry);

    free(made);
    made = native_must(malloc(8 + line_room(s)), "a gift's line");
    made[0] = 1, made[1] = 8;
    put_line((uint8_t *)(made + 2), s, (const uint8_t *)"", 0, 1, now, 1);
    return made;
}

/* Auction N's texts in the events' file: the first bids, the question, the sale and what is said on leaving, but the first one's */
enum { PART_INTRO, PART_ASK, PART_SALE, PART_LEAVE };

static int part_of(int sub) {
    static const uint8_t FIRST[4] = {PART_INTRO, PART_SALE, PART_ASK, PART_LEAVE};

    return sub < 4 ? FIRST[sub] : sub % 4;
}

void *native_rando_event(int key, void *text) {
    static int32_t *made, *before; /* before: its last window may still be closing */
    static int have = -1, language;
    const int32_t *from = text;
    int sub = key & 0xFFFF, n = sub / 4, part, was, now, start = 0;
    uint8_t name[NAME_MOST], *o;
    size_t room;

    if (text == NULL || n >= AUCTIONS || key >> 16 != LANGUAGE + AUCTION_TEXTS || s_sold[n] == 0 || (part = part_of(sub)) == PART_LEAVE) {
        return text;
    }
    if (have == key && language == LANGUAGE) {
        return made;
    }
    was = s_was[PRICE_OF[n]], now = MONEY_REQUIRED[PRICE_OF[n]];
    item_name(name, s_sold[n]);
    room = 4 + 4 * (size_t)from[0];
    for (int pass = 0; pass < 2; pass++) { /* the room, then the lines */
        if (pass) {
            free(before);
            before = made;
            made = native_must(malloc(room), "an auction's lines");
            made[0] = from[0];
        }
        o = pass ? (uint8_t *)(made + 1 + from[0]) : NULL;
        for (int i = 0; i < from[0]; i++) {
            const uint8_t *s = line_of(text, i);
            int amount = now;

            if (part == PART_INTRO && i == 1) { /* the starting bid is the last amount of the game's line */
                for (const uint8_t *p = s; *p != 0;) {
                    int digits, v = amount_at(p, &digits);

                    start = v >= 100 ? v : start;
                    p += digits > 0 ? digits : glyph_length(p);
                }
                amount = was != 0 ? start * now / was / 10 * 10 : start;
                s = own_line(n == OINK ? LINE_OINK_INTRO : LINE_INTRO);
            } else if (part == PART_SALE && i == 3) {
                s = own_line(n == OINK ? LINE_OINK_SOLD : LINE_SOLD);
            } else if (part == PART_SALE && i == 4) {
                s = own_line(LINE_WON);
            }
            if (pass) {
                made[1 + i] = (int32_t)(o - (uint8_t *)made);
                o = put_line(o, s, name, amount, was, now, part != PART_INTRO);
            } else {
                room += line_room(s);
            }
        }
    }
    have = key, language = LANGUAGE;
    return made;
}

/* --- auction_alert: the auction told of on a field --- */

/* what each auction sells, the game's (field_stage.c's END_CHOICE) */
static const uint16_t AUCTIONED[AUCTIONS] = {0x119, 0x11F, 0x11A, 0x120, 0x89, 0x95, 0x7C, 0x62,
                                             0xDE, 0xE8, 0xF4, 0xF3, 0x101, 0x10D, 0x102, 0x10F};

int native_auction_item(int item) {
    for (int n = 0; n < AUCTIONS; n++) {
        if (AUCTIONED[n] == item) {
            return native_rando_auction(n, item) & 0x1FF;
        }
    }
    return item;
}

void *native_auction_alert(int n) {
    static int32_t *text; /* the last one: told one at a time */
    const uint8_t *s = line_of(native_packs_text(LANGUAGE), NATIVE_AUCTION_TEXT);
    uint8_t name[NAME_MOST] = {0};

    item_name(name, native_auction_item(AUCTIONED[n]));
    free(text);
    text = native_must(malloc(8 + line_room(s)), "an auction's alert");
    text[0] = 1, text[1] = 8;
    put_line((uint8_t *)(text + 2), s, name, MONEY_REQUIRED[PRICE_OF[n]], 0, 0, 0);
    return text;
}
