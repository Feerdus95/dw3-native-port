/* build.py --testfight (tools/testmeasure.py): the test battle as a measuring bench. With DW3_MEASURE=FILE the battle's code writes
   what it rolls and works out to FILE, a JSON object a line (docs in tools/testmeasure.py), and these set the battle up:
     DW3_M_TURNS=N     the game ends after N turns of either side (40), or when the battle does
     DW3_M_SEED=N      each turn starts at an entry of the game's table of random numbers drawn from N; unset, they run on as they
                       do in the game. DW3_M_SEEDONCE=1: only the battle's first roll is put there
     DW3_M_SPEED=N     fast forward, N of the game's ticks a frame shown
     DW3_M_REFILL=0    the fighters keep their damage (1: both whole again at each turn)
     DW3_M_P, DW3_M_E  the partner's and the enemy's battle stats as the battle works them out, forced: "spd=300,lvl=40,crit=32"
                       (str def spi wis spd lvl acc eva crit cut triple elem epow family counter r0-r11); the rest stay the game's
     DW3_M_PARTNER=N   the party's first partner (0-7); DW3_TEST_DIGIMON=0 fights as itself
     DW3_M_PLEVEL, DW3_M_PHP, DW3_M_EQ0-5, DW3_M_GAUGE   its level (99), HP (9999), equipment's items and blast gauge
     DW3_M_ELEVEL, DW3_M_ESTR, DW3_M_EMP                 the enemy's level (50), strength in 16ths (1) and MP (0)
     DW3_M_EACT=K      the enemy's action each turn, as its battle table's kinds: 1 its attack, 2 and 3 its techniques
   DW3_TEST_TECH=fight is the partner's plain attack. */
#ifdef DW3_TESTFIGHT
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdlib.h>
#include "platform.h"
#include "../include/native.h"

int VSync(int mode); /* etc.c */

static const char *const FIELDS[] = {"str", "def", "spi", "wis", "spd", "lvl", "acc", "eva", "crit", "cut", "triple", "elem", "epow", "family", "counter",
                                     "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11"};
#define FIELD_COUNT ((int)(sizeof FIELDS / sizeof FIELDS[0]))

static FILE *s_log;
static int s_read, s_lines, s_clock, s_turns, s_limit, s_refill, s_once, s_seeded;
static int s_force[2][FIELD_COUNT];
static char s_forced[2][FIELD_COUNT];
static unsigned s_rng;

int native_measure_get(const char *key, int def) {
    char name[40];
    const char *value;

    SDL_snprintf(name, sizeof name, "DW3_M_%s", key);
    value = SDL_getenv(name);
    return value != NULL && value[0] != '\0' ? SDL_atoi(value) : def;
}

static void force(int side, const char *list) {
    while (list != NULL && *list != '\0') {
        const char *eq = SDL_strchr(list, '='), *end = SDL_strchr(list, ',');
        int i;

        for (i = 0; eq != NULL && i < FIELD_COUNT; i++) {
            if (SDL_strlen(FIELDS[i]) == (size_t)(eq - list) && SDL_strncmp(FIELDS[i], list, (size_t)(eq - list)) == 0) {
                s_force[side][i] = SDL_atoi(eq + 1), s_forced[side][i] = 1;
                break;
            }
        }
        if (eq == NULL || i == FIELD_COUNT) {
            LOG("testmeasure: \"%s\" names no stat", list);
            exit(4);
        }
        list = end != NULL ? end + 1 : NULL;
    }
}

int native_measure(void) {
    const char *path = SDL_getenv("DW3_MEASURE");

    if (!s_read) {
        s_read = 1;
        if (path != NULL && path[0] != '\0') {
            if ((s_log = fopen(path, "w")) == NULL) {
                LOG("testmeasure: can't write %s", path);
                exit(4);
            }
            s_limit = native_measure_get("TURNS", 40);
            s_refill = native_measure_get("REFILL", 1);
            s_once = native_measure_get("SEEDONCE", 0);
            s_seeded = SDL_getenv("DW3_M_SEED") != NULL;
            s_rng = (unsigned)native_measure_get("SEED", 0) * 2654435761u + 0x9E3779B9u;
            if (native_measure_get("SPEED", 0) > 1) {
                g_ff_speed = native_measure_get("SPEED", 0);
            }
            force(0, SDL_getenv("DW3_M_P"));
            force(1, SDL_getenv("DW3_M_E"));
            LOG("testmeasure: to %s, %d turns", path, s_limit);
        }
    }
    return s_log != NULL;
}

/* An event's line: KIND and the numbers NAMES lists ("side,tech,chance"), after its place in the file (n), the battle's clock (t:
   the times of the events taken so far, added) and the vsync */
void native_measure_ev(const char *kind, const char *names, ...) {
    va_list ap;

    if (!native_measure()) {
        return;
    }
    fprintf(s_log, "{\"n\":%d,\"t\":%d,\"vs\":%d,\"ev\":\"%s\"", s_lines++, s_clock, VSync(-1), kind);
    va_start(ap, names);
    while (*names != '\0') {
        const char *end = SDL_strchr(names, ',');
        int len = end != NULL ? (int)(end - names) : (int)SDL_strlen(names);

        fprintf(s_log, ",\"%.*s\":%d", len, names, va_arg(ap, int));
        names += end != NULL ? len + 1 : len;
    }
    va_end(ap);
    fputs("}\n", s_log);
    fflush(s_log);
}

/* SIDE's (0 the partner's, 1 the enemy's) battle stat FIELD (FIELDS' order), VALUE unless DW3_M_P or DW3_M_E forces it */
int native_measure_force(int side, int field, int value) {
    return native_measure() && field >= 0 && field < FIELD_COUNT && s_forced[side != 0][field] ? s_force[side != 0][field] : value;
}

/* The battle takes an event of TYPE that was TIME away. Bits: 1 the fighters are made whole, 2 the run is over (native_measure_end) */
int native_measure_pop(int type, int time) {
    if (!native_measure()) {
        return 0;
    }
    s_clock += time;
    if (type == 2 || type == 3) { /* a turn */
        if (s_turns == s_limit) {
            return 2;
        }
        s_turns++;
        return s_refill ? 1 : 0;
    }
    return type == 1 || (type == 20 && !s_refill) ? 2 : 0; /* the battle's end, or its first knockout: the next partner is the player's pick */
}

/* Where the game's random numbers go now (RANDOM.seed), or -1 to leave them */
int native_measure_seed(void) {
    static int used;

    if (!native_measure() || !s_seeded || (s_once && used)) {
        return -1;
    }
    used = 1;
    s_rng ^= s_rng << 13, s_rng ^= s_rng >> 17, s_rng ^= s_rng << 5;
    return (int)(s_rng >> 8 & 0xFFF);
}

void native_measure_end(void) {
    native_measure_ev("end", "turns", s_turns);
    fclose(s_log);
    LOG("testmeasure: done, %d lines", s_lines);
    exit(0);
}
#endif
