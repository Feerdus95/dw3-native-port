#include "canvas.h"
#include <SDL3/SDL.h>
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>
#include <array>
#include <cmath>
#include <map>
#include <cstring>
extern "C" {
#include "../platform/stb/stb_image.h"
}

CView cv;
std::vector<std::string> sel_paths;

/* the framebuffer the runtime draws into, shown as an image */
#define GLF(X) X(glGenFramebuffers) X(glBindFramebuffer) X(glFramebufferTexture2D) X(glDeleteFramebuffers) X(glGenTextures) X(glBindTexture) \
    X(glTexImage2D) X(glTexParameteri) X(glDeleteTextures) X(glViewport) X(glClearColor) X(glClear) X(glBlendFuncSeparate) X(glGetIntegerv)
#define X(f) static __typeof__(f) *p_##f;
GLF(X)
#undef X
static unsigned fbo, ftex;
static int fw, fh, warm;
static UiDrawList dl;
static bool loaded;

void canvas_init() {
#define X(f) p_##f = (__typeof__(f) *)SDL_GL_GetProcAddress(#f);
    GLF(X)
#undef X
    ui_drawlist_init(&dl, 1 << 18, 1024);
    ui_gl_init();
    loaded = true;
}
void canvas_viewport(int w, int h) {
    p_glBindFramebuffer(GL_FRAMEBUFFER, 0);
    p_glViewport(0, 0, w, h);
    p_glClearColor(0.1f, 0.1f, 0.12f, 1);
    p_glClear(GL_COLOR_BUFFER_BIT);
}
void canvas_shutdown() {
    if (fbo) p_glDeleteFramebuffers(1, &fbo), p_glDeleteTextures(1, &ftex);
    if (g.bgTex) p_glDeleteTextures(1, &g.bgTex);
    ui_drawlist_free(&dl);
    ui_gl_shutdown();
}

static void ensure(int w, int h) {
    if (fbo && w == fw && h == fh) return;
    if (fbo) p_glDeleteFramebuffers(1, &fbo), p_glDeleteTextures(1, &ftex);
    fw = w, fh = h;
    p_glGenTextures(1, &ftex);
    p_glBindTexture(GL_TEXTURE_2D, ftex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    p_glGenFramebuffers(1, &fbo);
    p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ftex, 0);
}

/* the file dialog answers later, maybe from another thread: the toolbar loads it on the next frame */
static char s_picked_path[1024];
static SDL_AtomicInt s_has_pick;
static void SDLCALL bg_picked(void *, const char *const *files, int) {
    if (files && files[0]) SDL_strlcpy(s_picked_path, files[0], sizeof s_picked_path), SDL_SetAtomicInt(&s_has_pick, 1);
}

bool bg_load(const std::string &path) {
    int w, h, n;
    unsigned char *px = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!px) return false;
    if (!g.bgTex) p_glGenTextures(1, &g.bgTex);
    p_glBindTexture(GL_TEXTURE_2D, g.bgTex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(px);
    g.bgW = w, g.bgH = h, g.bgPath = path, g.bg = 2;
    return true;
}

unsigned tex_update(unsigned tex, const unsigned char *rgba, int w, int h) {
    if (!tex) p_glGenTextures(1, &tex);
    p_glBindTexture(GL_TEXTURE_2D, tex);
    p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return tex;
}

static std::map<std::string, std::array<unsigned, 3>> s_thumbs;
unsigned thumb(const std::string &path, int *w, int *h) {
    auto it = s_thumbs.find(path);
    if (it == s_thumbs.end()) {
        int iw, ih, n;
        unsigned char *px = stbi_load(path.c_str(), &iw, &ih, &n, 4);
        std::array<unsigned, 3> e{0, 0, 0};
        if (px) {
            p_glGenTextures(1, &e[0]);
            p_glBindTexture(GL_TEXTURE_2D, e[0]);
            p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, iw, ih, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
            p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            e[1] = (unsigned)iw, e[2] = (unsigned)ih;
            stbi_image_free(px);
        }
        it = s_thumbs.emplace(path, e).first;
    }
    if (w) *w = (int)it->second[1];
    if (h) *h = (int)it->second[2];
    return it->second[0];
}
void thumbs_drop() {
    for (auto &t : s_thumbs) if (t.second[0]) p_glDeleteTextures(1, &t.second[0]);
    s_thumbs.clear();
}

static void premul(const ImDrawList *, const ImDrawCmd *) { p_glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); }
static void normal(const ImDrawList *, const ImDrawCmd *) { p_glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA); }

