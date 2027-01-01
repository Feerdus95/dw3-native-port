/* The 3D models by the graphics card (scene.h): the meshes converted once into the tables, and each frame's instances, bones and views.

   The game's layers hand their meshes over as their callbacks run (native_scene_mesh, model_mesh.c's patch); once a layer has run them
   all, native_scene_flush makes its list, in the order its ordering table would have (the farthest first, the last one added first in
   each depth, so that what lies at the same place resolves as it did), and puts a marker in the table for each of its draws: the
   opaque ones where the table begins, the see-through ones at their own depth. gpu_packets.c calls scene_run as it meets them.

   Each frame keeps the last one's bones and camera beside its own: the upscalers' motion and display_fps' pictures between come from there */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "scene.h"
#include "model_pics.h"
#include "gfx.h"
#include "tween.h"
#include "gpu_int.h"
#include "../include/native.h"

int g_gpu_models = 1, g_pixel_light;
SAVED static int s_on; /* as the fight or the map began: how much room its packets were given goes with it, and with its savestate */
float g_flat_z;

/* --- the tables --- */

#define START_OVER (64 << 10)  /* polygons past which a new fight or map starts the tables over */
#define TOO_MANY (256 << 10)   /* and a frame, wherever it is */
#define MAPS 16384             /* where the game has its meshes, a power of two */

static ScenePoint *s_point;
static ScenePoly *s_poly;
static int s_npoint, s_npoly, s_cpoint, s_cpoly;
static unsigned s_tables = 1;
static SceneMesh *s_mesh[1024]; /* by their hash */
static struct { const void *at; SceneMesh *mesh; } s_map[MAPS];
static int s_nmap;

static int room(void *pp, int *cap, int want, size_t size) {
    void **p = pp, *q;
    int n = *cap;

    if (want <= n) {
        return 1;
    }
    n = SDL_max(n * 2, want + 256);
    if ((q = SDL_realloc(*p, (size_t)n * size)) == NULL) {
        return 0;
    }
    *p = q, *cap = n;
    return 1;
}

static uint32_t hash(uint32_t h, const void *p, size_t n) {
    const uint32_t *w = p;

    for (n /= 4; n > 0; n--) {
        h = (h ^ *w++) * 16777619u;
        h ^= h >> 15;
    }
    return h;
}

/* A mesh as the game's drawer walks it (FIGHTSTG_drawMesh), into the tables' next places; WHY: what it has that can't be. What a
   command sets lasts until another one, as there: a polygon with no texture of its own has the last one's.
   BONES: 4 bones and 4 weights a point, NULL for a mesh of one bone; UV16: a hi-res skin's texels, two a corner */
static SceneMesh *convert(const int16_t *v, const int16_t *n, const uint8_t *cmd, const uint8_t (*bones)[8], const uint16_t *uv16, const char **why) {
    int nv = v[0], nn = n[0], i, j, k, quad = 0, textured = 0, lit = 0, gouraud = 0, abr = 0, np = 0, corner = 0, most = 0, ntex = 0;
    int u = 0, vv = 0, dx = 0, cx = 0, cy = 0, tp = 0, mode = 0;
    const uint8_t *start = cmd;
    uint8_t rgb[4][3] = {{0}}, uv[4][2] = {{0}};
    SceneTex tex[64];
    SceneMesh *m;
    uint64_t glow = 0;
    uint32_t h;

    *why = NULL;
    if (nv <= 0 || nn < 0 || !room(&s_point, &s_cpoint, s_npoint + nv + nn, sizeof *s_point)) {
        *why = "no points";
        return NULL;
    }
    for (i = 0; i < nv + nn; i++) {
        const int16_t *p = i < nv ? &v[3 * (i + 1)] : &n[3 * (i - nv + 1)];
        ScenePoint *o = &s_point[s_npoint + i];

        memset(o, 0, sizeof *o);
        o->x = p[0], o->y = p[1], o->z = p[2], o->weight[0] = 255;
        if (bones != NULL) {
            memcpy(o->bone, bones[i < nv ? i : i - nv], 4), memcpy(o->weight, bones[i < nv ? i : i - nv] + 4, 4);
            for (j = 1; j < 4; j++) { /* the heaviest first: the processor places the point by it (place_points) */
                for (k = j; k > 0 && o->weight[k] > o->weight[k - 1]; k--) {
                    uint8_t b = o->bone[k], w = o->weight[k];

                    o->bone[k] = o->bone[k - 1], o->weight[k] = o->weight[k - 1], o->bone[k - 1] = b, o->weight[k - 1] = w;
                }
            }
            most = SDL_max(most, SDL_max(SDL_max(o->bone[0], o->bone[1]), SDL_max(o->bone[2], o->bone[3])));
        }
    }
    while (*cmd != 0xFF) {
        int hi = *cmd >> 4, lo = *cmd & 15;

        if (cmd - start > 0x40000) {
            *why = "its commands don't end";
            return NULL;
        }
        if (hi != 0) {
            switch (hi) {
            case 8: quad = lo != 0; break;
            case 9: textured = lo; break;
            case 12: lit = lo; break;
            case 13: gouraud = lo; break;
            case 14: abr = lo; break;
            }
            cmd++;
        } else if (lo == 1) {
            u = cmd[1], vv = cmd[3], dx = cmd[2] * 64, cx = cmd[4], cy = cmd[5], tp = cmd[6] & 3, mode = abr ? abr - 1 : 0;
            cmd += 7;
        } else if (lo >= 2 && lo <= 5) {
            memcpy(rgb[lo - 2], cmd + 1, 3);
            cmd += 4;
        } else if (lo != 0) {
            *why = "a command the game hasn't";
            return NULL;
        } else {
            do {
                int c = 3 + quad;
                const uint8_t *at = cmd + 1, *nrm = at + c, *t = lit ? nrm + c : nrm;
                ScenePoly *o;

                if (!room(&s_poly, &s_cpoly, s_npoly + np + 1, sizeof *s_poly)) {
                    *why = "no memory";
                    return NULL;
                }
                o = &s_poly[s_npoly + np++];
                memset(o, 0, sizeof *o);
                for (i = 0; i < c; i++) {
                    if (at[i] >= nv || (lit && nrm[gouraud ? i : 0] >= nn)) {
                        *why = "a polygon of points it hasn't";
                        return NULL;
                    }
                    o->p[i] = at[i];
                    o->n[i] = (uint16_t)(nv + (lit ? nrm[gouraud ? i : 0] : 0));
                    if (textured) {
                        uv[i][0] = (uint8_t)(t[2 * i] + u), uv[i][1] = (uint8_t)(t[2 * i + 1] + vv);
                    }
                    o->uv[i][0] = uv16 != NULL ? uv16[2 * (corner + i)] : uv[i][0];
                    o->uv[i][1] = uv16 != NULL ? uv16[2 * (corner + i) + 1] : uv[i][1];
                }
                memcpy(o->rgb, rgb[0], 3);
                o->flags = (uint8_t)((quad ? SF_QUAD : 0) | (lit ? SF_LIT : 0));
                o->dx = (int16_t)dx, o->cx = (int16_t)cx, o->cy = (int16_t)cy, o->tp = (uint8_t)tp, o->abr = (uint8_t)(abr ? mode + 1 : 0);
                for (i = 0; i < ntex && (tex[i].dx != dx || tex[i].cx != cx || tex[i].cy != cy || tex[i].tp != tp); i++) {
                }
                if (i == ntex) {
                    if (ntex == (int)SDL_arraysize(tex)) {
                        *why = "more textures than there is room for";
                        return NULL;
                    }
                    tex[ntex++] = (SceneTex){(int16_t)dx, (int16_t)cx, (int16_t)cy, (uint8_t)tp};
                }
                o->skin = (uint16_t)i;
                glow |= (uint64_t)(textured && (o->abr == 2 || o->abr == 4)) << i;
                corner += c;
                cmd += 1 + c + (lit ? c : 0) + (textured ? 2 * c : 0);
            } while (*cmd == 0);
        }
    }
    h = hash(hash(2166136261u ^ (uint32_t)nv, &s_point[s_npoint], (size_t)(nv + nn) * sizeof *s_point), &s_poly[s_npoly], (size_t)np * sizeof *s_poly);
    for (m = s_mesh[h % SDL_arraysize(s_mesh)]; m != NULL; m = m->next) {
        if (m->hash == h && m->npoint == nv + nn && m->npoly == np && memcmp(&s_poly[m->poly], &s_poly[s_npoly], (size_t)np * sizeof *s_poly) == 0 &&
            memcmp(&s_point[m->point], &s_point[s_npoint], (size_t)(nv + nn) * sizeof *s_point) == 0) {
            return m; /* there already: what was written is left for the next one */
        }
    }
    if ((m = SDL_calloc(1, sizeof *m)) == NULL || (ntex > 0 && (m->tex = SDL_malloc((size_t)ntex * sizeof *tex)) == NULL)) {
        SDL_free(m);
        *why = "no memory";
        return NULL;
    }
    if (ntex > 0) {
        memcpy(m->tex, tex, (size_t)ntex * sizeof *tex);
    }
    m->hash = h, m->ntex = ntex, m->glow = glow, m->nvert = nv, m->bones = most + 1;
    m->point = s_npoint, m->npoint = nv + nn, s_npoint += nv + nn;
    m->poly = s_npoly, m->npoly = np, s_npoly += np;
    m->next = s_mesh[h % SDL_arraysize(s_mesh)], s_mesh[h % SDL_arraysize(s_mesh)] = m;
    return m;
}

