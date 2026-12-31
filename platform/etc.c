/* libetc: the vsync. There are no interrupts natively: the vsync "happens"
   when the game waits for it (VSync, native_wait_vblank), which keeps real
   time, runs the callback the interrupt would have run and shows the frame. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "platform.h"
#include "tween.h"

int getMode(void); /* main/game/state.c */

extern int NTSC_MODE; /* the game's, src/main/data/eu_settings.c */
void pad_update(void);

SAVED static void (*s_vsync_cb)(void);
static uint64_t s_next_ns;  /* when the next vsync is due */
SAVED static int s_vsyncs;        /* since boot */
static int s_in_cb;

static uint64_t period_ns(void) {
    return NTSC_MODE ? 1000000000ull / 60 : 1000000000ull / 50;
}

/* Fast forward: of every g_ff_speed vsyncs one is real (waited for, shown,
   heard), the rest run the game at once; movies keep their time */
static int s_real = 1, s_ff_tick;

/* The vsyncs shown, in the game's 1/256 steps (GFX.time's): what a held button's repeat counts
   with ff_menu_speed, so a menu repeats at its normal pace in fast forward (pad/port.c patch) */
static unsigned s_real_time;

int native_real_time(void) {
    return (int)(s_real_time >> 8);
}

/* ui_game.h; starts past 0 by more than any screen's lifetime, so that a time never set reads as long ago */
uint64_t ui_ticks(void) {
    return 10000 + (uint64_t)s_real_time * 1000 / (60 * 256);
}

int native_real_vsync(void) {
    return s_real;
}

/* Whether what the game draws now will be shown. vblank() shows the picture before its callback flips the buffers, so that
   is two vsyncs on, not one (tools/test_ff.c); the other frames are never seen (x2 to x5 draw one in g_ff_speed) */
int native_next_real(void) {
    int speed = native_skip_blank() == 255 ? 8 : g_ff_speed;

    return speed <= 1 || movie_playing() || (s_ff_tick + 2) % speed == 0;
}

/* A fight in fast forward builds only the frames it draws: the meshes' projection, light and packets are most of a tick's time, and
   those of a frame DrawOTag leaves out feed nothing. drawFrame's callbacks build a frame a vsync before DrawOTag takes it, so its
   plan is made there, a vsync ahead of native_next_real. When the two disagree (the speed changed in between, or a tick took two
   vsyncs) the frame without meshes isn't drawn and the next second's are all built */
static int s_ff_built = 1, s_ff_all;

void native_ff_plan(void) {
    int speed = native_skip_blank() == 255 ? 8 : g_ff_speed;

    s_ff_all -= s_ff_all > 0;
    s_ff_built = speed <= 1 || movie_playing() || !gte_in_battle() || s_ff_all > 0 || (s_ff_tick + 3) % speed == 0;
#ifdef DW3_TESTFIGHT /* build.py --testfight: DW3_TEST_FF_ALL builds every frame, as fast forward did, to measure this against */
    s_ff_built |= SDL_getenv("DW3_TEST_FF_ALL") != NULL;
#endif
}

int native_ff_built(void) {
    return s_ff_built;
}

/* DrawOTag's: the frame it is given was built without its meshes */
int native_ff_unbuilt(void) {
    if (!s_ff_built && native_next_real()) {
        s_ff_all = 60;
    }
    return !s_ff_built;
}

unsigned native_frame(void) {
    return (unsigned)s_vsyncs;
}

/* perf = 1 in a battle at x2 or more: every 120 shown frames, how long the frames took from one shown frame to the next (the
   wait included) and the worst of them, in ms; the vsync's own period is the line a frame must keep under */
static void ff_stats(int speed) {
    static uint64_t last;
    static double sum, worst;
    static int n;
    uint64_t t = SDL_GetTicksNS();

    if (!g_perf || speed <= 1 || !gte_in_battle()) {
        last = 0, n = 0;
        return;
    }
    if (last != 0) {
        double ms = (double)(t - last) / 1e6;

        sum += ms, n++;
        worst = ms > worst || n == 1 ? ms : worst;
        if (n == 120) {
            fprintf(stderr, "ff x%d: %d shown frames, mean %.2f ms, worst %.2f ms (the vsync is %.2f ms)\n", speed, n, sum / n, worst, period_ns() / 1e6);
            sum = worst = 0, n = 0;
        }
    }
    last = t;
}

/* One vsync: wait for its time, run the callback, show the frame */
/* once a vsync: the page of the boxes' frames put back if something wrote over it, and where the game was noted */
static void keep_vram(void) {
    static int noted;
    char what[96], line[160];

    if (native_vram_keep(what, sizeof what) && noted < 20) {
        noted++;
        snprintf(line, sizeof line, "vram page: %s, mode %04X, vsync %d", what, getMode(), s_vsyncs);
        native_log("%s", line);
        native_note(line);
    }
}

