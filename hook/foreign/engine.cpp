// The engine: loading plugins made for other loaders, giving their code its turns, and taking them away again.
//
// The hook knows one plugin here, this DLL. Its dispatcher is a script of the hook and calls what the plugins registered; each script of a plugin
// runs in a script of the hook, too (a "slot"), so natives and waiting work as everywhere. A plugin's code is called only behind a guard, and what
// faults three times is switched off. Against code that never comes back, or that damages the game's memory, there is no guard: the player is told so.
// old names on purpose, whole file: it names the loaders those mods were made for
#include "core.h"

#include <intrin.h>
#include <malloc.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "../../menu/foreign_files.h"
#include "../../menu/foreign_online.h"
#include "../../menu/luanatives.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace vinco::foreign {
const VincoHook* g_hook = nullptr;
namespace {
constexpr int kSlots = 40;                    // scripts of all plugins together
constexpr int kFaults = 3;
constexpr uint64_t kProven = 20000;           // ms a plugin has to run before the mark on the disk goes
constexpr uint64_t kPace = 1000;              // ms between two plugins, so that the mark names the right one
constexpr DWORD kEnd = 0xE0564E43;            // our own exception: ends a script at its wait
constexpr size_t kLater = 2000, kEvents = 1024, kOut = 256;

SRWLOCK g_lock = SRWLOCK_INIT;
std::vector<std::unique_ptr<Plugin>> g_plugins;  // never taken out: pointers to them stay good
std::vector<std::shared_ptr<Entry>> g_entries;
std::deque<Plugin*> g_toLoad, g_toUnload;
HANDLE g_work = nullptr;                         // there is something in them
std::wstring g_mods, g_mark;
std::vector<std::pair<std::string, bool>> g_marked;  // id, is it still loading
int g_lastId = 0;
std::atomic<Plugin*> g_loading{nullptr};
std::atomic<DWORD> g_loadingThread{0};
std::atomic<uint64_t> g_ticks{0};

struct Press { DWORD key; WORD repeats; BYTE scan; bool extended, alt, wasDown, isUp; };
struct Event { std::string name, json; };
std::vector<Press> g_presses;
std::deque<Event> g_events, g_out;
std::vector<std::pair<Plugin*, std::function<void()>>> g_later;

struct Slot {
    std::atomic<Plugin*> owner{nullptr};
    void* fn = nullptr;
    void* user = nullptr;
    bool withUser = false, added = false;
    int id = 0, raised = 0;
    std::atomic<bool> ending{false}, lost{false};  // lost: it swallows our exception and will never end
};
Slot g_slots[kSlots];

// The turn of the moment.
Plugin* g_now = nullptr;
Slot* g_slot = nullptr;
std::atomic<void*> g_fiber{nullptr};

struct Fault { DWORD code = 0; const void* at = nullptr; };
int filter(const EXCEPTION_POINTERS* e, Fault* fault) {
    fault->code = e->ExceptionRecord->ExceptionCode, fault->at = e->ExceptionRecord->ExceptionAddress;
    return EXCEPTION_EXECUTE_HANDLER;
}
int guarded(void (*run)(void*), void* with, Fault* fault) {  // 0 well, 1 fault, 2 ended by us
    __try {
        run(with);
        return 0;
    } __except (filter(GetExceptionInformation(), fault)) {
    }
    if (fault->code == static_cast<DWORD>(EXCEPTION_STACK_OVERFLOW)) _resetstkoflw();
    return fault->code == kEnd ? 2 : 1;
}

std::string utf8(const std::wstring& text) {
    std::string out(static_cast<size_t>(std::max(0, WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr))), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    return out;
}
std::string wordsFor(const Fault& f) {
    const char* name = f.code == 0xC0000005 ? "access violation" : f.code == 0xC00000FD ? "stack overflow" : f.code == 0xE06D7363 ? "C++ exception" : f.code == 0xC0000094 ? "division by zero" : "fault";
    char text[160];
    void* base = nullptr;
    RtlPcToFileHeader(const_cast<void*>(f.at), &base);
    if (Plugin* const p = base ? ownerOf(base) : nullptr)
        std::snprintf(text, sizeof text, "%s (0x%08lX) at %.60s+0x%llX", name, f.code, p->shown.c_str(), static_cast<unsigned long long>(static_cast<const char*>(f.at) - static_cast<const char*>(base)));
    else std::snprintf(text, sizeof text, "%s (0x%08lX) at %p", name, f.code, f.at);
    return text;
}
void setWhy(Plugin& p, const std::string& why) {
    const Lock lock;
    p.why = why;
}

// ---- the mark: which plugins have just been started ------------------------------------------------------------------------------
void writeMark() {  // under the lock
    if (g_marked.empty()) {
        DeleteFileW(g_mark.c_str());
        return;
    }
    std::string text;
    for (const auto& [id, loading] : g_marked) text += (loading ? "loading " : "running ") + id + "\n";
    const HANDLE f = CreateFileW(g_mark.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD wrote = 0;
    WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &wrote, nullptr);
    FlushFileBuffers(f);
    CloseHandle(f);
}
void mark(const Plugin& p, bool on, bool loading = false) {
    const Lock lock;
    g_marked.erase(std::remove_if(g_marked.begin(), g_marked.end(), [&](const auto& m) { return m.first == p.id; }), g_marked.end());
    if (on) g_marked.emplace_back(p.id, loading);
    writeMark();
}

// ---- faults ----------------------------------------------------------------------------------------------------------------------
void faulted(Plugin& p, const char* what, const Fault& f) {
    const std::string words = wordsFor(f);
    ++p.faults;
    say(&p, "%s: %s (error %d of %d)", what, words.c_str(), p.faults, kFaults);
    setWhy(p, "one of its functions stopped with an error");
    if (p.faults >= kFaults && !p.stop) p.stop = p.failed = true, setWhy(p, "it was switched off after three errors");
}

// ---- slots -----------------------------------------------------------------------------------------------------------------------
void runMain(void* with) {
    const Slot& s = *static_cast<Slot*>(with);
    if (s.withUser) reinterpret_cast<void (*)(void*)>(s.fn)(s.user);
    else reinterpret_cast<void (*)()>(s.fn)();
}
void enter(Plugin* p, Slot* s) { g_now = p, g_slot = s, g_fiber = GetCurrentFiber(); }
void leave() { g_fiber = nullptr, g_now = nullptr, g_slot = nullptr; }
bool startable(const Plugin& p) { return p.state == VINCO_FOREIGN_RUNS && !p.mute; }

void runSlot(Slot& s) {
    for (;;) {
        Plugin* const p = s.owner.load(std::memory_order_acquire);
        if (!p) {
            g_hook->wait(20);
            continue;
        }
        if (!s.ending) {
            if (!startable(*p)) {
                g_hook->wait(20);
                continue;
            }
            enter(p, &s);
            Fault fault;
            const int how = guarded(runMain, &s, &fault);
            leave();
            if (how == 1) faulted(*p, "a script", fault);
            else if (how == 0) say(p, "a script has ended by itself");
        }
        s.ending = false, s.raised = 0, s.fn = nullptr;
        s.owner.store(nullptr, std::memory_order_release);
        g_hook->wait(0);
    }
}
template <int N> void slotMain() { runSlot(g_slots[N]); }
template <size_t... N> constexpr std::array<VincoScriptFn, sizeof...(N)> mains(std::index_sequence<N...>) { return {slotMain<static_cast<int>(N)>...}; }
constexpr auto kMains = mains(std::make_index_sequence<kSlots>());

// ---- loading, on the engine's own thread ------------------------------------------------------------------------------------------
HMODULE loadGuarded(const wchar_t* file, DWORD* error, Fault* fault) {
    HMODULE module = nullptr;
    __try {
        module = LoadLibraryExW(file, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        *error = module ? 0 : GetLastError();
    } __except (filter(GetExceptionInformation(), fault)) {
        *error = ERROR_NOACCESS;
    }
    return module;
}
std::string wordsForLoading(DWORD error) {
    switch (error) {
    case ERROR_MOD_NOT_FOUND: return "Windows does not find a DLL it needs";
    case ERROR_PROC_NOT_FOUND: return "a function it needs is not there";
    case ERROR_DLL_INIT_FAILED: return "its start failed";  // it crashed, or said no: Windows does not tell which
    case ERROR_NOACCESS: return "it crashed in its start";
    case ERROR_BAD_EXE_FORMAT: return "Windows cannot read this file";
    default: return "Windows could not load it (error " + std::to_string(error) + ")";
    }
}
void forget(Plugin& p) {  // everything it registered; its scripts have ended or never began
    {
        const Lock lock;
        for (const auto& e : g_entries)
            if (e->plugin == &p) e->gone = true;
        g_entries.erase(std::remove_if(g_entries.begin(), g_entries.end(), [](const auto& e) { return e->gone.load(); }), g_entries.end());
        g_later.erase(std::remove_if(g_later.begin(), g_later.end(), [&](const auto& l) { return l.first == &p; }), g_later.end());
    }
    dropPages(p);
    for (const int id : std::exchange(p.pictures, {})) g_hook->textureFree(id);
    p.goodbyes.clear(), p.cells.clear();
    p.viseEnd = nullptr, p.shviEnd = nullptr;
}
bool unloadNow(Plugin& p) {  // true: it is out of memory
    const HMODULE module = p.module;
    if (!module) return true;
    Fault fault;
    struct With { HMODULE module; } with{module};
    guarded([](void* w) { FreeLibrary(static_cast<With*>(w)->module); }, &with, &fault);
    HMODULE still = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(module), &still)) return false;
    p.module = nullptr;
    return true;
}
void fail(Plugin& p, const std::string& why) {
    say(&p, "not started: %s", why.c_str());
    p.mute = true;
    for (Slot& s : g_slots)
        if (s.owner == &p) s.ending = false, s.fn = nullptr, s.owner = nullptr;  // none of them had a turn yet
    forget(p);
    setWhy(p, why);
    if (!unloadNow(p)) p.canUnload = false;
    mark(p, false);
    p.state = VINCO_FOREIGN_FAILED;
}
void load(Plugin& p) {
    void* keep = nullptr;
    const std::string sum = vhforeign::sumOfFile(p.file, &keep);  // nobody writes to the file until it is loaded
    const struct Close { void* h; ~Close() { if (h) CloseHandle(h); } } close{keep};
    if (sum.empty()) return fail(p, "the file cannot be read");
    if (sum != p.sum) return fail(p, "the file has changed since you switched it on");
    const vhforeign::Found found = vhforeign::lookAtFile(p.file, p.shown);
    if (!found.native()) return fail(p, "it is not a plugin we know");
    if (!found.missing.empty()) return fail(p, "it needs what VINCO does not have: " + found.missing.front());
    if (GetModuleHandleW(p.file.c_str())) p.canUnload = false, say(&p, "it was in the game's memory before we started it");
    mark(p, true, true);
    p.mute = false, p.faults = 0, p.stop = p.failed = p.saidBye = p.proven = false;
    say(&p, "is being loaded, SHA-256 %s", sum.c_str());
    g_loading = &p, g_loadingThread = GetCurrentThreadId();
    DWORD error = 0;
    Fault fault;
    const HMODULE module = loadGuarded(p.file.c_str(), &error, &fault);
    if (module) p.module = module;
    g_loading = nullptr, g_loadingThread = 0;
    if (!module) return p.module = nullptr, fail(p, wordsForLoading(error));

    // Its own start. No natives here: we are not in the game's tick.
    struct Start { Plugin& p; HMODULE module; int answer = 0; } start{p, module};
    const int how = guarded([](void* with) {
        Start& s = *static_cast<Start*>(with);
        if (s.p.maker == VINCO_FOR_VICEHOOK) {
            if (const auto on = reinterpret_cast<void (*)()>(GetProcAddress(s.module, "ViceHookOnLoad"))) on();
        } else if (s.p.maker == VINCO_FOR_VISE) {
            const auto init = reinterpret_cast<vise::InitFn>(GetProcAddress(s.module, "vise_plugin_init"));
            static vise::Info info;
            info = {sizeof info, 1, 8, {}, {}, {}};
            s.answer = init ? init(&s.p.vise, &info) : vise::kInternal;
            if (!s.answer) s.p.viseEnd = reinterpret_cast<vise::EndFn>(GetProcAddress(s.module, "vise_plugin_shutdown"));
        } else {
            const auto init = reinterpret_cast<shvi::LoadFn>(GetProcAddress(s.module, "shvi_plugin_load"));
            s.answer = init ? init(&shviHost()) : shvi::kFailed;
            if (!s.answer) s.p.shviEnd = reinterpret_cast<shvi::UnloadFn>(GetProcAddress(s.module, "shvi_plugin_unload"));
        }
    }, &start, &fault);
    if (how) return say(&p, "its start: %s", wordsFor(fault).c_str()), fail(p, "it crashed in its start");
    if (start.answer) return fail(p, "it did not want to start (its answer was " + std::to_string(start.answer) + ")");
    setWhy(p, "");
    p.since = GetTickCount64();
    mark(p, true, false);
    p.state = VINCO_FOREIGN_RUNS;
    say(&p, "runs");
}
DWORD WINAPI worker(void*) {
    for (;;) {
        WaitForSingleObject(g_work, INFINITE);
        for (;;) {
            Plugin *in = nullptr, *out = nullptr;
            {
                const Lock lock;
                if (!g_toUnload.empty()) out = g_toUnload.front(), g_toUnload.pop_front();
                else if (!g_toLoad.empty()) in = g_toLoad.front(), g_toLoad.pop_front();
            }
            if (!in && !out) break;
            if (out) {
                const bool gone = unloadNow(*out);
                if (!gone) out->canUnload = false;
                say(out, gone ? "is out of memory" : "sleeps: Windows keeps it in memory");
                out->state = out->failed ? VINCO_FOREIGN_FAILED : gone ? VINCO_FOREIGN_NONE : VINCO_FOREIGN_ASLEEP;
                continue;
            }
            load(*in);
            const uint64_t until = GetTickCount64() + kPace;
            while (in->state == VINCO_FOREIGN_RUNS && GetTickCount64() < until) Sleep(20);
        }
    }
}

