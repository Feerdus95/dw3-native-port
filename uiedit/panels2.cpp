/* Assets, components and tokens */
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <set>
extern "C" {
#include "../platform/stb/stb_image.h"
}
#include "app.h"

/* the files of the theme that are not JSON documents, relative to its folder */
static void scan(const std::string &sub, std::vector<std::string> &out) {
    int n = 0;
    char **l = SDL_GlobDirectory((g.proj.dir + "/" + sub).c_str(), nullptr, SDL_GLOB_CASEINSENSITIVE, &n);
    for (int i = 0; l && i < n; i++) {
        std::string f = l[i];
        std::string e = f.size() > 4 ? f.substr(f.size() - 4) : "";
        for (auto &c : e) c = (char)tolower((unsigned char)c);
        if (e == ".png" || e == ".ttf" || e == ".otf" || e == ".svg") out.push_back(sub.empty() ? f : sub + "/" + f);
    }
    SDL_free(l);
}

static void uses_of(const std::string &path, std::vector<std::string> &where) {
    for (auto &d : g.proj.docs) {
        const std::string &t = g.proj.text(d.first);
        if (t.find("\"" + path + "\"") != std::string::npos) where.push_back(d.first);
    }
}

static std::string pending_import;
static void SDLCALL file_chosen(void *, const char *const *list, int) {
    if (list && list[0]) pending_import = list[0];
}

static bool copy_file(const std::string &from, const std::string &to) {
    size_t n = 0;
    void *d = SDL_LoadFile(from.c_str(), &n);
    if (!d) return false;
    size_t sl = to.rfind('/');
    if (sl != std::string::npos) SDL_CreateDirectory(to.substr(0, sl).c_str());
    bool ok = SDL_SaveFile(to.c_str(), d, n);
    SDL_free(d);
    return ok;
}

/* a font's coverage of the languages' characters (stb_truetype, as the runtime) */
extern "C" {
#include "../platform/stb/stb_truetype.h"
}
static std::string coverage(const std::string &path) {
    size_t n = 0;
    void *d = SDL_LoadFile(path.c_str(), &n);
    if (!d) return "unreadable";
    stbtt_fontinfo f;
    if (!stbtt_InitFont(&f, (const unsigned char *)d, stbtt_GetFontOffsetForIndex((const unsigned char *)d, 0))) { SDL_free(d); return "not a font"; }
    struct L { const char *name; const char *chars; };
    static const L LANGS[] = {{"EN", "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-/:.,!?"},
                              {"ES", "\xc3\xa1\xc3\xa9\xc3\xad\xc3\xb3\xc3\xba\xc3\xb1\xc3\x91\xc2\xbf\xc2\xa1\xc3\xbc"},
                              {"FR", "\xc3\xa0\xc3\xa2\xc3\xa7\xc3\xa8\xc3\xaa\xc3\xab\xc3\xae\xc3\xaf\xc3\xb4\xc3\xb9\xc3\xbb\xc5\x93"},
                              {"DE", "\xc3\xa4\xc3\xb6\xc3\xbc\xc3\x9f\xc3\x84\xc3\x96\xc3\x9c"},
                              {"IT", "\xc3\xa0\xc3\xa8\xc3\xa9\xc3\xac\xc3\xb2\xc3\xb9"},
                              {"JA", "\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86\xe3\x82\xa2\xe3\x82\xa4\xe3\x82\xa6\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e"}};
    std::string out;
    for (auto &l : LANGS) {
        std::string miss;
        for (const char *p = l.chars; *p;) {
            unsigned cp;
            int len = (unsigned char)*p < 0x80 ? 1 : (unsigned char)*p < 0xE0 ? 2 : (unsigned char)*p < 0xF0 ? 3 : 4;
            cp = len == 1 ? (unsigned char)*p : len == 2 ? ((p[0] & 31) << 6 | (p[1] & 63)) : len == 3 ? ((p[0] & 15) << 12 | (p[1] & 63) << 6 | (p[2] & 63)) : 0;
            if (!stbtt_FindGlyphIndex(&f, (int)cp)) miss += std::string(p, (size_t)len);
            p += len;
        }
        out += std::string(l.name) + (miss.empty() ? " ok  " : " missing " + miss + "  ");
    }
    SDL_free(d);
    return out;
}

