/* The Randomizer page: the run's seed on top, and under it two columns of groups that open and close, each with its options. A group's box
   turns all of it on or off. */
#include "launcher.h"
#include "rando_page.h"
#include "../include/native_rando.h"

#define HEAD(s) {R_HEADING, s}
#define OPT(o) {R_OPTION, O_RANDO_##o}
#define ACT(s) {R_ACTION, s}
const Row RPAGE_COLUMN[2][32] = {
    {HEAD(S_RP_TEAM), OPT(PARTNERS), OPT(STATS), OPT(RESISTS), OPT(LEVELING), OPT(VITALS), OPT(HP_MIN), OPT(HP_MAX), OPT(MP_MIN), OPT(MP_MAX),
     OPT(TECHS), OPT(SIGNATURES), OPT(DIGIVOLUTIONS),
     HEAD(S_RP_FIGHTS), OPT(ENCOUNTERS), OPT(CARDMON), OPT(BOSSES),
     HEAD(S_RP_GAINS), OPT(EXP), OPT(DV_EXP), OPT(BITS), {R_END}},
    {HEAD(S_RP_MAPS), OPT(CHESTS), OPT(CHEST_BITS), OPT(GIFT_MIN), OPT(GIFT_MAX), OPT(MUSIC), OPT(BATTLE_MUSIC), OPT(BACKDROPS),
     HEAD(S_RP_SHOPS), OPT(SHOPS), OPT(INNS), OPT(AUCTIONS), OPT(PRICES), OPT(PRICE_MIN), OPT(PRICE_MAX),
     HEAD(S_RP_CARDS), OPT(CARDS), OPT(BOOSTERS), OPT(DECK),
     HEAD(S_RP_RUN), ACT(S_RN_SPOILER), ACT(S_RN_RESET), {R_END}},
};
const Row RPAGE_BUTTON[BUTTONS] = {{R_OPTION, O_RANDOMIZER}, ACT(S_RN_PREV), ACT(S_RN_NEW), ACT(S_RN_COPY), ACT(S_RN_PASTE)};

RandoPage g_rpage = {.shut = 1u << (S_RP_GAINS - S_RP_TEAM) | 1u << (S_RP_CARDS - S_RP_TEAM) | 1u << (S_RP_RUN - S_RP_TEAM), .col = STRIP};

/* ---- what is on the page ---- */

bool rpage_shut(int group) { return g_rpage.shut >> (group - S_RP_TEAM) & 1; }

/* a column's rows without those of the closed groups */
int rpage_rows(int col, const Row **out)
{
    bool hidden = false;
    int n = 0;
    for (const Row *r = RPAGE_COLUMN[col]; r->kind != R_END; r++) {
        if (r->kind == R_HEADING || !hidden) {
            out[n++] = r;
        }
        hidden = r->kind == R_HEADING ? rpage_shut(r->id) : hidden;
    }
    return n;
}

static int rows_of(int col)
{
    const Row *r[32];
    return rpage_rows(col, r);
}

int rpage_longest(void) { return SDL_max(rows_of(0), rows_of(1)); }

bool rpage_is_switch(const Row *r) { return r->kind == R_OPTION && option_is_switch(r->id); }

/* a group's switches: how many there are and how many are on */
int rpage_switches(const Row *head, int *on)
{
    int n = 0;
    *on = 0;
    for (const Row *r = head + 1; r->kind != R_HEADING && r->kind != R_END; r++) {
        if (rpage_is_switch(r)) {
            n++, *on += option_int(r->id) != 0;
        }
    }
    return n;
}

/* whether the run reads an option as things are: a range needs one of its categories, Cardmon the wild Digimon */
bool rpage_in_use(int o)
{
#define CATEGORY(up, low) cats |= option_int(O_RANDO_##up) ? 1u << RC_##up : 0;
#define RANGE(up, low, usual, readers) if (o == O_RANDO_##up) return (cats & (readers)) != 0;
    unsigned cats = 0;
    if (!option_int(O_RANDOMIZER)) {
        return false;
    }
    RANDO_CATEGORIES(CATEGORY)
    RANDO_RANGES(RANGE)
#undef CATEGORY
#undef RANGE
    return o != O_RANDO_CARDMON || option_int(O_RANDO_ENCOUNTERS);
}

