// Two small pieces of the Lua mods as pure logic: what the mods are told about the player, and what a step of a guide waits for.
// No game, no Windows. Tested by tests/eventstest.cpp and tests/notestest.cpp.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vhevents {

// ---- What happened to the player ---------------------------------------------------------------------------------------------------------
// The names and fields are a promise to the writers of mods (docs/lua-api.md).
struct Seen {
    uint64_t who[2] = {};  // the player's ped, all of its handle
    bool alive = true, inVehicle = false, menuOpen = false;
    int stars = 0;
    int body = -1;        // 0 or 1: one of the two characters. -1: another body, or nobody knows
    bool screen = false;  // the game's loading screen is up, or was at some time since the look before
};
struct Event { std::string name, json = "{}"; };

// Why the player came (2026-12-26), where that can be said safely. "" otherwise: no word is better than a wrong one.
//   load    the loading screen was up since the look before, the player lived then, and the character is the same
//   death   dead at the look before, no loading screen since, the same character
//   switch  one of the two characters became the other one, alive, and no loading screen was up
// Not said: a loading screen with the other character behind it (a save of the other one, or a change that shows such a screen: nobody has
// measured that), a loading screen after a death, a body that the menu or a mod has changed.
inline const char* cameWhy(const Seen& last, const Seen& now) {
    if (now.screen) return last.alive && last.body == now.body ? "load" : "";
    if (!last.alive) return last.body == now.body ? "death" : "";
    return last.body >= 0 && now.body >= 0 && last.body != now.body ? "switch" : "";
}

// What changed between the last look and this one, in the order it is told. A dead player sits in no vehicle.
inline std::vector<Event> changes(const Seen& last, const Seen& now) {
    std::vector<Event> out;
    const bool otherPed = last.who[0] != now.who[0] || last.who[1] != now.who[1];
    if (otherPed || (now.alive && !last.alive)) {
        const std::string why = cameWhy(last, now);
        out.push_back({"player_spawned", why.empty() ? "{}" : "{\"why\":\"" + why + "\"}"});
    }
    if (!now.alive && last.alive) out.push_back({"player_died"});
    const bool sat = last.alive && last.inVehicle, sits = now.alive && now.inVehicle;
    if (sat != sits) out.push_back({sits ? "entered_vehicle" : "left_vehicle"});
    if (last.stars != now.stars)
        out.push_back({"wanted_changed", "{\"level\":" + std::to_string(now.stars) + ",\"was\":" + std::to_string(last.stars) + "}"});
    if (last.menuOpen != now.menuOpen) out.push_back({now.menuOpen ? "menu_opened" : "menu_closed"});
    return out;
}

// ---- A step of a guide -------------------------------------------------------------------------------------------------------------------
// "do key <id>: text", "do event <name>: text", "do car: text", "do foot: text", "do menu: text" wait for the player;
// every other line is only read, as it stands (docs/lua-api.md).
enum Wait { READ, KEY_, CAR, FOOT, MENU, EVENT };
struct CardStep { Wait wait = READ; std::string arg, text; int vk = 0; };

inline CardStep parseStep(std::string_view line) {
    CardStep read;
    read.text = line;
    constexpr std::string_view kDo = "do ";
    const std::size_t colon = line.find(':');
    if (line.substr(0, kDo.size()) != kDo || colon == std::string_view::npos) return read;
    const auto bare = [](std::string_view s) {
        while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
        while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
        return s;
    };
    const std::string_view order = bare(line.substr(kDo.size(), colon - kDo.size()));
    const std::size_t blank = order.find(' ');
    const std::string_view word = order.substr(0, blank), arg = blank == std::string_view::npos ? std::string_view() : bare(order.substr(blank));
    CardStep step;
    if (word == "key" && !arg.empty()) step.wait = KEY_;
    else if (word == "event" && !arg.empty()) step.wait = EVENT;
    else if (word == "car" && arg.empty()) step.wait = CAR;
    else if (word == "foot" && arg.empty()) step.wait = FOOT;
    else if (word == "menu" && arg.empty()) step.wait = MENU;
    else return read;
    step.arg = arg;
    std::string_view text = line.substr(colon + 1);
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    step.text = text;
    return step;
}

}  // namespace vhevents
