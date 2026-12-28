/* The UI runtime's own (ui_*.c): the built theme. Not for its users, who see ui.h */
#ifndef DW3_UI_INT_H
#define DW3_UI_INT_H

#include "ui.h"

#define UI_MAX_NODES 16384
#define UI_MAX_EXPRS 65536
#define UI_MAX_SEGS 16384
#define UI_MAX_STATES 8192
#define UI_MAX_ANIMS 2048
#define UI_MAX_SCREENS 160
#define UI_MAX_FONTS 16
#define UI_MAX_TEX 512
#define UI_MAX_PTS 16
#define UI_MAX_FRAMES 128
#define UI_MAX_DEPTH 32
#define UI_MAX_FPOOL 4096
#define UI_MAX_GRAD 256

enum { N_GROUP, N_RECT, N_SHAPE, N_LINE, N_IMAGE, N_NINE, N_BAR, N_ARC, N_TEXT, N_NUMBER, N_COUNT };

typedef struct {
    float pos;
    uint32_t c; /* straight RGBA, r low */
} UiStop;

/* A fill: none, a colour, or a gradient (baked at load into a 256x1 texture) */
typedef struct {
    uint8_t kind; /* 0 none, 1 solid, 2 gradient */
    uint8_t n;
    float angle;  /* degrees, 0 left to right, 90 top to bottom */
    UiStop s[4];
    UiTex *tex;
} UiPaint;

typedef struct {
    float dx, dy, blur;
    uint32_t c;
} UiShadow;

/* Everything a state can change: plain values, compared byte by byte at load (ui_doc_state.c), so always memset first */
typedef struct UiProps {
    float x, y, w, h;
    uint8_t xpct, ypct, wpct, hpct; /* the value is a percent of the parent's size */
    uint8_t anchor;                 /* 0..8: tl tc tr cl c cr bl bc br */
    uint8_t stretch_x, stretch_y;   /* x/y = the near margin, w/h = the far one */
    uint8_t visible, clip;
    uint8_t preset, corners, nearest, trail_on; /* preset: 0 none, 1 cut-corner... (ui_doc_props.c); corners: bit per round corner */
    float cut;
    float pivot[2], rot, scale[2], opacity;
    int z;
    /* paint */
    UiPaint fill, track, trail_fill;
    float radius[4];
    float border_w;
    uint32_t border_c;
    UiShadow shadow, glow;
    /* group layout */
    uint8_t layout; /* 0 none, 1 row, 2 column, 3 grid, 4 stack (every child at the group's origin) */
    uint8_t lalign; /* 0 start, 1 centre, 2 end */
    int cols;
    float gap, pad[4];
    /* shape */
    int npts;
    float pts[UI_MAX_PTS][2]; /* units in the element's box */
    /* line */
    float to[2], line_w, dash[2];
    /* image, nine */
    UiTex *img;
    int frame, nframes;
    float (*frames)[4]; /* texels: x, y, w, h (the theme owns them) */
    uint32_t tint;
    uint8_t flip_x, flip_y, fit; /* fit: 0 stretch, 1 contain, 2 cover, 3 none */
    float slice[4];
    uint8_t hollow, tile;
    float frame_fps;
    int frame_count;
    /* bar, arc */
    uint8_t dir; /* 0 ltr, 1 rtl, 2 ttb, 3 btt */
    int segments;
    float seg_gap, trail_delay, trail_time;
    int nthr;
    struct {
        float below;
        UiPaint fill;
    } thr[4];
    float a0, a1, thick;
    /* text, number */
    int font;
    float size;
    uint32_t color;
    uint8_t align, valign, overflow; /* align: 0 left 1 centre 2 right; overflow: 0 visible 1 clip 2 wrap 3 marquee */
    float line_sp, tracking;
    float maxw; /* a nine that hugs its text: the widest it may get (0: no limit) */
    UiShadow tshadow;
    float outline_w;
    uint32_t outline_c;
    int digits;
    uint8_t sep;
    float roll;
} UiProps;

/* Conditions and number expressions, a tree in UiTheme.expr */
enum { E_NUM, E_STR, E_BIND, E_NOT, E_NEG, E_AND, E_OR, E_EQ, E_NE, E_LT, E_LE, E_GT, E_GE, E_ADD, E_SUB, E_MUL, E_DIV, E_WIDE, E_FILLED };
typedef struct {
    uint8_t op;
    int a, b;       /* operands */
    double num;
    char *str;
    int bind, idx[2];
    uint64_t cells; /* E_FILLED: a bit per cell of the image (str) with anything drawn in it, idx = its grid; set at load */
} UiExpr;

