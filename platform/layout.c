/* RETRAD's menu layout: data/retrad/layout.txt, one "id x y [width%]" per line ('#' starts a comment).
   The menu code passes the position it would use; an id the file names replaces it (and the width of a panel's
   background, in percent). The file is read again when it changes, so a menu opened after a save shows it. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "platform.h"
#include "../include/native.h"
#include "layout.h"

#define MAX_LAY 256

static LayEntry s_lay[MAX_LAY]; /* w: 0 when the line gave none; pos: x and y are known (not for an id the editor only knows the width of yet) */
static int s_n;
static SDL_Time s_mtime;
static Uint64 s_checked;

/* Replaces the table with the lines of text; the lines it could not read are skipped, the count is how many it took */
int lay_parse(const char *text) {
    char line[160];

    s_n = 0;
    while (*text != 0 && s_n < MAX_LAY) {
        size_t n = strcspn(text, "\n");
        int w = 0;

        memset(&s_lay[s_n], 0, sizeof s_lay[s_n]);
        snprintf(line, sizeof line, "%.*s", (int)(n < sizeof line - 1 ? n : sizeof line - 1), text);
        text += n + (text[n] == '\n');
        if (strchr(line, '#') != NULL) *strchr(line, '#') = 0;
        if (SDL_sscanf(line, "%47s %d %d %d", s_lay[s_n].id, &s_lay[s_n].x, &s_lay[s_n].y, &w) >= 3) {
            s_lay[s_n].pos = 1;
            s_lay[s_n++].w = w;
        }
    }
    return s_n;
}

static void poll(void) {
    Uint64 now = SDL_GetTicks();
    SDL_PathInfo info;
    char path[1200];

    if (now - s_checked < 500 && s_checked != 0) return;
    s_checked = now;
    snprintf(path, sizeof path, "%s/retrad/layout.txt", data_dir());
    if (!SDL_GetPathInfo(path, &info)) {
        s_n = 0;
        s_mtime = 0;
    } else if (info.modify_time != s_mtime) {
        size_t size;
        char *text = SDL_LoadFile(path, &size);

        s_mtime = info.modify_time;
        if (text != NULL) {
            lay_parse(text);
            SDL_free(text);
        }
    }
}

static int find(const char *id) {
    if (!native_retrad()) return -1;
    poll();
    for (int i = 0; i < s_n; i++) {
        if (strcmp(s_lay[i].id, id) == 0) return i;
    }
    return -1;
}

#ifdef MENU_EDITOR
/* The editor's file lists every id a menu has asked for, with the values it used: what is there is kept, what is new is added */
void lay_save(void) {
    char path[1200];
    FILE *f;
    SDL_PathInfo info;

    snprintf(path, sizeof path, "%s/retrad", data_dir());
    SDL_CreateDirectory(path);
    snprintf(path, sizeof path, "%s/retrad/layout.txt", data_dir());
    f = fopen(path, "wb");
    if (f == NULL) return;
    fputs("# RETRAD's menu layout: id x y [width%]. The menu editor writes it; a line replaces what the menu would use.\n", f);
    for (int i = 0; i < s_n; i++) {
        if (!s_lay[i].pos) continue;
        if (s_lay[i].w > 0) fprintf(f, "%s %d %d %d\n", s_lay[i].id, s_lay[i].x, s_lay[i].y, s_lay[i].w);
        else fprintf(f, "%s %d %d\n", s_lay[i].id, s_lay[i].x, s_lay[i].y);
    }
    fclose(f);
    s_mtime = SDL_GetPathInfo(path, &info) ? info.modify_time : 0; /* not read back */
}

static int add(const char *id) {
    if (s_n >= MAX_LAY) return -1;
    memset(&s_lay[s_n], 0, sizeof s_lay[s_n]);
    snprintf(s_lay[s_n].id, sizeof s_lay[s_n].id, "%s", id);
    return s_n++;
}

int lay_frame;
static int s_cur = -1; /* the sprite id between native_lay_begin and native_lay_end */

LayEntry *lay_entries(int *n) {
    *n = s_n;
    return s_lay;
}

int lay_visible(const LayEntry *e) {
    return e->rw > 0 && lay_frame - e->frame <= 2;
}

static int named(const char *id) {
    int i = find(id);

    return i >= 0 ? i : native_retrad() ? add(id) : -1;
}

