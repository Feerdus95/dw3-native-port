/* Test of platform/rando_battle.c, over made-up tables:

    python native/tools/run_tests.py rando_battle

What a seed gives is the same in both builds (the golden digest); a species keeps its new place everywhere in its pool; the story's
last ones, the Arena and a category that is off stay; and a slot's fighter is as strong as the one it replaced. */
#include <stdio.h>
#include "rando_battle.c"

enum { MADE = 60, FLEES = 5, FLEES_AT_RANDOM = 6 };

RandoRun g_rando;
int g_rando_exp = 100, g_rando_bits = 100;
Enemy FIELDSTG_enemies[ENEMIES];
Encounter FIELDSTG_encounters[ENCOUNTERS];
static Enemy s_enemies[ENEMIES];
static Row s_rows[SPECIES];
static int s_row_count, s_fails, s_notes, s_no_file;

#define CHECK(c) ((c) ? (void)0 : (void)(printf("line %d: %s\n", __LINE__, #c), s_fails++))

void *native_must(void *p, const char *what) {
    (void)what;
    if (p == NULL) {
        exit(2);
    }
    return p;
}

long native_read_raw(int fid, uint8_t **out) {
    long size = (s_row_count + 1) * (long)sizeof(Row);

    *out = NULL;
    if (fid != BATTLE_TABLE || s_no_file) {
        return 0;
    }
    *out = calloc(1, size);
    memcpy(*out, s_rows, size);
    return size;
}

void rando_note(const char *section, const char *fmt, ...) {
    (void)section, (void)fmt;
    s_notes++;
}

const char *rando_text(int file, int index) {
    (void)file, (void)index;
    return "x";
}

static void add_row(int id, int level) {
    Row *r = &s_rows[s_row_count++];

    r->id = r->name = (int16_t)id;
    r->item = (int16_t)(id == TRICERAMON ? 90 : id), r->item_chance = (int16_t)(id == TRICERAMON ? 192 : id % 7);
    for (int i = 0; i < 5; i++) {
        r->stats[i] = (int16_t)((40 + 10 * level) * (90 + (id * 7 + i * 13) % 40) / 100);
    }
    for (int i = 0; i < 12; i++) {
        r->resist[i] = (int16_t)(i < ELEMENTS ? 100 + 2 * level : 50);
    }
    for (int i = 0; i < 4; i++) {
        r->actions[i] = (Action){ACT_ATTACK, 0, 0};
    }
    if (id == FLEES) {
        r->actions[1] = (Action){ACT_FLEE, 1, 64};
    } else if (id == FLEES_AT_RANDOM) {
        r->actions[1] = (Action){ACT_FLEE, IF_KIND, KIND_RANDOM};
    }
}

static int own_level(int id) {
    return id <= MADE ? id : id == TRICERAMON ? 6 : id == ZANBAMON ? 40 : 65;
}

static void make(void) {
    static const int FIXED[] = {TRICERAMON, ZANBAMON, GALACTICMON, GALACTICMON_2, GALACTICMON_3};

    memset(s_rows, 0, sizeof s_rows);
    s_row_count = 0;
    for (int id = 1; id <= MADE; id++) {
        add_row(id, own_level(id));
    }
    for (int i = 0; i < 5; i++) {
        add_row(FIXED[i], own_level(FIXED[i]));
    }
    memset(s_enemies, 0, sizeof s_enemies);
    for (int e = 1; e < ENEMIES; e++) {
        int turn = (e - 1) / (MADE + 5), k = (e - 1) % (MADE + 5), id = k < MADE ? k + 1 : FIXED[k - MADE];
        int level = own_level(id) + turn * 5;

        s_enemies[e] = (Enemy){id, (int16_t)level, (int16_t)(level * 24), 9999, (int16_t)((level + 4) * 16 / (own_level(id) + 4))};
    }
    memset(FIELDSTG_encounters, 0, sizeof FIELDSTG_encounters);
    for (int i = 0; i < ENCOUNTERS; i++) {
        int e = 1 + (i - 1) * 2;

        for (int k = 0; k < 3; k++) {
            FIELDSTG_encounters[i].enemies[k] = FIELDSTG_enemies + (i > 0 && k < 2 && e + k < ENEMIES ? e + k : 0);
        }
        FIELDSTG_encounters[i].kind = (uint8_t)(i < 100 ? KIND_RANDOM : i < 110 ? KIND_CARDMON : i < 120 ? 4 : i < 200 ? KIND_EVENT : KIND_EVENT_2);
    }
}

