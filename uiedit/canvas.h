/* The canvas: where the runtime's picture sits in the panel, shared by its drawing (canvas.cpp) and its editing (canvas_edit.cpp) */
#pragma once
#include <string>
#include <vector>
#include "app.h"

struct CView {
    ImVec2 org, size; /* the picture's panel on screen (pixels) */
    UiView v;         /* where the runtime puts the screen, in panel pixels */
    float k = 1;      /* panel pixels per unit */
    float ch = 240;   /* the screen's design height */
    int scr = -1;
    bool hovered = false;
};
extern CView cv;

inline ImVec2 to_unit(ImVec2 p) { return {(p.x - cv.v.x) / cv.k, (p.y - cv.v.y) / cv.k}; }
inline ImVec2 to_panel(ImVec2 u) { return {u.x * cv.k + cv.v.x, u.y * cv.k + cv.v.y}; }
inline ImVec2 to_screen(ImVec2 p) { return {cv.org.x + p.x, cv.org.y + p.y}; }

/* the node paths of the selection that the canvas can outline (from clicks, or the ids of a screen element) */
extern std::vector<std::string> sel_paths;

void edit_canvas(ImDrawList *dl); /* picking, moving, resizing, creating; draws the overlay */
bool node_sel(const std::string &path, Sel &out); /* node path of the shown screen -> element */
