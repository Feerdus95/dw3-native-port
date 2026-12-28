/* display_fps (platform/tween.c) on a clock of its own: the pictures a second, a polygon's way between two ticks, what must not be
   interpolated (a jump, a tick that draws nothing), and the textures and the buffer left as they were. Run by run_tests.py */
#include <SDL3/SDL.h>
static Uint64 s_clock = 1000000000;
#define SDL_GetTicksNS() s_clock
#define SDL_DelayPrecise(ns) (s_clock += (ns))
#define SDL_GetCurrentDisplayMode(d) (&s_mode)
#define SDL_LoadObject(name) NULL /* the real screen's vsyncs are not this clock's */
static SDL_DisplayMode s_mode;
#include "../platform/tween.c"
#include <stdio.h>

int g_vsync, g_perf, NTSC_MODE;
uint16_t g_vram_dirty[8];
DISPENV g_disp;
SDL_Window *video_window(void) { return NULL; }
void perf_begin(int s) {}
void perf_end(int s) {}
void gte_motion_enable(void) {}
void stagefx_frame(void) {}
void gfx_sync(int force) {}

static int s_bad, s_shown, s_replayed, s_stashed;
static float s_x[4096], s_still;
static GVtx s_last[2][6]; /* the two polygons as last drawn */
static int s_nlast;
static GVtx s_all[4096]; /* and all of the last picture's */
static int s_nall;

static void triangles(const GVtx *v, int n, int x1, int y1, int x2, int y2, int semi) {
    int i;

    for (i = 0; i < n && s_nall < 4096; i++) {
        s_all[s_nall++] = v[i];
    }
    for (i = 0; i + 5 < n && s_nlast < 2; i += 6) {
        SDL_memcpy(s_last[s_nlast++], v + i, 6 * sizeof *v);
    }
    s_replayed = 1;
    if (g_vram_dirty[0] != 0) {
        printf("FAIL: a picture between ticks takes the next one's textures\n"), s_bad++;
    }
}
static void stash(int x, int y, int w, int h, int back) { s_stashed += back ? -1 : 1, s_nlast = back ? s_nlast : 0, s_nall = back ? s_nall : 0; }
static void nothing(void) {}
static const struct Gfx GFX = {.triangles = triangles, .stash = stash, .shadows_resolve = nothing, .depth_clear = nothing};
const struct Gfx *gfx_now(void) { return &GFX; }

static void (*s_scene)(float x); /* the 3D drawn instead of the two polygons */
static void (*s_look)(void);     /* and what its pictures between ticks must be */
static float s_place[2]; /* where the moving one is, in each buffer */

/* a 60 Hz screen with vsync: two pictures wait in its queue, one more holds the game until one of them is shown */
#define VSYNC 16666667ull
static int s_queue;           /* the screen has it */
static Uint64 s_out[2];       /* when the last two are shown */

static void queue_picture(void) {
    Uint64 at = SDL_max((s_clock / VSYNC + 1) * VSYNC, s_out[1] + VSYNC);

    s_clock = SDL_max(s_clock, s_out[0]);
    s_out[0] = s_out[1], s_out[1] = at;
}

void present_frame(void) {
    float x = s_replayed ? s_last[0][0].x : s_place[g_disp.disp.y / 256];

    if (s_replayed && s_look != NULL) {
        s_look();
    } else if (s_replayed) {
        s_still = s_last[1][0].x;
    }
    if (s_shown < 4096) {
        s_x[s_shown++] = x;
    }
    s_replayed = 0;
    if (s_queue) {
        queue_picture();
    }
}

static void poly(float x, float y, int u) {
    GVtx v[6];
    int i;

    SDL_zeroa(v);
    for (i = 0; i < 6; i++) {
        int k = "012132"[i] - '0';

        v[i].x = x + (k & 1) * 16, v[i].y = y + (k >> 1) * 16, v[i].u = (float)(u + (k & 1) * 16), v[i].mode = 2;
    }
    tween_rec_triangles(v, 6, 0, s_b->area.y, 319, s_b->area.y + 239, -1);
}

static int s_front_buf;

