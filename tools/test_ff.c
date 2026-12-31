/* Fast forward in a fight: every picture shown is a buffer drawn for it, at every speed (platform/etc.c against the game's
   two buffers: drawFrame waits for the vsync, whose callback flips, then draws the other buffer). And the game's pace against a
   screen that takes one picture at a time: it is its own clock's, waited for, never that of presents held by a screen that is full.
   The clock is this file's: time passes in the waits, in the work of a tick and in what the screen holds. Run by run_tests.py */
#include <SDL3/SDL.h>
#include <stdint.h>

static uint64_t s_clock = 1000000000, s_slept;
static void sleep_ns(uint64_t ns) {
    s_clock += ns, s_slept += ns;
}
#define SDL_GetTicksNS() (s_clock)
#define SDL_DelayPrecise(ns) sleep_ns(ns)
#define SDL_Delay(ms) (s_clock += (uint64_t)(ms) * 1000000)
#include "../platform/etc.c"
#include <assert.h>

int NTSC_MODE = 1, g_ff_speed = 1, g_perf;
static int s_drawn[2], s_disp, s_game, s_shown, s_menu_on;

/* The screen (Direct3D 12's swap chain, with vsync): a picture presented is shown at the next vsync, and until then there is no
   place for another: gfx_frame_wait waits for it, and a present not waited for is held */
static uint64_t s_screen_ns, s_free_at;
static int s_held;

void gfx_frame_wait(void) {
    if (s_screen_ns != 0 && s_clock < s_free_at) {
        s_clock = s_free_at;
    }
}

void pad_update(void) {}
void present_frame(void) {
    if (s_screen_ns != 0) {
        if (s_clock < s_free_at) {
            s_clock = s_free_at, s_held++;
        }
        s_free_at = (s_clock / s_screen_ns + 1) * s_screen_ns;
        return;
    }
    /* the last tick's picture waits for this vsync's flip: what is shown is the one before */
    if (s_game > 4 && s_drawn[s_disp] != s_game - 2) {
        printf("x%d: tick %d shows the frame of tick %d\n", g_ff_speed, s_game, s_drawn[s_disp]);
        exit(1);
    }
    s_shown++;
    s_menu_on = 0;
}
int pump_events(void) { return 1; }
int menu_active(void) { return s_menu_on; }
int movie_playing(void) { return 0; }
void movie_vblank(int hz) {}
void audio_vblank(int hz) {}
int native_skip_blank(void) { return 0; }
int gte_in_battle(void) { return 1; }
int gte_redraws_all(void) { return 1; }
void gte_precise_frame(void) {}
void f3d_frame(void) {}
void soft_age(void) {}
void perf_begin(int s) {}
void perf_end(int s) {}
void perf_enter(double ms) {}
void perf_reset(void) {}
void native_effects_warm(void) {}
void state_frame(void) {}
int trace_on(void) { return 0; }
void trace_frame(void) {}
int getMode(void) { return 0; }
int native_vram_keep(char *note, int size) { return 0; }
void native_note(const char *line) {}
void native_log(const char *fmt, ...) {}
uint64_t ui_ticks(void); /* etc.c */
void tween_wait(void) {}
void tween_vsync(uint64_t from, uint64_t until, int plain, int late) {}
int tween_on(void) { return 0; }

static void flip(void) { s_disp = !s_disp; }

/* Ticks of the game at x1, each with its work, against a screen of that period. The last ones' mean wait for the game's own clock,
   in ms: the time to spare. No present is held by the screen, and the pace is the slower of the two */
