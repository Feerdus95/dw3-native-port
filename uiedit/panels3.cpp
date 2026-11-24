/* Bindings, simulation and the live link */
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include "app.h"

void bindings_panel() {
    if (!panel_begin("Bindings")) return;
    ImGui::TextDisabled("%s: %d bindings", g.sim.manifest.empty() ? "no manifest (assets/ui/bindings.tsv)" : g.sim.manifest.c_str(), (int)g.sim.defs.size());
    ImGui::TextWrapped("Real game data. Drag a name onto a Text (it is inserted as {name}), a Bar or a Number field.");
    static const char *const TY[] = {"?", "number", "text", "image", "list"};
    static char filter[48];
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##f", "filter", filter, sizeof filter);
    for (auto &d : g.sim.defs) {
        if (filter[0] && !strstr(d.name, filter)) continue;
        ImGui::PushID(d.name);
        ImGui::Selectable(d.name);
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("BINDING", d.name, strlen(d.name) + 1);
            ImGui::TextUnformatted(d.name);
            ImGui::EndDragDropSource();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::BeginTooltip();
            ImGui::Text("%s  %s  [%g, %g]", d.name, TY[d.type], d.lo, d.hi);
            ImGui::TextUnformatted(d.desc);
            ImGui::EndTooltip();
        }
        ImGui::PopID();
    }
    panel_end();
}

/* ---- simulation ---- */
static std::string subst(const char *name, const int *idx, int n) {
    std::string k;
    int u = 0;
    for (const char *p = name; *p; p++) {
        if (p[0] == '[' && p[1] == ']' && u < n) k += "[" + std::to_string(idx[u++]) + "]", p++;
        else k += *p;
    }
    return k;
}
static int brackets(const std::string &s) {
    int n = 0;
    for (size_t i = 0; i + 1 < s.size(); i++) n += s[i] == '[' && s[i + 1] == ']';
    return n;
}

static bool control(const UiBindingDef &d, const std::string &key, const char *label) {
    bool ch = false;
    ImGui::PushID(key.c_str());
    if (d.type == UI_T_STR) {
        char b[160];
        auto it = g.sim.str.find(key);
        snprintf(b, sizeof b, "%s", it != g.sim.str.end() ? it->second.c_str() : "");
        ImGui::SetNextItemWidth(200);
        if (ImGui::InputTextWithHint(label, "(default)", b, sizeof b)) {
            if (b[0]) g.sim.str[key] = b;
            else g.sim.str.erase(key);
            ch = true;
        }
    } else if (d.type == UI_T_NUM || d.type == UI_T_LIST) {
        float v = (float)g.sim.getNum(key, d);
        ImGui::SetNextItemWidth(200);
        bool is_int = d.hi - d.lo <= 20 && d.hi == (int)d.hi;
        if (d.hi <= d.lo) {
            if (ImGui::DragFloat(label, &v)) g.sim.num[key] = v, ch = true;
        } else if (is_int) {
            int iv = (int)v;
            if (ImGui::SliderInt(label, &iv, (int)d.lo, (int)d.hi)) g.sim.num[key] = iv, ch = true;
        } else if (ImGui::SliderFloat(label, &v, (float)d.lo, (float)d.hi, "%.0f")) {
            g.sim.num[key] = v, ch = true;
        }
    }
    if (ImGui::IsItemHovered() && d.desc[0]) ImGui::SetTooltip("%s", d.desc);
    ImGui::PopID();
    return ch;
}

static bool draw_def(int di, int *idx, int nidx);

