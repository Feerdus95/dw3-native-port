/* .uit pictures (the format: platform/ui_doc_tex.c): 256 colours and a byte a pixel, made from RGBA here. */
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <vector>
#include "uit.h"

enum { CLEAR_UNDER = 8 }; /* an alpha this low is a clear pixel: a theme's filled() takes any other for a picture */

struct Colour {
    float c[4]; /* premultiplied, so a faint colour counts for little */
    float n;    /* pixels */
    int at;     /* its place in the palette */
    uint32_t key; /* as it is in the picture */
};
struct Box {
    size_t a, b; /* colours [a, b) */
    float mean[4], worst; /* worst: the squared error of its worst channel, and which */
    int axis;
};

static Box box_of(const std::vector<Colour> &v, size_t a, size_t b) {
    Box x{a, b, {0, 0, 0, 0}, 0, 0};
    double n = 0, sum[4] = {}, sq[4] = {};
    for (size_t i = a; i < b; i++) {
        n += v[i].n;
        for (int k = 0; k < 4; k++) sum[k] += (double)v[i].c[k] * v[i].n, sq[k] += (double)v[i].c[k] * v[i].c[k] * v[i].n;
    }
    for (int k = 0; k < 4; k++) {
        double e = sq[k] - sum[k] * sum[k] / n;
        x.mean[k] = (float)(sum[k] / n);
        if (b - a > 1 && e > x.worst) x.worst = (float)e, x.axis = k;
    }
    return x;
}

/* up to 255 colours (0 is the clear one) for v, each of which is given its place: boxes cut at their mean, then settled */
static std::vector<std::array<float, 4>> choose(std::vector<Colour> &v) {
    std::vector<std::array<float, 4>> pal;
    if (v.empty()) return pal;
    if (v.size() <= 255) {
        for (auto &c : v) c.at = (int)pal.size(), pal.push_back({c.c[0], c.c[1], c.c[2], c.c[3]});
        return pal;
    }
    std::vector<Box> boxes{box_of(v, 0, v.size())};
    while (boxes.size() < 255) {
        size_t k = 0;
        for (size_t i = 1; i < boxes.size(); i++) if (boxes[i].worst > boxes[k].worst) k = i;
        Box b = boxes[k];
        if (b.worst <= 0) break;
        auto mid = std::stable_partition(v.begin() + (long)b.a, v.begin() + (long)b.b, [&](const Colour &c) { return c.c[b.axis] < b.mean[b.axis]; });
        size_t m = (size_t)(mid - v.begin());
        if (m == b.a || m == b.b) { boxes[k].worst = 0; continue; }
        boxes[k] = box_of(v, b.a, m), boxes.push_back(box_of(v, m, b.b));
    }
    for (auto &b : boxes) pal.push_back({b.mean[0], b.mean[1], b.mean[2], b.mean[3]});
    for (int pass = 0; pass < 6; pass++) {
        std::vector<std::array<double, 5>> sum(pal.size(), std::array<double, 5>{});
        for (auto &c : v) {
            float best = 1e30f;
            for (size_t i = 0; i < pal.size(); i++) {
                float d = 0;
                for (int k = 0; k < 4; k++) d += (c.c[k] - pal[i][(size_t)k]) * (c.c[k] - pal[i][(size_t)k]);
                if (d < best) best = d, c.at = (int)i;
            }
            for (int k = 0; k < 4; k++) sum[(size_t)c.at][(size_t)k] += (double)c.c[k] * c.n;
            sum[(size_t)c.at][4] += c.n;
        }
        if (pass == 5) break; /* the places are of the colours as they are */
        for (size_t i = 0; i < pal.size(); i++)
            for (size_t k = 0; k < 4 && sum[i][4] > 0; k++) pal[i][k] = (float)(sum[i][k] / sum[i][4]);
    }
    return pal;
}

std::string uit_encode(const unsigned char *px, int w, int h) {
    const size_t size = (size_t)w * h;
    std::map<uint32_t, int> seen; /* (in order, so the same picture makes the same file) */
    for (size_t i = 0; i < size; i++) {
        uint32_t c;
        memcpy(&c, px + i * 4, 4);
        if (px[i * 4 + 3] >= CLEAR_UNDER) seen[c]++;
    }
    std::vector<Colour> v;
    for (auto &s : seen) {
        unsigned char c[4];
        memcpy(c, &s.first, 4);
        v.push_back({{c[0] * c[3] / 255.0f, c[1] * c[3] / 255.0f, c[2] * c[3] / 255.0f, (float)c[3]}, (float)s.second, 0, s.first});
    }
    auto pal = choose(v);
    for (auto &c : v) seen[c.key] = c.at + 1;
    const int n = (int)pal.size() + 1;
    std::string out("UIT1");
    for (int f : {w, h, n, 0}) out += (char)(f & 255), out += (char)(f >> 8);
    out.append(4, '\0');
    for (auto &c : pal) {
        for (size_t k = 0; k < 3; k++) out += (char)(unsigned char)std::min(255L, std::lround(c[3] > 0 ? c[k] * 255.0f / c[3] : 0));
        out += (char)(unsigned char)std::lround(c[3]);
    }
    for (size_t i = 0; i < size; i++) {
        uint32_t c;
        memcpy(&c, px + i * 4, 4);
        out += px[i * 4 + 3] < CLEAR_UNDER ? '\0' : (char)(unsigned char)seen[c];
    }
    return out;
}

bool uit_decode(const std::string &f, int w, int h, std::vector<unsigned char> &px) {
    auto u8 = [&](size_t i) { return (unsigned char)f[i]; };
    if (f.size() < 12 || f.compare(0, 4, "UIT1") != 0 || (u8(4) | u8(5) << 8) != w || (u8(6) | u8(7) << 8) != h) return false;
    const size_t n = (size_t)(u8(8) | u8(9) << 8), size = (size_t)w * h;
    if (n < 1 || n > 256 || f.size() != 12 + n * 4 + size) return false;
    px.assign(size * 4, 0);
    for (size_t i = 0; i < size; i++) {
        size_t k = u8(12 + n * 4 + i);
        if (k < n) memcpy(&px[i * 4], f.data() + 12 + k * 4, 4);
    }
    return true;
}
