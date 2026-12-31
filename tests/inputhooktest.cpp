// hook/input.cpp sets its detours on this very program, which then asks through the public functions as the game and its layer do.
//   inputhooktest <SDL3.dll> <xinput1_4.dll> <empty folder>    everything (CTest): each variant is a program of its own, on a desktop of its own
//   ... --times       a detour with nothing blocked has to stay under its budget, too. By hand, on a machine that has nothing else to do
// Keys, raw packets and the pointer are pretended: the imports of this program lead to functions of the test before the detours are set
// on those. Messages are real. The variant "real" sets all of them on the functions of Windows and asks each once.
// The two DLLs are made of this file, too: stand-ins for the SDL of the layer and for a pad.
#include <windows.h>
#include <xinput.h>

#include <cstdint>

#if defined(INPUTHOOKTEST_SDL)

static bool g_buttons[32];
static int16_t g_axes[8];
extern "C" {
__declspec(dllexport) bool SDL_GetGamepadButton(void* pad, int button) { return pad && button >= 0 && button < 32 && g_buttons[button]; }
__declspec(dllexport) int16_t SDL_GetGamepadAxis(void* pad, int axis) { return pad && axis >= 0 && axis < 8 ? g_axes[axis] : int16_t{0}; }
__declspec(dllexport) void standButton(int button, bool down) { g_buttons[button] = down; }
__declspec(dllexport) void standAxis(int axis, int16_t value) { g_axes[axis] = value; }
}

#elif defined(INPUTHOOKTEST_PAD)

static XINPUT_GAMEPAD g_pads[4];
static bool g_there[4];
static int g_asked[4];
#pragma comment(linker, "/EXPORT:XInputGetState=standGetState")  // its header knows the name already, but not as ours
extern "C" {
DWORD WINAPI standGetState(DWORD place, XINPUT_STATE* state) {
    if (place > 3 || !state) return ERROR_BAD_ARGUMENTS;
    ++g_asked[place];
    if (!g_there[place]) return ERROR_DEVICE_NOT_CONNECTED;
    state->dwPacketNumber = 7, state->Gamepad = g_pads[place];
    return ERROR_SUCCESS;
}
__declspec(dllexport) void standPad(int place, bool there, const XINPUT_GAMEPAD* pad) { g_there[place] = there, g_pads[place] = pad ? *pad : XINPUT_GAMEPAD{}; }
__declspec(dllexport) int standAsked(int place) { return g_asked[place]; }
}

#else

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../hook/detour.h"
#include "../hook/inner.h"
#include "../hook/overlay.h"
#include "../hook/pointer.h"
#include "support/check.h"
#include "support/imports.h"

using namespace vinco;

// ---- what the input side needs of others -------------------------------------------------------------------------------------------------

static std::mutex g_linesLock;
static std::vector<std::string> g_lines;
static std::atomic<DWORD> g_overlayThread{0};
static std::atomic<HWND> g_game{nullptr}, g_ours{nullptr};
static std::atomic<bool> g_freed{false};
static std::atomic<int> g_wheel{0};
namespace vinco {
void say(const char* format, ...) {
    char text[2000];
    va_list values;
    va_start(values, format);
    std::vsnprintf(text, sizeof text, format, values);
    va_end(values);
    const std::lock_guard<std::mutex> hold(g_linesLock);
    g_lines.emplace_back(text);
}
namespace overlay {
HWND gameWindow() { return g_game; }
HWND ourWindow() { return g_ours; }
bool pointerFreed() { return g_freed; }
bool gameInFront() { return true; }
void addWheel(int turned) { g_wheel += turned; }
DWORD threadId() { return g_overlayThread; }
}
}  // namespace vinco

