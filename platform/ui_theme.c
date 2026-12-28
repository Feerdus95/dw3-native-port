/* The UI theme's API glue (ui.h): lifetime, screens, hit testing, binding names. The load is ui_doc.c's, the drawing ui_frame.c's. */
#include <SDL3/SDL.h>
#include <math.h>
#include <string.h>
#include "ui_frame_int.h"

void fr_screen_range(const UiTheme *t, int s, int *a, int *b) {
    *a = t->screen[s].root;
    *b = s + 1 < t->nscreen ? t->screen[s + 1].root : t->nnode;
}

int fr_screen_active(const UiTheme *t, int s) {
    return t->screen[s].shown || t->screen[s].show_t < t->screen[s].hide_dur;
}

/* --- lifetime and screens --- */
void ui_drawlist_init(UiDrawList *d, int cap_v, int cap_b) {
    SDL_memset(d, 0, sizeof *d);
    d->v = SDL_malloc(sizeof *d->v * cap_v);
    d->b = SDL_malloc(sizeof *d->b * cap_b);
    d->cap_v = d->v ? cap_v : 0, d->cap_b = d->b ? cap_b : 0;
}

void ui_drawlist_free(UiDrawList *d) {
    SDL_free(d->v);
    SDL_free(d->b);
    SDL_memset(d, 0, sizeof *d);
}

static void tex_free(UiTex *tx) {
    if (tx == NULL) return;
    if (ui_tex_freed) ui_tex_freed(tx);
    SDL_free(tx->px);
    SDL_free(tx->pal); /* (and ix) */
    SDL_free(tx);
}

void ui_theme_free(UiTheme *t) {
    int i;

    if (t == NULL) return;
    for (i = 0; i < t->nexpr; i++) SDL_free(t->expr[i].str);
    for (i = 0; i < t->nseg; i++) SDL_free(t->seg[i].lit);
    for (i = 0; i < t->ntex; i++) tex_free(t->tex[i]), SDL_free(t->tex_path[i]);
    for (i = 0; i < t->ngrad; i++) tex_free(t->grad[i]);
    for (i = 0; i < t->nfpool; i++) SDL_free(t->fpool[i]);
    ui_fonts_free(t);
    SDL_free(t->node);
    SDL_free(t->expr);
    SDL_free(t->seg);
    SDL_free(t->state);
    SDL_free(t->anim);
    SDL_free(t);
}

const char *ui_theme_id(const UiTheme *t) {
    return t->id;
}

int ui_screen_count(const UiTheme *t) {
    return t->nscreen;
}

const char *ui_screen_name(const UiTheme *t, int i) {
    return i >= 0 && i < t->nscreen ? t->screen[i].name : "";
}

int ui_screen_find(const UiTheme *t, const char *name) {
    int i;

    for (i = 0; i < t->nscreen; i++) {
        if (strcmp(t->screen[i].name, name) == 0) return i;
    }
    return -1;
}

/* ends a hide at once: the screen is hidden without playing its hide animations (another screen takes its place) */
void ui_screen_cut(UiTheme *t, int s) {
    int i, a, b;

    if (s < 0 || s >= t->nscreen || !fr_screen_active(t, s)) return;
    ui_screen_show(t, s, 0);
    t->screen[s].hide_dur = 0;
    fr_screen_range(t, s, &a, &b);
    for (i = 0; i < t->nanim; i++) {
        if (t->anim[i].node >= a && t->anim[i].node < b && t->anim[i].trigger == TR_HIDE) t->anim[i].running = 0;
    }
}

/* shown, or still playing its hide animations */
int ui_screen_active(const UiTheme *t, int s) {
    return s >= 0 && s < t->nscreen && fr_screen_active(t, s);
}

int ui_screen_shown(const UiTheme *t, int s) {
    return s >= 0 && s < t->nscreen && t->screen[s].shown;
}

void ui_screen_show(UiTheme *t, int s, int on) {
    UiScreen *sr;
    int i, a, b;

    if (s < 0 || s >= t->nscreen) return;
    sr = &t->screen[s];
    on = on != 0;
    if (sr->shown == on) return;
    sr->shown = on, sr->show_t = 0;
    fr_screen_range(t, s, &a, &b);
    if (on) {
        for (i = a; i < b; i++) t->node[i].ch_init = 0;
        sr->hide_dur = 0;
    }
    for (i = 0; i < t->nanim; i++) {
        UiAnim *an = &t->anim[i];

        if (an->node < a || an->node >= b) continue;
        if (an->trigger == TR_SHOW) an->running = on, an->time = 0;
        if (an->trigger == TR_WHEN && an->out > 0 && on) an->time = 0;
        if (an->trigger == TR_HIDE) {
            an->running = !on, an->time = 0;
            if (!on && an->dur > sr->hide_dur) sr->hide_dur = an->dur;
        }
    }
}