static void vblank(void) {
    uint64_t now;
    int speed = native_skip_blank() == 255 ? 8 : g_ff_speed; /* a skip runs unseen at x8 (mods.c) */

    tween_wait(); /* display_fps: the pictures up to this vsync */
    now = SDL_GetTicksNS();
    s_real = speed <= 1 || movie_playing() || ++s_ff_tick >= speed;
    if (s_real || !gte_redraws_all()) { /* those screens queue nothing in fast forward's unseen vsyncs (DrawOTag): what is queued only ages in those shown */
        soft_age();
    }
    if (s_real) { /* the meter counts the shown frames: in fast forward the time between two of them */
        perf_enter(period_ns() / 1e6);
    }
    if (s_real) {
        ff_stats(speed);
        s_real_time += NTSC_MODE ? 0x100 : 0x133;
        s_ff_tick = 0;
        if (s_next_ns == 0 || now > s_next_ns + 100000000ull) {
            s_next_ns = now; /* first one, or we fell behind (debugger): don't catch up */
        } else if (now < s_next_ns && !trace_on()) {
            perf_begin(PF_WAIT);
            SDL_DelayPrecise(s_next_ns - now);
            perf_end(PF_WAIT);
        }
        if (!tween_on()) { /* (display_fps shows its pictures at their own times) */
            uint64_t t = SDL_GetTicksNS(), held;

            /* the screen's turn: it still has the last picture when its vsyncs come later than these (59.94 Hz), or after a hitch.
               Time it holds the game for is not behind, to be caught up: the ticks would come in a burst, each one held in turn,
               and this clock would never be waited for again */
            perf_begin(PF_WAIT);
            gfx_frame_wait();
            perf_end(PF_WAIT);
            held = SDL_GetTicksNS() - t;
            if (held > 1000000) {
                s_next_ns = t + held;
            }
        }
        s_next_ns += period_ns();
    }
    s_vsyncs++;
    keep_vram();
    gte_precise_frame();
    f3d_frame();
    if (!pump_events()) {
        exit(0);
    }
    while (s_real && menu_active()) { /* the game waits for the options menu (over a frame that was drawn: not in an unseen vsync) */
        present_frame();
        SDL_Delay(16);
        if (!pump_events()) {
            exit(0);
        }
        s_next_ns = 0;
        perf_reset();
    }
    if (s_real) {
        if (!tween_on()) {
            perf_begin(PF_PRESENT);
            present_frame();
            perf_end(PF_PRESENT);
        }
        native_effects_warm();
    }
    pad_update();
    if (s_vsync_cb != NULL && !s_in_cb) {
        s_in_cb = 1;
        s_vsync_cb();
        s_in_cb = 0;
    }
    if (s_real) {
        now = SDL_GetTicksNS();
        tween_vsync(now, s_next_ns > now ? s_next_ns : now + period_ns(), speed > 1 || movie_playing() || menu_active(), s_next_ns <= now);
    } else {
        tween_vsync(now, now + period_ns(), 1, 0);
    }
    movie_vblank(NTSC_MODE ? 60 : 50);
    if (s_real) {
        audio_vblank(NTSC_MODE ? 60 : 50);
    }
}

/* The frame's end (display.c's flip): the one place the game waits for a
   vsync once it runs, with nothing on the stack but main and drawFrame */
void native_wait_vblank(void) {
    vblank();
    trace_frame();
    state_frame();
}

int ResetCallback(void) {
    s_vsync_cb = NULL;
    return 0;
}

int VSyncCallback(void (*f)(void)) {
    s_vsync_cb = f;
    return 0;
}

/* 0: wait for the next vsync; n > 1: for n since the last call; 1: don't
   wait; < 0: the vsyncs since boot. Returns the vsyncs since boot otherwise
   (the PSX returned the hblanks since the last one; nothing here reads it). */
int VSync(int mode) {
    SAVED static int s_last;
    int n;

    if (mode < 0) {
        return s_vsyncs;
    }
    if (mode == 0) {
        vblank();
    } else if (mode > 1) {
        for (n = s_last + mode - s_vsyncs; n > 0; n--) {
            vblank();
        }
    }
    s_last = s_vsyncs;
    return s_vsyncs;
}

/* The game's divisions by a variable (build.py's mips_divisions): what the
   R3000 gives where x86 would trap. By zero, the quotient is -1 (1 for a
   negative signed dividend, all ones unsigned) and the remainder the dividend;
   INT_MIN / -1 is INT_MIN, remainder 0. On the PSX the compiler's check would
   have stopped at a break, so each one is logged: the port went somewhere the
   PSX didn't. */
static void div_trap(const char *op, int32_t n, const void *from) {
    static int logged;

    if (logged < 20) {
        logged++;
        native_log("division by zero (%s %d) from %p", op, n, from);
    }
}

int32_t native_sdiv(int32_t n, int32_t d) {
    if (d == 0) {
        div_trap("sdiv", n, __builtin_return_address(0));
        return n < 0 ? 1 : -1;
    }
    return d == -1 ? (int32_t)(0u - (uint32_t)n) : n / d;
}

int32_t native_srem(int32_t n, int32_t d) {
    if (d == 0) {
        div_trap("srem", n, __builtin_return_address(0));
        return n;
    }
    return d == -1 ? 0 : n % d;
}

uint32_t native_udiv(uint32_t n, uint32_t d) {
    if (d == 0) {
        div_trap("udiv", (int32_t)n, __builtin_return_address(0));
        return 0xFFFFFFFFu;
    }
    return n / d;
}

uint32_t native_urem(uint32_t n, uint32_t d) {
    if (d == 0) {
        div_trap("urem", (int32_t)n, __builtin_return_address(0));
        return n;
    }
    return n % d;
}
