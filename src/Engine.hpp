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
enum Chan { Dark, Mid, Light, Accent, Glow, Shadow, Shine, ChanCount };
enum Group { All, FrameA, FrameB, LoopA, LoopB, GroupCount };

struct Style {
    RGB base{40, 90, 220}, accent{90, 230, 255};
    bool glow = true, studs = true, panels = true, crystals = false, vines = false,
         bricks = false, stripes = false, stars = false, fireflies = false,
         butterflies = false, petals = false, pillar = false;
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
    s.pillar = has({"pillar", "column", "greek"});
    if (s.pillar) { s.base = {210, 205, 192}; s.accent = {150, 128, 98}; }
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

struct Ids { int base = 211; int chan[ChanCount]{}; int group[GroupCount]{}; int glow = 0; float glowW = 30, glowH = 30; };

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
    // Soft see-through light or shadow, using the glow object the user picked.
    void soft(float cx, float cy, float w, float h, int chan, int z) {
        if (ids.glow <= 0) {   // no glow picked yet: three faint squares instead
            for (float k : {1.f, .65f, .35f}) box(cx, cy, w * k, h * (.4f + .6f * k), chan, z);
            return;
        }
        push("1," + std::to_string(ids.glow) + ",2," + num(cx) + ",3," + num(cy) + ",21," +
             std::to_string(ids.chan[chan]) + ",24,3,25," + std::to_string(z) + ",128," +
             num(w / ids.glowW) + ",129," + num(h / ids.glowH) + ",64,1,67,1,121,1");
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

// A thin bar from one point to another: used for curves and cracks.
inline void stroke(Builder& b, float x1, float y1, float x2, float y2, float t, int chan, int z) {
    float dx = x2 - x1, dy = y2 - y1;
    b.box((x1 + x2) / 2, (y1 + y2) / 2, std::hypot(dx, dy) + t * .5f, t, chan, z,
          -std::atan2(dy, dx) * 57.29578f);
}

// Mid (stone) colour at any brightness, using the object's HSV setting.
inline void tone(Builder& b, size_t before, float v) {
    if (b.out.size() <= before) return;
    v = std::clamp(v, .3f, 1.25f);
    float shade = std::clamp((.92f - v) * 2.2f, 0.f, 1.f);       // 0 = lit, 1 = deep shadow
    int hue = shade > 0 ? 180 : 0;
    float sat = shade > 0 ? .4f + 3.2f * shade : 1.f;
    b.out.back() += ",41,1,43," + std::to_string(hue) + "a" + Builder::num(sat) + "a" + Builder::num(v) + "a0a0";
}
inline void stone(Builder& b, float x, float y, float w, float h, float v, int z, float rot = 0) {
    size_t n = b.out.size();
    b.box(x, y, w, h, Mid, z, rot);
    tone(b, n, v);
}
inline void line(Builder& b, float x1, float y1, float x2, float y2, float t, float v, int z) {
    size_t n = b.out.size();
    stroke(b, x1, y1, x2, y2, t, Mid, z);
    tone(b, n, v);
}
// Brightness across a round surface lit from the upper left (u goes 0 to 1).
inline float lit(float u) {
    float a = (u - .5f) * 2.9f;
    return .55f + .62f * std::max(0.f, std::cos(a + .55f));
}

// A round disc: 12 turned bars make a smooth 24-sided circle.
inline void disc(Builder& b, float cx, float cy, float radius, float v, int z) {
    for (int a = 0; a < 180; a += 15) stone(b, cx, cy, radius * 1.983f, radius * .261f * 1.02f, v, z, (float)a);
    stone(b, cx, cy, radius * 1.4f, radius * 1.4f, v, z);
}

// Scroll with a smooth raised spiral. side is -1 (left) or 1 (right).
inline void volute(Builder& b, float cx, float cy, float radius, int side) {
    disc(b, cx, cy, radius * 1.1f, .5f, 39);
    disc(b, cx, cy, radius * 1.02f, .92f, 40);
    int const steps = radius < 8 ? 30 : 48;
    float px = cx, py = cy + radius * .9f;
    for (int i = 1; i <= steps; i++) {
        float k = (float)i / steps, a = k * 13.2f, r = radius * .9f * std::pow(1 - k * .86f, 1.15f);
        float t = std::max(.7f, radius * .13f * (1 - k * .6f));
        float x = cx + side * std::sin(a) * r, y = cy + std::cos(a) * r;
        line(b, px + .45f, py - .6f, x + .45f, y - .6f, t, .52f, 41);
        line(b, px, py, x, y, t * .8f, 1.18f, 42);
        px = x, py = y;
    }
    b.box(cx, cy, radius * .22f, radius * .22f, Accent, 43, 45);
}

// A rounded ring seen from the side: half-round ends and shading from dark to light.
inline void torus(Builder& b, float cx, float y, float height, float width) {
    float rad = height / 2, mid = y + rad, half = width / 2 - rad;
    for (int side : {-1, 1}) disc(b, cx + side * half, mid, rad, .72f, 30);
    int const n = 7;
    for (int i = 0; i < n; i++) {
        float u = (i + .5f) / n;                       // 0 = underside, 1 = top
        float off = (u - .5f) * 2, inset = rad * (1 - std::sqrt(std::max(0.f, 1 - off * off)));
        stone(b, cx, y + height * u, width - 2 * inset, height / n + .25f,
              .56f + .66f * std::sin(u * 2.3f), 31);
    }
}

// A carved leaf: dark backing, rounded lobes, a centre rib and a curled tip.
inline void leaf(Builder& b, float x, float y, float height, float width, int z, float light) {
    for (int i = 0; i < 5; i++) {
        float u = i / 5.f, hw = width / 2 * (1 - u * u * .75f), ly = y + height * u;
        for (int side : {-1, 1}) {
            line(b, x, ly - .3f, x + side * (hw + .8f), ly + height * .1f - .3f, height * .17f, .45f, z);
            line(b, x, ly, x + side * hw, ly + height * .12f, height * .11f,
                 ((side > 0 ? 1.12f : .9f) - (i % 2) * .12f) * light, z + 1);
        }
    }
    line(b, x, y, x, y + height * .9f, .8f, .55f, z + 2);
    for (int a : {0, 45}) stone(b, x, y + height, width * .3f, width * .3f, .5f, z + 2, (float)a);
    for (int a : {0, 45}) stone(b, x, y + height - .4f, width * .2f, width * .2f, 1.18f, z + 3, (float)a);
}

// A weathered stone block with a lit top, shaded sides and a chipped edge.
inline void block(Builder& b, float cx, float y, float width, float height, int z) {
    stone(b, cx, y + height / 2, width, height, .88f, z + 1);
    stone(b, cx, y + height - height * .12f, width, height * .24f, 1.18f, z + 2);
    stone(b, cx, y + height * .1f, width, height * .2f, .62f, z + 2);
    for (int i = 0; i < 4; i++)   // soft shade fading in from the left
        stone(b, cx - width * (.47f - i * .06f), y + height / 2, width * .062f, height, .58f + i * .08f, z + 3);
}

// One weathered Greek pillar filling the area r.
inline void pillar(Builder& b, Rect r, std::mt19937& rng) {
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    float w = r.w, cx = r.x + w / 2, top = r.y + r.h;
    float cap = std::min(w * .95f, r.h * .27f), foot = std::min(w * .45f, r.h * .14f);
    float y0 = r.y + foot, y1 = top - cap, sw = w * .76f, h = y1 - y0, taper = .9f;
    // shaft with many deep grooves
    int const flutes = 9, strips = flutes * 5;
    float const profile[5] = {1.08f, .78f, .87f, .98f, 1.04f};
    for (int i = 0; i < strips; i++) {
        float u = (i + .5f) / strips, x = (u - .5f) * sw;
        // split each strip by height, so shadow gathers under the capital and above the base
        line(b, cx + x, y0, cx + x * taper, y1, sw / strips + .45f, lit(1 - u) * profile[4 - i % 5], 20);
    }
    // shadow thrown on the wall behind, down and to the right
    b.soft(cx - sw * .55f, r.y + r.h / 2, w * .9f, r.h * 1.05f, Shadow, 2);      // on the wall
    // base: broken ground blocks and two rounded rings
    block(b, cx - w * .36f, r.y, w * .58f, foot * .34f, 26);
    block(b, cx + w * .3f, r.y, w * .7f, foot * .34f, 26);
    torus(b, cx, r.y + foot * .34f, foot * .34f, w * 1.1f);
    stone(b, cx, r.y + foot * .74f, w * .9f, foot * .14f, .6f, 30);
    torus(b, cx, r.y + foot * .8f, foot * .22f, w * .96f);
    // capital: neck ring, two rows of leaves, scrolls, three-step top
    torus(b, cx, y1, cap * .09f, w * .9f);
    float ly = y1 + cap * .09f;
    stone(b, cx, ly + cap * .22f, w * .72f, cap * .44f, .55f, 33);
    for (int k = -2; k <= 2; k++) leaf(b, cx + k * w * .19f, ly + cap * .08f, cap * .34f, w * .2f, 34, .72f + .05f * k);
    for (int k = -2; k <= 1; k++) leaf(b, cx + (k + .5f) * w * .22f, ly, cap * .23f, w * .24f, 38, 1.f + .07f * k);
    for (int side : {-1, 1}) volute(b, cx + side * w * .52f, y1 + cap * .5f, cap * .13f, side);
    volute(b, cx, y1 + cap * .53f, cap * .08f, 1);
    block(b, cx, y1 + cap * .61f, w * 1.14f, cap * .09f, 44);
    block(b, cx, y1 + cap * .71f, w * 1.24f, cap * .11f, 44);
    block(b, cx, y1 + cap * .83f, w * 1.36f, cap * .17f, 44);
    // see-through shadows (left, under the top, above the base)
    b.soft(cx - sw * .33f, y0 + h / 2, sw * .55f, h, Shadow, 27);
    b.soft(cx, y1 - h * .03f, sw * 1.25f, h * .2f, Shadow, 27);
    b.soft(cx, y0 + h * .015f, sw * 1.2f, h * .08f, Shadow, 27);
    b.soft(cx, y1 + cap * .58f, w * 1.1f, cap * .2f, Shadow, 43);
    // blended light (from the right)
    b.soft(cx + sw * .2f, y0 + h * .5f, sw * .5f, h * .95f, Shine, 27);
    b.soft(cx + sw * .26f, y0 + h * .55f, sw * .18f, h * .75f, Shine, 27);
    b.soft(cx + w * .52f, y1 + cap * .53f, cap * .3f, cap * .3f, Shine, 46);
    b.soft(cx + w * .25f, top - cap * .03f, w * .9f, cap * .12f, Shine, 48);
    b.soft(cx + w * .25f, r.y + foot * .62f, w * .7f, foot * .3f, Shine, 36);
    // long broken cracks that cross the column, with chipped-out patches
    int cracks = std::clamp((int)(r.h / 100), 2, 4);
    for (int c = 0; c < cracks; c++) {
        float half = sw * taper * .47f;
        float x = cx - half, y = y0 + h * (c + rnd(.25f, .6f)) / cracks, slope = rnd(.1f, .8f);
        for (int i = 0; i < 9; i++) {
            float nx = x + half * 2 / 9, ny = std::clamp(y + (nx - x) * slope + rnd(-3.5f, 3.5f), y0 + 3, y1 - 5);
            float t = .4f + .9f * std::sin((i + .5f) / 9 * 3.14f);
            line(b, x + .3f, y - .9f, nx + .3f, ny - .9f, t * .6f, 1.22f, 28);
            line(b, x, y, nx, ny, t, .38f, 29);
            x = nx, y = ny;
        }
    }
}

inline bool needsGroups(Style const& s) { return s.butterflies; }

inline void decorate(Builder& b, std::vector<Rect> const& blocks, Style const& s, unsigned seed) {
    std::mt19937 rng(seed);
    auto rnd = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(rng); };
    auto rects = merge(blocks);
    if (rects.empty()) return;
    if (s.pillar) {   // the whole selection becomes one pillar
        float x0 = rects[0].x, y0 = rects[0].y, x1 = x0, y1 = y0;
        for (auto& r : rects) {
            x0 = std::min(x0, r.x); y0 = std::min(y0, r.y);
            x1 = std::max(x1, r.x + r.w); y1 = std::max(y1, r.y + r.h);
        }
        pillar(b, {x0, y0, x1 - x0, y1 - y0}, rng);
        return;
    }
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
