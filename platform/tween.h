/* display_fps (tween.c): what gfx.c, DrawOTag and the vsync tell it */
#ifndef TWEEN_H
#define TWEEN_H

#include "renderer.h"

int tween_on(void);     /* pictures are being made between the ticks */
float tween_step(void); /* how much of a tick is between the last picture and this one, 1 when off */
double tween_screen_hz(void);
int tween_asked(void); /* display_fps as pictures a second, 0 for Original and Screen */
double tween_rate(double hz, int *locked); /* what is made of it on a screen of HZ */
void tween_wait(void);
void tween_vsync(uint64_t from, uint64_t until, int plain, int late);
int tween_leave_out(void); /* asked before each picture: 1 when this one is to be skipped, so that the screen's queue empties */
void tween_spare(uint64_t ns); /* the time etc.c waited for a vsync with nothing to do */
void tween_packet(const void *p);
void tween_reset(void);
void tween_gone(const unsigned *tex, unsigned buf);

void tween_rec_triangles(const GVtx *v, int n, int x1, int y1, int x2, int y2, int semi);
void tween_rec_props(const struct SDL_Surface *img, unsigned *tex, const PropVtx *v, int n, int x1, int y1, int x2, int y2, const float *fog);
void tween_rec_pixel(const struct SDL_Surface *img, unsigned *tex, const PropVtx *v, int n, int x1, int y1, int x2, int y2);
void tween_rec_image(const struct SDL_Surface *img, unsigned *tex, float x0, float y0, float x1, float y1, int add, int cx1, int cy1, int cx2, int cy2);
void tween_rec_inst(const struct SDL_Surface *img, unsigned *tex, unsigned b, int first, int n, const PCam *cam, int x1, int y1, int x2, int y2, const float *fog);
void tween_rec_model(const struct SDL_Surface *img, unsigned *tex, const GMesh *g, float miny, float h, unsigned inst, int first, int n, const PCam *cam, int x1, int y1, int x2, int y2, const float *fog);
void tween_rec_part(const struct SDL_Surface *img, unsigned *tex, const PPart *p, const PCam *cam, int x1, int y1, int x2, int y2, const float *fog);
void tween_rec_fog(int r, int g, int b);
void tween_rec_shadows(void);
void tween_rec_depth_clear(void);
void tween_rec_depth_save(void);
void tween_rec_depth_models(void);
void tween_rec_copy(int sx, int sy, int w, int h, float dx, int dy, float dw);
void tween_rec_refresh(int x, int y, int w, int h);

#endif
