// Small sums about places, for the menu and its tests. Pure: no call into the game.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "../sdk/vinco/values.h"

namespace vinco {

inline bool finite(const Vector3& at) { return std::isfinite(at.x) && std::isfinite(at.y) && std::isfinite(at.z); }

// Metres between two places as seen on a map: the height does not count.
inline float mapDistance(const Vector3& from, const Vector3& to) { return std::hypot(to.x - from.x, to.y - from.y); }

// Where a point of the world is on the screen: 0 to 1 from the left and from the top. Without `seen` the numbers mean nothing.
struct ScreenPlace {
    bool seen = false;
    float x = 0.f, y = 0.f;
    explicit operator bool() const { return seen; }
};
// The game's own answer, judged: a sign stays until it is a twentieth of the screen outside, so nothing flickers at the edge.
inline ScreenPlace judgedPlace(bool said, float x, float y) {
    const auto fits = [](float v) { return std::isfinite(v) && v >= -0.05f && v <= 1.05f; };
    return said && fits(x) && fits(y) ? ScreenPlace{true, x, y} : ScreenPlace{};
}

// The place of a mod in the script host's list, by the name of its folder. SIZE_MAX: no such mod is loaded.
template <class Mods, class Name>
std::size_t modNumberIn(const Mods& mods, const Name& folder) {
    std::size_t at = 0;
    for (const auto& mod : mods) {
        if (mod->folder == folder) return at;
        ++at;
    }
    return SIZE_MAX;
}

}  // namespace vinco