static double pace(uint64_t screen_ns, int slow, int ticks, int last) {
    uint64_t from = 0, slept = 0;
    double ms, want = (screen_ns > 16666667 ? screen_ns : 16666667) / 1e6;
    int k;

    s_screen_ns = screen_ns, s_free_at = 0, s_held = 0;
    s_next_ns = 0;
    for (k = 0; k < slow + ticks; k++) {
        if (k == slow + ticks - last) {
            from = s_clock, slept = s_slept;
        }
        s_clock += k < slow ? 20000000 : 3000000; /* (20 ms: a load, the first frames, what fast forward leaves behind) */
        native_wait_vblank();
    }
    ms = (double)(s_clock - from) / 1e6 / last;
    if (s_held != 0 || ms < want - 0.01 || ms > want + 0.01) {
        printf("screen of %.3f ms: %d presents held by it, %.4f ms a tick\n", screen_ns / 1e6, s_held, ms);
        exit(1);
    }
    s_screen_ns = 0;
    return (double)(s_slept - slept) / 1e6 / last;
}

int main(void) {
    static const int SPEEDS[] = {1, 2, 3, 5};
    int i, k;

    VSyncCallback(flip);
    for (i = 0; i < 4; i++) {
        g_ff_speed = SPEEDS[i];
        s_shown = 0;
        for (k = 0; k < 12 * SPEEDS[i]; k++) {
            int built;

            s_menu_on |= k == 7; /* the menu opened in any vsync waits for a shown one */
            native_ff_plan(); /* drawFrame's, before the callbacks that build the frame */
            built = native_ff_built();
            native_wait_vblank();
            /* a fight's meshes are built for the frames drawn and no others: one in g_ff_speed */
            assert(built == (g_ff_speed <= 1 || native_next_real()) && native_ff_unbuilt() == !built);
            if (g_ff_speed <= 1 || native_next_real()) { /* DrawOTag's */
                s_drawn[!s_disp] = s_game;
            }
            s_game++;
        }
        assert(s_shown >= 12);
    }
    { /* the speed changed between a frame's plan and its drawing: one built without meshes is never drawn, and then all are built */
        int missed = 0;

        s_game = 0; /* nothing is drawn here: no frames to check */
        for (k = 0; k < 40; k++) {
            g_ff_speed = k < 9 ? 5 : 2;
            native_ff_plan();
            g_ff_speed = k < 8 ? 5 : 2; /* Tab, in the vsync's events */
            native_wait_vblank();
            if (native_next_real() && native_ff_unbuilt()) {
                missed++;
                native_ff_plan();
                assert(native_ff_built());
            }
        }
        assert(missed == 1);
        for (k = 0; k < 60; k++) { /* and back to one in g_ff_speed */
            native_ff_plan();
            native_wait_vblank();
        }
        native_ff_plan();
        k = native_ff_built();
        native_wait_vblank();
        native_ff_plan();
        assert(k != native_ff_built());
    }
    { /* the UI's clock runs with the vsyncs shown, not while the game is held */
        uint64_t t = ui_ticks();

        SDL_Delay(200);
        assert(ui_ticks() == t);
        g_ff_speed = 1;
        VSyncCallback(NULL);
        native_wait_vblank();
        assert(ui_ticks() > t);
    }
    { /* 13.6 ms of a tick are to spare (3 of work), whatever came before and however the screen's vsyncs fall */
        static const struct {
            uint64_t screen_ns;
            int slow, ticks;
        } RUNS[] = {
            {16683333, 0, 6000},  /* 59.94 Hz: the game's 60 fill the screen little by little */
            {16668000, 25, 3000}, /* a load: 83 ms behind, as in the field (run 20261228-165141: 2,750 frames with nothing to spare) */
            {16683333, 25, 600},
            {16666667, 25, 600},
            {16650000, 25, 600}, /* 60.06 Hz */
            {6944444, 25, 600},  /* 144 Hz: there is always place */
        };
        int r;

        for (r = 0; r < (int)(sizeof RUNS / sizeof RUNS[0]); r++) {
            double spare = pace(RUNS[r].screen_ns, RUNS[r].slow, RUNS[r].ticks, 500);

            if (spare < 10.0) {
                printf("screen of %.3f ms after %d slow ticks: the game waits %.2f ms a tick for its own clock\n", RUNS[r].screen_ns / 1e6, RUNS[r].slow, spare);
                return 1;
            }
        }
    }
    return 0;
}