static int said(const std::string& part) {
    const std::lock_guard<std::mutex> hold(g_linesLock);
    return static_cast<int>(std::count_if(g_lines.begin(), g_lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}
static std::string number(double v) {
    char s[40];
    std::snprintf(s, sizeof s, "%.6g", v);
    return s;
}
static bool g_times = false;

// ---- the pretended Windows ---------------------------------------------------------------------------------------------------------------
// Each is long enough for a detour and never becomes part of its caller.

static volatile SHORT g_keys[256], g_toggled[256];
static volatile LONG g_swapped = 0;
static std::atomic<uint64_t> g_clock{1'000'000};  // stands still until the test moves it
static POINT g_at{500, 400};
static RECT g_clipArea{};
static volatile bool g_clipped = false;
static volatile int g_shown = 0, g_moves = 0;
static RAWINPUT g_packets[4];
static UINT g_packetCount = 0, g_failRaw = 0;

static decltype(&::GetSystemMetrics) realMetrics;
__declspec(noinline) static ULONGLONG WINAPI clockStand() { return g_clock; }
__declspec(noinline) static int WINAPI metricsStand(int what) { return what == SM_SWAPBUTTON ? static_cast<int>(g_swapped) : realMetrics(what); }
__declspec(noinline) static SHORT WINAPI asyncKeyStand(int vk) {
    if (vk < 0 || vk > 255) return 0;
    const SHORT is = g_keys[vk];
    g_keys[vk] = static_cast<SHORT>(is & ~1);  // "pressed since the last question" is answered once
    return is;
}
__declspec(noinline) static SHORT WINAPI keyStand(int vk) {
    if (vk < 0 || vk > 255) return 0;
    return static_cast<SHORT>((g_keys[vk] & 0x8000) | (g_toggled[vk] & 1));
}
__declspec(noinline) static BOOL WINAPI whereStand(POINT* p) {
    if (!p) return FALSE;
    *p = g_at;
    return TRUE;
}
__declspec(noinline) static BOOL WINAPI moveStand(int x, int y) {
    g_at.x = x, g_at.y = y;
    ++g_moves;
    return TRUE;
}
__declspec(noinline) static BOOL WINAPI clipStand(const RECT* r) {
    g_clipped = r != nullptr;
    if (r) g_clipArea = *r;
    return TRUE;
}
__declspec(noinline) static int WINAPI showStand(BOOL on) {
    if (on) ++g_shown;
    else --g_shown;
    return g_shown;
}
__declspec(noinline) static UINT WINAPI rawDataStand(HRAWINPUT, UINT command, void* data, UINT* size, UINT header) {
    if (g_failRaw || header != sizeof(RAWINPUTHEADER) || !size) return SetLastError(ERROR_INVALID_HANDLE), static_cast<UINT>(-1);
    const UINT need = command == RID_HEADER ? sizeof(RAWINPUTHEADER) : g_packets[0].header.dwSize;
    if (!data) return *size = need, 0;
    if (*size < need) return SetLastError(ERROR_INSUFFICIENT_BUFFER), static_cast<UINT>(-1);
    std::memcpy(data, &g_packets[0], need);
    return need;
}
__declspec(noinline) static UINT WINAPI rawBufferStand(RAWINPUT* data, UINT* size, UINT header) {
    if (g_failRaw || header != sizeof(RAWINPUTHEADER) || !size) return SetLastError(ERROR_INVALID_HANDLE), static_cast<UINT>(-1);
    if (!data) return *size = sizeof(RAWINPUT), 0;
    uint8_t* to = reinterpret_cast<uint8_t*>(data);
    UINT count = 0;
    for (; count < g_packetCount; ++count) {
        const UINT bytes = g_packets[count].header.dwSize;
        if (to + bytes > reinterpret_cast<uint8_t*>(data) + *size) break;
        std::memcpy(to, &g_packets[count], bytes);
        to += (bytes + sizeof(void*) - 1) & ~(sizeof(void*) - 1);
    }
    return count;
}
template <class F> static bool lead(const char* dll, const char* name, F* to, F** before = nullptr) {
    void* was = nullptr;
    const bool done = vtest::redirectImport(GetModuleHandleW(nullptr), dll, name, reinterpret_cast<void*>(to), &was);
    if (before) *before = reinterpret_cast<F*>(was);
    return done;
}
static bool pretend() {
    bool all = lead("kernel32.dll", "GetTickCount64", clockStand);
    all &= lead("user32.dll", "GetSystemMetrics", metricsStand, &realMetrics);
    all &= lead("user32.dll", "GetAsyncKeyState", asyncKeyStand) && lead("user32.dll", "GetKeyState", keyStand);
    all &= lead("user32.dll", "GetCursorPos", whereStand) && lead("user32.dll", "SetCursorPos", moveStand) && lead("user32.dll", "ClipCursor", clipStand) && lead("user32.dll", "ShowCursor", showStand);
    all &= lead("user32.dll", "GetRawInputData", rawDataStand) && lead("user32.dll", "GetRawInputBuffer", rawBufferStand);
    return all;
}
static void later(uint64_t ms) { g_clock += ms; }
static void tick(uint32_t what = 0, int vk = 0) {
    if (what) input::blockInput(what);
    if (vk) input::blockKey(vk);
    input::endTick();
}
static void hold(uint32_t what, uint32_t ms = 2000) { input::blockInputFor(what, ms); }
static void free() { tick(), hold(0, 0); }

// ---- the cases ---------------------------------------------------------------------------------------------------------------------------

static bool down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
constexpr int kMouse[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};

static void keys() {
    for (const int vk : {int{'W'}, int{'E'}, int{VK_NUMPAD2}, int{VK_LBUTTON}, int{VK_RBUTTON}, int{VK_MBUTTON}, int{VK_XBUTTON1}, int{VK_XBUTTON2}}) g_keys[vk] = static_cast<SHORT>(0x8000);
    const auto all = [](bool as) { return down('W') == as && down('E') == as && std::all_of(std::begin(kMouse), std::end(kMouse), [&](int vk) { return down(vk) == as; }); };
    const auto ownAll = [] { return input::keyDown('W') && input::keyDown('E') && input::keyDown(VK_LBUTTON) && input::keyDown(VK_XBUTTON2) && !input::keyDown('Q'); };
    check("nothing blocked: the game gets every key", all(true) && !down('Q'));
    input::blockInput(VINCO_BLOCK_KEYBOARD);
    check("a block of a tick counts from its end on", all(true));
    tick();
    check("keyboard: every key and the mouse buttons, too", all(false) && ownAll());
    check("GetKeyState stays as it is under a block of a tick", (GetKeyState('W') & 0x8000) != 0);
    check("kept from the game", input::keptFromGame('W') && input::keptFromGame(VK_INSERT));
    tick();
    check("not asked for again: over with the next tick", all(true) && !input::keptFromGame('W'));
    tick(VINCO_BLOCK_MOUSE);
    check("mouse: the five buttons only", down('W') && std::none_of(std::begin(kMouse), std::end(kMouse), down));
    tick(VINCO_BLOCK_LEFT_CLICK);
    check("press of the left button: this one only", !down(VK_LBUTTON) && down(VK_RBUTTON) && down('W'));
    tick(0, 'E');
    check("a single key, without any other block", !down('E') && down('W') && down(VK_LBUTTON) && input::keptFromGame('E') && !input::keptFromGame('W'));
    tick(VINCO_BLOCK_PAD_NAV, 'E');
    check("wishes add up", !down('E') && down('W'));
    later(499);
    check("ticks stop: still blocked for 499 ms", !down('E'));
    later(1);
    check("and free after 500", down('E'));
    hold(VINCO_BLOCK_KEYBOARD, 300);
    check("a held block counts at once, for GetKeyState, too", all(false) && !(GetKeyState('W') & 0x8000) && !(GetKeyState(VK_LBUTTON) & 0x8000));
    g_toggled[VK_NUMLOCK] = 1;
    check("NumLock is asked past our own detour", input::numLockOn() && !(GetKeyState(VK_NUMLOCK) & 1));
    g_toggled[VK_NUMLOCK] = 0;
    check("and off is off", !input::numLockOn());
    g_toggled[VK_NUMLOCK] = 1;
    later(299);
    check("until its last millisecond", all(false));
    later(1);
    check("it ends by itself", all(true) && (GetKeyState('W') & 0x8000));
    hold(VINCO_BLOCK_MOUSE, 60'000);
    check("held for the mouse: buttons for GetKeyState, keys not", !(GetKeyState(VK_LBUTTON) & 0x8000) && (GetKeyState('W') & 0x8000));
    later(1999);
    check("asked for a minute", !down(VK_LBUTTON));
    later(1);
    check("two seconds at most", down(VK_LBUTTON));
    hold(VINCO_BLOCK_KEYBOARD), hold(0, 100);
    check("nothing to block ends it", all(true));

    g_keys['T'] = 1;  // pressed and up again since the last question
    tick(VINCO_BLOCK_KEYBOARD);
    check("a tap under a block", !GetAsyncKeyState('T'));
    tick();
    check("does not come up after it", !GetAsyncKeyState('T'));

    g_keys[VK_RBUTTON] = 0;
    g_swapped = 1, later(1000);
    check("swapped buttons: the plugin asks for the logical one", input::keyDown(VK_RBUTTON) && !input::keyDown(VK_LBUTTON));  // physically only the left one is down
    g_keys[VK_RBUTTON] = static_cast<SHORT>(0x8000);
    tick(VINCO_BLOCK_LEFT_CLICK);
    check("and the block takes the main one, which the right button is", !down(VK_RBUTTON) && down(VK_LBUTTON));
    g_swapped = 0, later(1000);
    check("asked again after a second", input::keyDown(VK_LBUTTON));
    check("codes that are no keys", !input::keyDown(0) && !input::keyDown(-5) && !input::keyDown(256) && !input::keptFromGame(-1));
    tick(VINCO_BLOCK_KEYBOARD | VINCO_BLOCK_MOUSE, 'E'), hold(VINCO_BLOCK_KEYBOARD);
    input::resetAfterPlugin();
    check("the plugins are gone: so are all blocks", all(true) && !input::keptFromGame('E'));
}

// ---- messages: real ones, to windows that nobody sees ----
struct Fetch {
    const char* name;
    std::function<bool(MSG&)> next;
};
static void messages() {
    const HWND game = CreateWindowExW(0, L"STATIC", L"game", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    const HWND child = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 10, 10, game, nullptr, nullptr, nullptr);
    const HWND dialog = CreateWindowExW(0, L"STATIC", L"dialog", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    const HWND own = CreateWindowExW(0, L"STATIC", L"ours", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, nullptr, nullptr);
    g_game = game, g_ours = own;
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {}
    const Fetch ways[] = {
        {"PeekMessageW", [](MSG& to) { return PeekMessageW(&to, nullptr, 0, 0, PM_REMOVE) != 0; }},
        {"PeekMessageA", [](MSG& to) { return PeekMessageA(&to, nullptr, 0, 0, PM_REMOVE) != 0; }},
        {"GetMessageW", [](MSG& to) { return GetMessageW(&to, nullptr, 0, 0) > 0; }},
        {"GetMessageA", [](MSG& to) { return GetMessageA(&to, nullptr, 0, 0) > 0; }},
    };
    const auto comes = [&](const Fetch& way, HWND to, UINT kind, WPARAM w = 0, LPARAM l = 0) {
        PostMessageW(to, kind, w, l);
        for (MSG got{}; way.next(got);) {
            if (got.hwnd == to && got.message == kind) return 1;
            if (got.hwnd == to && got.message == WM_NULL) return 0;
            std::printf("      a message of Windows itself: 0x%X\n", got.message);
        }
        return -1;
    };
    for (const Fetch& way : ways) {
        const std::string n = std::string(way.name) + ": ";
        free();
        check(n + "nothing blocked", comes(way, game, WM_LBUTTONDOWN) == 1 && comes(way, game, WM_LBUTTONUP) == 1 && comes(way, game, WM_KEYDOWN, 'W') == 1 && comes(way, game, WM_USER + 5) == 1);
        tick(VINCO_BLOCK_KEYBOARD);
        check(n + "a click under a block of a tick does not get through, a key does",
              comes(way, game, WM_LBUTTONDOWN) == 0 && comes(way, child, WM_RBUTTONDOWN) == 0 && comes(way, game, WM_KEYDOWN, 'W') == 1 && comes(way, game, WM_KEYUP, 'W') == 1);
        check(n + "movement and wheel do", comes(way, game, WM_MOUSEMOVE) == 1 && comes(way, game, WM_MOUSEWHEEL, MAKEWPARAM(0, 120)) == 1);
        check(n + "only messages for the game's window and its children", comes(way, dialog, WM_LBUTTONDOWN) == 1 && comes(way, own, WM_LBUTTONDOWN) == 1);
        free();
        check(n + "a release goes the way of its press", comes(way, game, WM_LBUTTONUP) == 0 && comes(way, game, WM_LBUTTONUP) == 1 && comes(way, child, WM_RBUTTONUP) == 0);
        comes(way, game, WM_KEYDOWN, 'S', 0x001F0001);
        hold(VINCO_BLOCK_KEYBOARD);
        check(n + "a held block takes keys, too", comes(way, game, WM_KEYDOWN, 'W', 0x00110001) == 0 && comes(way, game, WM_CHAR, 'w') == 0 && comes(way, game, WM_KEYUP, 'W', 0x00110001) == 0);
        check(n + "but not the release of a key that was down before", comes(way, game, WM_KEYUP, 'S', 0x001F0001) == 1);
        check(n + "Alt+Tab, Alt+F4 and Alt+Enter always work", comes(way, game, WM_SYSKEYDOWN, VK_F4) == 1 && comes(way, game, WM_SYSKEYUP, VK_F4) == 1);
        hold(VINCO_BLOCK_MOUSE);
        check(n + "held for the mouse: movement and wheel are taken", comes(way, game, WM_MOUSEMOVE) == 0 && comes(way, game, WM_MOUSEWHEEL, MAKEWPARAM(0, 120)) == 0 && g_wheel == 0);
        g_game = nullptr;
        check(n + "the game's window is not known yet: every one but ours", comes(way, dialog, WM_MOUSEMOVE) == 0 && comes(way, own, WM_MOUSEMOVE) == 1);
        g_game = game;
        free();
        g_freed = true, g_wheel = 0;
        check(n + "the wheel is ours while the pointer is free", comes(way, game, WM_MOUSEWHEEL, MAKEWPARAM(0, 120)) == 0 && comes(way, game, WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-360))) == 0 && g_wheel == -240,
              number(g_wheel));
        g_freed = false, g_wheel = 0;
        g_overlayThread = GetCurrentThreadId();
        hold(VINCO_BLOCK_MOUSE | VINCO_BLOCK_KEYBOARD);
        check(n + "our own thread gets everything", comes(way, game, WM_LBUTTONDOWN) == 1 && comes(way, game, WM_KEYDOWN, 'W') == 1);
        g_overlayThread = 0;
        free();
    }
    g_freed = true;
    PostMessageW(game, WM_MOUSEWHEEL, MAKEWPARAM(0, 120), 0);
    const bool looked = PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE) && m.message == WM_NULL && PeekMessageA(&m, nullptr, 0, 0, PM_NOREMOVE) && m.message == WM_NULL;
    check("a look that leaves the message there: the same answer, and it does not count", looked && g_wheel == 0);
    check("fetched: it counts once", GetMessageW(&m, nullptr, 0, 0) && m.message == WM_NULL && g_wheel == 120);
    g_freed = false;
    PostQuitMessage(5);
    check("the end of a program stays the end", GetMessageW(&m, nullptr, 0, 0) == 0 && m.message == WM_QUIT && m.wParam == 5);
    check("an empty queue stays empty", !PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE));

    later(1000);
    check("which side a key came from: nobody knows yet", input::keySide(VK_DOWN) == -1);
    comes(ways[0], game, WM_KEYDOWN, VK_DOWN, 0x01500001);
    check("the arrow block", input::keySide(VK_DOWN) == 1);
    comes(ways[2], dialog, WM_KEYDOWN, VK_DOWN, 0x00500001);
    check("the numpad, whatever window it went to", input::keySide(VK_DOWN) == 0);
    later(400);
    check("still known after 400 ms", input::keySide(VK_DOWN) == 0);
    later(1);
    check("not any longer", input::keySide(VK_DOWN) == -1);
    for (const HWND w : {child, game, dialog, own}) DestroyWindow(w);
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {}
}

