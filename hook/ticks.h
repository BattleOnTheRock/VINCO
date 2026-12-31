// VINCO: the tick. Which call of the game's own scripts carries our work, and in which order that work is done.
// `ours` and tickThread() stand in inner.h.
#pragma once
#include <atomic>
#include <cstdint>

#include "inner.h"

namespace vinco {

// Chooses the calls that carry a tick: once per frame of the game, always on the same script thread of the game, because marks on people and
// vehicles can only be taken back by the script thread that made them. When the game's frame counter stands still (pause menu), by the clock.
// Asked very often, from many threads at once. The two functions give the id of the game's script thread the caller runs on (0 or less: none)
// and the time in ms.
class Gate {
public:
    static constexpr uint64_t kShortest = 33;       // ms between two ticks in one frame
    static constexpr uint64_t kStanding = 200;      // ms without a new frame: that is no long frame any more, the counter stands
    static constexpr uint64_t kTakeOver = 1000;     // ms without a tick while it stands: any script thread may carry on
    static constexpr int64_t kSilent = 30;          // frames without the chosen thread: the others are counted
    static constexpr int64_t kWindow = 60;          // frames from the first count to the choice: 90 without the chosen thread
    static constexpr int64_t kEmpty = 10;           // so many frames without a call of anybody count at most: the rest of such a gap (loading) says
                                                    // nothing about who is there, and the first caller after it may be one that calls rarely
    static constexpr int64_t kJump = 10000;         // the counter was set, it did not run
    static constexpr int kMostThreads = 64;

    using ThreadFn = int (*)();
    using TimeFn = uint64_t (*)();
    constexpr Gate(ThreadFn thread, TimeFn time) : thread_(thread), time_(time) {}

    bool ask(int32_t frame);  // true: the caller runs one tick now and says done() after it. Until then nobody else gets a true
    void done() { ticking_.store(false, std::memory_order_release); }
    int chosen() const { return chosen_.load(std::memory_order_relaxed); }
    uint64_t lastTick() const { return tickedAt_.load(std::memory_order_relaxed); }  // 0: none yet

private:
    struct Tally {
        int thread, frames;
        int32_t last;  // the frame it was counted in last
    };

    void seen(int32_t frame, uint64_t now);
    bool standing(int32_t frame, uint64_t now, int thread);
    bool count(int32_t frame, uint64_t now, int thread);
    bool begin(int32_t frame, uint64_t now, int thread);

    const ThreadFn thread_;
    const TimeFn time_;
    // Read by every call without a lock. Written by the thread that ticks, seen_ and changedAt_ by the first call in a new frame.
    std::atomic<int64_t> ticked_{INT64_MIN};  // the frame of the last tick
    std::atomic<uint64_t> tickedAt_{0};
    std::atomic<int64_t> seen_{INT64_MIN};    // the newest frame anybody called in
    std::atomic<uint64_t> changedAt_{0};      // when it was new
    std::atomic<int> chosen_{0};
    std::atomic<int64_t> chosenIn_{0};        // the frame the chosen thread was seen in last
    std::atomic<bool> ticking_{false};
    std::atomic<bool> borrowed_{false};       // another thread carried on while the counter stood. It may be one that calls rarely and is never
                                              // silent long enough to lose its place: once the counter runs, all are counted, it as well
    // The tallies. Their lock is only tried: a call that does not get it is not counted.
    std::atomic<bool> counting_{false};
    int threads_ = 0;
    bool recount_ = false;                    // the count for borrowed_ has begun
    int64_t window_ = 0, countedIn_ = 0;      // the frames of the window so far; the frame somebody was counted in last
    int64_t silentSince_ = 0;                 // chosenIn_ when the window began: another value now means that the chosen thread was here meanwhile
    Tally tallies_[kMostThreads] = {};
};

// Start thread, after startNatives(): the detour of PLAYER_PED_ID, prepared and wished for the next commit. False: without it nothing of ours
// can run, the log says why.
bool prepareTicks();
bool tickTaken();  // after prepareTicks said no: another program sits on the function our tick needs
void prepareHeldWays();  // the same for the calls that only draw what is held; one that is refused is only missing
bool ticksOn();    // after the commit
void openTicks();  // start thread, the last step: from now on a call of the game may carry a tick. None does before, so no plugin has a turn while
                   // the others are still being started. startPlugins() waits only a few seconds for each to be loaded and started, so none can keep the ticks away

enum class Way { kPlayerPed, kGameTimer };
void mayTick(Way way);  // from both detours, in every call of a game script that wants an answer: runs a tick when the gate says so
uint64_t sinceLastTick();  // ms, 0 before the first one
int32_t frameNow();        // the number of the game's frame, on a script thread of the game

// The game's frame counter without a native call: the number that the handler of GET_FRAME_COUNT gives back through one small function.
// Null: that code looks different here, so the native has to be asked.
const int32_t* frameCounterOf(NativeHandler getFrameCount);

}  // namespace vinco
