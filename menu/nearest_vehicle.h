// Which of the vehicles around is the one: for the row "Get into the closest vehicle" and for the riot, whose first impact takes a car.
// The game has a function for it, but that one gives up as a whole when a single vehicle in reach is only half loaded (read in the game's
// program). So the menu goes through the game's list of the vehicles near a person and chooses here. No game and no Windows in here:
// tests/nearestvehicletest.cpp plays the cases.
#pragma once
#include <cstddef>
#include <vector>

namespace vhnear {

constexpr int kWheel = -1, kNoSeat = -2;  // the seats as the game counts them: -1 the driver's, 0 and up the others

struct Candidate {
    float metres = 0.f;    // from the place it is about
    bool usable = false;   // still there, no wreck, not the one you sit in, and its seats could be read
    int seat = kNoSeat;    // the first free one
};
enum class Found { wheel, seat, allFull, nothing };
struct Choice {
    Found found = Found::nothing;
    std::size_t at = 0;  // in the list, with wheel and seat
};

// Behind the reach or without a distance that is a number it does not count.
inline bool counts(const Candidate& c, float reach) { return c.usable && c.metres >= 0.f && c.metres <= reach; }

// The nearest one that counts, whoever sits in it; the size of the list: none.
inline std::size_t nearest(const std::vector<Candidate>& all, float reach) {
    std::size_t best = all.size();
    for (std::size_t i = 0; i < all.size(); ++i)
        if (counts(all[i], reach) && (best == all.size() || all[i].metres < all[best].metres)) best = i;
    return best;
}

// The nearest one with a free wheel; without any, the nearest one with some free seat. The list may be in any order.
inline Choice choose(const std::vector<Candidate>& all, float reach) {
    Choice best;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Candidate& c = all[i];
        if (!counts(c, reach)) continue;
        const Found is = c.seat == kWheel ? Found::wheel : c.seat >= 0 ? Found::seat : Found::allFull;
        if (is < best.found || (is == best.found && c.metres < all[best.at].metres)) best = {is, i};
    }
    return best;
}

}  // namespace vhnear
