/* The randomizer's partners (rando.h): the starter packs with the lobby's scene of them, each partner's start and growth, what its
   Digimon learn and how it gets them. Only the game's own 52 Digimon and techniques: BladeGarurumon and the mods' keep theirs */
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "../include/native.h"
#include "rando.h"

#define PARTNERS 8
#define FORMS 44 /* a partner's Digimon, DIGIMON_DATA's entries PARTNERS and up */
#define DIGIMON (PARTNERS + FORMS)

/* the game's tables (engine/game_state.h as patched, battle/report.h): only what is read or changed here has its name used */
typedef struct {
    uint16_t id, battle_stats[6], resistances[7];
    uint16_t skills[7]; /* the plain attack, the five it learns, its signature */
    uint16_t pair_tech;
    uint8_t status_resists[5], skill_levels[6], known_levels[5], exp_level, pair_partner, exp_rate, hp, mp, hp_growth, mp_growth;
    uint8_t stat_growth[6], resist_growth[7]; /* 1-5: result.c of the gym counts on it */
    uint8_t blast_forms[5];                   /* from 1 */
    uint16_t name_id;
    uint8_t family;
} DigimonData;

typedef struct {
    int32_t digimon; /* DIGIMON_DATA's entry, from 1, as its needs' (0 none) */
    struct {
        int16_t digimon, level;
    } needs[2];
    int16_t stat, value; /* 1-6 a battle stat, 7 the level, 8-14 a resistance; 0 none */
} Evolution;

_Static_assert(sizeof(DigimonData) == 0x5A, "DigimonData");
_Static_assert(sizeof(Evolution) == 16, "Evolution");

extern DigimonData *DIGIMON_DATA;
extern uint8_t STARTER_PARTIES[3][3];
extern int32_t STPLNMET_partnerChoices[3][3]; /* the same, the choice's */
extern Evolution STFGTREP_evolutionLists[PARTNERS][FORMS];

/* The name of DIGIMON_DATA's entry N, from 1 (0 none) */
static const char *name(int n) {
    return n > 0 ? rando_text(RT_DIGIMON, DIGIMON_DATA[n - 1].name_id) : "none";
}

/* --- the starter packs --- */

static void draw_packs(void) {
    static const char *const NAMES[3] = {"Balanced", "Powerful", "Maniac"};
    int who[PARTNERS + 1], i;
    RandoRng r;

    rando_seed(&r, g_rando.seed, "party.packs");
    for (i = 0; i < PARTNERS; i++) {
        who[i] = i;
    }
    rando_shuffle(&r, who, PARTNERS);
    who[PARTNERS] = who[rando_below(&r, 6)]; /* nine places for eight: the last pack's third is one of the other packs' */
    for (i = 0; i < 9; i++) {
        STARTER_PARTIES[i / 3][i % 3] = (uint8_t)who[i];
        STPLNMET_partnerChoices[i / 3][i % 3] = who[i];
    }
    for (i = 0; i < 3; i++) {
        rando_note("Starter packs", "%s: %s, %s, %s", NAMES[i], name(who[3 * i] + 1), name(who[3 * i + 1] + 1), name(who[3 * i + 2] + 1));
    }
}

int native_extra_packs(void) {
    return g_extra_packs && !g_rando.on;
}

/* The lobby's scene of a pack (WSTAG212, events 10 to 12) has its three partners by character: each plays as the one drawn */
int native_lobby_look(int set, int character) {
    static const int ROLES[3][3] = {{0xB6, 0x41, 0x42}, {0xB5, 0x22, 0x41}, {0xB4, 0x40, 0x42}};
    static const int LOOKS[PARTNERS] = {0xB6, 0xB4, 0xB5, 0x22, 0x23, 0x40, 0x41, 0x42};
    int i;

    for (i = 0; rando_has(RC_PARTNERS) && set >= 0 && set < 3 && i < 3; i++) {
        if (character == ROLES[set][i]) {
            return LOOKS[STARTER_PARTIES[set][i]];
        }
    }
    return character;
}

static int32_t rd32(const uint8_t *p) {
    int32_t v;

    memcpy(&v, p, 4);
    return v;
}

/* Where line LINE of the text SUB is in the file, or 0 */
static long line_at(const uint8_t *file, long size, int sub, int line) {
    long from, at;

    if (size < 4 * (sub + 1) || rd32(file) < 4 * (sub + 1) || (from = rd32(file + 4 * sub)) <= 0 || from + 4 * (line + 2L) > size ||
        rd32(file + from) <= line) {
        return 0;
    }
    at = from + rd32(file + from + 4 * (line + 1));
    return at > 0 && at < size ? at : 0;
}

