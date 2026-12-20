// Input: ViceHook's own view of the keyboard, mouse and pads (XInput, and since 2026-12-13 the SDL 3 pads larp
// reads, PlayStation pads included; ViceHook 0.9.0), and keeping them
// from the game while a plugin asks (blockGameInput).
//
// VIctory feeds the game's pad from GetAsyncKeyState (keyboard bindings) and
// XInputGetState (Xbox pads), both called in this process. While blocked,
// those answer "nothing pressed" (all keys; the pad's d-pad, A and B) to every
// caller but ViceHook, which calls the originals.
#define VICEHOOK_BUILDING
#include <windows.h>
#include <xinput.h>

#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <cstring>

#include "MinHook.h"
#include "core.h"
#include "../sdk/inc/main.h"

namespace {

using KeyFn = SHORT(WINAPI*)(int);
using CursorPosFn = BOOL(WINAPI*)(LPPOINT);
using SetCursorPosFn = BOOL(WINAPI*)(int, int);
using ClipCursorFn = BOOL(WINAPI*)(const RECT*);
using ShowCursorFn = int(WINAPI*)(BOOL);
using PadFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
using RawInputDataFn = UINT(WINAPI*)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
using RawInputBufferFn = UINT(WINAPI*)(PRAWINPUT, PUINT, UINT);
KeyFn g_key = GetAsyncKeyState;  // the original once hooked
CursorPosFn g_cursorPos = GetCursorPos;
SetCursorPosFn g_setCursorPos = SetCursorPos;
ClipCursorFn g_clipCursor = ClipCursor;
ShowCursorFn g_showCursor = ShowCursor;
PadFn g_pad;  // the original XInputGetState, or null without XInput
RawInputDataFn g_rawInputData = GetRawInputData;
RawInputBufferFn g_rawInputBuffer = GetRawInputBuffer;
// Mouse look while VH_BLOCK_MOUSE: the game must see a cursor that does not move, or its
// camera keeps turning (camera delta = cursor - the point it last warped to). The frozen
// point is the last SetCursorPos target of the game (its re-centre point), else the
// position at the first read; when the block ends the real cursor is put back there, so
// the first unblocked read has no jump either.
POINT g_frozenCursor{};
bool g_frozenCursorValid = false;

std::atomic<uint32_t> g_block;
std::atomic<ULONGLONG> g_blockAt;
uint32_t g_blockNext;  // asked during the current tick
// Single keys kept from the game (blockGameKey, 2026-12-11: the phone key while playing a borrowed ped). A 256-bit
// mask per frame, copied at the end of the tick like g_block and lapsing the same way.
std::atomic<uint64_t> g_keyMask[4];
uint64_t g_keyMaskNext[4];

// 0.8.3: X, Y and the shoulders too - a plugin's menu driven by the pad (VINCO) uses them while it is open
constexpr WORD kPadNav = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT |
                         XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X |
                         XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;

bool blocked(uint32_t what) {
    // A block lapses when ticks stop (pause menu, loading): never strand the player.
    return (g_block.load(std::memory_order_relaxed) & what) && GetTickCount64() - g_blockAt.load() < 500;
}

bool isMouseButton(int vk) {
    return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON ||
           vk == VK_XBUTTON1 || vk == VK_XBUTTON2;
}

bool keyBlocked(int vk) {
    if (vk < 0 || vk > 255) return false;
    return (g_keyMask[vk >> 6].load(std::memory_order_relaxed) >> (vk & 63) & 1) && GetTickCount64() - g_blockAt.load() < 500;
}

SHORT WINAPI hkKey(int vk) {
    if (blocked(VH_BLOCK_KEYBOARD)) return 0;
    if (keyBlocked(vk)) return 0;
    if (isMouseButton(vk) && blocked(VH_BLOCK_MOUSE)) return 0;
    if (vk == VK_LBUTTON && blocked(VH_BLOCK_LEFT_CLICK)) return 0;
    return g_key(vk);
}

BOOL WINAPI hkGetCursorPos(LPPOINT point) {
    if (!point) return FALSE;
    if (blocked(VH_BLOCK_MOUSE)) {
        if (!g_frozenCursorValid) {
            if (!g_cursorPos(point)) return FALSE;
            g_frozenCursor = *point;
            g_frozenCursorValid = true;
        }
        *point = g_frozenCursor;
        return TRUE;
    }
    if (g_frozenCursorValid) {
        // Block just ended (menu closed): put the real cursor back where the game left it.
        g_frozenCursorValid = false;
        g_setCursorPos(g_frozenCursor.x, g_frozenCursor.y);
        *point = g_frozenCursor;
        return TRUE;
    }
    return g_cursorPos(point);
}

BOOL WINAPI hkSetCursorPos(int x, int y) {
    if (blocked(VH_BLOCK_MOUSE)) {
        // The game re-centres: report that point from now on (zero delta), but leave the
        // real cursor with the menu.
        g_frozenCursor = POINT{x, y};
        g_frozenCursorValid = true;
        return TRUE;
    }
    return g_setCursorPos(x, y);
}

BOOL WINAPI hkClipCursor(const RECT* rect) {
    if (blocked(VH_BLOCK_MOUSE)) return TRUE;
    return g_clipCursor(rect);
}

// What the game last asked ShowCursor for (1 shown, 0 hidden, -1 not seen yet). While the menu blocks the mouse
// the game's calls do not reach Windows; the overlay reads this after closing to put the game's own state back
// (a cursor left on the game image after closing the menu, until an Alt+Tab).
std::atomic<int> g_gameCursorWish{-1};

int WINAPI hkShowCursor(BOOL show) {
    if (blocked(VH_BLOCK_MOUSE)) {
        g_gameCursorWish.store(show ? 1 : 0, std::memory_order_relaxed);
        return show ? 1 : -1; // report the desired state without changing the display counter
    }
    const int count = g_showCursor(show);
    g_gameCursorWish.store(count >= 0 ? 1 : 0, std::memory_order_relaxed);
    return count;
}

// VIctory/GTA may consume mouse movement through Raw Input instead of the
// legacy GetCursorPos/GetAsyncKeyState APIs. Keep the packets intact for the
// menu's real cursor polling, but zero mouse motion and buttons before the
// game sees them. Keyboard RAWINPUT packets are never modified.
void suppressRawMouse(PRAWINPUT raw, UINT packetBytes) {
    if (!raw || packetBytes < sizeof(RAWINPUTHEADER) || raw->header.dwType != RIM_TYPEMOUSE ||
        raw->header.dwSize > packetBytes || raw->header.dwSize < offsetof(RAWINPUT, data) + sizeof(RAWMOUSE))
        return;

    raw->data.mouse.usFlags = MOUSE_MOVE_RELATIVE;
    raw->data.mouse.usButtonFlags = 0;
    raw->data.mouse.usButtonData = 0;
    raw->data.mouse.ulRawButtons = 0;
    raw->data.mouse.lLastX = 0;
    raw->data.mouse.lLastY = 0;
}

// VH_BLOCK_LEFT_CLICK: drop only the left button's press. The release always passes, so a button held down before
// the block started is never left "stuck" in the game.
void suppressRawLeftDown(PRAWINPUT raw, UINT packetBytes) {
    if (!raw || packetBytes < sizeof(RAWINPUTHEADER) || raw->header.dwType != RIM_TYPEMOUSE ||
        raw->header.dwSize > packetBytes || raw->header.dwSize < offsetof(RAWINPUT, data) + sizeof(RAWMOUSE))
        return;
    raw->data.mouse.usButtonFlags &= static_cast<USHORT>(~RI_MOUSE_LEFT_BUTTON_DOWN);
    raw->data.mouse.ulRawButtons &= ~1ul;
}

UINT WINAPI hkGetRawInputData(HRAWINPUT input, UINT command, LPVOID data, PUINT size, UINT headerSize) {
    const UINT capacity = size ? *size : 0;
    const UINT result = g_rawInputData(input, command, data, size, headerSize);
    if (blocked(VH_BLOCK_MOUSE) && command == RID_INPUT && data && result != static_cast<UINT>(-1) &&
        result >= sizeof(RAWINPUTHEADER) && result <= capacity)
        suppressRawMouse(static_cast<PRAWINPUT>(data), result);
    else if (blocked(VH_BLOCK_LEFT_CLICK) && command == RID_INPUT && data && result != static_cast<UINT>(-1) &&
             result >= sizeof(RAWINPUTHEADER) && result <= capacity)
        suppressRawLeftDown(static_cast<PRAWINPUT>(data), result);
    return result;
}

UINT WINAPI hkGetRawInputBuffer(PRAWINPUT data, PUINT size, UINT headerSize) {
    const UINT capacity = size ? *size : 0;
    const UINT count = g_rawInputBuffer(data, size, headerSize);
    const bool all = blocked(VH_BLOCK_MOUSE), left = !all && blocked(VH_BLOCK_LEFT_CLICK);
    if ((!all && !left) || !data || !size || count == static_cast<UINT>(-1) || count == 0 ||
        capacity < sizeof(RAWINPUTHEADER))
        return count;

    BYTE* cursor = reinterpret_cast<BYTE*>(data);
    UINT remaining = capacity;
    for (UINT i = 0; i < count; ++i) {
        if (remaining < sizeof(RAWINPUTHEADER)) break;
        auto* raw = reinterpret_cast<PRAWINPUT>(cursor);
        const UINT packetBytes = raw->header.dwSize;
        if (packetBytes < sizeof(RAWINPUTHEADER) || packetBytes > remaining) break;
        if (all) suppressRawMouse(raw, packetBytes);
        else suppressRawLeftDown(raw, packetBytes);

        const std::size_t alignedBytes = (static_cast<std::size_t>(packetBytes) + sizeof(ULONG_PTR) - 1) &
                                    ~(sizeof(ULONG_PTR) - 1);
        if (alignedBytes > remaining) break;
        cursor += alignedBytes;
        remaining -= static_cast<UINT>(alignedBytes);
    }
    return count;
}

DWORD WINAPI hkPad(DWORD slot, XINPUT_STATE* state) {
    DWORD r = g_pad(slot, state);
    if (r == ERROR_SUCCESS && state && blocked(VH_BLOCK_PAD_NAV)) state->Gamepad.wButtons &= ~kPadNav;
    if (r == ERROR_SUCCESS && state && blocked(VH_BLOCK_PAD_DPAD_UP)) state->Gamepad.wButtons &= ~XINPUT_GAMEPAD_DPAD_UP;
    return r;
}

// The original is stored before the hook goes live: the layer's own threads may call the target (larp polls
// SDL_GetGamepadButton all the time) the moment it is enabled, and the detour calls through *original.
// (ViceHook 0.9.0, 2026-12-13)
template <typename F>
bool hook(void* target, void* detour, F* original, const char* name) {
    if (!target) return noteHook(name, nullptr, false), false;
    void* tramp = nullptr;
    if (MH_CreateHook(target, detour, &tramp) != MH_OK) return noteHook(name, target, false), false;
    F before = *original;
    *original = reinterpret_cast<F>(tramp);
    if (MH_EnableHook(target) != MH_OK) {
        *original = before;
        MH_RemoveHook(target);
        return noteHook(name, target, false), false;
    }
    noteHook(name, target, true);
    return true;
}

// ---------------------------------------------------------------------------
// SDL 3, when the layer has it loaded (larp and its forks, Nerr: bin\SDL3.dll).
// ViceHook makes no SDL calls of its own. Every SDL gamepad call takes SDL's
// joystick lock, and the layer's input thread can hold that lock for a long
// time: under Nerr, while a Bluetooth DualSense dropped ("read failed"), a read
// from the script thread waited on it, the game's frame waited on the script
// thread, and the title's watchdog ended the game 20 s later. So ViceHook hooks
// the two functions the layer reads its pads with, SDL_GetGamepadButton and
// SDL_GetGamepadAxis, keeps what the layer read, and plugins get each pad as the
// layer last saw it. A pad the layer stops reading (unplugged, SDL shut down) is
// left out after kSdlStaleMs. Without SDL3.dll (VIctory, darner) none of this runs.
// ---------------------------------------------------------------------------
enum : int { kSdlSouth, kSdlEast, kSdlWest, kSdlNorth, kSdlBack, kSdlGuide, kSdlStart, kSdlLeftStick,
             kSdlRightStick, kSdlLeftShoulder, kSdlRightShoulder, kSdlUp, kSdlDown, kSdlLeft, kSdlRight };
enum : int { kSdlLeftX, kSdlLeftY, kSdlRightX, kSdlRightY, kSdlLeftTrigger, kSdlRightTrigger, kSdlAxes };
const struct { int sdl; WORD bit; } kSdlButtons[] = {
    {kSdlSouth, XINPUT_GAMEPAD_A},       {kSdlEast, XINPUT_GAMEPAD_B},
    {kSdlWest, XINPUT_GAMEPAD_X},        {kSdlNorth, XINPUT_GAMEPAD_Y},
    {kSdlBack, XINPUT_GAMEPAD_BACK},     {kSdlStart, XINPUT_GAMEPAD_START},
    {kSdlLeftStick, XINPUT_GAMEPAD_LEFT_THUMB}, {kSdlRightStick, XINPUT_GAMEPAD_RIGHT_THUMB},
    {kSdlLeftShoulder, XINPUT_GAMEPAD_LEFT_SHOULDER}, {kSdlRightShoulder, XINPUT_GAMEPAD_RIGHT_SHOULDER},
    {kSdlUp, XINPUT_GAMEPAD_DPAD_UP},    {kSdlDown, XINPUT_GAMEPAD_DPAD_DOWN},
    {kSdlLeft, XINPUT_GAMEPAD_DPAD_LEFT}, {kSdlRight, XINPUT_GAMEPAD_DPAD_RIGHT},
};

using SdlButtonFn = bool(__cdecl*)(void*, int);
using SdlAxisFn = int16_t(__cdecl*)(void*, int);
SdlButtonFn g_sdlButton;  // the originals' trampolines, called only from the detours (the layer's threads)
SdlAxisFn g_sdlAxis;
HMODULE g_sdlMod;      // the SDL3.dll hooked; another handle (the layer reloaded SDL) is hooked again
void* g_sdlTarget[2];  // the hooked SDL_GetGamepadButton, SDL_GetGamepadAxis
ULONGLONG g_sdlLook;   // next look for SDL3.dll

// What the layer last read from each of its pads. Written by the layer's threads (in the detours), read by the
// script thread: atomics only, no lock, so neither side can ever wait on the other.
constexpr int kSdlMax = 8;
constexpr ULONGLONG kSdlStaleMs = 1000;    // not read for this long: left out
constexpr ULONGLONG kSdlReuseMs = 5000;    // not read for this long: the slot can take another pad
struct SdlSeen {
    std::atomic<void*> pad;
    std::atomic<uint32_t> buttons;  // bit b: SDL button b down
    std::atomic<int16_t> axes[kSdlAxes];
    std::atomic<ULONGLONG> at;  // GetTickCount64 of the layer's last read
};
SdlSeen g_sdlSeen[kSdlMax];  // static storage: all zero at start
bool g_sdlLive[kSdlMax];     // script thread only: for the log

SdlSeen* sdlSlot(void* pad, ULONGLONG now) {
    if (!pad) return nullptr;
    for (auto& s : g_sdlSeen)
        if (s.pad.load(std::memory_order_relaxed) == pad) return &s;
    for (auto& s : g_sdlSeen) {  // a new pad: an empty slot, or one no pad was read through for a while
        void* old = s.pad.load(std::memory_order_relaxed);
        ULONGLONG at = s.at.load(std::memory_order_relaxed);
        if (old && (at >= now || now - at < kSdlReuseMs)) continue;
        if (!s.pad.compare_exchange_strong(old, pad)) continue;
        s.buttons.store(0, std::memory_order_relaxed);
        for (auto& a : s.axes) a.store(0, std::memory_order_relaxed);
        return &s;
    }
    return nullptr;  // more than kSdlMax pads: the rest still reach the game, just not plugins
}

bool sdlNav(int b) {
    return b == kSdlSouth || b == kSdlEast || b == kSdlWest || b == kSdlNorth || b == kSdlLeftShoulder ||
           b == kSdlRightShoulder || (b >= kSdlUp && b <= kSdlRight);
}

bool __cdecl hkSdlButton(void* pad, int b) {
    bool down = g_sdlButton(pad, b);
    if (b >= 0 && b < 32) {
        ULONGLONG now = GetTickCount64();
        if (SdlSeen* s = sdlSlot(pad, now)) {
            if (down) s->buttons.fetch_or(1u << b, std::memory_order_relaxed);
            else s->buttons.fetch_and(~(1u << b), std::memory_order_relaxed);
            s->at.store(now, std::memory_order_relaxed);
        }
    }
    if (down && b == kSdlUp && blocked(VH_BLOCK_PAD_DPAD_UP)) return false;  // VINCO: phone key while borrowing a ped
    return down && sdlNav(b) && blocked(VH_BLOCK_PAD_NAV) ? false : down;
}

int16_t __cdecl hkSdlAxis(void* pad, int a) {
    int16_t v = g_sdlAxis(pad, a);
    if (a >= 0 && a < kSdlAxes) {
        ULONGLONG now = GetTickCount64();
        if (SdlSeen* s = sdlSlot(pad, now)) {
            s->axes[a].store(v, std::memory_order_relaxed);
            s->at.store(now, std::memory_order_relaxed);
        }
    }
    return v;
}

// Looks for SDL3.dll and hooks it; no SDL function is called. Looked for again every 2 s, so an SDL3.dll the layer
// loads again later (another handle) is hooked again.
void sdlFind(ULONGLONG now) {
    if (now < g_sdlLook) return;
    g_sdlLook = now + 2000;
    HMODULE m = GetModuleHandleW(L"SDL3.dll");
    if (!m || m == g_sdlMod) return;
    g_sdlMod = m;
    void* button = reinterpret_cast<void*>(GetProcAddress(m, "SDL_GetGamepadButton"));
    void* axis = reinterpret_cast<void*>(GetProcAddress(m, "SDL_GetGamepadAxis"));
    // MinHook still holds the old hooks. One at the same address is dropped first (it writes back the original
    // bytes, which a fresh copy already has); one elsewhere is left alone, as its memory is no longer SDL's.
    for (int i = 0; i < 2; i++)
        if (g_sdlTarget[i] && g_sdlTarget[i] == (i ? axis : button)) MH_RemoveHook(g_sdlTarget[i]);
    g_sdlTarget[0] = g_sdlTarget[1] = nullptr;
    if (!button) {
        vhLog("input: SDL3.dll is loaded but lacks SDL_GetGamepadButton: its pads are not read");
        return;
    }
    if (!hook(button, reinterpret_cast<void*>(&hkSdlButton), &g_sdlButton, "SDL_GetGamepadButton")) {
        vhLog("input: SDL_GetGamepadButton not hooked: the layer's SDL pads are not read and cannot be blocked");
        return;
    }
    g_sdlTarget[0] = button;
    bool sticks = axis && hook(axis, reinterpret_cast<void*>(&hkSdlAxis), &g_sdlAxis, "SDL_GetGamepadAxis");
    if (sticks) g_sdlTarget[1] = axis;
    vhLog("input: SDL 3 loaded by the layer: the pads it reads are read too, from its own reads%s",
          sticks ? "" : " (SDL_GetGamepadAxis not hooked: no sticks or triggers from them)");
}

SHORT flipY(int16_t v) { return static_cast<SHORT>(v == -32768 ? 32767 : -v); }  // SDL: down positive; XInput: up
BYTE trigger(int16_t v) { return static_cast<BYTE>(v <= 0 ? 0 : v >> 7); }        // 0..32767 to 0..255

// ---------------------------------------------------------------------------
// Every pad, merged (ViceHook 0.9.0): XInput pads and the pads larp reads through SDL 3 (PlayStation pads too).
// Buttons ORed, triggers and each stick from the pad that pushes it furthest. Polling an empty XInput slot is slow
// (about a millisecond), so empty slots are only looked at again every two seconds.
// ---------------------------------------------------------------------------
XINPUT_STATE g_padState[XUSER_MAX_COUNT];
bool g_padOn[XUSER_MAX_COUNT];
ULONGLONG g_padRetry[XUSER_MAX_COUNT];
ULONGLONG g_padPolled;
XINPUT_GAMEPAD g_merged;
bool g_anyPad;

void stickInto(SHORT& x, SHORT& y, SHORT nx, SHORT ny) {
    if (std::abs(int(nx)) + std::abs(int(ny)) > std::abs(int(x)) + std::abs(int(y))) x = nx, y = ny;
}

void merge(const XINPUT_GAMEPAD& g) {
    g_anyPad = true;
    g_merged.wButtons |= g.wButtons;
    if (g.bLeftTrigger > g_merged.bLeftTrigger) g_merged.bLeftTrigger = g.bLeftTrigger;
    if (g.bRightTrigger > g_merged.bRightTrigger) g_merged.bRightTrigger = g.bRightTrigger;
    stickInto(g_merged.sThumbLX, g_merged.sThumbLY, g.sThumbLX, g.sThumbLY);
    stickInto(g_merged.sThumbRX, g_merged.sThumbRY, g.sThumbRX, g.sThumbRY);
}

void pollPads() {
    ULONGLONG now = GetTickCount64();
    if (now == g_padPolled) return;
    g_padPolled = now;
    g_merged = {};
    g_anyPad = false;
    // Asking an empty XInput slot can take about 1 ms, so slots found empty in one frame are asked again half a second
    // apart instead of all together (a hitch every 2 s without an Xbox pad; ViceHook 0.10.1, found by ACDevkit).
    ULONGLONG spread = 0;
    if (g_pad)
        for (DWORD i = 0; i < XUSER_MAX_COUNT; i++) {
            if (!g_padOn[i] && now < g_padRetry[i]) continue;
            g_padOn[i] = g_pad(i, &g_padState[i]) == ERROR_SUCCESS;
            if (!g_padOn[i]) g_padRetry[i] = now + 2000 + spread, spread += 500;
            else merge(g_padState[i].Gamepad);
        }
    sdlFind(now);
    for (int i = 0; i < kSdlMax; i++) {
        SdlSeen& s = g_sdlSeen[i];
        ULONGLONG at = s.at.load(std::memory_order_relaxed);
        bool live = s.pad.load(std::memory_order_relaxed) && (at >= now || now - at < kSdlStaleMs);
        if (live != g_sdlLive[i]) {
            g_sdlLive[i] = live;
            vhLog(live ? "input: SDL pad %d: the layer reads it" : "input: SDL pad %d: the layer stopped reading it", i + 1);
        }
        if (!live) continue;
        uint32_t bits = s.buttons.load(std::memory_order_relaxed);
        XINPUT_GAMEPAD g{};
        for (auto& b : kSdlButtons)
            if (bits & (1u << b.sdl)) g.wButtons |= b.bit;
        g.sThumbLX = s.axes[kSdlLeftX].load(std::memory_order_relaxed);
        g.sThumbLY = flipY(s.axes[kSdlLeftY].load(std::memory_order_relaxed));
        g.sThumbRX = s.axes[kSdlRightX].load(std::memory_order_relaxed);
        g.sThumbRY = flipY(s.axes[kSdlRightY].load(std::memory_order_relaxed));
        g.bLeftTrigger = trigger(s.axes[kSdlLeftTrigger].load(std::memory_order_relaxed));
        g.bRightTrigger = trigger(s.axes[kSdlRightTrigger].load(std::memory_order_relaxed));
        merge(g);
    }
}

}  // namespace