/* the items of a list def, each with the defs that sit directly under it */
static bool draw_list(int di, int *idx, int nidx) {
    const UiBindingDef &d = g.sim.defs[(size_t)di];
    std::string key = subst(d.name, idx, nidx);
    bool ch = control(d, key, (std::string(d.name) + " (count)").c_str());
    int n = std::max(0, std::min((int)d.hi, (int)g.sim.getNum(key, d)));
    std::string pre = std::string(d.name) + "[].";
    for (int i = 0; i < n && nidx < 2; i++) {
        idx[nidx] = i;
        ImGui::PushID(i);
        if (ImGui::TreeNode(("[" + std::to_string(i) + "]").c_str())) {
            for (size_t c = 0; c < g.sim.defs.size(); c++) {
                std::string cn = g.sim.defs[c].name;
                if (cn.compare(0, pre.size(), pre) == 0 && brackets(cn.substr(pre.size())) == 0) ch |= draw_def((int)c, idx, nidx + 1);
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    return ch;
}
static bool draw_def(int di, int *idx, int nidx) {
    const UiBindingDef &d = g.sim.defs[(size_t)di];
    if (d.type == UI_T_LIST) return draw_list(di, idx, nidx);
    std::string nm = d.name;
    std::string shown = nidx == 0 ? nm : nm.substr(nm.rfind('.') == std::string::npos ? 0 : nm.rfind('.') + 1); /* full name at the top: "hp" alone is ambiguous */
    return control(d, subst(d.name, idx, nidx), shown.c_str());
}

static std::string sim_dir() { return g.proj.dir + "/sim"; }

static bool playing_script;
static double script_t;
static JV script;

static void script_step(double dt) {
    if (!playing_script) return;
    script_t += dt;
    const JV *keys = script.get("keys");
    if (!keys || keys->a.size() < 2) { playing_script = false; return; }
    double end = keys->a.back().num("t");
    if (script_t > end) { if (script.get("loop") && script.get("loop")->b) script_t = fmod(script_t, std::max(0.001, end)); else { script_t = end, playing_script = false; } }
    for (size_t i = 0; i + 1 < keys->a.size(); i++) {
        const JV &a = keys->a[i], &b = keys->a[i + 1];
        if (script_t < a.num("t") || script_t > b.num("t")) continue;
        double f = (script_t - a.num("t")) / std::max(0.0001, b.num("t") - a.num("t"));
        const JV *va = a.get("values"), *vb = b.get("values");
        if (!va || !vb) continue;
        for (auto &p : vb->o) {
            const JV *x = va->get(p.first);
            if (x && x->isNum() && p.second.isNum()) g.sim.num[p.first] = x->n + (p.second.n - x->n) * f;
        }
        g.proj.stale = true;
    }
}

void sim_panel() {
    if (!panel_begin("Simulation")) return;
    if (!g.open) { panel_end(); return; }
    script_step(ImGui::GetIO().DeltaTime);
    if (g.sim.live) ImGui::TextColored({.4f, 1, .5f, 1}, "values from the running game (Live)");
    static char name[40] = "scenario";
    ImGui::SetNextItemWidth(140);
    ImGui::InputText("##sn", name, sizeof name);
    ImGui::SameLine();
    if (ImGui::Button("Save")) {
        SDL_CreateDirectory(sim_dir().c_str());
        JV j = JV::obj();
        j.set("values", g.sim.toJson());
        std::string t = jv_dump(j);
        SDL_SaveFile((sim_dir() + "/" + name + ".json").c_str(), t.data(), t.size());
        g.setStatus(std::string("saved sim/") + name + ".json");
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset")) g.sim.reset(), g.proj.stale = true;
    int n = 0;
    char **l = SDL_GlobDirectory(sim_dir().c_str(), "*.json", 0, &n);
    for (int i = 0; l && i < n; i++) {
        ImGui::PushID(i);
        if (ImGui::SmallButton(l[i])) {
            size_t sz = 0;
            void *d = SDL_LoadFile((sim_dir() + "/" + l[i]).c_str(), &sz);
            JV j;
            std::string e;
            if (d && jv_parse(std::string((const char *)d, sz), j, e)) {
                if (j.get("values")) g.sim.fromJson(*j.get("values"));
                if (j.get("keys")) script = j, script_t = 0, playing_script = true;
                g.proj.stale = true;
                snprintf(name, sizeof name, "%.*s", (int)strlen(l[i]) - 5, l[i]);
            }
            SDL_free(d);
        }
        ImGui::PopID();
        ImGui::SameLine();
    }
    SDL_free(l);
    ImGui::NewLine();
    /* a scripted scenario: keyframes of the current values over time */
    if (ImGui::TreeNode("Script (keyframes over time)")) {
        static float t = 0;
        static JV keys = JV::arr();
        ImGui::SetNextItemWidth(80), ImGui::DragFloat("t (s)", &t, 0.1f, 0, 600);
        ImGui::SameLine();
        if (ImGui::Button("Add keyframe with the current values")) {
            JV k = JV::obj();
            k.set("t", t).set("values", g.sim.toJson());
            keys.push(k);
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear")) keys = JV::arr();
        ImGui::Text("%d keyframes", (int)keys.a.size());
        static bool loop = false;
        ImGui::Checkbox("loop", &loop);
        ImGui::SameLine();
        if (ImGui::Button("Play") && keys.a.size() >= 2) {
            script = JV::obj();
            script.set("keys", keys).set("loop", loop);
            script_t = 0, playing_script = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Stop")) playing_script = false;
        ImGui::SameLine();
        if (ImGui::Button("Save script") && keys.a.size() >= 2) {
            JV j = JV::obj();
            j.set("keys", keys).set("loop", loop);
            SDL_CreateDirectory(sim_dir().c_str());
            std::string tx = jv_dump(j);
            SDL_SaveFile((sim_dir() + "/" + name + ".json").c_str(), tx.data(), tx.size());
        }
        ImGui::TreePop();
    }
    ImGui::Separator();
    bool ch = false;
    int idx[2] = {0, 0};
    for (size_t i = 0; i < g.sim.defs.size(); i++) {
        std::string nm = g.sim.defs[i].name;
        if (nm.find("[]") != std::string::npos) continue;
        /* a group header per first word */
        ch |= draw_def((int)i, idx, 0);
    }
    if (ch) g.proj.stale = true;
    panel_end();
}
