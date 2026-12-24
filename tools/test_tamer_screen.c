/* The Tamer's screen (platform/ui_field_tamer.c) on a clock of its own: what is drawn while a skill is bought and taken back, in what order,
   and that nothing moves by itself when the page turns or the screen opens. run_tests.py builds and runs it */
#include <SDL3/SDL.h>
#include <assert.h>

static Uint64 s_clock = 1000;
#define SDL_GetTicks() s_clock
Uint64 ui_ticks(void) { return s_clock; } /* etc.c's */
#include "../platform/ui_field_tamer.c"

void ui_game_show(const char *screen, int on) {
}
float ui_game_text_width(const char *s) {
    return 10;
}

static NativeUiTamer s_push;

/* MS more, 16 at a time, the game pushing each time */
static void run(int ms) {
    for (; ms > 0; ms -= 16) {
        s_clock += 16;
        native_ui_tamer(&s_push);
        update();
    }
}

static int at_rest(void) {
    int i, k, ok = !s_a.flash && s_a.points.now == s_t.points && s_a.progress.now == s_t.progress && s_a.scroll == 0;

    for (i = 0; i < s_t.nnodes; i++) {
        ok &= s_a.rank[i] == s_t.node_rank[i] && s_a.look[i] == s_t.node_state[i] && s_a.pop[i] == 0;
        for (k = 0; k < 2; k++) ok &= s_a.line[i][k] == s_t.node_lit[i][k];
    }
    return ok;
}

int main(void) {
    int a = -1, b = -1, i, k, pops = 0, full = 0;

    for (i = 0; i < NTS_COUNT; i++) { /* a skill and the one its line reaches */
        for (k = 0; k < 2 && b < 0; k++) {
            if (NATIVE_TAMER_SKILLS[i].need[k] != NTS_NONE && NATIVE_TAMER_SKILLS[i].need[1] == NTS_NONE) a = NATIVE_TAMER_SKILLS[i].need[k], b = i;
        }
    }
    assert(a >= 0 && b >= 0);
    s_push.page = 1, s_push.nnodes = 2, s_push.node_id[0] = a, s_push.node_id[1] = b;
    s_push.points = 9, s_push.node_state[0] = NUT_OPEN, s_push.node_state[1] = NUT_NEEDED;
    native_ui_tamer(&s_push), update();
    assert(s_a.points_now == 9 && s_a.look[0] == NUT_OPEN && at_rest());

    /* bought: the rank, then its look and the line, then the skill it reaches */
    s_push.points = 6, s_push.node_rank[0] = 1, s_push.node_state[0] = NUT_FULL, s_push.node_lit[1][0] = 1, s_push.node_state[1] = NUT_OPEN;
    run(48);
    assert(s_a.rank[0] > 0 && s_a.rank[0] < 1 && s_a.line[1][0] == 0 && s_a.look[0] == NUT_OPEN && s_a.flash);
    for (i = 0; i < 60; i++) {
        float before = s_a.line[1][0];

        run(16);
        full |= s_a.pop[0] == 2, pops += s_a.pop[1] == 1;
        assert(s_a.line[1][0] >= before && (s_a.line[1][0] == 0 || s_a.rank[0] == 1));
        assert(s_a.look[1] == (s_a.line[1][0] == 1 ? NUT_OPEN : NUT_NEEDED));
        assert(s_a.leg[1][0][1] == 0 || s_a.leg[1][0][0] == 1 || s_t.line_rows[1][0] == 0);
        assert(s_a.leg[1][0][2] == 0 || s_a.leg[1][0][1] == 1);
    }
    assert(full && pops && at_rest() && s_a.points_now == 6 && s_a.leg[1][0][2] == 1);

    /* taken back, faster */
    s_push.points = 9, s_push.node_rank[0] = 0, s_push.node_state[0] = NUT_OPEN, s_push.node_lit[1][0] = 0, s_push.node_state[1] = NUT_NEEDED;
    run(96);
    assert(s_a.line[1][0] > 0 && s_a.line[1][0] < 1 && s_a.look[1] == NUT_OPEN);
    run(144);
    assert(s_a.line[1][0] == 0 && s_a.look[1] == NUT_NEEDED && s_a.pop[1] == 3);
    run(800);
    assert(at_rest());

    /* another page in the middle of it, and the same places for other skills: at once */
    s_push.node_rank[0] = 1, s_push.node_state[0] = NUT_FULL;
    run(32);
    s_push.page = 2, s_push.node_rank[1] = 1, s_push.node_state[1] = NUT_LEARNT, s_push.node_lit[1][0] = 1;
    k = s_a.turned[0];
    run(16);
    assert(s_a.rank[1] == 1 && s_a.look[1] == NUT_LEARNT && s_a.line[1][0] == 1 && !s_a.pop[0] && !s_a.pop[1] && s_a.turned[0] == k + 1);
    s_push.page = 0, i = s_a.turned[1], s_push.progress = 500;
    run(16);
    s_push.page = 6; /* back past the first */
    run(16);
    assert(s_a.turned[0] == k + 1 && s_a.turned[1] == i + 2);

    /* closed, and opened again with other things: no turn, no pop */
    run(800), s_clock += 5000;
    s_push.page = 3, s_push.points = 40, s_push.node_rank[0] = 0, s_push.node_state[0] = NUT_OPEN;
    run(16);
    assert(s_a.points_now == 40 && !s_a.flash && s_a.look[0] == NUT_OPEN && !s_a.pop[0] && s_a.turned[0] == k + 1 && s_a.turned[1] == i + 2);
    run(800);
    assert(at_rest());
    return 0;
}
