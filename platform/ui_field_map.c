/* UI theme adapter: the map screen (screen "field_map", docs/ui-field-menu.md). STSTATUS_drawMapScreen (patches/src/menus/field_menu/map_screen.c)
   pushes the values every frame it would draw; the screen shows while they keep coming. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_game.h"
#include "../include/native_ui.h"
#include "../include/native_ui_map.h"

#define MAP_MS 120

static NativeUiMap s_m;
static Uint64 s_at;
static char s_back[96], s_travel[48], s_switch[64];

#define ICON_CROSS "\xEE\x80\x9B"  /* U+E01B + 0: the game's button glyphs, drawn as the prompts the player chose */
#define ICON_SQUARE "\xEE\x80\xB2"
#define ICON_TRIANGLE "\xEE\x80\xB4"

void native_ui_map_name(NativeUiMap *m, const unsigned char *raw) {
    const unsigned char *p = raw;

    m->name[0][0] = m->name[1][0] = 0;
    m->lines = 1;
    if (raw == NULL) return;
    native_ui_utf8(raw, m->name[0], sizeof m->name[0]);
    while (*p != 0 && !(p[0] == 2 && p[1] == 1)) p += (*p == 1 || *p == 2) ? 2 : 1;
    if (p[0] == 2 && p[1] == 1) {
        native_ui_utf8(p + 2, m->name[1], sizeof m->name[1]);
        m->lines = m->name[1][0] ? 2 : 1;
    }
}

void native_ui_map(const NativeUiMap *m) {
    const char *icon;

    s_m = *m;
    s_at = SDL_GetTicks();
    /* from the Digilog: the game's own hint up to its button, then the port's label (every language's separator kept) */
    SDL_strlcpy(s_back, m->hint_back, sizeof s_back);
    if (m->digilog && m->back_label[0]) {
        if ((icon = strstr(m->hint_back, ICON_TRIANGLE)) != NULL) {
            size_t n = (size_t)(icon - m->hint_back) + 3;

            while (m->hint_back[n] == ' ' || m->hint_back[n] == ':') n++;
            SDL_snprintf(s_back, sizeof s_back, "%.*s%s", (int)n, m->hint_back, m->back_label);
        } else SDL_strlcpy(s_back, m->back_label, sizeof s_back);
    }
    SDL_snprintf(s_travel, sizeof s_travel, ICON_CROSS " %s", m->travel_label);
    s_switch[0] = 0;
    if (m->can_switch) SDL_snprintf(s_switch, sizeof s_switch, ICON_SQUARE " %s", m->switch_label);
}

/* the bindings; the order is the enum's */
enum { M_HALF, M_SCROLL_X, M_SCROLL_Y, M_HOVERING, M_POINTER, M_POINTER_X, M_POINTER_Y, M_CURSOR_X, M_CURSOR_Y, M_FRAME, M_HOME, M_HOME_X, M_HOME_Y, M_HOME_LEFT, M_HOME_FRAME,
       M_SPOT, M_SPOT_X, M_SPOT_Y, M_SPOT_SPRITE, M_TOWN, M_TOWN_ON, M_TOWN_X, M_TOWN_Y, M_BOTTOM, M_LINES, M_NAME1, M_NAME2, M_TRAVEL, M_ASKING, M_CHOICE,
       M_CAN_SWITCH, M_DIGILOG, M_HINT_BACK, M_HINT_TRAVEL, M_HINT_SWITCH, M_QUESTION, M_YES, M_NO };