void inputStart() {
    if (!hook(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetAsyncKeyState")),
              reinterpret_cast<void*>(&hkKey), &g_key, "GetAsyncKeyState"))
        vhLog("input: GetAsyncKeyState not hooked, blockGameInput cannot block the keyboard/mouse buttons");
    if (!hook(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetCursorPos")),
              reinterpret_cast<void*>(&hkGetCursorPos), &g_cursorPos, "GetCursorPos"))
        vhLog("input: GetCursorPos not hooked, mouse look may continue behind the menu");
    if (!hook(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetCursorPos")),
              reinterpret_cast<void*>(&hkSetCursorPos), &g_setCursorPos, "SetCursorPos"))
        vhLog("input: SetCursorPos not hooked, game cursor warping may compete with the menu cursor");
    if (!hook(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "ClipCursor")),
              reinterpret_cast<void*>(&hkClipCursor), &g_clipCursor, "ClipCursor"))
        vhLog("input: ClipCursor not hooked, game cursor clipping may compete with the menu cursor");
    if (!hook(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "ShowCursor")),
              reinterpret_cast<void*>(&hkShowCursor), &g_showCursor, "ShowCursor"))
        vhLog("input: ShowCursor not hooked, game cursor visibility may compete with the menu cursor");
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!hook(reinterpret_cast<void*>(GetProcAddress(user32, "GetRawInputData")),
              reinterpret_cast<void*>(&hkGetRawInputData), &g_rawInputData, "GetRawInputData"))
        vhLog("input: GetRawInputData not hooked, raw mouse motion may still reach the game");
    if (!hook(reinterpret_cast<void*>(GetProcAddress(user32, "GetRawInputBuffer")),
              reinterpret_cast<void*>(&hkGetRawInputBuffer), &g_rawInputBuffer, "GetRawInputBuffer"))
        vhLog("input: GetRawInputBuffer not hooked, buffered raw mouse motion may still reach the game");
    HMODULE x = GetModuleHandleW(L"xinput1_4.dll");
    if (!x) x = LoadLibraryW(L"xinput1_4.dll");
    void* get = x ? reinterpret_cast<void*>(GetProcAddress(x, "XInputGetState")) : nullptr;
    if (!hook(get, reinterpret_cast<void*>(&hkPad), &g_pad, "XInputGetState")) {
        g_pad = reinterpret_cast<PadFn>(get);
        vhLog("input: XInputGetState %s", get ? "not hooked, pads cannot be blocked" : "missing, no XInput pads");
    }
    sdlFind(GetTickCount64());  // larp: the pads it reads through SDL 3 (ViceHook 0.9.0)
}

