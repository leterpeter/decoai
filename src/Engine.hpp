// Pure decoration generator: no game code, so it can be tested on its own.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace deco {

struct Rect { float x, y, w, h; };          // bottom-left + size, in game units
struct RGB { int r, g, b; };
enum Chan { Dark, Mid, Light, Accent, Glow, ChanCount };
enum Group { All, FrameA, FrameB, LoopA, LoopB, GroupCount };

struct Style {
    RGB base{40, 90, 220}, accent{90, 230, 255};
    bool glow = true, studs = true, panels = true, crystals = false, vines = false,
         bricks = false, stripes = false, stars = false, fireflies = false,
         butterflies = false, petals = false;
    float density = 1.f;
    std::vector<int> ids;                    // extra object IDs chosen by the user
};

inline std::string lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

inline Style parse(std::string const& prompt) {
    Style s;
    std::vector<std::string> words;
    std::string cur;
    for (char c : lower(prompt) + " ") {
        if (std::isalnum((unsigned char)c)) cur += c;
        else if (!cur.empty()) { words.push_back(cur); cur.clear(); }
    }
    auto has = [&](std::initializer_list<char const*> keys) {
        for (auto& w : words)
            for (auto k : keys)
                if (w == k || w == std::string(k) + "s") return true;
        return false;
    };
    struct Theme { char const* name; RGB base, accent; };
    static const Theme themes[] = {
        {"lava", {150, 30, 10}, {255, 160, 20}},  {"hell", {90, 0, 10}, {255, 50, 30}},
        {"ice", {60, 130, 200}, {200, 245, 255}}, {"nature", {40, 110, 40}, {160, 230, 80}},
        {"forest", {30, 90, 45}, {150, 220, 90}}, {"jungle", {25, 100, 40}, {220, 220, 60}},
        {"neon", {25, 10, 60}, {0, 255, 230}},    {"space", {20, 15, 55}, {170, 110, 255}},
        {"tech", {40, 50, 65}, {0, 200, 255}},    {"candy", {230, 90, 170}, {255, 230, 250}},
        {"ocean", {10, 60, 120}, {60, 220, 210}}, {"gold", {120, 80, 10}, {255, 215, 70}},
        {"sakura", {120, 50, 90}, {255, 170, 210}}, {"dark", {18, 18, 24}, {140, 40, 200}},
    };
    for (auto& t : themes)
        if (has({t.name})) { s.base = t.base; s.accent = t.accent; }
    struct Col { char const* name; RGB c; };
    static const Col cols[] = {
        {"red", {210, 30, 40}},    {"orange", {240, 130, 20}}, {"yellow", {240, 210, 30}},
        {"green", {40, 180, 70}},  {"cyan", {0, 210, 220}},    {"blue", {40, 90, 220}},
        {"purple", {130, 50, 210}}, {"pink", {240, 90, 180}},  {"white", {225, 230, 240}},
        {"black", {14, 14, 18}},   {"brown", {110, 70, 40}},   {"gray", {110, 115, 125}},
    };
    std::vector<RGB> picked;                 // in the order typed: first = base, second = accent
    for (auto& w : words)
        for (auto& c : cols)
            if (w == c.name) picked.push_back(c.c);
    if (!picked.empty()) s.base = picked[0];
    if (picked.size() > 1) s.accent = picked[1];

    s.crystals = has({"crystal", "ice", "gem", "cave"});
    s.vines = has({"vine", "nature", "forest", "jungle"});
    s.bricks = has({"brick", "castle", "stone", "ruin"});
    s.stripes = has({"stripe", "tech", "neon", "candy", "factory"});
    s.stars = has({"star", "space", "night", "galaxy", "sparkle"});
    s.fireflies = has({"firefly", "fireflies", "particle", "ember", "lava", "magic"});
    s.butterflies = has({"butterfly", "butterflies"});
    s.petals = has({"sakura", "petal", "flower", "blossom"});
    if (has({"noglow"})) s.glow = false;
    if (has({"minimal", "simple", "clean"})) { s.density = .4f; s.studs = false; }
    if (has({"detailed", "insane", "mythic", "legendary", "extreme"})) s.density = 1.8f;

    // "ids: 5, 6, 7" adds any editor object as scattered detail
    auto pos = lower(prompt).find("ids:");
    if (pos != std::string::npos) {
        int n = 0;
        for (char c : prompt.substr(pos + 4) + " ") {
            if (std::isdigit((unsigned char)c)) n = std::min(n * 10 + (c - '0'), 100000);
            else { if (n > 0 && s.ids.size() < 40) s.ids.push_back(n); n = 0; }
        }
    }
    return s;
}

