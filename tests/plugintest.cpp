// Plugins of VINCOHook.dll: found, started, stopped and exchanged while the game runs. No game, no network, nothing outside of its own folder.
//   plugintest <the small plugin, tests/testplugin.cpp>
// Built twice. With PLUGIN_ALONE: the small plugin itself, on a stand-in table (testplugintest). Without: hook/plugins.cpp, hook/table.cpp,
// hook/crash.cpp and hook/detour.cpp with everything else of hook/inner.h made up below (plugintest); only names of inner.h are used.
// What a case takes as given: a copy keeps the file name of its plugin; TMP and TEMP are asked, so the copies lie in the test's folder;
// startPlugins() clears away old copies first; plugins "beside the hook" lie in the folder above homeFolder(); the first line of a crash
// report may name its file from there, too.
#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "../hook/inner.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/imports.h"
#include "support/run_program.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
static_assert(sizeof(VincoHook) == 584 && offsetof(VincoHook, addScript) == 56 && offsetof(VincoHook, log) == 392 && offsetof(VincoHook, watchNext) == 464);

// ---- what happened, in its order ------------------------------------------------------------------------------------------------------
static std::mutex g_lock;
static std::vector<std::string> g_events;  // "hook: ..." a line of the hook, "testplugin x.asi: ..." one of a plugin, "notice: ...", and what the parts below note
static void note(const std::string& event) {
    const std::lock_guard<std::mutex> hold(g_lock);
    g_events.push_back(event);
}
static void forgetEvents() {
    const std::lock_guard<std::mutex> hold(g_lock);
    g_events.clear();
}
static std::vector<std::string> eventsWith(const std::string& start, const std::string& part = "") {
    const std::lock_guard<std::mutex> hold(g_lock);
    std::vector<std::string> found;
    for (const std::string& e : g_events)
        if (e.rfind(start, 0) == 0 && e.find(part) != std::string::npos) found.push_back(e);
    return found;
}
static int whenWas(const std::string& event) {  // the first one that is exactly this; -1: never
    const std::lock_guard<std::mutex> hold(g_lock);
    const auto at = std::find(g_events.begin(), g_events.end(), event);
    return at == g_events.end() ? -1 : static_cast<int>(at - g_events.begin());
}
static bool inOrder(std::initializer_list<std::string> events) {
    int last = -1;
    for (const std::string& e : events) {
        const int at = whenWas(e);
        if (at <= last) return false;
        last = at;
    }
    return true;
}
static std::string allEvents() {
    const std::lock_guard<std::mutex> hold(g_lock);
    std::string all;
    for (const std::string& e : g_events) all += "\n      " + e;
    return all;
}

// ---- files and modules --------------------------------------------------------------------------------------------------------------------
static fs::path pathOf(HMODULE module) {
    std::wstring path(32768, 0);
    path.resize(GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size())));
    return path;
}
static std::string nameOf(HMODULE module) { return module ? pathOf(module).filename().u8string() : "nothing"; }
static HMODULE moduleAt(const void* code) {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(code), &module);
    return module;
}
template <class F>
static HMODULE moduleOf(F* function) { return moduleAt(reinterpret_cast<const void*>(function)); }

