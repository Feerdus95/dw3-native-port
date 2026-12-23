/* UI theme adapter: the Tamer's screen (theme screen "field_tamer", made by tools/ui_tamer.py). The patched menu (include/native_tamer_menu.h)
   pushes a NativeUiTamer every frame it is up (include/native_ui_field.h); this works out where the parts of the skill's panel go, by the
   lines their texts take in each layout. Bindings: docs/ui-field-menu.md, section "Tamer". */
#include <SDL3/SDL.h>
#include <stddef.h>
#include "ui_game.h"
#include "../include/native_tamer_look.h"
#include "../include/native_ui_field.h"

#define SHOW_MS 80 /* a screen outlives its last push by this */
#define LINE 13

static NativeUiTamer s_t;
static Uint64 s_at;
static const int WIDTH[2] = {124, 92}; /* the skill's panel inside, 16:9 and 4:3 (tools/ui_tamer.py) */

static const int FOOT[2] = {388, 290}; /* and the foot's */

/* how many lines TEXT takes in W, two at most */
static int lines(const char *text, int w) {
    return ui_game_text_width(text) > (float)w ? 2 : 1;
}

/* where the branch's skills and the lines between them go */
static void place(void) {
    int i, k, first = -1;

    for (i = 0; i < s_t.nnodes; i++) {
        const NativeTamerSkill *s = &NATIVE_TAMER_SKILLS[s_t.node_id[i]];
        int row = NATIVE_TAMER_LOOKS[s_t.node_id[i]].row;

        s_t.node_tier[i] = s->tier;
        s_t.node_row[i] = row;
        s_t.node_ranks[i] = s->ranks;
        s_t.node_icon[i] = NATIVE_TAMER_LOOKS[s_t.node_id[i]].icon;
        for (k = 0; k < 2; k++) {
            const NativeTamerSkill *need = s->need[k] != NTS_NONE ? &NATIVE_TAMER_SKILLS[s->need[k]] : NULL;

            s_t.line_tiers[i][k] = 0;
            if (need != NULL && (need->tier == s->tier - 1 || s->need[1] == NTS_NONE)) { /* one more, further back, is only written in the panel */
                s_t.line_tiers[i][k] = s->tier - need->tier;
                s_t.line_rows[i][k] = NATIVE_TAMER_LOOKS[s->need[k]].row - row;
            }
        }
        if (s->tier == 4) { /* one or the other */
            if (first < 0) {
                first = row;
            }
            s_t.choice_row = SDL_min(first, row);
            s_t.choice_rows = SDL_abs(row - first);
        }
    }
}

/* the foot's keys one after the other; the word of the arrows is left out where they don't all fit */
static void place_keys(void) {
    int arrows = s_t.arrows[0] ? (int)ui_game_text_width(s_t.arrows) + 3 : 0, move = arrows ? (int)ui_game_text_width(s_t.hint_move) : 0;
    int up = s_t.can_upgrade ? (int)ui_game_text_width(s_t.hint_upgrade) + 28 : 0, back = (int)ui_game_text_width(s_t.hint_back) + 20;
    int respec = s_t.can_respec ? (int)ui_game_text_width(s_t.hint_respec) + 28 : 0, k;

    s_t.move_x = arrows;
    for (k = 0; k < 2; k++) {
        s_t.has_move[k] = arrows != 0 && arrows + move + 13 + up + respec + back <= FOOT[k];
        s_t.upgrade_x[k] = arrows == 0 ? 0 : arrows + (s_t.has_move[k] ? move + 13 : 6);
        s_t.respec_x[k] = s_t.upgrade_x[k] + up;
    }
}

/* --- what is on screen while it moves to what was pushed ---
   A skill bought: its rank fills, then its look changes and the lines from it fill, then the skills they reach change. Taken back, the same
   the other way, faster. Nothing waits for it: another page, or the screen opened again, starts at the end */
#define FADE_S 0.35f /* how long a pop's flag stays: longer than its animations (tools/ui_tamer.py) */
#define RUN 32.0f    /* the parts of a line in 16:9: out of the skill before (and TIER more for each tier it skips), and into this one */
#define TIER 62.5f
#define REACH 8.0f

typedef struct Tween {
    float now, from, to, t, dur;
} Tween;

