#include "sim.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <sstream>

static int type_of(const std::string &s) {
    return s == "number" ? UI_T_NUM : s == "text" ? UI_T_STR : s == "image" ? UI_T_IMG : s == "list" ? UI_T_LIST : 0;
}

bool Sim::load(const std::string &tsv) {
    defs.clear(), store_.clear();
    std::istringstream in(tsv);
    std::string line;
    std::vector<std::vector<std::string>> rows;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> f;
        size_t a = 0;
        for (;;) {
            size_t b = line.find('\t', a);
            f.push_back(line.substr(a, b == std::string::npos ? b : b - a));
            if (b == std::string::npos) break;
            a = b + 1;
        }
        if (f.size() >= 4 && type_of(f[1])) rows.push_back(f);
    }
    store_.reserve(rows.size() * 2);
    for (auto &f : rows) {
        UiBindingDef d{};
        store_.push_back(f[0]);
        d.name = store_.back().c_str();
        d.type = type_of(f[1]);
        d.lo = atof(f[2].c_str()), d.hi = atof(f[3].c_str());
        store_.push_back(f.size() > 4 ? f[4] : "");
        d.desc = store_.back().c_str();
        defs.push_back(d);
    }
    reset();
    return !defs.empty();
}
bool Sim::loadFile(const std::string &path) {
    size_t n = 0;
    void *d = SDL_LoadFile(path.c_str(), &n);
    if (!d) return false;
    manifest = path;
    bool ok = load(std::string((const char *)d, n));
    SDL_free(d);
    return ok;
}

int Sim::find(const std::string &name) const {
    for (size_t i = 0; i < defs.size(); i++) if (name == defs[i].name) return (int)i;
    return -1;
}

/* "a.list[].b[].c" with indices {2,1} -> "a.list[2].b[1].c" */
static std::string key_of(const char *name, const int idx[2]) {
    std::string k;
    int n = 0;
    for (const char *p = name; *p; p++) {
        if (p[0] == '[' && p[1] == ']') k += "[" + std::to_string(idx[n < 2 ? n : 1]) + "]", n++, p++;
        else k += *p;
    }
    return k;
}

double Sim::getNum(const std::string &key, const UiBindingDef &d) const {
    auto it = num.find(key);
    if (it != num.end()) return it->second;
    if (d.type == UI_T_LIST) return d.hi;
    std::string n = d.name;
    /* the report shows one moment of the game, so everything in it can be seen: the cursors on the first partner, its level and third Digimon gone up */
    if (key == "report.partner[0].selected" || key == "message.arrow") return 1;
    if (n == "report.partner[].selected") return 0;
    if (n == "report.partner[].slot_sel") return key == "report.partner[0].slot_sel" ? 2 : -1;
    if (key == "report.partner[0].level_blink" || key == "report.partner[0].slot2_blink") return d.hi;
    for (const char *on : {"enabled", "_on", "fade", "header", "footer"}) {
        size_t l = strlen(on);
        if (n.size() >= l && n.compare(n.size() - l, l, on) == 0) return d.hi;
    }
    if (n.size() >= 5 && n.compare(n.size() - 5, 5, "blink") == 0) return d.lo; /* a flash is an event: off until asked for */
    return (double)(long)((d.lo + d.hi) / 2);
}
int Sim::count(const std::string &name) const {
    int i = find(name);
    return i < 0 ? 0 : (int)getNum(name, defs[(size_t)i]);
}

static int sim_get(void *ctx, int id, const int idx[2], UiValue *out) {
    Sim *s = (Sim *)ctx;
    if (id < 0 || id >= (int)s->defs.size()) return 0;
    const UiBindingDef &d = s->defs[(size_t)id];
    std::string k = key_of(d.name, idx);
    out->type = d.type == UI_T_LIST ? UI_T_NUM : d.type;
    if (d.type == UI_T_STR) {
        auto it = s->str.find(k);
        static thread_local std::string hold[8];
        static thread_local int at;
        std::string &h = hold[at++ & 7];
        if (it != s->str.end()) h = it->second;
        else {
            size_t dot = std::string(d.name).rfind('.');
            h = std::string(d.name).substr(dot == std::string::npos ? 0 : dot + 1);
            if (!h.empty()) h[0] = (char)toupper((unsigned char)h[0]);
            if (idx[0] && strstr(d.name, "[]")) h += " " + std::to_string(idx[0] + 1);
            for (auto &w : {std::make_pair("hp_label", "HP"), std::make_pair("mp_label", "MP"), std::make_pair("count_label", "Qty"), std::make_pair("level_label", "Lv"),
                            std::make_pair("lv_label", "Lv"), std::make_pair("exp_label", "EXP")}) {
                if (h.size() && std::string(d.name).find(w.first) != std::string::npos) h = w.second;
            }
        }
        for (auto &w : {std::make_pair("level", "25"), std::make_pair(".exp", "15117"), std::make_pair("dv_left", "40"), std::make_pair("dv_gain", "10 / 50")}) { /* real-sized numbers, not the binding's word */
            std::string n = d.name;
            size_t l = strlen(w.first);
            if (it == s->str.end() && n.size() >= l && n.compare(n.size() - l, l, w.first) == 0) h = w.second;
        }
        out->str = h.c_str();
        return 1;
    }
    if (d.type == UI_T_IMG) return out->type = 0, 0;
    out->num = s->getNum(k, d);
    return 1;
}
UiProvider Sim::provider() {
    UiProvider p{};
    p.defs = defs.data(), p.ndefs = (int)defs.size(), p.get = sim_get, p.ctx = this;
    return p;
}
void Sim::reset() {
    num.clear(), str.clear();
}
JV Sim::toJson() const {
    JV j = JV::obj();
    for (auto &p : num) j.set(p.first, p.second);
    for (auto &p : str) j.set(p.first, p.second);
    return j;
}
void Sim::fromJson(const JV &j) {
    reset();
    for (auto &p : j.o) {
        if (p.second.isNum()) num[p.first] = p.second.n;
        else if (p.second.isStr()) str[p.first] = p.second.s;
    }
}

bool shown_with(const char *screen, const char *other) {
    /* platform/ui_battle.c: the report's background and header, and its messages, are screens of their own */
    return !strcmp(screen, "battle_report") && (!strcmp(other, "battle_back") || !strcmp(other, "battle_message"));
}
