// hook/pad_feel.cpp with a stand-in for the SDL3.dll of the game's layer: its thread, its ears on the layer's calls, and what is given back when
// the time is over, when the game is not in front and when the program ends.  padfeelhooktest <SDL3.dll> <empty folder>
// The DLL is made of this file, too. What SDL and a real pad do with the reports, nobody can test here.
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <share.h>

#if defined(PADFEELTEST_SDL)

static FILE* g_out = nullptr;
static CRITICAL_SECTION g_lock;
static int g_pad, g_locks = 0;
static void write(const char* what, unsigned a, unsigned b, unsigned c) {
    if (g_out) fprintf(g_out, "%s %u %u %u %s\n", what, a, b, c, g_locks > 0 ? "locked" : "open"), fflush(g_out);
}
extern "C" {
__declspec(dllexport) void SDL_LockJoysticks() { EnterCriticalSection(&g_lock), ++g_locks; }
__declspec(dllexport) void SDL_UnlockJoysticks() { --g_locks, LeaveCriticalSection(&g_lock); }
__declspec(dllexport) uint32_t* SDL_GetGamepads(int* count) { return *count = 2, new uint32_t[3]{7, 9, 0}; }
__declspec(dllexport) void* SDL_GetGamepadFromID(uint32_t id) { return id == 9 ? &g_pad : nullptr; }  // 7 is there, but the layer has not opened it
__declspec(dllexport) void SDL_free(void* p) { delete[] static_cast<uint32_t*>(p); }
__declspec(dllexport) uint16_t SDL_GetGamepadVendor(void* p) { return p ? 0x054C : 0; }
__declspec(dllexport) uint16_t SDL_GetGamepadProduct(void* p) { return p ? 0x0CE6 : 0; }
__declspec(dllexport) int SDL_GetGamepadConnectionState(void* p) { return p ? 1 : 0; }
__declspec(dllexport) int SDL_GetGamepadPlayerIndex(void* p) { return p ? 1 : -1; }
__declspec(dllexport) bool SDL_RumbleGamepad(void* p, uint16_t low, uint16_t high, uint32_t ms) { return write("rumble", low, high, ms), p != nullptr; }
__declspec(dllexport) bool SDL_RumbleJoystick(void* p, uint16_t low, uint16_t high, uint32_t ms) { return write("rumble2", low, high, ms), p != nullptr; }
__declspec(dllexport) bool SDL_SetGamepadLED(void* p, uint8_t r, uint8_t g, uint8_t b) { return write("light", r, g, b), p != nullptr; }
__declspec(dllexport) bool SDL_SetJoystickLED(void* p, uint8_t r, uint8_t g, uint8_t b) { return write("light2", r, g, b), p != nullptr; }
__declspec(dllexport) bool SDL_SendGamepadEffect(void* p, const void* data, int size) { return write("send", static_cast<const uint8_t*>(data)[10], static_cast<const uint8_t*>(data)[21], static_cast<unsigned>(size)), p != nullptr; }
__declspec(dllexport) bool SDL_SendJoystickEffect(void* p, const void* data, int size) { return write("send2", static_cast<const uint8_t*>(data)[10], 0, static_cast<unsigned>(size)), p != nullptr; }
__declspec(dllexport) void standOut(const wchar_t* path) { InitializeCriticalSection(&g_lock), g_out = _wfsopen(path, L"wb", _SH_DENYNO); }
__declspec(dllexport) void* standPad() { return &g_pad; }
}

#else

#include <atomic>
#include <cstdarg>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../hook/inner.h"
#include "support/check.h"

using namespace vinco;
using vtest::check;

static std::atomic<bool> g_front{true};
namespace vinco {
void say(const char* format, ...) {
    va_list values;
    va_start(values, format);
    std::vprintf(format, values), std::puts("");
    va_end(values);
}
namespace overlay { bool gameInFront() { return g_front; } }
}  // namespace vinco

static std::wstring g_file;
static std::vector<std::string> lines() {
    std::vector<std::string> out;
    std::ifstream in(g_file.c_str());
    for (std::string l; std::getline(in, l);) if (!l.empty()) out.push_back(l);
    return out;
}
static std::string last(const std::string& word) {
    std::string out;
    for (const std::string& l : lines()) if (l.rfind(word + " ", 0) == 0) out = l;
    return out;
}
static VincoPadFeel wish(uint8_t right) {
    VincoPadFeel f{};
    return f.light = 1, f.red = 200, f.triggers = 1, f.right = right, f.rightStrength = 255, f;
}
static HMODULE load(const wchar_t* path) {
    const HMODULE sdl = LoadLibraryW(path);
    if (sdl) reinterpret_cast<void (*)(const wchar_t*)>(reinterpret_cast<void*>(GetProcAddress(sdl, "standOut")))(g_file.c_str());
    return sdl;
}
static void holdFor(const VincoPadFeel& f, int ms) {
    for (const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(ms); GetTickCount64() < end; Sleep(50)) feel::set(&f, 1000, nullptr);
}

