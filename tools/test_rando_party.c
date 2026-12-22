/* The randomizer's partners (platform/rando_party.c) over made-up tables: the same seed gives the same game, another seed another, and
   what must hold whatever is drawn does: packs of three different partners with all eight in them, totals and growths kept, no
   technique twice in a Digimon, every digivolution within its stage and reachable, the port's own entries untouched.
   python tools/run_tests.py rando_party [--x64]; the digest at the end is the same in both */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "../platform/rando_party.c"

#define ENTRIES 60
#define GOLDEN 0xAC548600u /* seed 7: changes only with RANDO_VERSION */

RandoRun g_rando;
int g_extra_packs = 1;
static DigimonData s_base[ENTRIES], s_now[ENTRIES];
static Evolution s_lists[PARTNERS][FORMS];
DigimonData *DIGIMON_DATA = s_now;
uint8_t STARTER_PARTIES[3][3];
int32_t STPLNMET_partnerChoices[3][3];
Evolution STFGTREP_evolutionLists[PARTNERS][FORMS];
static int s_notes, s_retrad;

void rando_note(const char *section, const char *fmt, ...) {
    char line[1024];
    va_list ap;

    va_start(ap, fmt);
    assert(vsnprintf(line, sizeof line, fmt, ap) < (int)sizeof line);
    va_end(ap);
    s_notes++;
}

const char *rando_text(int file, int index) {
    static char out[8][64];
    static int turn;

    turn = (turn + 1) & 7;
    snprintf(out[turn], 64, "%s %d", file == RT_TECHS ? "a technique" : "Digimon", index);
    return out[turn];
}

void *native_must(void *p, const char *what) {
    assert(p != NULL);
    return p;
}

int native_retrad(void) {
    return s_retrad;
}

const void *native_packs_text(int language) { /* 12 lines, the last Veemon's greeting */
    static union {
        int32_t at[32];
        char text[128];
    } own;

    own.at[0] = 12;
    for (int i = 1; i <= 12; i++) own.at[i] = 52;
    snprintf(own.text + 52, 32, "hello from 4%s", language == 6 && s_retrad ? " (R)" : "");
    return &own;
}

/* 8 subs of 20 lines: each says its sub and line; the greetings, whose they are */
static int s_broken;
long native_read_raw(int fid, uint8_t **out) {
    static const int WHO[3][3] = {{0, 6, 7}, {2, 3, 6}, {1, 5, 7}};
    const int count = 20;
    long size = s_broken ? 100 : 4096;
    int32_t at = 32;

    *out = calloc(1, 4096);
    for (int s = 0; s < 8; s++) {
        int32_t line = 4 * (count + 1);

        memcpy(*out + 4 * s, &at, 4);
        memcpy(*out + at, &count, 4);
        for (int l = 0; l < count; l++) {
            memcpy(*out + at + 4 * (l + 1), &line, 4);
            line += 1 + (s >= 3 && s <= 5 && l >= 15 && l <= 17 ? sprintf((char *)*out + at + line, "hello from %d", WHO[s - 3][l - 15])
                                                                : sprintf((char *)*out + at + line, "%d.%d", s, l));
        }
        at += (line + 3) & ~3;
    }
    assert(at <= 4096);
    return size;
}

