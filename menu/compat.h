// Central compatibility layer (VINCO 0.8.2, ROADMAP.md P0 stability): the one place that knows which game builds
// VINCO supports. Rows that read or call game memory directly ask vhcompat::known() instead of comparing build
// numbers themselves; their messages come from vhcompat::needs().
// Natives are bound by id and are checked separately (menu/used_natives.inc, vhcompat::checkNatives).
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "vinco_version.h"  // made by CMake from the project's version (cmake/vinco_version.cmake)

namespace vhcompat {

// VINCO's own version: the update check compares it with GitHub's releases.
inline constexpr const char kVersion[] = VINCO_RELEASE_TEXT;
// What stands beside the number wherever the menu names its version. A finished release has none: then this and its places go.
inline constexpr const char kReleaseStage[] = "Preview Alpha";

struct Build {
    std::uint32_t stamp;   // the game image's PE time stamp (getGameVersion)
    const char* name;      // as players know it
    const char* platform;  // which image the layer maps
};

// Every build VINCO was made and tested for. A new build goes here first; nothing else compares build numbers.
inline constexpr Build kBuilds[] = {
    {1794606036u, "1.0.2.1", "Xbox Series (Scarlett) image"},
};

inline const Build* find(std::uint32_t stamp) {
    for (const Build& b : kBuilds)
        if (b.stamp == stamp) return &b;
    return nullptr;
}

// The supported builds as text, e.g. "1.0.2.1".
inline std::string supportedList() {
    std::string s;
    for (const Build& b : kBuilds) s += (s.empty() ? "" : ", ") + std::string(b.name);
    return s;
}

// "Game build 1.0.2.1 (supported)" or "Game build 123 (not supported: rows that read game memory stay off)".
inline std::string describe(std::uint32_t stamp) {
    if (const Build* b = find(stamp)) return std::string("Game build ") + b->name + " (supported, " + b->platform + ")";
    return "Game build " + std::to_string(stamp) + " (not supported: natives still work by id; rows that read game "
           "memory stay off; supported: " + supportedList() + ")";
}

// The message of a row that needs a supported build: "<what>: needs game build 1.0.2.1".
inline std::string needs(const std::string& what) { return what + ": needs game build " + supportedList(); }

// Natives: which of the menu's natives (menu/used_natives.inc) the game has. EXISTS is nativeExists.
struct NativeReport {
    std::size_t used = 0, bound = 0;
    std::vector<std::string> missing;  // NAMESPACE::NAME
};
template <typename Exists>
NativeReport checkNatives(const std::vector<std::pair<std::uint64_t, const char*>>& used, Exists exists) {
    NativeReport r;
    r.used = used.size();
    for (const auto& n : used) {
        if (exists(n.first)) ++r.bound;
        else r.missing.push_back(n.second);
    }
    return r;
}

}  // namespace vhcompat
