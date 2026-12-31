// hook/log.cpp and hook/crash.cpp: the lines of the log, and the crash report. For each kind of crash this program starts itself once more
// and lets the other one die, with and without a stand-in for the layer that puts its own filter in the place of ours.
#include "../hook/crash.h"

#include <windows.h>
#include <malloc.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "../hook/image.h"
#include "../hook/inner.h"
#include "../hook/log.h"
#include "support/check.h"
#include "support/imports.h"
#include "support/run_program.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using namespace vinco;

// ---- what both parts need of the hook -----------------------------------------------------------------------------------------------
static std::wstring g_home, g_logs;
static uint64_t g_running = 0;
static DWORD g_tick = 0;
static bool g_tickFaults = false;
static std::string g_detourList = "tick\ton\tgame+0x1\nXInputGetState\toff\t-\ninput\ton\tuser32.dll+0x2\n";
static VincoHook g_table = {};
namespace vinco {
const std::wstring& homeFolder() { return g_home; }
const std::wstring& logFolder() { return g_logs; }
uint64_t runningNative() { return g_running; }
DWORD tickThread() {
    if (g_tickFaults) *reinterpret_cast<volatile int*>(8) = 1;
    return g_tick;
}
const NativeLine* nativeLine(uint64_t id) {
    static constexpr NativeLine kLine{0x562E51A9867EED7Dull, "SET_VEHICLE_FIXED", "e", "", ""};
    return id == kLine.id ? &kLine : nullptr;
}
const VincoHook* hookTable() { return &g_table; }
Detours& detours() {
    struct Pretended : Detours {
        bool prepare(const Place&) override { return false; }
        void wish(void*, bool) override {}
        int commit() override { return 0; }
        void forget(void*) override {}
        bool isOn(void*) override { return false; }
        std::string list() override { return g_detourList; }
    };
    static Pretended d;
    return d;
}
}  // namespace vinco

static std::string number(long long v) { return std::to_string(v); }
static std::string fileText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
static std::vector<fs::path> filesLike(const std::wstring& start) {
    std::vector<fs::path> found;
    std::error_code e;
    for (const auto& f : fs::directory_iterator(g_logs, e))
        if (f.path().filename().wstring().rfind(start, 0) == 0) found.push_back(f.path());
    return found;
}
static void useFolder(const fs::path& root) { g_home = (root / L"VINCO").wstring(), g_logs = g_home + L"\\logs"; }

