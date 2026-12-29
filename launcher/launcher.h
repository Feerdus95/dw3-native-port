/* dw3launcher: a fixed 480x270 picture scaled by whole numbers, like the old first-run screen. It reads the
   disc, edits native.ini and starts the game. It never kills a process. */
#pragma once
#include <SDL3/SDL.h>
#include <stdbool.h>

enum { SCREEN_W = 480, SCREEN_H = 270, LINE_H = 12, ROW_H_PIXELS = 13 };

/* the old first-run screen's palette: every colour on screen comes from here */
enum {
    C_BG = 0x0B1220, C_GLOW = 0x2A4A8A, C_PANEL = 0x1C2A44, C_EDGE = 0x4F6AA0, C_RULE = 0x3A4E78, C_SELECT = 0x2A4A8A,
    C_TEXT = 0xE8ECF4, C_SOFT = 0x8FA3C8, C_DIM = 0x6C7FA6, C_FAINT = 0x4A5A7A, C_GOLD = 0xF5A623, C_GOLD_HI = 0xFFB940,
    C_RED = 0xFF6B6B,
    /* the home scene */
    C_MOON = 0xE8D9A8, C_MOON_DARK = 0xCDBF8F, C_HILL_FAR = 0x22386A, C_HILL_NEAR = 0x142348,
};

#define CREDIT "\xC2\xA9 2026 Feerdus  -  MIT License"
#define GAME_LINE "Digimon World 2003 (Europe), SLES-03936"

/* draw.c */
void draw_init(SDL_Renderer *r);
void fill(int x, int y, int w, int h, Uint32 colour);
void fill_alpha(int x, int y, int w, int h, Uint32 colour, Uint8 alpha);
void outline(int x, int y, int w, int h, Uint32 colour);
void panel(int x, int y, int w, int h);
void background(int w, int h); /* in window pixels */
int text_width(const char *s, int scale);
void text(int x, int y, int scale, Uint32 colour, const char *s); /* with a shadow */
void text_flat(int x, int y, Uint32 colour, const char *s);
void text_right(int right, int y, Uint32 colour, const char *s);
void text_centre(int y, int scale, Uint32 colour, const char *s);
int wrap(int x, int y, int width, Uint32 colour, const char *s); /* returns its line count */
void triangle(int x, int y, int half, int dir, Uint32 colour);   /* dir: -1 left, 1 right */
void art_icon(int x, int y); /* icon.c: the bar's DW3 badge */
void art_flag(int x, int y, int lang); /* 16x10: en, es, fr, de, it */

#include "lang.h"

/* paths.c: the folders, the log, and ini files that keep what they don't touch */
typedef struct { const char *key, *value; bool done; } IniEdit; /* value NULL: the line goes */
void paths_init(void);
void path_in_root(char *out, int size, const char *name);
const char *path_data(void);
bool data_has_file(const char *name);
void native_log(const char *fmt, ...);
bool ini_get(const char *file, const char *key, char *value, int size);
bool ini_write(const char *file, IniEdit *edits, int count);
char *ini_apply(const char *in, IniEdit *edits, int count); /* SDL_free it */
void path_remove_tree(const char *dir); /* DIR with all that it holds */
bool path_move_tree(const char *from, const char *to); /* FROM's files over TO's; what only TO has stays */

/* options.c */
void options_load(void);
void options_reset(void);       /* every option but the randomizer's: its run is another page's business */
void options_reset_rando(void); /* the randomizer's; the seed stays */
bool options_save(void);
void option_step(int option, int dir);
void option_value(int option, const Lang *lang, char *out, int size);
bool option_is_off(int option);
int option_int(int option); /* its value as kept */
bool option_changed(int option); /* not its default */
void option_set(int option, int value); /* within its limits */
bool option_is_switch(int option); /* on or off, nothing else */
int option_unit(int option); /* what a step adds */

