/* Screens, hierarchy, problems and history */
#include <algorithm>
#include <cstring>
#include <functional>
#include "app.h"

void screens_panel() {
    if (!panel_begin("Screens")) return;
    if (!g.open) { panel_end(); return; }
    ImGui::TextDisabled("%s", g.proj.id.c_str());
    ImGui::SameLine();
    static char name[48];
    ImGui::SetNextItemWidth(-60);
    ImGui::InputTextWithHint("##ns", "new screen name", name, sizeof name);
    ImGui::SameLine();
    if (ImGui::Button("Add") && name[0]) {
        std::string rel = std::string("screens/") + name + ".json";
        if (!g.proj.docs.count(rel)) {
            JV s = JV::obj();
            s.set("screen", name).set("elements", JV::arr());
            g.proj.begin("New screen");
            g.proj.add(rel, s);
            g.proj.end();
            g.screen = rel, g.sel.clear(), sel_paths.clear();
        }
    }
    for (auto &f : g.proj.list("screens")) {
        std::string rel = "screens/" + f;
        std::string label = g.proj.docs[rel].str("screen", f) + (g.proj.dirty(rel) ? " *" : "");
        if (ImGui::Selectable(label.c_str(), g.screen == rel)) g.screen = rel, g.sel.clear(), sel_paths.clear();
        if (ImGui::BeginPopupContextItem("##ctx")) {
            if (ImGui::MenuItem("Duplicate")) {
                JV c = g.proj.docs[rel];
                std::string nn = c.str("screen") + "_copy";
                c.set("screen", nn);
                g.proj.begin("Duplicate screen");
                g.proj.add("screens/" + nn + ".json", c);
                g.proj.end();
            }
            if (ImGui::MenuItem("Delete")) {
                g.proj.begin("Delete screen");
                g.proj.remove(rel);
                g.proj.end();
                if (g.screen == rel) g.screen.clear();
                ImGui::EndPopup();
                break;
            }
            ImGui::EndPopup();
        }
    }
    panel_end();
}

/* ---- hierarchy ---- */
static void node_row(JV &el, const Sel &s, int depth);

static void list_rows(JV *list, Sel parent) {
    if (!list) return;
    for (size_t i = 0; i < list->a.size(); i++) {
        JV &el = list->a[i];
        Sel s = parent;
        s.ids.push_back(el.str("id"));
        node_row(el, s, parent.ids.empty() ? 0 : (int)parent.ids.size());
    }
}

static void drop_on(const Sel &target, bool into) {
    if (!ImGui::BeginDragDropTarget()) return;
    if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("ELEMENT")) {
        Sel from = *(const Sel *)pl->Data;
        Sel to = target;
        int at = -1;
        if (!into) { /* before the target, in its parent */
            int idx;
            if (list_of(g.proj, target, &idx)) at = idx;
            to.ids.pop_back();
        }
        g.proj.begin("Move " + from.ids.back());
        Sel now;
        if (move_element(g.proj, from, to, at, &now)) g.sel = {now}, sel_paths.clear();
        g.proj.end();
    }
    ImGui::EndDragDropTarget();
}

