/* The UI documents' properties (ui_doc_int.h): the keys each element type takes, and the plain ones read into UiProps. */
#include <SDL3/SDL.h>
#include <stddef.h>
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

/* How a plain property is read. One that needs more than its place in UiProps is code, in special() */
enum { P_NUM, P_PCT, P_INT, P_NUMS, P_SPREAD, P_PICK, P_BOOL, P_COLOR, P_PAINT, P_SHADOW, P_STROKE };

typedef struct {
    const char *key;
    uint8_t how;
    uint8_t n;                /* P_NUMS: how many numbers; P_SPREAD: the same, or one for all of them */
    uint16_t at;              /* its place in UiProps */
    uint16_t at2;             /* P_PCT: the percent flag's; P_STROKE, [width, colour]: the colour's */
    const char *const *names; /* P_PICK: the value is the index of the one given */
} Prop;

#define AT(f) .at = offsetof(UiProps, f)
#define AT2(f) .at2 = offsetof(UiProps, f)
#define NAMES(...) .names = (const char *const[]){__VA_ARGS__, NULL}

static const Prop PROPS[] = {
    /* the box */
    {"x", P_PCT, AT(x), AT2(xpct)},
    {"y", P_PCT, AT(y), AT2(ypct)},
    {"w", P_PCT, AT(w), AT2(wpct)},
    {"h", P_PCT, AT(h), AT2(hpct)},
    {"anchor", P_PICK, AT(anchor), NAMES("tl", "tc", "tr", "cl", "c", "cr", "bl", "bc", "br")},
    {"pivot", P_NUMS, 2, AT(pivot)},
    {"rotation", P_NUM, AT(rot)},
    {"scale", P_SPREAD, 2, AT(scale)},
    {"opacity", P_NUM, AT(opacity)},
    {"z", P_INT, AT(z)},
    {"clip", P_BOOL, AT(clip)},
    /* paint */
    {"fill", P_PAINT, AT(fill)},
    {"track", P_PAINT, AT(track)},
    {"radius", P_SPREAD, 4, AT(radius)},
    {"border", P_STROKE, AT(border_w), AT2(border_c)},
    {"shadow", P_SHADOW, AT(shadow)}, /* a text's is tshadow (doc_props) */
    {"glow", P_SHADOW, AT(glow)},
    /* group layout */
    {"layout", P_PICK, AT(layout), NAMES("none", "row", "column", "grid", "stack")},
    {"align_items", P_PICK, AT(lalign), NAMES("start", "center", "end")},
    {"gap", P_NUM, AT(gap)},
    {"padding", P_SPREAD, 4, AT(pad)},
    {"cols", P_INT, AT(cols)},
    /* shape, line */
    {"preset", P_PICK, AT(preset), NAMES("polygon", "cut-corner", "chevron", "parallelogram")},
    {"cut", P_NUM, AT(cut)},
    {"to", P_NUMS, 2, AT(to)},
    {"width", P_NUM, AT(line_w)},
    {"dash", P_NUMS, 2, AT(dash)},
    {"color", P_COLOR, AT(color)},
    /* image, nine */
    {"tint", P_COLOR, AT(tint)},
    {"fit", P_PICK, AT(fit), NAMES("stretch", "contain", "cover", "none")},
    {"filter", P_PICK, AT(nearest), NAMES("linear", "nearest")},
    {"slice", P_SPREAD, 4, AT(slice)},
    {"hollow", P_BOOL, AT(hollow)},
    {"tile", P_BOOL, AT(tile)},
    {"max_w", P_NUM, AT(maxw)},
    /* bar, arc */
    {"dir", P_PICK, AT(dir), NAMES("ltr", "rtl", "ttb", "btt")},
    {"segments", P_INT, AT(segments)},
    {"seg_gap", P_NUM, AT(seg_gap)},
    {"start", P_NUM, AT(a0)},
    {"end", P_NUM, AT(a1)},
    {"thickness", P_NUM, AT(thick)},
    /* text, number */
    {"size", P_NUM, AT(size)},
    {"align", P_PICK, AT(align), NAMES("left", "center", "right")},
    {"valign", P_PICK, AT(valign), NAMES("top", "center", "bottom")},
    {"overflow", P_PICK, AT(overflow), NAMES("visible", "clip", "wrap", "marquee")},
    {"line_spacing", P_NUM, AT(line_sp)},
    {"tracking", P_NUM, AT(tracking)},
    {"outline", P_STROKE, AT(outline_w), AT2(outline_c)},
    {"digits", P_INT, AT(digits)},
    {"sep", P_BOOL, AT(sep)},
    {"roll", P_NUM, AT(roll)},
};

