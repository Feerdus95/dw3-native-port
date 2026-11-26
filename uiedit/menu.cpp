/* The menu bar, shortcuts, dialogs, autosave and what the editor remembers between runs */
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <vector>
#include "app.h"
#include "cli.h"

static std::string pending_open, pending_new;
static bool want_new, want_quit_check, conflict_open;
static std::string conflict_file;
static std::vector<std::string> siblings; /* themes in the folder next to the open one */
static std::string switch_to;

static std::string themes_parent() { return g.proj.dir.substr(0, g.proj.dir.find_last_of("/\\")); }

static void find_siblings() {
    int n = 0;
    char **l = SDL_GlobDirectory(themes_parent().c_str(), "*/theme.json", 0, &n);
    siblings.clear();
    for (int i = 0; l && i < n; i++) siblings.push_back(std::string(l[i]).substr(0, std::string(l[i]).find_last_of("/\\")));
    SDL_free(l);
    std::sort(siblings.begin(), siblings.end());
}

/* same screen and aspect in the other theme, to compare the two looks */
static void switch_theme(const std::string &name) {
    std::string screen = g.screen;
    int aspect = g.aspect;
    write_state();
    open_theme(themes_parent() + "/" + name);
    if (g.proj.docs.count(screen)) g.screen = screen;
    g.aspect = aspect;
}

static void SDLCALL folder_chosen(void *u, const char *const *list, int) {
    if (list && list[0]) (*(std::string *)u) = list[0];
}

static std::string data_path(const std::string &rel) { return g.exeDir + "uiedit-data/" + rel; }

void write_state() {
    SDL_CreateDirectory(data_path("").c_str());
    if (g.open) SDL_SaveFile(data_path("last.txt").c_str(), g.proj.dir.data(), g.proj.dir.size());
    if (!g.open) return;
    JV j = JV::obj();
    JV gd = JV::arr();
    for (auto &x : g.guides) {
        JV o = JV::obj();
        o.set("v", x.vertical).set("at", x.at);
        gd.push(o);
    }
    j.set("guides", gd).set("screen", g.screen).set("aspect", g.aspect);
    JV hid = JV::arr(), lk = JV::arr();
    for (auto &h : g.hidden) hid.push(h);
    for (auto &h : g.locked) lk.push(h);
    j.set("hidden", hid).set("locked", lk);
    std::string t = jv_dump(j);
    SDL_SaveFile(data_path("state-" + g.proj.id + ".json").c_str(), t.data(), t.size());
}

static void read_state() {
    size_t n = 0;
    void *d = SDL_LoadFile(data_path("state-" + g.proj.id + ".json").c_str(), &n);
    JV j;
    std::string e;
    g.guides.clear(), g.hidden.clear(), g.locked.clear();
    if (d && jv_parse(std::string((const char *)d, n), j, e)) {
        if (const JV *gd = j.get("guides")) for (auto &x : gd->a) g.guides.push_back({x.get("v") && x.get("v")->b, (float)x.num("at")});
        if (const JV *h = j.get("hidden")) for (auto &x : h->a) g.hidden.insert(x.s);
        if (const JV *h = j.get("locked")) for (auto &x : h->a) g.locked.insert(x.s);
        g.aspect = (int)j.num("aspect", 1);
        if (g.proj.docs.count(j.str("screen"))) g.screen = j.str("screen");
    }
    SDL_free(d);
}

void open_theme(const std::string &dir) {
    std::string err;
    Project fresh;
    if (!fresh.open(dir, err)) { g.setStatus(err); return; }
    g.proj.~Project();
    new (&g.proj) Project();
    if (!g.proj.open(dir, err)) { g.setStatus(err); return; }
    g.open = true, g.sel.clear(), sel_paths.clear(), g.component.clear(), g.screen.clear();
    auto s = g.proj.list("screens");
    if (!s.empty()) g.screen = "screens/" + s[0];
    read_state();
    g.setStatus("opened " + g.proj.id);
    thumbs_drop();
    find_siblings();
}

void save_all() {
    std::string err;
    if (!g.open) return;
    if (g.proj.save(err)) g.setStatus("saved " + g.proj.id);
    else g.setStatus(err);
}

void open_theme_dialog() { SDL_ShowOpenFolderDialog(folder_chosen, &pending_open, nullptr, (g.exeDir + "ui").c_str(), false); }
void new_theme_dialog() { want_new = true; }

