/* The menu editor's text editing (dw2003-menuedit.exe): a double click on a text window edits it where it is shown. Where each
   window's text comes from (the file and the string in it) is noted when the game gives it the string (native_text_hook, called
   by text_window.c's setString); an edit replaces it from then on and is kept in data/retrad/text-edits.txt, one "fid index text"
   a line (a new line is the two characters \n), which "python tools/text_sheet.py edits" puts into the sheet and the game's files.
   The text is the sheet's: the codepoint table (data/retrad/codepoints.txt, "python tools/text_sheet.py codepoints") encodes it. */
#ifdef MENU_EDITOR
#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "../include/native.h"
#include "layout.h"

#define CAP 512
#define MAXSRC 128
#define MAXOV 128

static struct {
    unsigned char raw[8];
    int rn;
    char rep[32];
} *s_tab;
static int s_ntab;

typedef struct {
    void *win;
    int fid, idx;
    unsigned char orig[256]; /* the game's string, kept for the window to go back to */
} Src;
typedef struct {
    int fid, idx; /* fid -1: free */
    char text[CAP];
    unsigned char raw[CAP]; /* what the window shows: it keeps the pointer */
} Ov;
static Src s_src[MAXSRC];
static Ov s_ov[MAXOV];
static int s_applying, s_loaded;

/* Ids whose text is data (a name, a number) and not for the editor */
static int data_id(const char *id) {
    static const char *const PREFIX[] = {"lab.name", "lab.statvalue", "list.name", "list.stat", "list.skill", "ep.entry", "ep.name", "ep.levelnum", "ep.stat", "ep.skill", "ep.slot", "ss.slot", "ss.list", "sk.name", "sk.learnednum", "sk.left", "sk.right", "sk.mpnum", "pc.value", "pc.name", "rc.name", "rc.rownum"};

    for (size_t i = 0; i < SDL_arraysize(PREFIX); i++) {
        if (strncmp(id, PREFIX[i], strlen(PREFIX[i])) == 0 && strncmp(id, "list.stats.bg", 13) != 0) return 1;
    }
    return strcmp(id, "list.level") == 0;
}

static void unescape(char *d, const char *s) {
    for (; *s; s++) {
        if (*s == '\\' && s[1] == 'n') *d++ = '\n', s++;
        else if (*s == '\\' && s[1] == 't') *d++ = '\t', s++;
        else if (*s == '\\' && s[1] == '\\') *d++ = '\\', s++;
        else *d++ = *s;
    }
    *d = 0;
}

static int table(void) {
    static int tried;
    char path[1200];
    size_t size;
    char *text, *line;
    int lines = 1;

    if (tried) return s_ntab > 0;
    tried = 1;
    snprintf(path, sizeof path, "%s/retrad/codepoints.txt", data_dir());
    text = SDL_LoadFile(path, &size);
    if (text == NULL) return 0;
    for (size_t i = 0; i < size; i++) lines += text[i] == '\n';
    s_tab = SDL_calloc(lines, sizeof *s_tab);
    for (line = strtok(text, "\n"); line != NULL; line = strtok(NULL, "\n")) {
        char *tab = strchr(line, '\t'), *p = line;
        int n = 0;

        line[strcspn(line, "\r")] = 0; /* the file was written with Windows line ends */
        tab = strchr(line, '\t');
        if (tab == NULL) continue;
        *tab = 0;
        for (; p[0] && p[1] && n < 8; p += 2) {
            char h[3] = {p[0], p[1], 0};

            s_tab[s_ntab].raw[n++] = (unsigned char)strtol(h, NULL, 16);
        }
        s_tab[s_ntab].rn = n;
        if (strlen(tab + 1) < sizeof s_tab[0].rep) unescape(s_tab[s_ntab].rep, tab + 1);
        s_ntab++;
    }
    SDL_free(text);
    return s_ntab > 0;
}

