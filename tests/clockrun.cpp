// The page renderer with a clock that goes on only by what the main thread sleeps, so two runs give the same pictures: times in texts,
// blinking lamps and movements depend on the number of frames only. For comparing one build of the menu with another, page by page.
//   clockrun <folder with VINCO.asi> <out folder>      as pagerender.exe: same switches, same exit codes
// The clock starts at 2026-01-02 12:00:00. Other threads read the same clock but sleep for real, so what a thread of the menu brings
// (a list, a picture) may still come one frame earlier or later.
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include "MinHook.h"
#pragma comment(lib, "user32.lib")

int renderPages(const wchar_t* asi, const wchar_t* outFolder);  // tests/pagerender_hook.cpp

static std::atomic<int64_t> g_now{0};  // in 100 ns
static DWORD g_main;
static int64_t g_start;                 // the date the clock starts at, as FILETIME
static decltype(&Sleep) g_sleep;
static decltype(&QueryPerformanceFrequency) g_freq = QueryPerformanceFrequency;

static void WINAPI mySleep(DWORD ms) {
    if (GetCurrentThreadId() == g_main) g_now += int64_t(ms) * 10000;
    g_sleep(ms);
}
static ULONGLONG WINAPI myTick64() { return 100000000ull + g_now.load() / 10000; }
static DWORD WINAPI myTick() { return DWORD(myTick64()); }
static BOOL WINAPI myCounter(LARGE_INTEGER* t) {
    LARGE_INTEGER f; g_freq(&f);
    t->QuadPart = 1000000000000ll + int64_t(double(g_now.load()) * double(f.QuadPart) / 1e7);
    return TRUE;
}
static FILETIME stamp() { const int64_t t = g_start + g_now.load(); return {DWORD(t), DWORD(t >> 32)}; }
static void WINAPI myFileTime(FILETIME* t) { *t = stamp(); }
static void WINAPI mySystemTime(SYSTEMTIME* t) { const FILETIME f = stamp(); FileTimeToSystemTime(&f, t); }

static bool stand(const char* name, void* mine, void** original) {
    void* at = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), name));
    void* old = nullptr;
    const bool ok = at && MH_CreateHook(at, mine, &old) == MH_OK && MH_EnableHook(at) == MH_OK;
    if (original) *original = old;
    if (!ok) fprintf(stderr, "clockrun: %s cannot be taken over\n", name);
    return ok;
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) return fwprintf(stderr, L"usage: clockrun <folder with VINCO.asi> <out folder>\n"), 1;
    g_main = GetCurrentThreadId();
    const SYSTEMTIME noon{2026, 1, 5, 2, 12, 0, 0, 0};
    FILETIME f;
    SystemTimeToFileTime(&noon, &f);
    g_start = int64_t(f.dwHighDateTime) << 32 | f.dwLowDateTime;
    void* sleep = nullptr;
    if (MH_Initialize() != MH_OK) return 2;
    bool ok = stand("Sleep", reinterpret_cast<void*>(&mySleep), &sleep);
    g_sleep = reinterpret_cast<decltype(&Sleep)>(sleep);
    ok &= stand("GetTickCount64", reinterpret_cast<void*>(&myTick64), nullptr);
    ok &= stand("GetTickCount", reinterpret_cast<void*>(&myTick), nullptr);
    ok &= stand("QueryPerformanceCounter", reinterpret_cast<void*>(&myCounter), nullptr);
    ok &= stand("GetSystemTimeAsFileTime", reinterpret_cast<void*>(&myFileTime), nullptr);
    ok &= stand("GetSystemTimePreciseAsFileTime", reinterpret_cast<void*>(&myFileTime), nullptr);
    ok &= stand("GetSystemTime", reinterpret_cast<void*>(&mySystemTime), nullptr);
    ok &= stand("GetLocalTime", reinterpret_cast<void*>(&mySystemTime), nullptr);
    if (!ok) return 3;
    const int result = renderPages((std::wstring(argv[1]) + L"\\VINCO.asi").c_str(), argv[2]);
    fwprintf(stdout, L"clockrun: exit %d, clock at %lld ms\n", result, static_cast<long long>(g_now.load() / 10000));
    fflush(nullptr);
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(result));
}
