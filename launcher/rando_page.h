/* The Randomizer page's two halves: what is on it and what is done with it (rando_page.c), where it is and how it looks (rando_draw.c) */
#pragma once
#include "launcher.h"

enum { X0 = 16, COL_W = 219, COL_GAP = 4, TOP = 52, VISIBLE = 11, BOTTOM = TOP + VISIBLE * ROW_H_PIXELS, BAR_X = 460, STRIP_Y = 32, STRIP_H = 16, DESC_Y = 199, DESC_H = 32,
       LABEL_X = 24, BOX = 9, STRIP = -1, BUTTONS = 5, DESC_W = SCREEN_W - 48 };

typedef struct {
    Uint32 shut;                 /* the groups closed, by their string from S_RP_TEAM, two each */
    int col, at[2], button;      /* the focus: a column's row among those in sight or scrolled away, or a button of the strip */
    int scroll, mx, my;          /* both columns' first row, and the pointer */
    bool drag;                   /* the scroll bar held */
} RandoPage;
extern RandoPage g_rpage;
extern const Row RPAGE_COLUMN[2][32], RPAGE_BUTTON[BUTTONS];

int rpage_rows(int col, const Row **out);
int rpage_longest(void);
bool rpage_shut(int group);
bool rpage_is_switch(const Row *r);
int rpage_switches(const Row *head, int *on);
bool rpage_in_use(int option);
const Row *rpage_focused(void);
void rpage_clamp(void);
SDL_Rect rpage_button(const Lang *l, int i);
int rpage_x(int col);
int rpage_arrow(int option, int right);