/* The game's bytes as the sheet writes them (text_sheet.py decode) */
static void decode(const unsigned char *b, char *out, int cap) {
    static const int CODE_LENGTHS[] = {1, 2, 3, 2, 5, 3, 3, 2, 3, 2, 0};
    int o = 0;

    while (*b && o < cap - 8) {
        int k, hit = 0;

        for (k = 0; k < s_ntab && !hit; k++) {
            if (s_tab[k].rn > 0 && memcmp(b, s_tab[k].raw, s_tab[k].rn) == 0) {
                o += snprintf(out + o, cap - o, "%s", s_tab[k].rep);
                b += s_tab[k].rn;
                hit = 1;
            }
        }
        if (!hit) {
            int n = b[0] == 2 && b[1] < 11 ? CODE_LENGTHS[b[1]] : 1;

            for (n = n < 1 ? 1 : n; n > 0 && *b; n--) o += snprintf(out + o, cap - o, "\\x%02x", *b++);
        }
    }
    out[o < cap ? o : cap - 1] = 0;
}

/* The sheet's text as the game's bytes; the length, -1 when a character has no glyph */
static int encode(const char *s, unsigned char *out, int cap) {
    int n = 0;

    while (*s) {
        int k, hit = 0;

        if (n + 8 >= cap) return -1;
        for (k = 0; k < s_ntab && !hit; k++) {
            size_t l = strlen(s_tab[k].rep);

            if (l > 0 && strncmp(s, s_tab[k].rep, l) == 0) {
                memcpy(out + n, s_tab[k].raw, s_tab[k].rn);
                n += s_tab[k].rn, s += l, hit = 1;
            }
        }
        if (!hit) {
            if (s[0] == '\\' && s[1] == 'x' && isxdigit((unsigned char)s[2]) && isxdigit((unsigned char)s[3])) {
                char h[3] = {s[2], s[3], 0};

                out[n++] = (unsigned char)strtol(h, NULL, 16);
                s += 4;
            } else {
                return -1;
            }
        }
    }
    out[n] = 0;
    return n;
}

static Ov *find_ov(int fid, int idx) {
    for (int i = 0; i < MAXOV; i++) {
        if (s_ov[i].fid == fid && s_ov[i].idx == idx) return &s_ov[i];
    }
    return NULL;
}

static Ov *new_ov(int fid, int idx) {
    Ov *o = find_ov(fid, idx);

    for (int i = 0; o == NULL && i < MAXOV; i++) {
        if (s_ov[i].fid == 0) o = &s_ov[i]; /* a free one: the fids are above 0 */
    }
    if (o != NULL) o->fid = fid, o->idx = idx;
    return o;
}

static void drop_ov(Ov *o) {
    memset(o, 0, sizeof *o);
}

static void save_edits(void) {
    char path[1200], esc[CAP * 2];
    FILE *f;

    snprintf(path, sizeof path, "%s/retrad/text-edits.txt", data_dir());
    f = fopen(path, "wb");
    if (f == NULL) return;
    for (int i = 0; i < MAXOV; i++) {
        char *d = esc;

        if (s_ov[i].fid <= 0) continue;
        for (const char *s = s_ov[i].text; *s; s++) {
            if (*s == '\n') *d++ = '\\', *d++ = 'n';
            else *d++ = *s;
        }
        *d = 0;
        fprintf(f, "%d\t%d\t%s\n", s_ov[i].fid, s_ov[i].idx, esc);
    }
    fclose(f);
}

static void load_edits(void) {
    char path[1200];
    size_t size;
    char *text, *line;

    s_loaded = 1;
    if (!table()) return;
    snprintf(path, sizeof path, "%s/retrad/text-edits.txt", data_dir());
    text = SDL_LoadFile(path, &size);
    if (text == NULL) return;
    for (line = strtok(text, "\n"); line != NULL; line = strtok(NULL, "\n")) {
        int fid, idx, at = 0;

        line[strcspn(line, "\r")] = 0;
        if (sscanf(line, "%d\t%d\t%n", &fid, &idx, &at) >= 2 && at > 0) {
            Ov *o = new_ov(fid, idx);
            char tmp[CAP * 2];

            unescape(tmp, line + at);
            if (o != NULL && strlen(tmp) < CAP && encode(tmp, o->raw, CAP) >= 0) strcpy(o->text, tmp);
            else if (o != NULL) drop_ov(o);
        }
    }
    SDL_free(text);
}

