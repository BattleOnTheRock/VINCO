// Longer sunsets: when the game's clock goes slower, how much, and when it gets its own pace back. No game: tests/sunsettest.cpp tries it.
// The clock itself is never set. What is changed is one number, the real ms that a minute of the game takes. It is read before it is changed,
// and given back exactly. If it is another one than ours in the middle of it, somebody else has set it: then it is his, and nothing is given back.
#pragma once
#include <cmath>

namespace vinco::sunset {

constexpr int kFactors[] = {1, 2, 3, 5};  // as the row lists them, the first one is Off
constexpr int kDay = 24 * 60;
struct Span { int from, to; };  // minutes round the hour of the game
constexpr Span kDusk{-60, 40}, kDawn{-40, 60};
constexpr float kUsualDusk = 19.5f, kUsualDawn = 6.5f;  // when the game does not say, or says something that cannot be
constexpr int kSlowest = 600000;                        // ms for a minute: beyond it nothing sensible was read

inline float duskHour(float said) { return std::isfinite(said) && said >= 15.f && said <= 23.5f ? said : kUsualDusk; }
inline float dawnHour(float said) { return std::isfinite(said) && said >= 3.f && said <= 10.f ? said : kUsualDawn; }
inline bool within(int minute, float hour, Span s) {  // also across midnight
    const int away = ((minute - static_cast<int>(hour * 60.f)) % kDay + kDay + kDay / 2) % kDay - kDay / 2;
    return away >= s.from && away < s.to;
}

struct Now {
    bool may = false;      // you play, no mission, the clock runs by itself
    int factor = 1;        // 1: the row is off
    bool dawnToo = false;
    int minute = 0;        // of the day
    float dusk = 0, dawn = 0;  // the hours the game says
    int pace = 0;          // ms for a minute of the game, as read just now
};

class Sunset {
public:
    int step(const Now& n) {  // the pace to be set now, 0: leave it as it is
        const bool in = within(n.minute, duskHour(n.dusk), kDusk) || (n.dawnToo && within(n.minute, dawnHour(n.dawn), kDawn));
        if (before_) {
            if (n.pace != ours_) return before_ = 0, aside_ = true, 0;
            if (n.may && in && n.factor == factor_) return 0;
            const int back = before_;
            before_ = 0;
            return back;
        }
        if (!in || n.factor <= 1) aside_ = false;
        if (!in || aside_ || !n.may || n.factor <= 1 || n.pace <= 0 || n.pace > kSlowest) return 0;
        before_ = n.pace, factor_ = n.factor, ours_ = n.pace * n.factor;
        return ours_;
    }
    int before() const { return before_; }  // what it was, 0: nothing is held
    int ours() const { return ours_; }
    bool aside() const { return aside_; }   // somebody else sets the pace: not again before this sunset is over
    void forget() { before_ = 0; }

private:
    int before_ = 0, ours_ = 0, factor_ = 1;
    bool aside_ = false;
};

}  // namespace vinco::sunset
