/* The debug keys (native.ini: debug = 1), run at the frame's end:
     F1  the stage select (STAGSLCT), the developers' menu: stages, scenes,
         test battles
     F3  the sound test (SOUNDTST), F4 the vibration test (SHOCKTST): the
         European stage select has no lines for them
     F2  GAME (the save data and the mode) to game_<vsync>.bin, to compare
         with an emulator on the same save
     F5  savestate to saves/quick.state, F9 load it
   A savestate is the game's variables (main's and the overlays', one range:
   memory.c), the heap, the overlay areas, VRAM and the platform's console
   state (SAVED: GPU, GTE, SPU, sequencer). It belongs to the exe that wrote
   it: another build has other addresses, so it is refused. Not during a
   movie, whose stream is a host file. */
#include <SDL3/SDL.h>
#include <string.h>
#include "platform.h"
#include "scene.h"
#include "../include/native.h"

extern uint8_t game_vars_begin[], ovl_sub_end[];
extern uint32_t HEAP_BASE[];
extern uint8_t OVERLAY_VRAM[], STAGE_VRAM[];
extern uint8_t GAME[];  /* the game's GameState */
int getMode(void);      /* main/game/state.c */
void requestMode(int mode, int arg);
int VSync(int mode);    /* etc.c */
void loadFont(void);    /* main/text/font.c */

#define GAME_DUMP_SIZE 0x26F0 /* up to its methods (EU) */
#define MODE_STAGE_SELECT 0x1500
#define MODE_SOUND_TEST 0x800     /* SOUNDTST */
#define MODE_VIBRATION_TEST 0x900 /* SHOCKTST */

uint32_t native_code_crc(void); /* fill.c */

typedef struct {
    char magic[4];
    uint32_t version;           /* STATE_VERSION */
    uint32_t begin, size, heap; /* where and how big the variables are */
    uint32_t code;              /* and the exe's code: the state has its functions' addresses */
} Header;

#define STATE_VERSION 2 /* goes up with the parts below */

static int s_key;

/* --field MODE [--progress N] (main.c): the field to jump to once the game
   reaches the language select or the title, as the stage select does, at
   that story point (GAME.progress) if given; for the field editor's Test */
int g_field_mode, g_field_progress = -1, g_field_event, g_field_at_x = -1, g_field_at_y;
/* --set CODE=VALUE: the flags and items the editor's story point assumes, set as
   actions (main/game/events.c's codes) before the field */
int g_field_sets[64][2], g_field_set_count;
int g_field_arg; /* --arg N: the mode's argument (the stage select's scene test takes 1) */
int g_dev_party; /* --dev-party: digivolutions, items and money, so no panel comes up empty (tools/screens.py) */
int getPartyMember(int);             /* main/game/party.c */
void *getPartnerStats(int);          /* engine/game/partner.c */
int addPartnerEntry(int, int);       /* main/game/partner.c */
void setPartnerSlots(int, int16_t *);
int getPartnerEntry(int, int, int16_t *); /* a PartnerEntry: id, level, ..., skills[6] from +8 */
int setPartnerEntry(int, int, int16_t *);
extern void *(*GET_DIGIMON)(int id); /* NULL for an id that is no Digimon */
int g_field_party; /* --party N: the starter set (0-2) given when there is no party */
void applyAction(int code, int value); /* main/game/events.c */
void setParty(int set);                /* main/game/party.c */
#define GAME_PARTY 0x70
#define GAME_PROGRESS 0x263C
#define GAME_MODE 0x26C4 /* EU */
#define MODE_TITLE 0xE00
#define MODE_LANGUAGE 0x1600

void state_key(int key) {
    if (key == SDLK_F1 || key == SDLK_F2 || key == SDLK_F3 || key == SDLK_F4 || key == SDLK_F5 || key == SDLK_F9) {
        s_key = key;
    }
}

typedef struct {
    void *p;
    size_t n;
} Part;

#define PARTS 6

/* The parts, in file order */
static int parts(Part list[PARTS]) {
    list[0] = (Part){game_vars_begin, (size_t)(ovl_sub_end - game_vars_begin)};
    list[1] = (Part){HEAP_BASE, NATIVE_HEAP_SIZE};
    list[2] = (Part){OVERLAY_VRAM, 512 * 1024};
    list[3] = (Part){STAGE_VRAM, 512 * 1024};
    list[4] = (Part){g_vram, VRAM_W * VRAM_H * 2};
    list[5] = (Part){native_sound_heads, sizeof native_sound_heads};
    return PARTS;
}