/* The scenes' texts, with each partner's greeting in its place: subs 3 to 5 are the packs', their lines 15 to 17 the greetings. A
   line is an offset from its sub, so the drawn partner's is pointed at where the file has it; Veemon's, which it hasn't, is the
   port's (packs_text), put after the file's end. One a language, made again when RETRAD changes Spanish's */
#define SCENE_TEXTS 0x112 /* + LANGUAGE */
#define FIRST_SUB 3
#define FIRST_LINE 15
#define VEEMON 4

static uint8_t *greetings(int fid, long *size) {
    static const uint8_t GREETINGS[PARTNERS][2] = {{3, 15}, {5, 15}, {4, 15}, {4, 16}, {0, 0}, {5, 16}, {4, 17}, {3, 17}}; /* sub, line */
    const uint8_t *own = native_packs_text(fid - SCENE_TEXTS);
    const char *veemon = (const char *)own + rd32(own + 4 * (11 + 1));
    long raw_size, at[PARTNERS], end;
    size_t length = strlen(veemon) + 1;
    uint8_t *raw, *out;
    int i, set, role;

    raw_size = native_read_raw(fid, &raw);
    end = (raw_size + 3) & ~3L;
    for (i = 0; i < PARTNERS; i++) {
        at[i] = i == VEEMON ? end : raw == NULL ? 0 : line_at(raw, raw_size, GREETINGS[i][0], GREETINGS[i][1]);
        if (at[i] == 0 || (i < 3 && line_at(raw, raw_size, FIRST_SUB + i, FIRST_LINE + 2) == 0)) {
            LOG("randomizer: file %d hasn't the partners' greetings", fid);
            free(raw);
            return NULL;
        }
    }
    out = native_must(calloc(1, end + length), "the partners' greetings");
    memcpy(out, raw, raw_size);
    memcpy(out + end, veemon, length);
    for (set = 0; set < 3; set++) {
        for (role = 0; role < 3; role++) {
            int32_t from = rd32(raw + 4 * (FIRST_SUB + set)), line = (int32_t)at[STARTER_PARTIES[set][role]] - from;

            memcpy(out + from + 4 * (FIRST_LINE + role + 1), &line, 4);
        }
    }
    free(raw);
    *size = end + (long)length;
    return out;
}

const uint8_t *rando_party_file(int fid, long *size) {
    static struct {
        uint8_t *data;
        long size;
        int made, retrad;
    } files[7];
    int language = fid - SCENE_TEXTS;

    if (!rando_has(RC_PARTNERS) || language < 0 || language > 6) {
        return NULL;
    }
    if (!files[language].made || files[language].retrad != native_retrad()) {
        free(files[language].data);
        files[language].made = 1;
        files[language].retrad = native_retrad();
        files[language].data = greetings(fid, &files[language].size);
    }
    if (files[language].data != NULL) {
        *size = files[language].size;
    }
    return files[language].data;
}

/* --- the partners --- */

/* N values of a partner dealt again: the same total, none under LOW, and the growths it had go with them, the best to the highest */
static void deal(RandoRng *r, uint16_t *values, uint8_t *growth, int n, int low) {
    uint32_t weight[7], sum = 0;
    int order[7], grow[7], total = 0, spare, left, i, j, t;

    for (i = 0; i < n; i++) {
        total += values[i];
        weight[i] = (rando_next(r) >> 16) + 1;
        sum += weight[i];
        order[i] = i;
        grow[i] = growth[i] < 1 ? 1 : growth[i] > 5 ? 5 : growth[i];
    }
    low = low * n > total ? total / n : low;
    left = spare = total - low * n;
    for (i = 0; i < n; i++) {
        int part = (int)((uint64_t)weight[i] * spare / sum);

        values[i] = (uint16_t)(low + part);
        left -= part;
    }
    for (i = 0; left > 0; i = (i + 1) % n, left--) {
        values[i]++;
    }
    for (i = 1; i < n; i++) { /* both from the highest; ties stay in the table's order */
        for (j = i; j > 0 && values[order[j]] > values[order[j - 1]]; j--) {
            t = order[j], order[j] = order[j - 1], order[j - 1] = t;
        }
        for (j = i; j > 0 && grow[j] > grow[j - 1]; j--) {
            t = grow[j], grow[j] = grow[j - 1], grow[j - 1] = t;
        }
    }
    for (i = 0; i < n; i++) {
        growth[order[i]] = (uint8_t)grow[i];
    }
}