static const Prop *plain_of(const char *k) {
    size_t i;

    for (i = 0; i < SDL_arraysize(PROPS); i++) {
        if (strcmp(PROPS[i].key, k) == 0) return &PROPS[i];
    }
    return NULL;
}

static int plain(Ctx *c, Json *v, const Prop *r, UiProps *p) {
    const char *k = r->key;
    void *at = (uint8_t *)p + r->at, *at2 = (uint8_t *)p + r->at2;

    switch (r->how) {
    case P_NUM: return doc_num(c, v, k, at, NULL);
    case P_PCT: return doc_num(c, v, k, at, at2);
    case P_INT: {
        float f;
        int ok = doc_num(c, v, k, &f, NULL);

        *(int *)at = (int)f;
        return ok;
    }
    case P_NUMS: return doc_nums(c, v, k, at, r->n, 0);
    case P_SPREAD: return doc_nums(c, v, k, at, r->n, 1);
    case P_PICK: return doc_pick(c, v, k, r->names, at);
    case P_BOOL: return doc_boolv(c, v, k, at);
    case P_COLOR: return doc_color(c, v, k, at);
    case P_PAINT: return doc_paint(c, v, k, at);
    case P_SHADOW: return doc_shadow(c, v, k, at);
    default: /* P_STROKE */
        if (v->type != '[' || json_len(v) != 2) {
            ERR(c, "%s: %s: %s: [width, colour] expected", c->file, c->path, k);
            return 0;
        }
        return doc_num(c, json_at(v, 0), k, at, NULL) && doc_color(c, json_at(v, 1), k, at2);
    }
}

static int points(Ctx *c, Json *v, const char *k, UiProps *p) {
    int i, n = json_len(v), ok = 1;

    if (v->type != '[' || n < 3 || n > UI_MAX_PTS) {
        ERR(c, "%s: %s: points: 3 to %d [x, y] expected", c->file, c->path, UI_MAX_PTS);
        return 0;
    }
    for (i = 0; i < n; i++) ok &= doc_nums(c, json_at(v, i), k, p->pts[i], 2, 0);
    p->npts = n, p->preset = 0;
    return ok;
}

static int corners(Ctx *c, Json *v, UiProps *p) {
    char buf[16];
    const char *s = doc_gstr(c, v, buf, sizeof buf);

    p->corners = 0;
    if (s == NULL) return 0;
    if (strstr(s, "tl")) p->corners |= 1;
    if (strstr(s, "tr")) p->corners |= 2;
    if (strstr(s, "br")) p->corners |= 4;
    if (strstr(s, "bl")) p->corners |= 8;
    return 1;
}

static int src(Ctx *c, Json *v, const char *k, UiProps *p) {
    char buf[256];
    const char *s = doc_gstr(c, v, buf, sizeof buf);

    if (s == NULL) {
        ERR(c, "%s: %s: src: a path expected", c->file, c->path);
        return 0;
    }
    if ((p->img = doc_image(c, s, k)) == NULL) return 0;
    if (strncmp(s, "disc:", 5) == 0) p->nearest = 1;
    return 1;
}

static int frames(Ctx *c, Json *v, const char *k, UiProps *p) {
    Json *gr = v->type == '{' ? doc_get(c, v, "grid") : NULL;
    int i, ok = 1;

    if (gr != NULL) {
        float cr[2];
        int cols, rows;

        if (!doc_nums(c, gr, k, cr, 2, 0) || p->img == NULL || cr[0] < 1 || cr[1] < 1 || cr[0] * cr[1] > UI_MAX_FRAMES) {
            ERR(c, "%s: %s: frames: grid [cols, rows] needs src first and at most %d cells", c->file, c->path, UI_MAX_FRAMES);
            return 0;
        }
        cols = (int)cr[0], rows = (int)cr[1];
        p->nframes = cols * rows;
        p->frames = doc_frames_pool(c, p->nframes);
        for (i = 0; p->frames && i < p->nframes; i++) {
            p->frames[i][0] = (float)(i % cols) * p->img->w / cols, p->frames[i][1] = (float)(i / cols) * p->img->h / rows;
            p->frames[i][2] = (float)p->img->w / cols, p->frames[i][3] = (float)p->img->h / rows;
        }
        return 1;
    }
    if (v->type != '[' || json_len(v) < 1 || json_len(v) > UI_MAX_FRAMES) {
        ERR(c, "%s: %s: frames: {\"grid\": [cols, rows]} or a list of [x, y, w, h]", c->file, c->path);
        return 0;
    }
    p->nframes = json_len(v);
    p->frames = doc_frames_pool(c, p->nframes);
    for (i = 0; p->frames && i < p->nframes; i++) ok &= doc_nums(c, json_at(v, i), k, p->frames[i], 4, 0);
    return ok;
}

