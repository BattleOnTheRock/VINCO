// Capitals for every language somebody may add to the menu (lang_list.h): Latin with its marks, Greek, Cyrillic, Armenian. Letters of
// a writing without capitals stay as they are, and so do letters whose capital is two letters (the sharp s).
// No Windows, no game. Tested by tests/langfilestest.cpp.
#pragma once
#include <cstdint>
#include <string>

namespace vhletters {

// One character of UTF-8 at I, which goes behind it. A byte that belongs to none comes back as it is, with BROKEN set.
inline uint32_t next(const std::string& s, size_t& i, bool* broken = nullptr) {
    const auto byte = [&s](size_t at) { return static_cast<unsigned char>(s[at]); };
    const unsigned char first = byte(i++);
    if (first < 0x80) return first;
    const int more = first >= 0xC2 && first <= 0xDF ? 1 : (first & 0xF0) == 0xE0 ? 2 : first >= 0xF0 && first <= 0xF4 ? 3 : 0;
    uint32_t c = first & (more == 1 ? 0x1F : more == 2 ? 0x0F : 0x07);
    bool good = more > 0 && i + static_cast<size_t>(more) <= s.size();
    for (int k = 0; good && k < more; ++k) good = (byte(i + static_cast<size_t>(k)) & 0xC0) == 0x80, c = c << 6 | (byte(i + static_cast<size_t>(k)) & 0x3F);
    good = good && c >= (more == 1 ? 0x80u : more == 2 ? 0x800u : 0x10000u) && c <= 0x10FFFF && (c < 0xD800 || c > 0xDFFF);
    if (!good) {
        if (broken) *broken = true;
        return first;
    }
    i += static_cast<size_t>(more);
    return c;
}
inline void put(std::string& out, uint32_t c) {
    const auto add = [&out](uint32_t byte) { out += static_cast<char>(byte); };
    if (c < 0x80) add(c);
    else if (c < 0x800) add(0xC0 | c >> 6), add(0x80 | (c & 0x3F));
    else if (c < 0x10000) add(0xE0 | c >> 12), add(0x80 | (c >> 6 & 0x3F)), add(0x80 | (c & 0x3F));
    else add(0xF0 | c >> 18), add(0x80 | (c >> 12 & 0x3F)), add(0x80 | (c >> 6 & 0x3F)), add(0x80 | (c & 0x3F));
}

// DOTTED: Turkish and Azerbaijani, where the capital of i keeps its dot.
constexpr uint32_t capital(uint32_t c, bool dotted = false) {
    if (c >= 'a' && c <= 'z') return dotted && c == 'i' ? 0x130 : c - 0x20;
    if (c < 0xE0) return c;
    if (c <= 0xFE) return c == 0xF7 ? c : c - 0x20;
    if (c == 0xFF) return 0x178;
    if (c == 0x131) return 'I';
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return c & 1 ? c : c - 1;  // here the small ones are even
    if (c >= 0x100 && c <= 0x177) return c == 0x138 || c == 0x149 ? c : c & ~1u;
    if (c == 0x1A1 || c == 0x1B0) return c == 0x1A1 ? 0x1A0 : 0x1AF;  // Vietnamese
    if (c == 0x259) return 0x18F;                                      // Azerbaijani
    if (c >= 0x200 && c <= 0x21F) return c & ~1u;                      // Romanian
    switch (c) {                                                       // Greek capitals carry no accent
        case 0x3AC: return 0x391;
        case 0x3AD: return 0x395;
        case 0x3AE: return 0x397;
        case 0x3AF: return 0x399;
        case 0x390: return 0x3AA;
        case 0x3B0: return 0x3AB;
        case 0x3C2: return 0x3A3;
        case 0x3CC: return 0x39F;
        case 0x3CD: return 0x3A5;
        case 0x3CE: return 0x3A9;
        case 0x4CF: return 0x4C0;
        default: break;
    }
    if (c >= 0x3B1 && c <= 0x3CB) return c - 0x20;
    if (c >= 0x430 && c <= 0x44F) return c - 0x20;
    if (c >= 0x450 && c <= 0x45F) return c - 0x50;
    if ((c >= 0x460 && c <= 0x481) || (c >= 0x48A && c <= 0x4BF) || (c >= 0x4D0 && c <= 0x52F)) return c & ~1u;
    if (c >= 0x4C1 && c <= 0x4CE) return c & 1 ? c : c - 1;
    if (c >= 0x561 && c <= 0x586) return c - 0x30;
    if (c >= 0x1EA0 && c <= 0x1EF9) return c & ~1u;
    return c;
}
inline std::string capitals(const std::string& s, bool dotted = false) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        bool broken = false;
        const uint32_t c = next(s, i, &broken);
        if (broken) out += static_cast<char>(c);
        else put(out, capital(c, dotted));
    }
    return out;
}
inline size_t count(const std::string& s) {
    size_t n = 0;
    for (const char c : s) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    return n;
}
// The first N letters of a text.
inline std::string first(const std::string& s, size_t n) {
    size_t i = 0;
    for (; i < s.size(); ++i)
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 && n-- == 0) break;
    return s.substr(0, i);
}
}  // namespace vhletters
