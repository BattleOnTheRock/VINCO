// Which calls of the game could carry our tick where PLAYER_PED_ID belongs to another program: counted, nothing else (docs of the plan: stage 5).
// A tick needs one and the same script thread of the game in every frame, so the frames are counted for each thread. Only with the file
// VINCO_TickWays.txt beside the menu; ticks.cpp then writes a line for each way every ten seconds, from the first call on: also while the
// game loads, on its title screen, in a mission and in the pause menu, where the frame counter may stand and only the time counts.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>

namespace vinco {

class WayCount {
public:
    static constexpr int kMost = 64;
    struct Sum {
        uint32_t calls = 0;
        int frames = 0;        // different frames it came in
        uint64_t silent = 0;   // the longest time without a call, ms
        int threads = 0, best = 0, bestFrames = 0;  // how many script threads called; the one that came in the most frames
        bool full = false;     // more threads than are counted
    };
    void came(int32_t frame, int thread, uint64_t now) {  // any thread
        const Lock lock(busy_);
        if (!since_) since_ = now, last_ = now;
        ++sum_.calls, sum_.silent = std::max(sum_.silent, now > last_ ? now - last_ : 0), last_ = std::max(last_, now);
        if (!any_ || frame != frame_) ++sum_.frames, frame_ = frame, any_ = true;
        if (thread <= 0) return;
        int i = 0;
        while (i < sum_.threads && tallies_[i].thread != thread) ++i;
        if (i == sum_.threads) {
            if (i == kMost) return void(sum_.full = true);
            tallies_[i] = {thread, 1, frame}, ++sum_.threads;
        } else if (tallies_[i].last != frame) ++tallies_[i].frames, tallies_[i].last = frame;
    }
    Sum take(uint64_t now) {  // what there was since the last time, and from the beginning again
        const Lock lock(busy_);
        Sum out = sum_;
        if (since_) out.silent = std::max(out.silent, now > last_ ? now - last_ : 0);
        for (int i = 0; i < out.threads; ++i)
            if (tallies_[i].frames > out.bestFrames) out.best = tallies_[i].thread, out.bestFrames = tallies_[i].frames;
        sum_ = {}, any_ = false, since_ = last_ = now;
        return out;
    }

private:
    struct Lock {  // held for a few lines
        explicit Lock(std::atomic_flag& f) : flag(f) { while (flag.test_and_set(std::memory_order_acquire)) {} }
        ~Lock() { flag.clear(std::memory_order_release); }
        Lock(const Lock&) = delete;
        Lock& operator=(const Lock&) = delete;
        std::atomic_flag& flag;
    };
    struct Tally { int thread, frames; int32_t last; };
    std::atomic_flag busy_ = ATOMIC_FLAG_INIT;
    Sum sum_;
    Tally tallies_[kMost] = {};
    bool any_ = false;
    int32_t frame_ = 0;
    uint64_t since_ = 0, last_ = 0;
};

}  // namespace vinco
