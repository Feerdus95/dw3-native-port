/* The battle models' PNG textures: data/mods/models/<file>/model.json, {"schema_version": 1, "model": "9F3A12C0", "scale": 4, "color": "color.png"}
   and, when it has them, "normal", "shine" and "glow" (docs/mods.md). "model" is the print of the meshes the picture was painted for.
   At start each folder is checked and its PNGs are turned once into data/cache/models, with their smaller sizes; a fight reads those, on a
   thread as the game reads the model's own file. Each model on the field has its own copy, by its place in VRAM: it blinks alone */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "platform.h"
#include "bytes.h"
#include "json.h"
#include "scene.h"
#include "model_pics.h"
#include "../include/native.h"

#define PAGE 256     /* a texture page's side, in texels */
#define MAX_SIDE 4096
#define PALS 8       /* pictures of one model: where two of its palettes share a place, each has its own */
#define CLUTS 32
#define LIVE 12      /* on the field at once: four fighters, those leaving, the techniques' */
#define IDLE 3       /* and off it with their pixels still here, for the next time */

static const char *const MAPS[SP_MAPS] = {"color", "normal", "shine", "glow"};

typedef struct {
    int fid;
    uint32_t print;
    int scale, sharp, npal, w, h, page;
    char file[PALS][SP_MAPS][64]; /* "" for none; only the colour is each palette's own */
    int nclut[PALS], clut[PALS][CLUTS][2];
    int ok, off;
    char why[200];
    SDL_Thread *thread;
    ScenePic ready[PALS];
    int got;
} Mod;
static Mod *s_mod;
static int s_n;

static struct { Mod *m; int x, y, refs; unsigned used; ScenePic pic[PALS]; } s_live[LIVE];
static unsigned s_clock;

/* --- a model's file --- */

typedef void (*PolyFn)(void *arg, const int uv[4][2], int corners, const int tex[4], int abr); /* TEX: page, CLUT x, y, depth */

/* A mesh's commands (scene.c's convert): how many bytes they are, 0 when they don't end before END */
static size_t walk(const uint8_t *start, const uint8_t *end, PolyFn fn, void *arg) {
    const uint8_t *c = start;
    int quad = 0, textured = 0, lit = 0, abr = 0, u = 0, v = 0, tex[4] = {0}, uv[4][2] = {{0}}, i;

    while (c < end && *c != 0xFF) {
        int hi = *c >> 4, lo = *c & 15;

        if (hi != 0) {
            quad = hi == 8 ? lo != 0 : quad, textured = hi == 9 ? lo : textured, lit = hi == 12 ? lo : lit, abr = hi == 14 ? lo : abr;
            c++;
        } else if (lo == 1) {
            if (end - c < 7) {
                return 0;
            }
            u = c[1], v = c[3], tex[0] = c[2] * 64, tex[1] = c[4], tex[2] = c[5], tex[3] = c[6] & 3;
            c += 7;
        } else if (lo >= 2 && lo <= 5) {
            c += 4;
        } else if (lo != 0) {
            return 0;
        } else {
            do {
                int n = 3 + quad;
                const uint8_t *t = c + 1 + n + (lit ? n : 0);

                if (end - t < 2 * n + 1) {
                    return 0;
                }
                for (i = 0; textured && i < n; i++) {
                    uv[i][0] = (t[2 * i] + u) & 255, uv[i][1] = (t[2 * i + 1] + v) & 255;
                }
                if (fn != NULL && textured) {
                    fn(arg, (const int(*)[2])uv, n, tex, abr);
                }
                c = t + (textured ? 2 * n : 0);
            } while (c < end && *c == 0);
        }
    }
    return c < end ? (size_t)(c - start) + 1 : 0;
}

static uint32_t print_of(uint32_t h, const uint8_t *cmd, size_t n) {
    for (h = h != 0 ? h : 2166136261u; n > 0; n--) {
        h = (h ^ *cmd++) * 16777619u;
    }
    return h;
}

/* The print goes by the commands alone: which polygons there are and where each is on the texture. A mod that only moves the points keeps its PNG */
uint32_t native_model_print(uint32_t h, const void *commands) {
    return print_of(h, commands, walk(commands, (const uint8_t *)commands + 0x40000, NULL, NULL));
}

typedef struct { const uint8_t *b; long size; int n; } Arc; /* an archive: offsets from its start */

static const uint8_t *entry(const Arc *a, int i, long need) {
    long at = i > 0 && i < a->n ? (long)rd32(a->b + i * 4) : 0;

    return at > 0 && at + need <= a->size ? a->b + at : NULL;
}

static const uint8_t *commands_of(const Arc *a, int i) {
    const uint8_t *m = entry(a, i, 24);
    long at = m != NULL && rd32(m) == 24 ? (long)rd32(m + 8) : 0;

    return at > 0 && at < a->size - (m - a->b) ? m + at : NULL;
}

