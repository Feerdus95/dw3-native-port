/* The options menu's picture. On a wide window: the categories, the category's rows under their headings, and the
   chosen row's description and default. Else one column: the category (L1 / R1), its rows, the description under
   them. 240 units high, 428 or 320 wide, over the frame dimmed. */
#include "menu_int.h"
#include "menu_skin.h"
#include "platform.h"
#include "ui_game.h"

#define BODY 0.75f /* the font's scale: 3 of the surface's pixels per one of its own */

static int s_shot_wide = -1; /* --menu-shot: which layout, with no window to ask */

static int wide_window(void) {
    int w = 0, h = 0;

    if (s_shot_wide >= 0) {
        return s_shot_wide;
    }
    SDL_GetWindowSizeInPixels(video_window(), &w, &h);
    return w * 9 >= h * 16 - h / 3;
}

static void text_right(SDL_Renderer *r, float right, float y, float scale, const char *s) {
    skin_utf8(r, right - skin_utf8_width(scale, s), y, scale, 0, s);
}

/* The rows under x, y, w wide, `rows` lines high; the cursor's kept in sight */
static void list(SDL_Renderer *r, float x, float y, float w, int rows) {
    static int tops[MENU_CATS];
    MenuLine line[MENU_LINES];
    int cat = menu_category(), n = menu_lines(cat, line), sel = menu_selected(), *top = &tops[cat], at = 0, i;
    const Lang *l = menu_lang();
    char text[64];

    for (i = 0; i < n; i++) {
        if (!line[i].head && line[i].id == sel) {
            at = i;
        }
    }
    if (at < *top + 1) {
        *top = at - 1; /* with its heading */
    } else if (at >= *top + rows) {
        *top = at - rows + 1;
    }
    *top = SDL_clamp(*top, 0, SDL_max(n - rows, 0));
    for (i = *top; i < n && i < *top + rows; i++) {
        float ly = y + (i - *top) * 13;
        int item = line[i].id, chosen = !line[i].head && item == sel;

        if (line[i].head) {
            skin_ink(r, INK_HEAD);
            skin_utf8(r, x + 4, ly + 1, BODY, w - 8, l->s[item]);
            skin_rule(r, x + 4, x + w - 6, ly + 11);
            continue;
        }
        if (chosen) {
            skin_row(r, &(SDL_FRect){x, ly, w - 2, 13});
        }
        if (menu_changed(item)) {
            skin_ink(r, INK_CHANGED);
            SDL_RenderFillRect(r, &(SDL_FRect){x + 4, ly + 5, 3, 3});
        }
        menu_value(item, text, sizeof text);
        {
            float vw = skin_utf8_width(BODY, text), right = x + w - 14;

            skin_ink(r, INK_LABEL);
            skin_utf8(r, x + 10, ly + 1.5f, BODY, right - vw - (chosen ? 14 : 4) - (x + 10), menu_name(item));
            skin_ink(r, SDL_strcmp(text, l->s[S_OFF]) == 0 ? INK_OFF : INK_VALUE);
            skin_utf8(r, right - vw, ly + 1.5f, BODY, 0, text);
            if (chosen) {
                skin_ink(r, INK_NOTE);
                skin_utf8(r, right - vw - 9, ly + 1.5f, BODY, 0, "<");
                skin_utf8(r, right + 3, ly + 1.5f, BODY, 0, ">");
            }
        }
    }
    if (n > rows) { /* the game's scroll bar: a white thumb of the visible share */
        float range = rows * 13, size = range * rows / n;

        skin_thumb(r, &(SDL_FRect){x + w, y + (range - size) * *top / (n - rows), 3, size});
    }
}

static void default_line(SDL_Renderer *r, float x, float y, float width, int item) {
    char value[64], text[128];

    if (!menu_has_default(item)) {
        return;
    }
    menu_default_value(item, value, sizeof value);
    SDL_snprintf(text, sizeof text, menu_lang()->s[S_M_DEFAULT], value);
    skin_ink(r, menu_changed(item) ? INK_CHANGED : INK_OFF);
    skin_utf8(r, x, y, BODY, width, text);
}

static int category_changes(int cat) {
    MenuLine line[MENU_LINES];
    int i, n = menu_lines(cat, line), changed = 0;

    for (i = 0; i < n; i++) {
        changed += !line[i].head && menu_changed(line[i].id);
    }
    return changed;
}

static void draw_wide(SDL_Renderer *r) {
    const Lang *l = menu_lang();
    int cat = menu_category(), item = menu_selected(), i, changes = category_changes(cat);
    char text[64];

    skin_panel(r, &(SDL_FRect){4, 3, 420, 220});
    skin_ink(r, INK_LABEL);
    skin_utf8(r, 13, 7, 1, 0, l->s[S_M_OPTIONS]);
    if (changes > 0) {
        SDL_snprintf(text, sizeof text, l->s[S_M_CHANGED], changes);
        skin_ink(r, INK_CHANGED);
        text_right(r, 415, 9, BODY, text);
    }
    skin_rule(r, 8, 420, 23);
    for (i = 0; i < MENU_CATS; i++) {
        float y = 28 + i * 18;

        if (i == cat) {
            skin_row(r, &(SDL_FRect){8, y, 84, 16});
        }
        skin_ink(r, i == cat ? INK_LABEL : INK_DIM);
        skin_utf8(r, 14, y + 2.5f, BODY, 70, l->s[menu_cat_name(i)]);
        if (category_changes(i)) {
            skin_ink(r, INK_CHANGED);
            SDL_RenderFillRect(r, &(SDL_FRect){85, y + 7, 3, 3});
        }
    }
    skin_vrule(r, 95, 27, 219);
    list(r, 98, 28, 216, 14);
    skin_vrule(r, 320, 27, 219);
    {
        int lines;

        skin_ink(r, INK_LABEL);
        lines = SDL_min(skin_wrap(r, 325, 28, BODY, 95, 11, 3, menu_name(item)), 3);
        skin_ink(r, INK_TEXT2);
        skin_wrap(r, 325, 32 + lines * 11, BODY * 0.9f, 95, 10, (190 - 32 - lines * 11) / 10, menu_desc(item));
        default_line(r, 325, 205, 95, item);
    }
}

