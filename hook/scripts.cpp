// The plugins' scripts: each one a function that runs for ever and gives the frame back with wait().
//
// A script runs in a fiber of its own on the thread of the running tick, and that may be another one in the next tick. So nothing here (and
// nothing in a plugin) may keep what it read from the thread's own storage over a wait: hook and plugins are built with /GT.
// Fibers are made and deleted only between two turns, never inside one.
#include "scripts.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <vector>

#include "crash.h"
#include "guard_start.h"

namespace vinco {
namespace {
constexpr SIZE_T kStackAtOnce = 64 * 1024, kStackAtMost = 4 * 1024 * 1024;
constexpr int kMostEnds = 50;  // lines and notices about scripts of one plugin that returned, and as many about its errors

struct Script {
    VincoScriptFn main = nullptr;
    HMODULE plugin = nullptr;
    void* fiber = nullptr;  // made at its first turn
    uint64_t wake = 0;
    bool ended = false, faulted = false, told = false;
    Fault fault;
};

SRWLOCK g_lock = SRWLOCK_INIT;                    // of the list, never held during a turn
std::vector<std::unique_ptr<Script>> g_scripts;   // in the order they were added
std::vector<Script*> g_turns;                     // of the running tick; kept for its memory
std::atomic<void*> g_running{nullptr};            // the fiber whose turn it is
Script* g_current = nullptr;
void* g_tickFiber = nullptr;

// How often it was told that scripts of a plugin ended. Errors are counted by themselves: work that is done and returns must not use up the line
// about the script that dies. It goes with the plugin's scripts, so after a reload the count begins anew.
struct Ends {
    HMODULE plugin;
    int returned = 0, faulted = 0;
};
std::vector<Ends> g_ends;

std::string nameOf(HMODULE plugin) {
    std::wstring path(512, L'\0');
    path.resize(GetModuleFileNameW(plugin, path.data(), static_cast<DWORD>(path.size())));
    return utf8Of(std::wstring_view(path).substr(path.find_last_of(L'\\') + 1));
}

void runMain(Script* s) {
    __try {
        s->main();
    } __except (keepFault(GetExceptionInformation(), &s->fault)) {
        s->faulted = true;
    }
}
void CALLBACK body(void* parameter) {
    Script* const s = static_cast<Script*>(parameter);
    runMain(s);
    s->ended = true;
    for (;;) SwitchToFiber(g_tickFiber);  // it never comes back: the tick deletes this fiber
}

void* thisFiber() {  // the game's thread becomes a fiber at its first tick and stays one
    return IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
}

void tellEnd(const Script& s) {
    auto ends = std::find_if(g_ends.begin(), g_ends.end(), [&](const Ends& e) { return e.plugin == s.plugin; });
    if (ends == g_ends.end()) ends = g_ends.insert(ends, {s.plugin});
    int& told = s.faulted ? ends->faulted : ends->returned;
    if (told == kMostEnds) return;  // a plugin may add one in every tick that ends at once
    ++told;
    const std::string name = nameOf(s.plugin);
    char why[512] = "its function returned";
    if (s.faulted) {
        PlainText line(why, sizeof why);
        tellFault(s.fault, line);
    }
    say("script: one of %s has ended and is gone until the next reload (Insert): %s%s", name.c_str(), why,
        told < kMostEnds ? "" : s.faulted ? " (no more lines about errors in its scripts)" : " (no more lines about scripts of it that return)");
    const std::string shown = name.substr(0, name.find_last_of('.'));
    overlay::notify(s.faulted ? inLanguage(("A script of " + shown + " has stopped because of an error. Insert starts it again.").c_str(),
                                           ("Ein Skript von " + shown + " hat wegen eines Fehlers aufgehört. Einfg startet es neu.").c_str(),
                                           ("Un script de " + shown + " se ha detenido por un error. Insert lo inicia de nuevo.").c_str())
                              : inLanguage(("A script of " + shown + " has ended. Insert starts it again.").c_str(),
                                           ("Ein Skript von " + shown + " ist zu Ende. Einfg startet es neu.").c_str(),
                                           ("Un script de " + shown + " ha terminado. Insert lo inicia de nuevo.").c_str()));
}

// Takes scripts out of the list and deletes their fibers. What such a script had on its stack is not cleaned up.
template <class Which>
void remove(Which which) {
    std::vector<std::unique_ptr<Script>> gone;
    AcquireSRWLockExclusive(&g_lock);
    const auto from = std::stable_partition(g_scripts.begin(), g_scripts.end(), [&](const std::unique_ptr<Script>& s) { return !which(*s); });
    std::move(from, g_scripts.end(), std::back_inserter(gone));
    g_scripts.erase(from, g_scripts.end());
    ReleaseSRWLockExclusive(&g_lock);
    for (const auto& s : gone)
        if (s->fiber) DeleteFiber(s->fiber);
}
}  // namespace

bool inScript() {
    void* const running = g_running.load(std::memory_order_acquire);
    return running && GetCurrentFiber() == running;
}

int addScript(VincoScriptFn main) {
    HMODULE plugin = nullptr;
    if (!main || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                     reinterpret_cast<LPCWSTR>(main), &plugin))
        return 0;
    auto script = std::make_unique<Script>();
    script->main = main, script->plugin = plugin;
    AcquireSRWLockExclusive(&g_lock);
    g_scripts.push_back(std::move(script));
    ReleaseSRWLockExclusive(&g_lock);
    return 1;
}

void wait(uint32_t ms) {
    if (!inScript()) return;
    g_current->wake = GetTickCount64() + ms;
    SwitchToFiber(g_tickFiber);
}

void endScriptsOf(HMODULE plugin) {
    remove([&](const Script& s) { return s.plugin == plugin; });
    g_ends.erase(std::remove_if(g_ends.begin(), g_ends.end(), [&](const Ends& e) { return e.plugin == plugin; }), g_ends.end());
}

void runScripts() {
    AcquireSRWLockShared(&g_lock);
    g_turns.clear();
    for (const auto& s : g_scripts) g_turns.push_back(s.get());
    ReleaseSRWLockShared(&g_lock);
    if (g_turns.empty()) return;

    g_tickFiber = thisFiber();
    if (!g_tickFiber) {
        static bool told = false;
        if (!told) say("script: this thread cannot run scripts (Windows error %lu)", GetLastError()), told = true;
        return;
    }
    const uint64_t now = GetTickCount64();
    bool anyEnded = false;
    for (Script* const s : g_turns) {
        if (now < s->wake || !mayRun(reinterpret_cast<const void*>(s->main))) continue;
        if (!s->fiber) s->fiber = CreateFiberEx(kStackAtOnce, kStackAtMost, FIBER_FLAG_FLOAT_SWITCH, body, s);
        if (!s->fiber) {  // no memory: again in the next tick
            if (!s->told) say("script: one of %s cannot start yet (Windows error %lu)", nameOf(s->plugin).c_str(), GetLastError()), s->told = true;
            continue;
        }
        g_current = s;
        g_running.store(s->fiber, std::memory_order_release);
        SwitchToFiber(s->fiber);
        g_running.store(nullptr, std::memory_order_release);
        g_current = nullptr;
        if (s->ended) anyEnded = true, tellEnd(*s);
    }
    if (anyEnded) remove([](const Script& s) { return s.ended; });
}

}  // namespace vinco
