// Who or what the player aimed at last. With the menu open nobody can be aimed at, so the rows that need a target ask this memory.
// It is fed once a tick at most and does all the comparing of times; who asks gets the thing and its age. Pure: no call into the game.
#pragma once
#include <cstdint>

#include "../sdk/vinco/values.h"

namespace vinco {

class AimMemory {
public:
    enum class What { anything, person };  // a person: a human being the menu's rows may take
    struct Found {
        Entity who{};
        uint64_t age = 0;  // milliseconds since it was aimed at last, 0: at this moment
        explicit operator bool() const { return who.valid(); }
    };

    // The last person keeps its place although cars and things are aimed at after it.
    void feed(const Entity& who, bool person, uint64_t now) {
        if (!who.valid()) return;
        thing_ = {who, now};
        if (person) person_ = thing_;
        else if (person_.who == who) person_ = {};
    }

    // The one aimed at last, when that was within `span` milliseconds and usable(entity) says yes. Never an older one in its place: who is
    // gone or dead leaves nobody, else a row would act on somebody the player no longer means.
    template <class Usable>
    Found last(What what, uint64_t now, uint64_t span, Usable usable) const {
        const Seen& s = what == What::person ? person_ : thing_;
        const uint64_t age = now > s.at ? now - s.at : 0;
        if (!s.who.valid() || age > span || !usable(s.who)) return {};
        return {s.who, age};
    }

    void forget() { *this = AimMemory{}; }

private:
    struct Seen {
        Entity who{};
        uint64_t at = 0;
    };
    Seen thing_, person_;
};

}  // namespace vinco
