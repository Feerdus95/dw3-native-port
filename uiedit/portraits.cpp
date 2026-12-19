/* The battle portraits of a theme that has a portraits.json: one cell per nameId in portraits/portraits0-3.uit, composed from a picture in
   local/sprites/. The window frames each one by hand; the JSON is one of the project's documents (undo, Ctrl+S), the pages are made from it. */
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>
#include "app.h"
#include "uit.h"
extern "C" {
#include "../platform/stb/stb_image.h"
}

bool g_portraits;
static const char *FILE_REL = "portraits.json";
/* the cell in texels, the units of a texel, the frame's cut corners in units; as the screen's sprite0..3 */
enum { UNIT = 4, UW = 32, UH = 38, CUT = 8, CW = UW * UNIT, CH = UH * UNIT, PAGE_W = CW * 8, PAGE_H = CH * 8, PAGES = 4 };

struct Image {
    int w = 0, h = 0;
    std::vector<unsigned char> px; /* RGBA, straight alpha */
};
struct Frame {
    int rx = 0, ry = 0, rw = 0, rh = 0; /* the region of the picture used */
    float x = 0, y = 0, zoom = 1;       /* its place in the cell, texels */
    bool flip = false;
};

static std::map<std::string, Image> s_sources;
static std::string s_dir; /* the theme the caches are of */

/* a flat opaque background goes, from the borders in */
static void key_out(Image &m) {
    if (m.px.empty() || !m.px[3]) return;
    unsigned char bg[3] = {m.px[0], m.px[1], m.px[2]};
    std::vector<int> todo;
    auto test = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= m.w || y >= m.h) return;
        unsigned char *p = &m.px[(size_t)(y * m.w + x) * 4];
        if (!p[3] || abs(p[0] - bg[0]) + abs(p[1] - bg[1]) + abs(p[2] - bg[2]) >= 12) return;
        p[3] = 0;
        todo.push_back(y * m.w + x);
    };
    for (int x = 0; x < m.w; x++) test(x, 0), test(x, m.h - 1);
    for (int y = 0; y < m.h; y++) test(0, y), test(m.w - 1, y);
    while (!todo.empty()) {
        int i = todo.back(), x = i % m.w, y = i / m.w;
        todo.pop_back();
        test(x - 1, y), test(x + 1, y), test(x, y - 1), test(x, y + 1);
    }
}

static Image *source(const std::string &dir, const std::string &name) {
    if (name.empty()) return nullptr;
    std::string path = dir + "/local/sprites/" + name;
    auto it = s_sources.find(path);
    if (it == s_sources.end()) {
        Image m;
        int n;
        unsigned char *px = stbi_load(path.c_str(), &m.w, &m.h, &n, 4);
        if (px) m.px.assign(px, px + (size_t)m.w * m.h * 4), stbi_image_free(px), key_out(m);
        it = s_sources.emplace(path, std::move(m)).first;
    }
    return it->second.px.empty() ? nullptr : &it->second;
}

static Frame read_frame(const JV &e, const Image &m) {
    Frame f;
    f.rw = m.w, f.rh = m.h;
    if (const JV *c = e.get("crop")) {
        if (c->a.size() == 4) {
            f.rx = std::max(0, std::min(m.w - 1, (int)c->a[0].n)), f.ry = std::max(0, std::min(m.h - 1, (int)c->a[1].n));
            f.rw = std::max(1, std::min(m.w - f.rx, (int)c->a[2].n)), f.rh = std::max(1, std::min(m.h - f.ry, (int)c->a[3].n));
        }
    }
    f.x = (float)e.num("x"), f.y = (float)e.num("y"), f.zoom = (float)std::max(0.05, e.num("zoom", 1));
    f.flip = e.get("flip") && e.get("flip")->b;
    return f;
}

static bool cut(int x, int y) {
    int ux = x / UNIT, uy = y / UNIT;
    return std::min(ux, UW - 1 - ux) + std::min(uy, UH - 1 - uy) < CUT;
}