static void make_tables(void) {
    static const int STAGE[5] = {9, 13, 13, 5, 4}, LEVEL[5] = {60, 70, 85, 90, 99};
    int i, k, stage = 0, in = 0;

    for (i = 0; i < ENTRIES; i++) {
        DigimonData *d = &s_base[i];

        memset(d, 0, sizeof *d);
        d->id = (uint16_t)(1000 + i);
        d->name_id = (uint16_t)(i + 1);
        d->skills[0] = (uint16_t)(i + 1);
        d->skills[6] = (uint16_t)(100 + i);
        for (k = 0; k < 5; k++) {
            d->battle_stats[k] = (uint16_t)(20 + (i * 7 + k * 11) % 41);
            d->stat_growth[k] = (uint8_t)(1 + (i + 2 * k) % 5);
            d->blast_forms[k] = (uint8_t)(i < PARTNERS ? 9 + k * 9 : 0);
        }
        d->battle_stats[5] = 1, d->stat_growth[5] = 3;
        for (k = 0; k < 7; k++) {
            d->resistances[k] = (uint16_t)(60 + (i * 13 + k * 17) % 70);
            d->resist_growth[k] = (uint8_t)(1 + (i + 3 * k) % 5);
        }
        d->hp = 150, d->mp = 100, d->exp_rate = 8;
        if (i >= PARTNERS) {
            for (k = 1; k <= 5; k++) {
                d->skills[k] = (uint16_t)(k == 5 && i % 3 == 0 ? 0 : 200 + (i * 5 + k * 3) % 70);
            }
        }
        if (i >= PARTNERS && i < DIGIMON) {
            d->skill_levels[5] = (uint8_t)LEVEL[stage];
            if (++in == STAGE[stage]) stage++, in = 0;
        }
    }
    for (i = 0; i < PARTNERS; i++) {
        for (k = 0; k < FORMS; k++) { /* the first by its level, each other from one or two before it */
            Evolution *e = &s_lists[i][k];

            e->digimon = PARTNERS + k + 1;
            e->needs[0].level = e->needs[1].level = 1;
            e->stat = 0, e->value = 1;
            if (k == 0) {
                e->stat = 7, e->value = 5;
            } else {
                e->needs[0].digimon = (int16_t)(PARTNERS + 1 + (k * (i + 3)) % k), e->needs[0].level = 20;
                if (k % 7 == 0) e->needs[1].digimon = (int16_t)(PARTNERS + k), e->needs[1].level = 40;
            }
        }
    }
}

static void run(uint32_t seed, unsigned cats) {
    memcpy(s_now, s_base, sizeof s_now);
    memcpy(STFGTREP_evolutionLists, s_lists, sizeof s_lists);
    memset(STARTER_PARTIES, 0, sizeof STARTER_PARTIES);
    memset(STPLNMET_partnerChoices, 0, sizeof STPLNMET_partnerChoices);
    g_rando = (RandoRun){1, seed, cats, RANDO_USUAL_RANGES};
    rando_party_apply();
}

static uint32_t fnv(uint32_t h, const void *p, size_t n) {
    for (const uint8_t *b = p; n--; b++) h = (h ^ *b) * 0x01000193u;
    return h;
}

static uint32_t digest(void) {
    uint32_t h = fnv(0x811C9DC5u, s_now, sizeof s_now);

    h = fnv(h, STARTER_PARTIES, sizeof STARTER_PARTIES);
    return fnv(h, STFGTREP_evolutionLists, sizeof STFGTREP_evolutionLists);
}

static int total(const uint16_t *v, int n) {
    int t = 0;

    while (n--) t += *v++;
    return t;
}

static int total8(const uint8_t *v, int n) {
    int t = 0;

    while (n--) t += *v++;
    return t;
}

static void check_packs(void) {
    int seen = 0, i, k;

    for (i = 0; i < 3; i++) {
        const uint8_t *p = STARTER_PARTIES[i];

        assert(p[0] != p[1] && p[1] != p[2] && p[0] != p[2]);
        for (k = 0; k < 3; k++) {
            assert(p[k] < PARTNERS && STPLNMET_partnerChoices[i][k] == p[k]);
            seen |= 1 << p[k];
        }
    }
    assert(seen == 0xFF);
}

