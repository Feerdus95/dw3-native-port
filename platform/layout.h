#ifndef LAYOUT_H
#define LAYOUT_H

/* The menu editor's view of RETRAD's layout table (layout.c): the entries and the box each was last drawn in */
typedef struct {
    char id[48];
    int x, y, w;      /* what the file says; w (percent) 0 when the element has no width */
    int pos;          /* x and y are known */
    int rx, ry, rw, rh; /* the box it was drawn in, in 320x240 */
    int frame;        /* lay_frame when it was drawn */
    int text;         /* 1 a text window, 0 a sprite */
    void *win;        /* the text window bound to it */
    int min_x, min_y, max_x, max_y; /* a sprite's boxes so far this draw */
} LayEntry;

extern int lay_frame; /* counted by the editor's overlay, one a picture */
LayEntry *lay_entries(int *n);
void lay_save(void);
int lay_visible(const LayEntry *e); /* drawn in the last pictures */


/* textedit.c: editing a text by double click */
union SDL_Event;
int textedit_can(const LayEntry *e);
void textedit_begin(const LayEntry *e);
int textedit_active(void);
int textedit_event(const union SDL_Event *ev); /* 1 when it took the event */
int textedit_click(float gx, float gy); /* a click while editing: 1 when it put the caret in the text */
struct SDL_Renderer;
void textedit_draw(struct SDL_Renderer *r); /* the cell round the text, the selection and the caret */
const char *textedit_line(int n); /* the strip's lines while editing: 0 the keys, 1 the keys again or the error */

#endif
