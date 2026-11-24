/* The editor's JSON document: a value tree that keeps the order of an object's keys, read and written in the format the themes use
   (2 spaces, one array item a line, like JSON.stringify), so opening and saving a file changes no byte. */
#pragma once
#include <string>
#include <utility>
#include <vector>

struct JV {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<JV> a;
    std::vector<std::pair<std::string, JV>> o;

    JV() {}
    JV(double v) : t(Num), n(v) {}
    JV(int v) : t(Num), n(v) {}
    JV(bool v) : t(Bool), b(v) {}
    JV(const char *v) : t(Str), s(v) {}
    JV(const std::string &v) : t(Str), s(v) {}
    static JV arr() { JV v; v.t = Arr; return v; }
    static JV obj() { JV v; v.t = Obj; return v; }

    bool isObj() const { return t == Obj; }
    bool isArr() const { return t == Arr; }
    bool isStr() const { return t == Str; }
    bool isNum() const { return t == Num; }
    JV *get(const std::string &k);
    const JV *get(const std::string &k) const;
    JV &set(const std::string &k, JV v); /* replaces in place, or appends; returns the object so calls chain */
    bool erase(const std::string &k);
    JV &push(JV v) { a.push_back(std::move(v)); return a.back(); }
    std::string str(const std::string &k, const std::string &def = "") const; /* a string member, or def */
    double num(const std::string &k, double def = 0) const;
    bool operator==(const JV &x) const;
};

/* false: err says where (line) and why */
bool jv_parse(const std::string &text, JV &out, std::string &err);
std::string jv_dump(const JV &v); /* ends with a newline */
