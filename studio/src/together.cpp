#include "together.h"

#include <windows.h>
#include <process.h>

#include <algorithm>
#include <atomic>
#include <exception>
#include <thread>
#include <utility>

#include "memory.h"

namespace studio {
namespace {

constexpr int kMostHelpers = 8;
constexpr unsigned kStack = 128 * 1024;  // about ten times what a thread of ours has used at most; it can still grow

class Hold {
public:
    explicit Hold(SRWLOCK& lock) : lock_(lock) { AcquireSRWLockExclusive(&lock_); }
    ~Hold() { ReleaseSRWLockExclusive(&lock_); }
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;

private:
    SRWLOCK& lock_;
};

}  // namespace

void* startThread(unsigned(__stdcall* body)(void*), void* with) {
    return reinterpret_cast<void*>(_beginthreadex(nullptr, kStack, body, with, 0, nullptr));  // without STACK_SIZE_PARAM_IS_A_RESERVATION the size is what is there at once
}

void behind(void* thread) { SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL); }
void inTurn(void* thread) {
    if (GetThreadPriority(thread) < THREAD_PRIORITY_NORMAL) SetThreadPriority(thread, THREAD_PRIORITY_NORMAL);
}
void waitedFor(void* thread) { SetThreadPriority(thread, THREAD_PRIORITY_ABOVE_NORMAL); }

int helpersHere() { return static_cast<int>(std::min(4u, std::thread::hardware_concurrency() / 4)); }

// The helpers are behind everything else only while this thread does its own share. Before it takes the lock or waits, it pulls them forward:
// one of them may hold the lock, or be in the middle of a piece of work, and wait for a processor.
struct Helpers::Crew {
    struct Helper { Crew* crew; int who; HANDLE thread; };

    SRWLOCK lock = SRWLOCK_INIT;  // holds everything down to `over`
    CONDITION_VARIABLE called = CONDITION_VARIABLE_INIT, left = CONDITION_VARIABLE_INIT;
    unsigned round = 0;
    int inside = 0;               // helpers at work in this round
    bool open = false;            // one that comes later finds nothing to do
    bool over = false;

    const std::function<void(int, int)>* work = nullptr;  // these four change only between two rounds
    int count = 0;
    void* heap = nullptr;         // where the round's work takes its memory from: another one with every model
    std::exception_ptr fault;     // the first one, under faultLock
    SRWLOCK faultLock = SRWLOCK_INIT;
    std::atomic<int> next{0};

    Helper helper[kMostHelpers] = {};
    int started = 0;

    // It outlives the models, so it never lies in the heap of one.
    static void* operator new(size_t bytes) noexcept { return HeapAlloc(GetProcessHeap(), 0, bytes); }
    static void operator delete(void* p) { HeapFree(GetProcessHeap(), 0, p); }

    void run(int who) {
        try {
            for (int i; (i = next.fetch_add(1)) < count;) (*work)(i, who);
        } catch (...) {
            next = count;
            const Hold hold(faultLock);
            if (!fault) fault = std::current_exception();
        }
    }

    static unsigned __stdcall threadMain(void* mine) {
        const Helper& me = *static_cast<Helper*>(mine);
        Crew& crew = *me.crew;
        const Hold hold(crew.lock);
        for (unsigned done = 0; !crew.over;) {
            if (!crew.open || crew.round == done) {
                SleepConditionVariableSRW(&crew.called, &crew.lock, INFINITE, 0);
                continue;
            }
            done = crew.round;
            ++crew.inside;
            ReleaseSRWLockExclusive(&crew.lock);
            useHeap(crew.heap);
            crew.run(me.who);
            useHeap(nullptr);
            AcquireSRWLockExclusive(&crew.lock);
            if (--crew.inside == 0) WakeConditionVariable(&crew.left);
        }
        return 0;
    }

    void begin(int most) {
        {
            const Hold hold(lock);
            ++round;
            open = true;
        }
        for (const int needed = std::min(most, count - 1); started < needed; ++started) {
            Helper& h = helper[started];
            h = {this, started + 1, nullptr};
            h.thread = startThread(&threadMain, &h);
            if (!h.thread) break;  // no memory for one: the next round tries again
        }
        for (int i = 0; i < started; ++i) behind(helper[i].thread);
        WakeAllConditionVariable(&called);
    }

    void end() {
        for (int i = 0; i < started; ++i) waitedFor(helper[i].thread);
        const Hold hold(lock);
        open = false;
        while (inside > 0) SleepConditionVariableSRW(&left, &lock, INFINITE, 0);
    }

    void sendHome() {  // they are pulled forward since end()
        if (!started) return;
        {
            const Hold hold(lock);
            over = true;
        }
        WakeAllConditionVariable(&called);
        HANDLE all[kMostHelpers];
        for (int i = 0; i < started; ++i) all[i] = helper[i].thread;
        WaitForMultipleObjects(static_cast<DWORD>(started), all, TRUE, INFINITE);
        for (int i = 0; i < started; ++i) CloseHandle(all[i]);
        started = 0;
        over = false;
    }
};

Helpers::Helpers(int most) : most_(std::clamp(most, 0, kMostHelpers)), crew_(new Crew) {}
Helpers::~Helpers() { sendHome(); }
void Helpers::sendHome() {
    if (crew_) crew_->sendHome();
}

void Helpers::share(int count, const std::function<void(int, int)>& work) {
    if (!crew_) {
        for (int i = 0; i < count; ++i) work(i, 0);
        return;
    }
    Crew& crew = *crew_;
    crew.work = &work;
    crew.count = count;
    crew.heap = heapHere();
    crew.next = 0;
    crew.begin(most_);
    crew.run(0);
    crew.end();
    if (const std::exception_ptr fault = std::exchange(crew.fault, nullptr)) std::rethrow_exception(fault);
}

}  // namespace studio
