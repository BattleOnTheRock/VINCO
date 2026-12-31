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
// The letters of more languages (lang_list.h), measured in the same way: which characters, and where their widths begin in kAdvMore.
struct More { uint16_t from, to, at; };
inline constexpr More kMore[] = {{0x100, 0x17F, 0}, {0x218, 0x21B, 128}, {0x384, 0x3CE, 132}, {0x400, 0x45F, 207}, {0x490, 0x4F9, 303}, {0x531, 0x587, 409}, {0x5D0, 0x5EA, 496}, {0x10D0, 0x10FF, 523}, {0x1EA0, 0x1EF9, 571}};
inline const uint16_t kAdvMore[661] = {
    // Latin with its marks: Polish, Czech, Turkish, Romanian
    134, 104, 134, 104, 134, 104, 124, 94, 124, 94, 124, 94, 124, 94, 143, 141, 143, 122, 104, 106, 104, 106, 104, 106,
    104, 106, 104, 106, 139, 121, 139, 121, 139, 121, 139, 121, 147, 116, 147, 118, 58, 52, 58, 52, 58, 52, 58, 52, 58,
    52, 137, 109, 79, 52, 122, 105, 105, 98, 52, 98, 52, 98, 67, 98, 74, 98, 58, 153, 117, 153, 117, 153, 117, 121, 153,
    117, 151, 119, 151, 119, 151, 119, 187, 185, 125, 74, 125, 74, 125, 74, 109, 86, 109, 86, 109, 86, 109, 86, 110, 72,
    110, 83, 110, 72, 141, 117, 141, 117, 141, 117, 141, 117, 141, 117, 141, 117, 193, 151, 115, 102, 115, 117, 93, 117,
    93, 117, 93, 54,
    // Romanian s and t with a comma
    109, 86, 110, 72,
    // Greek
    58, 67, 134, 48, 122, 165, 85, 120, 164, 120, 144, 169, 59, 134, 121, 98, 134, 104, 117, 147, 151, 58, 122, 132, 185,
    153, 106, 151, 147, 117, 120, 108, 110, 115, 156, 124, 160, 152, 58, 115, 125, 90, 118, 59, 117, 125, 116, 108, 119,
    90, 91, 118, 120, 59, 109, 104, 120, 108, 92, 119, 131, 120, 95, 118, 103, 117, 145, 109, 154, 164, 59, 117, 119,
    117, 164,
    // Cyrillic
    104, 104, 145, 98, 124, 109, 58, 58, 79, 201, 202, 151, 122, 154, 118, 147, 134, 121, 121, 98, 146, 104, 185, 110,
    154, 154, 122, 140, 185, 147, 151, 147, 117, 124, 110, 118, 155, 124, 156, 138, 195, 204, 146, 167, 119, 124, 208,
    123, 104, 118, 110, 79, 116, 106, 158, 92, 120, 120, 105, 112, 147, 119, 119, 119, 121, 94, 86, 102, 146, 100, 125,
    116, 166, 172, 123, 151, 106, 94, 169, 106, 106, 106, 119, 79, 94, 86, 52, 52, 52, 166, 166, 118, 105, 120, 102, 119,
    // Cyrillic of more languages: Ukrainian, Kazakh
    98, 82, 107, 85, 121, 107, 194, 167, 110, 93, 131, 113, 122, 106, 122, 107, 149, 122, 155, 125, 173, 136, 210, 173,
    151, 119, 124, 94, 111, 86, 115, 102, 115, 102, 133, 108, 182, 142, 145, 123, 137, 116, 138, 116, 177, 132, 177, 132,
    58, 185, 158, 123, 108, 149, 124, 147, 119, 158, 131, 137, 116, 196, 159, 52, 134, 104, 134, 104, 179, 166, 104, 106,
    148, 106, 148, 106, 185, 158, 110, 92, 108, 93, 154, 120, 154, 120, 151, 119, 151, 119, 151, 119, 124, 94, 118, 102,
    118, 102, 118, 102, 138, 116, 98, 79, 167, 151,
    // Armenian
    159, 138, 138, 143, 138, 138, 128, 138, 157, 138, 135, 108, 157, 140, 140, 113, 138, 143, 154, 149, 119, 142, 139,
    148, 139, 157, 138, 150, 148, 143, 131, 141, 129, 147, 158, 132, 151, 141, 120, 120, 21, 23, 37, 56, 35, 56, 70, 177,
    177, 117, 126, 124, 117, 126, 105, 117, 135, 126, 117, 62, 175, 119, 117, 116, 109, 124, 105, 122, 58, 123, 105, 117,
    87, 177, 110, 117, 117, 122, 181, 117, 121, 77, 181, 121, 119, 141, 140,
    // Hebrew
    132, 120, 93, 105, 134, 55, 68, 135, 140, 55, 113, 116, 114, 139, 137, 56, 81, 141, 121, 127, 131, 115, 121, 132,
    111, 158, 146,
    // Georgian
    108, 119, 119, 181, 117, 113, 149, 182, 126, 113, 209, 124, 125, 154, 113, 121, 154, 117, 155, 177, 186, 117, 154,
    117, 135, 110, 127, 124, 137, 108, 124, 174, 113, 130, 140, 113, 113, 116, 199, 113, 117, 119, 119, 85, 72, 113, 119,
    119,
    // Vietnamese
    134, 104, 134, 104, 134, 104, 134, 104, 134, 104, 134, 104, 134, 104, 134, 104, 134, 104, 134, 104, 134, 104, 134,
    104, 104, 106, 104, 106, 104, 106, 104, 106, 104, 106, 104, 106, 104, 106, 104, 106, 58, 52, 58, 52, 151, 119, 151,
    119, 151, 119, 151, 119, 151, 119, 151, 119, 151, 119, 154, 122, 154, 122, 154, 122, 154, 122, 154, 122, 141, 117,
    141, 117, 148, 125, 148, 125, 148, 125, 148, 125, 148, 125, 115, 102, 115, 102, 115, 102, 115, 102};
inline float advance(uint32_t cp) {  // in sizes
    if (cp >= 0x20 && cp <= 0x7E) return kAdvAscii[cp - 0x20] / 200.f;
    if (cp >= 0xA0 && cp <= 0xFF) return kAdvLatin[cp - 0xA0] / 200.f;
    if (cp > 0xFF && cp < 0x1F00)
        for (const More& m : kMore) if (cp >= m.from && cp <= m.to) return kAdvMore[m.at + cp - m.from] / 200.f;
    // Windows puts in another font for these: about as wide as they are high
    if (cp >= 0x1100 && ((cp >= 0x3000 && cp <= 0x9FFF) || (cp >= 0xAC00 && cp <= 0xD7A3) || (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFF00 && cp <= 0xFF60))) return 1.f;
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
