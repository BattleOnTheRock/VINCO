// What the look "Modern" of the displays writes and moves with (2026-12-31, widget_modern.inc): how small a word may be, numbers that stand still
// while they change, a whole number that does not flicker between two, and the slow breathing of what is low. The older looks do not use it.
// No game, no drawing: tests/widgetbasetest.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vhwbase {
// ---- Words ------------------------------------------------------------------------------------------------------------------------
// Sizes are shares of the window's height. At 1080 lines 0.0100 is 10.8 pixels: grey on glass over a street, nobody could read it. Scaled
// displays are no matter here (the overlay counts real pixels), so the small screen is the one that counts.
constexpr float kLeast = 0.0118f;      // 12.7 pixels at 1080 lines; a display somebody made smaller shrinks with it
constexpr float kSmall = 0.0165f;      // below it a word on thin glass gets a soft dark edge
constexpr float kTightest = 0.0108f;   // what a long word in a narrow room may shrink to
struct Line { float y, size; };
constexpr Line readable(float y, float size) {  // larger round the same middle; Y is the top of the line
    return size > 0.f && size < kLeast ? Line{y - (kLeast - size) * 0.6f, kLeast} : Line{y, size};
}
// The size for a text that is WIDE at SIZE and has ROOM: a little smaller first. What still does not fit then is cut by who draws it.
inline float fitted(float size, float wide, float room) {
    if (wide <= room || wide <= 0.f) return size;
    return size * std::clamp(room / wide, std::min(1.f, std::max(0.82f, kTightest / size)), 1.f);
}
constexpr bool bright(uint32_t rgba) { return (rgba >> 24 & 0xFF) + (rgba >> 16 & 0xFF) + (rgba >> 8 & 0xFF) > 380; }
// The quiet greys on thin glass, one step lighter: at noon they were as grey as the street behind them.
constexpr uint32_t onGlass(uint32_t rgba) {
    switch (rgba >> 8) {
        case 0x8C95A3: return 0xB9C1CC00u | (rgba & 0xFFu);
        case 0xAEB6C2: return 0xCDD4DD00u | (rgba & 0xFFu);
        default: return rgba;
    }
}

// ---- Numbers ----------------------------------------------------------------------------------------------------------------------
// In the overlay's font the 1 is narrower than the other digits: a speed in the middle, or a height that ends at the edge, jumped sideways
// at every 1. So a 1 gets the room of the others and stands in the middle of it; what is between them is written in one piece.
constexpr float kDigit = 0.555f;  // of the size, the width of every digit but the 1 (font_widths.h)
struct Piece { std::string text; float at = 0.f, wide = 0.f; bool one = false; };  // AT: from the left end
template <class Width> std::vector<Piece> piecesOf(const std::string& s, float size, Width&& width, float* whole) {
    std::vector<Piece> all;
    float at = 0.f;
    for (std::size_t i = 0; i < s.size();) {
        Piece p;
        p.at = at, p.one = s[i] == '1';
        std::size_t end = i + 1;
        while (!p.one && end < s.size() && s[end] != '1') ++end;
        p.text = s.substr(i, end - i), p.wide = p.one ? kDigit * size : width(p.text, size);
        at += p.wide, i = end;
        all.push_back(std::move(p));
    }
    *whole = at;
    return all;
}
// A whole number of VALUE that stays SHOWN until the value is clearly nearer to another: at 49.5 it changed in every frame.
inline int steady(int shown, float value) {
    if (!std::isfinite(value)) return shown;
    return std::fabs(value - static_cast<float>(shown)) <= 0.6f ? shown : static_cast<int>(std::lround(value));
}

// Money that came or went, where the whole amount has no room: "+$12K", "-$1.2M". SIGN: with its currency, "+$".
inline std::string shortAmount(const std::string& sign, int64_t amount) {
    if (amount < 1000) return sign + std::to_string(amount);
    if (amount < 1000000) return sign + std::to_string(std::min<int64_t>((amount + 500) / 1000, 999)) + "K";
    const int64_t tenths = (amount + 50000) / 100000;
    return sign + std::to_string(tenths / 10) + (tenths % 10 ? "." + std::to_string(tenths % 10) : std::string()) + "M";
}

// ---- Shapes that fill -------------------------------------------------------------------------------------------------------------
// The part of a shape that lies below TOP (y grows downwards): a star that fills up from its foot. XY: N points, their x and y in turn. OUT has
// room for 2 * N + 2 points. Gives back how many there are, 0: nothing of it.
inline int below(const float* xy, int n, float top, float* out) {
    int m = 0;
    for (int i = 0; i < n; ++i) {
        const float x0 = xy[i * 2], y0 = xy[i * 2 + 1], x1 = xy[(i + 1) % n * 2], y1 = xy[(i + 1) % n * 2 + 1];
        if (y0 >= top) out[m * 2] = x0, out[m * 2 + 1] = y0, ++m;
        if ((y0 >= top) != (y1 >= top)) out[m * 2] = x0 + (x1 - x0) * (top - y0) / (y1 - y0), out[m * 2 + 1] = top, ++m;
    }
    return m >= 3 ? m : 0;
}

// ---- Breathing --------------------------------------------------------------------------------------------------------------------
// From 1 down to LOW and back in PERIOD milliseconds, in steps too small to be seen: a wave without steps has the whole overlay painted
// anew in every frame. MOVES false (Widget motion: Off, the arrange screen): it stays at 1.
constexpr int kSteps = 8;
inline float wave(uint64_t ms, uint32_t period) {  // 1 at the start, 0 in the middle
    const float t = static_cast<float>(ms % period) / static_cast<float>(period);
    return std::round((0.5f + 0.5f * std::cos(t * 6.2831853f)) * kSteps) / kSteps;
}
inline float breath(uint64_t ms, uint32_t period, float low, bool moves) { return moves && period ? low + (1.f - low) * wave(ms, period) : 1.f; }
}  // namespace vhwbase
