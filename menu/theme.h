// Panel colour modes (Settings > Panel colours): Dark (the original look), Light and High contrast.
//
// Every rectangle and text of the menu goes through vhtheme::rect / vhtheme::text, which map the dark palette
// colour to the chosen mode. The pages keep their dark constants; the mapping is one place:
//   - a few palette colours have a fixed counterpart (selection, lines),
//   - grey/blue-grey colours (backgrounds, text) get their lightness turned round, keeping their tint,
//   - accent colours (mint, green, amber, red, blue) are darkened for Light and made pure for High contrast.
// Alpha is kept (High contrast makes near-opaque fills fully opaque). Results are cached per colour.
#pragma once

#include <algorithm>
#include <cstdint>
#include <unordered_map>

#include "../sdk/inc/main.h"

namespace vhtheme {

enum Mode { DARK = 0, LIGHT = 1, HIGH_CONTRAST = 2 };
constexpr int kModeCount = 3;

inline int& mode() {
    static int m = DARK;
    return m;
}

namespace detail {
struct Rgb { float r, g, b; };
inline Rgb split(uint32_t c) {
    return {((c >> 24) & 0xFF) / 255.f, ((c >> 16) & 0xFF) / 255.f, ((c >> 8) & 0xFF) / 255.f};
}
inline uint32_t join(Rgb v, uint32_t alpha) {
    auto ch = [](float x) { return static_cast<uint32_t>(std::clamp(x, 0.f, 1.f) * 255.f + 0.5f); };
    return (ch(v.r) << 24) | (ch(v.g) << 16) | (ch(v.b) << 8) | (alpha & 0xFF);
}

// Fixed counterparts of palette colours that the generic rule would make too weak (rgb only, alpha kept).
inline bool fixed(int m, uint32_t rgb, uint32_t& out) {
    switch (rgb) {
        case 0x1B2B38: case 0x1A2533:  // selected row / focus background
            out = m == LIGHT ? 0xCDEBE2 : 0x00508C;
            return true;
        case 0x2A3948: case 0x232C3A:  // lines and frames
            out = m == LIGHT ? 0xC0C8D2 : 0xA8A8A8;
            return true;
        case 0x293646:  // scroll track and quiet buttons (light text on it)
            out = m == LIGHT ? 0xC0C8D2 : 0x404040;
            return true;
        default:
            return false;
    }
}

inline uint32_t convert(int m, uint32_t c) {
    uint32_t alpha = c & 0xFF;
    uint32_t rgb = c >> 8, mapped;
    if (m == HIGH_CONTRAST && alpha >= 0xC0) alpha = 0xFF;
    if (fixed(m, rgb, mapped)) return (mapped << 8) | alpha;
    const Rgb v = split(c);
    const float hi = std::max({v.r, v.g, v.b}), lo = std::min({v.r, v.g, v.b});
    const float l = (hi + lo) * 0.5f, chroma = hi - lo;
    const bool accent = chroma >= 0.25f && l >= 0.2f;
    if (m == LIGHT) {
        if (accent) {  // darker accent on a light background, same hue
            const float f = l > 0.40f ? 0.40f / l : 1.f;
            return join({v.r * f, v.g * f, v.b * f}, alpha);
        }
        const float shift = (0.97f - 0.9f * l) - l;  // lightness turned round, tint kept
        return join({v.r + shift, v.g + shift, v.b + shift}, alpha);
    }
    // High contrast
    if (accent) {  // pure hue at full strength
        const float span = chroma > 0.f ? chroma : 1.f;
        return join({(v.r - lo) / span * 0.9f + 0.1f, (v.g - lo) / span * 0.9f + 0.1f, (v.b - lo) / span * 0.9f + 0.1f},
                    alpha);
    }
    const float g = l < 0.30f ? l * 0.30f : (l < 0.50f ? 0.80f : 1.f);
    return join({g, g, g}, alpha);
}
}  // namespace detail

inline uint32_t colour(uint32_t rgba) {
    const int m = mode();
    if (m <= DARK || m >= kModeCount) return rgba;
    static std::unordered_map<uint32_t, uint32_t> cache[kModeCount];
    auto& c = cache[m];
    auto it = c.find(rgba);
    if (it != c.end()) return it->second;
    if (c.size() > 4096) c.clear();
    const uint32_t out = detail::convert(m, rgba);
    c.emplace(rgba, out);
    return out;
}

inline void rect(float x, float y, float w, float h, uint32_t rgba) { drawRect(x, y, w, h, colour(rgba)); }
inline void text(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    drawText(utf8, x, y, size, colour(rgba), align);
}

inline const char* modeName(int m) {
    return m == LIGHT ? "Light" : m == HIGH_CONTRAST ? "High contrast" : "Dark";
}

}  // namespace vhtheme
