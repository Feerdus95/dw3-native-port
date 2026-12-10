/* Command line jobs (no window): --check <theme>, --render <theme> <screen> <scenario|-> out.png [WxH] [16:9] */
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#define STB_IMAGE_WRITE_IMPLEMENTATION
extern "C" {
#include "../platform/stb/stb_image_write.h"
}
extern "C" {
#include "../tools/ui_raster.h"
}
#include "app.h"
#include "cli.h"

static std::string base() {
    const char *b = SDL_GetBasePath();
    return b ? b : "./";
}

std::string find_theme_dir(const std::string &n) {
    SDL_PathInfo pi;
    if (SDL_GetPathInfo((n + "/theme.json").c_str(), &pi)) {
        char *cwd = SDL_GetCurrentDirectory();
        std::string abs = n.size() > 1 && n[1] == ':' ? n : std::string(cwd ? cwd : "") + n; /* last.txt keeps it: a relative path breaks from another folder */
        SDL_free(cwd);
        return abs;
    }
    for (const char *fmt : {"%sdata/ui/%s", "%sui/%s", "%s../assets/ui/%s", "%s../../assets/ui/%s"}) {
        char p[1024];
        snprintf(p, sizeof p, fmt, base().c_str(), n.c_str());
        if (SDL_GetPathInfo((std::string(p) + "/theme.json").c_str(), &pi)) return p;
    }
    return "";
}

static bool load_manifest(Sim &s) {
    for (const char *fmt : {"%sui/bindings.tsv", "%sdata/ui/bindings.tsv", "%s../assets/ui/bindings.tsv", "%s../../assets/ui/bindings.tsv"}) {
        char p[1024];
        snprintf(p, sizeof p, fmt, base().c_str());
        if (s.loadFile(p)) return true;
    }
    return false;
}

void app_setup(const CliResult &cli) {
    g.exeDir = base();
    load_manifest(g.sim);
    g.liveDir = g.exeDir + "data/ui/.live";
    std::string last;
    size_t n = 0;
    void *d = SDL_LoadFile((g.exeDir + "uiedit-data/last.txt").c_str(), &n);
    if (d) last.assign((const char *)d, n), SDL_free(d);
    std::string seen = g.exeDir + "uiedit-data/seen-guide";
    SDL_PathInfo pi;
    if (!SDL_GetPathInfo(seen.c_str(), &pi)) { /* the first run opens the guide */
        g_help = true;
        SDL_CreateDirectory((g.exeDir + "uiedit-data").c_str());
        SDL_SaveFile(seen.c_str(), "1", 1);
    }
    std::string t = cli.open.empty() ? last : cli.open;
    if (t.empty()) t = "classic-edit"; /* the shipped theme, to have something to look at the first time */
    std::string dir = find_theme_dir(t);
    if (dir.empty() && cli.open.empty()) dir = find_theme_dir("classic-edit"); /* the last one was a path from another folder: the shipped theme instead of an empty editor */
    if (!dir.empty()) open_theme(dir);
    else if (!t.empty()) open_theme(t);
}

/* --selftest <theme>: open -> save writes the same bytes; 200 random commands undone give the files back byte for byte, redone give the same result */
static int selftest(const std::string &dir) {
    Project p;
    std::string err;
    if (!p.open(dir, err)) return printf("error: %s\n", err.c_str()), 1;
    int bad = 0;
    { /* set() chains on the object, not on the value it stored */
        JV t = JV::obj();
        t.set("x", 1).set("y", 2);
        if (!t.get("x") || !t.get("x")->isNum() || !t.get("y") || t.o.size() != 2) printf("JV::set does not chain\n"), bad++;
    }
    std::map<std::string, std::string> start;
    for (auto &d : p.docs) {
        start[d.first] = p.text(d.first);
        if (p.dirty(d.first)) printf("round trip changes %s\n", d.first.c_str()), bad++;
    }
    unsigned seed = 12345;
    auto rnd = [&](unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % (n ? n : 1); };
    std::vector<std::string> files;
    for (auto &d : p.docs) if (d.first.compare(0, 8, "screens/") == 0 || d.first.compare(0, 11, "components/") == 0) files.push_back(d.first);
    std::function<void(JV &, std::vector<std::pair<JV *, int>> &)> walk = [&](JV &list, std::vector<std::pair<JV *, int>> &out) {
        for (size_t i = 0; i < list.a.size(); i++) {
            out.push_back({&list, (int)i});
            if (JV *k = children_of(list.a[i])) walk(*k, out);
        }
    };
    int done = 0;
    for (int n = 0; n < 200; n++) {
        const std::string &f = files[rnd((unsigned)files.size())];
        p.begin("cmd " + std::to_string(n));
        JV *doc = p.doc(f);
        JV *list = doc ? elements_of(*doc) : nullptr;
        std::vector<std::pair<JV *, int>> all;
        if (list) walk(*list, all);
        if (!all.empty()) {
            auto pick = all[rnd((unsigned)all.size())];
            JV &el = pick.first->a[(size_t)pick.second];
            switch (rnd(5)) {
            case 0: el.set("x", (double)rnd(300)); break;
            case 1: el.set("w", (double)rnd(200) + 1); break;
            case 2: pick.first->a.push_back(make_element("rect", "r", p)), pick.first->a.back().set("id", unique_id(*pick.first, "r")); break;
            case 3: if (pick.first->a.size() > 1) pick.first->a.erase(pick.first->a.begin() + pick.second); break;
            default: el.set("opacity", rnd(100) / 100.0); break;
            }
        }
        p.end();
        done++;
    }
    std::map<std::string, std::string> after;
    for (auto &d : p.docs) after[d.first] = p.text(d.first);
    int steps = (int)p.steps.size();
    p.jump(0);
    for (auto &d : start) if (p.text(d.first) != d.second) printf("undo differs in %s\n", d.first.c_str()), bad++;
    p.jump(steps);
    for (auto &d : after) if (p.text(d.first) != d.second) printf("redo differs in %s\n", d.first.c_str()), bad++;
    printf("%s: %d commands (%d steps), %d problems\n", bad ? "FAIL" : "ok", done, steps, bad);
    return bad ? 1 : 0;
}