/* each texel the mean of 4x4 samples of the picture: whole pixels when enlarged, smooth when reduced */
static std::vector<unsigned char> compose(const Image &m, const Frame &f) {
    std::vector<unsigned char> out((size_t)CW * CH * 4, 0);
    for (int y = 0; y < CH; y++) {
        for (int x = 0; x < CW; x++) {
            if (cut(x, y)) continue;
            unsigned sum[4] = {0, 0, 0, 0};
            for (int j = 0; j < 4; j++) {
                for (int i = 0; i < 4; i++) {
                    float sx = (x + (i + 0.5f) / 4 - f.x) / f.zoom, sy = (y + (j + 0.5f) / 4 - f.y) / f.zoom;
                    if (sx < 0 || sy < 0 || sx >= f.rw || sy >= f.rh) continue;
                    int px = (int)sx;
                    if (f.flip) px = f.rw - 1 - px;
                    const unsigned char *p = &m.px[(size_t)((f.ry + (int)sy) * m.w + f.rx + px) * 4];
                    for (int c = 0; c < 3; c++) sum[c] += p[c] * p[3];
                    sum[3] += p[3];
                }
            }
            unsigned char *d = &out[(size_t)(y * CW + x) * 4];
            if (!sum[3]) continue;
            for (int c = 0; c < 3; c++) d[c] = (unsigned char)(sum[c] / sum[3]);
            d[3] = (unsigned char)(sum[3] / 16);
        }
    }
    return out;
}

/* the picture's upper part, filling the portrait, centred on what is up there (the head, as a rule) */
static Frame fit(const Image &m, Frame f) {
    int x0 = f.rw, y0 = f.rh, x1 = 0, y1 = 0;
    auto solid = [&](int x, int y) { return m.px[(size_t)((f.ry + y) * m.w + f.rx + (f.flip ? f.rw - 1 - x : x)) * 4 + 3] >= 128; };
    for (int y = 0; y < f.rh; y++)
        for (int x = 0; x < f.rw; x++)
            if (solid(x, y)) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x + 1), y1 = std::max(y1, y + 1);
    if (x1 <= x0) return f.zoom = 1, f.x = 0, f.y = 0, f;
    int w = x1 - x0, h = y1 - y0;
    f.zoom = CW / std::max(h * 0.62f * CW / CH, w * 0.65f);
    double sum = 0;
    int n = 0;
    for (int y = y0; y < y0 + std::max(1, (int)(h * 0.4f)); y++)
        for (int x = x0; x < x1; x++)
            if (solid(x, y)) sum += x - x0, n++;
    float middle = (float)(n ? sum / n : w / 2.0) * f.zoom, sw = w * f.zoom, sh = h * f.zoom;
    float x = sw <= CW ? (CW - sw) / 2 : -std::min(std::max(middle - CW / 2, 0.0f), sw - CW);
    float y = sh <= CH - 4 ? (CH - sh) / 2 : 4;
    f.x = std::round(x - x0 * f.zoom), f.y = std::round(y - y0 * f.zoom);
    return f;
}

/* ---- the pages ---- */
struct Cell {
    std::string key; /* the entry it was composed from */
};
static std::array<Image, PAGES> s_pages;
static std::map<int, Cell> s_cells;

static std::string page_path(const std::string &dir, int i) { return dir + "/portraits/portraits" + std::to_string(i) + ".uit"; }

static std::string read_file(const std::string &path) {
    size_t n = 0;
    void *d = SDL_LoadFile(path.c_str(), &n);
    std::string out = d ? std::string((const char *)d, n) : "";
    SDL_free(d);
    return out;
}

static void load_pages(const std::string &dir) {
    s_dir = dir, s_cells.clear(), s_sources.clear();
    for (int i = 0; i < PAGES; i++) {
        Image &m = s_pages[(size_t)i];
        if (!uit_decode(read_file(page_path(dir, i)), PAGE_W, PAGE_H, m.px)) m.px.assign((size_t)PAGE_W * PAGE_H * 4, 0);
        m.w = PAGE_W, m.h = PAGE_H;
    }
}