static std::string bytesOf(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
using RealTime = std::chrono::steady_clock;  // GetTickCount64 is what the hook goes by, and it stands in some cases
static long long msSince(RealTime::time_point began) { return std::chrono::duration_cast<std::chrono::milliseconds>(RealTime::now() - began).count(); }
// A wait ends as soon as it has what it waits for. The minute only says when nothing will come any more: a plugin is copied, looked at by a virus
// scanner and loaded, and on a busy computer that took more than the five seconds it once had.
static bool until(const std::function<bool()>& holds) {
    for (const auto began = RealTime::now(); !holds(); Sleep(10))
        if (msSince(began) > 60000) return false;
    return true;
}
static int stopsOf(const fs::path& home, const char* plugin) {  // a line for each vincoStop
    const std::string marker = bytesOf(home / (std::string(plugin) + ".stopped"));
    return static_cast<int>(std::count(marker.begin(), marker.end(), '\n'));
}
static void orders(const wchar_t* text) { SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", text); }

struct EndOfThread {  // the event that the words "thread" and "hang" wait for
    enum Lets { kAll, kOne };  // kOne: setting it lets one go, now or as soon as it comes to wait. The next one hangs until it is set again
    explicit EndOfThread(Lets lets = kAll) : event(CreateEventW(nullptr, lets == kAll, FALSE, (L"Local\\VINCO-testplugin-" + std::to_wstring(GetCurrentProcessId())).c_str())) {}
    const HANDLE event;
    ~EndOfThread() { CloseHandle(event); }
};

// ---- the hook's side as far as both builds need it: lines, notices, scripts, keys ---------------------------------------------------------
struct Script { VincoScriptFn main; void* fiber; };
static std::vector<Script> g_scripts;
static std::vector<VincoKeyFn> g_keys;
static std::mutex g_listLock;  // of both: two plugins may be in their vincoStart at once
static void* g_mainFiber = nullptr;
static bool g_inScript = false;
static std::function<void()> g_whileStarting;  // called when a plugin registers its script, that is in the middle of its start
static VincoTextFn g_filter = nullptr;
static bool g_textFilter = false, g_direct = false, g_picture = false, g_block = false, g_mouse = false, g_place = false, g_clockFrozen = false,
            g_phase = false, g_mirror = false, g_task = false, g_watch = false;

static void WINAPI scriptBody(void* main) {
    reinterpret_cast<VincoScriptFn>(main)();
    for (;;) SwitchToFiber(g_mainFiber);
}
static void runScripts() {  // one turn for each, as in a tick
    g_inScript = true;
    for (Script& s : g_scripts) {
        if (!s.fiber) s.fiber = CreateFiber(0, scriptBody, reinterpret_cast<void*>(s.main));
        SwitchToFiber(s.fiber);
    }
    g_inScript = false;
}
static void press(unsigned long key) {
    for (const VincoKeyFn handler : std::vector<VincoKeyFn>(g_keys)) handler(key, 1, 0, 0, 0, 0, 0);
}
static int scriptsOf(HMODULE module) {
    const std::lock_guard<std::mutex> hold(g_listLock);
    return static_cast<int>(std::count_if(g_scripts.begin(), g_scripts.end(), [&](const Script& s) { return moduleOf(s.main) == module; }));
}
static int keysOf(HMODULE module) {
    const std::lock_guard<std::mutex> hold(g_listLock);
    return static_cast<int>(std::count_if(g_keys.begin(), g_keys.end(), [&](VincoKeyFn k) { return moduleOf(k) == module; }));
}

namespace vinco {
void sayText(const char* text) { note(text ? text : ""); }
int addScript(VincoScriptFn main) {
    if (!main || !moduleOf(main)) return 0;
    if (g_whileStarting) g_whileStarting();
    const std::lock_guard<std::mutex> hold(g_listLock);
    g_scripts.push_back({main, nullptr});
    return 1;
}
void wait(uint32_t) {
    if (g_inScript) SwitchToFiber(g_mainFiber);
}
void endScriptsOf(HMODULE plugin) {
    note("scripts end: " + nameOf(plugin));
    const std::lock_guard<std::mutex> hold(g_listLock);
    for (Script& s : g_scripts)
        if (moduleOf(s.main) == plugin && s.fiber) DeleteFiber(s.fiber);
    g_scripts.erase(std::remove_if(g_scripts.begin(), g_scripts.end(), [&](const Script& s) { return moduleOf(s.main) == plugin; }), g_scripts.end());
}
void addKeys(VincoKeyFn handler) {
    const std::lock_guard<std::mutex> hold(g_listLock);
    if (handler && std::find(g_keys.begin(), g_keys.end(), handler) == g_keys.end()) g_keys.push_back(handler);
}
void dropKeys(VincoKeyFn handler) { g_keys.erase(std::remove(g_keys.begin(), g_keys.end(), handler), g_keys.end()); }
void dropKeysOf(HMODULE plugin) {
    note("keys drop: " + nameOf(plugin));
    const std::lock_guard<std::mutex> hold(g_listLock);
    g_keys.erase(std::remove_if(g_keys.begin(), g_keys.end(), [&](VincoKeyFn k) { return moduleOf(k) == plugin; }), g_keys.end());
}
static bool g_possible = true;  // the clock and the phases can be switched in this game
bool clock::possible() { return g_possible; }
bool phases::possible() { return g_possible; }
int clock::freeze(int on) { return g_possible ? g_clockFrozen = on != 0, 1 : 0; }
int phases::hide(int, int on) { return g_possible || !on ? g_phase = on != 0, 1 : 0; }
int mirror::glass(const VincoRef*, const float*, uint32_t*) { return g_mirror = true, 0; }
uint32_t tasks::startObject(uint64_t, const float*) { return g_task = true, 1u; }
void watchCount(int, char* out, uint32_t size) { g_watch = true, giveText("counting", out, size); }
int input::padButtons(uint32_t* buttons) { if (buttons) *buttons = 0; return 0; }
void input::blockInputFor(uint32_t what, uint32_t) { g_block = what != 0; }
void overlay::notify(const char* text) { note(std::string("notice: ") + (text ? text : "")); }
void overlay::notifyPlace(int place) { g_place = place != 0; }
void overlay::mouseMode(int on) { g_mouse = on != 0; }
void overlay::textFilter(VincoTextFn filter) { g_filter = filter, g_textFilter = filter != nullptr; }
void overlay::directBegin() { g_direct = true; }
int overlay::textureBitmap() { return g_picture = true, 5; }
}  // namespace vinco

#ifdef PLUGIN_ALONE

// ======== the small plugin itself =========================================================================================================
static std::string g_doing;

static VincoHook standIn() {
    VincoHook h = vtest::makeHook();
    h.addScript = vinco::addScript, h.wait = vinco::wait, h.addKeys = vinco::addKeys, h.dropKeys = vinco::dropKeys;
    h.log = vinco::sayText, h.notify = vinco::overlay::notify, h.notifyPlace = vinco::overlay::notifyPlace;
    h.textFilter = vinco::overlay::textFilter, h.directBegin = vinco::overlay::directBegin, h.textureBitmap = vinco::overlay::textureBitmap;
    h.mouseMode = vinco::overlay::mouseMode, h.blockInputFor = vinco::input::blockInputFor, h.freezeClock = vinco::clock::freeze;
    h.hidePhase = vinco::phases::hide, h.mirrorGlass = vinco::mirror::glass, h.startObject = vinco::tasks::startObject;
    h.watchCount = vinco::watchCount, h.setDoing = [](const char* text) { g_doing = text; };
    return h;
}

struct Loaded {
    HMODULE module = nullptr;
    VincoStartFn start = nullptr;
    VincoStopFn stop = nullptr;
    explicit Loaded(const fs::path& file) : module(LoadLibraryW(file.c_str())) {
        start = reinterpret_cast<VincoStartFn>(GetProcAddress(module, "vincoStart"));
        stop = reinterpret_cast<VincoStopFn>(GetProcAddress(module, "vincoStop"));
    }
    void unload() {
        vinco::endScriptsOf(module), vinco::dropKeysOf(module);
        FreeLibrary(module);
    }
};
// 1 or 0 as answered; a fault or a C++ exception: its code
static DWORD guardedStart(VincoStartFn start, const VincoHook* hook) {
    __try { return static_cast<DWORD>(start(hook)); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return GetExceptionCode(); }
}
static DWORD guardedStop(VincoStopFn stop) {
    __try { return stop(), 0ul; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return GetExceptionCode(); }
}

static int run(const fs::path& plugin) {
    vtest::TempFolder own("testplugintest");
    const VincoHook table = standIn();
    const fs::path home = table.folder;
    const auto copyAs = [&](const char* name) {
        const fs::path to = own.path() / name;
        fs::copy_file(plugin, to, fs::copy_options::overwrite_existing);
        return to;
    };

    {   // start, key, turns of the script, stop
        const fs::path file = copyAs("plain.asi");
        Loaded p(file);
        if (!check("the plugin loads and exports vincoStart and vincoStop", p.module && p.start && p.stop)) return vtest::finish("testplugintest");
        check("loading alone does nothing", g_scripts.empty() && g_keys.empty() && g_events.empty(), allEvents);
        check("vincoStop before vincoStart is harmless", guardedStop(p.stop) == 0 && stopsOf(home, "plain.asi") == 0);
        check("vincoStart answers 1", guardedStart(p.start, &table) == 1);
        check("it registered one script and one key handler of its own", scriptsOf(p.module) == 1 && keysOf(p.module) == 1);
        check("it said so under its own name", whenWas("testplugin plain.asi: started") >= 0, allEvents);
        press(65);
        check("its key handler answers", whenWas("testplugin plain.asi: key 65") >= 0, allEvents);
        runScripts(), runScripts(), runScripts();
        check("its script gives each turn back", inOrder({"testplugin plain.asi: turn 1", "testplugin plain.asi: turn 2"}), allEvents);
        check("without an order it takes nothing", !g_textFilter && !g_direct && !g_clockFrozen && !g_watch && g_doing.empty());
        check("no mark before vincoStop", stopsOf(home, "plain.asi") == 0);
        check("vincoStop leaves its mark in the folder of the table", guardedStop(p.stop) == 0 && stopsOf(home, "plain.asi") == 1);
        check("the mark names the file that ran", bytesOf(home / "plain.asi.stopped") == file.u8string() + "\n", bytesOf(home / "plain.asi.stopped"));
        check("a second vincoStop is harmless", guardedStop(p.stop) == 0 && stopsOf(home, "plain.asi") == 2);
        p.unload();
        check("it goes when it is freed", !GetModuleHandleW(file.c_str()));
    }
    {   // versions: a table of an older hook ends in the middle, whatever lies behind it must not be touched
        Loaded p(copyAs("versions.asi"));
        SYSTEM_INFO system;
        GetSystemInfo(&system);
        const size_t page = system.dwPageSize, cut = offsetof(VincoHook, watchNames);
        auto* room = static_cast<char*>(VirtualAlloc(nullptr, 2 * page, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        DWORD before = 0;
        VirtualProtect(room + page, page, PAGE_NOACCESS, &before);
        VincoHook older = table;
        older.size = static_cast<uint32_t>(cut);
        std::memcpy(room + page - cut, &older, cut);
        check("a smaller table: runs with what is there", guardedStart(p.start, reinterpret_cast<const VincoHook*>(room + page - cut)) == 1);
        check("a smaller table: sees that a function is missing", whenWas("testplugin versions.asi: started without watchNext") >= 0, allEvents);
        guardedStop(p.stop);

        struct { VincoHook now; void* later[4]; } newer = {table, {}};
        newer.now.size = sizeof newer, newer.now.version = VINCO_VERSION + 1;
        forgetEvents();
        check("a larger table of a newer hook: runs", guardedStart(p.start, &newer.now) == 1 && whenWas("testplugin versions.asi: started") >= 0);
        guardedStop(p.stop);

        vinco::endScriptsOf(p.module), vinco::dropKeysOf(p.module);
        VincoHook tooNew = table;
        tooNew.oldest = VINCO_VERSION + 1;
        forgetEvents();
        check("a hook that no longer serves its version: answers 0", guardedStart(p.start, &tooNew) == 0);
        check("... after a line and a notice, with nothing registered",
              eventsWith("testplugin: ").size() == 1 && eventsWith("notice: ").size() == 1 && g_scripts.empty() && g_keys.empty(), allEvents);
        p.unload();
        VirtualFree(room, 0, MEM_RELEASE);
    }
    {   // the ways to misbehave, each only under its own name
        orders(L";no.asi:refuse;bad.asi:fault;thrown.asi:throw;end.asi:fault-stop;");
        Loaded no(copyAs("no.asi")), bad(copyAs("bad.asi")), thrown(copyAs("thrown.asi")), end(copyAs("end.asi"));
        check("refuse: answers 0", guardedStart(no.start, &table) == 0);
        check("fault: an access violation in vincoStart", guardedStart(bad.start, &table) == EXCEPTION_ACCESS_VIOLATION);
        check("throw: a C++ exception out of vincoStart", guardedStart(thrown.start, &table) == 0xE06D7363);
        check("these three have registered before", keysOf(no.module) == 1 && keysOf(bad.module) == 1 && scriptsOf(thrown.module) == 1 && g_textFilter);
        g_textFilter = false;  // the hook would take it back
        check("fault-stop: starts as usual", guardedStart(end.start, &table) == 1);
        check("fault-stop: an access violation in vincoStop, after its mark", guardedStop(end.stop) == EXCEPTION_ACCESS_VIOLATION && stopsOf(home, "end.asi") == 1);
        for (Loaded* p : {&no, &bad, &thrown, &end}) p->unload();
        check("all four go", !GetModuleHandleW(L"no.asi") && !GetModuleHandleW(L"bad.asi") && !GetModuleHandleW(L"thrown.asi") && !GetModuleHandleW(L"end.asi"));
    }
    {   // the thread that stays
        const EndOfThread end;
        orders(L";thread.asi:thread;");
        Loaded p(copyAs("thread.asi"));
        check("thread: starts as usual", guardedStart(p.start, &table) == 1);
        guardedStop(p.stop);
        p.unload();
        check("thread: keeps the file loaded", GetModuleHandleW(L"thread.asi") != nullptr);
        SetEvent(end.event);
        check("thread: lets it go at the event", until([] { return !GetModuleHandleW(L"thread.asi"); }));
    }
    {   // everything a plugin can leave behind
        orders(L";greedy.asi:leave;");
        Loaded p(copyAs("greedy.asi"));
        guardedStart(p.start, &table);
        check("leave: nothing before the script runs", !g_textFilter && !g_clockFrozen);
        runScripts();
        check("leave: takes everything", g_textFilter && g_direct && g_picture && g_block && g_mouse && g_place && g_clockFrozen && g_phase && g_mirror &&
                                             g_task && g_watch && !g_doing.empty());
        guardedStop(p.stop);
        check("leave: gives nothing back", g_textFilter && g_direct && g_picture && g_block && g_mouse && g_place && g_clockFrozen && g_phase && g_mirror &&
                                              g_task && g_watch && !g_doing.empty());
        p.unload();
    }
    {   // everything taken already in vincoStart; the words for the hook's guards against a bad start
        g_textFilter = g_direct = g_picture = g_block = g_mouse = g_place = g_clockFrozen = g_phase = g_mirror = g_task = g_watch = false, g_doing.clear();
        orders(L";early.asi:take;early.asi:refuse;");
        Loaded p(copyAs("early.asi"));
        check("take: everything, and then no", guardedStart(p.start, &table) == 0 && g_textFilter && g_block && g_mouse && g_place && g_clockFrozen && g_phase && g_mirror &&
                                                   g_task && g_watch && !g_doing.empty());
        guardedStop(p.stop);
        p.unload();
    }
    {
        const EndOfThread end;
        orders(L";slow.asi:hang;");
        Loaded p(copyAs("slow.asi"));
        g_watch = false;  // the last but one of what it takes
        std::atomic<DWORD> answer{99};
        std::thread start([&] { answer = guardedStart(p.start, &table); });
        const bool registered = until([] { return g_watch; });
        Sleep(50);
        check("hang: vincoStart does not come back", registered && answer == 99 && keysOf(p.module) == 1 && scriptsOf(p.module) == 1);
        SetEvent(end.event);
        start.join();
        check("hang: ... until the event, and runs then", answer == 1);
        guardedStop(p.stop);
        p.unload();
    }
    {
        orders(L";busy.asi:last-act;");
        Loaded p(copyAs("busy.asi"));
        check("last-act: starts as usual", guardedStart(p.start, &table) == 1 && scriptsOf(p.module) == 1);
        vinco::endScriptsOf(p.module), vinco::dropKeysOf(p.module);
        guardedStop(p.stop);
        check("last-act: one more script and key handler while it is being stopped", scriptsOf(p.module) == 1 && keysOf(p.module) == 1);
        p.unload();
        check("last-act: its thread has ended with vincoStop", !GetModuleHandleW(L"busy.asi"));
    }
    return vtest::finish("testplugintest");
}

#else

// ======== the hook's plugins ================================================================================================================
static std::wstring g_home, g_logs;
static fs::path g_copies, g_before;  // %LOCALAPPDATA%\VINCO of this run, and %TEMP%\VINCO, where they were
static const char* g_stamp = "2026-01-02_00-00-00";
static DWORD g_mainThread = 0;
static uint64_t g_running = 0;      // the native a script is said to be in
static bool g_resetWrong = false;   // a reset on another thread, or with the plugins' code gone already
static const char* g_resetFaults = "";  // the part whose reset faults

static std::vector<HMODULE> pluginsLoaded() {  // by address
    std::vector<HMODULE> found(2048);
    DWORD bytes = 0;
    EnumProcessModules(GetCurrentProcess(), found.data(), static_cast<DWORD>(found.size() * sizeof(HMODULE)), &bytes);
    found.resize(std::min(found.size(), bytes / sizeof(HMODULE)));
    found.erase(std::remove_if(found.begin(), found.end(), [](HMODULE m) { return _wcsicmp(pathOf(m).extension().c_str(), L".asi") != 0; }), found.end());
    return found;
}
static void reset(const char* part) {
    note(std::string("reset: ") + part);
    if (GetCurrentThreadId() != g_mainThread || pluginsLoaded().empty()) g_resetWrong = true;
    if (!std::strcmp(part, g_resetFaults)) *static_cast<volatile int*>(nullptr) = 1;
}

// Every .asi file that the hook asks Windows to load, also in vain. Mapping a file as data runs nothing in it, that is reading.
static std::vector<fs::path> g_loads;
static bool g_loadsWide = false;  // one was to look for its DLLs in other places than its own folder and those of Windows
static HMODULE(WINAPI* g_loadExW)(LPCWSTR, HANDLE, DWORD) = nullptr;
static HMODULE(WINAPI* g_loadExA)(LPCSTR, HANDLE, DWORD) = nullptr;
static HMODULE(WINAPI* g_loadW)(LPCWSTR) = nullptr;
static HMODULE(WINAPI* g_loadA)(LPCSTR) = nullptr;
static void noteLoad(const fs::path& file, DWORD flags = 0) {
    const DWORD error = GetLastError();
    const std::lock_guard<std::mutex> hold(g_lock);
    if (!(flags & (LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE)) && !_wcsicmp(file.extension().c_str(), L".asi"))
        g_loads.push_back(file), g_loadsWide |= flags != (LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    SetLastError(error);
}
static HMODULE WINAPI loadExW(LPCWSTR file, HANDLE none, DWORD flags) { return noteLoad(file ? file : L"", flags), g_loadExW(file, none, flags); }
static HMODULE WINAPI loadExA(LPCSTR file, HANDLE none, DWORD flags) { return noteLoad(file ? file : "", flags), g_loadExA(file, none, flags); }
static HMODULE WINAPI loadW(LPCWSTR file) { return noteLoad(file ? file : L""), g_loadW(file); }
static HMODULE WINAPI loadA(LPCSTR file) { return noteLoad(file ? file : ""), g_loadA(file); }
static void watchLoads() {  // the hook's files are linked into this program, so its import table is the way all their calls take
    const auto redirect = [](const char* function, auto* target, auto** before) {
        vtest::redirectImport(GetModuleHandleW(nullptr), "KERNEL32.dll", function, reinterpret_cast<void*>(target), reinterpret_cast<void**>(before));
    };
    redirect("LoadLibraryExW", loadExW, &g_loadExW), redirect("LoadLibraryExA", loadExA, &g_loadExA);
    redirect("LoadLibraryW", loadW, &g_loadW), redirect("LoadLibraryA", loadA, &g_loadA);
}
static bool askedToLoad(const char* name) {  // the file itself or a copy of it
    const std::lock_guard<std::mutex> hold(g_lock);
    return std::any_of(g_loads.begin(), g_loads.end(), [&](const fs::path& f) { return f.filename() == fs::u8path(name); });
}

// ---- time and turns: what the hook gets from Windows here does not depend on how busy the computer is ---------------------------------------------
constexpr DWORD kPatience = 3000;  // hook/plugins.cpp: so long it waits for one that hangs
constexpr long long kNoWait = 2500;  // ms: what took less did not wait for a plugin. Less than kPatience, and as much more than such a call needs as can be
static std::atomic<ULONGLONG> g_stands{0};  // the time the hook sees while it stands; 0: it goes on
static std::string g_beingStarted;          // the plugin the hook has named last
static std::function<bool()> g_headStart;   // set: a thread the hook makes runs first, until it has ended or this says that it is enough
static long long g_headStarts = 0;          // ms, all together
static ULONGLONG(WINAPI* g_ticks)() = nullptr;
static DWORD(WINAPI* g_waitOne)(HANDLE, DWORD) = nullptr;
static HANDLE(WINAPI* g_makeThread)(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD) = nullptr;
static ULONGLONG WINAPI ticks() { return g_stands ? g_stands.load() : g_ticks(); }
static bool toldToHang(const std::string& plugin) {
    wchar_t text[2048] = {};
    GetEnvironmentVariableW(L"VINCO_TESTPLUGIN", text, 2048);
    return std::wstring(text).find(L";" + fs::u8path(plugin).wstring() + L":hang") != std::wstring::npos;
}
static DWORD WINAPI waitOne(HANDLE what, DWORD ms) {  // one that does not hang gets all the time it needs
    return g_waitOne(what, ms == kPatience && GetCurrentThreadId() == g_mainThread && !toldToHang(g_beingStarted) ? 120000 : ms);
}
static HANDLE WINAPI makeThread(LPSECURITY_ATTRIBUTES security, SIZE_T stack, LPTHREAD_START_ROUTINE start, LPVOID with, DWORD flags, LPDWORD id) {
    const HANDLE thread = g_makeThread(security, stack, start, with, flags, id);
    const DWORD error = GetLastError();
    if (const auto began = RealTime::now(); thread && g_headStart && GetCurrentThreadId() == g_mainThread) {
        while (g_waitOne(thread, 5) == WAIT_TIMEOUT && !g_headStart() && msSince(began) < 60000) {}
        g_headStarts += msSince(began);
    }
    SetLastError(error);
    return thread;
}
static bool ownTime() {
    const auto redirect = [](const char* function, auto* target, auto** before) {
        return vtest::redirectImport(GetModuleHandleW(nullptr), "KERNEL32.dll", function, reinterpret_cast<void*>(target), reinterpret_cast<void**>(before));
    };
    return redirect("GetTickCount64", ticks, &g_ticks) && redirect("WaitForSingleObject", waitOne, &g_waitOne) && redirect("CreateThread", makeThread, &g_makeThread);
}
struct TimeStands {  // for the hook
    TimeStands() { g_stands = g_ticks(); }
    ~TimeStands() { goesOn(); }
    void goesOn() const { g_stands = 0; }
};

// Each stand-in has a body of its own (it notes its name), so that no two can have one address and a mixed-up field of the table shows.
#define STAND_IN(result, name, arguments, answer) \
    result name arguments { return note("called: " #name), answer; }
namespace vinco {
void say(const char* format, ...) {
    char line[8192];
    va_list values;
    va_start(values, format);
    std::vsnprintf(line, sizeof line, format, values);
    va_end(values);
    note(std::string("hook: ") + line);
    if (const std::string text = line, tail = " is being started"; text.rfind("plugin: ", 0) == 0 && text.size() > tail.size() + 8 && text.compare(text.size() - tail.size(), tail.size(), tail) == 0)
        g_beingStarted = text.substr(8, text.size() - tail.size() - 8);
}
std::wstring runFile(const char* base) { return g_logs + L"\\" + fs::u8path(base).wstring() + L"_" + fs::path(g_stamp).wstring() + L".log"; }
uint32_t logPath(const char* base, char* out, uint32_t size) { return giveText(fs::path(runFile(base)).u8string(), out, size); }
const std::wstring& homeFolder() { return g_home; }
const std::wstring& logFolder() { return g_logs; }
uint8_t* gameBase() { return reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)); }
uint64_t gameSize() { return 4096; }
uint32_t gameBuild() { return 1794606036u; }
bool knownBuild() { return true; }
bool readMemory(const void* from, void* to, size_t bytes) {
    SIZE_T done = 0;
    return ReadProcessMemory(GetCurrentProcess(), from, to, bytes, &done) && done == bytes;
}
static const NativeLine kLine = {0x562E51A9867EED7Dull, "SET_VEHICLE_FIXED", "e", "", "sure"};
const NativeLine* nativeLine(uint64_t id) { return id == kLine.id ? &kLine : nullptr; }
const NativeLine* nativeNamed(const char* name) { return std::strcmp(name, kLine.name) ? nullptr : &kLine; }
const NativeLine* nativeLines(int* count) { return *count = 1, &kLine; }
uint64_t runningNative() { return g_running; }
uint32_t lockDepth() { return 0; }
void giveLockBack(uint32_t, const char*) {}
DWORD tickThread() { return g_mainThread; }
bool inScript() { return g_inScript; }

STAND_IN(int, callNative, (uint64_t, const uint64_t*, int, uint64_t*, uint32_t*), VINCO_CALL_NOT_HERE)
STAND_IN(int, hasNative, (uint64_t), 1)
void clock::resetAfterPlugin() { reset("clock"), g_clockFrozen = false; }
STAND_IN(void, watchNames, (const char*, char*, uint32_t), void())
STAND_IN(void, watchStop, (char*, uint32_t), void())
STAND_IN(int, watchText, (char*, uint32_t), 0)
STAND_IN(uint64_t, watchNext, (uint64_t, char*, uint32_t), 0)
STAND_IN(int, padStick, (int, float*, float*), 0)
void overlay::keepPicture() { note("called: keepPicture"); }
int onhold::hold(const VincoHeld*, int, int, VincoHeldCount*) { return note("called: holdPictures"), 0; }
int onhold::light(const VincoLight*, int, int, VincoHeldCount*) { return note("called: holdLights"), 0; }
int onhold::limitShots(const VincoRef*, int, int, int, VincoShots*) { return note("called: limitShots"), 0; }
int ownpixels::hold(const VincoOwnPixels*, int, VincoOwnPixelsCount*) { return note("called: ownPixels"), 0; }
int feel::set(const VincoPadFeel*, int, VincoPadState*) { return note("called: padFeel"), 0; }
STAND_IN(int, answerNative, (uint64_t, VincoAnswerFn, void*), 0)
void watch::resetAfterPlugin() { reset("watch"), g_watch = false; }
namespace tasks {
STAND_IN(uint32_t, startPed, (uint64_t, const float*, float), 0)
STAND_IN(uint32_t, startVehicle, (uint64_t, const float*, float), 0)
STAND_IN(uint32_t, startGive, (const VincoRef*, uint32_t), 0)
STAND_IN(int, state, (uint32_t, VincoRef*), 3)
void resetAfterPlugin() { reset("tasks"), g_task = false; }
}
namespace parts {
STAND_IN(int, list, (const VincoRef*, uint32_t*, int), -1)
STAND_IN(int, add, (const VincoRef*, uint32_t), 0)
STAND_IN(int, drop, (const VincoRef*, uint32_t), 0)
}
namespace phases {
STAND_IN(void, show, (int, int, const uint8_t*), void())
void resetAfterPlugin() { reset("phases"), g_phase = false; }
}
namespace mirror {
STAND_IN(int, view, (const VincoRef*, const float*, uint32_t*), 0)
STAND_IN(void, off, (), void())
STAND_IN(int, hold, (const VincoRef*, const VincoRef*, const VincoMirrorHold*, VincoMirrorHeld*), 0)
void resetAfterPlugin() { reset("mirror"), g_mirror = false; }
}
namespace input {
STAND_IN(int, keyDown, (int), 0)
STAND_IN(void, blockInput, (uint32_t), void())
STAND_IN(void, blockKey, (int), void())
void resetAfterPlugin() { reset("input"), g_block = false; }
}
namespace overlay {
STAND_IN(bool, underWine, (), false)
bool gameInFront() { return true; }  // asked every tenth of a second
void waitUntilItPaints(DWORD) {}
STAND_IN(void, fill, (const VincoArea*, uint32_t), void())
void text(const char* utf8, float, float, const VincoTextLook*) { note(std::string("notice: ") + utf8); }
STAND_IN(void, polygon, (const float*, int, uint32_t), void())
STAND_IN(void, polygonBlend, (const float*, int, uint32_t, uint32_t, float, float, float, float), void())
STAND_IN(int, textureFile, (const char*), -1)
STAND_IN(int, textureUpdate, (int, const uint32_t*, int, int), 0)
STAND_IN(void, textureFree, (int), void())
STAND_IN(void, image, (int, const VincoArea*, const VincoPixels*, float), void())
STAND_IN(void, directEnd, (), void())
STAND_IN(void, directStays, (), void())
STAND_IN(void, sharp, (int), void())
STAND_IN(int, mousePosition, (float*, float*), 0)
STAND_IN(int, mouseWheel, (), 0)
void resetAfterPlugin() { reset("overlay"), g_textFilter = g_direct = g_picture = g_mouse = g_place = false; }
}
}  // namespace vinco

// ---- the table -------------------------------------------------------------------------------------------------------------------------------
static void tableCases() {
    using namespace vinco;
    const VincoHook* const h = hookTable();
    if (!check("there is a table", h != nullptr)) return;
    check("size and versions", h->size == sizeof(VincoHook) && h->version == VINCO_VERSION && h->oldest >= 1 && h->oldest <= h->version && h->hookVersion >= 0x010000);
    check("the game", h->gameBuild == gameBuild() && h->facts == VINCO_KNOWN_BUILD && h->gameBase == gameBase() && h->gameSize == gameSize());
    check("folder and logFolder", h->folder && h->folder == g_home && h->logFolder && h->logFolder == g_logs);
    check("no function is missing", vtest::missingFunction(*h) == 0, "at " + std::to_string(vtest::missingFunction(*h)));
    std::string wrong;
#define LEADS(field, function) if (h->field != &function) wrong += " " #field;
    LEADS(addScript, addScript) LEADS(wait, wait) LEADS(callNative, callNative) LEADS(hasNative, hasNative) LEADS(addKeys, addKeys)
    LEADS(dropKeys, dropKeys) LEADS(keyDown, input::keyDown) LEADS(blockInput, input::blockInput) LEADS(blockInputFor, input::blockInputFor)
    LEADS(blockKey, input::blockKey) LEADS(mouseMode, overlay::mouseMode) LEADS(mousePosition, overlay::mousePosition)
    LEADS(mouseWheel, overlay::mouseWheel) LEADS(fill, overlay::fill) LEADS(text, overlay::text)
    LEADS(polygon, overlay::polygon) LEADS(polygonBlend, overlay::polygonBlend)
    LEADS(textureFile, overlay::textureFile) LEADS(textureBitmap, overlay::textureBitmap) LEADS(textureUpdate, overlay::textureUpdate)
    LEADS(textureFree, overlay::textureFree) LEADS(image, overlay::image)
    LEADS(directBegin, overlay::directBegin) LEADS(directEnd, overlay::directEnd) LEADS(textFilter, overlay::textFilter)
    LEADS(sharp, overlay::sharp) LEADS(notify, overlay::notify) LEADS(notifyPlace, overlay::notifyPlace) LEADS(freezeClock, clock::freeze)
    LEADS(hidePhase, phases::hide) LEADS(showPhase, phases::show) LEADS(mirrorGlass, mirror::glass) LEADS(mirrorView, mirror::view)
    LEADS(mirrorOff, mirror::off) LEADS(startPed, tasks::startPed) LEADS(startVehicle, tasks::startVehicle)
    LEADS(startObject, tasks::startObject) LEADS(startGive, tasks::startGive) LEADS(taskState, tasks::state) LEADS(vehicleParts, parts::list)
    LEADS(addVehiclePart, parts::add) LEADS(dropVehiclePart, parts::drop) LEADS(log, sayText) LEADS(logPath, logPath) LEADS(hookList, hookList)
    LEADS(lastCrash, lastCrash) LEADS(setDoing, setDoing) LEADS(watchNames, watchNames) LEADS(watchCount, watchCount)
    LEADS(watchStop, watchStop) LEADS(watchState, watchText) LEADS(watchNext, watchNext)
    LEADS(padStick, padStick) LEADS(keepPicture, overlay::keepPicture) LEADS(holdPictures, onhold::hold) LEADS(holdLights, onhold::light) LEADS(answerNative, answerNative) LEADS(limitShots, onhold::limitShots)
    LEADS(ownPixels, ownpixels::hold) LEADS(padFeel, feel::set)
    LEADS(noteStep, noteStep) LEADS(noteState, noteState) LEADS(steps, stepList) LEADS(padButtons, input::padButtons) LEADS(directStays, overlay::directStays)
    LEADS(mirrorHold, mirror::hold)
#undef LEADS
    check("each field leads to its own function", wrong.empty(), wrong);
}

// ---- the list of detours ---------------------------------------------------------------------------------------------------------------------
static volatile int g_calls = 0;
__declspec(noinline) static int ownFunction(int a) { return g_calls = g_calls + a, g_calls * 3 + 1; }
__declspec(noinline) static int otherFunction(int a) { return g_calls = g_calls - a, g_calls * 5 + 2; }
static int (*g_original)(int) = nullptr, (*g_otherOriginal)(int) = nullptr;
static int instead(int a) { return g_original(a) + 1000; }
static int insteadOther(int a) { return g_otherOriginal(a) + 1000; }

static void listCases() {
    vinco::Detours& d = vinco::detours();
    void* const own = reinterpret_cast<void*>(ownFunction);
    d.prepare({"a place that is on", own, reinterpret_cast<void*>(instead), reinterpret_cast<void**>(&g_original)});
    d.prepare({"a place that is off", reinterpret_cast<void*>(otherFunction), reinterpret_cast<void*>(insteadOther), reinterpret_cast<void**>(&g_otherOriginal)});
    d.prepare({"a place this system does not have", nullptr, reinterpret_cast<void*>(instead), reinterpret_cast<void**>(&g_original)});
    d.wish(own, true);
    d.commit();
    const uint32_t need = vinco::hookList(nullptr, 0);
    std::string list(need + 8, '?');
    check("list of detours: tells the room it needs", need > 1 && vinco::hookList(list.data(), need - 1) == need && list == std::string(need + 8, '?'));
    check("list of detours: writes with exactly that room", vinco::hookList(list.data(), need) == need && list[need - 1] == 0 && list[need] == '?');
    list.resize(need ? need - 1 : 0);
    check("list of detours: name, on, module and distance", std::regex_search(list, std::regex("(^|\n)a place that is on\ton\t[^\t\n]+\\+(0x)?[0-9A-Fa-f]+\n")), list);
    check("list of detours: one that waits is off", std::regex_search(list, std::regex("(^|\n)a place that is off\toff\t[^\t\n]+\n")), list);
    check("list of detours: name, off, no place", list.find("a place this system does not have\toff\t-\n") != std::string::npos, list);
    d.wish(own, false);
    d.commit();
}

// ---- the crash report --------------------------------------------------------------------------------------------------------------------------
struct Sixteen { char before[16]; int value; };
static Sixteen* volatile g_sixteen = nullptr;
__declspec(noinline) static void writeToSixteen() {
    g_sixteen->value = 1;  // the address 0x10 stands in no register: a report that has it knows it from the fault
    g_calls = g_calls + 1;
}
__declspec(noinline) static void repairForMenu() { writeToSixteen(), g_calls = g_calls + 1; }
static bool liesIn(void (*function)(), uint64_t offset) {  // offset in this program; both functions above are shorter than 32 bytes
    const uint8_t* start = reinterpret_cast<const uint8_t*>(function);
    if (*start == 0xE9) {  // a debug build calls through a table of jumps
        int32_t distance;
        std::memcpy(&distance, start + 1, 4);
        start += 5 + distance;
    }
    const uint64_t first = start - reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
    return offset >= first && offset < first + 32;
}
static int crashNow() {  // in a process of its own; stands for an earlier run
    g_stamp = "2026-01-01_00-00-00";
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    vinco::keepCrashFilter();
    vinco::setDoing("VEHICLE > Repair");
    g_running = 0x562E51A9867EED7Dull;
    repairForMenu();
    return 0;
}
static void crashCases() {
    const fs::path self = pathOf(nullptr);
    const vtest::ProgramEnd died = vtest::runProgram(self, {L"--crash", g_home}, std::chrono::seconds(20));
    if (!check("crash: the other process starts", !std::holds_alternative<vtest::NotStarted>(died), vtest::told(died))) return;
    check("crash: it ends with its access violation", vtest::exitedWith(died, EXCEPTION_ACCESS_VIOLATION), vtest::told(died));

    const uint32_t need = vinco::lastCrash(nullptr, 0);
    std::string report(need ? need : 1, 0);
    check("crash: there is a report of the earlier run", need > 1 && vinco::lastCrash(report.data(), need) == need);
    report.resize(need ? need - 1 : 0);
    const std::string file = report.rfind("File: ", 0) == 0 ? report.substr(6, report.find_first_of("\r\n") - 6) : "";
    // A path from the folder of the hook on is as good as a whole one, which holds the player's Windows name.
    const fs::path place = fs::path(g_home).parent_path() / fs::u8path(file);
    std::error_code e;
    check("crash: its first line leads to the file", place.filename().u8string().find("2026-01-01_00-00-00") != std::string::npos && fs::is_regular_file(place, e), report);

    // The line with the kind of the fault has to hold the place, the other lines the way there; an address belongs to the word for the write.
    const std::regex codeAt(self.stem().u8string() + "[^ \t\r\n+]*\\+(?:0x)?([0-9A-Fa-f]+)", std::regex::icase);
    const std::regex write("writ|wrote", std::regex::icase), sixteen("(0x0*|\\b0{6,})10\\b", std::regex::icase);
    bool kind = false, wrote = false, address = false, at = false, caller = false;
    int stack = 0;
    std::istringstream lines(report);
    for (std::string text; std::getline(lines, text);) {
        const bool isKind = std::regex_search(text, std::regex("C0000005", std::regex::icase)), isWrite = std::regex_search(text, write);
        kind |= isKind, wrote |= isWrite, address |= isWrite && std::regex_search(text, sixteen);
        for (std::sregex_iterator m(text.begin(), text.end(), codeAt), end; m != end; ++m) {
            const uint64_t offset = std::strtoull((*m)[1].str().c_str(), nullptr, 16);
            if (isKind) at |= liesIn(writeToSixteen, offset);
            else ++stack, caller |= liesIn(repairForMenu, offset);
        }
    }
    check("crash: the kind of the fault", kind, report);
    check("crash: that it was a write", wrote, report);
    check("crash: the address, on the line that tells of the write", address, report);
    check("crash: the place, on the line with the kind", at, report);
    check("crash: code addresses of the stack, the caller among them", stack >= 2 && caller, report);
    check("crash: the native with its name", report.find("SET_VEHICLE_FIXED") != std::string::npos, report);
    check("crash: what the menu said last", report.find("VEHICLE > Repair") != std::string::npos, report);
}

// ---- start, stop, reload -------------------------------------------------------------------------------------------------------------------------
static fs::path home() { return g_home; }
static bool copiesGone() {  // a virus scanner may still look at a file that was just closed
    return until([] {
        std::error_code e;
        return !fs::exists(g_copies, e) || fs::is_empty(g_copies, e);
    });
}
static HMODULE only() {
    const std::vector<HMODULE> all = pluginsLoaded();
    return all.size() == 1 ? all[0] : nullptr;
}
static bool isCopy(HMODULE module) {  // %LOCALAPPDATA%\VINCO\<process id>-<n>\<name>
    std::error_code e;
    const fs::path folder = pathOf(module).parent_path();
    return module && fs::equivalent(folder.parent_path(), g_copies, e) && folder.filename().wstring().rfind(std::to_wstring(GetCurrentProcessId()) + L"-", 0) == 0;
}
static void onOwnKey(unsigned long, unsigned short, unsigned char, int, int, int, int) {}
static HMODULE self() { return GetModuleHandleW(nullptr); }
static bool reload() {  // patient: how busy the machine is must not decide what comes in this tick and what in a later one
    vinco::askReload();
    return vinco::reloadIfAsked(20'000);
}
static void clearPlugins() {
    std::error_code e;
    for (const fs::path& folder : {home(), home() / "plugins", home().parent_path()})
        for (const auto& entry : fs::directory_iterator(folder, e))
            if (entry.path().extension() == ".asi" || entry.path().extension() == ".ASI") fs::remove_all(entry.path(), e);
}
static std::string swapped(std::string bytes, const std::string& from, const std::string& to) {  // the same length, everywhere
    for (size_t at = 0; (at = bytes.find(from, at)) != std::string::npos; at += to.size()) bytes.replace(at, from.size(), to);
    return bytes;
}
static void put(const fs::path& file, const std::string& bytes) {
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary | std::ios::trunc).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

static std::string toldOf(const std::string& plugin) {  // the hook's lines about it, without what differs between any two plugins: name, copy, addresses
    std::string all;
    for (std::string line : eventsWith("hook: ", plugin)) {
        line = std::regex_replace(line, std::regex(std::to_string(GetCurrentProcessId()) + "-[0-9]+"), "copy");
        for (size_t at; (at = line.find(plugin)) != std::string::npos;) line.replace(at, plugin.size(), "*");
        all += std::regex_replace(line, std::regex("\\b(0x)?[0-9A-Fa-f]{9,16}\\b"), "address") + "\n";
    }
    return all;
}

static void oneCases(const std::string& plugin) {
    const fs::path menu = home() / "VINCO.asi";
    // Left by earlier runs: one nobody uses, one that a running process (4 is Windows itself) holds open.
    put(g_copies / "4294967290-1" / "VINCO.asi", "old"), put(g_before / "4294967290-1" / "VINCO.asi", "older");
    put(g_copies / "4-1" / "VINCO.asi", "in use"), put(g_copies / "4-2" / "VINCO.asi", "not in use just now");
    const HANDLE held = CreateFileW((g_copies / "4-1" / "VINCO.asi").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    put(menu, plugin);
    vinco::addKeys(onOwnKey);

    check("the plugin is found and runs, exactly one", vinco::startPlugins() == 1 && pluginsLoaded().size() == 1, allEvents);
    check("it has told of its start, and the hook names it, too", whenWas("testplugin VINCO.asi: started") >= 0 && !eventsWith("hook: ", "VINCO.asi").empty(), allEvents);
    check("copies of an earlier run are cleared away", !fs::exists(g_copies / "4294967290-1"));
    check("also where they were before", !fs::exists(g_before / "4294967290-1"));
    check("... those of a running one stay, whether it holds them or not",
          bytesOf(g_copies / "4-1" / "VINCO.asi") == "in use" && bytesOf(g_copies / "4-2" / "VINCO.asi") == "not in use just now");
    CloseHandle(held);
    fs::remove_all(g_copies / "4-1"), fs::remove_all(g_copies / "4-2");
    std::wstring line = L"\"" + pathOf(nullptr).wstring() + L"\"";
    STARTUPINFOW how = {sizeof how};
    PROCESS_INFORMATION other = {};
    if (check("(another process of the same user)", CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &how, &other))) {
        const fs::path its = g_copies / (std::to_wstring(other.dwProcessId) + L"-1") / "VINCO.asi";
        put(its, "of another game");
        vinco::stopPlugins(), vinco::startPlugins();
        const bool stayed = fs::exists(its);
        TerminateProcess(other.hProcess, 0), WaitForSingleObject(other.hProcess, 5000);
        CloseHandle(other.hThread), CloseHandle(other.hProcess);
        vinco::stopPlugins(), vinco::startPlugins();
        check("... they stay as long as it runs, and go at the first start after it", stayed && !fs::exists(its.parent_path()));
        std::error_code e;
        fs::remove(home() / "VINCO.asi.stopped", e);
        forgetEvents();
    }
    const HMODULE first = only();
    const fs::path firstPath = pathOf(first);
    if (!check("it runs from a copy in the folder of copies", first && isCopy(first), firstPath.u8string())) return;
    check("its script and its key handler are there beside the test's", scriptsOf(first) == 1 && keysOf(first) == 1 && keysOf(self()) == 1);

    const std::string newer = plugin + std::string(512, 'n');  // bytes behind the end of a DLL do no harm
    put(menu, newer);
    check("its file can be overwritten while it runs", bytesOf(menu) == newer && bytesOf(firstPath) == plugin);
    forgetEvents();
    check("no reload without being asked", !vinco::reloadIfAsked() && only() == first && g_events.empty(), allEvents);

    vinco::clock::freeze(1);
    vinco::askReload(), vinco::askReload();
    check("asking alone changes nothing", only() == first && stopsOf(home(), "VINCO.asi") == 0);
    check("reload", vinco::reloadIfAsked());
    const HMODULE second = only();
    check("reload: one plugin afterwards, from another copy", second && isCopy(second) && pathOf(second) != firstPath, pathOf(second).u8string());
    check("reload: the old copy is gone from the process", !GetModuleHandleW(firstPath.c_str()));
    check("reload: ... and from the disk", until([&] { return !fs::exists(firstPath.parent_path()); }));
    check("reload: the new file runs", bytesOf(pathOf(second)) == newer);
    check("reload: vincoStop ran once, in the old copy", bytesOf(home() / "VINCO.asi.stopped") == firstPath.u8string() + "\n", bytesOf(home() / "VINCO.asi.stopped"));
    check("reload: scripts end, keys go, then vincoStop, then the new start",
          inOrder({"scripts end: VINCO.asi", "keys drop: VINCO.asi", "testplugin VINCO.asi: stopped", "testplugin VINCO.asi: started"}), allEvents);
    check("reload: one notice", eventsWith("notice: ").size() == 1, allEvents);
    check("reload: what the old one registered is forgotten, what others registered stays",
          g_scripts.size() == 1 && scriptsOf(second) == 1 && g_keys.size() == 2 && keysOf(second) == 1 && keysOf(self()) == 1);
    forgetEvents();
    press(66), runScripts();
    check("reload: key and script of the new one work", whenWas("testplugin VINCO.asi: key 66") >= 0 && whenWas("testplugin VINCO.asi: turn 1") >= 0, allEvents);
    check("reload: the frozen script clock runs again", !g_clockFrozen);
    check("asked twice is one reload", !vinco::reloadIfAsked() && only() == second);
}

static void takenBackCases() {
    orders(L";VINCO.asi:leave;");
    reload();  // its script looks at the order when it begins
    runScripts();
    check("(the plugin has taken everything)", g_textFilter && g_direct && g_picture && g_block && g_mouse && g_place && g_clockFrozen && g_phase && g_mirror && g_task &&
                                                   g_watch && std::string(vinco::doing()) == "testplugin");
    orders(nullptr);
    forgetEvents();
    g_resetWrong = false;
    reload();
    check("taken back: text filter, direct frame, pictures, mouse, place of notices", !g_textFilter && !g_direct && !g_picture && !g_mouse && !g_place);
    check("taken back: blocked input", !g_block);
    check("taken back: script clock, phases, mirror", !g_clockFrozen && !g_phase && !g_mirror);
    check("taken back: things under way, watcher", !g_task && !g_watch);
    check("taken back: what it said it was doing", !*vinco::doing(), vinco::doing());
    const int stopped = whenWas("testplugin VINCO.asi: stopped"), started = whenWas("testplugin VINCO.asi: started");
    std::string wrong;
    for (const char* part : {"clock", "tasks", "phases", "mirror", "watch", "input", "overlay"}) {
        const int at = whenWas(std::string("reset: ") + part);
        if (at < stopped || at > started) wrong += std::string(" ") + part;
    }
    check("... each part after vincoStop and before the next start", stopped >= 0 && wrong.empty(), wrong + allEvents());
    check("... on the tick thread and while the plugin's code is still there", !g_resetWrong);
    g_resetFaults = "clock";
    forgetEvents();
    const bool all = reload();
    g_resetFaults = "";
    check("a fault while one part is taken back: the others follow, and the plugin runs again", all && only() && whenWas("reset: overlay") > whenWas("reset: clock") &&
                                                                                                          whenWas("testplugin VINCO.asi: started") > 0, allEvents);
}

static void threadCases() {
    const EndOfThread end;
    forgetEvents();
    reload();
    const size_t usual = eventsWith("hook: ").size();
    orders(L";VINCO.asi:thread;");
    reload();
    orders(nullptr);
    const HMODULE old = only();
    const fs::path oldPath = pathOf(old);
    forgetEvents();
    check("a thread holds the old copy: the reload goes on", old && reload() && pluginsLoaded().size() == 2 && GetModuleHandleW(oldPath.c_str()) == old);
    check("... with nothing of the old one left registered", scriptsOf(old) == 0 && keysOf(old) == 0 && g_scripts.size() == 1);
    check("... and the log says it", eventsWith("hook: ").size() > usual, allEvents);
    SetEvent(end.event);
    check("... it goes with its thread", until([&] { return !GetModuleHandleW(oldPath.c_str()); }));
    reload();
    check("... and the next reload clears its file away", until([&] { return !fs::exists(oldPath.parent_path()); }));
}

static void manyCases(const std::string& plugin) {
    const fs::path more = home() / "plugins", beside = home().parent_path();
    // Old names on purpose: a plugin made for the old hook must be told apart by its import table, not by its texts.
    const std::string noStart = swapped(plugin, "vincoStart", "vincoStarx"), forOther = swapped(noStart, "KERNEL32.dll", "ViceHook.dll");
    // Every plugin here has the text "ViceHook.dll" among its data and has to run all the same. This one says vincoStart, but does not export it:
    const std::string saysStart = swapped(noStart, "NoExport!!", "vincoStart");
    check("(the made-up files differ from the plugin)", noStart != plugin && forOther != noStart && saysStart != noStart &&
                                                            plugin.find("ViceHook.dll") != std::string::npos);
    put(beside / "0_beside.asi", plugin);
    put(beside / "1_not_ours.asi", noStart), put(beside / "2_says_start.asi", saysStart), put(beside / "3_cut_off.asi", plugin.substr(0, 1024));
    put(more / "a_refuses.asi", plugin), put(more / "b_faults.asi", plugin), put(more / "c_throws.asi", plugin);
    put(more / "d_runs.asi", plugin), put(more / "e_ends_badly.asi", plugin), put(more / "f_upper.ASI", plugin);
    put(more / "g_no_start.asi", noStart), put(more / "h_for_other.asi", forOther), put(more / "i_broken.asi", "this is no DLL");
    put(more / "VINCO.asi", plugin), put(beside / "e_ends_badly.asi", plugin);  // names that run already
    put(more / "j_long.asi_old", plugin), put(more / "k_long.asix", plugin), put(more / "readme.txt", "text");
    fs::create_directories(more / "l_folder.asi");
    orders(L";a_refuses.asi:refuse;b_faults.asi:fault;c_throws.asi:throw;e_ends_badly.asi:fault-stop;");

    vinco::stopPlugins();
    check("all plugins stopped: only the test's key handler is left", pluginsLoaded().empty() && g_scripts.empty() && g_keys.size() == 1 && keysOf(self()) == 1);
    forgetEvents();
    const int count = vinco::startPlugins();
    check("several plugins: five run, the bad ones do not keep them away", count == 5 && pluginsLoaded().size() == 5, std::to_string(count) + allEvents());
    std::string order, expected = " VINCO.asi d_runs.asi e_ends_badly.asi f_upper.ASI 0_beside.asi";
    for (const std::string& e : eventsWith("testplugin ", ": started")) order += " " + e.substr(11, e.find(": ") - 11);
    check("order: the menu, the folder plugins by name, then those beside the hook", order == expected, order);
    check("a second file of the same name is left out, with a line for each", eventsWith("hook: ", "second VINCO.asi").size() == 1 && eventsWith("hook: ", "second e_ends_badly.asi").size() == 1, allEvents);
    check("nothing of those that did not start is left registered", g_scripts.size() == 5 && g_keys.size() == 6 && !g_textFilter);
    check("... and each of them was stopped, for it may have begun something", stopsOf(home(), "a_refuses.asi") == 1 && stopsOf(home(), "b_faults.asi") == 1 && stopsOf(home(), "c_throws.asi") == 1);
    std::string silent;
    for (const char* name : {"0_beside", "a_refuses", "b_faults", "c_throws", "g_no_start", "h_for_other", "i_broken"})
        if (eventsWith("hook: ", name).empty()) silent += std::string(" ") + name;
    check("the log names each file that is refused or lies in the wrong place", silent.empty(), silent + allEvents());
    check("a plugin made for another hook: a line and no notice, the menu has a list of them", eventsWith("notice: ").empty() && eventsWith("plugin: ", "h_for_other").size() + eventsWith("hook: ", "h_for_other").size() == 1, allEvents);
    check("(what the hook loads is seen)", askedToLoad("VINCO.asi") && askedToLoad("d_runs.asi") && askedToLoad("0_beside.asi"));
    check("made for another hook: read, never loaded, not even in vain", !askedToLoad("h_for_other.asi"));
    std::string loaded;
    for (const char* name : {"1_not_ours.asi", "2_says_start.asi", "3_cut_off.asi", "g_no_start.asi"})
        if (askedToLoad(name)) loaded += std::string(" ") + name;
    check("files that do not export vincoStart: read, never loaded, also in the folder plugins", loaded.empty(), loaded);
    check("a plugin's DLLs are looked for in its folder and in those of Windows only", !g_loadsWide);

    // The wording is free: a started plugin shows how a good result reads, a refused one has to read differently.
    const std::string good = toldOf("d_runs.asi");
    std::string same;
    for (const char* name : {"a_refuses.asi", "b_faults.asi", "c_throws.asi", "g_no_start.asi", "h_for_other.asi", "i_broken.asi"})
        if (toldOf(name) == good) same += std::string(" ") + name;
    check("the log tells the result: no refused file reads like a started one", !good.empty() && same.empty(), same + allEvents());
    check("the log tells the Windows error: 193 for a file that is no DLL", std::regex_search(toldOf("i_broken.asi"), std::regex("\\b(193|0x0*C1)\\b", std::regex::icase)), allEvents);

    std::error_code e;
    fs::remove(more / "d_runs.asi", e), fs::remove(more / "f_upper.ASI", e), fs::remove(more / "h_for_other.asi", e);
    forgetEvents();
    g_resetWrong = false;
    check("reload of several", !e && reload() && pluginsLoaded().size() == 3, allEvents);
    check("... a fault in vincoStop does not stop it", stopsOf(home(), "e_ends_badly.asi") == 1 && whenWas("testplugin e_ends_badly.asi: started") >= 0);
    int lastStop = -1, firstStart = whenWas("testplugin VINCO.asi: started");
    for (const char* name : {"VINCO.asi", "d_runs.asi", "e_ends_badly.asi", "f_upper.ASI", "0_beside.asi"})
        lastStop = std::max(lastStop, inOrder({std::string("scripts end: ") + name, std::string("keys drop: ") + name, std::string("testplugin ") + name + ": stopped"})
                                          ? whenWas(std::string("testplugin ") + name + ": stopped") : INT_MAX);
    const int reset = whenWas("reset: overlay");
    check("... all have ended before anything is taken back, and that comes before the first start", lastStop < reset && reset < firstStart && !g_resetWrong, allEvents);
    const std::vector<std::string> notices = eventsWith("notice: ");
    check("... one notice: five stopped, three started",
          notices.size() == 1 && notices[0].find('5') != std::string::npos && notices[0].find('3') != std::string::npos, allEvents);
    orders(nullptr);
    check("stop tells how many", vinco::stopPlugins() == 3 && pluginsLoaded().empty());
    check("the folder of copies is empty in the end", copiesGone());
}

static void withoutCases(const std::string& plugin) {
    clearPlugins();
    forgetEvents();
    check("no VINCO.asi: nothing runs", vinco::startPlugins() == 0 && pluginsLoaded().empty());
    check("no VINCO.asi: the log and the screen say it", !eventsWith("hook: ").empty() && until([] { return !eventsWith("notice: ", "VINCOHook.dll").empty(); }), allEvents);
    put(home() / "VINCO.asi", plugin);
    forgetEvents();
    check("no VINCO.asi: put there later, a reload starts it", reload() && only() && scriptsOf(only()) == 1 && keysOf(only()) == 1, allEvents);
    const std::vector<std::string> notices = eventsWith("notice: ");
    check("... one notice: one started", notices.size() == 1 && notices[0].find('1') != std::string::npos, allEvents);
    check("... and it can be stopped", vinco::stopPlugins() == 1 && pluginsLoaded().empty() && copiesGone());

    // Asked for while the plugins are being started, on another thread than that of the ticks: it has to wait, not to hang.
    bool during = true;
    g_whileStarting = [&] { vinco::askReload(), during = vinco::reloadIfAsked(); };
    const int began = vinco::startPlugins();
    g_whileStarting = nullptr;
    const HMODULE before = only();
    const fs::path beforePath = pathOf(before);
    check("a reload that is asked for during a start does not come into it", began == 1 && before && !during);
    check("... but in the next tick", vinco::reloadIfAsked() && only() && pathOf(only()) != beforePath);
    vinco::stopPlugins();

    SetFileAttributesW((home() / "VINCO.asi").c_str(), FILE_ATTRIBUTE_READONLY);
    check("a plugin whose file may only be read runs, too", vinco::startPlugins() == 1 && vinco::stopPlugins() == 1);
    check("... and its copy goes with it", copiesGone());
    SetFileAttributesW((home() / "VINCO.asi").c_str(), FILE_ATTRIBUTE_NORMAL);

    put(home() / "VINCO.asi", "half a download");
    forgetEvents();
    check("a VINCO.asi that is broken: nothing runs, one notice says what to do", vinco::startPlugins() == 0 && eventsWith("notice: ").size() == 1 && eventsWith("notice: ", "VINCO.asi").size() == 1, allEvents);
    vinco::stopPlugins(), put(home() / "VINCO.asi", plugin);
    orders(L";VINCO.asi:refuse;");
    forgetEvents();
    check("one that only refuses says itself why: no notice of the hook", vinco::startPlugins() == 0 && eventsWith("notice: ").empty(), allEvents);
    vinco::stopPlugins(), orders(nullptr);

    std::error_code e;
    fs::remove_all(g_copies, e);
    put(g_copies, "a file where the folder of copies should be");
    forgetEvents();
    check("no copy possible: the file itself runs", vinco::startPlugins() == 1 && only() && fs::equivalent(pathOf(only()), home() / "VINCO.asi", e), allEvents);
    check("... and the log says it", !eventsWith("hook: ").empty());
    check("... it stops, and its file stays", vinco::stopPlugins() == 1 && pluginsLoaded().empty() && bytesOf(home() / "VINCO.asi") == plugin);
}

// What the threads of a plugin register until vincoStop has waited for their end: it must not outlive the code.
static void lastActCases(const std::string& plugin) {
    clearPlugins();
    put(home() / "VINCO.asi", plugin);
    orders(L";VINCO.asi:last-act;");
    vinco::startPlugins();
    vinco::stopPlugins();
    check("a thread of the plugin registers something while vincoStop waits for it: nothing is left when all are stopped", g_scripts.empty() && g_keys.size() == 1 && keysOf(self()) == 1,
          std::to_string(g_scripts.size()) + " scripts, " + std::to_string(g_keys.size()) + " key handlers");
    vinco::startPlugins();
    orders(nullptr);
    const bool again = reload();
    check("what a thread of the plugin registers while vincoStop waits for it goes with the plugin", again && only() && g_scripts.size() == 1 && scriptsOf(only()) == 1 &&
                                                                                                         g_keys.size() == 2 && keysOf(only()) == 1 && keysOf(self()) == 1,
          std::to_string(g_scripts.size()) + " scripts, " + std::to_string(g_keys.size()) + " key handlers");
    put(home() / "plugins" / "says_no.asi", plugin);
    orders(L";says_no.asi:last-act;says_no.asi:refuse;");
    const bool started = reload();
    orders(nullptr);
    check("... also when it did not want to run", started && only() && g_scripts.size() == 1 && g_keys.size() == 2, std::to_string(g_scripts.size()) + " scripts");
    vinco::stopPlugins();
}

static bool nothingTaken() { return !g_textFilter && !g_block && !g_mouse && !g_place && !g_clockFrozen && !g_phase && !g_mirror && !g_task && !g_watch && !*vinco::doing(); }

// A plugin that takes something in its vincoStart and then does not run: nobody would ever give it back.
static void badStartCases(const std::string& plugin) {
    clearPlugins();
    put(home() / "VINCO.asi", plugin), put(home() / "plugins" / "greedy.asi", plugin);
    for (const wchar_t* how : {L"fault", L"refuse", L"throw"}) {
        orders((std::wstring(L";greedy.asi:take;greedy.asi:") + how + L";").c_str());
        forgetEvents();
        g_resetWrong = g_direct = g_picture = false;
        const int count = vinco::startPlugins();
        const std::string what = "taken in a vincoStart that ends with " + fs::path(how).u8string() + ": ";
        check(what + "all of it is taken back", count == 1 && nothingTaken() && !g_resetWrong, allEvents);
        check(what + "... after vincoStop, while its code is there", whenWas("reset: clock") > whenWas("testplugin greedy.asi: stopped") && whenWas("testplugin greedy.asi: stopped") > 0, allEvents);
        check(what + "... but not the pictures, the menu draws already", whenWas("reset: overlay") < 0 && g_direct && g_picture);
        check(what + "... and the menu runs", only() && scriptsOf(only()) == 1 && keysOf(only()) == 1);
        orders(nullptr);
        vinco::stopPlugins();
    }
    put(home() / "plugins" / "before.asi", plugin);
    orders(L";before.asi:take;greedy.asi:take;greedy.asi:refuse;greedy.asi:give-back;");
    const int count = vinco::startPlugins();
    check("a plugin that runs has switched something in its vincoStart, the next one does not run: that of the first one counts",
          count == 2 && g_textFilter && g_mouse && g_place && g_clockFrozen && g_phase && *vinco::doing() && moduleOf(g_filter) == GetModuleHandleW(L"before.asi"), allEvents);
    orders(nullptr);
    vinco::stopPlugins();
}

// A vincoStart that does not come back in time: it waits for something, or shows a window of its own.
static const void* scriptIn(HMODULE module) {
    const auto at = std::find_if(g_scripts.begin(), g_scripts.end(), [&](const Script& s) { return moduleOf(s.main) == module; });
    return at == g_scripts.end() ? nullptr : reinterpret_cast<const void*>(at->main);
}
static HMODULE pluginNamed(const wchar_t* name) {
    for (const HMODULE m : pluginsLoaded())
        if (pathOf(m).filename() == name) return m;
    return nullptr;
}
static bool itRuns(const wchar_t* name) {
    const void* const script = scriptIn(pluginNamed(name));
    return script && vinco::mayRun(script);
}
static bool ranBeforeReload(const std::string& name) {  // so the reload has started it a second time
    const std::lock_guard<std::mutex> hold(g_lock);
    const auto reload = std::find(g_events.begin(), g_events.end(), "hook: plugins: reload");
    return reload != g_events.end() && std::any_of(g_events.begin(), reload, [&](const std::string& e) { return e.rfind("hook: plugin: " + name + " runs", 0) == 0; });
}
static bool allRun() {  // on a busy machine a harmless plugin, too, may have needed longer than its time
    return until([] {
        vinco::reloadIfAsked();
        const std::lock_guard<std::mutex> hold(g_listLock);
        return std::all_of(g_scripts.begin(), g_scripts.end(), [](const Script& s) { return vinco::mayRun(reinterpret_cast<const void*>(s.main)); });
    });
}
// A thread of a plugin switches something while the others are still being started: that is newer than what its vincoStart has noted.
static void mindCases(const std::string& plugin) {
    clearPlugins();
    put(home() / "VINCO.asi", plugin), put(home() / "plugins" / "ask.asi", plugin), put(home() / "plugins" / "slow.asi", plugin);
    const auto pointerIsTheGames = [] { return !g_mouse && !g_place; };
    for (const bool refuses : {false, true}) {
        const EndOfThread end;
        const std::string how = refuses ? "it changes its mind, and one behind it says no: " : "it changes its mind while one behind it hangs: ";
        orders(refuses ? L";ask.asi:change-mind;slow.asi:take;slow.asi:wait;slow.asi:refuse;" : L";ask.asi:change-mind;slow.asi:hang;");
        forgetEvents();
        vinco::startPlugins();
        check(how + "what its thread said last counts", whenWas("testplugin ask.asi: changed its mind") > 0 && pointerIsTheGames() && std::string(vinco::doing()) == "changed its mind",
              "pointer " + std::to_string(g_mouse) + ", place " + std::to_string(g_place) + ", doing " + vinco::doing() + allEvents());
        orders(nullptr);
        SetEvent(end.event);
        allRun(), vinco::stopPlugins();
    }
    {   // the one that changes its mind is itself the slow one
        const EndOfThread end;
        orders(L";ask.asi:change-mind;ask.asi:hang-only;");
        forgetEvents();
        vinco::startPlugins();
        orders(nullptr);
        SetEvent(end.event);
        check("it changes its mind and comes back late: what its thread said last counts", allRun() && eventsWith("hook: plugin: ask.asi runs").size() == 1 && pointerIsTheGames(), allEvents);
        vinco::stopPlugins();
    }
    fs::remove(home() / "plugins" / "slow.asi");
    orders(L";ask.asi:change-mind;");
    vinco::startPlugins();  // nothing to wait for: the notes count first, the thread comes after them
    check("without a wait the notes count, and then the thread", until(pointerIsTheGames));
    vinco::stopPlugins();
    for (const bool possible : {true, false}) {
        vinco::g_possible = possible;
        orders(L";ask.asi:say-able;");
        forgetEvents();
        vinco::startPlugins();
        check(possible ? "in vincoStart the clock and a phase say that they can be switched" : "in vincoStart the clock and a phase say that they cannot be switched in this game",
              eventsWith(possible ? "testplugin ask.asi: clock 1, phase 1, no phase 0, drawn 1, clock runs 1" : "testplugin ask.asi: clock 0, phase 0, no phase 0, drawn 1, clock runs 0").size() == 1, allEvents);
        orders(nullptr);
        vinco::stopPlugins();
    }
    vinco::g_possible = true;
}
static void hangCases(const std::string& plugin) {
    clearPlugins();
    put(home() / "VINCO.asi", plugin), put(home() / "plugins" / "m_hangs.asi", plugin), put(home() / "plugins" / "n_next.asi", plugin);
    {
        const EndOfThread end;
        orders(L";m_hangs.asi:hang;");
        forgetEvents();
        g_resetWrong = false;
        const auto began = RealTime::now();
        const int count = vinco::startPlugins();
        const long long took = msSince(began);
        const HMODULE hangs = pluginNamed(L"m_hangs.asi"), menu = pluginNamed(L"VINCO.asi");
        check("a plugin hangs in its vincoStart: the start goes on without it", count == 2 && took < 60000 && whenWas("testplugin n_next.asi: started") > 0, std::to_string(took) + " ms" + allEvents());
        check("... the log names it before and after the wait", eventsWith("hook: plugin: m_hangs.asi is being started").size() == 1 && eventsWith("hook: plugin: m_hangs.asi has not come back").size() == 1, allEvents);
        if (!check("... it is still loaded, with a script of its own", hangs && menu && scriptIn(hangs) && scriptIn(menu))) return;
        check("... what it had taken is taken back", nothingTaken() && !g_resetWrong);
        check("... its script and its keys have to wait, those of the others do not", !vinco::mayRun(scriptIn(hangs)) && vinco::mayRun(scriptIn(menu)) &&
                                                                                          vinco::mayRun(reinterpret_cast<const void*>(onOwnKey)));
        check("... code that is gone meanwhile may not run either", !vinco::mayRun(nullptr));
        forgetEvents();
        const bool first = vinco::reloadIfAsked(), second = vinco::reloadIfAsked();
        check("... the player is told once, in the first tick", !first && !second && eventsWith("notice: ", "m_hangs").size() == 1 && eventsWith("notice: ").size() == 1, allEvents);

        forgetEvents();
        const bool again = reload();
        check("a reload while it hangs: the others are loaded again, it is not started a second time", again && whenWas("testplugin VINCO.asi: started") > 0 && whenWas("testplugin n_next.asi: started") > 0 &&
                                                                                                             eventsWith("hook: ", "still in the vincoStart").size() == 1 && pluginsLoaded().size() == 3 &&
                                                                                                             pluginNamed(L"m_hangs.asi") == hangs && !vinco::mayRun(scriptIn(hangs)), allEvents);
        check("... two stopped, two started", eventsWith("hook: plugins: 2 stopped, 2 started").size() == 1, allEvents);
        orders(nullptr);
        forgetEvents();
        SetEvent(end.event);
        check("it comes back: it runs like the others", until([&] { return vinco::reloadIfAsked(), vinco::mayRun(scriptIn(hangs)); }) && eventsWith("hook: plugin: m_hangs.asi has come back").size() == 1 &&
                                                            eventsWith("hook: plugin: m_hangs.asi runs").size() == 1 && scriptsOf(hangs) == 1 && keysOf(hangs) == 1, allEvents);
        check("... and stops like the others", allRun() && vinco::stopPlugins() == 3 && pluginsLoaded().empty() && g_scripts.empty() && copiesGone());
    }
    {
        const EndOfThread end;
        orders(L";m_hangs.asi:hang;m_hangs.asi:refuse;");
        vinco::startPlugins();
        const HMODULE hangs = pluginNamed(L"m_hangs.asi");
        const void* const script = scriptIn(hangs);
        vinco::clock::freeze(1);  // meanwhile the others have their turns
        forgetEvents();
        SetEvent(end.event);
        check("it comes back with no: nothing of it is left registered, and it was stopped", hangs && until([&] { return vinco::reloadIfAsked(), whenWas("testplugin m_hangs.asi: stopped") > 0; }) &&
                                                                                                 scriptsOf(hangs) == 0 && keysOf(hangs) == 0 && eventsWith("hook: ", "does not want to run").size() == 1, allEvents);
        check("... what the others have switched meanwhile stays, and so does its code: something may still lead there", g_clockFrozen && eventsWith("reset: ").empty() && pluginNamed(L"m_hangs.asi") == hangs &&
                                                                                                                              !vinco::mayRun(script), allEvents);
        orders(nullptr);
        const bool again = reload();
        check("... the next reload starts a new copy", again && pluginsLoaded().size() == 4 && g_scripts.size() == 3 && scriptsOf(hangs) == 0, allEvents);
        if (hangs) FreeLibrary(hangs);  // the hook leaves it in memory
        allRun(), vinco::stopPlugins();
        check("... and all is well after it", pluginsLoaded().empty() && g_scripts.empty());
    }
}

// It does not even come back from DllMain. Windows loads nothing else meanwhile, and whoever tries it waits, too.
static void hangLoadCases(const std::string& plugin) {
    clearPlugins();
    put(home() / "VINCO.asi", plugin), put(home() / "plugins" / "m_hangs.asi", plugin), put(home() / "plugins" / "n_next.asi", plugin);
    const auto started = [](const char* name) { return eventsWith(std::string("testplugin ") + name + ": started").size(); };
    const auto ms = [](const auto& what) {
        const auto began = RealTime::now();
        what();
        return msSince(began);
    };
    // With Insert it matters how fast its vincoStart is once it is loaded. Mostly the reload comes while it is still in there: then it is not started a
    // second time. Is it back already, it is loaded again like all the others.
    struct Way { const char* name; bool reloads, atOnce; };
    for (const auto& [name, reloads, atOnce] : {Way{"a plugin hangs while it is loaded: ", false, false}, Way{"a plugin hangs while it is loaded, then Insert: ", true, false},
                                                Way{"a plugin hangs while it is loaded, then Insert, and its start takes no time: ", true, true}}) {
        const std::string how = name;
        const EndOfThread end;
        orders(L";m_hangs.asi:hang-load;");
        forgetEvents();
        int count = 0;
        const long long took = ms([&] { count = vinco::startPlugins(); });
        check(how + "the start is over all the same, with the menu", count == 1 && took < 60000 && started("VINCO.asi") == 1 && scriptsOf(pluginNamed(L"VINCO.asi")) == 1, std::to_string(took) + " ms" + allEvents());
        check(how + "... the one behind it waits, and the log says for what", started("n_next.asi") == 0 && eventsWith("hook: plugin: Windows has not finished loading m_hangs.asi").size() == 1, allEvents);
        const void* const menu = scriptIn(pluginNamed(L"VINCO.asi"));
        bool may = false, came = false;
        const long long asked = ms([&] { may = vinco::mayRun(menu), came = vinco::reloadIfAsked() || vinco::reloadIfAsked(); });
        check(how + "... the menu has its turns, and the player is told once", may && !came && asked < kNoWait && eventsWith("notice: ", "m_hangs").size() == 1, std::to_string(asked) + " ms" + allEvents());
        if (reloads) {
            const long long waited = ms([&] { came = reload() || vinco::reloadIfAsked(); });
            check(how + "it comes later, for the game would wait with it", !came && waited < kNoWait && eventsWith("hook: plugins: the reload waits").size() == 1 && eventsWith("notice: ").size() == 2 && scriptIn(pluginNamed(L"VINCO.asi")) == menu,
                  std::to_string(waited) + " ms" + allEvents());
        }
        orders(reloads && !atOnce ? L";m_hangs.asi:wait;" : nullptr);
        if (atOnce) g_headStart = [] { return false; };
        SetEvent(end.event);
        check(how + "... until it is loaded: then all of them run", until([&] { return vinco::reloadIfAsked(), eventsWith("hook: plugin: n_next.asi runs").size() == 1 && itRuns(L"m_hangs.asi"); }) &&
                                                                          pluginsLoaded().size() == 3 && g_scripts.size() == 3 && !vinco::reloadIfAsked(), allEvents);
        g_headStart = nullptr;
        const bool twice = reloads && ranBeforeReload("m_hangs.asi");
        check(how + "... each of them once, all that ran before only with Insert", (twice || !atOnce) && started("m_hangs.asi") == (twice ? 2 : 1) && started("n_next.asi") == 1 && started("VINCO.asi") == (reloads ? 2 : 1) &&
                                                                                  eventsWith("hook: plugins: reload").size() == (reloads ? 1 : 0), allEvents);
        check(how + "... all scripts have their turns, and all of them stop", vinco::mayRun(scriptIn(pluginNamed(L"m_hangs.asi"))) && vinco::stopPlugins() == 3 && pluginsLoaded().empty() && g_scripts.empty() && copiesGone());
    }
    {
        const EndOfThread end;
        orders(L";m_hangs.asi:hang-load;m_hangs.asi:refuse;");
        forgetEvents();
        vinco::startPlugins();
        SetEvent(end.event);
        check("a plugin hangs while it is loaded and then says no: the one behind it starts, nothing of the other is left registered",
              until([&] { return vinco::reloadIfAsked(), eventsWith("hook: plugin: n_next.asi runs").size() == 1 && eventsWith("hook: ", "does not want to run").size() == 1; }) && g_scripts.size() == 2 &&
                  whenWas("testplugin m_hangs.asi: stopped") > 0);
        const HMODULE stays = pluginNamed(L"m_hangs.asi");
        orders(nullptr);
        vinco::stopPlugins();
        if (stays) FreeLibrary(stays);  // the hook leaves it in memory
        check("... and all is well after it", pluginsLoaded().empty() && g_scripts.empty());
    }
}

// Only slow, at a reload: the game does not stand still for it. (ms for the start of the three small plugins of the others: far below the three
// seconds that this one takes longer.)
static void slowCases(const std::string& plugin) {
    clearPlugins();
    put(home() / "VINCO.asi", plugin), put(home() / "plugins" / "m_slow.asi", plugin), put(home() / "plugins" / "n_next.asi", plugin);
    const auto askedIn = [](bool& came) {
        const auto began = RealTime::now();
        came = vinco::reloadIfAsked();
        return static_cast<int>(msSince(began));
    };
    for (const wchar_t* order : {L";m_slow.asi:hang-load;m_slow.asi:take;", L";m_slow.asi:hang;"}) {
        const bool isLoading = std::wcsstr(order, L"hang-load") != nullptr;
        const std::string how = isLoading ? "a plugin is slow to load, at a reload: " : "a vincoStart is slow, at a reload: ";
        const EndOfThread end;
        orders(nullptr);
        if (!check(how + "(three run)", vinco::startPlugins() == 3, allEvents())) return;
        orders(order);
        forgetEvents();
        vinco::askReload();
        bool came = false;
        const int took = askedIn(came);
        const std::vector<std::string> notices = eventsWith("notice: ");
        check(how + "the game does not wait for it", came && took < kNoWait && scriptsOf(pluginNamed(L"VINCO.asi")) == 1, std::to_string(took) + " ms" + allEvents());
        check(how + "... one notice: three stopped, one started, two on their way", notices.size() == 1 && std::regex_search(notices[0], std::regex("3.*1.*2")), allEvents());
        check(how + "... that it takes long is said after three seconds, once", eventsWith("hook: ", " after 3 s").empty() && until([&] { return vinco::reloadIfAsked(), eventsWith("hook: ", " after 3 s").size() == 1; }) &&
                                                                                    !vinco::reloadIfAsked() && eventsWith("notice: ", "m_slow").size() == 1 && eventsWith("notice: ").size() == 2, allEvents());
        const auto nextRuns = [] { return vinco::reloadIfAsked(), eventsWith("hook: plugin: n_next.asi runs").size() == 1; };
        if (isLoading) check(how + "... the one behind it waits, Windows loads one at a time", !nextRuns(), allEvents());
        else check(how + "... then the one behind it has its turn", until(nextRuns), allEvents());
        SetEvent(end.event);
        check(how + "... when it is ready, all of them run", until([&] { return vinco::reloadIfAsked(), eventsWith("hook: plugin: m_slow.asi runs").size() == 1 && eventsWith("hook: plugin: n_next.asi runs").size() == 1; }) &&
                                                                 pluginsLoaded().size() == 3 && g_scripts.size() == 3 && vinco::mayRun(scriptIn(pluginNamed(L"m_slow.asi"))), allEvents());
        check(how + "... with everything that it has taken in its start", g_textFilter && g_block && g_mouse && g_clockFrozen, allEvents());
        orders(nullptr);
        check(how + "... and all of them stop", vinco::stopPlugins() == 3 && pluginsLoaded().empty() && g_scripts.empty() && nothingTaken() && copiesGone());
    }
}

// Those that had to wait behind one that hangs while it is loaded: they start in the middle of the game. The game does not wait for them, and whatever
// comes of it, the others keep what they have switched.
static void behindCases(const std::string& plugin) {
    clearPlugins();
    for (const char* name : {"VINCO.asi", "plugins/m_slow.asi", "plugins/n_next.asi", "plugins/o_last.asi"}) put(home() / name, plugin);
    long long longest = 0;  // without the head starts: those are this program's own
    const auto tick = [&] {
        const auto began = RealTime::now();
        g_headStarts = 0;
        const bool reloaded = vinco::reloadIfAsked();
        longest = std::max(longest, msSince(began) - g_headStarts);
        return reloaded;
    };
    // The start of the game, some turns of the menu, and m_slow has been loaded: what n_next does is in `how`. Its turn may come in the same tick, so the
    // event lets only m_slow go, and what is loaded is noted from the start on.
    const auto begin = [&](const EndOfThread& end, const std::wstring& how, bool menuSwitches, bool atOnce = false) {
        orders((L";m_slow.asi:hang-load;" + how + (menuSwitches ? L"VINCO.asi:leave;" : L"")).c_str());
        g_direct = g_picture = false;
        forgetEvents();
        {
            const std::lock_guard<std::mutex> hold(g_lock);
            g_loads.clear();
        }
        vinco::startPlugins();
        runScripts(), tick();
        const bool waits = !pluginNamed(L"n_next.asi") && g_scripts.size() == 1 && eventsWith("hook: plugin: n_next.asi waits until m_slow.asi").size() == 1;
        longest = 0;
        if (atOnce) g_headStart = [] { return askedToLoad("n_next.asi"); };
        SetEvent(end.event);
        const bool loaded = until([&] { return tick(), eventsWith("hook: plugin: m_slow.asi is loaded now").size() == 1; });
        if (loaded && waits) return true;
        return check("(the other two wait until the slow one is loaded)", false, allEvents);
    };
    const auto switched = [] { return std::string(g_textFilter ? "filter " : "") + (g_mouse ? "mouse " : "") + (g_place ? "place " : "") + (g_clockFrozen ? "clock " : "") + (g_phase ? "phase " : "") + vinco::doing(); };
    const std::string all = "filter mouse place clock phase testplugin";

    const std::pair<const wchar_t*, bool> cases[] = {{L"refuse", true}, {L"refuse", false}, {L"fault", true}, {L"nothing", true}, {L"nothing", false}};
    for (const auto& [how, menuSwitches] : cases) {
        const bool runs = !wcscmp(how, L"nothing");
        const std::string what = "behind a slow plugin one starts with " + fs::path(how).u8string() + (menuSwitches ? ", the menu has switched all: " : ", nobody has switched anything: ");
        const EndOfThread end(EndOfThread::kOne);
        const TimeStands stands;  // so that none of them needs longer than the hook has patience
        if (!begin(end, std::wstring(L"n_next.asi:take;n_next.asi:give-back;n_next.asi:") + how + L";", menuSwitches)) return;
        const HMODULE menu = pluginNamed(L"VINCO.asi");
        check(what + "(it does so)", switched() == (menuSwitches ? all : "") && (!menuSwitches || moduleOf(g_filter) == menu), switched());
        const bool over = until([&] { return tick(), eventsWith("hook: plugin: o_last.asi runs").size() == 1; });
        const HMODULE next = pluginNamed(L"n_next.asi");
        check(what + "it has its start, and the one behind it, too", over && eventsWith("hook: plugin: n_next.asi ", runs ? "runs" : how == std::wstring(L"refuse") ? "does not want to run" : "was not started").size() == 1 &&
                                                                         eventsWith("hook: plugin: m_slow.asi runs").size() == 1, allEvents);
        check(what + "one after the other", inOrder({"testplugin m_slow.asi: started", runs ? "testplugin n_next.asi: started" : "testplugin n_next.asi: stopped", "testplugin o_last.asi: started"}), allEvents);
        if (menuSwitches)
            check(what + "all of it stays the menu's", switched() == all && moduleOf(g_filter) == menu && g_block && g_mirror && g_task && g_watch && g_direct && g_picture && eventsWith("reset: ").empty(), switched() + allEvents());
        else
            check(what + (runs ? "what the plugin has switched counts" : "it has changed nothing"), switched() == (runs ? all : "") && (!runs || moduleOf(g_filter) == next) && eventsWith("reset: ").empty(), switched() + allEvents());
        check(what + "its script and its keys", next && scriptsOf(next) == (runs ? 1 : 0) && keysOf(next) == (runs ? 1 : 0) && (!runs || vinco::mayRun(scriptIn(next))) && g_scripts.size() == (runs ? 4u : 3u));
        check(what + "the game never waits for it", longest < kNoWait, std::to_string(longest) + " ms");
        check(what + "nobody has to be told about it", eventsWith("notice: ").size() == 1 && eventsWith("notice: ", "m_slow").size() == 1 && eventsWith("hook: ", "n_next.asi is loaded now").empty(), allEvents);
        orders(nullptr);
        vinco::stopPlugins();
        if (!runs && next) FreeLibrary(next);  // the hook leaves it in memory
        check(what + "all is well after it", pluginsLoaded().empty() && g_scripts.empty() && switched().empty());
    }

    // atOnce: a thread gets so much time that the hook sees its end, or n_next being loaded, in the tick that made it. See also hangLoadCases.
    struct Way { const char* name; bool isLoading, atOnce; };
    for (const auto& [name, isLoading, atOnce] : {Way{"behind a slow plugin one hangs in its vincoStart: ", false, false}, Way{"behind a slow plugin one hangs, too, while it is loaded: ", true, false},
                                                  Way{"behind a slow plugin one hangs, too, while it is loaded, and what has been loaded starts in no time: ", true, true}}) {
        const std::string what = name;
        const EndOfThread end(EndOfThread::kOne);
        const TimeStands stands;
        if (!begin(end, isLoading ? L"n_next.asi:hang-load;" : L"n_next.asi:hang;", true, atOnce)) return void(g_headStart = nullptr);
        const auto isIn = [&, loading = isLoading] { return loading ? askedToLoad("n_next.asi") : keysOf(pluginNamed(L"n_next.asi")) == 1; };
        check(what + "(it does)", until([&] { return tick(), isIn(); }), allEvents);
        const size_t noticesThen = eventsWith("notice: ").size();
        bool reloaded = false;
        if (isLoading) vinco::askReload(), reloaded = tick();
        for (int i = 0; i < 20; ++i) reloaded |= tick(), Sleep(10);
        check(what + "it may need no more than a moment, so nobody is told yet, and the next one waits for its turn",
              !reloaded && eventsWith("notice: ").size() == noticesThen && !pluginNamed(L"o_last.asi") && eventsWith("hook: plugins: ").empty(), allEvents);
        stands.goesOn();
        if (isLoading) {
            check(what + "Insert has to wait after all, and the player is told both, once", until([&] { return tick(), eventsWith("hook: plugins: the reload waits").size() == 1; }) && (tick(), tick(), true) &&
                                                                                                 eventsWith("notice: ").size() == noticesThen + 2 && eventsWith("hook: plugin: Windows has not finished loading n_next.asi").size() == 1, allEvents);
        } else {
            check(what + "then the next one starts, and the player is told, once", until([&] { return tick(), eventsWith("hook: plugin: o_last.asi runs").size() == 1; }) && eventsWith("notice: ").size() == noticesThen + 1 &&
                                                                                       eventsWith("notice: ", "n_next").size() == 1 && eventsWith("hook: plugin: n_next.asi has not come back").size() == 1, allEvents);
            check(what + "its script and its keys wait", !vinco::mayRun(scriptIn(pluginNamed(L"n_next.asi"))));
        }
        check(what + "the menu's things are as they were", switched() == all && moduleOf(g_filter) == pluginNamed(L"VINCO.asi") && eventsWith("reset: ").empty());
        check(what + "the game never waits for it", longest < kNoWait, std::to_string(longest) + " ms");
        orders(isLoading && !atOnce ? L";n_next.asi:wait;" : nullptr);
        if (atOnce) g_headStart = [] { return false; };
        SetEvent(end.event);
        check(what + "it is ready: all run", until([&] { return tick(), eventsWith("hook: plugin: o_last.asi runs").size() == 1 && itRuns(L"n_next.asi"); }) && g_scripts.size() == 4, allEvents);
        g_headStart = nullptr;
        const bool twice = isLoading && ranBeforeReload("n_next.asi");
        check(what + "it was started once, and again only when Insert found it running", (twice || !atOnce) && eventsWith("hook: plugin: n_next.asi runs").size() == (twice ? 2 : 1) &&
                                                                                            eventsWith("hook: plugins: reload").size() == (isLoading ? 1 : 0), allEvents);
        check(what + "all of them stop", vinco::stopPlugins() == 4 && pluginsLoaded().empty() && g_scripts.empty() && copiesGone());
    }
}

static int run(const fs::path& pluginFile) {
    vtest::TempFolder own("plugintest");
    g_home = (own.path() / L"mods \u00F6\u0142" / "VINCO").wstring();  // a name no single code page has
    g_logs = g_home + L"\\logs";
    fs::create_directories(g_logs);
    const fs::path temp = own.path() / "temp";
    fs::create_directories(temp);
    const fs::path local = own.path() / "local";
    fs::create_directories(local);
    g_copies = local / "VINCO", g_before = temp / "VINCO";
    SetEnvironmentVariableW(L"LOCALAPPDATA", local.c_str());
    SetEnvironmentVariableW(L"TMP", temp.c_str()), SetEnvironmentVariableW(L"TEMP", temp.c_str());
    const std::string plugin = bytesOf(pluginFile);

    watchLoads();
    if (!check("time and threads of the hook go through this program", ownTime())) return vtest::finish("plugintest");
    tableCases();
    oneCases(plugin);
    if (only()) takenBackCases(), threadCases();
    manyCases(plugin);
    withoutCases(plugin);
    fs::remove(g_copies);  // the last case has put a file there
    lastActCases(plugin);
    badStartCases(plugin);
    mindCases(plugin);
    hangCases(plugin);
    hangLoadCases(plugin);
    slowCases(plugin);
    behindCases(plugin);
    listCases();
    crashCases();
    return vtest::finish("plugintest");
}

#endif

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
#ifndef PLUGIN_ALONE
    g_mainThread = GetCurrentThreadId();
    if (argc == 3 && !wcscmp(argv[1], L"--crash")) {
        g_home = argv[2], g_logs = g_home + L"\\logs";
        return crashNow();
    }
#endif
    std::error_code e;
    if (argc != 2 || !fs::is_regular_file(argv[1], e)) return std::puts("plugintest <the small plugin>"), 2;
    orders(nullptr);
    g_mainFiber = ConvertThreadToFiber(nullptr);
    return run(fs::absolute(argv[1]));
}