static float screen_ch() {
    const JV *s = g.proj.docs.count(g.screen) ? &g.proj.docs[g.screen] : nullptr;
    const JV *c = s ? s->get("canvas") : nullptr;
    if (!c) c = g.proj.docs["theme.json"].get("canvas");
    return c && c->isArr() && c->a.size() > 1 ? (float)c->a[1].n : 240.f;
}

/* the screen's name is its "screen" key, not its file's */
static int screen_of_file() {
    if (!g.proj.theme || !g.proj.docs.count(g.screen)) return -1;
    return ui_screen_find(g.proj.theme, g.proj.docs[g.screen].str("screen").c_str());
}

static void rebuild_if_stale() {
    if (!g.proj.stale) return;
    UiProvider p = g.sim.provider();
    if (g.proj.rebuild(&p)) warm = 4;
}

static void checker(ImDrawList *dl, ImVec2 a, ImVec2 b) {
    dl->AddRectFilled(a, b, IM_COL32(40, 42, 48, 255));
    for (float y = a.y; y < b.y; y += 16)
        for (float x = a.x + (((int)((y - a.y) / 16)) & 1) * 16; x < b.x; x += 32) dl->AddRectFilled({x, y}, {std::min(x + 16, b.x), std::min(y + 16, b.y)}, IM_COL32(52, 55, 62, 255));
}

static void toolbar() {
    ImGui::TextDisabled("View");
    ImGui::SameLine(), ImGui::SetNextItemWidth(70);
    ImGui::Combo("##asp", &g.aspect, "4:3\0" "16:9\0");
    tip("Screen shape to preview: 4:3 (original) or 16:9 (widescreen)");
    ImGui::SameLine();
    if (ImGui::Button("Fit")) g.fit = true, g.pan = {0, 0};
    tip("Fit the screen in the canvas (Home)");
    ImGui::SameLine(), ImGui::SetNextItemWidth(90);
    float pct = g.zoom * 100;
    if (ImGui::DragFloat("##z", &pct, 5, 10, 1600, "%.0f%%")) g.zoom = pct / 100, g.fit = false;
    tip("Zoom: drag, or Ctrl+wheel over the canvas");
    ImGui::SameLine(), ImGui::Checkbox("Grid", &g.grid);
    tip("Show a grid of 8 units");
    ImGui::SameLine(), ImGui::Checkbox("Snap", &g.snap);
    tip("Moving and resizing snaps to other elements, the screen edges, the centre and your guides");
    ImGui::SameLine(), ImGui::Checkbox("Rulers", &g.rulers);
    tip("Rulers in screen units. Units are the game's own: the same numbers the JSON uses");
    ImGui::SameLine(), ImGui::SetNextItemWidth(130);
    ImGui::Combo("##bg", &g.bg, "No background\0Checker\0Screenshot\0");
    tip("What is behind the screen. 'Screenshot' lays a game capture under it to line things up (Load capture..., e.g. an F12 shot from build/screenshots)");
    if (g.bg == 2) {
        ImGui::SameLine();
        if (ImGui::Button("Load capture...")) {
            static const SDL_DialogFileFilter F[] = {{"Pictures", "png;bmp;jpg"}};

            SDL_ShowOpenFileDialog(bg_picked, NULL, NULL, F, 1, NULL, false);
        }
        if (SDL_GetAtomicInt(&s_has_pick) && SDL_SetAtomicInt(&s_has_pick, 0) && !bg_load(s_picked_path)) g.setStatus("That picture could not be read");
    }
    ImGui::SameLine(), ImGui::Checkbox("Animate", &g.playing);
    tip("Run animations and transitions (F5). Off freezes the screen so you can edit a moment of it");
    ImGui::SameLine();
    if (ImGui::Button("Replay show") && g.proj.theme) {
        int s = screen_of_file();
        ui_screen_show(g.proj.theme, s, 0), ui_screen_show(g.proj.theme, s, 1);
    }
    tip("Play the screen's opening animation again");
    static const char *const T[] = {"group", "rect", "shape", "line", "image", "nine", "bar", "arc", "text", "number", "use", "repeat"};
    static const char *const L[] = {"Group", "Box", "Shape", "Line", "Image", "9-slice", "Bar", "Arc", "Text", "Number", "Component", "List"};
    static const char *const D[] = {"An empty container: move several elements together, clip or lay them out", "A filled rectangle", "A panel with cut corners, a border and a fill", "A straight line", "A picture from the Assets tab", "A picture that stretches without distorting its corners (panel frames)", "A bar that fills with a value: HP, gauges", "A circular gauge", "A text, fixed or with {binding} values inside", "A number from the game, e.g. HP", "A reusable piece from the Components tab", "A component repeated for each row of a game list (menu rows, party slots)"};
    (void)T;
    ImGui::TextDisabled("Add");
    for (int i = 0; i < 12; i++) {
        ImGui::SameLine();
        bool on = g.create == i;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::SmallButton(L[i])) g.create = on ? -1 : i;
        if (on) ImGui::PopStyleColor();
        tip((std::string(D[i]) + ".\nThen drag on the canvas to draw it.").c_str());
    }
}

