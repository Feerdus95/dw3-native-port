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
static struct {
    int x, y, w, h;
} s_box0[MAXN]; /* their boxes when the drag began */
typedef struct {
    int pos, lo, hi, kind; /* the line, the stretch it is drawn over, 1 when it is a container's */
} Guide;
static Guide s_gui_x[12], s_gui_y[12];
static int s_ngx, s_ngy; /* the lines the dragged group is aligned with */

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
    {"menu.title.bg", "primera pantalla: fondo del titulo"},
    {"menu.options.bg", "primera pantalla: fondo de las 3 opciones, se ensancha"},
    {"menu.label.bg", "primera pantalla: fondo del boton Volver, se ensancha"},
    {"menu.title", "primera pantalla: titulo (Que quieres hacer)"},
    {"menu.label", "primera pantalla: boton Volver"},
    {"menu.option", "primera pantalla: una de las 3 opciones"},
    {"lab.header.bg", "fondo del encabezado, se ensancha"},
    {"lab.title.bg", "fondo del titulo y la ayuda, se ensancha"},
    {"lab.caps.bg", "fondo de las capsulas (los tubos no se mueven)"},
};

/* Containers: what sits on a panel, so its place can be read from the panel's edges and the panel brings it along */
static const struct {
    const char *child, *parent;
} KIN[] = {
    {"lab.statlabel", "lab.stats.bg"}, {"lab.statvalue", "lab.stats.bg"}, {"lab.name", "lab.stats.bg"}, {"lab.partner", "lab.stats.bg"},
    {"lab.header", "lab.header.bg"}, {"lab.hint", "lab.hint.bg"}, {"lab.title", "lab.title.bg"},
    {"menu.title", "menu.title.bg"}, {"menu.label", "menu.label.bg"}, {"menu.option", "menu.options.bg"},
};
static Uint64 s_saved; /* when the file was last written, for the strip */
static void save_now(void) {
    lay_save();
    s_saved = SDL_GetTicks();
}
static int s_kids = 1; /* G: picking a container picks what is on it */

/* The id's container, or NULL: the child's name, then a number at most (a stat's row) */
static const char *parent_of(const char *id) {
    for (size_t i = 0; i < SDL_arraysize(KIN); i++) {
        size_t l = strlen(KIN[i].child);

        if (strncmp(id, KIN[i].child, l) == 0 && (id[l] == 0 || (id[l] >= '0' && id[l] <= '9' && id[l + 1] == 0))) return KIN[i].parent;
    }
    return NULL;
}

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
    return e != NULL && !e->text && e->w > 0 && fabsf(gx - e->rx) <= 3 && gy >= e->ry && gy < e->ry + e->rh;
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
    save_now();
}

