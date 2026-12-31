// The switches that make the game easier than it is and stay on over a restart. One of them left on is quickly forgotten, and then the mods do not
// play as they are meant: with Never wanted no police comes, whatever you do (2026-12-31). The launch screen names those that are on in
// VINCO_Settings.ini before the game goes on, and asks. No game and no window in here (tests/launchtest.cpp).
#pragma once
#include <cstddef>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace vhcheats {

struct Cheat { const char *page, *row; };  // as in VINCO_Settings.ini, without the mark of the Labs. 0 is off, for a choice as well
inline constexpr Cheat kCheats[] = {
    {"Wanted & Police", "Never wanted"}, {"Wanted & Police", "Police ignore you"}, {"Wanted & Police", "Everyone ignores you"}, {"Wanted & Police", "No police patrols"},
    {"Wanted & Police", "Police dispatch off"}, {"Wanted & Police", "No crime reports"}, {"Wanted & Police", "Animals ignore me (hunting)"},
    {"Wanted & Police", "Calm bystanders (no shocking events)"},
    {"Player & Vitals", "God mode"}, {"Player & Vitals", "Fast health regeneration"}, {"Player & Vitals", "Infinite body armour"}, {"Player & Vitals", "Zero damage (all 19 damage types)"},
    {"Player & Vitals", "Full damage proofs"}, {"Player & Vitals", "No ragdoll"}, {"Player & Vitals", "Unlimited stamina"}, {"Player & Vitals", "Infinite underwater breath"},
    {"Player & Vitals", "Fast run"}, {"Player & Vitals", "Super jump"}, {"Player & Vitals", "Stomp on landing"}, {"Player & Vitals", "Silent footsteps"}, {"Player & Vitals", "Invisible"},
    {"Player & Vitals", "Hold your position"}, {"Player & Vitals", "Infinite focus"},
    {"Weapons & Loadouts", "Never reload"}, {"Weapons & Loadouts", "Infinite reserve ammo"}, {"Weapons & Loadouts", "Exploding shots"}, {"Weapons & Loadouts", "Explosive ammo cheat (game's own)"},
    {"Weapons & Loadouts", "Fire ammo cheat (game's own)"}, {"Weapons & Loadouts", "One shot is enough"}, {"Weapons & Loadouts", "Weapon damage"}, {"Weapons & Loadouts", "Weapon damage (alt native)"},
    {"Weapons & Loadouts", "NPC melee damage"},
    {"Vehicle Condition", "Auto repair"}, {"Vehicle Condition", "Indestructible"}, {"Vehicle Condition", "Always strapped in"}, {"Vehicle Condition", "No explosion on contact"},
    {"Vehicle Condition", "Reinforced vehicle"}, {"Vehicle Condition", "Survives heavy explosions"}, {"Vehicle Condition", "No homing-missile lock-on"}, {"Vehicle Condition", "Invisible vehicle"},
    {"Driving", "Engine power"}, {"Driving", "Top speed"}, {"Driving", "Kill engine (stays off)"}, {"Driving", "No gravity"}, {"Driving", "Infinite fuel (tank never drops)"},
    {"Driving", "Keep the tank full (refill)"}, {"Driving", "Infinite nitro (needs a nitro kit)"},
    {"Time", "Stop the clock"}, {"Time", "Game speed"},
    {"World & Traffic", "People run away"}, {"World & Traffic", "Change gravity"},
};

inline std::string_view bare(std::string_view row) {  // "Top speed  [Lab]" -> "Top speed"
    const std::size_t at = row.find("[Lab]");
    if (at != std::string_view::npos) row = row.substr(0, at);
    while (!row.empty() && row.back() == ' ') row.remove_suffix(1);
    return row;
}
inline bool isCheat(std::string_view page, std::string_view row) {
    row = bare(row);
    for (const Cheat& c : kCheats)
        if (page == c.page && row == c.row) return true;
    return false;
}
inline bool isCheatKey(std::string_view key) {  // of menu.cpp: the page, 0x1F, the row
    const std::size_t at = key.find('\x1f');
    return at != std::string_view::npos && isCheat(key.substr(0, at), key.substr(at + 1));
}
// Those that are on in the text of VINCO_Settings.ini (kind<TAB>page<TAB>row<TAB>value), in the order of the list above. A line that is none is passed over.
inline std::vector<std::string> on(std::string_view file) {
    bool is[std::size(kCheats)] = {};
    while (!file.empty()) {
        const std::size_t end = file.find('\n');
        std::string_view line = file.substr(0, end);
        file.remove_prefix(end == std::string_view::npos ? file.size() : end + 1);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        std::string_view part[4];
        int n = 0;
        for (; n < 4; ++n) {
            const std::size_t tab = line.find('\t');
            part[n] = line.substr(0, tab);
            if (tab == std::string_view::npos) { ++n; break; }
            line.remove_prefix(tab + 1);
        }
        if (n != 4 || (part[0] != "toggle" && part[0] != "choice") || part[3].empty() || part[3].find_first_not_of("0123456789") != std::string_view::npos) continue;
        const bool isOn = part[3].find_first_not_of('0') != std::string_view::npos;
        for (std::size_t i = 0; i < std::size(kCheats); ++i)
            if (part[1] == kCheats[i].page && bare(part[2]) == kCheats[i].row) is[i] = isOn;
    }
    std::vector<std::string> out;
    for (std::size_t i = 0; i < std::size(kCheats); ++i)
        if (is[i]) out.push_back(kCheats[i].row);
    return out;
}

}  // namespace vhcheats
