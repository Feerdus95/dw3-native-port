/* The menu editor (build.py --editor, dw2003-menuedit.exe): the game's own menu with a layer over it. Every element a menu has
   given an id (layout.c) is boxed where it is drawn, blue a text and orange a sprite; clicking one picks it, dragging moves it,
   the arrows nudge it, the left edge of a panel's background widens it. What is changed is written to data/retrad/layout.txt
   at once (RETRAD's layout, layout.c), and the menu draws it the next frame. F2 hides the layer and gives the game its keys back. */
#ifdef MENU_EDITOR
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "platform.h"
#include "layout.h"

static int s_on = 1;
static int s_sel = -1, s_hover = -1;
static int s_drag; /* 1 moving it, 2 widening it by its left edge */
static float s_gx0, s_gy0, s_span;
static int s_x0, s_y0;

/* What each id is, for the line under the box: the first prefix that matches */
static const struct {
    const char *prefix, *text;
} DESC[] = {
    {"lab.statlabel", "nombre de una estadistica (panel izquierdo)"},
    {"lab.statvalue", "valor de una estadistica (panel izquierdo)"},
    {"lab.name", "nombre del companero (panel izquierdo)"},
    {"lab.header", "encabezado del panel superior derecho"},
    {"lab.hint", "texto del panel izquierdo de abajo"},
    {"lab.title", "titulo de la opcion elegida (derecha, centro)"},
    {"lab.partner", "animacion del companero (izquierda)"},
    {"lab.stats.bg", "fondo del panel de estadisticas (2 capas)"},
    {"lab.hint.bg", "fondo del panel de abajo a la izquierda"},
    {"lab.header.bg", "fondo del encabezado, se ensancha"},
    {"lab.title.bg", "fondo del titulo y la ayuda, se ensancha"},
    {"lab.caps.bg", "fondo de las capsulas (los tubos no se mueven)"},
};

static const char *describe(const char *id) {
    for (size_t i = 0; i < SDL_arraysize(DESC); i++) {
        if (strncmp(id, DESC[i].prefix, strlen(DESC[i].prefix)) == 0) return DESC[i].text;
    }
    return "";
}

int menuedit_on(void) {
    return s_on;
}

/* The window's mouse to the game's 320x240: the picture is the biggest 4:3 that fits, centred */
static void to_game(float mx, float my, float *gx, float *gy) {
    int w, h;
    float s, fw, fh;

    SDL_GetWindowSize(video_window(), &w, &h);
    s = fminf(w / 4.0f, h / 3.0f), fw = 4 * s, fh = 3 * s;
    *gx = (mx - (w - fw) / 2) / fw * 320;
    *gy = (my - (h - fh) / 2) / fh * 240;
}

static LayEntry *entry(int i) {
    int n;
    LayEntry *e = lay_entries(&n);

    return i >= 0 && i < n ? &e[i] : NULL;
}

/* The smallest box under the mouse: a text over the panel it is on */
static int hit(float gx, float gy) {
    int n, best = -1, area, best_area = 1 << 30;
    LayEntry *e = lay_entries(&n);

    for (int i = 0; i < n; i++) {
        if (!lay_visible(&e[i]) || gx < e[i].rx - 1 || gx >= e[i].rx + e[i].rw + 1 || gy < e[i].ry - 1 || gy >= e[i].ry + e[i].rh + 1) continue;
        area = e[i].rw * e[i].rh;
        if (area < best_area) best = i, best_area = area;
    }
    return best;
}

static int on_edge(const LayEntry *e, float gx, float gy) {
    return e != NULL && e->w > 0 && fabsf(gx - e->rx) <= 3 && gy >= e->ry && gy < e->ry + e->rh;
}

static void next(void) {
    int n;
    LayEntry *e = lay_entries(&n);

    for (int k = 1; k <= n; k++) {
        int i = ((s_sel < 0 ? -1 : s_sel) + k) % n;

        if (lay_visible(&e[i])) {
            s_sel = i;
            return;
        }
    }
}

