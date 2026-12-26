/* The game's side of the UI themes (ui_game.h): picks and loads the theme, merges the adapters' bindings into the one table themes are
   checked against, and makes the frame the renderers draw. With the theme "classic" none of it runs, but for the minimap and the blast's button. */
#include <SDL3/SDL.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "platform.h"
#include "ui_game.h"
#include "../include/native_ui_cards_duel.h"
#include "../include/native_ui.h"
#include "../include/native_ui_field.h"
#include "../include/native_ui_minimap.h"

#define MAX_ADAPTERS 16
#define MAX_DEFS 1024 /* the battle's, the field menu's, the status screens' and the map's */

char g_ui_theme[32] = "classic";

extern const UiAdapter *const UI_ADAPTERS[]; /* ui_adapters.c, NULL-terminated */

static UiTheme *s_theme;
static UiBindingDef s_defs[MAX_DEFS];
static int s_ndefs, s_first[MAX_ADAPTERS + 1], s_nad;
static UiProvider s_prov;
static UiDrawList s_dl;
static char s_loaded[32];
static int s_failed, s_reload;
static Uint64 s_last;

static int get(void *ctx, int id, const int idx[2], UiValue *out) {
    int a;

    (void)ctx;
    for (a = 0; a < s_nad; a++) {
        if (id < s_first[a + 1]) return UI_ADAPTERS[a]->get(id - s_first[a], idx, out);
    }
    return 0;
}

static void merge(void) {
    int a;

    if (s_ndefs > 0) return;
    for (a = 0; UI_ADAPTERS[a] != NULL && a < MAX_ADAPTERS; a++) {
        const UiAdapter *ad = UI_ADAPTERS[a];

        s_first[a] = s_ndefs;
        if (s_ndefs + ad->ndefs > MAX_DEFS) break;
        SDL_memcpy(&s_defs[s_ndefs], ad->defs, sizeof(UiBindingDef) * ad->ndefs);
        s_ndefs += ad->ndefs;
        s_nad = a + 1;
    }
    s_first[s_nad] = s_ndefs;
    s_prov.defs = s_defs, s_prov.ndefs = s_ndefs, s_prov.get = get, s_prov.ctx = NULL;
}

static const char *wanted(void) {
    const char *e = SDL_getenv("DW3_UI_THEME");
    char d[512];

    if (ui_live_theme_dir(d, sizeof d)) return ".live"; /* the UI Studio's theme, while the link is on */
    return e != NULL && e[0] ? e : g_ui_theme;
}

/* "classic" is a theme too, of the minimap, the blast's button, the turn order and the Tamer's screen alone: read only while one is on, and every other screen
   stays the game's own */
static int active_name(const char *n) {
    return n[0] != 0 && (strcmp(n, "classic") != 0 || g_minimap || g_blast_manual || g_tamer_level || g_turn_order);
}

static void drop(void) {
    if (s_theme != NULL) ui_theme_free(s_theme);
    s_theme = NULL, s_loaded[0] = 0;
}

/* A theme's folder: the player's (data/ui/<name>), then the shipped one next to the exe (ui/<name>, or the source tree's assets/ui/<name>) */
static int find_theme(const char *name, char *dir, size_t n) {
    const char *base = SDL_GetBasePath();
    char file[560];
    int i;
    const char *const FMT[] = {"%sui/%s", "%sui/%s", "%s../assets/ui/%s"};

    if (strcmp(name, ".live") == 0) return ui_live_theme_dir(dir, n);

    for (i = 0; i < 3; i++) {
        SDL_snprintf(dir, n, FMT[i], i == 0 ? data_dir() : base, name);
        SDL_snprintf(file, sizeof file, "%s/theme.json", dir);
        if (SDL_GetPathInfo(file, NULL)) return 1;
    }
    return 0;
}

int ui_game_has_theme(const char *name) {
    char dir[512];

    return find_theme(name, dir, sizeof dir);
}

