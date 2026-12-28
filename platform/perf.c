/* The performance meter (F10, or perf = 1 in native.ini): only in a fight or on
   the field. A corner graph of the last frames, stacked by where the time
   went, and every frame in battle_<time>.csv or field_<time>.csv, so a drop can
   be found afterwards by its frame. Each run of the game has its own folder,
   perf/<date>-<time>/, with its disc reads and its log too. Times are CPU (the game's code, the
   drawing of the frame, the swap, the wait for the next vsync) and, from the
   card's own timer queries (gl.c), the GPU's (the scene's batches, the props).
   The GPU's come a few frames late and are put with the frame they arrive in; on an NVIDIA card, with its clock: with
   little to do it runs slow, and the same work takes several times longer. */
#include <SDL3/SDL.h>
#include <io.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"

#define RING 480
#define BINS 400 /* the histogram of the fight's frames: 0.5 ms each */

typedef struct {
    float interval, game, draw, props, present, wait, gpu, gpu_props, pload, pgl, pflush, ptex, spoly, bright, pdraw, soft, soft_n, tween;
    int late;
} PerfRec;

int g_perf;
static PerfRec s_ring[RING];
static int s_count; /* frames recorded in this fight */
static double s_acc[PF_N], s_began[PF_N];
static double s_prev_enter, s_budget = 20;
static FILE *s_csv;
static int s_hist[BINS], s_late;
static double s_max, s_sum;
static int s_notes; /* perf_note's lines in this fight's csv */

/* The card's clock (MHz) and load (%), asked four times a second on a thread, as the driver may take its time; 0 without NVIDIA's nvml.dll */
static SDL_AtomicInt s_mhz, s_load;

static int SDLCALL watch_card(void *unused) {
    SDL_SharedObject *so = SDL_LoadObject("nvml.dll");
    int (*init)(void) = so ? (int (*)(void))SDL_LoadFunction(so, "nvmlInit_v2") : NULL;
    int (*card)(unsigned, void **) = so ? (int (*)(unsigned, void **))SDL_LoadFunction(so, "nvmlDeviceGetHandleByIndex_v2") : NULL;
    int (*clock)(void *, int, unsigned *) = so ? (int (*)(void *, int, unsigned *))SDL_LoadFunction(so, "nvmlDeviceGetClockInfo") : NULL;
    int (*load)(void *, unsigned *) = so ? (int (*)(void *, unsigned *))SDL_LoadFunction(so, "nvmlDeviceGetUtilizationRates") : NULL;
    void *dev = NULL;

    (void)unused;
    if (init == NULL || card == NULL || clock == NULL || load == NULL || init() != 0 || card(0, &dev) != 0) {
        return 0;
    }
    for (;;) {
        unsigned mhz = 0, use[2] = {0}; /* use: the card's, its memory's */

        if (g_perf) {
            SDL_SetAtomicInt(&s_mhz, clock(dev, 0, &mhz) == 0 ? (int)mhz : 0); /* 0: the graphics clock */
            SDL_SetAtomicInt(&s_load, load(dev, use) == 0 ? (int)use[0] : 0);
        }
        SDL_Delay(250);
    }
}

/* This run's folder, named and made by the first file asked for; the last run's stay */
FILE *perf_open(const char *name) {
    static char dir[1100];
    char path[1200];

    if (!g_perf) {
        return NULL;
    }
    if (dir[0] == 0) {
        SDL_Time now = 0;
        SDL_DateTime d = {0};

        SDL_GetCurrentTime(&now);
        SDL_TimeToDateTime(now, &d, true);
        SDL_snprintf(dir, sizeof dir, "%sperf/%04d%02d%02d-%02d%02d%02d", SDL_GetBasePath(), d.year, d.month, d.day, d.hour, d.minute, d.second);
        SDL_CreateDirectory(dir);
    }
    SDL_snprintf(path, sizeof path, "%s/%s", dir, name);
    return fopen(path, "w");
}

/* SDL's lines (SDL_Log) go to the console, not to stderr: to the log like LOG's, with their time */
static void SDLCALL log_line(void *user, int category, SDL_LogPriority priority, const char *msg) {
    (void)user, (void)category, (void)priority;
    LOG("[%llu ms] %s", (unsigned long long)SDL_GetTicks(), msg);
}

