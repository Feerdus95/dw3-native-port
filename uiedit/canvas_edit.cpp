#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include "canvas.h"

static const char *const CTYPE[] = {"group", "rect", "shape", "line", "image", "nine", "bar", "arc", "text", "number", "use", "repeat"};

bool node_sel(const std::string &path, Sel &out) {
    return locate(g.proj, g.screen, path, out);
}

static std::string node_path(int n) {
    char b[512];
    return ui_node_path(g.proj.theme, n, b, sizeof b);
}

/* ---- drag state ---- */
enum Mode { None, Move, Resize, Make, Marquee, Guide };
static Mode mode;
static int handle; /* 0..7 clockwise from the top left */
static ImVec2 start, startU;
struct Orig { Sel s; double x, y, w, h; std::string anchor; JV snap; float box[4]; };
static bool ctrl_marquee; /* Ctrl began the drag: a click toggles, a drag adds a marquee */
static std::vector<Orig> orig;
static float box0[4]; /* the selection's box in units when the drag began */
static std::vector<std::pair<bool, float>> lines; /* snap lines shown, in units */
static bool edit_text;
static std::string text_buf;
static Sel text_sel;
static int new_type;
static bool new_guide_v;

static bool num_of(const JV *v, double &o) {
    if (!v || !v->isNum()) return false;
    o = v->n;
    return true;
}

static void anchor_of(const std::string &a, float &ax, float &ay) {
    static const char *const N[] = {"tl", "tc", "tr", "cl", "c", "cr", "bl", "bc", "br"};
    int i = 0;
    for (; i < 9; i++) if (a == N[i]) break;
    if (i == 9) i = 0;
    ax = (i % 3) * 0.5f, ay = (i / 3) * 0.5f;
}

/* the box (units) of the selected elements, from the runtime's last frame */
static bool sel_box(float out[4]) {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    bool any = false;
    for (auto &p : sel_paths) {
        int n = ui_node_find(g.proj.theme, cv.scr, p.c_str());
        float b[4];
        if (n < 0 || !ui_node_box(g.proj.theme, n, b)) continue;
        ImVec2 a = to_unit({b[0], b[1]}), c = to_unit({b[0] + b[2], b[1] + b[3]});
        x0 = std::min(x0, a.x), y0 = std::min(y0, a.y), x1 = std::max(x1, c.x), y1 = std::max(y1, c.y), any = true;
    }
    out[0] = x0, out[1] = y0, out[2] = x1 - x0, out[3] = y1 - y0;
    return any;
}

/* a is a group (or the like) above b in the same file: moving or scaling a already carries b */
static bool above(const Sel &a, const Sel &b) {
    return a.file == b.file && a.ids.size() < b.ids.size() && std::equal(a.ids.begin(), a.ids.end(), b.ids.begin());
}

static void collect_sel_orig() {
    orig.clear();
    for (size_t i = 0; i < g.sel.size(); i++) {
        const Sel &s = g.sel[i];
        bool carried = false;
        for (auto &t : g.sel) carried |= above(t, s);
        JV *e = find_el(g.proj, s);
        if (!e || carried) continue;
        Orig o{s, 0, 0, 0, 0, e->str("anchor"), *e, {0, 0, 0, 0}};
        num_of(e->get("x"), o.x), num_of(e->get("y"), o.y), num_of(e->get("w"), o.w), num_of(e->get("h"), o.h);
        std::string path = s.file == g.screen ? join_ids(s.ids) : sel_paths.size() == g.sel.size() ? sel_paths[i] : "";
        int n = path.empty() ? -1 : ui_node_find(g.proj.theme, cv.scr, path.c_str());
        float b[4];
        if (n >= 0 && ui_node_box(g.proj.theme, n, b)) {
            ImVec2 a = to_unit({b[0], b[1]}), c = to_unit({b[0] + b[2], b[1] + b[3]});
            o.box[0] = a.x, o.box[1] = a.y, o.box[2] = c.x - a.x, o.box[3] = c.y - a.y;
        }
        orig.push_back(o);
    }
}

