// Signs that hang over a place of the world (vh.draw_over): where they are on the screen between two ticks of the scripts.
//
// Measured in a film of 2026-12-29 (4K, 60 pictures a second, frame generation on, 20 ticks a second): what a script draws where the game
// says a place is moved in steps of 50 ms, and it was 80 ms AHEAD of the picture behind it, because the game shows a picture some time after
// it has worked out its camera. While the camera turned a sign was up to 200 pixels beside its shop. So the camera of the last ticks is kept
// with its time, and a sign is drawn sixty times a second as the camera stood a little more than one and a half ticks ago, between two of them.
// Tested by tests/worldsignstest.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <deque>

namespace vhsigns {

struct Eye { float x = 0, y = 0, z = 0, pitch = 0, yaw = 0, fov = 50; };  // radians, the field of view in degrees
struct Lens { float across = 0.5f * 9.f / 16.f, down = 0.5f; };            // parts of the screen for a unit of tan(fov / 2)

inline float turn(float from, float to) {  // the short way round
    float d = std::fmod(to - from, 6.2831853f);
    if (d > 3.14159265f) d -= 6.2831853f;
    if (d < -3.14159265f) d += 6.2831853f;
    return d;
}

// Where a place is, 0 to 1 from the top left. False: behind the camera, or nearly beside it.
inline bool project(const Eye& e, const Lens& lens, float x, float y, float z, float& across, float& down) {
    const float dx = x - e.x, dy = y - e.y, dz = z - e.z;
    const float sp = std::sin(e.pitch), cp = std::cos(e.pitch), sy = std::sin(e.yaw), cy = std::cos(e.yaw);
    const float ahead = -dx * sy * cp + dy * cy * cp + dz * sp;
    const float t = std::tan(e.fov * 0.5f * 0.0174533f);
    if (!(ahead > 0.5f) || !(t > 0.01f)) return false;
    across = 0.5f + lens.across * (dx * cy + dy * sy) / (ahead * t);
    down = 0.5f - lens.down * (dx * sy * sp - dy * cy * sp + dz * cp) / (ahead * t);
    return true;
}

class EyeTrack {
public:
    static constexpr double kGap = 0.25;                    // seconds: after a longer pause it begins anew
    static constexpr float kJump = 6.f, kSwing = 1.2f;       // metres, radians: a cut, no movement
    static constexpr double kBehind = 1.6;                  // ticks

    void add(double at, const Eye& e) {
        if (!kept_.empty()) {
            const Reading& last = kept_.back();
            const float dx = e.x - last.eye.x, dy = e.y - last.eye.y, dz = e.z - last.eye.z;
            const double gap = at - last.at;
            if (gap <= 0 || gap > kGap || dx * dx + dy * dy + dz * dz > kJump * kJump || std::fabs(turn(last.eye.yaw, e.yaw)) > kSwing ||
                std::fabs(e.pitch - last.eye.pitch) > kSwing) kept_.clear();
            else tick_ += (std::clamp(gap, 0.004, 0.1) - tick_) * 0.1;
        }
        kept_.push_back({at, e});
        if (kept_.size() > 32) kept_.pop_front();
    }
    void clear() { kept_.clear(); }
    double tick() const { return tick_; }
    double behind() const { return std::clamp(tick_ * kBehind, 0.012, 0.11); }
    bool at(double when, Eye& out) const {
        if (kept_.empty()) return false;
        size_t i = 0;
        while (i < kept_.size() && kept_[i].at <= when) ++i;
        if (i == 0 || i == kept_.size()) return out = (i ? kept_.back() : kept_.front()).eye, true;
        const Reading &a = kept_[i - 1], &b = kept_[i];
        const float s = static_cast<float>((when - a.at) / (b.at - a.at));
        const auto mix = [s](float from, float to) { return from + (to - from) * s; };
        out = {mix(a.eye.x, b.eye.x), mix(a.eye.y, b.eye.y), mix(a.eye.z, b.eye.z), mix(a.eye.pitch, b.eye.pitch),
               a.eye.yaw + turn(a.eye.yaw, b.eye.yaw) * s, mix(a.eye.fov, b.eye.fov)};
        return true;
    }

private:
    struct Reading { double at; Eye eye; };
    std::deque<Reading> kept_;  // oldest first
    double tick_ = 1.0 / 30;
};

}  // namespace vhsigns