void perf_log_start(void) {
    FILE *f = perf_open("log.txt");

    if (f == NULL) {
        return;
    }
    LOG("perf: the log goes on in perf/, in this run's log.txt");
    fflush(stderr);
    if (_fileno(stderr) < 0) {
        freopen("NUL", "w", stderr); /* started without a console: stderr has no descriptor until it is opened */
    }
    if (_dup2(_fileno(f), _fileno(stderr)) == 0) {
        setvbuf(stderr, NULL, _IONBF, 0); /* a crash loses nothing */
        SDL_SetLogOutputFunction(log_line, NULL);
    }
    fclose(f);
}

void perf_mark(const char *what) {
    if (g_perf) {
        LOG("[%llu ms] start: %s", (unsigned long long)SDL_GetTicks(), what);
    }
}

void perf_read(int fid, int sectors, const char *mode, double open_ms, double read_ms, double done_ms) {
    static FILE *f;
    static int tried;

    if (!tried) {
        tried = 1;
        if ((f = perf_open("reads.csv")) != NULL) {
            fprintf(f, "ticks_ms,file,sectors,mode,open_ms,read_ms,done_after_ms\n");
        }
    }
    if (f != NULL) {
        fprintf(f, "%llu,%d,%d,%s,%.2f,%.2f,%.2f\n", (unsigned long long)SDL_GetTicks(), fid, sectors, mode, open_ms, read_ms, done_ms);
        fflush(f);
    }
}

/* A line about the frame being made, into the csv as a comment: "# <frame>: ..." */
void perf_note(const char *fmt, ...) {
    char line[256];
    va_list ap;

    if (s_csv == NULL || s_notes >= 3000) {
        return;
    }
    va_start(ap, fmt);
    SDL_vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    fprintf(s_csv, "# %d: %s\n", s_count, line);
    s_notes++;
}

