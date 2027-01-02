/* display_fps: more pictures than the game's 50 or 60 ticks a second, the game itself left as it is.

   Each tick the game draws a whole picture into the buffer that is not shown (display.c's drawFrame, right after the
   vsync's flip) and the original shows it a vsync later. What it draws goes to the card through gfx.c, which writes it
   down here too. Until the next vsync, the pictures between the last tick's (the buffer shown, A) and this one's (B)
   are drawn: B's own list again, each vertex on its way from where A had it, over A's buffer, which is put back after.
   So B is on the screen when the original would have shown it, and the way there is filled: no tick of delay is added.

   Where A had a vertex:
   - a fighter's or the stage's: the GTE's motion (gte.c's motion_track, as the temporal upscalers get it);
   - what an actor of the field draws: the actor's step (native_tween_object, actor_control.c's patch);
   - anything else: the same polygon (texels, colours' kind, layer) of A's list nearest to it, else its layer's scroll.
   What has no place in A, or jumped too far, is drawn where B has it; a camera's cut shows B alone. */
#include <SDL3/SDL.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dwmapi.h>
#endif
#define RECT PSX_RECT /* windows.h has its own */
#include "platform.h"
#undef RECT
#include "gfx.h"
#include "tween.h"
#include "scene.h"
#include "../include/native.h"

int g_display_fps; /* display_fps: 0 as the game's ticks, 1 the screen's, then RATES */
int g_vrr;         /* vrr = 1: the screen follows the pictures (G-Sync, FreeSync): they are paced by the clock, under its limit */

static const int RATES[] = {0, 0, 90, 120, 144};

enum { T_TRI, T_PROPS, T_PIXEL, T_IMAGE, T_INST, T_MODEL, T_PART, T_COPY, T_FOG, T_SHADOWS, T_DCLEAR, T_DSAVE, T_DMODELS, T_SCENE, T_GONE };

typedef struct {
    int op, clip[4], semi, first, n; /* vertices: List's v (T_TRI) or p (T_PROPS, T_PIXEL) */
    const SDL_Surface *img;
    unsigned *tex, buf;
    float at[4], was[4];  /* T_IMAGE: its corners, and A's; T_COPY: dx, dw */
    int c[6];             /* T_COPY: sx, sy, w, h, dy; T_FOG: r, g, b; T_IMAGE: add; T_INST, T_MODEL: first, count */
    const GMesh *mesh;
    float miny, h, fog[5];
    int fogged;
    PCam cam;
    PPart part;
    SceneDraw scene; /* T_SCENE, of the frame c[0] */
    float z;         /* T_IMAGE: its depth among the card's models */
} Cmd;

typedef struct {
    float dx, dy; /* A's place minus B's */
    uint8_t c[3], hasc; /* A's colour */
} From;

/* What is matched as one: a packet's vertices, or a triangle of a T_PROPS */
typedef struct {
    uint32_t sig;
    int first, n, obj, layer, next, deep, moves;
    int cmd, taken; /* the command it is in; in A: the command after the one that holds it in B (0: B hasn't it) */
    float x, y; /* the middle of its first triangle, from the buffer's corner */
} Unit;

typedef struct {
    const void *lo, *hi; /* its packets */
    const void *id;
    int x, y;
} Obj;

#define OBJS 96
#define LAYERS 32
typedef struct {
    Cmd *cmd;
    GVtx *v;
    From *f, *pf;
    PropVtx *p;
    Unit *u, *pu;
    int ncmd, nv, np, nu, npu, ccmd, cv, cp, cf, cpf, cu, cpu;
    Obj obj[OBJS];
    int nobj;
    struct { int id, x, y; } layer[LAYERS];
    int nlayer;
    PSX_RECT area;
    int ok, cam;
    unsigned tick;
} List;

static List s_list[2], *s_b = &s_list[0], *s_a = &s_list[1];
static Obj s_next_obj[OBJS]; /* the layers' callbacks fill these before the vsync; drawn after it */
static int s_nnext;
static int s_rec, s_ready, s_on, s_dead; /* s_dead: no memory, off for good */
static int s_obj, s_layer;
static uint32_t s_packet, s_unit_packet;
static unsigned s_tick;
static DISPENV s_front, s_back; /* A's and B's display areas */
static int s_drawn;             /* B was drawn in this tick */
static int s_cut, s_matched, s_lost;
static float s_mean; /* how far the 3D moved in the last tick, on average */
static int s_whip;   /* and most of it far, with the camera */
static float s_step = 1; /* how much of a tick is between the last picture and this one */

int tween_on(void) {
    return s_on;
}

float tween_step(void) {
    return s_on ? s_step : 1;
}

/* Room for n more of *p; 0 without memory */
static int room(void *pp, int *cap, int n, int more, size_t size) {
    void **p = pp, *q;
    int want;

    if (n + more <= *cap) {
        return 1;
    }
    want = SDL_max(*cap * 2, n + more + 1024);
    if ((q = SDL_realloc(*p, (size_t)want * size)) == NULL) {
        s_dead = 1, s_rec = 0, s_on = 0;
        return 0;
    }
    *p = q, *cap = want;
    return 1;
}

static int meets(const PSX_RECT *r, int x1, int y1, int x2, int y2) {
    return x1 < r->x + r->w && x2 >= r->x && y1 < r->y + r->h && y2 >= r->y;
}

static Cmd *cmd(int op, int x1, int y1, int x2, int y2) {
    Cmd *c;

    if (!s_rec || !meets(&s_b->area, x1, y1, x2, y2) || !room(&s_b->cmd, &s_b->ccmd, s_b->ncmd, 1, sizeof *s_b->cmd)) {
        return NULL;
    }
    c = &s_b->cmd[s_b->ncmd++];
    SDL_memset(c, 0, sizeof *c);
    c->op = op, c->clip[0] = x1, c->clip[1] = y1, c->clip[2] = x2, c->clip[3] = y2;
    return c;
}

static uint32_t mix(uint32_t h, uint32_t v) {
    h = (h ^ v) * 16777619u;
    return h ^ h >> 15;
}

/* --- writing a tick's list down (gfx.c) --- */

