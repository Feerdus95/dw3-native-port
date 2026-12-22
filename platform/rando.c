/* The randomizer's run (rando.h): its settings from native.ini, its own memory card, the stamp of what made it and the spoiler.
   saves/rando-<seed>-<id>.mcd, .dw3x  the card and its side file, in card1's place (memcard.c, state.c: g_card_base)
   saves/rando-<seed>-<id>.ini         the settings it was started with and RANDO_VERSION
   saves/rando-<seed>-<id>.spoiler.txt what went where */
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "stage_tables.h"
#include "rando.h"

RandoRun g_rando;
int g_randomizer = 0; /* randomizer = 1 */
#define CATEGORY(up, low) int g_rando_##low = RC_USUAL >> RC_##up & 1;
RANDO_CATEGORIES(CATEGORY)
#undef CATEGORY
#define RANGE(up, low, usual, readers) int g_rando_##low = usual;
RANDO_RANGES(RANGE)
#undef RANGE
int g_rando_exp = 100, g_rando_dv_exp = 100, g_rando_bits = 100;
static uint32_t s_seed;
static char s_base[32];
/* the spoiler while it is made: the stages add to their sections in turn, so each is kept apart until all are in */
static struct {
    char name[32], *text;
    size_t len, room;
} s_sections[24];
static int s_section_count, s_noting;
static uint8_t s_noted[1024]; /* the stages whose lines are in the spoiler: a stage is set up once for each mode */
static int s_quiet;

void native_rando_ini(const char *key, const char *value) {
    if (SDL_strcasecmp(key, "rando_seed") == 0) {
        s_seed = (uint32_t)SDL_strtoul(value, NULL, 16);
    } else if (SDL_strcasecmp(key, "randomizer") == 0 || SDL_strncasecmp(key, "rando_", 6) == 0) {
        option_read(key, value);
    }
}

static unsigned categories(void) {
#define CATEGORY(up, low) g_rando_##low,
    const int on[RC_COUNT] = {RANDO_CATEGORIES(CATEGORY)};
#undef CATEGORY
    unsigned cats = 0;

    for (int i = 0; i < RC_COUNT; i++) {
        cats |= on[i] ? 1u << i : 0;
    }
    return cats;
}

void rando_note(const char *section, const char *fmt, ...) {
    char line[512];
    va_list ap;
    size_t n;
    int i = 0;

    if (!s_noting || s_quiet) {
        return;
    }
    va_start(ap, fmt);
    vsnprintf(line, sizeof line - 1, fmt, ap);
    va_end(ap);
    n = strlen(line);
    line[n++] = '\n';
    while (i < s_section_count && strcmp(s_sections[i].name, section) != 0) {
        i++;
    }
    if (i == (int)SDL_arraysize(s_sections)) {
        return;
    }
    if (i == s_section_count) {
        SDL_strlcpy(s_sections[s_section_count++].name, section, sizeof s_sections[i].name);
    }
    if (s_sections[i].len + n > s_sections[i].room) {
        s_sections[i].room = (s_sections[i].len + n) * 2;
        s_sections[i].text = native_must(realloc(s_sections[i].text, s_sections[i].room), "the randomizer's spoiler");
    }
    memcpy(s_sections[i].text + s_sections[i].len, line, n);
    s_sections[i].len += n;
}

/* The game's glyphs as ASCII (bladegaru.c's glyphs back): what has none is left out */
const char *rando_text(int file, int index) {
    static char out[8][64];
    static uint8_t *text;
    static long size;
    static int have = -1, turn;
    char *o = out[turn = (turn + 1) & 7];
    uint32_t n, at;
    int len = 0;

    if (have != file) {
        free(text);
        text = NULL;
        size = native_read_raw(file, &text);
        have = file;
    }
    SDL_snprintf(o, 64, "#%d", index);
    if (text == NULL || size < 4 || index < 0) {
        return o;
    }
    memcpy(&n, text, 4);
    if ((uint32_t)index >= n || 8 + 4L * index > size) {
        return o;
    }
    memcpy(&at, text + 4 + 4 * index, 4);
    for (; at < (uint32_t)size && text[at] != 0 && len < 62; at++) {
        int c = text[at];

        if (c == 1 && at + 1 < (uint32_t)size) {
            c = text[++at];
            for (int k = 0; k < 5; k++) {
                if (c == "\x01\x04\x05\x13\x1A"[k]) {
                    o[len++] = " ,.'-"[k];
                }
            }
        } else if (c >= 0x04 && c <= 0x0D) {
            o[len++] = (char)('0' + c - 0x04);
        } else if (c >= 0x0E && c <= 0x27) {
            o[len++] = (char)('A' + c - 0x0E);
        } else if (c >= 0x28 && c <= 0x41) {
            o[len++] = (char)('a' + c - 0x28);
        }
    }
    if (len > 0) {
        o[len] = 0;
    }
    return o;
}

