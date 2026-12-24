// The foot line of a screen: which key does what. Which hints have room, and where each one stands; vinco_ui.h draws them.
// No drawing, no Windows, no game. Tested by tests/textfittest.cpp.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace vhfoot {
struct KeyHint {
    std::string key, label;  // "NUM 5", "Apply"
};
struct Stretch {  // the free part of the line
    float from = 0.f, to = 0.f;
};
struct Spot {
    std::size_t hint = 0;  // which one of the list
    float x = 0.f;
};
constexpr float kAir = 24.f;  // between two hints

// What stays when a language needs more room than there is: the way back in any case, then the keys, then what the mouse does by itself.
inline int rankOf(const KeyHint& h) { return h.key == "ESC" ? 0 : h.key == "CLICK" || h.key == "WHEEL" ? 2 : 1; }

// The hints that fit into ROOM, from the left in the order of the list. WIDTHS: how wide each one is drawn. They are taken in by their
// rank, one of a rank after the other, while they fit; the way back is there even when it alone is wider than the room.
inline std::vector<Spot> placed(const std::vector<KeyHint>& hints, const std::vector<float>& widths, Stretch room, float air = kAir) {
    const std::size_t n = std::min(hints.size(), widths.size());
    std::vector<bool> in(n, false);
    float left = room.to - room.from + air;  // every hint takes its air along, the last one does not need it
    for (int rank = 0; rank <= 2; ++rank)
        for (std::size_t i = 0; i < n; ++i) {
            if (rankOf(hints[i]) != rank || (rank && widths[i] + air > left)) continue;
            in[i] = true, left -= widths[i] + air;
        }
    std::vector<Spot> out;
    float x = room.from;
    for (std::size_t i = 0; i < n; ++i)
        if (in[i]) out.push_back({i, x}), x += widths[i] + air;
    return out;
}
}  // namespace vhfoot