/* the snapping: lines of the other elements, the safe area and the guides, within a few pixels */
static float snap_axis(bool vertical, float v0, float v1, std::vector<float> &cands, float &shown) {
    float best = 6.f / cv.k, off = 0;
    bool hit = false;
    for (float v : {v0, (v0 + v1) / 2, v1}) {
        for (float c : cands) {
            float d = c - v;
            if (std::fabs(d) < std::fabs(best) || (!hit && std::fabs(d) <= best)) best = d, off = d, hit = true, shown = c;
        }
    }
    (void)vertical;
    return hit ? off : 0;
}

static void gather(std::vector<float> &xs, std::vector<float> &ys) {
    UiTheme *t = g.proj.theme;
    for (auto &gd : g.guides) (gd.vertical ? xs : ys).push_back(gd.at);
    if (g.grid) { /* the grid is a snap line set of its own, nearest only */ }
    xs.push_back(0), ys.push_back(0);
    xs.push_back(cv.v.w / cv.k), ys.push_back(cv.ch);
    std::vector<std::string> mine = sel_paths;
    for (int n = 0; n < 4096; n++) {
        float b[4];
        if (!ui_node_box(t, n, b)) continue;
        std::string p = node_path(n);
        bool inside = false;
        for (auto &m : mine) inside |= p.compare(0, m.size(), m) == 0 && (p.size() == m.size() || p[m.size()] == '/');
        if (inside) continue;
        ImVec2 a = to_unit({b[0], b[1]}), c = to_unit({b[0] + b[2], b[1] + b[3]});
        xs.push_back(a.x), xs.push_back((a.x + c.x) / 2), xs.push_back(c.x);
        ys.push_back(a.y), ys.push_back((a.y + c.y) / 2), ys.push_back(c.y);
    }
}

static float round2(double v) { return (float)(std::round(v * 100) / 100); }

static void apply_move(ImVec2 du, bool snapOn) {
    lines.clear();
    float dx = du.x, dy = du.y;
    if (snapOn) {
        std::vector<float> xs, ys;
        gather(xs, ys);
        float sx = 0, sy = 0;
        float nx0 = box0[0] + dx, nx1 = nx0 + box0[2], ny0 = box0[1] + dy, ny1 = ny0 + box0[3];
        float ox = snap_axis(true, nx0, nx1, xs, sx), oy = snap_axis(false, ny0, ny1, ys, sy);
        if (ox != 0) dx += ox, lines.push_back({true, sx});
        if (oy != 0) dy += oy, lines.push_back({false, sy});
        if (g.grid && ox == 0) dx += std::round((box0[0] + dx) / g.gridUnits) * g.gridUnits - (box0[0] + dx);
        if (g.grid && oy == 0) dy += std::round((box0[1] + dy) / g.gridUnits) * g.gridUnits - (box0[1] + dy);
    }
    g.proj.begin("Move", true);
    for (auto &o : orig) {
        g.proj.doc(o.s.file);
        JV *e = find_el(g.proj, o.s);
        if (!e) continue;
        if (e->get("x") && e->get("x")->isNum()) e->set("x", round2(o.x + dx));
        else if (!e->get("x")) e->set("x", round2(dx));
        if (e->get("y") && e->get("y")->isNum()) e->set("y", round2(o.y + dy));
        else if (!e->get("y")) e->set("y", round2(dy));
    }
    g.proj.end();
}