/* The bone list of a fighter's or a technique's file: {texture, bones, {parent, mesh, keys}...}; each file with a model has one */
static const uint8_t *find_model(Arc *a) {
    int i, j, k;

    a->n = a->size >= 64 && rd32(a->b) % 4 == 0 && rd32(a->b) / 4 <= 4000 && (long)rd32(a->b) <= a->size ? (int)(rd32(a->b) / 4) : 0;
    for (i = 1; i < a->n; i++) {
        const uint8_t *e = entry(a, i, 20);

        k = e != NULL && rd32(a->b + i * 4) % 4 == 0 && rd32(e) < (uint32_t)a->n && rd32(e + 4) <= 80 ? (int)rd32(e + 4) : 0;
        if (k == 0 || entry(a, i, 8 + 12 * k) == NULL) {
            continue;
        }
        for (j = 0; j < k && rd32(e + 8 + 12 * j) <= (uint32_t)j && commands_of(a, (int)rd32(e + 12 + 12 * j)) != NULL && rd32(e + 16 + 12 * j) < (uint32_t)a->n; j++) {
        }
        if (j == k) {
            return e;
        }
    }
    return NULL;
}

/* Every polygon of the model to FN, and its print; W, H: the texture's size in texels (a one-piece skin's atlas is its own) */
static uint32_t each_poly(const Arc *a, const uint8_t *model, PolyFn fn, void *arg, int *w, int *h) {
    const uint8_t *end = a->b + a->size, *after = model + 8 + 12 * rd32(model + 4), *d;
    uint32_t print = 0;
    size_t len;
    int i, n;

    *w = *h = PAGE;
    for (i = 0; i < (int)rd32(model + 4); i++) {
        const uint8_t *c = commands_of(a, (int)rd32(model + 12 + 12 * i));

        if ((len = walk(c, end, fn, arg)) == 0) {
            return 0;
        }
        print = print_of(print, c, len);
    }
    if (after + 8 > end || rd32(after) != 0x4B535744 || (d = entry(a, (int)rd32(after + 4), 28)) == NULL || rd32(d) != 0x4B535744) {
        return print;
    }
    if (ru16(d + 4) == 2) {
        *w = ru16(d + 14), *h = ru16(d + 16);
    }
    d += ((ru16(d + 4) == 2 ? 28 : 12) + ru16(d + 6) * 6 + 3) & ~3;
    d += ru16(entry(a, (int)rd32(after + 4), 28) + 8) * 20; /* the points: 20 bytes each */
    for (i = 0, n = ru16(entry(a, (int)rd32(after + 4), 28) + 10); i < n; i++) {
        const uint8_t *skin = entry(a, (int)rd32(after + 4), 28), *c;

        if (d + 4 * i + 4 > end || (long)rd32(d + 4 * i) + 4 > end - skin) {
            return 0;
        }
        c = skin + rd32(d + 4 * i);
        c += ru16(c + 2);
        if (c >= end || (len = walk(c, end, fn, arg)) == 0) {
            return 0;
        }
        print = print_of(print, c, len);
    }
    return print;
}

/* --- the folders --- */

static void cache_path(char *out, size_t size, const Mod *m, int pal, int map) {
    SDL_snprintf(out, size, "%s/cache/models/%04d-%s%d.pic", data_dir(), m->fid, MAPS[map], pal);
}

typedef struct { char magic[4]; int32_t w, h, levels; int64_t size, time; } Head; /* of a cached picture: of which PNG it is */

static void png_path(char *out, size_t size, const Mod *m, int pal, int map) {
    SDL_snprintf(out, size, "%s/mods/models/%04d/%s", data_dir(), m->fid, m->file[pal][map]);
}

/* A cached picture into PIC's MAP; 0 when it isn't there or is another PNG's */
static int cached(const Mod *m, int pal, int map, const SDL_PathInfo *png, ScenePic *pic) {
    char path[1200];
    Head h;
    FILE *f;
    int ok;

    cache_path(path, sizeof path, m, pal, map);
    if ((f = fopen(path, "rb")) == NULL) {
        return 0;
    }
    ok = fread(&h, sizeof h, 1, f) == 1 && memcmp(h.magic, "DPC1", 4) == 0 && h.w == m->w * m->scale && h.h == m->h * m->scale &&
         (png == NULL || (h.size == (int64_t)png->size && h.time == png->modify_time));
    if (ok && pic != NULL) {
        uint8_t *px = scene_pic_room(pic, map);

        ok = px != NULL && h.levels == pic->levels && fread(px, scene_pic_bytes(pic), 1, f) == 1;
    }
    fclose(f);
    return ok;
}

