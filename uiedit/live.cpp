/* The live link (docs/ui-hd/05 section 7), file based: the editor writes the theme to <game>/data/ui/.live/theme/, the game writes state.json
   (binding values) and frame.png (its picture) beside it. Both write through a temp file and a rename. */
#include <SDL3/SDL.h>
#include <cstring>
#include "app.h"

static std::string theme_dir() { return g.liveDir + "/theme"; }

static bool save_file(const std::string &path, const std::string &text) {
    size_t sl = path.rfind('/');
    if (sl != std::string::npos) SDL_CreateDirectory(path.substr(0, sl).c_str());
    std::string tmp = path + ".tmp";
    if (!SDL_SaveFile(tmp.c_str(), text.data(), text.size())) return false;
    return SDL_RenamePath(tmp.c_str(), path.c_str());
}

static void copy_tree(const std::string &from, const std::string &to, int depth) {
    int n = 0;
    char **l = SDL_GlobDirectory(from.c_str(), nullptr, 0, &n);
    for (int i = 0; l && i < n; i++) {
        std::string rel = l[i];
        size_t dot = rel.rfind('.');
        std::string ext = dot == std::string::npos ? "" : rel.substr(dot);
        if (ext != ".png" && ext != ".ttf" && ext != ".otf") continue;
        SDL_PathInfo pi;
        std::string dst = to + "/" + rel;
        if (SDL_GetPathInfo(dst.c_str(), &pi)) continue; /* assets are copied once; a changed one needs a new link (toggle) */
        size_t sz = 0;
        void *d = SDL_LoadFile((from + "/" + rel).c_str(), &sz);
        if (d) save_file(dst, std::string((const char *)d, sz));
        SDL_free(d);
    }
    SDL_free(l);
    (void)depth;
}

static int pushed_version = -1;
void live_push() {
    if (!g.live || !g.open || pushed_version == g.proj.version) return;
    pushed_version = g.proj.version;
    std::string dir = theme_dir();
    for (auto &d : g.proj.docs) save_file(dir + "/" + d.first, g.proj.text(d.first));
    copy_tree(g.proj.dir, dir, 0);
    JV info = JV::obj();
    info.set("theme", g.proj.id).set("version", g.proj.version);
    save_file(g.liveDir + "/editor.json", jv_dump(info));
}

void live_poll() {
    static double last;
    double now = SDL_GetTicks() / 1000.0;
    if (!g.live || now - last < 0.1) return;
    last = now;
    SDL_PathInfo pi;
    std::string st = g.liveDir + "/state.json";
    if (!SDL_GetPathInfo(st.c_str(), &pi)) { g.sim.live = false; return; }
    SDL_Time cur = 0;
    SDL_GetCurrentTime(&cur);
    double age = (double)(cur - pi.modify_time) / 1e9;
    if (age > 2) { g.sim.live = false; return; }
    size_t sz = 0;
    void *d = SDL_LoadFile(st.c_str(), &sz);
    JV j;
    std::string e;
    if (d && jv_parse(std::string((const char *)d, sz), j, e)) {
        g.sim.live = true;
        if (const JV *v = j.get("values")) {
            g.sim.fromJson(*v);
            g.proj.stale = true;
        }
        g.liveSeen = now;
        if (j.get("backend")) g.status = "game: " + j.str("backend");
    }
    SDL_free(d);
    std::string fr = g.liveDir + "/frame.png";
    if (SDL_GetPathInfo(fr.c_str(), &pi)) {
        static SDL_Time seen;
        if (pi.modify_time != seen) { seen = pi.modify_time; bg_load(fr); }
    }
}

void live_panel() {
    if (!panel_begin("Live")) return;
    if (ImGui::Checkbox("Connect to a running game (F6)", &g.live) && g.live) {
        const char *e = SDL_getenv("DW3_UI_LIVE_DIR");
        if (e) g.liveDir = e;
        SDL_CreateDirectory(g.liveDir.c_str());
        pushed_version = -1;
    }
    ImGui::TextDisabled("folder: %s", g.liveDir.c_str());
    ImGui::TextWrapped("Set ui_live = 1 in the game's native.ini. The editor writes the theme there on every change; the game writes its binding values (10 Hz) and picture.");
    if (g.live) {
        if (g.sim.live) ImGui::TextColored({.4f, 1, .5f, 1}, "connected: the game's values drive the canvas");
        else ImGui::TextColored({1, .8f, .3f, 1}, "game not connected (no fresh state.json)");
    }
    panel_end();
}
