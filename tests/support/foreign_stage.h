// A hook for the tests of plugins made for other loaders: scripts run as fibers, one tick at a time, and what is asked of it is written down.
// For one file of a test program.
#pragma once
#include <windows.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "hook_table.h"

namespace vtest::stage {

struct Script { VincoScriptFn main; void* fiber = nullptr; uint64_t wake = 0; };
inline std::vector<std::unique_ptr<Script>> g_scripts;
inline Script* g_current = nullptr;
inline void* g_main = nullptr;
inline std::mutex g_guard;
inline std::vector<std::string> g_lines;
inline std::vector<VincoArea> g_fills;
inline std::vector<std::string> g_texts;
inline std::vector<uint64_t> g_natives;
inline VincoKeyFn g_keys = nullptr;
inline int g_wrongPlace = 0, g_tickets = 0;

inline void CALLBACK body(void* with) {
    static_cast<Script*>(with)->main();
    for (;;) SwitchToFiber(g_main);
}
inline bool onScript() { return g_current && GetCurrentFiber() == g_current->fiber; }
inline void hookWait(uint32_t ms) {
    if (!onScript()) { ++g_wrongPlace; return; }
    g_current->wake = GetTickCount64() + ms;
    SwitchToFiber(g_main);
}
inline void tick(int times = 1) {
    for (; times > 0; --times) {
        g_fills.clear(), g_texts.clear();
        for (size_t i = 0, n = g_scripts.size(); i < n; ++i) {
            Script* const s = g_scripts[i].get();
            if (GetTickCount64() < s->wake) continue;
            if (!s->fiber) s->fiber = CreateFiberEx(64 * 1024, 1024 * 1024, FIBER_FLAG_FLOAT_SWITCH, body, s);
            g_current = s;
            SwitchToFiber(s->fiber);
            g_current = nullptr;
        }
        Sleep(2);
    }
}
template <class Done> bool until(Done done, int ms = 8000) {
    for (const uint64_t end = GetTickCount64() + static_cast<uint64_t>(ms); GetTickCount64() < end;) {
        tick();
        if (done()) return true;
    }
    return false;
}
inline VincoHook makeTable() {
    VincoHook h = vtest::makeHook();
    h.addScript = [](VincoScriptFn main) { g_scripts.push_back(std::make_unique<Script>(Script{main})); return 1; };
    h.wait = hookWait;
    h.callNative = [](uint64_t id, const uint64_t*, int, uint64_t* result, uint32_t*) -> int {
        std::memset(result, 0, 128);
        if (!onScript()) return VINCO_CALL_NOT_HERE;
        g_natives.push_back(id), result[0] = 0xABC;
        return VINCO_CALL_DONE;
    };
    h.addKeys = [](VincoKeyFn f) { g_keys = f; };
    h.fill = [](const VincoArea* a, uint32_t) { if (!onScript()) ++g_wrongPlace; g_fills.push_back(*a); };
    h.text = [](const char* t, float, float, const VincoTextLook*) { g_texts.push_back(t); };
    h.log = [](const char* t) { const std::lock_guard<std::mutex> hold(g_guard); g_lines.push_back(t); };
    h.startVehicle = [](uint64_t, const float*, float) -> uint32_t { return static_cast<uint32_t>(++g_tickets); };
    h.taskState = [](uint32_t, VincoRef* out) { static int asked; if (++asked % 3) return 1; *out = {0xCA5, 1}; return 2; };
    return h;
}
inline int count(const std::string& part) {
    const std::lock_guard<std::mutex> hold(g_guard);
    return static_cast<int>(std::count_if(g_lines.begin(), g_lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}
inline int lineOf(const std::string& part) {
    const std::lock_guard<std::mutex> hold(g_guard);
    for (size_t i = 0; i < g_lines.size(); ++i) if (g_lines[i].find(part) != std::string::npos) return static_cast<int>(i);
    return -1;
}
inline std::string log() {
    const std::lock_guard<std::mutex> hold(g_guard);
    std::string all;
    for (const auto& l : g_lines) all += "\n      " + l;
    return all;
}

}  // namespace vtest::stage
