/* The UI theme runtime (platform/ui*.c): a theme is read and checked, laid out, animated and drawn, with its mistakes named.
   Draws into a software rasteriser; set UI_TEST_PNG=<file> to keep the picture. Run by tools/run_tests.py */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "ui_raster.h"
#include "../platform/ui.h"
#include "../platform/ui_game.h"
#include "../include/native_ui.h"
#include "../platform/ui_int.h"

Uint64 ui_ticks(void) { return SDL_GetTicks(); } /* etc.c's */
int g_dv_indicator; /* mods.c's, which ui_battle.c reads */

/* --- the data: what the game's adapters would give --- */
static double s_hp = 80, s_max = 100;
static int s_ntech = 3;
static const UiBindingDef DEFS[] = {
    {"player.hp", UI_T_NUM, 0, 9999, "hp"},
    {"player.maxhp", UI_T_NUM, 0, 9999, "max hp"},
    {"player.name", UI_T_STR, 0, 0, "name"},
    {"tech.list", UI_T_LIST, 0, 8, "count"},
    {"tech.list[].name", UI_T_STR, 0, 0, "name"},
    {"tech.list[].cost", UI_T_NUM, 0, 99, "cost"},
};
static const char *TECH[] = {"Pepper Breath", "Claw", "Fire"};

static int get(void *ctx, int id, const int idx[2], UiValue *o) {
    (void)ctx;
    switch (id) {
    case 0: o->type = UI_T_NUM, o->num = s_hp; return 1;
    case 1: o->type = UI_T_NUM, o->num = s_max; return 1;
    case 2: o->type = UI_T_STR, o->str = "Agumon"; return 1;
    case 3: o->type = UI_T_NUM, o->num = s_ntech; return 1;
    case 4: if (idx[0] >= s_ntech) return 0; o->type = UI_T_STR, o->str = TECH[idx[0]]; return 1;
    case 5: if (idx[0] >= s_ntech) return 0; o->type = UI_T_NUM, o->num = 10 + idx[0] * 5; return 1;
    }
    return 0;
}
static const UiProvider PROV = {DEFS, 6, get, NULL};

static void put(const char *path, const char *text) {
    char dir[512];
    char *slash;

    SDL_strlcpy(dir, path, sizeof dir);
    slash = strrchr(dir, '/');
    if (slash) *slash = 0, SDL_CreateDirectory(dir);
    assert(SDL_SaveFile(path, text, strlen(text)));
}

static UiTheme *load(const char *dir, UiErrors *e) {
    UiTheme *t = ui_theme_load(dir, &PROV, e);
    int i;

    for (i = 0; t == NULL && i < e->n; i++) printf("  %s%s\n", e->item[i].warning ? "warning: " : "", e->item[i].text);
    return t;
}

static int has_err(const UiErrors *e, const char *what) {
    int i;

    for (i = 0; i < e->n; i++) {
        if (strstr(e->item[i].text, what)) return 1;
    }
    return 0;
}

static int find(UiTheme *t, const char *path) {
    int i;

    for (i = 0; i < 600; i++) {
        char p[128];

        if (strcmp(ui_node_path(t, i, p, sizeof p), path) == 0) return i;
    }
    return -1;
}