static void rulers_draw(ImDrawList *d) {
    if (!g.rulers) return;
    const float R = 16;
    ImVec2 o = cv.org, s = cv.size;
    d->AddRectFilled(o, {o.x + s.x, o.y + R}, IM_COL32(30, 30, 34, 255));
    d->AddRectFilled(o, {o.x + R, o.y + s.y}, IM_COL32(30, 30, 34, 255));
    float step = 10;
    while (step * cv.k < 40) step *= 2;
    for (float u = std::floor(-cv.v.x / cv.k / step) * step; to_panel({u, 0}).x < s.x; u += step) {
        float px = to_panel({u, 0}).x;
        if (px < R) continue;
        d->AddLine({o.x + px, o.y}, {o.x + px, o.y + R}, IM_COL32(150, 150, 160, 255));
        char b[16];
        snprintf(b, sizeof b, "%g", u);
        d->AddText({o.x + px + 2, o.y}, IM_COL32(170, 170, 180, 255), b);
    }
    for (float u = std::floor(-cv.v.y / cv.k / step) * step; to_panel({0, u}).y < s.y; u += step) {
        float py = to_panel({0, u}).y;
        if (py < R) continue;
        d->AddLine({o.x, o.y + py}, {o.x + R, o.y + py}, IM_COL32(150, 150, 160, 255));
        char b[16];
        snprintf(b, sizeof b, "%g", u);
        d->AddText({o.x, o.y + py + 1}, IM_COL32(170, 170, 180, 255), b);
    }
}

