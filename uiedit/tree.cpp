#include "tree.h"
#include <algorithm>
#include <cstring>

JV *elements_of(JV &doc) {
    JV *e = doc.get("elements");
    return e && e->isArr() ? e : nullptr;
}
bool takes_children(const std::string &t) {
    return t == "group" || t == "rect" || t == "shape" || t == "nine";
}
JV *children_of(JV &el, bool create) {
    JV *c = el.get("children");
    if (c && c->isArr()) return c;
    if (!create) return nullptr;
    return el.set("children", JV::arr()).get("children");
}
static JV *by_id(JV *list, const std::string &id) {
    if (!list) return nullptr;
    for (auto &e : list->a) if (e.isObj() && e.str("id") == id) return &e;
    return nullptr;
}
JV *find_el(Project &p, const Sel &s) {
    auto d = p.docs.find(s.file);
    if (d == p.docs.end()) return nullptr;
    JV *list = elements_of(d->second), *el = nullptr;
    for (auto &id : s.ids) {
        el = by_id(list, id);
        if (!el) return nullptr;
        list = children_of(*el);
    }
    return el;
}
JV *list_of(Project &p, const Sel &s, int *index) {
    auto d = p.docs.find(s.file);
    if (d == p.docs.end() || s.ids.empty()) return nullptr;
    JV *list = elements_of(d->second);
    for (size_t i = 0; i + 1 < s.ids.size(); i++) {
        JV *el = by_id(list, s.ids[i]);
        list = el ? children_of(*el) : nullptr;
    }
    JV *el = by_id(list, s.ids.back());
    if (!el) return nullptr;
    if (index) *index = (int)(el - list->a.data());
    return list;
}
JV *component_doc(Project &p, const std::string &name, std::string *file) {
    for (auto &d : p.docs) {
        if (d.first.compare(0, 11, "components/") == 0 && d.second.str("component") == name) {
            if (file) *file = d.first;
            return &d.second;
        }
    }
    return nullptr;
}
std::vector<std::string> flatten_ids(const std::string &path) {
    std::vector<std::string> o;
    size_t a = 0;
    while (a <= path.size()) {
        size_t b = path.find('/', a);
        if (b == std::string::npos) b = path.size();
        if (b > a) o.push_back(path.substr(a, b - a));
        a = b + 1;
    }
    return o;
}
std::string join_ids(const std::vector<std::string> &ids) {
    std::string o;
    for (auto &i : ids) o += (o.empty() ? "" : "/") + i;
    return o;
}

bool locate(Project &p, const std::string &screenFile, const std::string &nodePath, Sel &out) {
    auto d = p.docs.find(screenFile);
    if (d == p.docs.end()) return false;
    std::vector<std::string> ids = flatten_ids(nodePath);
    JV *list = elements_of(d->second);
    std::string item_of; /* a repeat's id when its item (id + index) comes next */
    out.file = screenFile, out.ids.clear();
    for (size_t i = 0; i < ids.size(); i++) {
        if (!item_of.empty()) { /* the item node: the repeat's component's elements are under it */
            if (ids[i].compare(0, item_of.size(), item_of) != 0) return false;
            Sel rep = out;
            JV *r = find_el(p, rep);
            std::string f;
            JV *c = r ? component_doc(p, r->str("component"), &f) : nullptr;
            if (!c) return false;
            out.file = f, out.ids.clear(), list = elements_of(*c), item_of.clear();
            continue;
        }
        JV *el = by_id(list, ids[i]);
        if (!el) return false;
        out.ids.push_back(ids[i]);
        std::string type = el->str("type");
        if ((type == "use" || type == "repeat") && i + 1 < ids.size()) {
            std::string f;
            JV *c = component_doc(p, el->str("component"), &f);
            if (!c) return false;
            if (type == "repeat") { item_of = ids[i]; continue; }
            out.file = f, out.ids.clear(), list = elements_of(*c);
            continue;
        }
        list = children_of(*el);
    }
    return !out.ids.empty() && item_of.empty();
}

/* ---- making and moving ---- */
std::string unique_id(const JV &list, const std::string &base) {
    auto used = [&](const std::string &id) {
        for (auto &e : list.a) if (e.str("id") == id) return true;
        return false;
    };
    if (!used(base)) return base;
    std::string stem = base;
    while (!stem.empty() && isdigit((unsigned char)stem.back())) stem.pop_back();
    for (int n = 2;; n++) {
        std::string id = stem + std::to_string(n);
        if (!used(id)) return id;
    }
}

JV make_element(const std::string &type, const std::string &id, Project &p) {
    JV e = JV::obj();
    e.set("type", type).set("id", id);
    auto font = [&] {
        const JV *f = p.docs["theme.json"].get("fonts");
        return f && !f->o.empty() ? f->o[0].first : std::string("main");
    };
    e.set("x", 0).set("y", 0);
    if (type == "group") e.set("w", 100).set("h", 60).set("children", JV::arr());
    else if (type == "rect") e.set("w", 80).set("h", 30).set("fill", "$ink");
    else if (type == "shape") e.set("preset", "cut-corner").set("cut", 6).set("w", 100).set("h", 30).set("fill", "$panel").set("border", [] { JV b = JV::arr(); b.push(1), b.push("$edge"); return b; }());
    else if (type == "line") e.set("to", [] { JV b = JV::arr(); b.push(60), b.push(0); return b; }()).set("width", 1).set("color", "$edge");
    else if (type == "image") e.set("w", 32).set("h", 32).set("src", "");
    else if (type == "nine") e.set("w", 64).set("h", 32).set("src", ""); /* the theme fails to load until a file is chosen: the canvas says so */
    else if (type == "bar") e.set("w", 100).set("h", 8).set("bind", "").set("max", "").set("fill", "$edge").set("track", "#000000");
    else if (type == "arc") e.set("w", 40).set("h", 40).set("bind", "").set("max", "").set("fill", "$edge").set("track", "#000000");
    else if (type == "text") e.set("w", 100).set("h", 14).set("text", "Text").set("font", font()).set("size", 10).set("color", "$ink");
    else if (type == "number") e.set("w", 60).set("h", 14).set("bind", "").set("font", font()).set("size", 10).set("color", "$ink");
    else if (type == "use") e.set("component", "");
    else if (type == "repeat") e.set("w", 100).set("h", 60).set("list", "").set("component", "").set("max", 3);
    return e;
}

