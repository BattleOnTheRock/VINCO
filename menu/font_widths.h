// How wide a text is in the overlay's font, Segoe UI Semibold. The overlay cannot measure; these are the font's own
// numbers. The launch screen, the notifications and the phone used them first (launch_ui.h); since 2026-12-22 the menu
// does too, so a longer language gets a wider button instead of a text that sticks out of it. No Windows, no game.
#pragma once
#include <cstdint>
#include <string>

#include "text_fit.h"

namespace vhfont {
// The font's advance widths in 1/200 of the size, for 0x20..0x7E and 0xA0..0xFF (measured from the font file).
inline const unsigned char kAdvAscii[95] = {
    55,  61,  88,  118, 111, 168, 143, 52,  66,  66,  87,  139, 48,  80,  48,  83,  111, 80,  111, 111, 115, 111, 112, 107,
    111, 112, 48,  48,  139, 139, 139, 89,  191, 134, 121, 124, 144, 103, 100, 140, 147, 58,  79,  122, 98,  185, 153, 151,
    117, 151, 125, 109, 110, 141, 128, 193, 124, 115, 117, 66,  81,  66,  139, 83,  58,  104, 120, 94,  120, 106, 69,  120,
    116, 52,  52,  105, 52,  177, 117, 119, 120, 120, 74,  86,  72,  117, 101, 151, 100, 102, 93,  66,  56,  66,  139};
inline const unsigned char kAdvLatin[96] = {
    55,  61,  111, 111, 111, 111, 56,  93,  87,  177, 80,  108, 139, 80,  177, 83,  76,  139, 77,  77,  58,  119, 96,  48,
    42,  74,  88,  108, 185, 189, 193, 89,  134, 134, 134, 134, 134, 134, 179, 124, 103, 103, 103, 103, 58,  58,  58,  58,
    144, 153, 151, 151, 151, 151, 151, 139, 151, 141, 141, 141, 141, 115, 117, 116, 104, 104, 104, 104, 104, 104, 166, 94,
    106, 106, 106, 106, 52,  52,  52,  52,  115, 117, 119, 119, 119, 119, 119, 139, 119, 117, 117, 117, 117, 102, 120, 102};
inline float advance(uint32_t cp) {  // in sizes
    if (cp >= 0x20 && cp <= 0x7E) return kAdvAscii[cp - 0x20] / 200.f;
    if (cp >= 0xA0 && cp <= 0xFF) return kAdvLatin[cp - 0xA0] / 200.f;
    switch (cp) {
        case 0x2190: case 0x2192: return 0.863f;  // arrows left and right
        case 0x2191: case 0x2193: return 0.472f;  // arrows up and down
        case 0x2026: return 0.814f;               // ...
        case 0x2039: case 0x203A: return 0.329f;
        case 0x2013: return 0.5f;
        case 0x2014: return 1.f;
        case 0x2212: return 0.695f;               // minus
        default: return 0.6f;
    }
}
inline uint32_t nextChar(const char*& p) {  // one character of UTF-8
    const unsigned char c0 = static_cast<unsigned char>(*p++);
    if (c0 < 0x80) return c0;
    int more = c0 >= 0xF0 ? 3 : c0 >= 0xE0 ? 2 : c0 >= 0xC0 ? 1 : 0;
    uint32_t cp = c0 & (more == 3 ? 0x07 : more == 2 ? 0x0F : more == 1 ? 0x1F : 0x7F);
    while (more-- > 0 && (static_cast<unsigned char>(*p) & 0xC0) == 0x80) cp = (cp << 6) | (static_cast<unsigned char>(*p++) & 0x3F);
    return cp;
}
inline float width(const std::string& s, float px) {  // in the unit of px
    float sizes = 0.f;
    for (const char* p = s.c_str(); *p;) sizes += advance(nextChar(p));
    return sizes * px;
}
namespace detail {
inline std::string cutText(const std::string& s, float px, float most, const char* mark, bool always) {
    const auto step = [](const char*& p) { return advance(nextChar(p)); };
    float room = 0.f;  // for the mark, in sizes
    for (const char* p = mark; *p;) room += step(p);
    const auto fits = [px, most](float sizes) { return sizes * px <= most; };
    const vhfit::Cut at = vhfit::cutAt(s.c_str(), room, step, fits, always);
    return at.whole ? s : std::string(s, 0, at.keep).append(mark);
}
}  // namespace detail
// The text itself when it is at most `most` wide, else as many whole characters as fit together with the mark behind them
// (text_fit.h). PX and MOST are in the same unit.
inline std::string cut(const std::string& s, float px, float most, const char* mark = vhfit::kMore) { return detail::cutText(s, px, most, mark, false); }
// For a text that goes on where nobody sees it (the last line there is room for): the mark stands at its end in any case.
inline std::string cutOpen(const std::string& s, float px, float most, const char* mark = vhfit::kMore) { return detail::cutText(s, px, most, mark, true); }
}  // namespace vhfont