static int trail(Ctx *c, Json *v, const char *k, UiProps *p) {
    if (v->type != '{') {
        ERR(c, "%s: %s: trail: {delay, time, fill} expected", c->file, c->path);
        return 0;
    }
    p->trail_on = 1, p->trail_delay = 0.3f, p->trail_time = 0.4f;
    doc_num(c, doc_get(c, v, "delay"), k, &p->trail_delay, NULL);
    doc_num(c, doc_get(c, v, "time"), k, &p->trail_time, NULL);
    return doc_paint(c, doc_get(c, v, "fill"), k, &p->trail_fill);
}

static int thresholds(Ctx *c, Json *v, const char *k, UiProps *p) {
    int i, n = json_len(v), ok = 1;

    if (v->type != '[' || n > 4) {
        ERR(c, "%s: %s: thresholds: up to 4 {below, fill}", c->file, c->path);
        return 0;
    }
    p->nthr = n;
    for (i = 0; i < n; i++) {
        Json *th = doc_val(c, json_at(v, i));

        ok &= th != NULL && th->type == '{' && doc_num(c, doc_get(c, th, "below"), k, &p->thr[i].below, NULL) && doc_paint(c, doc_get(c, th, "fill"), k, &p->thr[i].fill);
    }
    return ok;
}

/* The properties PROPS can't say. A key that is no property (id, comment) or that is read elsewhere (children, bindings) is fine too */
static int special(Ctx *c, Json *v, const char *k, UiProps *p) {
    static const char *const XY[] = {"none", "x", "y", "xy", NULL};
    uint8_t b;
    int ok = 1;

#define IS(s) (strcmp(k, s) == 0)
    if (IS("stretch")) {
        ok = doc_pick(c, v, k, XY, &b);
        p->stretch_x = b & 1, p->stretch_y = (b >> 1) & 1;
    } else if (IS("visible")) {
        if (v->type == 'b') p->visible = (uint8_t)(v->num != 0);
    } else if (IS("points")) ok = points(c, v, k, p);
    else if (IS("corners")) ok = corners(c, v, p);
    else if (IS("src")) ok = src(c, v, k, p);
    else if (IS("frame")) {
        if (v->type == 'n') p->frame = (int)v->num;
    } else if (IS("frames")) ok = frames(c, v, k, p);
    else if (IS("flip")) {
        if (v->type == 'b') p->flip_x = (uint8_t)(v->num != 0);
        else {
            ok = doc_pick(c, v, k, XY, &b);
            p->flip_x = b & 1, p->flip_y = (b >> 1) & 1;
        }
    } else if (IS("frame_anim")) {
        float f[2];

        ok = doc_nums(c, v, k, f, 2, 0);
        p->frame_count = (int)f[0], p->frame_fps = f[1];
    } else if (IS("trail")) ok = trail(c, v, k, p);
    else if (IS("thresholds")) ok = thresholds(c, v, k, p);
    else if (IS("font")) ok = font_of(c, v, &p->font);
#undef IS
    return ok;
}

/* The plain properties of obj into p (a state's set uses the same, over a copy of the base) */
int doc_props(Ctx *c, Json *obj, int type, UiProps *p) {
    Json *m;
    int ok = 1;

    for (m = obj->child; m != NULL; m = m->next) {
        const char *k = m->key;
        Json *v = doc_val(c, m);
        const Prop *r;

        if (!doc_in_keys(doc_keys[type], k)) {
            ERR(c, "%s: %s: unknown property '%s' for a %s", c->file, c->path, k, UI_TYPES[type]);
            ok = 0;
            continue;
        }
        if (v == NULL) continue;
        if ((type == N_TEXT || type == N_NUMBER) && strcmp(k, "shadow") == 0) ok &= doc_shadow(c, v, k, &p->tshadow);
        else if ((r = plain_of(k)) != NULL) ok &= plain(c, v, r, p);
        else ok &= special(c, v, k, p);
    }
    return ok;
}