JV *add_element(Project &p, const Sel &parent, int at, JV el, Sel *made) {
    JV *list;
    if (parent.ids.empty()) {
        JV *d = p.doc(parent.file);
        if (!d) return nullptr;
        list = elements_of(*d);
        if (!list) list = &d->set("elements", JV::arr());
    } else {
        p.doc(parent.file);
        JV *pe = find_el(p, parent);
        if (!pe || !takes_children(pe->str("type"))) return nullptr;
        list = children_of(*pe, true);
    }
    std::string id = unique_id(*list, el.str("id"));
    el.set("id", id);
    if (at < 0 || at > (int)list->a.size()) at = (int)list->a.size();
    list->a.insert(list->a.begin() + at, std::move(el));
    if (made) *made = parent, made->ids.push_back(id);
    return &list->a[(size_t)at];
}

bool remove_element(Project &p, const Sel &s) {
    p.doc(s.file);
    int at;
    JV *list = list_of(p, s, &at);
    if (!list) return false;
    list->a.erase(list->a.begin() + at);
    return true;
}

bool move_element(Project &p, const Sel &s, const Sel &to, int at, Sel *now) {
    if (s.file != to.file) return false;
    if (to.ids.size() >= s.ids.size() && std::equal(s.ids.begin(), s.ids.end(), to.ids.begin())) return false; /* into itself */
    p.doc(s.file);
    int from;
    JV *list = list_of(p, s, &from);
    if (!list) return false;
    JV el = list->a[(size_t)from];
    list->a.erase(list->a.begin() + from);
    JV *dst;
    if (to.ids.empty()) {
        dst = elements_of(*p.doc(to.file));
    } else {
        JV *pe = find_el(p, to);
        dst = pe && takes_children(pe->str("type")) ? children_of(*pe, true) : nullptr;
    }
    if (!dst) return false;
    if (dst == list && at > from) at--;
    el.set("id", unique_id(*dst, el.str("id")));
    if (at < 0 || at > (int)dst->a.size()) at = (int)dst->a.size();
    if (now) *now = to, now->ids.push_back(el.str("id"));
    dst->a.insert(dst->a.begin() + at, std::move(el));
    return true;
}

bool group_elements(Project &p, const std::vector<Sel> &sel, Sel *made) {
    if (sel.empty()) return false;
    for (auto &s : sel) if (s.file != sel[0].file || s.ids.size() != sel[0].ids.size() || !std::equal(s.ids.begin(), s.ids.end() - 1, sel[0].ids.begin())) return false;
    p.doc(sel[0].file);
    int at0 = 1 << 30;
    JV *list = nullptr;
    std::vector<int> idx;
    for (auto &s : sel) {
        int i;
        list = list_of(p, s, &i);
        if (!list) return false;
        idx.push_back(i), at0 = std::min(at0, i);
    }
    JV grp = make_element("group", "group", p);
    grp.erase("w"), grp.erase("h");
    JV *kids = children_of(grp, true);
    std::vector<int> order = idx;
    std::sort(order.begin(), order.end());
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i : order) {
        const JV &e = list->a[(size_t)i];
        x0 = std::min<float>(x0, (float)e.num("x")), y0 = std::min<float>(y0, (float)e.num("y"));
        x1 = std::max<float>(x1, (float)(e.num("x") + e.num("w"))), y1 = std::max<float>(y1, (float)(e.num("y") + e.num("h")));
    }
    for (int i : order) {
        JV e = list->a[(size_t)i];
        e.set("x", e.num("x") - x0).set("y", e.num("y") - y0);
        kids->push(std::move(e));
    }
    grp.set("x", x0).set("y", y0).set("w", x1 - x0).set("h", y1 - y0);
    for (size_t k = order.size(); k-- > 0;) list->a.erase(list->a.begin() + order[k]);
    grp.set("id", unique_id(*list, "group"));
    if (made) *made = sel[0], made->ids.back() = grp.str("id");
    list->a.insert(list->a.begin() + std::min<int>(at0, (int)list->a.size()), std::move(grp));
    return true;
}

bool ungroup_element(Project &p, const Sel &s) {
    p.doc(s.file);
    int at;
    JV *list = list_of(p, s, &at);
    if (!list) return false;
    JV g = list->a[(size_t)at];
    JV *kids = children_of(g);
    if (g.str("type") != "group" || !kids) return false;
    std::vector<JV> out = kids->a;
    list->a.erase(list->a.begin() + at);
    for (size_t i = 0; i < out.size(); i++) {
        out[i].set("x", out[i].num("x") + g.num("x")).set("y", out[i].num("y") + g.num("y"));
        out[i].set("id", unique_id(*list, out[i].str("id")));
        list->a.insert(list->a.begin() + at + (long)i, out[i]);
    }
    return true;
}