typedef struct Shown {
    Tween tier, row;    /* the cursor */
    Tween answer, list; /* the answer's bar, the achievements' first row */
    Tween points, progress;
    float rank[NUT_NODES], line[NUT_NODES][2], leg[NUT_NODES][2][3]; /* leg: how much of each part of the line is lit */
    int look[NUT_NODES], gained[NUT_NODES], pop[NUT_NODES];          /* look: its state on screen; pop: 1 a rank more or open, 2 all of them, 3 closed */
    float pop_t[NUT_NODES], flash_t, scroll;
    int turned[2], flash, count[4], points_now; /* turned: how many times the page went on and back */
    Uint64 at;
} Shown;
static Shown s_a;

static void snap(Tween *w, float to) {
    w->now = w->from = w->to = to, w->t = w->dur = 1;
}

static void aim(Tween *w, float to, float dur) {
    if (to != w->to) w->from = w->now, w->to = to, w->t = 0, w->dur = dur;
}

static void step(Tween *w, float dt) {
    float u;

    w->t += dt;
    u = 1 - SDL_clamp(w->t / w->dur, 0.0f, 1.0f);
    w->now = w->to + (w->from - w->to) * u * u;
}

/* V nearer to TO, at UP or DOWN a second */
static float near_to(float v, float to, float up, float down, float dt) {
    return v < to ? SDL_min(v + up * dt, to) : SDL_max(v - down * dt, to);
}

static void pop(int i, int kind) {
    s_a.pop[i] = kind, s_a.pop_t[i] = FADE_S;
}

/* the branch as it is, at once */
static void settle(void) {
    int i, k;

    for (i = 0; i < NUT_NODES; i++) {
        s_a.rank[i] = (float)s_t.node_rank[i], s_a.look[i] = s_t.node_state[i], s_a.gained[i] = s_a.pop[i] = 0;
        for (k = 0; k < 2; k++) s_a.line[i][k] = (float)s_t.node_lit[i][k];
    }
    if (s_t.sel >= 0) snap(&s_a.tier, (float)s_t.node_tier[s_t.sel]), snap(&s_a.row, (float)s_t.node_row[s_t.sel]);
}

/* a push came: WAS is the one before, OPENED it is the first */
static void moved(const NativeUiTamer *was, int opened) {
    int i;

    if (opened) {
        snap(&s_a.points, (float)s_t.points), s_a.flash = 0;
        s_a.at = s_at;
    } else if (s_t.points != was->points) {
        aim(&s_a.points, (float)s_t.points, 0.3f), s_a.flash = 1, s_a.flash_t = 0.6f;
    }
    if (opened || s_t.page != was->page) {
        if (!opened) s_a.turned[(s_t.page - was->page + 7) % 7 > 3]++;
        settle();
        snap(&s_a.progress, 0), snap(&s_a.list, (float)s_t.feat_first);
    } else {
        for (i = 0; i < s_t.nnodes; i++) s_a.gained[i] |= s_t.node_rank[i] > was->node_rank[i];
    }
    if (s_t.ask && !was->ask) snap(&s_a.answer, (float)s_t.answer);
    if (s_t.sel >= 0) aim(&s_a.tier, (float)s_t.node_tier[s_t.sel], 0.09f), aim(&s_a.row, (float)s_t.node_row[s_t.sel], 0.09f);
    aim(&s_a.answer, (float)s_t.answer, 0.08f);
    aim(&s_a.list, (float)s_t.feat_first, 0.1f);
    aim(&s_a.progress, (float)s_t.progress, 0.45f);
}

