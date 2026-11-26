#include "project.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>

Project *g_project;

/* ---- the runtime reads the documents, not the disk ---- */
static bool rel_of(const std::string &dir, const char *path, std::string &rel) {
    size_t n = dir.size();
    if (strncmp(path, dir.c_str(), n) != 0 || path[n] != '/') return false;
    rel = path + n + 1;
    return true;
}
static char *read_hook(const char *path, long *len) {
    std::string rel;
    if (!g_project || !rel_of(g_project->dir, path, rel) || !g_project->docs.count(rel)) return nullptr;
    const std::string &t = g_project->text(rel);
    char *m = (char *)SDL_malloc(t.size() + 1);
    memcpy(m, t.data(), t.size());
    m[t.size()] = 0;
    *len = (long)t.size();
    return m;
}
static char **list_hook(const char *dir, int *n) {
    std::string rel;
    if (!g_project || !rel_of(g_project->dir, dir, rel) || (rel != "screens" && rel != "components")) return nullptr;
    std::vector<std::string> names = g_project->list(rel);
    size_t bytes = (names.size() + 1) * sizeof(char *);
    for (auto &s : names) bytes += s.size() + 1;
    char **out = (char **)SDL_malloc(bytes);
    char *at = (char *)(out + names.size() + 1);
    for (size_t i = 0; i < names.size(); i++) out[i] = at, memcpy(at, names[i].c_str(), names[i].size() + 1), at += names[i].size() + 1;
    out[names.size()] = nullptr;
    *n = (int)names.size();
    return out;
}

Project::~Project() {
    if (g_project == this) g_project = nullptr;
    if (theme) ui_theme_free(theme);
}

