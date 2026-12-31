// The parts the mod manager (mod_shelf.h) and the menu's look Modern (vinco_ui.h, redesign_view.inc) are made of: colours, panels, signs,
// slanted tabs, switches, buttons, ground and foot. One place for that look (2026-12-30, taken out of mod_shelf.h).
// Knows neither the game nor the pages. Places are pixels of a 1920 x 1080 window, as in hub_ui.h.
#pragma once

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>

#include "hub_ui.h"

namespace vhdeck {
using vhhub::alpha;
using vhhub::Rect;
using vhhub::softFrame;
using vhhub::softR;
using vhhub::T;
using vhhub::TC;
using vhhub::TCin;

// ---------------------------------------------------------------- colours, shapes
constexpr uint32_t kGlow = 0x2EE6DCFF;     // the edges and what is chosen
constexpr uint32_t kGlass = 0x09121BF2, kGlassAlt = 0x0F1C28F2, kEdge = 0x1F5A63FF;
constexpr uint32_t kRowFill = 0x0C1722F0, kGround = 0x04080EE6, kFoot = 0x050B12F0;
constexpr uint32_t kInkText = 0xF2F6FAFF, kQuietText = 0xC4D0DCFF;  // vhui::kText, kSoft
constexpr float kRadPanel = 14.f, kRadRow = 10.f, kRadField = 8.f;
inline void shape(std::initializer_list<float> px, uint32_t c) {
    float p[32];
    int n = 0;
    for (const float v : px)
        if (n < 32) p[n] = n % 2 ? vhhub::fy(v) : vhhub::fx(v), ++n;
    vinco::draw::polygon(p, n / 2, vhtheme::colour(c));
}
inline void blend(std::initializer_list<float> px, uint32_t from, uint32_t to, float y0, float y1) {
    float p[32];
    int n = 0;
    for (const float v : px)
        if (n < 32) p[n] = n % 2 ? vhhub::fy(v) : vhhub::fx(v), ++n;
    vinco::draw::polygonBlend(p, n / 2, vhtheme::colour(from), vhtheme::colour(to), 0, vhhub::fy(y0), 0, vhhub::fy(y1));
}
inline void stroke(float x1, float y1, float x2, float y2, float thick, uint32_t c) {
    const float dx = x2 - x1, dy = y2 - y1, len = std::hypot(dx, dy);
    if (len < 0.01f) return;
    const float ux = dx / len * thick / 2, uy = dy / len * thick / 2;
    shape({x1 - ux - uy, y1 - uy + ux, x1 - ux + uy, y1 - uy - ux, x2 + ux + uy, y2 + uy - ux, x2 + ux - uy, y2 + uy + ux}, c);
}
inline void ring(float cx, float cy, float r, float thick, uint32_t c, int steps = 20) {
    for (int i = 0; i < steps; ++i) {
        const float a = i * 6.28319f / steps, b = (i + 1) * 6.28319f / steps;
        stroke(cx + std::cos(a) * r, cy + std::sin(a) * r, cx + std::cos(b) * r, cy + std::sin(b) * r, thick, c);
    }
}
inline void panel(const Rect& r) {
    softR(r, kGlass, 14);
    softFrame(r, alpha(kEdge, 0xC0), 14);
}

// ---------------------------------------------------------------- signs
enum Sign { S_PUZZLE, S_LIST, S_LAYERS, S_USER, S_BOX, S_CHECK, S_HEART, S_WHEEL, S_CASE, S_GLOBE, S_SCREEN, S_WRENCH, S_MORE, S_SEARCH, S_STAR, S_POWER,
            S_ALARM, S_GRID, S_GEAR, S_PLAY, S_CROSS, S_CITY, S_TICK,
            S_HOME, S_PLACE, S_PEOPLE, S_FLASK, S_LEFT, S_RIGHT, S_DOWN };
inline void sign(int which, float cx, float cy, float size, uint32_t c, float t = 2.f) {
    const float h = size / 2;
    const auto L = [&](float a, float b, float d, float e) { stroke(cx + a * h, cy + b * h, cx + d * h, cy + e * h, t, c); };
    const auto P = [&](std::initializer_list<float> uv, bool closed) {
        const float* p = uv.begin();
        const int n = static_cast<int>(uv.size() / 2);
        for (int i = 0; i + 1 < n; ++i) L(p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3]);
        if (closed) L(p[2 * n - 2], p[2 * n - 1], p[0], p[1]);
    };
    switch (which) {
        case S_PUZZLE:
            P({-0.8f, -0.4f, -0.3f, -0.4f, -0.3f, -0.8f, 0.2f, -0.8f, 0.2f, -0.4f, 0.6f, -0.4f, 0.6f, 0.f, 0.95f, 0.f, 0.95f, 0.45f, 0.6f, 0.45f, 0.6f, 0.85f, -0.8f,
               0.85f, -0.8f, 0.45f, -0.45f, 0.45f, -0.45f, 0.f, -0.8f, 0.f}, true);
            break;
        case S_LIST:
            for (int k = -1; k <= 1; ++k) L(-0.85f, k * 0.55f, -0.65f, k * 0.55f), L(-0.3f, k * 0.55f, 0.85f, k * 0.55f);
            break;
        case S_LAYERS:
            P({0.f, -0.85f, 0.85f, -0.4f, 0.f, 0.05f, -0.85f, -0.4f}, true), P({-0.85f, 0.05f, 0.f, 0.5f, 0.85f, 0.05f}, false), P({-0.85f, 0.45f, 0.f, 0.9f, 0.85f, 0.45f}, false);
            break;
        case S_USER: ring(cx, cy - 0.4f * h, 0.4f * h, t, c), P({-0.75f, 0.85f, -0.6f, 0.35f, -0.25f, 0.15f, 0.25f, 0.15f, 0.6f, 0.35f, 0.75f, 0.85f}, true); break;
        case S_BOX:
            P({0.f, -0.88f, 0.78f, -0.44f, 0.78f, 0.44f, 0.f, 0.88f, -0.78f, 0.44f, -0.78f, -0.44f}, true);
            L(0.f, 0.f, -0.78f, -0.44f), L(0.f, 0.f, 0.78f, -0.44f), L(0.f, 0.f, 0.f, 0.88f);
            break;
        case S_CHECK: ring(cx, cy, 0.85f * h, t, c, 24), P({-0.4f, 0.02f, -0.1f, 0.34f, 0.44f, -0.3f}, false); break;
        case S_TICK: P({-0.6f, 0.02f, -0.15f, 0.5f, 0.66f, -0.46f}, false); break;
        case S_HEART: P({0.f, 0.8f, -0.85f, -0.05f, -0.8f, -0.5f, -0.42f, -0.72f, 0.f, -0.35f, 0.42f, -0.72f, 0.8f, -0.5f, 0.85f, -0.05f}, true); break;
        case S_WHEEL:
            ring(cx, cy, 0.85f * h, t, c, 24), ring(cx, cy, 0.25f * h, t, c, 12);
            L(-0.8f, 0.f, -0.25f, 0.f), L(0.25f, 0.f, 0.8f, 0.f), L(0.f, 0.25f, 0.f, 0.8f);
            break;
        case S_CASE: P({-0.85f, -0.35f, 0.85f, -0.35f, 0.85f, 0.75f, -0.85f, 0.75f}, true), P({-0.35f, -0.35f, -0.35f, -0.75f, 0.35f, -0.75f, 0.35f, -0.35f}, false), L(-0.85f, 0.15f, 0.85f, 0.15f); break;
        case S_GLOBE:
            ring(cx, cy, 0.85f * h, t, c, 24), L(-0.85f, 0.f, 0.85f, 0.f), P({0.f, -0.85f, 0.4f, -0.4f, 0.4f, 0.4f, 0.f, 0.85f, -0.4f, 0.4f, -0.4f, -0.4f}, true);
            break;
        case S_SCREEN: P({-0.88f, -0.7f, 0.88f, -0.7f, 0.88f, 0.4f, -0.88f, 0.4f}, true), L(0.f, 0.4f, 0.f, 0.8f), L(-0.4f, 0.8f, 0.4f, 0.8f); break;
        case S_WRENCH: P({-0.85f, 0.6f, -0.6f, 0.85f, 0.25f, 0.f, 0.6f, 0.05f, 0.88f, -0.25f, 0.82f, -0.55f, 0.52f, -0.28f, 0.28f, -0.52f, 0.55f, -0.82f, 0.25f, -0.88f, -0.05f, -0.6f, 0.f, -0.25f}, true); break;
        case S_MORE:
            for (int k = -1; k <= 1; ++k) softR({cx + k * 0.62f * h - t, cy - t, 2 * t, 2 * t}, c, 2);
            break;
        case S_SEARCH: ring(cx - 0.15f * h, cy - 0.15f * h, 0.6f * h, t, c), L(0.32f, 0.32f, 0.85f, 0.85f); break;
        case S_STAR:
            for (int k = 0; k < 10; ++k) {
                const float a = (-90.f + k * 36.f) * 0.0174533f, b = (-54.f + k * 36.f) * 0.0174533f, ra = k % 2 ? 0.4f : 0.92f, rb = k % 2 ? 0.92f : 0.4f;
                L(std::cos(a) * ra, std::sin(a) * ra, std::cos(b) * rb, std::sin(b) * rb);
            }
            break;
        case S_POWER: P({-0.5f, -0.55f, -0.8f, -0.05f, -0.62f, 0.52f, 0.f, 0.82f, 0.62f, 0.52f, 0.8f, -0.05f, 0.5f, -0.55f}, false), L(0.f, -0.88f, 0.f, 0.05f); break;
        case S_ALARM: P({0.f, -0.8f, 0.88f, 0.75f, -0.88f, 0.75f}, true), L(0.f, -0.25f, 0.f, 0.25f), L(0.f, 0.46f, 0.f, 0.52f); break;
        case S_GRID:
            for (int k = 0; k < 4; ++k) softR({cx + (k % 2 ? 0.12f : -0.82f) * h, cy + (k / 2 ? 0.12f : -0.82f) * h, 0.7f * h, 0.7f * h}, c, 2);
            break;
        case S_GEAR:
            ring(cx, cy, 0.6f * h, t, c, 20), ring(cx, cy, 0.22f * h, t, c, 12);
            for (int k = 0; k < 8; ++k) {
                const float a = k * 0.785398f;
                L(std::cos(a) * 0.62f, std::sin(a) * 0.62f, std::cos(a) * 0.92f, std::sin(a) * 0.92f);
            }
            break;
        case S_PLAY: P({-0.5f, -0.75f, 0.75f, 0.f, -0.5f, 0.75f}, true); break;
        case S_HOME: P({-0.88f, 0.f, 0.f, -0.82f, 0.88f, 0.f}, false), P({-0.62f, -0.2f, -0.62f, 0.82f, 0.62f, 0.82f, 0.62f, -0.2f}, false), P({-0.18f, 0.82f, -0.18f, 0.25f, 0.18f, 0.25f, 0.18f, 0.82f}, false); break;
        case S_PLACE:
            P({0.f, 0.9f, -0.5f, 0.2f, -0.62f, -0.25f, -0.44f, -0.7f, 0.f, -0.9f, 0.44f, -0.7f, 0.62f, -0.25f, 0.5f, 0.2f}, true), ring(cx, cy - 0.28f * h, 0.2f * h, t, c, 10);
            break;
        case S_PEOPLE:
            ring(cx - 0.3f * h, cy - 0.35f * h, 0.34f * h, t, c, 14), P({-0.95f, 0.75f, -0.8f, 0.28f, -0.3f, 0.15f, 0.2f, 0.28f, 0.35f, 0.75f}, true);
            P({0.2f, -0.72f, 0.5f, -0.62f, 0.62f, -0.35f, 0.5f, -0.08f, 0.25f, 0.f}, false), P({0.42f, 0.22f, 0.78f, 0.34f, 0.95f, 0.75f, 0.62f, 0.75f}, false);
            break;
        case S_FLASK: P({-0.28f, -0.85f, -0.28f, -0.2f, -0.78f, 0.62f, -0.62f, 0.85f, 0.62f, 0.85f, 0.78f, 0.62f, 0.28f, -0.2f, 0.28f, -0.85f}, false), L(-0.45f, -0.85f, 0.45f, -0.85f), L(-0.52f, 0.32f, 0.52f, 0.32f); break;
        case S_LEFT: P({0.3f, -0.6f, -0.3f, 0.f, 0.3f, 0.6f}, false); break;
        case S_RIGHT: P({-0.3f, -0.6f, 0.3f, 0.f, -0.3f, 0.6f}, false); break;
        case S_DOWN: P({-0.6f, -0.3f, 0.f, 0.3f, 0.6f, -0.3f}, false); break;
        case S_CROSS: L(-0.6f, -0.6f, 0.6f, 0.6f), L(-0.6f, 0.6f, 0.6f, -0.6f); break;
        default: P({-0.88f, 0.85f, -0.88f, -0.1f, -0.4f, -0.1f, -0.4f, -0.7f, 0.1f, -0.85f, 0.1f, 0.1f, 0.5f, 0.1f, 0.5f, -0.35f, 0.88f, -0.35f, 0.88f, 0.85f}, true); break;
    }
}
// ---------------------------------------------------------------- the mouse
struct Pointer { float x = -1.f, y = -1.f; };  // -1: not there
inline Pointer& pointer() {
    static Pointer p;
    return p;
}
inline bool over(const Rect& r) { return pointer().x >= 0 && r.contains(pointer().x, pointer().y); }