void assets_panel() {
    if (!panel_begin("Assets")) return;
    if (!g.open) { panel_end(); return; }
    if (ImGui::Button("Import PNG / SVG / TTF...")) {
        static const SDL_DialogFileFilter F[] = {{"Images and fonts", "png;svg;ttf;otf"}};
        SDL_ShowOpenFileDialog(file_chosen, nullptr, nullptr, F, 1, nullptr, false);
    }
    if (!pending_import.empty()) {
        std::string src = pending_import;
        pending_import.clear();
        size_t sl = src.find_last_of("/\\");
        std::string name = sl == std::string::npos ? src : src.substr(sl + 1);
        std::string ext = name.size() > 4 ? name.substr(name.size() - 4) : "";
        for (auto &c : ext) c = (char)tolower((unsigned char)c);
        std::string sub = ext == ".ttf" || ext == ".otf" ? "fonts/" : ext == ".svg" ? "assets/src/" : "images/";
        if (copy_file(src, g.proj.dir + "/" + sub + name)) g.setStatus("imported " + sub + name + (ext == ".svg" ? " (SVG kept as source; rasterise it to a PNG to use it)" : ""));
        else g.setStatus("cannot copy " + src);
    }
    std::vector<std::string> files;
    for (const char *s : {"images", "assets", "fonts", ""}) scan(s, files);
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    static std::string renaming;
    static char nn[200];
    ImGui::TextDisabled("%d files", (int)files.size());
    for (auto &f : files) {
        std::vector<std::string> use;
        uses_of(f, use);
        if (g.proj.docs["theme.json"].get("fonts")) for (auto &p : g.proj.docs["theme.json"].get("fonts")->o) if (p.second.s == f) use.push_back("theme.json");
        std::string ext = f.size() > 4 ? f.substr(f.size() - 4) : "";
        bool img = ext == ".png" || ext == ".PNG";
        ImGui::PushID(f.c_str());
        int w = 0, h = 0;
        if (img) {
            unsigned t = thumb(g.proj.dir + "/" + f, &w, &h);
            if (t) ImGui::Image((ImTextureID)(intptr_t)t, {32.f * std::min(2.f, (float)w / std::max(1, h)), 32});
            else ImGui::Dummy({32, 32});
            ImGui::SameLine();
        }
        ImGui::BeginGroup();
        bool sel = ImGui::Selectable(f.c_str());
        if (img && ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("ASSET", f.c_str(), f.size() + 1);
            ImGui::TextUnformatted(f.c_str());
            ImGui::EndDragDropSource();
        }
        ImGui::TextDisabled("%s  used %d", img ? (std::to_string(w) + "x" + std::to_string(h)).c_str() : ext.c_str(), (int)use.size());
        ImGui::EndGroup();
        if (sel && img && g.sel.size() == 1) { /* click: set the selected image's src */
            g.proj.begin("Set image");
            g.proj.doc(g.sel[0].file);
            if (JV *e = find_el(g.proj, g.sel[0])) if (e->str("type") == "image" || e->str("type") == "nine") e->set("src", f);
            g.proj.end();
        }
        if (ImGui::BeginPopupContextItem("##ctx")) {
            if (ImGui::MenuItem("Rename...")) renaming = f, snprintf(nn, sizeof nn, "%s", f.c_str());
            if (ImGui::MenuItem("Replace file...")) { /* the next import with this name overwrites it keeping references */ }
            if (ImGui::MenuItem("Where is it used")) {
                std::string m;
                for (auto &u : use) m += u + " ";
                g.setStatus(f + ": " + (m.empty() ? "unused" : m));
            }
            ImGui::EndPopup();
        }
        if (!ext.compare(".ttf") || !ext.compare(".otf")) ImGui::TextWrapped("%s", coverage(g.proj.dir + "/" + f).c_str());
        ImGui::PopID();
    }
    if (!renaming.empty()) {
        ImGui::OpenPopup("Rename asset");
    }
    if (ImGui::BeginPopupModal("Rename asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::InputText("##n", nn, sizeof nn);
        if (ImGui::Button("Rename") && nn[0] && renaming != nn) {
            /* the file moves and every document that names it is updated */
            if (copy_file(g.proj.dir + "/" + renaming, g.proj.dir + "/" + nn)) {
                SDL_RemovePath((g.proj.dir + "/" + renaming).c_str());
                g.proj.begin("Rename asset " + renaming);
                for (auto &d : std::vector<std::string>([&] { std::vector<std::string> v; for (auto &x : g.proj.docs) v.push_back(x.first); return v; }())) {
                    std::string t = g.proj.text(d);
                    std::string from = "\"" + renaming + "\"", to = "\"" + std::string(nn) + "\"";
                    if (t.find(from) == std::string::npos) continue;
                    for (size_t at = 0; (at = t.find(from, at)) != std::string::npos; at += to.size()) t.replace(at, from.size(), to);
                    JV j;
                    std::string e;
                    if (jv_parse(t, j, e)) *g.proj.doc(d) = j;
                }
                g.proj.end();
                thumbs_drop();
            }
            renaming.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) renaming.clear(), ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    /* slicing a sheet into the selected image's frames */
    if (g.sel.size() == 1) {
        JV *e = find_el(g.proj, g.sel[0]);
        if (e && e->str("type") == "image" && !e->str("src").empty()) {
            ImGui::Separator();
            ImGui::Text("Slice %s into frames", e->str("src").c_str());
            static int cols = 4, rows = 1;
            ImGui::SetNextItemWidth(60), ImGui::InputInt("cols", &cols), ImGui::SameLine(), ImGui::SetNextItemWidth(60), ImGui::InputInt("rows", &rows);
            if (ImGui::Button("Slice by grid") && cols > 0 && rows > 0) {
                int w, h;
                if (thumb(g.proj.dir + "/" + e->str("src"), &w, &h)) {
                    g.proj.begin("Slice frames");
                    g.proj.doc(g.sel[0].file);
                    if (JV *t = find_el(g.proj, g.sel[0])) {
                        JV fr = JV::arr();
                        for (int r = 0; r < rows; r++) for (int c = 0; c < cols; c++) {
                            JV f = JV::arr();
                            f.push(c * (w / cols)), f.push(r * (h / rows)), f.push(w / cols), f.push(h / rows);
                            fr.push(f);
                        }
                        t->set("frames", fr);
                    }
                    g.proj.end();
                }
            }
        }
    }
    panel_end();
}

/* ---- components ---- */
void components_panel() {
    if (!panel_begin("Components")) return;
    if (!g.open) { panel_end(); return; }
    if (ImGui::Button("Make component from selection") && !g.sel.empty() && g.sel[0].file == g.screen) {
        static int n = 1;
        std::string name = "component" + std::to_string(n++);
        while (component_doc(g.proj, name)) name = "component" + std::to_string(n++);
        JV comp = JV::obj();
        comp.set("component", name);
        JV els = JV::arr();
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        std::vector<JV> picked;
        for (auto &s : g.sel) if (JV *e = find_el(g.proj, s)) {
            picked.push_back(*e);
            x0 = std::min<float>(x0, (float)e->num("x")), y0 = std::min<float>(y0, (float)e->num("y"));
            x1 = std::max<float>(x1, (float)(e->num("x") + e->num("w"))), y1 = std::max<float>(y1, (float)(e->num("y") + e->num("h")));
        }
        for (auto &e : picked) {
            e.set("x", e.num("x") - x0).set("y", e.num("y") - y0);
            els.push(e);
        }
        JV sz = JV::arr();
        sz.push(x1 - x0), sz.push(y1 - y0);
        comp.set("size", sz).set("elements", els);
        g.proj.begin("Make component " + name);
        g.proj.add("components/" + name + ".json", comp);
        JV use = make_element("use", name, g.proj);
        use.set("component", name).set("x", x0).set("y", y0);
        Sel first = g.sel[0], made;
        std::vector<Sel> del = g.sel;
        std::sort(del.begin(), del.end(), [](const Sel &a, const Sel &b) { return a.ids > b.ids; });
        for (auto &s : del) remove_element(g.proj, s);
        Sel parent = first;
        parent.ids.pop_back();
        g.proj.doc(parent.file);
        add_element(g.proj, parent, -1, use, &made);
        g.proj.end();
        g.select(made);
    }
    for (auto &f : g.proj.list("components")) {
        std::string rel = "components/" + f;
        JV &d = g.proj.docs[rel];
        std::string name = d.str("component");
        int uses = 0;
        for (auto &s : g.proj.docs) {
            std::string t = g.proj.text(s.first);
            for (size_t at = 0; (at = t.find("\"component\": \"" + name + "\"", at)) != std::string::npos; at++) uses++;
        }
        ImGui::PushID(rel.c_str());
        if (ImGui::Selectable((name + "  (" + std::to_string(uses) + " uses)").c_str(), g.component == rel)) g.component = g.component == rel ? "" : rel;
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("COMPONENT", name.c_str(), name.size() + 1);
            ImGui::TextUnformatted(name.c_str());
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginPopupContextItem("##ctx")) {
            if (ImGui::MenuItem("Show an instance on the canvas")) {
                for (auto &sc : g.proj.list("screens")) {
                    if (g.proj.text("screens/" + sc).find("\"component\": \"" + name + "\"") != std::string::npos) { g.screen = "screens/" + sc; g.component.clear(); break; }
                }
            }
            if (ImGui::MenuItem("Delete", nullptr, false, uses == 0)) {
                g.proj.begin("Delete component " + name);
                g.proj.remove(rel);
                g.proj.end();
                ImGui::EndPopup();
                ImGui::PopID();
                break;
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (!g.component.empty() && g.proj.docs.count(g.component)) {
        JV &d = g.proj.docs[g.component];
        ImGui::Separator();
        ImGui::Text("Parameters of %s", d.str("component").c_str());
        JV params = d.get("params") ? *d.get("params") : JV::obj();
        bool ch = false;
        for (auto &p : params.o) {
            ImGui::PushID(p.first.c_str());
            ImGui::Text("%s", p.first.c_str());
            ImGui::SameLine(110);
            char b[200];
            snprintf(b, sizeof b, "%s", p.second.isStr() ? p.second.s.c_str() : "");
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputText("##v", b, sizeof b)) p.second = JV(std::string(b)), ch = true;
            ImGui::PopID();
        }
        static char pn[32];
        ImGui::SetNextItemWidth(100), ImGui::InputTextWithHint("##pn", "new parameter", pn, sizeof pn);
        ImGui::SameLine();
        if (ImGui::SmallButton("Add") && pn[0]) params.set(pn, ""), ch = true, pn[0] = 0;
        if (ch) {
            std::string rel = g.component;
            g.proj.begin("Edit parameters", true);
            g.proj.doc(rel)->set("params", params);
            g.proj.end();
        }
    }
    panel_end();
}

/* ---- tokens ---- */
void tokens_panel() {
    if (!panel_begin("Tokens")) return;
    if (!g.open) { panel_end(); return; }
    ImGui::TextWrapped("Named colours of the theme. Use one on any colour field with its $ button: changing it here changes it everywhere.");
    JV &doc = g.proj.docs["tokens.json"];
    JV *toks = doc.get("tokens") ? doc.get("tokens") : &doc;
    JV copy = *toks;
    bool ch = false;
    std::string rm, ren_from;
    for (auto &p : copy.o) {
        ImGui::PushID(p.first.c_str());
        if (ImGui::SmallButton("x")) rm = p.first;
        tip("Delete this token (elements using it will warn in Problems)");
        ImGui::SameLine();
        ImGui::Text("%s", p.first.c_str());
        ImGui::SameLine(ImGui::GetFontSize() * 10);
        if (p.second.isStr()) {
            std::string before = p.second.s;
            JV v = p.second;
            bool c = false;
            uint32_t dummy = 0;
            (void)dummy;
            c = token_color_edit("##t", v);
            if (c) p.second = v, ch = true;
        }
        ImGui::PopID();
    }
    static char nn[32];
    ImGui::SetNextItemWidth(120), ImGui::InputTextWithHint("##nn", "new token", nn, sizeof nn);
    ImGui::SameLine();
    if (ImGui::Button("Add") && nn[0] && !copy.get(nn)) copy.set(nn, "#ffffff"), nn[0] = 0, ch = true;
    if (!rm.empty()) copy.erase(rm), ch = true;
    if (ch) {
        g.proj.begin("Edit tokens", true);
        JV *d = g.proj.doc("tokens.json");
        if (d->get("tokens")) d->set("tokens", copy);
        else *d = copy;
        g.proj.end();
    }
    panel_end();
}