// ---- the process that dies --------------------------------------------------------------------------------------------------------------
static LPTOP_LEVEL_EXCEPTION_FILTER g_kept = nullptr;
static std::atomic<int> g_queries{0};
static void layerReport() {  // the layer writes its own report, whatever else happens. Here: how often VirtualQuery was asked
    const HANDLE file = CreateFileW((g_logs + L"\\layer.txt").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    const std::string asked = std::to_string(g_queries.load());
    DWORD done = 0;
    WriteFile(file, asked.data(), static_cast<DWORD>(asked.size()), &done, nullptr);
    CloseHandle(file);
}
static LONG WINAPI layerFilter(EXCEPTION_POINTERS*) { return layerReport(), EXCEPTION_EXECUTE_HANDLER; }  // keeps nobody
static LONG WINAPI politeFilter(EXCEPTION_POINTERS* e) {  // keeps the one before and calls it
    layerReport();
    return g_kept ? g_kept(e) : EXCEPTION_CONTINUE_SEARCH;
}
static LONG WINAPI endFilter(EXCEPTION_POINTERS* e) { return TerminateProcess(GetCurrentProcess(), e->ExceptionRecord->ExceptionCode), EXCEPTION_EXECUTE_HANDLER; }
static LONG WINAPI reportAndEnd(EXCEPTION_POINTERS* e) { return layerReport(), endFilter(e); }
static LONG WINAPI beforeAll(EXCEPTION_POINTERS*) { return EXCEPTION_EXECUTE_HANDLER; }

#pragma warning(push)
#pragma warning(disable : 4717)  // without end, on purpose
__declspec(noinline) static int deeper(int n) {
    volatile char room[3000];
    room[n % 3000] = static_cast<char>(n);
    return deeper(n + 1) + room[n * 7 % 3000];
}
#pragma warning(pop)
__declspec(noinline) static void writeToNothing() { *reinterpret_cast<volatile int*>(0x10) = 1; }
__declspec(noinline) static void repair() { writeToNothing(), g_tick += 0; }

// The game's memory: a question about an address in it takes Windows long, because it walks over all pages of the same kind.
static decltype(&VirtualQuery) g_query;
static SIZE_T WINAPI slowQuery(const void* address, MEMORY_BASIC_INFORMATION* out, SIZE_T bytes) {
    ++g_queries;
    const SIZE_T got = g_query(address, out, bytes);
    if (got && out->Type == MEM_PRIVATE) Sleep(20);
    return got;
}
static decltype(&ReadProcessMemory) g_read;
static std::atomic<bool> g_neverReads{false};
static BOOL WINAPI stuckRead(HANDLE process, const void* from, void* to, SIZE_T bytes, SIZE_T* done) {
    if (g_neverReads) Sleep(INFINITE);
    return g_read(process, from, to, bytes, done);
}
static const char kNoCode[] = "a text of this program, no code";
__declspec(noinline) static int dieAmongPointers(int count) {  // a stack full of them, then two addresses of code and one that is none
    auto* const memory = static_cast<uint8_t*>(VirtualAlloc(nullptr, size_t{1} << 30, MEM_RESERVE, PAGE_READWRITE));
    auto* const numbers = static_cast<volatile uint64_t*>(_alloca((static_cast<size_t>(count) + 3) * sizeof(uint64_t)));
    for (int i = 0; i < count; ++i) numbers[i] = reinterpret_cast<uint64_t>(memory) + static_cast<uint64_t>(i) * 0x40000 + 8;
    numbers[count] = reinterpret_cast<uint64_t>(kNoCode);
    numbers[count + 1] = reinterpret_cast<uint64_t>(repair);
    numbers[count + 2] = reinterpret_cast<uint64_t>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Sleep"));
    writeToNothing();
    return static_cast<int>(numbers[count / 2]);
}

static int die(const std::string& how) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(beforeAll);
    g_table.hookVersion = 0x010203;
    if (how == "no-folder") g_logs = g_logs + L"\\layer.txt\\below a file", std::ofstream(g_home + L"\\logs\\layer.txt").put('x');
    openLog();
    g_tick = GetCurrentThreadId(), g_running = 0x562E51A9867EED7Dull;
    keepCrashFilter();
    setDoing("VEHICLE > Repair");
    for (int i = 0; i < 40; ++i) noteStep(("mod-on:m" + std::to_string(i)).c_str(), nullptr);  // more than are kept
    noteStep("Not a word", nullptr), noteStep("", nullptr), noteStep(nullptr, "x"), noteStep(std::string(64, 'a').c_str(), nullptr);
    noteStep("enter-car", nullptr);
    std::thread([] { noteStep("row:1f3a90bc", "Repair\nThread: 5"); }).join();
    noteState("version=1.0.1 on=foot"), noteState("version=1.0.1 on=car mods=taxi,pet");
    const auto parked = [](auto first) {  // does it on a thread that stays as if dead
        std::thread([first] { first(), Sleep(INFINITE); }).detach();
        Sleep(200);
    };
    if (how == "layer") {
        SetUnhandledExceptionFilter(layerFilter), keepCrashFilter(), keepCrashFilter();
    } else if (how == "layer-wins") {  // the check of the check: what happens today
        SetUnhandledExceptionFilter(layerFilter);
    } else if (how == "polite") {
        g_kept = SetUnhandledExceptionFilter(politeFilter), keepCrashFilter();
    } else if (how == "exception") {
        g_running = 0x1234, setDoing(nullptr);
        throw 5;
    } else if (how == "stack") {
        return deeper(1);
    } else if (how == "log-lock") {
        parked([] { test::holdLogLock(); });
    } else if (how == "heap-lock") {  // CreateFileW and the usual end of a process need it, too
        SetUnhandledExceptionFilter(endFilter), keepCrashFilter();
        parked([] { HeapLock(GetProcessHeap()); });
    } else if (how == "loader-lock") {
        parked([] {
            const auto lock = reinterpret_cast<LONG(NTAPI*)(ULONG, ULONG*, ULONG_PTR*)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrLockLoaderLock"));
            ULONG_PTR cookie = 0;
            if (lock) lock(0, nullptr, &cookie);
        });
    } else if (how == "report-faults") {
        SetUnhandledExceptionFilter(layerFilter), keepCrashFilter();
        g_tickFaults = true;
    } else if (how == "pointers") {
        useImage(GetModuleHandleW(L"kernel32.dll"));  // plays the game
        SetUnhandledExceptionFilter(reportAndEnd), keepCrashFilter();
        if (vtest::redirectImport(GetModuleHandleW(nullptr), "kernel32.dll", "VirtualQuery", reinterpret_cast<void*>(slowQuery), reinterpret_cast<void**>(&g_query))) return dieAmongPointers(1500);
        return 0;
    } else if (how == "stack-hangs") {
        SetUnhandledExceptionFilter(reportAndEnd), keepCrashFilter();
        g_neverReads = vtest::redirectImport(GetModuleHandleW(nullptr), "kernel32.dll", "ReadProcessMemory", reinterpret_cast<void*>(stuckRead), reinterpret_cast<void**>(&g_read));
        parked([] { repair(); });
    } else if (how == "two") {
        g_running = 0;
        std::atomic<int> ready{0};
        std::vector<std::thread> all;
        for (int i = 0; i < 8; ++i)
            all.emplace_back([&] {
                for (++ready; ready < 8;) YieldProcessor();
                repair();
            });
        for (std::thread& t : all) t.join();
    } else if (how == "code") {
        RaiseException(0xC000001D, 0, 0, nullptr);
    }
    repair();
    return 0;
}