void tween_rec_triangles(const GVtx *v, int n, int x1, int y1, int x2, int y2, int semi) {
    Cmd *c = s_rec && s_b->ncmd > 0 ? &s_b->cmd[s_b->ncmd - 1] : NULL;
    Unit *u;
    uint32_t h;
    int i;

    if (!s_rec || !meets(&s_b->area, x1, y1, x2, y2) || !room(&s_b->v, &s_b->cv, s_b->nv, n, sizeof *v) || !room(&s_b->f, &s_b->cf, s_b->nv, n, sizeof *s_b->f)) {
        return;
    }
    /* joined to the one before when the renderer would see no difference: it looks at the first vertex (gl_triangles) */
    if (c != NULL && c->op == T_TRI && c->semi == semi && c->n + n <= 1536 && c->clip[0] == x1 && c->clip[1] == y1 && c->clip[2] == x2 && c->clip[3] == y2) {
        const GVtx *w = &s_b->v[c->first];

        if (w->mode != v->mode || w->tx != v->tx || w->ty != v->ty || w->clut_x != v->clut_x || w->clut_y != v->clut_y || (w->z > 0) != (v->z > 0) || (w->w > 0) != (v->w > 0)) {
            c = NULL;
        }
    } else {
        c = NULL;
    }
    if (c == NULL) {
        if ((c = cmd(T_TRI, x1, y1, x2, y2)) == NULL) {
            return;
        }
        c->semi = semi, c->first = s_b->nv;
    }
    c->n += n;
    SDL_memcpy(&s_b->v[s_b->nv], v, (size_t)n * sizeof *v);
    if (s_b->nu > 0 && s_packet != 0 && s_packet == s_unit_packet) {
        u = &s_b->u[s_b->nu - 1];
    } else {
        if (!room(&s_b->u, &s_b->cu, s_b->nu, 1, sizeof *u)) {
            return;
        }
        u = &s_b->u[s_b->nu++];
        SDL_memset(u, 0, sizeof *u);
        u->first = s_b->nv, u->obj = s_obj, u->layer = s_layer, u->sig = mix(2166136261u, (uint32_t)s_layer), u->deep = v->w > 0, u->cmd = (int)(c - s_b->cmd);
        u->x = (v[0].x + v[1].x + v[2].x) / 3 - s_b->area.x, u->y = (v[0].y + v[1].y + v[2].y) / 3 - s_b->area.y;
        s_unit_packet = s_packet;
    }
    h = mix(mix(mix(u->sig, v->mode), (uint32_t)(v->tx | v->ty << 16)), (uint32_t)(v->clut_x | v->clut_y << 16));
    for (i = 0; i < n; i++) {
        h = (v->mode & 2) ? mix(h, (uint32_t)((int)v[i].u | (int)v[i].v << 16)) : mix(h, 1);
        u->moves |= v[i].mx != 0 || v[i].my != 0;
    }
    u->sig = h, u->n += n;
    s_b->nv += n;
}

static void rec_props(int op, const SDL_Surface *img, unsigned *tex, const PropVtx *v, int n, int x1, int y1, int x2, int y2, const float *fog) {
    Cmd *c;
    int i, k;

    if (!s_rec || n <= 0 || (c = cmd(op, x1, y1, x2, y2)) == NULL || !room(&s_b->p, &s_b->cp, s_b->np, n, sizeof *v) ||
        !room(&s_b->pf, &s_b->cpf, s_b->np, n, sizeof *s_b->pf) || !room(&s_b->pu, &s_b->cpu, s_b->npu, n / 3, sizeof *s_b->pu)) {
        return;
    }
    c->img = img, c->tex = tex, c->first = s_b->np, c->n = n, c->fogged = fog != NULL;
    if (fog != NULL) {
        SDL_memcpy(c->fog, fog, sizeof c->fog);
    }
    SDL_memcpy(&s_b->p[s_b->np], v, (size_t)n * sizeof *v);
    for (i = 0; i + 2 < n; i += 3) {
        Unit *u = &s_b->pu[s_b->npu++];

        SDL_memset(u, 0, sizeof *u);
        u->first = s_b->np + i, u->n = 3, u->obj = -1 /* (sent late, at another packet: f3d.c) */, u->layer = s_layer, u->deep = 1;
        u->sig = mix(mix(2166136261u, (uint32_t)(uintptr_t)tex), (uint32_t)s_layer);
        for (k = 0; k < 3; k++) {
            u->sig = mix(mix(u->sig, (uint32_t)(int)(v[i + k].u * 8192)), (uint32_t)(int)(v[i + k].v * 8192));
            u->x += v[i + k].x / 3, u->y += v[i + k].y / 3;
        }
        u->x -= s_b->area.x, u->y -= s_b->area.y;
    }
    s_b->np += n;
}

void tween_rec_props(const SDL_Surface *img, unsigned *tex, const PropVtx *v, int n, int x1, int y1, int x2, int y2, const float *fog) {
    rec_props(T_PROPS, img, tex, v, n, x1, y1, x2, y2, fog);
}

void tween_rec_pixel(const SDL_Surface *img, unsigned *tex, const PropVtx *v, int n, int x1, int y1, int x2, int y2) {
    rec_props(T_PIXEL, img, tex, v, n, x1, y1, x2, y2, NULL);
}

void tween_rec_image(const SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2) {
    Cmd *c = cmd(T_IMAGE, cx1, cy1, cx2, cy2);

    if (c != NULL) {
        c->img = img, c->tex = tex, c->c[0] = add, c->z = g_flat_z;
        c->at[0] = x0, c->at[1] = y0, c->at[2] = x1, c->at[3] = y1;
    }
}

/* The card's models: their bones and camera of the last frame go with them, so the way there is the card's to find */
void tween_rec_scene(unsigned serial, const SceneDraw *d) {
    Cmd *c = cmd(T_SCENE, d->clip[0], d->clip[1], d->clip[2], d->clip[3]);

    if (c != NULL) {
        c->scene = *d, c->c[0] = (int)serial;
    }
}

static void with_cam(Cmd *c, const SDL_Surface *img, unsigned *tex, const PCam *cam, const float *fog) {
    c->img = img, c->tex = tex, c->cam = *cam, c->fogged = fog != NULL;
    if (fog != NULL) {
        SDL_memcpy(c->fog, fog, sizeof c->fog);
    }
    if (s_b->cam < 0) {
        s_b->cam = (int)(c - s_b->cmd);
    }
}

