/* Native port: what the patched map screen (patches/src/menus/field_menu/map_screen.c) tells the interface theme (platform/ui_field_map.c,
   screen "field_map") and the texts it needs. Plain types only. Included by native.h. */
#ifndef NATIVE_UI_MAP_H
#define NATIVE_UI_MAP_H

#define NUI_MAP_SPOTS 47 /* the areas, 1..46, and the port's Sewers */
#define NUI_MAP_TOWNS 22 /* the towns, 1..22 */

/* Every frame the map screen is up. Positions are the game's own screen coordinates (320x240, the map's top 16 pixels
   included), as the sprites are drawn; the scroll is the map picture's */
typedef struct {
    int half;                      /* the map shown: 0 Asuka's, 1 Amaterasu's */
    int scroll_x, scroll_y;        /* the map's scroll (0 or less) */
    int hovering;                  /* the cursor is on an area */
    int pointer_x, pointer_y;      /* the free cursor's place */
    int cursor_x, cursor_y;        /* on an area: its centre */
    int frame;                     /* 0..2, the cursor's sprite now (the game plays 0, 1, 2, 1) */
    int home_on, home_x, home_y;   /* the "you are here" mark, only on the map of the half the player is in */
    int home_left, home_frame;     /* it faces left (the cursor is left of it); its frame 0..2 */
    int nspots;                    /* the areas drawn (visited ones, and the objective's while it blinks on) */
    struct {
        int x, y, sprite;          /* where, and the sprite's id (STSTATUS_spots[i].sprite) */
    } spot[NUI_MAP_SPOTS];
    int town_on[NUI_MAP_TOWNS];    /* the towns drawn, by id - 1, and where */
    int town_x[NUI_MAP_TOWNS], town_y[NUI_MAP_TOWNS];
    int bottom;                    /* the area's banner is at the bottom, not the top */
    int lines;                     /* its text's lines, 1 or 2 */
    char name[2][40];              /* UTF-8 */
    int travel;                    /* X would ask to travel to the area (fast travel is on and the player can walk out) */
    int asking, choice;            /* fast travel's question is up; the answer the cursor is on, 0 yes 1 no */
    int can_switch;                /* square shows the other server's map */
    int digilog;                   /* opened from the Digilog's goal */
    int leaving;                   /* the screen fades out for the field: the theme steps aside */
    char hint_back[64];            /* the game's own "Button: Back to Menu" */
    char back_label[32];           /* "Back to Digilog", the port's own */
    char travel_label[32];         /* "Travel" */
    char switch_label[40];         /* "Amaterasu Server" or "Asuka Server": the half square goes to */
    char question[48], yes[16], no[16];
} NativeUiMap;
void native_ui_map(const NativeUiMap *m);
/* Fills the area's name (name, lines) from the map's text, whose lines are split by control code 02 01 */
void native_ui_map_name(NativeUiMap *m, const unsigned char *raw);

#endif
