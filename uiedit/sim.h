/* The data a theme shows in the editor: the port's binding manifest and a value for each, set by hand, by scenario, or from the running game. */
#pragma once
#include <map>
#include <string>
#include <vector>
#include "jv.h"
extern "C" {
#include "../platform/ui.h"
}

/* the screens the game draws along with this one: the editor shows them too (not pickable) */
bool shown_with(const char *screen, const char *other);

struct Sim {
    std::vector<UiBindingDef> defs; /* names and descriptions point into store_ */
    std::vector<std::string> store_;
    std::map<std::string, double> num;      /* "player.slot[1].state" */
    std::map<std::string, std::string> str;
    std::string manifest, version;
    bool live = false; /* values come from the game: num/str are overwritten by the Live panel */

    bool load(const std::string &tsv);        /* the manifest's lines; false: none */
    bool loadFile(const std::string &path);
    UiProvider provider();
    int find(const std::string &name) const;  /* a def by its name with [] (-1) */
    void reset();                             /* every binding at its default */
    double getNum(const std::string &key, const UiBindingDef &d) const;
    int count(const std::string &listName) const; /* how many items a list has now */
    JV toJson() const;
    void fromJson(const JV &j);
};