/* rando.c: the randomizer's seed and the name of its run's files */
void rando_load(void);
bool rando_edit(IniEdit *edit); /* the seed's line, when it changed */
void rando_saved(void);
void rando_need_seed(void); /* makes one if there is none */
void rando_step(int dir);   /* the seed before, or the next: a new one past the last */
void rando_value(char *out, int size);
const char *rando_card(void); /* the card in saves/ the game plays with, without .mcd: card1, or the run's */
void rando_activate(int id);
int rando_selftest(void);

/* rando_page.c and rando_draw.c: the Randomizer page */
void rando_page_open(void);
void rando_page_draw(void);
bool rando_page_action(int action); /* false: not the page's, Back */
void rando_page_mouse(int x, int y, bool clicked);
void rando_page_release(void);
void rando_page_wheel(int dir);
bool rando_page_fits(const Lang *l);
int rando_page_selftest(void);

/* binds.c: the controls, as the game's own menu sets them */
enum { BIND_COUNT = 16 };
void binds_load(void);
void binds_reset(void);
bool binds_swapped(void);    /* Triangle and Circle hold each other's defaults */
void binds_swap_cancel(void); /* Triangle and Circle trade their keys and pad buttons */
bool binds_save(void);
const char *bind_text(int bit, int slot); /* slots: two keys, the pad's button */
const char *bind_label(int bit);
int bind_slot(void);
void bind_slot_set(int slot);
int bind_capturing(void); /* the button waiting for its key, or -1 */
void bind_capture(int bit);
void bind_clear(int bit);
void bind_event(const SDL_Event *e);
int binds_selftest(void);

/* game.c: other programs. None is ever stopped from here. */
bool game_start(void);
void sprites_export(void);
bool game_running(void);
bool game_x64(void); /* dw2003.exe is the 64-bit build: the renderer and Direct3D 12's extras are offered */
bool game_ended(int *code); /* once, when it ends */
bool process_open(const char *const *args, const char *cwd); /* started and left alone */
void studio_open(void);        /* dw3uiedit.exe next to the launcher, or a note that it is not there */
int process_wait(const char *const *args, const char *cwd);  /* hidden, to its end: its exit code, or -1 */
/* The game's own battle sounds as WAV files in data/sounds, for the model viewer (dw2003 --render-sounds): rendered once, after the
   disc is read, and again if the folder is gone. sounds_render blocks (a few seconds); sounds_prepare does it in a thread when missing */
void sounds_render(void);
void sounds_prepare(void);

/* net.c: HTTPS, blocking */
typedef bool (*NetSink)(const void *data, int size, void *ctx); /* false stops */
bool net_get(const char *url, NetSink sink, void *ctx, SDL_AtomicInt *percent);
char *net_text(const char *url); /* SDL_free it; NULL if it failed */
bool net_redirect(const char *url, char *out, int size); /* where a redirect points, without following it */

/* tools.c: the model viewer (0) and the field editor (1) */
void tool_activate(int tool);
void tool_value(int tool, char *out, int size);
void tools_check(void);        /* blocking: which of those the launcher installed have a newer release */
int tool_update_index(void);   /* the tool with an update on offer, or being updated, or -1 */
bool tool_update_has(int tool);   /* its Update button is there to press */
const char *tool_update_tag(int tool);
bool tool_update_focus(int tool); /* ...and the focus is on it */
void tool_update_activate(int tool);
void tool_update_fake(const char *tag);
bool tool_update_now(int tool); /* --tool-update: blocking, for the tests */
bool tools_busy(void);
bool sha256_is(const char *path, const char *want); /* the file there and its SHA-256 that one (tools_install.c) */
bool dll_valid(signed char *state, const char *path, const char *want);
void fsr_dll_activate(void);                     /* download FSR 3.1's two DLLs (fsr_dll.c) */
void fsr_dll_value(char *out, int size);
bool fsr_dll_busy(void);
bool fsr_dll_have(void);                         /* both are next to the game: FSR 3.1 can be chosen */
void fsr_dll_poll(void);
void fsr_dll_shutdown(void);
void ds_dll_activate(void);                      /* download DirectStorage's two DLLs (ds_dll.c) */
void ds_dll_value(char *out, int size);
bool ds_dll_busy(void);
bool ds_dll_have(void);
void ds_dll_poll(void);
void ds_dll_shutdown(void);
void dlss_dll_activate(void);                    /* download DLSS's four DLLs (dlss_dll.c) */
void dlss_dll_value(char *out, int size);
bool dlss_dll_busy(void);
bool dlss_dll_have(void);                        /* all four are next to the game: DLSS can be chosen */
void dlss_dll_poll(void);
void dlss_dll_shutdown(void);
void wg_activate(void);                          /* make the Digital Card Battle attacks from the player's disc of it (wg_install.c) */
void wg_value(char *out, int size);
bool wg_have(void);
bool wg_have_of(int k);                          /* 0 WarGreymon's files, 1 Phoenixmon's... (native_dcb.h's rows) */
bool wg_busy(void);
bool wg_install_now(const char *image);          /* --wg-install */
void wg_poll(void);
void wg_shutdown(void);
void tools_poll(void);
void tools_shutdown(void);
int tools_selftest(void);

