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

void native_ui_tamer(const NativeUiTamer *t) {
    int i, k;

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
}

enum { K_NUM, K_STR, K_NODES, K_NEEDS, K_FOUR, K_FEATS, K_HAS, K_BADGE };

#define O(f) offsetof(NativeUiTamer, f)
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
    N1("tamer.points", 0, 114, points, "The points free") \
    S1("tamer.help", help, "The foot's text: the skill's, a question or a message, up to two lines") \
    N1("tamer.ask", 0, 1, ask, "1: it asks, yes or no") \
    N1("tamer.answer", 0, 1, answer, "The answer under the cursor: 0 yes, 1 no") \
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
    NN("tamer.node[].state", 0, 4, node_state, NUT_NODES, "0 closed, 1 missing a skill before it, 2 to buy, 3 with a rank, 4 with all") \
    NN("tamer.node[].rank", 0, 3, node_rank, NUT_NODES, "Its rank") \
    NN("tamer.node[].lit1", 0, 1, node_lit, NUT_NODES, "1: the line from the first skill it needs is lit") \
    X("tamer.node[].lit2", UI_T_NUM, 0, 1, "1: the second's", K_NUM, O(node_lit[0][1]), sizeof(s_t.node_lit[0]), NUT_NODES) \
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
    N1("tamer.progress", 0, 1000, progress, "How much of the level is done") \
    X("tamer.count", UI_T_LIST, 0, 4, "The points: from levels, from achievements, spent, free", K_FOUR, 0, 0, 0) \
    SN("tamer.count[].label", count_label, 4, "Its words") \
    NN("tamer.count[].value", 0, 114, count, 4, "How many") \
    X("tamer.badge", UI_T_LIST, 0, 4, "The badges", K_FOUR, 0, 0, 0) \
    SN("tamer.badge[].name", badge, 4, "Whose it is") \
    X("tamer.badge[].got", UI_T_NUM, 0, 1, "1: the player has it", K_BADGE, O(badges), 0, 4) \
    S1("tamer.prize_label", prize_label, "The words for the next prize, empty past the last") \
    S1("tamer.prize", prize, "Its level") \
    S1("tamer.feats_label", feats_label, "The achievements' heading") \
    S1("tamer.feats", feats, "How many are done, of all") \
    N1("tamer.feat_first", 0, 6, feat_first, "The first achievement on the list") \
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
    const char *at = (const char *)&s_t + META[id].off + (size_t)r * META[id].stride;

    o->type = DEFS[id].type == UI_T_STR ? UI_T_STR : UI_T_NUM;
    switch (META[id].kind) {
    case K_NUM: o->num = *(const int *)at; break;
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
    ui_game_show("field_tamer", SDL_GetTicks() - s_at < SHOW_MS);
}

const UiAdapter UI_FIELD_TAMER = {"field_tamer", DEFS, (int)SDL_arraysize(DEFS), get, update};
