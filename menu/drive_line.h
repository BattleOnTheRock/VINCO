// What an auto-drive does right now, in one line for a row (2026-12-26): the metres, the pace and the tries were only in the log.
// No game: vinco::autodrive::shown() calls no natives. Tested by tests/drivelinetest.cpp.
#pragma once
#include <cmath>
#include <string>

#include "features/autodrive.h"

namespace vhdrive {

// English, with its numbers: the lang file has each line once, with # for them.
inline std::string line(const vinco::autodrive::Shown& d) {
    using vinco::autodrive::Way;
    if (d.way == Way::none) return "Off";
    if (d.tries > 0) return "Looking for a way round: try " + std::to_string(d.tries);
    const std::string mph = std::to_string(std::lround(d.mph)) + " mph";
    if (d.way == Way::cruise) return "Cruising: " + mph;
    if (d.metres < 0.f) return "To the waypoint: " + mph;
    // Tens beyond a hundred metres, so that the number does not flicker.
    const long metres = d.metres >= 100.f ? std::lround(d.metres / 10.f) * 10 : std::lround(d.metres);
    return "To the waypoint: " + std::to_string(metres) + " m left, " + mph;
}

}  // namespace vhdrive