static void raw() {
    const auto mouse = [](USHORT flags, LONG x, USHORT data = 0) {
        RAWINPUT r{};
        r.header.dwType = RIM_TYPEMOUSE, r.header.dwSize = sizeof(RAWINPUT);
        r.data.mouse.usButtonFlags = flags, r.data.mouse.lLastX = x, r.data.mouse.lLastY = -x, r.data.mouse.usButtonData = data;
        return r;
    };
    const HRAWINPUT any = reinterpret_cast<HRAWINPUT>(uintptr_t{1});
    RAWINPUT got{};
    const auto fetch = [&](UINT command = RID_INPUT) {
        UINT size = sizeof got;
        got = {};
        return GetRawInputData(any, command, &got, &size, sizeof(RAWINPUTHEADER));
    };
    free();
    g_packets[0] = mouse(RI_MOUSE_LEFT_BUTTON_DOWN, 9);
    check("raw input with nothing blocked", fetch() == sizeof(RAWINPUT) && got.data.mouse.lLastX == 9 && got.data.mouse.usButtonFlags == RI_MOUSE_LEFT_BUTTON_DOWN);
    tick(VINCO_BLOCK_MOUSE);
    check("mouse block: no movement and no press", fetch() == sizeof(RAWINPUT) && got.data.mouse.lLastX == 0 && got.data.mouse.lLastY == 0 && got.data.mouse.usButtonFlags == 0);
    free();
    g_packets[0] = mouse(RI_MOUSE_LEFT_BUTTON_UP, 0);
    check("a press that was taken takes its release along", fetch() == sizeof(RAWINPUT) && got.data.mouse.usButtonFlags == 0);
    g_packets[0] = mouse(RI_MOUSE_MIDDLE_BUTTON_DOWN, 0);
    const bool pressed = fetch() && got.data.mouse.usButtonFlags == RI_MOUSE_MIDDLE_BUTTON_DOWN;
    tick(VINCO_BLOCK_MOUSE);
    g_packets[0] = mouse(RI_MOUSE_MIDDLE_BUTTON_UP, 3);
    check("a button that went down before the block comes up in it", pressed && fetch() && got.data.mouse.usButtonFlags == RI_MOUSE_MIDDLE_BUTTON_UP && got.data.mouse.lLastX == 0);
    tick(VINCO_BLOCK_KEYBOARD);
    g_packets[0] = mouse(RI_MOUSE_RIGHT_BUTTON_DOWN, 4);
    check("keyboard block: no button, but the free camera still turns", fetch() && got.data.mouse.usButtonFlags == 0 && got.data.mouse.lLastX == 4);
    RAWINPUT keyboard{};
    keyboard.header.dwType = RIM_TYPEKEYBOARD, keyboard.header.dwSize = sizeof(RAWINPUT), keyboard.data.keyboard.VKey = 'W';
    g_packets[0] = keyboard;
    check("packets of the keyboard are left alone", fetch() && got.data.keyboard.VKey == 'W');
    tick(VINCO_BLOCK_MOUSE);
    g_packets[0] = mouse(0, 5);
    check("only the packet itself, not its head", fetch(RID_HEADER) == sizeof(RAWINPUTHEADER) && got.header.dwType == RIM_TYPEMOUSE);
    UINT size = 3;
    check("too little room: the error of Windows stays", GetRawInputData(any, RID_INPUT, &got, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1) && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    check("asking for the size", GetRawInputData(any, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) == 0 && size == sizeof(RAWINPUT));
    check("no size to read", GetRawInputData(any, RID_INPUT, &got, nullptr, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1));
    g_packets[0] = mouse(0, 5), g_packets[1] = keyboard, g_packets[2] = mouse(RI_MOUSE_WHEEL, 6, 120), g_packetCount = 3;
    RAWINPUT many[4]{};
    size = sizeof many;
    check("several packets at once", GetRawInputBuffer(many, &size, sizeof(RAWINPUTHEADER)) == 3 && many[0].data.mouse.lLastX == 0 && many[1].data.keyboard.VKey == 'W' && many[2].data.mouse.lLastX == 0 &&
                                         many[2].data.mouse.usButtonFlags == 0);
    g_failRaw = 1;
    check("a failing call stays one", GetRawInputBuffer(many, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1) && fetch() == static_cast<UINT>(-1));
    g_failRaw = 0;
    free();
    size = sizeof many;
    check("and free again", GetRawInputBuffer(many, &size, sizeof(RAWINPUTHEADER)) == 3 && many[0].data.mouse.lLastX == 5 && many[2].data.mouse.usButtonFlags == RI_MOUSE_WHEEL);
}

static void pointer() {
    free();
    POINT p{};
    check("the pointer with nothing blocked", GetCursorPos(&p) && p.x == 500 && SetCursorPos(510, 410) && g_at.x == 510 && g_moves == 1);
    check("the game never said whether it wants one", input::pointerWish() == -1 && input::clipWish().calls == 0);
    tick(VINCO_BLOCK_MOUSE);
    GetCursorPos(&p);
    input::real::moveTo(700, 100);  // the player moves it in the menu
    POINT q{}, own{};
    check("mouse block: it stands still for the game", GetCursorPos(&q) && q.x == p.x && q.y == p.y && p.x == 510);
    check("and we see the real one", input::real::pointerAt(&own) && own.x == 700 && own.y == 100);
    check("the game puts it somewhere: only the point moves", SetCursorPos(320, 200) && GetCursorPos(&q) && q.x == 320 && q.y == 200 && g_at.x == 700);
    RECT area{10, 20, 300, 400};
    check("its wish for a clip is noted, not done", ClipCursor(&area) && !g_clipped && input::clipWish().calls == 1 && input::clipWish().confined && !input::clipWish().reached && input::clipWish().area.right == 300);
    const int counter = g_shown;
    check("its wish for a pointer, too", ShowCursor(FALSE) == -1 && input::pointerWish() == 0 && ShowCursor(TRUE) == 1 && input::pointerWish() == 1 && g_shown == counter);
    check("we reach the real functions", input::real::clip(&area) && g_clipped && input::real::clip(nullptr) && !g_clipped && input::real::show(TRUE) == counter + 1 && input::real::show(FALSE) == counter);
    free();
    check("after the block the pointer is where the game thinks it is", GetCursorPos(&q) && q.x == 320 && g_at.x == 320 && g_at.y == 200);
    check("and free from then on", (g_at = {1, 2}, GetCursorPos(&q)) && q.x == 1);
    check("a clip and the counter work again", ClipCursor(nullptr) && input::clipWish().reached && !input::clipWish().confined && ShowCursor(FALSE) == counter - 1 && ShowCursor(TRUE) == counter);
}

struct StandPad {
    HMODULE module = nullptr;
    void (*set)(int, bool, const XINPUT_GAMEPAD*) = nullptr;
    int (*asked)(int) = nullptr;
    DWORD(WINAPI* state)(DWORD, XINPUT_STATE*) = nullptr;
};
template <class F> static void find(HMODULE module, const char* name, F& to) { to = reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(module, name))); }
static StandPad padStand(const std::wstring& path) {
    StandPad p;
    p.module = LoadLibraryW(path.c_str());
    if (p.module) find(p.module, "standPad", p.set), find(p.module, "standAsked", p.asked), find(p.module, "XInputGetState", p.state);
    return p;
}

