/* The game's side of the UI themes (platform/ui.h): the theme in use, what the adapters tell it, the frame the backends draw. A theme is
   data/ui/<name>; "classic" (the default) draws nothing of its own but the minimap and the blast's button, when they are on, so the game is as it always was. */
#ifndef DW3_UI_GAME_H
#define DW3_UI_GAME_H

#include <stdint.h>
#include "ui.h"

/* What a part of the game tells the UI: its bindings (UiBindingDef names are the contract with themes) and the screens it shows */
typedef struct {
    const char *name;
    const UiBindingDef *defs;
    int ndefs;
    int (*get)(int id, const int idx[2], UiValue *out); /* id: index in defs */
    void (*update)(void);                               /* once a frame, before drawing: ui_game_show() the screens that are up */
} UiAdapter;

extern char g_ui_theme[32]; /* native.ini ui_theme; "classic": none */
int ui_game_has_theme(const char *name); /* 1: its folder is there */
extern int g_ui_live;       /* native.ini ui_live: the UI Studio's live link (ui_live.c) */
int ui_live_theme_dir(char *dir, size_t n);  /* the theme the editor pushed to data/ui/.live/theme, when there is one */
int ui_live_changed(void);                   /* the editor wrote a new version */
void ui_live_write(const UiProvider *p); /* the bindings' values, 10 Hz, to data/ui/.live/state.json */

/* Milliseconds of game shown (etc.c): the clock of the screens' lifetimes and animations. It stands still while the game does (the
   window out of focus, the options menu, a hitch), so no screen is taken for closed and opened again */
uint64_t ui_ticks(void);

/* The backends' present: the list to draw over the picture (NULL: nothing), vp the picture's rectangle in the window (x, y from the top, w, h) */
const UiDrawList *ui_game_frame(int win_w, int win_h, const int vp[4]);

/* Whether a screen of the active theme takes the place of the game's own drawing of it (the patches that hide the originals ask) */
int ui_game_replaces(const char *screen);
/* An adapter shows or hides a screen of the theme by name (a name the theme lacks does nothing: the original draws) */
void ui_game_show(const char *screen, int on);
void ui_game_cut(const char *screen); /* hides a screen at once, without its hide animations */
/* After the theme changes (the option, the editor's live link): loaded again at the next frame */
void ui_game_reload(void);
/* The binding manifest of every adapter, for --dump-ui-bindings and the editor; NULL-terminated text lines in out */
int ui_game_dump_bindings(char *out, int n);
/* --check-ui: loads a theme folder against the real bindings and prints its errors; returns the number of errors */
int ui_game_check(const char *dir, void (*print)(const char *line));
/* The width, in theme units, of a line of UTF-8 in the theme's font f1 at size 12 (an estimate without a theme), for adapters that size a window to its text */
float ui_game_text_width(const char *utf8);
void ui_game_shutdown(void);

#endif