static void check_partners(void) {
    int i, k;

    for (i = 0; i < PARTNERS; i++) {
        const DigimonData *a = &s_base[i], *b = &s_now[i];

        assert(total(a->battle_stats, 6) == total(b->battle_stats, 6) && total(a->resistances, 7) == total(b->resistances, 7));
        assert(total8(a->stat_growth, 6) == total8(b->stat_growth, 6) && total8(a->resist_growth, 7) == total8(b->resist_growth, 7));
        assert(b->battle_stats[5] == 1 && b->stat_growth[5] == 3);
        for (k = 0; k < 5; k++) assert(b->battle_stats[k] >= 17 && b->stat_growth[k] >= 1 && b->stat_growth[k] <= 5);
        for (k = 0; k < 7; k++) assert(b->resistances[k] >= 60 && b->resist_growth[k] >= 1 && b->resist_growth[k] <= 5);
        assert(b->hp >= 130 && b->hp <= 180 && b->hp_growth >= 60 && b->hp_growth <= 100);
        assert(b->mp >= 10 && b->mp <= 200 && b->mp_growth >= 30 && b->mp_growth <= 75);
        assert(b->exp_rate >= 6 && b->exp_rate <= 10);
    }
}

static void check_techs(void) {
    int i, k, j, signatures[2][256] = {{0}};

    for (i = 0; i < DIGIMON; i++) {
        const DigimonData *a = &s_base[i], *b = &s_now[i];

        assert(a->skills[0] == b->skills[0]);
        for (k = 1; k <= 5; k++) {
            assert((a->skills[k] == 0) == (b->skills[k] == 0));
            for (j = 1; j < k; j++) assert(b->skills[k] == 0 || b->skills[k] != b->skills[j]);
        }
        signatures[0][a->skills[6]] += i < PARTNERS ? 1 : 100;
        signatures[1][b->skills[6]] += i < PARTNERS ? 1 : 100;
    }
    assert(memcmp(signatures[0], signatures[1], sizeof signatures[0]) == 0);
}

static void check_digivolutions(void) {
    int p, i, k, more;

    for (p = 0; p < PARTNERS; p++) {
        int got[DIGIMON + 1] = {0}, count = 0;

        for (i = 0; i < FORMS; i++) {
            const Evolution *a = &s_lists[p][i], *b = &STFGTREP_evolutionLists[p][i];

            assert(b->digimon > PARTNERS && b->digimon <= DIGIMON);
            assert(s_now[a->digimon - 1].skill_levels[5] == s_now[b->digimon - 1].skill_levels[5]);
            assert(a->stat == b->stat && a->value == b->value && a->needs[0].level == b->needs[0].level);
        }
        do { /* what can be got from what is had */
            for (more = i = 0; i < FORMS; i++) {
                const Evolution *e = &STFGTREP_evolutionLists[p][i];

                for (k = 0; k < 2 && (e->needs[k].digimon == 0 || got[e->needs[k].digimon]); k++) {
                }
                if (k == 2 && !got[e->digimon]) got[e->digimon] = 1, more = 1, count++;
            }
        } while (more);
        assert(count == FORMS);
        for (i = 0; i < 5; i++) {
            assert(s_now[s_now[p].blast_forms[i] - 1].skill_levels[5] == s_now[s_base[p].blast_forms[i] - 1].skill_levels[5]);
        }
    }
}

static const char *line_of(const uint8_t *f, int sub, int line) {
    const uint8_t *s = f + rd32(f + 4 * sub);

    return (const char *)s + rd32(s + 4 * (line + 1));
}