/* one tick as etc.c and drawFrame run it: X the moving polygon's place, < 0 for a tick that draws nothing */
static void tick(float x) {
    static Uint64 next;
    DISPENV d[2] = {{{0, 0, 320, 240}}, {{0, 256, 320, 240}}};
    uint32_t pk[2] = {0, 0};
    const Uint64 period = 1000000000ull / 50;

    tween_wait();
    if (next < s_clock - period || next > s_clock + 2 * period) {
        next = s_clock;
    }
    s_clock = SDL_max(s_clock, next);
    next = s_clock + period;
    if (x >= 0) {
        s_front_buf = !s_front_buf;
    }
    g_disp = d[s_front_buf];
    tween_vsync(s_clock, next, 0, 0);
    if (x < 0) {
        return;
    }
    s_clock += 1000000; /* the drawing's time */
    g_vram_dirty[0] = 0;
    native_tween_begin(&d[s_front_buf], &d[!s_front_buf]);
    native_tween_layer(0, 0, 0);
    s_place[!s_front_buf] = x;
    if (s_scene != NULL) {
        s_scene(x);
    } else {
        tween_packet(&pk[0]), poly(x, s_b->area.y + 50.0f, 0);
        tween_packet(&pk[1]), poly(200, s_b->area.y + 90.0f, 64);
    }
    native_tween_end();
    g_vram_dirty[0] = 1; /* the game's work after it: a texture for the next tick */
}

static void check(int ok, const char *what, double v) {
    if (!ok) {
        printf("FAIL: %s (%g)\n", what, v), s_bad++;
    }
}

static void rate(int option, int vsync, int vrr, float hz, double want) {
    int i, n;
    double worst = 0;

    g_display_fps = option, g_vsync = vsync, g_vrr = vrr, s_mode.refresh_rate = hz;
    s_clock += 5000000000ull; /* (the screen asked again) */
    for (i = 0; i < 20; i++) {
        tick((float)i);
    }
    s_shown = 0;
    for (i = 0; i < 100; i++) { /* two seconds, 2 pixels a tick */
        tick((float)(20 + i * 2));
    }
    n = s_shown;
    check(SDL_fabs(n / 2.0 - want) <= 2, "pictures a second", n / 2.0);
    for (i = 8; i < n; i++) { /* ever onwards, in even steps */
        double step = s_x[i] - s_x[i - 1];

        worst = SDL_max(worst, SDL_fabs(step - 100.0 / want));
    }
    check(worst < 0.12, "an uneven step, in pixels", worst);
    check(s_still == 200, "what stands still moves", s_still);
    check(s_stashed == 0, "the buffer not put back", s_stashed);
}

#define STILL 1e-6f /* gte.c's: it didn't move, and that is known */

static void tile(float x, float y, float w, float mx, int u) {
    GVtx v[6];
    uint32_t pk = 0;
    int i;

    SDL_zeroa(v);
    for (i = 0; i < 6; i++) {
        int k = "012132"[i] - '0';

        v[i].x = x + (k & 1) * w, v[i].y = s_b->area.y + y + (k >> 1) * 16, v[i].u = (float)(u + (k & 1) * 16), v[i].mode = 2;
        v[i].z = v[i].w = 100, v[i].mx = mx;
    }
    tween_packet(&pk), tween_rec_triangles(v, 6, 0, s_b->area.y, 319, s_b->area.y + 239, -1);
}

static int s_known, s_drawn_now;

/* A stage that stands still, over the screen's edges, its texels changing every few ticks, and a fighter that runs past it */
static void arena(float x) {
    int i;

    for (i = 0; i < 100; i++) {
        tile((float)(i % 20 * 17 - 10), (float)((i - i % 20) + 20), 16, s_known ? STILL : 0, ((int)x >> 2 & 1) * 32);
    }
    tile(x * 6 + 20, 150, 16, -6, 64);
    s_drawn_now = 101 * 6;
}

static void arena_look(void) {
    int i;

    check(s_nall == s_drawn_now, "a still stage drawn twice, vertices", s_nall);
    for (i = 0; i < s_nall; i++) {
        float at = s_all[i].x + 10;

        if (s_all[i].u < 64) {
            check(SDL_fabsf(at - SDL_floorf(at + 0.01f)) < 0.01f && ((int)(at + 0.01f) % 17 == 0 || (int)(at + 0.01f) % 17 == 16), "the still stage waves", s_all[i].x);
        }
    }
}

/* The camera turns: the floor's tiles go out on the left, and the game no longer draws the ones that are out */
static void floor_(float x) {
    int i;

    for (i = 0; i < 100; i++) {
        float at = i * 40 - x * 30;

        if (at + 40 > 0 && at < 320) {
            tile(at, 100, 40, 30, 0);
        }
    }
}