// ---------------------------------------------------------------- cards, fields, buttons
// A filled card with a fine edge. The edge is a card a pixel larger under it: a third of what an outline of its own costs, and a page has
// thirty rows. FILL has to be nearly opaque.
inline void plate(const Rect& r, uint32_t fill, uint32_t edge, float radius) {
    softR(r, edge, radius);
    softR({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, fill, radius - 1);
}
// A row or a card: quiet, under the mouse, or the chosen one with the light around it.
inline void field(const Rect& r, bool chosen, bool hot, float radius = kRadRow) {
    if (!chosen) return plate(r, hot ? kGlassAlt : kRowFill, alpha(kEdge, 0x90), radius);
    softR(r, alpha(kGlow, 0x26), radius);
    softFrame(r, kGlow, radius);
    softFrame({r.x - 1, r.y - 1, r.w + 2, r.h + 2}, alpha(kGlow, 0x90), radius + 1);
}
inline void box(const Rect& r, bool hot) { plate(r, kGlassAlt, hot ? kGlow : kEdge, kRadField); }  // a search field, a choice, a quiet button
// One of several: an entry of the left column.
inline void entry(const Rect& r, bool chosen, bool hot) {
    if (chosen) softR(r, alpha(kGlow, 0x2A), kRadField), softFrame(r, kGlow, kRadField);
    else if (hot) softR(r, alpha(kGlow, 0x12), kRadField);
}
// The main button's colours. White on teal reads in Dark; the other colour modes turn white round, there it is ink on the accent.
inline uint32_t actionFill(bool hot) { return vhtheme::mode() != vhtheme::HIGH_CONTRAST ? (hot ? 0x139590FFu : 0x0F7F7BFFu) : kGlow; }
inline uint32_t actionInk() { return vhtheme::mode() == vhtheme::DARK ? 0xFFFFFFFFu : 0x06231CFFu; }
inline void action(const Rect& r, bool hot) { softR(r, actionFill(hot), kRadField), softFrame(r, kGlow, kRadField); }
inline void chevron(float cx, float cy, uint32_t c, float up = 1.f) { stroke(cx - 5, cy - 3 * up, cx, cy + 3 * up, 1.8f, c), stroke(cx, cy + 3 * up, cx + 5, cy - 3 * up, 1.8f, c); }
// A field with a name and the value it has now; the click goes to the next one or opens the list.
inline void choice(const Rect& r, const char* what, const std::string& value, bool hot) {
    box(r, hot);
    const vhlang::Shown name = vhlang::shown(std::string(what));
    const float nameW = vhhub::textWidth(name, 13);
    TC(name, r.x + 14, r.y, r.h, 13, 0x8795A7FF);
    TCin(value, r.x + 22 + nameW, r.y, r.h, 13.5f, r.w - nameW - 52, kInkText, 0);
    chevron(r.x + r.w - 18, r.y + r.h / 2, kQuietText);
}
// The switch with its word in it, right-aligned at XR: LIT ones have the colour, the others are quiet. STOPPED: it cannot be used.
constexpr float kPillW = 108.f, kPillH = 30.f;
inline void pill(float xr, float cy, const char* word, uint32_t c, bool on, bool lit, bool stopped = false) {
    const Rect r{xr - kPillW, cy - kPillH / 2, kPillW, kPillH};
    softR(r, alpha(c, lit ? 0x2C : 0x14), 15);
    TCin(word, r.x + 12, r.y, r.h, 13, 46, lit && !stopped ? kInkText : c, 0);
    softR({xr - 46, cy - 11, 40, 22}, on && !stopped ? c : vhhub::trackOff(), 11);
    softR({on ? xr - 27.f : xr - 44.f, cy - 9, 18, 18}, stopped ? 0x8795A7FF : vhhub::knobColour(), 9);
}

// ---------------------------------------------------------------- the frame of a page
inline void ground() {
    vhhub::R(0, 0, vhhub::kRefW, vhhub::kRefH, kGround);  // the game shines through a little
    blend({0, 0, 1920, 0, 1920, 420, 0, 420}, 0x0E3A4A50, 0x04080E00, 0, 420);
}
inline void wordmark(const std::string& name, const std::string& line, float room) {
    T(name, 52, 26, 40, kInkText);
    TCin(line, 54, 74, 22, 15, room, kQuietText, 0);
}
// The bar of slanted tabs, the open one lit. It starts at X; every tab is as wide as its words, FILL gives what is left of ROOM to all of
// them. When the words need more than ROOM they get smaller (to 80 %), then cut. ON_HIT gets the place and the number of each.
constexpr float kTabTop = 32.f, kTabBottom = 108.f, kTabLean = 14.f;
struct TabSizes { float px = 16.f, sign = 24.f, before = 42.f, text = 66.f, after = 20.f; };  // where the sign's middle and the word start
inline float tabWidth(const std::string& name, float px) { return vhhub::textWidth(name, px); }
template <class Click>
inline void slantTabs(const std::vector<std::string>& names, const int* signs, int signCount, int active, float x, float room, bool fill, const TabSizes& s, Click&& onHit) {
    const float y0 = kTabTop, y1 = kTabBottom, lean = kTabLean;
    if (names.empty()) return;
    std::vector<float> widths;
    float words = 0;
    for (const std::string& name : names) widths.push_back(tabWidth(name, s.px)), words += widths.back();
    const float air = (s.text + s.after) * names.size(), scale = std::min(1.f, std::max(0.f, room - air) / std::max(1.f, words));
    const float more = fill ? std::max(0.f, room - air - words) / names.size() : 0.f, whole = air + words * scale + more * names.size(), start = x;
    shape({x + lean, y0, x + whole + lean, y0, x + whole, y1, x, y1}, kGlass);
    for (size_t i = 0; i < names.size(); ++i) {
        const float word = widths[i] * scale, w = s.text + word + s.after + more, in = x + more / 2;
        const bool on = static_cast<int>(i) == active;
        const Rect r{x + lean / 2, y0, w, y1 - y0};
        if (on) {
            blend({x + lean, y0, x + w + lean, y0, x + w, y1, x, y1}, alpha(kGlow, 0x18), alpha(kGlow, 0x70), y0, y1);
            shape({x + 1, y1 - 4, x + w + 1, y1 - 4, x + w, y1, x, y1}, kGlow);
        } else if (over(r)) shape({x + lean, y0, x + w + lean, y0, x + w, y1, x, y1}, alpha(kGlow, 0x14));
        sign(signs[std::min<int>(static_cast<int>(i), signCount - 1)], in + s.before, (y0 + y1) / 2, s.sign, on ? kGlow : kQuietText, 2.2f);
        TCin(names[i], in + s.text, y0, y1 - y0, s.px, word + 1, on ? kInkText : kQuietText, 0);
        if (i) stroke(x + lean, y0, x, y1, 1.2f, alpha(kEdge, 0xC0));
        onHit(r, static_cast<int>(i));
        x += w;
    }
    stroke(start + lean, y0, start + whole + lean, y0, 1.4f, kEdge), stroke(start, y1, start + whole, y1, 1.4f, kEdge);
    stroke(start + lean, y0, start, y1, 1.4f, kEdge), stroke(start + whole + lean, y0, start + whole, y1, 1.4f, kEdge);
}
constexpr Rect kCloseButton{1826, 40, 54, 54};
inline void closeButton() {
    plate(kCloseButton, over(kCloseButton) ? kGlassAlt : kGlass, over(kCloseButton) ? kGlow : kEdge, kRadRow);
    sign(S_CROSS, kCloseButton.x + 27, kCloseButton.y + 27, 22, kInkText, 2.4f);
}
inline void foot(float y) {
    vhhub::R(0, y, vhhub::kRefW, vhhub::kRefH - y, kFoot);
    vhhub::hairline(0, y, vhhub::kRefW, 1, kEdge);
}
// The key that closes the menu, at the right end of the foot; returns where it starts.
inline float closeKey(const std::string& key, float xr, float cy) {
    const float keyW = std::max(34.f, vhhub::textWidth(key, 12.5f, true) + 18), words = vhhub::textWidth(std::string("CLOSE MENU"), 12.5f, true);
    const float x = xr - words - 10 - keyW;
    softR({x, cy - 13, keyW, 26}, 0x222B38FF, 5);
    TC(key, x + keyW / 2, cy - 13, 26, 12.5f, kGlow, 1);
    TC("CLOSE MENU", xr, cy - 13, 26, 12.5f, kInkText, 2);
    return x;
}
}  // namespace vhdeck
