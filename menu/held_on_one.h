// What the menu holds on a body or on a car belongs to the one you are in (code review B12, B25; 2026-12-26). When you are in another one
// (Jason and Lucia, a borrowed body, the next car), the one you left gets the game's own value back, once, if it is still there. Before,
// zero damage, the weapon factor, the endless reserve and the engine power stayed for good on whoever and whatever you had left.
// No game. Tested by tests/heldononetest.cpp.
#pragma once

namespace vhheld {

template <class Thing>
struct OnOne {
    Thing on{};  // the one that has our value now; nobody: none has
    // NOW is the one the value is about to be set on (wanted) or taken off (not wanted); undo(thing) gives the one that was left its own
    // back. True when NOW is somebody: the caller sets or takes off there. Nobody now: with leftWhenNone the last one was left (you got out
    // of the car); without it nothing is known (a load, a change of the character), and nothing changes.
    template <class Exists, class Undo>
    bool follow(const Thing& now, bool wanted, Exists&& exists, Undo&& undo, bool leftWhenNone = false) {
        if (!now.valid() && !leftWhenNone) return false;
        if (on.valid() && on != now) {
            if (exists(on)) undo(on);
            on = Thing{};
        }
        if (!now.valid()) return false;
        on = wanted ? now : Thing{};
        return true;
    }
};

}  // namespace vhheld
