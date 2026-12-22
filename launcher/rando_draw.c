/* The Randomizer page's picture: where its parts are, for drawing, the mouse and --check. */
#include "rando_page.h"

SDL_Rect rpage_button(const Lang *l, int i)
{
    int x = X0 + 6 + BOX + 6 + text_width(l->option[O_RANDOMIZER].name, 1) + 8;
    if (i == 0) {
        return (SDL_Rect){X0, STRIP_Y, x - X0, STRIP_H};
    }
    x += 12 + text_width(l->s[S_RN_SEED], 1) + 6 + text_width("00000000", 1) + 8;
    for (int k = 1; k < i; k++) {
        x += (k == 1 ? 16 : text_width(l->s[RPAGE_BUTTON[k].id], 1) + 14) + 4;
    }
    return (SDL_Rect){x, STRIP_Y, i == 1 ? 16 : text_width(l->s[RPAGE_BUTTON[i].id], 1) + 14, STRIP_H};
}

int rpage_x(int col) { return X0 + col * (COL_W + COL_GAP); }

/* the left arrow of a value drawn up to RIGHT */
int rpage_arrow(int o, int right)
{
    char v[32];
    option_value(o, L, v, sizeof v);
    return right - text_width(v, 1) - 8;
}

/* ---- the picture ---- */

/* on: 0 empty, 1 all, 2 some of a group */
static void box(int x, int y, int on, bool sel, bool dim)
{
    outline(x, y, BOX, BOX, sel ? C_GOLD : C_EDGE);
    fill(x + 1, y + 1, BOX - 2, BOX - 2, C_BG);
    if (on == 1) {
        fill(x + 2, y + 2, BOX - 4, BOX - 4, dim ? C_DIM : C_GOLD);
    } else if (on == 2) {
        fill(x + 2, y + 4, BOX - 4, 1, dim ? C_DIM : C_GOLD);
    }
}

static void draw_strip(void)
{
    const bool running = option_int(O_RANDOMIZER);
    char seed[16];
    for (int i = 0; i < BUTTONS; i++) {
        const SDL_Rect b = rpage_button(L, i);
        const bool sel = g_rpage.col == STRIP && g_rpage.button == i;
        fill(b.x, b.y, b.w, b.h, sel ? C_SELECT : C_PANEL);
        outline(b.x, b.y, b.w, b.h, sel ? C_GOLD : C_EDGE);
        if (i == 0) {
            box(b.x + 6, b.y + 3, running, sel, false);
            text(b.x + 6 + BOX + 6, b.y + 2, 1, sel || running ? C_GOLD : C_TEXT, L->option[O_RANDOMIZER].name);
        } else if (i == 1) {
            triangle(b.x + 6, b.y + b.h / 2, 3, -1, sel ? C_GOLD : C_TEXT);
        } else {
            text(b.x + 7, b.y + 2, 1, sel ? C_GOLD : C_TEXT, L->s[RPAGE_BUTTON[i].id]);
        }
    }
    const int x = rpage_button(L, 0).x + rpage_button(L, 0).w + 12;
    rando_value(seed, sizeof seed);
    text(x, STRIP_Y + 2, 1, C_SOFT, L->s[S_RN_SEED]);
    text(x + text_width(L->s[S_RN_SEED], 1) + 6, STRIP_Y + 2, 1, running ? C_GOLD : C_TEXT, seed);
}

static void draw_head(const Row *r, int x, int y, bool sel)
{
    int on;
    const int n = rpage_switches(r, &on);
    fill(x, y, COL_W, ROW_H_PIXELS - 1, sel ? C_SELECT : C_RULE);
    if (rpage_shut(r->id)) {
        triangle(x + 7, y + 6, 3, 1, C_GOLD);
    } else {
        for (int i = 0; i < 4; i++) {
            fill(x + 5 + i, y + 4 + i, 7 - 2 * i, 1, C_GOLD);
        }
    }
    text(x + 17, y, 1, C_GOLD, L->s[r->id]);
    if (n) {
        box(x + COL_W - 17, y + 2, on == n ? 1 : on ? 2 : 0, sel, !option_int(O_RANDOMIZER));
    }
}