void tween_rec_inst(const SDL_Surface *img, unsigned *tex, unsigned b, int first, int n, const PCam *cam, int x1, int y1, int x2, int y2, const float *fog) {
    Cmd *c = cmd(T_INST, x1, y1, x2, y2);

    if (c != NULL) {
        c->buf = b, c->c[0] = first, c->c[1] = n;
        with_cam(c, img, tex, cam, fog);
    }
}

void tween_rec_model(const SDL_Surface *img, unsigned *tex, const GMesh *g, float miny, float h, unsigned inst, int first, int n, const PCam *cam, int x1, int y1, int x2, int y2, const float *fog) {
    Cmd *c = cmd(T_MODEL, x1, y1, x2, y2);

    if (c != NULL) {
        c->mesh = g, c->miny = miny, c->h = h, c->buf = inst, c->c[0] = first, c->c[1] = n;
        with_cam(c, img, tex, cam, fog);
    }
}

void tween_rec_part(const SDL_Surface *img, unsigned *tex, const PPart *p, const PCam *cam, int x1, int y1, int x2, int y2, const float *fog) {
    Cmd *c = cmd(T_PART, x1, y1, x2, y2);

    if (c != NULL) {
        c->part = *p;
        with_cam(c, img, tex, cam, fog);
    }
}

void tween_rec_fog(int r, int g, int b) {
    Cmd *c = cmd(T_FOG, s_b->area.x, s_b->area.y, s_b->area.x, s_b->area.y);

    if (c != NULL) {
        c->c[0] = r, c->c[1] = g, c->c[2] = b;
    }
}

static void mark(int op) {
    cmd(op, s_b->area.x, s_b->area.y, s_b->area.x, s_b->area.y);
}

void tween_rec_shadows(void) { mark(T_SHADOWS); }
void tween_rec_depth_clear(void) { mark(T_DCLEAR); }
void tween_rec_depth_save(void) { mark(T_DSAVE); }
void tween_rec_depth_models(void) { mark(T_DMODELS); }

/* What the game loaded after B was drawn is for its next picture: held from the card until the tick ends, so that the
   pictures between sample the textures B had */
static PSX_RECT s_held[64];
static int s_nheld;

static void release_held(void) {
    int i;

    for (i = 0; i < s_nheld; i++) {
        gfx_now()->refresh(s_held[i].x, s_held[i].y, s_held[i].w, s_held[i].h);
    }
    s_nheld = 0;
}

/* A copy within VRAM (a menu's highlight): drawn again when it goes to the screen. One from the picture shown (a trail) can't
   be, as the pictures between are drawn over it: B alone then */
void tween_rec_copy(int sx, int sy, int w, int h, float dx, int dy, float dw) {
    Cmd *c;

    release_held(); /* it copies on the card */
    if (s_rec) {
        if ((c = cmd(T_COPY, (int)dx, dy, (int)(dx + dw) - 1, dy + h - 1)) != NULL) {
            c->c[0] = sx, c->c[1] = sy, c->c[2] = w, c->c[3] = h, c->c[4] = dy, c->at[0] = dx, c->at[1] = dw;
            if (meets(&s_front.disp, sx, sy, sx + w - 1, sy + h - 1)) {
                s_b->ok = 0;
            }
        }
    } else if (s_ready && meets(&s_b->area, (int)dx, dy, (int)(dx + dw) - 1, dy + h - 1)) {
        s_ready = 0;
    }
}

/* The CPU wrote VRAM: when over B's picture, B as it is. 1: held, the card gets it later */
int tween_rec_refresh(int x, int y, int w, int h) {
    PSX_RECT *r;

    if ((s_rec || s_ready) && meets(&s_b->area, x, y, x + w - 1, y + h - 1)) {
        s_b->ok = 0, s_ready = 0;
        return 0;
    }
    if (!s_ready || meets(&s_a->area, x, y, x + w - 1, y + h - 1)) {
        return 0;
    }
    if (s_nheld == SDL_arraysize(s_held)) { /* more than a tick's loads: no more pictures between */
        s_ready = 0;
        release_held();
        return 0;
    }
    r = &s_held[s_nheld++];
    r->x = (short)x, r->y = (short)y, r->w = (short)w, r->h = (short)h;
    return 1;
}

/* A texture or a table of instances let go: what draws it can't be drawn again */
void tween_gone(const unsigned *tex, unsigned buf) {
    int k, i;

    for (k = 0; k < 2; k++) {
        for (i = 0; i < s_list[k].ncmd; i++) {
            Cmd *c = &s_list[k].cmd[i];

            if ((tex != NULL && (c->tex == tex || (c->op == T_SCENE && c->scene.tex == tex))) || (buf != 0 && c->buf == buf)) {
                c->op = T_GONE;
            }
        }
    }
}

void tween_reset(void) {
    release_held();
    s_ready = s_rec = 0;
    s_a->ok = s_b->ok = 0;
    s_mean = 0;
}

/* --- what the game tells (display.c's and actor_control.c's patches, DrawOTag) --- */

void native_tween_object(const void *id, const void *from, const void *to, int x, int y) {
    if (s_on && s_nnext < OBJS && from != to) {
        Obj *o = &s_next_obj[s_nnext++];

        o->lo = from, o->hi = to, o->id = id, o->x = x, o->y = y;
    }
}

/* drawFrame is about to send its layers: they draw BACK, the display area the next vsync's flip shows */
void native_tween_begin(const void *front, const void *back) {
    List *t = s_a;

    s_rec = 0, s_ready = 0, s_drawn = 1;
    s_back = *(const DISPENV *)back, s_front = *(const DISPENV *)front;
    s_a = s_b, s_b = t;
    t->ncmd = t->nv = t->np = t->nu = t->npu = t->nlayer = 0;
    t->cam = -1, t->ok = 1, t->tick = ++s_tick, t->area = s_back.disp;
    t->nobj = s_nnext;
    SDL_memcpy(t->obj, s_next_obj, (size_t)s_nnext * sizeof *s_next_obj);
    s_nnext = 0;
    s_packet = s_unit_packet = 0, s_obj = -1, s_layer = 0;
    /* two buffers apart, as wide as what a renderer keeps aside (gfx_stash), not a movie's */
    s_rec = s_on && !s_back.isrgb24 && !s_front.isrgb24 && s_back.disp.w > 0 && s_back.disp.h > 0 && s_back.disp.w <= 512 && s_back.disp.h <= 256 &&
            s_back.disp.w == s_front.disp.w && s_back.disp.h == s_front.disp.h &&
            !meets(&s_back.disp, s_front.disp.x, s_front.disp.y, s_front.disp.x + s_front.disp.w - 1, s_front.disp.y + s_front.disp.h - 1);
    t->ok = s_rec;
}

