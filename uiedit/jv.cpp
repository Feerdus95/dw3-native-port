#include "jv.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

JV *JV::get(const std::string &k) {
    for (auto &p : o) if (p.first == k) return &p.second;
    return nullptr;
}
const JV *JV::get(const std::string &k) const {
    for (auto &p : o) if (p.first == k) return &p.second;
    return nullptr;
}
JV &JV::set(const std::string &k, JV v) {
    if (t != Obj) *this = obj();
    if (JV *e = get(k)) return *e = std::move(v);
    o.emplace_back(k, std::move(v));
    return o.back().second;
}
bool JV::erase(const std::string &k) {
    for (size_t i = 0; i < o.size(); i++) {
        if (o[i].first == k) { o.erase(o.begin() + (long)i); return true; }
    }
    return false;
}
std::string JV::str(const std::string &k, const std::string &def) const {
    const JV *v = get(k);
    return v && v->t == Str ? v->s : def;
}
double JV::num(const std::string &k, double def) const {
    const JV *v = get(k);
    return v && v->t == Num ? v->n : def;
}
bool JV::operator==(const JV &x) const {
    if (t != x.t) return false;
    switch (t) {
    case Null: return true;
    case Bool: return b == x.b;
    case Num: return n == x.n;
    case Str: return s == x.s;
    case Arr: return a == x.a;
    case Obj: return o == x.o;
    }
    return false;
}