/* A text's pieces: literal, a value (expr) with its format, or an inline image */
typedef struct {
    uint8_t kind; /* 0 literal, 1 value, 2 image */
    char *lit;
    int expr;
    int width, prec; /* {x:03} width 3 zero-padded (prec -1), {x:.1} one decimal */
    uint8_t zero;
} UiSeg;

/* A state: when cond holds, the bytes of node's props that patched changes */
typedef struct {
    int node, cond;
    UiProps patched;
    uint16_t nr;
    struct {
        uint16_t off, len;
    } r[24];
} UiState;

/* An animation track on a node */
enum { TR_ALWAYS, TR_SHOW, TR_HIDE, TR_WHEN, TR_CHANGE };
typedef struct {
    int node, trigger, expr, loop, ease, nk;
    float dur, out; /* out: a "when" one plays back in this many seconds once it no longer holds, its node still drawn */
    struct {
        float t, dx, dy, opacity, scale, rot, sx, sy;
        uint8_t mask; /* 1 dx 2 dy 4 opacity 8 scale 16 rot 32 sx 64 sy (the width and the height alone, about the node's pivot) */
    } k[8];
    /* run time */
    float time;
    int running;
    double last;
    int was;
} UiAnim;

/* Channels eased toward their targets when they change (transition) */
enum { CH_X, CH_Y, CH_OPACITY, CH_SCALE, CH_VALUE, CH_COUNT };

typedef struct UiNode {
    int type;
    char id[48];
    int parent, child, next, screen, depth;
    UiProps base, cur;
    int vis_expr, val_expr, max_expr, frame_expr, img_expr;
    int xb_expr, yb_expr; /* x_bind, y_bind: a number added to the node's x and y (a map's scroll, a pointer) */
    int seg0, nseg;
    int trans_mask, trans_ease;
    float trans_dur;
    /* run time */
    float ch_from[CH_COUNT], ch_to[CH_COUNT], ch_now[CH_COUNT], ch_t[CH_COUNT];
    int ch_init;
    float trail, trail_hold, roll_now, marquee_t;
    float anim_dx, anim_dy, anim_op, anim_sc, anim_rot, anim_sx, anim_sy;
    float box[4];   /* window pixels, last frame */
    float lbox[4];  /* design units: x, y, w, h in the screen */
    int drawn;      /* the frame number it was drawn in */
    uint8_t shown;  /* visible this frame */
    int closing;    /* an animation with "out" is taking it away: drawn though not visible */
    int seq;        /* its place in the frame's drawing order */
    float slot[2];  /* where its parent's layout put it */
} UiNode;

typedef struct {
    char name[48];
    int root;
    float cw, ch;
    int shown;
    float show_t, hide_dur; /* since it last changed; how long its hide animations run */
} UiScreen;

typedef struct {
    char id[32];
    unsigned char *data; /* the TTF, kept for the rasteriser */
    void *info;          /* stbtt_fontinfo */
    int disc;            /* 1..3: one of the game's own bitmap fonts ("disc:font/n"), data and info NULL; 0 a TTF */
    int pal;             /* the game font's palette, "disc:font/n@pal": 0 white, 2 buttons, 3 yellow, 4 green, 6 purple, 7 grey */
} UiFont;

struct UiTheme {
    char id[64], dir[1024];
    int wide;            /* the view drawn now is 16:9 (expression view.wide) */
    UiProvider prov;
    UiNode *node;
    int nnode;
    UiExpr *expr;
    int nexpr;
    UiSeg *seg;
    int nseg;
    UiState *state;
    int nstate;
    UiAnim *anim;
    int nanim;
    UiScreen screen[UI_MAX_SCREENS];
    int nscreen;
    UiFont font[UI_MAX_FONTS];
    int nfont;
    UiTex *tex[UI_MAX_TEX];
    char *tex_path[UI_MAX_TEX];
    int ntex;
    float (*fpool[UI_MAX_FPOOL])[4]; /* frame tables the props point to */
    int nfpool;
    UiTex *grad[UI_MAX_GRAD];        /* the baked gradient strips, one per different set of stops */
    UiStop gstop[UI_MAX_GRAD][4];
    uint8_t gn[UI_MAX_GRAD];
    int ngrad;
    float k;                         /* units to window pixels of the screen being drawn */
    int seq;
    float safe[4];
    int frame;
    float time;
};