SceneMesh *scene_convert(const int16_t *vertices, const int16_t *normals, const uint8_t *commands, const uint16_t *uv16, const char **why) {
    return convert(vertices, normals, commands, NULL, uv16, why);
}

/* The mesh whose commands are at AT; NULL with *there 0: not seen yet, or 1: it can't be converted */
static int slot_of(const void *at) {
    int i = (int)(((uint32_t)(uintptr_t)at >> 1) * 2654435761u >> 18) & (MAPS - 1);

    while (s_map[i].at != NULL && s_map[i].at != at) {
        i = (i + 1) & (MAPS - 1);
    }
    return i;
}

static SceneMesh *remember(const NativeSceneMesh *m) {
    const char *why;
    int i = slot_of(m->commands);
    SceneMesh *o = convert(m->vertices, m->normals, m->commands, m->bones, m->uv, &why);

    if (o == NULL) {
        LOG("scene: a mesh is drawn the other way: %s", why);
    }
    if (s_map[i].at == NULL && ++s_nmap > MAPS / 2) { /* (the places of files long gone) */
        memset(s_map, 0, sizeof s_map);
        s_nmap = 1, i = slot_of(m->commands);
    }
    s_map[i].at = m->commands, s_map[i].mesh = o;
    return o;
}

static void tables_reset(void) {
    size_t i;

    for (i = 0; i < SDL_arraysize(s_mesh); i++) {
        while (s_mesh[i] != NULL) {
            SceneMesh *m = s_mesh[i];

            s_mesh[i] = m->next;
            SDL_free(m->tex);
            SDL_free(m);
        }
    }
    memset(s_map, 0, sizeof s_map);
    s_nmap = s_npoint = s_npoly = 0, s_tables++;
}

/* --- a frame --- */

typedef struct { const void *id; int row, n; } Bones;
typedef struct { const void *key; int row; } View;
typedef struct { int x, y, w, h; } Read;

typedef struct {
    float (*row)[4];
    uint32_t (*list)[2];
    SceneDraw *draw;
    Bones *bones;
    View *view;
    Read *read;
    struct { uint32_t hash; int polys, x, y, layer; } *model; /* what was drawn, for F8 */
    int nrow, nlist, ndraw, nbones, nview, nread, nmodel, crow, clist, cdraw, cbones, cview, cread, cmodel;
    unsigned serial, tables, when;
    int cut, whip, n;
    float mean;
} Frame;
static Frame s_fr[2], *s_f = &s_fr[0], *s_was = &s_fr[1]; /* being made; the one before */
static unsigned s_serial;

