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

#endif