int wmain(int count, wchar_t** args) {
    if (count < 3) return 2;
    const bool child = count > 3;
    g_file = std::wstring(args[2]) + (child ? L"\\child.txt" : L"\\calls.txt");
    if (child) {  // ends in the middle, as a game that is closed
        if (!load(args[1])) return 3;
        holdFor(wish(VINCO_TRIGGER_CLICK), 700);
        ExitProcess(41);
    }
    VincoPadState s{};
    check("nothing is wanted: no thread, no detour, and it says no", !feel::set(nullptr, 0, &s) && !feel::letGo.load() && s.light == 0);
    const HMODULE sdl = load(args[1]);
    if (!check("the stand-in for SDL", sdl != nullptr)) return vtest::finish("padfeelhooktest");
    const auto rumble = reinterpret_cast<bool (*)(void*, uint16_t, uint16_t, uint32_t)>(reinterpret_cast<void*>(GetProcAddress(sdl, "SDL_RumbleGamepad")));
    const auto light = reinterpret_cast<bool (*)(void*, uint8_t, uint8_t, uint8_t)>(reinterpret_cast<void*>(GetProcAddress(sdl, "SDL_SetGamepadLED")));
    void* const pad = reinterpret_cast<void* (*)()>(reinterpret_cast<void*>(GetProcAddress(sdl, "standPad")))();

    holdFor(wish(VINCO_TRIGGER_CLICK), 800);
    feel::set(nullptr, 0, nullptr), Sleep(5);
    holdFor(wish(VINCO_TRIGGER_CLICK), 300);
    const VincoPadFeel click = wish(VINCO_TRIGGER_CLICK), weight = wish(VINCO_TRIGGER_WEIGHT);
    feel::set(&click, 1000, &s);
    check("a light and a trigger went to the pad the layer has open, under SDL's lock", last("light") == "light 200 0 0 locked" && last("send") == "send 37 5 47 locked", last("light") + " / " + last("send"));
    check("... and it says so", s.wired == 1 && s.wireless == 0 && s.light == VINCO_PAD_WORKS && s.triggers == VINCO_PAD_WORKS);

    check("the layer's vibration goes through as it is", rumble(pad, 1000, 2000, 600) && last("rumble") == "rumble 1000 2000 600 open", last("rumble"));
    holdFor(weight, 400);
    feel::set(&weight, 1000, &s);
    check("while it runs no trigger is changed", last("send") == "send 37 5 47 locked" && s.triggers == VINCO_PAD_WAITS && s.vibrations == 1);
    holdFor(weight, 600);
    check("... and after it it is", last("send") == "send 33 5 47 locked", last("send"));

    light(pad, 1, 2, 3), holdFor(weight, 500);
    check("the layer's own light goes through, ours comes back over it", last("light") == "light 200 0 0 locked");
    g_front = false, holdFor(weight, 1000);
    check("the game is not in front: free, and the layer's light", last("light") == "light 1 2 3 locked" && last("send") == "send 5 5 47 locked", last("light") + " / " + last("send"));
    g_front = true, holdFor(weight, 600);
    check("in front again: ours", last("light") == "light 200 0 0 locked" && last("send") == "send 33 5 47 locked");
    Sleep(1600);
    check("nobody says it again: it ends by itself", last("light") == "light 1 2 3 locked" && last("send") == "send 5 5 47 locked");
    const size_t before = lines().size();
    Sleep(500);
    check("... and is quiet", lines().size() == before);
    holdFor(weight, 500), rumble(pad, 5, 5, 60000);
    if (const auto go = feel::letGo.load()) go(300);
    check("after a crash: free, also in the middle of a vibration", last("send") == "send 5 5 47 locked" && last("light") == "light 1 2 3 locked", last("send"));

    std::wstring line = L"\"" + std::wstring(args[0]) + L"\" \"" + args[1] + L"\" \"" + args[2] + L"\" child";
    STARTUPINFOW start = {sizeof start};
    PROCESS_INFORMATION is{};
    DWORD code = 0;
    if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &is))
        WaitForSingleObject(is.hProcess, 20000), GetExitCodeProcess(is.hProcess, &code), CloseHandle(is.hProcess), CloseHandle(is.hThread);
    g_file = std::wstring(args[2]) + L"\\child.txt";
    check("a program that ends: free, and SDL's colour for the second player", code == 41 && last("send") == "send 5 5 47 locked" && last("light") == "light 64 0 0 locked", last("send") + " / " + last("light") + " " + std::to_string(code));
    return vtest::finish("padfeelhooktest");
}
#endif
