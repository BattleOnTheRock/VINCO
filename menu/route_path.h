// The way of the arrows on the road (vh.gps_path): along the game's GPS route, round its corners, on your side of the road and on the ground
// of the road itself, also where a bridge lies over it or under it. No game in here: tests/routepathtest.cpp includes this file alone.
// Metres, degrees; headings as the game counts them: 0 north, growing to the left.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace vhroute {

constexpr float kDegrees = 57.29578f;
struct Point { float x = 0.f, y = 0.f, z = 0.f; };
struct Turn { float along = 0.f; int kind = 0; };

// A route as the navigation keeps it: its points, and how far along each lies.
template <class V>
struct Way {
    const V* at = nullptr;
    const float* cum = nullptr;
    int n = 0;
    float length() const { return n > 0 ? cum[n - 1] : 0.f; }
    Point point(float a) const {
        if (n < 1) return {};
        if (n < 2 || a <= 0.f) return {at[0].x, at[0].y, at[0].z};
        if (a >= cum[n - 1]) return {at[n - 1].x, at[n - 1].y, at[n - 1].z};
        const int i = std::clamp(static_cast<int>(std::upper_bound(cum, cum + n, a) - cum) - 1, 0, n - 2);
        const float len = cum[i + 1] - cum[i], t = len > 0.01f ? (a - cum[i]) / len : 0.f;
        return {at[i].x + (at[i + 1].x - at[i].x) * t, at[i].y + (at[i + 1].y - at[i].y) * t, at[i].z + (at[i + 1].z - at[i].z) * t};
    }
    // The same with round corners: the middle of the route from W before to W behind. At its ends it is the route itself.
    Point soft(float a, float w = 7.f) const {
        w = std::clamp(std::min({w, a, length() - a}), 0.f, w);
        if (w < 0.25f) return point(a);
        Point sum;
        float all = 0.f;
        for (int k = -4; k <= 4; ++k) {
            const float weight = static_cast<float>(5 - std::abs(k));
            const Point p = point(a + w * static_cast<float>(k) / 4.f);
            sum.x += p.x * weight, sum.y += p.y * weight, sum.z += p.z * weight, all += weight;
        }
        return {sum.x / all, sum.y / all, sum.z / all};
    }
};

struct Arrow {
    float x = 0.f, y = 0.f, z = 0.f, heading = 0.f;
    float pitch = 0.f;    // uphill is positive
    float dist = 0.f;     // from you, along the route
    float to = -1.f;      // to the turn that comes after it, -1 none; below 0 there is none, up to kBehind behind a turn it is 0
    int kind = -1;        // of that turn
    int turn = -1;        // the turn is right here
    int id = 0;           // the same arrow keeps it as long as the route ends where it ends
    bool goal = false;    // the end of the route
    bool sure = false;    // the ground was found
};
constexpr float kBehind = 12.f;
struct Wish {
    float along = 0.f, ahead = 120.f, step = 10.f;
    float lane = 0.f;     // metres to the right of the route
    const Turn* turns = nullptr;
    int turnCount = 0;
    bool whole = true;    // the points go as far as the waypoint: their end is the goal
    float end = 0.f;      // where the whole route ends, when the points do not reach it: the places of the arrows are counted from there
};

inline float headingOf(float dx, float dy) { return std::atan2(-dx, dy) * kDegrees; }
inline float between(float from, float to) { return std::fmod(to - from + 540.f, 360.f) - 180.f; }  // the short way round