/* the layer being made: its instances and polygons until its flush */
typedef struct { uint32_t poly, inst; int next; uint8_t group, abr; } Node;
typedef struct { SDL_Surface *const *img; unsigned *tex; ScenePic *pic; } Group;
static Node *s_node;
static int s_nnode, s_cnode, s_head[4096], s_any;
static uint32_t (*s_shade)[2], (*s_wire)[2];
static int s_nshade, s_cshade, s_nwire, s_cwire, s_box[4], s_read0;
static Group s_group[32];
static int s_ngroup;
static float s_zfar;
static int s_moves, s_jumps; /* points whose way was measured, and those that jumped */
static float s_sum;
static unsigned s_ran; /* the frame drawn last */
static int s_new; /* the bones just asked for weren't in the last frame */

int native_scene_on(void) {
    return s_on;
}

int scene_on(void) {
    return s_on;
}

/* A fight or a map begins (its packets' room is about to be made): the option as it is now holds until the next one */
int native_scene_start(void) {
    s_on = g_gpu_models && g_depth && g_subpixel && g_perspective && gfx_now()->scene_ready();
    if (s_npoly > START_OVER) {
        tables_reset();
    }
    return s_on;
}

void scene_reset(void) {
    tables_reset();
    model_pics_reset();
    lamps_reset();
    s_nnode = s_nshade = s_nwire = s_any = 0;
    s_fr[0].serial = s_fr[1].serial = 0;
}

int scene_arg(const SceneDraw *d) {
    const ScenePic *p = d->pic;
    int a = p == NULL ? 0 : (p->page ? SA_EDGE : 0) | (p->own ? SA_OWN : 0) | (p->px[SP_NORMAL] != NULL ? SA_NORMAL : 0) | (p->px[SP_SHINE] != NULL ? SA_SHINE : 0) | (p->px[SP_GLOW] != NULL ? SA_GLOW : 0);

    return a | (d->lamps ? SA_LAMPS : 0) | (g_pixel_light || d->lamps || (a & (SA_NORMAL | SA_SHINE)) ? SA_LIGHT : 0);
}

void native_scene_new(const NativeSceneMesh *m) {
    if (s_on) {
        remember(m);
    }
}

/* drawFrame, before the layers' callbacks. A frame that fast forward won't draw is none: the one before stays the last */
void native_scene_begin(void) {
    Frame *f;

    if (!s_on || !native_ff_built()) {
        return;
    }
    if (s_npoly > TOO_MANY) {
        tables_reset();
    }
    f = s_was, s_was = s_f, s_f = f;
    f->nrow = f->nlist = f->ndraw = f->nbones = f->nview = f->nread = f->nmodel = 0;
    f->serial = ++s_serial, f->tables = s_tables, f->when = native_frame();
    f->cut = f->whip = f->n = 0, f->mean = 0;
    s_nnode = s_nshade = s_nwire = s_ngroup = s_any = s_read0 = s_moves = s_jumps = 0, s_zfar = s_sum = 0;
    lamps_begin();
    if (room(&f->row, &f->crow, SL_ROWS, sizeof *f->row)) { /* without memory nothing else of the frame has room either */
        memset(f->row, 0, SL_ROWS * sizeof *f->row), f->nrow = SL_ROWS;
    }
}

/* The frame before, when this one follows it */
static const Frame *before(void) {
    return s_was->serial != 0 && s_was->serial == s_f->serial - 1 && s_was->tables == s_f->tables && s_f->when - s_was->when <= 8 ? s_was : NULL;
}

static float (*rows(int n))[4] {
    if (!room(&s_f->row, &s_f->crow, s_f->nrow + n, sizeof *s_f->row)) {
        return NULL;
    }
    s_f->nrow += n;
    return &s_f->row[s_f->nrow - n];
}

/* The view the GTE has now, for the layer KEY: the last one's when nothing changed. Its row, -1 without memory */
static int view_row(const void *key) {
    float v[SV_ROWS][4], wind[3], (*r)[4];
    const Frame *b = before();
    int i, nth = 0;

    memset(v, 0, sizeof v);
    gte_scene_view(v);
    if (native_stage_wind(wind)) {
        v[SV_SWAY][0] = wind[0], v[SV_SWAY][1] = wind[1], v[SV_SWAY][2] = v[SV_SWAY][3] = wind[2];
    }
    if (s_f->nview > 0) {
        const View *l = &s_f->view[s_f->nview - 1];

        if (l->key == key && memcmp(s_f->row[l->row], v, (SV_PROJ + 1) * sizeof *v) == 0 && memcmp(s_f->row[l->row + SV_DIR], v[SV_DIR], (SV_ROWS - 1 - SV_DIR) * sizeof *v) == 0) {
            return l->row;
        }
    }
    for (i = 0; i < s_f->nview; i++) {
        nth += s_f->view[i].key == key;
    }
    memcpy(v[SV_WAS], v, (SV_PROJ + 1) * sizeof *v);
    for (i = 0; b != NULL && i < b->nview; i++) {
        if (b->view[i].key == key && nth-- == 0) {
            memcpy(v[SV_WAS], b->row[b->view[i].row], (SV_PROJ + 1) * sizeof *v);
            v[SV_SWAY][3] = b->row[b->view[i].row + SV_SWAY][2];
            break;
        }
    }
    if (!room(&s_f->view, &s_f->cview, s_f->nview + 1, sizeof *s_f->view) || (r = rows(SV_ROWS)) == NULL) {
        return -1;
    }
    memcpy(r, v, sizeof v);
    s_f->view[s_f->nview++] = (View){key, s_f->nrow - SV_ROWS};
    return s_f->nrow - SV_ROWS;
}

typedef struct { int16_t m[3][3], pad; int32_t t[3]; } Matrix; /* the game's MATRIX */

