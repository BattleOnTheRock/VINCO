#include "snow_tracks.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace vinco::snowtracks {
namespace {
constexpr float kPiece = 0.5f;    // metres: less is not worth a stroke
constexpr float kBend = 0.03f;    // so far the way may lie beside a straight stroke
constexpr float kStepLength = 0.75f, kFootHalfLength = 0.1f, kFootHalf = 0.088f, kFootAside = 0.13f;
// Beside a print the snow begins faster than beside a wheel, by so much of the map for each metre. With the soft edge of the wheels a print of 0.21 m was seen as a
// blot half a metre wide (2026-12-27, question 616). So, and with the size above, it is about 0.14 by 0.29 m on a map of 0.125 m for each point, however it lies.
constexpr float kFootEdge = 2.5f;
constexpr float kPi = 3.14159265f;

float turned(float from, float to) {
    const float d = to - from;
    return d > kPi ? d - 2.f * kPi : d < -kPi ? d + 2.f * kPi : d;
}
float room(float metres) { return metres > kBend ? std::asin(kBend / metres) : kPi * 0.5f; }  // so far it may turn round its beginning before its end is beside the way
}  // namespace

uint32_t Tracks::lay(uint32_t after, float ax, float ay, float bx, float by, float half, bool own, bool foot) {
    (own ? freshOwn_ : freshOther_) = true;
    if (after) {
        const auto it = std::lower_bound(all_.begin(), all_.end(), after, [](const Track& t, uint32_t id) { return t.id < id; });
        if (it != all_.end() && it->id == after && it->bx == ax && it->by == ay && it->half == half) {
            Track& t = *it;
            // Every point it has already come by allows it a few directions. A longer one has to go in one that all of them allow, else it would cut the bend.
            const float long_ = std::hypot(bx - t.ax, by - t.ay), before = std::hypot(t.bx - t.ax, t.by - t.ay);
            const float turn = turned(t.way, std::atan2(by - t.ay, bx - t.ax)), may = room(long_);
            if (long_ > before && long_ <= kLongest && turn >= t.right && turn <= t.left) {
                t.bx = bx, t.by = by, t.fresh = true;
                t.right = std::max(t.right, turn - may), t.left = std::min(t.left, turn + may);
                return t.id;
            }
        }
    }
    if (all_.size() >= kMost) {
        const auto others = std::find_if(all_.begin(), all_.end(), [](const Track& t) { return !t.own; });
        all_.erase(others != all_.end() ? others : all_.begin());
    }
    Track t{ax, ay, bx, by, half, clock_, next_, own, foot, true};
    t.way = std::atan2(by - ay, bx - ax), t.left = room(std::hypot(bx - ax, by - ay)), t.right = -t.left;
    all_.push_back(t);
    ++next_;
    return t.id;
}
float Tracks::closed(const Track& t) const { return std::clamp((clock_ - t.born) / lasts(t), 0.f, 1.f); }
void Tracks::age(float seconds, bool snowing) {
    if (all_.empty()) return;
    clock_ += seconds * (snowing ? kFallingFaster : 1.f);
    if (clock_ < cleaned_ + 5.f) return;
    cleaned_ = clock_;
    const auto gone = std::remove_if(all_.begin(), all_.end(), [this](const Track& t) { return clock_ - t.born >= lasts(t); });
    if (gone != all_.end()) all_.erase(gone, all_.end()), gone_ = true;
}
void Tracks::pressOne(const Track& t, const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map) const {
    const float grain = snowmap::metresPerPoint(area, points), shut = closed(t), fill = shut * shut * shut;  // a little snow in the map is white already
    if (shut >= 1.f || (t.foot && grain > kFeetNeed)) return;
    const float half = t.foot ? t.half : std::max(t.half, snowmap::kThinnest * grain);
    const float reach = half + (t.foot ? (m.whole - m.threshold) / kFootEdge : 2.4f * grain);  // there the snow is whole again (valueBeside)
    const float first = snowmap::pointOf(area, points, area.x, std::max(t.ay, t.by) + reach).y, last = snowmap::pointOf(area, points, area.x, std::min(t.ay, t.by) - reach).y;
    if (last < static_cast<float>(top) || first >= static_cast<float>(bottom)) return;
    const int from = std::max(top, static_cast<int>(std::max(first, 0.f))), to = std::min(bottom - 1, static_cast<int>(last));
    const float inner = static_cast<float>(area.side) * 0.5f * snowmap::kRimFrom;
    const auto outside = [&](float x, float y) { return std::max(std::fabs(x - area.x), std::fabs(y - area.y)) + reach > inner; };
    const float sx = t.bx - t.ax, sy = t.by - t.ay, square = sx * sx + sy * sy, part = square > 0.f ? 1.f / square : 0.f;
    const bool rim = !(area == snowmap::kWorld) && (outside(t.ax, t.ay) || outside(t.bx, t.by));
    for (int r = from; r <= to; ++r) {
        const float y = snowmap::worldOf(area, points, 0, r).y, dy = t.by - t.ay;
        float s = 0.f, e = 1.f;  // the part of the stroke that this row can feel
        if (std::fabs(dy) > 1e-4f) {
            const float one = (y - reach - t.ay) / dy, two = (y + reach - t.ay) / dy;
            s = std::clamp(std::min(one, two), 0.f, 1.f), e = std::clamp(std::max(one, two), 0.f, 1.f);
        }
        const float x1 = t.ax + (t.bx - t.ax) * s, x2 = t.ax + (t.bx - t.ax) * e;
        const float west = snowmap::pointOf(area, points, std::min(x1, x2) - reach, y).x, east = snowmap::pointOf(area, points, std::max(x1, x2) + reach, y).x;
        if (east < 0.f || west >= static_cast<float>(points)) continue;
        uint8_t* const row = map + static_cast<std::size_t>(r) * static_cast<std::size_t>(points);
        const int right = std::min(points - 1, static_cast<int>(east));
        for (int c = std::max(0, static_cast<int>(west)); c <= right; ++c) {
            const float x = snowmap::worldOf(area, points, c, r).x, on = std::clamp(((x - t.ax) * sx + (y - t.ay) * sy) * part, 0.f, 1.f);
            const float ox = x - t.ax - sx * on, oy = y - t.ay - sy * on, d = ox * ox + oy * oy;
            if (d >= reach * reach) continue;
            const float beside = std::sqrt(d) - half;
            float v = t.foot ? std::clamp(m.threshold + beside * kFootEdge, 0.f, m.whole) : snowmap::valueBeside(beside, grain, m);
            v += (m.whole - v) * fill;
            if (rim) v += (m.whole - v) * snowmap::rimAt(area, x, y);
            row[c] = std::min(row[c], snowmap::byteOf(v));
        }
    }
}
void Tracks::wholeBegins() {
    gone_ = freshOwn_ = freshOther_ = false, whole_ = clock_;
    for (Track& t : all_) t.fresh = false;
}
void Tracks::press(const snowmap::Area& area, int points, const snowmap::Measured& m, int top, int bottom, uint8_t* map) const {
    for (const Track& t : all_) pressOne(t, area, points, m, top, bottom, map);
}
void Tracks::pressFresh(const snowmap::Area& area, int points, const snowmap::Measured& m, uint8_t* map) {
    if (!freshOwn_ && !freshOther_) return;
    for (Track& t : all_)
        if (std::exchange(t.fresh, false)) pressOne(t, area, points, m, 0, points, map);
    freshOwn_ = freshOther_ = false;
}

