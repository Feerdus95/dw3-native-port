/* Sprite skins: a field character's frames from a PNG of the user's, over the game's as each is loaded.
   The sheet has every picture the character's animations use, in the order of its files and their entries, 16 a row,
   each in a cell of the largest's size plus a pixel around it (the faint guide shows its box). --export-sprites writes
   the game's own into data/sprite_sheets/; the user's go in data/mods/sprites/: <ID>.png (hex), and Junior's in
   junior/ (junior_skin picks the Nth by name, and junior/scene/ has its namesake for the scenes' Junior). A frame keeps its size; 15 colors and clear, as the game's. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "mod_say.h"
#include "bytes.h"
#include "junior_skins.h"
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_WINDOWS_UTF8
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBIW_WINDOWS_UTF8
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb/stb_image.h"
#include "stb/stb_image_write.h"
#pragma GCC diagnostic pop

#define CHARACTERS 406
#define JUNIOR 2
#define JUNIOR_SCENE 1 /* the Junior the scenes move about */
#define COLS 16
#define MAX_FRAMES 256
#define MAX_W 64 /* a frame's: the game's largest are far under */

extern int32_t FIELDSTG_fileEntries[];
int LoadImage(RECT *r, uint32_t *p); /* gpu.c */

/* Junior's files and their sets tables (field_mode/actor_control.c's SET_FILE_*) */
static const uint32_t JUNIOR_FILES[] = {0x01870070, 0x03CB001E, 0x03C9000B, 0x03CC0017, 0x03CA0064};

typedef struct {
    uint32_t id; /* file << 16 | entry, as Actor.frame[0] */
    int w, h;
    uint16_t clut[16];
    uint8_t px[MAX_W * MAX_W]; /* clut indices */
} Frame;

typedef struct {
    Frame *f;
    int n, cw, ch;
} Frames;

/* Entry i of an archive (u32 offsets from its start), with at least need bytes */
static const uint8_t *entry(const uint8_t *a, long size, uint32_t i, long need) {
    uint32_t off;

    if (size < 4 || i >= rd32(a) / 4 || (long)(i + 1) * 4 > size) {
        return NULL;
    }
    off = rd32(a + i * 4);
    return off != 0 && (long)off + need <= size ? a + off : NULL;
}

/* A 4-bit TIM with its CLUT */
static int read_frame(const uint8_t *tim, long left, Frame *f) {
    uint32_t clut_len, x, y;
    const uint8_t *block, *px;

    if (left < 20 + 32 || rd32(tim) != 0x10 || rd32(tim + 4) != 8) {
        return 0;
    }
    clut_len = rd32(tim + 8);
    if (clut_len < 44 || (long)clut_len + 20 > left) {
        return 0;
    }
    block = tim + 8 + clut_len;
    f->w = (block[8] | block[9] << 8) * 4;
    f->h = block[10] | block[11] << 8;
    px = block + 12;
    if (f->w <= 0 || f->h <= 0 || f->w > MAX_W || f->h > MAX_W || (long)(px - tim) + f->w / 2 * f->h > left) {
        return 0;
    }
    memcpy(f->clut, tim + 20, 32);
    for (y = 0; y < (uint32_t)f->h; y++) {
        for (x = 0; x < (uint32_t)f->w; x++) {
            f->px[y * f->w + x] = px[y * (f->w / 2) + x / 2] >> (x & 1) * 4 & 15;
        }
    }
    return 1;
}