void native_tween_layer(int id, int x, int y) {
    s_layer = id;
    if (s_rec && s_b->nlayer < LAYERS) {
        s_b->layer[s_b->nlayer].id = id, s_b->layer[s_b->nlayer].x = x >> 8, s_b->layer[s_b->nlayer++].y = y >> 8;
    }
}

/* DrawOTag's next packet */
void tween_packet(const void *p) {
    int i;

    if (!s_rec) {
        return;
    }
    s_packet++;
    s_obj = -1;
    for (i = 0; i < s_b->nobj; i++) {
        if (p >= s_b->obj[i].lo && p < s_b->obj[i].hi) {
            s_obj = i;
            break;
        }
    }
}

/* --- from A to B --- */

#define FAR_OBJ 64.0f  /* an actor's step, or a scroll, longer than this is a jump */
#define FAR_ONE 48.0f  /* a polygon's, when A has only one like it */
#define FAR_MANY 20.0f /* and when it has several */
#define FAR_3D 96.0f   /* a projected vertex's */
#define BUCKETS 16384

/* The way back to A of what unit u is part of: its actor's, else its layer's scroll's */
static void carried(const Unit *u, float *dx, float *dy) {
    int i;

    *dx = *dy = 0;
    if (u->obj >= 0) {
        const Obj *o = &s_b->obj[u->obj];

        for (i = 0; i < s_a->nobj; i++) {
            if (s_a->obj[i].id == o->id) {
                *dx = (float)(s_a->obj[i].x - o->x), *dy = (float)(s_a->obj[i].y - o->y);
                break;
            }
        }
    } else {
        int b = -1, a = -1;

        for (i = 0; i < s_b->nlayer; i++) {
            b = s_b->layer[i].id == u->layer ? i : b;
        }
        for (i = 0; i < s_a->nlayer; i++) {
            a = s_a->layer[i].id == u->layer ? i : a;
        }
        if (a >= 0 && b >= 0) {
            *dx = (float)(s_b->layer[b].x - s_a->layer[a].x), *dy = (float)(s_b->layer[b].y - s_a->layer[a].y);
        }
    }
    if (SDL_fabsf(*dx) > FAR_OBJ || SDL_fabsf(*dy) > FAR_OBJ) {
        *dx = *dy = 0;
    }
}

static int s_head[BUCKETS];

static void index_units(Unit *u, int n) {
    int i;

    SDL_memset(s_head, -1, sizeof s_head);
    for (i = n - 1; i >= 0; i--) { /* backwards, so that a chain is in the order drawn */
        int b = (int)(u[i].sig & (BUCKETS - 1));

        if (u[i].taken > 0) {
            continue;
        }
        u[i].next = s_head[b], s_head[b] = i;
    }
}

/* A's unit like u, nearest to where u was carried from or to where it is; taken out of its chain. -1: none near enough */
static int like(const Unit *u, Unit *as, float dx, float dy) {
    int *at = &s_head[u->sig & (BUCKETS - 1)], *best = NULL, seen = 0, i;
    float d = 1e9f;

    while (*at >= 0 && seen < 200) {
        const Unit *a = &as[*at];

        if (a->sig == u->sig && a->n == u->n) {
            float still = SDL_fabsf(a->x - u->x) + SDL_fabsf(a->y - u->y), moved = SDL_fabsf(a->x - u->x - dx) + SDL_fabsf(a->y - u->y - dy);
            float m = SDL_min(still, moved);

            seen++;
            if (m < d) {
                d = m, best = at;
            }
            if (m < 0.01f) {
                break;
            }
        }
        at = &as[*at].next;
    }
    if (best == NULL || d > (seen > 1 ? FAR_MANY : FAR_ONE)) {
        return -1;
    }
    i = *best, *best = as[i].next;
    as[i].taken = u->cmd + 1;
    return i;
}

/* A cut of the camera: most of the stage and the fighters far from where they were, all of a sudden (a camera that whips
   round moved nearly as much in the tick before) */
static int cut(void) {
    int i, k, n = 0, jumps = 0;
    float sum = 0, before = s_mean;

    if ((k = scene_moved(&s_mean, &s_whip)) >= 0) { /* (measured as they were handed over) */
        return k;
    }

    for (i = 0; i < s_b->nu; i++) {
        const Unit *u = &s_b->u[i];

        if (u->deep && u->moves) {
            float m = 0;

            for (k = u->first; k < u->first + 3; k++) {
                m = SDL_max(m, SDL_fabsf(s_b->v[k].mx) + SDL_fabsf(s_b->v[k].my));
            }
            n++, jumps += m > 40, sum += SDL_min(m, 256);
        }
    }
    s_mean = n > 0 ? sum / n : 0;
    s_whip = n >= 24 && jumps * 5 > n * 2;
    return s_whip && s_mean > before * 2.5f;
}

/* The motion of the 3D vertex nearest to W that has one: for one that has none (its polygon wasn't on the screen in A) */
static void beside(const GVtx *w, From *f) {
    float d = 1e9f;
    int i, k;

    for (i = 0; i < s_b->nu; i++) {
        const Unit *u = &s_b->u[i];

        for (k = u->first; u->deep && u->moves == 2 && k < u->first + u->n; k++) {
            const GVtx *v = &s_b->v[k];
            float m = SDL_fabsf(v->x - w->x) + SDL_fabsf(v->y - w->y);

            if (m < d && (v->mx != 0 || v->my != 0)) {
                d = m, f->dx = v->mx, f->dy = v->my;
            }
        }
    }
}