static int try_load(const char *name) {
    char dir[512];
    UiErrors e;
    int i;

    merge();
    if (strchr(name, '/') || strchr(name, '\\') || strstr(name, "..")) {
        SDL_Log("ui: theme '%s': not a folder name", name);
        return 0;
    }
    if (!find_theme(name, dir, sizeof dir)) {
        SDL_Log("ui: theme '%s' not found (data/ui/%s, ui/%s next to the exe)", name, name, name);
        return 0;
    }
    ui_disc_dir = data_dir();
    s_theme = ui_theme_load(dir, &s_prov, &e);
    for (i = 0; i < e.n; i++) SDL_Log("ui: %s: %s%s", name, e.item[i].warning ? "warning: " : "", e.item[i].text);
    if (s_theme == NULL) {
        SDL_Log("ui: theme '%s' not loaded (%d errors): the original interface is used", name, e.errors);
        return 0;
    }
    SDL_strlcpy(s_loaded, name, sizeof s_loaded);
    if (s_dl.v == NULL) ui_drawlist_init(&s_dl, 1 << 18, 1024);
    s_last = SDL_GetTicksNS();
    SDL_Log("ui: theme '%s' loaded, %d screens", name, ui_screen_count(s_theme));
    return 1;
}

void ui_game_reload(void) {
    s_reload = 1;
}

static void sync_theme(void) {
    const char *w = wanted();

    if (ui_live_changed()) s_reload = 1;
    if (s_reload || (s_theme != NULL && (strcmp(s_loaded, w) != 0 || !active_name(w)))) {
        drop();
        s_failed = 0, s_reload = 0;
    }
    if (s_theme == NULL && !s_failed && active_name(w)) s_failed = !try_load(w);
}

/* --- diagnostics: DW3_UI_DEBUG=1 --- */
static FILE *s_log;
extern int ui_text_new_glyphs, ui_text_new_atlases; /* ui_text.c */
extern double ui_gl_ms; /* ui_gl.c */
static double s_gl_sum, s_gl_max;
static int s_wide_ok = 1; /* the window is at least as wide as the 16:9 canvas of the field screens (last frame) */
static int s_dbg = -1, s_sample, s_frame, s_hid_calls, s_n;
static double s_sum, s_max;

int native_ui_sample(void) {
    return s_sample;
}

void native_ui_log(const char *fmt, ...) {
    va_list ap;

    if (!s_sample) return;
    if (s_log == NULL && (s_log = fopen("ui_debug.log", "w")) == NULL) return;
    fprintf(s_log, "[%u] ", (unsigned)SDL_GetTicks());
    va_start(ap, fmt);
    vfprintf(s_log, fmt, ap);
    va_end(ap);
    fputc('\n', s_log);
    fflush(s_log);
}

static void native_ui_log_always(const char *fmt, ...) {
    va_list ap;

    if (s_log == NULL && (s_log = fopen("ui_debug.log", "w")) == NULL) return;
    fprintf(s_log, "[%u] ", (unsigned)SDL_GetTicks());
    va_start(ap, fmt);
    vfprintf(s_log, fmt, ap);
    va_end(ap);
    fputc('\n', s_log);
    fflush(s_log);
}

/* the time between the frames shown, with or without a theme: the same run can be compared with "classic" */
static void frame_stats(Uint64 now) {
    static Uint64 prev;
    static int n, slow20, slow33;
    static double sum, max;
    double dt = (double)(now - prev) / 1e6;

    prev = now;
    if (dt >= 1000) return;
    n++, sum += dt, max = dt > max ? dt : max, slow20 += dt > 20, slow33 += dt > 33;
    if (n >= 120) {
        native_ui_log_always("frames: mean %.2f ms, max %.1f ms, over 20 ms %d, over 33 ms %d (theme %s)", sum / n, max, slow20, slow33, g_ui_theme);
        n = slow20 = slow33 = 0, sum = max = 0;
    }
}

static void log_screens(void) {
    char line[512];
    int i, o = 0, n = ui_screen_count(s_theme);

    for (i = 0; i < n && o < (int)sizeof line - 40; i++) {
        if (ui_screen_shown(s_theme, i)) o += SDL_snprintf(line + o, sizeof line - (size_t)o, " %s", ui_screen_name(s_theme, i));
    }
    native_ui_log("frame %d screens shown:%s | hidden-window checks %d", s_frame, o ? line : " none", s_hid_calls);
    s_hid_calls = 0;
}

