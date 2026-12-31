#include "snow_map.h"
#include <algorithm>
#include <cmath>

namespace vinco::snowmap {
namespace {
float leftOver(int side) {  // as the game does it: what half a side is more than whole tiles
    const float half = 0.5f * static_cast<float>(side) / static_cast<float>(kTile);
    return (half - std::floor(half)) * static_cast<float>(kTile);
}
float north(const Area& a) { return a.y + static_cast<float>(a.side) * 0.5f; }
float west(const Area& a) { return a.x - static_cast<float>(a.side) * 0.5f; }
}  // namespace

bool sensible(const Area& a) {
    return a.side >= kLeastSide && a.side <= kWorld.side && !(a.side & (a.side - 1)) && std::isfinite(a.x) && std::isfinite(a.y) && std::fabs(a.x) <= 30000.f && std::fabs(a.y) <= 30000.f;
}
Grid gridOf(const Area& a) {
    const float move = leftOver(a.side);
    return {static_cast<uint32_t>(a.side), a.x - move, a.y + move};
}
Area areaOf(const Grid& g) {
    const float move = leftOver(static_cast<int>(g.side));
    return {g.x + move, g.y - move, static_cast<int>(g.side)};
}
float metresPerPoint(const Area& a, int points) { return points > 0 ? static_cast<float>(a.side) / static_cast<float>(points) : 0.f; }
Spot worldOf(const Area& a, int points, int column, int row) {
    const float m = metresPerPoint(a, points);
    return {west(a) + (static_cast<float>(column) + 0.5f) * m, north(a) - (static_cast<float>(row) + 0.5f) * m};
}
Spot pointOf(const Area& a, int points, float x, float y) {
    const float m = metresPerPoint(a, points);
    return m > 0.f ? Spot{(x - west(a)) / m, (north(a) - y) / m} : Spot{};
}
Area around(float x, float y, int side, int points) {
    const float m = points > 0 ? static_cast<float>(side) / static_cast<float>(points) : 1.f;
    return {std::round(x / m) * m, std::round(y / m) * m, side};
}
Corners cornersOf(const Area& a, Frame f) {
    const float half = static_cast<float>(a.side) * 0.5f;
    const Corners c{a.x - half, a.y - half, a.x + half, a.y + half};
    return f == Frame::turned ? Corners{c.x1, c.y1, c.x0, c.y0} : c;
}
Spot cornerOf(const Area& a, int points, float x, float y) {
    const float m = metresPerPoint(a, points);
    const Spot p = pointOf(a, points, x, y);
    return {west(a) + std::round(p.x) * m, north(a) - std::round(p.y) * m};
}
float rampAt(float size, float value) { return (std::clamp(value, 0.f, 1.f) * 2.f - 1.f) * size; }
std::vector<uint32_t> draw(Pattern p, const Area& a, int points, float x, float y, float size) {
    std::vector<uint32_t> out(static_cast<std::size_t>(points) * static_cast<std::size_t>(points), grey(1.f));
    if (p == Pattern::white) return out;
    const float m = metresPerPoint(a, points);
    const Spot corner = pointOf(a, points, x, y);
    const int column = static_cast<int>(std::lround(corner.x)), row = static_cast<int>(std::lround(corner.y));  // the first one east, the first one south of the spot
    const int step = std::max(1, static_cast<int>(std::lround(size / m)));
    const auto square = [step](int d) { return d >= 0 ? d / step : -((step - 1 - d) / step); };  // counted downwards below 0 too
    std::size_t at = 0;
    for (int r = 0; r < points; ++r)
        for (int c = 0; c < points; ++c, ++at) {
            const bool east = c >= column, up = r < row;
            float v = 1.f;
            switch (p) {
            case Pattern::white: break;
            case Pattern::east: v = east ? 1.f : 0.f; break;
            case Pattern::quarter: v = east && up ? 1.f : 0.f; break;
            case Pattern::chequer: v = (square(c - column) + square(r - row)) & 1 ? 1.f : 0.f; break;  // the first to the north-east is 0 and -1
            case Pattern::west: v = east ? 0.f : 1.f; break;
            case Pattern::north: v = up ? 1.f : 0.f; break;
            case Pattern::south: v = up ? 0.f : 1.f; break;
            case Pattern::hole: v = east && up && c - column < step && row - r <= step ? 0.f : 1.f; break;
            case Pattern::columns: v = c / std::max(1, static_cast<int>(size)) & 1 ? 1.f : 0.f; break;
            case Pattern::rows: v = r / std::max(1, static_cast<int>(size)) & 1 ? 1.f : 0.f; break;
            case Pattern::ramp: v = size > 0.f ? (worldOf(a, points, c, r).x - x + size) / (2.f * size) : 1.f; break;
            }
            out[at] = grey(v);
        }
    return out;
}
float valueBeside(float metres, float grain, const Measured& m) {
    // Up to a grain and a bit from the edge the value goes up and down evenly, by as much as there is room for on both sides of the threshold; further on
    // quickly to the end. Another slope on each side would push the edge away from where it belongs.
    const float even = std::min(m.threshold, m.whole - m.threshold), far_ = std::fabs(metres) / (1.2f * grain);
    if (metres >= 0.f) return far_ <= 1.f ? m.threshold + far_ * even : std::min(m.whole, m.threshold + even + (far_ - 1.f) * (m.whole - m.threshold - even));
    return far_ <= 1.f ? m.threshold - far_ * even : std::max(0.f, m.threshold - even - (far_ - 1.f) * (m.threshold - even));
}
std::vector<uint32_t> greys(const std::vector<uint8_t>& bytes) {
    std::vector<uint32_t> out(bytes.size());
    for (std::size_t i = 0; i < bytes.size(); ++i) out[i] = 0xFF000000u | bytes[i] * 0x010101u;
    return out;
}
float rimAt(const Area& a, float x, float y) {
    if (a == kWorld) return 0.f;
    const float out = std::max(std::fabs(x - a.x), std::fabs(y - a.y)) / (static_cast<float>(a.side) * 0.5f);
    return std::clamp((out - kRimFrom) / (kRimTo - kRimFrom), 0.f, 1.f);
}

}  // namespace vinco::snowmap