void canvas_panel() {
    ImGui::Begin("Canvas", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    toolbar();
    ImVec2 avail = ImGui::GetContentRegionAvail();
    int w = std::max(16, (int)avail.x), h = std::max(16, (int)avail.y);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    if (!g.open) {
        ImGui::Dummy({0, 40});
        ImGui::TextWrapped("No theme open.");
        if (ImGui::Button("Open theme folder...")) open_theme_dialog();
        ImGui::SameLine();
        if (ImGui::Button("New theme...")) new_theme_dialog();
        ImGui::SameLine();
        if (ImGui::Button("Quick guide")) g_help = true;
        ImGui::End();
        return;
    }
    rebuild_if_stale();
    ensure(w, h);
    int scr = screen_of_file();
    cv.scr = scr, cv.org = p0, cv.size = {(float)w, (float)h}, cv.ch = screen_ch();
    float asp = g.aspect ? 16.f / 9 : 4.f / 3;
    if (g.fit) g.zoom = std::min(w / (cv.ch * asp), h / cv.ch) * 0.94f / 1.f;
    cv.k = g.zoom;
    cv.v.h = cv.k * cv.ch, cv.v.w = cv.v.h * asp;
    cv.v.x = std::floor((w - cv.v.w) / 2 + g.pan.x), cv.v.y = std::floor((h - cv.v.h) / 2 + g.pan.y);
    cv.v.win_w = w, cv.v.win_h = h, cv.v.wide = g.aspect;

    /* the runtime draws the screen into the framebuffer */
    if (g.proj.theme && scr >= 0) {
        for (int i = 0; i < ui_screen_count(g.proj.theme); i++) {
            int on = i == scr || shown_with(ui_screen_name(g.proj.theme, scr), ui_screen_name(g.proj.theme, i));
            if (ui_screen_shown(g.proj.theme, i) != on) ui_screen_show(g.proj.theme, i, on);
        }
        float dt = warm > 0 ? 0.25f : g.playing ? ImGui::GetIO().DeltaTime : 0;
        if (warm > 0) warm--;
        ui_frame(g.proj.theme, &cv.v, dt, &dl);
    } else {
        dl.nv = dl.nb = 0;
    }
    GLint prev = 0;
    p_glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev);
    p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    p_glViewport(0, 0, w, h);
    p_glClearColor(0, 0, 0, 0);
    p_glClear(GL_COLOR_BUFFER_BIT);
    ui_gl_draw(&dl, w, h);
    p_glBindFramebuffer(GL_FRAMEBUFFER, (unsigned)prev);

    ImDrawList *d = ImGui::GetWindowDrawList();
    d->PushClipRect(p0, {p0.x + w, p0.y + h}, true);
    d->AddRectFilled(p0, {p0.x + w, p0.y + h}, IM_COL32(24, 25, 28, 255));
    ImVec2 a = to_screen({cv.v.x, cv.v.y}), b = {a.x + cv.v.w, a.y + cv.v.h};
    if (g.bg == 1) checker(d, a, b);
    else if (g.bg == 2 && g.bgTex) d->AddImage((ImTextureID)(intptr_t)g.bgTex, a, b);
    if (!g.proj.theme) { /* the runtime refused the theme: say why instead of an empty canvas */
        d->AddText({p0.x + 16, p0.y + 16}, IM_COL32(255, 120, 110, 255), "The theme does not load, so nothing can be drawn:");
        for (int k = 0; k < g.proj.errors.n && k < 6; k++) d->AddText({p0.x + 16, p0.y + 40 + 18.f * k}, IM_COL32(230, 230, 235, 255), g.proj.errors.item[k].text);
    }
    d->AddCallback(premul, nullptr);
    d->AddImage((ImTextureID)(intptr_t)ftex, p0, {p0.x + w, p0.y + h}, {0, 1}, {1, 0});
    d->AddCallback(normal, nullptr);
    d->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
    d->AddRect(a, b, IM_COL32(90, 95, 110, 255));
    if (g.grid) {
        for (float u = 0; u <= cv.v.w / cv.k; u += g.gridUnits) d->AddLine({a.x + u * cv.k, a.y}, {a.x + u * cv.k, b.y}, IM_COL32(255, 255, 255, 22));
        for (float u = 0; u <= cv.ch; u += g.gridUnits) d->AddLine({a.x, a.y + u * cv.k}, {b.x, a.y + u * cv.k}, IM_COL32(255, 255, 255, 22));
    }
    ImGui::InvisibleButton("##canvas", {(float)w, (float)h}, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    cv.hovered = ImGui::IsItemHovered();
    if (ImGui::BeginPopupContextItem("##cvmenu", ImGuiPopupFlags_MouseButtonRight)) {
        bool any = !g.sel.empty();
        if (ImGui::MenuItem("Copy", "Ctrl+C", false, any)) g.copySelection();
        if (ImGui::MenuItem("Cut", "Ctrl+X", false, any)) g.copySelection(), g.deleteSelection();
        if (ImGui::MenuItem("Paste", "Ctrl+V", false, !g.clip.empty())) g.paste();
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, any)) g.duplicateSelection();
        if (ImGui::MenuItem("Delete", "Del", false, any)) g.deleteSelection();
        ImGui::Separator();
        if (ImGui::MenuItem("Group", "Ctrl+G", false, any)) g.groupSelection();
        if (ImGui::MenuItem("Ungroup", "Ctrl+Shift+G", false, any)) g.ungroupSelection();
        if (ImGui::MenuItem("Select parent", "P", false, any && g.sel[0].ids.size() > 1)) select_parent();
        ImGui::Separator();
        if (ImGui::MenuItem("Hide (editor only)", "H", false, any)) for (auto &s : g.sel) { if (!g.hidden.erase(g.key(s))) g.hidden.insert(g.key(s)); }
        if (ImGui::MenuItem("Lock", "L", false, any)) for (auto &s : g.sel) { if (!g.locked.erase(g.key(s))) g.locked.insert(g.key(s)); }
        ImGui::EndPopup();
    }
    if (cv.hovered) { /* zoom with Ctrl+wheel, pan with the middle button or Space+drag */
        ImGuiIO &io = ImGui::GetIO();
        if (io.KeyCtrl && io.MouseWheel != 0) {
            ImVec2 m = {io.MousePos.x - p0.x, io.MousePos.y - p0.y}, u = to_unit(m);
            g.zoom = std::max(0.1f, std::min(16.f, g.zoom * (io.MouseWheel > 0 ? 1.15f : 1 / 1.15f))), g.fit = false;
            cv.k = g.zoom;
            float nh = cv.k * cv.ch, nw = nh * asp;
            g.pan.x = m.x - u.x * cv.k - (w - nw) / 2, g.pan.y = m.y - u.y * cv.k - (h - nh) / 2;
            cv.v.h = nh, cv.v.w = nw, cv.v.x = std::floor((w - nw) / 2 + g.pan.x), cv.v.y = std::floor((h - nh) / 2 + g.pan.y);
        }
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0) || (ImGui::IsKeyDown(ImGuiKey_Space) && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0))) {
            g.pan.x += io.MouseDelta.x, g.pan.y += io.MouseDelta.y, g.fit = false;
        }
    }
    edit_canvas(d);
    rulers_draw(d);
    d->PopClipRect();
    ImGui::End();
}
