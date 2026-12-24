// The small plugin that tests/plugintest.cpp starts, stops and exchanges: one script, one key handler and a line in the file
// <folder>\<its file name>.stopped each time it is stopped. All it says begins with "testplugin <its file name>: ".
// It misbehaves when the environment tells it to:  VINCO_TESTPLUGIN=;<file name>:<word>;<file name>:<word>;
//   refuse       answers 0, with script, key handler and text filter already registered
//   fault        writes to nowhere in vincoStart, also after registering;  throw: a C++ exception in the same place
//   fault-stop   writes to nowhere in vincoStop, after its line in the file
//   thread       a thread of its own keeps the file loaded after vincoStop, until the event Local\VINCO-testplugin-<process id> is set
//   leave        its script takes everything a plugin can take, and nothing is given back
//   take         the same already in vincoStart; with refuse or fault behind it
//   hang         vincoStart has registered everything and then waits for the event above, two minutes at most; with refuse behind it
//   hang-load    waits for that event already in DllMain, that is while Windows loads it
//   give-back    its vincoStop switches back everything that stays until somebody does
//   change-mind  vincoStart switches the pointer on, the place of the notices and what it is doing; a thread of its own does it otherwise 100 ms later
//   wait         vincoStart takes half a second;  hang-only: as hang, but nothing is taken
//   say-able     vincoStart says what freezeClock and hidePhase answer
//   last-act     a thread of its own registers one more script and key handler while vincoStop waits for its end
#include <windows.h>

#include <string>

#include "vinco/hook.h"

static const VincoHook* g_hook = nullptr;
static volatile int* volatile g_nowhere = nullptr;
// Old names on purpose. Only texts, as our menu has them in its change log: a hook must go by the import and export tables. plugintest makes "vincoStart" of the second.
static const char* volatile g_texts[] = {"New ViceHook.dll: update both files.", "NoExport!!"};

static std::wstring ownPath() {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&g_hook), &self);
    std::wstring path(32768, 0);
    path.resize(GetModuleFileNameW(self, path.data(), static_cast<DWORD>(path.size())));
    return path;
}
static std::wstring ownName() {
    const std::wstring path = ownPath();
    return path.substr(path.find_last_of(L'\\') + 1);
}
static std::string utf8(const std::wstring& text) {
    std::string out(text.size() * 3, 0);
    out.resize(WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr));
    return out;
}
static bool told(const wchar_t* word) {
    wchar_t orders[2048] = {};
    const DWORD length = GetEnvironmentVariableW(L"VINCO_TESTPLUGIN", orders, 2048);
    return length > 0 && length < 2048 && std::wstring(orders).find(L";" + ownName() + L":" + word + L";") != std::wstring::npos;
}
static void say(const std::string& text) { g_hook->log(("testplugin " + utf8(ownName()) + ": " + text).c_str()); }

static void onKey(unsigned long key, unsigned short, unsigned char, int, int, int, int isUp) {
    if (!isUp) say("key " + std::to_string(key));
}
static const char* filter(const char* text) { return text; }
static void takeEverything() {
    static const float shape[12] = {};
    const VincoRef thing = {1, 2};
    uint32_t counts[16] = {};
    char text[256] = {};
    g_hook->textFilter(filter);
    g_hook->directBegin();
    g_hook->textureBitmap();
    g_hook->blockInputFor(VINCO_BLOCK_KEYBOARD, 2000);
    g_hook->mouseMode(1);
    g_hook->notifyPlace(3);
    g_hook->freezeClock(1);
    g_hook->hidePhase(1, 1);
    g_hook->mirrorGlass(&thing, shape, counts);
    g_hook->startObject(1, shape);
    g_hook->watchCount(10, text, sizeof text);
    g_hook->setDoing("testplugin");
}
static void script() {
    if (told(L"leave")) takeEverything();
    for (int turn = 1;; ++turn) {
        if (turn <= 2) say("turn " + std::to_string(turn));
        g_hook->wait(0);
    }
}