static void pads(const StandPad& stand) {
    free();
    later(5000);
    input::pads(), input::pads(), input::pads();
    XINPUT_GAMEPAD pad{};
    pad.wButtons = XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_START, pad.bRightTrigger = 200, pad.sThumbLX = 9000;
    stand.set(2, true, &pad);
    later(2100);
    input::Pads p{};
    for (int i = 0; i < 8 && !p.buttons; ++i) p = input::pads(), later(600);  // empty places are asked one after the other
    check("a pad is found and read", p.buttons == pad.wButtons && p.rightTrigger && !p.leftTrigger && p.leftX == 9000 && !p.leftY && !p.rightX && !p.rightY, number(p.buttons));
    check("one line when it comes", said("pad 3 of Windows (XInput) is there") == 1);
    const int before = stand.asked(2), empty = stand.asked(0) + stand.asked(1) + stand.asked(3);
    for (int i = 0; i < 100; ++i) input::pads();
    check("a pad that is there is asked in each tick, an empty place is not", stand.asked(2) - before == 100 && stand.asked(0) + stand.asked(1) + stand.asked(3) - empty <= 1,
          number(stand.asked(0) + stand.asked(1) + stand.asked(3) - empty));
    XINPUT_STATE s{};
    check("the game reads it with nothing blocked", stand.state(2, &s) == ERROR_SUCCESS && s.Gamepad.wButtons == pad.wButtons && s.dwPacketNumber == 7);
    tick(VINCO_BLOCK_PAD_NAV);
    check("navigation blocked: A and up are gone, Start, stick and trigger stay",
          stand.state(2, &s) == ERROR_SUCCESS && s.Gamepad.wButtons == XINPUT_GAMEPAD_START && s.Gamepad.bRightTrigger == 200 && s.Gamepad.sThumbLX == 9000);
    check("plugins still see everything", input::pads().buttons == pad.wButtons);
    tick(VINCO_BLOCK_PAD_DPAD_UP);
    check("only up blocked", stand.state(2, &s) == ERROR_SUCCESS && s.Gamepad.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_START));
    check("errors stay errors", stand.state(0, &s) == ERROR_DEVICE_NOT_CONNECTED && stand.state(9, &s) == ERROR_BAD_ARGUMENTS && stand.state(2, nullptr) == ERROR_BAD_ARGUMENTS);
    stand.set(2, false, nullptr);
    p = input::pads();
    check("gone: nothing pressed, one line", !p.buttons && !p.rightTrigger && said("pad 3 of Windows (XInput) is gone") == 1);
    free();
}

