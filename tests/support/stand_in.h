// Functions of a test in the place of the game's, in a made-up image of the game:
//     vtest::standIn(image, 0x526E340, &bodyOf);
// The menu compares the first bytes of such a place with menu/game/first_bytes.h and then calls the place itself. Here those very bytes lie
// there, taken from the table, but on a page that may not run. So the call faults before the first of them, and the program goes on in the
// function of the test, with registers and stack as the caller left them: for the caller it is a call like any other. Nobody runs the bytes,
// and the menu knows nothing of all this. A place with other bytes is not called by the menu; a place that nobody stands in for faults as
// it would without us.
#pragma once
#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstring>

#include "../../menu/game/first_bytes.h"

namespace vtest {
namespace stand_in {

struct Pair {
    std::atomic<uint64_t> place{0}, function{0};
};
constexpr int kMost = 64;
inline Pair g_pairs[kMost];  // looked through in the middle of a fault: nothing in here may take memory or a lock
inline std::atomic<int> g_calls{0};

inline LONG CALLBACK goOn(EXCEPTION_POINTERS* e) {
    const EXCEPTION_RECORD& what = *e->ExceptionRecord;
    constexpr ULONG_PTR kToRun = 8;  // the page was wanted to run, not to read or to write
    if (what.ExceptionCode != EXCEPTION_ACCESS_VIOLATION || what.NumberParameters < 2 || what.ExceptionInformation[0] != kToRun) return EXCEPTION_CONTINUE_SEARCH;
    for (const Pair& p : g_pairs) {
        if (p.place != e->ContextRecord->Rip || !p.function) continue;
        e->ContextRecord->Rip = p.function;
        ++g_calls;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace stand_in

// Who is called there from now on; null: nobody. False: too many of them. The page has to be one that may not run.
inline bool standAt(const void* place, const void* function) {
    using namespace stand_in;
    static void* const watch = AddVectoredExceptionHandler(1, &goOn);
    if (!watch) return false;
    const uint64_t at = reinterpret_cast<uint64_t>(place);
    Pair* free = nullptr;
    for (Pair& p : g_pairs) {
        if (p.place == at) return p.function = reinterpret_cast<uint64_t>(function), true;
        if (!free && !p.place) free = &p;
    }
    if (!free) return false;
    free->function = reinterpret_cast<uint64_t>(function), free->place = at;
    return true;
}
template <class R, class... A>
bool standAt(const void* place, R (*function)(A...)) { return standAt(place, reinterpret_cast<const void*>(function)); }

// Lays the first bytes of a routine into the made-up image, as the table has them. A byte that is not compared gets a wrong value.
inline uint8_t* putFirstBytes(uint8_t* image, uint32_t id) {
    const vinco::image::Row* const row = vinco::image::rowOf(id);
    if (!row) return nullptr;
    const vinco::image::Code& want = row->build[0].first;
    uint8_t* const at = image + row->build[0].rva;
    if (!VirtualAlloc(at, want.size, MEM_COMMIT, PAGE_READWRITE)) return nullptr;
    for (int i = 0; i < want.size; ++i) at[i] = want.open >> i & 1u ? 0xA5 : want.byte[i];
    return at;
}
template <class R, class... A>
bool standIn(uint8_t* image, uint32_t id, R (*function)(A...)) {
    const uint8_t* const at = putFirstBytes(image, id);
    return at && standAt(at, function);
}
// The image goes: nobody stands in it any more, so that a later one at the same address begins empty.
inline void nobodyIn(const uint8_t* image, std::size_t bytes) {
    const uint64_t from = reinterpret_cast<uint64_t>(image);
    for (stand_in::Pair& p : stand_in::g_pairs)
        if (p.place - from < bytes) p.place = 0, p.function = 0;
}

}  // namespace vtest
