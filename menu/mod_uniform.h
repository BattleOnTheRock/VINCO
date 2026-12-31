// The uniform a mod put on you (vh.wear_uniform) comes off when that mod is not on any more. A mod takes it off itself when it stops, but
// its second try after "busy" is a timer, and that dies with the mod (2026-12-26). No game: tests/moduniformtest.cpp tries it;
// menu/platform_pages.inc asks while a uniform of a mod is on.
#pragma once
#include <cstdint>
#include <string>

namespace vhuniform {

struct OfMod {
    std::string folder;  // who put it on; "": nobody to look after
    uint64_t next = 0;
    void by(const std::string& mod) { folder = mod, next = 0; }
    // worn: a uniform of a mod is on. on(folder) -> the mod runs. takeOff(&why) -> bool, why begins with "busy" when it could not be tried.
    // Gives the line for the log, "" when nothing happened.
    template <class On, class TakeOff>
    std::string step(bool worn, uint64_t now, On&& on, TakeOff&& takeOff) {
        if (!worn) return folder.clear(), std::string();  // the mod took it off itself, or the player chose other clothes
        if (folder.empty() || now < next) return {};
        next = now + 1000;
        if (on(folder)) return {};
        std::string why;
        const bool ok = takeOff(&why);
        if (!ok && why.compare(0, 4, "busy") == 0) return {};  // something goes on or comes off right now: again in a second
        const std::string line = "uniform: the mod " + folder + " that put it on is off: " + (ok ? "taken off" : "not taken off, " + why);
        folder.clear();
        return line;
    }
};

}  // namespace vhuniform