/* A PNG checked, and turned into its cached picture when that isn't there yet */
static int convert(Mod *m, int pal, int map) {
    char path[1200], out[1200], tmp[1210];
    SDL_PathInfo info;
    SDL_Surface *s, *c;
    ScenePic pic = {0};
    Head h = {{'D', 'P', 'C', '1'}};
    FILE *f;
    int ok = 0;

    png_path(path, sizeof path, m, pal, map);
    if (!SDL_GetPathInfo(path, &info)) {
        return SDL_snprintf(m->why, sizeof m->why, "%s isn't there", m->file[pal][map]), 0;
    }
    if (cached(m, pal, map, &info, NULL)) {
        return 1;
    }
    s = SDL_LoadPNG(path);
    c = s != NULL ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(s);
    if (c == NULL) {
        return SDL_snprintf(m->why, sizeof m->why, "%s is not a PNG that can be read", m->file[pal][map]), 0;
    }
    if (c->w != m->w * m->scale || c->h != m->h * m->scale || c->pitch != c->w * 4) {
        SDL_snprintf(m->why, sizeof m->why, "%s is %d x %d: with \"scale\" %d it has to be %d x %d", m->file[pal][map], c->w, c->h, m->scale, m->w * m->scale, m->h * m->scale);
        SDL_DestroySurface(c);
        return 0;
    }
    scene_pic_size(&pic, c->w, c->h);
    cache_path(out, sizeof out, m, pal, map);
    SDL_snprintf(tmp, sizeof tmp, "%s.tmp", out);
    h.w = c->w, h.h = c->h, h.levels = pic.levels, h.size = (int64_t)info.size, h.time = info.modify_time;
    if (scene_pic_set(&pic, map, c->pixels) && (f = fopen(tmp, "wb")) != NULL) {
        ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(pic.px[map], scene_pic_bytes(&pic), 1, f) == 1;
        ok = fclose(f) == 0 && ok && SDL_RenamePath(tmp, out);
    }
    scene_pic_size(&pic, 0, 0);
    SDL_DestroySurface(c);
    return ok ? 1 : (SDL_snprintf(m->why, sizeof m->why, "data/cache/models can't be written"), 0);
}

static int name_of(Json *j, char out[64]) {
    if (j == NULL || j->type != 's' || j->str[0] == 0 || strlen(j->str) > 63 || strpbrk(j->str, "/\\:") != NULL) {
        return 0;
    }
    SDL_strlcpy(out, j->str, 64);
    return 1;
}

/* model.json into M; 0 with its WHY */
static int read_json(Mod *m, Json *root) {
    static const char *const KEYS[] = {"schema_version", "enabled", "name", "author", "model", "scale", "filter", "palettes", "color", "normal", "shine", "glow"};
    char *end;
    Json *j, *c;
    int i, k;

#define NO(...) return SDL_snprintf(m->why, sizeof m->why, __VA_ARGS__), 0
    if (root->type != '{') {
        NO("model.json is not an object");
    }
    for (j = root->child; j != NULL; j = j->next) {
        for (i = 0; i < (int)SDL_arraysize(KEYS) && strcmp(j->key, KEYS[i]) != 0; i++) {
        }
        if (i == (int)SDL_arraysize(KEYS)) {
            NO("there is no \"%.60s\"", j->key);
        }
    }
    if ((j = json_get(root, "schema_version")) != NULL && (j->type != 'n' || j->num != 1)) {
        NO("schema_version is not 1 (a newer one belongs to a newer port)");
    }
    if ((j = json_get(root, "enabled")) != NULL) {
        if (j->type != 'b') {
            NO("enabled must be true or false");
        }
        m->off = j->num == 0;
    }
    j = json_get(root, "model");
    if (j == NULL || j->type != 's' || strlen(j->str) != 8 || (m->print = (uint32_t)strtoul(j->str, &end, 16), *end != 0)) {
        NO("model must be the 8 digits --export-models gives");
    }
    m->scale = 1;
    if ((j = json_get(root, "scale")) != NULL) {
        if (j->type != 'n' || j->num != (int)j->num || j->num < 1 || j->num > 8) {
            NO("scale must be a whole number from 1 to 8");
        }
        m->scale = (int)j->num;
    }
    if ((j = json_get(root, "filter")) != NULL) {
        if (j->type != 's' || (strcmp(j->str, "smooth") != 0 && strcmp(j->str, "sharp") != 0)) {
            NO("filter must be \"smooth\" or \"sharp\"");
        }
        m->sharp = strcmp(j->str, "sharp") == 0;
    }
    for (i = 0; i < SP_MAPS; i++) {
        j = json_get(root, MAPS[i]);
        if ((j != NULL || i == SP_COLOR) && !name_of(j, m->file[0][i])) {
            NO("%s must be the name of a PNG in its folder", MAPS[i]);
        }
    }
    m->npal = 1;
    if ((j = json_get(root, "palettes")) != NULL) {
        if (j->type != '[' || json_len(j) >= PALS) {
            NO("palettes must be a list of up to %d", PALS - 1);
        }
        for (c = j->child; c != NULL; c = c->next, m->npal++) {
            Json *list = c->type == '{' ? json_get(c, "cluts") : NULL;

            if (list == NULL || list->type != '[' || json_len(list) > CLUTS || !name_of(json_get(c, "color"), m->file[m->npal][SP_COLOR])) {
                NO("each of palettes must have \"color\" and \"cluts\", as --export-models writes them");
            }
            for (i = 0; i < json_len(list); i++) {
                for (k = 0; k < 2; k++) {
                    Json *v = json_at(json_at(list, i), k);

                    if (v == NULL || v->type != 'n') {
                        NO("each of cluts must be [x, y]");
                    }
                    m->clut[m->npal][i][k] = json_int(v);
                }
            }
            m->nclut[m->npal] = i;
        }
    }
    return 1;
#undef NO
}