static void undo(int redo) {
    static Snap now;
    Snap *from = redo ? s_redo : s_undo;
    int *nf = redo ? &s_nr : &s_nu;

    if (*nf == 0) return;
    take(&now);
    push(redo ? s_undo : s_redo, redo ? &s_nu : &s_nr, &now);
    put(&from[--*nf]);
    save_now();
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

/* Where a dragged group's edges and centre line up with the other elements' and the screen's: the move is eased onto them
   (up to 3 pixels away, Alt turns it off) and the lines are kept for drawing */
static int s_reach = 4; /* pixels away that still count as lined up */

static void snap(int *dx, int *dy) {
    int n, lo_x = 100000, hi_x = -100000, lo_y = 100000, hi_y = -100000;
    LayEntry *e = lay_entries(&n);

    s_ngx = s_ngy = 0;
    for (int i = 0; i < n && i < MAXN; i++) {
        if (!s_set[i] || s_box0[i].w <= 0) continue; /* one not drawn has no box */
        lo_x = SDL_min(lo_x, s_box0[i].x), hi_x = SDL_max(hi_x, s_box0[i].x + s_box0[i].w);
        lo_y = SDL_min(lo_y, s_box0[i].y), hi_y = SDL_max(hi_y, s_box0[i].y + s_box0[i].h);
    }
    if (hi_x < lo_x || (SDL_GetModState() & SDL_KMOD_ALT)) return;
    for (int axis = 0; axis < 2; axis++) {
        int lo = axis ? lo_y : lo_x, hi = axis ? hi_y : hi_x, *d = axis ? dy : dx, best = s_reach, shift = 0;
        int mine[3] = {lo + *d, (lo + hi) / 2 + *d, hi + *d}, t[3 * MAXN + 3], from[3 * MAXN + 3], nt = 0, *ng = axis ? &s_ngy : &s_ngx;
        Guide *guides = axis ? s_gui_y : s_gui_x;
        int olo = axis ? lo_x : lo_y, ohi = axis ? hi_x : hi_y, od = axis ? *dx : *dy; /* the group along the other axis */

        for (int a = 0; a < 3; a++) {
            from[nt] = -1; /* the screen */
            t[nt++] = a == 0 ? 0 : a == 1 ? (axis ? 120 : 160) : (axis ? 240 : 320);
        }
        for (int i = 0; i < n && i < MAXN; i++) {
            if (s_set[i] || !lay_visible(&e[i])) continue;
            from[nt] = i, t[nt++] = axis ? e[i].ry : e[i].rx;
            from[nt] = i, t[nt++] = axis ? e[i].ry + e[i].rh / 2 : e[i].rx + e[i].rw / 2;
            from[nt] = i, t[nt++] = axis ? e[i].ry + e[i].rh : e[i].rx + e[i].rw;
        }
        for (int a = 0; a < 3; a++) {
            for (int k = 0; k < nt; k++) {
                if (abs(t[k] - mine[a]) < best) best = abs(t[k] - mine[a]), shift = t[k] - mine[a];
            }
        }
        if (best < s_reach) {
            *d += shift;
            for (int a = 0; a < 3; a++) {
                for (int k = 0; k < nt && *ng < 12; k++) {
                    if (t[k] == mine[a] + shift) {
                        Guide *g = &guides[(*ng)++];
                        int src = from[k], box = 0;

                        g->pos = t[k], g->kind = 0, g->lo = 0, g->hi = axis ? 320 : 240;
                        for (int j = 0; src >= 0 && j < n && j < MAXN; j++) {
                            const char *par = parent_of(e[j].id);

                            box |= par != NULL && strcmp(par, e[src].id) == 0;
                        }
                        if (box) { /* a container: the line runs over it and the group, to read the group's place in it */
                            int slo = axis ? e[src].rx : e[src].ry, shi = slo + (axis ? e[src].rw : e[src].rh);

                            g->kind = 1, g->lo = SDL_min(slo, olo + od), g->hi = SDL_max(shi, ohi + od);
                        } else if (src >= 0) {
                            g->lo = 0, g->hi = axis ? 320 : 240;
                        }
                    }
                }
            }
        }
    }
}

/* The lines for where the picked ones are now (a drag eases onto them; the arrows and the other ways of moving only show them) */
static void guides_now(void) {
    int n, dx = 0, dy = 0;
    LayEntry *e = lay_entries(&n);

    for (int i = 0; i < n && i < MAXN; i++) {
        s_box0[i].x = e[i].rx, s_box0[i].y = e[i].ry, s_box0[i].w = e[i].rw, s_box0[i].h = e[i].rh;
    }
    s_reach = 2; /* within a pixel: a stretched panel or an odd-sized text has its centre between two pixels */
    snap(&dx, &dy);
    s_reach = 4;
}

static void pick_only(int i) {
    memset(s_set, 0, sizeof s_set);
    if (i >= 0 && i < MAXN) s_set[i] = 1;
    s_prim = i;
    if (i >= 0 && s_kids) {
        int n;
        LayEntry *e = lay_entries(&n);

        for (int k = 0; k < n && k < MAXN; k++) {
            const char *p = parent_of(e[k].id);

            if (p != NULL && strcmp(p, e[i].id) == 0) s_set[k] = 1;
        }
    }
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
    if (textedit_active()) {
        if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev->button.button == SDL_BUTTON_LEFT) {
            float cx, cy;

            to_game(ev->button.x, ev->button.y, &cx, &cy);
            if (textedit_click(cx, cy)) return 1;
        }
        if (textedit_event(ev)) return 1;
    }
    if (ev->type == SDL_EVENT_MOUSE_MOTION) {
        to_game(ev->motion.x, ev->motion.y, &gx, &gy);
        s_hover = hit(gx, gy);
        s_gx1 = gx, s_gy1 = gy;
        if (s_drag == 1) {
            int n, dx = (int)lroundf(gx - s_gx0), dy = (int)lroundf(gy - s_gy0);

            lay_entries(&n);
            snap(&dx, &dy);
            for (int i = 0; i < n && i < MAXN; i++) {
                LayEntry *m = entry(i);

                if (s_set[i]) m->x = s_start[i].x + dx, m->y = s_start[i].y + dy, m->pos = 1;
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
        if (ev->button.clicks >= 2 && (i = hit(gx, gy)) >= 0 && textedit_can(entry(i))) { /* a double click edits the text */
            pick_only(i);
            s_drag = 0;
            textedit_begin(entry(i));
            return 1;
        }
        for (i = 0; i < n && i < MAXN; i++) {
            s_start[i].x = entry(i)->x, s_start[i].y = entry(i)->y, s_start[i].w = entry(i)->w;
            s_box0[i].x = entry(i)->rx, s_box0[i].y = entry(i)->ry, s_box0[i].w = entry(i)->rw, s_box0[i].h = entry(i)->rh;
        }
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
        s_ngx = s_ngy = 0;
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
        if (ctrl && k == SDLK_S) {
            save_now();
            return 1;
        }
        if (ctrl && (k == SDLK_PLUS || k == SDLK_EQUALS || k == SDLK_KP_PLUS || k == SDLK_MINUS || k == SDLK_KP_MINUS)) {
            int n, up = k == SDLK_PLUS || k == SDLK_EQUALS || k == SDLK_KP_PLUS;

            lay_entries(&n);
            begin();
            for (int i = 0; i < n && i < MAXN; i++) { /* a text's size, in percent; 5 a press, Shift 1 */
                LayEntry *m = entry(i);

                if (s_set[i] && m->text) m->w = SDL_clamp((m->w > 0 ? m->w : 100) + (up ? 1 : -1) * (shift ? 1 : 5), 30, 300), m->pos = 1;
            }
            commit();
            return 1;
        }
        if (ctrl) return 0;
        if (k == SDLK_G) {
            if (!ev->key.repeat) s_kids = !s_kids;
            return 1;
        }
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
            else save_now();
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
    SDL_FRect band = {0, 196, 320, 44};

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
    if (s_drag != 1 && c > 0) guides_now();
    else if (s_drag != 1) s_ngx = s_ngy = 0;
    /* aligned in X and in Y: magenta with another element or the screen, green with a container (over its stretch only) */
    for (int i = 0; i < s_ngx; i++) {
        SDL_SetRenderDrawColor(r, s_gui_x[i].kind ? 90 : 255, s_gui_x[i].kind ? 255 : 60, s_gui_x[i].kind ? 120 : 220, 230);
        SDL_RenderLine(r, (float)s_gui_x[i].pos, (float)s_gui_x[i].lo, (float)s_gui_x[i].pos, (float)s_gui_x[i].hi);
    }
    for (int i = 0; i < s_ngy; i++) {
        SDL_SetRenderDrawColor(r, s_gui_y[i].kind ? 90 : 255, s_gui_y[i].kind ? 255 : 60, s_gui_y[i].kind ? 120 : 220, 230);
        SDL_RenderLine(r, (float)s_gui_y[i].lo, (float)s_gui_y[i].pos, (float)s_gui_y[i].hi, (float)s_gui_y[i].pos);
    }
    textedit_draw(r);
    if (s_drag == 3) {
        SDL_FRect m = {fminf(s_gx0, s_gx1), fminf(s_gy0, s_gy1), fabsf(s_gx1 - s_gx0), fabsf(s_gy1 - s_gy0)};

        SDL_SetRenderDrawColor(r, 255, 255, 255, 200);
        SDL_RenderRect(r, &m);
    }
    SDL_SetRenderDrawColor(r, 0, 0, 0, 215);
    SDL_RenderFillRect(r, &band);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    if (textedit_active()) {
        SDL_SetRenderDrawColor(r, 255, 230, 0, 255);
        text(r, 2, 198, textedit_line(0));
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        text(r, 2, 207, textedit_line(1));
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
        return;
    }
    if (s_saved != 0 && SDL_GetTicks() - s_saved < 2500) {
        SDL_SetRenderDrawColor(r, 120, 255, 120, 255);
        text(r, 2, 198, "GUARDADO en data/retrad/layout.txt");
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    } else {
        text(r, 2, 198, "Ctrl+S guarda (tambien solo) | clic / recuadro");
    }
    text(r, 2, 205, "L R T B H V alinea | D reparte | Ctrl +/- tamano");
    {
        const char *par = c == 1 && s_prim >= 0 && s_prim < n ? parent_of(e[s_prim].id) : NULL;
        int shown = 0;

        for (int i = 0; par != NULL && i < n; i++) {
            if (strcmp(e[i].id, par) == 0 && lay_visible(&e[i]) && lay_visible(&e[s_prim])) {
                snprintf(line, sizeof line, "en %s: izq %d arr %d der %d aba %d", par, e[s_prim].rx - e[i].rx, e[s_prim].ry - e[i].ry,
                         e[i].rx + e[i].rw - (e[s_prim].rx + e[s_prim].rw), e[i].ry + e[i].rh - (e[s_prim].ry + e[s_prim].rh));
                SDL_SetRenderDrawColor(r, 255, 60, 220, 255);
                text(r, 2, 212, line);
                SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
                shown = 1;
            }
        }
        if (!shown) {
            snprintf(line, sizeof line, "G: panel elige lo que lleva (%s) | verde = contenedor", s_kids ? "si" : "no");
            text(r, 2, 212, line);
        }
    }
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
        if (pick->w > 0) snprintf(line + strlen(line), sizeof line - strlen(line), pick->text ? "  tamano=%d%%" : "  ancho=%d%%", pick->w);
        text(r, 2, 233, line);
    } else {
        text(r, 2, 226, "celeste = texto, naranja = sprite");
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}
#endif