// Its owner lets its XInput go, as a layer does when it ends its pads. It has to stay for us: the way past our detour leads into it, and where
// the detour was refused we call it directly.
static void letGo(const StandPad& stand) {
    free();
    for (int i = 0; i < 50 && GetModuleHandleW(L"xinput1_4.dll"); ++i) FreeLibrary(stand.module);
    if (!check("the layer lets its XInput go: it stays", GetModuleHandleW(L"xinput1_4.dll") == stand.module)) return;  // everything below would run into nothing
    XINPUT_GAMEPAD pad{};
    pad.wButtons = XINPUT_GAMEPAD_X;
    stand.set(1, true, &pad);
    input::Pads p{};
    for (int i = 0; i < 12 && !p.buttons; ++i) later(600), p = input::pads();
    check("and pads are still read", p.buttons == XINPUT_GAMEPAD_X, number(p.buttons));
    stand.set(1, false, nullptr);
}

struct StandSdl {
    HMODULE module = nullptr;
    bool (*button)(void*, int) = nullptr;
    int16_t (*axis)(void*, int) = nullptr;
    void (*setButton)(int, bool) = nullptr;
    void (*setAxis)(int, int16_t) = nullptr;
    explicit StandSdl(const std::wstring& path) : module(LoadLibraryW(path.c_str())) {
        if (module) find(module, "SDL_GetGamepadButton", button), find(module, "SDL_GetGamepadAxis", axis), find(module, "standButton", setButton), find(module, "standAxis", setAxis);
    }
};
static void triggerOfShots(const StandPad& stand) {  // limitShots: who holds the trigger, and holding it on
    free();
    later(5000);
    g_keys[VK_LBUTTON] = 0;
    check("trigger: nobody", !input::triggerHeld());
    input::holdTrigger(true), input::holdTrigger(false);
    g_keys[VK_LBUTTON] = static_cast<SHORT>(0x8000);
    check("trigger: the mouse", input::triggerHeld());
    check("mouse: it cannot be held on", !input::canHoldTrigger());
    g_keys[VK_LBUTTON] = 0;
    input::holdTrigger(true);
    check("mouse: and is not", !input::triggerHeld());

    XINPUT_GAMEPAD pad{};
    XINPUT_STATE s{};
    pad.bRightTrigger = 200, stand.set(1, true, &pad);
    check("trigger: a pad, read by the game", stand.state(1, &s) == ERROR_SUCCESS && s.Gamepad.bRightTrigger == 200 && input::triggerHeld());
    pad.bRightTrigger = 0, stand.set(1, true, &pad), stand.state(1, &s);
    check("trigger: let go", !input::triggerHeld() && s.Gamepad.bRightTrigger == 0);
    input::holdTrigger(true), stand.state(1, &s);
    check("pad: held on for the game, not for us", s.Gamepad.bRightTrigger == 255 && !input::triggerHeld() && input::canHoldTrigger());
    input::holdTrigger(false), stand.state(1, &s);
    check("pad: and let go", s.Gamepad.bRightTrigger == 0);
    g_freed = true, input::holdTrigger(true), g_freed = false, stand.state(1, &s);
    check("pad: not with the pointer in the menu", s.Gamepad.bRightTrigger == 0);
    input::holdTrigger(true), stand.state(1, &s);
    const bool held = s.Gamepad.bRightTrigger == 255;
    for (int i = 0; i < 40 && s.Gamepad.bRightTrigger; ++i) Sleep(100), stand.state(1, &s);
    check("pad: nobody lets go: Windows' clock does", held && s.Gamepad.bRightTrigger == 0);
    stand.set(1, false, nullptr);
    free();
}