bool keyDownRaw(int vk) { return g_key(vk) < 0; }
bool keyKeptFromGame(int vk) { return blocked(VH_BLOCK_KEYBOARD) || keyBlocked(vk); }
bool cursorPositionRaw(POINT* point) { return point && g_cursorPos(point) != FALSE; }
BOOL clipCursorRaw(const RECT* rect) { return g_clipCursor(rect); }
int showCursorRaw(BOOL show) { return g_showCursor(show); }
BOOL setCursorPosRaw(int x, int y) { return g_setCursorPos(x, y); }
int gameCursorWish() { return g_gameCursorWish.load(std::memory_order_relaxed); }

WORD padButtonsRaw() {
    pollPads();
    return g_merged.wButtons;
}

uint8_t padTriggersRaw() {
    pollPads();
    uint8_t t = 0;
    if (g_merged.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) t |= 1;
    if (g_merged.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) t |= 2;
    return t;
}

void inputEndFrame() {
    g_block = g_blockNext;
    g_blockAt = GetTickCount64();
    g_blockNext = 0;
    for (int i = 0; i < 4; ++i) {
        g_keyMask[i].store(g_keyMaskNext[i], std::memory_order_relaxed);
        g_keyMaskNext[i] = 0;
    }
}

VH_API void blockGameInput(uint32_t what) { g_blockNext |= what; }
VH_API void blockGameKey(int vk) {
    if (vk > 0 && vk < 256) g_keyMaskNext[vk >> 6] |= 1ull << (vk & 63);
}