const Row *rpage_focused(void)
{
    const Row *r[32];
    if (g_rpage.col == STRIP) {
        return &RPAGE_BUTTON[g_rpage.button];
    }
    const int n = rpage_rows(g_rpage.col, r);
    g_rpage.at[g_rpage.col] = SDL_clamp(g_rpage.at[g_rpage.col], 0, n - 1);
    return r[g_rpage.at[g_rpage.col]];
}

/* ---- what is done with it ---- */

void rpage_clamp(void) { g_rpage.scroll = SDL_clamp(g_rpage.scroll, 0, SDL_max(rpage_longest() - VISIBLE, 0)); }

static void focus(int col, int at)
{
    g_rpage.col = col;
    if (col != STRIP) {
        g_rpage.at[col] = SDL_clamp(at, 0, rows_of(col) - 1);
    }
}

static void show_focus(void)
{
    if (g_rpage.col != STRIP) {
        g_rpage.scroll = SDL_clamp(g_rpage.scroll, g_rpage.at[g_rpage.col] - VISIBLE + 1, g_rpage.at[g_rpage.col]);
    }
    rpage_clamp();
}

/* the least and the most of a range don't cross; the bits of a chest go by the game's own amounts */
static void step(int o, int dir)
{
    static const short PAIR[][2] = {{O_RANDO_HP_MIN, O_RANDO_HP_MAX}, {O_RANDO_MP_MIN, O_RANDO_MP_MAX}, {O_RANDO_PRICE_MIN, O_RANDO_PRICE_MAX}, {O_RANDO_GIFT_MIN, O_RANDO_GIFT_MAX}};
    static const short GIFT[] = RANDO_GIFTS;
    for (int i = 0; i < (int)SDL_arraysize(PAIR); i++) {
        if (o != PAIR[i][0] && o != PAIR[i][1]) {
            continue;
        }
        const int was = option_int(o), least = option_int(PAIR[i][0]), most = option_int(PAIR[i][1]);
        int v = was + dir * option_unit(o);
        if (o == O_RANDO_GIFT_MIN || o == O_RANDO_GIFT_MAX) {
            v = was;
            for (int k = 0; k < (int)SDL_arraysize(GIFT); k++) {
                const int g = GIFT[dir > 0 ? k : (int)SDL_arraysize(GIFT) - 1 - k];
                if (dir > 0 ? g > was : g < was) {
                    v = g;
                    break;
                }
            }
        }
        if (o == PAIR[i][0] ? v <= most || dir < 0 : v >= least || dir > 0) {
            option_set(o, v);
        }
        return;
    }
    option_step(o, dir);
}

static void toggle_group(const Row *head)
{
    int on;
    const int n = rpage_switches(head, &on);
    for (const Row *r = head + 1; r->kind != R_HEADING && r->kind != R_END; r++) {
        if (rpage_is_switch(r)) {
            option_set(r->id, on < n);
        }
    }
}

static void press(const Row *r)
{
    if (r->kind == R_HEADING) {
        g_rpage.shut ^= 1u << (r->id - S_RP_TEAM);
    } else if (r->kind == R_OPTION) {
        step(r->id, 1);
    } else {
        rando_activate(r->id);
    }
}

void rando_page_open(void)
{
    g_rpage.col = STRIP;
    g_rpage.button = g_rpage.scroll = g_rpage.at[0] = g_rpage.at[1] = 0;
}

/* true when the action was the page's; Back is everybody's */
bool rando_page_action(int a)
{
    const Row *r = rpage_focused();
    const int dir = a == A_LEFT ? -1 : 1;
    if (a == A_BACK) {
        return false;
    }
    if (a == A_OK) {
        press(r);
    } else if (a == A_CLEAR && r->kind == R_HEADING) {
        toggle_group(r);
    } else if (a == A_PREV || a == A_NEXT) {
        focus(g_rpage.col == STRIP ? a == A_NEXT : !g_rpage.col, g_rpage.col == STRIP ? 0 : g_rpage.at[g_rpage.col]);
    } else if (g_rpage.col == STRIP) {
        if (a == A_LEFT || a == A_RIGHT) {
            g_rpage.button = SDL_clamp(g_rpage.button + dir, 0, BUTTONS - 1);
        } else if (a == A_DOWN) {
            focus(g_rpage.button > 1, 0);
        }
    } else if (a == A_UP || a == A_DOWN) {
        focus(a == A_UP && !g_rpage.at[g_rpage.col] ? STRIP : g_rpage.col, g_rpage.at[g_rpage.col] + (a == A_UP ? -1 : 1));
    } else if (r->kind == R_OPTION && !rpage_is_switch(r) && (a == A_LEFT || a == A_RIGHT)) {
        step(r->id, dir);
    } else if (a == A_LEFT || a == A_RIGHT) {
        focus(a == A_RIGHT, g_rpage.at[g_rpage.col]);
    }
    show_focus();
    return true;
}

