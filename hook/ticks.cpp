// The tick: the gate that says which call of a game script carries it, the steps of one tick, and what the log tells about both.
//
// Nearly every script of the game asks for the player's ped, so the detour of that native is where our work is done: at the time of the
// game's own scripts and with one of their threads current. GET_GAME_TIMER (clock.cpp) is the second way in, for the pause menu, where the
// first one may be silent for minutes, and as a second chance in every frame.
#include "ticks.h"

#include <intrin.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

#include "crash.h"
#include "guard_start.h"
#include "held.h"
#include "keys.h"
#include "natives.h"
#include "scripts.h"
#include "way_count.h"

namespace vinco {

// ---- the gate -----------------------------------------------------------------------------------------------------------
namespace {
constexpr auto kLoose = std::memory_order_relaxed;
}

bool Gate::ask(int32_t frame) {
    if (ticked_.load(std::memory_order_acquire) == frame) {  // nearly every call ends in these few lines
        if (chosen_.load(kLoose) == 0) return false;
        const uint64_t now = time_();
        if (now < tickedAt_.load(kLoose) + kShortest || now < changedAt_.load(kLoose) + kStanding) return false;
        return standing(frame, now, thread_());
    }
    const uint64_t now = time_();
    if (seen_.load(kLoose) != frame) seen(frame, now);
    const int thread = thread_();  // asked before anything is taken, so that a call of another thread cannot push out the chosen one's
    if (thread <= 0) return false;
    const int chosen = chosen_.load(kLoose);
    if (thread == chosen) {
        if (borrowed_.load(kLoose)) count(frame, now, thread);
        return chosen_.load(kLoose) == thread && begin(frame, now, thread);
    }
    if (seen_.load(kLoose) != frame) return false;  // the counter was set, and another call is still busy with that
    if (chosen != 0) {
        if (now >= changedAt_.load(kLoose) + kStanding) return standing(frame, now, thread);  // it stands in a frame that never had a tick
        if (!borrowed_.load(kLoose) && frame - chosenIn_.load(kLoose) < kSilent) return false;
    }
    return count(frame, now, thread);
}

// The first call in another frame than the last one. When the counter was set, everything measured in frames moves along.
void Gate::seen(int32_t frame, uint64_t now) {
    const int64_t before = seen_.load(kLoose), step = before == INT64_MIN ? 0 : frame - before;
    if (step < 0 || step > kJump) {
        if (counting_.exchange(true, std::memory_order_acquire)) return;  // the next call does it
        int64_t chosenIn = chosenIn_.load(std::memory_order_acquire);
        if (seen_.load(std::memory_order_acquire) == before) {
            chosenIn_.compare_exchange_strong(chosenIn, chosenIn + step);
            countedIn_ += step, silentSince_ += step;
            changedAt_.store(now, kLoose), seen_.store(frame, std::memory_order_release);
        }
        counting_.store(false, std::memory_order_release);
        return;
    }
    changedAt_.store(now, kLoose), seen_.store(frame, std::memory_order_release);
}

bool Gate::standing(int32_t frame, uint64_t now, int thread) {
    if (thread <= 0) return false;
    const int before = chosen_.load(kLoose);
    if (thread != before && now < tickedAt_.load(kLoose) + kTakeOver) return false;
    if (ticking_.exchange(true, std::memory_order_acquire)) return false;
    // Another call may have been faster. From here on nobody else can change these.
    const uint64_t last = tickedAt_.load(kLoose);
    if (chosen_.load(kLoose) != before || now < last + (thread == before ? kShortest : kTakeOver)) return done(), false;
    if (thread != before) {
        say("tick: script thread %d carries on for %d, which is silent; %.1f s without a tick while the game's frame counter stands", thread, before,
            static_cast<double>(now - last) / 1000.0);
        chosen_.store(thread, kLoose);
        borrowed_.store(true, kLoose);
    }
    chosenIn_.store(frame, kLoose);
    tickedAt_.store(now, kLoose), ticked_.store(frame, std::memory_order_release);
    return true;
}

bool Gate::begin(int32_t frame, uint64_t now, int thread) {  // a tick in a new frame
    if (ticking_.exchange(true, std::memory_order_acquire)) return false;
    if (chosen_.load(kLoose) != thread || ticked_.load(kLoose) == frame) return done(), false;
    if (seen_.load(kLoose) != frame) changedAt_.store(now, kLoose), seen_.store(frame, std::memory_order_release);
    chosenIn_.store(frame, std::memory_order_release);
    tickedAt_.store(now, kLoose), ticked_.store(frame, std::memory_order_release);
    return true;
}

bool Gate::count(int32_t frame, uint64_t now, int thread) {
    if (counting_.exchange(true, std::memory_order_acquire)) return false;
    const int before = chosen_.load(kLoose);
    const int64_t since = chosenIn_.load(std::memory_order_acquire);
    const bool borrowed = borrowed_.load(kLoose);
    if (borrowed != recount_) threads_ = 0, recount_ = borrowed, silentSince_ = since;
    else if (!borrowed && since != silentSince_) threads_ = 0, silentSince_ = since;  // another silence: what was counted in the last one is over
    window_ = threads_ ? window_ + std::clamp<int64_t>(frame - countedIn_, 0, kEmpty) : 0;
    countedIn_ = frame;
    const bool due = window_ >= kWindow;
    if (!due) {  // the frame that ends the window does not count, else its first caller would be one ahead
        Tally* const end = tallies_ + threads_;
        Tally* const mine = std::find_if(tallies_, end, [&](const Tally& t) { return t.thread == thread; });
        if (mine != end) {
            if (mine->last != frame) ++mine->frames, mine->last = frame;
        } else if (threads_ < kMostThreads) {
            *mine = {thread, 1, frame};
            ++threads_;
        }
    }
    int winner = 0;
    if (due) {
        const Tally best = *std::max_element(tallies_, tallies_ + threads_, [](const Tally& a, const Tally& b) {
            return a.frames != b.frames ? a.frames < b.frames : a.thread > b.thread;
        });
        if (before && !borrowed) say("tick: script thread %d has not called for %lld frames", before, static_cast<long long>(frame - since));
        say("tick: script thread %d is chosen, it called in %d of %lld frames; script threads seen: %d", best.thread, best.frames,
            static_cast<long long>(window_), threads_);
        winner = best.thread, threads_ = 0;
        chosenIn_.store(frame, kLoose);  // from here on it has its 30 frames to show up
        chosen_.store(winner, kLoose);
        borrowed_.store(false, kLoose);
    }
    counting_.store(false, std::memory_order_release);
    return winner == thread && winner != before && begin(frame, now, thread);
}

// ---- asking the game ----------------------------------------------------------------------------------------------------
namespace {
NativeHandler g_playerPed = nullptr, g_playerPedOriginal = nullptr, g_frameCount = nullptr, g_threadId = nullptr;
const int32_t* g_frameCounter = nullptr;

int32_t askGame(NativeHandler handler) {
    uint64_t cells[4] = {}, results[4] = {};
    NativeCall call = {cells, results, 0, kPassedResults};
    const bool before = ours;
    ours = true;  // the watcher counts the game's own calls only
    handler(&call);
    ours = before;
    return static_cast<int32_t>(results[0]);
}
int gameThread() { return askGame(g_threadId); }
uint64_t milliseconds() { return GetTickCount64(); }
}  // namespace
int32_t frameNow() { return g_frameCounter ? *static_cast<const volatile int32_t*>(g_frameCounter) : askGame(g_frameCount); }
namespace {

Gate g_gate(gameThread, milliseconds);
std::atomic<bool> g_open{false};  // openTicks()

// ---- what the log tells about the rhythm. Only the running tick touches these ---------------------------------------------
constexpr int kRateWindows = 6;                // of 10 s each, from the first tick on
constexpr uint64_t kRateWindow = 10 * 1000, kMinute = 60 * 1000, kFilterEvery = 5000;
constexpr uint64_t kGap = 1500, kPause = 1000;  // ms worth a line
constexpr int kMostFaultLines = 5;

struct Cost {  // of the gate, measured while the rate lines run
    std::atomic<uint64_t> calls{0}, cycles{0};
};
Cost g_cost[2];
std::atomic<bool> g_measure{true};

struct Samples {  // one step of the hook, in microseconds
    static constexpr int kMost = 4096;  // enough for a minute with 68 ticks a second; from more than that the first ones
    uint32_t taken[kMost];
    int count = 0;
    uint32_t most = 0;

