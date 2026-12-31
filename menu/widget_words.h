// Words beside a value on the displays (2026-12-31): the value always wins. A word that would run into it gets smaller, by a fifth at most,
// and then shorter; one that fits is not touched. In German and Spanish they are longer than the boxes were made for.
// Sizes as the displays have them: a text's size and its y are shares of the screen's height, a room is one of its width.
// No game, no drawing: tests/widgetwordstest.cpp.
#pragma once
#include <algorithm>
#include <string>

#include "font_widths.h"

namespace vhwords {
constexpr float kAcross = 9.f / 16.f;
constexpr float kGap = 0.0025f;      // between a word and the value, at least
constexpr float kSmallest = 0.82f;   // of its size; below that it is cut

inline float wide(const std::string& s, float size) { return vhfont::width(s, size) * kAcross; }
inline float roomBeside(float whole, const std::string& value, float size) { return value.empty() ? whole : whole - wide(value, size) - kGap; }

struct Fit {
    std::string text;
    float size = 0.f;
    float down = 0.f;      // so much lower it begins, to stand on the same line as before
    bool as_is = true;
};
// SHOWN: in the player's language already. NUMBER: an amount is never cut, half a number is a wrong one: it is left out.
inline Fit beside(const std::string& shown, float size, float room, bool number = false) {
    const float is = wide(shown, size);
    if (is <= room) return {shown, size, 0.f, true};
    const float small = size * std::clamp(room / std::max(is, 1e-6f), kSmallest, 1.f), down = (size - small) * 1.08f;
    if (wide(shown, small) <= room * 1.001f) return {shown, small, down, false};
    if (number || room <= 0.f) return {std::string(), small, down, false};
    return {vhfont::cut(shown, small * kAcross, room), small, down, false};
}
// "Sea level  412 m" in one text: only the word is cut.
inline std::string before(const std::string& word, const std::string& value, float size, float room) {
    const std::string all = word + "  " + value;
    if (wide(all, size) <= room) return all;
    const float left = room - wide("  " + value, size);
    return left <= 0.f ? value : vhfont::cut(word, size * kAcross, left) + "  " + value;
}

// The points of the compass. "E" and "W" cannot stand in the language files: they are keys on the keyboard as well, and the hint "E" would
// become "O" with them. So these two are the first letter of the whole word. TR: English to the player's language.
template <class Tr> std::string point(const char* name, Tr&& tr) {
    const std::string english = name;
    if (english != "E" && english != "W") return tr(english);
    const std::string whole = tr(std::string(english == "E" ? "East" : "West"));
    const char *from = whole.c_str(), *to = from;
    if (!*from) return english;
    vhfont::nextChar(to);
    return std::string(from, to);
}
}  // namespace vhwords