static void draw_narrow(SDL_Renderer *r) {
    const Lang *l = menu_lang();
    int cat = menu_category(), item = menu_selected();
    const char *name = l->s[menu_cat_name(cat)];

    skin_panel(r, &(SDL_FRect){4, 3, 312, 220});
    controls_tab_icons(r, 12, 296, 8);
    skin_ink(r, INK_LABEL);
    skin_utf8(r, 160 - skin_utf8_width(1, name) / 2, 7, 1, 0, name);
    skin_rule(r, 8, 312, 23);
    list(r, 8, 26, 300, 10);
    skin_rule(r, 8, 312, 158);
    skin_ink(r, INK_TEXT2);
    skin_wrap(r, 12, 161, BODY * 0.9f, 296, 10, 5, menu_desc(item));
    default_line(r, 12, 211, 296, item);
}

/* The keys or buttons under the panel */
static void footer(SDL_Renderer *r, int width) {
    skin_ink(r, INK_TEXT2);
    controls_hint(r, (width - controls_hint(r, 0, 0, 0)) / 2, 227, 1);
}

void menu_draw(SDL_Renderer *r) {
    int wide;

    if (!menu_active()) {
        return;
    }
    wide = wide_window();
    SDL_SetRenderViewport(r, NULL);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 16, 215);
    SDL_RenderFillRect(r, NULL);
    if (!wide || controls_active()) { /* 320 units in the middle */
        SDL_SetRenderViewport(r, &(SDL_Rect){MENU_SIDE, 0, 320, 240});
        wide = 0;
    }
    if (controls_active()) {
        skin_panel(r, &(SDL_FRect){8, 3, 304, 220});
        controls_draw(r, 8, 3, 304, 12);
    } else if (wide) {
        draw_wide(r);
    } else {
        draw_narrow(r);
    }
    footer(r, wide ? 428 : 320);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    video_menu_viewport(r);
}

/* --menu-shot DIR: the menu as PNGs, in each language, interface, shape and category, and menu_selftest; without the game */
int menu_shot(const char *dir) {
    static const int GAME_LANGUAGE_IDS[] = {2, 6, 3, 5, 4};
    static const char *const NAMES[] = {"en", "es", "fr", "de", "it"}, *const THEMES[] = {"classic", "classic-edit"};
    extern int32_t LANGUAGE;
    SDL_Surface *s = SDL_CreateSurface(MENU_SURFACE_W, 960, SDL_PIXELFORMAT_ABGR8888);
    SDL_Renderer *r = s != NULL ? SDL_CreateSoftwareRenderer(s) : NULL;
    int lang, theme, wide, cat, bad = menu_selftest();
    char path[1100], was[32];

    if (r == NULL) {
        return 1;
    }
    SDL_SetRenderScale(r, 4, 4);
    SDL_CreateDirectory(dir);
    SDL_strlcpy(was, g_ui_theme, sizeof was);
    for (lang = 0; lang < LANGS; lang++) {
        LANGUAGE = GAME_LANGUAGE_IDS[lang];
        for (theme = 0; theme < 2; theme++) {
            SDL_strlcpy(g_ui_theme, THEMES[theme], sizeof g_ui_theme);
            for (wide = 0; wide < 2; wide++) {
                s_shot_wide = wide;
                for (cat = 0; cat < MENU_CATS; cat++) {
                    menu_show(cat, cat == 5); /* a second row too */
                    SDL_SetRenderViewport(r, NULL);
                    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                    SDL_RenderClear(r);
                    menu_draw(r);
                    SDL_RenderPresent(r);
                    SDL_snprintf(path, sizeof path, "%s/%s_%s_%s_%d.png", dir, NAMES[lang], THEMES[theme], wide ? "wide" : "narrow", cat);
                    bad += !SDL_SavePNG(s, path);
                }
                {   /* the controls page, opened and left again */
                    SDL_Event esc = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = SDLK_ESCAPE}};

                    controls_open();
                    SDL_SetRenderViewport(r, NULL);
                    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
                    SDL_RenderClear(r);
                    menu_draw(r);
                    SDL_RenderPresent(r);
                    SDL_snprintf(path, sizeof path, "%s/%s_%s_%s_controls.png", dir, NAMES[lang], THEMES[theme], wide ? "wide" : "narrow");
                    bad += !SDL_SavePNG(s, path);
                    controls_event(&esc);
                }
            }
        }
    }
    SDL_strlcpy(g_ui_theme, was, sizeof g_ui_theme);
    SDL_DestroyRenderer(r);
    SDL_DestroySurface(s);
    LOG("--menu-shot: %d problems", bad);
    return bad != 0;
}