static void floor_look(void) {
    float left = 1e9f;
    int i;

    for (i = 0; i < s_nall; i++) {
        left = SDL_min(left, s_all[i].x);
    }
    check(left <= 0.01f, "a hole at the edge the floor goes out by", left);
}

/* A band of identical tiles that stretches (a signature's intro): each is nearest to a neighbour's old place */
static void band(float x) {
    float w = 6 + x * 3;
    uint32_t pk[10] = {0};
    int i, j;

    for (i = 0; i < 10; i++) {
        GVtx v[6];

        SDL_zeroa(v);
        for (j = 0; j < 6; j++) {
            int k = "012132"[j] - '0';

            v[j].x = (i + (k & 1)) * w, v[j].y = s_b->area.y + 100.0f + (k >> 1) * 16, v[j].u = (float)((k & 1) * 16), v[j].mode = 2;
        }
        tween_packet(&pk[i]), tween_rec_triangles(v, 6, 0, s_b->area.y, 319, s_b->area.y + 239, -1);
    }
}

static void band_look(void) {
    int i;

    for (i = 0; i + 6 < s_nall; i += 6) {
        check(SDL_fabsf(s_all[i + 1].x - s_all[i + 6].x) < 0.01f, "a gap between two tiles of a band", s_all[i + 6].x - s_all[i + 1].x);
    }
}

/* back from fast forward, the screen's queue full: how long 60 ticks at 60 a second take, by etc.c's clock, from the 30th on.
   PHASE: where in the screen's vsync the pictures fall. SKIP: a picture may be left out to make room in the queue. *shown: the pictures
   in them; s_free: how much of the last 30 ticks the game had to spare, 0 to 1 */
static double s_free;

static double after_ff(double phase, int late, int skip, int *shown) {
    DISPENV d[2] = {{{0, 0, 320, 240}}, {{0, 256, 320, 240}}};
    Uint64 next = 0, t0 = 0, t1 = 0;
    double spare = 0;
    int i;

    s_clock = (s_clock / VSYNC + 100) * VSYNC;
    s_out[0] = s_clock + VSYNC, s_out[1] = s_out[0] + VSYNC;
    s_slot = (double)s_clock + phase * VSYNC;
    s_window = s_clock, s_spare = 0, s_seen = 0, s_tries = skip ? 0 : TRIES;
    for (i = 0; i < 90; i++) {
        uint32_t pk[2] = {0, 0};

        double had = s_spare;
        int seen = s_seen;

        if (i > 0) {
            tween_wait();
        }
        if (next > s_clock) {
            tween_spare(next - s_clock);
        }
        spare = i <= 60 ? 0 : spare + (s_seen < seen ? s_spare : s_spare - had); /* (a new window began: what it has) */
        if (next == 0 || s_clock > next + 100000000) {
            next = s_clock;
        }
        s_clock = SDL_max(s_clock, next), next += VSYNC;
        if (i == 30) {
            t0 = s_clock, s_shown = 0;
        }
        t1 = i == 60 ? s_clock : t1;
        s_front_buf = !s_front_buf, g_disp = d[s_front_buf];
        tween_vsync(s_clock, next > s_clock ? next : s_clock + VSYNC, 0, late && next <= s_clock);
        s_clock += 1000000;
        native_tween_begin(&d[s_front_buf], &d[!s_front_buf]);
        native_tween_layer(0, 0, 0);
        tween_packet(&pk[0]), poly((float)i, s_b->area.y + 50.0f, 0);
        tween_packet(&pk[1]), poly(200, s_b->area.y + 90.0f, 64);
        native_tween_end();
    }
    *shown = s_shown, s_free = spare / (double)(s_clock - t1);
    return (double)(s_clock - t0) / 1e6 / 60;
}

/* the same without display_fps, one picture a tick (etc.c's vblank), the queue filled by a hitch: how much of its time the game has to
   spare a second later */
