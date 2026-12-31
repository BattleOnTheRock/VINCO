// A camera ride: points with a place, a view, a lens and the pace of the world, and the way between them. Pure arithmetic, no game
// (tests/filmtest.cpp). vh.play_camera plays one (features/viewing), vh.camera_path shows its way; the mod Film makes them.
//
// The way goes through every point without a kink: between two points a cubic curve, at each point one direction and one speed for both
// sides. No value goes beyond what the points themselves say: a lens stays inside its limits, and two equal points are a stop.
// Angles in radians as the game counts them, a lens in degrees, times in milliseconds outside and in seconds inside.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "../sdk/vinco/values.h"

namespace vinco::film {

constexpr std::size_t kPointsLeast = 2, kPointsMost = 20;
constexpr int kLegLeast = 100, kRideLeast = 1000, kRideMost = 60000;  // ms: from one point to the next, and the whole
constexpr float kPitchMost = 1.55f, kLensLeast = 10.f, kLensMost = 120.f, kPaceLeast = 0.1f, kPaceMost = 1.f;
constexpr double kTurn = 6.283185307179586;

struct Point {
    Vector3 at{};
    float pitch = 0.f, yaw = 0.f, lens = 50.f;
    float world = 1.f;  // pace of the world here: 0.25 is a quarter
    int ms = 2000;      // from here to the next point; the last one's does not count
};
struct Ride {
    std::vector<Point> points;
    bool soft = true;   // starts and ends gently
    bool even = false;  // one speed along the whole way; the times then only say how long it takes in all
    float hand = 0.f;   // 0 a tripod, 1 a restless hand
};
// What stands on the screen while a ride goes. asItIs: the menu does nothing about it (a preview; the displays may step back for the camera).
// nothing: no drawing of the menu, of a mod or of the game. displays: what the menu and the mods show about you and your car, but no message, no
// question, no guide, and not the game's own display. all: everything, as while you play.
enum class Shows : uint8_t { asItIs, nothing, displays, all };
struct Shot {           // the camera at one moment
    Vector3 at{};
    float pitch = 0.f, yaw = 0.f, lens = 50.f, world = 1.f;
};

// "" when it can be played, else why not. Nothing further than `reach` from `middle`.
inline std::string wrong(const Ride& ride, const Vector3& middle, float reach) {
    const auto& all = ride.points;
    if (all.size() < kPointsLeast) return "a ride needs two points";
    if (all.size() > kPointsMost) return "twenty points are the most";
    if (!std::isfinite(ride.hand)) return "a number is missing";
    for (const Point& p : all) for (const float f : {p.at.x, p.at.y, p.at.z, p.pitch, p.yaw, p.lens, p.world}) if (!std::isfinite(f)) return "a number is missing";
    long long whole = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Point& p = all[i];
        if (std::fabs(p.pitch) > kPitchMost + 0.001f || std::fabs(p.yaw) > 1000.f) return "a view that is none";
        if (p.lens < kLensLeast || p.lens > kLensMost) return "a lens has 10 to 120 degrees";
        if (p.world < kPaceLeast || p.world > kPaceMost) return "the world goes at 0.1 to 1";
        const double x = double(p.at.x) - middle.x, y = double(p.at.y) - middle.y, z = double(p.at.z) - middle.z;
        if (!(std::sqrt(x * x + y * y + z * z) <= reach)) return "too far away";
        if (i + 1 < all.size()) {
            if (p.ms < kLegLeast) return "two points are too close in time";
            whole += p.ms;
        }
    }
    if (whole < kRideLeast || whole > kRideMost) return "a ride takes 1 to 60 seconds";
    return {};
}

// How far one is after the share x of the time, when the first and the last share r of it are used to gain and to lose speed.
inline double eased(double x, double r) {
    x = std::clamp(x, 0.0, 1.0);
    if (r <= 0.0) return x;
    const double top = 1.0 / (1.0 - r);
    if (x < r) return top * x * x / (2.0 * r);
    if (x > 1.0 - r) return 1.0 - top * (1.0 - x) * (1.0 - x) / (2.0 * r);
    return top * (x - r / 2.0);
}

