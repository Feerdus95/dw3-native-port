/* The inspector: the properties of the selected elements, only those their type takes, with a token picker on colours and a condition editor */
#include <algorithm>
#include <cstring>
#include "app.h"

static const char *const ANCHORS[] = {"tl", "tc", "tr", "cl", "c", "cr", "bl", "bc", "br"};
static const char *const COLOR_KEYS[] = {"fill", "color", "tint", "track", "border_color", nullptr};

static bool is_color_key(const std::string &k) {
    for (int i = 0; COLOR_KEYS[i]; i++) if (k == COLOR_KEYS[i]) return true;
    return false;
}
static bool looks_color(const JV &v) {
    return v.isStr() && (v.s[0] == '#' || v.s[0] == '$');
}

static const JV *tokens() {
    const JV *t = g.proj.docs["tokens.json"].get("tokens");
    return t ? t : &g.proj.docs["tokens.json"];
}

static uint32_t parse_hex(const std::string &s) {
    unsigned v = 0, n = 0;
    for (size_t i = 1; i < s.size(); i++) if (isxdigit((unsigned char)s[i])) v = v * 16 + (unsigned)(isdigit((unsigned char)s[i]) ? s[i] - '0' : (s[i] | 32) - 'a' + 10), n++;
    if (n == 3) return 0xFF000000u | ((v >> 8 & 15) * 17) | ((v >> 4 & 15) * 17) << 8 | ((v & 15) * 17) << 16;
    if (n == 6) return 0xFF000000u | (v >> 16 & 255) | (v >> 8 & 255) << 8 | (v & 255) << 16;
    if (n == 8) return (v & 255) << 24 | (v >> 24 & 255) | (v >> 16 & 255) << 8 | (v >> 8 & 255) << 16;
    return 0xFFFFFFFFu;
}
static std::string to_hex(const ImVec4 &c) {
    char b[16];
    int r = (int)(c.x * 255 + .5f), gg = (int)(c.y * 255 + .5f), bl = (int)(c.z * 255 + .5f), a = (int)(c.w * 255 + .5f);
    if (a == 255) snprintf(b, sizeof b, "#%02x%02x%02x", r, gg, bl);
    else snprintf(b, sizeof b, "#%02x%02x%02x%02x", r, gg, bl, a);
    return b;
}

