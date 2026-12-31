#pragma once
// When a picture of the game belongs into the film. With frame generation (DLSS-G and its like) the pictures reach the screen in small heaps: two or three
// within a few ms, then nothing until the game has drawn the next one. Each of them shows its own, even step of the movement, so they are laid out evenly
// again. Before 2026-12-28 the older one of a heap was thrown away: a game with 70 pictures a second had 33 in the film.
#include <algorithm>
#include <cstdint>
#include <deque>

namespace rec {
class Pace {  // times in 100 ns
public:
    static constexpr int64_t kMs = 10'000, kAway = 90 * kMs, kGap = 250 * kMs;
    // WHEN: the screen's word. The answer never goes back and stays within 90 ms of it.
    int64_t add(int64_t when) {
        if (seen_.empty() || when - seen_.back() > kGap || when < seen_.back()) {
            seen_.clear(), seen_.push_back(when);
            return at_ = when;
        }
        seen_.push_back(when);
        if (seen_.size() > 25) seen_.pop_front();
        const double gap = static_cast<double>(when - seen_.front()) / static_cast<double>(seen_.size() - 1);
        double to = static_cast<double>(at_) + gap;
        to += (static_cast<double>(when) - to) * 0.06;
        return at_ = std::max(at_ + 1, std::clamp(static_cast<int64_t>(to), when - kAway, when + kAway));
    }
    void clear() { seen_.clear(); }

private:
    std::deque<int64_t> seen_;
    int64_t at_ = 0;
};
}  // namespace rec