/* ---- reading ---- */
namespace {
struct P {
    const char *p, *e, *start;
    std::string err;
    int line() const { int l = 1; for (const char *c = start; c < p; c++) l += *c == '\n'; return l; }
    bool fail(const char *m) { if (err.empty()) err = "line " + std::to_string(line()) + ": " + m; return false; }
    void ws() { while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
    static void utf8(std::string &s, unsigned c) {
        if (c < 0x80) s += (char)c;
        else if (c < 0x800) s += (char)(0xC0 | c >> 6), s += (char)(0x80 | (c & 63));
        else if (c < 0x10000) s += (char)(0xE0 | c >> 12), s += (char)(0x80 | (c >> 6 & 63)), s += (char)(0x80 | (c & 63));
        else s += (char)(0xF0 | c >> 18), s += (char)(0x80 | (c >> 12 & 63)), s += (char)(0x80 | (c >> 6 & 63)), s += (char)(0x80 | (c & 63));
    }
    bool hex4(unsigned &v) {
        v = 0;
        for (int i = 0; i < 4; i++, p++) {
            if (p >= e || !isxdigit((unsigned char)*p)) return fail("bad \\u escape");
            v = v * 16 + (unsigned)(*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10);
        }
        return true;
    }
    bool str(std::string &s) {
        p++;
        while (p < e && *p != '"') {
            if (*p == '\\') {
                p++;
                if (p >= e) break;
                switch (*p++) {
                case '"': s += '"'; break;
                case '\\': s += '\\'; break;
                case '/': s += '/'; break;
                case 'b': s += '\b'; break;
                case 'f': s += '\f'; break;
                case 'n': s += '\n'; break;
                case 'r': s += '\r'; break;
                case 't': s += '\t'; break;
                case 'u': {
                    unsigned c, d;
                    if (!hex4(c)) return false;
                    if (c >= 0xD800 && c < 0xDC00 && p + 1 < e && p[0] == '\\' && p[1] == 'u') {
                        p += 2;
                        if (!hex4(d)) return false;
                        c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
                    }
                    utf8(s, c);
                    break;
                }
                default: return fail("bad escape");
                }
            } else {
                s += *p++;
            }
        }
        if (p >= e) return fail("string not closed");
        p++;
        return true;
    }
    bool val(JV &v, int depth) {
        ws();
        if (p >= e) return fail("value expected");
        if (depth > 64) return fail("too deep");
        if (*p == '{') {
            v = JV::obj();
            p++, ws();
            if (p < e && *p == '}') return p++, true;
            for (;;) {
                std::string k;
                JV x;
                ws();
                if (p >= e || *p != '"') return fail("key expected");
                if (!str(k)) return false;
                ws();
                if (p >= e || *p != ':') return fail("':' expected");
                p++;
                if (!val(x, depth + 1)) return false;
                v.o.emplace_back(std::move(k), std::move(x));
                ws();
                if (p < e && *p == ',') { p++; continue; }
                if (p < e && *p == '}') return p++, true;
                return fail("',' or '}' expected");
            }
        }
        if (*p == '[') {
            v = JV::arr();
            p++, ws();
            if (p < e && *p == ']') return p++, true;
            for (;;) {
                JV x;
                if (!val(x, depth + 1)) return false;
                v.a.push_back(std::move(x));
                ws();
                if (p < e && *p == ',') { p++; continue; }
                if (p < e && *p == ']') return p++, true;
                return fail("',' or ']' expected");
            }
        }
        if (*p == '"') { v = JV(); v.t = JV::Str; return str(v.s); }
        if (e - p >= 4 && !strncmp(p, "true", 4)) return v = JV(true), p += 4, true;
        if (e - p >= 5 && !strncmp(p, "false", 5)) return v = JV(false), p += 5, true;
        if (e - p >= 4 && !strncmp(p, "null", 4)) return v = JV(), p += 4, true;
        char *end;
        std::string num(p, (size_t)(e - p > 40 ? 40 : e - p));
        double d = strtod(num.c_str(), &end);
        if (end == num.c_str()) return fail("value expected");
        p += end - num.c_str();
        v = JV(d);
        return true;
    }
};
} // namespace

bool jv_parse(const std::string &text, JV &out, std::string &err) {
    P s{text.data(), text.data() + text.size(), text.data(), ""};
    if (!s.val(out, 0)) { err = s.err; return false; }
    s.ws();
    if (s.p != s.e) { err = "line " + std::to_string(s.line()) + ": text after the value"; return false; }
    return true;
}

/* ---- writing ---- */
static void put_num(std::string &o, double d) {
    char b[40];
    if (d == std::floor(d) && std::fabs(d) < 1e15) { snprintf(b, sizeof b, "%.0f", d == 0 ? 0.0 : d); o += b; return; }
    for (int pr = 1; pr <= 17; pr++) {
        snprintf(b, sizeof b, "%.*g", pr, d);
        if (strtod(b, nullptr) == d) break;
    }
    o += b;
}
static void put_str(std::string &o, const std::string &s) {
    o += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\b': o += "\\b"; break;
        case '\f': o += "\\f"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
            else o += (char)c;
        }
    }
    o += '"';
}
static void put(std::string &o, const JV &v, int ind) {
    std::string pad((size_t)ind * 2 + 2, ' '), end((size_t)ind * 2, ' ');
    switch (v.t) {
    case JV::Null: o += "null"; break;
    case JV::Bool: o += v.b ? "true" : "false"; break;
    case JV::Num: put_num(o, v.n); break;
    case JV::Str: put_str(o, v.s); break;
    case JV::Arr:
        if (v.a.empty()) { o += "[]"; break; }
        o += "[\n";
        for (size_t i = 0; i < v.a.size(); i++) { o += pad; put(o, v.a[i], ind + 1); o += i + 1 < v.a.size() ? ",\n" : "\n"; }
        o += end + "]";
        break;
    case JV::Obj:
        if (v.o.empty()) { o += "{}"; break; }
        o += "{\n";
        for (size_t i = 0; i < v.o.size(); i++) {
            o += pad; put_str(o, v.o[i].first); o += ": "; put(o, v.o[i].second, ind + 1);
            o += i + 1 < v.o.size() ? ",\n" : "\n";
        }
        o += end + "}";
        break;
    }
}
std::string jv_dump(const JV &v) {
    std::string o;
    put(o, v, 0);
    return o + "\n";
}