/* (files.c reads for one thread) */
static void check(Mod *m) {
    char path[1200];
    JsonInfo info;
    Json *root;
    uint8_t *b = NULL;
    Arc a = {0};
    const uint8_t *model;
    uint32_t print;
    int ok;

    SDL_snprintf(path, sizeof path, "%s/mods/models/%04d/model.json", data_dir(), m->fid);
    if ((root = json_load(path, JSON_LIMITS_MANIFEST, &info)) == NULL) {
        SDL_snprintf(m->why, sizeof m->why, "model.json: %s (line %d)", info.msg, info.line);
        return;
    }
    ok = read_json(m, root);
    json_free(root);
    if (!ok || m->off) {
        return;
    }
    a.size = native_read_raw(m->fid, &b), a.b = b;
    model = a.size > 0 ? find_model(&a) : NULL;
    print = model != NULL ? each_poly(&a, model, NULL, NULL, &m->w, &m->h) : 0;
    free(b);
    if (print == 0) {
        SDL_snprintf(m->why, sizeof m->why, "file %04d has no battle model", m->fid);
        return;
    }
    if (print != m->print) {
        SDL_snprintf(m->why, sizeof m->why, "it was painted for another mesh: file %04d's is %08X now, and not %08X", m->fid, print, m->print);
        return;
    }
    m->page = m->w == PAGE && m->h == PAGE;
    if (SDL_max(m->w, m->h) * m->scale > MAX_SIDE) {
        SDL_snprintf(m->why, sizeof m->why, "its pictures would be over %d pixels a side", MAX_SIDE);
        return;
    }
    m->ok = 1;
}

static SDL_AtomicInt s_next;
static int converter(void *unused) {
    int i, k, n;

    (void)unused;
    while ((i = SDL_AddAtomicInt(&s_next, 1)) < s_n) {
        Mod *m = &s_mod[i];

        for (n = 0; n < m->npal * SP_MAPS && m->ok; n++) {
            k = n % SP_MAPS;
            m->ok = m->file[n / SP_MAPS][k][0] == 0 || convert(m, n / SP_MAPS, k);
        }
    }
    return 0;
}

/* Every folder of data/mods/models, at start; SAY: each one's verdict (--check-mods). How many were rejected */
int native_model_pics_load(int say) {
    char dir[1100], path[1200], *end;
    char **names;
    SDL_Thread *t[3];
    int n = 0, i, bad = 0, lit = 0;

    SDL_snprintf(dir, sizeof dir, "%s/mods/models", data_dir());
    names = SDL_GlobDirectory(dir, "*", 0, &n);
    s_mod = n > 0 ? SDL_calloc((size_t)n, sizeof *s_mod) : NULL;
    for (i = 0, s_n = 0; s_mod != NULL && i < n; i++) {
        SDL_PathInfo info;
        long fid = strtol(names[i], &end, 10);

        SDL_snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (strpbrk(names[i], "/\\") != NULL || !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
            continue;
        }
        if (strlen(names[i]) != 4 || *end != 0 || fid <= 0) {
            bad++;
            if (say) {
                printf("REJECTED  models/%s\n          why: the folder's name is not a file's number, of 4 digits\n", names[i]);
            } else {
                LOG("mods/models/%s: the folder's name is not a file's number, of 4 digits", names[i]);
            }
            continue;
        }
        s_mod[s_n++].fid = (int)fid;
    }
    SDL_free(names);
    if (s_n > 0) {
        SDL_snprintf(path, sizeof path, "%s/cache/models", data_dir());
        SDL_CreateDirectory(path);
        for (i = 0; i < s_n; i++) {
            check(&s_mod[i]);
        }
        SDL_SetAtomicInt(&s_next, 0);
        for (i = 0; i < 3; i++) {
            t[i] = s_n > i + 1 ? SDL_CreateThread(converter, "model pics", NULL) : NULL;
        }
        converter(NULL);
        for (i = 0; i < 3; i++) {
            SDL_WaitThread(t[i], NULL);
        }
    }
    for (i = 0; i < s_n; i++) {
        const Mod *m = &s_mod[i];

        bad += !m->ok && !m->off, lit += m->ok;
        if (say) {
            printf("%-9s models/%04d\n", m->ok ? "loaded" : m->off ? "disabled" : "REJECTED", m->fid);
            if (m->why[0]) {
                printf("          why: %s\n", m->why);
            }
        } else if (m->why[0]) {
            LOG("mods/models/%04d left out: %s", m->fid, m->why);
        }
    }
    if (lit > 0 && !say) {
        LOG("model textures: %d from data/mods/models", lit);
    }
    return bad;
}

