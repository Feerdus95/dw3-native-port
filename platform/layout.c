/* RETRAD's menu layout: data/retrad/layout.txt, one "id x y [width%]" per line ('#' starts a comment).
   The menu code passes the position it would use; an id the file names replaces it (and the width of a panel's
   background, in percent). The file is read again when it changes, so a menu opened after a save shows it. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include "platform.h"
#include "../include/native.h"

#define MAX_LAY 256

static struct {
    char id[48];
    int x, y, w; /* w: 0 when the line gave none */
    int pos;     /* x and y are known (always, but for an id the editor only knows the width of yet) */
} s_lay[MAX_LAY];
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
static void save(void) {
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
            save();
        }
    }
#endif
    if (i < 0) return 0;
    *x = s_lay[i].x;
    *y = s_lay[i].y;
    return 1;
}

int native_lay_w(const char *id, int pct) {
    int i = find(id);

#ifdef MENU_EDITOR
    if (native_retrad() && (i < 0 || s_lay[i].w == 0)) {
        if (i < 0) i = add(id);
        if (i >= 0) {
            s_lay[i].w = pct;
            if (s_lay[i].pos) save();
        }
    }
#endif
    return i >= 0 && s_lay[i].w > 0 ? s_lay[i].w : pct;
}
