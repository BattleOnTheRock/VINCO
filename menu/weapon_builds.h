// One line of VINCO_WeaponBuilds.ini, a saved build of the weapon workshop:
//   weapon key|place 1-3|name|slot:part,slot:part ...      keys in hex digits, part 0: nothing fitted in that slot
// The file is the one of 1.0.0. No Windows, no game. Tested by tests/keywordstest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace wpbuilds {
constexpr int kPlaces = 3;
constexpr std::size_t kLongestName = 40, kMostParts = 64;
struct Build {
    uint32_t weapon = 0;
    int place = 0;  // from 1
    std::string name;
    std::vector<std::pair<uint32_t, uint32_t>> parts;  // slot, part
};
// Whose line it is, also when the rest of it cannot be read. False: not even that.
inline bool readPlace(std::string_view kept, uint32_t& weapon, int& place) {
    const std::string line(kept);
    const std::size_t a = line.find('|');
    if (a == std::string::npos) return false;
    weapon = static_cast<uint32_t>(std::strtoul(line.c_str(), nullptr, 16));
    place = std::atoi(line.c_str() + a + 1);
    return weapon && place >= 1 && place <= kPlaces;
}
// False: a line without its four parts, without a weapon, a place or a single slot. OUT is only touched for a build.
inline bool readBuild(std::string_view kept, Build& out) {
    const std::string line(kept);
    const std::size_t a = line.find('|'), b = a == std::string::npos ? a : line.find('|', a + 1), c = b == std::string::npos ? b : line.find('|', b + 1);
    if (c == std::string::npos) return false;
    Build x;
    if (!readPlace(line, x.weapon, x.place)) return false;
    x.name = line.substr(b + 1, c - b - 1).substr(0, kLongestName);
    for (std::size_t at = c + 1; at < line.size() && x.parts.size() < kMostParts;) {
        const std::size_t colon = line.find(':', at), comma = (std::min)(line.find(',', at), line.size());
        if (colon == std::string::npos || colon > comma) break;
        const uint32_t slot = static_cast<uint32_t>(std::strtoul(line.c_str() + at, nullptr, 16));
        if (slot) x.parts.push_back({slot, static_cast<uint32_t>(std::strtoul(line.c_str() + colon + 1, nullptr, 16))});
        at = comma + 1;
    }
    if (x.parts.empty()) return false;
    out = std::move(x);
    return true;
}
inline std::string writeBuild(const Build& b) {  // the line, without its end
    char hex[32];
    std::snprintf(hex, sizeof hex, "0x%08X|%d|", b.weapon, b.place);
    std::string text = hex + b.name + "|";
    for (std::size_t i = 0; i < b.parts.size(); ++i) {
        std::snprintf(hex, sizeof hex, "%s0x%08X:0x%08X", i ? "," : "", b.parts[i].first, b.parts[i].second);
        text += hex;
    }
    return text;
}
}  // namespace wpbuilds