struct Death {
    DWORD code = 0;
    bool ended = false, layer = false;
    int queries = -1;
    std::string report, log;
    size_t reports = 0;
    ULONGLONG took = 0;
};
static Death crashAs(const std::string& how) {
    const vtest::TempFolder folder("vinco-crash");
    useFolder(folder.path());
    fs::create_directories(g_logs);
    Death d;
    const ULONGLONG from = GetTickCount64();
    const vtest::ProgramEnd end = vtest::runProgram(vtest::thisProgram(), {L"--die", std::wstring(how.begin(), how.end()), folder.path().wstring()}, std::chrono::seconds(30));
    d.took = GetTickCount64() - from;
    if (const auto* const ended = std::get_if<vtest::Exited>(&end)) d.ended = true, d.code = ended->code;
    for (const fs::path& f : filesLike(L"VINCO_crash_")) d.report = fileText(f), ++d.reports;
    for (const fs::path& f : filesLike(L"VINCOHook_")) d.log += fileText(f);
    d.layer = fs::exists(g_logs + L"\\layer.txt");
    if (d.layer) d.queries = std::atoi(fileText(g_logs + L"\\layer.txt").c_str());
    return d;
}
static bool has(const std::string& text, const char* pattern) { return std::regex_search(text, std::regex(pattern)); }