/* The stage's name as its banner has it */
const char *rando_place(void) {
    for (int t = 0; t < 2; t++) {
        const StageEntry *e = t ? FIELDSTG_stages : FIELDSTG_extraStages;

        for (; e->mode != 0 && (t || e != FIELDSTG_stages); e++) {
            if (e->init != FIELDSTG_state.stageInit) {
                continue;
            }
            for (const AreaName *a = FIELDSTG_areaNames; a->mode != 0; a++) {
                if (a->mode == e->mode) {
                    return rando_text(RT_STAGES, a->place);
                }
            }
        }
    }
    return "?";
}

/* The stamp: written with a new run; one made by another RANDO_VERSION asks, as the same seed gives another game now */
static void stamp(void) {
    char path[1200], line[128];
    int version = 0;
    FILE *f;

    snprintf(path, sizeof path, "%s/../saves/%s.ini", data_dir(), s_base);
    if ((f = fopen(path, "r")) != NULL) {
        while (fgets(line, sizeof line, f) != NULL) {
            sscanf(line, " version = %d", &version);
        }
        fclose(f);
        if (version == RANDO_VERSION) {
            return;
        }
        const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Quit"},
                                                    {0, 1, "Continue"}};
        const SDL_MessageBoxData box = {SDL_MESSAGEBOX_WARNING, NULL, "Digimon World 2003",
                                        "This randomizer run was started with another version of the port. The same seed gives another game now: "
                                        "enemies, shops and chests won't be the ones you know. Its save still loads.", 2, buttons, NULL};
        int pick = 0;

        if (!SDL_ShowMessageBox(&box, &pick) || pick != 1) {
            exit(0);
        }
    }
    if ((f = fopen(path, "w")) == NULL) {
        LOG("randomizer: can't write %s", path);
        return;
    }
    fprintf(f, "version = %d\nrando_seed = %08X\ncategories = %03X\n", RANDO_VERSION, (unsigned)g_rando.seed, g_rando.cats);
#define RANGE(up, low, usual, readers) fprintf(f, "rando_" #low " = %d\n", g_rando.range[RR_##up]);
    RANDO_RANGES(RANGE)
#undef RANGE
    fclose(f);
}

void native_rando_apply(int off) {
    char path[1200];

    if (!g_randomizer || off) {
        return;
    }
#define RANGE(up, low, usual, readers) g_rando_##low,
    g_rando = (RandoRun){1, s_seed, categories(), {RANDO_RANGES(RANGE)}};
#undef RANGE
    native_rando_order(g_rando.range);
    native_rando_base(s_base, g_rando.seed, native_rando_id(g_rando.seed, g_rando.cats, g_rando.range));
    g_card_base = s_base;
    snprintf(path, sizeof path, "%s/../saves", data_dir());
    SDL_CreateDirectory(path);
    stamp();
    s_noting = 1;
    LOG("randomizer: %s, categories %03X", s_base, g_rando.cats);
    rando_battle_apply();
    rando_party_apply();
    rando_economy_apply();
    rando_chests_apply();
}

int native_rando_on(int cat) { /* native.h, for the patches */
    return cat < 0 ? g_rando.on : rando_has(cat);
}

void native_rando_ready(void) {
    char path[1200];
    FILE *f;

    if (!s_noting) {
        return;
    }
    s_noting = 0;
    snprintf(path, sizeof path, "%s/../saves/%s.spoiler.txt", data_dir(), s_base);
    if ((f = fopen(path, "w")) == NULL) {
        LOG("randomizer: can't write %s", path);
    } else {
        fprintf(f, "Digimon World 2003 randomizer, seed %08X\n", (unsigned)g_rando.seed);
    }
    for (int i = 0; i < s_section_count; i++) {
        if (f != NULL) {
            fprintf(f, "\n== %s ==\n", s_sections[i].name);
            fwrite(s_sections[i].text, 1, s_sections[i].len, f);
        }
        free(s_sections[i].text);
    }
    s_section_count = 0;
    if (f != NULL) {
        fclose(f);
    }
}

void native_rando_stage(void) {
    const StageFuncs *s = g_rando.on ? native_current_stage() : NULL;

    if (s == NULL) {
        return;
    }
    size_t i = (size_t)(s - native_stage_list);

    s_quiet = i < sizeof s_noted && s_noted[i];
    if (i < sizeof s_noted) {
        s_noted[i] = 1;
    }
    rando_economy_stage(s->name);
    rando_chests_stage(s->name);
    s_quiet = 0;
}

const uint8_t *rando_file(int fid, long *size) {
    return g_rando.on ? rando_battle_file(fid, size) : NULL;
}