/* The bones of ID, as its instances share them; where each was in the last frame is beside it */
static int bones_row(const NativeSceneMesh *m) {
    const Matrix *w = m->place;
    const Frame *b = before();
    float (*r)[4];
    const float (*o)[4] = NULL;
    static int from; /* they come in the last frame's order */
    int i, j, k, n;

    for (i = s_f->nbones - 1; m->bones != NULL && i >= 0; i--) { /* a skin's chunks, one after another, and its other layer's */
        if (s_f->bones[i].id == m->id) {
            return s_f->bones[i].row;
        }
    }
    for (i = 0, n = b != NULL ? b->nbones : 0; i < n; i++) {
        const Bones *x = &b->bones[j = (from + i) % n];

        if (x->id == m->id && x->n == m->count) {
            o = (const float(*)[4])b->row[x->row], from = j + 1;
            break;
        }
    }
    s_new = o == NULL;
    if (!room(&s_f->bones, &s_f->cbones, s_f->nbones + 1, sizeof *s_f->bones) || (r = rows(m->count * SN_ROWS)) == NULL) {
        return -1;
    }
    for (i = 0; i < m->count; i++, r += SN_ROWS) {
        for (j = 0; j < 3; j++) {
            for (k = 0; k < 3; k++) {
                r[j][k] = w[i].m[j][k] / 4096.0f;
            }
            r[j][3] = (float)w[i].t[j];
        }
        for (j = 0; j < 4; j++) {
            r[SN_HIDE][j] = m->hide != NULL ? (float)m->hide[i][j] : 0;
        }
        memcpy(r[SN_WAS], o != NULL ? o[i * SN_ROWS] : r[SN_CUR], 3 * sizeof *r);
    }
    s_f->bones[s_f->nbones++] = (Bones){m->id, s_f->nrow - m->count * SN_ROWS, m->count};
    return s_f->bones[s_f->nbones - 1].row;
}

/* A * B, places of 3 rows */
static void times(float o[3][4], const float (*a)[4], const float (*b)[4]) {
    int i, j;

    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            o[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + (j == 3 ? a[i][3] : 0);
        }
    }
}

static inline void apply(float o[3], const float (*m)[4], const ScenePoint *p) {
    o[0] = m[0][0] * p->x + m[0][1] * p->y + m[0][2] * p->z + m[0][3];
    o[1] = m[1][0] * p->x + m[1][1] * p->y + m[1][2] * p->z + m[1][3];
    o[2] = m[2][0] * p->x + m[2][1] * p->y + m[2][2] * p->z + m[2][3];
}

/* The sky of the stage turns about the arena's middle (native_stage_drift): the bone of a mesh that is all horizon, turned */
static void drift(float (*r)[4], float c, float s) {
    int k;

    for (k = 0; k < 4; k++) {
        float x = r[0][k], z = r[2][k];

        r[0][k] = c * x + s * z, r[2][k] = -s * x + c * z;
    }
}

static int group_of(SDL_Surface *const *img, unsigned *tex, ScenePic *pic) {
    int i;

    for (i = 0; i < s_ngroup; i++) {
        if (s_group[i].img == img && s_group[i].pic == pic) {
            return i;
        }
    }
    if (s_ngroup == (int)SDL_arraysize(s_group)) {
        return -1;
    }
    s_group[s_ngroup] = (Group){img, tex, pic};
    return s_ngroup++;
}

static void reads(int x, int y, int w, int h) {
    int i;

    for (i = s_read0; i < s_f->nread; i++) {
        const Read *r = &s_f->read[i];

        if (r->x == x && r->y == y && r->w == w && r->h == h) {
            return;
        }
    }
    if (room(&s_f->read, &s_f->cread, s_f->nread + 1, sizeof *s_f->read)) {
        s_f->read[s_f->nread++] = (Read){x, y, w, h};
    }
}

static inline float det(const float *a, const float *b, const float *c) { /* twice the area, by the points' places times their depths */
    return a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0]);
}

/* Whether the PSX wouldn't draw a stage's polygon that stands upright: what comes out past 1023 x 511 pixels, a point nearer than half the
   projection's distance counting as there (its GTE's limit). Without this a prop by the camera, never seen in the game, covers the fight
   (stage 17's satellites). What lies flat is drawn whole: the PSX left holes in the ground. EYE: native_scene_mesh's, H the distance, AT: in the world */
static int stage_out(const float *const eye[4], int n, float h, float at[3][3]) {
    float x[4], y[4], s, t[3], u[3], m[3];
    int i, j, big = 0;

    for (i = 0; i < n; i++) {
        s = eye[i][2] * 2 > h ? 1 / eye[i][2] : 2 / h;
        x[i] = SDL_clamp(eye[i][0] * s, -1024.0f, 1023.0f), y[i] = SDL_clamp(eye[i][1] * s, -1024.0f, 1023.0f);
        for (j = 0; j < i; j++) {
            big |= (fabsf(x[i] - x[j]) >= 1024 || fabsf(y[i] - y[j]) >= 512) && !(i == 3 && j == 0); /* (the two triangles' sides) */
        }
    }
    if (!big) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        t[i] = at[1][i] - at[0][i], u[i] = at[2][i] - at[0][i];
    }
    m[0] = t[1] * u[2] - t[2] * u[1], m[1] = t[2] * u[0] - t[0] * u[2], m[2] = t[0] * u[1] - t[1] * u[0];
    return m[1] * m[1] < m[0] * m[0] + m[2] * m[2];
}

/* A part of an attack's model that adds to what is behind it lights the Digimon: from its middle, W its bones, in its palettes' colour */
static void shines(const NativeSceneMesh *m, const SceneMesh *o, const float (*w)[4]) {
    const ScenePoint *p = &s_point[o->point];
    float at[3], mid[3] = {0}, sum[4] = {0}, size = 0, top;
    int i, k;

    for (i = 0; i < o->nvert; i++) {
        apply(at, w + p[i].bone[0] * SN_ROWS, &p[i]);
        for (k = 0; k < 3; k++) {
            mid[k] += at[k] / (float)o->nvert;
        }
    }
    for (i = 0; i < o->nvert; i++) {
        apply(at, w + p[i].bone[0] * SN_ROWS, &p[i]);
        size += sqrtf((at[0] - mid[0]) * (at[0] - mid[0]) + (at[1] - mid[1]) * (at[1] - mid[1]) + (at[2] - mid[2]) * (at[2] - mid[2])) / (float)o->nvert;
    }
    for (i = 0; i < o->ntex; i++) {
        if (o->glow >> i & 1) {
            lamp_palette(((m->x + o->tex[i].cx) >> 4 & 63) * 16, (m->y + o->tex[i].cy) & 511, o->tex[i].tp == 0 ? 16 : 256, sum);
        }
    }
    top = SDL_max(sum[0], SDL_max(sum[1], sum[2]));
    if (top > 0) {
        for (k = 0; k < 3; k++) {
            sum[k] = sum[k] / top * (m->color >= 0 ? SDL_min((float)(m->color >> (8 * k) & 255) / 128, 1.0f) : 1);
        }
        lamp_model(mid, size, sum);
    }
}