/* Every picture the animations of one file's sets table use */
static void add_file(Frames *out, uint32_t spec) {
    uint8_t used[4096] = {0}, *a;
    long size = native_read_raw(spec >> 16, &a);
    const uint8_t *set, *rec, *tim;
    int d;
    uint32_t i;

    if (size <= 0) {
        return;
    }
    for (set = entry(a, size, spec & 0xFFFF, 12); set != NULL && set + 12 <= a + size && (set[0] | set[1]) != 0; set += 12) {
        for (d = 1; d <= 5; d++) {
            for (rec = entry(a, size, set[d * 2] | set[d * 2 + 1] << 8, 4); rec != NULL && rec + 16 <= a + size; rec += 16) {
                if ((int32_t)rd32(rec) <= 0) {
                    break;
                }
                if (rd32(rec + 4) < sizeof used) {
                    used[rd32(rec + 4)] = 1;
                }
            }
        }
    }
    for (i = 0; i < sizeof used && out->n < MAX_FRAMES; i++) {
        Frame *f = &out->f[out->n];

        if (used[i] && (tim = entry(a, size, i, 20)) != NULL && read_frame(tim, a + size - tim, f)) {
            f->id = (spec & 0xFFFF0000) | i;
            out->cw = SDL_max(out->cw, f->w);
            out->ch = SDL_max(out->ch, f->h);
            out->n++;
        }
    }
    free(a);
}

static int frames_of(int key, Frames *out) {
    int i;

    memset(out, 0, sizeof *out);
    if (key < 0 || key >= CHARACTERS || (out->f = malloc(MAX_FRAMES * sizeof *out->f)) == NULL) {
        return 0;
    }
    if (key == JUNIOR) {
        for (i = 0; i < (int)SDL_arraysize(JUNIOR_FILES); i++) {
            add_file(out, JUNIOR_FILES[i]);
        }
    } else if (FIELDSTG_fileEntries[key] != 0) {
        add_file(out, FIELDSTG_fileEntries[key]);
    }
    if (out->n == 0) {
        free(out->f);
        out->f = NULL;
    }
    return out->n;
}

static int sheet_w(const Frames *f) {
    return COLS * (f->cw + 2);
}

static int sheet_h(const Frames *f) {
    return (f->n + COLS - 1) / COLS * (f->ch + 2);
}

/* --- the user's sheets --- */

int native_junior_skins(void) {
    char name[256];

    return junior_skin(data_dir(), 0, name, sizeof name);
}

void native_junior_skin_name(int n, char *out, size_t size) {
    char name[256] = "";
    char *dot;

    junior_skin(data_dir(), n, name, sizeof name);
    if ((dot = SDL_strrchr(name, '.')) != NULL) {
        *dot = 0;
    }
    SDL_strlcpy(out, name, size);
}

typedef struct {
    Frames frames;
    uint8_t *sheet; /* RGBA, NULL: the game's */
    int skin;       /* junior_skin it was read with */
    int read;
} Skin;

static Skin *skin_of(int key) {
    static Skin *skins[CHARACTERS];
    char path[1200], name[256] = "";
    int want = key == JUNIOR || key == JUNIOR_SCENE ? g_junior_skin : 0, w = 0, h = 0, n;
    Skin *s;

    if (key < 0 || key >= CHARACTERS || (skins[key] == NULL && (skins[key] = calloc(1, sizeof *s)) == NULL)) {
        return NULL;
    }
    s = skins[key];
    if (s->read && s->skin == want) {
        return s->sheet != NULL ? s : NULL;
    }
    s->read = 1;
    s->skin = want;
    stbi_image_free(s->sheet);
    s->sheet = NULL;
    free(s->frames.f);
    s->frames.f = NULL;
    if (want != 0) {
        junior_skin(data_dir(), want, name, sizeof name);
    }
    /* the chosen skin's sheet: Junior's, or in scene/ the one for the scenes' Junior */
    SDL_snprintf(path, sizeof path, "%s/mods/sprites/junior/%s%s", data_dir(), key == JUNIOR ? "" : "scene/", name);
    if (key != JUNIOR && (name[0] == 0 || !SDL_GetPathInfo(path, NULL))) {
        SDL_snprintf(path, sizeof path, "%s/mods/sprites/%02X.png", data_dir(), key);
    } else if (name[0] == 0) {
        return NULL;
    }
    if (!SDL_GetPathInfo(path, NULL) || !frames_of(key, &s->frames)) {
        return NULL;
    }
    if ((s->sheet = stbi_load(path, &w, &h, &n, 4)) == NULL || w != sheet_w(&s->frames) || h != sheet_h(&s->frames)) {
        mod_say("sprite skin %s: %d x %d, this character's sheet is %d x %d", path, w, h, sheet_w(&s->frames), sheet_h(&s->frames));
        stbi_image_free(s->sheet);
        s->sheet = NULL;
        return NULL;
    }
    return s;
}

