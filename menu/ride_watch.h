// Release test: how a cab drives, from what is seen of it once a second: how far it came, where it stood, whether it turned over, left
// the road or was put somewhere else. No Windows, no game in here. Tested by tests/cityprobetest.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace vhride {
struct Look {
    float t = 0;              // seconds since the order
    float x = 0, y = 0, z = 0;
    float speed = 0;          // metres a second
    float upright = 1;        // 1 on its wheels, 0 on its side, -1 on its roof
    float you = 0;            // metres to you
    float road = 0;           // metres to the nearest point of a road
    bool onRoad = true;       // the game says so
};
struct Way {
    int looks = 0, jumps = 0, off = 0;   // off: looks beside the road
    float seconds = 0, metres = 0;       // driven, without the jumps
    float jumped = 0, jumpAt = 0;        // the longest jump, and when
    float stood = 0;                     // the longest time in one place
    float rolled = 0;                    // seconds not on its wheels
    float fastest = 0, nearest = 1e9f, sank = 0;  // sank: the most it went down from one look to the next
};
class Watch {
public:
    void add(const Look& l) {
        way_.fastest = std::max(way_.fastest, l.speed), way_.nearest = std::min(way_.nearest, l.you);
        if (way_.looks++) {
            const float dt = std::max(0.f, l.t - last_.t), d = std::hypot(l.x - last_.x, l.y - last_.y);
            const bool jump = d > std::max(l.speed, last_.speed) * dt * 1.6f + 12.f;
            way_.seconds += dt;
            if (jump) {
                ++way_.jumps;
                if (d > way_.jumped) way_.jumped = d, way_.jumpAt = l.t;
            } else way_.metres += d, way_.sank = std::max(way_.sank, last_.z - l.z);
            if (l.upright < 0.5f) way_.rolled += dt;
            if (std::hypot(l.x - stayX_, l.y - stayY_) > 3.f) stayX_ = l.x, stayY_ = l.y, stayAt_ = l.t;
            way_.stood = std::max(way_.stood, l.t - stayAt_);
        } else stayX_ = l.x, stayY_ = l.y, stayAt_ = l.t;
        way_.off += !l.onRoad && l.road > 10.f;
        last_ = l;
    }
    const Way& way() const { return way_; }
    const Look& last() const { return last_; }

private:
    Way way_;
    Look last_;
    float stayX_ = 0, stayY_ = 0, stayAt_ = 0;
};
inline std::string words(const Way& w) {
    char b[320];
    std::snprintf(b, sizeof(b), "%.0f m in %.0f s, at most %.0f m/s, longest stand %.0f s, %d of %d looks beside the road, %.0f s not on its wheels", w.metres, w.seconds, w.fastest, w.stood, w.off, w.looks, w.rolled);
    std::string s = b;
    if (w.jumps) std::snprintf(b, sizeof(b), ", put somewhere else %d times (%.0f m at %.0f s)", w.jumps, w.jumped, w.jumpAt), s += b;
    return s;
}
// What was not clean, "" when all was well. jumps: how many belong to it (a skip is up to two).
inline std::string faults(const Way& w, int jumps) {
    std::string s;
    const auto say = [&s](const char* what) { s += (s.empty() ? "" : ", ") + std::string(what); };
    if (!w.looks) return "nothing was seen of it";
    if (w.jumps > jumps) say("it was put further on by the mod");
    if (w.rolled > 1.5f) say("it turned over");
    if (w.stood > 95.f) say("it stood too long");  // a red light took more than 30 s in the game; Rides itself gives up after 90
    if (w.looks >= 8 && w.off * 4 > w.looks) say("it drove beside the road");
    if (w.sank > 15.f) say("it fell");
    return s;
}
}  // namespace vhride