/* writes the pages the document changes; true: some were. A picture that isn't there leaves its cell as it was */
static bool bake(const std::string &dir, const JV &doc) {
    SDL_PathInfo pi;
    const JV *list = doc.get("portraits");
    if (!list || !SDL_GetPathInfo((dir + "/local/sprites").c_str(), &pi)) return false;
    if (s_dir != dir) load_pages(dir);
    bool dirty[PAGES] = {};
    for (auto &e : list->o) {
        int id = atoi(e.first.c_str());
        if (id <= 0 || id >= PAGES * 64) continue;
        std::string key = jv_dump(e.second);
        if (s_cells[id].key == key) continue;
        std::string src = e.second.str("src");
        Image *m = source(dir, src);
        if (!src.empty() && !m) continue;
        s_cells[id].key = key;
        std::vector<unsigned char> px = m ? compose(*m, read_frame(e.second, *m)) : std::vector<unsigned char>((size_t)CW * CH * 4, 0);
        int page = id / 64, left = id % 8 * CW, top = id % 64 / 8 * CH;
        for (int y = 0; y < CH; y++) {
            unsigned char *d = &s_pages[(size_t)page].px[(size_t)((top + y) * PAGE_W + left) * 4], *s = &px[(size_t)y * CW * 4];
            if (memcmp(d, s, CW * 4)) memcpy(d, s, CW * 4), dirty[page] = true;
        }
    }
    bool any = false;
    for (int i = 0; i < PAGES; i++) {
        if (!dirty[i]) continue;
        SDL_CreateDirectory((dir + "/portraits").c_str());
        std::string p = page_path(dir, i), tmp = p + ".tmp", page = uit_encode(s_pages[(size_t)i].px.data(), PAGE_W, PAGE_H);
        if (page == read_file(p)) continue; /* composed again (a theme just opened), the same */
        if (SDL_SaveFile(tmp.c_str(), page.data(), page.size())) any = SDL_RenamePath(tmp.c_str(), p.c_str()) || any;
    }
    return any;
}

int portraits_bake_dir(const std::string &dir) {
    size_t n = 0;
    void *d = SDL_LoadFile((dir + "/" + FILE_REL).c_str(), &n);
    JV doc;
    std::string err;
    if (!d || !jv_parse(std::string((const char *)d, n), doc, err)) return printf("error: %s/%s: %s\n", dir.c_str(), FILE_REL, d ? err.c_str() : "not there"), SDL_free(d), 1;
    SDL_free(d);
    printf("%s\n", bake(dir, doc) ? "pages written" : "nothing to write");
    return 0;
}

void portraits_tick() {
    static int seen = -1;
    static std::string dir;
    if (!g.open || !g.proj.docs.count(FILE_REL) || ImGui::IsMouseDown(0)) return;
    if (seen == g.proj.version && dir == g.proj.dir) return;
    seen = g.proj.version, dir = g.proj.dir;
    if (bake(dir, g.proj.docs[FILE_REL])) g.proj.stale = true, thumbs_drop();
    /* saved at once, unlike the screens: the pages the game reads are already written, and quitting asks nothing */
    if (g.proj.dirty(FILE_REL)) {
        std::string path = dir + "/" + FILE_REL, tmp = path + ".tmp", text = g.proj.text(FILE_REL);
        if (SDL_SaveFile(tmp.c_str(), text.data(), text.size()) && SDL_RenamePath(tmp.c_str(), path.c_str())) g.proj.disk[FILE_REL] = text;
        else g.setStatus("cannot write portraits.json");
    }
}

/* ---- the window ---- */
static char s_picked[1024];
static SDL_AtomicInt s_has_pick;
static void SDLCALL picked(void *, const char *const *files, int) {
    if (files && files[0]) SDL_strlcpy(s_picked, files[0], sizeof s_picked), SDL_SetAtomicInt(&s_has_pick, 1);
}

static void write_frame(JV &e, const Image &m, const Frame &f) {
    e.set("x", std::round(f.x * 10) / 10.0).set("y", std::round(f.y * 10) / 10.0).set("zoom", std::round(f.zoom * 10000) / 10000.0).set("flip", f.flip);
    if (f.rx || f.ry || f.rw != m.w || f.rh != m.h) {
        JV c = JV::arr();
        c.push(f.rx), c.push(f.ry), c.push(f.rw), c.push(f.rh);
        e.set("crop", c);
    } else {
        e.erase("crop");
    }
}

