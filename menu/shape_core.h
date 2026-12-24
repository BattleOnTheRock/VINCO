// Colours and round corners as pure numbers: nothing is drawn here. No game, no Windows. Tested by tests/helperstest.cpp.
// A colour is 32 bits, 0xRRGGBBAA; the last part is the opacity. Places and sizes are shares of the screen, 0 to 1.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace shapecore {

// Into 0 to 1; what is not a number becomes 0.
inline float share(float v) { return v > 0.f ? (std::min)(v, 1.f) : 0.f; }

// From `a` (t = 0) to `b` (t = 1), each of the four parts by itself and rounded to the nearest number.
inline uint32_t blend(uint32_t a, uint32_t b, float t) {
    t = share(t);
    uint32_t out = 0;
    for (int shift = 24; shift >= 0; shift -= 8) {
        const float from = static_cast<float>(a >> shift & 0xFF), to = static_cast<float>(b >> shift & 0xFF);
        out |= static_cast<uint32_t>(std::lround(from + (to - from) * t)) << shift;
    }
    return out;
}

// The same, but the opacity stays that of `a`.
inline uint32_t mixColour(uint32_t a, uint32_t b, float k) { return (blend(a, b, k) & 0xFFFFFF00u) | (a & 0xFFu); }

// Four parts from 0 to 1 as one colour.
inline uint32_t pack(float r, float g, float b, float a) {
    uint32_t out = 0;
    for (const float part : {r, g, b, a}) out = out << 8 | static_cast<uint32_t>(std::lround(share(part) * 255.f));
    return out;
}

constexpr int kMostCornerSteps = 16;
constexpr int kMostCornerFloats = 8 * kMostCornerSteps;  // room for every outline of roundPath

// The outline of a rectangle with round corners: x, y pairs into `p`, the answer is the number of points (4 * steps).
// Clockwise from the left end of the top left corner; every corner has `steps` points over its quarter turn, both ends included, so two
// outlines with the same `steps` belong together point by point. `ry` is the radius as a share of the screen's height; sideways it is
// ry * 9 / 16, so that corners look round on 16:9. It is limited to half a side and stays round then.
// `steps` 2 to 16; `p` needs room for 8 * steps floats. Fewer steps than 2 give no point, more than 16 count as 16.
inline int roundPath(float* p, float x, float y, float w, float h, float ry, int steps) {
    if (!p || steps < 2) return 0;
    steps = (std::min)(steps, kMostCornerSteps);
    w = w > 0.f ? w : 0.f;
    h = h > 0.f ? h : 0.f;
    constexpr float kWide = 9.f / 16.f, kQuarter = 1.57079632679f;
    ry = ry > 0.f ? (std::min)({ry, h * 0.5f, w * 0.5f / kWide}) : 0.f;
    const float rx = ry * kWide;
    // Middle of each corner's circle: top left, top right, bottom right, bottom left. Corner k begins k quarter turns after "left".
    const float cx[4] = {x + rx, x + w - rx, x + w - rx, x + rx};
    const float cy[4] = {y + ry, y + ry, y + h - ry, y + h - ry};
    static constexpr float kLeft[4] = {-1.f, 0.f, 1.f, 0.f}, kUp[4] = {0.f, -1.f, 0.f, 1.f};  // where a corner begins, seen from its middle
    int n = 0;
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < steps; ++i) {
            const float turn = kQuarter * static_cast<float>(i) / static_cast<float>(steps - 1);
            // Both ends exactly on the sides, not a rounding error beside them.
            const float c = i == steps - 1 ? 0.f : std::cos(turn), s = i == 0 ? 0.f : i == steps - 1 ? 1.f : std::sin(turn);
            const int next = (k + 1) % 4;
            p[n++] = cx[k] + rx * (kLeft[k] * c + kLeft[next] * s);
            p[n++] = cy[k] + ry * (kUp[k] * c + kUp[next] * s);
        }
    return n / 2;
}

}  // namespace shapecore
