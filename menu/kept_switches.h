// Switches the game undoes. Its scripts set back what a switch did, so one that is on is said again and again, and one that goes off has to
// say what gives the game its own way back. All of that stands in one record for each switch (kept_switches.inc); the row on its page, the
// step of every frame and the step of every half second read the same record, so that nothing can be forgotten in one of them.
// No game in here (tests/keptswitchestest.cpp).
#pragma once
#include <cstddef>
#include <iterator>
#include <string_view>

#include "../sdk/vinco/values.h"

namespace kept {

using Say = void (*)(const Ped& you);
enum class About { you, world };  // you: nothing is said while there is nobody

struct Switch {
    const char* caption;
    const char* help;
    bool* on;
    About about;
    Say once = nullptr;            // the moment it goes on; without it the half second's says it then
    Say everyFrame = nullptr;
    Say everyHalfSecond = nullptr;
    Say off = nullptr;             // the moment it goes off

    // The record reads: switchAbout(...).eachHalfSecond(...).andOff(...)
    constexpr Switch atOnce(Say say) const { Switch s = *this; s.once = say; return s; }
    constexpr Switch eachFrame(Say say) const { Switch s = *this; s.everyFrame = say; return s; }
    constexpr Switch eachHalfSecond(Say say) const { Switch s = *this; s.everyHalfSecond = say; return s; }
    constexpr Switch andOff(Say say) const { Switch s = *this; s.off = say; return s; }
};
constexpr Switch switchAbout(About about, const char* caption, bool* on, const char* help) { return {caption, help, on, about}; }

// For a switch that changes nothing which lasts: the game goes on by itself as soon as nobody asks any more. Written down, never left out.
constexpr Say kLeavesNothing = [](const Ped&) {};

// Everything there that a switch needs? The record is checked while it is compiled.
constexpr bool whole(const Switch& s) { return s.caption && s.help && s.on && s.off && (s.once || s.everyFrame || s.everyHalfSecond); }
template <std::size_t N>
constexpr bool allWhole(const Switch (&record)[N]) {
    for (const Switch& s : record)
        if (!whole(s)) return false;
    return true;
}

// A switch went on or off: what has to be said at once. Its bool has the new state already.
inline void turned(const Switch& s, bool on, const Ped& you) {
    if (s.about == About::you && !you.valid()) return;  // the steps below catch up as soon as there is somebody
    const Say say = !on ? s.off : s.once ? s.once : s.everyHalfSecond;
    if (say) say(you);
}

template <std::size_t N>
void frameStep(const Switch (&record)[N], const Ped& you) {
    for (const Switch& s : record)
        if (*s.on && s.everyFrame) s.everyFrame(you);
}
template <std::size_t N>
void halfSecondStep(const Switch (&record)[N], About about, const Ped& you) {
    for (const Switch& s : record)
        if (*s.on && s.about == about && s.everyHalfSecond) s.everyHalfSecond(you);
}
// What is on is about somebody else from now on: this one gets back what it had.
template <std::size_t N>
void leave(const Switch (&record)[N], About about, const Ped& who) {
    for (const Switch& s : record)
        if (*s.on && s.about == about && s.off) s.off(who);
}

template <std::size_t N>
const Switch* find(const Switch (&record)[N], std::string_view caption) {
    for (const Switch& s : record)
        if (caption == s.caption) return &s;
    return nullptr;
}
template <std::size_t N>
const Switch* find(const Switch (&record)[N], const bool* on) {
    for (const Switch& s : record)
        if (on == s.on) return &s;
    return nullptr;
}

}  // namespace kept