static Src *src_of(void *win, int make) {
    Src *free_slot = NULL;

    if (win == NULL) return NULL;
    for (int i = 0; i < MAXSRC; i++) {
        if (s_src[i].win == win) return &s_src[i];
        if (free_slot == NULL && s_src[i].win == NULL) free_slot = &s_src[i];
    }
    if (make && free_slot != NULL) free_slot->win = win;
    return make ? free_slot : NULL;
}

/* text_window.c's setString: where the window's text comes from, and the editor's text in its place when it has one */
int native_text_hook(void *win, char **text, int *id) {
    long size = 0;
    int fid;
    uint32_t n, off;
    Src *s;
    Ov *o;

    if (!s_loaded) load_edits();
    if (*id < 0 || *text == NULL) {
        if (!s_applying && (s = src_of(win, 0)) != NULL) memset(s, 0, sizeof *s);
        return 0;
    }
    fid = native_file_of(*text, &size);
    if (fid < 0 || size < 8) {
        if ((s = src_of(win, 0)) != NULL) memset(s, 0, sizeof *s);
        return 0;
    }
    memcpy(&n, *text, 4);
    if (*id >= (int)n || 4 + 4 * (long)n > size) return 0;
    memcpy(&off, *text + 4 + 4 * *id, 4);
    if (off >= (uint32_t)size) return 0;
    if ((s = src_of(win, 1)) != NULL) {
        s->fid = fid, s->idx = *id;
        snprintf((char *)s->orig, sizeof s->orig, "%.*s", (int)SDL_min((long)sizeof s->orig - 1, size - (long)off), *text + off);
    }
    o = find_ov(fid, *id);
    if (o != NULL) {
        *text = (char *)o->raw, *id = -1;
        return 1;
    }
    return 0;
}

/* --- the editing: the caret and the selection live in the window itself, like a cell */
static struct {
    int on;
    Src *src;
    char buf[CAP], saved[CAP], status[64];
    int had_text;
    int cur, anchor; /* the caret (a byte of buf) and where a selection began, -1 for none */
} ed;

static LayEntry s_box; /* the edited window's box: the last it was drawn in (an empty text is not drawn at all) */

int textedit_active(void) {
    return ed.on;
}

int textedit_can(const LayEntry *e) {
    Src *s;

    return e->text && !data_id(e->id) && (s = src_of(e->win, 0)) != NULL && s->fid > 0;
}

static void show(const unsigned char *raw) {
    s_applying = 1;
    native_text_set(ed.src->win, (char *)raw);
    s_applying = 0;
}

static const LayEntry *edited(void);

static int apply(void) {
    unsigned char tmp[CAP];
    Ov *o;

    if (edited() == NULL) return 0; /* its window is gone */
    if (encode(ed.buf, tmp, CAP) < 0) {
        snprintf(ed.status, sizeof ed.status, "un caracter no esta en la fuente");
        return 0;
    }
    if ((o = new_ov(ed.src->fid, ed.src->idx)) == NULL) return 0;
    snprintf(o->text, sizeof o->text, "%s", ed.buf);
    memcpy(o->raw, tmp, strlen((char *)tmp) + 1);
    show(o->raw);
    snprintf(ed.status, sizeof ed.status, "ok");
    return 1;
}

static void stop(void) {
    ed.on = 0;
    SDL_StopTextInput(video_window());
}

void textedit_begin(const LayEntry *e) {
    Ov *o;

    if (!textedit_can(e) || !table()) return;
    ed.src = src_of(e->win, 0);
    o = find_ov(ed.src->fid, ed.src->idx);
    ed.had_text = o != NULL;
    if (o != NULL) snprintf(ed.buf, sizeof ed.buf, "%s", o->text);
    else decode(ed.src->orig, ed.buf, sizeof ed.buf);
    snprintf(ed.saved, sizeof ed.saved, "%s", ed.buf);
    snprintf(ed.status, sizeof ed.status, "ok");
    s_box = *e;
    ed.cur = (int)strlen(ed.buf);
    ed.anchor = 0; /* all selected, as a cell opens: typing replaces it */
    ed.on = 1;
    SDL_StartTextInput(video_window());
}