/* What A had at the screen's edge and B no more: without it the pictures between have a hole there. It is drawn going on
   as it went, after what was before it in A; the rest isn't (a polygon that turned its back) */
static void leaving(float limit) {
    int i, k, after = 1;

    for (i = 0; i < s_a->nu; i++) {
        Unit *u = &s_a->u[i];
        int out = 0, known = 1;

        if (u->taken > 0) {
            after = u->taken;
        } else if (u->deep && u->moves && !s_cut) {
            for (k = u->first; k < u->first + u->n; k++) {
                float mx = s_a->v[k].mx, my = s_a->v[k].my, x = s_a->v[k].x - mx - s_a->area.x, y = s_a->v[k].y - my - s_a->area.y;

                known &= (mx != 0 || my != 0) && SDL_fabsf(mx) < limit && SDL_fabsf(my) < limit;
                out |= x < 0 || y < 0 || x >= s_a->area.w || y >= s_a->area.h;
            }
            u->taken = out && known ? -after : 0;
        }
    }
}

static int cell(int x, int y) {
    return (int)(mix(mix(2166136261u, (uint32_t)x), (uint32_t)y) & (BUCKETS - 1));
}

/* The 3D of B whose way the GTE knows (moves 2), and which of A's it is: by the place, as a stage's texels may change while it stands */
static void stayed(float limit) {
    int i, k;

    SDL_memset(s_head, -1, sizeof s_head);
    for (i = 0; i < s_a->nu; i++) {
        Unit *a = &s_a->u[i];

        if (a->deep) {
            int *at = &s_head[cell((int)SDL_floorf(a->x), (int)SDL_floorf(a->y))];

            a->next = *at, *at = i;
        }
    }
    for (i = 0; i < s_b->nu; i++) {
        Unit *u = &s_b->u[i];
        const GVtx *v = &s_b->v[u->first];
        int ok = u->deep && u->moves;
        float x, y;

        for (k = 0; k < u->n; k++) {
            ok = ok && SDL_fabsf(v[k].mx) < limit && SDL_fabsf(v[k].my) < limit;
        }
        if (!ok) {
            continue;
        }
        u->moves = 2;
        x = u->x + (v[0].mx + v[1].mx + v[2].mx) / 3, y = u->y + (v[0].my + v[1].my + v[2].my) / 3;
        for (k = 0; k < 9; k++) {
            int j = s_head[cell((int)SDL_floorf(x) + k % 3 - 1, (int)SDL_floorf(y) + k / 3 - 1)];

            for (; j >= 0; j = s_a->u[j].next) {
                Unit *a = &s_a->u[j];

                if (a->n == u->n && SDL_fabsf(a->x - x) < 0.5f && SDL_fabsf(a->y - y) < 0.5f) {
                    a->taken = u->cmd + 1;
                }
            }
        }
    }
}

/* 2D tiles alike side by side (a band that stretches) are each nearest to a neighbour's old place: matched so, they part.
   When two that share a corner in B would go different ways, all of their kind go as their layer does */
static void seams(void) {
    int i, j, k, m;

    index_units(s_b->u, s_b->nu);
    for (i = 0; i < BUCKETS; i++) {
        int torn = 0;

        for (j = s_head[i]; j >= 0 && !torn; j = s_b->u[j].next) {
            const Unit *u = &s_b->u[j];

            for (m = u->next; m >= 0 && !torn && !u->deep; m = s_b->u[m].next) {
                const Unit *o = &s_b->u[m];

                for (k = u->first; o->sig == u->sig && k < u->first + u->n; k++) {
                    int q;

                    for (q = o->first; q < o->first + o->n; q++) {
                        torn |= s_b->v[k].x == s_b->v[q].x && s_b->v[k].y == s_b->v[q].y &&
                                (SDL_fabsf(s_b->f[k].dx - s_b->f[q].dx) > 0.5f || SDL_fabsf(s_b->f[k].dy - s_b->f[q].dy) > 0.5f);
                    }
                }
            }
        }
        for (j = s_head[i]; j >= 0 && torn; j = s_b->u[j].next) {
            const Unit *u = &s_b->u[j];
            float dx, dy;

            if (!u->deep) {
                carried(u, &dx, &dy);
                SDL_memset(&s_b->f[u->first], 0, (size_t)u->n * sizeof *s_b->f);
                for (k = u->first; k < u->first + u->n; k++) {
                    s_b->f[k].dx = dx, s_b->f[k].dy = dy;
                }
            }
        }
    }
}