/* The prompts of the options' "Button icons" in the theme's texts, as in the game's own (controls.c): the face buttons only,
   the text's arrows (stat changes, the name entry) stay the game's */
static const struct {
    uint8_t nn, bit; /* the icon's text code 01 nn and its PlayStation button */
} BUTTONS[4] = {{0x1B, 14}, {0x2F, 13}, {0x32, 15}, {0x34, 12}};

static SDL_Surface *prompt(int bit) {
    SDL_Surface *img;
    unsigned *tex;

    return controls_game_icon(bit, &img, &tex) ? img : NULL;
}

static const uint8_t *button_image(int nn, int *w, int *h, int *pitch) {
    SDL_Surface *s;
    int i;

    for (i = 0; i < 4; i++) {
        if (BUTTONS[i].nn == nn && (s = prompt(BUTTONS[i].bit)) != NULL) {
            *w = s->w, *h = s->h, *pitch = s->pitch;
            return (const uint8_t *)s->pixels;
        }
    }
    return NULL;
}

/* the glyphs made with other prompts go (the option, a key set, keyboard or pad used last) */
static void sync_prompts(void) {
    static SDL_Surface *last[4];
    int i, changed = 0;

    ui_button_image = button_image;
    for (i = 0; i < 4; i++) {
        SDL_Surface *s = prompt(BUTTONS[i].bit);

        changed |= s != last[i], last[i] = s;
    }
    if (changed) ui_text_flush();
}

/* a screen of the field menu or of the card games is up or closing (their names start with "field_" or "cards_"): the 16:9 view holds until its last animation */
int getMode(void); /* main/game/state.c */

static int field_screen_up(void) {
    int i, n = ui_screen_count(s_theme);

    for (i = 0; i < n; i++) {
        if (ui_screen_active(s_theme, i) && (strncmp(ui_screen_name(s_theme, i), "field_", 6) == 0 || strncmp(ui_screen_name(s_theme, i), "cards_", 6) == 0)) return 1;
    }
    return 0;
}

#define DIM_MS 130 /* the dark outlives the last call by this: longer than a screen outlives its last push (SHOW_MS) */
static int s_dim;
static Uint64 s_dim_at;

void native_ui_dim(int level) {
    s_dim = SDL_clamp(level, 0, 255), s_dim_at = ui_ticks();
}

static void dim_screens(void) {
    int i, n = ui_screen_count(s_theme);

    if (s_dim > 0 && ui_ticks() - s_dim_at > DIM_MS) s_dim = 0;
    for (i = 0; s_dim == 255 && i < n; i++) {
        if (!ui_screen_shown(s_theme, i)) ui_screen_cut(s_theme, i);
    }
}

static void dim_picture(UiDrawList *d) {
    int i;

    for (i = 0; s_dim > 0 && i < d->nv; i++) { /* premultiplied: the colour goes, what it covers stays covered */
        uint32_t c = d->v[i].c, k = (uint32_t)(255 - s_dim);

        d->v[i].c = (c & 0xFF000000u) | ((c >> 16 & 255) * k / 255) << 16 | ((c >> 8 & 255) * k / 255) << 8 | (c & 255) * k / 255;
    }
}