/* --- on the field --- */

static Mod *mod_of(int fid) {
    int i;

    for (i = 0; i < s_n; i++) {
        if (s_mod[i].fid == fid && s_mod[i].ok) {
            return &s_mod[i];
        }
    }
    return NULL;
}

static int load(void *arg) {
    Mod *m = arg;
    int i, k;

    for (i = 0; i < m->npal; i++) {
        ScenePic *p = &m->ready[i];

        scene_pic_size(p, m->w * m->scale, m->h * m->scale);
        p->sharp = m->sharp, p->own = 1, p->page = m->page;
        for (k = 0; k < SP_MAPS; k++) { /* (the relief, the shine and the glow are the same for all of its palettes) */
            if (m->file[0][k][0] != 0 && !cached(m, k == SP_COLOR ? i : 0, k, NULL, p)) {
                return 0;
            }
        }
    }
    m->got = 1;
    return 0;
}

static void settle(Mod *m) {
    SDL_WaitThread(m->thread, NULL);
    m->thread = NULL;
}

/* The game reads file FID: its pictures too, meanwhile */
void model_pics_want(int fid) {
    Mod *m = s_n > 0 && scene_on() ? mod_of(fid) : NULL;
    int i;

    if (m == NULL || m->thread != NULL || m->got) {
        return;
    }
    for (i = 0; i < LIVE; i++) {
        if (s_live[i].m == m && s_live[i].refs == 0) {
            return; /* one that left still has its own */
        }
    }
    m->thread = SDL_CreateThread(load, "model pic", m);
}

static int place_of(const Mod *m, int x, int y) {
    int i;

    for (i = 0; i < LIVE && !(s_live[i].m == m && s_live[i].x == x && s_live[i].y == y); i++) {
    }
    return i;
}

static int take(Mod *m, int x, int y) {
    int i = place_of(m, x, y), k, old = -1;

    for (k = 0; i == LIVE && k < LIVE; k++) { /* one of its own that left, or else the one that left first */
        if (s_live[k].refs == 0) {
            if (s_live[k].m == m) {
                i = k;
            } else if (old < 0 || s_live[k].m == NULL || (s_live[old].m != NULL && s_live[k].used < s_live[old].used)) {
                old = k;
            }
        }
    }
    if (i == LIVE) {
        settle(m);
        if (!m->got) {
            load(m);
        }
        if (old < 0 || !m->got) {
            return -1;
        }
        i = old;
        for (k = 0; k < PALS; k++) {
            unsigned tex[SP_MAPS];

            memcpy(tex, s_live[i].pic[k].tex, sizeof tex);
            scene_pic_size(&s_live[i].pic[k], 0, 0);
            s_live[i].pic[k] = m->ready[k];
            memcpy(s_live[i].pic[k].tex, tex, sizeof tex);
            memset(&m->ready[k], 0, sizeof m->ready[k]);
        }
        m->got = 0;
    }
    s_live[i].m = m, s_live[i].x = x, s_live[i].y = y;
    return i;
}

/* A model of file FID comes to the field, its texture at X, Y in VRAM. 0: it has no picture, or that is for another mesh */
int native_model_pic_open(int fid, uint32_t print, int x, int y) {
    Mod *m = s_n > 0 && scene_on() ? mod_of(fid) : NULL;
    int i;

    if (m == NULL || (print != m->print && print != 0)) {
        return 0;
    }
    if ((i = take(m, x, y)) < 0) {
        LOG("mods/models/%04d: its pictures can't be read, or there is no room for more models", fid);
        return 0;
    }
    s_live[i].refs++;
    return 1;
}

void native_model_pic_close(int fid, int x, int y) {
    const Mod *m = mod_of(fid);
    int i = m != NULL ? place_of(m, x, y) : LIVE, k, n = 0, old = -1;

    if (i == LIVE || s_live[i].refs == 0) {
        return;
    }
    if (--s_live[i].refs == 0) {
        s_live[i].used = ++s_clock;
    }
    for (i = 0; i < LIVE; i++) {
        if (s_live[i].m != NULL && s_live[i].refs == 0) {
            n++;
            old = old < 0 || s_live[i].used < s_live[old].used ? i : old;
        }
    }
    if (n > IDLE) {
        for (k = 0; k < PALS; k++) {
            scene_pic_size(&s_live[old].pic[k], 0, 0);
        }
        s_live[old].m = NULL;
    }
}