static void apply_resize(ImVec2 du, bool keep, bool center) {
    if (orig.size() != 1) return;
    Orig &o = orig[0];
    float ax, ay;
    anchor_of(o.anchor, ax, ay);
    float l = 0, t = 0, r = 0, b = 0; /* how far each edge moved, units */
    bool L = handle == 0 || handle == 6 || handle == 7, R = handle == 2 || handle == 3 || handle == 4;
    bool T = handle == 0 || handle == 1 || handle == 2, B = handle == 4 || handle == 5 || handle == 6;
    if (L) l = du.x;
    if (R) r = du.x;
    if (T) t = du.y;
    if (B) b = du.y;
    if (center) { if (L) r = -l; if (R) l = -r; if (T) b = -t; if (B) t = -b; }
    double nw = o.w - l + r, nh = o.h - t + b;
    if (keep && o.w > 0 && o.h > 0) {
        double s = (L || R) && (T || B) ? std::max(nw / o.w, nh / o.h) : (L || R) ? nw / o.w : nh / o.h;
        nw = o.w * s, nh = o.h * s;
        if (L) l = o.w - nw + r;
        if (T) t = o.h - nh + b;
        if (R) r = nw - o.w + l;
        if (B) b = nh - o.h + t;
    }
    if (nw < 1) nw = 1;
    if (nh < 1) nh = 1;
    g.proj.begin("Resize", true);
    g.proj.doc(o.s.file);
    if (JV *e = find_el(g.proj, o.s)) {
        std::string st = e->str("stretch");
        bool stx = st == "x" || st == "xy", sty = st == "y" || st == "xy"; /* stretched: x is the left edge and w the margin on the right */
        if (stx) e->set("x", round2(o.x + l)).set("w", round2(o.w - r));
        else e->set("w", round2(nw)).set("x", round2(o.x + l * (1 - ax) + r * ax));
        if (sty) e->set("y", round2(o.y + t)).set("h", round2(o.h - b));
        else e->set("h", round2(nh)).set("y", round2(o.y + t * (1 - ay) + b * ay));
    }
    g.proj.end();
}

/* everything inside an element that has a size of its own follows a scale: positions, sizes, text size, corner cuts, polygon points, and the children */
static void scale_inner(JV &e, double sx, double sy, bool self) {
    double av = (sx + sy) / 2;
    auto mul = [&](const char *k, double f) { if (JV *v = e.get(k)) if (v->isNum()) v->n = round2(v->n * f); };
    if (!self) mul("x", sx), mul("y", sy), mul("w", sx), mul("h", sy);
    mul("size", av), mul("radius", av), mul("cut", av), mul("gap", av), mul("seg_gap", av);
    if (JV *p = e.get("points")) if (p->isArr()) for (auto &pt : p->a) if (pt.isArr() && pt.a.size() >= 2 && pt.a[0].isNum() && pt.a[1].isNum()) pt.a[0].n = round2(pt.a[0].n * sx), pt.a[1].n = round2(pt.a[1].n * sy);
    if (JV *c = e.get("children")) if (c->isArr()) for (auto &k : c->a) if (k.isObj()) scale_inner(k, sx, sy, false);
}

