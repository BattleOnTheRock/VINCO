// Places, directions and frames of the 3D module. Unit: metre. Vehicles: x to the right, y forward, z up.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>

namespace studio {

struct Vec3 { float x = 0, y = 0, z = 0; };

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator-(Vec3 a) { return {-a.x, -a.y, -a.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 unit(Vec3 a) { const float l = length(a); return l > 0 ? a * (1 / l) : Vec3{}; }  // no direction stays none
inline Vec3 lesser(Vec3 a, Vec3 b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }  // axis by axis
inline Vec3 greater(Vec3 a, Vec3 b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }
inline bool isFinite(Vec3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

// out = turn * in + at, turn row by row.
struct Frame { float turn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; Vec3 at; };

inline Vec3 turned(const Frame& f, Vec3 v) {
    const float* t = f.turn;
    return {t[0] * v.x + t[1] * v.y + t[2] * v.z, t[3] * v.x + t[4] * v.y + t[5] * v.z, t[6] * v.x + t[7] * v.y + t[8] * v.z};
}
inline Vec3 apply(const Frame& f, Vec3 p) { return turned(f, p) + f.at; }

// First `inner`, then `outer`.
inline Frame chain(const Frame& outer, const Frame& inner) {
    Frame out;
    for (int c = 0; c < 3; ++c) {
        const Vec3 column = turned(outer, {inner.turn[c], inner.turn[3 + c], inner.turn[6 + c]});
        out.turn[c] = column.x, out.turn[3 + c] = column.y, out.turn[6 + c] = column.z;
    }
    out.at = apply(outer, inner.at);
    return out;
}

// The way back. Only for frames that turn without scaling (bones).
inline Frame back(const Frame& f) {
    Frame out;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) out.turn[3 * r + c] = f.turn[3 * c + r];
    out.at = -turned(out, f.at);
    return out;
}

// A normal goes through the inverse transposed of the turn. This is that matrix but for a factor, so it also stands a scale of zero; bring the result to length 1.
inline Vec3 turnedNormal(const Frame& f, Vec3 n) {
    const Vec3 a{f.turn[0], f.turn[1], f.turn[2]}, b{f.turn[3], f.turn[4], f.turn[5]}, c{f.turn[6], f.turn[7], f.turn[8]};
    return {dot(cross(b, c), n), dot(cross(c, a), n), dot(cross(a, b), n)};
}

// Asked again and again by everything that takes long, at least every few milliseconds. True: give up now. Any thread may ask.
using Stop = std::function<bool()>;

// Asks a Stop until it says yes and stays at that. A Stop can change its mind (another model is wanted, then this one again), but what was cut off in between is not whole.
class Cut {
public:
    explicit Cut(const Stop& stop) : stop_(stop) {}
    bool operator()() {
        if (!cut_ && stop_ && stop_()) cut_ = true;
        return cut_;
    }

private:
    const Stop& stop_;
    std::atomic<bool> cut_{false};
};

}  // namespace studio