static void finish(int keep) {
    Ov *o = find_ov(ed.src->fid, ed.src->idx);

    if (edited() == NULL) { /* its window is gone: only what was typed stays */
        if (keep) save_edits();
        stop();
        return;
    }

    if (keep && ed.buf[0] == 0) keep = 0; /* an empty cell would blank the text for good: go back instead */
    if (keep) {
        save_edits();
    } else if (ed.had_text) {
        snprintf(ed.buf, sizeof ed.buf, "%s", ed.saved);
        apply();
    } else {
        if (o != NULL) drop_ov(o);
        show(ed.src->orig);
    }
    stop();
}

/* One step left or right of byte i: a UTF-8 character, or a whole \xNN code */
static int step(int i, int dir) {
    int n = (int)strlen(ed.buf);

    if (dir < 0) {
        if (i >= 4 && ed.buf[i - 4] == '\\' && ed.buf[i - 3] == 'x' && isxdigit((unsigned char)ed.buf[i - 2]) && isxdigit((unsigned char)ed.buf[i - 1])) return i - 4;
        for (i = SDL_max(i - 1, 0); i > 0 && (ed.buf[i] & 0xC0) == 0x80;) i--;
        return i;
    }
    if (i + 3 < n && ed.buf[i] == '\\' && ed.buf[i + 1] == 'x' && isxdigit((unsigned char)ed.buf[i + 2]) && isxdigit((unsigned char)ed.buf[i + 3])) return i + 4;
    for (i = SDL_min(i + 1, n); i < n && (ed.buf[i] & 0xC0) == 0x80;) i++;
    return i;
}

static int sel_lo(void) {
    return ed.anchor < 0 ? ed.cur : SDL_min(ed.anchor, ed.cur);
}

static int sel_hi(void) {
    return ed.anchor < 0 ? ed.cur : SDL_max(ed.anchor, ed.cur);
}

static void erase_sel(void) {
    int lo = sel_lo(), hi = sel_hi();

    if (hi > lo) memmove(ed.buf + lo, ed.buf + hi, strlen(ed.buf + hi) + 1);
    ed.cur = lo, ed.anchor = -1;
}

static void insert(const char *s) {
    size_t n = strlen(s);

    erase_sel();
    if (strlen(ed.buf) + n >= sizeof ed.buf - 1) return;
    memmove(ed.buf + ed.cur + n, ed.buf + ed.cur, strlen(ed.buf + ed.cur) + 1);
    memcpy(ed.buf + ed.cur, s, n);
    ed.cur += (int)n;
    apply();
}

static void move_to(int pos, int extend) {
    if (extend && ed.anchor < 0) ed.anchor = ed.cur;
    if (!extend) ed.anchor = -1;
    ed.cur = pos;
}

/* The window's own width of the first n bytes of the text, in the game's pixels at the window's size; -1 when it cannot be encoded */
static int width_of(int n, int size) {
    char head[CAP];
    unsigned char raw[CAP];
    char *nl;
    int len;

    if (edited() == NULL) return -1; /* its window is gone: the game freed it and its style with it */
    snprintf(head, sizeof head, "%.*s", n, ed.buf);
    nl = strrchr(head, '\n');
    len = encode(nl != NULL ? nl + 1 : head, raw, CAP);
    return len < 0 ? -1 : native_text_measure(ed.src->win, (char *)raw, len) * (size > 0 ? size : 100) / 100;
}

static const LayEntry *edited(void) {
    int n;
    LayEntry *e = lay_entries(&n);
    int found = 0;

    for (int i = 0; ed.on && i < n; i++) {
        if (e[i].win == ed.src->win && lay_visible(&e[i])) {
            s_box = e[i];
            found = 1;
        }
    }
    if (ed.on && !found) stop(); /* the screen moved on and freed the window */
    return ed.on ? &s_box : NULL;
}

/* A click in the text puts the caret between the characters; 1 when it was in the box */
int textedit_click(float gx, float gy) {
    const LayEntry *e = edited();
    int best = 0, bestd = 100000, i = 0;

    if (e == NULL || gx < e->rx - 4 || gx > e->rx + e->rw + 8 || gy < e->ry - 4 || gy > e->ry + e->rh + 4) return 0;
    for (;; i = step(i, 1)) {
        int w = width_of(i, e->w);

        if (w >= 0 && abs((int)(e->rx + w - gx)) < bestd) bestd = abs((int)(e->rx + w - gx)), best = i;
        if (i >= (int)strlen(ed.buf)) break;
    }
    move_to(best, (SDL_GetModState() & SDL_KMOD_SHIFT) != 0);
    return 1;
}