static bool inside(SDL_Rect r, int x, int y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

static void drag_to(int y)
{
    const int n = rpage_longest(), track = VISIBLE * ROW_H_PIXELS, thumb = track * VISIBLE / SDL_max(n, VISIBLE);
    g_rpage.scroll = track > thumb ? (SDL_clamp(y - TOP - thumb / 2, 0, track - thumb) * (n - VISIBLE) + (track - thumb) / 2) / (track - thumb) : 0;
}

void rando_page_release(void) { g_rpage.drag = false; }

void rando_page_mouse(int x, int y, bool clicked)
{
    const Row *r[32], *was = rpage_focused();
    g_rpage.mx = x, g_rpage.my = y;
    g_rpage.drag |= clicked && rpage_longest() > VISIBLE && x >= BAR_X - 2 && y >= TOP && y < BOTTOM;
    if (g_rpage.drag) {
        drag_to(y);
        return;
    }
    for (int i = 0; i < BUTTONS; i++) {
        if (inside(rpage_button(L, i), x, y)) {
            g_rpage.col = STRIP, g_rpage.button = i;
            if (clicked) {
                press(&RPAGE_BUTTON[i]);
            } else if (was != &RPAGE_BUTTON[i]) {
                g_app.note = NULL;
            }
            return;
        }
    }
    const int col = x >= rpage_x(1), at = g_rpage.scroll + (y - TOP) / ROW_H_PIXELS, left = rpage_x(col);
    if (y < TOP || y >= BOTTOM || x < left || x >= left + COL_W || at >= rpage_rows(col, r)) {
        return;
    }
    focus(col, at);
    if (r[at] != was) {
        g_app.note = NULL;
    }
    if (!clicked) {
        return;
    }
    g_app.note = NULL;
    int on;
    if (r[at]->kind == R_HEADING && x >= left + COL_W - 22 && rpage_switches(r[at], &on)) {
        toggle_group(r[at]);
    } else if (r[at]->kind == R_OPTION && !rpage_is_switch(r[at])) {
        const int arrow = rpage_arrow(r[at]->id, left + COL_W - 13);
        step(r[at]->id, x >= arrow - 4 && x <= arrow + 6 ? -1 : 1);
    } else {
        press(r[at]);
    }
    rpage_clamp();
}

void rando_page_wheel(int dir)
{
    g_rpage.scroll += dir * 2;
    rpage_clamp();
    rando_page_mouse(g_rpage.mx, g_rpage.my, false);
}

/* the ranges don't cross nor leave their limits, and a group's box takes all of it; the settings read are put back after */
int rando_page_selftest(void)
{
    int bad = 0, on;
    for (int i = 0; i < 60; i++) {
        step(O_RANDO_HP_MIN, 1);
        step(O_RANDO_GIFT_MIN, 1);
        step(O_RANDO_PRICE_MAX, -1);
    }
    bad += option_int(O_RANDO_HP_MIN) != option_int(O_RANDO_HP_MAX) || option_int(O_RANDO_GIFT_MIN) != option_int(O_RANDO_GIFT_MAX) ||
           option_int(O_RANDO_PRICE_MAX) != option_int(O_RANDO_PRICE_MIN);
    for (int i = 0; i < 60; i++) {
        step(O_RANDO_GIFT_MIN, -1);
        step(O_RANDO_MP_MAX, 1);
    }
    bad += option_int(O_RANDO_GIFT_MIN) != 100 || option_int(O_RANDO_MP_MAX) != 250;
    const int n = rpage_switches(RPAGE_COLUMN[0], &on);
    toggle_group(RPAGE_COLUMN[0]);
    rpage_switches(RPAGE_COLUMN[0], &on);
    bad += n != 8 || (on != 0 && on != n);
    toggle_group(RPAGE_COLUMN[0]);
    const int before = on;
    rpage_switches(RPAGE_COLUMN[0], &on);
    bad += on != n - before;
    options_load();
    if (bad) {
        SDL_Log("randomizer page: %d wrong", bad);
    }
    return bad;
}
