/* The 3D models drawn by the graphics card from tables (docs/escena-3d.md): each mesh is converted once (its points, its polygons) and a
   frame only says where its bones, the camera and the lights are. The card projects, lights and textures it. The game's patches hand the
   meshes over (include/native.h's native_scene_*), scene.c keeps the tables, and each renderer draws them (gl/scene.c, d3d12/scene.c) */
#ifndef SCENE_H
#define SCENE_H
#include <stdint.h>
#include <stdio.h>

struct SDL_Surface;

/* A picture of the port's own a model is textured with (scene_pic.c): its maps, each with its smaller sizes after it */
enum { SP_COLOR, SP_NORMAL, SP_SHINE, SP_GLOW, SP_MAPS };
typedef struct {
    int w, h, levels;
    int sharp;             /* seen from near, its texels are blocks */
    uint8_t *px[SP_MAPS];  /* RGBA; NULL: it hasn't that one */
    int own, page;         /* a mod's (model_pics.c): its polygons blend as the game's do; and it is a page of the game's, by its texels */
    unsigned tex[SP_MAPS]; /* the renderer's: their places on the card */
    int stale, box[4];     /* the card has to be given all of it, or this much: x0, y0 to x1, y1 */
} ScenePic;
void scene_pic_size(ScenePic *p, int w, int h);
uint8_t *scene_pic_room(ScenePic *p, int map); /* where a map goes, with its levels; NULL: no memory */
int scene_pic_set(ScenePic *p, int map, const void *rgba);
void scene_pic_stamp(ScenePic *p, int sx, int sy, int dx, int dy, int w, int h);
size_t scene_pic_bytes(const ScenePic *p); /* of a map, with its levels */
uint8_t *scene_pic_level(const ScenePic *p, int map, int level);
int scene_pic_news(const ScenePic *p, int level, int r[4]);
void scene_pic_sent(ScenePic *p);

/* A point, or a normal, as the card has it: 16 bytes */
typedef struct {
    int16_t x, y, z, pad;
    uint8_t bone[4], weight[4]; /* 255ths, the heaviest first */
} ScenePoint;

/* A polygon: 48 bytes. Places in the mesh's points: its corners and their normals */
typedef struct {
    uint16_t p[4], n[4];
    uint16_t uv[4][2];
    uint8_t rgb[3], flags; /* SF_* */
    int16_t dx;            /* its texture page, from the model's place in VRAM */
    uint8_t abr, tp;       /* blending + 1, 0 none; the page's depth */
    int16_t cx, cy;        /* its CLUT, the same */
    uint16_t skin;         /* which of the mesh's textures it has (SceneMesh.tex) */
    uint16_t pad;
} ScenePoly;
#define SF_QUAD 1
#define SF_LIT 2

typedef struct { int16_t dx, cx, cy; uint8_t tp; } SceneTex; /* a texture page and CLUT a mesh has */

typedef struct SceneMesh {
    uint32_t hash;
    int point, npoint; /* in the tables: its vertices, then its normals */
    int poly, npoly;
    int nvert, bones;
    SceneTex *tex;
    int ntex;
    uint64_t glow; /* those a polygon that adds to what is behind it has, a bit each */
    struct SceneMesh *next;
} SceneMesh;

/* One frame's: everything its draws read, in one piece each */
typedef struct {
    const ScenePoint *point;
    const ScenePoly *poly;
    int npoint, npoly;
    unsigned tables; /* another number: the tables started over (else they only grew) */
    const float (*row)[4];
    const uint32_t (*list)[2]; /* a polygon; its instance's row | SL_* */
    int nrow, nlist;
    unsigned serial; /* of the frame: another number, other rows and list */
} SceneData;
#define SL_FAR 0x80000000u /* of a stage's painted horizon: no fog */
#define SL_EDGE 28         /* a wireframe's edge, 0 to 3 */
#define SL_ROW 0xFFFFFFu