static void match(void) {
    float ax = (float)(s_a->area.x - s_b->area.x), ay = (float)(s_a->area.y - s_b->area.y); /* A's buffer, seen from B's */
    int i, k, j, alone = 0;
    float limit;

    s_cut = cut(), s_matched = s_lost = 0;
    limit = s_whip ? SDL_max(FAR_3D, s_mean * 3) : FAR_3D;
    if (!s_cut) {
        stayed(limit);
    }
    index_units(s_a->u, s_a->nu);
    for (i = 0; i < s_b->nu; i++) {
        Unit *u = &s_b->u[i];
        From *f = &s_b->f[u->first];
        const GVtx *v = &s_b->v[u->first];
        float dx, dy;

        SDL_memset(f, 0, (size_t)u->n * sizeof *f);
        if (u->deep && s_cut) {
            continue;
        }
        if (u->deep && u->moves) {
            if (u->moves == 2) {
                for (k = 0; k < u->n; k++) {
                    f[k].dx = v[k].mx, f[k].dy = v[k].my;
                }
                s_matched++;
            } else {
                s_lost++;
            }
            continue;
        }
        carried(u, &dx, &dy);
        j = u->obj >= 0 && !u->deep ? -1 : like(u, s_a->u, dx, dy); /* an actor's sprite changes its texels as it walks: the actor's step */
        if (j >= 0) {
            const GVtx *w = &s_a->v[s_a->u[j].first];

            for (k = 0; k < u->n; k++) {
                f[k].dx = w[k].x - ax - v[k].x, f[k].dy = w[k].y - ay - v[k].y;
                f[k].c[0] = w[k].r, f[k].c[1] = w[k].g, f[k].c[2] = w[k].b, f[k].hasc = 1;
            }
            s_matched++;
        } else {
            for (k = 0; k < u->n; k++) {
                f[k].dx = dx, f[k].dy = dy;
            }
            s_lost += u->obj < 0;
            u->moves = u->deep ? 3 : 0;
        }
    }
    seams();
    for (i = 0; i < s_b->nu; i++) {
        alone += s_b->u[i].moves == 3;
    }
    for (i = 0; i < s_b->nu && !s_cut && alone <= 64; i++) { /* a few that come in go with what is by them; many are something new, as it is */
        const Unit *u = &s_b->u[i];

        for (k = u->first; u->deep && u->moves >= 2 && k < u->first + u->n; k++) {
            if (s_b->v[k].mx == 0 && s_b->v[k].my == 0) {
                beside(&s_b->v[k], &s_b->f[k]);
            }
        }
    }
    leaving(limit);
    /* the models drawn as a list of triangles, in no fixed order: one without its own goes with the rest of its list */
    index_units(s_a->pu, s_a->npu);
    for (i = 0; i < s_b->npu;) {
        int from = i, n = 0, list;
        float mx = 0, my = 0, dx, dy;

        for (list = 0; list < s_b->ncmd; list++) { /* the command these are of */
            const Cmd *c = &s_b->cmd[list];

            if ((c->op == T_PROPS || c->op == T_PIXEL) && s_b->pu[i].first >= c->first && s_b->pu[i].first < c->first + c->n) {
                break;
            }
        }
        for (; i < s_b->npu && (i == from || (list < s_b->ncmd && s_b->pu[i].first < s_b->cmd[list].first + s_b->cmd[list].n)); i++) {
            Unit *u = &s_b->pu[i];
            From *f = &s_b->pf[u->first];
            const PropVtx *v = &s_b->p[u->first];

            SDL_memset(f, 0, 3 * sizeof *f);
            u->moves = 0;
            carried(u, &dx, &dy);
            if (!s_cut && (j = like(u, s_a->pu, dx, dy)) >= 0) {
                const PropVtx *w = &s_a->p[s_a->pu[j].first];

                for (k = 0; k < 3; k++) {
                    f[k].dx = w[k].x - ax - v[k].x, f[k].dy = w[k].y - ay - v[k].y;
                }
                mx += f[0].dx, my += f[0].dy, n++, u->moves = 1;
            }
        }
        for (j = from; n > 0 && j < i; j++) {
            for (k = 0; k < 3 && !s_b->pu[j].moves; k++) {
                s_b->pf[s_b->pu[j].first + k].dx = mx / n, s_b->pf[s_b->pu[j].first + k].dy = my / n;
            }
        }
    }
    for (i = 0; i < s_b->ncmd; i++) { /* the effects' images, their pictures changing as they play: the nearest one */
        Cmd *c = &s_b->cmd[i];
        float d = FAR_ONE;

        if (c->op == T_IMAGE) {
            SDL_memcpy(c->was, c->at, sizeof c->was);
            for (j = 0; j < s_a->ncmd; j++) {
                const Cmd *a = &s_a->cmd[j];
                float m = a->op != T_IMAGE ? 1e9f : SDL_fabsf(a->at[0] + a->at[2] - 2 * ax - c->at[0] - c->at[2]) / 2 + SDL_fabsf(a->at[1] + a->at[3] - 2 * ay - c->at[1] - c->at[3]) / 2;

                if (m < d) {
                    d = m;
                    for (k = 0; k < 4; k++) {
                        c->was[k] = a->at[k] - (k & 1 ? ay : ax);
                    }
                }
            }
        }
    }
}

/* A's polygons that go after B's command AFTER (leaving), from A's unit *AT on */
static void replay_leaving(int *at, int after, float k, GVtx **gv, int *cgv) {
    for (; *at < s_a->nu; ++*at) {
        const Unit *u = &s_a->u[*at];
        const Cmd *c = &s_a->cmd[u->cmd];
        int j;

        if (u->taken >= 0) {
            continue;
        }
        if (-u->taken > after + 1) {
            return;
        }
        if (c->op != T_TRI || !room(gv, cgv, 0, u->n, sizeof **gv)) {
            continue;
        }
        SDL_memcpy(*gv, &s_a->v[u->first], (size_t)u->n * sizeof **gv);
        for (j = 0; j < u->n; j++) {
            (*gv)[j].x -= (*gv)[j].mx * (1 - k), (*gv)[j].y -= (*gv)[j].my * (1 - k);
            (*gv)[j].mx *= s_step, (*gv)[j].my *= s_step;
        }
        gfx_now()->triangles(*gv, u->n, c->clip[0], c->clip[1], c->clip[2], c->clip[3], c->semi);
    }
}

