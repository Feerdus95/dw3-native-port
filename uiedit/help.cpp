/* The guide: what each part is for, the shortcuts, tooltips and the hint line. Opens on its own the first time. */
#include <SDL3/SDL.h>
#include "app.h"

bool g_help = false;

void tip(const char *t) {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", t);
}

/* the line at the bottom: what the mouse can do right now */
std::string context_hint() {
    static const char *const T[] = {"group", "box", "shape", "line", "image", "9-slice", "bar", "arc", "text", "number", "component", "list"};
    if (!g.open) return "File > Open theme folder (Ctrl+O) to start, or File > New theme.";
    if (g.create >= 0 && g.create < 12) return std::string("Drag on the canvas to draw a ") + T[g.create] + ". Esc cancels.";
    if (g.sel.empty()) return "Click an element to select it. Add elements with the Add buttons above the canvas. F1: guide.";
    return "Drag to move, drag the handles to resize (several selected: scales them together; Shift keeps the shape, Alt from the centre, a group's contents scale with it, Ctrl resizes just its box), drag on empty space or Ctrl+drag to box-select, arrows nudge (Shift = 10), double-click text to edit, Del deletes, right-click for more.";
}

static void sec(const char *title, const char *body) {
    ImGui::SeparatorText(title);
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(body);
    ImGui::PopTextWrapPos();
}

void help_window() {
    if (!g_help) return;
    ImGuiIO &io = ImGui::GetIO();
    ImGui::SetNextWindowPos({io.DisplaySize.x / 2, io.DisplaySize.y / 2}, ImGuiCond_Appearing, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(io.DisplaySize.x * 0.8f, 960.f), io.DisplaySize.y * 0.8f}, ImGuiCond_Appearing);
    if (ImGui::Begin("Quick guide", &g_help, ImGuiWindowFlags_NoCollapse)) {
        ImGui::TextWrapped("UI Studio edits the interface theme of the game. What you see on the canvas is drawn by the same code as the game, so it looks the same there. Everything is saved as JSON in the theme folder; nothing here is needed to play.");
        sec("1. Pick what to edit", "Screens (top left): click a screen to show it. Type a name and press Add for a new one.\nHierarchy (bottom left): the elements of that screen as a tree, with those of the components it uses and of the screens drawn along with it. Click to select, drag to reorder or move into a group, right-click for actions, use the filter box to search.");
        sec("2. Edit on the canvas", "Click an element to select it, drag to move it, drag the square handles to resize. Double-click a text to type in place.\nTo add something: press one of the Add buttons above the canvas (Box, Text, Bar...), then drag on the canvas to draw it. Esc cancels.\nCtrl+wheel zooms, middle button (or Space + drag) pans, Fit brings it back. A click picks the innermost element: press P (or right-click > Select parent) to pick the group around it, Alt+click picks what is under it. Drag from a ruler to make a guide. Right-click for copy, group, hide, lock.");
        sec("3. Change its properties", "Inspector (top right): every property of the selected element. Colours have a swatch, a hex field and a $ button to use a Token (a named colour of the theme: change it once, it changes everywhere). Add more properties with the 'Add property' list; the x removes one.\nStates give an element a different look when a condition is true (for example a low HP bar turning red).");
        sec("4. Tabs on the right", "Tokens: the theme's named colours.   Components: reusable pieces (drag one onto the canvas; 'Make component' turns the selection into one).\nAssets: images and fonts (drag an image onto the canvas).   Bindings: the real game data the port provides (drag one onto a Text or a Bar to show that value).");
        sec("5. Tabs at the bottom", "Simulation: made-up game values (HP, menu rows...) so you can see the screen as it would look in battle. Scenarios save a set of values; scripts change them over time.\nProblems: mistakes in the theme, click one to jump to it.   History: every change, click to go back.   Live: connect to a running game and see the theme in it.");
        sec("Shortcuts", "Ctrl+S save   Ctrl+Z / Ctrl+Y undo / redo   Ctrl+C / X / V copy, cut, paste   Ctrl+D duplicate   Ctrl+G group (Shift: ungroup)\nDel delete   P select the parent group   Arrows nudge (Shift = 10)   H hide   L lock   F5 play/pause animations   Home fit   F1 this guide   Esc cancel");
        ImGui::Spacing();
        if (ImGui::Button("Got it")) g_help = false;
    }
    ImGui::End();
}
