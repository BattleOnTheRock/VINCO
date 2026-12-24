// Thread starts in the module's tests: how many there were, and a gate that holds them up. For one file of a program.
#pragma once
#include <windows.h>

#include <atomic>
#include <cstdio>

namespace starts {

inline std::atomic<int> g_count{0};         // threads this process has started
inline std::atomic<bool> g_closed{false};
inline std::atomic<int> g_through{0}, g_ms{0};

// The system calls this on every new thread before anything else runs on it, and holds the lock of all starts and ends for as long.
inline void NTAPI onThread(void*, DWORD why, void*) {
    if (why != DLL_THREAD_ATTACH) return;
    ++g_count;
    if (!g_closed || g_through.fetch_sub(1) > 0) return;
    for (const ULONGLONG until = GetTickCount64() + g_ms; g_closed && GetTickCount64() < until;) Sleep(1);
}

// While it lives, `through` threads may still start, and each one after them is held for `ms`: so it is on a full computer when somebody holds that lock and has no processor.
// As long as one is held, nothing else can start or end a thread, or load a DLL.
class Gate {
public:
    explicit Gate(int through, int ms = 60000) { g_ms = ms, g_through = through, g_closed = true; }
    ~Gate() { g_closed = false; }
    Gate(const Gate&) = delete;
    Gate& operator=(const Gate&) = delete;
};

// In a program with a console every new thread asks another program for the console's language and holds that lock until it has the answer: up to a second
// while that program gets no processor. The game has no console, so a test that measures times lets go of it. Not when it is all that shows what the test says.
inline void withoutConsole() {
    if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) != FILE_TYPE_CHAR) FreeConsole();
}

}  // namespace starts

#pragma comment(linker, "/INCLUDE:_tls_used")
#pragma comment(linker, "/INCLUDE:g_onThread")
#pragma const_seg(".CRT$XLB")
extern "C" extern const PIMAGE_TLS_CALLBACK g_onThread;
const PIMAGE_TLS_CALLBACK g_onThread = starts::onThread;
#pragma const_seg()
