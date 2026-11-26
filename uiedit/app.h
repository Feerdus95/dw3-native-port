/* The UI Studio's state, shared by its panels */
#pragma once
#include <set>
#include <string>
#include <vector>
#include "imgui.h"
#include "project.h"
#include "sim.h"
#include "tree.h"

struct Guide { bool vertical; float at; }; /* units in the screen */

struct App {
    Project proj;
    Sim sim;
    bool open = false;
    std::string exeDir, themesDir;

    /* what is edited */
    std::string screen;         /* "screens/x.json" shown on the canvas */
    std::string component;      /* "components/x.json" shown in isolation ("" none) */
    std::vector<Sel> sel;
    std::set<std::string> hidden, locked; /* editor-only: file + "#" + ids */
    std::vector<JV> clip;       /* copied elements */

    /* canvas */
    int aspect = 1;             /* 0 4:3, 1 16:9 */
    float zoom = 1;
    ImVec2 pan{0, 0};
    bool fit = true, grid = false, snap = true, rulers = true, overlay = true;
    float gridUnits = 8;
    std::vector<Guide> guides;
    int bg = 1;                 /* 0 none, 1 checker, 2 image */
    std::string bgPath;
    unsigned bgTex = 0;
    int bgW = 0, bgH = 0;
    int create = -1;            /* the element type armed on the toolbar, or -1 */
    bool playing = true;
    std::string status;
    double statusT = 0;

    /* live link */
    bool live = false;
    std::string liveDir;
    double liveSeen = 0;

    void setStatus(const std::string &s);
    bool selected(const Sel &s) const;
    void select(const Sel &s, bool add = false);
    void syncPaths();
    std::string key(const Sel &s) const;
    bool isHidden(const Sel &s) const { return hidden.count(key(s)) != 0; }
    bool isLocked(const Sel &s) const { return locked.count(key(s)) != 0; }
    int screenIndex() const; /* the shown screen in the runtime's theme, or -1 */
    void deleteSelection();
    void duplicateSelection();
    void copySelection();
    void paste();
    void groupSelection();
    void ungroupSelection();
    void selectParent();
};
extern App g;
void select_parent();
extern std::vector<std::string> sel_paths; /* the node paths of the selection on the canvas (canvas.cpp) */

/* canvas.cpp */
void canvas_init();
void canvas_shutdown();
void canvas_panel();
void canvas_render_png(const char *out, int w, int h, bool wide); /* the screen through the software rasteriser */
bool bg_load(const std::string &path);
unsigned thumb(const std::string &path, int *w, int *h); /* a GL texture of an image file, cached; 0 when it cannot be read */
void thumbs_drop();

/* panels */
void inspector_panel();
void hierarchy_panel();
void assets_panel();
void components_panel();
void tokens_panel();
void bindings_panel();
void sim_panel();
void live_panel();
void problems_panel();
void history_panel();
void screens_panel();

/* a panel is a window of its own, or the page of a tab host (main.cpp) */
bool panel_begin(const char *name);
void panel_end();

void canvas_viewport(int w, int h); /* the window's framebuffer, cleared, before ImGui draws */
struct CliResult;
void app_setup(const CliResult &cli);

/* menu.cpp */
void menu_bar();
void shortcuts();
void dialogs();
void autosave_tick();
void open_theme(const std::string &dir);
void save_all();
void open_theme_dialog();
void new_theme_dialog();
void write_state();

/* help.cpp */
extern bool g_help;
void tip(const char *text);       /* tooltip of the last item, after a short hover */
std::string context_hint();       /* what the mouse can do now, for the status line */
void help_window();

/* portraits.cpp: the battle portraits window */
extern bool g_portraits;
void portraits_panel();
void portraits_tick(); /* the pages, from portraits.json when it changed */
int portraits_bake_dir(const std::string &theme_dir);
unsigned tex_update(unsigned tex, const unsigned char *rgba, int w, int h); /* canvas.cpp: a GL texture of straight RGBA */

/* helpers */
bool token_color_edit(const char *label, JV &v); /* a colour field with a token picker */
void live_poll();
void live_push();