/* self_update.c: the port's own update, when asked */
void port_update_activate(void);
void port_update_poll(void);
void port_update_shutdown(void);
void port_cleanup(void); /* the .old programs of the last update */
bool port_updating(void);

/* release.c: is there a newer port on GitHub? */
void release_start(bool manual);
void release_fake(const char *tag);
bool release_newer(const char *tag, const char *own); /* both exactly v1.2.3, and tag above own */
const char *release_tag(void); /* the newer version, or NULL */
bool release_busy(void);
void release_url(char *out, int size);
void release_zip_url(char *out, int size); /* the zip of that version */
int release_finished_manual(void); /* once after a manual check: a string to show, or -1 */
int release_selftest(void);

/* screens.c: what's on screen */
enum { TAB_COUNT = 9 };
enum { R_ACTION, R_OPTION, R_LANGUAGE, R_HEADING, R_BIND, R_END };
enum { SC_HOME, SC_SETTINGS, SC_TOOLS, SC_SAVES, SC_RANDO, SC_COUNT };
enum { ST_READY, ST_NO_GAME, ST_ERROR };
typedef struct { Uint8 kind; short id; } Row; /* action: its name's string; the description is the next one */
typedef struct {
    SDL_Window *window;
    int lang, state, screen, tab, error;
    int sel[SC_COUNT];
    int scroll; /* the first row in sight of a list too long for its panel */
    bool quit;
    const char *note; /* shown instead of the description until the next move */
    bool playtab; /* Home: the Play row stands for the bar's Play, not the button */
    bool tabfocus; /* Settings: the focus is on the tabs, Left/Right switch them */
    int btn; /* on a tool's row with an update: 1 when its Update button has the focus */
} App;
extern App g_app;
#define L (LANG_TABLE[g_app.lang])
const Row *rows(void);
int row_count(const Row *r);
int list_rows(const Row *r); /* those drawn in the list: all but the language */
int list_inset(void);       /* the width the scroll bar takes from the rows' right edge, 0 without one */
int list_in_sight(void);    /* the rows a settings list shows at once */
bool home_on_bar(void);    /* Home: the focus is on the bar (Play tab, Settings, Saves, Tools, Randomizer, language) */
int list_first(void);       /* the first in sight, with the selected one kept in sight */
int bind_column(int slot);  /* where a binding's slot starts on screen */
SDL_Rect list_rect(void);
SDL_Rect tab_rect(int tab);
SDL_Rect update_button(int tool); /* a tool row's Update button: x and width */
int row_tool(const Row *r);       /* the tool a row opens, or -1 */
bool first_run_screen(void);
void screens_draw(void);

/* input.c: what's done with it */
enum { A_NONE, A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_PREV, A_NEXT, A_CLEAR };
void screens_action(int action);
void screens_tab(int tab);
void activate(int id); /* a button's id (S_*) pressed */
void go_home(void);
void screens_mouse(int x, int y, bool clicked); /* mouse.c */
bool scroll_mouse(int x, int y, bool clicked); /* scroll.c: true while the scroll bar holds the pointer */
int scrollbar_state(void);   /* 0 at rest, 1 pointer over the bar, 2 held */
void screens_mouse_release(void);
void screens_wheel(int dir); /* the wheel: -1 up, 1 down */
bool screens_tick(void); /* true while something's going on in the background */
void screens_shutdown(void);
void language_set(int lang);

