// The horn: what "short", "twice" and "long" are, and when it has to stop. No game: tests/horntest.cpp tries it; horn.inc asks the game.
// The game is always told how long it sounds and counts that down by itself, so a horn ends also when nobody comes back here.
#pragma once
#include <cstddef>
#include <cstdint>

namespace vinco::horn {

enum class Way : int { shortly, twice, longer };
struct Blast { uint32_t at, ms; };  // since the press; how long the game is told
struct Blasts { const Blast* first; std::size_t count; };
inline constexpr Blast kShort[] = {{0, 200}}, kTwice[] = {{0, 180}, {430, 180}}, kLong[] = {{0, 1600}};
constexpr Blasts blastsOf(Way way) {
    return way == Way::twice ? Blasts{kTwice, 2} : way == Way::longer ? Blasts{kLong, 1} : Blasts{kShort, 1};
}
constexpr uint32_t kTooLate = 600;  // ms: a second blast that comes later than this (the game stood) is left out

class Horn {
public:
    enum class Do { nothing, sound, stop };
    struct Order { Do what = Do::nothing; uint32_t ms = 0; };

    void begin(Way way, uint64_t now) { blasts_ = blastsOf(way), next_ = 0, began_ = now, until_ = 0, on_ = true; }
    bool on() const { return on_; }
    // ok: the car is there, the world runs, and whoever asked for it still wants it. In every tick while on().
    Order step(uint64_t now, bool ok) {
        if (!on_) return {};
        if (!ok) return on_ = false, now < until_ ? Order{Do::stop} : Order{};
        while (next_ < blasts_.count && now >= began_ + blasts_.first[next_].at) {
            const Blast& b = blasts_.first[next_++];
            if (now - began_ - b.at > kTooLate) continue;
            until_ = now + b.ms;
            return {Do::sound, b.ms};
        }
        if (next_ == blasts_.count && now >= until_) on_ = false;
        return {};
    }

private:
    Blasts blasts_{kShort, 0};
    std::size_t next_ = 0;
    uint64_t began_ = 0, until_ = 0;
    bool on_ = false;
};

}  // namespace vinco::horn