/* the handles scale the whole selection's box (and what is in it) from the opposite side; Shift keeps the shape, Alt scales from the centre */
static void apply_scale(ImVec2 du, bool keep, bool center) {
    if (orig.empty()) return;
    float ux0 = 1e9f, uy0 = 1e9f, ux1 = -1e9f, uy1 = -1e9f;
    for (auto &o : orig) ux0 = std::min(ux0, o.box[0]), uy0 = std::min(uy0, o.box[1]), ux1 = std::max(ux1, o.box[0] + o.box[2]), uy1 = std::max(uy1, o.box[1] + o.box[3]);
    float w0 = ux1 - ux0, h0 = uy1 - uy0;
    if (w0 < 0.01f || h0 < 0.01f) return;
    bool L = handle == 0 || handle == 6 || handle == 7, R = handle == 2 || handle == 3 || handle == 4;
    bool T = handle == 0 || handle == 1 || handle == 2, B = handle == 4 || handle == 5 || handle == 6;
    float l = L ? du.x : 0, r = R ? du.x : 0, t = T ? du.y : 0, b = B ? du.y : 0;
    if (center) { if (L) r = -l; if (R) l = -r; if (T) b = -t; if (B) t = -b; }
    double nw = w0 - l + r, nh = h0 - t + b;
    if (nw < 1) nw = 1;
    if (nh < 1) nh = 1;
    double sx = nw / w0, sy = nh / h0;
    if (keep) {
        double s = (L || R) && (T || B) ? std::max(sx, sy) : (L || R) ? sx : sy;
        sx = sy = s;
    }
    nw = w0 * sx, nh = h0 * sy;
    /* where the box's left and top end up */
    double nl = ux0, nt = uy0;
    if (L || R) nl = center ? ux0 - (nw - w0) / 2 : L ? ux0 + w0 - nw : ux0;
    if (T || B) nt = center ? uy0 - (nh - h0) / 2 : T ? uy0 + h0 - nh : uy0;
    g.proj.begin("Scale", true);
    for (auto &o : orig) {
        g.proj.doc(o.s.file);
        JV *e = find_el(g.proj, o.s);
        if (!e) continue;
        JV c = o.snap;
        float ax, ay;
        anchor_of(o.anchor, ax, ay);
        double ox = o.box[0], oy = o.box[1], ow = o.box[2], oh = o.box[3];
        double px = nl + (ox - ux0) * sx, py = nt + (oy - uy0) * sy, pw = ow * sx, ph = oh * sy;
        std::string st = c.str("stretch");
        bool stx = st == "x" || st == "xy", sty = st == "y" || st == "xy"; /* stretched: w and h are margins on the far side */
        c.set("x", round2(c.num("x") + (px - ox) + (stx ? 0 : (pw - ow) * ax))).set("y", round2(c.num("y") + (py - oy) + (sty ? 0 : (ph - oh) * ay)));
        if (stx) c.set("w", round2(c.num("w") - ((px + pw) - (ox + ow))));
        else if (JV *w = c.get("w")) if (w->isNum()) w->n = round2(w->n * sx);
        if (sty) c.set("h", round2(c.num("h") - ((py + ph) - (oy + oh))));
        else if (JV *h = c.get("h")) if (h->isNum()) h->n = round2(h->n * sy);
        scale_inner(c, sx, sy, true);
        *e = std::move(c);
    }
    g.proj.end();
}

static void draw_handles(ImDrawList *dl, float bx[4]) {
    ImVec2 a = to_screen(to_panel({bx[0], bx[1]})), c = to_screen(to_panel({bx[0] + bx[2], bx[1] + bx[3]}));
    dl->AddRect(a, c, IM_COL32(80, 170, 255, 255), 0, 0, 1.5f);
    ImVec2 hp[8] = {a, {(a.x + c.x) / 2, a.y}, {c.x, a.y}, {c.x, (a.y + c.y) / 2}, c, {(a.x + c.x) / 2, c.y}, {a.x, c.y}, {a.x, (a.y + c.y) / 2}};
    for (auto &p : hp) dl->AddRectFilled({p.x - 3, p.y - 3}, {p.x + 3, p.y + 3}, IM_COL32(255, 255, 255, 255)), dl->AddRect({p.x - 3, p.y - 3}, {p.x + 3, p.y + 3}, IM_COL32(40, 120, 220, 255));
}

static int handle_at(ImVec2 m, float bx[4]) {
    ImVec2 a = to_panel({bx[0], bx[1]}), c = to_panel({bx[0] + bx[2], bx[1] + bx[3]});
    ImVec2 hp[8] = {a, {(a.x + c.x) / 2, a.y}, {c.x, a.y}, {c.x, (a.y + c.y) / 2}, c, {(a.x + c.x) / 2, c.y}, {a.x, c.y}, {a.x, (a.y + c.y) / 2}};
    for (int i = 0; i < 8; i++) if (std::fabs(m.x - hp[i].x) <= 5 && std::fabs(m.y - hp[i].y) <= 5) return i;
    return -1;
}