/* A savestate is back: whoever is on the field asks again as it is drawn */
void model_pics_reset(void) {
    int i;

    for (i = 0; i < LIVE; i++) {
        s_live[i].refs = 0;
    }
}

ScenePic *model_pic(int fid, int x, int y, int cx, int cy) {
    const Mod *m = mod_of(fid);
    int i, k, c;

    if (m == NULL) {
        return NULL;
    }
    if (((i = place_of(m, x, y)) == LIVE || s_live[i].refs == 0) && (!native_model_pic_open(fid, 0, x, y) || (i = place_of(m, x, y)) == LIVE)) {
        return NULL;
    }
    for (k = m->npal - 1; k > 0; k--) {
        for (c = 0; c < m->nclut[k]; c++) {
            if (m->clut[k][c][0] == cx && m->clut[k][c][1] == cy) {
                return &s_live[i].pic[k];
            }
        }
    }
    return &s_live[i].pic[0];
}

/* A part of its face: a block of its texels over another */
void native_model_pic_face(int fid, int x, int y, int sx, int sy, int dx, int dy, int w, int h) {
    const Mod *m = mod_of(fid);
    int i = m != NULL ? place_of(m, x, y) : LIVE, k, s = m != NULL ? m->scale : 1;

    for (k = 0; i < LIVE && k < m->npal; k++) {
        scene_pic_stamp(&s_live[i].pic[k], sx * s, sy * s, dx * s, dy * s, w * s, h * s);
    }
}

/* --- --export-models --- */

typedef struct {
    uint16_t vram[512][1024]; /* its TIMs as the game loads them, from 0, 0 */
    uint8_t px[PALS][PAGE * PAGE][4];
    int owner[PALS][PAGE * PAGE]; /* the CLUT it was painted with, + 1 */
    int clut[64][2], n, pal[64];
    int pass, which, hits, all, cut; /* 0 which CLUTs there are, 1 counts where another is already, 2 paints, 3 paints its edge */
} Sheet;

static int color_at(const Sheet *s, int k, int x, int y, int abr, uint8_t out[4]) {
    int i = s->vram[y][x >> 2] >> (x & 3) * 4 & 15;
    uint16_t c = s->vram[s->clut[k][1] & 511][(s->clut[k][0] + i) & 1023];

    out[0] = (uint8_t)((c & 31) * 255 / 31), out[1] = (uint8_t)((c >> 5 & 31) * 255 / 31), out[2] = (uint8_t)((c >> 10 & 31) * 255 / 31);
    out[3] = (uint8_t)(c == 0 ? 0 : abr && c >> 15 ? 128 : 255); /* half clear: it blends */
    return c != 0;
}

static void paint(Sheet *s, int k, int x, int y, int abr) {
    int p = s->pal[k], at = y * PAGE + x;
    uint8_t c[4];

    color_at(s, k, x, y, abr, c);
    if (s->pass == 1) {
        s->all++;
        s->hits += s->owner[s->cut][at] != 0 && memcmp(c, s->px[s->cut][at], 3) != 0;
    } else if (s->owner[p][at] == 0 || (s->owner[p][at] == k + 1 && s->pass == 2)) {
        s->owner[p][at] = k + 1;
        memcpy(s->px[p][at], c, 4);
    }
}

static void sheet_poly(void *arg, const int uv[4][2], int n, const int tex[4], int abr) {
    Sheet *s = arg;
    int k, t, x, y, i, lo[2] = {255, 255}, hi[2] = {0, 0};

    if (tex[0] != 0 || tex[3] != 0) {
        return; /* (another page, or one of 256 colours: the game's stays) */
    }
    for (k = 0; k < s->n && !(s->clut[k][0] == tex[1] && s->clut[k][1] == tex[2]); k++) {
    }
    if (s->pass == 0) {
        if (k == s->n && k < 64) {
            s->clut[k][0] = tex[1], s->clut[k][1] = tex[2], s->n++;
        }
        return;
    }
    if (k == s->n || (s->pass == 1 && k != s->which) || (s->pass == 2 && k != s->which)) {
        return;
    }
    for (i = 0; i < n; i++) {
        lo[0] = SDL_min(lo[0], uv[i][0]), lo[1] = SDL_min(lo[1], uv[i][1]), hi[0] = SDL_max(hi[0], uv[i][0]), hi[1] = SDL_max(hi[1], uv[i][1]);
    }
    for (t = 0; t < n - 2; t++) {
        const int *a = uv[t], *b = uv[t + 1], *c = uv[t + 2];
        int area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);

        for (y = lo[1]; y <= hi[1]; y++) {
            for (x = lo[0]; x <= hi[0]; x++) {
                int in = 1;

                for (i = 0; i < 3 && in; i++) {
                    const int *p = i == 0 ? a : i == 1 ? b : c, *q = i == 0 ? b : i == 1 ? c : a;
                    int ex = q[0] - p[0], ey = q[1] - p[1], e = ex * (y - p[1]) - ey * (x - p[0]), room = SDL_abs(ex) + SDL_abs(ey);

                    e = area < 0 ? -e : e;
                    in = s->pass == 1 ? e > 0 : s->pass == 2 ? 2 * e >= -room : e >= -2 * room;
                }
                if (in) {
                    paint(s, k, x, y, abr);
                }
            }
        }
    }
}