/* the growths' ranges and the usual ones of HP and MP are the game's own partners' */
static void draw_partners(void) {
    const int *range = g_rando.range;
    RandoRng r;
    int i;

    for (i = 0; i < PARTNERS; i++) {
        DigimonData *d = &DIGIMON_DATA[i];
        const uint16_t *s = d->battle_stats, *e = d->resistances;
        const uint8_t *g = d->stat_growth, *h = d->resist_growth;
        int body;

        if (rando_has(RC_STATS)) {
            rando_seed_at(&r, g_rando.seed, "party.stats", "", i);
            deal(&r, d->battle_stats, d->stat_growth, 5, 17);
        }
        if (rando_has(RC_RESISTS)) {
            rando_seed_at(&r, g_rando.seed, "party.resists", "", i);
            deal(&r, d->resistances, d->resist_growth, 7, 60);
        }
        if (rando_has(RC_VITALS)) {
            rando_seed_at(&r, g_rando.seed, "party.vitals", "", i);
            body = rando_range(&r, 0, 100); /* the more HP, the less MP, and so they grow */
            d->hp = (uint8_t)(range[RR_HP_MIN] + (range[RR_HP_MAX] - range[RR_HP_MIN]) * body / 100);
            d->hp_growth = (uint8_t)(60 + 40 * body / 100);
            d->mp = (uint8_t)(range[RR_MP_MIN] + (range[RR_MP_MAX] - range[RR_MP_MIN]) * (100 - body) / 100);
            d->mp_growth = (uint8_t)(30 + 45 * (100 - body) / 100);
        }
        if (rando_has(RC_LEVELING)) {
            rando_seed_at(&r, g_rando.seed, "party.exp", "", i);
            d->exp_rate = (uint8_t)rando_range(&r, 6, 10);
        }
        rando_note("Partners", "%s: HP %d (+%d), MP %d (+%d), EXP a level x%d.%d", name(i + 1), d->hp, d->hp_growth, d->mp, d->mp_growth, d->exp_rate / 10, d->exp_rate % 10);
        rando_note("Partners", "  strength %d (%d), defense %d (%d), spirit %d (%d), wisdom %d (%d), speed %d (%d)", s[0], g[0], s[1], g[1],
                   s[2], g[2], s[3], g[3], s[4], g[4]);
        rando_note("Partners", "  fire %d (%d), water %d (%d), ice %d (%d), wind %d (%d), thunder %d (%d), machine %d (%d), dark %d (%d)",
                   e[0], h[0], e[1], h[1], e[2], h[2], e[3], h[3], e[4], h[4], e[5], h[5], e[6], h[6]);
    }
}

/* --- the techniques --- */

/* the signatures of N Digimon from FIRST on, among themselves: each has its own (its archive's script 11 plays it, whichever it is) */
static void draw_signatures(const char *tag, int first, int n) {
    int tech[FORMS], i;
    RandoRng r;

    for (i = 0; i < n; i++) {
        tech[i] = DIGIMON_DATA[first + i].skills[6];
    }
    rando_seed(&r, g_rando.seed, tag);
    rando_shuffle(&r, tech, n);
    for (i = 0; i < n; i++) {
        DIGIMON_DATA[first + i].skills[6] = (uint16_t)tech[i];
    }
}

static void draw_learnt(void) {
    int pool[FORMS * 5], bag[FORMS * 5], n = 0, i, k, j;
    RandoRng r;

    for (i = PARTNERS; i < DIGIMON; i++) { /* every technique the forms learn, once */
        for (k = 1; k <= 5; k++) {
            int tech = DIGIMON_DATA[i].skills[k];

            for (j = 0; j < n && pool[j] != tech; j++) {
            }
            if (tech != 0 && j == n) {
                pool[n++] = tech;
            }
        }
    }
    for (i = PARTNERS; i < DIGIMON; i++) { /* as many as it had, at the levels it had, none twice */
        int left = n;

        memcpy(bag, pool, sizeof bag);
        rando_seed_at(&r, g_rando.seed, "party.learnt", "", i);
        for (k = 1; k <= 5; k++) {
            if (DIGIMON_DATA[i].skills[k] != 0) {
                j = rando_below(&r, left);
                DIGIMON_DATA[i].skills[k] = (uint16_t)bag[j];
                bag[j] = bag[--left];
            }
        }
    }
}