static double now_ms(void) {
    return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

int getMode(void); /* main/game/state.c */

static const char *place(void) {
    int m = getMode() >> 8;

    return gte_in_battle() ? "battle" : m == 2 || m == 3 ? "field" : NULL;
}

int perf_on(void) {
    return g_perf && place() != NULL;
}

void perf_begin(int s) {
    if (perf_on()) {
        s_began[s] = now_ms();
    }
}

void perf_end(int s) {
    if (s_began[s] > 0) {
        s_acc[s] += now_ms() - s_began[s];
        s_began[s] = 0;
    }
}

void perf_gpu(int s, double ms) {
    s_acc[s] += ms;
}

static const char *s_place; /* the csv being written: a fight's or the field's */

/* The fight is over, the field left (or the meter off): the csv closed with what it came to */
static void stop(void) {
    if (s_count > 0) {
        int i, seen = 0, p99 = 0;

        for (i = 0; i < BINS; i++) {
            seen += s_hist[i];
            if (seen >= s_count * 0.99 && !p99) {
                p99 = i + 1;
            }
        }
        LOG("perf: %s of %d frames: average %.1f ms, 99%% under %.1f ms, worst %.1f ms, %d late", s_place, s_count, s_sum / s_count, p99 * 0.5, s_max, s_late);
        if (s_csv != NULL) {
            fprintf(s_csv, "# frames %d, average %.2f ms, 99%% under %.1f ms, worst %.2f ms, late %d\n", s_count, s_sum / s_count, p99 * 0.5, s_max, s_late);
        }
    }
    if (s_csv != NULL) {
        fclose(s_csv);
        s_csv = NULL;
    }
    s_count = s_late = 0, s_max = s_sum = 0;
    memset(s_hist, 0, sizeof s_hist);
}

void perf_reset(void) {
    s_prev_enter = 0;
    memset(s_acc, 0, sizeof s_acc);
    memset(s_began, 0, sizeof s_began);
}

static void open_csv(void) {
    static SDL_Thread *watch;
    char name[64];

    if (watch == NULL) {
        watch = SDL_CreateThread(watch_card, "card clock", NULL);
    }
    SDL_snprintf(name, sizeof name, "%s_%llu.csv", s_place, (unsigned long long)SDL_GetTicks());
    s_csv = perf_open(name);
    if (s_csv != NULL) {
        fprintf(s_csv, "# budget %.2f ms; late: the frame's work took over a budget (1.2 if it had no time to wait); gpu times arrive ~3 frames late\n", s_budget);
        fprintf(s_csv, "# post (of the frame made, not of the gpu times beside it): 1 the upscaler (DLSS, FSR 3.1), 2 SMAA, 4 FSR 1, 8 depths from the GTE, 16 a fight's tables drawn, "
                       "32 the stage's depth, 64 the fighters', 128 motion; gpu_post_ms is the four after it together (the upscaler, its depth and motion, SMAA and FSR 1, the picture onto the window)\n");
        fprintf(s_csv, "frame,interval_ms,game_ms,draw_ms,props_cpu_ms,present_ms,wait_ms,gpu_scene_ms,gpu_props_ms,late,props_load_ms,props_gl_ms,props_flush_ms,props_tex_ms,stage_polys,stage_bright,props_drawn,soft_ms,soft_prims,tween_ms,speed,display_fps,fsr,gpu_post_ms,gpu_mhz,gpu_load,post,gpu_upscale_ms,gpu_data_ms,gpu_smaa_ms,gpu_present_ms\n");
        s_notes = 0;
        LOG("perf: %s", name);
    }
}

/* At each vsync, before it waits: the frame that just ended is closed. BUDGET is the vsync's period in ms */
void perf_enter(double budget) {
    static int first = 1;
    double t = now_ms();

    if (first) {
        first = 0;
        perf_mark("the game's first vsync");
    }
    s_budget = budget;
    if (!perf_on() || s_place != place()) {
        stop();
        perf_reset();
        s_place = place();
        if (!perf_on()) {
            return;
        }
    }
    if (s_prev_enter > 0) {
        PerfRec r;
        double ms;

        r.interval = (float)(t - s_prev_enter);
        r.draw = (float)s_acc[PF_DRAW], r.props = (float)s_acc[PF_PROPS], r.present = (float)s_acc[PF_PRESENT], r.wait = (float)s_acc[PF_WAIT];
        r.gpu = (float)s_acc[PF_GPU], r.gpu_props = (float)s_acc[PF_GPU_PROPS];
        r.pload = (float)s_acc[PF_PLOAD], r.pgl = (float)s_acc[PF_PGL], r.pflush = (float)s_acc[PF_PFLUSH], r.ptex = (float)s_acc[PF_PTEX];
        r.spoly = (float)s_acc[PF_SPOLY], r.bright = (float)s_acc[PF_BRIGHT], r.pdraw = (float)s_acc[PF_PDRAW];
        r.soft = (float)s_acc[PF_SOFT], r.soft_n = (float)s_acc[PF_SOFT_N], r.tween = (float)s_acc[PF_TWEEN];
        r.game = (float)SDL_max(r.interval - r.draw - r.present - r.wait, 0.0);
        /* one that waited for its vsync began on time, and is late if its work didn't fit before the next: the interval alone also grows
           when a frame has only more to do than the one before */
        r.late = r.wait > 0 ? r.interval - r.wait > budget : r.interval > budget * 1.2;
        s_ring[s_count % RING] = r;
        if (s_csv == NULL && s_count == 0) {
            open_csv();
        }
        if (s_csv != NULL) {
            fprintf(s_csv, "%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%.2f,%.2f,%.2f,%.2f,%.0f,%.0f,%.0f,%.2f,%.0f,%.2f,%d,%d,%d,%.2f,%d,%d,%d,%.2f,%.2f,%.2f,%.2f\n", s_count, r.interval, r.game, r.draw, r.props, r.present, r.wait, r.gpu, r.gpu_props, r.late, r.pload, r.pgl, r.pflush, r.ptex, r.spoly, r.bright, r.pdraw, r.soft, r.soft_n,
                    r.tween, g_ff_speed, g_display_fps, g_fsr, s_acc[PF_GPU_POST], SDL_GetAtomicInt(&s_mhz), SDL_GetAtomicInt(&s_load),
                    (int)s_acc[PF_POST_STATE], s_acc[PF_GPU_UPSCALE], s_acc[PF_GPU_DATA], s_acc[PF_GPU_SMAA], s_acc[PF_GPU_SHOW]);
        }
        ms = r.interval;
        s_hist[SDL_clamp((int)(ms * 2), 0, BINS - 1)]++;
        s_sum += ms, s_late += r.late;
        if (ms > s_max) {
            s_max = ms;
        }
        s_count++;
    }
    s_prev_enter = t;
    memset(s_acc, 0, sizeof s_acc);
}

/* The corner graph over the picture, in the menu's 320x240 units: a column a frame, stacked game / drawing /
   swap from the bottom, the vsync's budget as a line, a late frame with a red cap */
void perf_draw(SDL_Renderer *r) {
    enum { W = 160, GH = 36, TEXT = 6 };
    float x = 4, h = GH + TEXT * 10 + 8, y = 240 - 4 - h, base = y + 4 + GH, k = GH / (2.0f * (float)s_budget);
    int n = SDL_min(s_count, W), i, j;
    double sum = 0, worst = 0, g = 0, d = 0, p = 0, gp = 0, gs = 0, w = 0;
    char text[48];
    SDL_FRect bg = {x, y, W + 8, h};

    if (s_count < 2) {
        return;
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 170);
    SDL_RenderFillRect(r, &bg);
    for (i = 0; i < n; i++) {
        const PerfRec *q = &s_ring[(s_count - n + i) % RING];
        float cx = x + 4 + (W - n) + i, top = base;
        const float parts[3] = {q->game, q->draw, q->present};
        static const Uint8 COL[3][3] = {{70, 130, 230}, {90, 200, 110}, {150, 150, 160}};

        for (j = 0; j < 3; j++) {
            float hh = SDL_max(SDL_min(parts[j] * k, GH - (base - top)), 0.0f);
            SDL_FRect b = {cx, top - hh, 1, hh};

            SDL_SetRenderDrawColor(r, COL[j][0], COL[j][1], COL[j][2], 255);
            SDL_RenderFillRect(r, &b);
            top -= hh;
        }
        if (q->late) {
            SDL_FRect b = {cx, base - GH, 1, 2};

            SDL_SetRenderDrawColor(r, 255, 70, 70, 255);
            SDL_RenderFillRect(r, &b);
        }
        sum += q->interval, g += q->game, d += q->draw, p += q->props, gp += q->gpu_props, gs += q->gpu, w += q->wait;
        if (q->interval > worst) {
            worst = q->interval;
        }
    }
    SDL_SetRenderDrawColor(r, 255, 255, 255, 200);
    SDL_RenderLine(r, x + 4, base - (float)s_budget * k, x + 4 + W, base - (float)s_budget * k);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    SDL_snprintf(text, sizeof text, "%.1f fps  %.1f ms  max %.0f", 1000.0 / (sum / n), sum / n, worst);
    SDL_RenderDebugText(r, x + 4, base + 3, text);
    SDL_snprintf(text, sizeof text, "game %.1f  draw %.1f", g / n, d / n);
    SDL_RenderDebugText(r, x + 4, base + 13, text);
    SDL_snprintf(text, sizeof text, "props cpu %.1f gpu %.1f", p / n, gp / n);
    SDL_RenderDebugText(r, x + 4, base + 23, text);
    SDL_snprintf(text, sizeof text, "gpu %.1f  idle %.1f", (gs + gp) / n, w / n);
    SDL_RenderDebugText(r, x + 4, base + 33, text);
    SDL_snprintf(text, sizeof text, "late %d of %d", s_late, s_count);
    SDL_RenderDebugText(r, x + 4, base + 43, text);
    SDL_snprintf(text, sizeof text, "card %d MHz %d%%", SDL_GetAtomicInt(&s_mhz), SDL_GetAtomicInt(&s_load));
    SDL_RenderDebugText(r, x + 4, base + 53, text);
}

/* Where a slow frame's game time went, which the columns don't say: it is what is left of the frame, the game's own code and
   everything of the port's that it calls.

   perf_in / perf_out time a named stretch of the game's thread (a literal's name; one inside another is written in brackets and
   not added up). The first of a new frame writes the last one's under its row when it was late or the game took over half a
   budget: "# 421: slow: game 92.4 ms, events 0.2, recipes 85.1, (clip 3.0), other 7.1".

   For the "other", a thread watches the game's ticks: from the end of a vsync's "events" to the next, without the waits and the
   swap. One that runs over STALL_MS has its thread asked where it is (crash.c), up to four times 4 ms apart, into the log:
   "perf: stall: battle frame 421, 12 ms into the tick: at ..., stack: ...", addresses that llvm-addr2line -fipe dw2003.exe names. */
#define SPANS 24
#define STALL_MS 8
#define STALLS 400 /* in a run */

static struct {
    const char *name;
    double began, ms, inner;
} s_span[SPANS];
static int s_spans, s_span_depth, s_span_frame = -1;
static SDL_AtomicInt s_tick, s_tick_on, s_tick_ms; /* the game's tick: its number, whether it is watched, when it began (SDL_GetTicks) */

static int waiting(void) {
    return s_began[PF_WAIT] > 0 || s_began[PF_PRESENT] > 0;
}

static int SDLCALL watch_stalls(void *unused) {
    int waited = 0, of = 0, n = 0, total = 0;
    char where[400];

    (void)unused;
    while (total < STALLS) {
        int id = SDL_GetAtomicInt(&s_tick), ms;

        if (!g_perf || !SDL_GetAtomicInt(&s_tick_on)) {
            SDL_Delay(g_perf ? 2 : 250);
            continue;
        }
        if (waiting()) {
            waited = id; /* its work is done */
        }
        if (id != of) {
            of = id, n = 0;
        }
        ms = (int)SDL_GetTicks() - SDL_GetAtomicInt(&s_tick_ms);
        if (id != waited && n < 4 && ms >= STALL_MS + 4 * n && native_stall_where(where, sizeof where)) {
            if (id == SDL_GetAtomicInt(&s_tick) && SDL_GetAtomicInt(&s_tick_on) && !waiting()) { /* still that tick when it was asked */
                LOG("perf: stall: %s frame %d, %d ms into the tick: %s", s_place != NULL ? s_place : "?", s_count, ms, where);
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
    char line[400] = "";
    double top = 0;
    int i, n = 0;

    if (s_count == f) {
        return;
    }
    if (f >= 0 && s_count == f + 1 && s_csv != NULL && s_notes < 3000 && (s_ring[f % RING].late || s_ring[f % RING].game > s_budget * 0.5)) {
        for (i = 0; i < s_spans && n < (int)sizeof line - 48; i++) {
            if (s_span[i].ms >= 0.05) {
                n += SDL_snprintf(line + n, sizeof line - n, ", %s %.1f", s_span[i].name, s_span[i].ms);
            }
            if (s_span[i].inner >= 0.05) {
                n += SDL_snprintf(line + n, sizeof line - n, ", (%s %.1f)", s_span[i].name, s_span[i].inner);
            }
            top += s_span[i].ms;
        }
        fprintf(s_csv, "# %d: slow: game %.1f ms%s, other %.1f\n", f, s_ring[f % RING].game, line, SDL_max(s_ring[f % RING].game - top, 0.0));
        s_notes++;
    }
    for (i = 0; i < s_spans; i++) {
        s_span[i].ms = s_span[i].inner = 0;
    }
    s_span_frame = s_count;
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
        s_span[i].began = now_ms();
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
        *(s_span_depth > 0 ? &s_span[i].inner : &s_span[i].ms) += now_ms() - s_span[i].began;
        s_span[i].began = 0;
    }
    if (strcmp(name, "events") == 0 && perf_on() && !menu_active()) { /* the vsync's: the game's tick goes on from here */
        SDL_SetAtomicInt(&s_tick_ms, (int)SDL_GetTicks());
        SDL_AddAtomicInt(&s_tick, 1);
        SDL_SetAtomicInt(&s_tick_on, 1);
    }
}
