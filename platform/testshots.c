/* build.py --testfight (tools/testshots.py): the test battle's partner uses one technique by itself, and the game's picture is saved
   every few ticks while the technique's script plays and a while after, to look at an attack without playing it. Then the game ends.
     DW3_TEST_TECH=N   the technique whose action script is N, of the Digimon's Digital Card Battle ones (native_dcb.h: 18, 19, 20),
                       or tID, the game's technique ID as it is, or fight, the plain attack. Used at every turn of the player's, no menu opened
     DW3_TEST_SHOTS=D  the pictures go to folder D (which is there), t<tick>.bmp, with shots.txt: file, tick, vsync, phase a line
     DW3_TEST_EVERY=K  a picture every K ticks of the script (4), the first one at tick 0
     DW3_TEST_WIDTH=W  the pictures' width (640); the window's when it is narrower
     DW3_TEST_HUD=0    the battle's HUD, menus and messages aren't drawn while the pictures are taken
   A tick is an update of the script's task. Once it ends the ticks go on at the same pace for TAIL vsyncs (phase "tail": the damage
   shown, the target back on its feet). A script that misses isn't taken: the next one is */
#ifdef DW3_TESTFIGHT
#include <SDL3/SDL.h>
#include <stdlib.h>
#include "platform.h"
#include "../include/native.h"
#include "../include/native_dcb.h"

#define TAIL 48 /* vsyncs */
#define GAP 12   /* vsyncs without an update of the script: it is gone */

int VSync(int mode); /* etc.c */
void testprof_frame(void); /* testprof.c */

static const char *s_dir;
static int s_read, s_want = -1, s_raw, s_every = 4, s_width = 640, s_hud = 1;
static const void *s_root, *s_missed;
static int s_phase; /* 0 waiting, 1 the script runs, 2 the tail */
static int s_tick, s_due = -1, s_first, s_last, s_over, s_pace, s_shots;

static void setup(void) {
    const char *tech = SDL_getenv("DW3_TEST_TECH"), *every = SDL_getenv("DW3_TEST_EVERY"), *width = SDL_getenv("DW3_TEST_WIDTH");

    if (s_read) {
        return;
    }
    s_read = 1;
    if (tech == NULL) {
        return;
    }
    if (tech[0] == 'f') { /* fight: the plain attack */
        s_raw = -1;
    } else if (tech[0] == 't') {
        s_raw = SDL_atoi(tech + 1);
    } else {
        s_want = SDL_atoi(tech);
    }
    s_dir = SDL_getenv("DW3_TEST_SHOTS");
    s_every = every != NULL && SDL_atoi(every) > 0 ? SDL_atoi(every) : 4;
    s_width = width != NULL && SDL_atoi(width) >= 64 ? SDL_atoi(width) : 640;
    s_hud = SDL_getenv("DW3_TEST_HUD") == NULL || SDL_atoi(SDL_getenv("DW3_TEST_HUD")) != 0;
    LOG("testshots: technique %s, every %d ticks, %d wide, to %s", tech, s_every, s_width, s_dir != NULL ? s_dir : "nowhere");
}

/* The technique the partner DIGIMON uses this turn, 0 the player's choice (patches: player_turn.c) */
int native_test_tech(int digimon) {
    int k, j;

    setup();
    if (s_raw != 0 || s_want < 0) {
        return s_raw;
    }
    k = native_dcb_form(digimon);
    for (j = 0; k >= 0 && j < NATIVE_DCB[k].techs; j++) {
        if (NATIVE_DCB[k].tech[j].script == s_want) {
            return native_dcb_tech(k) + j;
        }
    }
    LOG("testshots: Digimon %d has no technique with script %d (row %d: are its files in data/custom and data/mods, and its option on?)",
        digimon, s_want, k);
    exit(3);
}

/* Each update of a battle script (patches: battle_script.c): the partner's first one that is the technique's and hits is followed */
void native_test_script(const void *script, int index, int enemy, int state, int miss) {
    setup();
    if (s_dir == NULL || s_phase == 2 || (s_want < 0 && s_raw <= 0)) {
        return;
    }
    if (s_phase == 0) {
        if (enemy != 0 || (s_want >= 0 && index != s_want) || script == s_missed) {
            return;
        }
        if (miss) {
            LOG("testshots: script %d misses, not taken", index);
            s_missed = script;
            return;
        }
        s_root = script, s_phase = 1, s_tick = 0, s_first = VSync(-1);
        LOG("testshots: script %d starts at vsync %d", index, s_first);
    }
    if (script != s_root) {
        return;
    }
    if (state >= 2) {
        s_over = 1;
        return;
    }
    s_last = VSync(-1);
    if (s_tick % s_every == 0) {
        s_due = s_tick;
    }
    s_tick++;
}

/* The battle's layer of menus is left out of the frame (gpu_draw.c DrawOTag) */
int testshots_no_hud(void) {
    return s_phase != 0 && !s_hud;
}

static void shoot(int tick, int vsync) {
    SDL_Surface *shot = NULL, *small;
    char path[1200];
    FILE *list;

    gfx_present(NULL, 0, &shot);
    if (shot == NULL) {
        LOG("testshots: no picture at tick %d", tick);
        return;
    }
    if (shot->w > s_width) {
        small = SDL_ScaleSurface(shot, s_width, shot->h * s_width / shot->w, SDL_SCALEMODE_LINEAR);
        if (small != NULL) {
            SDL_DestroySurface(shot);
            shot = small;
        }
    }
    SDL_snprintf(path, sizeof path, "%s/t%04d.bmp", s_dir, tick);
    if (!SDL_SaveBMP(shot, path)) {
        LOG("testshots: %s: %s", path, SDL_GetError());
    }
    SDL_DestroySurface(shot);
    SDL_snprintf(path, sizeof path, "%s/shots.txt", s_dir);
    list = fopen(path, s_shots++ == 0 ? "w" : "a");
    if (list != NULL) {
        fprintf(list, "t%04d.bmp %d %d %s\n", tick, tick, vsync - s_first, s_phase == 1 ? "script" : "tail");
        fclose(list);
    }
}

/* Each frame shown (video.c present_frame), before it is */
void testshots_present(void) {
    int now, tick;

    native_measure(); /* DW3_MEASURE's own setup, from the first frame (testmeasure.c) */
    testprof_frame();
    if (s_phase == 0) {
        return;
    }
    now = VSync(-1);
    if (s_phase == 1 && (s_over || now - s_last > GAP)) {
        s_phase = 2;
        s_pace = s_tick > 1 ? (s_last - s_first + (s_tick - 1) / 2) / (s_tick - 1) : 2;
        s_pace = s_pace < 1 ? 1 : s_pace;
        s_due = -1;
        LOG("testshots: the script ended after %d ticks, %d vsyncs (%d a tick)", s_tick, s_last - s_first, s_pace);
        s_last = now;
    }
    if (s_phase == 2) {
        tick = s_tick + (now - s_last) / s_pace;
        if (now - s_last > TAIL) {
            LOG("testshots: done, %d pictures", s_shots);
            exit(0);
        }
        if (tick % s_every == 0 && tick != s_due) {
            s_due = tick;
            shoot(tick, now);
        }
        return;
    }
    if (s_due >= 0) {
        shoot(s_due, now);
        s_due = -1;
    }
}
#endif