static int pool_of(int e) {
    int kind = FIELDSTG_encounters[(e - 1) / 2 + 1].kind;

    return kind == KIND_RANDOM || kind == KIND_CARDMON ? 0 : kind == 4 ? -1 : 1;
}

static void run(uint32_t seed, unsigned cats) {
    free(s_file);
    s_file = NULL;
    memcpy(FIELDSTG_enemies, s_enemies, sizeof s_enemies);
    g_rando = (RandoRun){1, seed, cats | 1u << RC_CARDMON, RANDO_USUAL_RANGES};
    s_notes = 0;
    rando_battle_apply();
}

static uint32_t digest(void) {
    uint32_t h = 0x811C9DC5u;

    for (int e = 0; e < ENEMIES; e++) {
        const Enemy *n = &FIELDSTG_enemies[e];
        int v[5] = {n->fighter, n->level, n->hp, n->mp, n->strength};

        for (int i = 0; i < 5; i++) {
            h = (h ^ (uint32_t)v[i]) * 0x01000193u;
        }
    }
    for (long i = 0; i < s_size && s_file != NULL; i++) {
        h = (h ^ s_file[i]) * 0x01000193u;
    }
    return h;
}

static Row *row_of(int id) {
    for (long at = 0; at < s_size; at += sizeof(Row)) {
        if (((Row *)(s_file + at))->id == id) {
            return (Row *)(s_file + at);
        }
    }
    return NULL;
}

static const Row *old_row(int id) {
    for (int i = 0; i < s_row_count; i++) {
        if (s_rows[i].id == id) {
            return &s_rows[i];
        }
    }
    return NULL;
}

static void check_run(unsigned cats) {
    int to[2][SPECIES] = {{0}}, from[2][SPECIES] = {{0}};

    for (int e = 1; e < ENEMIES; e++) {
        const Enemy *was = &s_enemies[e], *is = &FIELDSTG_enemies[e];
        int pool = pool_of(e), story = was->fighter == ZANBAMON || was->fighter >= GALACTICMON;

        CHECK(was->level == is->level && was->hp == is->hp && was->mp == is->mp);
        if (story || pool < 0 || !(cats >> pool & 1)) {
            CHECK(is->fighter == was->fighter);
        } else {
            CHECK(is->fighter != ZANBAMON && is->fighter < GALACTICMON);
            CHECK(to[pool][was->fighter] == 0 || to[pool][was->fighter] == is->fighter);
            CHECK(from[pool][is->fighter] == 0 || from[pool][is->fighter] == was->fighter);
            to[pool][was->fighter] = is->fighter, from[pool][is->fighter] = was->fighter;
        }
        if (is->fighter != was->fighter) { /* a hit of its first technique, whose power is its level's, on a defence of 100; and its defence */
            double old_power = 40 + 10 * own_level(was->fighter), power = 40 + 10 * own_level(is->fighter);
            const Row *a = old_row(was->fighter), *b = row_of(is->fighter), *b0 = old_row(is->fighter);
            double typical = (double)b0->stats[0] / power / ((double)a->stats[0] / old_power); /* the two species' own characters */
            double hit = (old_power * was->strength / 16) * (a->stats[0] * was->strength / 16.0);
            double now = (power * is->strength / 16) * (b->stats[0] * is->strength / 16.0) / typical;
            double guard = b->stats[1] * is->strength / 16.0 / (b0->stats[1] / power), old_guard = old_power * was->strength / 16;

            CHECK(is->strength >= 1);
            if (now < hit * 0.75 || now > hit * 1.3 || guard < old_guard * 0.8 || guard > old_guard * 1.25) {
                printf("slot %d: %d (strength %d) -> %d (%d): hit %.0f, now %.0f; defence %.0f, now %.0f\n", e, was->fighter, was->strength,
                       is->fighter, is->strength, hit, now, old_guard, guard);
                s_fails++;
            }
        }
    }
    for (int i = 0; i < s_row_count; i++) {
        const Row *r = row_of(s_rows[i].id);

        CHECK(memcmp(r->techs, s_rows[i].techs, sizeof r->techs) == 0 && r->name == s_rows[i].name);
        CHECK(memcmp(r->resist + ELEMENTS, s_rows[i].resist + ELEMENTS, 10) == 0);
        if (r->id == ZANBAMON || r->id >= GALACTICMON) {
            CHECK(memcmp(r, &s_rows[i], sizeof *r) == 0);
        }
    }
    if (cats & 1) {
        CHECK(row_of(to[0][TRICERAMON])->item == 90 && row_of(to[0][TRICERAMON])->item_chance == 192);
    }
    if (cats & 2) { /* no running away from an event battle */
        const Action *a = row_of(FLEES)->actions;

        CHECK(a[0].target == ACT_ATTACK && a[0].condition == IF_KIND && a[0].arg == KIND_EVENT);
        CHECK(a[1].target == ACT_ATTACK && a[1].condition == IF_KIND && a[1].arg == KIND_EVENT_2);
        CHECK(a[2].target == ACT_FLEE && a[3].target == ACT_ATTACK);
        CHECK(memcmp(row_of(FLEES_AT_RANDOM)->actions, old_row(FLEES_AT_RANDOM)->actions, sizeof old_row(1)->actions) == 0);
    }
}