static void draw_row(const Row *r, int x, int y, bool sel)
{
    fill(x, y - 1, COL_W, ROW_H_PIXELS, sel ? C_SELECT : C_PANEL);
    if (r->kind == R_ACTION) {
        triangle(x + 13, y + 6, 3, 1, sel ? C_GOLD : C_SOFT);
        text(x + LABEL_X, y, 1, sel ? C_GOLD : C_TEXT, L->s[r->id]);
        return;
    }
    const bool used = rpage_in_use(r->id);
    const Uint32 colour = sel ? C_GOLD : used ? C_TEXT : C_DIM;
    text(x + LABEL_X, y, 1, colour, L->option[r->id].name);
    if (rpage_is_switch(r)) {
        box(x + 10, y + 2, option_int(r->id), sel, !used);
        return;
    }
    char v[32];
    const int right = x + COL_W - 13;
    option_value(r->id, L, v, sizeof v);
    text_right(right, y, colour, v);
    triangle(rpage_arrow(r->id, right), y + 6, 3, -1, sel ? C_GOLD : C_DIM);
    triangle(right + 3, y + 6, 3, 1, sel ? C_GOLD : C_DIM);
}

void rando_page_draw(void)
{
    const Row *r[32];
    rpage_clamp();
    draw_strip();
    for (int col = 0; col < 2; col++) {
        const int n = rpage_rows(col, r);
        for (int i = g_rpage.scroll; i < SDL_min(n, g_rpage.scroll + VISIBLE); i++) {
            const int y = TOP + (i - g_rpage.scroll) * ROW_H_PIXELS;
            const bool sel = g_rpage.col == col && g_rpage.at[col] == i;
            (r[i]->kind == R_HEADING ? draw_head : draw_row)(r[i], rpage_x(col), y, sel);
        }
    }
    const int n = rpage_longest();
    if (n > VISIBLE) {
        const int track = VISIBLE * ROW_H_PIXELS, thumb = track * VISIBLE / n;
        const bool over = g_rpage.mx >= BAR_X - 2 && g_rpage.my >= TOP && g_rpage.my < BOTTOM;
        fill(BAR_X, TOP, 4, track, C_RULE);
        fill(BAR_X, TOP + (track - thumb) * g_rpage.scroll / (n - VISIBLE), 4, thumb, g_rpage.drag ? C_GOLD_HI : over ? C_GOLD : C_SOFT);
    }
    const Row *f = rpage_focused();
    panel(X0, DESC_Y, SCREEN_W - 2 * X0, DESC_H);
    wrap(X0 + 8, DESC_Y + 4, DESC_W, C_TEXT, g_app.note ? g_app.note : f->kind == R_OPTION ? L->option[f->id].desc : L->s[f->id + 1]);
}

/* --check: the names within their column, short of the widest value; every description in two lines; the strip in the page */
bool rando_page_fits(const Lang *l)
{
    static const short NOTES[] = {S_RN_COPIED, S_RN_PASTED, S_RN_BAD, S_RN_NO_SPOILER};
    const SDL_Rect last = rpage_button(l, BUTTONS - 1);
    bool ok = last.x + last.w <= SCREEN_W - X0;
    if (!ok) {
        SDL_Log("%s: randomizer strip: %d", l->name, last.x + last.w);
    }
    for (int i = 0; i < 2 + 1; i++) {
        for (const Row *r = i < 2 ? RPAGE_COLUMN[i] : RPAGE_BUTTON; i < 2 ? r->kind != R_END : r < RPAGE_BUTTON + BUTTONS; r++) {
            const char *name = r->kind == R_OPTION ? l->option[r->id].name : l->s[r->id], *desc = r->kind == R_OPTION ? l->option[r->id].desc : l->s[r->id + 1];
            const int room = COL_W - LABEL_X - (r->kind == R_HEADING ? 20 : r->kind == R_OPTION && !option_is_switch(r->id) ? 13 + 12 + text_width("8500", 1) : 6);
            if (text_width(name, 1) > room || wrap(0, 0, DESC_W, 0, desc) > 2) {
                SDL_Log("%s: randomizer row: %s (%d of %d)", l->name, name, text_width(name, 1), room);
                ok = false;
            }
        }
    }
    for (int i = 0; i < (int)SDL_arraysize(NOTES); i++) {
        ok &= wrap(0, 0, DESC_W, 0, l->s[NOTES[i]]) <= 2;
    }
    return ok;
}