static void state_path(char *path, size_t n) {
    snprintf(path, n, SDL_strcmp(g_card_base, "card1") ? "%s/../saves/%s.quick.state" : "%s/../saves/quick.state", data_dir(), g_card_base);
}

static Header header(void) {
    Header h = {{'D', 'W', '3', 'S'}, STATE_VERSION, (uint32_t)(uintptr_t)game_vars_begin,
                (uint32_t)(ovl_sub_end - game_vars_begin), NATIVE_HEAP_SIZE, native_code_crc()};

    return h;
}

static void save_state(void) {
    char path[1200], tmp[1210];
    Header h = header();
    Part list[PARTS];
    int i, n = parts(list);
    FILE *f;
    int ok;

    soft_all();
    state_path(path, sizeof path);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if ((f = fopen(tmp, "wb")) == NULL) {
        LOG("state: can't write %s", tmp);
        return;
    }
    ok = fwrite(&h, sizeof h, 1, f) == 1;
    for (i = 0; i < n && ok; i++) {
        ok = fwrite(list[i].p, list[i].n, 1, f) == 1;
    }
    ok = fclose(f) == 0 && ok;
    if (ok && SDL_RenamePath(tmp, path)) { /* never a half-written state over a good one */
        LOG("state: saved %s", path);
    } else {
        LOG("state: saving %s failed", path);
        SDL_RemovePath(tmp);
    }
}

static void load_state(void) {
    char path[1200];
    Header h, want = header();
    Part list[PARTS];
    int i, n = parts(list);
    FILE *f;
    long size = sizeof h;

    for (i = 0; i < n; i++) {
        size += (long)list[i].n;
    }
    state_path(path, sizeof path);
    if ((f = fopen(path, "rb")) == NULL) {
        LOG("state: no %s (F5 saves one)", path);
        return;
    }
    fseek(f, 0, SEEK_END);
    if (ftell(f) != size || fseek(f, 0, SEEK_SET) != 0 || fread(&h, sizeof h, 1, f) != 1 || memcmp(&h, &want, sizeof h) != 0) {
        LOG("state: %s is from another build, not loaded", path);
        fclose(f);
        return;
    }
    native_read_wait(); /* a disc read still in flight would write over what is loaded */
    for (i = 0; i < n; i++) {
        if (fread(list[i].p, list[i].n, 1, f) != 1) {
            LOG("state: %s cut short", path); /* can't happen: the size was checked */
        }
    }
    fclose(f);
    spu_cd_clear();
    soft_discard();
    native_vram_keep_reset();
    scene_reset();
    gfx_sync(1);
    LOG("state: loaded %s", path);
}

static void dump_game(void) {
    char path[64];
    FILE *f;

    snprintf(path, sizeof path, "game_%05d.bin", VSync(-1));
    if ((f = fopen(path, "wb")) == NULL || fwrite(GAME, GAME_DUMP_SIZE, 1, f) != 1) {
        LOG("dump: can't write %s", path);
    } else {
        LOG("dump: %s, mode %04X", path, getMode());
    }
    if (f != NULL) {
        fclose(f);
    }
}

#ifdef MENU_EDITOR
extern int32_t LANGUAGE; /* the game's: 6 is RETRAD */
#endif