static void sdl(const std::wstring& path, const std::wstring& folder) {
    int pad = 0;
    later(2000);
    input::pads();  // looks for it, and it is not there
    const auto layer = [&](StandSdl& s) {  // reads a pad as the layer does
        for (int b = 0; b < 15; ++b) s.button(&pad, b);
        for (int a = 0; a < 6; ++a) s.axis(&pad, a);
    };
    const auto works = [&](StandSdl& s, const std::string& when) {
        s.setButton(0, true), s.setButton(11, true), s.setButton(6, true), s.setAxis(4, 32767);
        layer(s);
        input::Pads p = input::pads();
        check(when + ": its answers are heard", p.buttons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_START) && p.leftTrigger && !p.rightTrigger, number(p.buttons));
        tick(VINCO_BLOCK_PAD_NAV);
        check(when + ": a block takes A and up, Start and the trigger stay", !s.button(&pad, 0) && !s.button(&pad, 11) && s.button(&pad, 6) && s.axis(&pad, 4) == 32767);
        p = input::pads();
        check(when + ": plugins still see them", (p.buttons & XINPUT_GAMEPAD_A) != 0);
        free();
        check(when + ": free again", s.button(&pad, 0) && s.button(&pad, 11));
        s.setButton(0, false), s.setButton(11, false), s.setButton(6, false), s.setAxis(4, 0);
        layer(s);
        check(when + ": and up again", input::pads().buttons == 0 && !input::pads().leftTrigger);
    };
    {
        StandSdl s(path);
        if (!check("the stand-in SDL3.dll is there", s.button && s.axis && s.setButton && s.setAxis)) return;
        const void* const target = reinterpret_cast<const void*>(s.button);
        uint8_t first[8], now[8];
        std::memcpy(first, target, 8);
        later(1999);
        input::pads();
        std::memcpy(now, target, 8);
        check("not looked for in every tick", !std::memcmp(first, now, 8));
        later(1);
        input::pads();
        std::memcpy(now, target, 8);
        check("found after two seconds, a commit of its own", std::memcmp(first, now, 8) != 0 && said("SDL_GetGamepadButton, SDL_GetGamepadAxis") == 1);
        works(s, "SDL");
        check("one line when the pad comes", said("pad 1 of the layer (SDL) is there") == 1);
        later(2000);
        input::pads();
        check("the same module: nothing is set anew", said("SDL_GetGamepadButton, SDL_GetGamepadAxis") == 1);
        check("a second without a reading: gone, one line", said("pad 1 of the layer (SDL) is gone") == 1);
        while (GetModuleHandleW(L"SDL3.dll")) FreeLibrary(s.module);
    }
    later(500);
    StandSdl again(path);  // between two looks: nobody saw it go
    later(2000);
    input::pads();
    check("unloaded and loaded again: set anew", said("SDL_GetGamepadButton, SDL_GetGamepadAxis") == 2);
    works(again, "loaded again");
    while (GetModuleHandleW(L"SDL3.dll")) FreeLibrary(again.module);
    later(2100);
    input::pads();
    check("gone: nothing is touched", input::pads().buttons == 0);
    std::error_code e;
    const std::filesystem::path other = std::filesystem::path(folder) / "SDL3.dll";
    std::filesystem::copy_file(path, other, std::filesystem::copy_options::overwrite_existing, e);
    StandSdl elsewhere(other.wstring());
    later(2100);
    input::pads();
    works(elsewhere, "from another folder");
    check("none of it failed", said("has no detour") == 0 && said("stays off") == 0);
}

