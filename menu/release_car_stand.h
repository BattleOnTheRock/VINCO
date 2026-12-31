// Where you stand for the picture of a car in the release test (release_car_pictures.inc). No game here: tests/carpicturestest.cpp reckons it through.
#pragma once
#include <algorithm>
#include <cmath>

#include "car_pictures_core.h"

namespace vinco::carpics {
// METRES from the middle of the car, and by how much you look past it, in radians: more than 0, the car is to the right of you.
// Beside you is room on the right only: on the left lies the minimap. On 2026-12-27, 23:58, the test looked 0.56 past the car, on both sides in
// turn, and it lay at the very edge each time, half over the minimap or the place of the speedometer: none of seven got a picture.
struct Stand { float metres = 0.f, aside = 0.f; };
constexpr float kFree = 0.715f;  // the middle of the free part of the window, between you and the speedometer
// The car lay free and there was no picture all the same: nearer, but not so near that a long one goes over the edge.
inline float nearer(float metres, float length) { return std::max(metres * 0.88f, std::min(metres, 1.7f * std::clamp(length, 1.5f, 10.f) + 1.5f)); }
inline Stand standFor(float length) { return {std::clamp(3.8f * std::clamp(length, 1.5f, 10.f) - 2.4f, 5.f, 28.f), 0.46f}; }
// The camera is not known beforehand, so the next stand comes out of what is seen from this one.
inline Stand standAfter(Stand s, const Crop& c, float window, int tries) {
    if (c.cut == Cut::small) return s.metres *= 0.88f, s;
    if (c.cut == Cut::large) return s.metres = std::min(s.metres * 1.2f, 32.f), s;
    const float middle = c.car.any() && window > 1.f ? (c.car.x + c.car.w / 2.f) / window - 0.5f : 0.f;
    if (middle > 0.05f) s.aside = std::clamp(std::atan(std::tan(s.aside) * std::clamp((kFree - 0.5f) / middle, 0.6f, 1.6f)), 0.25f, 0.8f);
    if (tries % 3 == 2) s.metres = std::min(s.metres * 1.08f, 32.f);
    return s;
}
}  // namespace vinco::carpics
