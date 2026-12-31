// Where the camera of the studios stands, as pure numbers: a view that shows a part of the body, and the way it glides there.
// No game, no Windows. Tested by tests/studioviewtest.cpp.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>

namespace studioview {

// The game takes over: a loading screen, or your death. A studio that stays open then puts its camera and the lists of the save before over
// what comes (the hospital, the next save), so it closes. A death counts once it was seen for kDeadFor: one look at a body that is being
// exchanged is none. A scene of the game is not in here: what the game reports while one runs is not measured yet.
class TakenOver {
public:
    static constexpr unsigned long long kDeadFor = 500;  // ms
    bool look(bool loadingScreen, bool dead, unsigned long long now) {
        if (!dead) deadSince_ = 0, isDead_ = false;
        else if (!isDead_) deadSince_ = now, isDead_ = true;
        return loadingScreen || (isDead_ && now - deadSince_ >= kDeadFor);
    }

private:
    unsigned long long deadSince_ = 0;
    bool isDead_ = false;
};

// Metres in front of the character; height of the camera and of the point it looks at above the character's middle; lens in degrees.
struct View { float dist, up, look, fov; };
struct Shot { float dist, up, look, fov, turn; };  // turn: degrees round the character, 0 in front, 180 behind

// One lens for every view: the picture keeps its perspective while the camera glides, only distance and height move.
constexpr float kLens = 34.f;
constexpr float kNearest = 1.2f;              // closer than this the camera would stand in the character's hands
constexpr float kRise = 1.f / 20.f;           // the camera stands this share of the distance above the point it looks at ...
constexpr float kRiseFeet = 1.f / 5.f;        // ... and for the feet this much, so that the shoes are seen from above

// Shows `height` metres of the character around `middle`, the height above the character's own middle. The middle of a body is about 1 m
// above its soles: knees -0.5, hips 0, shoulders 0.45, chin 0.55, top of the head 0.8 (measured in the game, 2026-12-22).
inline View viewOf(float middle, float height, float lens = kLens, float rise = kRise) {
    const float dist = (std::max)(kNearest, height / (2.f * std::tan(lens * 0.5f * 0.01745329252f)));
    return {dist, middle + dist * rise, middle, lens};
}
inline Shot shotOf(float middle, float height, float turn = 0.f) {
    const View v = viewOf(middle, height);
    return {v.dist, v.up, v.look, v.fov, turn};
}

// One value on its way to `to`: after a quarter of a second 95 % are done, whatever the frame rate, and it never passes the goal.
inline float glide(float now, float to, float seconds) {
    if (!(seconds > 0.f)) return now;
    if (!std::isfinite(now)) return to;
    return now + (to - now) * (1.f - std::exp(-12.f * seconds));
}
inline void glide(View& now, const View& to, float seconds) {
    now = {glide(now.dist, to.dist, seconds), glide(now.up, to.up, seconds), glide(now.look, to.look, seconds), glide(now.fov, to.fov, seconds)};
}
inline void glide(Shot& now, const Shot& to, float seconds) {
    now = {glide(now.dist, to.dist, seconds), glide(now.up, to.up, seconds), glide(now.look, to.look, seconds), glide(now.fov, to.fov, seconds),
           glide(now.turn, to.turn, seconds)};
}

// The seconds from one tick to the next, for everything that glides or turns. By the fine clock: GetTickCount64 goes on in steps of 16 ms,
// which is several ticks at a high frame rate. After a pause (closed, loading) 0.1 s, so that nothing jumps.
class Steps {
public:
    using Clock = std::chrono::steady_clock;
    float next(Clock::time_point now = Clock::now()) {
        const float seconds = begun_ ? std::chrono::duration<float>(now - last_).count() : 0.016f;
        begun_ = true, last_ = now;
        return (std::clamp)(seconds, 0.f, 0.1f);
    }

private:
    Clock::time_point last_{};
    bool begun_ = false;
};

}  // namespace studioview