/* The rows. An instance: */
enum { SI_MESH, SI_TEX, SI_COLOR, SI_ROWS }; /* {point, first bone's row, view's row, flags SB_*}, {VRAM x, y, its textures' first row, 0}, {r, g, b, 0} */
#define SB_SKIN 1
#define SB_SWAY 2
#define SB_COLOR 4
#define SB_LAMPS 8 /* the lamps light it */
enum { SN_CUR, SN_HIDE = 3, SN_WAS, SN_ROWS = 7 }; /* a bone: its place now (3), {where its points go when it is hidden, hidden}, its place in the last frame (3) */
enum { SV_CUR, SV_PROJ = 3, SV_WAS, SV_PWAS = 7, SV_DIR, SV_COL = 11, SV_SWAY = 14, SV_ROWS = 15 };
/* a view: the world to the camera (3), {h, x, y, wide}, the same in the last frame (4), the lights' directions (3), their colours (3: r, g, b of each, {the back colour}),
   the wind {x, z, clock, last frame's} */

/* A frame's first rows are its lamps' (scene_lamp.c) */
#define SL_LAMPS 6
#define SL_ROWS (1 + 3 * SL_LAMPS)
void lamps_reset(void);
void lamps_begin(void);
int lamps_rows(float (*row)[4]);
void lamp_model(const float at[3], float size, const float rgb[3]);
void lamp_palette(int x, int y, int n, float sum[4]);
void lamp_picture(const struct SDL_Surface *s, float out[6]);

enum { SD_OPAQUE, SD_BLEND, SD_SHADOW, SD_WIRE };
typedef struct {
    int kind, semi;  /* SD_BLEND: the GPU's mode, 0 to 3 */
    int first, n;    /* in the list */
    struct SDL_Surface *const *img; /* its texture when it isn't VRAM: where the atlas' picture is */
    unsigned *tex;
    ScenePic *pic;   /* or a picture of the port's own: its colours go past the texel's */
    int clear;       /* over what is there, whatever its depth: a model of the field */
    /* set as it is drawn */
    int clip[4];
    float place[4];  /* a point's VRAM pixels: x * [0] + [1], y * [2] + [3] */
    int dither;
    int read, nread; /* the VRAM it is textured from (scene.c) */
    uint16_t need[8]; /* and the 64x64 blocks that is in */
    float k, was;    /* how far back to the last frame it is drawn (display_fps), and where its motion is counted from */
    int box[4];      /* SD_SHADOW: what it covers, in VRAM pixels */
    float zfar;      /* the farthest of its opaque polygons */
    uint32_t table;  /* SD_OPAQUE: its layer's ordering table, its entries 1 << shift; 0: a model of the field */
    int shift;
    int lamps;       /* its frame has some */
} SceneDraw;

int scene_on(void);
void scene_reset(void);      /* the game's memory was replaced (state.c) */
void scene_run(uint32_t draw, uint32_t serial); /* a marker's turn in its table (gpu_packets.c) */
int scene_moved(float *mean, int *whip); /* the camera's cut in the frame drawn last, and how far its points moved; -1: it had no models */
void scene_entry(const uint32_t *p); /* DrawOTag's: the table's walk is at P (g_flat_z) */
void scene_table_end(void);
extern float g_flat_z;       /* what depth the 2D packets have here, among the models of their table: 0 for none */
#define SA_EDGE 1   /* the shaders' s_arg.w: the picture is a page of the game's: kept inside each polygon's texels */
#define SA_LIGHT 2  /* the pixels work out the light */
#define SA_OWN 4    /* a mod's picture: a polygon that blends does it where the picture is half clear */
#define SA_NORMAL 8 /* and its other maps, 8 << (map - 1) */
#define SA_SHINE 16
#define SA_GLOW 32
#define SA_LAMPS 64 /* there are lamps */
int scene_arg(const SceneDraw *d); /* what D has of them */
extern const char *SCENE_COMMON, *SCENE_BODY, *SCENE_PIXEL; /* the shaders, in what GLSL and HLSL have alike: both kinds', the vertices', the pixels' */
const SceneData *scene_data(unsigned serial); /* NULL: gone */
SceneMesh *scene_convert(const int16_t *vertices, const int16_t *normals, const uint8_t *commands, const uint16_t *uv16, const char **why);
void gfx_scene(const SceneData *data, const SceneDraw *d); /* gfx.c */
void scene_log(FILE *f);     /* the models of the last frame (crash.c's F8) */

/* gte.c: the view as the GTE has it, SV_* but for the last frame's */
void gte_scene_view(float row[SV_ROWS][4]);
/* f3d.c: the atlas a model of the field is textured from, and where in it */
struct SDL_Surface *const *f3d_scene_page(int tp, int clut, unsigned **tex, float off[4]);
ScenePic *f3d_scene_hires(int slot);
#endif