/* a colour: swatch, hex field, and a list of the tokens */
bool token_color_edit(const char *label, JV &v) {
    bool changed = false;
    std::string cur = v.isStr() ? v.s : "#ffffff";
    uint32_t col = cur[0] == '$' ? 0xFFFFFFFFu : parse_hex(cur);
    if (cur[0] == '$') {
        const JV *t = tokens() ? tokens()->get(cur.substr(1)) : nullptr;
        if (t && t->isStr() && t->s[0] == '#') col = parse_hex(t->s);
    }
    ImVec4 c = ImGui::ColorConvertU32ToFloat4(col);
    ImGui::PushID(label);
    if (ImGui::ColorEdit4("##c", &c.x, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreviewHalf | ImGuiColorEditFlags_AlphaBar) && cur[0] != '$') v = JV(to_hex(c)), changed = true;
    else if (ImGui::IsItemDeactivatedAfterEdit() && cur[0] == '$') v = JV(to_hex(c)), changed = true;
    ImGui::SameLine();
    char buf[64];
    snprintf(buf, sizeof buf, "%s", cur.c_str());
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 54);
    if (ImGui::InputText("##h", buf, sizeof buf, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) v = JV(std::string(buf)), changed = true;
    ImGui::SameLine();
    if (ImGui::Button("$")) ImGui::OpenPopup("tok");
    if (ImGui::BeginPopup("tok")) {
        if (tokens()) for (auto &t : tokens()->o) {
            if (!t.second.isStr()) continue;
            ImGui::ColorButton(("##s" + t.first).c_str(), ImGui::ColorConvertU32ToFloat4(t.second.s[0] == '#' ? parse_hex(t.second.s) : 0xFF808080u), ImGuiColorEditFlags_NoTooltip, {14, 14});
            ImGui::SameLine();
            if (ImGui::Selectable(("$" + t.first).c_str())) v = JV("$" + t.first), changed = true;
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
    return changed;
}

/* one value, by what it is; true when changed */
static bool value_edit(const std::string &key, JV &v, const std::string &type);

static bool num_edit(const char *id, JV &v, float speed = 0.5f) {
    float f = (float)v.n;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::DragFloat(id, &f, speed, 0, 0, "%.4g")) return v = JV((double)f), true;
    return false;
}

static bool array_edit(JV &v) {
    bool ch = false;
    for (size_t i = 0; i < v.a.size(); i++) {
        ImGui::PushID((int)i);
        JV &e = v.a[i];
        if (e.isNum()) {
            ImGui::SetNextItemWidth(60);
            float f = (float)e.n;
            if (ImGui::DragFloat("##n", &f, 0.5f, 0, 0, "%.4g")) e = JV((double)f), ch = true;
        } else if (looks_color(e)) {
            ch |= token_color_edit("##c", e);
        } else if (e.isStr()) {
            char b[256];
            snprintf(b, sizeof b, "%s", e.s.c_str());
            if (ImGui::InputText("##s", b, sizeof b)) e = JV(std::string(b)), ch = true;
        } else if (e.isArr()) {
            ch |= array_edit(e);
        }
        if (i + 1 < v.a.size() && e.isNum()) ImGui::SameLine();
        ImGui::PopID();
    }
    return ch;
}

static bool value_edit(const std::string &key, JV &v, const std::string &type) {
    bool ch = false;
    ImGui::PushID(key.c_str());
    if (key == "anchor") {
        int i = 0;
        for (; i < 9; i++) if (v.s == ANCHORS[i]) break;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##a", &i, "tl\0tc\0tr\0cl\0c\0cr\0bl\0bc\0br\0")) v = JV(ANCHORS[i]), ch = true;
    } else if (v.isNum()) {
        ch = num_edit("##n", v, key == "opacity" ? 0.01f : 0.5f);
    } else if (v.t == JV::Bool) {
        ch = ImGui::Checkbox("##b", &v.b);
    } else if (looks_color(v) || (is_color_key(key) && v.isStr())) {
        ch = token_color_edit("##c", v);
    } else if (v.isStr()) {
        char b[1024];
        snprintf(b, sizeof b, "%s", v.s.c_str());
        ImGui::SetNextItemWidth(-1);
        bool cond = key == "visible" || key == "when" || key == "text" || key == "bind" || key == "max";
        if (key == "font") {
            const JV *f = g.proj.docs["theme.json"].get("fonts");
            ImGui::SetNextItemWidth(-1);
            if (ImGui::BeginCombo("##f", v.s.c_str())) {
                if (f) for (auto &p : f->o) if (ImGui::Selectable(p.first.c_str(), p.first == v.s)) v = JV(p.first), ch = true;
                ImGui::EndCombo();
            }
        } else if (key == "component") {
            if (ImGui::BeginCombo("##f", v.s.c_str())) {
                for (auto &n : g.proj.list("components")) {
                    std::string nm = g.proj.docs["components/" + n].str("component");
                    if (ImGui::Selectable(nm.c_str(), nm == v.s)) v = JV(nm), ch = true;
                }
                ImGui::EndCombo();
            }
        } else if (key == "src") {
            if (ImGui::InputText("##s", b, sizeof b)) v = JV(std::string(b)), ch = true;
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("ASSET")) v = JV(std::string((const char *)pl->Data)), ch = true;
                ImGui::EndDragDropTarget();
            }
        } else if (ImGui::InputText("##s", b, sizeof b, ImGuiInputTextFlags_None)) {
            v = JV(std::string(b)), ch = true;
        }
        if (cond && ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("BINDING")) {
                std::string n((const char *)pl->Data);
                v = JV(key == "text" ? v.s + "{" + n + "}" : key == "visible" || key == "when" ? n : n), ch = true;
            }
            ImGui::EndDragDropTarget();
        }
    } else if (v.isArr()) {
        ch = array_edit(v);
    } else if (v.isObj()) {
        ImGui::TextDisabled("{ %d keys }", (int)v.o.size());
        for (auto &p : v.o) {
            ImGui::PushID(p.first.c_str());
            ImGui::Text("%s", p.first.c_str());
            ImGui::SameLine(110);
            ch |= value_edit(p.first, p.second, type);
            ImGui::PopID();
        }
    }
    ImGui::PopID();
    (void)type;
    return ch;
}

static void common_defaults(const std::string &key, JV &out) {
    static const char *const NUMS[] = {"x", "y", "w", "h", "rotation", "z", "size", "cut", "gap", "width", "thickness", "start", "end", "seg_gap", "digits", "max", "tracking", "line_spacing", "frame", nullptr};
    out = JV(0);
    for (int i = 0; NUMS[i]; i++) if (key == NUMS[i]) return;
    if (key == "opacity") out = JV(1);
    else if (key == "anchor") out = JV("tl");
    else if (key == "visible") out = JV("");
    else if (key == "fill" || key == "color" || key == "tint" || key == "track") out = JV("#ffffff");
    else if (key == "pivot" || key == "scale" || key == "to" || key == "points") { out = JV::arr(); out.push(0), out.push(0); }
    else if (key == "border") { out = JV::arr(); out.push(1), out.push("$edge"); }
    else if (key == "shadow" || key == "glow") { out = JV::arr(); out.push(0), out.push(2), out.push(4), out.push("#00000080"); }
    else if (key == "padding") { out = JV::arr(); for (int i = 0; i < 4; i++) out.push(0); }
    else if (key == "stretch" || key == "dash" || key == "slice" || key == "frames") out = JV::arr();
    else if (key == "states" || key == "children" || key == "anim") out = JV::arr();
    else if (key == "layout") out = JV("row");
    else if (key == "align" || key == "valign" || key == "overflow" || key == "dir" || key == "fit" || key == "filter") out = JV("");
    else out = JV("");
}