class Path {
public:
    // Only with a ride that wrong() has nothing against.
    void set(const Ride& ride) {
        soft_ = ride.soft, even_ = ride.even;
        const std::size_t n = ride.points.size();
        knot_.assign(n, {}), way_.clear();
        double t = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            const Point& p = ride.points[i];
            Knot& k = knot_[i];
            k.t = t;
            k.v = {p.at.x, p.at.y, p.at.z, p.pitch, p.yaw, p.lens, p.world};
            if (i) k.v[kYaw] = knot_[i - 1].v[kYaw] + std::remainder(double(p.yaw) - knot_[i - 1].v[kYaw], kTurn);  // the short way round
            t += p.ms / 1000.0;
        }
        whole_ = knot_[n - 1].t;
        if (even_) shareOut();
        slopes();
        if (even_) measure();
    }
    bool empty() const { return knot_.size() < 2; }
    double ms() const { return empty() ? 0.0 : whole_ * 1000.0; }
    Shot at(double ms) const {
        if (empty()) return {};
        const double t = std::clamp(ms / 1000.0, 0.0, whole_);
        return on(even_ ? paramOf(whole_ * eased(t / whole_, ramp())) : t);
    }
    double msOf(std::size_t point) const {  // when it is at this point, counted from 0
        if (empty()) return 0.0;
        const std::size_t i = std::min(point, knot_.size() - 1);
        if (!even_) return knot_[i].t * 1000.0;
        const double share = way_[i * kSteps].w / whole_;
        double low = 0.0, high = 1.0;
        for (int k = 0; k < 40; ++k) (eased((low + high) / 2, ramp()) < share ? low : high) = (low + high) / 2;
        return high * whole_ * 1000.0;
    }
    bool paced() const {  // the world does not go at its own pace all the way
        return std::any_of(knot_.begin(), knot_.end(), [](const Knot& k) { return k.v[kWorld] != 1.0; });
    }

    // Two points, one speed from the first moment to the last, a view that does not cross the south: what the game can go along by itself.
    bool straight() const {
        constexpr double kHalf = kTurn / 2 - 0.01;
        return knot_.size() == 2 && !soft_ && !paced() && std::fabs(knot_[0].v[kYaw]) < kHalf && std::fabs(knot_[1].v[kYaw]) < kHalf;
    }

    // Any other ride of a world at its own pace: in pieces, each one a line. The end of the piece that begins at `ms`, in ms; never a tiny one.
    double pieceEnd(double ms) const {
        const double end = (std::floor(ms / kPiece) + 1.0) * kPiece;
        return std::min(this->ms(), end - ms < kPiece / 4 ? end + kPiece : end);
    }
    // The game turns the short way or not, nobody knows. So it gets no piece that crosses the south.
    static bool acrossSouth(float from, float to) {
        return std::fabs(std::remainder(double(from), kTurn) - std::remainder(double(to), kTurn)) > kTurn / 2 - 0.01;
    }

