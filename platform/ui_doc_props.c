/* The UI documents' properties (ui_doc_int.h): the keys each element type takes, and the plain ones read into UiProps. */
#include <SDL3/SDL.h>
#include <string.h>
#include "ui_doc_int.h"

const char *const UI_TYPES[] = {"group", "rect", "shape", "line", "image", "nine", "bar", "arc", "text", "number", "use", "repeat", NULL};

#define COMMON "id", "name", "type", "x", "y", "w", "h", "anchor", "stretch", "pivot", "rotation", "scale", "opacity", "visible", "z", "clip", "x_bind", "y_bind", \
               "states", "transition", "anim", "comment"
#define TEXTK "font", "size", "color", "align", "valign", "line_spacing", "tracking", "overflow", "shadow", "outline"
static const char *const K_GROUP[] = {COMMON, "children", "layout", "gap", "padding", "align_items", "cols", NULL};
static const char *const K_RECT[] = {COMMON, "children", "fill", "radius", "border", "shadow", "glow", NULL};
static const char *const K_SHAPE[] = {COMMON, "children", "points", "preset", "cut", "corners", "fill", "border", "shadow", "glow", NULL};
static const char *const K_LINE[] = {COMMON, "to", "width", "color", "dash", NULL};
static const char *const K_IMAGE[] = {COMMON, "src", "bind", "frame", "frames", "tint", "flip", "fit", "filter", "frame_anim", "cut", "corners", NULL};
static const char *const K_NINE[] = {COMMON, "children", "src", "slice", "hollow", "tile", "tint", "filter", "frame", "frames", "frame_anim", "text", "font", "size", "tracking", "max_w", NULL};
static const char *const K_BAR[] = {COMMON, "bind", "max", "dir", "fill", "track", "segments", "seg_gap", "trail", "thresholds", "radius", "border", NULL};
static const char *const K_ARC[] = {COMMON, "bind", "max", "start", "end", "thickness", "fill", "track", NULL};
static const char *const K_TEXT[] = {COMMON, "text", TEXTK, NULL};
static const char *const K_NUMBER[] = {COMMON, "bind", "digits", "sep", "roll", TEXTK, NULL};
static const char *const K_USE[] = {COMMON, "component", "params", "override", NULL};
static const char *const K_REPEAT[] = {COMMON, "list", "max", "component", "params", "layout", "gap", "padding", "align_items", "cols", NULL};
const char *const *const doc_keys[] = {K_GROUP, K_RECT, K_SHAPE, K_LINE, K_IMAGE, K_NINE, K_BAR, K_ARC, K_TEXT, K_NUMBER, K_USE, K_REPEAT};

const char *const *ui_type_keys(const char *type) {
    int i;

    for (i = 0; UI_TYPES[i] != NULL; i++) {
        if (strcmp(UI_TYPES[i], type) == 0) return doc_keys[i];
    }
    return NULL;
}

int doc_in_keys(const char *const *keys, const char *k) {
    for (; *keys != NULL; keys++) {
        if (strcmp(*keys, k) == 0) return 1;
    }
    return 0;
}

static int font_of(Ctx *c, Json *v, int *out) {
    char buf[64];
    const char *s = doc_gstr(c, v, buf, sizeof buf);
    int i;

    for (i = 0; s != NULL && i < c->t->nfont; i++) {
        if (strcmp(c->t->font[i].id, s) == 0) return *out = i, 1;
    }
    ERR(c, "%s: %s: font: '%s' is not one of theme.json's fonts", c->file, c->path, s ? s : "?");
    return 0;
}

static const char *const ANCHORS[] = {"tl", "tc", "tr", "cl", "c", "cr", "bl", "bc", "br", NULL};

