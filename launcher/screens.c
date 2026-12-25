/* The menus: one list of rows per screen, a description box under it. */
#include "launcher.h"

enum { DESC_Y = 176, DESC_H = 58, HINT_Y = 240, BOTTOM_Y = 256, ROW_H = ROW_H_PIXELS, PAD = 16, SETTINGS_H = 124, ROWS_IN_SIGHT = (SETTINGS_H - 4) / ROW_H };

/* the language row is last, and drawn as the list top right: up from the first row reaches it */
#define ACT(s) {R_ACTION, s}
#define OPT(o) {R_OPTION, o}
#define BIND(b) {R_BIND, b}
static const Row HOME[] = {ACT(S_PLAY), ACT(S_SETTINGS), ACT(S_SAVES), ACT(S_TOOLS), ACT(S_RANDO), ACT(S_QUIT), {R_LANGUAGE}, {R_END}};
static const Row HOME_NEWS[] = {ACT(S_PLAY), ACT(S_SETTINGS), ACT(S_SAVES), ACT(S_TOOLS), ACT(S_RANDO), ACT(S_RELEASE), ACT(S_QUIT), {R_LANGUAGE}, {R_END}};
static const Row SAVES[] = {ACT(S_EXPORT), ACT(S_IMPORT), ACT(S_UNDO), ACT(S_SV_FOLDER), ACT(S_BACK), {R_END}};
static const Row FIRST_RUN[] = {ACT(S_BROWSE), {R_LANGUAGE}, {R_END}};
static const Row TOOLS[] = {ACT(S_VIEWER), ACT(S_EDITOR), ACT(S_STUDIO), ACT(S_FOLDER), ACT(S_LOG), ACT(S_CHECK), ACT(S_FSR_DLL), ACT(S_DS_DLL), ACT(S_DLSS_DLL), ACT(S_CREDITS), ACT(S_BACK), {R_END}};
/* the Input tab's buttons in the order of the game's Controls page */
static const Row TABS[TAB_COUNT][48] = {
    {OPT(O_FPS), OPT(O_DISPLAY_FPS), OPT(O_VRR), OPT(O_RENDERER), OPT(O_FULLSCREEN), OPT(O_WINDOW), OPT(O_INTEGER), OPT(O_WIDESCREEN), OPT(O_VSYNC), OPT(O_MOVIES), OPT(O_INACTIVE), ACT(S_RESET), ACT(S_BACK), {R_END}},
    {OPT(O_RESOLUTION), OPT(O_PERSPECTIVE), OPT(O_SMOOTH_3D), OPT(O_TRUE_COLOR), OPT(O_DITHER), OPT(O_SOFT_SHADOWS), OPT(O_BATTLE_SHADOWS), OPT(O_BATTLE_SKY), OPT(O_BATTLE_FORM_NAME), OPT(O_SMAA), OPT(O_FSR), OPT(O_UP_MODE), OPT(O_SHARPEN), OPT(O_BRIGHTNESS), OPT(O_GAMMA), OPT(O_SATURATION), OPT(O_SCANLINES), OPT(O_UI_THEME), OPT(O_DV_INDICATOR), ACT(S_RESET), ACT(S_BACK), {R_END}},
    {OPT(O_ICONS), OPT(O_RUMBLE), OPT(O_DEADZONE), OPT(O_FF_MENUS), OPT(O_SKIP_START), OPT(O_SKIP_SCENES), OPT(O_GAME_LANG), OPT(O_MENU_WRAP), OPT(O_BATTLE_CURSOR), ACT(S_SWAP), {R_HEADING, S_BUTTONS},
     BIND(14), BIND(13), BIND(15), BIND(12), BIND(10), BIND(11), BIND(8), BIND(9), BIND(1), BIND(2), BIND(3), BIND(0), BIND(4), BIND(6), BIND(7), BIND(5),
     ACT(S_RESET), ACT(S_BACK), {R_END}},
    {OPT(O_FAST_TEXT), OPT(O_FAST_TRAVEL), OPT(O_OBJECTIVE), OPT(O_JOURNAL), OPT(O_MINIMAP), OPT(O_ENCOUNTER_SENSOR), OPT(O_CARDMON_ZONE), OPT(O_AUCTION_ALERT), OPT(O_PACKS), OPT(O_CARD_RARITIES), OPT(O_CARD_SHINE), OPT(O_BOOSTERS_ANYWHERE), OPT(O_SELL_CARDS), OPT(O_TAMER_LEVEL), OPT(O_FULL_EXP_SHARE), OPT(O_DV_EXP_SHARE), OPT(O_BLAST_PER_TURN), OPT(O_BLAST_MANUAL), OPT(O_SCAN_ENEMY), OPT(O_TECH_POWER), OPT(O_TURN_ORDER), OPT(O_BATTLE_QUICK), OPT(O_TECH_VISUALS), OPT(O_SOBER_DISK), OPT(O_HEAL_LEVELUP), OPT(O_SAVE_ANYWHERE), OPT(O_FIX_EQUIP), OPT(O_FIX_BUGS), OPT(O_STEAL_PITY), OPT(O_FISHING_PRECISE), OPT(O_CUSTOM_EFFECTS), OPT(O_EFFECT_RECIPES), OPT(O_CUSTOM_SOUNDS), OPT(O_CUSTOM_SCRIPTS), ACT(S_RESET), ACT(S_BACK), {R_END}},
    {{R_HEADING, S_PLAYABLE}, OPT(O_BLADEGARURUMON), OPT(O_AGUNIMON), OPT(O_ANCIENTGREYMON), ACT(S_WG), OPT(O_WARGREYMON), OPT(O_FIELD_MODEL3D), OPT(O_CUSTOM_DIGIMONS), OPT(O_CUSTOM_AGUMON), OPT(O_CUSTOM_VEEMON), OPT(O_FIELD_NPC3D), ACT(S_RESET), ACT(S_BACK), {R_END}},
    {OPT(O_ENCOUNTER_RATE), OPT(O_ALWAYS_DROP), OPT(O_GYM_ALWAYS), OPT(O_DV_UNCAPPED), OPT(O_EXP_RATE), OPT(O_BIT_RATE), OPT(O_PROXY_PERCENT), OPT(O_CARD_AUTO_WIN), OPT(O_CARD_RANDOM_HANDS), OPT(O_CARD_FAIR_DRAW), ACT(S_RESET), ACT(S_BACK), {R_END}},
};
static const short TAB_NAME[TAB_COUNT] = {S_DISPLAY, S_GRAPHICS, S_INPUT, S_MODS, S_DIGIMON, S_DIFFICULTY};
const Lang *const LANG_TABLE[LANGS] = {&LANG_EN, &LANG_ES, &LANG_FR, &LANG_DE, &LANG_IT};

