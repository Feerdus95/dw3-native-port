/* The menu editor's snapping (platform/menuedit.c): a text over its panel lines up with the panel's centre and edges */
#define MENU_EDITOR 1
#include <assert.h>
#include <stdio.h>
#include <SDL3/SDL.h>
#include "../platform/layout.h"

int lay_frame = 10;
static LayEntry s_t[2];
LayEntry *lay_entries(int *n) { *n = 2; return s_t; }
void lay_save(void) {}
int lay_visible(const LayEntry *e) { return e->rw > 0 && lay_frame - e->frame <= 2; }
SDL_Window *video_window(void) { return NULL; }
int textedit_active(void) { return 0; }
int textedit_can(const LayEntry *e) { return 0; }
void textedit_begin(const LayEntry *e) {}
int textedit_event(const union SDL_Event *ev) { return 0; }
const char *textedit_line(int n) { return ""; }
int textedit_click(float gx, float gy) { return 0; }
void textedit_draw(struct SDL_Renderer *r) {}
#include "../platform/menuedit.c"

static void mk(LayEntry *e, const char *id, int text, int x, int y, int w, int h) {
    memset(e, 0, sizeof *e);
    snprintf(e->id, sizeof e->id, "%s", id);
    e->text = text, e->rx = e->x = x, e->ry = e->y = y, e->rw = w, e->rh = h, e->frame = 10, e->pos = 1;
}

int main(void) {
    int dx, dy;

    mk(&s_t[0], "lab.title.bg", 0, 146, 67, 174, 28);
    mk(&s_t[1], "lab.title", 1, 174, 73, 100, 13);
    s_set[1] = 1;
    s_box0[1].x = 174, s_box0[1].y = 73, s_box0[1].w = 100, s_box0[1].h = 13;
    /* the text's centre is 79.5, the panel's 81: two pixels down puts them level */
    dx = 100, dy = 2;
    snap(&dx, &dy);
    printf("dx=%d dy=%d ngx=%d ngy=%d\n", dx, dy, s_ngx, s_ngy);
    for (int i = 0; i < s_ngy; i++) printf(" y guide %d kind %d %d..%d\n", s_gui_y[i].pos, s_gui_y[i].kind, s_gui_y[i].lo, s_gui_y[i].hi);
    for (int i = 0; i < s_ngx; i++) printf(" x guide %d kind %d %d..%d\n", s_gui_x[i].pos, s_gui_x[i].kind, s_gui_x[i].lo, s_gui_x[i].hi);
    assert(s_ngy > 0);
    puts("menuedit: ok");
    return 0;
}
