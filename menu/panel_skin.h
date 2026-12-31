// The colours of everything that lies over the game as a window of its own. One place for them (2026-12-26): a family of windows asks
// here and keeps no colours itself.
//
//   skinOf      the menu's own palette in the look, skin and colour mode the player has chosen (theme.h): the full page
//   panelSkin   Dark: the Slate colours (slate_tokens.h), whatever the menu's skin is. Light and High contrast: the menu's, as above.
//               The card and the strip, and the small look of conversations, notices and the guide card (notes_small.h). The phone, the
//               pause page and the look before of the notices still name the Slate colours themselves
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "slate_tokens.h"

namespace vhpanel {
struct Skin {  // 0xRRGGBBAA
    uint32_t ground, bar, card, raised, chosen, line, track, text, text2, text3, accent, ink, good, warn, bad;
    bool light = false;
};
// How much light is between two colours, 1 to 21 (WCAG): 4.5 and more reads well.
inline double contrast(uint32_t a, uint32_t b) {
    const auto light = [](uint32_t c) {
        const auto part = [](uint32_t v) { const double x = v / 255.0; return x <= 0.03928 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4); };
        return 0.2126 * part((c >> 24) & 0xFF) + 0.7152 * part((c >> 16) & 0xFF) + 0.0722 * part((c >> 8) & 0xFF);
    };
    const double x = light(a), y = light(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

// COLOUR: from the menu's dark palette to what the player has chosen (vhtheme::colour).
template <class Colour> Skin skinOf(Colour&& colour) {
    Skin s{};
    s.ground = colour(0x06080EFFu), s.bar = colour(0x0B111BFFu), s.card = colour(0x121B27FFu), s.raised = colour(0x172231FFu), s.chosen = colour(0x1B2B38FFu);
    s.line = colour(0x2A3948FFu), s.track = colour(0x293646FFu), s.text = colour(0xF2F6FAFFu), s.text2 = colour(0xC4D0DCFFu), s.text3 = colour(0x8795A7FFu);
    s.accent = colour(0x4FF0C0FFu), s.ink = colour(0x06231CFFu), s.good = colour(0x57E2A5FFu), s.warn = colour(0xF2C56BFFu), s.bad = colour(0xFF6574FFu);
    s.light = ((s.ground >> 24) + ((s.ground >> 16) & 0xFF) + ((s.ground >> 8) & 0xFF)) > 3 * 128;
    if (s.light)  // the menu's colours for a light ground are made for large shapes: as text they go darker until they read
        for (uint32_t* const c : {&s.text3, &s.accent, &s.good, &s.warn, &s.bad})
            for (int i = 0; i < 40 && (contrast(*c, s.card) < 4.6 || contrast(*c, s.chosen) < 4.6 || contrast(*c, s.ground) < 4.6); ++i) {
                const auto part = [c](int by) { return static_cast<uint32_t>(static_cast<float>((*c >> by) & 0xFF) * 0.95f) << by; };
                *c = part(24) | part(16) | part(8) | (*c & 0xFF);
            }
    return s;
}
// DARK: the player's colour mode is Dark (vhtheme::DARK).
template <class Colour> Skin panelSkin(bool dark, Colour&& colour) {
    if (!dark) return skinOf(colour);
    const auto full = [](uint32_t rgb) { return rgb << 8 | 0xFFu; };
    Skin s{};
    s.ground = full(vhslate::kSurface), s.bar = full(vhslate::kBg), s.card = full(vhslate::kRaised), s.raised = full(vhslate::kLine), s.chosen = full(vhslate::kTint);
    s.line = full(vhslate::kLineHot), s.track = full(vhslate::kLine), s.text = full(vhslate::kText), s.text2 = full(vhslate::kText2), s.text3 = full(0x9BA7A3);
    s.accent = full(vhslate::kMint), s.ink = full(vhslate::kInk), s.good = full(0x9AD6AC), s.warn = full(vhslate::kAmber), s.bad = full(0xE39B94);
    return s;
}
// A bill or a letter: paper is paper in every skin and mode.
inline Skin paperSkin() {
    Skin s{};
    s.ground = 0xF1EEE4FFu, s.bar = 0xE6E2D5FFu, s.card = 0xFAF8F1FFu, s.raised = 0xFFFFFFFFu, s.chosen = 0xDDE9E3FFu, s.line = 0xB9B4A4FFu, s.track = 0xD5D0C1FFu;
    s.text = 0x2A2A26FFu, s.text2 = 0x4E504AFFu, s.text3 = 0x65675FFFu, s.accent = 0x1F5F53FFu, s.ink = 0xFFFFFFFFu, s.good = 0x2A6A3AFFu, s.warn = 0x85530CFFu, s.bad = 0xA33328FFu, s.light = true;
    return s;
}
// The same colours on a ground that lets the game through. SOLID: 0 (nothing but the patches behind the words) to 1 (as they are). The bright
// beach shines through as well as the night, so the patches go darker and the quiet words lighter the less there is between them and the game.
inline uint32_t mixed(uint32_t a, uint32_t b, float part) {  // A, and PART of B in it
    uint32_t c = a & 0xFFu;
    for (int by = 8; by < 32; by += 8) c |= static_cast<uint32_t>(std::lround(static_cast<float>((a >> by) & 0xFF) * (1.f - part) + static_cast<float>((b >> by) & 0xFF) * part)) << by;
    return c;
}
inline bool strong(const Skin& s) { return !s.light && (s.ground >> 24) < 6 && ((s.ground >> 16) & 0xFF) < 6 && ((s.ground >> 8) & 0xFF) < 6; }  // High contrast: nearly black
constexpr float kStrong = 0.88f;  // High contrast: the ground is at least this solid
inline float dense(float solid) { return 0.78f + 0.22f * solid; }  // how solid the patch behind words is
inline Skin seeThrough(Skin s, float solid) {
    const float thin = 1.f - std::clamp(solid, 0.f, 1.f), deep = (s.light ? 0.5f : 0.45f) * thin;
    const uint32_t end = s.light ? 0xFFFFFFFFu : 0x000000FFu;
    for (uint32_t* const c : {&s.ground, &s.bar, &s.card}) *c = mixed(*c, end, deep);
    s.chosen = mixed(s.chosen, end, deep * 0.85f), s.text2 = mixed(s.text2, s.text, 0.6f * thin), s.text3 = mixed(s.text3, s.text, 0.6f * thin);
    for (uint32_t* const c : {&s.accent, &s.good, &s.warn, &s.bad}) *c = mixed(*c, s.text, 0.3f * thin);
    s.line = mixed(s.line, s.text, 0.25f * thin);
    return s;
}
// Night blue with a cyan light, the colours of the mod manager (mod_shelf.h), in the colour mode Dark.
inline Skin deckSkin() {
    Skin s = panelSkin(true, [](uint32_t c) { return c; });
    s.ground = 0x0A131CFFu, s.bar = 0x0A141EFFu, s.card = 0x101E2AFFu, s.raised = 0x182B3AFFu, s.chosen = 0x0F3B44FFu, s.line = 0x2B6A75FFu, s.track = 0x2A3E4DFFu;
    s.text = 0xF2F6FAFFu, s.text2 = 0xC4D0DCFFu, s.text3 = 0x9FB0C0FFu, s.accent = 0x2EE6DCFFu, s.ink = 0x04201EFFu, s.good = 0x57E2A5FFu, s.warn = 0xF2C56BFFu, s.bad = 0xFF7F8AFFu;
    return s;
}
}  // namespace vhpanel
