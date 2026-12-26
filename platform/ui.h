/* The UI theme runtime (docs: ui-themes.md): themes of JSON screens, components and tokens, drawn as triangles over the game's
   picture. Shared unchanged by the game (ui_game.c, the backends' ui.c) and the UI editor (uiedit/): no game state, window or
   input here. A theme is read and checked once (ui_theme_load); a frame (ui_frame) only walks what was built, without allocating. */
#ifndef DW3_UI_H
#define DW3_UI_H

#include <stdint.h>

#define UI_SCHEMA 1

/* --- what is drawn --- */
typedef struct {
    float x, y, u, v; /* window pixels; the texture's 0..1 */
    uint32_t c;       /* premultiplied RGBA, r in the low byte */
} UiVtx;

/* A texture: premultiplied RGBA pixels the runtime owns; id is the backend's (0 until it made one), remade when gen moves on.
   An indexed one (a .uit file, ui_doc.c) has no px: a byte a pixel into 256 premultiplied colours, looked up as it is drawn, never filtered */
typedef struct UiTex {
    int w, h;
    uint8_t *px;
    uint8_t *ix;
    uint32_t *pal;       /* 256 colours, r in the low byte, with ix after them in the same block */
    unsigned pal_id;     /* the backend's texture of the colours */
    unsigned id, made_gen, dev; /* the backend's texture, the gen it holds and the device it was made on */
    unsigned gen;
    int dy0, dy1; /* rows [dy0, dy1) written since the last upload, for a texture that changes in place (a text atlas); empty: the whole one goes up */
    int nearest; /* drawn without filtering (pixel art) */
} UiTex;

typedef struct {
    int first, count; /* vertices, 3 a triangle */
    UiTex *tex;       /* never NULL: the white texel for plain colours */
    int clip[4];      /* x, y, w, h in window pixels */
} UiBatch;

typedef struct {
    UiVtx *v;
    int nv, cap_v;
    UiBatch *b;
    int nb, cap_b;
    int overflow; /* triangles that did not fit this frame */
    float sub;    /* 0..1 taken off every colour drawn: the game's own fade, which subtracts */
} UiDrawList;

/* Set by whoever draws (a backend): told before a texture's pixels go, so its own copy goes too */
extern void (*ui_tex_freed)(UiTex *t);

/* --- the data a theme shows --- */
enum { UI_T_NUM = 1, UI_T_STR, UI_T_IMG, UI_T_LIST };
typedef struct {
    const char *name; /* "player.hp", "tech.list[].name" ([] = an index); a list: "tech.list" (its value is the count) */
    int type;         /* UI_T_* */
    double lo, hi;    /* the range a number keeps to (the editor's sliders) */
    const char *desc;
} UiBindingDef;

typedef struct {
    int type;        /* UI_T_NUM, UI_T_STR, UI_T_IMG; 0 nothing (the game has no value now) */
    double num;
    const char *str; /* valid for the frame */
    UiTex *img;
} UiValue;

/* Who fills the values: the game's adapters or the editor's simulation. get gives binding id (its index in defs) with up to two list indices */
typedef struct {
    const UiBindingDef *defs;
    int ndefs;
    int (*get)(void *ctx, int id, const int idx[2], UiValue *out);
    void *ctx;
} UiProvider;

/* --- where it is drawn --- */
typedef struct {
    float x, y, w, h; /* the game picture's rectangle in the window, pixels */
    int win_w, win_h;
    int wide;         /* 16:9 */
} UiView;

/* The game picture's place in a window, as the backends' present computes it (letterbox, integer scale) */
void ui_view_from_window(int win_w, int win_h, int wide, int integer_scale, UiView *v);

/* --- errors --- */
#define UI_MAX_ERRORS 64
typedef struct {
    int n, errors, warnings;
    struct {
        int warning;
        char text[240]; /* "file: element/path: property: why" */
    } item[UI_MAX_ERRORS];
} UiErrors;