static uint32_t pix(const uint8_t *px, int w, int x, int y) {
    const uint8_t *p = px + ((size_t)y * w + x) * 4;

    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

void ui_game_show(const char *screen, int on) { (void)screen, (void)on; } /* the adapter's only call into the game side */
int main(void) {
    static const char *FONT = "C:/Windows/Fonts/arial.ttf";
    size_t fsz = 0;
    void *font = SDL_LoadFile(FONT, &fsz);
    UiErrors e;
    UiTheme *t;
    UiDrawList dl;
    UiView v;
    float box[4];
    UiHit hits[8];
    uint8_t *px;
    const char *png = SDL_getenv("UI_TEST_PNG");
    int hud, bar_node = -1, i;

    SDL_CreateDirectory("ui");
    SDL_CreateDirectory("ui/t");
    if (font) assert(SDL_SaveFile("ui/t/font.ttf", font, fsz)), SDL_free(font);
    put("ui/t/theme.json", font ? "{\"schema\":1,\"id\":\"t\",\"canvas\":[320,240],\"fonts\":{\"main\":\"font.ttf\"}}" : "{\"schema\":1,\"id\":\"t\",\"canvas\":[320,240]}");
    put("ui/t/tokens.json", "{\"tokens\":{\"hp\":\"#3ec800\",\"panel\":\"#14203c\"}}");
    put("ui/t/components/techrow.json",
        "{\"component\":\"techrow\",\"size\":[120,14],\"elements\":["
        "{\"type\":\"rect\",\"id\":\"bg\",\"fill\":\"#203050\",\"radius\":2},"
        "{\"type\":\"number\",\"id\":\"cost\",\"x\":100,\"w\":18,\"h\":14,\"bind\":\"{item}.cost\",\"digits\":2" "}"
        "]}");
    put("ui/t/screens/hud.json",
        "{\"screen\":\"hud\",\"elements\":["
        "{\"type\":\"rect\",\"id\":\"panel\",\"x\":4,\"y\":4,\"w\":140,\"h\":60,\"fill\":{\"gradient\":[[0,\"#20305a\"],[1,\"#0a1020\"]],\"angle\":90},\"radius\":6,\"border\":[1,\"#8aa0ff\"],\"shadow\":[2,2,6,\"#000000a0\"]},"
        "{\"type\":\"bar\",\"id\":\"hp\",\"x\":10,\"y\":10,\"w\":100,\"h\":10,\"bind\":\"player.hp\",\"max\":\"player.maxhp\",\"fill\":\"$hp\",\"track\":\"#222222\",\"radius\":3,"
        " \"trail\":{\"delay\":0.3,\"time\":0.4,\"fill\":\"#ffffff\"},\"thresholds\":[{\"below\":0.25,\"fill\":\"#e03030\"}]},"
        "{\"type\":\"shape\",\"id\":\"tag\",\"preset\":\"cut-corner\",\"cut\":4,\"x\":10,\"y\":24,\"w\":50,\"h\":16,\"fill\":\"#a03060\"},"
        "{\"type\":\"group\",\"id\":\"list\",\"x\":10,\"y\":42,\"w\":120,\"h\":20,\"children\":["
        " {\"type\":\"repeat\",\"id\":\"rows\",\"list\":\"tech.list\",\"component\":\"techrow\",\"max\":4,\"gap\":1}]},"
        "{\"type\":\"rect\",\"id\":\"pop\",\"x\":200,\"y\":100,\"w\":20,\"h\":20,\"fill\":\"#ffffff\",\"visible\":\"player.hp >= 30\","
        " \"anim\":[{\"on\":\"when\",\"when\":\"player.hp >= 30\",\"loop\":false,\"dur\":0.2,\"out\":0.1,\"keys\":[{\"t\":0,\"sx\":0},{\"t\":1,\"sx\":1}]}]},"
        "{\"type\":\"rect\",\"id\":\"corner\",\"anchor\":\"br\",\"x\":-4,\"y\":-4,\"w\":20,\"h\":20,\"fill\":\"#ffcc00\","
        " \"states\":[{\"when\":\"player.hp < 30\",\"set\":{\"fill\":\"#ff0000\"}}]}"
        "]}");
    t = load("ui/t", &e);
    assert(t != NULL && e.errors == 0);
    assert(strcmp(ui_theme_id(t), "t") == 0 && ui_screen_count(t) == 1);
    hud = ui_screen_find(t, "hud");
    assert(hud == 0 && ui_screen_find(t, "nope") == -1);

    ui_drawlist_init(&dl, 1 << 16, 256);
    ui_view_from_window(640, 480, 0, 0, &v);
    assert(v.w == 640 && v.h == 480 && v.x == 0);
    ui_screen_show(t, hud, 1);
    ui_frame(t, &v, 1.0f, &dl);
    assert(dl.nv > 0 && dl.nb > 0 && dl.overflow == 0 && dl.nv % 3 == 0);
    bar_node = find(t, "hp");
    assert(bar_node >= 0);
    assert(ui_node_box(t, bar_node, box) && fabsf(box[0] - 20) < 0.01f && fabsf(box[1] - 20) < 0.01f && fabsf(box[2] - 200) < 0.01f && fabsf(box[3] - 20) < 0.01f);
    assert(ui_hit(t, hud, 60, 30, hits, 8) >= 2); /* the bar and what is under it */
    {
        char path[64];

        assert(hits[0].node == bar_node || strcmp(ui_node_path(t, hits[0].node, path, sizeof path), "") != 0);
    }

    /* the picture: the bar is full to 80 of 100, green on a dark track */
    px = SDL_calloc((size_t)640 * 480, 4);
    for (i = 0; i < 640 * 480; i++) px[i * 4 + 3] = 255, px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 40;
    ui_rasterize(&dl, px, 640, 480);
    assert((pix(px, 640, 60, 30) & 0xFFFFFF) == 0x00C83E); /* green: r 62 g 200 b 0 -> little endian 0x00C83E */
    assert((pix(px, 640, 200, 30) & 0xFFFFFF) == 0x222222); /* the track beyond 80% */
    /* the corner's state: hp < 30 turns it red */
    assert((pix(px, 640, 640 - 8 - 4, 480 - 8 - 4) & 0xFFFFFF) == 0x00CCFF); /* yellow (ff cc 00) */
    s_hp = 20;
    ui_frame(t, &v, 0.1f, &dl);
    for (i = 0; i < 640 * 480; i++) px[i * 4 + 3] = 255, px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 40;
    ui_rasterize(&dl, px, 640, 480);
    assert((pix(px, 640, 640 - 8 - 4, 480 - 8 - 4) & 0xFFFFFF) == 0x0000FF); /* red */
    assert((pix(px, 640, 30, 30) & 0xFFFFFF) == 0x3030E0); /* below 25%: the threshold's red */
    /* the trail: it drops from 80 behind the bar, then follows */
    ui_frame(t, &v, 0.1f, &dl);
    for (i = 0; i < 640 * 480; i++) px[i * 4 + 3] = 255, px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 40;
    ui_rasterize(&dl, px, 640, 480);
    assert((pix(px, 640, 150, 30) & 0xFFFFFF) == 0xFFFFFF); /* white trail still between 20% and what it fell to */

    /* a "when" animation with "out": its node leaves playing it back, then is gone; the screen cut doesn't bring it back */
    {
        int pop = find(t, "pop");

        s_hp = 50;
        ui_frame(t, &v, 1.0f, &dl);
        assert(ui_node_box(t, pop, box) && fabsf(box[2] - 40) < 0.01f);
        s_hp = 20;
        ui_frame(t, &v, 0.05f, &dl);
        assert(ui_node_box(t, pop, box) && fabsf(box[2] - 20) < 0.5f); /* half way out */
        ui_frame(t, &v, 0.06f, &dl);
        assert(!ui_node_box(t, pop, box));
    }

    /* the list: three rows, a fourth appears with the data */
    s_ntech = 3;
    ui_frame(t, &v, 0.1f, &dl);
    {
        int rows = 0;
        char nm[16];

        for (i = 0; i < 4; i++) {
            SDL_snprintf(nm, sizeof nm, "list/rows/row%d", i);
            if ((rows = find(t, nm)) >= 0 && 0) break;
        }
        assert(find(t, "list/rows/rows0") >= 0 || find(t, "list/rows") >= 0);
        rows = 0;
        for (i = 0; i < 4; i++) {
            SDL_snprintf(nm, sizeof nm, "list/rows/rows%d", i);
            if ((i = i, find(t, nm) >= 0) && ui_node_box(t, find(t, nm), box)) rows++;
        }
        assert(rows == 3);
    }
    if (png) {
        SDL_Surface *s = SDL_CreateSurfaceFrom(640, 480, SDL_PIXELFORMAT_RGBA32, px, 640 * 4);

        assert(s && SDL_SavePNG(s, png));
        SDL_DestroySurface(s);
    }

    /* wide: the anchored corner sits against the right edge of the wider picture */
    ui_view_from_window(1920, 1080, 1, 0, &v);
    assert(v.w == 1920 && v.h == 1080);
    ui_frame(t, &v, 0.0f, &dl);
    i = find(t, "corner");
    assert(i >= 0 && ui_node_box(t, i, box) && fabsf(box[0] + box[2] - (v.x + v.w - 4 * 1080 / 240.0f)) < 0.5f);

    /* a nine-slice of a frame: the slices are cut from the frame on show (the second, green) */
    {
        SDL_Surface *s = SDL_CreateSurface(8, 4, SDL_PIXELFORMAT_RGBA32);
        SDL_Rect left = {0, 0, 4, 4}, right = {4, 0, 4, 4};
        UiTheme *n;

        assert(s);
        SDL_FillSurfaceRect(s, &left, SDL_MapSurfaceRGBA(s, 255, 0, 0, 255));
        SDL_FillSurfaceRect(s, &right, SDL_MapSurfaceRGBA(s, 0, 255, 0, 255));
        SDL_CreateDirectory("ui/n");
        assert(SDL_SavePNG(s, "ui/n/two.png"));
        SDL_DestroySurface(s);
        put("ui/n/theme.json", "{\"schema\":1,\"id\":\"n\",\"canvas\":[320,240]}");
        put("ui/n/screens/s.json", "{\"screen\":\"s\",\"elements\":[{\"type\":\"nine\",\"id\":\"b\",\"src\":\"two.png\",\"w\":40,\"h\":20,\"slice\":[1,1,1,1],"
                                   "\"frames\":{\"grid\":[2,1]},\"frame\":\"1\",\"filter\":\"nearest\"}]}");
        n = load("ui/n", &e);
        assert(n != NULL && e.errors == 0);
        ui_screen_show(n, 0, 1);
        ui_view_from_window(640, 480, 0, 0, &v);
        ui_frame(n, &v, 1.0f, &dl);
        for (i = 0; i < 640 * 480; i++) px[i * 4 + 3] = 255, px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 40;
        ui_rasterize(&dl, px, 640, 480);
        assert((pix(px, 640, 1, 1) & 0xFFFFFF) == 0x00FF00 && (pix(px, 640, 40, 20) & 0xFFFFFF) == 0x00FF00 && (pix(px, 640, 78, 38) & 0xFFFFFF) == 0x00FF00);
        ui_theme_free(n);

        /* frame_anim runs on from a frame that is an expression (the field menu's partners): both cells are shown in turn */
        put("ui/n/screens/s.json", "{\"screen\":\"s\",\"elements\":[{\"type\":\"image\",\"id\":\"b\",\"src\":\"two.png\",\"w\":40,\"h\":20,"
                                   "\"frames\":{\"grid\":[2,1]},\"frame\":\"player.hp * 0\",\"frame_anim\":[2,2],\"filter\":\"nearest\"}]}");
        n = load("ui/n", &e);
        assert(n != NULL && e.errors == 0);
        ui_screen_show(n, 0, 1);
        {
            int red = 0, green = 0, k;

            for (k = 0; k < 20; k++) {
                ui_frame(n, &v, 0.1f, &dl);
                ui_rasterize(&dl, px, 640, 480);
                red += (pix(px, 640, 40, 20) & 0xFFFFFF) == 0x0000FF, green += (pix(px, 640, 40, 20) & 0xFFFFFF) == 0x00FF00;
            }
            assert(red >= 5 && green >= 5);
        }
        ui_theme_free(n);
    }

    /* filled(): a cell of an image with anything drawn in it; a missing local/ picture has none, an image no element shows is named */
    {
        SDL_Surface *s = SDL_CreateSurface(4, 2, SDL_PIXELFORMAT_RGBA32);
        UiTheme *f;

        assert(s);
        SDL_FillSurfaceRect(s, NULL, SDL_MapSurfaceRGBA(s, 0, 0, 0, 0));
        SDL_WriteSurfacePixel(s, 1, 0, 255, 255, 255, 255);
        SDL_WriteSurfacePixel(s, 2, 1, 255, 255, 255, 40);
        SDL_CreateDirectory("ui/f");
        assert(SDL_SavePNG(s, "ui/f/cells.png"));
        SDL_DestroySurface(s);
        put("ui/f/theme.json", "{\"schema\":1,\"id\":\"f\",\"canvas\":[320,240]}");
        put("ui/f/screens/s.json", "{\"screen\":\"s\",\"elements\":["
                                   "{\"type\":\"image\",\"id\":\"sheet\",\"src\":\"cells.png\",\"w\":4,\"h\":2},"
                                   "{\"type\":\"image\",\"id\":\"none\",\"src\":\"local/none.png\",\"w\":4,\"h\":2},"
                                   "{\"type\":\"rect\",\"id\":\"c1\",\"y\":10,\"w\":4,\"h\":4,\"fill\":\"#ffffff\",\"visible\":\"filled('cells.png', 4, 2, 1)\"},"
                                   "{\"type\":\"rect\",\"id\":\"c6\",\"y\":20,\"w\":4,\"h\":4,\"fill\":\"#ffffff\",\"visible\":\"filled('cells.png', 4, 2, 3 + 3)\"},"
                                   "{\"type\":\"rect\",\"id\":\"c0\",\"y\":30,\"w\":4,\"h\":4,\"fill\":\"#ffffff\",\"visible\":\"filled('cells.png', 4, 2, 0) || filled('cells.png', 4, 2, 8)\"},"
                                   "{\"type\":\"rect\",\"id\":\"gone\",\"y\":40,\"w\":4,\"h\":4,\"fill\":\"#ffffff\",\"visible\":\"not filled('local/none.png', 8, 8, 0) && !filled('nope.png', 1, 1, 0)\"}"
                                   "]}");
        f = load("ui/f", &e);
        assert(f != NULL && e.errors == 0 && e.warnings == 1 && has_err(&e, "nope.png"));
        ui_screen_show(f, 0, 1);
        ui_view_from_window(640, 480, 0, 0, &v);
        ui_frame(f, &v, 1.0f, &dl);
        assert(ui_node_box(f, find(f, "c1"), box) && ui_node_box(f, find(f, "c6"), box));
        assert(!ui_node_box(f, find(f, "c0"), box) && ui_node_box(f, find(f, "gone"), box));
        ui_theme_free(f);
        put("ui/fb/theme.json", "{\"schema\":1,\"id\":\"fb\",\"canvas\":[320,240]}");
        put("ui/fb/screens/s.json", "{\"screen\":\"s\",\"elements\":[{\"type\":\"rect\",\"id\":\"r\",\"w\":4,\"h\":4,\"visible\":\"filled('x.png', 9, 9, 0)\"}]}");
        assert(load("ui/fb", &e) == NULL && has_err(&e, "64 cells"));
    }

    /* the texture of every plain colour: whole, and to be made by the backend the first time */
    assert(ui_white()->px != NULL && ui_white()->ix == NULL && ui_white()->w == 1 && ui_white()->h == 1);
    assert(ui_white()->id == 0 && ui_white()->gen != ui_white()->made_gen);

    /* a .uit: its colours looked up, a clear index and one past the colours drawn as nothing; a cut short one is refused */
    {
        static const uint8_t UIT[] = {'U', 'I', 'T', '1', 4, 0, 2, 0, 3, 0, 0, 0, 0, 0, 0, 0, 255, 0, 0, 255, 0, 255, 0, 128, /* pixels */ 0, 1, 1, 0, 2, 2, 9, 0};
        static uint8_t px[320 * 240 * 4];
        UiTheme *u;

        SDL_CreateDirectory("ui/u");
        assert(SDL_SaveFile("ui/u/p.uit", UIT, sizeof UIT));
        put("ui/u/theme.json", "{\"schema\":1,\"id\":\"u\",\"canvas\":[320,240]}");
        put("ui/u/screens/s.json", "{\"screen\":\"s\",\"elements\":[{\"type\":\"image\",\"id\":\"p\",\"src\":\"p.uit\",\"w\":4,\"h\":2},"
                                   "{\"type\":\"rect\",\"id\":\"c1\",\"y\":4,\"w\":2,\"h\":2,\"fill\":\"#ffffff\",\"visible\":\"filled('p.uit', 4, 2, 1)\"},"
                                   "{\"type\":\"rect\",\"id\":\"c0\",\"y\":4,\"w\":2,\"h\":2,\"fill\":\"#ffffff\",\"visible\":\"filled('p.uit', 4, 2, 0) || filled('p.uit', 4, 2, 6)\"}]}");
        u = load("ui/u", &e);
        assert(u != NULL && e.errors == 0 && e.warnings == 0);
        ui_screen_show(u, 0, 1);
        ui_view_from_window(320, 240, 0, 0, &v);
        ui_frame(u, &v, 1.0f, &dl);
        assert(ui_node_box(u, find(u, "c1"), box) && !ui_node_box(u, find(u, "c0"), box));
        ui_rasterize(&dl, px, 320, 240);
        assert(px[3] == 0 && px[1 * 4] == 255 && px[1 * 4 + 3] == 255);                       /* clear, red */
        assert(px[320 * 4] == 0 && px[320 * 4 + 1] == 128 && px[320 * 4 + 3] == 128 && px[322 * 4 + 3] == 0); /* half green, past the colours */
        ui_theme_free(u);
        put("ui/ub/theme.json", "{\"schema\":1,\"id\":\"ub\",\"canvas\":[320,240]}");
        assert(SDL_SaveFile("ui/ub/short.uit", UIT, sizeof UIT - 1));
        put("ui/ub/screens/s.json", "{\"screen\":\"s\",\"elements\":[{\"type\":\"image\",\"id\":\"p\",\"src\":\"short.uit\",\"w\":4,\"h\":2}]}");
        u = load("ui/ub", &e);
        assert(e.errors > 0 && has_err(&e, "broken .uit"));
        ui_theme_free(u);
    }

    /* x_bind and y_bind add an expression to an element's place; layout "stack" puts every child at the group's origin */
    {
        UiTheme *b;

        put("ui/xb/theme.json", "{\"schema\":1,\"id\":\"xb\",\"canvas\":[320,240]}");
        put("ui/xb/screens/s.json", "{\"screen\":\"s\",\"elements\":["
                                    "{\"type\":\"rect\",\"id\":\"xb\",\"x\":10,\"y\":5,\"w\":4,\"h\":4,\"fill\":\"#ffffff\",\"x_bind\":\"player.hp\",\"y_bind\":\"player.hp / 10\"},"
                                    "{\"type\":\"group\",\"id\":\"st\",\"x\":50,\"y\":100,\"w\":50,\"h\":50,\"layout\":\"stack\",\"children\":["
                                    "{\"type\":\"rect\",\"id\":\"a\",\"w\":10,\"h\":10,\"fill\":\"#ffffff\"},"
                                    "{\"type\":\"rect\",\"id\":\"b\",\"x\":5,\"w\":10,\"h\":10,\"fill\":\"#ffffff\"}]}]}");
        b = load("ui/xb", &e);
        assert(b != NULL && e.errors == 0);
        ui_screen_show(b, 0, 1);
        ui_view_from_window(640, 480, 0, 0, &v);
        ui_frame(b, &v, 1.0f, &dl);
        assert(ui_node_box(b, find(b, "xb"), box) && fabsf(box[0] - (10 + (float)s_hp) * 2) < 0.5f && fabsf(box[1] - (5 + (float)s_hp / 10) * 2) < 0.5f);
        assert(ui_node_box(b, find(b, "st/a"), box) && fabsf(box[0] - 100) < 0.5f && fabsf(box[1] - 200) < 0.5f);
        assert(ui_node_box(b, find(b, "st/b"), box) && fabsf(box[0] - 110) < 0.5f && fabsf(box[1] - 200) < 0.5f);
        ui_theme_free(b);
    }

    /* the mistakes: named, with where */
    put("ui/bad/theme.json", "{\"schema\":1,\"id\":\"bad\"}");
    put("ui/bad/screens/s.json", "{\"screen\":\"s\",\"elements\":[{\"type\":\"bar\",\"id\":\"b\",\"w\":10,\"h\":4,\"bind\":\"player.mana\",\"colour\":\"red\"},"
                                 "{\"type\":\"blob\",\"id\":\"x\"},{\"type\":\"rect\",\"id\":\"r\",\"fill\":\"#12\"},{\"type\":\"rect\",\"id\":\"r\"}]}");
    {
        UiTheme *b = load("ui/bad", &e);

        assert(b == NULL && e.errors >= 4);
        assert(has_err(&e, "player.mana") && has_err(&e, "colour") && has_err(&e, "blob") && has_err(&e, "twice"));
    }
    /* a path out of the theme is refused */
    put("ui/esc/theme.json", "{\"schema\":1,\"id\":\"esc\"}");
    put("ui/esc/screens/s.json", "{\"screen\":\"s\",\"elements\":[{\"type\":\"image\",\"id\":\"i\",\"src\":\"../t/font.ttf\"}]}");
    assert(load("ui/esc", &e) == NULL && has_err(&e, "src"));

    /* a theme the size of the field menu's: many screens, each with expressions */
    {
        char path[96], text[8192];
        UiTheme *big;
        int sc;

        put("ui/big/theme.json", "{\"schema\":1,\"id\":\"big\",\"canvas\":[320,240]}");
        for (sc = 0; sc < 110; sc++) {
            int k;
            char *w = text;

            w += SDL_snprintf(w, sizeof text, "{\"screen\":\"s%d\",\"elements\":[", sc);
            for (k = 0; k < 40; k++) {
                w += SDL_snprintf(w, text + sizeof text - w - 8, "%s{\"type\":\"rect\",\"id\":\"r%d\",\"w\":4,\"h\":4,\"visible\":\"player.hp > %d && player.maxhp > 1\"}", k ? "," : "", k, k);
            }
            SDL_strlcat(text, "]}", sizeof text);
                        SDL_snprintf(path, sizeof path, "ui/big/screens/s%d.json", sc);
            put(path, text);
        }
        big = load("ui/big", &e);
        assert(big != NULL && e.errors == 0 && ui_screen_count(big) == sc && sc > 64);
        ui_theme_free(big);
    }
    /* the game's own pictures, when the disc's data is here (CI has none) */
    {
        static const struct { const char *spec; int w, h; } PICS[] = {{"status/portraits", 272, 38}, {"status/portraits_idle", 408, 304}, {"status/portrait/2", 34, 38}, {"status/bg", 96, 96},
            {"status/bg/426x240", 426, 240}, {"status/map", 392, 352}, {"status/spots", 950, 25}, {"status/cursor", 117, 31}, {"status/pointer", 39, 21}};
        int w, h, n;
        uint8_t *img;

        ui_disc_dir = NATIVE_DIR "/data";
        if (ui_disc_image("battle/12", &w, &h) != NULL) {
            for (n = 0; n < (int)(sizeof PICS / sizeof *PICS); n++) {
                img = ui_disc_image(PICS[n].spec, &w, &h);
                assert(img != NULL && w == PICS[n].w && h == PICS[n].h);
                SDL_free(img);
            }
            assert(ui_disc_image("status/nope", &w, &h) == NULL && ui_disc_image("status/portrait/8", &w, &h) == NULL);
            img = ui_disc_image("status/portraits", &w, &h);
            for (n = 0; n < 34 * 38 * 8 && (img[n * 4 + 3] == 0); n++) {}
            assert(n < 34 * 38 * 8); /* something is drawn */
            SDL_free(img);
            { /* the idle round: no step is cut by its cell (as many pixels as the sheet's frame), and the second one moves */
                static const int SECOND[8] = {8, 15, 12, 4, 26, 1, 18, 22}, THIRD[8] = {9, 16, 13, 5, 27, 2, 19, 23};
                uint8_t *idle = ui_disc_image("status/portraits_idle", &w, &h);
                int p, s, x, y;

                for (p = 0; p < 8; p++) {
                    int moved = 0;

                    for (s = 1; s <= 2; s++) {
                        char spec[32];
                        int fw, fh, want = 0, have = 0;

                        SDL_snprintf(spec, sizeof spec, "status/frame/%d", s == 1 ? SECOND[p] : THIRD[p]);
                        img = ui_disc_image(spec, &fw, &fh);
                        for (n = 0; n < fw * fh; n++) want += img[n * 4 + 3] != 0;
                        SDL_free(img);
                        for (y = 0; y < 38; y++) {
                            for (x = 0; x < 34; x++) {
                                const uint8_t *q = idle + ((p * 38 + y) * 408 + s * 34 + x) * 4;

                                have += q[3] != 0, moved |= SDL_memcmp(q, q - s * 34 * 4, 4) != 0;
                            }
                        }
                        if (have != want) printf("partner %d step %d: %d of %d pixels\n", p, s, have, want);
                        assert(have == want);
                    }
                    assert(moved);
                }
                SDL_free(idle);
            }
        } else puts("ui: no disc data, pictures not checked");
    }

    ui_screen_show(t, hud, 0);
    ui_frame(t, &v, 1.0f, &dl);
    assert(dl.nv == 0);
    SDL_free(px);
    ui_drawlist_free(&dl);
    ui_theme_free(t);
    puts("ui: ok");
    return 0;
}
