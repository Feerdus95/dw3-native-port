/* UI Studio: the editor of the interface theme's themes. Draws with the game's own runtime (platform/ui*.c), so a theme looks here as it does there. */
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstring>
#include "app.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_sdl3.h"
#include "cli.h"

static int host_depth;
bool panel_begin(const char *name) {
    if (host_depth) return true;
    if (!ImGui::Begin(name)) { ImGui::End(); return false; }
    return true;
}
void panel_end() {
    if (!host_depth) ImGui::End();
}

static void host(const char *title, ImVec2 pos, ImVec2 size, std::initializer_list<std::pair<const char *, void (*)()>> pages) {
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::Begin(title, nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBringToFrontOnFocus);
    if (ImGui::BeginTabBar(title)) {
        for (auto &p : pages) {
            if (ImGui::BeginTabItem(p.first)) {
                host_depth++;
                p.second();
                host_depth--;
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

static void tile(const char *name, ImVec2 pos, ImVec2 size, void (*fn)()) {
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    (void)name;
    fn();
}

static float fl = 0.2f, fr = 0.24f, fb = 0.26f, fr_split = 0.52f, fl_split = 0.28f; /* the splitters, as fractions */

static void splitter(const char *id, ImVec2 pos, ImVec2 size, bool vertical, float *frac, float total, float lo, float hi) {
    ImGui::SetNextWindowPos(pos), ImGui::SetNextWindowSize(size);
    ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav);
    ImGui::InvisibleButton("##s", {std::max(size.x, 1.f), std::max(size.y, 1.f)}); /* a zero side asserts */
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetMouseCursor(vertical ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS);
    if (ImGui::IsItemActive()) {
        *frac += (vertical ? ImGui::GetIO().MouseDelta.x : ImGui::GetIO().MouseDelta.y) / total * (id[0] == 'R' ? -1 : 1) * (id[0] == 'B' ? -1 : 1);
        *frac = std::max(lo, std::min(hi, *frac));
    }
    ImGui::End();
}

static void layout(int W, int H) {
    float top = ImGui::GetFrameHeight(), status = ImGui::GetFrameHeight() + 4, wl = W * fl, wr = W * fr, hb = H * fb;
    float ch = H - top - status;
    ImVec2 L{0, top}, C{wl, top}, R{(float)W - wr, top};
    float cw = W - wl - wr;
    float hs = std::max(60.f, ch * fl_split);
    tile("Screens", L, {wl, hs}, screens_panel);
    tile("Hierarchy", {0, top + hs}, {wl, ch - hs}, hierarchy_panel);
    ImGui::SetNextWindowPos(C), ImGui::SetNextWindowSize({cw, ch - hb});
    canvas_panel();
    host("BottomTabs", {wl, top + ch - hb}, {cw, hb}, {{"Simulation", sim_panel}, {"Problems", problems_panel}, {"History", history_panel}, {"Live", live_panel}});
    float hi = ch * fr_split;
    tile("Inspector", R, {wr, hi}, inspector_panel);
    host("RightTabs", {R.x, top + hi}, {wr, ch - hi}, {{"Tokens", tokens_panel}, {"Components", components_panel}, {"Assets", assets_panel}, {"Bindings", bindings_panel}});
    splitter("Lsplit", {wl - 3, top}, {6, ch}, true, &fl, (float)W, 0.1f, 0.4f);
    splitter("Rsplit", {R.x - 3, top}, {6, ch}, true, &fr, (float)W, 0.14f, 0.45f);
    splitter("Bsplit", {wl, top + ch - hb - 3}, {cw, 6}, false, &fb, (float)H, 0.12f, 0.6f);
    ImGui::SetNextWindowPos({0, (float)H - status}), ImGui::SetNextWindowSize({(float)W, status});
    ImGui::Begin("##status", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    std::string dirty = g.open && g.proj.anyDirty() ? "  * unsaved" : "";
    bool msg = ImGui::GetTime() - g.statusT < 6;
    ImGui::Text("%s%s   |   %s", g.open ? (g.proj.id + "  /  " + g.screen).c_str() : "no theme", dirty.c_str(), msg ? g.status.c_str() : context_hint().c_str());
    ImGui::End();
}

void uiedit_assert(const char *expr, const char *file, int line) { /* ImGui's IM_ASSERT: keep what failed, then stop */
    std::string text = std::string(file) + ":" + std::to_string(line) + ": " + expr + "\n";
    const char *b = SDL_GetBasePath();
    std::string path = std::string(b ? b : "") + "uiedit-data/assert.txt";
    if (FILE *f = fopen(path.c_str(), "ab")) fputs(text.c_str(), f), fclose(f);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "UI Studio", (text + "\nWritten to uiedit-data/assert.txt").c_str(), nullptr);
    abort();
}

int main(int argc, char **argv) {
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    CliResult cli = cli_run(argc, argv);
    if (cli.done) return cli.code;
    if (!SDL_Init(SDL_INIT_VIDEO)) { SDL_Log("SDL: %s", SDL_GetError()); return 1; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Rect ub = {0, 0, 1600, 900}; /* the usable area: without the taskbar */
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &ub);
    SDL_Window *win = SDL_CreateWindow("DW2003 UI Studio", ub.w * 9 / 10, ub.h * 9 / 10, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_MAXIMIZED);
    if (!win) { SDL_Log("window: %s", SDL_GetError()); return 1; }
    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (!ctx) { SDL_Log("OpenGL 3.3: %s", SDL_GetError()); return 1; }
    SDL_GL_SetSwapInterval(1);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    float scale = SDL_GetWindowDisplayScale(win);
    ImGui::GetStyle().ScaleAllSizes(scale > 0 ? scale : 1);
    io.FontGlobalScale = scale > 0 ? scale * 1.1f : 1.1f;
    ImGui_ImplSDL3_InitForOpenGL(win, ctx);
    ImGui_ImplOpenGL3_Init("#version 330");
    canvas_init();
    app_setup(cli);
    bool run = true;
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_QUIT) run = false;
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) open_theme(e.drop.data);
        }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        int W = (int)io.DisplaySize.x, H = (int)io.DisplaySize.y;
        menu_bar();
        layout(W, H);
        shortcuts();
        dialogs();
        help_window();
        portraits_panel();
        portraits_tick();
        live_poll();
        live_push();
        autosave_tick();
        ImGui::Render();
        int pw, ph;
        SDL_GetWindowSizeInPixels(win, &pw, &ph);
        canvas_viewport(pw, ph);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(win);
    }
    write_state();
    thumbs_drop();
    canvas_shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(win);
    return 0;
}