const char *const LANG_CODES[LANGS] = {"en", "es", "fr", "de", "it"};
App g_app;

#define s_lang g_app.lang
#define s_state g_app.state
#define s_screen g_app.screen
#define s_tab g_app.tab
#define s_sel g_app.sel
#define s_note g_app.note

bool first_run_screen(void) { return s_screen == SC_HOME && s_state != ST_READY; }

int row_tool(const Row *r)
{
    return r->kind != R_ACTION ? -1 : r->id == S_VIEWER ? 0 : r->id == S_EDITOR ? 1 : -1;
}

static void update_label(int tool, char *out, int size)
{
    SDL_snprintf(out, size, "%s %s", L->s[S_T_UPDATE], tool_update_tag(tool));
}

SDL_Rect update_button(int tool)
{
    char label[64];
    const SDL_Rect a = list_rect();
    update_label(tool, label, sizeof label);
    const int w = text_width(label, 1) + 12;
    return (SDL_Rect){a.x + a.w - 6 - w, 0, w, ROW_H - 2};
}

/* The options of the 3D models a player makes for data/custom (none is shipped): shown with the file that makes them do something */
static bool model_missing(int option)
{
    static int npc = -1; /* not looked for yet; then whether any is there */
    if (option == O_FIELD_NPC3D) {
        for (int fid = npc < 0 ? 8180 : 8227; fid <= 8226 && npc <= 0; fid++) {
            char name[32];
            SDL_snprintf(name, sizeof name, "custom/%d.bin", fid);
            npc = data_has_file(name);
        }
        return !npc;
    }
    if (option == O_WARGREYMON) {
        return !wg_have();
    }
    const bool agumon = data_has_file("custom/0499.bin"), veemon = data_has_file("custom/0526.bin");
    return (option == O_FIELD_MODEL3D && !data_has_file("custom/0499-field.bin")) || (option == O_CUSTOM_DIGIMONS && !agumon && !veemon) ||
           (option == O_CUSTOM_AGUMON && !agumon) || (option == O_CUSTOM_VEEMON && !veemon);
}