static void check_lobby(void) {
    static const int ROLES[3][3] = {{0xB6, 0x41, 0x42}, {0xB5, 0x22, 0x41}, {0xB4, 0x40, 0x42}};
    static const int LOOKS[8] = {0xB6, 0xB4, 0xB5, 0x22, 0x23, 0x40, 0x41, 0x42};
    const uint8_t *f, *again;
    char want[32];
    long size = 0;
    int i, k;

    s_broken = 0;
    s_retrad = 0;
    f = rando_party_file(0x112 + 2, &size);
    assert(f != NULL && size > 4096);
    for (i = 0; i < 3; i++) {
        for (k = 0; k < 3; k++) {
            sprintf(want, "hello from %d", STARTER_PARTIES[i][k]);
            assert(strcmp(line_of(f, 3 + i, 15 + k), want) == 0);
            assert(native_lobby_look(i, ROLES[i][k]) == LOOKS[STARTER_PARTIES[i][k]]);
        }
        assert(native_lobby_look(i, 0xB) == 0xB);
    }
    assert(strcmp(line_of(f, 3, 14), "3.14") == 0 && strcmp(line_of(f, 5, 18), "5.18") == 0 && strcmp(line_of(f, 2, 15), "2.15") == 0);
    assert(rando_party_file(0x112 + 2, &size) == f);
    assert(rando_party_file(0x111, &size) == NULL && rando_party_file(0x112 + 7, &size) == NULL);
    s_broken = 1; /* a file that isn't one: the game's stays */
    assert(rando_party_file(0x112 + 3, &size) == NULL);
    s_broken = 0;
    again = rando_party_file(0x112 + 6, &size);
    assert(again != NULL && strcmp((const char *)again + 4096, "hello from 4") == 0);
    s_retrad = 1;
    again = rando_party_file(0x112 + 6, &size);
    assert(again != NULL && strcmp((const char *)again + 4096, "hello from 4 (R)") == 0);
    assert(native_lobby_look(3, 0xB5) == 0xB5 && native_lobby_look(-1, 0xB5) == 0xB5);
}

int main(void) {
    const unsigned all = 1u << RC_PARTNERS | 1u << RC_TECHS | 1u << RC_DIGIVOLUTIONS | 1u << RC_STATS | 1u << RC_RESISTS | 1u << RC_VITALS |
                         1u << RC_LEVELING | 1u << RC_SIGNATURES;
    uint32_t first, seed;
    long size;

    make_tables();
    run(1, 0); /* no category: nothing */
    assert(memcmp(s_now, s_base, sizeof s_now) == 0 && memcmp(STFGTREP_evolutionLists, s_lists, sizeof s_lists) == 0 && s_notes == 0);
    assert(rando_party_file(0x114, &size) == NULL && native_lobby_look(1, 0xB5) == 0xB5 && !native_extra_packs());
    for (seed = 0; seed < 2000; seed++) {
        run(seed, all);
        check_packs();
        check_partners();
        check_techs();
        check_digivolutions();
        assert(memcmp(s_now + DIGIMON, s_base + DIGIMON, sizeof s_now - DIGIMON * sizeof *s_now) == 0);
    }
    run(7, all);
    first = digest();
    check_lobby();
    run(8, all);
    assert(digest() != first);
    run(7, all);
    assert(digest() == first);
    run(7, 1u << RC_TECHS | 1u << RC_SIGNATURES); /* a category's draws are its own */
    {
        uint16_t skills[7];

        memcpy(skills, s_now[20].skills, sizeof skills);
        run(7, all);
        assert(memcmp(skills, s_now[20].skills, sizeof skills) == 0);
    }
    run(7, 1u << RC_VITALS); /* the HP alone, and in the range asked for */
    memcpy(s_now, s_base, sizeof s_now);
    g_rando.range[RR_HP_MIN] = 200, g_rando.range[RR_HP_MAX] = 250;
    rando_party_apply();
    for (seed = 0; seed < PARTNERS; seed++) {
        assert(s_now[seed].hp >= 200 && s_now[seed].hp <= 250 && s_now[seed].exp_rate == s_base[seed].exp_rate);
        assert(memcmp(s_now[seed].battle_stats, s_base[seed].battle_stats, sizeof s_base[seed].battle_stats) == 0);
        assert(memcmp(s_now[seed].skills, s_base[seed].skills, sizeof s_base[seed].skills) == 0);
    }
    g_rando.on = 0;
    assert(native_extra_packs());
    if (first != GOLDEN) {
        printf("digest %08X\n", (unsigned)first);
        return 1;
    }
    return 0;
}