// Merge touching blocks so a whole platform is outlined once (far fewer objects).
inline std::vector<Rect> merge(std::vector<Rect> r) {
    auto sameSpot = [](float a, float b) { return std::fabs(a - b) < 1.f; };
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < r.size(); i++)
            for (size_t j = i + 1; j < r.size(); j++) {
                Rect &a = r[i], b = r[j];
                bool row = sameSpot(a.y, b.y) && sameSpot(a.h, b.h) &&
                    a.x <= b.x + b.w + 1 && b.x <= a.x + a.w + 1;
                bool col = sameSpot(a.x, b.x) && sameSpot(a.w, b.w) &&
                    a.y <= b.y + b.h + 1 && b.y <= a.y + a.h + 1;
                if (!row && !col) continue;
                float x = std::min(a.x, b.x), y = std::min(a.y, b.y);
                a = {x, y, std::max(a.x + a.w, b.x + b.w) - x, std::max(a.y + a.h, b.y + b.h) - y};
                r.erase(r.begin() + j--);
                changed = true;
            }
    }
    return r;
}

struct Ids { int base = 211; int chan[ChanCount]{}; int group[GroupCount]{}; };

struct Builder {
    Ids ids;
    size_t limit;
    std::vector<std::string> out;
    bool full = false;

    static std::string num(float v) {
        char b[32];
        std::snprintf(b, sizeof b, "%d.%02d", (int)(v), (int)std::fabs(std::fmod(v, 1.f) * 100));
        if (v < 0 && v > -1) return std::string("-") + b;
        return b;
    }
    void push(std::string s) {
        if (out.size() < limit) out.push_back(std::move(s));
        else full = true;
    }
    // A coloured rectangle. Key 121 = no touch, so gameplay never changes.
    void box(float cx, float cy, float w, float h, int chan, int z, float rot = 0,
             int layer = 3, std::string const& groups = "") {
        std::string s = "1," + std::to_string(ids.base) + ",2," + num(cx) + ",3," + num(cy) +
            ",21," + std::to_string(ids.chan[chan]) + ",24," + std::to_string(layer) +
            ",25," + std::to_string(z) + ",128," + num(w / 30) + ",129," + num(h / 30) +
            ",64,1,67,1,121,1";
        if (rot != 0) s += ",6," + num(rot);
        if (!groups.empty()) s += ",57," + groups;
        push(s);
    }
    void custom(int id, float x, float y, float scale) {
        push("1," + std::to_string(id) + ",2," + num(x) + ",3," + num(y) + ",21," +
             std::to_string(ids.chan[Accent]) + ",24,3,25,30,32," + num(scale) + ",121,1");
    }
    // Trigger in group `in` (0 = placed in the level, fired by position).
    void trigger(int id, int slot, int in, std::string const& keys) {
        std::string s = "1," + std::to_string(id) + ",2," + num(in ? 15.f + slot * 30 : 0.f) +
            ",3," + num(in ? 1500.f + in % 40 * 30 : 1470.f) + "," + keys;
        if (in) s += ",62,1,87,1,57," + std::to_string(in);
        push(s);
    }
    std::string gr(int a, int b) const {
        return std::to_string(ids.group[a]) + "." + std::to_string(ids.group[b]);
    }
    void butterfly(float x, float y) {
        auto wing = [&](float spread, float width, int frame) {
            auto g = gr(All, frame);
            for (int side : {-1, 1}) {
                box(x + side * spread, y + 4, width, width, Accent, 41, 45, 5, g);
                box(x + side * spread, y + 4, width * .5f, width * .5f, Light, 42, 45, 5, g);
                box(x + side * spread * .8f, y - 4, width * .65f, width * .65f, Mid, 40, 45, 5, g);
            }
        };
        wing(7, 10, FrameA);
        wing(3.5f, 6, FrameB);
        box(x, y, 2.5f, 14, Dark, 43, 0, 5, std::to_string(ids.group[All]));
    }
    // Two-frame wing flap plus a gentle bob, looping forever through spawn triggers.
    void loop() {
        auto G = [&](int i) { return std::to_string(ids.group[i]); };
        int in[2] = {ids.group[LoopA], ids.group[LoopB]};
        for (int i = 0; i < 2; i++) {
            int on = i == 0 ? FrameA : FrameB, off = i == 0 ? FrameB : FrameA;
            trigger(1049, 0, in[i], "51," + G(on) + ",56,1");
            trigger(1049, 1, in[i], "51," + G(off) + ",56,0");
            trigger(901, 2, in[i], "51," + G(All) + ",28,0,29," + (i == 0 ? "4" : "-4") +
                    ",10,0.22,30,1,85,2");
            trigger(1268, 3, in[i], "51," + G(i == 0 ? LoopB : LoopA) + ",63,0.22");
        }
        trigger(1268, 0, 0, "51," + G(LoopA) + ",63,0");
    }
};

inline bool needsGroups(Style const& s) { return s.butterflies; }