static void costs() {
    free();
    input::resetAfterPlugin();
    const auto each = [](const auto& what) {
        double best = 1e9;
        for (int run = 0; run < 15; ++run) {
            const auto from = std::chrono::steady_clock::now();
            for (int i = 0; i < 100'000; ++i) what();
            best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - from).count() / 100'000);
        }
        return best;
    };
    volatile SHORT sink = 0;
    POINT p;
    const double key = each([&] { sink = GetAsyncKeyState('Q'); }), where = each([&] { GetCursorPos(&p); });
    std::printf("      with nothing blocked: a key %.1f ns, the pointer %.1f ns, the pretended function included\n", key, where);
    check("a detour with nothing blocked stays under 50 ns", !g_times || (key < 50 && where < 50), number(key) + " " + number(where));
}

// ---- the variants ------------------------------------------------------------------------------------------------------------------------

static const char* const kNames[] = {"GetAsyncKeyState", "GetKeyState", "PeekMessageW", "PeekMessageA", "GetMessageW", "GetMessageA", "GetRawInputData", "GetRawInputBuffer",
                                     "GetCursorPos", "SetCursorPos", "ClipCursor", "ShowCursor", "XInputGetState"};

static void pretended(const std::wstring& sdlPath, const std::wstring& padPath, const std::wstring& folder) {
    if (!check("keys, raw input, pointer and clock are pretended", pretend())) return;
    const StandPad stand = padStand(padPath);
    if (!check("the stand-in pad is there", stand.set && stand.asked && stand.state)) return;
    // Before anything is set, and while it is set: threads of the layer ask all the time.
    g_keys['K'] = static_cast<SHORT>(0x8000);
    check("our own questions work before start()", !input::keyDown(VK_F24) && input::keySide('K') == -1);
    std::atomic<bool> stop{false}, wrong{false};
    std::vector<std::thread> layer;
    for (int i = 0; i < 3; ++i)
        layer.emplace_back([&] {
            MSG m;
            XINPUT_STATE s;
            POINT p;
            while (!stop) {
                if (!down('K') || down('J') || !(GetKeyState('K') & 0x8000) || !GetCursorPos(&p) || p.x != 500) wrong = true;
                PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);
                if (stand.state(1, &s) != ERROR_DEVICE_NOT_CONNECTED) wrong = true;
            }
        });
    Sleep(50);
    input::start();
    check("start() switches nothing on, that is the core's work", detours().list().find("\ton\t") == std::string::npos && said("switched on") == 0);
    Sleep(50);
    const int failed = detours().commit();
    Sleep(100);
    stop = true;
    for (std::thread& t : layer) t.join();
    check("they are set while threads run through them", failed == 0 && !wrong);
    const std::string list = detours().list();
    bool all = true;
    for (const char* name : kNames) all &= list.find(std::string(name) + "\ton\t") != std::string::npos;
    check("all 13, in one go", all && detourSummary(list) == "13 of 13 on" && said("13 switched on, 0 off, all threads stopped 1 time,") == 1, detourSummary(list));
    input::start();
    check("a second start does nothing", detourSummary(detours().list()) == "13 of 13 on");
    tick();
    check("nothing is missing", said("has no detour") == 0);
    keys(), messages(), raw(), pointer(), pads(stand), triggerOfShots(stand), sdl(sdlPath, folder), costs(), letGo(stand);
}

