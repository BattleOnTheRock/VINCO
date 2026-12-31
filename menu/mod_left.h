// The parts of Better Life that became mods of their own on 2026-12-30, and the new home of each. mod_split.h carries their stores and switches
// over, mod_profiles.h reads profiles that still name them as parts. Only names: no disk, no Windows.
#pragma once
#include <string>
#include <string_view>

namespace vhsplit {

struct Part { const char* id; const char* name; const char* keys; };  // keys: the rows whose key was kept without the part's name
inline constexpr Part kLeft[] = {
    {"street-race", "Street race", " new race rec "}, {"riddles", "Strange Leonida", ""}, {"firefights", "Firefights", ""}, {"match-day", "Match day", ""}, {"probe", "Game probe", " probe_yes probe_no "},
};
inline constexpr const char* kFrom = "better-life";

// The new home of a page or a part of Better Life by its name ("Street race"): the folder, "" for one that stayed.
inline std::string homeOf(std::string_view name) {
    for (const Part& p : kLeft) if (name == p.name) return p.id;
    return {};
}

}  // namespace vhsplit