inline void decorate(Builder& b, std::vector<Rect> const& blocks, Style const& s, unsigned seed) {
    std::mt19937 rng(seed);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto rects = merge(blocks);
    if (rects.empty()) return;
    // Reserve room for the animation loop so it is never cut in half by the object limit.
    size_t fullLimit = b.limit;
    if (s.butterflies) {
        int n = std::clamp((int)(2 * s.density), 1, 4);
        for (int i = 0; i < n; i++) {
            auto& r = rects[i % rects.size()];
            if (b.out.size() + 22 <= fullLimit)
                b.butterfly(r.x + r.w * (i + 1) / (n + 1), r.y + r.h + 40 + rnd(0, 25));
        }
        if (b.out.size() + 9 <= fullLimit) b.loop();
    }
    // Pass 1: every platform gets its core shading before any extra detail.
    for (auto& r : rects) {
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2, top = r.y + r.h;
        b.box(cx, cy, r.w, r.h, Dark, 10);
        if (s.panels && r.w > 16 && r.h > 16) {
            b.box(cx, cy, r.w - 8, r.h - 8, Mid, 11);
            b.box(cx, cy - 2, r.w - 14, r.h - 16, Dark, 12);
        }
        b.box(cx, top - 1.5f, r.w, 3, Light, 20);
        b.box(cx, r.y + 1.5f, r.w, 3, Mid, 20);
        b.box(r.x + 1, cy, 2, r.h, Accent, 21);
        b.box(r.x + r.w - 1, cy, 2, r.h, Accent, 21);
        if (s.glow) {
            b.box(cx, top + 3, r.w, 6, Glow, 2, 0, 1);
            b.box(cx, top + 9, r.w, 18, Glow, 1, 0, 1);
        }
    }
    // Pass 2: theme detail.
    for (auto& r : rects) {
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2, top = r.y + r.h;
        if (s.studs)
            for (float x : {r.x + 7, r.x + r.w - 7})
                for (float y : {r.y + 7, top - 7}) {
                    b.box(x, y, 6, 6, Accent, 25, 45);
                    b.box(x, y, 2.5f, 2.5f, Light, 26, 45);
                }
        if (s.bricks) {
            int row = 0;
            for (float y = r.y + 15; y < top - 4; y += 15, row++) {
                b.box(cx, y, r.w - 6, 1.5f, Dark, 14);
                for (float x = r.x + (row % 2 ? 15 : 30); x < r.x + r.w - 4; x += 30)
                    b.box(x, y - 7.5f, 1.5f, 13, Dark, 14);
            }
        }
        if (s.stripes)
            for (float x = r.x + 20; x < r.x + r.w - 10; x += 30 / s.density)
                b.box(x, cy, 3, std::min(r.h * .7f, 28.f), Accent, 15, 30);
        if (s.crystals)
            for (float x = r.x + 12; x < r.x + r.w - 8; x += rnd(35, 60) / s.density) {
                float h = rnd(9, 18);
                b.box(x, top + 1, h, h, Mid, 16, 45);
                b.box(x, top + 2, h * .55f, h * .55f, Light, 17, 45);
                b.box(x + h * .6f, top, h * .6f, h * .6f, Accent, 15, 45);
            }
        if (s.vines)
            for (float x = r.x + 10; x < r.x + r.w - 5; x += rnd(28, 50) / s.density) {
                float len = rnd(14, 40);
                b.box(x, r.y - len / 2, 2, len, Mid, 8);
                for (float y = 6; y < len; y += 9)
                    b.box(x + ((int)(y / 9) % 2 ? 3 : -3), r.y - y, 5, 5, Light, 9, 45);
            }
        int count = (int)(r.w / 45 * s.density) + 1;
        if (s.stars)
            for (int i = 0; i < count; i++) {
                float x = rnd(r.x, r.x + r.w), y = top + rnd(30, 110), k = rnd(6, 11);
                b.box(x, y, k, 1.2f, Light, 3, 0, 1);
                b.box(x, y, 1.2f, k, Light, 3, 0, 1);
            }
        if (s.fireflies)
            for (int i = 0; i < count; i++) {
                float x = rnd(r.x, r.x + r.w), y = top + rnd(10, 75);
                b.box(x, y, 3, 3, Light, 31, 45);
                b.box(x, y, 9, 9, Glow, 30, 45);
            }
        if (s.petals)
            for (int i = 0; i < count; i++) {
                float x = rnd(r.x + 6, r.x + r.w - 6);
                for (int k = 0; k < 2; k++) b.box(x, top + 7, 9, 4, Accent, 32, k * 90 + 45);
                b.box(x, top + 7, 3, 3, Light, 33);
            }
        if (!s.ids.empty())
            for (int i = 0; i < count; i++)
                b.custom(s.ids[rng() % s.ids.size()], rnd(r.x, r.x + r.w), top + 15, rnd(.5f, 1.f));
    }
}

inline RGB mix(RGB a, RGB b, float t) {
    return {(int)(a.r + (b.r - a.r) * t), (int)(a.g + (b.g - a.g) * t), (int)(a.b + (b.b - a.b) * t)};
}

} // namespace deco