/* B's list over A's buffer, K of the way back to A (1: as A) */
static void replay(float k) {
    static GVtx *gv;
    static PropVtx *pv;
    static int cgv, cpv;
    const struct Gfx *g = gfx_now();
    int ox = s_a->area.x - s_b->area.x, oy = s_a->area.y - s_b->area.y, i, j, gone = 0;

    for (i = 0; i < s_b->ncmd; replay_leaving(&gone, i, k, &gv, &cgv), i++) {
        const Cmd *c = &s_b->cmd[i];
        int x1 = c->clip[0] + ox, y1 = c->clip[1] + oy, x2 = c->clip[2] + ox, y2 = c->clip[3] + oy;
        const float *fog = c->fogged ? c->fog : NULL;
        PCam cam;

        if (c->op == T_INST || c->op == T_MODEL || c->op == T_PART) {
            cam = c->cam;
            if (s_a->cam >= 0 && s_a->cam < s_a->ncmd && !s_cut) {
                const PCam *a = &s_a->cmd[s_a->cam].cam;

                for (j = 0; j < 12; j++) {
                    cam.row[j / 4][j % 4] += (a->row[j / 4][j % 4] - cam.row[j / 4][j % 4]) * k;
                }
                cam.h += (a->h - cam.h) * k, cam.t += (a->t - cam.t) * k, cam.bright += (a->bright - cam.bright) * k;
            }
            cam.ox += ox, cam.oy += oy;
        }
        switch (c->op) {
        case T_TRI: {
            const GVtx *v = &s_b->v[c->first];
            const From *f = &s_b->f[c->first];

            if (!room(&gv, &cgv, 0, c->n, sizeof *gv)) {
                return;
            }
            SDL_memcpy(gv, v, (size_t)c->n * sizeof *gv);
            for (j = 0; j < c->n; j++) {
                gv[j].x += ox + f[j].dx * k, gv[j].y += oy + f[j].dy * k;
                gv[j].mx *= s_step, gv[j].my *= s_step;
                if (f[j].hasc) {
                    gv[j].r = (uint8_t)(gv[j].r + (f[j].c[0] - gv[j].r) * k + 0.5f);
                    gv[j].g = (uint8_t)(gv[j].g + (f[j].c[1] - gv[j].g) * k + 0.5f);
                    gv[j].b = (uint8_t)(gv[j].b + (f[j].c[2] - gv[j].b) * k + 0.5f);
                }
            }
            g->triangles(gv, c->n, x1, y1, x2, y2, c->semi);
            break;
        }
        case T_PROPS:
        case T_PIXEL:
            if (!room(&pv, &cpv, 0, c->n, sizeof *pv)) {
                return;
            }
            SDL_memcpy(pv, &s_b->p[c->first], (size_t)c->n * sizeof *pv);
            for (j = 0; j < c->n; j++) {
                pv[j].x += ox + s_b->pf[c->first + j].dx * k, pv[j].y += oy + s_b->pf[c->first + j].dy * k;
            }
            if (c->op == T_PROPS) {
                g->props(c->img, c->tex, pv, c->n, x1, y1, x2, y2, fog);
            } else {
                g->props_pixel(c->img, c->tex, 0, pv, c->n, x1, y1, x2, y2);
            }
            break;
        case T_IMAGE: {
            float at[4];

            for (j = 0; j < 4; j++) {
                at[j] = c->at[j] + (c->was[j] - c->at[j]) * k + (j & 1 ? oy : ox);
            }
            g_flat_z = c->z;
            g->image(c->img, c->tex, at[0], at[1], at[2], at[3], c->c[0], x1, y1, x2, y2);
            g_flat_z = 0;
            break;
        }
        case T_SCENE: {
            const SceneData *data = scene_data((unsigned)c->c[0]);
            SceneDraw d = c->scene;

            if (data == NULL) {
                break;
            }
            d.clip[0] = x1, d.clip[1] = y1, d.clip[2] = x2, d.clip[3] = y2;
            d.place[1] += (float)ox, d.place[3] += (float)oy;
            SDL_memset(d.need, 0, sizeof d.need);
            if (d.was > 0) { /* (not over a cut) */
                d.k = k, d.was = k + s_step;
            }
            if (d.kind == SD_SHADOW) { /* between where it was and where it is: a little more than that */
                d.box[0] = SDL_max(d.box[0] + ox - 24, x1), d.box[1] = SDL_max(d.box[1] + oy - 24, y1);
                d.box[2] = SDL_min(d.box[2] + ox + 24, x2 + 1), d.box[3] = SDL_min(d.box[3] + oy + 24, y2 + 1);
            }
            g->scene(data, &d);
            break;
        }
        case T_INST: g->props_inst(c->img, c->tex, c->buf, c->c[0], c->c[1], &cam, x1, y1, x2, y2, fog); break;
        case T_MODEL: g->props_model(c->img, c->tex, c->mesh, c->miny, c->h, c->buf, c->c[0], c->c[1], &cam, x1, y1, x2, y2, fog); break;
        case T_PART: g->props_part(c->img, c->tex, &c->part, &cam, x1, y1, x2, y2, fog); break;
        case T_COPY: {
            int in = meets(&s_b->area, c->c[0], c->c[1], c->c[0] + c->c[2] - 1, c->c[1] + c->c[3] - 1);

            g->copy_to(c->c[0] + (in ? ox : 0), c->c[1] + (in ? oy : 0), c->c[2], c->c[3], c->at[0] + ox, c->c[4] + oy, c->at[1]);
            break;
        }
        case T_FOG: g->battle_fog(c->c[0], c->c[1], c->c[2]); break;
        case T_SHADOWS: g->shadows_resolve(); break;
        case T_DCLEAR: g->depth_clear(); break;
        case T_DSAVE: g->depth_save(); break;
        case T_DMODELS: g->depth_models(); break;
        }
    }
}

/* --- when --- */

static uint64_t s_from, s_until; /* this tick's vsync and the next one's */
static double s_slot;            /* when the next picture is drawn (ns) */
static double s_last_at;         /* and the last one */
static int s_left;               /* how many pictures this tick may still show */

double tween_screen_hz(void) {
    static double hz = 60;
    static uint64_t asked;
    uint64_t now = SDL_GetTicksNS();

    if (asked == 0 || now - asked > 1000000000ull) {
        const SDL_DisplayMode *m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(video_window()));

        asked = now;
        hz = m != NULL && m->refresh_rate >= 20 ? m->refresh_rate : 60;
    }
    return hz;
}

int tween_asked(void) {
    return RATES[SDL_clamp(g_display_fps, 0, (int)SDL_arraysize(RATES) - 1)];
}

/* Pictures a second for a screen of HZ; *locked: as many as the screen shows, at its own vsyncs */
double tween_rate(double hz, int *locked) {
    double most = g_vrr ? hz - hz * hz / 3600 : hz; /* under a VRR screen's limit, or its vsync holds them back */
    double want = g_display_fps == 1 ? most : tween_asked();

    want = (g_vsync || g_vrr) && want > most ? most : want;
    *locked = g_vsync && !g_vrr && want >= hz * 0.99;
    return want;
}

/* perf = 1: every 5 s, how even the pictures come and how much of them found its place in A, to stderr */
static void stats(int between) {
    static uint64_t since, last;
    static double sum, sq, worst;
    static int n, nb;
    uint64_t now = SDL_GetTicksNS();

    if (!g_perf || last == 0 || now - last > 200000000ull) {
        since = now, last = g_perf ? now : 0, n = nb = 0, sum = sq = worst = 0;
        return;
    }
    {
        double ms = (double)(now - last) / 1e6;

        sum += ms, sq += ms * ms, worst = SDL_max(worst, ms), n++, nb += between;
    }
    last = now;
    if (now - since >= 5000000000ull) {
        double mean = sum / n;

        fprintf(stderr, "tween: %.2f pictures/s, %d%% between ticks, %.2f ms each, +-%.2f, worst %.2f; polygons with a place %d, without %d\n", n * 1e9 / (double)(now - since),
                nb * 100 / n, mean, SDL_sqrt(SDL_max(0, sq / n - mean * mean)), worst, s_matched, s_lost);
        since = now, n = nb = 0, sum = sq = worst = 0;
    }
}

