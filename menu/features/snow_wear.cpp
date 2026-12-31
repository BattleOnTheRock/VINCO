#include "snow_wear.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include "snow_cover.h"

namespace vinco::snowwear {
namespace {
constexpr float kStep = 0.25f;     // metres between two places at which a wheel leaves its mark
constexpr float kBeside = 0.45f;   // metres: a wheel throws the snow about, so there it gets thinner, too. The lane between the wheels goes last
constexpr float kWorth = 0.04f;    // a square is painted again when one of its numbers has grown so much
constexpr float kNothing = 0.02f;  // less than this nobody sees

int64_t down(float v, float each) { return static_cast<int64_t>(std::floor(v / each)); }
int64_t squareOf(int64_t cell) { return cell >= 0 ? cell / kAcross : -((kAcross - 1 - cell) / kAcross); }
uint64_t keyOf(int64_t i, int64_t j) { return static_cast<uint64_t>(static_cast<uint32_t>(i)) << 32 | static_cast<uint32_t>(j); }
std::size_t placeIn(int64_t i, int64_t j) { return static_cast<std::size_t>(j - squareOf(j) * kAcross) * kAcross + static_cast<std::size_t>(i - squareOf(i) * kAcross); }
}  // namespace

float leftAt(float worn, float x, float y) {
    if (worn <= 0.f) return 1.f;
    const float uneven = (snowcover::heightAt(x, y, 2.3f) - 0.5f) * std::min(1.f, worn * 3.f);
    return std::clamp(1.f - 2.2f * worn + uneven, -1.f, 1.f);
}

float Wear::node(int64_t i, int64_t j) const {
    const auto it = all_.find(keyOf(squareOf(i), squareOf(j)));
    return it == all_.end() ? 0.f : std::max(0.f, it->second.gone[placeIn(i, j)] - (clock_ - it->second.filled));
}
Wear::Square& Wear::square(int64_t i, int64_t j) {  // with its numbers as they are now
    const uint64_t key = keyOf(i, j);
    auto it = all_.find(key);
    if (it == all_.end()) {
        if (all_.size() >= kMost) all_.erase(std::min_element(all_.begin(), all_.end(), [](const auto& a, const auto& b) { return a.second.used < b.second.used; }));
        it = all_.emplace(key, Square{}).first;
        it->second.filled = clock_;
    }
    Square& s = it->second;
    if (const float more = clock_ - s.filled; more > 0.f) {
        for (float& g : s.gone) g = std::max(0.f, g - more);
        s.filled = clock_;
    }
    s.used = clock_;
    return s;
}
void Wear::add(int64_t i, int64_t j, float much) {
    if (much <= 0.f) return;
    const int64_t si = squareOf(i), sj = squareOf(j);
    Square& s = square(si, sj);
    const std::size_t place = placeIn(i, j);
    s.gone[place] = std::min(1.f, s.gone[place] + much);
    const float grown = s.gone[place] - static_cast<float>(s.painted[place]) / 255.f;
    const auto touched = [grown](Square& q) { q.fresh = std::max(q.fresh, grown); };
    touched(s);
    // The numbers on the western and southern edge of a square also belong to the last half metre of the one before it.
    const bool west = i == si * kAcross, south = j == sj * kAcross;
    if (west) touched(square(si - 1, sj));
    if (south) touched(square(si, sj - 1));
    if (west && south) touched(square(si - 1, sj - 1));
}
void Wear::roll(float ax, float ay, float bx, float by, float much) {
    const float way = std::hypot(bx - ax, by - ay);
    if (!(way > 0.f) || way > 60.f) return;
    const int steps = std::max(1, static_cast<int>(std::lround(way / kStep)));
    const float each = much * 0.5f * way / (static_cast<float>(steps) * kStep);  // two places fall on each number along the way
    for (int s = 0; s < steps; ++s) {
        const float part = (static_cast<float>(s) + 0.5f) / static_cast<float>(steps);
        for (const float side : {-kBeside, 0.f, kBeside}) {
            const float x = (ax + (bx - ax) * part - (by - ay) / way * side) / kCell, y = (ay + (by - ay) * part + (bx - ax) / way * side) / kCell, q = side == 0.f ? each : each * 0.6f;
            const int64_t i = down(x, 1.f), j = down(y, 1.f);
            const float u = x - static_cast<float>(i), v = y - static_cast<float>(j);
            add(i, j, q * (1.f - u) * (1.f - v)), add(i + 1, j, q * u * (1.f - v)), add(i, j + 1, q * (1.f - u) * v), add(i + 1, j + 1, q * u * v);
        }
    }
}
void Wear::age(float seconds, bool snowing) {
    if (all_.empty()) return;
    const float more = seconds * (snowing ? kFallingFaster : 1.f) / kFillSeconds;
    clock_ += more, filled_ += more;
    if (filled_ < 0.05f) return;
    for (auto it = all_.begin(); it != all_.end();) it = clock_ - it->second.used > 1.05f ? all_.erase(it) : std::next(it);  // white again long ago
}
float Wear::at(float x, float y) const {
    const int64_t i = down(x, kCell), j = down(y, kCell);
    const float u = x / kCell - static_cast<float>(i), v = y / kCell - static_cast<float>(j);
    return (node(i, j) * (1.f - u) + node(i + 1, j) * u) * (1.f - v) + (node(i, j + 1) * (1.f - u) + node(i + 1, j + 1) * u) * v;
}
void Wear::pressOne(uint64_t key, Square& of, const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map) const {
    const int64_t i = static_cast<int32_t>(key >> 32), j = static_cast<int32_t>(key & 0xFFFFFFFFu);
    const float west = static_cast<float>(i) * kSquare, south = static_cast<float>(j) * kSquare;
    const snowmap::Spot from = snowmap::pointOf(area, points, west, south + kSquare), to = snowmap::pointOf(area, points, west + kSquare, south);
    const int first = std::max(top, static_cast<int>(std::max(0.f, std::ceil(from.y - 0.5f)))), last = std::min(bottom, static_cast<int>(std::ceil(to.y - 0.5f)));
    const int left = std::max(0, static_cast<int>(std::ceil(from.x - 0.5f))), right = std::min(points, static_cast<int>(std::ceil(to.x - 0.5f)));
    if (first >= last || left >= right) return;
    constexpr int kNodes = kAcross + 1;
    std::array<float, static_cast<std::size_t>(kNodes) * kNodes> gone;  // one more on each side than the square has itself
    float most = 0.f;
    const float filled = clock_ - of.filled;
    for (int q = 0; q < kNodes; ++q)
        for (int p = 0; p < kNodes; ++p) {
            const std::size_t own = static_cast<std::size_t>(q) * kAcross + static_cast<std::size_t>(p);
            const bool inside = q < kAcross && p < kAcross;
            const float g = inside ? std::max(0.f, of.gone[own] - filled) : node(i * kAcross + p, j * kAcross + q);
            if (inside) of.painted[own] = static_cast<uint8_t>(g * 255.f);
            most = std::max(most, gone[static_cast<std::size_t>(q) * kNodes + static_cast<std::size_t>(p)] = g);
        }
    of.fresh = 0.f;
    if (most < kNothing) return;
    const bool rim = !(area == snowmap::kWorld);
    for (int r = first; r < last; ++r)
        for (int c = left; c < right; ++c) {
            const snowmap::Spot s = snowmap::worldOf(area, points, c, r);
            const float x = std::clamp((s.x - west) / kCell, 0.f, static_cast<float>(kAcross)), y = std::clamp((s.y - south) / kCell, 0.f, static_cast<float>(kAcross));
            const int p = std::min(static_cast<int>(x), kAcross - 1), q = std::min(static_cast<int>(y), kAcross - 1);
            const float u = x - static_cast<float>(p), v = y - static_cast<float>(q);
            const float* const g = &gone[static_cast<std::size_t>(q) * kNodes + static_cast<std::size_t>(p)];
            const float worn = (g[0] * (1.f - u) + g[1] * u) * (1.f - v) + (g[kNodes] * (1.f - u) + g[kNodes + 1] * u) * v;
            if (worn < kNothing) continue;
            float value = snowcover::valueOf(leftAt(worn, s.x, s.y), m);
            if (rim) value += (m.whole - value) * snowmap::rimAt(area, s.x, s.y);
            uint8_t& point = map[static_cast<std::size_t>(r) * static_cast<std::size_t>(points) + static_cast<std::size_t>(c)];
            point = std::min(point, snowmap::byteOf(value));
        }
}
void Wear::press(const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map) {
    for (auto& [key, s] : all_) pressOne(key, s, area, points, m, top, bottom, map);
}
bool Wear::pressFresh(const snowmap::Area& area, int points, const snowmap::Measured& m, uint8_t* map, int most) {
    bool any = false;
    for (auto& [key, s] : all_) {
        if (s.fresh < kWorth) continue;
        if (most-- <= 0) break;
        any = true, s.fresh = 0.f;  // also when it lies outside of the picture
        pressOne(key, s, area, points, m, 0, points, map);
    }
    return any;
}

}  // namespace vinco::snowwear
