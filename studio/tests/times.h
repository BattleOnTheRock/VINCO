// Times in the module's tests. Other programs may keep the computer busy while a test runs, and in the game the module's threads stand behind the game's own.
#pragma once
#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <thread>
#include <vector>

namespace times {

using Clock = std::chrono::steady_clock;
inline double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

// Measures at least `least` times, and again while it takes longer than `limit`: what is too slow stays too slow, what other programs held up comes through. The best counts.
template <class Measure> double best(double limit, const Measure& measure, int least = 1, double patience = 20000) {
    double out = 1e9;
    int tries = 0;
    for (const auto begin = Clock::now(); tries < least || (out > limit && msSince(begin) < patience); ++tries) {
        if (tries >= least) Sleep(20);
        out = std::min<double>(out, measure());
    }
    return out;
}

// The time this thread itself has worked, in ms: other programs do not count.
inline double ownMs() {
    static const double perMs = [] {
        LARGE_INTEGER second, a, b;
        QueryPerformanceFrequency(&second), QueryPerformanceCounter(&a);
        const unsigned long long before = __rdtsc();
        Sleep(100);
        QueryPerformanceCounter(&b);
        return static_cast<double>(__rdtsc() - before) / (static_cast<double>(b.QuadPart - a.QuadPart) * 1000 / static_cast<double>(second.QuadPart));
    }();
    ULONG64 cycles = 0;
    QueryThreadCycleTime(GetCurrentThread(), &cycles);
    return static_cast<double>(cycles) / perMs;
}

// A Stop that says no and remembers the longest stretch of work, on any thread, between two questions.
class Watch {
public:
    bool operator()() {
        thread_local const Watch* whose = nullptr;
        thread_local int round = 0;
        thread_local double last = 0;
        const double now = ownMs();
        if (whose == this && round == round_) {
            double longest = longest_;
            while (now - last > longest && !longest_.compare_exchange_weak(longest, now - last)) {}
        }
        whose = this, round = round_, last = now;
        return false;
    }
    void begin() { ++round_, longest_ = 0, (*this)(); }
    double end() { return (*this)(), longest_; }  // also counts what came after the last question

private:
    std::atomic<int> round_{0};
    std::atomic<double> longest_{0};
};

// While it lives, the computer is as full as a game may make it: this process has only `processors` of them, and on each a thread of usual priority never rests.
// A thread below normal then waits 200 ms for a moment of work. The caller is above them, so what it measures is the module and not its own waiting.
// The whole process is above other programs for as long: a compiler beside this test must not decide how long the module takes. Keep it short.
class FullComputer {
public:
    explicit FullComputer(int processors = 2) {
        DWORD_PTR system = 0, some = 0;
        GetProcessAffinityMask(GetCurrentProcess(), &before_, &system);
        for (DWORD_PTR left = before_; left && processors > 0; left &= left - 1, --processors) some |= left & (~left + 1), ++count_;
        SetProcessAffinityMask(GetCurrentProcess(), some);
        class_ = GetPriorityClass(GetCurrentProcess());
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
        priority_ = GetThreadPriority(GetCurrentThread());
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        for (int i = 0; i < count_; ++i)
            busy_.emplace_back([this] {
                SetThreadPriorityBoost(GetCurrentThread(), TRUE);
                for (volatile unsigned x = 0; !over_; x = x + 1) {}
            });
    }
    ~FullComputer() {
        over_ = true;
        for (std::thread& t : busy_) t.join();
        SetThreadPriority(GetCurrentThread(), priority_);
        SetPriorityClass(GetCurrentProcess(), class_);
        SetProcessAffinityMask(GetCurrentProcess(), before_);
    }
    FullComputer(const FullComputer&) = delete;
    FullComputer& operator=(const FullComputer&) = delete;

private:
    DWORD_PTR before_ = 0;
    DWORD class_ = 0;
    int count_ = 0, priority_ = 0;
    std::atomic<bool> over_{false};
    std::vector<std::thread> busy_;
};

// Bytes of this thread's stack that are there below the caller, without asking the system for more.
inline size_t stackThere() {
    char here = 0;
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(&here, &m, sizeof m)) return 0;
    // from its far end: what is only reserved, the page that tells the system to add one, what is there
    for (char* at = static_cast<char*>(m.AllocationBase); VirtualQuery(at, &m, sizeof m); at += m.RegionSize)
        if (&here < at + m.RegionSize) return static_cast<size_t>(&here - at);
    return 0;
}

}  // namespace times