static void waitForEvent() {
    const HANDLE end = CreateEventW(nullptr, TRUE, FALSE, (L"Local\\VINCO-testplugin-" + std::to_wstring(GetCurrentProcessId())).c_str());
    WaitForSingleObject(end, 120000);  // much longer than any test needs to set it, also on a busy computer
    CloseHandle(end);
}
static DWORD WINAPI staysBehind(void* self) {
    waitForEvent();
    FreeLibraryAndExitThread(static_cast<HMODULE>(self), 0);
}
static void leaveThread() {
    HMODULE self = nullptr;  // counted: without this the thread's code would be gone with vincoStop's return
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&g_hook), &self)) return;
    if (const HANDLE thread = CreateThread(nullptr, 0, staysBehind, self, 0, nullptr)) CloseHandle(thread);
    else FreeLibrary(self);
}
static HANDLE g_worker = nullptr, g_workerEnds = nullptr;
static void lateScript() {
    for (;;) g_hook->wait(0);
}
static void onLateKey(unsigned long key, unsigned short, unsigned char, int, int, int, int) { say("late key " + std::to_string(key)); }
static DWORD WINAPI lastAct(void*) {
    WaitForSingleObject(g_workerEnds, INFINITE);
    g_hook->addScript(lateScript);
    g_hook->addKeys(onLateKey);
    return 0;
}
static void switchPointer(int on, int place, const char* doing) { g_hook->mouseMode(on), g_hook->notifyPlace(place), g_hook->setDoing(doing); }
static DWORD WINAPI changesMind(void*) {
    Sleep(100);
    switchPointer(0, 0, "changed its mind");
    say("changed its mind");
    return 0;
}
static void throwNumber() { throw 7; }
static void (*volatile g_throws)() = throwNumber;  // called this way the compiler does not remark that an extern "C" function throws

BOOL APIENTRY DllMain(HMODULE, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH && told(L"hang-load")) waitForEvent();
    return TRUE;
}

extern "C" __declspec(dllexport) int vincoStart(const VincoHook* hook) {
    if (hook->oldest > VINCO_VERSION) {  // log and notify stay in every version
        hook->log("testplugin: this hook is too new for me");
        hook->notify("testplugin: this hook is too new for me");
        return 0;
    }
    g_hook = hook;
    for (const char* volatile& text : g_texts) static_cast<void>(text);  // read, so that the linker keeps them
    hook->addScript(script);
    hook->addKeys(onKey);
    if (told(L"thread")) leaveThread();
    if (told(L"last-act")) g_workerEnds = CreateEventW(nullptr, TRUE, FALSE, nullptr), g_worker = CreateThread(nullptr, 0, lastAct, nullptr, 0, nullptr);
    if (told(L"change-mind")) {
        switchPointer(1, 3, "at the start");
        g_workerEnds = CreateEventW(nullptr, TRUE, FALSE, nullptr), g_worker = CreateThread(nullptr, 0, changesMind, nullptr, 0, nullptr);
    }
    if (told(L"say-able")) {
        const int clock = hook->freezeClock(1), phase = hook->hidePhase(1, 1), none = hook->hidePhase(64, 1), shown = hook->hidePhase(1, 0), runs = hook->freezeClock(0);
        say("clock " + std::to_string(clock) + ", phase " + std::to_string(phase) + ", no phase " + std::to_string(none) + ", drawn " + std::to_string(shown) + ", clock runs " + std::to_string(runs));
    }
    if (told(L"take") || told(L"hang")) takeEverything();
    if (told(L"wait")) Sleep(500);
    if (told(L"hang") || told(L"hang-only")) waitForEvent();
    if (told(L"refuse") || told(L"fault")) hook->textFilter(filter);
    if (told(L"fault")) *g_nowhere = 1;
    if (told(L"throw")) g_throws();
    if (told(L"refuse")) {
        say("refuses");
        return 0;
    }
    say(VINCO_HAS(hook, watchNext) ? "started" : "started without watchNext");
    return 1;
}

extern "C" __declspec(dllexport) void vincoStop(void) {
    if (!g_hook) return;
    const HANDLE file = CreateFileW((std::wstring(g_hook->folder) + L"\\" + ownName() + L".stopped").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr,
                                    OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        const std::string line = utf8(ownPath()) + "\n";
        DWORD written = 0;
        WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
        CloseHandle(file);
    }
    if (g_worker) {
        SetEvent(g_workerEnds), WaitForSingleObject(g_worker, INFINITE);
        CloseHandle(g_worker), CloseHandle(g_workerEnds), g_worker = g_workerEnds = nullptr;
    }
    if (told(L"give-back")) {
        g_hook->textFilter(nullptr), g_hook->mouseMode(0), g_hook->notifyPlace(0), g_hook->freezeClock(0), g_hook->hidePhase(1, 0), g_hook->setDoing(nullptr);
    }
    say("stopped");
    if (told(L"fault-stop")) *g_nowhere = 1;
}