/* the entry's keys that make its picture, onto it and, if asked, onto those of the same name */
static void apply(const std::string &id, const JV &from, bool all, bool merge) {
    g.proj.edit("Portrait " + id, FILE_REL, [&](JV &doc) {
        JV *list = doc.get("portraits");
        if (!list) return;
        std::string name = list->get(id) ? list->get(id)->str("name") : "";
        for (auto &e : list->o) {
            if (e.first != id && !(all && !name.empty() && e.second.str("name") == name)) continue;
            for (const char *k : {"src", "x", "y", "zoom", "flip", "crop"}) {
                if (const JV *v = from.get(k)) e.second.set(k, *v);
                else e.second.erase(k);
            }
        }
    }, merge);
}

static void select_id(const std::string &id) {
    g.sim.num["player.species"] = g.sim.num["enemy.species"] = atoi(id.c_str());
    g.proj.stale = true;
}

/* the picture copied into local/sprites (another one's name kept apart); "" if it can't be read */
static std::string import(const std::string &path) {
    std::string name = path.substr(path.find_last_of("/\\") + 1), dir = g.proj.dir + "/local/sprites";
    SDL_CreateDirectory((g.proj.dir + "/local").c_str());
    SDL_CreateDirectory(dir.c_str());
    size_t n = 0;
    void *d = SDL_LoadFile(path.c_str(), &n);
    if (!d) return "";
    for (int i = 2;; i++) {
        size_t have = 0;
        void *old = SDL_LoadFile((dir + "/" + name).c_str(), &have);
        bool free_name = !old || (have == n && !memcmp(old, d, n));
        SDL_free(old);
        if (free_name) break;
        size_t dot = name.rfind('.');
        name = name.substr(0, dot) + "_" + std::to_string(i) + name.substr(dot);
    }
    bool ok = SDL_SaveFile((dir + "/" + name).c_str(), d, n);
    SDL_free(d);
    s_sources.erase(dir + "/" + name);
    return ok && source(g.proj.dir, name) ? name : "";
}

