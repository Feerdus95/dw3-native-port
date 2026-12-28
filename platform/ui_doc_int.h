/* The UI documents' own (ui_doc*.c): what a load carries, and the pieces that read a value, a property, an element. Not for others */
#ifndef DW3_UI_DOC_INT_H
#define DW3_UI_DOC_INT_H

#include "json.h"
#include "ui_int.h"

#define MAX_COMP 256
#define MAX_PARAM 16
#define MAX_ROOTS 512

enum { T_USE = N_COUNT, T_REPEAT };

typedef struct {
    UiTheme *t;
    UiErrors *e;
    char file[96];
    char path[256];
    Json *roots[MAX_ROOTS];
    int nroots;
    Json *tokens[8]; /* the theme's and those of the themes it requires */
    int ntok;
    struct {
        char name[48];
        Json *j;
    } comp[MAX_COMP];
    int ncomp;
    struct {
        const char *name;
        Json *v;
        char str[96]; /* a value given as text (index, item) */
        Json tmp;
    } par[MAX_PARAM];
    int npar;
    const char *stack[16];
    int nstack;
    int screen, nodes_in_screen;
    float cw, ch;
} Ctx;

#define ERR(c, ...) ui_err((c)->e, 0, __VA_ARGS__)
#define WARN(c, ...) ui_err((c)->e, 1, __VA_ARGS__)

/* ui_doc_value.c: 1 when read, 0 when an error was reported; k is the property's name for the message */
Json *doc_val(Ctx *c, Json *v);
Json *doc_get(Ctx *c, Json *o, const char *k);
const char *doc_gstr(Ctx *c, Json *v, char *buf, int n); /* NULL: no string */
int doc_num(Ctx *c, Json *v, const char *k, float *out, uint8_t *pct);
int doc_color(Ctx *c, Json *v, const char *k, uint32_t *out);
int doc_paint(Ctx *c, Json *v, const char *k, UiPaint *p);
int doc_shadow(Ctx *c, Json *v, const char *k, UiShadow *s);
int doc_nums(Ctx *c, Json *v, const char *k, float *out, int n, int spread);
int doc_pick(Ctx *c, Json *v, const char *k, const char *const *names, uint8_t *out);
int doc_boolv(Ctx *c, Json *v, const char *k, uint8_t *out);

/* ui_doc_tex.c */
UiTex *doc_image(Ctx *c, const char *rel, const char *k);
float (*doc_frames_pool(Ctx *c, int n))[4];

/* ui_doc_props.c */
extern const char *const *const doc_keys[]; /* by element type, N_* and T_* */
int doc_in_keys(const char *const *keys, const char *k);
int doc_props(Ctx *c, Json *obj, int type, UiProps *p);

/* ui_doc_state.c */
int doc_expr(Ctx *c, Json *v, const char *k); /* -1: none, -2: a broken one */
int doc_find_in(UiTheme *t, int root, const char *id);
int doc_state(Ctx *c, int root, const char *cond_src, int cond, Json *set, int whole);
int doc_extras(Ctx *c, Json *e, int id);
int doc_own_states(Ctx *c, Json *e, int id);

/* ui_doc_node.c */
int doc_new_node(Ctx *c, int type, const char *id, int parent);
int doc_elements(Ctx *c, Json *list, int parent);

#endif
