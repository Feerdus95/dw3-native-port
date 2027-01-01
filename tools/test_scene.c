/* platform/scene.c: the meshes as the card has them against a walk of their commands written apart, as the game's drawer does it: made-up
   ones, then every mesh of the disc when its files are there (data/files); and a frame's list, in the order of its ordering table */
#include <stdio.h>
#include "../platform/scene.c"

int g_depth = 1, g_subpixel = 1, g_perspective = 1, g_dither_on, g_f3d_tag, g_log;
DrawState g_gpu;
GpuMap g_gpu_map = {0, 1, 0, 0, 1};
static int ready(void) { return 1; }
static const struct Gfx GFX_ = {.scene_ready = ready};
const struct Gfx *gfx_now(void) { return &GFX_; }
void gfx_scene(const SceneData *data, const SceneDraw *d) { (void)data, (void)d; }
void gfx_depth_clear(void) {}
void gfx_shadows_resolve(void) {}
void soft_read(int x, int y, int w, int h) { (void)x, (void)y, (void)w, (void)h; }
float tween_step(void) { return 1; }
int native_ff_built(void) { return 1; }
static unsigned s_frame_;
unsigned native_frame(void) { return s_frame_; }
int native_stage_wind(float o[3]) { (void)o; return 0; }
int native_stage_drift(float *c, float *s) { (void)c, (void)s; return 0; }
float native_stage_horizon(void) { return 0; }
struct SDL_Surface *const *f3d_scene_page(int tp, int clut, unsigned **tex, float off[4]) { (void)tp, (void)clut, (void)tex, (void)off; return NULL; }
void model_pics_reset(void) {}
ScenePic *model_pic(int fid, int x, int y, int cx, int cy) { (void)fid, (void)x, (void)y, (void)cx, (void)cy; return NULL; }
ScenePic *f3d_scene_hires(int slot) { (void)slot; return NULL; }
uint16_t *g_vram;
int native_effect_glow(int set, int tick, float out[6]) { (void)set, (void)tick, (void)out; return 1; }
static float s_eye_z;
void gte_scene_view(float r[SV_ROWS][4]) { /* looks down +z, h 350 */
    memset(r, 0, SV_ROWS * sizeof *r);
    r[0][0] = r[1][1] = r[2][2] = 1, r[2][3] = s_eye_z;
    r[SV_PROJ][0] = 350, r[SV_PROJ][1] = 160, r[SV_PROJ][2] = 120, r[SV_PROJ][3] = 1;
}

static int s_bad, s_meshes;
static long s_polys;
#define CHECK(x, ...) do { if (!(x)) { if (s_bad++ < 10) { printf("FAIL line %d: ", __LINE__), printf(__VA_ARGS__), puts(""); } } } while (0)

/* The reference: what the drawer's packet of each polygon says, read straight off the commands */
typedef struct { int quad, tex, lit, gouraud, abr; uint8_t c[6], rgb[3]; } State;
static int reference(const char *name, const int16_t *v, const int16_t *n, const uint8_t *p, const SceneMesh *m) {
    State s = {0};
    const uint8_t *f;
    int polys = 0, i;
    uint8_t uv[4][2] = {{0}};

    for (; *p != 0xFF;) {
        int k;

        if (*p >= 0x10) {
            if ((*p & 0xF0) == 0x80) { s.quad = *p & 1; }
            if ((*p & 0xF0) == 0x90) { s.tex = *p & 15; }
            if ((*p & 0xF0) == 0xC0) { s.lit = *p & 15; }
            if ((*p & 0xF0) == 0xD0) { s.gouraud = *p & 15; }
            if ((*p & 0xF0) == 0xE0) { s.abr = *p & 15; }
            p++;
            continue;
        }
        if (*p == 1) { memcpy(s.c, p + 1, 6), p += 7; s.c[5] |= (uint8_t)(s.abr ? (s.abr - 1) << 4 : 0); continue; }
        if (*p != 0) { if (*p == 2) { memcpy(s.rgb, p + 1, 3); } p += 4; continue; }
        k = s.quad ? 4 : 3, f = p + 1;
        if (m != NULL) {
            const ScenePoly *o = &s_poly[m->poly + polys];

            CHECK(polys < m->npoly, "%s: %d polygons", name, m->npoly);
            CHECK(!!(o->flags & SF_QUAD) == s.quad && !!(o->flags & SF_LIT) == !!s.lit, "%s: flags", name);
            CHECK(memcmp(o->rgb, s.rgb, 3) == 0 && !!o->abr == !!s.abr && (!o->abr || o->abr - 1 == (s.c[5] >> 4)), "%s: colour or blending, %d and %d", name, o->abr, s.c[5] >> 4);
            CHECK(o->dx == s.c[1] * 64 && o->cx == s.c[3] && o->cy == s.c[4] && o->tp == (s.c[5] & 3), "%s: texture", name);
            for (i = 0; i < k; i++) {
                const ScenePoint *a = &s_point[m->point + o->p[i]], *b = &s_point[m->point + o->n[i]];
                const int16_t *va = v + 3 * (f[i] + 1), *nb = n + 3 * ((s.lit ? f[k + (s.gouraud ? i : 0)] : 0) + 1);

                if (s.tex) {
                    const uint8_t *t = f + (s.lit ? 2 * k : k) + 2 * i;

                    uv[i][0] = (uint8_t)(t[0] + s.c[0]), uv[i][1] = (uint8_t)(t[1] + s.c[2]);
                }
                CHECK(a->x == va[0] && a->y == va[1] && a->z == va[2], "%s: a corner", name);
                CHECK(!s.lit || (b->x == nb[0] && b->y == nb[1] && b->z == nb[2]), "%s: a normal", name);
                CHECK(o->uv[i][0] == uv[i][0] && o->uv[i][1] == uv[i][1], "%s: a texel", name);
            }
        }
        p = f + k * (1 + (s.lit ? 1 : 0) + (s.tex ? 2 : 0));
        polys++;
    }
    return polys;
}

