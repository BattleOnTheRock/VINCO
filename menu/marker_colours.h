// The colours of markers on the map, by the words mods use in vh.marker_colour (SPEC lua-host 1.9). One table for the Lua host and for
// the release test, which puts all of them on the map and writes word, number and the game's answer into the log ("map icons: colour").
// The next line names an older project, old names on purpose: it is the credit for its numbers.
// The ten numbers are the game's own; which of them is which colour was found out by ViceHook by Ethan Aldrich (MIT, NOTICE.md). Changed: only the form. This file stays under the
// licence of those numbers. All ten were taken by the game in our release test of 2026-12-22.
#pragma once
#include <cstdint>
#include <iterator>
#include <string>

namespace vhmarker {
struct Colour {
    const char* word;
    uint32_t modifier;  // the hash of the game's blip modifier; 0: not known yet, vh.marker_colour answers false and changes nothing (tools/release_gate.py lets no release out with one)
};
// inline: one table for the whole program, so that a place in it means the same in every .cpp.
inline constexpr Colour kColours[] = {
    {"red", 0x4A03AC42}, {"green", 0x0493C56C}, {"light_blue", 0xBAA4FFB4}, {"yellow", 0x020EAFA0}, {"gold", 0x1AD05544},
    {"orange", 0x5496DDC0}, {"purple", 0x3B249995}, {"pink", 0x550E9B04}, {"white", 0x3E772F40}, {"grey", 0x4BDC0561},
};
inline const Colour* colourNamed(const std::string& word) {  // null: no such word
    for (const Colour& c : kColours) if (word == c.word) return &c;
    return nullptr;
}
inline uint32_t colourNumber(const std::string& word) {  // 0: no such word, or no number yet
    const Colour* const c = colourNamed(word);
    return c ? c->modifier : 0;
}
inline std::string withoutNumber() {  // "red, green", empty when the table is complete
    std::string all;
    for (const Colour& c : kColours) if (!c.modifier) all += (all.empty() ? "" : ", ") + std::string(c.word);
    return all;
}
}  // namespace vhmarker
