/* The battle models' PNG textures (platform/model_pics.c): a made-up model's sheet written out, read back, drawn by two models that blink
   apart, redone only when its PNG changes; and what is refused. Run by tools/run_tests.py */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../platform/model_pics.c"

static char s_root[512];
const char *data_dir(void) { return s_root; }
int scene_on(void) { return 1; }
int g_log;
static uint8_t s_file[0x12000], s_fighters[256];
static long s_size;
int native_disk_file(int fid) { return fid == 600; }
long native_read_raw(int fid, uint8_t **out) {
    const uint8_t *b = fid == 600 ? s_file : fid == NATIVE_FIGHTERS_FILE ? s_fighters : NULL;
    long n = fid == 600 ? s_size : sizeof s_fighters;

    *out = NULL;
    if (b == NULL) {
        return 0;
    }
    *out = malloc((size_t)n), memcpy(*out, b, (size_t)n);
    return n;
}

static void w16(uint8_t *p, int v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

/* Two quads: 0,0 to 15,15 with the CLUT at 0,200, and 32,0 to 47,15, which blends, with the one at 16,200; a face 16 texels wide at 0,0 whose
   second frame is at 64,0. The texture counts up along its rows; each CLUT's last colour has its top bit */
static void make(void) {
    static const uint8_t CMD[] = {0x81, 0x91, 1, 0, 0, 0, 0, 200, 0, 0, 0, 1, 2, 3, 0, 0, 15, 0, 0, 15, 15, 15,
                                  0xE1, 1, 32, 0, 0, 16, 200, 0, 0, 0, 1, 2, 3, 0, 0, 15, 0, 0, 15, 15, 15, 0xFF};
    uint8_t *b = s_file, *t;
    int x, y;

    memset(s_file, 0, sizeof s_file);
    wr32(b, 20), wr32(b + 4, 0x200), wr32(b + 8, 0x100), wr32(b + 12, 0x40), wr32(b + 16, 0x80);
    wr32(b + 0x80, 1), wr32(b + 0x84, 1), wr32(b + 0x88, 0), wr32(b + 0x8C, 2), wr32(b + 0x90, 3); /* texture 1, a bone: parent 0, mesh 2, keys 3 */
    wr32(b + 0x100, 24), wr32(b + 0x104, 24), wr32(b + 0x108, 32);
    memcpy(b + 0x120, CMD, sizeof CMD);
    t = b + 0x200, wr32(t, 8), t += 8;
    wr32(t, 0x10), wr32(t + 4, 0), w16(t + 16, 64), w16(t + 18, 256);
    for (y = 0; y < 256; y++) {
        for (x = 0; x < 64; x++) {
            w16(t + 20 + 2 * (y * 64 + x), 0x3210 + 0x4444 * (x & 3));
        }
    }
    for (x = 0; x < 16; x++) {
        w16(t + 20 + 2 * (200 * 64 + x), x), w16(t + 20 + 2 * (200 * 64 + 16 + x), x << 5 | (x == 15 ? 0x8000 : 0));
    }
    s_size = 0x200 + 8 + 20 + 2 * 64 * 256;
    b = s_fighters; /* fighter 9, an enemy, of file 600 */
    wr32(b, 0), wr32(b + 4, 16), wr32(b + 8, 24), wr32(b + 12, 32), w16(b + 16, 9), b[19] = 0x3A;
    wr32(b + 32, 600u << 16), wr32(b + 44, 128);
    b[130] = 4, b[131] = 8, b[134] = 16, b[136] = 16, b[138] = 0xFF;
}

static void put(const char *name, const void *p, size_t n) {
    char path[800];

    SDL_snprintf(path, sizeof path, "%s/mods/models/0600", s_root), SDL_CreateDirectory(path);
    SDL_strlcat(path, "/", sizeof path), SDL_strlcat(path, name, sizeof path);
    assert(SDL_SaveFile(path, p, n));
}

static void png(const char *name, int side, int c) {
    char path[800];
    SDL_Surface *s = SDL_CreateSurface(side, side, SDL_PIXELFORMAT_RGBA32);

    SDL_FillSurfaceRect(s, NULL, (Uint32)c * 0x010101u | 0xFF000000u), ((uint8_t *)s->pixels)[4 * 128] = 250; /* (a texel of the face's second frame, with a scale of 2) */
    put(name, "", 0), SDL_snprintf(path, sizeof path, "%s/mods/models/0600/%s", s_root, name);
    assert(SDL_SavePNG(s, path)), SDL_DestroySurface(s);
}

static int refused(const char *json, const char *why) {
    int bad;

    put("model.json", json, strlen(json));
    bad = native_model_pics_load(0);
    if (bad != 1 || strstr(s_mod[0].why, why) == NULL) {
        printf("FAIL %s: %d, %s\n", json, bad, s_mod[0].why);
        return 0;
    }
    return native_model_pic_open(600, 0, 0, 0) == 0;
}

int main(void) {
    char path[800], text[400];
    size_t n;
    char *json;
    SDL_Surface *s;
    const uint8_t *px;
    ScenePic *a, *b;
    uint32_t print;
    SDL_PathInfo first, again;

    SDL_snprintf(s_root, sizeof s_root, "%sdata_pics", SDL_GetBasePath());
    make();
    /* the sheet: each texel in its polygon's colours, half clear where it blends, and the face's other frame in the face's */
    assert(native_export_models("600") == 1 && native_export_models("601") == 0);
    SDL_snprintf(path, sizeof path, "%s/model_sheets/0600/color.png", s_root);
    s = SDL_LoadPNG(path), s = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32), px = s->pixels;
    assert(s->w == 256 && s->h == 256);
#define AT(x, y) (px + (y) * s->pitch + (x) * 4)
    assert(AT(0, 0)[3] == 0 && AT(5, 3)[0] == 5 * 255 / 31 && AT(5, 3)[1] == 0 && AT(5, 3)[3] == 255);
    assert(AT(33, 3)[1] == 255 / 31 && AT(33, 3)[3] == 255 && AT(47, 3)[1] == 15 * 255 / 31 && AT(47, 3)[3] == 128);
    assert(AT(69, 3)[0] == 5 * 255 / 31 && AT(69, 9)[3] == 0 && AT(200, 100)[3] == 0);
    SDL_DestroySurface(s);

    /* as it was written it is taken, and is the same */
    SDL_snprintf(path, sizeof path, "%s/model_sheets/0600/model.json", s_root);
    json = SDL_LoadFile(path, &n), put("model.json", json, n);
    SDL_snprintf(path, sizeof path, "%s/model_sheets/0600/color.png", s_root);
    SDL_snprintf(text, sizeof text, "%s/mods/models/0600/color.png", s_root), SDL_CopyFile(path, text);
    assert(native_model_pics_load(0) == 0 && s_n == 1 && s_mod[0].ok);
    print = s_mod[0].print;
    assert(print == native_model_print(0, s_file + 0x120));
    SDL_free(json);

    /* two on the field, each with its own; a third kind of mesh isn't given it */
    png("color.png", 512, 40), png("glow.png", 512, 9);
    SDL_snprintf(text, sizeof text, "{\"model\": \"%08X\", \"scale\": 2, \"color\": \"color.png\", \"glow\": \"glow.png\", \"filter\": \"sharp\"}", print);
    put("model.json", text, strlen(text));
    assert(native_model_pics_load(0) == 0);
    SDL_snprintf(path, sizeof path, "%s/cache/models/0600-color0.pic", s_root), assert(SDL_GetPathInfo(path, &first));
    SDL_Delay(30);
    assert(native_model_pics_load(0) == 0 && SDL_GetPathInfo(path, &again) && first.modify_time == again.modify_time); /* not made again */
    model_pics_want(600);
    assert(native_model_pic_open(600, print + 1, 832, 0) == 0);
    assert(native_model_pic_open(600, print, 832, 0) && native_model_pic_open(600, print, 896, 0));
    a = model_pic(600, 832, 0, 0, 200), b = model_pic(600, 896, 0, 0, 200);
    assert(a != NULL && b != NULL && a != b && a->w == 512 && a->sharp && a->own && a->page && a->px[SP_GLOW][0] == 9 && a->px[SP_NORMAL] == NULL);
    a->stale = b->stale = 0;
    native_model_pic_face(600, 832, 0, 64, 0, 0, 0, 16, 8);
    assert(a->px[SP_COLOR][0] == 250 && b->px[SP_COLOR][0] == 40 && a->box[2] == 32 && a->box[3] == 16 && b->box[2] == 0);
    /* one leaves and comes back elsewhere: its pixels were kept; and after a savestate whoever is drawn has its own again */
    native_model_pic_close(600, 832, 0);
    assert(native_model_pic_open(600, print, 960, 256) && model_pic(600, 960, 256, 0, 200) == a);
    model_pics_reset();
    assert(model_pic(600, 832, 0, 0, 200) != NULL);
    native_model_pic_close(600, 832, 0), native_model_pic_close(600, 832, 0), native_model_pic_close(600, 1, 1);

    /* another PNG: made again */
    SDL_Delay(30), png("color.png", 512, 90);
    assert(native_model_pics_load(0) == 0 && SDL_GetPathInfo(path, &again) && first.modify_time != again.modify_time);

#define J(rest) (SDL_snprintf(text, sizeof text, "{\"model\": \"%08X\", \"color\": \"color.png\"" rest "}", print), text)
    assert(refused("{", "model.json:"));
    assert(refused("{\"model\": \"00000001\", \"color\": \"color.png\"}", "another mesh"));
    assert(refused("{\"model\": \"1\", \"color\": \"color.png\"}", "8 digits"));
    assert(refused(J(""), "512 x 512: with \"scale\" 1 it has to be 256 x 256"));
    assert(refused(J(", \"scale\": 9"), "from 1 to 8"));
    assert(refused(J(", \"scale\": 2, \"shine\": \"none.png\""), "none.png isn't there"));
    assert(refused(J(", \"scale\": 2, \"shine\": \"../x.png\""), "shine must be"));
    assert(refused(J(", \"schema_version\": 2"), "newer port"));
    assert(refused(J(", \"glowing\": 1"), "there is no \"glowing\""));
    put("bad.png", "not one", 7);
    assert(refused(J(", \"scale\": 2, \"glow\": \"bad.png\""), "not a PNG"));
    put("model.json", J(", \"enabled\": false"), strlen(text));
    assert(native_model_pics_load(0) == 0 && !s_mod[0].ok && native_model_pic_open(600, 0, 0, 0) == 0);
    for (n = 30; n < (size_t)s_size; n += 7) { /* a file cut short is never read past its end */
        long whole = s_size;

        s_size = (long)n, native_export_models("600"), s_size = whole;
        n += n > 0x300 ? 900 : 0;
    }
    puts("model pictures: ok");
    return 0;
}