// ---- the dispatcher ---------------------------------------------------------------------------------------------------------------
std::vector<std::shared_ptr<Entry>> entries(Kind kind) {
    const Lock lock;
    std::vector<std::shared_ptr<Entry>> out;
    for (const auto& e : g_entries)
        if (e->kind == kind) out.push_back(e);
    return out;
}
bool mayCall(const Entry& e) { return !e.gone && startable(*e.plugin) && !e.plugin->stop; }

void tellKeys() {
    std::vector<Press> presses;
    {
        const Lock lock;
        presses.swap(g_presses);
    }
    if (presses.empty()) return;
    const auto down = [](int vk) { return g_hook->keyDown(vk) != 0; };
    const uint32_t with = (down(VK_SHIFT) ? 1u : 0u) | (down(VK_CONTROL) ? 2u : 0u) | (down(VK_MENU) ? 4u : 0u);
    for (const Press& k : presses) {
        for (const auto& e : entries(Kind::key))
            if (mayCall(*e)) callPlugin(*e->plugin, "its key handler", [&] { reinterpret_cast<KeyFn>(e->fn)(k.key, k.repeats, k.scan, k.extended, k.alt, k.wasDown, k.isUp); });
        for (const auto& e : entries(Kind::viseKey))
            if (mayCall(*e)) callPlugin(*e->plugin, "its key handler", [&] { reinterpret_cast<vise::PressFn>(e->fn)(e->user, k.key, !k.isUp, with | (k.wasDown && !k.isUp ? 8u : 0u)); });
        for (const auto& e : entries(Kind::shviKey))
            if (mayCall(*e)) callPlugin(*e->plugin, "its key handler", [&] { reinterpret_cast<shvi::PressFn>(e->fn)(k.key, !k.isUp, e->user); });
    }
}
void tellEvents() {
    std::deque<Event> events;
    {
        const Lock lock;
        events.swap(g_events);
    }
    for (const Event& event : events) {
        const auto fits = [&](const Entry& e) { return mayCall(e) && (e.name == event.name || e.name == "*"); };
        for (const auto& e : entries(Kind::event))
            if (fits(*e)) {
                const uint64_t before = static_cast<uint64_t>(e->plugin->faults);
                callPlugin(*e->plugin, "its event handler", [&] { reinterpret_cast<EventFn>(e->fn)(event.name.c_str(), event.json.empty() ? "null" : event.json.c_str(), e->user); });
                if (static_cast<uint64_t>(e->plugin->faults) != before) dropEntry(e->plugin, e->id);
            }
        for (const auto& e : entries(Kind::viseEvent))
            if (fits(*e)) callPlugin(*e->plugin, "its event handler", [&] { reinterpret_cast<vise::HeardFn>(e->fn)(e->user, {event.name.data(), event.name.size()}, {event.json.data(), event.json.size()}); });
    }
}
vise::Pen penOf(Plugin& p);
void giveTurns(double seconds) {
    for (const auto& e : entries(Kind::viseTick))
        if (mayCall(*e)) callPlugin(*e->plugin, "its tick", [&] { reinterpret_cast<vise::TickFn>(e->fn)(e->user, seconds); });
    for (const auto& e : entries(Kind::shviTick))
        if (mayCall(*e)) callPlugin(*e->plugin, "its tick", [&] { reinterpret_cast<shvi::Fn>(e->fn)(e->user); });
    for (const auto& e : entries(Kind::viseHud))
        if (mayCall(*e)) {
            const vise::Pen pen = penOf(*e->plugin);
            callPlugin(*e->plugin, "its drawing", [&] { reinterpret_cast<vise::HudFn>(e->fn)(e->user, &pen); });
        }
}
bool anySlot(const Plugin& p) {
    return std::any_of(std::begin(g_slots), std::end(g_slots), [&](const Slot& s) { return s.owner == &p; });
}
void lookAfter(Plugin& p, uint64_t now) {
    const int state = p.state;
    if (state == VINCO_FOREIGN_RUNS && !p.stop && !p.proven && !p.mute && now - p.since >= kProven) p.proven = true, mark(p, false);
    if (!p.stop || (state != VINCO_FOREIGN_RUNS && state != VINCO_FOREIGN_ENDING)) return;
    const auto sleep = [&](const char* why) {
        p.mute = true, p.stop = false;
        mark(p, false);
        say(&p, "sleeps: %s", why);
        p.state = p.failed ? VINCO_FOREIGN_FAILED : VINCO_FOREIGN_ASLEEP;
    };
    if (state == VINCO_FOREIGN_RUNS) {
        if (!p.canUnload) return sleep("it cannot be taken out of memory safely");
        p.state = VINCO_FOREIGN_ENDING, p.ending = now;
    }
    if (!p.saidBye) {
        p.saidBye = true;
        for (const auto bye : std::exchange(p.goodbyes, {})) callPlugin(p, "its goodbye", [&] { bye(); });
        if (p.shviEnd) callPlugin(p, "its goodbye", [&] { p.shviEnd(); });
        if (p.viseEnd) callPlugin(p, "its goodbye", [&] { p.viseEnd(&p.vise); });
        endScript(p, 0);
    }
    if (anySlot(p)) {
        if (now - p.ending < 5000) return;
        p.canUnload = false;
        return sleep("one of its scripts does not end");
    }
    forget(p);
    p.mute = true, p.stop = false;
    mark(p, false);
    {
        const Lock lock;
        g_toUnload.push_back(&p);
    }
    SetEvent(g_work);
}
void dispatcher() {
    uint64_t before = GetTickCount64();
    for (;;) {
        const uint64_t now = GetTickCount64();
        const double seconds = static_cast<double>(now - before) / 1000.0;
        before = now, ++g_ticks;
        for (int i = 0; i < kSlots; ++i)
            if (g_slots[i].owner.load() && !g_slots[i].added) g_slots[i].added = g_hook->addScript(kMains[static_cast<size_t>(i)]) != 0;
        std::vector<std::pair<Plugin*, std::function<void()>>> later;
        std::vector<Plugin*> plugins;
        {
            const Lock lock;
            later.swap(g_later);
            for (const auto& p : g_plugins) plugins.push_back(p.get());
        }
        for (const auto& [p, what] : later)
            if (startable(*p)) what();
        tellKeys(), tellEvents(), runUsedRows(), giveTurns(seconds);
        for (Plugin* const p : plugins) lookAfter(*p, now);
        g_hook->wait(0);
    }
}
void onKey(unsigned long key, unsigned short repeats, unsigned char scan, int arrows, int alt, int wasDown, int isUp) {
    const Lock lock;
    if (g_presses.size() < 256) g_presses.push_back({key, repeats, scan, arrows != 0, alt != 0, wasDown != 0, isUp != 0});
}