/* what is under the mouse, topmost first, as elements; hidden and locked ones are not pickable */
static std::vector<std::pair<Sel, std::string>> under(ImVec2 m) {
    std::vector<std::pair<Sel, std::string>> o;
    UiHit hits[64];
    int n = ui_hit(g.proj.theme, cv.scr, m.x, m.y, hits, 64);
    for (int i = 0; i < n; i++) {
        std::string p = node_path(hits[i].node);
        Sel s;
        if (p.empty() || !node_sel(p, s) || g.isLocked(s) || g.isHidden(s)) continue;
        o.push_back({s, p});
    }
    return o;
}

static void set_sel(const std::vector<std::pair<Sel, std::string>> &v) {
    g.sel.clear(), sel_paths.clear();
    for (auto &p : v) g.sel.push_back(p.first), sel_paths.push_back(p.second);
}

static void pick(ImVec2 m, bool add, bool toggle, bool alt) {
    auto u = under(m);
    if (u.empty()) { if (!add && !toggle) g.sel.clear(), sel_paths.clear(); return; }
    size_t at = 0;
    if (alt) { /* through: the one under the one selected */
        for (size_t i = 0; i < u.size(); i++) if (g.selected(u[i].first)) { at = (i + 1) % u.size(); break; }
    }
    std::vector<std::pair<Sel, std::string>> cur;
    for (size_t i = 0; i < g.sel.size(); i++) cur.push_back({g.sel[i], i < sel_paths.size() ? sel_paths[i] : ""});
    if (toggle) {
        bool had = false;
        for (size_t i = 0; i < cur.size(); i++) if (cur[i].first == u[at].first) cur.erase(cur.begin() + (long)i), had = true, i--;
        if (!had) cur.push_back(u[at]);
    } else if (add) {
        if (!g.selected(u[at].first)) cur.push_back(u[at]);
    } else {
        cur = {u[at]};
    }
    set_sel(cur);
}

static void create_at(ImVec2 u0, ImVec2 u1) {
    float x0 = std::min(u0.x, u1.x), y0 = std::min(u0.y, u1.y), w = std::fabs(u1.x - u0.x), h = std::fabs(u1.y - u0.y);
    Sel parent;
    parent.file = g.screen;
    float ox = 0, oy = 0;
    if (g.sel.size() == 1) { /* inside the selected group */
        JV *e = find_el(g.proj, g.sel[0]);
        if (e && takes_children(e->str("type"))) {
            float b[4];
            int n = sel_paths.empty() ? -1 : ui_node_find(g.proj.theme, cv.scr, sel_paths[0].c_str());
            if (n >= 0 && ui_node_box(g.proj.theme, n, b)) {
                parent = g.sel[0];
                ImVec2 o = to_unit({b[0], b[1]});
                ox = o.x, oy = o.y;
            }
        }
    }
    std::string type = CTYPE[new_type];
    JV el = make_element(type, type, g.proj);
    el.set("x", round2(x0 - ox)).set("y", round2(y0 - oy));
    if (w > 2 && h > 2 && el.get("w")) el.set("w", round2(w)).set("h", round2(h));
    if (type == "use" || type == "repeat") {
        auto l = g.proj.list("components");
        if (!l.empty()) el.set("component", g.proj.docs["components/" + l[0]].str("component"));
    }
    Sel made;
    g.proj.begin("Create " + type);
    JV *added = g.proj.doc(parent.file) ? add_element(g.proj, parent, -1, el, &made) : nullptr;
    g.proj.end();
    if (added) g.sel = {made}, sel_paths = {join_ids(made.ids)};
    g.create = -1;
}

