/* The element trees inside the documents: finding an element from what the canvas hit, making, moving and removing elements. */
#pragma once
#include <string>
#include <vector>
#include "project.h"

/* An element: the file it is in and the ids from that file's top down (screen: its "elements"; component: its "elements") */
struct Sel {
    std::string file;
    std::vector<std::string> ids;
    bool empty() const { return ids.empty(); }
    bool operator==(const Sel &o) const { return file == o.file && ids == o.ids; }
};

JV *elements_of(JV &doc);                    /* a screen's or component's list of elements; NULL when it has none */
JV *children_of(JV &el, bool create = false); /* the "children" of an element that takes them */
bool takes_children(const std::string &type);
JV *find_el(Project &p, const Sel &s);
JV *list_of(Project &p, const Sel &s, int *index); /* the array holding s, and its place in it */
JV *component_doc(Project &p, const std::string &name, std::string *file = nullptr);
/* The element a node path from the screen's root ("partners/p/p1/info") is made from. In a component instance it is in the component's file. */
bool locate(Project &p, const std::string &screenFile, const std::string &nodePath, Sel &out);

std::string unique_id(const JV &list, const std::string &base);
JV make_element(const std::string &type, const std::string &id, Project &p);
std::vector<std::string> flatten_ids(const std::string &path); /* "a/b/c" */
std::string join_ids(const std::vector<std::string> &ids);

/* edits: all inside the project's begin/end */
JV *add_element(Project &p, const Sel &parent, int at, JV el, Sel *made); /* parent.ids empty: the file's top */
bool remove_element(Project &p, const Sel &s);
bool move_element(Project &p, const Sel &s, const Sel &to_parent, int at, Sel *now);
bool group_elements(Project &p, const std::vector<Sel> &sel, Sel *made);
bool ungroup_element(Project &p, const Sel &s);