// ---- what the menu calls -----------------------------------------------------------------------------------------------------------
Plugin* byId(const char* id) {  // under the lock
    for (const auto& p : g_plugins)
        if (id && p->id == id) return p.get();
    return nullptr;
}
int start(const VincoForeignPlugin* w) {
    if (!w || w->size < sizeof *w || !w->file || !w->id || !w->sum) return 0;
    {
        const Lock lock;
        Plugin* p = byId(w->id);
        if (!p) {
            if (g_plugins.size() >= 128) return 0;
            g_plugins.push_back(std::make_unique<Plugin>());
            p = g_plugins.back().get(), p->id = w->id;
            p->vise = viseHost(*p);
        }
        const int state = p->state;
        if (state == VINCO_FOREIGN_STARTING || state == VINCO_FOREIGN_ENDING || state == VINCO_FOREIGN_RUNS) return state != VINCO_FOREIGN_ENDING;
        if (p->module) {  // it sleeps
            if (p->sum != w->sum || state == VINCO_FOREIGN_FAILED) {
                p->why = p->sum != w->sum ? "the old file is still in memory; the new one runs from the next start of the game" : "it is still in memory after its errors; it can run again from the next start of the game";
                p->state = VINCO_FOREIGN_FAILED;
                return 0;
            }
            p->why.clear();
            p->since = GetTickCount64(), p->mute = false, p->state = VINCO_FOREIGN_RUNS;
            return 1;
        }
        p->file = w->file, p->sum = w->sum, p->maker = w->maker, p->canUnload = w->canUnload != 0;
        p->shown = utf8(p->file.substr(p->file.find_last_of(L"\\/") + 1));
        p->lines = p->refused = 0, p->why.clear();
        p->state = VINCO_FOREIGN_STARTING;
        g_toLoad.push_back(p);
    }
    SetEvent(g_work);
    return 1;
}
int stop(const char* id) {
    const Lock lock;
    Plugin* const p = byId(id);
    if (!p) return 0;
    if (p->state == VINCO_FOREIGN_STARTING) {
        const auto waits = std::find(g_toLoad.begin(), g_toLoad.end(), p);
        if (waits == g_toLoad.end()) return 0;  // Windows is loading it right now
        g_toLoad.erase(waits), p->state = VINCO_FOREIGN_NONE;
        return 1;
    }
    if (p->state == VINCO_FOREIGN_FAILED && !p->module) return p->state = VINCO_FOREIGN_NONE, 1;
    if (p->state != VINCO_FOREIGN_RUNS) return 0;
    p->stop = true;
    return 1;
}
int state(const char* id, char* why, uint32_t size) {
    const Lock lock;
    const Plugin* const p = byId(id);
    if (why && size) std::snprintf(why, size, "%s", p ? p->why.c_str() : "");
    return p ? p->state.load() : VINCO_FOREIGN_NONE;
}
void tell(const char* name, const char* json) {
    if (!name || !json) return;
    const Lock lock;
    if (g_events.size() < kEvents) g_events.push_back({name, json});
}
int nextEvent(char* name, uint32_t nameSize, char* json, uint32_t jsonSize) {
    const Lock lock;
    while (!g_out.empty()) {
        const Event e = std::move(g_out.front());
        g_out.pop_front();
        if (!name || !json || e.name.size() >= nameSize || e.json.size() >= jsonSize) continue;
        std::memcpy(name, e.name.c_str(), e.name.size() + 1), std::memcpy(json, e.json.c_str(), e.json.size() + 1);
        return 1;
    }
    return 0;
}
const VincoForeign kTable = {sizeof(VincoForeign), VINCO_FOREIGN_VERSION, start, stop, state, rowsOf, rowsVersion, useRow, takeOpen, tell, nextEvent};