/* The 32-bit game has OpenGL alone: no renderer to pick, nor Direct3D 12's upscalers and DirectStorage.
   Upscaler mode shows only with FSR 3.1 or DLSS picked, the two it sets */
static const Row *for_this_game(const Row *r)
{
    static Row out[48];
    const bool x64 = game_x64();
    int n = 0;
    for (; r->kind != R_END; r++) {
        const bool opt = r->kind == R_OPTION, act = r->kind == R_ACTION;
        if ((opt && model_missing(r->id)) || (opt && r->id == O_UP_MODE && (!x64 || option_int(O_FSR) < 2)) ||
            (!x64 && ((opt && r->id == O_RENDERER) || (act && (r->id == S_FSR_DLL || r->id == S_DS_DLL || r->id == S_DLSS_DLL))))) {
            continue;
        }
        out[n++] = *r;
    }
    out[n] = (Row){R_END, 0};
    return out;
}

const Row *rows(void)
{
    if (s_screen == SC_SETTINGS) {
        return for_this_game(TABS[s_tab]);
    }
    if (s_screen == SC_TOOLS) {
        return for_this_game(TOOLS);
    }
    if (s_screen == SC_SAVES) {
        return SAVES;
    }
    return s_state != ST_READY ? FIRST_RUN : release_tag() ? HOME_NEWS : HOME;
}

int row_count(const Row *r)
{
    int n = 0;
    while (r[n].kind != R_END) {
        n++;
    }
    return n;
}

int list_rows(const Row *r) /* those drawn in the list: all but the language */
{
    const int n = row_count(r);
    return n && r[n - 1].kind == R_LANGUAGE ? n - 1 : n;
}

SDL_Rect list_rect(void)
{
    if (s_screen == SC_SETTINGS) {
        return (SDL_Rect){PAD, 48, SCREEN_W - 2 * PAD, SETTINGS_H};
    }
    return (SDL_Rect){PAD, s_screen == SC_SAVES ? 86 : 54, s_screen == SC_HOME ? 178 : SCREEN_W - 2 * PAD, list_rows(rows()) * ROW_H + 8};
}

int list_in_sight(void) { return ROWS_IN_SIGHT; }

int list_inset(void) { return s_screen == SC_SETTINGS && list_rows(rows()) > ROWS_IN_SIGHT ? 6 : 0; }

int list_first(void)
{
    const int n = list_rows(rows()), sel = s_sel[s_screen];
    if (sel < n && sel < g_app.scroll) {
        g_app.scroll = sel;
    } else if (sel < n && sel >= g_app.scroll + ROWS_IN_SIGHT) {
        g_app.scroll = sel - ROWS_IN_SIGHT + 1;
    }
    g_app.scroll = SDL_clamp(g_app.scroll, 0, SDL_max(n - ROWS_IN_SIGHT, 0));
    return g_app.scroll;
}

int bind_column(int slot)
{
    static const short COLUMN[3] = {130, 230, 330};
    return list_rect().x + COLUMN[slot];
}

static void draw_bind(const Row *row, int y, bool sel)
{
    text(list_rect().x + 13, y, 1, sel ? C_GOLD : C_TEXT, bind_label(row->id));
    for (int slot = 0; slot < 3; slot++) {
        const int x = bind_column(slot);
        const bool here = sel && slot == bind_slot();
        const char *s = bind_text(row->id, slot);
        if (here) {
            fill(x - 3, y + 1, slot < 2 ? 96 : 104, ROW_H - 2, C_PANEL);
            if (bind_capturing() >= 0) {
                s = SDL_GetTicks() / 267 & 1 ? "..." : "";
            }
        }
        text(x, y, 1, here ? C_GOLD : s[0] == '-' ? C_SOFT : C_TEXT, s);
    }
}

static void draw_heading(const Row *row, int y)
{
    const SDL_Rect a = list_rect();
    const int w = text_width(L->s[row->id], 1);
    text(a.x + 6, y, 1, C_GOLD, L->s[row->id]);
    if (row->id == S_BUTTONS) {
        text(bind_column(0), y, 1, C_GOLD, L->s[S_KEYBOARD]);
        text(bind_column(2), y, 1, C_GOLD, L->s[S_GAMEPAD]);
    } else {
        fill(a.x + 12 + w, y + 8, a.w - 18 - w - list_inset(), 1, C_RULE);
    }
}