/* ui_expr.c */
int ui_expr_parse(UiTheme *t, const char *src, char *err, int nerr); /* -1 on error */
double ui_expr_num(UiTheme *t, int e);
int ui_expr_val(UiTheme *t, int e, UiValue *v);
int ui_format_parse(UiTheme *t, const char *src, int *seg0, int *nseg, char *err, int nerr);
int ui_format_text(UiTheme *t, int seg0, int nseg, char *out, int n, UiTex **imgs, int *img_at, int maximg, int *nimg);
void ui_expr_cells(UiTheme *t, UiErrors *err); /* after the load: the cells filled() asks about */

/* ui_geom.c: triangles into the list, through the node's transform */
typedef struct {
    float m[6];   /* units to window pixels: x' = m0 x + m1 y + m2, y' = m3 x + m4 y + m5 */
    int clip[4];
    float alpha;
} UiXf;
void ui_poly_fill(UiDrawList *d, const UiXf *xf, const float (*p)[2], int n, const UiPaint *paint, const float box[4], float feather_px);
void ui_poly_stroke(UiDrawList *d, const UiXf *xf, const float (*p)[2], int n, int closed, float width_px, uint32_t c, float feather_px);
void ui_quad_tex(UiDrawList *d, const UiXf *xf, const float r[4], const float uv[4], UiTex *tex, uint32_t c);
void ui_poly_tex(UiDrawList *d, const UiXf *xf, const float (*p)[2], int n, const float r[4], const float uv[4], UiTex *tex, uint32_t c);
void ui_quad_px(UiDrawList *d, const int clip[4], float x0, float y0, float x1, float y1, const float uv[4], UiTex *tex, uint32_t c);
int ui_round_rect(const float r[4], const float rad[4], float k, float (*out)[2], int max);
uint32_t ui_premul(uint32_t c, float a);
UiTex *ui_white(void);

/* ui_text.c */
int ui_font_load(UiTheme *t, const char *id, const char *path, char *err, int nerr);
void ui_fonts_free(UiTheme *t);
float ui_text_width(UiTheme *t, int font, float px, const char *s, float tracking_px);
float ui_text_line_h(UiTheme *t, int font, float px);
float ui_text_ascent(UiTheme *t, int font, float px);
/* draws one line at pen x, baseline y (window pixels) */
void ui_text_draw(UiDrawList *d, UiTheme *t, int font, float px, const char *s, float x, float y, uint32_t c, float tracking_px, const int clip[4]);
int ui_font_has(UiTheme *t, int font, unsigned cp);
void ui_text_frame(void); /* frees atlases unused for a while */

/* ui_disc.c: the original interface's graphics from the player's disc */
#define UI_DISC_CELL 24
typedef struct {
    int w, h, dx, dy, advance; /* original pixels */
    uint32_t px[UI_DISC_CELL * UI_DISC_CELL];
} UiDiscGlyph;
extern int ui_text_new_glyphs, ui_text_new_atlases;
uint8_t *ui_disc_image(const char *spec, int *w, int *h); /* "battle/12": SDL_free it; NULL: no such picture, or no disc data */
/* ui_disc.c's pieces for ui_status.c ("disc:status/..."): the data folder's files, TIM archives, a sprite sheet's frame (rev: the first part on
   top; altx >= 0: the 8-bit parts' own palette), and a VRAM of its own swapped in while composing */
int ui_disc_ready(void);
uint8_t *ui_disc_file(int id, size_t *n); /* SDL_free it */
const uint8_t *ui_disc_entry(const uint8_t *f, size_t n, int i); /* a file's entry (its offset table's i-th), NULL: none */
uint32_t *ui_disc_px(int w, int h); /* a clear picture, SDL_free it; NULL: no such size */
void ui_disc_tims(const uint8_t *a, const uint8_t *end, int x, int y, int cx, int cy);
int ui_disc_frame(const uint8_t *sh, const uint8_t *end, int frame, int tpx, int tpy, int row, int box[4], uint32_t *out, int stride, int rows, int ox, int oy, int rev, int altx, int alty);
uint16_t *ui_disc_swap_vram(uint16_t *v);
uint8_t *ui_status_image(const char *spec, int *w, int *h); /* ui_status.c: SDL_free it; NULL: none */
int ui_disc_font_ok(void);
int ui_disc_glyph(int style, int pal, unsigned cp, UiDiscGlyph *g);

void ui_err(UiErrors *e, int warning, const char *fmt, ...); /* ui_doc.c */
UiTex *ui_tex_new(int w, int h); /* ui_doc_tex.c */

#endif
