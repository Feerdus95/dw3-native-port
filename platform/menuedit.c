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

#define MAXN 256 /* layout.c's table */

static int s_on = 1;
static char s_set[MAXN]; /* the picked elements */
static int s_prim = -1;  /* the one picked last: what the strip describes and the edge widens */
static int s_hover = -1;
static int s_drag;       /* 1 moving the picked, 2 widening, 3 drawing a box to pick inside */
static float s_gx0, s_gy0, s_gx1, s_gy1;
static struct {
    int x, y, w;
} s_start[MAXN];

/* Undo: the table's values before each change */
typedef struct {
    int n;
    struct {
        int x, y, w, pos;
    } v[MAXN];
} Snap;
static Snap s_pre, s_undo[64], s_redo[64];
static int s_nu, s_nr;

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

    return i >= 0 && i < n && i < MAXN ? &e[i] : NULL;
}

static int count(void) {
    int n, c = 0;

    lay_entries(&n);
    for (int i = 0; i < n && i < MAXN; i++) c += s_set[i] && lay_visible(entry(i));
    return c;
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

static void take(Snap *s) {
    int n;
    LayEntry *e = lay_entries(&n);

    s->n = SDL_min(n, MAXN);
    for (int i = 0; i < s->n; i++) {
        s->v[i].x = e[i].x, s->v[i].y = e[i].y, s->v[i].w = e[i].w, s->v[i].pos = e[i].pos;
    }
}

static void put(const Snap *s) {
    int n;
    LayEntry *e = lay_entries(&n);

    for (int i = 0; i < s->n && i < n; i++) {
        e[i].x = s->v[i].x, e[i].y = s->v[i].y, e[i].w = s->v[i].w, e[i].pos = s->v[i].pos;
    }
}

static int differs(const Snap *a, const Snap *b) {
    if (a->n != b->n) return 1;
    for (int i = 0; i < a->n; i++) {
        if (a->v[i].x != b->v[i].x || a->v[i].y != b->v[i].y || a->v[i].w != b->v[i].w) return 1;
    }
    return 0;
}

static void push(Snap *stack, int *n, const Snap *s) {
    if (*n == 64) {
        memmove(stack, stack + 1, 63 * sizeof *stack);
        (*n)--;
    }
    stack[(*n)++] = *s;
}

/* A change is whatever happens between begin and commit: if it changed something, it can be undone */
static void begin(void) {
    take(&s_pre);
}

static void commit(void) {
    static Snap now;

    take(&now);
    if (differs(&s_pre, &now)) {
        push(s_undo, &s_nu, &s_pre);
        s_nr = 0;
    }
    lay_save();
}

static void undo(int redo) {
    static Snap now;
    Snap *from = redo ? s_redo : s_undo;
    int *nf = redo ? &s_nr : &s_nu;

    if (*nf == 0) return;
    take(&now);
    push(redo ? s_undo : s_redo, redo ? &s_nu : &s_nr, &now);
    put(&from[--*nf]);
    lay_save();
}

/* The picked elements, visible ones */
static int picked(int *out) {
    int n, c = 0;

    lay_entries(&n);
    for (int i = 0; i < n && i < MAXN; i++) {
        if (s_set[i] && lay_visible(entry(i))) out[c++] = i;
    }
    return c;
}

static void move_by(int dx, int dy) {
    int ids[MAXN], c = picked(ids);

    for (int k = 0; k < c; k++) entry(ids[k])->x += dx, entry(ids[k])->y += dy, entry(ids[k])->pos = 1;
}

static int by_x(const void *a, const void *b) {
    return entry(*(const int *)a)->rx - entry(*(const int *)b)->rx;
}

static int by_y(const void *a, const void *b) {
    return entry(*(const int *)a)->ry - entry(*(const int *)b)->ry;
}

/* L R T B: the picked ones' edges to the farthest one; H V: their centres to the middle of them all; D: even gaps between the first and last */
static void align(int key, int vertical) {
    int ids[MAXN], c = picked(ids), lo_x = 100000, hi_x = -100000, lo_y = 100000, hi_y = -100000;

    if (c < 2) return;
    for (int k = 0; k < c; k++) {
        const LayEntry *e = entry(ids[k]);

        lo_x = SDL_min(lo_x, e->rx), hi_x = SDL_max(hi_x, e->rx + e->rw);
        lo_y = SDL_min(lo_y, e->ry), hi_y = SDL_max(hi_y, e->ry + e->rh);
    }
    if (key == SDLK_D) {
        int sum = 0;
        float gap, at;

        if (c < 3) return;
        qsort(ids, c, sizeof ids[0], vertical ? by_y : by_x);
        for (int k = 0; k < c; k++) sum += vertical ? entry(ids[k])->rh : entry(ids[k])->rw;
        gap = ((vertical ? hi_y - lo_y : hi_x - lo_x) - sum) / (float)(c - 1);
        at = (float)(vertical ? lo_y : lo_x);
        for (int k = 0; k < c; k++) {
            LayEntry *e = entry(ids[k]);

            if (vertical) e->y += (int)lroundf(at) - e->ry, at += e->rh + gap;
            else e->x += (int)lroundf(at) - e->rx, at += e->rw + gap;
        }
        return;
    }
    for (int k = 0; k < c; k++) {
        LayEntry *e = entry(ids[k]);

        if (key == SDLK_L) e->x += lo_x - e->rx;
        else if (key == SDLK_R) e->x += hi_x - (e->rx + e->rw);
        else if (key == SDLK_T) e->y += lo_y - e->ry;
        else if (key == SDLK_B) e->y += hi_y - (e->ry + e->rh);
        else if (key == SDLK_H) e->x += (lo_x + hi_x - e->rw) / 2 - e->rx;
        else if (key == SDLK_V) e->y += (lo_y + hi_y - e->rh) / 2 - e->ry;
    }
}

static void pick_only(int i) {
    memset(s_set, 0, sizeof s_set);
    if (i >= 0 && i < MAXN) s_set[i] = 1;
    s_prim = i;
}

static void next(void) {
    int n;
    LayEntry *e = lay_entries(&n);

    for (int k = 1; k <= n; k++) {
        int i = ((s_prim < 0 ? -1 : s_prim) + k) % n;

        if (lay_visible(&e[i])) {
            pick_only(i);
            return;
        }
    }
}

static int is_align_key(SDL_Keycode k) {
    return k == SDLK_L || k == SDLK_R || k == SDLK_T || k == SDLK_B || k == SDLK_H || k == SDLK_V || k == SDLK_D;
}

int menuedit_event(const SDL_Event *ev) {
    LayEntry *e = entry(s_prim);
    float gx, gy;
    int shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;

    if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.key == SDLK_F2) {
        if (!ev->key.repeat) s_on = !s_on, s_drag = 0;
        return 1;
    }
    if (!s_on) return 0;
    if (ev->type == SDL_EVENT_MOUSE_MOTION) {
        to_game(ev->motion.x, ev->motion.y, &gx, &gy);
        s_hover = hit(gx, gy);
        s_gx1 = gx, s_gy1 = gy;
        if (s_drag == 1) {
            int n;

            lay_entries(&n);
            for (int i = 0; i < n && i < MAXN; i++) {
                LayEntry *m = entry(i);

                if (s_set[i]) m->x = s_start[i].x + (int)lroundf(gx - s_gx0), m->y = s_start[i].y + (int)lroundf(gy - s_gy0), m->pos = 1;
            }
        } else if (s_drag == 2 && e != NULL) {
            e->w = SDL_clamp((int)lroundf((320 - gx) * 100 / ((320 - s_gx0) * 100.0f / s_start[s_prim].w)), 30, 300);
        }
        return 1;
    }
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev->button.button == SDL_BUTTON_LEFT) {
        int n, i;

        to_game(ev->button.x, ev->button.y, &gx, &gy);
        lay_entries(&n);
        for (i = 0; i < n && i < MAXN; i++) s_start[i].x = entry(i)->x, s_start[i].y = entry(i)->y, s_start[i].w = entry(i)->w;
        s_gx0 = s_gx1 = gx, s_gy0 = s_gy1 = gy;
        begin();
        if (on_edge(e, gx, gy) && count() == 1) {
            s_drag = 2;
            s_gx0 = (float)e->rx; /* the background at 100% spans from its left edge to the pivot, the screen's right edge */
        } else if ((i = hit(gx, gy)) < 0) {
            if (!shift) pick_only(-1);
            s_drag = 3;
        } else if (shift) {
            s_set[i] = !s_set[i];
            s_prim = s_set[i] ? i : -1;
            s_drag = 0;
        } else {
            if (!s_set[i]) pick_only(i);
            s_prim = i;
            s_drag = 1;
        }
        return 1;
    }
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_UP && ev->button.button == SDL_BUTTON_LEFT) {
        if (s_drag == 3) {
            int n;
            LayEntry *m = lay_entries(&n);
            float x0 = fminf(s_gx0, s_gx1), x1 = fmaxf(s_gx0, s_gx1), y0 = fminf(s_gy0, s_gy1), y1 = fmaxf(s_gy0, s_gy1);

            for (int i = 0; i < n && i < MAXN; i++) {
                if (lay_visible(&m[i]) && m[i].rx < x1 && m[i].rx + m[i].rw > x0 && m[i].ry < y1 && m[i].ry + m[i].rh > y0) s_set[i] = 1, s_prim = i;
            }
        } else if (s_drag) {
            commit();
        }
        s_drag = 0;
        return 1;
    }
    if (ev->type == SDL_EVENT_KEY_DOWN) {
        SDL_Keycode k = ev->key.key;
        int ctrl = (ev->key.mod & SDL_KMOD_CTRL) != 0, step = shift ? 8 : 1, dx = 0, dy = 0;

        if (ctrl && (k == SDLK_Z || k == SDLK_Y)) {
            undo(k == SDLK_Y || shift);
            return 1;
        }
        if (ctrl && k == SDLK_A) {
            int n;

            lay_entries(&n);
            for (int i = 0; i < n && i < MAXN; i++) s_set[i] = lay_visible(entry(i)), s_prim = s_set[i] ? i : s_prim;
            return 1;
        }
        if (ctrl) return 0;
        if (k == SDLK_TAB) {
            if (!ev->key.repeat) next();
            return 1;
        }
        if (is_align_key(k)) {
            if (!ev->key.repeat) begin(), align(k, shift), commit();
            return 1;
        }
        dx = k == SDLK_RIGHT ? step : k == SDLK_LEFT ? -step : 0;
        dy = k == SDLK_DOWN ? step : k == SDLK_UP ? -step : 0;
        if (dx != 0 || dy != 0) {
            if (!ev->key.repeat) begin();
            move_by(dx, dy);
            if (!ev->key.repeat) commit();
            else lay_save();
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
    int n, c = count();
    LayEntry *e = lay_entries(&n), *pick;
    char line[96];
    SDL_FRect band = {0, 203, 320, 37};

    lay_frame++;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < n; i++) {
        if (!lay_visible(&e[i])) continue;
        if (i < MAXN && s_set[i]) {
            box(r, &e[i], 255, 230, 0, 255, 2);
        } else if (e[i].text) {
            box(r, &e[i], 80, 190, 255, i == s_hover ? 255 : 150, 1);
        } else {
            box(r, &e[i], 255, 150, 50, i == s_hover ? 255 : 150, 1);
        }
    }
    if (s_prim >= 0 && s_prim < n && s_set[s_prim] && lay_visible(&e[s_prim])) {
        SDL_FRect cross = {(float)e[s_prim].x - 2, (float)e[s_prim].y - 2, 4, 4};

        SDL_RenderRect(r, &cross); /* the point the element is placed by */
        if (e[s_prim].w > 0 && c == 1) {
            SDL_FRect edge = {(float)e[s_prim].rx - 1.5f, (float)e[s_prim].ry, 3, (float)e[s_prim].rh};

            SDL_RenderFillRect(r, &edge);
        }
    }
    if (s_drag == 3) {
        SDL_FRect m = {fminf(s_gx0, s_gx1), fminf(s_gy0, s_gy1), fabsf(s_gx1 - s_gx0), fabsf(s_gy1 - s_gy0)};

        SDL_SetRenderDrawColor(r, 255, 255, 255, 200);
        SDL_RenderRect(r, &m);
    }
    SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
    SDL_RenderFillRect(r, &band);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    text(r, 2, 205, "clic / Mayus+clic / recuadro | flechas (Mayus 8)");
    text(r, 2, 212, "L R T B H V alinea | D reparte | Ctrl+Z/Y | F2");
    pick = c > 1 ? NULL : entry(s_prim >= 0 && s_set[s_prim] ? s_prim : s_hover);
    if (c > 1) {
        snprintf(line, sizeof line, "%d elementos elegidos", c);
        SDL_SetRenderDrawColor(r, 255, 230, 0, 255);
        text(r, 2, 219, line);
    } else if (pick != NULL && lay_visible(pick)) {
        SDL_SetRenderDrawColor(r, pick->text ? 80 : 255, pick->text ? 190 : 150, pick->text ? 255 : 50, 255);
        snprintf(line, sizeof line, "%s %s", pick->text ? "TEXTO" : "SPRITE", pick->id);
        text(r, 2, 219, line);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        text(r, 2, 226, describe(pick->id));
        snprintf(line, sizeof line, "x=%d y=%d  caja %dx%d", pick->x, pick->y, pick->rw, pick->rh);
        if (pick->w > 0) snprintf(line + strlen(line), sizeof line - strlen(line), "  ancho=%d%%", pick->w);
        text(r, 2, 233, line);
    } else {
        text(r, 2, 226, "celeste = texto, naranja = sprite");
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}
#endif
