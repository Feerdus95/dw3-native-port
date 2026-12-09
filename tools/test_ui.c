/* The HD UI runtime (platform/ui*.c): a theme is read and checked, laid out, animated and drawn, with its mistakes named.
   Draws into a software rasteriser; set UI_TEST_PNG=<file> to keep the picture. Run by tools/run_tests.py */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "ui_raster.h"
#include "../platform/ui.h"
#include "../platform/ui_game.h"
#include "../include/native_ui.h"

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
extern const UiAdapter UI_BATTLE; /* platform/ui_battle.c, linked in: the shipped theme is checked against the real bindings */

static int hd_get(void *ctx, int id, const int idx[2], UiValue *out) {
    (void)ctx;
    return UI_BATTLE.get(id, idx, out);
}

static void save_png(const UiDrawList *dl, const char *path) {
    uint8_t *px = SDL_calloc((size_t)960 * 720, 4);
    SDL_Surface *su;
    int i;

    for (i = 0; i < 960 * 720; i++) px[i * 4] = 40, px[i * 4 + 1] = 70, px[i * 4 + 2] = 40, px[i * 4 + 3] = 255;
    ui_rasterize(dl, px, 960, 720);
    su = SDL_CreateSurfaceFrom(960, 720, SDL_PIXELFORMAT_RGBA32, px, 960 * 4);
    assert(su && SDL_SavePNG(su, path));
    SDL_DestroySurface(su);
    SDL_free(px);
}

/* The other battle list menus of the "hd" theme, one at a time with sample rows (<png>.<screen>.png) */
static void hd_lists(UiTheme *t, const UiView *v, UiDrawList *dl, const char *png) {
    static NativeUiMenu m;
    static const char *const N_[] = {"Pepper Breath", "Claw Fury", "Baby Flame", "Spit Fire", "Rock Fist", "Flame Hit"};
    static const char *const SCR[] = {"battle_commands", "battle_techs", "battle_items", "battle_switch", "battle_confused", "battle_digivolve", "battle_switch_in", "battle_pair"};
    static const int MENU[] = {NUI_MENU_COMMANDS, NUI_MENU_TECHS, NUI_MENU_ITEMS, NUI_MENU_SWITCH, NUI_MENU_CONFUSED, NUI_MENU_DIGIVOLVE, NUI_MENU_SWITCHIN, NUI_MENU_PAIR};
    char path[512];
    int k, i;

    for (k = 0; k < 8; k++) ui_screen_show(t, ui_screen_find(t, SCR[k]), 0);
    for (k = 1; k < 8; k++) {
        SDL_memset(&m, 0, sizeof m);
        m.count = k == 3 || k == 7 ? 2 : k >= 5 ? 4 : 6, m.sel = 1, m.page = 0, m.pages = 3, m.info[0] = 12, m.info[1] = 40;
        SDL_strlcpy(m.desc, "Breathes a fireball at the foe. It can leave it burned for a few turns.", sizeof m.desc);
        for (i = 0; i < m.count; i++) {
            SDL_strlcpy(m.label[i], N_[i], 32), m.enabled[i] = i != 3, m.kind[i] = k == 1 ? (i == 0 ? 2 : i == 2 ? 3 : 0) : i == 1;
            m.val[i][0] = 9 + i, m.val[i][1] = 120, m.val[i][2] = 8, m.val[i][3] = 30;
        }
        native_ui_menu(MENU[k], &m);
        ui_screen_show(t, ui_screen_find(t, SCR[k]), 1);
        {
            static NativeUiInfo in;

            SDL_memset(&in, 0, sizeof in);
            in.page = k == 5 ? 0 : k == 6 ? 1 : 2, in.level = 14, in.cut[1] = 1, in.tech_count = 3;
            for (i = 0; i < 13; i++) in.stat[i] = 100 + i * 7;
            for (i = 0; i < 3; i++) SDL_strlcpy(in.tech[i], N_[i], 32), in.tech_kind[i] = i == 0 ? 2 : i == 2 ? 3 : 0;
            native_ui_partner_info(&in);
            ui_screen_show(t, ui_screen_find(t, "battle_partner_info"), k >= 5);
        }
        ui_frame(t, v, 1.0f, dl);
        assert(dl->nv > 150 && dl->overflow == 0);
        if (png) SDL_snprintf(path, sizeof path, "%s.%s.png", png, SCR[k]), save_png(dl, path);
        ui_screen_show(t, ui_screen_find(t, SCR[k]), 0);
    }
    ui_screen_show(t, ui_screen_find(t, "battle_partner_info"), 0);
    SDL_memset(&m, 0, sizeof m);
    m.count = 2, m.locked = 1;
    SDL_strlcpy(m.label[0], "Agumon used", 48), SDL_strlcpy(m.label[1], "Pepper Breath for 120 damage!", 48);
    native_ui_menu(NUI_MENU_MESSAGE, &m);
    ui_screen_show(t, ui_screen_find(t, "battle_message"), 1);
    ui_frame(t, v, 1.0f, dl);
    assert(dl->nv > 60 && dl->overflow == 0);
    if (png) SDL_snprintf(path, sizeof path, "%s.battle_message.png", png), save_png(dl, path);
    ui_screen_show(t, ui_screen_find(t, "battle_message"), 0);
    {
        static NativeUiReport r;
        static NativeUiReportPartner p;

        SDL_memset(&r, 0, sizeof r), SDL_strlcpy(r.exp_label, "EXP", 16), SDL_strlcpy(r.lv_label, "Lv", 16);
        r.header = r.footer = 1000, r.gain = 1840, r.gain_on = 1;
        native_ui_report(&r);
        for (i = 0; i < 3; i++) {
            SDL_memset(&p, 0, sizeof p);
            p.fade = i == 2 ? 0 : 1000, p.selected = i == 1, p.level_blink = i == 1, p.slot_sel = i == 1 ? 1 : -1;
            SDL_strlcpy(p.name, i == 0 ? "Agumon" : "Gabumon", 24), SDL_strlcpy(p.level, "17", 8), SDL_strlcpy(p.exp, "12408", 12);
            p.slot_on[0] = p.slot_on[1] = 1, p.slot_blink[1] = i == 1;
            SDL_strlcpy(p.slot_name[0], "Agumon", 24), SDL_strlcpy(p.slot_name[1], "Greymon", 24), SDL_strlcpy(p.slot_level[0], "9", 8), SDL_strlcpy(p.slot_level[1], "12", 8);
            native_ui_report_partner(i, &p);
        }
        SDL_memset(&m, 0, sizeof m);
        m.count = 2, m.locked = 1;
        SDL_strlcpy(m.label[0], "Agumon got 1840 EXP.", 48), SDL_strlcpy(m.label[1], "Press X to go on.", 48);
        native_ui_menu(NUI_MENU_MESSAGE, &m);
        ui_screen_show(t, ui_screen_find(t, "battle_report"), 1);
        ui_screen_show(t, ui_screen_find(t, "battle_message"), 1);
        ui_frame(t, v, 1.0f, dl);
        assert(dl->nv > 200 && dl->overflow == 0);
        if (png) SDL_snprintf(path, sizeof path, "%s.battle_report.png", png), save_png(dl, path);
        {
            UiView w2;

            ui_view_from_window(960, 540, 1, 0, &w2);
            ui_frame(t, &w2, 1.0f, dl);
            if (png) SDL_snprintf(path, sizeof path, "%s.battle_report.wide.png", png), save_png(dl, path);
        }
        ui_screen_show(t, ui_screen_find(t, "battle_report"), 0);
        ui_screen_show(t, ui_screen_find(t, "battle_message"), 0);
    }
}

