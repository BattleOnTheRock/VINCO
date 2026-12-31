// Where the weapon workshop's live camera stands. Until 2026-12-28 it was placed by the hand and a guessed length: the pistol hung half out of the
// picture, and the body stood before nearly every gun. Now the measured box of the gun is laid into the free part of the screen, from a side where
// the body and what stands about leave it to be seen. Pure, tested in tests/gunviewtest.cpp. World: z up, metres; angles in degrees.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace gunview {
struct P { float x = 0.f, y = 0.f, z = 0.f; };
inline P operator+(P a, P b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline P operator-(P a, P b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline P operator*(P a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(P a, P b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(P a) { return std::sqrt(dot(a, a)); }

struct Box {  // the gun: its own middle and axes in the world, its two corners along them
    P at, x{1.f, 0.f, 0.f}, y{0.f, 1.f, 0.f}, z{0.f, 0.f, 1.f}, lo, hi;
    P point(float a, float b, float c) const {  // 0 to 1 along each side
        return at + x * (lo.x + (hi.x - lo.x) * a) + y * (lo.y + (hi.y - lo.y) * b) + z * (lo.z + (hi.z - lo.z) * c);
    }
    std::array<P, 8> corners() const {
        std::array<P, 8> all;
        for (int i = 0; i < 8; ++i) all[static_cast<size_t>(i)] = point(static_cast<float>(i & 1), static_cast<float>(i >> 1 & 1), static_cast<float>(i >> 2 & 1));
        return all;
    }
};
// The two corners the game names for a gun: usable, or is it no gun's size?
inline bool sane(P lo, P hi) {
    const P s = hi - lo;
    const auto fits = [](float v, float least, float most) { return std::isfinite(v) && v >= least && v <= most; };
    const float longest = std::max({s.x, s.y, s.z});
    return fits(s.x, 0.01f, 2.f) && fits(s.y, 0.01f, 2.f) && fits(s.z, 0.01f, 2.f) && longest >= 0.08f && length(lo) < 2.f && length(hi) < 2.f;
}

struct Room { float left, top, right, bottom; };  // the free part of the screen, 0 to 1
struct Lens { float fov = 40.f, aspect = 16.f / 9.f; };  // from top to bottom
struct Eye { P at, ahead; float dist = 0.f; };
struct Spot { float x = 0.f, y = 0.f; bool before = false; };  // on the screen; before: not behind the camera

constexpr float kDegree = 0.01745329252f, kFill = 0.9f, kNearest = 0.45f;  // share of the room the gun may take; never closer, metres

inline P towards(float yaw, float pitch) {  // from the gun to the camera
    const float a = yaw * kDegree, b = pitch * kDegree;
    return {-std::sin(a) * std::cos(b), std::cos(a) * std::cos(b), std::sin(b)};
}
struct Axes { P right, up; };
inline Axes axesOf(P ahead) {
    const float n = std::max(1e-4f, std::hypot(ahead.x, ahead.y));
    const P r{ahead.y / n, -ahead.x / n, 0.f};
    return {r, {r.y * ahead.z, -r.x * ahead.z, r.x * ahead.y - r.y * ahead.x}};
}
inline Spot onScreen(P p, const Eye& eye, const Lens& lens) {
    const Axes a = axesOf(eye.ahead);
    const P d = p - eye.at;
    const float far_ = dot(d, eye.ahead), t = std::tan(lens.fov * 0.5f * kDegree);
    if (far_ < 0.01f) return {};
    return {0.5f + dot(d, a.right) / (far_ * t * lens.aspect * 2.f), 0.5f - dot(d, a.up) / (far_ * t * 2.f), true};
}
inline Room around(const Box& box, const Eye& eye, const Lens& lens) {  // what the gun takes of the screen
    Room r{9.f, 9.f, -9.f, -9.f};
    for (const P& p : box.corners()) {
        const Spot s = onScreen(p, eye, lens);
        if (!s.before) return {-9.f, -9.f, 9.f, 9.f};
        r = {std::min(r.left, s.x), std::min(r.top, s.y), std::max(r.right, s.x), std::max(r.bottom, s.y)};
    }
    return r;
}
// The camera that shows the whole gun in the middle of ROOM. ZOOM 1: it just fits; more than that is the player's own wish.
inline Eye place(const Box& box, float yaw, float pitch, const Lens& lens, const Room& room, float zoom = 1.f) {
    const P back = towards(yaw, pitch), middle = box.point(0.5f, 0.5f, 0.5f);
    Eye eye{{}, back * -1.f, 1.f};
    const Axes a = axesOf(eye.ahead);
    const float t = std::tan(lens.fov * 0.5f * kDegree) * 2.f, wide = (room.right - room.left) * kFill * zoom, high = (room.bottom - room.top) * kFill * zoom;
    float aside = 0.f, up = 0.f, deep = 0.f;
    for (const P& p : box.corners()) deep = std::max(deep, std::fabs(dot(p - middle, eye.ahead)));
    const float least = std::max(kNearest / std::max(1.f, zoom), deep + 0.12f);
    eye.dist = std::max(1.f, least);
    for (int i = 0; i < 24; ++i) {
        eye.at = middle + back * eye.dist + a.right * aside + a.up * up;
        const Room is = around(box, eye, lens);
        aside += ((is.left + is.right) * 0.5f - (room.left + room.right) * 0.5f) * t * lens.aspect * eye.dist;
        up -= ((is.top + is.bottom) * 0.5f - (room.top + room.bottom) * 0.5f) * t * eye.dist;
        eye.dist = std::max(least, eye.dist * std::max((is.right - is.left) / wide, (is.bottom - is.top) / high));
    }
    eye.at = middle + back * eye.dist + a.right * aside + a.up * up;
    return eye;
}

struct Limb { P from, to; float thick = 0.1f; };  // a part of the body
inline float apart(P a, P b, P c, P d) {  // the nearest two lines a-b and c-d come to each other
    const P u = b - a, v = d - c, w = a - c;
    const float uu = std::max(dot(u, u), 1e-9f), vv = std::max(dot(v, v), 1e-9f), uv = dot(u, v), uw = dot(u, w), vw = dot(v, w), det = uu * vv - uv * uv;
    float s = det > 1e-9f ? std::clamp((uv * vw - vv * uw) / det, 0.f, 1.f) : 0.f;
    const float k = std::clamp((uv * s + vw) / vv, 0.f, 1.f);
    s = std::clamp((uv * k - uw) / uu, 0.f, 1.f);
    return length((a + u * s) - (c + v * k));
}
// Which share of the gun the body hides from the camera. The first centimetres from the gun do not count: a hand is always on it.
inline float hidden(const Box& box, const Eye& eye, const std::vector<Limb>& body) {
    int all = 0, no = 0;
    for (const float a : {0.05f, 0.275f, 0.5f, 0.725f, 0.95f})
        for (const float c : {0.35f, 0.8f}) {
            const P p = box.point(a, 0.5f, c), way = eye.at - p;
            const P from = p + way * std::min(0.9f, 0.05f / std::max(length(way), 0.01f));
            ++all, no += std::any_of(body.begin(), body.end(), [&](const Limb& l) { return apart(from, eye.at, l.from, l.to) < l.thick; });
        }
    return static_cast<float>(no) / static_cast<float>(all);
}

struct Aside { float turn = 0.f, rise = 0.f, hidden = 0.f; bool free = false; };  // degrees off the wish
// The way round the body nearest to the wish. OPEN(eye) says whether the world leaves the view free; it is asked as seldom as possible, the best way
// first. KEPT, the way of the last look, has a small start, so that the camera does not go to and fro.
template <class Open> Aside wayRound(const Box& box, float yaw, float pitch, const Lens& lens, const Room& room, const std::vector<Limb>& body, const Aside* kept, Open open) {
    struct Way { Aside a; Eye eye; float cost; };
    std::vector<Way> ways;
    for (const float rise : {0.f, 12.f, 24.f, 36.f, -12.f})
        for (const float turn : {0.f, 15.f, -15.f, 30.f, -30.f, 45.f, -45.f, 60.f, -60.f, 75.f, -75.f}) {
            Way w{{turn, rise, 0.f, false}, place(box, yaw + turn, pitch + rise, lens, room), 0.f};
            w.a.hidden = hidden(box, w.eye, body);
            w.cost = w.a.hidden * 4.f + (std::fabs(turn) + std::fabs(rise)) * 0.006f - (kept && kept->turn == turn && kept->rise == rise ? 0.25f : 0.f);
            ways.push_back(w);
        }
    std::stable_sort(ways.begin(), ways.end(), [](const Way& a, const Way& b) { return a.cost < b.cost; });
    for (Way& w : ways) if (open(w.eye)) return w.a.free = true, w.a;
    return ways.front().a;
}
}  // namespace gunview