/* A model file's entries that are meshes: {6 offsets: vertices, normals, commands ...}, the first one 24 */
static void file(const char *path) {
    size_t n;
    uint8_t *b = SDL_LoadFile(path, &n);
    int32_t count, e, i, o[6];

    if (b == NULL || n < 64 || (memcpy(&count, b, 4), count <= 0 || count % 4 || (size_t)count > n || count / 4 > 4000)) {
        SDL_free(b);
        return;
    }
    for (i = 0; i < count / 4; i++) {
        const int16_t *v, *nr;
        const uint8_t *c;
        const char *why;
        SceneMesh *m;

        memcpy(&e, b + 4 * i, 4);
        if (e <= 0 || e % 4 || (size_t)e + 24 > n || (memcpy(o, b + e, 24), o[0] != 24 || o[1] < 24 || o[2] < 24 || o[1] > (1 << 24) || o[2] > (1 << 24)) || (size_t)e + o[1] + 8 > n || (size_t)e + o[2] + 8 > n || o[1] % 2) {
            continue;
        }
        v = (int16_t *)(b + e + o[0]), nr = (int16_t *)(b + e + o[1]), c = b + e + o[2];
        if (v[0] <= 0 || nr[0] < 0 || (size_t)((uint8_t *)(v + 3 * (v[0] + 1)) - b) > n || (size_t)((uint8_t *)(nr + 3 * (nr[0] + 1)) - b) > n || memchr(c, 0xFF, n - (size_t)(c - b)) == NULL) {
            continue;
        }
        if (s_npoly > TOO_MANY) {
            tables_reset();
        }
        m = scene_convert(v, nr, c, NULL, &why);
        if (m == NULL) { /* (not a mesh: other files begin like one) */
            continue;
        }
        CHECK(reference(path, v, nr, c, m) == m->npoly, "%s: %d polygons", path, m->npoly);
        s_meshes++, s_polys += m->npoly;
    }
    SDL_free(b);
}

static SDL_EnumerationResult each(void *user, const char *dir, const char *name) {
    char path[1024];

    (void)user;
    if (SDL_strlen(name) == 8 && SDL_strcmp(name + 4, ".bin") == 0) {
        SDL_snprintf(path, sizeof path, "%s%s", dir, name);
        file(path);
    }
    return SDL_ENUM_CONTINUE;
}

/* two triangles and a quad, at depths 1000, 3000 and 2000, the quad see-through; and one that turns its back */
static const int16_t V[] = {12, 0, 0, -50, -50, 1000, 50, -50, 1000, -50, 50, 1000, -50, -50, 3000, 50, -50, 3000, -50, 50, 3000, -50, -50, 2000, 50, -50, 2000, -50, 50, 2000,
                            50, 50, 2000, 0, 0, 500, 9, 9, 500};
static const int16_t NR[] = {1, 0, 0, 0, 0, -4096};
static const uint8_t CMD[] = {0x80, 0x90, 0xC0, 0xD0, 0xE0, 2, 10, 20, 30, 0, 0, 1, 2, 0, 3, 4, 5, 0, 0, 2, 1, 0x81, 0x91, 0xC1, 0xE2, 1, 8, 1, 16, 3, 4, 1, 0, 6, 7, 8, 9, 0, 0, 0, 0,
                              1, 2, 3, 4, 5, 6, 7, 8, 0xFF};

