// Puts a step into the trail of the hook (hook/crash.cpp), from any thread. The words are in fault_steps.h; anything else is dropped here, so
// a place that builds its step wrongly leaves nothing behind. With a hook that has no trail yet nothing happens.
#pragma once
#include <windows.h>

#include <mutex>
#include <string>

#include "../sdk/vinco/calls.h"
#include "fault_guard.h"
#include "fault_steps.h"

namespace vhfault {

inline FixedRows g_fixedRows;  // the rows of the menu's own tabs, filled while the menu is built (redesign_view.inc)

// SHOWN: the row's label, for the crash report on this PC; it goes no further than that.
inline void step(const std::string& word, const char* shown = nullptr) {
    static std::mutex one;
    static SameStep same;
    if (!isStep(word)) return;
    {
        const std::lock_guard<std::mutex> hold(one);
        if (same.again(word, GetTickCount64())) return;
    }
    ::noteStep(word.c_str(), shown);
}

}  // namespace vhfault