void inspector_panel() {
    if (!panel_begin("Inspector")) return;
    if (!g.open || g.sel.empty()) {
        ImGui::TextDisabled(g.sel.empty() ? "Nothing selected" : "");
        panel_end();
        return;
    }
    Sel s = g.sel[0];
    JV *e = find_el(g.proj, s);
    if (!e) { ImGui::TextDisabled("(gone)"); panel_end(); return; }
    std::string type = e->str("type");
    if (g.sel.size() > 1) ImGui::Text("%d elements (shared properties of the first)", (int)g.sel.size());
    ImGui::Text("%s : %s", s.ids.back().c_str(), type.c_str());
    if (s.file != g.screen) ImGui::TextColored({1, .8f, .3f, 1}, "in %s: edits every instance", s.file.c_str());
    ImGui::Separator();
    const char *const *keys = ui_type_keys(type.c_str());
    JV work = *e;
    bool changed = false, remove_it = false;
    std::string rm;
    std::vector<std::string> present;
    for (auto &p : work.o) present.push_back(p.first);
    for (auto &p : work.o) {
        const std::string &k = p.first;
        if (k == "type" || k == "children" || k == "states" || k == "anim" || k == "transition" || k == "comment") continue;
        ImGui::PushID(k.c_str());
        if (ImGui::SmallButton("x")) rm = k, remove_it = true;
        ImGui::SameLine();
        ImGui::Text("%s", k.c_str());
        if (k == "id" || k == "text" || k == "component" || k == "src") ImGui::SameLine(100);
        else ImGui::SameLine(100);
        bool c1 = value_edit(k, p.second, type);
        changed |= c1;
        ImGui::PopID();
    }
    if (ImGui::BeginCombo("+ property", "add...")) {
        for (int i = 0; keys && keys[i]; i++) {
            std::string k = keys[i];
            if (std::find(present.begin(), present.end(), k) != present.end() || k == "children" || k == "states" || k == "anim" || k == "transition") continue;
            if (ImGui::Selectable(k.c_str())) {
                JV d;
                common_defaults(k, d);
                work.set(k, d), changed = true;
            }
        }
        ImGui::EndCombo();
    }
    if (remove_it) work.erase(rm), changed = true;
    if (changed) {
        std::string nid = work.str("id");
        g.proj.begin("Edit " + s.ids.back() + (rm.empty() ? "" : " (remove " + rm + ")"), true);
        g.proj.doc(s.file);
        if (JV *t = find_el(g.proj, s)) {
            JV kids = t->get("children") ? *t->get("children") : JV();
            bool had = t->get("children") != nullptr;
            *t = work;
            if (had) t->set("children", kids);
        }
        g.proj.end();
        if (nid != s.ids.back() && !nid.empty()) { /* a rename keeps the selection */
            g.sel[0].ids.back() = nid;
            for (auto &p : sel_paths) {
                size_t at = p.rfind('/');
                p = (at == std::string::npos ? "" : p.substr(0, at + 1)) + nid;
            }
        }
    }
    /* states */
    if (JV *st = e->get("states"); st && st->isArr()) {
        ImGui::Separator();
        ImGui::Text("States (%d)", (int)st->a.size());
        for (size_t i = 0; i < st->a.size(); i++) {
            ImGui::PushID((int)i);
            JV w = st->a[i];
            bool ch = false;
            if (w.get("when") && w.get("when")->isStr()) {
                ImGui::TextUnformatted("when");
                ImGui::SameLine();
                ch |= value_edit("when", *w.get("when"), type);
            }
            if (JV *set = w.get("set")) {
                for (auto &p : set->o) {
                    ImGui::Text("  %s", p.first.c_str());
                    ImGui::SameLine(110);
                    ch |= value_edit(p.first, p.second, type);
                }
            }
            if (ch) {
                g.proj.begin("Edit state", true);
                g.proj.doc(s.file);
                if (JV *t = find_el(g.proj, s)) t->get("states")->a[i] = w;
                g.proj.end();
            }
            if (ImGui::SmallButton("remove state")) {
                g.proj.begin("Remove state");
                g.proj.doc(s.file);
                if (JV *t = find_el(g.proj, s)) t->get("states")->a.erase(t->get("states")->a.begin() + (long)i);
                g.proj.end();
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
    }
    if (ImGui::SmallButton("+ state")) {
        g.proj.begin("Add state");
        g.proj.doc(s.file);
        if (JV *t = find_el(g.proj, s)) {
            JV w = JV::obj();
            w.set("when", "").set("set", JV::obj());
            if (!t->get("states")) t->set("states", JV::arr());
            t->get("states")->push(w);
        }
        g.proj.end();
    }
    panel_end();
}