/* A texture's TIMs, side by side (the game's timLoaderLoadArchive) */
static int read_tims(Sheet *s, const uint8_t *a, const uint8_t *end) {
    static uint8_t buf[0x40000];
    int k, x = 0, y, i;

    for (k = 0; a + 4 * k + 4 <= end && rd32(a + 4 * k) != 0; k++, x += 64) {
        const uint8_t *t = a + rd32(a + 4 * k), *stop = end;
        size_t n = 0;
        int w, h;

        if ((long)rd32(a + 4 * k) + 20 > end - a) {
            return 0;
        }
        if (rd32(t) == 0x4E454C52) { /* "RLEN" */
            for (t += 8; t + 1 < end && *t != 0;) {
                int c = *t & 127, same = *t >> 7;

                if (n + (size_t)c > sizeof buf || t + 1 + (same ? 1 : c) > end) {
                    return 0;
                }
                same ? (void)memset(buf + n, t[1], (size_t)c) : (void)memcpy(buf + n, t + 1, (size_t)c);
                n += (size_t)c, t += same ? 2 : 1 + c;
            }
            t = buf, stop = buf + n;
        }
        if (stop - t < 20) {
            return 0;
        }
        t += 8 + (rd32(t + 4) & 8 ? rd32(t + 8) : 0);
        if (stop - t < 12 || (w = ru16(t + 8)) + x > 1024 || (h = ru16(t + 10)) > 512 || stop - t - 12 < (long)w * h * 2) {
            return 0;
        }
        for (y = 0; y < h; y++) {
            for (i = 0; i < w; i++) {
                s->vram[y][x + i] = (uint16_t)ru16(t + 12 + 2 * (y * w + i));
            }
        }
    }
    return k > 0;
}

/* The frames of its face, which no polygon shows: each with the palette of where it goes */
static void sheet_face(Sheet *s, int fid) {
    uint8_t *f = NULL;
    long n = native_read_raw(NATIVE_FIGHTERS_FILE, &f), e;

    for (e = n >= 16 ? (long)rd32(f + 4) : n; e + 4 <= n && ru16(f + e) != 0; e += 4) {
        int foe = f[e + 3] >= 0x3A, i, j, x, y;
        long at = (long)rd32(f + (foe ? 12 : 8)) + f[e + 2] * (foe ? 0x48 : 0xC4), face;

        if (at + 16 > n || (int)(rd32(f + at) >> 16) != fid) {
            continue;
        }
        face = (long)rd32(f + at + 12) - (long)rd32(f);
        for (i = 0; i < 16 && face > 0 && face + 10 <= n && f[face] != 0xFF; i++, face += 10) {
            const uint8_t *r = f + face;

            for (j = 0; r[2] != 0 && j < 3; j++) {
                for (y = 0; y < r[3]; y++) {
                    for (x = 0; x < r[2] * 4; x++) {
                        int to = ((r[1] + y) & 255) * PAGE + ((r[0] * 4 + x) & 255), from = ((r[5 + 2 * j] + y) & 255) * PAGE + ((r[4 + 2 * j] * 4 + x) & 255);

                        if (s->owner[0][to] != 0 && s->owner[0][from] == 0) {
                            paint(s, s->owner[0][to] - 1, from % PAGE, from / PAGE, 0);
                        }
                    }
                }
            }
        }
    }
    free(f);
}

