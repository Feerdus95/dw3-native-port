/* The inspector: the properties of the selected elements, only those their type takes, with a token picker on colours and a condition editor */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include "app.h"
#include "canvas.h"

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
    else if (key == "dash" || key == "slice" || key == "frames") out = JV::arr();
    else if (key == "states" || key == "children" || key == "anim") out = JV::arr();
    else if (key == "layout") out = JV("row");
    else if (key == "align" || key == "valign" || key == "overflow" || key == "dir" || key == "fit" || key == "filter") out = JV("");
    else out = JV("");
}


static const char *label_of(const std::string &k, const char **tipText) {
    struct L { const char *k, *label, *tip; };
    static const L T[] = {
        {"id", "Name", "Unique name of the element inside its parent"}, {"anchor", "Anchor", "The point of the parent that x and y are measured from: tl = top-left, c = centre, br = bottom-right..."},
        {"x", "X", "Distance right of the anchor, in screen units"}, {"y", "Y", "Distance down from the anchor, in screen units"},
        {"w", "Width", "Width in screen units"}, {"h", "Height", "Height in screen units"}, {"pivot", "Pivot", "Point rotation and scale turn around (0..1, 0..1)"},
        {"rotation", "Rotation", "Degrees"}, {"scale", "Scale", "Horizontal and vertical scale"}, {"z", "Layer", "Higher draws on top of siblings"}, {"opacity", "Opacity", "0 = invisible, 1 = solid"},
        {"fill", "Fill", "Colour: type #rrggbb[aa], or press $ to use a token"}, {"color", "Colour", "Colour: type #rrggbb[aa], or press $ to use a token"}, {"tint", "Tint", "Colour multiplied over the image"},
        {"track", "Track", "Colour of the empty part of the bar"}, {"border", "Border", "Width, colour"}, {"shadow", "Shadow", "x, y, blur, colour"}, {"glow", "Glow", "x, y, blur, colour"},
        {"text", "Text", "What is written. {binding} inserts a value from the game, e.g. {player.slot[0].name}"}, {"font", "Font", "A font of the theme"}, {"size", "Text size", "In screen units"},
        {"align", "Align", "left, center or right"}, {"valign", "Vertical align", "top, middle or bottom"},
        {"bind", "Value", "The game value this shows (a binding from the Bindings tab)"}, {"max", "Maximum", "The value that counts as full"},
        {"visible", "Visible when", "Condition from game values, e.g. player.slot[0].active. Empty = always"}, {"when", "When", "Condition from game values"},
        {"component", "Component", "Which reusable piece this uses"}, {"list", "List", "The game list that is repeated"}, {"src", "Image", "Image file of the theme's assets"},
        {"preset", "Shape", "The outline of the shape"}, {"cut", "Corner cut", "Size of the cut corners"}, {"padding", "Padding", "left, top, right, bottom"}, {"layout", "Layout", "How children are placed"}, {"gap", "Gap", "Space between children"},
    };
    for (auto &t : T) if (k == t.k) { *tipText = t.tip; return t.label; }
    *tipText = nullptr;
    return k.c_str();
}

static int section_of(const std::string &k) {
    static const char *const POS[] = {"anchor", "x", "y", "w", "h", "pivot", "rotation", "scale", "z", "padding", "layout", "gap", nullptr};
    static const char *const VIS[] = {"visible", "when", "opacity", nullptr};
    static const char *const CON[] = {"text", "font", "size", "align", "valign", "tracking", "line_spacing", "overflow", "src", "component", "list", "bind", "max", "digits", "frame", "frames", "fit", "filter", "preset", "dir", "start", "end", "thickness", "seg_gap", nullptr};
    if (k == "id") return 0;
    for (int i = 0; POS[i]; i++) if (k == POS[i]) return 1;
    for (int i = 0; CON[i]; i++) if (k == CON[i]) return 2;
    for (int i = 0; VIS[i]; i++) if (k == VIS[i]) return 4;
    return 3;
}

static bool box_of(const std::string &path, float b[4]) {
    int n = ui_node_find(g.proj.theme, cv.scr, path.c_str());
    return n >= 0 && ui_node_box(g.proj.theme, n, b);
}

static float r2(double v) { return (float)(std::round(v * 100) / 100); }