/* a bar on the panel's edge, when the list is longer than it */
static void draw_scrollbar(int n, int first)
{
    const SDL_Rect a = list_rect();
    if (n > ROWS_IN_SIGHT) {
        const int track = a.h - 4, thumb = track * ROWS_IN_SIGHT / n;
        fill(a.x + a.w - 7, a.y + 2, 4, track, scrollbar_state() ? C_EDGE : C_RULE);
        const int state = scrollbar_state(); /* as a web page's: lit under the pointer, brightest held */
        fill(a.x + a.w - 7, a.y + 2 + (track - thumb) * first / (n - ROWS_IN_SIGHT), 4, thumb, state == 2 ? C_GOLD_HI : state == 1 ? C_GOLD : C_SOFT);
    }
}

static void draw_list(void)
{
    const SDL_Rect a = list_rect();
    const Row *r = rows();
    panel(a.x, a.y, a.w, a.h);
    const int first = list_first(), n = list_rows(r), end = s_screen == SC_SETTINGS ? SDL_min(n, first + ROWS_IN_SIGHT) : n;
    for (int i = first; i < end; i++) {
        const int y = a.y + 4 + (i - first) * ROW_H;
        const bool sel = i == s_sel[s_screen] && !g_app.tabfocus;
        if (r[i].kind == R_HEADING) {
            draw_heading(&r[i], y);
            continue;
        }
        if (sel) {
            fill(a.x + 1, y, a.w - 2, ROW_H, C_SELECT);
            triangle(a.x + 5, y + 7, 3, 1, C_GOLD);
        }
        if (r[i].kind == R_BIND) {
            draw_bind(&r[i], y, sel);
            continue;
        }
        const int tool = row_tool(&r[i]);
        if (tool >= 0) {
            char value[64];
            int right = a.x + a.w - 8 - list_inset();
            const bool on = sel && g_app.btn && tool_update_has(tool);
            if (tool_update_has(tool)) {
                char label[64];
                const SDL_Rect b = update_button(tool);
                update_label(tool, label, sizeof label);
                fill(b.x, y + 1, b.w, ROW_H - 2, C_EDGE);
                fill(b.x + 1, y + 2, b.w - 2, ROW_H - 4, on ? C_PANEL : C_BG);
                text(b.x + 6, y, 1, on ? C_GOLD : C_TEXT, label);
                right = b.x - 8;
            }
            tool_value(tool, value, sizeof value);
            text_right(right, y, sel && !on ? C_GOLD : C_SOFT, value);
        }
        text(a.x + 13, y, 1, sel ? C_GOLD : C_TEXT, r[i].kind == R_OPTION ? L->option[r[i].id].name : L->s[r[i].id]);
        if (r[i].kind == R_ACTION && r[i].id == S_FSR_DLL) {
            char value[64];
            fsr_dll_value(value, sizeof value);
            text_right(a.x + a.w - 12 - list_inset(), y, C_SOFT, value);
        }
        if (r[i].kind == R_ACTION && r[i].id == S_DS_DLL) {
            char value[64];
            ds_dll_value(value, sizeof value);
            text_right(a.x + a.w - 12 - list_inset(), y, C_SOFT, value);
        }
        if (r[i].kind == R_ACTION && r[i].id == S_DLSS_DLL) {
            char value[64];
            dlss_dll_value(value, sizeof value);
            text_right(a.x + a.w - 12 - list_inset(), y, C_SOFT, value);
        }
        if (r[i].kind == R_ACTION && r[i].id == S_WG) {
            char value[64];
            wg_value(value, sizeof value);
            text_right(a.x + a.w - 12 - list_inset(), y, C_SOFT, value);
        }
        if (r[i].kind == R_ACTION && r[i].id == S_SWAP) { /* on or off, so it shows it took */
            text_right(a.x + a.w - 12 - list_inset(), y, binds_swapped() ? C_GOLD : C_SOFT, L->s[binds_swapped() ? S_ON : S_OFF]);
        }
        if (r[i].kind == R_ACTION && r[i].id == S_EXPORT) { /* which card the page is of */
            text_right(a.x + a.w - 12, y, C_SOFT, rando_card());
        }
        if (r[i].kind == R_OPTION) {
            char value[32];
            const int right = a.x + a.w - (sel ? 13 : 8) - list_inset();
            option_value(r[i].id, L, value, sizeof value);
            text_right(right, y, option_is_off(r[i].id) ? C_SOFT : C_TEXT, value);
            if (sel) {
                triangle(right - text_width(value, 1) - 8, y + 7, 3, -1, C_GOLD);
                triangle(right + 3, y + 7, 3, 1, C_GOLD);
            }
        }
    }
    if (s_screen == SC_SETTINGS) {
        draw_scrollbar(n, first);
    }
}