static void crashes() {
    constexpr DWORD kAccess = EXCEPTION_ACCESS_VIOLATION;
    Death d = crashAs("plain");
    check("crash: the process ends with its fault", d.ended && d.code == kAccess, number(d.code));
    check("crash: one report", d.reports == 1 && !d.layer, number(static_cast<long long>(d.reports)));
    const struct { const char* what; const char* pattern; } kContents[] = {
        {"time", "Time: \\d{4}-\\d\\d-\\d\\d \\d\\d:\\d\\d:\\d\\d\r\n"},
        {"versions", "VINCOHook 1\\.2\\.3, game build 0 \\(unknown\\)\r\n"},
        {"exception, name, place and address", "Exception: 0xC0000005 \\(access violation\\) at crashtest\\.exe\\+0x[0-9A-F]+, writing address 0x10\r\n"},
        {"thread", "Thread: \\d+, the game's script thread"},
        {"native", "Native running: 0x562E51A9867EED7D SET_VEHICLE_FIXED\r\n"},
        {"last action", "Last action: VEHICLE > Repair\r\n"},
        {"detours", "Detours: 2 of 3 on, off: XInputGetState\r\n"},
        {"registers", "Registers: rip 0x[0-9A-F]+ rsp 0x[0-9A-F]+ rcx 0x[0-9A-F]+ rdx 0x[0-9A-F]+\r\n"},
        {"words for a fault report", "Fault: c0000005 hook\\+[1-9a-f][0-9a-f]{0,7} 562e51a9867eed7d menu\r\n"},
        {"situation, the newest one", "Situation: version=1\\.0\\.1 on=car mods=taxi,pet\r\n"},
        {"last thirty steps", "newest last:\r\n(  \\d+\\.\\d{3} s  mod-on:m\\d+\r\n){28}  \\d+\\.\\d{3} s  enter-car\r\n  \\d+\\.\\d{3} s  row:1f3a90bc  \\(Repair Thread: 5\\)\r\nCode"},
        {"stack", "stack[^\r]*\r\n(  \\S[^\r]*\\+0x[0-9A-F]+\r\n){3,16}(  \\(the stack ends here\\)\r\n)?Places:( (hook|windows)\\+[0-9a-f]{1,8}| other){3,11}\r\nPlease"}};
    for (const auto& c : kContents) check(std::string("crash: the report has its ") + c.what, has(d.report, c.pattern), d.report);
    check("crash: whole and closed", !d.report.empty() && d.report.size() < 12000 && d.report.substr(d.report.size() - 2) == "\r\n" && d.report.find("\r\n\r\n") == std::string::npos);
    check("crash: a line in the log with the file", has(d.log, "\\] CRASH 0xC0000005 \\(access violation\\) at crashtest\\.exe\\+0x[0-9A-F]+, writing address 0x10, report: VINCO_crash_[-_0-9]+\\.log\r\n"), d.log);
    check("crash: the log says that it is armed", has(d.log, "crash report: armed") && !has(d.log, "another filter"), d.log);

    d = crashAs("layer-wins");
    check("layer: when nobody takes the place back there is no report", d.ended && d.layer && !d.reports && d.code == kAccess);
    d = crashAs("layer");
    check("layer: our report and the layer's own", d.ended && d.layer && d.reports == 1 && d.code == kAccess && has(d.report, "0xC0000005"), number(d.code));
    check("layer: said once", has(d.log, "another filter") && !has(d.log, "another filter[^]*another filter"), d.log);
    d = crashAs("polite");
    check("layer: one that calls ours again: no circle", d.ended && d.layer && d.reports == 1 && d.code == kAccess && d.took < 15000, number(d.code) + ", ms " + number(static_cast<long long>(d.took)));

    d = crashAs("exception");
    check("crash: a C++ exception nobody catches", d.ended && d.code == 0xE06D7363 && has(d.report, "0xE06D7363 \\(C\\+\\+ exception\\)") && has(d.report, "0x0000000000001234 \\(not in our list\\)") &&
                                                        has(d.report, "Last action: -\r\n"), d.report);
    check("crash: what nobody has noted is said as well", has(d.report, "Fault: e06d7363 windows\\+[0-9a-f]+ 0000000000001234 menu\r\n"), d.report);
    d = crashAs("code");
    check("crash: a fault without an address", d.ended && d.code == 0xC000001D && has(d.report, "0xC000001D \\(illegal instruction\\) at \\S+\r\n"), d.report);
    d = crashAs("stack");
    check("crash: the stack ran out", d.ended && d.code == EXCEPTION_STACK_OVERFLOW && has(d.report, "0xC00000FD \\(stack overflow\\)") && has(d.report, "script thread[^]*Please"), d.report);
    d = crashAs("log-lock");
    check("crash: a dead thread holds the lock of the log", d.ended && d.code == kAccess && d.reports == 1 && has(d.log, "\\] CRASH ") && d.took < 15000, d.log);
    d = crashAs("heap-lock");
    check("crash: a dead thread holds the lock of the heap", d.ended && d.code == kAccess && d.reports == 1 && has(d.report, "SET_VEHICLE_FIXED[^]*Please") && has(d.log, "\\] CRASH "), number(d.ended) + " " + d.report + d.log);
    d = crashAs("loader-lock");
    check("crash: a dead thread holds the lock of the loader", d.ended && d.reports == 1 && has(d.report, "crashtest\\.exe\\+0x[^]*Please"), d.report);
    d = crashAs("report-faults");
    check("crash: a second fault while the report is written: the next one still gets it", d.ended && d.layer && d.code == kAccess, number(d.code));
    d = crashAs("two");
    check("crash: eight threads at once: one whole report", d.ended && d.reports == 1 && has(d.report, "another thread") && has(d.report, "Native running: none\r\n") && has(d.report, "Fault: c0000005 hook\\+[0-9a-f]+ none other\r\n") &&
                                                                    has(d.report, "s  enter-car\r\n") && has(d.report, "Please"), d.report);
    check("crash: and one line in the log", has(d.log, "\\] CRASH ") && !has(d.log, "CRASH [^]*CRASH "), d.log);

    // A stack full of pointers into the game's memory, as it is while the game runs.
    const auto inFile = [](const void* address, const wchar_t* module) {
        char text[40];
        std::snprintf(text, sizeof text, "+0x%llX\r\n", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(GetModuleHandleW(module))));
        return std::string(text);
    };
    d = crashAs("pointers");
    check("stack: 1,500 pointers into the game's memory: the report is whole and comes at once", d.ended && d.code == kAccess && d.reports == 1 && has(d.report, "Please attach") && d.took < 15000,
          "ended " + number(d.ended) + ", ms " + number(static_cast<long long>(d.took)) + ", " + d.report);
    check("stack: Windows is not asked about each of them", d.queries >= 0 && d.queries <= 2, number(d.queries));
    check("stack: code of the game and of a file is found behind them", d.report.find("  game" + inFile(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Sleep")), L"kernel32.dll")) != std::string::npos &&
                                                                             d.report.find("  crashtest.exe" + inFile(reinterpret_cast<void*>(repair), nullptr)) != std::string::npos, d.report);
    check("stack: what lies in a file but is no code is left out", !d.report.empty() && d.report.find(inFile(kNoCode, nullptr)) == std::string::npos, d.report);
    d = crashAs("stack-hangs");  // one thread is at it for ever, a second one crashes, too: the layer ends the game
    check("stack: what matters most is in the file before the stack is looked at", d.ended && d.layer && d.code == kAccess && d.reports == 1 && has(d.report, "Exception: 0xC0000005[^]*Registers: rip 0x[0-9A-F]+[^]*  row:1f3a90bc  \\(Repair Thread: 5\\)\r\n$"), d.report);
    check("stack: and the line in the log, too", has(d.log, "\\] CRASH 0xC0000005 [^\r]*, report: VINCO_crash_"), d.log);

    d = crashAs("no-folder");
    check("crash: no folder for it: the process just ends", d.ended && d.code == kAccess && !d.reports, number(d.code));
}

// ---- log ----------------------------------------------------------------------------------------------------------------------------------
#pragma warning(push)
#pragma warning(disable : 4717)  // without end, on purpose
__declspec(noinline) static int linePerLevel(int level, size_t room) {  // a script that calls itself without end and writes a line each time
    volatile char* const used = static_cast<volatile char*>(_alloca(room));
    used[0] = 1;
    say("level %d", level);
    return linePerLevel(level + 1, room) + used[0];
}
#pragma warning(pop)
static DWORD WINAPI outOfStack(void* room) {  // caught as the hook does it
    Fault fault;
    __try {
        linePerLevel(1, reinterpret_cast<size_t>(room));
    } __except (keepFault(GetExceptionInformation(), &fault)) {
        afterFault(fault);
    }
    return fault.code;
}
static void logLock() {  // the file is open
    int caught = 0, taken = 0, tries = 0;
    for (size_t room = 64; room < 4096 && !taken; room += 176, ++tries) {  // so that the stack ends at many places inside of a line
        const HANDLE thread = CreateThread(nullptr, 256 << 10, outOfStack, reinterpret_cast<void*>(room), STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        DWORD code = 0;
        if (thread) WaitForSingleObject(thread, 60000), GetExitCodeThread(thread, &code), CloseHandle(thread);
        caught += code == EXCEPTION_STACK_OVERFLOW, taken += !test::logLockIsFree();
    }
    check("lock: the stack runs out inside of a line, and the fault is caught: the lock is free again", caught == tries && !taken, number(taken) + " of " + number(tries) + " times taken, caught " + number(caught));
    if (taken) test::giveLogLock();

    std::atomic<bool> holds{false}, giveBack{false};
    std::thread dead([&] {
        test::holdLogLock(), holds = true;
        while (!giveBack) Sleep(1);
        test::giveLogLock();
    });
    while (!holds) Sleep(1);
    const auto from = std::chrono::steady_clock::now();
    for (int i = 0; i < 40; ++i) say("after a death %d", i);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
    const std::string text = fileText(runFile("VINCOHook"));
    check("lock: a thread has died with it: only one line waits, and all are there", ms < 4000 && text.find("after a death 0\r\n") != std::string::npos && text.find("after a death 39\r\n") != std::string::npos, number(static_cast<long long>(ms)) + " ms");
    giveBack = true;
    dead.join();
    say("free again");
    bool waited = false;  // on a busy machine a try may tell nothing
    for (int i = 0; i < 20 && !waited; ++i) {
        std::atomic<bool> held{false}, given{false};
        std::thread slow([&] { test::holdLogLock(), held = true, Sleep(50), given = true, test::giveLogLock(); });
        while (!held) YieldProcessor();
        const bool before = given;
        say("behind a slow one");
        waited = !before && given;
        slow.join();
        say("free again");  // held for longer than the hook waits, on a busy machine: nobody waits until the lock was taken once more
    }
    check("lock: it was only slow: lines wait for it as before", waited && test::logLockIsFree());
}
static std::vector<std::string> linesOf(const std::string& text) {
    std::vector<std::string> lines;
    for (size_t at = 0, end; (end = text.find("\r\n", at)) != std::string::npos; at = end + 2) lines.push_back(text.substr(at, end - at));
    return lines;
}
static void log() {
    const vtest::TempFolder folder(u8"vinco-l\u00f6g");
    useFolder(folder.path() / L"m\u00f6ds");
    say("before the file is open: %d", 1);
    sayText("nobody hears it");
    check("log: without a file nothing happens", !fs::exists(g_home));
    const SYSTEMTIME loaded{2026, 3, 0, 7, 4, 5, 6, 0};
    wchar_t profile[512] = L"";
    GetEnvironmentVariableW(L"USERPROFILE", profile, 512);
    SetEnvironmentVariableW(L"USERPROFILE", L"E:\\Konten\\J\u00f6rg M\\");
    check("log: opens and makes its folders", openLog(&loaded) && fs::is_regular_file(g_logs + L"\\VINCOHook_2026-03-07_04-05-06.log"));
    check("log: twice is once", openLog(nullptr));
    const auto all = [] { return fileText(g_logs + L"\\VINCOHook_2026-03-07_04-05-06.log"); };

    say("plain %s %d", "text", 7);
    say("%s", "");
    say("100 %% and %ls", L"wide");
    say("%s", u8"\u00fcber \u20ac");
    const std::string text = all();
    const std::vector<std::string> lines = linesOf(text);
    check("log: time in front, CRLF behind, open for others", lines.size() == 4 && text.size() == lines[0].size() + lines[1].size() + lines[2].size() + lines[3].size() + 8 &&
                                                                  has(lines[0], "^\\[\\d\\d:\\d\\d:\\d\\d\\.\\d{3}\\] plain text 7$"), text);
    check("log: an empty line, a percent sign, UTF-8", lines.size() == 4 && lines[1].size() == 15 && lines[2].substr(15) == "100 % and wide" && lines[3].substr(15) == u8"\u00fcber \u20ac");
    size_t before = all().size();
    say("%ls", L"\u4e2d");  // the runtime cannot write it
    check("log: a value that cannot be written does not lose the line", all().size() > before);

    // The name of the player is in no line, whoever writes it and however the path is written.
    SetEnvironmentVariableW(L"USERPROFILE", *profile ? profile : nullptr);
    const std::pair<const char*, const char*> paths[] = {
        {R"(folder: C:\Users\Ann Lee\Desktop\vodka\mods)", R"(folder: C:\Users\<user>\Desktop\vodka\mods)"},
        {R"(c:/users/ann/x and \\?\D:\USERS\ANN~1\y)", R"(c:/users/<user>/x and \\?\D:\USERS\<user>\y)"},
        {R"({"path":"C:\\Users\\Ann\\x"} 'C:\Users\O'Hara\x')", R"({"path":"C:\\Users\\<user>\\x"} 'C:\Users\<user>\x')"},
        {R"(cannot open C:\Users\Ann: 5)", R"(cannot open C:\Users\<user>: 5)"},
        {R"(saves are in C:\Users\Ann)", R"(saves are in C:\Users\<user>)"},
        {R"(Z:\home\ann\mods, Z:\run\media\ann\card)", R"(Z:\home\<user>\mods, Z:\run\media\<user>\card)"},
        {u8"e:\\konten\\J\u00f6rg M\\mods, E:/Konten/J\u00f6rg M", u8"e:\\konten\\<user>\\mods, E:/Konten/<user>"},
        // nobody's name: these stay as they are
        {R"(D:\Games\vodka\mods\VINCO\logs)", nullptr}, {"parts/home/main.lua:12: users/ann, https://home/x", nullptr}, {R"(C:\Users\)", nullptr}, {R"(C:\Users\<user>\x)", nullptr},
        {"C:", nullptr}, {R"(E:\Konten)", nullptr}, {"x:\\user", nullptr}, {R"(:\users\ann)", nullptr},
    };
    for (const auto& [given, wanted] : paths) {
        before = all().size();
        say("%s", given), sayText(given);
        const std::vector<std::string> got = linesOf(all().substr(before));
        check("log: no name of the player in " + std::string(given), got.size() == 2 && got[0].substr(15) == (wanted ? wanted : given) && got[1].substr(15) == got[0].substr(15),
              got.empty() ? "" : got[0]);
    }
    bool hidden = true;
    for (size_t length = 4040; length < 4100; ++length) {  // over the edge of the buffer
        const std::string fill = std::string(length, 'x') + " ";
        before = all().size();
        sayText((fill + R"(C:\Users\Ann\y)").c_str());
        const std::string got = all().substr(before);
        hidden = hidden && got.size() > 17 && got.substr(15) == fill + R"(C:\Users\<user>\y)" + "\r\n";
    }
    check("log: ... nor over the edge of the buffer", hidden);

    // Never cut, at the edges of the buffer too.
    bool whole = true;
    size_t worst = 0;
    for (const size_t length : {size_t{4000}, size_t{4078}, size_t{4079}, size_t{4080}, size_t{4081}, size_t{4082}, size_t{4094}, size_t{4095}, size_t{4096}, size_t{4097}, size_t{8191}, size_t{8192}, size_t{100000}})
        for (const bool formatted : {true, false}) {
            std::string longText;
            while (longText.size() < length) longText += static_cast<char>('a' + longText.size() * 31 % 26);
            before = all().size();
            formatted ? say("%s", longText.c_str()) : sayText(longText.c_str());
            const std::string got = all().substr(before);
            if (got.size() != length + 17 || got.substr(15, length) != longText || got.substr(15 + length) != "\r\n") whole = false, worst = length;
        }
    check("log: long lines come whole", whole, number(static_cast<long long>(worst)));

    before = all().size();
    sayText("one\ntwo\r\n\nfour\n");
    sayText(""), sayText(nullptr);
    const std::vector<std::string> several = linesOf(all().substr(before));
    check("log: line breaks make several lines", several.size() == 5 && several[0].substr(15) == "one" && several[1].substr(15) == "two" && several[2].size() == 15 && several[3].substr(15) == "four" &&
                                                     several[4].size() == 15, number(static_cast<long long>(several.size())));

    before = all().size();
    std::vector<std::thread> writers;
    for (int t = 0; t < 8; ++t)
        writers.emplace_back([t] {
            for (int i = 0; i < 500; ++i) say("writer %d line %d %s", t, i, std::string(static_cast<size_t>(i % 90), '.').c_str());
        });
    for (std::thread& t : writers) t.join();
    std::set<std::string> seen;
    int broken = 0, disorder = 0, last[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    for (const std::string& l : linesOf(all().substr(before))) {
        int t = 0, i = 0;
        if (l.size() < 15 || std::sscanf(l.c_str() + 15, "writer %d line %d", &t, &i) != 2 || t < 0 || t > 7 || l.substr(15) != "writer " + number(t) + " line " + number(i) + " " + std::string(static_cast<size_t>(i % 90), '.')) {
            ++broken;
            continue;
        }
        disorder += i != last[t] + 1, last[t] = i, seen.insert(l.substr(15));
    }
    check("log: 8 threads, 500 lines each: all there, whole, in their order", !broken && !disorder && seen.size() == 4000, number(broken) + " " + number(disorder) + " " + number(static_cast<long long>(seen.size())));
    const auto from = std::chrono::steady_clock::now();
    for (int i = 0; i < 2000; ++i) say("cost %d", i);
    std::printf("      a line costs %.1f us\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count() / 2000);

    logLock();

    // ---- names of files
    check("files: base, time of the run, .log", runFile("VINCO_Trace") == g_logs + L"\\VINCO_Trace_2026-03-07_04-05-06.log" && runFile(u8"\u00fc") == g_logs + L"\\\u00fc_2026-03-07_04-05-06.log");
    for (const char* bad : {"", "a/b", "a\\b", "..\\x", "c:x", "a*", "a?", "a\"", "a<", "a>", "a|", "a\nb", "\xFF\xFE"}) check(std::string("files: refused '") + bad + "'", runFile(bad).empty());
    check("files: null, and the longest name", runFile(nullptr).empty() && !runFile(std::string(127, 'n').c_str()).empty() && runFile(std::string(128, 'n').c_str()).empty());
    char out[600];
    std::memset(out, '?', sizeof out);
    const uint32_t need = logPath("VINCO", nullptr, 0);
    check("files: tells the room it needs", need > 1 && logPath("VINCO", out, need - 1) == need && out[0] == '?');
    check("files: writes with exactly that room", logPath("VINCO", out, need) == need && fs::u8path(out) == fs::path(runFile("VINCO")) && out[need] == '?' && std::strlen(out) + 1 == need);
    check("files: nothing for a bad name", logPath("a/b", out, sizeof out) == 0 && logPath(nullptr, out, sizeof out) == 0);
    fs::remove(g_logs + L"\\VINCO_x");
    const std::wstring logs = g_logs;
    g_logs = g_home + L"\\later\\deeper";
    check("files: the folder is there afterwards", !runFile("x").empty() && fs::is_directory(g_logs));
    g_logs.clear();
    check("files: no folder known", runFile("x").empty());
    g_logs = logs;
}

// ---- texts, what is being done ------------------------------------------------------------------------------------------------------------
static void texts() {
    char b[32];
    const auto is = [&](const char* what, PlainText& t, const std::string& wanted) { check(std::string("text: ") + what, wanted == b && t.size() == wanted.size(), b); };
    PlainText a(b, sizeof b);
    is("numbers", a.number(0).add(' ').number(7, 3).add(' ').number(1234, 2).add(' ').number(~0ull), "0 007 1234 18446744073709551615");
    PlainText c(b, sizeof b);
    is("hex", c.hex(0).add(' ').hex(0x650).add(' ').hex(5, 8).add(' ').hex(~0ull - 15), "0 650 00000005 FFFFFFFFFFFFFFF0");
    PlainText d(b, 6);
    is("never longer than its room", d.add("abcdefgh").add('x').number(12), "abcde");
    PlainText e(b, sizeof b);
    is("wide letters", e.add(L"a\u00fc\u20ac\U0001F600").add(static_cast<const char*>(nullptr)).add(static_cast<const wchar_t*>(nullptr)), u8"a\u00fc\u20ac\U0001F600");
    PlainText f(b, 5);
    is("no half letters", f.add(L"abc\u20ac"), "abc");
    check("text: UTF-8 of a path", utf8Of(L"\u00fc\u20ac") == u8"\u00fc\u20ac" && utf8Of(L"").empty());

    char s[200];
    const auto place = [&](const void* p) { PlainText t(s, sizeof s); placeOf(p, t); return std::string(s); };
    check("place: a module", std::regex_match(place(reinterpret_cast<void*>(repair)), std::regex("crashtest\\.exe\\+0x[0-9A-F]+")) &&
                                 std::regex_match(place(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Sleep"))), std::regex("kernel32\\.dll\\+0x[0-9A-F]+", std::regex::icase)), s);
    check("place: none", place(nullptr) == "0x0 (no module)" && place(reinterpret_cast<void*>(0x650)) == "0x650 (no module)");
    const std::set<std::string> kNames{exceptionName(0xC0000005), exceptionName(0xC00000FD), exceptionName(0xC000001D), exceptionName(0xC0000094), exceptionName(0xC0000096), exceptionName(0xE06D7363),
                                       exceptionName(0xC0000409), exceptionName(1)};
    check("names of exceptions: seven and unknown", kNames.size() == 8 && !std::strcmp(exceptionName(0x80000003), "unknown"));

    check("doing: nothing at first", doing() && !*doing());
    setDoing("SELF > Heal");
    check("doing: kept", !std::strcmp(doing(), "SELF > Heal"));
    setDoing(std::string(300, 'x').c_str());
    check("doing: 255 bytes at most", std::strlen(doing()) == 255);
    setDoing((std::string(254, 'x') + u8"\u00fc").c_str());
    check("doing: cut before a letter", std::strlen(doing()) == 254);
    setDoing((std::string(253, 'x') + u8"\u00fc").c_str());
    check("doing: just fits", std::strlen(doing()) == 255);
    setDoing(""), check("doing: empty clears", !*doing());
    setDoing("x"), setDoing(nullptr), check("doing: null clears", !*doing());
    std::atomic<bool> stop{false};
    std::atomic<int> mixed{0};
    std::vector<std::thread> all;
    for (int t = 0; t < 4; ++t)
        all.emplace_back([&, t] {
            const std::string mine(static_cast<size_t>(200 + t), static_cast<char>('a' + t));
            while (!stop) setDoing(mine.c_str()), Sleep(0);
        });
    for (int i = 0; i < 200000; ++i) {
        const char* const now = doing();
        const char first = *now;
        if (first && (first < 'a' || first > 'd')) ++mixed;
    }
    stop = true;
    for (std::thread& t : all) t.join();
    check("doing: many threads", !mixed, number(mixed));
    setDoing(nullptr);
}

// ---- the steps -----------------------------------------------------------------------------------------------------------------------------
static std::string allSteps() {
    std::string s(stepList(nullptr, 0), '?');
    stepList(s.data(), static_cast<uint32_t>(s.size()));
    return s.c_str();
}
static void steps() {
    check("steps: none at first", stepList(nullptr, 0) == 1 && allSteps().empty());
    noteStep("pause", nullptr), noteStep("mod-on:taxi", ""), noteStep("row:00000001", "\x01 a");
    const std::string few = allSteps();
    check("steps: in their order, with their age", std::regex_match(few, std::regex("  \\d+\\.\\d{3} s  pause\r\n  \\d+\\.\\d{3} s  mod-on:taxi\r\n  \\d+\\.\\d{3} s  row:00000001  \\(  a\\)\r\n")), few);
    for (const char* bad : {"Pause", "a b", "a\r\nb", "a_b", "C:\\x", "\xC3\xBC"}) noteStep(bad, nullptr);
    noteStep(std::string(64, 'x').c_str(), nullptr);
    check("steps: what is no word is not noted", linesOf(allSteps()).size() == 3, allSteps());
    noteStep(std::string(63, 'x').c_str(), (std::string(62, 'y') + u8"\u00fc").c_str());
    check("steps: the longest one is whole, and no half letter", allSteps().find("  " + std::string(63, 'x') + "  (" + std::string(62, 'y') + ")\r\n") != std::string::npos, allSteps());
    std::atomic<bool> stop{false};
    std::vector<std::thread> all;
    for (int t = 0; t < 48; ++t)  // more than the computer has cores for: some are halted in the middle of a line
        all.emplace_back([&, t] {
            const std::string mine(static_cast<size_t>(40 + t % 20), static_cast<char>('a' + t % 20));
            while (!stop) noteStep(mine.c_str(), mine.c_str());
        });
    Sleep(5);
    int mixed = 0;
    for (int i = 0; i < 2000; ++i)
        for (const std::string& l : linesOf(allSteps())) {
            const size_t at = l.find("s  "), open = l.find("  (");
            const std::string word = at == std::string::npos ? "" : l.substr(at + 3, open == std::string::npos ? std::string::npos : open - at - 3);
            const bool one = !word.empty() && word.size() == 40u + static_cast<unsigned char>(word[0]) - 'a' && word.find_first_not_of(word[0]) == std::string::npos;
            const bool old = l.find("pause") != std::string::npos || l.find("taxi") != std::string::npos || l.find("row:") != std::string::npos || word == std::string(63, 'x');
            mixed += !old && !(one && open != std::string::npos && l.substr(open) == "  (" + word + ")");
        }
    stop = true;
    for (std::thread& t : all) t.join();
    check("steps: many threads, and no line of two", !mixed, number(mixed));
    check("steps: thirty at most", linesOf(allSteps()).size() == 30, number(static_cast<long long>(linesOf(allSteps()).size())));
}

// ---- the report of an earlier run ---------------------------------------------------------------------------------------------------------
static void last() {
    const vtest::TempFolder folder("vinco-last");
    useFolder(folder.path());
    check("last: no folder", lastCrash(nullptr, 0) == 0);
    folder.put(L"VINCO/logs/VINCOHook_2026-01-01_00-00-00.log", "a log");
    check("last: none", lastCrash(nullptr, 0) == 0);
    const auto put = [&](const char* name, const std::string& text, int hours) {
        const fs::path p = folder.put(fs::path("VINCO/logs") / name, text);
        fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(hours));
    };
    put("VINCO_crash_2026-01-01_00-00-00.log", "the oldest", 9), put("VINCO_crash_2026-01-03_00-00-00.log", "the newest\r\nline 2", 1), put("VINCO_crash_2026-01-02_00-00-00.log", "the middle", 5);
    put("VINCO_crash_2026-02-01_00-00-00.log_old", "another ending", 0);
    fs::create_directories(folder.path() / "VINCO/logs/VINCO_crash_folder.log");
    keepCrashFilter();  // arms: the name of this run's own report is known from now on
    fs::path own(runFile("VINCO_crash"));
    put(own.filename().string().c_str(), "this run", 0);
    const uint32_t need = lastCrash(nullptr, 0);
    std::string text(need + 4, '?');
    check("last: tells the room it needs", need > 1 && lastCrash(text.data(), need - 1) == need && text[0] == '?');
    lastCrash(text.data(), need);
    check("last: the newest of an earlier run, with its file first", std::string(text.c_str()) == "File: VINCO\\logs\\VINCO_crash_2026-01-03_00-00-00.log\nthe newest\r\nline 2" && text[need] == '?', text);
    put("VINCO_crash_2026-01-04_00-00-00.log", std::string(20000, 'z'), 0);
    check("last: 16 KB of it at most", lastCrash(nullptr, 0) == std::strlen("File: VINCO\\logs\\VINCO_crash_2026-01-04_00-00-00.log\n") + 16384 + 1, number(lastCrash(nullptr, 0)));
}

int main(int argc, char** argv) {
    if (argc == 4 && !std::strcmp(argv[1], "--die")) {
        useFolder(fs::path(argv[3]));
        return die(argv[2]);
    }
    texts();
    steps();
    crashes();  // each in a process of its own
    log();
    last();
    return vtest::finish("crashtest");
}