static void draw_techs(void) {
    int i, k;

    if (rando_has(RC_TECHS)) {
        draw_learnt();
    }
    if (rando_has(RC_SIGNATURES)) {
        draw_signatures("party.signatures", 0, PARTNERS);
        draw_signatures("party.form_signatures", PARTNERS, FORMS);
    }
    for (i = 0; i < DIGIMON; i++) {
        const DigimonData *d = &DIGIMON_DATA[i];
        char line[512];
        int len = snprintf(line, sizeof line, "%s:", name(i + 1));

        for (k = 1; k <= 5; k++) {
            if (d->skills[k] != 0) {
                len += snprintf(line + len, sizeof line - len, " %s (%d),", rando_text(RT_TECHS, d->skills[k]), d->skill_levels[k - 1]);
            }
        }
        snprintf(line + len, sizeof line - len, " signature %s", rando_text(RT_TECHS, d->skills[6]));
        rando_note("Techniques", "%s", line);
    }
}

/* --- the digivolutions --- */

/* Each partner's forms change places among those of their stage, which is the level they learn their signature at. The places keep
   their conditions, and what asks for a form asks for the one now in its place: so every one can be got, as in the game */
static void draw_digivolutions(void) {
    static const char *const STATS[15] = {"", "strength", "defense", "spirit", "wisdom", "speed", "charisma", "level",
                                          "fire", "water", "ice", "wind", "thunder", "machine", "dark"};
    int p, i, k;

    for (p = 0; p < PARTNERS; p++) {
        int now[DIGIMON + 1], group[FORMS], drawn[FORMS], done[FORMS] = {0};
        DigimonData *partner = &DIGIMON_DATA[p];
        RandoRng r;

        for (i = 0; i <= DIGIMON; i++) {
            now[i] = i;
        }
        rando_seed_at(&r, g_rando.seed, "party.digivolutions", "", p);
        for (i = 0; i < FORMS; i++) {
            int n = 0;

            for (k = i; !done[i] && k < FORMS; k++) {
                if (DIGIMON_DATA[PARTNERS + k].skill_levels[5] == DIGIMON_DATA[PARTNERS + i].skill_levels[5]) {
                    group[n] = drawn[n] = PARTNERS + k + 1;
                    n++;
                }
            }
            rando_shuffle(&r, drawn, n);
            for (k = 0; k < n; k++) {
                now[group[k]] = drawn[k];
                done[group[k] - PARTNERS - 1] = 1;
            }
        }
        for (i = 0; i < FORMS; i++) {
            Evolution *e = &STFGTREP_evolutionLists[p][i];
            char line[256];
            int len;

            e->digimon = now[e->digimon];
            len = snprintf(line, sizeof line, "%s, %s:", name(p + 1), name(e->digimon));
            for (k = 0; k < 2; k++) {
                if (e->needs[k].digimon != 0) {
                    e->needs[k].digimon = (int16_t)now[e->needs[k].digimon];
                    len += snprintf(line + len, sizeof line - len, " %s %d", name(e->needs[k].digimon),
                                    e->needs[k].level);
                }
            }
            if (e->stat > 0 && e->stat < 15) {
                snprintf(line + len, sizeof line - len, " %s %d", STATS[e->stat], e->value);
            }
            rando_note("Digivolutions", "%s", line);
        }
        for (i = 0; i < 5; i++) {
            partner->blast_forms[i] = (uint8_t)now[partner->blast_forms[i]];
        }
        rando_note("Blast digivolutions", "%s: %s, %s, %s, %s, %s", name(p + 1), name(partner->blast_forms[0]), name(partner->blast_forms[1]),
                   name(partner->blast_forms[2]), name(partner->blast_forms[3]), name(partner->blast_forms[4]));
    }
}

void rando_party_apply(void) {
    if (rando_has(RC_PARTNERS)) {
        draw_packs();
    }
    if (rando_has(RC_STATS) || rando_has(RC_RESISTS) || rando_has(RC_VITALS) || rando_has(RC_LEVELING)) {
        draw_partners();
    }
    if (rando_has(RC_TECHS) || rando_has(RC_SIGNATURES)) {
        draw_techs();
    }
    if (rando_has(RC_DIGIVOLUTIONS)) {
        draw_digivolutions();
    }
}