private:
    static constexpr double kPiece = 250.0;  // ms; measured in the game with pieces of this length (2026-12-27): no leap, where the menu alone had 24
    enum { kPitch = 3, kYaw = 4, kLens = 5, kWorld = 6, kValues = 7 };
    static constexpr std::size_t kSteps = 64;  // looks along each leg for the even speed
    struct Knot {
        double t = 0.0;                       // when, in seconds
        std::array<double, kValues> v{}, m{};  // the values, and how fast they change here
    };
    struct Look { double p, w; };             // the curve's own time, and the time it shall be there
    static double length(double x, double y, double z) { return std::sqrt(x * x + y * y + z * z); }
    double chord(std::size_t i) const {
        const auto &a = knot_[i].v, &b = knot_[i + 1].v;
        return length(b[0] - a[0], b[1] - a[1], b[2] - a[2]);
    }
    double ramp() const { return soft_ ? std::min(0.25, 1.0 / whole_) : 0.0; }  // a second, or a quarter of the time

    // Even speed: legs that go somewhere share their time by their length. A stop keeps its own.
    void shareOut() {
        double metres = 0.0, seconds = 0.0;
        for (std::size_t i = 0; i + 1 < knot_.size(); ++i)
            if (chord(i) > kStop) metres += chord(i), seconds += knot_[i + 1].t - knot_[i].t;
        if (metres <= 0.0) return;
        std::vector<double> leg;
        for (std::size_t i = 0; i + 1 < knot_.size(); ++i) leg.push_back(chord(i) > kStop ? seconds * chord(i) / metres : knot_[i + 1].t - knot_[i].t);
        for (std::size_t i = 0; i < leg.size(); ++i) knot_[i + 1].t = knot_[i].t + leg[i];
        whole_ = knot_.back().t;
    }
    // One value alone: between two directions it stands, else no steeper than three times the flatter side. So it never goes too far.
    static double held(double m, double before, double after) {
        if (before * after <= 0.0) return 0.0;
        const double most = 3.0 * std::min(std::fabs(before), std::fabs(after));
        return std::clamp(before > 0.0 ? std::max(m, 0.0) : std::min(m, 0.0), -most, most);
    }
    void slopes() {
        const std::size_t n = knot_.size();
        std::vector<std::array<double, kValues>> s(n - 1);
        for (std::size_t i = 0; i + 1 < n; ++i)
            for (int c = 0; c < kValues; ++c) s[i][c] = (knot_[i + 1].v[c] - knot_[i].v[c]) / (knot_[i + 1].t - knot_[i].t);
        const auto place = [](std::array<double, kValues>& m, const auto& before, const auto& after) {  // the place as one: its direction stays
            const double is = length(m[0], m[1], m[2]), most = 3.0 * std::min(length(before[0], before[1], before[2]), length(after[0], after[1], after[2]));
            if (is > most) for (int c = 0; c < 3; ++c) m[c] *= most / is;
        };
        for (std::size_t i = 1; i + 1 < n; ++i) {
            const double h0 = knot_[i].t - knot_[i - 1].t, h1 = knot_[i + 1].t - knot_[i].t;
            for (int c = 0; c < kValues; ++c) {
                knot_[i].m[c] = (h1 * s[i - 1][c] + h0 * s[i][c]) / (h0 + h1);
                if (c > 2) knot_[i].m[c] = held(knot_[i].m[c], s[i - 1][c], s[i][c]);
            }
            place(knot_[i].m, s[i - 1], s[i]);
        }
        for (const bool last : {false, true}) {
            Knot& k = knot_[last ? n - 1 : 0];
            const auto& own = s[last ? n - 2 : 0];
            if (soft_ && !even_) {
                k.m = {};
                continue;
            }
            if (n == 2) {
                k.m = own;
                continue;
            }
            const auto& next = knot_[last ? n - 2 : 1].m;
            for (int c = 0; c < kValues; ++c) {
                k.m[c] = (3.0 * own[c] - next[c]) / 2.0;
                if (c > 2) k.m[c] = held(k.m[c], own[c], own[c]);
            }
            place(k.m, own, own);
        }
    }
    Shot on(double t) const {
        std::size_t i = 0;
        while (i + 2 < knot_.size() && t >= knot_[i + 1].t) ++i;
        const Knot &a = knot_[i], &b = knot_[i + 1];
        const double h = b.t - a.t, u = std::clamp((t - a.t) / h, 0.0, 1.0), uu = u * u, uuu = uu * u;
        std::array<float, kValues> v;
        for (int c = 0; c < kValues; ++c)
            v[c] = static_cast<float>((2 * uuu - 3 * uu + 1) * a.v[c] + (uuu - 2 * uu + u) * h * a.m[c] + (3 * uu - 2 * uuu) * b.v[c] + (uuu - uu) * h * b.m[c]);
        return {Vector3{v[0], v[1], v[2], 0.f}, v[kPitch], v[kYaw], v[kLens], v[kWorld]};
    }
    // Walks the curve once and writes down when it has to be where. A twentieth of the curve's own time stays in it, so that a view that
    // turns where the camera hardly moves does not whip round.
    void measure() {
        const std::size_t legs = knot_.size() - 1;
        double metres = 0.0, seconds = 0.0;
        std::vector<double> step;
        Shot was = on(0.0);
        for (std::size_t i = 0; i < legs; ++i) {
            const double h = knot_[i + 1].t - knot_[i].t;
            const bool goes = chord(i) > kStop;
            for (std::size_t k = 1; k <= kSteps; ++k) {
                const Shot now = on(knot_[i].t + h * k / kSteps);
                const double d = goes ? length(now.at.x - was.at.x, now.at.y - was.at.y, now.at.z - was.at.z) : 0.0;
                step.push_back(d), metres += d, was = now;
            }
            if (goes) seconds += h;
        }
        way_.push_back({0.0, 0.0});
        for (std::size_t i = 0; i < legs; ++i) {
            const double h = (knot_[i + 1].t - knot_[i].t) / kSteps;
            const bool goes = chord(i) > kStop && metres > 0.0;
            for (std::size_t k = 1; k <= kSteps; ++k)
                way_.push_back({knot_[i].t + h * k, way_.back().w + (goes ? 0.95 * step[i * kSteps + k - 1] * seconds / metres + 0.05 * h : h)});
        }
        for (Look& l : way_) l.w *= whole_ / way_.back().w;  // rounding only; the last one goes last
    }
    double paramOf(double w) const {
        const auto it = std::lower_bound(way_.begin(), way_.end(), w, [](const Look& l, double x) { return l.w < x; });
        if (it == way_.begin()) return 0.0;
        if (it == way_.end()) return whole_;
        const Look &a = *(it - 1), &b = *it;
        return b.w > a.w ? a.p + (b.p - a.p) * (w - a.w) / (b.w - a.w) : b.p;
    }

    static constexpr double kStop = 0.1;  // metres: less than that is a stop
    std::vector<Knot> knot_;
    std::vector<Look> way_;               // only for an even speed; kSteps of them for each leg, behind the first
    double whole_ = 0.0;                  // seconds
    bool soft_ = true, even_ = false;
};