/* A mesh of the layer whose callbacks are running (the game's patches call it from there; KEY is the layer). 1: it is the card's now,
   0: it has to be drawn as the game does */
int native_scene_mesh(const NativeSceneMesh *m, const void *key, int shift) {
    static float (*eye)[4]; /* a point before the camera: x and y times the depth, on the screen; the depth; past the horizon */
    static int ceye;
    static float (*comp)[3][4];
    static int ccomp;
    SceneMesh *o;
    const ScenePoint *p;
    const float (*v)[4], (*w)[4], (*pr);
    float (*r)[4], far = m->stage ? native_stage_horizon() : 0, cs, sn;
    int i, j, k, vr, br, ir, tr = 0, out = 15, allfar = far > 0, flags = 0, grp[64], n;

    if (!s_on) {
        return 0;
    }
    if (!native_ff_built()) {
        return 1;
    }
    i = slot_of(m->commands);
    o = s_map[i].at != NULL ? s_map[i].mesh : remember(m);
    if (o == NULL || o->bones > m->count) {
        return 0;
    }
    if (!room(&eye, &ceye, o->nvert, sizeof *eye) || !room(&comp, &ccomp, m->count, sizeof *comp) || (vr = view_row(key)) < 0 || (br = bones_row(m)) < 0) {
        return 0;
    }
    /* the textures: of VRAM, or of an atlas of the port's own */
    for (i = 0; i < o->ntex; i++) {
        const SceneTex *t = &o->tex[i];
        int tx = (m->x + t->dx) >> 6 & 15, ty = m->y & 256, cx = (m->x + t->cx) >> 4 & 63, cy = (m->y + t->cy) & 511;

        if (g_f3d_tag || m->hires >= 0 || m->pic != 0) {
            SDL_Surface *const *img = NULL;
            ScenePic *pic = m->pic != 0 && (m->hires >= 0 || (t->dx == 0 && t->tp == 0)) ? model_pic(m->pic, m->x, m->y, t->cx, t->cy) : NULL;
            unsigned *tex = NULL;
            float off[4] = {0, 0, 0, 0};

            if (m->hires >= 0) {
                const ScenePic *atlas = f3d_scene_hires(m->hires); /* its texels are the atlas', whatever it is drawn with */

                if (atlas != NULL) {
                    pic = pic != NULL ? pic : f3d_scene_hires(m->hires);
                    off[2] = 1.0f / (float)atlas->w, off[3] = 1.0f / (float)atlas->h;
                }
            } else if (pic != NULL) {
                off[2] = off[3] = 1 / 256.0f;
            } else if (!g_f3d_tag) { /* one of its textures that the picture hasn't */
                reads(tx * 64, ty, 64 << (t->tp > 2 ? 2 : t->tp), 256);
                reads(cx * 16, cy, t->tp == 0 ? 16 : 256, 1);
            } else {
                img = f3d_scene_page(tx | ty >> 4 | t->tp << 7, cx | cy << 6, &tex, off);
            }
            if ((img == NULL && pic == NULL && (g_f3d_tag || m->hires >= 0)) || (grp[i] = group_of(img, tex, pic)) < 0 || (r = rows(1)) == NULL) {
                return 0;
            }
            tr = i == 0 ? s_f->nrow - 1 : tr;
            memcpy(*r, off, sizeof off);
        } else {
            if ((grp[i] = group_of(NULL, NULL, NULL)) < 0) {
                return 0;
            }
            reads(tx * 64, ty, 64 << (t->tp > 2 ? 2 : t->tp), 256);
            reads(cx * 16, cy, t->tp == 0 ? 16 : 256, 1);
        }
    }
    if (rows(SI_ROWS) == NULL) {
        return 0;
    }
    ir = s_f->nrow - SI_ROWS;
    p = &s_point[o->point];
    v = (const float(*)[4])s_f->row[vr], pr = v[SV_PROJ];
    w = (const float(*)[4])s_f->row[br];
    for (i = 0; i < o->nvert && allfar; i++) {
        float at[3];

        apply(at, w, &p[i]);
        allfar = at[0] * at[0] + at[2] * at[2] >= far * far;
    }
    if (allfar && native_stage_drift(&cs, &sn)) {
        drift(s_f->row + br, cs, sn);
        if (s_new) {
            memcpy(s_f->row[br + SN_WAS], s_f->row[br], 3 * sizeof *s_f->row);
        }
    }
    flags = (m->bones != NULL ? SB_SKIN : 0) | (m->stage && !allfar && v[SV_SWAY][0] * v[SV_SWAY][0] + v[SV_SWAY][1] * v[SV_SWAY][1] > 0 ? SB_SWAY : 0) | (m->color >= 0 ? SB_COLOR : 0) | (m->lamp == 1 ? SB_LAMPS : 0);
    for (i = 0; i < m->count; i++) {
        times(comp[i], v, w + i * SN_ROWS);
    }
    for (i = 0; i < o->nvert; i++) { /* (a skin's point by its heaviest bone: near enough for its order and the fog) */
        int b = p[i].bone[0];
        float e[3];

        apply(e, (const float(*)[4])comp[b], &p[i]);
        eye[i][0] = pr[0] * pr[3] * e[0], eye[i][1] = pr[0] * e[1], eye[i][2] = e[2], eye[i][3] = 0;
        out &= (eye[i][0] + 400 * e[2] < 0) | (-eye[i][0] + 400 * e[2] < 0) << 1 | (eye[i][1] + 300 * e[2] < 0) << 2 | (-eye[i][1] + 300 * e[2] < 0) << 3;
        if (far > 0) {
            float at[3];

            apply(at, w + b * SN_ROWS, &p[i]);
            eye[i][3] = at[0] * at[0] + at[2] * at[2] >= far * far;
        }
    }
    if (m->lamp == 2 && o->glow != 0 && g_attack_lights) {
        shines(m, o, w);
    }
    if (out != 0 && !m->shadow) {
        return 1; /* all of it past one side of the picture */
    }
    if (key != NULL && m->bones == NULL) { /* how far its points went since the last frame: a cut, for display_fps */
        float q[3][4], a[3], b[3];
        const float *pw = v[SV_PWAS];

        times(q, v + SV_WAS, w + SN_WAS);
        for (i = 0; i < o->nvert; i += SDL_max(1, o->nvert / 4)) {
            apply(a, (const float(*)[4])comp[0], &p[i]), apply(b, (const float(*)[4])q, &p[i]);
            if (a[2] > 64 && b[2] > 64) {
                float d = fabsf(pr[0] * a[0] / a[2] * pr[3] - pw[0] * b[0] / b[2] * pw[3]) + fabsf(pr[0] * a[1] / a[2] - pw[0] * b[1] / b[2]);

                s_moves++, s_jumps += d > 40, s_sum += SDL_min(d, 256);
            }
        }
    }
    r = &s_f->row[ir];
    r[SI_MESH][0] = (float)o->point, r[SI_MESH][1] = (float)br, r[SI_MESH][2] = (float)vr, r[SI_MESH][3] = (float)flags;
    r[SI_TEX][0] = (float)m->x, r[SI_TEX][1] = (float)m->y, r[SI_TEX][2] = (float)tr, r[SI_TEX][3] = 0;
    r[SI_COLOR][0] = (float)(m->color & 255), r[SI_COLOR][1] = (float)(m->color >> 8 & 255), r[SI_COLOR][2] = (float)(m->color >> 16 & 255), r[SI_COLOR][3] = 0;
    if (room(&s_f->model, &s_f->cmodel, s_f->nmodel + 1, sizeof *s_f->model)) {
        s_f->model[s_f->nmodel].hash = o->hash, s_f->model[s_f->nmodel].polys = o->npoly, s_f->model[s_f->nmodel].x = m->x;
        s_f->model[s_f->nmodel].y = m->y, s_f->model[s_f->nmodel++].layer = g_f3d_tag ? 0 : m->layer;
    }
    if (m->wire) {
        if (!room(&s_wire, &s_cwire, s_nwire + o->npoly * 4, sizeof *s_wire)) {
            return 0;
        }
        for (i = o->poly; i < o->poly + o->npoly; i++) {
            for (k = 0; k < 3 + (s_poly[i].flags & SF_QUAD); k++) {
                s_wire[s_nwire][0] = (uint32_t)i, s_wire[s_nwire++][1] = (uint32_t)ir | (uint32_t)k << SL_EDGE;
            }
        }
        return 1;
    }
    if (m->shadow) {
        float q[2], b[3];
        int near = 0;

        if (s_nshade == 0) {
            s_box[0] = s_box[1] = 1 << 20, s_box[2] = s_box[3] = -(1 << 20);
        }
        if (!room(&s_shade, &s_cshade, s_nshade + o->npoly, sizeof *s_shade)) {
            return 0;
        }
        for (i = o->poly; i < o->poly + o->npoly; i++) {
            if (s_poly[i].abr == 0) { /* see-through parts (glows) cast none */
                s_shade[s_nshade][0] = (uint32_t)i, s_shade[s_nshade++][1] = (uint32_t)ir;
            }
        }
        for (i = 0; i < o->nvert; i++) { /* where it falls (SCENE_BODY has the same) */
            apply(b, w + p[i].bone[0] * SN_ROWS, &p[i]);
            if (b[1] < 0) {
                b[0] -= b[1] * (0x5A0 / 4096.0f), b[2] -= b[1] * (0x400 / 4096.0f);
            }
            b[1] = v[2][0] * b[0] + v[2][2] * b[2] + v[2][3];
            if (b[1] <= 64) {
                near = 1;
                continue;
            }
            q[0] = pr[0] * (v[0][0] * b[0] + v[0][2] * b[2] + v[0][3]) * pr[3] / b[1] + pr[1];
            q[1] = pr[0] * (v[1][0] * b[0] + v[1][2] * b[2] + v[1][3]) / b[1] + pr[2];
            q[0] = SDL_clamp(q[0], -2048.0f, 2048.0f), q[1] = SDL_clamp(q[1], -2048.0f, 2048.0f);
            s_box[0] = SDL_min(s_box[0], (int)q[0]), s_box[1] = SDL_min(s_box[1], (int)q[1]);
            s_box[2] = SDL_max(s_box[2], (int)q[0] + 1), s_box[3] = SDL_max(s_box[3], (int)q[1] + 1);
        }
        if (near) {
            s_box[0] = s_box[1] = -2048, s_box[2] = s_box[3] = 2048;
        }
        if (out != 0) {
            return 1;
        }
    }
    if (!s_any) {
        memset(s_head, -1, sizeof s_head);
        s_any = 1;
    }
    if (!room(&s_node, &s_cnode, s_nnode + o->npoly, sizeof *s_node)) {
        return 0;
    }
    for (i = o->poly, n = o->poly + o->npoly; i < n; i++) {
        const ScenePoly *q = &s_poly[i];
        const float *a = eye[q->p[0]], *b = eye[q->p[1]], *c = eye[q->p[2]], *d = q->flags & SF_QUAD ? eye[q->p[3]] : NULL;
        int z[4], bucket;
        Node *x;

        /* what turns its back; a skin's the card finds out, its points aren't exact here */
        if (m->bones == NULL && !(det(a, b, c) > 0 || (d != NULL && det(b, d, c) > 0))) {
            continue;
        }
        if (m->stage && !(far > 0 && a[3] + b[3] + c[3] == 3)) {
            const float *const e[4] = {a, b, c, d};
            float at[3][3];

            for (j = 0; j < 3; j++) {
                apply(at[j], w + p[q->p[j]].bone[0] * SN_ROWS, &p[q->p[j]]);
            }
            if (stage_out(e, 3 + (d != NULL), pr[0], at)) {
                continue;
            }
        }
        /* its place in the ordering table, as FIGHTSTG_projectMesh and the GTE's averages have it */
        for (j = 0; g_f3d_tag == 0 && j < 3 + (d != NULL); j++) {
            z[j] = ((int)SDL_clamp(eye[q->p[j]][2], 0.0f, 65535.0f) >> 2) >> (14 - shift);
        }
        bucket = g_f3d_tag ? (int)((d != NULL ? (a[2] + b[2] + c[2] + d[2]) / 4 : (a[2] + b[2] + c[2]) / 3) - v[2][3]) + 2048 : d != NULL ? (z[0] + z[1] + z[2] + z[3]) * 0x100 >> 12 : (z[0] + z[1] + z[2]) * 0x155 >> 12;
        bucket = SDL_clamp(bucket, 0, (1 << shift) - 1);
        x = &s_node[s_nnode];
        x->poly = (uint32_t)i, x->group = (uint8_t)grp[q->skin], x->abr = s_group[x->group].img == NULL && (s_group[x->group].pic == NULL || s_group[x->group].pic->own) ? q->abr : 0;
        x->inst = (uint32_t)ir | ((a[3] + b[3] + c[3] + (d != NULL ? d[3] : 1)) == 4 ? SL_FAR : 0u);
        x->next = s_head[bucket], s_head[bucket] = s_nnode++;
        if (q->abr == 0 && !(x->inst & SL_FAR)) {
            s_zfar = SDL_max(s_zfar, SDL_max(a[2], SDL_max(b[2], c[2])));
        }
    }
    return 1;
}

