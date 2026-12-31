// The beginning of VINCOHook.dll: what happens while Windows loads it (next to nothing), and the start on a thread of our own.
// Nothing here ends anything: the DLL stays until the game is gone, because threads of the game may be inside its detours at any moment.
#include <windows.h>
#include <vinco_version.h>

#include <string>
#include <vector>

#include "clock.h"
#include "crash.h"
#include "detour.h"
#include "guard_start.h"
#include "image.h"
#include "inner.h"
#include "layers_known.h"
#include "log.h"
#include "build_number.h"
#include "natives.h"
#include "takeover.h"
#include "ticks.h"

namespace vinco {
namespace {

HMODULE g_module = nullptr;
SYSTEMTIME g_loaded;       // its files of this run have this time in their names
uint64_t g_loadedAt = 0;
bool g_sawHook = false, g_sawMenu = false;  // old names in memory before us. Only for the log: decided is it when the game is there
std::wstring g_home, g_logs;

std::wstring ownFolder() {
    std::wstring path(512, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(g_module, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size() || path.size() > 32768) {
            path.resize(length);
            return path.substr(0, path.find_last_of(L'\\'));
        }
        path.resize(path.size() * 2);
    }
}

// First of all in every log: many faults come before the menu is there to say it. Names only, no path.
void sayLayer() {
    const vhlayers::Found& f = vhlayers::found();
    const std::wstring real = vhlayers::realProgram(), shown = [] {
        wchar_t path[MAX_PATH] = L"";
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        const wchar_t* const slash = wcsrchr(path, L'\\');
        return std::wstring(slash ? slash + 1 : path);
    }();
    say("layer: %s (%s), known by %s%s%s; our window %s, start screen %s", f.known ? f.known->name : "one we do not know", utf8Of(real).c_str(), f.by,
        f.nameSaysOther ? ", its name belongs to another one" : "", _wcsicmp(real.c_str(), shown.c_str()) ? ", and it shows its mods another name" : "",
        vhlayers::windowWaits(f.known) ? "waits for the game" : "at once", vhlayers::startAway(f.known) ? "off" : "on");
}

void sayWhere(const std::wstring& folder) {
    say("VINCOHook %s, build %08lX", VINCO_RELEASE_TEXT, vhbuild::number());
    say("folder: %s", utf8Of(folder).c_str());
    OSVERSIONINFOW windows = {sizeof windows};
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const auto version = ntdll ? reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(GetProcAddress(ntdll, "RtlGetVersion")) : nullptr;
    if (version && version(&windows) == 0)
        say("Windows %lu.%lu.%lu%s", windows.dwMajorVersion, windows.dwMinorVersion, windows.dwBuildNumber, overlay::underWine() ? ", which is Wine" : "");
    say("when the hook was loaded, an older hook %s in memory and its menu %s", g_sawHook ? "was" : "was not", g_sawMenu ? "was" : "was not");
}

bool onlyOne() {  // two mods folders, or a layer that loads twice: the first one works
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, (L"Local\\VINCOHook-" + std::to_wstring(GetCurrentProcessId())).c_str());
    return !mutex || GetLastError() != ERROR_ALREADY_EXISTS;  // the handle stays open as long as the game runs
}

void begin() {
    HMODULE pinned = nullptr;  // before anything else: from here on nobody can take this code away
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&g_module), &pinned);
    // Then these, because the layer may be about to load them.
    const std::wstring folder = ownFolder();
    const std::vector<std::string> switchedOff = switchOffOldFiles(folder);

    g_home = folder + L"\\VINCO", g_logs = g_home + L"\\logs";
    CreateDirectoryW(g_home.c_str(), nullptr);
    CreateDirectoryW(g_logs.c_str(), nullptr);
    openLog(&g_loaded);
    sayWhere(folder);
    sayLayer();
    for (const std::string& line : switchedOff) say("%s", line.c_str());

    if (!onlyOne()) return say("another VINCOHook.dll is at work in this game already: this one does nothing");
    if (!tookOver(g_home))  // before any plugin reads its settings
        for (const std::string& line : takeOver(folder, g_home, hasOldFiles(folder)).lines) say("%s", line.c_str());

    // By the time the game is there the layer has loaded all its mods. Up to here nothing of the game was touched.
    if (!findGame()) return;
    std::wstring other;
    if (const OtherHook which = otherHook(&other); which != OtherHook::kNone) {
        if (which == OtherHook::kOldOurs)  // it may lie in another mods folder
            for (const std::string& line : switchOffOldFiles(other.substr(0, other.find_last_of(L'\\')))) say("%s", line.c_str());
        return tellOtherHook(which, other);
    }

    if (!startNatives()) return;
    // Every part prepares its detours and wishes them on; all of them are switched on together, with one stop of the game's threads.
    if (!prepareTicks()) {
        if (const vhlayers::Known* const layer = vhlayers::found().known; tickTaken()) tellTickTaken(layer ? layer->name : "", layer ? layer->freesTick : "");
        return;
    }
    clock::prepare();
    prepareHeldWays();
    input::start();
    hookTable();       // complete before the first plugin starts: the menu draws from a thread of its own long before the first tick
    overlay::start();  // behind the input side, whose original functions it uses
    if (const int failed = detours().commit()) say("start: %d detours could not be switched on", failed);
    if (!ticksOn()) return say("tick: its detour is not on. The hook stays off");
    keepCrashFilter();
    const int plugins = startPlugins();
    openTicks();
    say("detours: %s", detourSummary(detours().list()).c_str());
    say("ready %.2f s after it was loaded; plugins: %d; Insert loads them again", static_cast<double>(GetTickCount64() - g_loadedAt) / 1000.0, plugins);
}

DWORD WINAPI startThread(void*) {
    Fault fault;
    __try {
        begin();
        return 0;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    char text[512];
    PlainText line(text, sizeof text);
    tellFault(fault, line);
    say("start: a fault, the hook stops here: %s", text);
    return 0;
}

}  // namespace

const std::wstring& homeFolder() { return g_home; }
const std::wstring& logFolder() { return g_logs; }

// Windows holds its loader's lock here: a look, a thread, nothing else. Not even files are renamed; that thread does it.
BOOL attach(HMODULE module) {
    g_module = module;
    GetLocalTime(&g_loaded);
    g_loadedAt = GetTickCount64();
    g_sawHook = GetModuleHandleW(L"ViceHook.dll") != nullptr;  // old names on purpose
    g_sawMenu = GetModuleHandleW(L"ViceMenu.asi") != nullptr;
    if (const HANDLE thread = CreateThread(nullptr, 0, startThread, nullptr, 0, nullptr)) CloseHandle(thread);
    return TRUE;
}

}  // namespace vinco

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) { return reason == DLL_PROCESS_ATTACH ? vinco::attach(module) : TRUE; }
