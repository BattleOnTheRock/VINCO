// The guard for natives that fault (hook/native_guard.h) without the game: a stand-in lock with the game's layout and
// rules, a handler that faults with the lock taken, another thread that waits for the lock, and the search for the
// lock in made-up handler code.
#include <windows.h>

#include <atomic>
#include <cstring>
#include <initializer_list>
#include <thread>
#include <vector>

#include "../hook/native_guard.h"
#include "support/check.h"

namespace {
// The game's lock: high half the owner, low half holders and waiters, +0x10 how often the owner took it.
struct alignas(16) FakeLock {
    std::atomic<uint64_t> state{0xFFFFFFFF00000000ull};
    uint64_t pad = 0;
    uint32_t depth = 0, a = 0, b = 0, spin = 0;
};
thread_local uint32_t t_index = 0;
std::atomic<uint32_t> g_nextIndex{7};
void fakeTake(void* p) {
    auto* l = static_cast<FakeLock*>(p);
    if (!t_index) t_index = g_nextIndex++;
    if ((l->state.load() >> 32) == t_index) { ++l->depth; return; }
    for (;;) {
        uint64_t none = 0xFFFFFFFF00000000ull;
        if (l->state.compare_exchange_strong(none, (uint64_t(t_index) << 32) + 1)) break;
        Sleep(0);
    }
    l->depth = 1;
}
void fakeGive(void* p) {
    auto* l = static_cast<FakeLock*>(p);
    if (--l->depth) return;
    l->state = 0xFFFFFFFF00000000ull;
}
FakeLock g_lock;
int faultingHandler(int times) {  // takes the lock and reads address 0x650, as TASK_KNOCKED_OUT does with no AI component
    __try {
        for (int i = 0; i < times; ++i) fakeTake(&g_lock);
        volatile int* nothing = reinterpret_cast<int*>(0x650);
        const int v = *nothing;
        for (int i = 0; i < times; ++i) fakeGive(&g_lock);
        return v;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}
bool othersGetIt(DWORD ms) {  // does another thread get the lock within this time?
    std::atomic<bool> got{false}, stop{false};
    std::thread t([&] {
        t_index = g_nextIndex++;
        const ULONGLONG end = GetTickCount64() + ms;
        while (GetTickCount64() < end && !stop) {
            uint64_t none = 0xFFFFFFFF00000000ull;
            if (g_lock.state.compare_exchange_strong(none, (uint64_t(t_index) << 32) + 1)) {
                got = true;
                g_lock.state = 0xFFFFFFFF00000000ull;
                break;
            }
            Sleep(1);
        }
    });
    t.join();
    return got;
}

// Machine code for the made-up game. All places are offsets in its image.
struct Assembler {
    std::vector<uint8_t>& image;
    size_t at;
    void put(std::initializer_list<uint8_t> bytes) { for (const uint8_t b : bytes) image.at(at++) = b; }
    void distance(size_t target) {  // the signed 32 bits an instruction ends with, counted from that end
        const auto way = static_cast<uint32_t>(target - (at + 4));
        for (int shift = 0; shift < 32; shift += 8) image.at(at++) = static_cast<uint8_t>(way >> shift);
    }
};
// A native handler that has the lock during its work. The address of the lock is kept in rdi or in rsi; the lock is given back with a call,
// or with a jump as the last instruction.
enum class Keeps { rdi, rsi };
void makeHandler(std::vector<uint8_t>& m, size_t at, size_t lock, size_t take, size_t give, bool callsGive, Keeps where = Keeps::rdi) {
    const bool rdi = where == Keeps::rdi;
    const auto lockIntoRcx = [&](Assembler& a) { a.put({0x48, 0x89, static_cast<uint8_t>(rdi ? 0xF9 : 0xF1)}); };  // mov rcx, rdi/rsi
    Assembler a{m, at};
    a.put({0x53, 0x57, 0x56});              // push rbx, rdi, rsi
    a.put({0x48, 0x83, 0xEC, 0x20});        // sub rsp, 20h
    a.put({0x48, 0x89, 0xCB});              // mov rbx, rcx: the call's block
    a.put({0x48, 0x8D, static_cast<uint8_t>(rdi ? 0x3D : 0x35)}), a.distance(lock);  // lea rdi/rsi, [lock]
    lockIntoRcx(a);
    a.put({0xE8}), a.distance(take);        // call take
    a.put({0x48, 0x8B, 0x43, 0x08});        // mov rax, [rbx+8]: the result cells
    a.put({0x48, 0x83, 0x20, 0x00});        // and qword ptr [rax], 0
    lockIntoRcx(a);
    if (callsGive) a.put({0xE8}), a.distance(give);  // call give
    a.put({0x48, 0x83, 0xC4, 0x20});        // add rsp, 20h
    a.put({0x5E, 0x5F, 0x5B});              // pop rsi, rdi, rbx
    if (callsGive) a.put({0xC3});           // ret
    else a.put({0xE9}), a.distance(give);   // jmp give
}

// Functions that do not do what the guard expects of them.
int g_gives = 0;
void giveNothing(void*) { ++g_gives; }
void giveAndCount(void* p) { ++g_gives, fakeGive(p); }
void giveToAnother(void* p) {  // gives it back to the end, and at once another thread has it, three times
    ++g_gives;
    auto* l = static_cast<FakeLock*>(p);
    l->state = (uint64_t{99} << 32) + 1, l->depth = 3;
}
void giveTwo(void* p) { ++g_gives, static_cast<FakeLock*>(p)->depth -= 2; }
}  // namespace

int main() {
    vhguard::Lock l;
    l.object = reinterpret_cast<uintptr_t>(&g_lock), l.take = fakeTake, l.give = fakeGive;
    check("before the thread's index is known nothing is touched", !l.ready() && vhguard::unwind(l, 0) == 0);
    check("the thread's index is learnt from the lock", vhguard::learnMe(l) && l.me == t_index && l.ready());
    check("after learning the lock is free again", vhguard::depthOf(l) == 0 && othersGetIt(200));

    // Without the guard: the fault leaves the lock with this thread, the others wait for ever (the crash of 2026-12-22).
    check("a fault in a native leaves the lock taken", faultingHandler(1) == static_cast<int>(0xC0000005) && vhguard::depthOf(l) == 1);
    check("another thread does not get it", !othersGetIt(200));
    check("the guard gives it back", vhguard::unwind(l, 0) == 1 && vhguard::depthOf(l) == 0);
    check("another thread gets it again", othersGetIt(200));

    // Taken twice inside, and already taken once by the script that called us: only what the native took is given back.
    fakeTake(&g_lock);
    const uint32_t before = vhguard::depthOf(l);
    faultingHandler(2);
    check("the depth from before the native is kept", before == 1 && vhguard::depthOf(l) == 3 && vhguard::unwind(l, before) == 2 && vhguard::depthOf(l) == 1);
    fakeGive(&g_lock);

    // Somebody else has the lock: not ours to give back.
    std::atomic<bool> held{false}, done{false};
    std::thread other([&] { t_index = 99; fakeTake(&g_lock); held = true; while (!done) Sleep(1); fakeGive(&g_lock); });
    while (!held) Sleep(1);
    check("another thread's lock is left alone", vhguard::depthOf(l) == 0 && vhguard::unwind(l, 0) == 0 && (g_lock.state >> 32) == 99);
    done = true;
    other.join();

    // A lock that does not go down as it should: the guard stops, it neither turns for ever nor touches what is not ours any more.
    const auto stopsAfter = [&](void (*give)(void*), uint32_t times, uint32_t from) {
        g_gives = 0;
        for (uint32_t i = 0; i < times; ++i) fakeTake(&g_lock);
        vhguard::Lock odd = l;
        odd.give = give;
        const int said = vhguard::unwind(odd, from);
        const int called = g_gives;
        g_lock.depth = 0, g_lock.state = 0xFFFFFFFF00000000ull;
        return said == called ? said : -1;
    };
    check("a function that gives nothing back is called once", stopsAfter(giveNothing, 5, 0) == 1);
    check("a function that gives two back at once is called once", stopsAfter(giveTwo, 5, 0) == 1);
    check("another thread that takes the lock in between keeps it", stopsAfter(giveToAnother, 3, 0) == 1);
    check("ten levels, down to three", stopsAfter(giveAndCount, 10, 3) == 7);
    check("a count that is nonsense: 64 steps and no more", stopsAfter(giveAndCount, 5000, 0) == vhguard::kMostSteps);
    check("not deeper than before: nothing is given back", stopsAfter(giveAndCount, 2, 2) == 0 && stopsAfter(giveAndCount, 2, 3) == 0);
    check("a free lock has no owner", vhguard::ownerOf(l.object) == vhguard::kNobody && vhguard::depthOf(l) == 0);

    // The search: 40 handlers that agree, some without the lock.
    std::vector<uint8_t> m(0x40000, 0xCC);
    const size_t lock = 0x30000, take = 0x20000, give = 0x20100;
    memcpy(&m[take], vhguard::kTake, sizeof(vhguard::kTake));
    memcpy(&m[give], vhguard::kGive, sizeof(vhguard::kGive));
    std::vector<uintptr_t> at;
    const auto base = reinterpret_cast<uintptr_t>(m.data());
    for (size_t i = 0; i < 60; ++i) {
        if (i % 3 != 2) makeHandler(m, i * 0x200, lock, take, give, i % 2 != 0, i % 4 < 2 ? Keeps::rdi : Keeps::rsi);
        at.push_back(base + i * 0x200);
    }
    auto readable = [&](uintptr_t p, size_t n) { return p >= base && p + n <= base + m.size(); };
    auto handler = [&](size_t i) { return at[i]; };
    for (const Keeps where : {Keeps::rdi, Keeps::rsi}) {
        const size_t apart = 0x38000;  // no handler of the list
        makeHandler(m, apart, lock, take, give, true, where);
        const vhguard::Found one = vhguard::lockInHandler(&m[apart], 0x100, base + apart);
        check(where == Keeps::rdi ? "a handler that keeps the lock's address in rdi is read" : "... and one that keeps it in rsi",
              one.object == base + lock && one.take == base + take && one.end > 0x10 && one.end < 0x40);
    }
    vhguard::Lock f;
    int agreed = 0;
    const auto found = [&] {
        return vhguard::find(at.size(), handler, readable, f, &agreed) && agreed == 40 && f.object == base + lock &&
               reinterpret_cast<uintptr_t>(f.take) == base + take && reinterpret_cast<uintptr_t>(f.give) == base + give;
    };
    check("the lock and its functions are found in the handlers", found());
    for (const bool calls : {true, false}) {
        for (size_t i = 0; i < 60; ++i)
            if (i % 3 != 2) makeHandler(m, i * 0x200, lock, take, give, calls, i % 2 ? Keeps::rdi : Keeps::rsi);
        f = {}, agreed = 0;
        check(calls ? "... when all give it back with a call" : "... and when all do it with a jump", found());
    }
    m[give + 4] ^= 1;  // another build: the unlock function looks different
    vhguard::Lock none;
    check("a different unlock function: the guard stays off", !vhguard::find(at.size(), handler, readable, none) && !none.object);
    m[give + 4] ^= 1, m[take + 3] ^= 1;
    check("a different lock function: the guard stays off", !vhguard::find(at.size(), handler, readable, none));
    m[take + 3] ^= 1;
    check("too few handlers: the guard stays off", !vhguard::find(20, handler, readable, none));
    return vtest::finish("nativeguardtest");
}