/* --check-mods: every sheet of data/mods/sprites; how many are rejected */
int native_sprites_check(void) {
    char dir[1100], path[1200], name[256];
    char **names, *end;
    int n = 0, i, bad = 0, was = g_junior_skin;

    SDL_snprintf(dir, sizeof dir, "%s/mods/sprites", data_dir());
    names = SDL_GlobDirectory(dir, "*", 0, &n);
    for (i = 0; names != NULL && i < n; i++) {
        long key = strtol(names[i], &end, 16);

        if (SDL_strncasecmp(names[i], "junior", 6) == 0) {
            continue;
        }
        if (end != names[i] + 2 + (key > 0xFF) || SDL_strcasecmp(end, ".png") != 0 || key >= CHARACTERS) {
            mod_say("not a character's number (two hexadecimal digits, as --export-sprites names them) and .png");
            mod_verdict(-2, "sprites/%s", names[i]);
            continue;
        }
        g_junior_skin = 0;
        if (skin_of((int)key) == NULL && key == JUNIOR) {
            mod_say("Junior's go in sprites/junior");
        }
        bad += mod_verdict(skin_of((int)key) != NULL, "sprites/%s", names[i]);
    }
    SDL_free(names);
    n = junior_skin(data_dir(), 0, name, sizeof name);
    for (i = 1; i <= n; i++) {
        junior_skin(data_dir(), i, name, sizeof name);
        g_junior_skin = i;
        bad += mod_verdict(skin_of(JUNIOR) != NULL, "sprites/junior/%s", name);
        SDL_snprintf(path, sizeof path, "%s/junior/scene/%s", dir, name);
        if (SDL_GetPathInfo(path, NULL)) {
            bad += mod_verdict(skin_of(JUNIOR_SCENE) != NULL, "sprites/junior/scene/%s", name);
        }
    }
    g_junior_skin = was;
    return bad;
}

/* Once after junior_skin changes: the picture a standing Junior already has is to be loaded again */
int native_sprite_skin_changed(int key) {
    static int seen[3] = {-1, -1, -1};

    if ((key != JUNIOR && key != JUNIOR_SCENE) || seen[key] == g_junior_skin) {
        return 0;
    }
    seen[key] = g_junior_skin;
    return 1;
}