/* The plain properties of obj into p (a state's set uses the same, over a copy of the base) */
int doc_props(Ctx *c, Json *obj, int type, UiProps *p) {
    Json *m;
    int ok = 1;

    for (m = obj->child; m != NULL; m = m->next) {
        const char *k = m->key;
        Json *v = doc_val(c, m);
        uint8_t b;

        if (!doc_in_keys(doc_keys[type], k)) {
            ERR(c, "%s: %s: unknown property '%s' for a %s", c->file, c->path, k, UI_TYPES[type]);
            ok = 0;
            continue;
        }
        if (v == NULL) continue;
#define IS(s) (strcmp(k, s) == 0)
        if (IS("x")) ok &= doc_num(c, v, k, &p->x, &p->xpct);
        else if (IS("y")) ok &= doc_num(c, v, k, &p->y, &p->ypct);
        else if (IS("w")) ok &= doc_num(c, v, k, &p->w, &p->wpct);
        else if (IS("h")) ok &= doc_num(c, v, k, &p->h, &p->hpct);
        else if (IS("anchor")) ok &= doc_pick(c, v, k, ANCHORS, &p->anchor);
        else if (IS("stretch")) {
            static const char *const S[] = {"none", "x", "y", "xy", NULL};

            ok &= doc_pick(c, v, k, S, &b);
            p->stretch_x = b & 1, p->stretch_y = (b >> 1) & 1;
        } else if (IS("pivot")) ok &= doc_nums(c, v, k, p->pivot, 2, 0);
        else if (IS("rotation")) ok &= doc_num(c, v, k, &p->rot, NULL);
        else if (IS("scale")) ok &= doc_nums(c, v, k, p->scale, 2, 1);
        else if (IS("opacity")) ok &= doc_num(c, v, k, &p->opacity, NULL);
        else if (IS("visible")) {
            if (v->type == 'b') p->visible = (uint8_t)(v->num != 0);
        } else if (IS("z")) {
            float z;
            ok &= doc_num(c, v, k, &z, NULL);
            p->z = (int)z;
        } else if (IS("clip")) ok &= doc_boolv(c, v, k, &p->clip);
        else if (IS("fill")) ok &= doc_paint(c, v, k, &p->fill);
        else if (IS("track")) ok &= doc_paint(c, v, k, &p->track);
        else if (IS("radius")) ok &= doc_nums(c, v, k, p->radius, 4, 1);
        else if (IS("border")) {
            if (v->type != '[' || json_len(v) != 2) ok = 0, ERR(c, "%s: %s: border: [width, colour] expected", c->file, c->path);
            else ok &= doc_num(c, json_at(v, 0), k, &p->border_w, NULL) && doc_color(c, json_at(v, 1), k, &p->border_c);
        } else if (IS("shadow") && type != N_TEXT && type != N_NUMBER) ok &= doc_shadow(c, v, k, &p->shadow);
        else if (IS("shadow")) ok &= doc_shadow(c, v, k, &p->tshadow);
        else if (IS("glow")) ok &= doc_shadow(c, v, k, &p->glow);
        else if (IS("layout")) {
            static const char *const L[] = {"none", "row", "column", "grid", "stack", NULL};
            ok &= doc_pick(c, v, k, L, &p->layout);
        } else if (IS("align_items")) {
            static const char *const A[] = {"start", "center", "end", NULL};
            ok &= doc_pick(c, v, k, A, &p->lalign);
        } else if (IS("gap")) ok &= doc_num(c, v, k, &p->gap, NULL);
        else if (IS("padding")) ok &= doc_nums(c, v, k, p->pad, 4, 1);
        else if (IS("cols")) {
            float f;
            ok &= doc_num(c, v, k, &f, NULL);
            p->cols = (int)f;
        } else if (IS("points")) {
            int i, n = json_len(v);

            if (v->type != '[' || n < 3 || n > UI_MAX_PTS) {
                ERR(c, "%s: %s: points: 3 to %d [x, y] expected", c->file, c->path, UI_MAX_PTS);
                ok = 0;
            } else {
                for (i = 0; i < n; i++) ok &= doc_nums(c, json_at(v, i), k, p->pts[i], 2, 0);
                p->npts = n, p->preset = 0;
            }
        } else if (IS("preset")) {
            static const char *const P[] = {"polygon", "cut-corner", "chevron", "parallelogram", NULL};
            ok &= doc_pick(c, v, k, P, &p->preset);
        } else if (IS("cut")) ok &= doc_num(c, v, k, &p->cut, NULL);
        else if (IS("corners")) {
            char buf[16];
            const char *s = doc_gstr(c, v, buf, sizeof buf);

            p->corners = 0;
            if (s == NULL) ok = 0;
            else {
                if (strstr(s, "tl")) p->corners |= 1;
                if (strstr(s, "tr")) p->corners |= 2;
                if (strstr(s, "br")) p->corners |= 4;
                if (strstr(s, "bl")) p->corners |= 8;
            }
        } else if (IS("to")) ok &= doc_nums(c, v, k, p->to, 2, 0);
        else if (IS("width")) ok &= doc_num(c, v, k, &p->line_w, NULL);
        else if (IS("dash")) ok &= doc_nums(c, v, k, p->dash, 2, 0);
        else if (IS("color")) ok &= doc_color(c, v, k, &p->color);
        else if (IS("src")) {
            char buf[256];
            const char *s = doc_gstr(c, v, buf, sizeof buf);

            if (s == NULL) ok = 0, ERR(c, "%s: %s: src: a path expected", c->file, c->path);
            else if ((p->img = doc_image(c, s, k)) == NULL) ok = 0;
            else if (strncmp(s, "disc:", 5) == 0) p->nearest = 1;
        } else if (IS("frame") && v->type == 'n') p->frame = (int)v->num;
        else if (IS("frame")) {
        } else if (IS("frames")) {
            Json *gr = v->type == '{' ? doc_get(c, v, "grid") : NULL;

            if (gr != NULL) {
                float cr[2];
                int i, cols, rows;

                if (!doc_nums(c, gr, k, cr, 2, 0) || p->img == NULL || cr[0] < 1 || cr[1] < 1 || cr[0] * cr[1] > UI_MAX_FRAMES) {
                    ERR(c, "%s: %s: frames: grid [cols, rows] needs src first and at most %d cells", c->file, c->path, UI_MAX_FRAMES);
                    ok = 0;
                } else {
                    cols = (int)cr[0], rows = (int)cr[1];
                    p->nframes = cols * rows;
                    p->frames = doc_frames_pool(c, p->nframes);
                    for (i = 0; p->frames && i < p->nframes; i++) {
                        p->frames[i][0] = (float)(i % cols) * p->img->w / cols, p->frames[i][1] = (float)(i / cols) * p->img->h / rows;
                        p->frames[i][2] = (float)p->img->w / cols, p->frames[i][3] = (float)p->img->h / rows;
                    }
                }
            } else if (v->type == '[' && json_len(v) >= 1 && json_len(v) <= UI_MAX_FRAMES) {
                int i;

                p->nframes = json_len(v);
                p->frames = doc_frames_pool(c, p->nframes);
                for (i = 0; p->frames && i < p->nframes; i++) ok &= doc_nums(c, json_at(v, i), k, p->frames[i], 4, 0);
            } else {
                ERR(c, "%s: %s: frames: {\"grid\": [cols, rows]} or a list of [x, y, w, h]", c->file, c->path);
                ok = 0;
            }
        } else if (IS("tint")) ok &= doc_color(c, v, k, &p->tint);
        else if (IS("flip")) {
            static const char *const F[] = {"none", "x", "y", "xy", NULL};

            if (v->type == 'b') p->flip_x = (uint8_t)(v->num != 0);
            else {
                ok &= doc_pick(c, v, k, F, &b);
                p->flip_x = b & 1, p->flip_y = (b >> 1) & 1;
            }
        } else if (IS("fit")) {
            static const char *const F[] = {"stretch", "contain", "cover", "none", NULL};
            ok &= doc_pick(c, v, k, F, &p->fit);
        } else if (IS("filter")) {
            static const char *const F[] = {"linear", "nearest", NULL};
            ok &= doc_pick(c, v, k, F, &p->nearest);
        } else if (IS("frame_anim")) {
            float f[2];

            ok &= doc_nums(c, v, k, f, 2, 0);
            p->frame_count = (int)f[0], p->frame_fps = f[1];
        } else if (IS("slice")) ok &= doc_nums(c, v, k, p->slice, 4, 1);
        else if (IS("hollow")) ok &= doc_boolv(c, v, k, &p->hollow);
        else if (IS("tile")) ok &= doc_boolv(c, v, k, &p->tile);
        else if (IS("dir")) {
            static const char *const D[] = {"ltr", "rtl", "ttb", "btt", NULL};
            ok &= doc_pick(c, v, k, D, &p->dir);
        } else if (IS("segments")) {
            float f;
            ok &= doc_num(c, v, k, &f, NULL);
            p->segments = (int)f;
        } else if (IS("seg_gap")) ok &= doc_num(c, v, k, &p->seg_gap, NULL);
        else if (IS("trail")) {
            if (v->type != '{') ok = 0, ERR(c, "%s: %s: trail: {delay, time, fill} expected", c->file, c->path);
            else {
                p->trail_on = 1, p->trail_delay = 0.3f, p->trail_time = 0.4f;
                doc_num(c, doc_get(c, v, "delay"), k, &p->trail_delay, NULL);
                doc_num(c, doc_get(c, v, "time"), k, &p->trail_time, NULL);
                ok &= doc_paint(c, doc_get(c, v, "fill"), k, &p->trail_fill);
            }
        } else if (IS("thresholds")) {
            int i, n = json_len(v);

            if (v->type != '[' || n > 4) ok = 0, ERR(c, "%s: %s: thresholds: up to 4 {below, fill}", c->file, c->path);
            else {
                p->nthr = n;
                for (i = 0; i < n; i++) {
                    Json *th = doc_val(c, json_at(v, i));

                    ok &= th != NULL && th->type == '{' && doc_num(c, doc_get(c, th, "below"), k, &p->thr[i].below, NULL) && doc_paint(c, doc_get(c, th, "fill"), k, &p->thr[i].fill);
                }
            }
        } else if (IS("start")) ok &= doc_num(c, v, k, &p->a0, NULL);
        else if (IS("end")) ok &= doc_num(c, v, k, &p->a1, NULL);
        else if (IS("thickness")) ok &= doc_num(c, v, k, &p->thick, NULL);
        else if (IS("font")) ok &= font_of(c, v, &p->font);
        else if (IS("size")) ok &= doc_num(c, v, k, &p->size, NULL);
        else if (IS("max_w")) ok &= doc_num(c, v, k, &p->maxw, NULL);
        else if (IS("align")) {
            static const char *const A[] = {"left", "center", "right", NULL};
            ok &= doc_pick(c, v, k, A, &p->align);
        } else if (IS("valign")) {
            static const char *const A[] = {"top", "center", "bottom", NULL};
            ok &= doc_pick(c, v, k, A, &p->valign);
        } else if (IS("overflow")) {
            static const char *const O[] = {"visible", "clip", "wrap", "marquee", NULL};
            ok &= doc_pick(c, v, k, O, &p->overflow);
        } else if (IS("line_spacing")) ok &= doc_num(c, v, k, &p->line_sp, NULL);
        else if (IS("tracking")) ok &= doc_num(c, v, k, &p->tracking, NULL);
        else if (IS("outline")) {
            if (v->type != '[' || json_len(v) != 2) ok = 0, ERR(c, "%s: %s: outline: [width, colour] expected", c->file, c->path);
            else ok &= doc_num(c, json_at(v, 0), k, &p->outline_w, NULL) && doc_color(c, json_at(v, 1), k, &p->outline_c);
        } else if (IS("digits")) {
            float f;
            ok &= doc_num(c, v, k, &f, NULL);
            p->digits = (int)f;
        } else if (IS("sep")) ok &= doc_boolv(c, v, k, &p->sep);
        else if (IS("roll")) ok &= doc_num(c, v, k, &p->roll, NULL);
#undef IS
    }
    return ok;
}
