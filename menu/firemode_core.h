// Fire modes: which gun has them, what comes next, and what is remembered of each gun. No game: tests/firemodetest.cpp tries it.
// How many shots a pull has is counted by the hook (hook/shots.h).
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace vinco::firemode {

enum class Mode : int { automatic, burst, single };
inline constexpr const char* kWords[] = {"automatic", "burst", "single"};      // in the file
inline constexpr const char* kTitles[] = {"Automatic", "Burst of three", "Single shots"};
constexpr int shotsOf(Mode m) { return m == Mode::single ? 1 : m == Mode::burst ? 3 : 0; }  // a pull, 0: as the game likes
constexpr Mode nextOf(Mode m) { return m == Mode::automatic ? Mode::burst : m == Mode::burst ? Mode::single : Mode::automatic; }

// The game says for each gun how it fires, but as a text in the player's language. The text has a number, and that is the same in all
// languages: the one that most submachine guns and machine guns have stands for "fires as long as you hold". 0: not certain, so no gun has modes.
struct Gun { bool keepsFiring; std::uint32_t text; };  // submachine gun or machine gun; the number, 0: the game says nothing
inline std::uint32_t automaticText(const std::vector<Gun>& guns) {
    std::map<std::uint32_t, int> votes;
    int all = 0;
    for (const Gun& g : guns)
        if (g.keepsFiring && g.text) ++votes[g.text], ++all;
    for (const auto& [text, n] : votes)
        if (all >= 3 && n * 2 > all) return text;
    return 0;
}

class Memory {
public:
    Mode of(std::uint32_t gun) const {
        const auto it = modes_.find(gun);
        return it == modes_.end() ? Mode::automatic : it->second;
    }
    void set(std::uint32_t gun, Mode m) {
        if (m == Mode::automatic) modes_.erase(gun);
        else modes_[gun] = m;
    }
    void line(std::string_view l) {  // 0x9B877501=burst; anything else is no line
        const std::size_t eq = l.find('=');
        if (eq == std::string_view::npos || eq > 12) return;
        const std::uint32_t gun = static_cast<std::uint32_t>(std::strtoul(std::string(l.substr(0, eq)).c_str(), nullptr, 16));
        for (const Mode m : {Mode::burst, Mode::single})
            if (gun && l.substr(eq + 1) == kWords[static_cast<int>(m)]) modes_[gun] = m;
    }
    std::string text() const {
        std::string out = "# VINCO fire modes: the guns that you have switched, burst or single\n";
        char l[40];
        for (const auto& [gun, m] : modes_) std::snprintf(l, sizeof l, "0x%08X=%s\n", static_cast<unsigned>(gun), kWords[static_cast<int>(m)]), out += l;
        return out;
    }

private:
    std::map<std::uint32_t, Mode> modes_;
};

}  // namespace vinco::firemode
