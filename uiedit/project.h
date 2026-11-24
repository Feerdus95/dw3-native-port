/* A theme folder open in the editor: every JSON file as a document in memory, the undo history, and the runtime's theme built from those
   documents (not from the disk), so what the canvas shows is what the game would load from the same files. */
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "jv.h"
extern "C" {
#include "../platform/ui.h"
}

struct Change {
    std::string rel, before, after;
    bool had = true, has = true; /* the file existed before / exists after */
};
struct Step {
    std::string label;
    std::vector<Change> ch;
    double t = 0;
};

struct Project {
    std::string dir, id;
    std::map<std::string, JV> docs;        /* "theme.json", "tokens.json", "screens/x.json", "components/y.json" */
    std::map<std::string, std::string> disk; /* the text each file had on disk when opened or last saved */
    std::vector<Step> steps;
    int cursor = 0; /* steps[0..cursor) are applied */
    UiTheme *theme = nullptr;
    UiErrors errors{};
    bool stale = true; /* the documents changed since the theme was built */
    int version = 0;   /* moves on every change: panels cache against it */

    ~Project();
    bool open(const std::string &folder, std::string &err);
    static bool create(const std::string &folder, const std::string &id, std::string &err);
    bool save(std::string &err);
    bool dirty(const std::string &rel);
    bool anyDirty();
    const std::string &text(const std::string &rel); /* the file as it would be saved */
    std::vector<std::string> list(const std::string &sub) const; /* file names in screens/ or components/ */

    /* an edit: begin, change the documents through doc(), end. Same label within 0.5 s merges into the step before (a drag). */
    void begin(const std::string &label, bool merge = false);
    JV *doc(const std::string &rel);                  /* inside begin/end: marks the file as changed */
    JV *add(const std::string &rel, JV v);            /* a new file */
    void remove(const std::string &rel);
    void end();
    void edit(const std::string &label, const std::string &rel, const std::function<void(JV &)> &fn, bool merge = false);
    bool undo();
    bool redo();
    void jump(int step); /* steps applied: 0..steps.size() */

    bool rebuild(const UiProvider *p); /* the theme from the documents; false: errors say why, the old theme stays */

private:
    struct Open {
        std::string label;
        bool merge = false;
        std::map<std::string, Change> ch;
        std::vector<std::string> order;
    };
    Open *tx_ = nullptr;
    std::map<std::string, std::string> cache_;
    void touch(const std::string &rel);
    void apply(const Step &s, bool undo);
};

extern Project *g_project; /* the one whose files ui_read_hook serves */
