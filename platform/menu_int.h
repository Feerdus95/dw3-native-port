/* The options menu, between menu.c (its rows and values) and menu_view.c (the drawing) */
#ifndef MENU_INT_H
#define MENU_INT_H

#include <SDL3/SDL.h>
#include "../launcher/lang.h"

enum { E_CAT, E_HEAD, E_ITEM };
/* a row's id: an option's O_, or one of the game's alone; their names and descriptions from S_G_SUBPIXEL on, in pairs */
enum { G_SUBPIXEL = O_COUNT, G_DEPTH, G_PRESET, G_CONTROLS, G_QUIT_GAME, G_FAST_FORWARD };
enum { MENU_CATS = 9, MENU_LINES = 32 };

typedef struct { int head, id; } MenuLine; /* head: id is the heading's string */

const Lang *menu_lang(void);
int menu_lines(int cat, MenuLine *out); /* out: MENU_LINES */
int menu_cat_name(int cat);
int menu_category(void);
int menu_selected(void); /* the row under the cursor */
const char *menu_name(int item);
const char *menu_desc(int item);
void menu_value(int item, char *out, size_t size);
int menu_has_default(int item);
void menu_default_value(int item, char *out, size_t size);
int menu_changed(int item);
int menu_selftest(void);
void menu_show(int cat, int row);

#endif