static const UiBindingDef DEFS[] = {
    {"field.map.half", UI_T_NUM, 0, 1, "The map shown: 0 Asuka's, 1 Amaterasu's"},
    {"field.map.scroll_x", UI_T_NUM, -72, 0, "The map picture's scroll, as the game's (disc:status/map goes at this x)"},
    {"field.map.scroll_y", UI_T_NUM, -96, 0, "The map picture's scroll (disc:status/map goes at this y)"},
    {"field.map.hovering", UI_T_NUM, 0, 1, "1: the cursor is on an area"},
    {"field.map.pointer", UI_T_NUM, 0, 1, "1: the free cursor is shown (not over an area)"},
    {"field.map.pointer_x", UI_T_NUM, 0, 320, "The free cursor's x, game screen coordinates (disc:status/pointer goes 2 left of it)"},
    {"field.map.pointer_y", UI_T_NUM, 0, 240, "The free cursor's y, the map's top 16 pixels included"},
    {"field.map.cursor_x", UI_T_NUM, -200, 520, "Over an area: its centre's x (disc:status/cursor goes 19 left of it)"},
    {"field.map.cursor_y", UI_T_NUM, -200, 520, "Over an area: its centre's y (disc:status/cursor goes 15 above it)"},
    {"field.map.frame", UI_T_NUM, 0, 2, "The cursor's frame now: the game plays 0, 1, 2, 1"},
    {"field.map.home", UI_T_NUM, 0, 1, "1: the \"you are here\" mark is on this map"},
    {"field.map.home_x", UI_T_NUM, -200, 520, "The mark's x (disc:status/home goes 3 right of it, home_left 33 left)"},
    {"field.map.home_y", UI_T_NUM, -200, 520, "The mark's y (the picture goes 39 above it)"},
    {"field.map.home_left", UI_T_NUM, 0, 1, "1: it faces left, the cursor being left of it"},
    {"field.map.home_frame", UI_T_NUM, 0, 2, "The mark's frame now, 0..2"},
    {"field.map.spot", UI_T_LIST, 0, NUI_MAP_SPOTS, "The areas drawn: the visited ones, and the Digilog goal's while it blinks on"},
    {"field.map.spot[].x", UI_T_NUM, -200, 520, "Where its hexagon goes (disc:status/spots)"},
    {"field.map.spot[].y", UI_T_NUM, -200, 520, "Where its hexagon goes"},
    {"field.map.spot[].sprite", UI_T_NUM, 1, 38, "Its hexagon's cell in disc:status/spots; 38, the Sewers, is the port's own: disc:status/spot/38"},
    {"field.map.town", UI_T_LIST, 0, NUI_MAP_TOWNS, "The towns, by id - 1 (disc:status/town/N)"},
    {"field.map.town[].on", UI_T_NUM, 0, 1, "1: the town is on the map now"},
    {"field.map.town[].x", UI_T_NUM, -200, 520, "Where it goes"},
    {"field.map.town[].y", UI_T_NUM, -200, 520, "Where it goes"},
    {"field.map.bottom", UI_T_NUM, 0, 1, "1: the area's banner goes at the bottom, the cursor being in the upper half"},
    {"field.map.lines", UI_T_NUM, 0, 2, "The area's name in 1 or 2 lines; 0 no area under the cursor"},
    {"field.map.name1", UI_T_STR, 0, 0, "The area's name, first line"},
    {"field.map.name2", UI_T_STR, 0, 0, "Its second line, empty when it has one"},
    {"field.map.travel", UI_T_NUM, 0, 1, "1: X travels to the area (fast travel is on and the player can walk out from here)"},
    {"field.map.asking", UI_T_NUM, 0, 1, "1: fast travel's question is up"},
    {"field.map.choice", UI_T_NUM, 0, 1, "The answer the cursor is on: 0 yes, 1 no"},
    {"field.map.can_switch", UI_T_NUM, 0, 1, "1: square shows the other server's map"},
    {"field.map.digilog", UI_T_NUM, 0, 1, "1: the map was opened from the Digilog's goal"},
    {"field.map.hint_back", UI_T_STR, 0, 0, "The top strip's left hint: the game's \"Button: Back to Menu\", or back to the Digilog"},
    {"field.map.hint_travel", UI_T_STR, 0, 0, "The cross button and \"Travel\""},
    {"field.map.hint_switch", UI_T_STR, 0, 0, "The square button and the other server's name; empty when it can't be shown"},
    {"field.map.question", UI_T_STR, 0, 0, "Fast travel's question"},
    {"field.map.yes", UI_T_STR, 0, 0, "The game's yes"},
    {"field.map.no", UI_T_STR, 0, 0, "The game's no"},
};

static int get(int id, const int idx[2], UiValue *o) {
    int i = SDL_clamp(idx[0], 0, NUI_MAP_SPOTS - 1), t = SDL_clamp(idx[0], 0, NUI_MAP_TOWNS - 1);

    o->type = UI_T_NUM;
    switch (id) {
    case M_HALF: o->num = s_m.half; break;
    case M_SCROLL_X: o->num = s_m.scroll_x; break;
    case M_SCROLL_Y: o->num = s_m.scroll_y; break;
    case M_HOVERING: o->num = s_m.hovering; break;
    case M_POINTER: o->num = !s_m.hovering; break;
    case M_POINTER_X: o->num = s_m.pointer_x; break;
    case M_POINTER_Y: o->num = s_m.pointer_y; break;
    case M_CURSOR_X: o->num = s_m.cursor_x; break;
    case M_CURSOR_Y: o->num = s_m.cursor_y; break;
    case M_FRAME: o->num = s_m.frame; break;
    case M_HOME: o->num = s_m.home_on; break;
    case M_HOME_X: o->num = s_m.home_x; break;
    case M_HOME_Y: o->num = s_m.home_y; break;
    case M_HOME_LEFT: o->num = s_m.home_left; break;
    case M_HOME_FRAME: o->num = s_m.home_frame; break;
    case M_SPOT: o->num = s_m.nspots; break;
    case M_SPOT_X: o->num = s_m.spot[i].x; break;
    case M_SPOT_Y: o->num = s_m.spot[i].y; break;
    case M_SPOT_SPRITE: o->num = s_m.spot[i].sprite; break;
    case M_TOWN: o->num = NUI_MAP_TOWNS; break;
    case M_TOWN_ON: o->num = s_m.town_on[t]; break;
    case M_TOWN_X: o->num = s_m.town_x[t]; break;
    case M_TOWN_Y: o->num = s_m.town_y[t]; break;
    case M_BOTTOM: o->num = s_m.bottom; break;
    case M_LINES: o->num = s_m.hovering ? s_m.lines : 0; break;
    case M_NAME1: o->type = UI_T_STR, o->str = s_m.name[0]; break;
    case M_NAME2: o->type = UI_T_STR, o->str = s_m.name[1]; break;
    case M_TRAVEL: o->num = s_m.travel; break;
    case M_ASKING: o->num = s_m.asking; break;
    case M_CHOICE: o->num = s_m.choice; break;
    case M_CAN_SWITCH: o->num = s_m.can_switch; break;
    case M_DIGILOG: o->num = s_m.digilog; break;
    case M_HINT_BACK: o->type = UI_T_STR, o->str = s_back; break;
    case M_HINT_TRAVEL: o->type = UI_T_STR, o->str = s_travel; break;
    case M_HINT_SWITCH: o->type = UI_T_STR, o->str = s_switch; break;
    case M_QUESTION: o->type = UI_T_STR, o->str = s_m.question; break;
    case M_YES: o->type = UI_T_STR, o->str = s_m.yes; break;
    case M_NO: o->type = UI_T_STR, o->str = s_m.no; break;
    default: return 0;
    }
    return 1;
}

static void update(void) {
    ui_game_show("field_map", SDL_GetTicks() - s_at < MAP_MS && !s_m.leaving);
}

const UiAdapter UI_FIELD_MAP = {"field_map", DEFS, (int)SDL_arraysize(DEFS), get, update};