// ---- natives ----------------------------------------------------------------------------------------------------------------------
struct Names {
    std::unordered_map<std::string, uint64_t> byName;
    std::unordered_map<uint32_t, uint64_t> byHash;  // 0: two names have it
    std::unordered_set<uint64_t> online;
};
uint32_t hashOf(const char* text) {  // the game's own hash of a name in small letters
    uint32_t h = 0;
    for (; *text; ++text) {
        h += static_cast<uint8_t>(*text >= 'A' && *text <= 'Z' ? *text + 32 : *text == '\\' ? '/' : *text);
        h += h << 10, h ^= h >> 6;
    }
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
const Names& names() {
    static const Names all = [] {
        Names n;
        const auto hash = [&](const char* text, uint64_t id) {
            const auto [at, isNew] = n.byHash.emplace(hashOf(text), id);
            if (!isNew && at->second != id) at->second = 0;
        };
        for (const NativeRow& row : kNativeRows) {
            n.byName.emplace(row.name, row.id);
            hash(row.name, row.id);
            if (const char* const word = std::strstr(row.name, "::")) hash(word + 2, row.id);
            if (vhforeign::keptFromOnline(row.name)) n.online.insert(row.id);
        }
        return n;
    }();
    return all;
}
void dropMark() {  // the game ends in the usual way
    if (!g_mark.empty() && std::none_of(g_marked.begin(), g_marked.end(), [](const auto& m) { return m.second; })) DeleteFileW(g_mark.c_str());
}

// ---- VISE's pen: pixels and colours from 0 to 1 --------------------------------------------------------------------------------------
constexpr float kTextPx = 16.f;  // the height of its text at scale 1; not measured beside the original
uint32_t colour(float r, float g, float b, float a) {
    const auto part = [](float v) { return static_cast<uint32_t>(std::lround(std::clamp(std::isfinite(v) ? v : 0.f, 0.f, 1.f) * 255.f)); };
    return part(r) << 24 | part(g) << 16 | part(b) << 8 | part(a);
}
std::string cut(vise::Text t, size_t most = 4096) { return t.data ? std::string(t.data, std::min(t.size, most)) : std::string(); }
void penRect(void*, float x, float y, float w, float h, float r, float g, float b, float a, float) {
    float sw, sh;
    windowSize(sw, sh);
    const VincoArea area{x / sw, y / sh, w / sw, h / sh};
    g_hook->fill(&area, colour(r, g, b, a));
}
void penFrame(void* c, float x, float y, float w, float h, float r, float g, float b, float a, float, float thick) {
    const float t = std::max(1.f, thick);
    penRect(c, x, y, w, t, r, g, b, a, 0), penRect(c, x, y + h - t, w, t, r, g, b, a, 0);
    penRect(c, x, y + t, t, h - 2 * t, r, g, b, a, 0), penRect(c, x + w - t, y + t, t, h - 2 * t, r, g, b, a, 0);
}
void penLine(void*, float x1, float y1, float x2, float y2, float r, float g, float b, float a, float thick) {
    float sw, sh;
    windowSize(sw, sh);
    const float dx = x2 - x1, dy = y2 - y1, length = std::sqrt(dx * dx + dy * dy);
    if (!(length > 0.f)) return;
    const float half = std::max(1.f, thick) / 2.f, nx = -dy / length * half, ny = dx / length * half;
    const float xy[] = {(x1 + nx) / sw, (y1 + ny) / sh, (x2 + nx) / sw, (y2 + ny) / sh, (x2 - nx) / sw, (y2 - ny) / sh, (x1 - nx) / sw, (y1 - ny) / sh};
    g_hook->polygon(xy, 4, colour(r, g, b, a));
}
void penTextPx(void*, float x, float y, vise::Text text, float px, int32_t weight, float r, float g, float b, float a, int32_t side) {
    float sw, sh;
    windowSize(sw, sh);
    if (!(px > 0.f)) return;
    VincoTextLook look = VINCO_TEXT_LOOK(px / sh, colour(r, g, b, a));
    look.side = side == 1 ? VINCO_TEXT_CENTRED : side == 2 ? VINCO_TEXT_ENDS : VINCO_TEXT_STARTS;
    look.weight = weight == 2 ? 700 : weight == 1 ? 600 : 400;
    g_hook->text(cut(text).c_str(), x / sw, y / sh, &look);
}
void penText(void* c, float x, float y, vise::Text text, float scale, float r, float g, float b, float a, int32_t side) { penTextPx(c, x, y, text, scale * kTextPx, 0, r, g, b, a, side); }
void penMeasurePx(void*, vise::Text text, float px, int32_t, float* w, float* h);
void penMeasure(void* c, vise::Text text, float scale, float* w, float* h) { penMeasurePx(c, text, scale * kTextPx, 0, w, h); }
}  // namespace
}  // namespace vinco::foreign

