// The clock of the game's scripts: GET_GAME_TIMER as they see it. The time limit of a mission compares a start time with this clock, so a
// frozen clock stops it. When it is released it goes on from where it stood and never jumps, so no time limit catches up what was frozen.
// Plugins always get the real time: their calls go to the original.
#include "clock.h"

#include <atomic>
#include <cstdint>

#include "natives.h"
#include "ticks.h"

namespace vinco::clock {
namespace {
// False: this way is asked only when there was no tick for a second, as before 1.0. To compare both in the log of a run.
constexpr bool kAlways = true;
constexpr int kMostLines = 40;

// Many threads read the clock at once, so what it does is one number: the state in the upper half, a time in ms in the lower one. Freezing and
// releasing take effect in the next call of the native, because only that one knows the real time.
enum State : uint32_t {
    kRuns,      // shows the real time less the number
    kToFreeze,  // the same, but stands from the next call on
    kStands,    // shows the number
    kToRun      // the same, but runs on from there from the next call on
};
constexpr uint64_t pack(State state, int32_t number) { return static_cast<uint64_t>(state) << 32 | static_cast<uint32_t>(number); }
constexpr State stateOf(uint64_t packed) { return static_cast<State>(packed >> 32); }
constexpr int32_t numberOf(uint64_t packed) { return static_cast<int32_t>(static_cast<uint32_t>(packed)); }
constexpr int32_t less(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b)); }

std::atomic<uint64_t> g_clock{pack(kRuns, 0)};
NativeHandler g_target = nullptr, g_original = nullptr;

int32_t shown(int32_t real) {
    uint64_t now = g_clock.load(std::memory_order_relaxed);
    for (;;) {
        const int32_t number = numberOf(now);
        switch (stateOf(now)) {
            case kRuns: return less(real, number);
            case kStands: return number;
            case kToFreeze:
                if (g_clock.compare_exchange_weak(now, pack(kStands, less(real, number)))) return less(real, number);
                break;
            case kToRun:
                if (g_clock.compare_exchange_weak(now, pack(kRuns, less(real, number)))) return number;
                break;
        }
    }
}

void onGameTimer(NativeCall* call) {
    const bool wantsAnswer = call && call->count >= 0;
    if (wantsAnswer && (kAlways || sinceLastTick() > 1000)) mayTick(Way::kGameTimer);
    g_original(call);
    if (!wantsAnswer || !call->results) return;
    call->results[0] = static_cast<uint64_t>(static_cast<int64_t>(shown(static_cast<int32_t>(call->results[0]))));
}
}  // namespace

bool prepare() {
    g_target = handlerOf(kGetGameTimer);
    static constexpr uint8_t kFirst[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0x83, 0x79, 0x10, 0x00};  // in the known build; another one is taken as it is
    Place place = {"GET_GAME_TIMER (script clock)", reinterpret_cast<void*>(g_target), reinterpret_cast<void*>(onGameTimer),
                   reinterpret_cast<void**>(&g_original)};
    if (knownBuild()) place.expected = kFirst, place.expectedCount = static_cast<int>(sizeof kFirst);
    if (!detours().prepare(place)) return g_target = nullptr, false;
    bindOriginal(kGetGameTimer, g_original);
    detours().wish(place.target, true);
    return true;
}

bool possible() { return g_target && detours().isOn(reinterpret_cast<void*>(g_target)); }
int freeze(int on) {
    if (!possible()) return 0;
    uint64_t now = g_clock.load();
    for (;;) {
        const State state = stateOf(now);
        const bool stands = state == kStands || state == kToFreeze;
        if (stands == (on != 0)) return 1;
        const State next = state == kRuns ? kToFreeze : state == kToFreeze ? kRuns : state == kStands ? kToRun : kStands;
        if (g_clock.compare_exchange_weak(now, pack(next, numberOf(now)))) break;
    }
    static std::atomic<int> lines{0};  // a plugin may switch it in every tick
    if (const int n = ++lines; n <= kMostLines)
        say("clock: the game's scripts see it %s%s", on ? "standing still" : "running again", n == kMostLines ? " (no more lines about this)" : "");
    return 1;
}

void resetAfterPlugin() { freeze(0); }

}  // namespace vinco::clock
