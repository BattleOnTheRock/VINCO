// Holding a person on foot up while they fall (menu/foot_gravity.inc): plain numbers, followed by tests/footfalltest.cpp.
#pragma once
#include <algorithm>

struct FootFall { float want = 0.f, extra = 0.f; };  // the up/down speed to hold (m/s, up is positive); what the plain force lacks
constexpr float kFootShareLeast = 0.1f, kFootGain = 0.6f, kFootExtraMost = 8.f;

// share: how much of normal gravity is wanted. Returns the upward force for this frame (0: you are slow enough).
inline float footFallForce(FootFall& f, float upSpeed, float share, float dt) {
    f.want = std::max(f.want - 9.8f * std::max(share, kFootShareLeast) * dt, -60.f);
    if (upSpeed >= f.want) {  // slow enough, or something threw you up: from there on
        f.want = upSpeed, f.extra = 0.f;
        return 0.f;
    }
    const float lack = f.want - upSpeed;
    f.extra = std::min(f.extra + 4.f * lack * dt, kFootExtraMost);
    return std::min(lack * kFootGain + f.extra, 12.f);
}