void menu_bar() {
    if (!ImGui::BeginMainMenuBar()) return;
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New theme...", "Ctrl+N")) want_new = true;
        if (ImGui::MenuItem("Open theme folder...", "Ctrl+O")) SDL_ShowOpenFolderDialog(folder_chosen, &pending_open, nullptr, (g.exeDir + "ui").c_str(), false);
        if (ImGui::MenuItem("Save", "Ctrl+S", false, g.open)) save_all();
        if (ImGui::MenuItem("Check theme", nullptr, false, g.open)) g.setStatus(std::to_string(g.proj.errors.errors) + " errors, " + std::to_string(g.proj.errors.warnings) + " warnings (see Problems)");
        if (ImGui::MenuItem("Render previews", nullptr, false, g.open && g.proj.theme)) {
            std::string out = g.proj.dir + "/previews";
            SDL_CreateDirectory(out.c_str());
            g.setStatus("previews: run  dw3uiedit --render " + g.proj.dir + " <screen> - " + out + "/<screen>.png");
        }
        if (ImGui::MenuItem("Export as mod folder", nullptr, false, g.open)) {
            std::string dest = g.proj.dir + "-mod";
            SDL_CreateDirectory(dest.c_str());
            JV m = JV::obj();
            m.set("name", g.proj.id).set("ui", g.proj.id);
            std::string t = jv_dump(m);
            SDL_SaveFile((dest + "/mod.json").c_str(), t.data(), t.size());
            g.setStatus("mod.json written in " + dest + "; copy the theme folder into its ui/ folder");
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Quit")) { SDL_Event q; q.type = SDL_EVENT_QUIT; SDL_PushEvent(&q); }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, g.open && g.proj.cursor > 0)) g.proj.undo();
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, g.open && g.proj.cursor < (int)g.proj.steps.size())) g.proj.redo();
        ImGui::Separator();
        if (ImGui::MenuItem("Copy", "Ctrl+C")) g.copySelection();
        if (ImGui::MenuItem("Cut", "Ctrl+X")) g.copySelection(), g.deleteSelection();
        if (ImGui::MenuItem("Paste", "Ctrl+V")) g.paste();
        if (ImGui::MenuItem("Duplicate", "Ctrl+D")) g.duplicateSelection();
        if (ImGui::MenuItem("Delete", "Del")) g.deleteSelection();
        ImGui::Separator();
        if (ImGui::MenuItem("Group", "Ctrl+G")) g.groupSelection();
        if (ImGui::MenuItem("Ungroup", "Ctrl+Shift+G")) g.ungroupSelection();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Grid", nullptr, &g.grid);
        ImGui::MenuItem("Snap", nullptr, &g.snap);
        ImGui::MenuItem("Rulers", nullptr, &g.rulers);
        if (ImGui::MenuItem("Fit", "Home")) g.fit = true;
        if (ImGui::MenuItem("Clear guides")) g.guides.clear();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Help")) {
        if (ImGui::MenuItem("Quick guide", "F1")) g_help = true;
        ImGui::EndMenu();
    }
    if (g.open && g.proj.docs.count("portraits.json")) {
        ImGui::Separator();
        if (ImGui::MenuItem("Battle portraits", nullptr, g_portraits)) {
            g_portraits = !g_portraits;
            if (g_portraits && g.proj.docs.count("screens/battle_hud.json")) g.screen = "screens/battle_hud.json", g.sel.clear(), sel_paths.clear(), g.component.clear();
        }
    }
    if (g.open && siblings.size() > 1) {
        ImGui::Separator();
        ImGui::TextDisabled("Theme:");
        for (auto &s : siblings) {
            std::string cur = g.proj.dir.substr(g.proj.dir.find_last_of("/\\") + 1);
            if (ImGui::MenuItem(s.c_str(), nullptr, s == cur) && s != cur) switch_to = s;
        }
    }
    ImGui::EndMainMenuBar();
}

void shortcuts() {
    ImGuiIO &io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_F1)) g_help = !g_help;
    if (io.WantTextInput) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) g.create = -1;
    bool c = io.KeyCtrl;
    if (c && ImGui::IsKeyPressed(ImGuiKey_S)) save_all();
    if (c && ImGui::IsKeyPressed(ImGuiKey_N)) want_new = true;
    if (c && ImGui::IsKeyPressed(ImGuiKey_O)) SDL_ShowOpenFolderDialog(folder_chosen, &pending_open, nullptr, nullptr, false);
    if (!g.open) return;
    if (c && ImGui::IsKeyPressed(ImGuiKey_Z)) g.proj.undo();
    if (c && ImGui::IsKeyPressed(ImGuiKey_Y)) g.proj.redo();
    if (c && ImGui::IsKeyPressed(ImGuiKey_C)) g.copySelection();
    if (c && ImGui::IsKeyPressed(ImGuiKey_X)) g.copySelection(), g.deleteSelection();
    if (c && ImGui::IsKeyPressed(ImGuiKey_V)) g.paste();
    if (c && ImGui::IsKeyPressed(ImGuiKey_D)) g.duplicateSelection();
    if (c && ImGui::IsKeyPressed(ImGuiKey_G)) io.KeyShift ? g.ungroupSelection() : g.groupSelection();
    if (ImGui::IsKeyPressed(ImGuiKey_Delete)) g.deleteSelection();
    if (ImGui::IsKeyPressed(ImGuiKey_P)) g.selectParent();
    if (ImGui::IsKeyPressed(ImGuiKey_H)) for (auto &s : g.sel) { if (!g.hidden.erase(g.key(s))) g.hidden.insert(g.key(s)); }
    if (ImGui::IsKeyPressed(ImGuiKey_L)) for (auto &s : g.sel) { if (!g.locked.erase(g.key(s))) g.locked.insert(g.key(s)); }
    if (ImGui::IsKeyPressed(ImGuiKey_F5)) g.playing = !g.playing;
    if (ImGui::IsKeyPressed(ImGuiKey_F6)) g.live = !g.live;
}