// A camera held by hand: slow swaying and a little trembling, always the same for the same moment, so that a second take is like the
// first. A close lens shows every movement larger, so it moves less.
inline Shot shaken(Shot s, double ms, float strength) {
    const double t = ms / 1000.0, by = std::clamp(static_cast<double>(strength), 0.0, 1.0);
    if (by <= 0.0) return s;
    const auto sway = [t](double a, double b, double c, double from) {
        return 0.60 * std::sin(kTurn * a * t + from) + 0.30 * std::sin(kTurn * b * t + from * 2.3) + 0.10 * std::sin(kTurn * c * t + from * 4.1);
    };
    const double turn = 0.022 * by * std::clamp(s.lens / 50.0, 0.2, 1.5), step = 0.035 * by;
    s.pitch = std::clamp(static_cast<float>(s.pitch + turn * 0.8 * sway(0.31, 0.83, 2.30, 0.7)), -kPitchMost, kPitchMost);
    s.yaw = static_cast<float>(s.yaw + turn * sway(0.23, 0.71, 1.90, 2.1));
    s.at.x = static_cast<float>(s.at.x + step * sway(0.27, 0.61, 1.70, 3.3));
    s.at.y = static_cast<float>(s.at.y + step * sway(0.21, 0.67, 1.50, 4.7));
    s.at.z = static_cast<float>(s.at.z + step * 0.7 * sway(0.35, 0.90, 2.10, 5.9));
    return s;
}

// The black bars above and below that make a picture of `wish` (2.39 to 1) out of a screen of `screen`: the height of one, as a share of the
// screen. 0: the screen is as wide already.
inline float barHeight(float wish, float screen) {
    if (!(wish > 1.f && wish < 4.f) || !(screen > 0.5f)) return 0.f;
    return std::clamp((1.f - screen / wish) / 2.f, 0.f, 0.4f);
}

}  // namespace vinco::film