void ui_view_from_window(int win_w, int win_h, int wide, int integer_scale, UiView *v) {
    float aspect = wide ? 16.0f / 9.0f : 4.0f / 3.0f, w, h;

    if (win_h <= 0 || win_w <= 0) {
        SDL_memset(v, 0, sizeof *v);
        return;
    }
    if ((float)win_w / win_h > aspect) h = (float)win_h, w = h * aspect;
    else w = (float)win_w, h = w / aspect;
    if (integer_scale && h >= 240) {
        float s = floorf(h / 240);

        h = 240 * s, w = h * aspect;
    }
    v->w = w, v->h = h, v->x = floorf((win_w - w) / 2), v->y = floorf((win_h - h) / 2);
    v->win_w = win_w, v->win_h = win_h, v->wide = wide;
}

/* --- the editor's --- */
int ui_hit(const UiTheme *t, int screen, float px, float py, UiHit *hits, int max) {
    int a, b, i, n = 0;

    if (screen < 0 || screen >= t->nscreen) return 0;
    fr_screen_range(t, screen, &a, &b);
    for (i = a; i < b; i++) {
        const UiNode *nd = &t->node[i];
        int j, at;

        if (nd->drawn != t->frame || !nd->shown) continue;
        if (px < nd->box[0] || py < nd->box[1] || px >= nd->box[0] + nd->box[2] || py >= nd->box[1] + nd->box[3]) continue;
        for (at = 0; at < n && t->node[hits[at].node].seq > nd->seq; at++) { /* drawn last = on top = first */
        }
        if (at >= max) continue;
        for (j = SDL_min(n, max - 1); j > at; j--) hits[j] = hits[j - 1];
        hits[at].node = i, SDL_memcpy(hits[at].box, nd->box, sizeof hits[at].box);
        if (n < max) n++;
    }
    return n;
}

int ui_node_box(const UiTheme *t, int node, float box[4]) {
    if (node < 0 || node >= t->nnode || t->node[node].drawn != t->frame || !t->node[node].shown) return 0;
    SDL_memcpy(box, t->node[node].box, 4 * sizeof(float));
    return 1;
}

const char *ui_node_path(const UiTheme *t, int node, char *buf, int n) {
    int chain[UI_MAX_DEPTH + 2], d = 0, i, o = 0;

    buf[0] = 0;
    if (node < 0 || node >= t->nnode) return buf;
    for (i = node; i >= 0 && t->node[i].parent >= 0 && d < UI_MAX_DEPTH + 2; i = t->node[i].parent) chain[d++] = i;
    while (d-- > 0) o += SDL_snprintf(buf + o, o < n ? (size_t)(n - o) : 0, "%s%s", o ? "/" : "", t->node[chain[d]].id);
    return buf;
}

int ui_node_find(const UiTheme *t, int screen, const char *path) {
    int n, i = 0;

    if (screen < 0 || screen >= t->nscreen) return -1;
    n = t->screen[screen].root;
    while (*path != 0) {
        char id[64];
        int l = 0, c;

        while (*path != 0 && *path != '/' && l < (int)sizeof id - 1) id[l++] = *path++;
        id[l] = 0;
        if (*path == '/') path++;
        for (c = t->node[n].child; c >= 0 && strcmp(t->node[c].id, id) != 0; c = t->node[c].next) {
        }
        if (c < 0) return -1;
        n = c, i++;
    }
    return i > 0 ? n : -1;
}

float ui_screen_canvas_h(const UiTheme *t, int screen) {
    return screen >= 0 && screen < t->nscreen ? t->screen[screen].ch : 240;
}

/* "tech.list[3].name" -> the def "tech.list[].name" and idx {3} */
int ui_binding_parse(const UiProvider *p, const char *name, int idx[2]) {
    char g[160];
    int o = 0, ni = 0, i;

    idx[0] = idx[1] = 0;
    for (; *name && o < (int)sizeof g - 3; name++) {
        if (*name == '[') {
            char *end;
            long v = SDL_strtol(name + 1, &end, 10);

            if (end == name + 1 || *end != ']' || ni >= 2) return -1;
            idx[ni++] = (int)v;
            g[o++] = '[', g[o++] = ']';
            name = end;
        } else {
            g[o++] = *name;
        }
    }
    g[o] = 0;
    for (i = 0; p != NULL && i < p->ndefs; i++) {
        if (strcmp(p->defs[i].name, g) == 0) return i;
    }
    return -1;
}