static void put_list(const uint32_t e[2]) {
    memcpy(s_f->list[s_f->nlist++], e, sizeof *s_f->list);
}

static SceneDraw *new_draw(int kind) {
    SceneDraw *d;

    if (!room(&s_f->draw, &s_f->cdraw, s_f->ndraw + 1, sizeof *s_f->draw)) {
        return NULL;
    }
    d = &s_f->draw[s_f->ndraw++];
    memset(d, 0, sizeof *d);
    d->kind = kind, d->first = s_f->nlist, d->read = s_read0;
    return d;
}

/* N draws from FIRST, drawn when the table's walk gets to BUCKET; the packet: {NATIVE_PRIM_SCENE << 24 | first, serial << 8 | n} */
static int marker(uint32_t *ot, int bucket, uint32_t **prim, const uint32_t *end, int first, int n) {
    uint32_t *p = *prim;

    if (n <= 0 || p + 3 > end) {
        return 0;
    }
    p[0] = (ot[bucket] & 0xFFFFFF) | 2u << 24;
    p[1] = (uint32_t)NATIVE_PRIM_SCENE << 24 | (uint32_t)first;
    p[2] = s_f->serial << 8 | (uint32_t)n;
    ot[bucket] = (ot[bucket] & 0xFF000000u) | NATIVE_TAG(p);
    *prim = p + 3;
    return 1;
}