static void draw_description(void)
{
    const Row *r = &rows()[s_sel[s_screen]];
    const char *s = s_note ? s_note
                  : r->kind == R_OPTION ? L->option[r->id].desc
                  : r->kind == R_LANGUAGE ? L->s[S_LANGUAGE_D]
                  : r->kind == R_BIND ? L->s[S_BIND_D]
                  : row_tool(r) >= 0 && g_app.btn && tool_update_has(row_tool(r)) ? L->s[S_T_UPDATE_D]
                  : L->s[r->id + 1];
    const bool home = s_screen == SC_HOME; /* two lines under the team, with room around it */
    const int y = home ? 204 : DESC_Y, h = home ? 28 : DESC_H;
    panel(PAD, y, SCREEN_W - 2 * PAD, h);
    wrap(PAD + 8, y + (home ? 2 : 3), SCREEN_W - 2 * PAD - 16, C_TEXT, s);
}

SDL_Rect tab_rect(int tab)
{
    int x = PAD;
    for (int i = 0; i < tab; i++) {
        x += text_width(L->s[TAB_NAME[i]], 1) + 18;
    }
    return (SDL_Rect){x, 32, text_width(L->s[TAB_NAME[tab]], 1) + 16, 17};
}

static void draw_tabs(void)
{
    for (int i = 0; i < TAB_COUNT; i++) {
        const SDL_Rect t = tab_rect(i);
        const bool sel = i == s_tab;
        fill(t.x, t.y, t.w, t.h, sel && g_app.tabfocus ? C_GOLD : C_EDGE);
        fill(t.x + 1, t.y + 1, t.w - 2, t.h - 1, sel ? C_PANEL : C_BG);
        text(t.x + 8, t.y + 2, 1, sel ? C_GOLD : C_SOFT, L->s[TAB_NAME[i]]);
    }
}

/* the old screen's heading: the title, what this is, a thin line */
static void draw_title(void)
{
    text_centre(4, 2, C_GOLD, "DIGIMON WORLD 2003");
    text_centre(28, 1, C_SOFT, L->s[S_TAGLINE]);
    fill(SCREEN_W / 2 - 120, 44, 240, 1, C_RULE);
}

void screens_draw(void)
{
    const bool home = s_screen == SC_HOME && !first_run_screen();
    if (home) {
        home_draw();
    } else if (s_screen == SC_SETTINGS) {
        bar_draw(S_SETTINGS, -1);
        draw_tabs();
    } else if (s_screen == SC_TOOLS) {
        bar_draw(S_TOOLS, -1);
    } else if (s_screen == SC_SAVES) {
        bar_draw(S_SAVES, -1);
        saves_draw();
    } else if (s_screen == SC_RANDO) {
        bar_draw(S_RANDO, -1);
        rando_page_draw();
    } else {
        draw_title();
    }
    if (first_run_screen()) {
        first_run_draw();
        text(PAD, HINT_Y, 1, C_FAINT, L->s[S_KEYS]);
    } else {
        if (!home && s_screen != SC_RANDO) {
            draw_list();
        }
        if (s_screen != SC_RANDO) {
            draw_description();
        }
        text(PAD, HINT_Y, 1, C_DIM, L->s[s_screen == SC_SETTINGS ? S_HINT_SETTINGS : s_screen == SC_RANDO ? S_HINT_RANDO : S_HINT_MENU]);
    }
    text_right(SCREEN_W - PAD, HINT_Y, C_FAINT, CREDIT);
    text_right(SCREEN_W - PAD, BOTTOM_Y, C_FAINT, L->s[S_FAN]);
    if (s_screen == SC_HOME && !first_run_reading()) {
        picker_draw(s_lang, rows()[s_sel[SC_HOME]].kind == R_LANGUAGE);
    }
}