static void step_nodes(float dt) {
    int i, k, busy = 0;

    for (i = 0; i < s_t.nnodes; i++) {
        s_a.rank[i] = near_to(s_a.rank[i], (float)s_t.node_rank[i], 1 / 0.16f, 1 / 0.05f, dt);
        busy |= s_a.rank[i] != (float)s_t.node_rank[i];
        if (s_a.pop[i] != 0 && (s_a.pop_t[i] -= dt) <= 0) s_a.pop[i] = 0;
    }
    for (i = 0; i < s_t.nnodes; i++) {
        int there = !busy;

        for (k = 0; k < 2; k++) {
            float run = RUN + (float)(s_t.line_tiers[i][k] - 1) * TIER, climb = (float)SDL_abs(s_t.line_rows[i][k]) * 7.5f, at;

            if (!busy) s_a.line[i][k] = near_to(s_a.line[i][k], (float)s_t.node_lit[i][k], 1 / 0.3f, 1 / 0.12f, dt);
            there &= s_t.line_tiers[i][k] == 0 || s_a.line[i][k] == (float)s_t.node_lit[i][k];
            at = s_a.line[i][k] * (run + climb + REACH);
            s_a.leg[i][k][0] = SDL_clamp(at / run, 0.0f, 1.0f);
            s_a.leg[i][k][1] = climb > 0 ? SDL_clamp((at - run) / climb, 0.0f, 1.0f) : 1.0f;
            s_a.leg[i][k][2] = SDL_clamp((at - run - climb) / REACH, 0.0f, 1.0f);
        }
        if (there && (s_a.gained[i] || s_a.look[i] != s_t.node_state[i])) {
            pop(i, s_t.node_state[i] < s_a.look[i] ? 3 : s_t.node_state[i] == NUT_FULL ? 2 : 1);
            s_a.gained[i] = 0, s_a.look[i] = s_t.node_state[i];
        }
    }
}

static void animate(void) {
    Uint64 now = SDL_GetTicks();
    float dt = (float)SDL_min(now - s_a.at, 100) / 1000;

    s_a.at = now;
    step(&s_a.tier, dt), step(&s_a.row, dt), step(&s_a.answer, dt), step(&s_a.list, dt), step(&s_a.points, dt), step(&s_a.progress, dt);
    step_nodes(dt);
    if (s_a.flash && (s_a.flash_t -= dt) <= 0) s_a.flash = 0;
    s_a.scroll = SDL_clamp((float)s_t.feat_first - s_a.list.now, -1.0f, 1.0f);
    s_a.points_now = (int)(s_a.points.now + 0.5f);
    SDL_memcpy(s_a.count, s_t.count, sizeof s_a.count);
    s_a.count[2] += s_t.points - s_a.points_now, s_a.count[3] = s_a.points_now; /* spent and free */
}

void native_ui_tamer(const NativeUiTamer *t) {
    static NativeUiTamer was;
    int i, k, opened = s_at == 0 || SDL_GetTicks() - s_at >= SHOW_MS;

    was = s_t;
    s_t = *t;
    s_at = SDL_GetTicks();
    place();
    s_t.values_h = 14 * ((t->now[0] != 0) + (t->next[0] != 0));
    for (k = 0; k < 2; k++) {
        int y = 0;

        s_t.name_h[k] = LINE * lines(t->name, WIDTH[k]) + 1;
        for (i = 0; i < t->nneeds; i++) {
            s_t.need_y[i][k] = y;
            y += LINE * lines(k ? t->need_short[i] : t->need[i], WIDTH[k] - 13);
        }
    }
    place_keys();
    moved(&was, opened);
}

enum { K_NUM, K_INT, K_FLOAT, K_STR, K_NODES, K_NEEDS, K_FOUR, K_FEATS, K_HAS, K_BADGE };