const UiDrawList *ui_game_frame(int win_w, int win_h, const int vp[4]) {
    UiView v;
    Uint64 now = SDL_GetTicksNS();
    int a;

    if (s_dbg < 0) s_dbg = SDL_getenv("DW3_UI_DEBUG") != NULL;
    if (s_dbg) frame_stats(now);
    s_sample = s_dbg && ++s_frame % 30 == 0;
    sync_theme();
    ui_live_write(&s_prov);
    if (s_theme == NULL) {
        if (s_sample) native_ui_log("frame %d no theme", s_frame);
        return NULL;
    }
    g_card_wide = getMode() >> 8 == 7 && native_ui_duel_wide(); /* MODE_CARD_GAME */
    if (s_sample) log_screens();
    sync_prompts();
    for (a = 0; a < s_nad; a++) {
        if (UI_ADAPTERS[a]->update) UI_ADAPTERS[a]->update();
    }
    dim_screens();
    v.x = (float)vp[0], v.y = (float)vp[1], v.w = (float)vp[2], v.h = (float)vp[3];
    v.win_w = win_w, v.win_h = win_h, v.wide = gte_widescreen();
    if (v.wide && !gte_in_battle() && !g_card_wide) { /* the field's 16:9 picture: the theme as over a 4:3 one, its middle */
        v.x += v.w / 8, v.w *= 0.75f, v.wide = 0;
    }
    if (!v.wide && g_widescreen && field_screen_up()) {
        /* the field menu's screens in widescreen: the 4:3 picture keeps its place in the middle, the theme's canvas is the whole 16:9 window */
        float cw = v.h * 426.0f / 240.0f;

        if (cw <= (float)win_w + 0.5f) v.x -= (cw - v.w) / 2, v.w = cw, v.wide = 1;
    }
    s_wide_ok = (float)win_h * 426.0f / 240.0f <= (float)win_w + 0.5f || v.wide;
    if (s_sample) native_ui_log("view x %g y %g w %g h %g win %dx%d wide %d widescreen %d field screen %d", v.x, v.y, v.w, v.h, win_w, win_h, v.wide, g_widescreen, field_screen_up());
    {
        Uint64 t0 = SDL_GetPerformanceCounter();
        double ms;

        ui_frame(s_theme, &v, (float)((now - s_last) / 1e9), &s_dl);
        dim_picture(&s_dl);
        ms = (SDL_GetPerformanceCounter() - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
        if (s_dbg && (s_dl.nv > 0 || ms > 1.0)) {

            s_n++, s_sum += ms, s_max = ms > s_max ? ms : s_max;
            s_gl_sum += ui_gl_ms, s_gl_max = ui_gl_ms > s_gl_max ? ui_gl_ms : s_gl_max, ui_gl_ms = 0;
            if (ms > 2.0 || ui_text_new_glyphs || ui_text_new_atlases) {
                native_ui_log_always("ui_frame %.2f ms, %d vertices, %d batches, new glyphs %d, new atlases %d, uploads %d (%ld KB since the last)", ms, s_dl.nv, s_dl.nb, ui_text_new_glyphs, ui_text_new_atlases, ui_gl_uploads, ui_gl_upload_bytes / 1024);
                ui_text_new_glyphs = ui_text_new_atlases = ui_gl_uploads = 0, ui_gl_upload_bytes = 0;
            }
            if (s_n >= 120) {
                native_ui_log_always("ui_frame over %d frames: mean %.3f ms, max %.2f ms; gl draw (previous frame) mean %.3f max %.2f", s_n, s_sum / s_n, s_max, s_gl_sum / s_n, s_gl_max);
                s_n = 0, s_sum = s_max = s_gl_sum = s_gl_max = 0;
            }
        }
    }
    s_last = now;
    return s_dl.nv > 0 ? &s_dl : NULL;
}

/* --- native_ui.h: the patched game asks, and marks the windows it does not want drawn --- */
#define MAX_HIDDEN 128 /* the partner info alone has 23 windows, and the one it replaces is still marked while the new one opens */
#define HIDE_MS 150 /* a mark outlives the last call by this: a window is drawn by its task, the HUD may come after it in the frame */
static struct {
    const void *w;
    Uint64 at;
} s_hidden[MAX_HIDDEN];

int native_ui_hides(const char *screen) {
    return ui_game_replaces(screen);
}

void native_ui_hide_window(const void *w) {
    Uint64 now = ui_ticks();
    int i, free_slot = -1;

    for (i = 0; i < MAX_HIDDEN; i++) {
        if (s_hidden[i].w == w) {
            s_hidden[i].at = now;
            return;
        }
        if (free_slot < 0 && (s_hidden[i].w == NULL || now - s_hidden[i].at > HIDE_MS)) free_slot = i;
    }
    if (free_slot >= 0) s_hidden[free_slot].w = w, s_hidden[free_slot].at = now;
}

int native_ui_window_hidden(const void *w) {
    Uint64 now = ui_ticks();
    int i;

    if (native_ui_field_windows_hidden()) return 1; /* a field menu screen the theme draws: every text window is hidden */
    for (i = 0; i < MAX_HIDDEN; i++) {
        if (s_hidden[i].w == w) {
            s_hid_calls++;
            return now - s_hidden[i].at <= HIDE_MS;
        }
    }
    return 0;
}

/* The game's text bytes as UTF-8: Latin letters, digits and the usual punctuation (the codepoint table of text_sheet.py); anything else is dropped */
static void utf8(const unsigned char *raw, char *out, int cap, int lines) {
    int o = 0;

    while (raw != NULL && *raw != 0 && o < cap - 1) {
        unsigned b = *raw++, c = 0;

        if (b == 2) { /* 02 nn: a control code; 1 and 3 break the line or the page */
            unsigned n = *raw;

            if (!lines || (n != 1 && n != 3)) break;
            raw++;
            if (lines == 2) { /* the break itself */
                out[o++] = '\n';
                continue;
            }
            if (o > 0 && out[o - 1] != ' ') out[o++] = ' ';
            continue;
        }

        if (b == 1) {
            unsigned n = *raw ? *raw++ : 0;

            if (n >= 0x3b && n <= 0x72 && UI_DISC_P2[n - 0x3b] != NULL) {
                const char *s = UI_DISC_P2[n - 0x3b];

                for (; *s && o < cap - 1; s++) out[o++] = *s;
                continue;
            }
            c = n >= 0x01 && n < sizeof UI_DISC_P1 && UI_DISC_P1[n] ? (unsigned)UI_DISC_P1[n] : 0;
            if (c == 0 && n >= 0x01 && n <= 0x3A) { /* an icon (a button, an arrow, a stat): U+E000 + nn */
                if (o < cap - 3) out[o++] = (char)0xEE, out[o++] = (char)0x80, out[o++] = (char)(0x80 + n);
                continue;
            }
        } else if (b >= 0x04 && b <= 0x0d) c = '0' + b - 0x04;
        else if (b >= 0x0e && b <= 0x27) c = 'A' + b - 0x0e;
        else if (b >= 0x28 && b <= 0x41) c = 'a' + b - 0x28;
        else if (b == 0xe6) c = '?';
        else if (b == 0xe7) c = '!';
        else if (b >= 0x42 && b <= 0xE9 && o < cap - 3) { /* kana and the signs after them: U+E100 + the byte (ui_disc.c) */
            out[o++] = (char)0xEE, out[o++] = (char)(0x84 + (b >> 6)), out[o++] = (char)(0x80 | (b & 0x3F));
        }
        if (c) out[o++] = (char)c;
    }
    while (o > 0 && out[o - 1] == ' ') o--;
    out[o] = 0;
}

void native_ui_utf8(const unsigned char *raw, char *out, int cap) {
    utf8(raw, out, cap, 0);
}

static void text_sub(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *out, int cap, int lines) {
    unsigned char buf[256];
    int o = 0;

    while (raw != NULL && *raw != 0 && o < (int)sizeof buf - 24) {
        if (raw[0] == 2 && raw[1] == 5 && raw[2] < 6) { /* 02 05 nn: text buffer nn is put here */
            int n = raw[2], j;

            for (j = 0; sub[n] != NULL && j < sublen[n] && sub[n][j] != 0 && o < (int)sizeof buf - 24; j++) buf[o++] = sub[n][j];
            raw += 3;
        } else if (raw[0] == 2 || raw[0] == 1) { /* a code of two bytes: kept for utf8() */
            buf[o++] = *raw++;
            buf[o++] = *raw ? *raw++ : 0;
        } else buf[o++] = *raw++;
    }
    buf[o] = 0;
    utf8(buf, out, cap, lines);
}

void native_ui_text_sub(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *out, int cap) {
    text_sub(raw, sub, sublen, out, cap, 1);
}

void native_ui_text_lines(const unsigned char *raw, const unsigned char *const sub[6], const int sublen[6], char *out, int cap) {
    text_sub(raw, sub, sublen, out, cap, 2);
}

void native_ui_message_page(const unsigned char *text, int start, int end, const unsigned char *const sub[6], const int sublen[6], NativeUiMenu *m) {
    unsigned char buf[2][192];
    int len[2] = {0, 0}, line = 0, i, shown = 0;

    m->count = 0;
    /* as textWindowDraw: end - start counts the characters typed, not bytes (accents and spaces take two) */
    for (i = start; text != NULL && shown < end - start && text[i] != 0; i++) {
        unsigned char b = text[i];

        if (b == 2 && text[i + 1] == 5 && text[i + 2] != 0) { /* 02 05 nn: a text buffer, whose nn is no code of its own */
            if (len[line] < (int)sizeof buf[0] - 8) SDL_memcpy(buf[line] + len[line], text + i, 3), len[line] += 3;
            i += 2, shown++;
            continue;
        }
        shown += b != 2; /* a control code is no character */
        if (b == 2 || b == 1) { /* a code of two bytes */
            if (b == 2 && text[i + 1] == 3) break; /* the page's end */
            if (b == 2 && text[i + 1] == 1) {
                if (++line > 1) break;
                i++;
                continue;
            }
            if (len[line] < (int)sizeof buf[0] - 8) buf[line][len[line]++] = b;
            b = text[++i];
        }
        if (len[line] < (int)sizeof buf[0] - 8) buf[line][len[line]++] = b;
    }
    for (i = 0; i < 2; i++) {
        buf[i][len[i]] = 0;
        m->label[i][0] = 0;
        if (len[i] > 0) {
            native_ui_text_sub(buf[i], sub, sublen, m->label[i], sizeof m->label[i]);
            m->count = i + 1;
        }
    }
}

void native_ui_text(const unsigned char *raw, char *out, int cap) {
    utf8(raw, out, cap, 1);
}

int native_ui_duel_wide(void) {
    return g_widescreen && s_wide_ok && ui_game_replaces("cards_duel");
}

int native_ui_itemshop_wide(void) {
    return g_widescreen && s_wide_ok && ui_game_replaces("field_shop");
}

int native_ui_map_wide(void) {
    return g_widescreen && s_wide_ok && ui_game_replaces("field_map");
}

float ui_text_width_f1(UiTheme *t, const char *s); /* ui_text.c */

float ui_game_text_width(const char *utf8) {
    return s_theme != NULL ? ui_text_width_f1(s_theme, utf8) : (float)strlen(utf8) * 6.2f;
}

int ui_game_replaces(const char *screen) {
    sync_theme();
    return s_theme != NULL && ui_screen_find(s_theme, screen) >= 0;
}

void ui_game_show(const char *screen, int on) {
    int s;

    if (s_theme != NULL && (s = ui_screen_find(s_theme, screen)) >= 0) ui_screen_show(s_theme, s, on);
}

void ui_game_cut(const char *screen) {
    int s;

    if (s_theme != NULL && (s = ui_screen_find(s_theme, screen)) >= 0) ui_screen_cut(s_theme, s);
}

int ui_game_dump_bindings(char *out, int n) {
    int i, o = 0;
    static const char *const T[] = {"?", "number", "text", "image", "list"};

    merge();
    for (i = 0; i < s_ndefs && o < n; i++) {
        o += SDL_snprintf(out + o, (size_t)(n - o), "%s\t%s\t%g\t%g\t%s\n", s_defs[i].name, T[s_defs[i].type & 7 ? s_defs[i].type : 0], s_defs[i].lo, s_defs[i].hi,
                          s_defs[i].desc ? s_defs[i].desc : "");
    }
    return o;
}

int ui_game_check(const char *dir, void (*print)(const char *line)) {
    UiErrors e;
    UiTheme *t;
    char line[320];
    int i;

    merge();
    t = ui_theme_load(dir, &s_prov, &e);
    for (i = 0; i < e.n; i++) {
        SDL_snprintf(line, sizeof line, "%s%s", e.item[i].warning ? "warning: " : "error: ", e.item[i].text);
        print(line);
    }
    if (t != NULL) {
        SDL_snprintf(line, sizeof line, "ok: theme '%s', %d screens, %d warnings", ui_theme_id(t), ui_screen_count(t), e.warnings);
        print(line);
        ui_theme_free(t);
    }
    return e.errors;
}

void ui_game_shutdown(void) {
    drop();
    ui_drawlist_free(&s_dl);
}