// Lays the arrows. GROUND(x, y, from, &z): the first ground below FROM; false: none is known there (yet).
// The height goes along the road: from the last ground that was found, up or down as the route does, and only what lies near that counts. So
// an arrow under a bridge stays under it, one on a bridge stays on it, and one of which nothing is known yet lies where the road should be.
template <class V, class Ground>
void lay(const Way<V>& way, const Wish& w, Ground&& ground, std::vector<Arrow>* out, size_t most = 64) {
    out->clear();
    if (way.n < 2 || !(w.step >= 1.f)) return;
    const float last = way.length(), end = w.whole || w.end < last ? last : w.end, left = end - w.along;
    if (left <= 0.f) return;
    const int first = static_cast<int>(std::floor(std::max(0.f, left - 0.5f) / w.step));
    float lastRoute = 0.f, lastGround = 0.f;
    bool any = false;
    for (int id = first; id >= 0 && out->size() < most; --id) {
        const float a = end - static_cast<float>(id) * w.step;
        if (a > w.along + w.ahead || a > last) break;
        if (id == 0 && !w.whole) break;
        const Point mid = way.soft(a), back = way.soft(std::max(0.f, a - 2.5f)), fore = way.soft(std::min(last, a + 2.5f));
        float tx = fore.x - back.x, ty = fore.y - back.y;
        const float len = std::sqrt(tx * tx + ty * ty);
        if (len < 0.01f) tx = 0.f, ty = 1.f;
        else tx /= len, ty /= len;
        // To the right, but never beyond the middle of a tight bend to the right: the arrows would lie on each other there.
        const Point in = way.soft(std::max(0.f, a - 7.f)), on = way.soft(std::min(last, a + 7.f));
        const float bend = between(headingOf(mid.x - in.x, mid.y - in.y), headingOf(on.x - mid.x, on.y - mid.y));  // to the left is positive
        const float room = bend < -3.f && a > 1.f && a < last - 1.f ? 7.f / (-bend / kDegrees) * 0.6f : 1e9f;
        const float side = id == 0 ? 0.f : std::min(w.lane, room);
        Arrow r;
        r.x = mid.x + ty * side, r.y = mid.y - tx * side;
        r.heading = headingOf(tx, ty), r.dist = a - w.along, r.id = id, r.goal = id == 0;
        const float should = any ? lastGround + (mid.z - lastRoute) : mid.z;
        float z = 0.f;
        r.sure = ground(r.x, r.y, should + 1.8f, &z) && std::isfinite(z) && std::fabs(z - should) < 1.8f + 0.12f * w.step;
        if (!r.sure) r.sure = ground(r.x, r.y, mid.z + 3.f, &z) && std::isfinite(z) && std::fabs(z - mid.z) < 4.f;
        r.z = r.sure ? z : should;
        lastRoute = mid.z, lastGround = r.z, any = true;
        for (int i = 0; i < w.turnCount; ++i) {
            const float gap = w.turns[i].along - a;
            if (std::fabs(gap) <= w.step * 0.5f && r.turn < 0) r.turn = w.turns[i].kind;
            if (gap >= -kBehind && r.to < 0.f) r.to = std::max(0.f, gap), r.kind = w.turns[i].kind;
        }
        out->push_back(r);
    }
    // One odd answer between two that agree is something that lies on the road, not the road.
    for (size_t i = 1; i + 1 < out->size(); ++i) {
        const float mean = ((*out)[i - 1].z + (*out)[i + 1].z) * 0.5f;
        if (std::fabs((*out)[i].z - mean) > 0.45f && std::fabs((*out)[i + 1].z - (*out)[i - 1].z) < 0.25f * w.step) (*out)[i].z = mean;
    }
    for (size_t i = 0; i < out->size(); ++i) {
        const Arrow &p = (*out)[i ? i - 1 : 0], &q = (*out)[std::min(i + 1, out->size() - 1)];
        const float run = q.dist - p.dist;
        (*out)[i].pitch = run > 1.f ? std::clamp(std::atan((q.z - p.z) / run) * kDegrees, -20.f, 20.f) : 0.f;
    }
}

// On which side of the route you drive. Whether the game's route runs along the middle of the road or along a lane, nobody has written down;
// so the arrows learn it from you: how far to the right of the route you are while you follow it. An overtaking or a wrong lane does not count.
class Lane {
public:
    static constexpr float kStart = 1.7f, kMost = 5.5f;
    // RIGHT: metres to the right of the route; OFF: degrees between your nose and the road; MOVED: metres since the last word.
    void told(float right, float off, float kph, float moved) {
        if (!std::isfinite(right) || !(moved >= 0.f)) return;
        if (kph < 15.f || std::fabs(off) > 12.f) return;
        way_ += moved;
        if (way_ < 6.f) return;
        way_ = 0.f;
        if (right < -0.9f || right > kMost + 1.5f) return;
        kept_[count_++ % kKept] = right;
        if (count_ < 6) return;
        float s[kKept];
        const int n = std::min(count_, kKept);
        std::copy(kept_, kept_ + n, s);
        std::nth_element(s, s + n / 2, s + n);
        goal_ = std::clamp(s[n / 2], 0.f, kMost);
    }
    float now(float seconds) {  // goes there slowly: a quarter of a metre a second
        const float step = 0.25f * std::clamp(seconds, 0.f, 0.25f);
        return at_ += std::clamp(goal_ - at_, -step, step);
    }
    float goal() const { return goal_; }
    int readings() const { return count_; }

private:
    static constexpr int kKept = 21;
    float kept_[kKept] = {}, way_ = 0.f, goal_ = kStart, at_ = kStart;
    int count_ = 0;
};

// How far to the right of the route P is, and which way the route goes there.
template <class V>
float rightOf(const Way<V>& way, float along, float x, float y, float* heading) {
    const Point p = way.point(along), back = way.point(std::max(0.f, along - 3.f)), fore = way.point(along + 3.f);
    const float tx = fore.x - back.x, ty = fore.y - back.y, len = std::sqrt(tx * tx + ty * ty);
    if (len < 0.01f) return *heading = 0.f, NAN;
    *heading = headingOf(tx, ty);
    return ((x - p.x) * ty - (y - p.y) * tx) / len;
}

}  // namespace vhroute
