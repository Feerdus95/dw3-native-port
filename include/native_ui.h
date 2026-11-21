/* Native port: what the patched game sources tell the HD interface (platform/ui_game.c, ui_battle.c) and ask it. Plain types only:
   the platform never includes the decomp's headers. Included by native.h. */
#ifndef NATIVE_UI_H
#define NATIVE_UI_H

/* Whether a screen of the active HD theme takes the place of the game's own drawing of it ("battle_hud"...): 1 = skip drawing the original */
int native_ui_hides(const char *screen);
/* A text window of a hidden screen: its text still runs (control codes, paging) but nothing of it is drawn. Called every frame the screen is up;
   the mark lapses on its own a moment after the calls stop */
void native_ui_hide_window(const void *window);
int native_ui_window_hidden(const void *window);
/* The game's text bytes as UTF-8 (names for the theme); stops at the end or a control code */
void native_ui_utf8(const unsigned char *raw, char *out, int cap);

/* The battle HUD (FIGHTSTG_drawHud, every frame it draws) */
typedef struct {
    int hp[2], hp_max[2];       /* [0] the partner's, [1] the enemy's; hp is the eased value on screen */
    int gauge;                  /* the technique gauge, 0..1000 */
    char name[2][32];           /* UTF-8 */
    int slots[2][3];            /* -1 nobody, 0 well, 1 hurt, 2 down, 3 with a status */
    int active[2];              /* the slot in front */
} NativeUiBattle;
void native_ui_battle(const NativeUiBattle *b);

/* A list menu of the battle (command, techniques...), every frame it is up: the rows as the game's own windows hold them */
enum { NUI_MENU_COMMANDS, NUI_MENU_COUNT };
#define NUI_MENU_ROWS 8
typedef struct {
    int count, sel, locked;        /* rows, the one the cursor is on, a pick made */
    char label[NUI_MENU_ROWS][32]; /* UTF-8 */
    int enabled[NUI_MENU_ROWS];    /* 0: greyed out */
} NativeUiMenu;
void native_ui_menu(int menu, const NativeUiMenu *m);

#endif