void state_frame(void) {
    int key = s_key;

    s_key = 0;
#ifdef DW3_TESTFIGHT /* DW3_TEST_STATE=A,B: F5 and F9 at those frames */
    {
        static int at[2] = {-1, -1}, n;

        if (n++ == 0 && getenv("DW3_TEST_STATE") != NULL) {
            SDL_sscanf(getenv("DW3_TEST_STATE"), "%d,%d", &at[0], &at[1]);
        }
        key = n == at[0] ? SDLK_F5 : n == at[1] ? SDLK_F9 : key;
    }
#endif
    native_dcb_refresh();
    if (g_field_mode != 0 && (getMode() >> 8 == MODE_TITLE >> 8 || getMode() >> 8 == MODE_LANGUAGE >> 8)) {
        int title = MODE_TITLE;

        LOG("field: mode %04X%s", g_field_mode, g_field_progress >= 0 ? ", with a story point" : "");
        if (getMode() >> 8 == MODE_LANGUAGE >> 8) {
            loadFont(); /* as F1: the language select wipes the font */
        }
        if (g_field_progress >= 0) {
            memcpy(GAME + GAME_PROGRESS, &g_field_progress, 4);
        }
        /* no save: the party a new game is given (a starter set), which battles need */
        if (*(int32_t *)(GAME + GAME_PARTY) < 0) {
            setParty(g_field_party);
        }
        if (g_dev_party) {
            for (int m = 0; m < 3; m++) {
                int p = getPartyMember(m), n = 0;
                int16_t ids[3] = {0, 0, 0};

                /* twelve forms, so the lab's list is full and scrolls; the first three in the slots */
                for (int id = 9, got = 0; p >= 0 && id < 600 && got < 12; id++) {
                    if (GET_DIGIMON(id) != NULL && addPartnerEntry(p, id)) {
                        if (n < 3) {
                            ids[n++] = (int16_t)id;
                        }
                        got++;
                    }
                }
                setPartnerSlots(p, ids);
                /* six techniques each, known, two marked and the sixth the last one, so the lists aren't empty */
                for (int k = 0; k < n; k++) {
                    int16_t entry[16];

                    getPartnerEntry(p, ids[k], entry);
                    entry[1] = 33; /* level: two digits, the widest */
                    for (int t = 0; t < 6; t++) {
                        entry[4 + t] = (int16_t)((100 + m * 6 + t) | 0x2000 | (t == 1 || t == 3 ? 0x4000 : 0) | (t == 5 ? 0x8000 : 0));
                    }
                    setPartnerEntry(p, ids[k], entry);
                }
                if (p >= 0) {
                    *(int16_t *)((uint8_t *)getPartnerStats(p) + 0x1E) = 99; /* TP, for the gym */
                }
            }
            *(int32_t *)(GAME + 0x6C) = 999999; /* money */
            memset(GAME + 0x7C + 1, 2, 0x192);  /* two of every item */
            memset(GAME + 0x3A2, 2, 0x13D);     /* and of every card, */
            memset(GAME + 0x4DF, 1, 0x13D);     /* seen */
        }
        for (int i = 0; i < g_field_set_count; i++) {
            applyAction(g_field_sets[i][0], g_field_sets[i][1]);
        }
#ifdef DW3_TESTFIGHT /* build.py --testfight */
        if (getenv("DW3_TESTFIGHT") != NULL) {
            void native_testfight(const int *team, int enemy, int hp, int strength);
            int team[9] = {213}, m = 0, k = 0;
            const char *d = getenv("DW3_TEST_DIGIMON"), *e = getenv("DW3_TEST_ENEMY"), *hp = getenv("DW3_TEST_HP"), *str = getenv("DW3_TEST_STRENGTH");

            while (d != NULL) { /* "386+388,214,144": a partner each, with the Digimon it can change into */
                char *end;

                team[m * 3 + k] = (int)strtol(d, &end, 10);
                if (*end == '+' && k < 2) {
                    k++;
                } else if (*end == ',' && m < 2) {
                    m++, k = 0;
                } else {
                    break;
                }
                d = end + 1;
            }
            native_testfight(team, e != NULL ? atoi(e) : 358, hp != NULL ? atoi(hp) : 30000, str != NULL ? atoi(str) : 1);
        }
#endif
        /* as if from the title: from another mode the field puts the player
           back where a field was left (GAME.fieldPos, 0, 0 here), not at
           its start (fieldstg/field.c startField) */
        memcpy(GAME + GAME_MODE, &title, 4);
#ifdef MENU_EDITOR
        native_set_retrad(1); /* the layout is RETRAD's: its text, its file */
        LANGUAGE = 6;
#endif
        requestMode(g_field_mode, g_field_arg);
        g_field_mode = 0;
    }
    if (key == SDLK_F1 || key == SDLK_F3 || key == SDLK_F4) {
        int mode = key == SDLK_F1 ? MODE_STAGE_SELECT : key == SDLK_F3 ? MODE_SOUND_TEST : MODE_VIBRATION_TEST;

        LOG("debug: mode %04X (vsync %d, from mode %04X)", mode, VSync(-1), getMode());
        if (getMode() >> 8 == 0x16) {
            /* the language select wipes the font, which the next movie's end
               loads again (stdwtitl/movie.c): the same here */
            loadFont();
        }
        requestMode(mode, 0);
    } else if (key == SDLK_F2) {
        dump_game();
    } else if ((key == SDLK_F5 || key == SDLK_F9) && movie_playing()) {
        LOG("state: not during a movie");
    } else if (key == SDLK_F5) {
        save_state();
    } else if (key == SDLK_F9) {
        load_state();
    }
}