int main(void) {
    enum { BOTH = 1 << RC_ENCOUNTERS | 1 << RC_BOSSES };
    uint32_t a, b;
    long size = 0;

    make();
    for (uint32_t seed = 0; seed < 200; seed++) {
        for (unsigned cats = 1; cats < 4; cats++) {
            run(seed, cats);
            check_run(cats);
            CHECK(s_notes > 0);
        }
    }
    run(0x1234ABCD, BOTH);
    a = digest();
    CHECK(rando_battle_file(BATTLE_TABLE, &size) == s_file && size == s_size);
    CHECK(rando_battle_file(BATTLE_TABLE + 1, &size) == NULL);
    run(0x1234ABCD, BOTH);
    b = digest();
    CHECK(a == b);
    run(5, BOTH);
    g_rando.cats = BOTH; /* without Cardmon, theirs stay and the rest is drawn */
    memcpy(FIELDSTG_enemies, s_enemies, sizeof s_enemies);
    free(s_file), s_file = NULL;
    rando_battle_apply();
    for (int e = 1; e < ENEMIES; e++) {
        if (FIELDSTG_encounters[(e - 1) / 2 + 1].kind == KIND_CARDMON) {
            CHECK(FIELDSTG_enemies[e].fighter == s_enemies[e].fighter);
        }
    }
    if (a != 0xEA34DE64u) {
        printf("the golden digest is %08X\n", (unsigned)a);
        s_fails++;
    }
    run(0x1234ABCE, BOTH);
    CHECK(digest() != a);
    run(1, 1 << RC_SHOPS); /* neither: nothing moves */
    CHECK(memcmp(FIELDSTG_enemies, s_enemies, sizeof s_enemies) == 0 && rando_battle_file(BATTLE_TABLE, &size) == NULL && s_notes == 0);
    s_no_file = 1;
    run(1, BOTH);
    CHECK(memcmp(FIELDSTG_enemies, s_enemies, sizeof s_enemies) == 0 && rando_battle_file(BATTLE_TABLE, &size) == NULL);
    printf(s_fails ? "%d checks failed\n" : "rando_battle: ok\n", s_fails);
    return s_fails != 0;
}