/* ---- files ---- */
static bool read_file(const std::string &path, std::string &out) {
    size_t n = 0;
    void *d = SDL_LoadFile(path.c_str(), &n);
    if (!d) return false;
    out.assign((const char *)d, n);
    SDL_free(d);
    return true;
}
static bool write_file(const std::string &path, const std::string &text) {
    std::string tmp = path + ".tmp";
    SDL_IOStream *f = SDL_IOFromFile(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = SDL_WriteIO(f, text.data(), text.size()) == text.size();
    ok = SDL_CloseIO(f) && ok;
    return ok && SDL_RenamePath(tmp.c_str(), path.c_str());
}

bool Project::open(const std::string &folder, std::string &err) {
    docs.clear(), disk.clear(), steps.clear(), cache_.clear();
    cursor = 0;
    dir = folder;
    while (dir.size() > 1 && (dir.back() == '/' || dir.back() == '\\')) dir.pop_back();
    std::replace(dir.begin(), dir.end(), '\\', '/');
    std::vector<std::string> files = {"theme.json", "tokens.json", "portraits.json"};
    for (const char *sub : {"screens", "components"}) {
        int n = 0;
        char **l = SDL_GlobDirectory((dir + "/" + sub).c_str(), "*.json", 0, &n);
        for (int i = 0; l && i < n; i++) files.push_back(std::string(sub) + "/" + l[i]);
        SDL_free(l);
    }
    for (auto &rel : files) {
        std::string text, e;
        JV j;
        if (!read_file(dir + "/" + rel, text)) {
            if (rel == "theme.json") return err = dir + ": no theme.json: not a theme folder", false;
            continue;
        }
        if (!jv_parse(text, j, e)) return err = rel + ": " + e, false;
        docs[rel] = std::move(j);
        disk[rel] = text;
    }
    id = docs["theme.json"].str("id");
    g_project = this;
    ui_read_hook = read_hook, ui_list_hook = list_hook;
    stale = true, version++;
    return true;
}

bool Project::create(const std::string &folder, const std::string &id, std::string &err) {
    SDL_CreateDirectory((folder + "/screens").c_str());
    SDL_CreateDirectory((folder + "/components").c_str());
    JV t = JV::obj();
    t.set("schema", 1).set("id", id);
    JV cv = JV::arr(), sf = JV::arr();
    cv.push(320), cv.push(240);
    for (int v : {8, 6, 8, 6}) sf.push(v);
    t.set("canvas", cv), t.set("safe", sf), t.set("fonts", JV::obj());
    JV tok = JV::obj(), toks = JV::obj();
    toks.set("ink", "#f2f6ff").set("panel", "#1c2b52e6").set("edge", "#7f98ff");
    tok.set("tokens", toks);
    JV sc = JV::obj();
    sc.set("screen", "main").set("elements", JV::arr());
    if (!write_file(folder + "/theme.json", jv_dump(t)) || !write_file(folder + "/tokens.json", jv_dump(tok)) || !write_file(folder + "/screens/main.json", jv_dump(sc)))
        return err = "cannot write in " + folder, false;
    return true;
}

const std::string &Project::text(const std::string &rel) {
    auto c = cache_.find(rel);
    if (c != cache_.end()) return c->second;
    static const std::string none;
    auto d = docs.find(rel);
    return d == docs.end() ? none : cache_[rel] = jv_dump(d->second);
}
bool Project::dirty(const std::string &rel) {
    auto d = disk.find(rel);
    if (!docs.count(rel)) return d != disk.end();
    return d == disk.end() || d->second != text(rel);
}
bool Project::anyDirty() {
    for (auto &d : docs) if (dirty(d.first)) return true;
    for (auto &d : disk) if (!docs.count(d.first)) return true;
    return false;
}
std::vector<std::string> Project::list(const std::string &sub) const {
    std::vector<std::string> o;
    for (auto &d : docs) if (d.first.compare(0, sub.size() + 1, sub + "/") == 0) o.push_back(d.first.substr(sub.size() + 1));
    return o; /* std::map: sorted, like the runtime's own listing */
}

bool Project::save(std::string &err) {
    for (auto &d : docs) {
        if (!dirty(d.first)) continue;
        size_t sl = d.first.find('/');
        if (sl != std::string::npos) SDL_CreateDirectory((dir + "/" + d.first.substr(0, sl)).c_str());
        if (!write_file(dir + "/" + d.first, text(d.first))) return err = "cannot write " + d.first, false;
        disk[d.first] = text(d.first);
    }
    for (auto it = disk.begin(); it != disk.end();) {
        if (!docs.count(it->first)) SDL_RemovePath((dir + "/" + it->first).c_str()), it = disk.erase(it);
        else ++it;
    }
    return true;
}

/* ---- edits and history ---- */
void Project::begin(const std::string &label, bool merge) {
    tx_ = new Open;
    tx_->label = label, tx_->merge = merge;
}
void Project::touch(const std::string &rel) {
    if (!tx_ || tx_->ch.count(rel)) return;
    Change c;
    c.rel = rel;
    c.had = docs.count(rel) != 0;
    c.before = c.had ? text(rel) : "";
    tx_->ch[rel] = c;
    tx_->order.push_back(rel);
}
JV *Project::doc(const std::string &rel) {
    auto d = docs.find(rel);
    if (d == docs.end()) return nullptr;
    touch(rel);
    cache_.erase(rel);
    return &d->second;
}
JV *Project::add(const std::string &rel, JV v) {
    touch(rel);
    cache_.erase(rel);
    return &(docs[rel] = std::move(v));
}
void Project::remove(const std::string &rel) {
    touch(rel);
    cache_.erase(rel);
    docs.erase(rel);
}
void Project::end() {
    Open *o = tx_;
    tx_ = nullptr;
    Step s;
    s.label = o->label, s.t = SDL_GetTicks() / 1000.0;
    for (auto &rel : o->order) {
        Change c = o->ch[rel];
        c.has = docs.count(rel) != 0;
        c.after = c.has ? text(rel) : "";
        if (c.had == c.has && c.before == c.after) continue;
        s.ch.push_back(c);
    }
    if (!s.ch.empty()) {
        steps.resize((size_t)cursor);
        if (o->merge && !steps.empty() && steps.back().label == s.label && s.t - steps.back().t < 0.5 && steps.back().ch.size() == s.ch.size()) {
            bool same = true;
            for (size_t i = 0; i < s.ch.size(); i++) same &= steps.back().ch[i].rel == s.ch[i].rel;
            if (same) {
                for (size_t i = 0; i < s.ch.size(); i++) steps.back().ch[i].after = s.ch[i].after, steps.back().ch[i].has = s.ch[i].has;
                steps.back().t = s.t;
                s.ch.clear();
            }
        }
        if (!s.ch.empty()) steps.push_back(s), cursor = (int)steps.size();
        stale = true, version++;
    }
    delete o;
}
void Project::edit(const std::string &label, const std::string &rel, const std::function<void(JV &)> &fn, bool merge) {
    begin(label, merge);
    if (JV *d = doc(rel)) fn(*d);
    end();
}
void Project::apply(const Step &s, bool undo) {
    for (auto &c : s.ch) {
        bool want = undo ? c.had : c.has;
        const std::string &t = undo ? c.before : c.after;
        cache_.erase(c.rel);
        if (!want) { docs.erase(c.rel); continue; }
        JV j;
        std::string e;
        jv_parse(t, j, e);
        docs[c.rel] = std::move(j);
        cache_[c.rel] = t;
    }
    stale = true, version++;
}
bool Project::undo() {
    if (cursor <= 0) return false;
    apply(steps[(size_t)--cursor], true);
    return true;
}
bool Project::redo() {
    if (cursor >= (int)steps.size()) return false;
    apply(steps[(size_t)cursor++], false);
    return true;
}
void Project::jump(int step) {
    step = std::max(0, std::min(step, (int)steps.size()));
    while (cursor > step) undo();
    while (cursor < step) redo();
}

bool Project::rebuild(const UiProvider *p) {
    UiErrors e;
    UiTheme *t = ui_theme_load(dir.c_str(), p, &e);
    errors = e;
    stale = false;
    if (!t) return false;
    std::vector<int> on;
    if (theme) {
        for (int i = 0; i < ui_screen_count(theme); i++) {
            int j = ui_screen_find(t, ui_screen_name(theme, i));
            if (j >= 0 && ui_screen_shown(theme, i)) ui_screen_show(t, j, 1);
        }
        ui_theme_free(theme);
    }
    theme = t;
    return true;
}
