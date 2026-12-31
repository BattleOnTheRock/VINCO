// Where a studio's live camera may stand: a parked van or a wall between it and the car would fill the picture (seen on 2026-12-28 in our
// workshop, the front view stood inside the van before the car). Pure, tested in tests/onsitetest.cpp.
#pragma once
#include <algorithm>

namespace studioclear {
struct View { float pitch = 0.f, dist = 0.f, turn = 0.f; };  // degrees above the level, metres from the point looked at, degrees round the car away from the wish
constexpr float kBefore = 0.35f, kEnough = 0.85f, kStep = 12.f, kHighest = 60.f;  // m kept to what stands there; share of the way; degrees
constexpr float kLeast = 0.45f;                                                   // never nearer than this share: it would stand in the car itself
constexpr float kPerTurn = 0.02f, kPerRise = 0.05f;                               // metres a degree aside or up has to bring
// FREE(turn, pitch) says how many metres are free from the point looked at towards the camera. What stands there is gone round first, up to 45
// degrees to a side, for from high above one sees the roof and not the car (2026-12-28); then the camera rises. ASIDE false: it only rises, for a
// view turned by hand. Is nothing free, it takes the direction with the most room, and rather one near the wish.
template <class Free> View clearView(float pitch, float dist, bool aside, Free free) {
    View best;
    float most = -1e9f;
    for (float p = pitch;; p = std::min(p + kStep, kHighest)) {
        for (const float turn : {0.f, 25.f, -25.f, 45.f, -45.f}) {
            if (turn != 0.f && !aside) break;
            const float room = free(turn, p), d = room >= dist ? dist : std::max(0.f, room - kBefore);
            if (d >= dist * kEnough) return {p, d, turn};
            const float worth = d - (turn < 0.f ? -turn : turn) * kPerTurn - (p - pitch) * kPerRise;
            if (worth > most) most = worth, best = {p, d, turn};
        }
        if (p >= kHighest) break;
    }
    best.dist = std::max(best.dist, dist * kLeast);
    return best;
}
}  // namespace studioclear