/* The frame just loaded to VRAM at (ix, iy), its CLUT at (cx, cy): the skin's over it */
void native_sprite_skin(int key, uint32_t frame, int ix, int iy, int cx, int cy) {
    static uint16_t px[MAX_W / 4 * MAX_W];
    uint16_t clut[16] = {0};
    Skin *s = skin_of(key);
    const Frame *f;
    int i, x, y, colors = 1;
    RECT r;

    if (s == NULL) {
        return;
    }
    for (i = 0; i < s->frames.n && s->frames.f[i].id != frame; i++) {
    }
    if (i == s->frames.n) {
        return;
    }
    f = &s->frames.f[i];
    memset(px, 0, sizeof px);
    for (y = 0; y < f->h; y++) {
        for (x = 0; x < f->w; x++) {
            const uint8_t *p = s->sheet + 4 * ((size_t)(i / COLS * (s->frames.ch + 2) + 1 + y) * sheet_w(&s->frames) +
                                              i % COLS * (s->frames.cw + 2) + 1 + x);
            int c, best = 1, dist = 1 << 30, k;

            if (p[3] < 128) {
                continue;
            }
            c = p[0] >> 3 | (p[1] >> 3) << 5 | (p[2] >> 3) << 10;
            c = c ? c : 0x8000; /* black, not clear */
            for (k = 1; k < colors; k++) { /* itself, or past 15 the nearest */
                int dr = (clut[k] & 31) - (c & 31), dg = (clut[k] >> 5 & 31) - (c >> 5 & 31), db = (clut[k] >> 10 & 31) - (c >> 10 & 31);

                if (dr * dr + dg * dg + db * db < dist) {
                    dist = dr * dr + dg * dg + db * db;
                    best = k;
                }
            }
            if (dist != 0 && colors < 16) {
                clut[best = colors++] = (uint16_t)c;
            }
            px[y * (f->w / 4) + x / 4] |= best << (x & 3) * 4;
        }
    }
    r.x = ix, r.y = iy, r.w = f->w / 4, r.h = f->h;
    LoadImage(&r, (uint32_t *)px);
    r.x = cx, r.y = cy, r.w = 16, r.h = 1;
    LoadImage(&r, (uint32_t *)clut);
}

/* --- export --- */

static int export_one(int key, const char *path) {
    Frames f;
    uint8_t *out;
    int i, x, y, w, ok;

    if (!frames_of(key, &f)) {
        return 0;
    }
    w = sheet_w(&f);
    if ((out = calloc(4, (size_t)w * sheet_h(&f))) == NULL) {
        free(f.f);
        return 0;
    }
    for (i = 0; i < f.n; i++) {
        const Frame *fr = &f.f[i];
        int left = i % COLS * (f.cw + 2), top = i / COLS * (f.ch + 2);

        for (y = 0; y < fr->h + 2; y++) {
            for (x = 0; x < fr->w + 2; x++) {
                uint8_t *p = out + 4 * ((size_t)(top + y) * w + left + x);

                if (x == 0 || y == 0 || x == fr->w + 1 || y == fr->h + 1) {
                    p[0] = p[1] = p[2] = 128, p[3] = 60; /* the guide: under half, it doesn't count */
                } else {
                    int c = fr->clut[fr->px[(y - 1) * fr->w + x - 1]], k;

                    for (k = 0; k < 3; k++) {
                        int v = c >> k * 5 & 31;

                        p[k] = (uint8_t)(v << 3 | v >> 2);
                    }
                    p[3] = c != 0 ? 255 : 0;
                }
            }
        }
    }
    ok = stbi_write_png(path, w, sheet_h(&f), 4, out, w * 4);
    free(out);
    free(f.f);
    return ok;
}

/* --export-sprites [junior | hex id]: the sheets into data/sprite_sheets/; how many */
int native_export_sprites(const char *which) {
    char path[1200];
    int key, n = 0;

    SDL_snprintf(path, sizeof path, "%s/sprite_sheets", data_dir());
    SDL_CreateDirectory(path);
    SDL_snprintf(path, sizeof path, "%s/mods/sprites/junior", data_dir());
    SDL_CreateDirectory(path); /* where the user's go */
    SDL_snprintf(path, sizeof path, "%s/mods/sprites/junior/scene", data_dir());
    SDL_CreateDirectory(path);
    for (key = 0; key < CHARACTERS; key++) {
        if (which != NULL && key != (SDL_strcasecmp(which, "junior") == 0 ? JUNIOR : (int)SDL_strtol(which, NULL, 16))) {
            continue;
        }
        if (key == JUNIOR) {
            SDL_snprintf(path, sizeof path, "%s/sprite_sheets/junior.png", data_dir());
        } else {
            SDL_snprintf(path, sizeof path, "%s/sprite_sheets/%02X.png", data_dir(), key);
        }
        n += export_one(key, path);
    }
    return n;
}