#include "../../menu/font_widths.h"

namespace vinco::foreign {
namespace {
void penMeasurePx(void*, vise::Text text, float px, int32_t, float* w, float* h) {
    const bool good = px > 0.f && std::isfinite(px);
    if (w) *w = good ? vhfont::width(cut(text), px) : 0.f;
    if (h) *h = good ? px : 0.f;
}
vise::Pen penOf(Plugin& p) {
    vise::Pen pen{sizeof(vise::Pen), &p, 0, 0, penRect, penFrame, penLine, penText, penMeasure, penTextPx, penMeasurePx};
    windowSize(pen.width, pen.height);
    return pen;
}
}  // namespace

// ---- shared by all functions for plugins -------------------------------------------------------------------------------------------------
Lock::Lock() { AcquireSRWLockExclusive(&g_lock); }
Lock::~Lock() { ReleaseSRWLockExclusive(&g_lock); }

bool here() {
    void* const fiber = g_fiber.load(std::memory_order_acquire);
    return fiber && IsThreadAFiber() && GetCurrentFiber() == fiber;
}
bool inScript() { return here() && g_slot; }
Plugin* ownerOf(const void* inModule) {
    void* base = nullptr;
    if (!inModule || !RtlPcToFileHeader(const_cast<void*>(inModule), &base) || !base) return nullptr;
    if (base == &__ImageBase) return nullptr;
    const Lock lock;
    for (const auto& p : g_plugins)
        if (p->module == static_cast<HMODULE>(base)) return p.get();
    Plugin* const loading = g_loading;  // its DllMain calls us before Windows has told us where it lies
    if (!loading || loading->module || g_loadingThread != GetCurrentThreadId()) return nullptr;
    loading->module = static_cast<HMODULE>(base);
    return loading;
}
Plugin* who(const void* returnTo) {
    Plugin* const p = here() ? g_now : ownerOf(returnTo);
    return p && !p->mute ? p : nullptr;
}
void say(Plugin* p, const char* format, ...) {
    constexpr int kLines = 3000;
    if (p && p->lines > kLines) return;
    char text[1400];
    int at = p ? std::snprintf(text, sizeof text, "foreign plugin %.100s: ", p->shown.c_str()) : std::snprintf(text, sizeof text, "foreign plugins: ");
    va_list args;
    va_start(args, format);
    std::vsnprintf(text + at, sizeof text - static_cast<size_t>(at), format, args);
    va_end(args);
    g_hook->log(text);
    if (p && ++p->lines > kLines) g_hook->log("foreign plugins: it writes too much, no more lines of it");
}
void once(Plugin& p, const char* text) {
    if (p.refused++ < 20) say(&p, "%s", text);
}

bool addScript(Plugin& p, void* fn, void* user, bool withUser, int* id) {
    if (!fn) return false;
    const Lock lock;
    for (Slot& s : g_slots) {
        if (s.owner) continue;
        s.fn = fn, s.user = user, s.withUser = withUser, s.id = ++g_lastId, s.raised = 0, s.ending = false;
        s.owner.store(&p, std::memory_order_release);
        if (id) *id = s.id;
        return true;
    }
    return false;
}
bool endScript(Plugin& p, int id) {
    bool any = false;
    for (Slot& s : g_slots)
        if (s.owner == &p && (!id || s.id == id)) s.ending = any = true;
    return any;
}
int addEntry(Plugin& p, Kind kind, void* fn, void* user, const std::string& name) {
    if (!fn) return 0;
    const Lock lock;
    if (std::count_if(g_entries.begin(), g_entries.end(), [&](const auto& e) { return e->plugin == &p; }) >= 256) return 0;
    auto e = std::make_shared<Entry>();
    e->id = ++g_lastId, e->plugin = &p, e->kind = kind, e->fn = fn, e->user = user, e->name = name;
    g_entries.push_back(e);
    return e->id;
}
bool dropEntry(Plugin* p, int id) {
    const Lock lock;
    const auto at = std::find_if(g_entries.begin(), g_entries.end(), [&](const auto& e) { return e->id == id && e->plugin == p; });
    if (at == g_entries.end()) return false;
    (*at)->gone = true;
    g_entries.erase(at);
    return true;
}
void dropEntries(Plugin& p, Kind kind, const void* fn) {  // fn null: all of the kind
    const Lock lock;
    g_entries.erase(std::remove_if(g_entries.begin(), g_entries.end(), [&](const auto& e) { return e->plugin == &p && e->kind == kind && (!fn || e->fn == fn) && (e->gone = true); }), g_entries.end());
}

void waitHere(uint32_t ms) {
    if (!inScript()) return;  // in a callback there is nothing to wait for
    Plugin* const p = g_now;
    Slot* const s = g_slot;
    const uint64_t until = GetTickCount64() + ms;
    leave();
    do {  // in short pieces, so that its end does not have to wait for it
        const uint64_t now = GetTickCount64();
        g_hook->wait(p->mute ? 100u : now < until ? static_cast<uint32_t>(std::min<uint64_t>(until - now, 200)) : 0u);
    } while (!s->ending && (p->mute || GetTickCount64() < until));
    if (s->ending && ++s->raised > 20) {  // it catches everything and goes on
        s->lost = true;
        for (;;) g_hook->wait(1000);
    }
    enter(p, s);
    if (s->ending) RaiseException(kEnd, 0, 0, nullptr);
}

bool callPlugin(Plugin& p, const char* what, const std::function<void()>& call) {
    Plugin* const now = g_now;
    Slot* const slot = g_slot;
    void* const fiber = g_fiber;
    enter(&p, nullptr);
    Fault fault;
    const int how = guarded([](void* with) { (*static_cast<const std::function<void()>*>(with))(); }, const_cast<std::function<void()>*>(&call), &fault);
    g_now = now, g_slot = slot, g_fiber = fiber;
    if (how == 1) faulted(p, what, fault);
    return how == 0;
}

uint64_t nativeNamed(const std::string& name) {
    const auto at = names().byName.find(name);
    return at == names().byName.end() ? 0 : at->second;
}
uint64_t nativeOfHash(uint64_t id) {
    if (id >> 48 != 0x5649) return id;
    const auto at = names().byHash.find(static_cast<uint32_t>(id));
    return at == names().byHash.end() ? 0 : at->second;
}
bool nativeServed(uint64_t id) { return id && !names().online.count(id) && g_hook->hasNative(id); }
int callNative(Plugin& p, uint64_t id, const uint64_t* cells, int count, uint64_t out[16]) {
    std::memset(out, 0, 16 * sizeof *out);
    if (!here()) return once(p, "a native outside of a script: not called"), VINCO_CALL_NOT_HERE;
    if (names().online.count(id)) return once(p, "a native of the online world: not called. VINCO is for the story mode"), -1;
    uint32_t fault = 0;
    const int how = g_hook->callNative(id, cells, count, out, &fault);
    if (how != VINCO_CALL_DONE) {
        char text[120];
        std::snprintf(text, sizeof text, "native 0x%016llX did not work (%d)", static_cast<unsigned long long>(id), how);
        once(p, text);
    }
    return how;
}
void draw(Plugin& p, std::function<void()> what) {
    if (here()) return what();
    const Lock lock;
    if (g_later.size() < kLater) g_later.emplace_back(&p, std::move(what));
}
HWND gameWindow() {
    static std::atomic<HWND> kept{nullptr};
    static std::atomic<uint64_t> next{0};
    const uint64_t now = GetTickCount64();
    if (now < next && (!kept || IsWindow(kept))) return kept;
    next = now + 1000;
    struct Best { HWND window = nullptr; long size = 0; } best;
    EnumWindows([](HWND w, LPARAM with) -> BOOL {
        Best& b = *reinterpret_cast<Best*>(with);
        DWORD process = 0;
        RECT r;
        GetWindowThreadProcessId(w, &process);
        if (process == GetCurrentProcessId() && IsWindowVisible(w) && !(GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_LAYERED) && GetClientRect(w, &r) && r.right * r.bottom > b.size) b.window = w, b.size = r.right * r.bottom;
        return TRUE;
    }, reinterpret_cast<LPARAM>(&best));
    kept = best.window;
    return best.window;
}
void windowSize(float& w, float& h) {
    RECT r{};
    w = 1920.f, h = 1080.f;
    if (const HWND window = gameWindow(); window && GetClientRect(window, &r) && r.right > 0 && r.bottom > 0) w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
}
std::wstring wide(const std::string& text) {
    std::wstring out(static_cast<size_t>(std::max(0, MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0))), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()));
    return out;
}
int picture(Plugin& p, const char* utf8Path) {  // beside the mods, or beside the plugin
    if (!utf8Path || !*utf8Path) return -1;
    const std::wstring path = wide(utf8Path);
    if (path.size() > 1 && (path[0] == L'\\' || path[0] == L'/') && (path[1] == L'\\' || path[1] == L'/')) return once(p, "a picture from the network: not loaded"), -1;
    std::vector<std::wstring> places{path};
    if (path.size() < 2 || path[1] != L':') places = {g_mods + L"\\" + path, p.file.substr(0, p.file.find_last_of(L"\\/") + 1) + path};
    for (const std::wstring& place : places) {
        const DWORD kind = GetFileAttributesW(place.c_str());
        if (kind == INVALID_FILE_ATTRIBUTES || kind & FILE_ATTRIBUTE_DIRECTORY) continue;
        const int id = g_hook->textureFile(utf8(place).c_str());
        if (id >= 0) p.pictures.push_back(id);
        return id;
    }
    once(p, ("there is no picture " + std::string(utf8Path)).c_str());
    return -1;
}
bool spawned(uint32_t ticket, Ref* out) {
    if (out) *out = {};
    if (!ticket) return false;
    VincoRef made{};
    for (const uint64_t until = GetTickCount64() + 15000; GetTickCount64() < until; waitHere(0)) {
        const int how = g_hook->taskState(ticket, &made);
        if (how == 1) continue;
        if (how == 2 && out) *out = {made.a, made.b};
        return how == 2;
    }
    return false;
}
bool emit(Plugin&, const std::string& name, const std::string& json) {
    const Lock lock;
    if (g_events.size() >= kEvents) return false;
    g_events.push_back({name, json});
    if (g_out.size() < kOut) g_out.push_back({name, json});
    return true;
}
std::string buildName() { return g_hook->facts & VINCO_KNOWN_BUILD ? "Xbox Series 1.0.2.1" : ""; }

}  // namespace vinco::foreign

extern "C" __declspec(dllexport) const VincoForeign* vincoForeign(const VincoHook* hook, const wchar_t* mods, const wchar_t* mark) {
    using namespace vinco::foreign;
    if (!hook || !mods || !mark || hook->size < offsetof(VincoHook, padStick)) return nullptr;
    {
        const Lock lock;
        g_mods = mods, g_mark = mark;
    }
    if (g_hook) return &kTable;  // a menu that was loaded again
    g_hook = hook;
    HMODULE stays = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&vincoForeign), &stays);
    g_work = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    const HANDLE thread = g_work ? CreateThread(nullptr, 0, worker, nullptr, 0, nullptr) : nullptr;
    if (!thread) return nullptr;
    CloseHandle(thread);
    hook->addKeys(onKey);
    hook->addScript(dispatcher);
    return &kTable;
}

BOOL APIENTRY DllMain(HMODULE, DWORD reason, void* gameEnds) {
    if (reason == DLL_PROCESS_DETACH && gameEnds) vinco::foreign::dropMark();
    return TRUE;
}