static void unit_view(UiView &v, int W, int H, bool wide, float ch) {
    (void)ch;
    ui_view_from_window(W, H, wide, 0, &v);
}

CliResult cli_run(int argc, char **argv) {
    CliResult r;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--open") && i + 1 < argc) r.open = argv[++i];
        else if (!strcmp(argv[i], "--selftest") && i + 1 < argc) {
            SDL_Init(0);
            std::string dir = find_theme_dir(argv[++i]);
            return {true, dir.empty() ? 1 : selftest(dir), ""};
        } else if (!strcmp(argv[i], "--bake-portraits") && i + 1 < argc) {
            SDL_Init(0);
            std::string dir = find_theme_dir(argv[++i]);
            return {true, dir.empty() ? (printf("error: no theme '%s'\n", argv[i]), 1) : portraits_bake_dir(dir), ""};
        } else if (!strcmp(argv[i], "--check") && i + 1 < argc) {
            SDL_Init(0);
            Sim sim;
            load_manifest(sim);
            std::string dir = find_theme_dir(argv[++i]);
            UiProvider p = sim.provider();
            UiErrors e;
            UiTheme *t = dir.empty() ? nullptr : ui_theme_load(dir.c_str(), &p, &e);
            if (dir.empty()) { printf("error: no theme '%s'\n", argv[i]); return {true, 1, ""}; }
            for (int k = 0; k < e.n; k++) printf("%s%s\n", e.item[k].warning ? "warning: " : "error: ", e.item[k].text);
            if (t) printf("ok: theme '%s', %d screens, %d warnings\n", ui_theme_id(t), ui_screen_count(t), e.warnings), ui_theme_free(t);
            return {true, e.errors, ""};
        } else if (!strcmp(argv[i], "--render") && i + 4 < argc) {
            SDL_Init(0);
            Sim sim;
            load_manifest(sim);
            std::string dir = find_theme_dir(argv[i + 1]);
            const char *screen = argv[i + 2], *scen = argv[i + 3], *out = argv[i + 4];
            int W = 1280, H = 960;
            bool wide = false;
            for (int k = i + 5; k < argc; k++) {
                if (!strcmp(argv[k], "16:9")) wide = true, H = 720;
                else sscanf(argv[k], "%dx%d", &W, &H);
            }
            if (wide && W == 1280 && H == 960) H = 720;
            if (strcmp(scen, "-")) {
                size_t n = 0;
                void *d = SDL_LoadFile(scen, &n);
                JV j;
                std::string e;
                if (d && jv_parse(std::string((const char *)d, n), j, e) && j.get("values")) sim.fromJson(*j.get("values"));
                SDL_free(d);
            }
            UiProvider p = sim.provider();
            UiErrors er;
            UiTheme *t = dir.empty() ? nullptr : ui_theme_load(dir.c_str(), &p, &er);
            if (!t) { for (int k = 0; k < er.n; k++) printf("error: %s\n", er.item[k].text); return {true, 1, ""}; }
            int s = ui_screen_find(t, screen);
            if (s < 0) { printf("error: no screen '%s'\n", screen); return {true, 1, ""}; }
            for (int k = 0; k < ui_screen_count(t); k++) if (k == s || shown_with(screen, ui_screen_name(t, k))) ui_screen_show(t, k, 1);
            UiDrawList dl;
            ui_drawlist_init(&dl, 1 << 18, 1024);
            UiView v;
            unit_view(v, W, H, wide, 240);
            for (int f = 0; f < 4; f++) ui_frame(t, &v, 0.25f, &dl); /* the show animation done */
            std::vector<uint8_t> px((size_t)W * H * 4, 0);
            for (size_t k = 3; k < px.size(); k += 4) px[k] = 255;
            ui_rasterize(&dl, px.data(), W, H);
            bool ok = stbi_write_png(out, W, H, 4, px.data(), W * 4) != 0;
            printf(ok ? "wrote %s\n" : "cannot write %s\n", out);
            ui_drawlist_free(&dl);
            ui_theme_free(t);
            return {true, ok ? 0 : 1, ""};
        }
    }
    return r;
}