/* The layer has run its callbacks (drawFrame): its draws, and their markers in its table OT of 1 << SHIFT entries. ACTOR: a model of the
   field, in OT's one entry */
void native_scene_flush(unsigned *ot, int shift, int actor, void *primp, const void *end) {
    uint32_t **prim = primp;
    int size = 1 << shift, b, i, g, first = s_f->ndraw, runb = 0, blends = 0;
    SceneDraw *d;

    if (!s_on || (s_nnode == 0 && s_nshade == 0 && s_nwire == 0)) {
        return;
    }
    lamps_rows(s_f->row); /* (the layers after this one may have more: they are written again) */
    if (!room(&s_f->list, &s_f->clist, s_f->nlist + s_nnode * 2 + s_nshade + s_nwire, sizeof *s_f->list)) {
        s_nnode = s_nshade = s_nwire = s_ngroup = s_any = 0, s_read0 = s_f->nread;
        return;
    }
    if (s_nshade > 0 && (d = new_draw(SD_SHADOW)) != NULL) {
        for (i = 0; i < s_nshade; i++) {
            put_list(s_shade[i]);
        }
        memcpy(d->box, s_box, sizeof d->box);
        d->n = s_nshade;
    }
    for (g = 0; g < s_ngroup && s_any; g++) {
        if ((d = new_draw(SD_OPAQUE)) == NULL) {
            break;
        }
        for (b = size - 1; b >= 0; b--) {
            for (i = s_head[b]; i >= 0; i = s_node[i].next) {
                if (s_node[i].group == g) {
                    put_list(&s_node[i].poly);
                    blends += s_node[i].abr != 0;
                }
            }
        }
        d->n = s_f->nlist - d->first, d->zfar = s_zfar;
        d->img = s_group[g].img, d->tex = s_group[g].tex, d->pic = s_group[g].pic, d->clear = actor && g == 0;
        d->nread = d->img == NULL && d->pic == NULL ? s_f->nread - s_read0 : 0;
        d->table = actor ? 0 : NATIVE_TAG(ot), d->shift = shift;
    }
    marker(ot, actor ? 0 : size - 1, prim, end, first, s_f->ndraw - first);
    /* the see-through ones, each at its depth, so that the effects' sprites go before and after them as they did; those of one kind
       with nothing of the table's between go together */
    for (b = size - 1, first = s_f->ndraw, d = NULL; b >= 0 && blends > 0 && s_any; b--) {
        if (b < runb && (ot[b + 1] & NATIVE_TAG_END) != NATIVE_TAG(&ot[b]) && first < s_f->ndraw) {
            marker(ot, runb, prim, end, first, s_f->ndraw - first);
            first = s_f->ndraw, d = NULL;
        }
        for (i = s_head[b]; i >= 0; i = s_node[i].next) {
            if (s_node[i].abr == 0) {
                continue;
            }
            if (d == NULL || d->semi != s_node[i].abr - 1 || d->pic != s_group[s_node[i].group].pic) {
                if ((d = new_draw(SD_BLEND)) == NULL) {
                    break;
                }
                d->semi = s_node[i].abr - 1, d->pic = s_group[s_node[i].group].pic, d->nread = d->pic == NULL ? s_f->nread - s_read0 : 0;
            }
            put_list(&s_node[i].poly), d->n++, blends--;
            runb = b;
        }
        if (s_f->ndraw - first > 200) { /* (a marker counts to 255) */
            marker(ot, runb, prim, end, first, s_f->ndraw - first);
            first = s_f->ndraw, d = NULL;
        }
    }
    marker(ot, runb, prim, end, first, s_f->ndraw - first);
    if (s_nwire > 0 && (d = new_draw(SD_WIRE)) != NULL) {
        for (i = 0; i < s_nwire; i++) {
            put_list(s_wire[i]);
        }
        d->n = s_nwire;
        marker(ot, 0, prim, end, s_f->ndraw - 1, 1);
    }
    s_nnode = s_nshade = s_nwire = s_ngroup = s_any = 0, s_read0 = s_f->nread, s_zfar = 0;
}

