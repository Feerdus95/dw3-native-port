/* The UI frame's own (ui_frame*.c, ui_theme.c): what the walk carries, and the pieces it calls. Not for others */
#ifndef DW3_UI_FRAME_INT_H
#define DW3_UI_FRAME_INT_H

#include "ui_int.h"

typedef struct {
    UiTheme *t;
    UiDrawList *d;
    UiView v;
    float dt;
    int seq;
} Fr;

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* ui_frame_anim.c */
float fr_chan(UiNode *n, int c, float target, float dt, int first);
void fr_anim_run(UiTheme *t, UiAnim *a, int shown, int hiding, float dt);

/* ui_frame_layout.c */
int fr_vis(UiTheme *t, const UiNode *n);
void fr_update_value(Fr *f, UiNode *n, int first);
int fr_node_text(Fr *f, UiNode *n, char *buf, int nbuf, UiTex **imgs, int *at, int *nimg);
UiTex *fr_node_img(Fr *f, UiNode *n);
void fr_frame_rect(Fr *f, UiNode *n, UiTex *tx, float r[4]);
void fr_size_of(Fr *f, UiNode *n, float pw, float ph, float *w, float *h);
void fr_layout_slots(Fr *f, UiNode *g, float cw, float chh);

/* ui_frame_draw.c */
void fr_clip_and(int clip[4], float x0, float y0, float x1, float y1);
void fr_fill_deco(Fr *f, const UiXf *xf, const float (*pts)[2], int n, const UiProps *p, const float box[4], float sc, int with_fx);
void fr_draw_rect(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc);
void fr_draw_shape(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc);
void fr_draw_line(Fr *f, UiNode *n, const UiXf *xf, float sc);
void fr_draw_image(Fr *f, UiNode *n, const UiXf *xf, float w, float h);
void fr_draw_nine(Fr *f, UiNode *n, const UiXf *xf, float w, float h);

/* ui_frame_bar.c */
void fr_draw_bar(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc);
void fr_draw_arc(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc);

/* ui_frame_text.c */
void fr_draw_text(Fr *f, UiNode *n, const UiXf *xf, float w, float h, float sc);

/* ui_theme.c */
void fr_screen_range(const UiTheme *t, int s, int *a, int *b); /* its nodes: a up to b */
int fr_screen_active(const UiTheme *t, int s);

#endif