/* The picture for the moment AT */
static void picture(double at) {
    double tick = (double)(s_until - s_from), a = SDL_clamp((at - (double)s_from) / tick, 0.0, 1.0);

    s_step = (float)SDL_clamp((at - s_last_at) / tick, 0.02, 1.0);
    s_last_at = at;
    perf_begin(PF_PRESENT);
    gfx_sync(0);
    if (s_ready && a < 0.998) {
        uint16_t dirty[8];
        int i;

        gfx_now()->stash(s_a->area.x, s_a->area.y, s_a->area.w, s_a->area.h, 0);
        SDL_memcpy(dirty, g_vram_dirty, sizeof dirty); /* what the game loaded since is for its next picture: not in this one's textures */
        SDL_memset(g_vram_dirty, 0, sizeof dirty);
        replay((float)(1 - a));
        present_frame();
        for (i = 0; i < 8; i++) {
            g_vram_dirty[i] |= dirty[i];
        }
        gfx_now()->stash(s_a->area.x, s_a->area.y, s_a->area.w, s_a->area.h, 1);
        stats(1);
    } else { /* B as the game drew it */
        DISPENV keep = g_disp;

        if (s_drawn && SDL_memcmp(&g_disp, &s_front, sizeof g_disp) == 0) { /* (else the game changed what is shown by itself) */
            g_disp = s_back;
        }
        present_frame();
        g_disp = keep;
        stats(0);
    }
    perf_end(PF_PRESENT);
}

/* The pictures follow the screen's own vsyncs, drawn just after each: Windows says when the last one was (dwmapi, loaded by hand
   as it is asked here only). Without an answer, or with another screen's, the clock at the screen's rate */
static void follow_screen(double each) {
#ifdef _WIN32
    static HRESULT(WINAPI *timing)(HWND, DWM_TIMING_INFO *);
    static int asked;
    DWM_TIMING_INFO ti = {.cbSize = sizeof ti};
    LARGE_INTEGER f, c;

    if (!asked) {
        SDL_SharedObject *so = SDL_LoadObject("dwmapi.dll");

        asked = 1;
        timing = so != NULL ? (HRESULT(WINAPI *)(HWND, DWM_TIMING_INFO *))(void *)SDL_LoadFunction(so, "DwmGetCompositionTimingInfo") : NULL;
    }
    if (timing != NULL && SUCCEEDED(timing(NULL, &ti)) && QueryPerformanceFrequency(&f) && QueryPerformanceCounter(&c)) {
        double ns = 1e9 / (double)f.QuadPart, now = (double)SDL_GetTicksNS(), period = (double)ti.qpcRefreshPeriod * ns;
        double off = now - (double)(c.QuadPart - (LONGLONG)ti.qpcVBlank) * ns + each * 0.1 - s_slot;

        if (SDL_fabs(period - each) < each * 0.02) {
            off -= each * SDL_floor(off / each + 0.5);
            s_slot += off * 0.1; /* eased: one late answer is no jump */
        }
    }
#endif
}

/* The pictures due before the next tick's vsync; DUE: only one that is due now, the game has its tick to run yet */
static void run(int due) {
    int locked;
    double each = 1e9 / tween_rate(tween_screen_hz(), &locked), now = (double)SDL_GetTicksNS();

    if (s_slot < now - 1e8 || s_slot > now + 1e8) {
        s_slot = now;
    }
    while (s_left > 0) {
        if (locked) {
            follow_screen(each);
        }
        now = (double)SDL_GetTicksNS();
        while (s_slot + each * 0.5 < now && s_slot + each < (double)s_until) { /* too late for that one */
            s_slot += each;
        }
        if (s_slot >= (double)s_until || (due && s_slot > now)) {
            return;
        }
        if (s_slot > now) {
            perf_begin(PF_WAIT);
            SDL_DelayPrecise((uint64_t)(s_slot - now));
            perf_end(PF_WAIT);
        }
        picture(s_slot);
        s_slot += each, s_left--;
        if (due) {
            return;
        }
    }
}

/* drawFrame sent its layers */
void native_tween_end(void) {
    if (!s_on) {
        return;
    }
    s_rec = 0;
    s_ready = s_b->ok && s_b->ncmd > 0 && s_a->ok && s_a->tick + 1 == s_b->tick && s_a->area.w == s_b->area.w && s_a->area.h == s_b->area.h &&
              s_a->area.x == s_front.disp.x && s_a->area.y == s_front.disp.y;
    if (s_ready) {
        perf_begin(PF_TWEEN);
        match();
        perf_end(PF_TWEEN);
    }
    run(1);
}

/* etc.c, before it waits for the tick's vsync */
void tween_wait(void) {
    if (s_on) {
        run(0);
    }
}

/* etc.c, the vsync's work done: the next one is due at UNTIL. PLAIN: nothing to fill there (fast forward, a movie, the options menu).
   LATE: the game is a whole tick behind. With the screen's queue full (as fast forward leaves it) each picture waits for a vsync, and two
   in a tick kept the game at half its speed for seconds: a late tick shows none, or one if the last tick had none */
void tween_vsync(uint64_t from, uint64_t until, int plain, int late) {
    static int skipped;

    skipped = late && !skipped;
    s_left = !late ? SDL_MAX_SINT32 : !skipped;
    s_from = from, s_until = until;
    s_ready = s_drawn = 0; /* (a tick that draws nothing shows the last picture) */
    release_held();
    if (s_on != (g_display_fps != 0 && !plain && !s_dead)) {
        s_on = !s_on;
        s_nnext = 0;
        tween_reset();
        if (s_on) {
            gte_motion_enable();
        }
    } else if (s_on) {
        stagefx_frame(); /* once a tick, not once a picture */
    }
}