static void refused(const std::wstring& padPath) {
    if (!check("pretended", pretend())) return;
    const StandPad stand = padStand(padPath);
    // Somebody was there first: so the detour of the input side is refused.
    static void* taken[2];
    const auto other = +[]() -> DWORD { return 0; };
    detours().prepare({"in the way 1", reinterpret_cast<void*>(::ShowCursor), reinterpret_cast<void*>(other), &taken[0]});
    detours().prepare({"in the way 2", reinterpret_cast<void*>(stand.state), reinterpret_cast<void*>(other), &taken[1]});
    input::start();
    detours().commit();
    tick(), tick();
    check("refused: one line each says what will not work", said("input: ShowCursor has no detour: a pointer may stay") == 1 && said("input: XInputGetState has no detour: pads work in the menu") == 1 && said("has no detour") == 2);
    g_keys['W'] = static_cast<SHORT>(0x8000);
    tick(VINCO_BLOCK_KEYBOARD);
    check("everything else works", !down('W') && input::keyDown('W'));
    XINPUT_GAMEPAD pad{};
    pad.wButtons = XINPUT_GAMEPAD_B;
    stand.set(0, true, &pad);
    check("pads can still be read", input::pads().buttons == XINPUT_GAMEPAD_B);
    check("and the pointer's counter, too", input::real::show(TRUE) == 1);
    stand.set(0, false, nullptr);
    letGo(stand);
}

static void real() {
    const SHORT num = GetKeyState(VK_NUMLOCK);
    input::start();
    check("on the functions of Windows themselves", detours().commit() == 0 && detourSummary(detours().list()) == "13 of 13 on", detourSummary(detours().list()));
    tick();
    MSG m{};
    PostThreadMessageW(GetCurrentThreadId(), WM_USER, 1, 2);
    check("messages", PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE) && m.message == WM_USER && (PostThreadMessageW(GetCurrentThreadId(), WM_USER, 3, 4), GetMessageA(&m, nullptr, 0, 0)) && m.wParam == 3);
    check("keys", !(GetAsyncKeyState(VK_F24) & 0x8000) && GetKeyState(VK_NUMLOCK) == num && input::numLockOn() == ((num & 1) != 0) && !input::keyDown(VK_F24));
    tick(VINCO_BLOCK_KEYBOARD);
    check("a block", !GetAsyncKeyState('W') && input::keptFromGame('W'));
    UINT size = 0;
    check("raw input", GetRawInputData(nullptr, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) == static_cast<UINT>(-1) && GetRawInputBuffer(nullptr, &size, sizeof(RAWINPUTHEADER)) == 0);
    // This desktop is not the one the player sees: the pointer there stays where it is.
    POINT p{}, own{};
    const BOOL theirs = GetCursorPos(&p), direct = input::real::pointerAt(&own);
    check("the pointer", theirs == direct && p.x == own.x && p.y == own.y);
    XINPUT_STATE s{};
    const HMODULE xinput = GetModuleHandleW(L"xinput1_4.dll");
    decltype(&::XInputGetState) state = nullptr;
    if (xinput) find(xinput, "XInputGetState", state);
    const DWORD answer = state ? state(0, &s) : 99;
    check("the real XInput was loaded and answers", answer == ERROR_SUCCESS || answer == ERROR_DEVICE_NOT_CONNECTED, number(answer));
    input::pads();
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 4) return std::puts("inputhooktest <SDL3.dll> <xinput1_4.dll> <empty folder> [--times]"), 2;
    std::wstring variant;
    for (int i = 4; i < argc; ++i) {
        if (!wcscmp(argv[i], L"--times")) g_times = true;
        else variant = argv[i];
    }
    if (!variant.empty()) {
        if (variant == L"pretended") pretended(argv[1], argv[2], argv[3]);
        if (variant == L"refused") refused(argv[2]);
        if (variant == L"real") real();
        const int result = vtest::finish("inputhooktest " + std::string(variant == L"real" ? "real" : variant == L"refused" ? "refused" : "pretended"));
        if (result)
            for (const std::string& l : g_lines) std::printf("log   %s\n", l.c_str());
        std::fflush(stdout);
        TerminateProcess(GetCurrentProcess(), static_cast<UINT>(result));  // the detours stay on: nothing may be taken down below them
    }
    std::wstring desktop = L"vinco-inputhooktest-" + std::to_wstring(GetCurrentProcessId());
    const HDESK own = CreateDesktopW(desktop.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (check("a desktop of its own", own != nullptr, number(GetLastError()))) {
        for (const wchar_t* one : {L"pretended", L"refused", L"real"}) {
            wchar_t self[MAX_PATH];
            GetModuleFileNameW(nullptr, self, MAX_PATH);
            std::wstring line = L"\"" + std::wstring(self) + L"\" \"" + argv[1] + L"\" \"" + argv[2] + L"\" \"" + argv[3] + L"\" " + one + (g_times ? L" --times" : L"");
            STARTUPINFOW s{};
            s.cb = sizeof s, s.lpDesktop = desktop.data(), s.dwFlags = STARTF_USESTDHANDLES;
            DuplicateHandle(GetCurrentProcess(), GetStdHandle(STD_OUTPUT_HANDLE), GetCurrentProcess(), &s.hStdOutput, 0, TRUE, DUPLICATE_SAME_ACCESS);
            s.hStdError = s.hStdOutput;
            PROCESS_INFORMATION p{};
            DWORD code = 99;
            std::fflush(stdout);
            if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &s, &p)) {
                if (WaitForSingleObject(p.hProcess, 120'000) != WAIT_OBJECT_0) TerminateProcess(p.hProcess, 98);
                WaitForSingleObject(p.hProcess, INFINITE);
                GetExitCodeProcess(p.hProcess, &code);
                CloseHandle(p.hProcess), CloseHandle(p.hThread);
            }
            CloseHandle(s.hStdOutput);
            check(one[0] == L'p' ? "with a pretended player" : !wcscmp(one, L"real") ? "on the functions of Windows" : "with refused detours", code == 0, number(code));
        }
        CloseDesktop(own);
    }
    return vtest::finish("inputhooktest");
}

#endif