/* A skin's own atlas: rows of 4 bits, then their CLUT (docs/mods.md) */
static int save_atlas(const Arc *a, const uint8_t *model, int w, int h, const char *dir) {
    const uint8_t *skin = entry(a, (int)rd32(model + 8 + 12 * rd32(model + 4) + 4), 28), *t = skin != NULL ? entry(a, ru16(skin + 12), (long)w / 2 * h + 32) : NULL;
    SDL_Surface *o = t != NULL ? SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32) : NULL;
    char path[1200];
    int x, y, ok;

    for (y = 0; o != NULL && y < h; y++) {
        for (x = 0; x < w; x++) {
            int c = ru16(t + w / 2 * h + 2 * (t[y * (w / 2) + x / 2] >> (x & 1) * 4 & 15));
            uint8_t *q = (uint8_t *)o->pixels + y * o->pitch + x * 4;

            q[0] = (uint8_t)((c & 31) * 255 / 31), q[1] = (uint8_t)((c >> 5 & 31) * 255 / 31), q[2] = (uint8_t)((c >> 10 & 31) * 255 / 31), q[3] = c != 0 ? 255 : 0;
        }
    }
    SDL_snprintf(path, sizeof path, "%s/color.png", dir);
    ok = o != NULL && SDL_SavePNG(o, path);
    SDL_DestroySurface(o);
    return ok;
}

static int export_one(int fid) {
    char dir[1100], path[1200], text[2048];
    uint8_t *b = NULL;
    Arc a = {0};
    const uint8_t *model, *tim;
    Sheet *s = NULL;
    uint32_t print;
    int w, h, i, k, p, pals = 1, ok = 1;

    a.size = native_read_raw(fid, &b), a.b = b;
    if (a.size <= 0 || (model = find_model(&a)) == NULL || (tim = entry(&a, (int)rd32(model), 8)) == NULL || (s = SDL_calloc(1, sizeof *s)) == NULL || !read_tims(s, tim, b + a.size) ||
        (print = each_poly(&a, model, sheet_poly, s, &w, &h)) == 0) {
        ok = 0;
        goto out;
    }
    SDL_snprintf(dir, sizeof dir, "%s/model_sheets/%04d", data_dir(), fid);
    SDL_CreateDirectory(dir);
    k = SDL_snprintf(text, sizeof text, "{\"schema_version\": 1, \"model\": \"%08X\", \"scale\": 1, \"color\": \"color.png\", \"filter\": \"smooth\"", print);
    if (w != PAGE || h != PAGE) {
        pals = 0, ok = save_atlas(&a, model, w, h, dir);
    }
    for (s->which = 0; pals > 0 && s->which < s->n; s->which++) {
        for (p = 0; p < PALS; p++) { /* the first picture where its place isn't another palette's (a texel or two at an edge are nothing) */
            s->pass = 1, s->cut = p, s->hits = s->all = 0;
            each_poly(&a, model, sheet_poly, s, &w, &h);
            if (s->hits * 20 <= s->all) {
                break;
            }
        }
        if (p == PALS) {
            printf("%04d: palette %d, %d shares its place with too many others: it is left out\n", fid, s->clut[s->which][0], s->clut[s->which][1]);
            p = PALS - 1;
        }
        s->pal[s->which] = p, pals = SDL_max(pals, p + 1);
        s->pass = 2;
        each_poly(&a, model, sheet_poly, s, &w, &h);
    }
    s->pass = 2;
    sheet_face(s, fid);
    s->pass = 3;
    each_poly(&a, model, sheet_poly, s, &w, &h);
    for (p = 0; p < pals; p++) {
        SDL_Surface *o = SDL_CreateSurfaceFrom(PAGE, PAGE, SDL_PIXELFORMAT_RGBA32, s->px[p], PAGE * 4);

        SDL_snprintf(path, sizeof path, p == 0 ? "%s/color.png" : "%s/color%d.png", dir, p + 1);
        ok &= o != NULL && SDL_SavePNG(o, path);
        SDL_DestroySurface(o);
        if (p > 0) {
            int first = 1;

            k += SDL_snprintf(text + k, sizeof text - (size_t)k, "%s{\"color\": \"color%d.png\", \"cluts\": [", p == 1 ? ",\n \"palettes\": [" : ", ", p + 1);
            for (i = 0; i < s->n; i++) {
                if (s->pal[i] == p) {
                    k += SDL_snprintf(text + k, sizeof text - (size_t)k, "%s[%d, %d]", first ? "" : ", ", s->clut[i][0], s->clut[i][1]);
                    first = 0;
                }
            }
            k += SDL_snprintf(text + k, sizeof text - (size_t)k, "]}%s", p == pals - 1 ? "]" : "");
        }
    }
    k += SDL_snprintf(text + k, sizeof text - (size_t)k, "}\n");
    SDL_snprintf(path, sizeof path, "%s/model.json", dir);
    ok &= SDL_SaveFile(path, text, (size_t)k);
out:
    SDL_free(s);
    free(b);
    return ok;
}

/* --export-models [file]: each model's texture as a PNG and its model.json into data/model_sheets/<file>; how many */
int native_export_models(const char *which) {
    int i, n = 0;

    for (i = which != NULL ? SDL_atoi(which) : 1; i < (which != NULL ? SDL_atoi(which) + 1 : 10000); i++) {
        n += native_disk_file(i) && export_one(i);
    }
    return n;
}
