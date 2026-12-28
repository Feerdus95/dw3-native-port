/* Fast forward in a fight: every picture shown is a buffer drawn for it, at every speed (platform/etc.c against the game's
   two buffers: drawFrame waits for the vsync, whose callback flips, then draws the other buffer). Run by run_tests.py */
#include "../platform/etc.c"
#include <assert.h>

int NTSC_MODE = 1, g_ff_speed = 1, g_perf;
static int s_drawn[2], s_disp, s_game, s_shown, s_menu_on;

void pad_update(void) {}
void present_frame(void) {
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
int getMode(void) { return 0; }
int native_vram_keep(char *note, int size) { return 0; }
void native_note(const char *line) {}
void native_log(const char *fmt, ...) {}
uint64_t ui_ticks(void); /* etc.c */
void tween_wait(void) {}
void tween_vsync(uint64_t from, uint64_t until, int plain, int late) {}
void tween_spare(uint64_t ns) {}
int tween_leave_out(void) { return 0; }
int tween_on(void) { return 0; }

static void flip(void) { s_disp = !s_disp; }

int main(void) {
    static const int SPEEDS[] = {1, 2, 3, 5};
    int i, k;

    VSyncCallback(flip);
    for (i = 0; i < 4; i++) {
        g_ff_speed = SPEEDS[i];
        s_shown = 0;
        for (k = 0; k < 12 * SPEEDS[i]; k++) {
            s_menu_on |= k == 7; /* the menu opened in any vsync waits for a shown one */
            native_wait_vblank();
            if (g_ff_speed <= 1 || native_next_real()) { /* DrawOTag's */
                s_drawn[!s_disp] = s_game;
            }
            s_game++;
        }
        assert(s_shown >= 12);
    }
    { /* the UI's clock runs with the vsyncs shown, not while the game is held */
        uint64_t t = ui_ticks();

        SDL_Delay(200);
        assert(ui_ticks() == t);
        g_ff_speed = 1;
        VSyncCallback(NULL);
        s_game = 0; /* nothing is drawn here: no frames to check */
        native_wait_vblank();
        assert(ui_ticks() > t);
    }
    return 0;
}
