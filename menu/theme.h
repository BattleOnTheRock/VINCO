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

#include "../sdk/vinco/calls.h"
#include "lang.h"

namespace vhtheme {

enum Mode { DARK = 0, LIGHT = 1, HIGH_CONTRAST = 2 };
constexpr int kModeCount = 3;

inline int& mode() {
    static int m = DARK;
    return m;
}

// Menu look (2026-12-21, SETTINGS > Menu > Menu look): 0 Classic, 1 Studio. Studio is the 1.0 design: calmer
// neutral surfaces, mint as the only interactive accent, no text under 12 px, bigger rows. It switches at once and
// changes no row, page or saved setting. Its colours apply in the Dark colour mode (Light and High contrast keep
// their own, tested mapping); its sizes and shapes apply in every mode.
// 2026-12-30: 2 Modern, the look of the mod manager (deck_parts.h, mod_shelf.h) for the whole menu, the one the menu starts with
// (loadThemeAtStart). It has Studio's sizes, and outside the menu's own pages (displays, notes, the map) Studio's colours.
enum Look { CLASSIC = 0, STUDIO = 1, MODERN = 2 };
constexpr int kLookCount = 3;
inline int& look() {
    static int l = CLASSIC;
    return l;
}
inline bool studio() { return look() != CLASSIC; }  // the larger rows and letters: Studio's, and Modern's too
inline bool modern() { return look() == MODERN; }
inline const char* lookName(int l) { return l == MODERN ? "Modern" : l == STUDIO ? "Studio" : "Classic"; }
// The look a saved file means. Before there were three (MARKED: the file says "looks=3"), every file named one, chosen or not: Classic, or
// after the assistant its preselected Studio. Only what differs from that was the player's own choice, and Classic picked in the assistant.
// SETUP: the look the assistant wrote, -1 none.
inline int lookFromFile(int saved, bool marked, int setup) {
    if (saved < CLASSIC || saved >= kLookCount) return MODERN;
    if (marked || saved == MODERN) return saved;
    const bool byItself = setup < 0 ? saved == CLASSIC : setup == STUDIO && saved == STUDIO;
    return byItself ? MODERN : saved;
}
// While the menu's own pages are drawn: only there Modern has colours of its own.
inline int& pagesDrawn() {
    static int depth = 0;
    return depth;
}
struct PagesDrawn {
    PagesDrawn() { ++pagesDrawn(); }
    ~PagesDrawn() { --pagesDrawn(); }
    PagesDrawn(const PagesDrawn&) = delete;
    PagesDrawn& operator=(const PagesDrawn&) = delete;
};

// Menu skin (2026-12-22, SETTINGS > Menu > Menu skin): 0 Standard, 1 Slate. A skin is colours only, on top of the
// look: Slate is the calm grey-green of the mod library's design (background 20292E, panel 242F34, card 29353A,
// accent 91D5C7). Like the Studio colours it shows in the Dark colour mode; the older looks and modes stay as they are.
enum Skin { STANDARD = 0, SLATE = 1 };
constexpr int kSkinCount = 2;
inline int& skin() {
    static int s = STANDARD;
    return s;
}
inline const char* skinName(int s) { return s == SLATE ? "Slate" : "Standard"; }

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

// Studio look: the dark palette's colours as the design system names them (rgb only, alpha kept).
inline uint32_t studioRgb(uint32_t rgb) {
    switch (rgb) {
        case 0x05080C: case 0x06080E: return 0x090A0F;                 // base
        case 0x080D16: case 0x0B111B: return 0x0D0F16;                 // bars and side rail
        case 0x121B27: case 0x121823: return 0x141722;                 // surface 1 (cards)
        case 0x172231: case 0x18202D: return 0x1C2030;                 // surface 2 (rows)
        case 0x1B2B38: case 0x1A2533: case 0x222B38: return 0x262B3D;  // surface 3 (selected, hover)
        case 0x2A3948: case 0x232C3A: return 0x2B3042;                 // lines
        case 0x293646: return 0x343A50;                                // tracks and quiet buttons
        case 0x0E1723: return 0x10121B;                                // empty card
        case 0x596879: case 0x5A6577: return 0x7D8598;                 // dim text: readable on a TV
        case 0x8795A7: case 0x8C97A8: return 0x9AA2B5;                 // muted text
        case 0xC4D0DC: return 0xC9CEDA;                                // secondary text
        default: return rgb;
    }
}

// Modern look: night blue with a cyan light, as the mod manager has it (rgb only, alpha kept).
inline uint32_t modernRgb(uint32_t rgb) {
    switch (rgb) {
        case 0x05080C: case 0x06080E: return 0x04080E;                 // base
        case 0x080D16: case 0x0B111B: return 0x09121B;                 // bars and columns
        case 0x0E1520: case 0x0E1723: return 0x0A1420;                 // workspace body, empty card
        case 0x111A26: case 0x141C29: return 0x0B1621;                 // questions
        case 0x121B27: case 0x121823: return 0x09121B;                 // panel
        case 0x172231: case 0x18202D: return 0x0F1C28;                 // card (rows)
        case 0x1B2B38: case 0x1A2533: return 0x0F3B44;                 // chosen
        case 0x222B38: return 0x182B3A;                                // key caps
        case 0x2A3948: case 0x232C3A: return 0x1F5A63;                 // lines
        case 0x293646: case 0x2A3443: return 0x223747;                 // tracks and quiet buttons
        case 0x3A4055: return 0x46566A;                                // a switch that is off
        case 0x596879: case 0x5A6577: return 0x8193A6;                 // dim text
        case 0x8795A7: case 0x8C97A8: case 0x9AA2B5: return 0x9FB0C0;  // muted text
        case 0x4FF0C0: return 0x2EE6DC;                                // accent
        case 0x06231C: case 0x0A2A23: return 0x04201E;                 // ink on the accent
        case 0xFF6574: case 0xFF5D6C: return 0xFF7F8A;                 // error
        default: return rgb;
    }
}

// Slate skin: the dark palette's colours (of both looks) as the grey-green set (rgb only, alpha kept).
inline uint32_t slateRgb(uint32_t rgb) {
    switch (rgb) {
        case 0x05080C: case 0x06080E: return 0x20292E;                 // base
        case 0x080D16: case 0x0B111B: return 0x1B2327;                 // bars and side rail
        case 0x0E1520: return 0x1E272B;                                // workspace body
        case 0x121B27: case 0x121823: return 0x242F34;                 // panel (cards)
        case 0x172231: case 0x18202D: return 0x29353A;                 // card (rows)
        case 0x1B2B38: case 0x1A2533: case 0x222B38: return 0x303C41;  // card light (selected, hover)
        case 0x2A3948: case 0x232C3A: return 0x3A474D;                 // lines
        case 0x293646: case 0x2A3443: case 0x3A4055: return 0x3F4D53;  // tracks and quiet buttons
        case 0x0E1723: return 0x222C31;                                // empty card
        case 0x596879: case 0x5A6577: return 0x7F8E8A;                 // dim text
        case 0x8795A7: case 0x8C97A8: case 0x9AA2B5: return 0xA6B4B0;  // text 2
        case 0xC4D0DC: return 0xCFD9D5;                                // secondary text
        case 0xF2F6FA: case 0xF2F5F8: return 0xEFF4F1;                 // text
        case 0x4FF0C0: return 0x91D5C7;                                // accent
        case 0x06231C: case 0x0A2A23: return 0x12302A;                 // ink on the accent
        case 0x57E2A5: return 0xA0D8B1;                                // ok
        case 0xF2C56B: return 0xE5C28A;                                // warning
        case 0xFF6574: case 0xFF5D6C: return 0xE39B96;                 // error
        case 0x6FA8FF: return 0x9DBFE0;                                // information
        case 0x2EE6DC: return 0x91D5C7;                                // the mod manager and the look Modern (deck_parts.h): glow
        case 0x09121B: return 0x1E272B;                                // glass
        case 0x0C1722: return 0x242F34;                                // a row
        case 0x0F1C28: return 0x29353A;                                // a field, a row under the mouse
        case 0x1F5A63: return 0x4A5F62;                                // edges
        case 0x04080E: return 0x171E21;                                // ground
        case 0x050B12: return 0x1B2327;                                // foot
        case 0x0E3A4A: return 0x2E4046;                                // the light at the top
        case 0x0F7F7B: return 0x3B7468;                                // the main button
        case 0x139590: return 0x46877A;                                // the same under the mouse
        case 0x46566A: return 0x4B5A60;                                // a switch that is off
        default: return rgb;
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

inline uint32_t darkColour(uint32_t rgba) {  // while the panel colours are Dark
    if (skin() == SLATE) return (detail::slateRgb(rgba >> 8) << 8) | (rgba & 0xFF);  // a skin has the last word on colours
    if (modern() && pagesDrawn() > 0) return (detail::modernRgb(rgba >> 8) << 8) | (rgba & 0xFF);
    return studio() ? (detail::studioRgb(rgba >> 8) << 8) | (rgba & 0xFF) : rgba;
}
inline uint32_t colour(uint32_t rgba) {
    const int m = mode();
    if (m <= DARK || m >= kModeCount) return darkColour(rgba);
    if (m == LIGHT && modern() && pagesDrawn() > 0 && (rgba >> 8 == 0x596879 || rgba >> 8 == 0x5A6577)) rgba = 0x8795A700 | (rgba & 0xFF);  // dim words: too pale on a light page
    static std::unordered_map<uint32_t, uint32_t> cache[kModeCount];
    auto& c = cache[m];
    auto it = c.find(rgba);
    if (it != c.end()) return it->second;
    if (c.size() > 4096) c.clear();
    const uint32_t out = detail::convert(m, rgba);
    c.emplace(rgba, out);
    return out;
}

// For what stands on a ground that is dark in every mode: the glass of the displays over the game. With Light their words turned dark as on a
// page, and by night whole displays could not be seen any more (found 2026-12-31). High contrast only makes them stronger, that stays.
inline uint32_t onDark(uint32_t rgba) { return mode() == LIGHT ? darkColour(rgba) : colour(rgba); }

inline void rect(float x, float y, float w, float h, uint32_t rgba) { vinco::draw::fill({x, y, w, h}, colour(rgba)); }
inline void text(const char* utf8, float x, float y, float size, uint32_t rgba, int align) {
    vinco::draw::text(utf8, x, y, size, colour(rgba), align);
}
inline void text(const vhlang::Shown& shown, float x, float y, float size, uint32_t rgba, int align) {  // nothing translates it again
    const vhlang::AsItIs plain;
    text(shown.text.c_str(), x, y, size, rgba, align);
}

inline const char* modeName(int m) {
    return m == LIGHT ? "Light" : m == HIGH_CONTRAST ? "High contrast" : "Dark";
}

}  // namespace vhtheme
