// hook/ticks.cpp, the gate: which call of the game's scripts carries a tick. Time, frames and script threads are made up; no game, no waiting.
// Everything else that ticks.cpp needs of the hook is stood in for at the end and is not called here (scripttest runs whole ticks).
#include "../hook/ticks.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "../hook/crash.h"
#include "../hook/guard_start.h"
#include "../hook/keys.h"
#include "../hook/natives.h"
#include "../hook/scripts.h"
#include "../hook/way_count.h"
#include "support/check.h"

using namespace vinco;

static std::atomic<uint64_t> g_time{0};
static thread_local int g_thread = 0;  // the game's script thread that "calls"
static std::atomic<int> g_threadAsked{0};
static int threadNow() { return ++g_threadAsked, g_thread; }
static uint64_t timeNow() { return g_time; }
static std::vector<std::string> g_lines;
static int linesWith(const std::string& part) {
    return static_cast<int>(std::count_if(g_lines.begin(), g_lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}

struct Play {  // one gate and the game around it
    Gate gate{threadNow, timeNow};
    int32_t frame = 1000;

    Play() { g_lines.clear(); }
    bool call(int thread) {
        g_thread = thread;
        const bool yes = gate.ask(frame);
        if (yes) gate.done();
        return yes;
    }
    void next(uint64_t ms = 16) { ++frame, g_time += ms; }
    void choose(int thread) {  // alone until it is chosen
        for (int i = 0; i < 200 && gate.chosen() != thread; ++i) next(), call(thread);
        next();
    }
};

static std::string number(int64_t n) { return std::to_string(n); }

static void choiceCases() {
    {
        Play p;
        int ticks = 0, firstAt = -1, of6 = 0, both = 0;
        for (int i = 0; i < 300; ++i, p.next()) {
            const bool a = i % 2 == 0 && p.call(6), b = p.call(7), again = p.call(7);
            of6 += a, ticks += b, both += again;
            if (b && firstAt < 0) firstAt = i;
        }
        check("the thread that calls in most frames is chosen after 60 frames", p.gate.chosen() == 7 && firstAt == 60, "after " + number(firstAt));
        check("... from then on one tick in each frame, only from it", ticks == 240 && of6 == 0 && both == 0, number(ticks) + ", " + number(of6) + ", " + number(both));
        check("... one line in the log: the thread, its frames, the window, how many threads", linesWith("thread 7 is chosen") == 1 && linesWith("60 of 60 frames") == 1 && linesWith("seen: 2") == 1 && g_lines.size() == 1,
              g_lines.empty() ? "" : g_lines[0]);
    }
    {
        Play p;
        int a = 0, b = 0, none = 0;
        for (int i = 0; i < 1060; ++i, p.next()) {  // 60 % of the frames belong to one, 40 % to the other
            const bool first = i % 5 < 3;
            const bool yes = p.call(first ? 9 : 4);
            if (i < 100) continue;
            (first ? a : b) += yes, none += first && !yes;
        }
        check("60 to 40: only the more frequent one ticks, in all of its frames", p.gate.chosen() == 9 && b == 0 && none == 0 && a == 576, number(a) + ", " + number(b));
    }
    {
        Play p;
        for (int i = 0; i < 70; ++i, p.next()) p.call(12), p.call(5), p.call(8);
        check("the same number of frames: the lowest id", p.gate.chosen() == 5);
    }
    {
        Play p;
        for (int i = 0; i < 70; ++i, p.next()) {
            p.call(4);
            if (i % 2) continue;
            for (int n = 0; n < 9; ++n) p.call(3);
        }
        check("a frame counts once, however often a thread calls in it", p.gate.chosen() == 4, g_lines.empty() ? "" : g_lines[0]);
    }
    {
        Play p;
        for (int i = 0; i < 70; ++i, p.next())
            for (int thread = 1; thread <= 100; ++thread) p.call(thread);
        check("more than 64 threads: the first 64 are counted", p.gate.chosen() == 1 && linesWith("seen: 64") == 1, g_lines.empty() ? "" : g_lines[0]);
    }
    {
        Play p;
        bool any = false;
        for (int i = 0; i < 200; ++i, p.next()) any |= p.call(0), any |= p.call(-1);
        check("a caller without a script thread never ticks and is never chosen", !any && p.gate.chosen() == 0 && g_lines.empty());
        p.choose(7);
        any = false;
        for (int i = 0; i < 200; ++i, p.next()) any |= p.call(0);
        check("... also while another one is chosen", !any && p.gate.chosen() == 7);
    }
}

static void lossCases() {
    {
        Play p;
        p.choose(7);
        int waited = 0;
        while (waited < 300 && !p.call(3)) p.call(5), p.next(), ++waited;
        check("the chosen one ends: after 90 frames another one ticks, at once", waited == 89 || waited == 90, number(waited));
        check("... the lowest of two that called as often", p.gate.chosen() == 3);
        check("... the log names both", linesWith("thread 7 has not called") == 1 && linesWith("thread 3 is chosen") == 1);
    }
    {
        Play p;
        p.choose(7);
        for (int i = 0; i < 80; ++i, p.next()) p.call(3);
        const bool back = p.call(7);
        p.next();
        bool other = false;
        for (int i = 0; i < 85; ++i, p.next()) other |= p.call(3);
        check("it comes back after 80 frames: ticks at once, and the count of the others begins anew", back && !other && p.gate.chosen() == 7);
    }
    {
        Play p;
        p.choose(7);
        for (int i = 0; i < 80; ++i, p.next()) p.call(3);  // 50 of them are counted
        p.call(7), p.next();
        for (int i = 0; i < 95; ++i, p.next()) i < 55 ? p.call(3) : p.call(4);  // now 25 to 35
        check("... and what was counted in the first silence does not count in the second", p.gate.chosen() == 4);
    }
    {
        Play p;
        p.choose(7);
        bool other = false;
        for (int i = 0; i < 29; ++i, p.next()) other |= p.call(3);
        check("silent for less than 30 frames: nobody else", !other && p.gate.chosen() == 7);
    }
    {
        Play p;
        p.choose(7);
        for (int i = 0; i < 95; ++i, p.next()) i < 50 ? p.call(3) : p.call(4);  // counted from frame 30 on
        check("chosen anew is the one that called most during the silence", p.gate.chosen() == 4);
        for (int i = 0; i < 95; ++i, p.next()) p.call(3);
        check("... and when that one is silent, too, there is another choice after 90 frames", p.gate.chosen() == 3);
    }
}

// Nobody calls while the counter runs on, as in loading. That says nothing about the chosen thread: it must not lose its place to the first caller.
static void gapCases() {
    struct Scripts {  // 7 calls in every frame, 5 in every 20th and there before 7
        Play& p;
        bool alive = true;  // 7
        int ticks = 0, frames = 0;
        void play(int n) {
            for (; n; --n, ++frames, p.next(33)) {
                if (p.frame % 20 == 0) ticks += p.call(5);
                if (alive) ticks += p.call(7);
            }
        }
        void gap(int n) {  // the first frame after it is one of 5
            for (; n; --n) p.next(33);
            while (p.frame % 20) p.next(33);
        }
    };
    for (const int gap : {25, 40, 80, 101, 121, 301, 3000, 15000}) {
        Play p;
        Scripts s{p};
        s.play(200);
        const bool was = p.gate.chosen() == 7;
        s.ticks = s.frames = 0, s.gap(gap), s.play(1800);
        check("nobody calls for " + number(gap) + " frames, then a rare one first: the chosen one keeps its place and every tick", was && p.gate.chosen() == 7 && s.ticks == 1800,
              number(p.gate.chosen()) + ", " + number(s.ticks) + (g_lines.empty() ? "" : ", " + g_lines.back()));
    }
    {
        Play p;
        Scripts s{p};
        s.play(200), s.gap(300), s.alive = false;
        int frames = 0;
        for (; p.gate.chosen() == 7 && frames < 500; ++frames, p.next()) {
            if (p.frame % 20 == 0) p.call(5);
            p.call(3);
        }
        check("it is gone after such a gap: the others are counted for 60 frames, and the most frequent one is chosen", p.gate.chosen() == 3 && frames >= 60 && frames <= 61,
              number(p.gate.chosen()) + " after " + number(frames));
    }
    {
        Play p;
        Scripts s{p};
        s.play(200), s.alive = false, s.play(70), s.gap(300), s.alive = true, s.ticks = 0, s.play(600);
        check("the gap comes while the others are counted already: the same", p.gate.chosen() == 7 && s.ticks == 600, number(p.gate.chosen()) + ", " + number(s.ticks));
    }
    {
        Play p;
        Scripts s{p};
        while (p.frame % 20) p.next();
        p.call(5), s.gap(100), s.play(200);
        check("the gap comes before anybody was chosen: the first choice waits for a real window, too", p.gate.chosen() == 7, number(p.gate.chosen()));
    }
    {
        Play p;
        p.choose(7);
        int frames = 0, ticks = 0;
        for (; ticks == 0 && frames < 3000; ++frames, p.next())
            if (frames % 40 == 0) ticks += p.call(5);
        check("only one that calls in every 40th frame is left: it has the ticks after a while", ticks == 1 && frames < 400, number(frames));
    }
    {
        Play p;
        p.choose(7);
        for (int i = 0; i < 80; ++i, p.next()) p.call(3);  // 50 of them are counted
        p.call(3), g_time += 300;
        const bool standing = p.call(7);
        p.next();
        bool other = false;
        for (int i = 0; i < 85; ++i, p.next()) other |= p.call(3);
        check("it was there in a pause: what was counted before does not count any more", standing && !other && p.gate.chosen() == 7);
    }
}

static void pauseCases() {
    {
        Play p;
        p.choose(7);
        const uint64_t from = g_time;
        p.call(7);
        std::vector<uint64_t> at;
        for (; g_time < from + 2000; g_time += 5)
            if (p.call(7)) at.push_back(g_time - from);
        bool spaced = !at.empty() && at[0] == 200;
        for (size_t i = 1; i < at.size(); ++i) spaced &= at[i] - at[i - 1] == 35;  // 33 ms, looked at every 5
        check("the counter stands: a tick after 200 ms, then every 33 ms", spaced && at.size() >= 50, at.empty() ? "none" : number(at[0]) + ", " + number(at.size()));
        p.next();
        check("... the first frame after the pause ticks at once", p.call(7));
    }
    {
        Play p;
        p.choose(7);
        // Lengths of frames as they come in play, loading and driving included; each is one frame for the game.
        const int lengths[] = {16, 33, 41, 58, 90, 150, 22, 199, 120, 75, 48, 180, 17, 99, 140, 35, 60, 195, 25};
        int ticks = 0, frames = 0;
        for (int round = 0; round < 20; ++round)
            for (const int length : lengths) {
                ++p.frame, ++frames;
                for (int ms = 0; ms < length; ++ms, ++g_time) ticks += p.call(7), p.call(3);
            }
        check("long frames up to 199 ms: never a second tick in one", ticks == frames, number(ticks) + " in " + number(frames));
    }
    {
        Play p;
        p.choose(7);
        const uint64_t from = g_time;
        p.call(7);
        uint64_t at = 0;
        for (; g_time < from + 3000 && !at; g_time += 5)
            if (p.call(3)) at = g_time - from;
        check("another thread calls in the pause: it carries on after a second", at == 1000 && p.gate.chosen() == 3, number(at));
        check("... the log says who, for whom and after how long", linesWith("thread 3 carries on for 7") == 1 && linesWith("1.0 s") == 1, g_lines.back());
        g_time += 40;
        check("... and then it is the chosen one: 33 ms are enough", p.call(3) && !p.call(7));
        p.next();
        check("... also when the counter runs again", !p.call(7) && p.call(3));
    }
    {
        Play p;
        p.choose(7);
        p.call(7);
        p.next();  // this frame stands before the chosen one called in it
        const uint64_t from = g_time;
        uint64_t at = 0;
        for (; g_time < from + 3000 && !at; g_time += 5)
            if (p.call(3)) at = g_time - from;
        check("the counter stands in a frame without a tick: another thread carries on all the same", at > 900 && at <= 1000, number(at));
    }
    {
        Play p;
        p.choose(7);
        p.call(7);
        g_time += 5000;
        check("in the pause a caller without a script thread changes nothing", !p.call(0) && !p.call(-1) && p.gate.chosen() == 7);
        check("... the chosen one ticks", p.call(7));
    }
    {
        Play p;
        for (int i = 0; i < 10; ++i, p.next()) p.call(7);
        g_time += 60000;
        bool any = false;
        for (int i = 0; i < 100; ++i, g_time += 50) any |= p.call(7);
        check("standing before anybody was chosen (loading): nothing", !any && p.gate.chosen() == 0);
    }
    {
        Play p;
        p.choose(7);
        p.call(7);
        g_threadAsked = 0;
        for (int i = 0; i < 1000; ++i) p.call(i % 9);
        check("in a frame that had its tick the game is not asked for the thread", g_threadAsked == 0);
    }
}

// 2026-12-30: the game stood for 1.2 s, a script thread that calls in every 20th frame carried on, and kept the tick for 18 minutes.
static void borrowedCases() {
    for (const bool gone : {false, true}) {
        Play p;
        p.choose(7);
        p.call(7);
        g_time += 1200;
        const bool took = p.call(41);
        int ticks = 0, twice = 0;
        for (int i = 0; i < 1000; ++i) {
            p.next(40);
            int here = 0;
            if (i % 20 == 0) here += p.call(41);
            here += p.call(gone ? 9 : 7);
            here += p.call(gone ? 9 : 7);
            ticks += here, twice += here > 1;
        }
        check(std::string("a rare one carried on in a pause: it does not keep the tick, ") + (gone ? "the old one is gone" : "the old one calls again"),
              took && ticks > 930 && twice == 0 && p.gate.chosen() == (gone ? 9 : 7), number(ticks) + " ticks in 1000 frames, thread " + number(p.gate.chosen()));
    }
    {
        Play p;
        p.choose(7);
        p.call(7);
        g_time += 1200;
        const bool took = p.call(3);
        int ticks = 0;
        for (int i = 0; i < 300; ++i) p.next(40), ticks += p.call(3), p.call(5) ;
        check("... the one that carried on calls in every frame: it stays, and no tick is lost", took && ticks == 300 && p.gate.chosen() == 3, number(ticks));
    }
}

static void jumpCases() {
    for (const int32_t step : {-5000, -1, -900, 500000}) {
        Play p;
        p.choose(7);
        p.call(7);
        p.frame += step, g_time += 16;
        bool other = false, own = true;
        for (int i = 0; i < 29; ++i, p.next()) other |= p.call(3);
        own = p.call(7);
        check("the counter jumps by " + number(step) + ": that is no loss of the chosen one", !other && own && p.gate.chosen() == 7 && g_lines.size() == 1);
    }
    {
        Play p;
        for (int i = 0; i < 30; ++i, p.next()) p.call(7);
        p.frame -= 800;
        bool early = false;
        for (int i = 0; i < 29; ++i, p.next()) early |= p.call(7);
        check("a jump back during the first count: the window moves along", !early && p.gate.chosen() == 0);
        for (int i = 0; i < 3; ++i, p.next()) p.call(7);
        check("... and ends after its 60 frames", p.gate.chosen() == 7);
    }
    {
        Play p;
        p.choose(7);
        p.frame = INT32_MAX - 2;
        for (int i = 0; i < 3; ++i, g_time += 16) p.call(7), p.frame = i == 2 ? INT32_MIN : p.frame + 1;
        check("the largest and the smallest number", p.call(7) && p.gate.chosen() == 7);
    }
}

static void twoThreadCases() {
    {
        Play p;
        p.choose(7);
        p.call(7);
        p.next();
        g_thread = 7;
        const bool first = p.gate.ask(p.frame);
        p.next();
        g_thread = 7;
        const bool during = p.gate.ask(p.frame);
        g_time += 5000;
        g_thread = 3;
        const bool other = p.gate.ask(p.frame);
        p.gate.done();
        g_thread = 7;
        check("never two ticks at once, also in a new frame and after a long time", first && !during && !other && p.gate.ask(p.frame));
        p.gate.done();
    }
    // Two threads of Windows call at the same moment, again and again: the chosen one's tick must never get lost to the other's call.
    Play p;
    p.choose(7);
    constexpr int kFrames = 20000;
    std::atomic<int> round{0}, back{0}, inside{0}, lost{0}, twice{0}, wrong{0};
    const auto caller = [&](int thread) {
        g_thread = thread;
        for (int i = 1; i <= kFrames; ++i) {
            while (round.load() < i) YieldProcessor();
            const bool yes = p.gate.ask(p.frame);
            if (yes) {
                if (++inside != 1) ++twice;
                if (thread != 7) ++wrong;
                --inside;
                p.gate.done();
            } else if (thread == 7) ++lost;
            ++back;
        }
    };
    std::thread a(caller, 7), b(caller, 3), c(caller, 4);
    for (int i = 1; i <= kFrames; ++i) {
        p.next();
        round = i;
        while (back.load() < 3 * i) YieldProcessor();
    }
    a.join(), b.join(), c.join();
    check("two others call at the same moment: the chosen one always gets its tick", lost == 0, number(lost) + " lost");
    check("... and nobody else gets one, nor two at once", wrong == 0 && twice == 0);

    // The pause is taken over by several at the same moment: only one may.
    Play q;
    q.choose(7);
    q.call(7);
    round = 0, back = 0;
    std::atomic<int> took{0};
    int most = 0, least = 9;
    const auto taker = [&](int thread) {
        g_thread = thread;
        for (int i = 1; i <= 2000; ++i) {
            while (round.load() < i) YieldProcessor();
            if (q.gate.ask(q.frame)) ++took, q.gate.done();
            ++back;
        }
    };
    std::thread d(taker, 11), e(taker, 12);
    for (int i = 1; i <= 2000; ++i) {
        // 11 and 12 in turn have been silent for more than a second, a third one has the tick
        g_time += 1500;
        took = 0, round = i;
        while (back.load() < 2 * i) YieldProcessor();
        most = std::max(most, took.load()), least = std::min(least, took.load());
    }
    d.join(), e.join();
    check("two threads want to carry on at the same moment: exactly one does", most == 1 && least == 1, number(least) + " to " + number(most));
}

static void playCases() {  // a long time with chance: what must hold whatever happens
    std::mt19937 dice(20261223);
    Play p;
    int ticks = 0, wrong = 0, twice = 0, ticked = 0, lastChosen = 0;
    int64_t silent = 0, longest = 0;
    for (int i = 0; i < 60000; ++i) {
        if (i % 5000 == 4999) lastChosen = 0;
        p.next(1 + dice() % 60);
        int here = 0;
        for (int calls = dice() % 12; calls; --calls) {
            const int thread = 1 + static_cast<int>(dice() % 6);
            if (i / 5000 % 6 + 1 == thread) continue;  // one of them sleeps, in turn
            const bool yes = p.call(thread);
            here += yes, wrong += yes && thread != p.gate.chosen();
        }
        ticks += here, twice += here > 1, ticked += here > 0;
        silent = here ? 0 : silent + 1, longest = std::max(longest, silent);
        if (p.gate.chosen()) lastChosen = p.gate.chosen();
    }
    check("60,000 frames by chance: no frame with two ticks, none from another thread", twice == 0 && wrong == 0, number(twice) + ", " + number(wrong));
    check("... and never longer than about 120 frames without one", longest <= 130 && ticks > 30000, number(longest) + ", " + number(ticks));
}

// ---- where the frame number lies ---------------------------------------------------------------------------------------------------------
static uint8_t* g_game = nullptr;
constexpr size_t kGame = 0x3000;
static void counterCases() {
    g_game = static_cast<uint8_t*>(VirtualAlloc(nullptr, kGame, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    uint8_t* const handler = g_game + 0x100;
    uint8_t* const function = g_game + 0x1000;
    const auto put = [&](int32_t toFunction, int32_t toNumber) {
        std::fill(g_game, g_game + kGame, static_cast<uint8_t>(0x90));
        handler[0x0E] = 0xE8, std::memcpy(handler + 0x0F, &toFunction, 4);
        function[0] = 0x8B, function[1] = 0x05, std::memcpy(function + 2, &toNumber, 4), function[6] = 0xC3;
    };
    const auto look = [&] { return frameCounterOf(reinterpret_cast<NativeHandler>(handler)); };
    const int32_t toFunction = static_cast<int32_t>(function - (handler + 0x13)), toNumber = 0x2000 - (0x1000 + 6);
    put(toFunction, toNumber);
    check("frame number: found through the handler", look() == reinterpret_cast<const int32_t*>(g_game + 0x2000));
    std::string wrong;
    for (const int at : {0x100 + 0x0E, 0x1000, 0x1001, 0x1006}) {
        put(toFunction, toNumber);
        ++g_game[at];
        if (look()) wrong += " " + number(at);
    }
    check("frame number: one other byte in the code, and the native is asked", wrong.empty(), wrong);
    put(toFunction, toNumber + 1);
    check("frame number: not at a crooked address", !look());
    put(toFunction, 0x100000);
    check("frame number: not outside of the game", !look());
    put(0x7000000, toNumber);
    check("... nor the function", !look());
    check("... nor without a handler", !frameCounterOf(nullptr));
    VirtualFree(g_game, 0, MEM_RELEASE);
    g_game = nullptr;
}

static void wayCases() {  // hook/way_count.h
    static vinco::WayCount w;
    check("ways: nobody called: nothing", w.take(1000).calls == 0);
    for (int f = 0; f < 100; ++f) {
        w.came(f, 7, 1000 + f * 16), w.came(f, 7, 1000 + f * 16);
        if (f % 4 == 0) w.came(f, 9, 1000 + f * 16);
    }
    auto s = w.take(1000 + 99 * 16 + 500);
    check("ways: calls, frames, and the thread that comes in all of them", s.calls == 225 && s.frames == 100 && s.threads == 2 && s.best == 7 && s.bestFrames == 100, number(s.calls) + " in " + number(s.frames));
    check("ways: the silence counts up to the report", s.silent == 500, number(static_cast<int>(s.silent)));
    w.came(200, 0, 5000);
    s = w.take(5000);
    check("ways: from the beginning again; a call without a script thread counts, but for nobody", s.calls == 1 && s.frames == 1 && s.threads == 0 && s.bestFrames == 0);
    for (int i = 1; i <= 80; ++i) w.came(300, i, 6000);
    s = w.take(6000);
    check("ways: more threads than there is room for", s.full && s.threads == vinco::WayCount::kMost && s.calls == 80);
    std::vector<std::thread> all;
    for (int t = 1; t <= 4; ++t) all.emplace_back([t] { for (int f = 0; f < 5000; ++f) w.came(f, t, 7000); });
    for (auto& t : all) t.join();
    s = w.take(7000);
    check("ways: from four threads at once no call is lost", s.calls == 20000 && s.threads == 4 && s.bestFrames == 5000, number(s.calls));
}
int main() {
    wayCases();
    choiceCases();
    lossCases();
    gapCases();
    pauseCases();
    borrowedCases();
    jumpCases();
    twoThreadCases();
    playCases();
    counterCases();
    return vtest::finish("gatetest");
}

// ---- the rest of the hook: only here so that ticks.cpp links -------------------------------------------------------------------------------
namespace vinco {
void say(const char* format, ...) {
    char line[1024];
    va_list values;
    va_start(values, format);
    std::vsnprintf(line, sizeof line, format, values);
    va_end(values);
    g_lines.push_back(line);
}
uint8_t* gameBase() { return g_game; }
uint64_t gameSize() { return kGame; }
bool knownBuild() { return false; }
bool readMemory(const void* from, void* to, size_t bytes) { return std::memcpy(to, from, bytes), true; }
NativeHandler handlerOf(uint64_t) { return nullptr; }
const std::wstring& homeFolder() { static const std::wstring none; return none; }
void bindOriginal(uint64_t, NativeHandler) {}
uint32_t lockDepth() { return 0; }
void giveLockBack(uint32_t, const char*) {}
Detours& detours() { std::abort(); }
void keepCrashFilter() {}
bool reloadIfAsked(uint32_t) { return false; }
void tasks::tick() {}
void parts::decide() {}
void watchTick() {}
void overlay::beginTick() {}
void overlay::drawNotices() {}
void overlay::endTick() {}
void input::endTick() {}
void pollKeys() {}
void runScripts() {}
void lookForLateHook() {}
}  // namespace vinco
