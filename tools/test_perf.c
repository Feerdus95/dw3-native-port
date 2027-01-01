/* The meter's account of a slow frame (platform/perf_spans.c over perf.c, with crash.c's look at a thread): the named stretches written under the frame's
   row, and the watch that says where the game's thread is when a tick of it runs long, but not while it waits. Run by run_tests.py */
#include "../platform/perf.c"
#include "../platform/perf_spans.c"
#include <assert.h>
void scene_log(FILE *f) {}

int g_ff_speed = 1, g_display_fps, g_fsr;
uint16_t *g_vram;
static int s_mode, s_menu;
int getMode(void) { return s_mode; }
int gte_in_battle(void) { return 0; }
int menu_active(void) { return s_menu; }
void soft_all(void) {}

static volatile unsigned s_sink;

/* the game's code that takes MS */
__attribute__((noinline)) static void busy(int ms) {
    const Uint64 until = SDL_GetPerformanceCounter() + SDL_GetPerformanceFrequency() * (Uint64)ms / 1000;

    while (SDL_GetPerformanceCounter() < until) {
        s_sink++;
    }
    s_sink++; /* so that it returns here: no tail call */
}

/* a vsync, and the tick after it */
static void tick(int ms) {
    perf_in("events");
    perf_out("events");
    busy(ms);
}

/* the lines of FILE with WHAT; the last one in LINE */
static int lines(const char *file, const char *what, char *line, int size) {
    char text[600];
    FILE *f = fopen(file, "r");
    int n = 0;

    assert(f != NULL);
    while (fgets(text, sizeof text, f) != NULL) {
        if (strstr(text, what) != NULL) {
            n++;
            SDL_strlcpy(line, text, (size_t)size);
        }
    }
    fclose(f);
    return n;
}

int main(void) {
    char line[600] = "", *p;
    int n, in_busy = 0;

    /* the stretches of a slow frame, under its row; a fast one's aren't written */
    perf_in("events"); /* off: nothing */
    perf_out("events");
    assert(s_spans == 0);
    g_perf = 1;
    assert((s_csv = fopen("test_perf.csv", "w")) != NULL);
    s_budget = 16.7, s_count = 5;
    perf_in("events");
    perf_out("events");
    perf_in("recipes");
    busy(6);
    perf_in("clip");
    busy(3);
    perf_out("clip");
    perf_out("recipes");
    perf_in("clip");
    busy(2);
    perf_out("clip");
    s_ring[5].game = 30, s_ring[5].late = 1, s_count = 6;
    perf_in("events"); /* the next frame's first */
    perf_out("events");
    perf_in("recipes");
    busy(2);
    perf_out("recipes");
    s_ring[6].game = 3, s_ring[6].late = 0, s_count = 7;
    perf_in("events");
    perf_out("events");
    fclose(s_csv), s_csv = NULL;
    assert(lines("test_perf.csv", "slow:", line, sizeof line) == 1);
    {
        float game = 0, recipes = 0, clip = 0, inner = 0, other = 0;
        int frame = 0;

        assert(sscanf(line, "# %d: slow: game %f ms, recipes %f, clip %f, (clip %f), other %f", &frame, &game, &recipes, &clip, &inner, &other) == 6);
        assert(frame == 5 && game == 30 && recipes >= 8.9f && recipes < 20 && clip >= 1.9f && clip < 8 && inner >= 2.9f && inner < recipes);
        assert(other > 0 && other <= 30 - recipes - clip + 0.11f && other >= 30 - recipes - clip - 0.11f); /* one inside another isn't taken twice */
    }

    /* a tick of the field that runs long: where the thread is, a few times; not in a menu, nor out of the field and the fights */
    assert(freopen("test_perf.log", "w", stderr) != NULL);
    setvbuf(stderr, NULL, _IONBF, 0);
    tick(60);
    assert(lines("test_perf.log", "perf: stall:", line, sizeof line) == 0);
    s_menu = 1, s_mode = 0x200, s_place = "field";
    tick(60);
    assert(lines("test_perf.log", "perf: stall:", line, sizeof line) == 0);
    s_menu = 0;
    tick(3), tick(3), tick(3); /* short ones */
    assert(lines("test_perf.log", "perf: stall:", line, sizeof line) == 0);
    s_began[PF_WAIT] = 1; /* waiting for its vsync: that isn't work */
    tick(60);
    s_began[PF_WAIT] = 0;
    perf_in("events");
    assert(lines("test_perf.log", "perf: stall:", line, sizeof line) == 0);
    perf_out("events");
    busy(80);
    perf_in("events");
    n = lines("test_perf.log", "perf: stall: field frame 7, ", line, sizeof line);
    assert(n >= 1 && n <= 4 && n == lines("test_perf.log", "perf: stall:", line, sizeof line));
    for (p = strstr(line, " at "); p != NULL && *p != 0; p++) { /* the address it is at or one of its stack's is busy's */
        if (SDL_isxdigit(*p) && !SDL_isxdigit(p[-1]) && p[-1] != 'x' && p[-1] != '+') {
            uintptr_t a = (uintptr_t)SDL_strtoull(p, &p, 16);

            in_busy += a >= (uintptr_t)busy && a < (uintptr_t)busy + 256;
            p--;
        }
    }
    assert(in_busy >= 1);
    perf_out("events");
    return 0;
}