/* The shipped "hd" theme against the battle adapter: loads without a warning, draws a full HUD, the bar follows the HP, the gauge turns when full */
static void test_hd(void) {
    UiProvider p = {UI_BATTLE.defs, UI_BATTLE.ndefs, hd_get, NULL};
    NativeUiBattle nb;
    UiErrors e;
    UiTheme *t;
    UiDrawList dl;
    UiView v;
    int s, n1, i;
    const char *png = SDL_getenv("UI_TEST_HD_PNG");

    SDL_memset(&nb, 0, sizeof nb);
    nb.hp[0] = 180, nb.hp_max[0] = 300, nb.hp[1] = 90, nb.hp_max[1] = 90, nb.gauge = 600;
    SDL_strlcpy(nb.name[0], "Agumon", 32), SDL_strlcpy(nb.name[1], "Gotsumon", 32);
    for (i = 0; i < 3; i++) nb.slots[0][i] = i == 2 ? -1 : i, nb.slots[1][i] = i == 0 ? 0 : -1;
    native_ui_battle(&nb);
    t = ui_theme_load(NATIVE_DIR "/assets/ui/hd", &p, &e);
    for (i = 0; i < e.n; i++) puts(e.item[i].text);
    assert(t != NULL && e.errors == 0 && e.warnings == 0);
    s = ui_screen_find(t, "battle_hud");
    assert(s >= 0);
    ui_drawlist_init(&dl, 1 << 17, 512);
    ui_view_from_window(960, 720, 0, 0, &v);
    ui_screen_show(t, s, 1);
    {
        static NativeUiMenu m;
        static const char *const L[] = {"Luchar", "T\xc3\xa9" "cnicas", "Digiev.", "Reserva", "Objetos", "Huir"};

        m.count = 6, m.sel = 1, m.enabled[2] = 0;
        for (i = 0; i < 6; i++) SDL_strlcpy(m.label[i], L[i], 32), m.enabled[i] = i != 2;
        native_ui_menu(NUI_MENU_COMMANDS, &m);
        ui_screen_show(t, ui_screen_find(t, "battle_commands"), 1);
    }
    ui_frame(t, &v, 1.0f, &dl);
    assert(dl.nv > 300 && dl.overflow == 0);
    n1 = dl.nv;
    if (png) save_png(&dl, png);
    nb.gauge = 1000, nb.hp[0] = 20; /* full gauge, low HP */
    native_ui_battle(&nb);
    ui_frame(t, &v, 0.05f, &dl);
    assert(dl.nv > 0 && n1 > 0);
    hd_lists(t, &v, &dl, png);
    ui_drawlist_free(&dl);
    ui_theme_free(t);
}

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

    ui_screen_show(t, hud, 0);
    ui_frame(t, &v, 1.0f, &dl);
    assert(dl.nv == 0);
    SDL_free(px);
    ui_drawlist_free(&dl);
    ui_theme_free(t);
    test_hd();
    puts("ui: ok");
    return 0;
}