static void guides_draw(ImDrawList *dl) {
    for (auto &gd : g.guides) {
        ImVec2 p = to_screen(to_panel(gd.vertical ? ImVec2{gd.at, 0} : ImVec2{0, gd.at}));
        if (gd.vertical) dl->AddLine({p.x, cv.org.y}, {p.x, cv.org.y + cv.size.y}, IM_COL32(60, 200, 220, 200));
        else dl->AddLine({cv.org.x, p.y}, {cv.org.x + cv.size.x, p.y}, IM_COL32(60, 200, 220, 200));
    }
    for (auto &l : lines) {
        ImVec2 p = to_screen(to_panel(l.first ? ImVec2{l.second, 0} : ImVec2{0, l.second}));
        if (l.first) dl->AddLine({p.x, cv.org.y}, {p.x, cv.org.y + cv.size.y}, IM_COL32(255, 80, 200, 220));
        else dl->AddLine({cv.org.x, p.y}, {cv.org.x + cv.size.x, p.y}, IM_COL32(255, 80, 200, 220));
    }
}

static void text_edit_ui() {
    if (!edit_text) return;
    JV *e = find_el(g.proj, text_sel);
    int n = sel_paths.empty() ? -1 : ui_node_find(g.proj.theme, cv.scr, sel_paths[0].c_str());
    float b[4];
    if (!e || n < 0 || !ui_node_box(g.proj.theme, n, b)) { edit_text = false; return; }
    ImGui::SetNextWindowPos({cv.org.x + b[0], cv.org.y + b[1]});
    ImGui::SetNextWindowSize({std::max(b[2], 120.f), 0});
    ImGui::Begin("##textedit", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::SetKeyboardFocusHere();
    char buf[512];
    snprintf(buf, sizeof buf, "%s", text_buf.c_str());
    ImGui::SetNextItemWidth(-1);
    bool enter = ImGui::InputText("##t", buf, sizeof buf, ImGuiInputTextFlags_EnterReturnsTrue);
    text_buf = buf;
    if (enter || (!ImGui::IsItemActive() && ImGui::IsMouseClicked(0))) {
        std::string v = text_buf;
        Sel s = text_sel;
        g.proj.begin("Edit text");
        g.proj.doc(s.file);
        if (JV *te = find_el(g.proj, s)) te->set("text", v);
        g.proj.end();
        edit_text = false;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) edit_text = false;
    ImGui::End();
}

void edit_canvas(ImDrawList *dl) {
    if (!g.proj.theme || cv.scr < 0) return;
    ImGuiIO &io = ImGui::GetIO();
    ImVec2 m = {io.MousePos.x - cv.org.x, io.MousePos.y - cv.org.y}, mu = to_unit(m);
    bool inRuler = g.rulers && (m.x < 16 || m.y < 16);

    /* outline of what is under the mouse, then of the selection */
    if (cv.hovered && mode == None && !inRuler) {
        auto u = under(m);
        if (!u.empty()) {
            int n = ui_node_find(g.proj.theme, cv.scr, u[0].second.c_str());
            float b[4];
            if (n >= 0 && ui_node_box(g.proj.theme, n, b)) dl->AddRect({cv.org.x + b[0], cv.org.y + b[1]}, {cv.org.x + b[0] + b[2], cv.org.y + b[1] + b[3]}, IM_COL32(255, 255, 255, 90));
        }
    }
    float bx[4];
    bool have = sel_box(bx);
    for (auto &p : sel_paths) {
        int n = ui_node_find(g.proj.theme, cv.scr, p.c_str());
        float b[4];
        if (n >= 0 && ui_node_box(g.proj.theme, n, b)) dl->AddRect({cv.org.x + b[0], cv.org.y + b[1]}, {cv.org.x + b[0] + b[2], cv.org.y + b[1] + b[3]}, IM_COL32(80, 170, 255, 255), 0, 0, 1.5f);
    }
    if (have && mode != Make) draw_handles(dl, bx);
    if (g.sel.size() == 1 && !sel_paths.empty()) { /* a stretched element says so, as its w and h are margins */
        JV *se = find_el(g.proj, g.sel[0]);
        std::string st = se ? se->str("stretch") : "";
        if (!st.empty()) {
            const char *t = st == "x" ? "fills width" : st == "y" ? "fills height" : "fills width and height";
            ImVec2 a = to_screen(to_panel({bx[0], bx[1]}));
            ImVec2 sz = ImGui::CalcTextSize(t);
            dl->AddRectFilled({a.x, a.y - sz.y - 4}, {a.x + sz.x + 8, a.y}, IM_COL32(40, 120, 220, 230), 3);
            dl->AddText({a.x + 4, a.y - sz.y - 2}, IM_COL32(255, 255, 255, 255), t);
        }
    }
    guides_draw(dl);

    /* mouse */
    if (cv.hovered && ImGui::IsMouseClicked(0) && !ImGui::IsKeyDown(ImGuiKey_Space) && mode == None) {
        start = m, startU = mu;
        if (inRuler) {
            mode = Guide, new_guide_v = m.y < 16 ? false : true;
            g.guides.push_back({new_guide_v, new_guide_v ? mu.x : mu.y});
        } else if (g.create >= 0) {
            mode = Make, new_type = g.create;
        } else {
            int hd = have && !g.sel.empty() ? handle_at(m, bx) : -1;
            if (hd >= 0) {
                mode = Resize, handle = hd;
                collect_sel_orig();
            } else {
                auto u = under(m);
                bool onSel = false;
                for (auto &x : u) onSel |= g.selected(x.first) && x.first == u[0].first;
                ctrl_marquee = io.KeyCtrl;
                if (!ctrl_marquee && (!onSel || io.KeyShift || io.KeyAlt)) pick(m, io.KeyShift, false, io.KeyAlt);
                if (!g.sel.empty() && !ctrl_marquee && !u.empty()) {
                    mode = Move;
                    collect_sel_orig();
                    sel_box(box0);
                } else {
                    mode = Marquee;
                }
            }
        }
    }
    if (mode != None && ImGui::IsMouseDown(0)) {
        ImVec2 du = {mu.x - startU.x, mu.y - startU.y};
        bool moved = std::fabs(m.x - start.x) + std::fabs(m.y - start.y) > 3;
        if (mode == Move && moved) apply_move(du, g.snap && !io.KeyAlt);
        else if (mode == Resize) { bool box = orig.size() == 1 && (orig[0].snap.get("children") == nullptr) != io.KeyCtrl; /* a group scales what is in it; Ctrl turns that around */
            if (box) apply_resize(du, io.KeyShift, io.KeyAlt); else apply_scale(du, io.KeyShift, io.KeyAlt); }
        else if (mode == Guide) g.guides.back().at = new_guide_v ? mu.x : mu.y;
        else if (mode == Make || mode == Marquee) {
            ImVec2 a = to_screen(start), c = io.MousePos;
            dl->AddRect(a, c, IM_COL32(255, 255, 255, 200));
            dl->AddRectFilled(a, c, IM_COL32(80, 170, 255, 30));
        }
    }
    if (mode != None && ImGui::IsMouseReleased(0)) {
        if (mode == Make) create_at(startU, mu);
        else if (mode == Marquee) {
            if (std::fabs(m.x - start.x) + std::fabs(m.y - start.y) > 4) {
                ImVec2 a = {std::min(start.x, m.x), std::min(start.y, m.y)}, c = {std::max(start.x, m.x), std::max(start.y, m.y)};
                std::vector<std::pair<Sel, std::string>> in, all;
                for (int n = 0; n < 4096; n++) {
                    float b[4];
                    if (!ui_node_box(g.proj.theme, n, b)) continue;
                    if (b[0] >= a.x && b[1] >= a.y && b[0] + b[2] <= c.x && b[1] + b[3] <= c.y) {
                        std::string p = node_path(n);
                        Sel s;
                        if (p.empty() || !node_sel(p, s) || g.isLocked(s) || g.isHidden(s)) continue;
                        bool dup = false;
                        for (auto &x : all) dup |= x.first == s;
                        if (!dup) all.push_back({s, p});
                    }
                }
                /* a group inside the box stands for its children */
                for (auto &x : all) {
                    bool carried = false;
                    for (auto &y : all) carried |= above(y.first, x.first);
                    if (!carried) in.push_back(x);
                }
                if (io.KeyShift || ctrl_marquee) { /* adds to what is selected */
                    for (size_t i = 0; i < g.sel.size(); i++) {
                        bool dup = false;
                        for (auto &x : in) dup |= x.first == g.sel[i];
                        if (!dup) in.push_back({g.sel[i], i < sel_paths.size() ? sel_paths[i] : ""});
                    }
                }
                set_sel(in);
            } else if (ctrl_marquee) {
                pick(start, false, true, false); /* a Ctrl+click toggles */
            } else if (!io.KeyShift) {
                g.sel.clear(), sel_paths.clear();
            }
        } else if (mode == Guide && (m.x < -2 || m.y < -2 || m.x > cv.size.x || m.y > cv.size.y)) {
            g.guides.pop_back();
        }
        mode = None, lines.clear();
    }
    if (cv.hovered && ImGui::IsMouseDoubleClicked(0) && g.sel.size() == 1 && mode == None) {
        JV *e = find_el(g.proj, g.sel[0]);
        if (e && e->str("type") == "text") edit_text = true, text_sel = g.sel[0], text_buf = e->str("text");
    }
    /* drops: an asset makes an image, a component an instance, a binding binds */
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload *pl = ImGui::AcceptDragDropPayload("COMPONENT")) {
            std::string name((const char *)pl->Data);
            JV el = make_element("use", name, g.proj);
            el.set("component", name).set("x", round2(mu.x)).set("y", round2(mu.y));
            Sel parent, made;
            parent.file = g.screen;
            g.proj.begin("Add " + name);
            g.proj.doc(g.screen);
            add_element(g.proj, parent, -1, el, &made);
            g.proj.end();
            g.sel = {made}, sel_paths = {join_ids(made.ids)};
        } else if (const ImGuiPayload *pl2 = ImGui::AcceptDragDropPayload("ASSET")) {
            std::string path((const char *)pl2->Data);
            JV el = make_element("image", "image", g.proj);
            el.set("src", path).set("x", round2(mu.x)).set("y", round2(mu.y));
            Sel parent, made;
            parent.file = g.screen;
            g.proj.begin("Add image");
            g.proj.doc(g.screen);
            add_element(g.proj, parent, -1, el, &made);
            g.proj.end();
            g.sel = {made}, sel_paths = {join_ids(made.ids)};
        } else if (const ImGuiPayload *pl3 = ImGui::AcceptDragDropPayload("BINDING")) {
            std::string name((const char *)pl3->Data);
            auto u = under(m);
            if (!u.empty()) {
                Sel s = u[0].first;
                g.proj.begin("Bind " + name);
                g.proj.doc(s.file);
                if (JV *e = find_el(g.proj, s)) {
                    std::string t = e->str("type");
                    if (t == "text") e->set("text", "{" + name + "}");
                    else if (t == "bar" || t == "arc" || t == "number") e->set("bind", name);
                    else if (t == "image") e->set("bind", name);
                }
                g.proj.end();
            }
        }
        ImGui::EndDragDropTarget();
    }
    text_edit_ui();

    /* keys, when the canvas has the mouse and no field is typing */
    if (cv.hovered && !io.WantTextInput) {
        float step = io.KeyShift ? 8 : 1;
        ImVec2 d = {0, 0};
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) d.x = -step;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) d.x = step;
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) d.y = -step;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) d.y = step;
        if ((d.x != 0 || d.y != 0) && !g.sel.empty()) {
            collect_sel_orig();
            sel_box(box0);
            apply_move(d, false);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Home)) g.fit = true, g.pan = {0, 0};
    }
}
