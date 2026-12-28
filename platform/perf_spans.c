/* The meter's account of a slow frame (perf.c has the rest). Where its game time went, which the columns don't say: it is what is left of the frame, the game's own code and
   everything of the port's that it calls.

   perf_in / perf_out time a named stretch of the game's thread (a literal's name; one inside another is written in brackets and
   not added up). The first of a new frame writes the last one's under its row when it was late or the game took over half a
   budget: "# 421: slow: game 92.4 ms, events 0.2, recipes 85.1, (clip 3.0), other 7.1".

   For the "other", a thread watches the game's ticks: from the end of a vsync's "events" to the next, without the waits and the
   swap. One that runs over STALL_MS has its thread asked where it is (crash.c), up to four times 4 ms apart, into the log:
   "perf: stall: battle frame 421, 12 ms into the tick: at ..., stack: ...", addresses that llvm-addr2line -fipe dw2003.exe names. */
#include <SDL3/SDL.h>
#include <string.h>
#include "platform.h"

#define SPANS 24
#define STALL_MS 8
#define STALLS 400 /* in a run */

static struct {
    const char *name;
    double began, ms, inner;
} s_span[SPANS];
static int s_spans, s_span_depth, s_span_frame = -1;
static SDL_AtomicInt s_tick, s_tick_on, s_tick_ms; /* the game's tick: its number, whether it is watched, when it began (SDL_GetTicks) */

static int SDLCALL watch_stalls(void *unused) {
    int waited = 0, of = 0, n = 0, total = 0, frame;
    const char *place;
    char where[400];

    (void)unused;
    while (total < STALLS) {
        int id = SDL_GetAtomicInt(&s_tick), ms;

        if (!g_perf || !SDL_GetAtomicInt(&s_tick_on)) {
            SDL_Delay(g_perf ? 2 : 250);
            continue;
        }
        if (perf_waiting()) {
            waited = id; /* its work is done */
        }
        if (id != of) {
            of = id, n = 0;
        }
        ms = (int)SDL_GetTicks() - SDL_GetAtomicInt(&s_tick_ms);
        if (id != waited && n < 4 && ms >= STALL_MS + 4 * n && native_stall_where(where, sizeof where)) {
            if (id == SDL_GetAtomicInt(&s_tick) && SDL_GetAtomicInt(&s_tick_on) && !perf_waiting()) { /* still that tick when it was asked */
                place = perf_frames(&frame);
                LOG("perf: stall: %s frame %d, %d ms into the tick: %s", place, frame, ms, where);
                total++;
            }
            n++;
        }
        SDL_Delay(2);
    }
    return 0;
}

static int span_of(const char *name) {
    int i;

    for (i = 0; i < s_spans; i++) {
        if (s_span[i].name == name || strcmp(s_span[i].name, name) == 0) {
            return i;
        }
    }
    if (s_spans == SPANS) {
        return -1;
    }
    s_span[s_spans].name = name;
    return s_spans++;
}

/* A new frame's first stretch: the last frame's are written, if it was slow, and counted again from nothing */
static void span_frame(void) {
    const int f = s_span_frame;
    char line[400] = "", text[480];
    double top = 0, game;
    int i, n = 0, count;

    perf_frames(&count);
    if (count == f) {
        return;
    }
    if (f >= 0 && count == f + 1 && perf_slow(f, &game)) {
        for (i = 0; i < s_spans && n < (int)sizeof line - 48; i++) {
            if (s_span[i].ms >= 0.05) {
                n += SDL_snprintf(line + n, sizeof line - n, ", %s %.1f", s_span[i].name, s_span[i].ms);
            }
            if (s_span[i].inner >= 0.05) {
                n += SDL_snprintf(line + n, sizeof line - n, ", (%s %.1f)", s_span[i].name, s_span[i].inner);
            }
            top += s_span[i].ms;
        }
        SDL_snprintf(text, sizeof text, "slow: game %.1f ms%s, other %.1f", game, line, SDL_max(game - top, 0.0));
        perf_under(f, text);
    }
    for (i = 0; i < s_spans; i++) {
        s_span[i].ms = s_span[i].inner = 0;
    }
    s_span_frame = count;
}

void perf_in(const char *name) {
    static int watched;
    int i;

    if (!g_perf) {
        return;
    }
    if (!watched) {
        watched = 1;
        native_stall_thread();
        SDL_DetachThread(SDL_CreateThread(watch_stalls, "stall watch", NULL));
    }
    if (strcmp(name, "events") == 0) {
        SDL_SetAtomicInt(&s_tick_on, 0);
    }
    span_frame();
    if ((i = span_of(name)) >= 0) {
        s_span[i].began = perf_now();
    }
    s_span_depth++;
}

void perf_out(const char *name) {
    int i;

    if (s_span_depth == 0) { /* the meter came on in the middle of it */
        return;
    }
    s_span_depth--;
    if ((i = span_of(name)) >= 0 && s_span[i].began > 0) {
        *(s_span_depth > 0 ? &s_span[i].inner : &s_span[i].ms) += perf_now() - s_span[i].began;
        s_span[i].began = 0;
    }
    if (strcmp(name, "events") == 0 && perf_on() && !menu_active()) { /* the vsync's: the game's tick goes on from here */
        SDL_SetAtomicInt(&s_tick_ms, (int)SDL_GetTicks());
        SDL_AddAtomicInt(&s_tick, 1);
        SDL_SetAtomicInt(&s_tick_on, 1);
    }
}