/* files changed outside the editor (git, another editor) */
static void external_changes() {
    static double last;
    double now = SDL_GetTicks() / 1000.0;
    if (!g.open || now - last < 1 || conflict_open) return;
    last = now;
    for (auto &d : g.proj.docs) {
        if (d.first.compare(0, 8, "screens/") && d.first.compare(0, 11, "components/") && d.first != "tokens.json" && d.first != "theme.json" && d.first != "portraits.json") continue;
        size_t n = 0;
        void *m = SDL_LoadFile((g.proj.dir + "/" + d.first).c_str(), &n);
        if (!m) continue;
        std::string t((const char *)m, n);
        SDL_free(m);
        auto dk = g.proj.disk.find(d.first);
        if (dk == g.proj.disk.end() || dk->second == t) continue;
        if (!g.proj.dirty(d.first)) {
            JV j;
            std::string e;
            if (jv_parse(t, j, e)) { g.proj.docs[d.first] = j, g.proj.disk[d.first] = t, g.proj.stale = true, g.proj.version++; g.setStatus("reloaded " + d.first + " (changed outside)"); }
        } else {
            conflict_open = true, conflict_file = d.first;
            dk->second = t; /* asked once */
        }
        break;
    }
}

void autosave_tick() {
    static double last;
    double now = SDL_GetTicks() / 1000.0;
    external_changes();
    if (!g.open || now - last < 60) return;
    last = now;
    if (!g.proj.anyDirty()) return;
    for (auto &d : g.proj.docs) if (g.proj.dirty(d.first)) {
        std::string p = data_path("autosave/" + g.proj.id + "/" + d.first);
        size_t sl = p.rfind('/');
        SDL_CreateDirectory(data_path("autosave").c_str());
        SDL_CreateDirectory(data_path("autosave/" + g.proj.id).c_str());
        SDL_CreateDirectory(p.substr(0, sl).c_str());
        SDL_SaveFile(p.c_str(), g.proj.text(d.first).data(), g.proj.text(d.first).size());
    }
}

void dialogs() {
    if (!pending_open.empty()) { std::string p = pending_open; pending_open.clear(); open_theme(p); }
    if (!switch_to.empty() && !g.proj.anyDirty()) { switch_theme(switch_to); switch_to.clear(); }
    if (!switch_to.empty()) ImGui::OpenPopup("Unsaved changes");
    if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s has unsaved changes.", g.proj.id.c_str());
        bool go = false;
        if (ImGui::Button("Save and switch")) save_all(), go = !g.proj.anyDirty();
        ImGui::SameLine();
        if (ImGui::Button("Discard")) go = true;
        ImGui::SameLine();
        bool cancel = ImGui::Button("Cancel");
        if (go) switch_theme(switch_to);
        if (go || cancel) switch_to.clear(), ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (want_new) ImGui::OpenPopup("New theme"), want_new = false;
    if (ImGui::BeginPopupModal("New theme", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        static char id[32] = "mytheme";
        ImGui::InputText("theme id", id, sizeof id);
        ImGui::TextDisabled("Created as a folder named like the id, in data/ui/");
        if (ImGui::Button("Create") && id[0] && !strpbrk(id, "/\\.")) {
            std::string dir = g.exeDir + "data/ui/" + id, err;
            SDL_CreateDirectory((g.exeDir + "data").c_str());
            SDL_CreateDirectory((g.exeDir + "data/ui").c_str());
            if (Project::create(dir, id, err)) open_theme(dir);
            else g.setStatus(err);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (conflict_open) ImGui::OpenPopup("Changed outside");
    if (ImGui::BeginPopupModal("Changed outside", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s changed on disk and has unsaved edits here.", conflict_file.c_str());
        if (ImGui::Button("Keep mine")) conflict_open = false, ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if (ImGui::Button("Load theirs")) {
            size_t n = 0;
            void *m = SDL_LoadFile((g.proj.dir + "/" + conflict_file).c_str(), &n);
            JV j;
            std::string e;
            if (m && jv_parse(std::string((const char *)m, n), j, e)) { g.proj.docs[conflict_file] = j, g.proj.stale = true, g.proj.version++; }
            SDL_free(m);
            conflict_open = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    (void)want_quit_check;
}