static void node_row(JV &el, const Sel &s, int depth) {
    std::string type = el.str("type"), id = el.str("id");
    bool kids = takes_children(type) && el.get("children") && !el.get("children")->a.empty();
    /* an instance or a list opens into its component's elements (edited in the component's file) */
    std::string cfile;
    JV *comp = (type == "use" || type == "repeat") && depth < 8 ? component_doc(g.proj, el.str("component"), &cfile) : nullptr;
    ImGuiTreeNodeFlags fl = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen;
    if (!kids && !comp) fl |= ImGuiTreeNodeFlags_Leaf;
    if (g.selected(s)) fl |= ImGuiTreeNodeFlags_Selected;
    std::string label = id + "  [" + type + (type == "use" || type == "repeat" ? ": " + el.str("component") : "") + "]";
    if (g.isHidden(s)) label = "(hidden) " + label;
    if (g.isLocked(s)) label = "(locked) " + label;
    ImGui::PushID(g.key(s).c_str());
    bool open = ImGui::TreeNodeEx(label.c_str(), fl);
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
        ImGuiIO &io = ImGui::GetIO();
        if (io.KeyCtrl) { if (g.selected(s)) g.sel.erase(std::find(g.sel.begin(), g.sel.end(), s)); else g.sel.push_back(s); g.syncPaths(); }
        else g.select(s, io.KeyShift);
    }
    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload("ELEMENT", &s, sizeof s);
        ImGui::TextUnformatted(id.c_str());
        ImGui::EndDragDropSource();
    }
    drop_on(s, takes_children(type) && ImGui::IsItemHovered() && ImGui::GetIO().KeyShift);
    if (ImGui::BeginPopupContextItem("##ctx")) {
        if (!g.selected(s)) g.select(s);
        if (ImGui::MenuItem("Rename...")) ImGui::OpenPopup("rename");
        if (ImGui::MenuItem("Duplicate", "Ctrl+D")) g.duplicateSelection();
        if (ImGui::MenuItem("Delete", "Del")) g.deleteSelection();
        if (ImGui::MenuItem("Group", "Ctrl+G")) g.groupSelection();
        if (ImGui::MenuItem("Ungroup", "Ctrl+Shift+G")) g.ungroupSelection();
        if (ImGui::MenuItem(g.isHidden(s) ? "Show" : "Hide", "H")) { if (!g.hidden.erase(g.key(s))) g.hidden.insert(g.key(s)); }
        if (ImGui::MenuItem(g.isLocked(s) ? "Unlock" : "Lock", "L")) { if (!g.locked.erase(g.key(s))) g.locked.insert(g.key(s)); }
        if (type == "use" || type == "repeat") {
            if (ImGui::MenuItem("Go to definition")) {
                std::string f;
                if (component_doc(g.proj, el.str("component"), &f)) g.component = f;
            }
        }
        if (ImGui::MenuItem("Bring to front")) {
            g.proj.begin("To front");
            g.proj.doc(s.file);
            int at;
            if (JV *l = list_of(g.proj, s, &at)) { JV x = l->a[(size_t)at]; l->a.erase(l->a.begin() + at); l->a.push_back(x); }
            g.proj.end();
        }
        if (ImGui::MenuItem("Send to back")) {
            g.proj.begin("To back");
            g.proj.doc(s.file);
            int at;
            if (JV *l = list_of(g.proj, s, &at)) { JV x = l->a[(size_t)at]; l->a.erase(l->a.begin() + at); l->a.insert(l->a.begin(), x); }
            g.proj.end();
        }
        ImGui::EndPopup();
    }
    if (open) {
        if (kids) list_rows(el.get("children"), s);
        if (comp) {
            Sel top;
            top.file = cfile;
            list_rows(elements_of(*comp), top);
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void hierarchy_panel() {
    if (!panel_begin("Hierarchy")) return;
    if (!g.open) { panel_end(); return; }
    std::string file = g.component.empty() ? g.screen : g.component;
    auto d = g.proj.docs.find(file);
    if (d == g.proj.docs.end()) { ImGui::TextDisabled("Pick a screen or component."); panel_end(); return; }
    if (!g.component.empty()) {
        ImGui::Text("component %s", d->second.str("component").c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("back to screen")) g.component.clear();
    }
    static char filter[48];
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##f", "filter", filter, sizeof filter);
    Sel top;
    top.file = file;
    if (JV *l = elements_of(d->second)) {
        if (filter[0]) { /* a flat list of the matches */
            std::function<void(JV &, Sel)> walk = [&](JV &list, Sel parent) {
                for (auto &el : list.a) {
                    Sel s = parent;
                    s.ids.push_back(el.str("id"));
                    if (el.str("id").find(filter) != std::string::npos && ImGui::Selectable((s.ids.back() + "  [" + el.str("type") + "]").c_str(), g.selected(s))) g.select(s);
                    if (JV *k = children_of(el)) walk(*k, s);
                }
            };
            walk(*l, top);
        } else {
            list_rows(l, top);
        }
    }
    /* the screens drawn along with this one: picking an element there opens its screen */
    if (g.component.empty() && !filter[0]) {
        std::string name = d->second.str("screen"), go;
        for (auto &f : g.proj.list("screens")) {
            std::string rel = "screens/" + f;
            JV &doc = g.proj.docs[rel];
            if (!shown_with(name.c_str(), doc.str("screen").c_str())) continue;
            ImGui::SeparatorText((doc.str("screen") + " (drawn with this screen)").c_str());
            Sel other;
            other.file = rel;
            ImGui::PushID(rel.c_str());
            list_rows(elements_of(doc), other);
            ImGui::PopID();
            if (!g.sel.empty() && g.sel[0].file == rel) go = rel;
        }
        if (!go.empty()) g.screen = go, g.syncPaths();
    }
    ImVec2 rest = ImGui::GetContentRegionAvail();
    if (rest.y > 4 && rest.x > 0) { ImGui::InvisibleButton("##end", {rest.x, rest.y}); drop_on(top, true); }
    panel_end();
}

void problems_panel() {
    if (!panel_begin("Problems")) return;
    if (!g.open) { panel_end(); return; }
    const UiErrors &e = g.proj.errors;
    ImGui::Text("%d errors, %d warnings%s", e.errors, e.warnings, g.proj.theme ? "" : " - the theme is not built");
    for (int i = 0; i < e.n; i++) {
        ImGui::PushStyleColor(ImGuiCol_Text, e.item[i].warning ? ImVec4(1, .85f, .3f, 1) : ImVec4(1, .4f, .4f, 1));
        bool click = ImGui::Selectable(e.item[i].text, false);
        ImGui::PopStyleColor();
        if (click) { /* "file: path/to/element: property: why" -> select it */
            std::string t = e.item[i].text;
            size_t a = t.find(": ");
            if (a != std::string::npos) {
                std::string file = t.substr(0, a), rest = t.substr(a + 2);
                size_t b = rest.find(": ");
                std::string path = b == std::string::npos ? rest : rest.substr(0, b);
                if (g.proj.docs.count(file)) {
                    Sel s;
                    s.file = file, s.ids = flatten_ids(path);
                    if (file.compare(0, 8, "screens/") == 0) g.screen = file;
                    else g.component = file;
                    if (find_el(g.proj, s)) g.select(s);
                }
            }
        }
    }
    panel_end();
}

void history_panel() {
    if (!panel_begin("History")) return;
    if (!g.open) { panel_end(); return; }
    if (ImGui::Selectable("(opened)", g.proj.cursor == 0)) g.proj.jump(0);
    for (int i = 0; i < (int)g.proj.steps.size(); i++) {
        std::string l = std::to_string(i + 1) + "  " + g.proj.steps[(size_t)i].label;
        if (i >= g.proj.cursor) ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        if (ImGui::Selectable(l.c_str(), g.proj.cursor == i + 1)) g.proj.jump(i + 1);
        if (i >= g.proj.cursor) ImGui::PopStyleColor();
    }
    panel_end();
}