int textedit_event(const SDL_Event *ev) {
    int n = (int)strlen(ed.buf);

    if (!ed.on) return 0;
    if (ev->type == SDL_EVENT_TEXT_INPUT) {
        insert(ev->text.text);
        return 1;
    }
    if (ev->type == SDL_EVENT_KEY_DOWN) {
        SDL_Keycode k = ev->key.key;
        int shift = (ev->key.mod & SDL_KMOD_SHIFT) != 0, ctrl = (ev->key.mod & SDL_KMOD_CTRL) != 0;

        if (k == SDLK_ESCAPE) finish(0);
        else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
            if (shift) insert("\n");
            else finish(1);
        } else if (ctrl && k == SDLK_A) ed.anchor = 0, ed.cur = n;
        else if (ctrl && (k == SDLK_C || k == SDLK_X)) {
            char part[CAP];

            snprintf(part, sizeof part, "%.*s", sel_hi() - sel_lo(), ed.buf + sel_lo());
            SDL_SetClipboardText(part);
            if (k == SDLK_X) erase_sel(), apply();
        } else if (ctrl && k == SDLK_V) {
            char *clip = SDL_GetClipboardText();

            if (clip != NULL) insert(clip);
            SDL_free(clip);
        } else if (k == SDLK_LEFT) {
            if (ed.anchor >= 0 && !shift) move_to(sel_lo(), 0);
            else move_to(step(ed.cur, -1), shift);
        } else if (k == SDLK_RIGHT) {
            if (ed.anchor >= 0 && !shift) move_to(sel_hi(), 0);
            else move_to(step(ed.cur, 1), shift);
        } else if (k == SDLK_HOME) move_to(0, shift);
        else if (k == SDLK_END) move_to(n, shift);
        else if (k == SDLK_BACKSPACE || k == SDLK_DELETE) {
            if (ed.anchor < 0 || ed.anchor == ed.cur) {
                ed.anchor = ed.cur;
                ed.cur = k == SDLK_BACKSPACE ? step(ed.cur, -1) : step(ed.cur, 1);
            }
            erase_sel();
            apply();
        }
        return 1;
    }
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN) { /* a click elsewhere keeps the text */
        finish(1);
        return 0;
    }
    return ev->type == SDL_EVENT_KEY_UP;
}

/* The cell: a frame round the text, the selection and the caret, over the game's own picture of it */
void textedit_draw(SDL_Renderer *r) {
    const LayEntry *e = edited();
    int x0, x1;

    if (e == NULL) return;
    SDL_SetRenderDrawColor(r, 255, 230, 0, 255);
    SDL_RenderRect(r, &(SDL_FRect){(float)e->rx - 2, (float)e->ry - 2, (float)e->rw + 4, (float)e->rh + 4});
    x0 = width_of(sel_lo(), e->w), x1 = width_of(sel_hi(), e->w);
    if (x0 >= 0 && x1 > x0) {
        SDL_SetRenderDrawColor(r, 255, 230, 0, 110);
        SDL_RenderFillRect(r, &(SDL_FRect){(float)(e->rx + x0), (float)e->ry, (float)(x1 - x0), (float)e->rh});
    }
    if ((SDL_GetTicks() / 500) % 2 == 0 && (x1 = width_of(ed.cur, e->w)) >= 0) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
        SDL_RenderLine(r, e->rx + x1 + 0.5f, (float)e->ry, e->rx + x1 + 0.5f, (float)e->ry + e->rh);
    }
}

const char *textedit_line(int n) {
    static char line[96];

    if (n == 0) return "EDITANDO: Enter guarda | Esc cancela | Shift+Enter salto";
    snprintf(line, sizeof line, "flechas, Inicio/Fin, clic, Mayus eligen | Ctrl+A/C/X/V%s%s", ed.status[0] == 'o' ? "" : " | ", ed.status[0] == 'o' ? "" : ed.status);
    return line;
}
#endif