int menuedit_event(const SDL_Event *ev) {
    LayEntry *e = entry(s_sel);
    float gx, gy;

    if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.key == SDLK_F2) {
        if (!ev->key.repeat) s_on = !s_on, s_drag = 0;
        return 1;
    }
    if (!s_on) return 0;
    if (ev->type == SDL_EVENT_MOUSE_MOTION) {
        to_game(ev->motion.x, ev->motion.y, &gx, &gy);
        s_hover = hit(gx, gy);
        if (s_drag == 1 && e != NULL) {
            e->x = s_x0 + (int)lroundf(gx - s_gx0), e->y = s_y0 + (int)lroundf(gy - s_gy0), e->pos = 1;
        } else if (s_drag == 2 && e != NULL) {
            e->w = SDL_clamp((int)lroundf((320 - gx) * 100 / s_span), 30, 300);
        }
        return 1;
    }
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev->button.button == SDL_BUTTON_LEFT) {
        to_game(ev->button.x, ev->button.y, &gx, &gy);
        if (on_edge(e, gx, gy)) {
            s_drag = 2;
            s_span = (320 - e->rx) * 100.0f / e->w; /* the background at 100%: its pivot is the screen's right edge */
        } else {
            s_sel = hit(gx, gy);
            e = entry(s_sel);
            s_drag = e != NULL;
            if (e != NULL) s_x0 = e->x, s_y0 = e->y, s_gx0 = gx, s_gy0 = gy;
        }
        return 1;
    }
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_UP && ev->button.button == SDL_BUTTON_LEFT) {
        if (s_drag) lay_save();
        s_drag = 0;
        return 1;
    }
    if (ev->type == SDL_EVENT_KEY_DOWN) {
        int step = (ev->key.mod & SDL_KMOD_SHIFT) ? 8 : 1;

        if (ev->key.key == SDLK_TAB) {
            if (!ev->key.repeat) next();
            return 1;
        }
        if (e != NULL && (ev->key.key == SDLK_LEFT || ev->key.key == SDLK_RIGHT || ev->key.key == SDLK_UP || ev->key.key == SDLK_DOWN)) {
            e->x += ev->key.key == SDLK_RIGHT ? step : ev->key.key == SDLK_LEFT ? -step : 0;
            e->y += ev->key.key == SDLK_DOWN ? step : ev->key.key == SDLK_UP ? -step : 0;
            lay_save();
            return 1;
        }
    }
    return 0;
}

/* The debug font at 3x: 53 characters a line, a character 6 game pixels wide */
static void text(SDL_Renderer *r, float x, float y, const char *s) {
    SDL_SetRenderScale(r, 3, 3);
    SDL_RenderDebugText(r, x * 4 / 3, y * 4 / 3, s);
    SDL_SetRenderScale(r, 4, 4);
}

static void box(SDL_Renderer *r, const LayEntry *e, Uint8 red, Uint8 green, Uint8 blue, Uint8 alpha, int thick) {
    SDL_FRect b = {(float)e->rx, (float)e->ry, (float)e->rw, (float)e->rh};

    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
    for (int t = 0; t < thick; t++) {
        SDL_RenderRect(r, &b);
        b.x -= 0.5f, b.y -= 0.5f, b.w += 1, b.h += 1;
    }
}

void menuedit_draw(SDL_Renderer *r) {
    int n;
    LayEntry *e = lay_entries(&n), *pick;
    char line[96];
    SDL_FRect band = {0, 210, 320, 30};

    lay_frame++;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < n; i++) {
        if (lay_visible(&e[i]) && i != s_sel) {
            if (e[i].text) box(r, &e[i], 80, 190, 255, i == s_hover ? 255 : 150, 1);
            else box(r, &e[i], 255, 150, 50, i == s_hover ? 255 : 150, 1);
        }
    }
    pick = entry(s_sel >= 0 ? s_sel : s_hover);
    if (s_sel >= 0 && lay_visible(&e[s_sel])) {
        SDL_FRect cross = {(float)e[s_sel].x - 2, (float)e[s_sel].y - 2, 4, 4};

        box(r, &e[s_sel], 255, 230, 0, 255, 2);
        SDL_RenderRect(r, &cross); /* the point the element is placed by */
        if (e[s_sel].w > 0) {
            SDL_FRect edge = {(float)e[s_sel].rx - 1.5f, (float)e[s_sel].ry, 3, (float)e[s_sel].rh};

            SDL_RenderFillRect(r, &edge);
        }
    }
    SDL_SetRenderDrawColor(r, 0, 0, 0, 200);
    SDL_RenderFillRect(r, &band);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    text(r, 2, 212, "arrastra | flechas 1px (Mayus 8) | Tab | F2 sale");
    if (pick != NULL && lay_visible(pick)) {
        SDL_SetRenderDrawColor(r, pick->text ? 80 : 255, pick->text ? 190 : 150, pick->text ? 255 : 50, 255);
        snprintf(line, sizeof line, "%s %s", pick->text ? "TEXTO" : "SPRITE", pick->id);
        text(r, 2, 219, line);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        text(r, 2, 226, describe(pick->id));
        snprintf(line, sizeof line, "x=%d y=%d%s caja %dx%d", pick->x, pick->y, "", pick->rw, pick->rh);
        if (pick->w > 0) snprintf(line + strlen(line), sizeof line - strlen(line), "  ancho=%d%%", pick->w);
        text(r, 2, 233, line);
    } else {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        text(r, 2, 226, "celeste = texto, naranja = sprite");
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}
#endif