/* Anchor and "fill" in plain terms: a 3x3 grid for the anchor, and Fill width / Fill height. Every change keeps the element where it is on screen, and applies to everything selected. */
static void layout_block() {
    ImGui::SeparatorText(g.sel.size() > 1 ? "Layout (all selected)" : "Layout");
    if (!g.proj.theme || cv.scr < 0) { ImGui::TextDisabled("Open a screen to edit its layout."); return; }
    std::vector<Sel> mine;
    for (auto &s : g.sel) if (s.file == g.screen) mine.push_back(s);
    if (mine.empty()) { ImGui::TextDisabled("This element is inside a component: its position is set by the screen that uses it."); return; }
    JV *e = find_el(g.proj, mine[0]);
    if (!e) return;
    std::string an = e->str("anchor", "tl"), st = e->str("stretch");
    int cur = 0;
    for (int i = 0; i < 9; i++) if (an == ANCHORS[i]) cur = i;
    bool fx = st == "x" || st == "xy", fy = st == "y" || st == "xy";
    int pick = -1;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Anchor");
    tip("Which point of the parent the element is measured from. Pick a corner, edge or the centre: x and y are the distance from it.");
    ImGui::SameLine(ImGui::GetFontSize() * 8.5f);
    ImGui::BeginGroup();
    for (int i = 0; i < 9; i++) {
        ImGui::PushID(i);
        bool on = i == cur;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.45f, 0.85f, 1));
        if (ImGui::Button(on ? "o" : "", {22, 18})) pick = i;
        if (on) ImGui::PopStyleColor();
        ImGui::PopID();
        if (i % 3 != 2) ImGui::SameLine(0, 2);
    }
    ImGui::EndGroup();
    bool tx = false, ty = false;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Size");
    ImGui::SameLine(ImGui::GetFontSize() * 8.5f);
    bool nx = fx, ny = fy;
    if (ImGui::Checkbox("Fill width", &nx)) tx = true;
    tip("The element is as wide as its parent (the whole screen for a top-level one), minus the margins below. It adapts to 4:3 and 16:9.");
    ImGui::SameLine();
    if (ImGui::Checkbox("Fill height", &ny)) ty = true;
    tip("The element is as tall as its parent, minus the margins below.");
    if (fx || fy) ImGui::TextDisabled("Fill: %s%s%s are margins, not a size.", fx ? "X (left) and Width (right)" : "", fx && fy ? "; " : "", fy ? "Y (top) and Height (bottom)" : "");
    if (pick < 0 && !tx && !ty) return;
    double k = cv.k;
    std::vector<std::array<float, 8>> bx(mine.size()); /* each one's box and its parent's, before any change */
    std::vector<char> okv(mine.size());
    for (size_t i = 0; i < mine.size(); i++) {
        std::string path = join_ids(mine[i].ids), par = path.rfind('/') == std::string::npos ? "" : path.substr(0, path.rfind('/'));
        float b[4], pb[4];
        okv[i] = box_of(path, b) && box_of(par, pb);
        if (okv[i]) for (int j = 0; j < 4; j++) bx[i][j] = b[j], bx[i][4 + j] = pb[j];
    }
    g.proj.begin("Layout");
    g.proj.doc(g.screen);
    for (size_t i = 0; i < mine.size(); i++) {
        JV *t = find_el(g.proj, mine[i]);
        if (!t) continue;
        bool ok = okv[i];
        const float *b = bx[i].data(), *pb = b + 4;
        std::string tst = t->str("stretch");
        bool tfx = tst == "x" || tst == "xy", tfy = tst == "y" || tst == "xy";
        int tcur = 0;
        for (int a = 0; a < 9; a++) if (t->str("anchor", "tl") == ANCHORS[a]) tcur = a;
        double pw = ok ? pb[2] / k : 0, ph = ok ? pb[3] / k : 0, w = ok ? b[2] / k : t->num("w"), h = ok ? b[3] / k : t->num("h");
        double lx = ok ? (b[0] - pb[0]) / k : t->num("x"), ly = ok ? (b[1] - pb[1]) / k : t->num("y");
        float ox = (tcur % 3) * 0.5f, oy = (tcur / 3) * 0.5f;
        if (pick >= 0 && ok) { /* the same place on screen from another anchor */
            float px = (pick % 3) * 0.5f, py = (pick / 3) * 0.5f;
            if (!tfx) t->set("x", r2(t->num("x") + (ox - px) * (pw - w)));
            if (!tfy) t->set("y", r2(t->num("y") + (oy - py) * (ph - h)));
        }
        if (pick >= 0) t->set("anchor", ANCHORS[pick]), ox = (pick % 3) * 0.5f, oy = (pick / 3) * 0.5f;
        bool wantx = tx ? nx : tfx, wanty = ty ? ny : tfy;
        if (tx && ok && wantx != tfx) {
            if (wantx) t->set("x", r2(lx)).set("w", r2((pb[0] + pb[2] - (b[0] + b[2])) / k));
            else t->set("w", r2(w)).set("x", r2(lx - pw * ox + w * ox));
        }
        if (ty && ok && wanty != tfy) {
            if (wanty) t->set("y", r2(ly)).set("h", r2((pb[1] + pb[3] - (b[1] + b[3])) / k));
            else t->set("h", r2(h)).set("y", r2(ly - ph * oy + h * oy));
        }
        std::string ns = wantx && wanty ? "xy" : wantx ? "x" : wanty ? "y" : "";
        if (ns.empty()) t->erase("stretch");
        else t->set("stretch", ns);
    }
    g.proj.end();
}