std::vector<Piece> Wheels::roll(const Car& c, uint64_t now, Tracks& to) {
    const float s = std::sin(c.heading), k = std::cos(c.heading);
    snowmap::Spot is[4];
    for (int i = 0; i < 4; ++i) {
        const float ahead = i < 2 ? c.halfLength : -c.halfLength, right = c.two ? 0.f : i % 2 ? c.halfWidth : -c.halfWidth;
        is[i] = {c.x - s * ahead + k * right, c.y + k * ahead + s * right};
    }
    const bool drove = there_ && moved(std::hypot(c.x - seen_.x, c.y - seen_.y), now - at_, std::max(speed_, c.speed));
    seen_ = {c.x, c.y}, at_ = now, speed_ = c.speed;
    if (!drove) {
        for (int i = 0; i < 4; ++i) last_[i] = is[i], stroke_[i] = 0;
        there_ = true;
        return {};
    }
    float most = 0.f;
    for (int i = 0; i < 4; ++i) most = std::max(most, std::hypot(is[i].x - last_[i].x, is[i].y - last_[i].y));
    if (most < kPiece) return {};
    std::vector<Piece> rolled;
    for (int i = 0; i < 4; ++i) {
        if (!(c.two && i % 2) && !(c.behind && i < 2)) stroke_[i] = to.lay(stroke_[i], last_[i].x, last_[i].y, is[i].x, is[i].y, c.halfTyre, c.own);
        if (i >= 2 && !(c.two && i % 2)) rolled.push_back({last_[i].x, last_[i].y, is[i].x, is[i].y});
        last_[i] = is[i];
    }
    return rolled;
}
void Feet::walk(float x, float y, uint64_t now, float speed, Tracks& to, bool own) {
    const bool went = there_ && moved(std::hypot(x - seen_.x, y - seen_.y), now - at_, std::max(speed_, speed));
    seen_ = {x, y}, at_ = now, speed_ = speed;
    if (!went) return void((last_ = seen_, there_ = true));
    const float dx = x - last_.x, dy = y - last_.y, way = std::hypot(dx, dy), step = speed > 3.f ? 2.f * kStepLength : kStepLength;  // who runs takes long steps
    if (way < step) return;
    const float ax = dx / way, ay = dy / way, side = left_ ? -kFootAside : kFootAside;  // ay, -ax is to the right of the way
    const float fx = x + ay * side, fy = y - ax * side;
    to.lay(0, fx - ax * kFootHalfLength, fy - ay * kFootHalfLength, fx + ax * kFootHalfLength, fy + ay * kFootHalfLength, kFootHalf, own, true);
    left_ = !left_, last_ = {x, y};
}

namespace {
uint64_t cellOf(float x, float y, float z) {
    const auto part = [](float v) { return static_cast<uint64_t>(static_cast<int64_t>(std::floor(v / 4.f)) & 0x1FFFFF); };
    return part(x) << 42 | part(y) << 21 | part(z);
}
}  // namespace
Roofs::Known Roofs::at(float x, float y, float z) const {
    const auto it = all_.find(cellOf(x, y, z));
    return it == all_.end() ? unknown : it->second ? covered : open;
}
void Roofs::learn(float x, float y, float z, bool is, uint64_t now) {
    if (all_.size() >= 4000) all_.clear();
    all_[cellOf(x, y, z)] = is, next_ = now + kRoofEvery;
}

}  // namespace vinco::snowtracks
