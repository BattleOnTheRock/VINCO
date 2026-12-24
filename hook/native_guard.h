// What a native that faults leaves behind (2026-12-22, VINCO).
//
// Nearly every native handler of this game takes one global, recursive lock at its start and gives it back at its end
// (6,697 of the 6,829 handlers of build 1794606036). VINCOHook catches a fault inside a handler and goes on, but the end
// of the handler never ran: the script thread keeps the lock, every other thread of the game that asks for it waits for
// ever, and about 30 s later the game's own watchdog ends the game. Seen twice with TASK_KNOCKED_OUT (2026-12-19 05:32
// and 2026-12-22 05:55); natives without the lock (GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD) faulted in four sessions
// without harm.
//
// So: read how deep this thread holds the lock before a native runs, and after a caught fault give it back with the
// game's own unlock function until it is as deep as before. The lock and its two functions are not fixed addresses: they
// are read from the handlers themselves and checked byte by byte. Anything that does not match leaves the guard off.
//
// The lock: +0x00 u64: high half = index of the thread that has it (0xFFFFFFFF: nobody), low half = holders and waiters;
// +0x10 u32: how many times that thread took it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace vhguard {

struct Lock {
    uintptr_t object = 0;                  // the lock
    void (*take)(void*) = nullptr;         // the game's functions
    void (*give)(void*) = nullptr;
    uint32_t me = 0xFFFFFFFFu;             // this thread's index, learnt by taking the lock once
    bool ready() const { return object && take && give && me != 0xFFFFFFFFu; }
};

constexpr uint32_t kNobody = 0xFFFFFFFFu;
constexpr int kMostSteps = 64;  // the most that is given back after one fault, in case the count is nonsense

// The index of the thread that has the lock now, kNobody while it is free.
inline uint32_t ownerOf(uintptr_t object) { return static_cast<uint32_t>(*reinterpret_cast<const volatile uint64_t*>(object) >> 32); }

// How often this thread has it, 0 while it is free or somebody else's. Asked before every native: two plain reads. The second one cannot
// be overtaken, because only the thread that has the lock changes the count.
inline uint32_t depthOf(const Lock& l) {
    const bool ours = l.ready() && ownerOf(l.object) == l.me;
    return ours ? *reinterpret_cast<const volatile uint32_t*>(l.object + 0x10) : 0;
}

// Takes the lock once to see which index the game gives this thread. False: the answer makes no sense, guard off.
inline bool learnMe(Lock& l) {
    if (!l.object || !l.take || !l.give) return false;
    void* o = reinterpret_cast<void*>(l.object);
    l.take(o);
    const uint32_t mine = ownerOf(l.object);
    const uint32_t depth = *reinterpret_cast<const volatile uint32_t*>(l.object + 0x10);
    if (mine != kNobody && depth >= 1) l.give(o);
    if (mine == kNobody || depth < 1 || depth > 1000) return false;
    l.me = mine;
    return true;
}

// After a caught fault: back to the depth from before the native. Returns how many times the lock was given back.
// What there is to give back is counted once, so this always ends. It ends early when a step did not lower the count by exactly one: then
// the lock is not what we take it for, or it has gone to another thread, and one more step could take it away from its owner. So the number
// does not say that all is well: depthOf does, asked once more.
inline int unwind(const Lock& l, uint32_t before) {
    const uint32_t found = depthOf(l);  // 0 as well while the guard is not complete or the lock is not ours
    if (found <= before) return 0;
    const uint32_t extra = found - before;
    const int steps = extra < static_cast<uint32_t>(kMostSteps) ? static_cast<int>(extra) : kMostSteps;
    for (int done = 1; done <= steps; ++done) {
        l.give(reinterpret_cast<void*>(l.object));
        if (depthOf(l) != found - static_cast<uint32_t>(done)) return done;
    }
    return steps;
}

// ---- Finding it -----------------------------------------------------------------------------------------------------
// "lea rdi/rsi, [lock]; mov rcx, rdi/rsi; call take" near the start of a handler. `code` is n readable bytes at `at`.
struct Found { uintptr_t object = 0, take = 0; size_t end = 0; };
inline Found lockInHandler(const uint8_t* code, size_t n, uintptr_t at) {
    for (size_t i = 6; i + 15 <= n && i < 0x40; ++i) {
        const bool rdi = code[i] == 0x48 && code[i + 1] == 0x8D && code[i + 2] == 0x3D && code[i + 7] == 0x48 && code[i + 8] == 0x89 && code[i + 9] == 0xF9;
        const bool rsi = code[i] == 0x48 && code[i + 1] == 0x8D && code[i + 2] == 0x35 && code[i + 7] == 0x48 && code[i + 8] == 0x89 && code[i + 9] == 0xF1;
        if ((!rdi && !rsi) || code[i + 10] != 0xE8) continue;
        int32_t a, b;
        memcpy(&a, code + i + 3, 4), memcpy(&b, code + i + 11, 4);
        return {at + i + 7 + static_cast<intptr_t>(a), at + i + 15 + static_cast<intptr_t>(b), i + 15};
    }
    return {};
}
// The start of the two functions in build 1794606036. In `take` the layer may have patched the thread-block read that
// follows byte 18, so only the bytes before it are compared.
constexpr uint8_t kTake[18] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x8B, 0x69, 0x1C, 0x48, 0x8B, 0x19};
constexpr uint8_t kGive[18] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF};
inline bool isTake(const uint8_t* p) { return memcmp(p, kTake, sizeof(kTake)) == 0; }
inline bool isGive(const uint8_t* p) { return memcmp(p, kGive, sizeof(kGive)) == 0; }

// From many handlers: all that take a lock this way must agree on the lock and on the function, and one of them must
// end in the unlock function. `handler(i)` gives the i-th address (0: none), `readable(address, bytes)` says whether the
// bytes may be read.
template <class Handler, class Readable>
bool find(size_t count, Handler handler, Readable readable, Lock& out, int* agreed = nullptr) {
    constexpr size_t kLook = 0x100;
    Lock l;
    uintptr_t take = 0, give = 0;
    int same = 0, other = 0;
    for (size_t i = 0; i < count && same < 256; ++i) {
        const uintptr_t at = handler(i);
        if (!at || !readable(at, kLook)) continue;
        const auto* code = reinterpret_cast<const uint8_t*>(at);
        const Found f = lockInHandler(code, kLook, at);
        if (!f.object || !readable(f.take, sizeof(kTake)) || !isTake(reinterpret_cast<const uint8_t*>(f.take))) continue;
        if (!l.object) l.object = f.object, take = f.take;
        if (f.object != l.object || f.take != take) { ++other; continue; }
        ++same;
        for (size_t j = f.end; !give && j + 5 <= kLook; ++j) {
            if (code[j] != 0xE9 && code[j] != 0xE8) continue;
            int32_t d;
            memcpy(&d, code + j + 1, 4);
            const uintptr_t to = at + j + 5 + static_cast<intptr_t>(d);
            if (readable(to, sizeof(kGive)) && isGive(reinterpret_cast<const uint8_t*>(to))) give = to;
        }
    }
    if (agreed) *agreed = same;
    if (same < 32 || other * 20 > same || !give || !readable(l.object, 0x20) || (l.object & 7)) return false;
    l.take = reinterpret_cast<void (*)(void*)>(take);
    l.give = reinterpret_cast<void (*)(void*)>(give);
    out = l;
    return true;
}
}  // namespace vhguard