void inspector_panel() {
    if (!panel_begin("Inspector")) return;
    if (!g.open || g.sel.empty()) {
        ImGui::TextWrapped(g.sel.empty() ? "Nothing selected.\n\nClick an element on the canvas or in the Hierarchy to edit its properties here." : "");
        panel_end();
        return;
    }
    Sel s = g.sel[0];
    JV *e = find_el(g.proj, s);
    if (!e) { ImGui::TextDisabled("(gone)"); panel_end(); return; }
    std::string type = e->str("type");
    if (g.sel.size() > 1) ImGui::Text("%d elements selected: a change applies to all of them", (int)g.sel.size());
    ImGui::TextColored({0.55f, 0.75f, 1, 1}, "%s", type.c_str());
    ImGui::SameLine(), ImGui::Text("%s", s.ids.back().c_str());
    if (s.file != g.screen) ImGui::TextColored({1, .8f, .3f, 1}, "in %s: edits every instance", s.file.c_str());
    ImGui::Separator();
    layout_block();
    e = find_el(g.proj, s);
    if (!e) { panel_end(); return; }
    const char *const *keys = ui_type_keys(type.c_str());
    JV work = *e;
    const JV before = *e;
    std::string stt = work.str("stretch");
    bool sfx = stt == "x" || stt == "xy", sfy = stt == "y" || stt == "xy";
    bool changed = false, remove_it = false;
    std::string rm;
    std::vector<std::string> present;
    for (auto &p : work.o) present.push_back(p.first);
    static const char *const SEC[] = {"Element", "Position and size", "Content", "Look", "Visibility"};
    for (int sec = 0; sec < 5; sec++) {
        bool first = true;
        for (auto &p : work.o) {
            const std::string &k = p.first;
            if (k == "type" || k == "stretch" || k == "children" || k == "states" || k == "anim" || k == "transition" || k == "comment" || section_of(k) != sec) continue;
            if (first) {
                ImGui::SeparatorText(SEC[sec]);
                if (!ImGui::BeginTable(SEC[sec], 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg | ImGuiTableFlags_NoSavedSettings)) break;
                ImGui::TableSetupColumn("k", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 8.5f);
                ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthStretch);
                first = false;
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::PushID(k.c_str());
            const char *tp;
            const char *lab = label_of(k, &tp);
            if (sfx && k == "x") lab = "Left margin", tp = "Distance from the parent's left edge";
            if (sfx && k == "w") lab = "Right margin", tp = "Distance from the parent's right edge (not a width)";
            if (sfy && k == "y") lab = "Top margin", tp = "Distance from the parent's top edge";
            if (sfy && k == "h") lab = "Bottom margin", tp = "Distance from the parent's bottom edge (not a height)";
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(lab);
            if (tp) tip(tp);
            if (k != "id" && ImGui::BeginPopupContextItem("##rm")) {
                if (ImGui::MenuItem("Remove this property")) rm = k, remove_it = true;
                ImGui::EndPopup();
            }
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-1);
            changed |= value_edit(k, p.second, type);
            ImGui::PopID();
        }
        if (!first) ImGui::EndTable();
    }
    ImGui::TextDisabled("Right-click a property name to remove it.");
    ImGui::Spacing();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##addprop", "+ Add property...")) {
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
        /* the same change on the other selected elements: the properties that differ from before */
        for (size_t i = 1; i < g.sel.size(); i++) {
            g.proj.doc(g.sel[i].file);
            JV *o = find_el(g.proj, g.sel[i]);
            if (!o) continue;
            const char *const *ok = ui_type_keys(o->str("type").c_str());
            for (auto &p : work.o) {
                const std::string &k = p.first;
                if (k == "id" || k == "type" || k == "children" || k == "states" || k == "anim") continue;
                const JV *was = before.get(k);
                if (was && *was == p.second) continue;
                bool takes = o->get(k) != nullptr;
                for (int j = 0; ok && ok[j] && !takes; j++) takes = k == ok[j];
                if (takes) o->set(k, p.second);
            }
            for (auto &p : before.o) if (!work.get(p.first) && p.first != "id" && p.first != "type") o->erase(p.first);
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
        ImGui::SeparatorText("States: different look when a condition is true");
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
    ImGui::Spacing();
    if (ImGui::Button("+ Add state")) {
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