static double plain(int skip) {
    Uint64 next, t0 = 0;
    double spare = 0;
    int i;

    s_clock = (s_clock / VSYNC + 100) * VSYNC;
    s_out[0] = s_clock + VSYNC, s_out[1] = s_out[0] + VSYNC, next = s_clock;
    s_window = s_clock, s_spare = 0, s_seen = 0, s_tries = skip ? 0 : TRIES;
    for (i = 0; i < 90; i++) {
        if (s_clock < next) {
            tween_spare(next - s_clock), spare += i > 60 ? (double)(next - s_clock) : 0;
            s_clock = next;
        }
        t0 = i == 60 ? s_clock : t0;
        next += VSYNC;
        if (!tween_leave_out()) {
            queue_picture();
        }
        s_clock += 3000000; /* the game's tick */
    }
    return spare / (double)(s_clock - t0);
}

static void full_queue(void) {
    int i, shown;
    double slow = 0, least = 1;

    s_scene = NULL, s_look = NULL, s_queue = 1;
    g_vsync = 1, g_vrr = 0, g_display_fps = 1, s_mode.refresh_rate = 60;
    s_clock += 2000000000; /* the rate is asked again */
    for (i = 0; i < 20; i++) {
        double ms, was = after_ff(i / 20.0, 0, 0, &(int){0});

        slow = SDL_max(slow, was);
        after_ff(i / 20.0, 1, 0, &shown), least = SDL_min(least, s_free);
        ms = after_ff(i / 20.0, 1, 1, &shown);
        check(s_free > 0.2, "of its time the game has to spare a second after fast forward", s_free);
        check(ms < 17.5, "a tick after fast forward, in ms", ms);
        check(shown >= 50, "pictures in 60 ticks after fast forward", shown);
    }
    check(slow > 25, "the full queue doesn't slow the game without the skip: it isn't tested", slow);
    check(least < 0.1, "the queue empties by itself: leaving one out isn't tested", least);
    check(plain(0) < 0.1, "without display_fps the queue empties by itself", plain(0));
    check(plain(1) > 0.5, "of its time the game has to spare after a hitch without display_fps", plain(1));
    /* a machine with never a moment to spare loses no more than TRIES */
    s_tries = s_seen = 0, s_spare = 0, s_window = s_clock;
    for (i = shown = 0; i < 1000; i++) {
        s_clock += VSYNC, shown += tween_leave_out();
    }
    check(shown == TRIES, "pictures left out on a slow machine", shown);
    s_queue = 0;
}

int main(void) {
    int locked, i;

    g_vsync = 1, g_display_fps = 4;
    check(tween_rate(60, &locked) == 60 && locked, "144 on a 60 Hz screen with vsync", tween_rate(60, &locked));
    check(tween_rate(144, &locked) == 144 && locked, "144 on its own screen", tween_rate(144, &locked));
    g_vrr = 1, g_display_fps = 1;
    check(tween_rate(144, &locked) < 139 && !locked, "VRR under its limit", tween_rate(144, &locked));
    tick(0);
    for (i = 1; i < 5; i++) {
        rate(i, 0, 0, 144, i == 1 ? 144 : RATES[i]);
    }
    rate(1, 0, 0, 60, 60);
    rate(1, 1, 1, 144, 138.24);

    /* a jump: never a place between the two */
    s_shown = 0;
    for (i = 0; i < 20; i++) {
        tick(i & 4 ? 200 : 10);
    }
    for (i = 4; i < s_shown; i++) {
        check(s_x[i] == 10 || s_x[i] == 200, "a jump drawn half way", s_x[i]);
    }
    /* loading: ticks with nothing drawn keep the last picture */
    for (i = 0; i < 6; i++) {
        tick(20 + i * 4);
    }
    tick(-1);
    s_shown = 0;
    tick(-1), tick(-1);
    for (i = 0; i < s_shown; i++) {
        check(s_x[i] == s_x[0], "a picture moves with no tick drawn", s_x[i]);
    }
    g_display_fps = 4, g_vsync = g_vrr = 0, s_mode.refresh_rate = 144;
    for (s_known = 0; s_known < 2; s_known++) {
        s_look = NULL, s_scene = arena;
        tick(0), tick(1);
        s_look = arena_look;
        for (i = 2; i < 24; i++) {
            tick((float)i);
        }
    }
    s_look = NULL, s_scene = floor_;
    tick(0), tick(1);
    s_look = floor_look;
    for (i = 2; i < 40; i++) {
        tick((float)i);
    }
    s_look = NULL, s_scene = band;
    tick(0), tick(1);
    s_look = band_look;
    for (i = 2; i < 9; i++) {
        tick((float)i);
    }
    full_queue();
    if (s_bad == 0) {
        puts("tween ok");
    }
    return s_bad != 0;
}
