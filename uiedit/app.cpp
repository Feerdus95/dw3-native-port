#include "app.h"
#include <algorithm>
#include "canvas.h"

App g;

void App::setStatus(const std::string &s) { status = s, statusT = ImGui::GetTime(); }
int App::screenIndex() const {
    auto d = proj.docs.find(screen);
    return proj.theme && d != proj.docs.end() ? ui_screen_find(proj.theme, d->second.str("screen").c_str()) : -1;
}
std::string App::key(const Sel &s) const { return s.file + "#" + join_ids(s.ids); }
bool App::selected(const Sel &s) const { return std::find(sel.begin(), sel.end(), s) != sel.end(); }
void App::select(const Sel &s, bool add) {
    if (!add) sel.clear();
    if (!selected(s)) sel.push_back(s);
    syncPaths();
}
/* the canvas paths of the selection: a screen element's ids, a component element's first instance on the shown screen */
void App::syncPaths() {
    sel_paths.clear();
    for (auto &x : sel) {
        if (x.file == screen) sel_paths.push_back(join_ids(x.ids));
        else if (proj.theme && cv.scr >= 0 && x.file.compare(0, 11, "components/") == 0) {
            for (int n = 0; n < 4096; n++) {
                char b[512];
                std::string p = ui_node_path(proj.theme, n, b, sizeof b);
                Sel s;
                if (!p.empty() && ui_node_find(proj.theme, cv.scr, b) == n && node_sel(p, s) && s == x) { sel_paths.push_back(p); break; }
            }
        }
    }
}

/* the elements of the selection, deepest and last first so that removing one leaves the others' places */
static std::vector<Sel> by_depth(std::vector<Sel> v) {
    std::sort(v.begin(), v.end(), [](const Sel &a, const Sel &b) { return a.ids.size() != b.ids.size() ? a.ids.size() > b.ids.size() : a.ids > b.ids; });
    return v;
}

void App::deleteSelection() {
    if (sel.empty()) return;
    proj.begin(sel.size() == 1 ? "Delete " + sel[0].ids.back() : "Delete " + std::to_string(sel.size()) + " elements");
    for (auto &s : by_depth(sel)) remove_element(proj, s);
    proj.end();
    sel.clear(), sel_paths.clear();
}
void App::copySelection() {
    clip.clear();
    for (auto &s : sel) if (JV *e = find_el(proj, s)) clip.push_back(*e);
}
void App::paste() {
    if (clip.empty() || screen.empty()) return;
    Sel parent;
    parent.file = screen;
    if (sel.size() == 1 && sel[0].file == screen) {
        JV *e = find_el(proj, sel[0]);
        if (e && takes_children(e->str("type"))) parent = sel[0];
    }
    proj.begin("Paste");
    proj.doc(parent.file);
    std::vector<Sel> made;
    for (auto &e : clip) {
        JV c = e;
        c.set("x", c.num("x") + 4).set("y", c.num("y") + 4);
        Sel m;
        if (add_element(proj, parent, -1, c, &m)) made.push_back(m);
    }
    proj.end();
    sel = made, sel_paths.clear();
    for (auto &m : made) sel_paths.push_back(join_ids(m.ids));
}
void App::duplicateSelection() {
    if (sel.empty()) return;
    std::vector<Sel> made;
    proj.begin("Duplicate");
    for (auto &s : sel) {
        proj.doc(s.file);
        int at;
        JV *list = list_of(proj, s, &at);
        if (!list) continue;
        JV c = list->a[(size_t)at];
        c.set("x", c.num("x") + 4).set("y", c.num("y") + 4);
        c.set("id", unique_id(*list, c.str("id")));
        Sel m = s;
        m.ids.back() = c.str("id");
        list->a.insert(list->a.begin() + at + 1, c);
        made.push_back(m);
    }
    proj.end();
    sel = made, sel_paths.clear();
    for (auto &m : made) if (m.file == screen) sel_paths.push_back(join_ids(m.ids));
}
void App::groupSelection() {
    Sel made;
    proj.begin("Group");
    bool ok = group_elements(proj, sel, &made);
    proj.end();
    if (ok) select(made);
}
void App::ungroupSelection() {
    if (sel.size() != 1) return;
    proj.begin("Ungroup");
    ungroup_element(proj, sel[0]);
    proj.end();
    sel.clear(), sel_paths.clear();
}

void App::selectParent() {
    if (sel.empty() || sel[0].ids.size() < 2) return;
    Sel p = sel[0];
    p.ids.pop_back();
    std::string path = sel_paths.empty() ? "" : sel_paths[0];
    size_t at = path.rfind('/');
    sel = {p};
    sel_paths = {at == std::string::npos ? "" : path.substr(0, at)};
}
void select_parent() { g.selectParent(); }