    void add(uint64_t us) {
        const uint32_t value = static_cast<uint32_t>(std::min<uint64_t>(us, UINT32_MAX));
        most = std::max(most, value);
        if (count < kMost) taken[count++] = value;
    }
    double median() {
        if (!count) return 0;
        std::nth_element(taken, taken + count / 2, taken + count);
        return taken[count / 2] / 1000.0;
    }
    double greatest() const { return most / 1000.0; }
    void clear() { count = 0, most = 0; }
};
Samples g_keysTime, g_scriptsTime, g_overlayTime;

struct Rhythm {
    uint64_t lastAt = 0, frameAt = 0;  // of the last tick; of the first tick in the present frame
    int32_t frame = 0;
    bool ticksInFrame = false;         // the counter stood and we ticked on
    uint64_t rateFrom = 0, minuteFrom = 0, filterAt = 0, cyclesFrom = 0;
    int window = 0, rateTicks = 0, minuteTicks = 0;
    int64_t rateFrames = 0, minuteFrames = 0;
} g_rhythm;

double framesPerTick(int64_t frames, int ticks) { return ticks ? static_cast<double>(frames) / ticks : 0; }

void tellRate(uint64_t now) {
    Rhythm& r = g_rhythm;
    const double seconds = static_cast<double>(now - r.rateFrom) / 1000.0;
    const uint64_t cycles = __rdtsc() - r.cyclesFrom;
    const uint64_t gate = g_cost[0].cycles.exchange(0) + g_cost[1].cycles.exchange(0);
    const uint64_t ped = g_cost[0].calls.exchange(0), timer = g_cost[1].calls.exchange(0);
    say("tick: %.1f a second, %.2f game frames each, script thread %d; asked %.0f times a second by PLAYER_PED_ID and %.0f by GET_GAME_TIMER, "
        "which takes %.2f ms a second (%d of %d)",
        r.rateTicks / seconds, framesPerTick(r.rateFrames, r.rateTicks), g_gate.chosen(), static_cast<double>(ped) / seconds,
        static_cast<double>(timer) / seconds, cycles ? 1000.0 * static_cast<double>(gate) / static_cast<double>(cycles) : 0, r.window + 1, kRateWindows);
    r.rateFrom = now, r.cyclesFrom = __rdtsc(), r.rateTicks = 0, r.rateFrames = 0;
    if (++r.window == kRateWindows) g_measure.store(false, kLoose);
}

void tellMinute(uint64_t now) {
    Rhythm& r = g_rhythm;
    if (r.minuteTicks)
        say("tick: ms in the middle (at most) of the last minute: keys %.2f (%.1f), scripts %.2f (%.1f), overlay %.2f (%.1f); %d ticks, %.2f game "
            "frames each",
            g_keysTime.median(), g_keysTime.greatest(), g_scriptsTime.median(), g_scriptsTime.greatest(), g_overlayTime.median(),
            g_overlayTime.greatest(), r.minuteTicks, framesPerTick(r.minuteFrames, r.minuteTicks));
    g_keysTime.clear(), g_scriptsTime.clear(), g_overlayTime.clear();
    r.minuteFrom = now, r.minuteTicks = 0, r.minuteFrames = 0;
}

void noteTime(int32_t frame, uint64_t now, bool first) {
    Rhythm& r = g_rhythm;
    if (first) {
        r.rateFrom = r.minuteFrom = r.frameAt = now, r.cyclesFrom = __rdtsc();
        g_cost[0].calls = g_cost[0].cycles = g_cost[1].calls = g_cost[1].cycles = 0;
        say("tick: the first one, in OS thread %lu, script thread %d, game frame %d; the frame number is %s", GetCurrentThreadId(), g_gate.chosen(),
            frame, g_frameCounter ? "read from its place" : "asked from the native");
    } else {
        const int64_t step = static_cast<int64_t>(frame) - r.frame;
        if (now - r.lastAt > kGap)
            say("tick: none for %.1f s; %lld game frames went by", static_cast<double>(now - r.lastAt) / 1000.0, static_cast<long long>(step));
        if (step != 0) {
            if (r.ticksInFrame && now - r.frameAt > kPause)
                say("tick: the game's frame counter runs again after %.1f s (pause)", static_cast<double>(now - r.frameAt) / 1000.0);
            if (step > 0 && step <= Gate::kJump) r.rateFrames += step, r.minuteFrames += step;
        }
        r.ticksInFrame = step == 0;
        if (step != 0) r.frameAt = now;
        ++r.rateTicks, ++r.minuteTicks;
        if (r.window < kRateWindows && now - r.rateFrom >= kRateWindow) tellRate(now);
        if (now - r.minuteFrom >= kMinute) tellMinute(now);
    }
    r.lastAt = now, r.frame = frame;
}

// ---- one tick -------------------------------------------------------------------------------------------------------------
constexpr uint32_t kDepthUnknown = UINT32_MAX;

struct Tick {
    int32_t frame;
    uint32_t depth = kDepthUnknown;  // of the game's lock in this thread, before the scripts
    bool first;
    uint64_t overlayTime = 0;
};
std::atomic<DWORD> g_tickThread{0};
std::atomic<bool> g_anyTick{false};

class Clock {  // in microseconds since it was made or asked
public:
    Clock() { QueryPerformanceCounter(&from_); }
    uint64_t lap() {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        static const LONGLONG perSecond = [] {
            LARGE_INTEGER f;
            return QueryPerformanceFrequency(&f), f.QuadPart;
        }();
        const LONGLONG took = now.QuadPart - from_.QuadPart;
        from_ = now;
        return static_cast<uint64_t>(took * 1000000 / perSecond);
    }

private:
    LARGE_INTEGER from_;
};

void upToScripts(Tick& t) {
    Rhythm& r = g_rhythm;
    const uint64_t now = GetTickCount64();
    noteTime(t.frame, now, t.first);
    if (t.first || now - r.filterAt >= kFilterEvery) r.filterAt = now, keepCrashFilter();
    if (t.first) {
        parts::decide();
        lookForLateHook();
    }
    Clock clock;
    overlay::beginTick();
    t.overlayTime = clock.lap();
    pollKeys();
    g_keysTime.add(clock.lap());
    t.depth = lockDepth();
    tasks::tick();
    runScripts();
    g_scriptsTime.add(clock.lap());
}
void giveBack(Tick& t) {
    if (t.depth != kDepthUnknown) giveLockBack(t.depth, "a script of a plugin");
}
void afterScripts(Tick& t) {
    reloadIfAsked();
    watchTick();
    Clock clock;
    overlay::drawNotices();
    t.overlayTime += clock.lap();
}
void closeInput(Tick&) { input::endTick(); }
void closeFrame(Tick& t) {
    Clock clock;
    overlay::endTick();
    g_overlayTime.add(t.overlayTime + clock.lap());
}

bool guarded(void (*step)(Tick&), Tick& t, Fault& fault) {
    __try {
        step(t);
        return true;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    return false;
}
bool run(void (*step)(Tick&), Tick& t) {
    Fault fault;
    if (guarded(step, t, fault)) return true;
    static int lines = 0;
    if (lines < kMostFaultLines) {
        ++lines;
        char text[512];
        PlainText line(text, sizeof text);
        tellFault(fault, line);
        say("tick: a fault in the hook itself: %s%s", text, lines == kMostFaultLines ? " (no more lines about this)" : "");
    }
    return false;
}

void tick(int32_t frame) {
    ours = true;
    g_tickThread.store(GetCurrentThreadId(), kLoose);
    Tick t;
    t.frame = frame;
    t.first = !g_anyTick.exchange(true);
    // After a fault everything that closes the tick still runs, each step under a guard of its own.
    bool well = run(upToScripts, t);
    well = run(giveBack, t) && well;
    if (well) run(afterScripts, t);
    run(closeInput, t);
    run(closeFrame, t);
    g_tickThread.store(0, kLoose);
    ours = false;
}

// ---- more ways in for what is held ----------------------------------------------------------------------------------------
// In some places no script of the game asks for the player's ped or for the clock in up to one of six frames (measured on 2026-12-25). A tick may
// wait for the next frame, a light may not: the room was black in each of those frames. So the held pictures and lights are also drawn from
// calls that come there. Nothing else happens in them, and without anything held they cost one look at a flag.
struct Carrier {
    uint64_t id;
    const char* name;
    NativeHandler target, original;
};
Carrier g_carriers[] = {
    {0xEB31C3C7A18DFDD6ull, "GET_FRAME_TIME (held lights)", nullptr, nullptr},
    {0xD1F0E9882BD42914ull, "DOES_ENTITY_EXIST (held lights)", nullptr, nullptr},
    // Counted on 2026-12-26 at a place where all ways above left out 70 of 514 frames: these three came in every one of the 514, once or twice each.
    {0x1CF8044161B109EAull, "IS_THREAD_EXIT_REQUESTED (held lights)", nullptr, nullptr},
    {0xFC24FC11F934CD75ull, "_0xFC24FC11F934CD75 (held lights)", nullptr, nullptr},
    {0x25AB2756110D7FD8ull, "_0x25AB2756110D7FD8 (held lights)", nullptr, nullptr},
};
void tellWatch() {
    if (void (*const tell)() = watch::wayCame.load(kLoose)) tell();
}
// Only with VINCO_TickWays.txt (way_count.h). The last one is PLAYER_PED_ID itself, to compare.
constexpr int kWays = static_cast<int>(std::size(g_carriers)) + 1;
WayCount* g_ways = nullptr;  // set before the detours are on, never taken back
std::atomic<uint64_t> g_waysAt{0};
std::atomic<int32_t> g_waysFrom{0};
void countWay(int way) {
    const int32_t frame = frameNow();
    const uint64_t now = GetTickCount64();
    g_ways[way].came(frame, gameThread(), now);
    uint64_t at = g_waysAt.load(kLoose);
    if (at && now < at + 10000) return;
    if (!g_waysAt.compare_exchange_strong(at, now)) return;  // another call writes the lines
    const int32_t from = g_waysFrom.exchange(frame, kLoose);
    if (!at) return;
    say("ways: %.1f s, %d frames of the game", static_cast<double>(now - at) / 1000, frame - from);
    for (int i = 0; i < kWays; ++i) {
        const WayCount::Sum s = g_ways[i].take(now);
        say("ways:   %s: %u calls in %d frames, silent for %llu ms at most; %d script threads%s, the steadiest is %d, in %d frames", i + 1 < kWays ? g_carriers[i].name : "PLAYER_PED_ID", s.calls, s.frames,
            static_cast<unsigned long long>(s.silent), s.threads, s.full ? " and more" : "", s.best, s.bestFrames);
    }
}
void drawHeld(int32_t frame) {
    if (onhold::wants(frame) && gameThread() > 0) onhold::draw(frame);
}
template <int I>
void carry(NativeCall* call) {
    if (g_ways && !ours && call && call->count >= 0) countWay(I);
    if (!ours && call && call->count >= 0 && g_open.load(std::memory_order_acquire)) {
        tellWatch();
        if (onhold::any.load(kLoose)) drawHeld(frameNow());
    }
    g_carriers[I].original(call);
}
template <int... I>
void prepareCarriers(std::integer_sequence<int, I...>) {
    static constexpr NativeHandler kReplacements[] = {carry<I>...};
    for (int i = 0; i < static_cast<int>(sizeof...(I)); ++i) {  // one that is refused is only missing
        Carrier& c = g_carriers[i];
        if (!(c.target = handlerOf(c.id))) continue;
        Place place = {c.name, reinterpret_cast<void*>(c.target), reinterpret_cast<void*>(kReplacements[i]), reinterpret_cast<void**>(&c.original)};
        if (!detours().prepare(place)) continue;
        bindOriginal(c.id, c.original);
        detours().wish(place.target, true);
    }
}

void onPlayerPed(NativeCall* call) {
    if (g_ways && !ours && call && call->count >= 0) countWay(kWays - 1);
    if (call && call->count >= 0) mayTick(Way::kPlayerPed);
    g_playerPedOriginal(call);  // after the tick: a script may have changed the player's ped just now
}
}  // namespace

void mayTick(Way way) {
    if (!g_open.load(std::memory_order_acquire)) return;
    const int32_t frame = frameNow();
    tellWatch();
    if (onhold::any.load(kLoose)) drawHeld(frame);
    if (!g_measure.load(kLoose)) {
        if (!g_gate.ask(frame)) return;
    } else {
        const uint64_t from = __rdtsc();
        const bool yes = g_gate.ask(frame);
        Cost& cost = g_cost[static_cast<int>(way)];
        cost.calls.fetch_add(1, kLoose), cost.cycles.fetch_add(__rdtsc() - from, kLoose);
        if (!yes) return;
    }
    tick(frame);
    g_gate.done();
}

uint64_t sinceLastTick() {
    const uint64_t last = g_gate.lastTick(), now = GetTickCount64();
    return last && now > last ? now - last : 0;
}

DWORD tickThread() { return g_tickThread.load(kLoose); }

bool g_taken = false;  // PLAYER_PED_ID belongs to another program

const int32_t* frameCounterOf(NativeHandler getFrameCount) {
    const auto inGame = [](const uint8_t* p, uint64_t bytes) {
        const auto at = reinterpret_cast<uintptr_t>(p), base = reinterpret_cast<uintptr_t>(gameBase());
        return base && at >= base && at - base < gameSize() && gameSize() - (at - base) >= bytes;
    };
    const auto* const call = reinterpret_cast<const uint8_t*>(getFrameCount) + 0x0E;  // call rel32
    uint8_t code[7];
    int32_t distance;
    if (!inGame(call, 5) || !readMemory(call, code, 5) || code[0] != 0xE8) return nullptr;
    std::memcpy(&distance, code + 1, 4);
    const uint8_t* const function = call + 5 + distance;  // mov eax, [rip + distance]; ret
    if (!inGame(function, 7) || !readMemory(function, code, 7) || code[0] != 0x8B || code[1] != 0x05 || code[6] != 0xC3) return nullptr;
    std::memcpy(&distance, code + 2, 4);
    const uint8_t* const number = function + 6 + distance;
    int32_t value;
    if (!inGame(number, 4) || reinterpret_cast<uintptr_t>(number) % 4 || !readMemory(number, &value, 4)) return nullptr;
    return reinterpret_cast<const int32_t*>(number);
}

bool tickTaken() { return g_taken; }

bool prepareTicks() {
    g_playerPed = handlerOf(kPlayerPedId), g_frameCount = handlerOf(kGetFrameCount), g_threadId = handlerOf(kGetIdOfThisThread);
    if (!g_playerPed || !g_frameCount || !g_threadId) {
        say("tick: not possible, a native is missing:%s%s%s. The hook stays off", g_playerPed ? "" : " PLAYER_PED_ID", g_frameCount ? "" : " GET_FRAME_COUNT",
            g_threadId ? "" : " GET_ID_OF_THIS_THREAD");
        // In the build we know it is there. Not to be found means that somebody wrote over the comparison it is recognised by.
        g_taken = knownBuild() && !g_playerPed && g_frameCount && g_threadId;
        return false;
    }
    g_frameCounter = frameCounterOf(g_frameCount);
    static constexpr uint8_t kFirst[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30};  // in the known build; another one is taken as it is
    Place place = {"PLAYER_PED_ID (tick)", reinterpret_cast<void*>(g_playerPed), reinterpret_cast<void*>(onPlayerPed),
                   reinterpret_cast<void**>(&g_playerPedOriginal)};
    if (knownBuild()) place.expected = kFirst, place.expectedCount = static_cast<int>(sizeof kFirst);
    if (!detours().prepare(place)) {
        say("tick: its detour was refused. The hook stays off");
        uint8_t now[sizeof kFirst];
        g_taken = knownBuild() && readMemory(reinterpret_cast<const uint8_t*>(g_playerPed), now, sizeof now) && std::memcmp(now, kFirst, sizeof now) != 0;
        return false;
    }
    bindOriginal(kPlayerPedId, g_playerPedOriginal);
    detours().wish(place.target, true);
    return true;
}
void prepareHeldWays() {
    if (GetFileAttributesW((homeFolder() + L"\\VINCO_TickWays.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        g_ways = new WayCount[kWays];
        say("ways: VINCO_TickWays.txt is there: counted is which calls of the game come in every frame, a report every ten seconds");
    }
    prepareCarriers(std::make_integer_sequence<int, static_cast<int>(std::size(g_carriers))>());
}
bool ticksOn() { return g_playerPed && detours().isOn(reinterpret_cast<void*>(g_playerPed)); }
void openTicks() { g_open.store(true, std::memory_order_release); }

}  // namespace vinco