void portraits_panel() {
    if (!g_portraits || !g.open) return;
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize({vp->WorkSize.x * 0.5f, vp->WorkSize.y * 0.82f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos({vp->WorkPos.x + 12, vp->WorkPos.y + 12}, ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Battle portraits", &g_portraits)) { ImGui::End(); return; }
    JV *list = g.proj.docs.count(FILE_REL) ? g.proj.docs[FILE_REL].get("portraits") : nullptr;
    if (!list || list->o.empty()) {
        ImGui::TextWrapped("This theme has no portraits.json. Make it with:\n    python native/tools/ui_portraits.py \"path/to/NDS Sprites\"\nthen reopen the theme.");
        ImGui::End();
        return;
    }
    static std::string sel, theme, revert_id;
    static JV revert;
    static bool all = true, only_missing, cutting, follow;
    static char filter[40];
    if (theme != g.proj.dir) theme = g.proj.dir, sel.clear(), s_dir.clear(), cutting = false;
    if (!list->get(sel)) sel = list->o[0].first, select_id(sel);

    std::vector<std::string> shown;
    for (auto &e : list->o) {
        std::string label = e.first + " " + e.second.str("name");
        if (only_missing && !e.second.str("src").empty()) continue;
        if (filter[0] && !SDL_strcasestr(label.c_str(), filter)) continue;
        shown.push_back(e.first);
    }
    auto step = [&](int d) {
        if (shown.empty()) return;
        auto it = std::find(shown.begin(), shown.end(), sel);
        int n = (int)shown.size(), i = it == shown.end() ? 0 : ((int)(it - shown.begin()) + d + n) % n;
        sel = shown[(size_t)i], select_id(sel), follow = true, cutting = false;
    };
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_PageUp)) step(-1);
        if (ImGui::IsKeyPressed(ImGuiKey_PageDown)) step(1);
    }

    ImGui::BeginChild("##list", {ImGui::GetFontSize() * 14, 0}, ImGuiChildFlags_Borders);
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##f", "search", filter, sizeof filter);
    ImGui::Checkbox("Only without picture", &only_missing);
    for (auto &id : shown) {
        JV &e = *list->get(id);
        std::string label = id + "  " + e.str("name") + (e.str("src").empty() ? "  (none)" : "") + "##" + id;
        if (ImGui::Selectable(label.c_str(), id == sel)) sel = id, select_id(sel), cutting = false;
        if (follow && id == sel) ImGui::SetScrollHereY(), follow = false;
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##edit", {0, 0});

    JV entry = *list->get(sel); /* a copy: an edit below replaces the document's */
    if (revert_id != g.proj.dir + sel) revert_id = g.proj.dir + sel, revert = entry;
    Image *m = source(g.proj.dir, entry.str("src"));

    if (ImGui::Button("< Previous")) step(-1);
    ImGui::SameLine();
    if (ImGui::Button("Next >")) step(1);
    ImGui::SameLine();
    ImGui::Text("%s  %s", sel.c_str(), entry.str("name").c_str());
    ImGui::TextDisabled("%s", entry.str("src").empty() ? "no picture" : entry.str("src").c_str());
    ImGui::Checkbox("Change every entry with this name", &all);

    if (ImGui::Button("Choose picture...")) {
        static const SDL_DialogFileFilter F[] = {{"PNG images", "png"}};
        static std::string from;
        size_t n = 0;
        void *d = SDL_LoadFile((g.proj.dir + "/local/source.txt").c_str(), &n);
        from = d ? std::string((const char *)d, n) : "";
        SDL_free(d);
        SDL_ShowOpenFileDialog(picked, nullptr, nullptr, F, 1, from.empty() ? nullptr : from.c_str(), false);
    }
    if (SDL_GetAtomicInt(&s_has_pick) && SDL_SetAtomicInt(&s_has_pick, 0)) {
        std::string name = import(s_picked);
        if (Image *nm = name.empty() ? nullptr : source(g.proj.dir, name)) {
            Frame f;
            f.rw = nm->w, f.rh = nm->h;
            JV e = entry;
            e.set("src", name);
            write_frame(e, *nm, fit(*nm, f));
            apply(sel, e, all, false);
            /* a sheet with many frames: straight to cutting */
            cutting = nm->w > 200 || nm->h > 200;
        } else {
            g.setStatus("that picture could not be read");
        }
        ImGui::EndChild();
        ImGui::End();
        return;
    }
    ImGui::SameLine();
    if (ImGui::Button("Revert")) apply(sel, revert, all, false);
    tip("Back to how it was when you selected it");
    ImGui::SameLine();
    if (ImGui::Button("No portrait")) {
        JV e = entry;
        e.set("src", "");
        apply(sel, e, all, false);
    }

    if (!m) {
        if (!entry.str("src").empty()) ImGui::TextWrapped("local/sprites/%s isn't there: run tools/ui_portraits.py or choose a picture.", entry.str("src").c_str());
        ImGui::EndChild();
        ImGui::End();
        return;
    }
    Frame f = read_frame(entry, *m);
    bool changed = false, dragging = false;
    if (ImGui::Button("Auto fit")) f = fit(*m, f), changed = true;
    ImGui::SameLine();
    if (ImGui::Button(cutting ? "Back to framing" : "Cut region...")) cutting = !cutting;
    tip("Drag a rectangle on the picture: only that part is used");
    ImGui::SameLine();
    if (ImGui::Button("Whole picture")) f.rx = f.ry = 0, f.rw = m->w, f.rh = m->h, f = fit(*m, f), changed = true;
    ImGui::SameLine();
    changed |= ImGui::Checkbox("Mirror", &f.flip);
    float w = ImGui::GetFontSize() * 7;
    ImGui::SetNextItemWidth(w), dragging |= ImGui::DragFloat("zoom", &f.zoom, 0.01f, 0.05f, 20, "%.2f"), ImGui::SameLine();
    ImGui::SetNextItemWidth(w), dragging |= ImGui::DragFloat("x", &f.x, 1), ImGui::SameLine();
    ImGui::SetNextItemWidth(w), dragging |= ImGui::DragFloat("y", &f.y, 1);

    static unsigned tex;
    static std::string tex_key;
    ImVec2 room = ImGui::GetContentRegionAvail();
    room.y -= ImGui::GetTextLineHeightWithSpacing();
    ImDrawList *dl = ImGui::GetWindowDrawList();
    ImVec2 at = ImGui::GetCursorScreenPos();
    if (cutting) {
        float k = std::max(0.05f, std::min(room.x / m->w, room.y / m->h));
        std::string key = "src:" + g.proj.dir + entry.str("src");
        if (tex_key != key) tex = tex_update(tex, m->px.data(), m->w, m->h), tex_key = key;
        ImGui::InvisibleButton("##cut", {std::max(1.0f, m->w * k), std::max(1.0f, m->h * k)});
        dl->AddRectFilled(at, {at.x + m->w * k, at.y + m->h * k}, IM_COL32(40, 42, 90, 255));
        dl->AddImage((ImTextureID)(intptr_t)tex, at, {at.x + m->w * k, at.y + m->h * k});
        static ImVec2 from;
        auto pixel = [&]() {
            ImVec2 p = ImGui::GetIO().MousePos;
            return ImVec2{std::max(0.0f, std::min((float)m->w, (p.x - at.x) / k)), std::max(0.0f, std::min((float)m->h, (p.y - at.y) / k))};
        };
        if (ImGui::IsItemActivated()) from = pixel();
        ImVec2 a{(float)f.rx, (float)f.ry}, b{(float)(f.rx + f.rw), (float)(f.ry + f.rh)};
        if (ImGui::IsItemActive() || ImGui::IsItemDeactivated()) {
            ImVec2 to = pixel();
            a = {std::floor(std::min(from.x, to.x)), std::floor(std::min(from.y, to.y))}, b = {std::ceil(std::max(from.x, to.x)), std::ceil(std::max(from.y, to.y))};
        }
        dl->AddRect({at.x + a.x * k, at.y + a.y * k}, {at.x + b.x * k, at.y + b.y * k}, IM_COL32(255, 220, 0, 255), 0, 0, 2);
        if (ImGui::IsItemDeactivated() && b.x - a.x >= 4 && b.y - a.y >= 4) {
            f.rx = (int)a.x, f.ry = (int)a.y, f.rw = (int)(b.x - a.x), f.rh = (int)(b.y - a.y);
            f = fit(*m, f), changed = true, cutting = false;
        }
        ImGui::TextDisabled("drag a rectangle around the Digimon");
    } else {
        /* the frame's art is 40x46 units, the sprite at 3,3 in it */
        float u = std::max(1.0f, std::floor(std::min(room.x / 40, room.y / 46)));
        float k = u / UNIT; /* screen pixels per texel */
        ImVec2 cell{at.x + 3 * u, at.y + 3 * u};
        ImGui::InvisibleButton("##frame", {40 * u, 46 * u});
        int fw = 0, fh = 0;
        unsigned art = thumb(g.proj.dir + "/frames/player_portrait.png", &fw, &fh);
        if (art) dl->AddImage((ImTextureID)(intptr_t)art, at, {at.x + 40 * u, at.y + 46 * u});
        if (ImGui::IsItemActive()) {
            ImVec2 d = ImGui::GetIO().MouseDelta;
            if (d.x || d.y) f.x += d.x / k, f.y += d.y / k, dragging = true;
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
            float wheel = ImGui::GetIO().MouseWheel;
            if (wheel) { /* around the cursor */
                float z = std::max(0.05f, std::min(20.0f, f.zoom * std::pow(1.08f, wheel)));
                ImVec2 p = ImGui::GetIO().MousePos;
                float cx = (p.x - cell.x) / k, cy = (p.y - cell.y) / k;
                f.x = cx - (cx - f.x) * z / f.zoom, f.y = cy - (cy - f.y) * z / f.zoom, f.zoom = z, dragging = true;
            }
        }
        JV now = entry;
        write_frame(now, *m, f);
        std::string key = "cell:" + g.proj.dir + jv_dump(now);
        if (tex_key != key) {
            std::vector<unsigned char> px = compose(*m, f);
            tex = tex_update(tex, px.data(), CW, CH), tex_key = key;
        }
        dl->AddImage((ImTextureID)(intptr_t)tex, cell, {cell.x + UW * u, cell.y + UH * u});
        ImGui::TextDisabled("drag: move   wheel: zoom   PgUp/PgDn: change Digimon   (saved at once; Ctrl+Z undoes)");
    }
    if (changed || dragging) {
        JV e = entry;
        write_frame(e, *m, f);
        if (!(e == entry)) apply(sel, e, all, dragging);
    }
    ImGui::EndChild();
    ImGui::End();
}