static void frames(void) {
    static uint32_t ot[1 << 8], prims[64];
    struct { int16_t m[3][3], pad; int32_t t[3]; } at = {{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, 0, {0, 0, 0}};
    NativeSceneMesh m = {.vertices = (void *)V, .normals = (void *)NR, .commands = (void *)CMD, .id = V, .place = (void *)&at, .count = 1, .color = -1, .hires = -1};
    int f, i;

    CHECK(native_scene_start(), "not on");
    for (f = 0; f < 3; f++) {
        uint32_t *prim = prims;
        const SceneData *d;

        for (i = 0; i < 256; i++) { /* as ClearOTagR */
            ot[i] = i ? NATIVE_TAG(&ot[i - 1]) : NATIVE_TAG_END;
        }
        s_frame_++, at.t[0] = f * 10;
        native_scene_begin();
        CHECK(native_scene_mesh(&m, ot, 8) == 1, "not taken");
        native_scene_flush(ot, 8, 0, &prim, prims + 64);
        native_scene_end();
        CHECK(prim == prims + 6, "%d words of markers, not 6", (int)(prim - prims));
        CHECK(NATIVE_TAG(prims) == (ot[255] & 0xFFFFFF), "the opaque ones don't go first");
        CHECK(NATIVE_TAG(prims + 3) == (ot[2000 / (4 << (16 - 8))] & 0xFFFFFF), "the see-through one isn't at its depth");
        CHECK(s_f->ndraw == 2 && s_f->draw[0].kind == SD_OPAQUE && s_f->draw[1].kind == SD_BLEND && s_f->draw[1].semi == 1, "%d draws", s_f->ndraw);
        d = scene_data(prims[2] >> 8);
        CHECK(d != NULL && d->nlist == 4, "the list"); /* its three, and the see-through one again by itself */
        if (d != NULL && d->nlist == 4) {
            const float (*b)[4] = d->row + (int)d->row[d->list[0][1]][1];

            CHECK(d->poly[d->list[0][0]].p[0] == 3 && d->poly[d->list[1][0]].p[0] == 6 && d->poly[d->list[2][0]].p[0] == 0, "not the farthest first");
            CHECK(d->list[3][0] == d->list[1][0], "the see-through one");
            CHECK(b[0][3] == f * 10 && b[SN_WAS][3] == (f ? f - 1 : 0) * 10, "where the bone was: %g, %g", b[0][3], b[SN_WAS][3]);
        }
    }
    scene_reset();
    CHECK(scene_data(prims[2] >> 8) == NULL, "a frame after the reset");
}

/* What of a stage the PSX wouldn't draw: a column by the camera, not the ground under it, nor the same column far away */
static void stage_sizes(void) {
    static float up[3][3] = {{0, 0, 0}, {0, -900, 0}, {300, 0, 0}}, flat[3][3] = {{0, 0, 0}, {0, 0, 900}, {300, 0, 0}};
    float eye[4][4] = {{-50 * 400, 300 * 400, 400}, {-50 * 400, -300 * 400, 400}, {50 * 400, 300 * 400, 400}, {50 * 400, -300 * 400, 400}};
    const float *const e[4] = {eye[0], eye[1], eye[2], eye[3]};
    int i;

    CHECK(stage_out(e, 4, 256, up) && stage_out(e, 3, 256, up), "a column by the camera");
    CHECK(!stage_out(e, 4, 256, flat), "the ground by the camera");
    for (i = 0; i < 4; i++) {
        eye[i][2] = 1600;
    }
    CHECK(!stage_out(e, 4, 256, up), "a column far away");
}

/* An attack's light follows its source, knows where it was, and goes out by itself; one of matter gives none */
static void lamps(void) {
    float r[SL_ROWS][4];
    int i, id, at[3] = {100, -50, 2000};

    lamps_reset(), lamps_begin(), s_eye_z = 0;
    native_effect_light(&id, 7, -1, 0, 3, 160, 120, at);
    CHECK(lamps_rows(r) == 0, "water shines");
    native_effect_light(&id, 7, -1, 0, 2, 160, 120, at);
    CHECK(lamps_rows(r) == 1 && r[2][0] > r[2][2] && fabsf(r[1][0]) < 1 && r[1][2] > 1000 && r[1][2] < 2000, "a fire's: %f %f %f", r[1][0], r[1][1], r[1][2]);
    lamps_begin(), native_effect_light(&id, 7, -1, 0, 2, 300, 120, at);
    CHECK(lamps_rows(r) == 1 && r[1][0] > 500 && fabsf(r[3][0]) < 1, "it moved from %f to %f", r[3][0], r[1][0]);
    for (i = 0; i < 20; i++) { lamp_model((float[3]){(float)i * 5000, 0, 0}, 300, (float[3]){1, 1, 1}); }
    CHECK(lamps_rows(r) == SL_LAMPS, "too many");
    for (i = 0; i < 12; i++) { lamps_begin(); }
    CHECK(lamps_rows(r) == 0, "still on");
}

int main(int argc, char **argv) {
    const char *why;
    SceneMesh *m = scene_convert(V, NR, CMD, NULL, &why);

    CHECK(m != NULL, "%s", why);
    if (m != NULL) {
        CHECK(reference("made up", V, NR, CMD, m) == 4 && m->npoly == 4 && m->ntex == 2, "%d polygons", m->npoly);
        CHECK(scene_convert(V, NR, CMD, NULL, &why) == m, "the same mesh twice");
    }
    tables_reset();
    frames();
    stage_sizes();
    lamps();
    SDL_EnumerateDirectory(argc > 1 ? argv[1] : NATIVE_DIR "/data/files", each, NULL);
    printf("%d meshes of the disc, %ld polygons\n", s_meshes, s_polys);
    return s_bad != 0;
}