/* A menu's sprites: the boxes of what is drawn between begin and end become the id's box */
void native_lay_begin(const char *id) {
    s_cur = named(id);
    if (s_cur >= 0) {
        s_lay[s_cur].text = 0;
        s_lay[s_cur].min_x = s_lay[s_cur].min_y = 100000;
        s_lay[s_cur].max_x = s_lay[s_cur].max_y = -100000;
    }
}

void native_lay_begin_n(const char *id, int n) {
    char name[56];

    if (n >= 0) {
        snprintf(name, sizeof name, "%s%d", id, n);
        id = name;
    }
    native_lay_begin(id);
}

void native_lay_box(int x0, int y0, int x1, int y1) {
    LayEntry *e = s_cur >= 0 ? &s_lay[s_cur] : NULL;

    if (e == NULL) return;
    e->min_x = SDL_min(e->min_x, SDL_min(x0, x1)), e->max_x = SDL_max(e->max_x, SDL_max(x0, x1));
    e->min_y = SDL_min(e->min_y, SDL_min(y0, y1)), e->max_y = SDL_max(e->max_y, SDL_max(y0, y1));
}

void native_lay_end(void) {
    LayEntry *e = s_cur >= 0 ? &s_lay[s_cur] : NULL;

    if (e != NULL && e->max_x > e->min_x) {
        e->rx = e->min_x, e->ry = e->min_y, e->rw = e->max_x - e->min_x, e->rh = e->max_y - e->min_y;
        e->frame = lay_frame;
    }
    s_cur = -1;
}

/* A text window: bound to its id, then the box it is drawn in (text_window.c) */
void native_lay_bind(const char *id, void *window) {
    int i = named(id);

    if (i >= 0) {
        for (int k = 0; k < s_n; k++) {
            if (k != i && s_lay[k].win == window) s_lay[k].win = NULL; /* one window is one id at a time: the lab's title is two (its first screen's and its page's) */
        }
        s_lay[i].win = window;
        s_lay[i].text = 1;
    }
}

void native_lay_text(void *window, int x, int y, int w, int h) {
    for (int i = 0; i < s_n; i++) {
        if (s_lay[i].win == window) {
            s_lay[i].rx = x, s_lay[i].ry = y, s_lay[i].rw = w, s_lay[i].rh = h;
            s_lay[i].frame = lay_frame;
        }
    }
}
#endif

int native_lay(const char *id, int *x, int *y) {
    int i = find(id);

#ifdef MENU_EDITOR
    if (native_retrad() && (i < 0 || !s_lay[i].pos)) {
        if (i < 0) i = add(id);
        if (i >= 0) {
            s_lay[i].x = *x;
            s_lay[i].y = *y;
            s_lay[i].pos = 1;
            lay_save();
        }
    }
#endif
    if (i < 0) return 0;
    *x = s_lay[i].x;
    *y = s_lay[i].y;
    return 1;
}

int native_lay_size(const char *id) {
    int i = find(id);

    return i >= 0 ? s_lay[i].w : 0;
}

int native_lay_size_n(const char *id, int n) {
    char name[56];

    if (n >= 0) {
        snprintf(name, sizeof name, "%s%d", id, n);
        id = name;
    }
    return native_lay_size(id);
}

/* An id with a number after it (a list's row) */
int native_lay_n(const char *id, int n, int *x, int *y) {
    char name[56];

    if (n >= 0) {
        snprintf(name, sizeof name, "%s%d", id, n);
        id = name;
    }
    return native_lay(id, x, y);
}

#ifdef MENU_EDITOR
void native_lay_bind_n(const char *id, int n, void *window) {
    char name[56];

    snprintf(name, sizeof name, "%s%d", id, n);
    native_lay_bind(n >= 0 ? name : id, window);
}
#endif

int native_lay_w(const char *id, int pct) {
    int i = find(id);

#ifdef MENU_EDITOR
    if (native_retrad() && (i < 0 || s_lay[i].w == 0)) {
        if (i < 0) i = add(id);
        if (i >= 0) {
            s_lay[i].w = pct;
            if (s_lay[i].pos) lay_save();
        }
    }
#endif
    return i >= 0 && s_lay[i].w > 0 ? s_lay[i].w : pct;
}