/* --- themes --- */
/* The editor's: files it holds in memory (unsaved edits) instead of the disk's. read gives malloc'd text (SDL_free) or NULL for "read the disk";
   list gives one SDL_free block (pointers, then the names, the pointers NULL-terminated) of the *.json names in a folder, or NULL for the disk */
extern char *(*ui_read_hook)(const char *path, long *len);
extern char **(*ui_list_hook)(const char *dir, int *n);

typedef struct UiTheme UiTheme;

/* Reads data/ui/<theme> (dir), every screen, component, token, image and font, checked against the bindings in p.
   NULL when anything is an error (err says what); warnings do not stop it */
UiTheme *ui_theme_load(const char *dir, const UiProvider *p, UiErrors *err);
void ui_theme_free(UiTheme *t);
const char *ui_theme_id(const UiTheme *t);
int ui_screen_count(const UiTheme *t);
const char *ui_screen_name(const UiTheme *t, int i);
int ui_screen_find(const UiTheme *t, const char *name); /* -1: the theme has no such screen */
void ui_screen_show(UiTheme *t, int screen, int on);    /* starts its show / hide animations */
int ui_screen_shown(const UiTheme *t, int screen);
void ui_screen_cut(UiTheme *t, int screen);
int ui_screen_active(const UiTheme *t, int screen); /* shown, or still playing its hide animations */

/* The frame: animations stepped by dt seconds, values read from the provider, every shown screen's triangles into out */
void ui_frame(UiTheme *t, const UiView *view, float dt, UiDrawList *out);
void ui_drawlist_init(UiDrawList *d, int cap_v, int cap_b);
void ui_drawlist_free(UiDrawList *d);

/* The editor's: the elements of a screen at a window point, top first; their boxes from the last frame */
typedef struct {
    int node;
    float box[4]; /* window pixels: x, y, w, h */
} UiHit;
int ui_hit(const UiTheme *t, int screen, float px, float py, UiHit *hits, int max);
int ui_node_box(const UiTheme *t, int node, float box[4]); /* 0: not drawn last frame */
const char *ui_node_path(const UiTheme *t, int node, char *buf, int n); /* "player/hp" */
int ui_node_find(const UiTheme *t, int screen, const char *path);       /* the node of a path from ui_node_path, or -1 */
float ui_screen_canvas_h(const UiTheme *t, int screen);                 /* the screen's design height in units */

/* Bindings by name: the index in p->defs and the list indices of "tech.list[3].name"; -1 for none */
int ui_binding_parse(const UiProvider *p, const char *name, int idx[2]);

/* Drawing a list: the OpenGL 3.3 renderer (ui_gl.c), shared by the game's OpenGL backend and the editor. w x h: the framebuffer's pixels */
int ui_gl_init(void);
void ui_gl_draw(const UiDrawList *l, int w, int h);
extern int ui_gl_uploads;
extern long ui_gl_upload_bytes;
extern double ui_gl_ms;
void ui_gl_shutdown(void);

/* ui_disc.c: where the game's data is (files/, SLES_039.36), for "disc:" images and fonts; and the game's text codes */
extern const char *ui_disc_dir;
extern const char UI_DISC_P1[0x2C];     /* 01 nn: punctuation */
#define UI_ICON 0xE000                  /* U+E000 + nn: the icon 01 nn of the game's texts (buttons, arrows, stats) */
/* Set by the game: the picture shown instead of the game's icon 01 nn (the button prompt chosen in the options), straight
   RGBA; NULL keeps the game's own. ui_text_flush after it changes */
extern const uint8_t *(*ui_button_image)(int nn, int *w, int *h, int *pitch);
void ui_text_flush(void);
extern const char *const UI_DISC_P2[56]; /* 01 3b..72: accented letters, UTF-8 */

/* The schema's property list, for the editor and the JSON Schema file: per type, the keys it takes, NULL-terminated */
const char *const *ui_type_keys(const char *type);
extern const char *const UI_TYPES[]; /* NULL-terminated */

#endif