#define O(f) offsetof(NativeUiTamer, f)
#define A(f) offsetof(Shown, f) /* K_INT and K_FLOAT: of what is on screen now */
#define A1(name, lo, hi, kind, f, desc) X(name, UI_T_NUM, lo, hi, desc, kind, A(f), 0, 0)
#define AN(name, lo, hi, kind, f, desc) X(name, UI_T_NUM, lo, hi, desc, kind, A(f), sizeof(s_a.look[0]), NUT_NODES)
#define AL(name, k, part, desc) X(name, UI_T_NUM, 0, 1, desc, K_FLOAT, A(leg[0][k][part]), sizeof(s_a.leg[0]), NUT_NODES)
#define N1(name, lo, hi, f, desc) X(name, UI_T_NUM, lo, hi, desc, K_NUM, O(f), 0, 0)
#define S1(name, f, desc) X(name, UI_T_STR, 0, 0, desc, K_STR, O(f), 0, 0)
#define NN(name, lo, hi, f, n, desc) X(name, UI_T_NUM, lo, hi, desc, K_NUM, O(f), sizeof(s_t.f[0]), n)
#define SN(name, f, n, desc) X(name, UI_T_STR, 0, 0, desc, K_STR, O(f), sizeof(s_t.f[0]), n)
/* name, type, min, max, what it is, how it is read, offset, stride, rows */
#define BINDINGS \
    N1("tamer.page", 0, 6, page, "0 the summary, 1.. a branch: combat, technique, raising, exploration, trade, fishing") \
    S1("tamer.title", title, "The title band, in the game's language") \
    S1("tamer.page_name", page_name, "The page's name") \
    S1("tamer.page_points", page_points, "The points spent in the branch, of all it takes; empty in the summary") \
    S1("tamer.points_label", points_label, "The word for the points") \
    A1("tamer.points", 0, 114, K_INT, points_now, "The points free, counting up or down to it") \
    A1("tamer.points_flash", 0, 1, K_INT, flash, "1: they just changed") \
    A1("tamer.turned_on", 0, 9999, K_INT, turned[0], "How many times the page went on: for an animation on its change") \
    A1("tamer.turned_back", 0, 9999, K_INT, turned[1], "And back") \
    N1("tamer.refuse", 0, 1, refuse, "1: it says there are no points for it") \
    S1("tamer.help", help, "The foot's text: the skill's, a question or a message, up to two lines") \
    N1("tamer.ask", 0, 1, ask, "1: it asks, yes or no") \
    N1("tamer.answer", 0, 1, answer, "The answer under the cursor: 0 yes, 1 no") \
    A1("tamer.answer_y", 0, 1, K_FLOAT, answer.now, "Where its bar is, on its way from one to the other") \
    S1("tamer.yes", yes, "The first answer") \
    S1("tamer.no", no, "The second answer") \
    S1("tamer.arrows", arrows, "The foot: the directions' icons, empty when they do nothing") \
    S1("tamer.hint_move", hint_move, "The foot: what the directions do") \
    N1("tamer.move_x", 0, 120, move_x, "How far that is pushed by the icons") \
    N1("tamer.has_move", 0, 1, has_move[0], "1: there is room for it, 16:9") \
    N1("tamer.has_moven", 0, 1, has_move[1], "The same, 4:3") \
    N1("tamer.upgrade_x", 0, 200, upgrade_x[0], "How far the cross's hint is pushed by them, 16:9") \
    N1("tamer.upgrade_xn", 0, 200, upgrade_x[1], "The same, 4:3") \
    N1("tamer.can_upgrade", 0, 1, can_upgrade, "1: cross spends points on the skill, or answers") \
    N1("tamer.can_respec", 0, 1, can_respec, "1: square takes the skill's points back, or all of them in the summary") \
    S1("tamer.hint_upgrade", hint_upgrade, "The foot: cross") \
    S1("tamer.hint_respec", hint_respec, "The foot: square") \
    S1("tamer.hint_back", hint_back, "The foot: triangle") \
    N1("tamer.respec_x", 0, 300, respec_x[0], "How far the square's hint is pushed by those before it, 16:9") \
    N1("tamer.respec_xn", 0, 300, respec_x[1], "The same, 4:3") \
    N1("tamer.tiers", 1, 4, tiers, "The tiers the badges have opened") \
    X("tamer.tier", UI_T_LIST, 0, 4, "The tiers", K_FOUR, 0, 0, 0) \
    SN("tamer.tier[].name", tier, 4, "What opens it: the start or a badge") \
    X("tamer.node", UI_T_LIST, 0, NUT_NODES, "The branch's skills, in the tree's order", K_NODES, 0, 0, 0) \
    AN("tamer.node[].state", 0, 4, K_INT, look, "0 closed, 1 missing a skill before it, 2 to buy, 3 with a rank, 4 with all") \
    AN("tamer.node[].rank", 0, 3, K_FLOAT, rank, "Its rank, with a fraction while it fills") \
    AN("tamer.node[].pop", 0, 3, K_INT, pop, "For a moment: 1 it opened or has a rank more, 2 it has them all, 3 it closed") \
    X("tamer.node[].lit1", UI_T_NUM, 0, 1, "How much of the line from the first skill it needs is lit", K_FLOAT, A(line), sizeof(s_a.line[0]), NUT_NODES) \
    X("tamer.node[].lit2", UI_T_NUM, 0, 1, "The second's", K_FLOAT, A(line[0][1]), sizeof(s_a.line[0]), NUT_NODES) \
    AL("tamer.node[].run1", 0, 0, "The same by its parts: across, out of that skill") \
    AL("tamer.node[].climb1", 0, 1, "Up or down") \
    AL("tamer.node[].reach1", 0, 2, "Across, into this one") \
    AL("tamer.node[].run2", 1, 0, "The second's") \
    AL("tamer.node[].climb2", 1, 1, "The second's") \
    AL("tamer.node[].reach2", 1, 2, "The second's") \
    NN("tamer.node[].tier", 1, 4, node_tier, NUT_NODES, "The column it is in") \
    NN("tamer.node[].row", 0, 12, node_row, NUT_NODES, "How far down it is, in quarters of a row") \
    NN("tamer.node[].ranks", 1, 3, node_ranks, NUT_NODES, "The ranks it has") \
    NN("tamer.node[].icon", -99, 44, node_icon, NUT_NODES, "Its icon: a frame of frames/tamer_icons.png, or minus the game's own disc:menu/NN") \
    NN("tamer.node[].tiers1", 0, 3, line_tiers, NUT_NODES, "The line from the first skill it needs: the tiers it crosses, 0 without one") \
    X("tamer.node[].tiers2", UI_T_NUM, 0, 3, "The second's", K_NUM, O(line_tiers[0][1]), sizeof(s_t.line_tiers[0]), NUT_NODES) \
    NN("tamer.node[].from1", -12, 12, line_rows, NUT_NODES, "How far down (over it, below zero) the line comes from, in quarters of a row") \
    X("tamer.node[].from2", UI_T_NUM, -12, 12, "The second's", K_NUM, O(line_rows[0][1]), sizeof(s_t.line_rows[0]), NUT_NODES) \
    N1("tamer.choice_row", 0, 12, choice_row, "The upper of the last tier's two skills, only one of which can be had, as its row") \
    N1("tamer.choice_rows", 0, 12, choice_rows, "How far down the other is") \
    N1("tamer.sel", -1, NUT_NODES - 1, sel, "The skill under the cursor, -1 none") \
    A1("tamer.sel_tier", 1, 4, K_FLOAT, tier.now, "The cursor's column, on its way to the skill's") \
    A1("tamer.sel_row", 0, 12, K_FLOAT, row.now, "Its row, in quarters") \
    S1("tamer.name", name, "The chosen skill's name") \
    N1("tamer.name_h", 14, 27, name_h[0], "The height of its lines, 16:9") \
    N1("tamer.name_hn", 14, 27, name_h[1], "The height of its lines, 4:3") \
    S1("tamer.rank_label", rank_label, "The word for the rank") \
    S1("tamer.rank", rank, "Its rank of all it has") \
    S1("tamer.now_label", now_label, "The word for what it gives now") \
    S1("tamer.now", now, "What it gives now, empty without a rank") \
    X("tamer.has_now", UI_T_NUM, 0, 1, "1: it has a rank", K_HAS, O(now), 0, 0) \
    S1("tamer.next_label", next_label, "The word for what the next rank gives") \
    S1("tamer.next", next, "What the next rank gives, empty with all of them") \
    X("tamer.has_next", UI_T_NUM, 0, 1, "1: it has a rank left", K_HAS, O(next), 0, 0) \
    N1("tamer.values_h", 14, 28, values_h, "The height of those two lines") \
    X("tamer.need", UI_T_LIST, 0, NUT_NEEDS, "What it asks for first", K_NEEDS, 0, 0, 0) \
    SN("tamer.need[].text", need, NUT_NEEDS, "One thing it asks for") \
    SN("tamer.need[].short", need_short, NUT_NEEDS, "The same for the 4:3 layout") \
    NN("tamer.need[].ok", 0, 1, need_ok, NUT_NEEDS, "1: the player has it") \
    NN("tamer.need[].y", 0, 80, need_y, NUT_NEEDS, "How far it is pushed by those over it, 16:9") \
    X("tamer.need[].yn", UI_T_NUM, 0, 80, "The same, 4:3", K_NUM, O(need_y[0][1]), sizeof(s_t.need_y[0]), NUT_NEEDS) \
    N1("tamer.full", 0, 1, full, "1: it has all its ranks") \
    S1("tamer.full_label", full_label, "The words for it") \
    S1("tamer.cost_label", cost_label, "The word for the cost") \
    N1("tamer.cost", 0, 5, cost, "What the next rank costs, 0 none") \
    N1("tamer.can_pay", 0, 1, can_pay, "1: there are points for it") \
    S1("tamer.rank_name", rank_name, "The Tamer's rank, by the badges") \
    S1("tamer.level", level, "The Tamer's level") \
    S1("tamer.next_level_label", next_level_label, "The word for the next level") \
    S1("tamer.next_level", next_level, "The EXP to it") \
    A1("tamer.progress", 0, 1000, K_FLOAT, progress.now, "How much of the level is done; it fills when the page opens") \
    X("tamer.count", UI_T_LIST, 0, 4, "The points: from levels, from achievements, spent, free", K_FOUR, 0, 0, 0) \
    SN("tamer.count[].label", count_label, 4, "Its words") \
    X("tamer.count[].value", UI_T_NUM, 0, 114, "How many", K_INT, A(count), sizeof(int), 4) \
    X("tamer.badge", UI_T_LIST, 0, 4, "The badges", K_FOUR, 0, 0, 0) \
    SN("tamer.badge[].name", badge, 4, "Whose it is") \
    X("tamer.badge[].got", UI_T_NUM, 0, 1, "1: the player has it", K_BADGE, O(badges), 0, 4) \
    S1("tamer.prize_label", prize_label, "The words for the next prize, empty past the last") \
    S1("tamer.prize", prize, "Its level") \
    S1("tamer.feats_label", feats_label, "The achievements' heading") \
    S1("tamer.feats", feats, "How many are done, of all") \
    N1("tamer.feat_first", 0, 6, feat_first, "The first achievement on the list") \
    A1("tamer.feat_at", 0, 6, K_FLOAT, list.now, "The same for the scroll bar, on its way") \
    A1("tamer.feat_scroll", -1, 1, K_FLOAT, scroll, "How many rows the list still has to move") \
    X("tamer.feat", UI_T_LIST, 0, NUT_FEATS, "The achievements on the list", K_FEATS, 0, 0, 0) \
    SN("tamer.feat[].name", feat, NUT_FEATS, "Its name, or ????? until it is done") \
    NN("tamer.feat[].got", 0, 1, feat_got, NUT_FEATS, "1: it is done")