/* picker.c: the language list, top right */
enum { PICKER_NONE = -2, PICKER_BUTTON = -1 }; /* or the list's row */
void picker_draw(int lang, bool focused);
bool picker_is_open(void);
void picker_set_open(bool open);
int picker_hit(int x, int y);
void picker_hover(int row);

/* team.c: the party in the save on the memory card (rando_card), read only */
typedef struct { int partner[3], level[3], count, hours, minutes; char when[20]; } Team;
const Team *team_get(void); /* NULL without a save that has a team; read again when the card changes */
const char *team_name(int partner);
Uint32 team_colour(int partner);

/* card.c: a memory card image, read only: this game's file, its slots, and whether each one's extra Digimon belong to its save */
enum { SAVE_SLOTS = 3, CARD_SIZE = 131072 };
enum { SL_EMPTY, SL_OK, SL_DAMAGED };
enum { F_NONE, F_READY, F_STALE, F_NEWER, F_BAD };
typedef struct { int state, forms, count, hours, minutes, side; } SlotInfo; /* side: the side file's state for the slot (F_*) */
typedef struct { SlotInfo slot[SAVE_SLOTS]; } Card;
/* the card files the save screen's pages are (native_cardname.h): 0..4 slot 1's, 5..9 slot 2's */
enum { CARD_COUNT = 10 };
void card_file(int at, char *name, int size); /* without .mcd */
int card_newest(const char *dir);             /* the one written last, 0 when there is none */
/* false when it isn't a card with this game's save in it; SIDE is its side file (card1.dw3x), NULL when there's none */
bool card_parse(const Uint8 *d, size_t size, const Uint8 *side, size_t side_size, Card *c);
void card_make(Uint8 *d);                              /* for the checks: a card with a save in its second slot */
void card_side_make(const Uint8 *d, Uint8 *out, size_t *size, int n); /* ...and a side file with N forms for it */
int card_selftest(void);

/* saves.c: the memory card as a page: what its slots hold, export, import and the copies kept */
void saves_open(void);       /* the page is entered, on the card written last: it is read again */
void saves_turn(int dir);    /* the next or previous card */
int saves_at(void);          /* the card shown: 0..CARD_COUNT-1 */
const Card *saves_card(void); /* what it holds, read again when it changes; NULL without a card of the game's */
void saves_draw(void);
void saves_activate(int id); /* S_EXPORT, S_IMPORT, S_UNDO or S_SV_FOLDER */
void saves_poll(void);       /* the main thread hears a dialog's answer */
bool saves_busy(void);
bool saves_fits(const Lang *l, int width); /* --check: the longest slot line is within WIDTH */
int saves_selftest(void);

/* home.c: the home screen once the disc is read, and the bar on top of the others */
void home_draw(void);
void bar_draw(int page, int selected); /* page and selected: S_PLAY, S_SETTINGS, S_SAVES, S_TOOLS or S_RANDO */
int bar_hit(int x, int y);             /* the page under the mouse, or -1 */
int home_hit(int x, int y); /* the row under the mouse, or -1 */
bool home_fits(const Lang *l);

/* first_run.c: the screen that asks for the disc, and the reading */
void first_run_draw(void);
void first_run_browse(void);
void disc_ask(void (*then)(const char *path)); /* the dialog for the disc; `then` hears the answer, "" if none */
int first_run_error(int extract_result);       /* the string for extract.c's error */
void first_run_image(const char *path);
void first_run_poll(void);
void first_run_stop(void);
void first_run_wait(void);
bool first_run_reading(void);
bool first_run_hit(int x, int y);
bool first_run_button_hit(int x, int y);

/* check.c */
int strings_check(void); /* every string of every language fits, and the self-tests: returns the failures */
