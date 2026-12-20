/* UI theme adapter: the area name banner in widescreen (theme screen "field_banner"). The game draws the banner on its own 4:3 picture
   (patches/src/field/field_mode/banner.c); a theme carries its bands on over the sides of the 16:9 window, at the heights pushed here. */
#include <SDL3/SDL.h>
#include "ui_game.h"
#include "../include/native_ui.h"

#define SHOW_MS 120 /* the screen outlives its last push by this */

static NativeUiBanner s_b;
static Uint64 s_at;

void native_ui_banner(const NativeUiBanner *b) {
    s_b = *b;
    s_at = SDL_GetTicks();
}

enum { B_DARK_UP, B_DARK_DOWN, B_LIGHT_UP, B_LIGHT_DOWN, B_LINE, B_THIN };

static const UiBindingDef DEFS[] = {
    {"field.banner.dark_up", UI_T_NUM, 0, 21, "The area name banner's wide band, the darkest: its height now over y 87, where it opens from"},
    {"field.banner.dark_down", UI_T_NUM, 0, 10, "Its height under y 87"},
    {"field.banner.light_up", UI_T_NUM, 0, 6, "The lighter band in it: its height over y 87"},
    {"field.banner.light_down", UI_T_NUM, 0, 6, "Its height under y 87"},
    {"field.banner.line", UI_T_NUM, 0, 1, "1: the bright line in the middle (y 86 to 88) is on"},
    {"field.banner.thin", UI_T_NUM, 0, 1, "1: the thin line under the area's name (y 40 to 43, from x 124 to the right edge) is on"},
};

static int get(int id, const int idx[2], UiValue *o) {
    (void)idx;
    o->type = UI_T_NUM;
    switch (id) {
    case B_DARK_UP: o->num = s_b.up[2]; return 1;
    case B_DARK_DOWN: o->num = s_b.down[2]; return 1;
    case B_LIGHT_UP: o->num = s_b.up[1]; return 1;
    case B_LIGHT_DOWN: o->num = s_b.down[1]; return 1;
    case B_LINE: o->num = s_b.up[0] > 0; return 1;
    case B_THIN: o->num = s_b.thin; return 1;
    }
    return 0;
}

static void update(void) {
    ui_game_show("field_banner", s_at != 0 && SDL_GetTicks() - s_at < SHOW_MS);
}

const UiAdapter UI_BANNER = {"banner", DEFS, (int)SDL_arraysize(DEFS), get, update};