/* The layers have all run: whether the camera cut. Most of what is drawn far from where it was, all of a sudden (a camera that whips
   round moved nearly as much in the frame before), as tween.c's cut() */
void native_scene_end(void) {
    Frame *f = s_f;

    if (!s_on || f->serial == 0 || f->n > 0) {
        return;
    }
    f->n = s_moves, f->mean = s_moves > 0 ? s_sum / (float)s_moves : 0;
    f->whip = s_moves >= 24 && s_jumps * 5 > s_moves * 2;
    f->cut = f->whip && f->mean > s_was->mean * 2.5f;
}

int scene_moved(float *mean, int *whip) {
    const Frame *f = s_fr[0].serial == s_ran ? &s_fr[0] : &s_fr[1];

    if (!s_on || f->serial != s_ran || f->n == 0) {
        return -1;
    }
    *mean = f->mean, *whip = f->whip;
    return f->cut;
}

const SceneData *scene_data(unsigned serial) {
    static SceneData d;
    const Frame *f = s_fr[0].serial == serial ? &s_fr[0] : &s_fr[1];

    if (serial == 0 || f->serial != serial || f->tables != s_tables) {
        return NULL;
    }
    d = (SceneData){s_point, s_poly, s_npoint, s_npoly, s_tables, (const float(*)[4])f->row, (const uint32_t(*)[2])f->list, f->nrow, f->nlist, f->serial};
    return &d;
}

/* --- the table's walk (gpu_draw.c) --- */

static struct { uint32_t base; int size; float unit; } s_table; /* the table whose models are drawn: where it is, how deep each entry is */

void scene_entry(const uint32_t *p) {
    uint32_t i = NATIVE_TAG(p) - s_table.base;

    if (s_table.size != 0 && i < (uint32_t)s_table.size) {
        g_flat_z = i == 0 ? 0 : i == (uint32_t)s_table.size - 1 ? 1e6f : ((float)i + 0.5f) * s_table.unit;
    }
}

void scene_table_end(void) {
    s_table.size = 0, g_flat_z = 0;
}

void scene_run(uint32_t index, uint32_t word) {
    const SceneData *data = scene_data(word >> 8);
    Frame *f = s_fr[0].serial == word >> 8 ? &s_fr[0] : &s_fr[1];
    int n = (int)(word & 255), i, r;

    if (data == NULL || (int)index + n > f->ndraw || g_gpu.x2 < g_gpu.x1) {
        return;
    }
    s_ran = f->serial;
    for (i = (int)index; i < (int)index + n; i++) {
        SceneDraw *d = &f->draw[i];
        const int clip[4] = {GPU_CLIP};

        memcpy(d->clip, clip, sizeof clip);
        d->place[0] = g_gpu_map.s, d->place[1] = g_gpu_map.a + ((float)g_gpu.ox - g_gpu_map.a) * g_gpu_map.s + g_gpu_map.d;
        d->place[2] = 1, d->place[3] = (float)g_gpu.oy;
        d->dither = g_gpu.dither && g_dither_on;
        d->k = 0, d->was = f->cut ? 0.0f : tween_step();
        d->lamps = g_attack_lights && f->row[0][0] > 0;
        memset(d->need, 0, sizeof d->need);
        for (r = d->read; r < d->read + d->nread; r++) {
            const Read *a = &f->read[r];
            int x, y;

            soft_read(a->x, a->y, a->w, a->h);
            for (y = a->y >> 6; y <= (a->y + a->h - 1) >> 6 && y < 8; y++) {
                for (x = a->x >> 6; x <= (a->x + a->w - 1) >> 6; x++) {
                    d->need[y] |= (uint16_t)(1u << (x & 15));
                }
            }
        }
        if (d->clear) {
            gfx_depth_clear();
        }
        if (d->kind == SD_SHADOW) {
            d->box[0] = (int)((float)d->box[0] * d->place[0] + d->place[1]), d->box[2] = (int)((float)d->box[2] * d->place[0] + d->place[1]) + 1;
            d->box[1] += g_gpu.oy, d->box[3] += g_gpu.oy;
            d->box[0] = SDL_max(d->box[0], clip[0]), d->box[1] = SDL_max(d->box[1], clip[1]);
            d->box[2] = SDL_min(d->box[2], clip[2] + 1), d->box[3] = SDL_min(d->box[3], clip[3] + 1);
        }
        gfx_scene(data, d);
        if (d->table != 0) { /* from here on the table's 2D packets go by their depth */
            s_table.base = d->table, s_table.size = 1 << d->shift, s_table.unit = (float)(4 << (16 - d->shift)), g_flat_z = 1e6f;
        }
        if (d->kind == SD_SHADOW) {
            gfx_shadows_resolve();
        }
    }
}

void scene_log(FILE *out) {
    int i;

    fprintf(out, "models by the graphics card: %s\n", s_on ? "on" : "off");
    for (i = 0; s_on && i < s_f->nmodel; i++) {
        fprintf(out, "  mesh %08X, %d polygons, texture at %d,%d, layer %04X\n", s_f->model[i].hash, s_f->model[i].polys, s_f->model[i].x, s_f->model[i].y,
                s_f->model[i].layer);
    }
    fprintf(out, "  %d meshes' points, %d polygons in the tables; %d rows and %d polygons this frame, in %d draws\n", s_npoint, s_npoly, s_f->nrow, s_f->nlist, s_f->ndraw);
}