#define X(name, type, lo, hi, desc, kind, off, stride, rows) {name, type, lo, hi, desc},
static const UiBindingDef DEFS[] = {BINDINGS};
#undef X
#define X(name, type, lo, hi, desc, kind, off, stride, rows) {kind, off, stride, rows},
static const struct {
    int kind;
    size_t off, stride;
    int rows;
} META[] = {BINDINGS};
#undef X

static int get(int id, const int idx[2], UiValue *o) {
    int rows = META[id].rows ? META[id].rows : 1, r = SDL_clamp(idx[0], 0, rows - 1);
    const char *at = (META[id].kind == K_INT || META[id].kind == K_FLOAT ? (const char *)&s_a : (const char *)&s_t) + META[id].off + (size_t)r * META[id].stride;

    o->type = DEFS[id].type == UI_T_STR ? UI_T_STR : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM:
    case K_INT: o->num = *(const int *)at; break;
    case K_FLOAT: o->num = *(const float *)at; break;
    case K_STR: o->str = at; break;
    case K_NODES: o->num = s_t.nnodes; break;
    case K_NEEDS: o->num = s_t.nneeds; break;
    case K_FOUR: o->num = 4; break;
    case K_FEATS: o->num = NUT_FEATS; break;
    case K_HAS: o->num = at[0] != 0; break; /* whether a text is there */
    case K_BADGE: o->num = *(const int *)at >> r & 1; break; /* a bit of the badges */
    }
    return 1;
}

static void update(void) {
    animate();
    ui_game_show("field_tamer", SDL_GetTicks() - s_at < SHOW_MS);
}

const UiAdapter UI_FIELD_TAMER = {"field_tamer", DEFS, (int)SDL_arraysize(DEFS), get, update};
