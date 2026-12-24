// Keys and pad buttons for the plugins: looked at once per tick, told only when something changed.
#include "keys.h"

#include <windows.h>
#include <xinput.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "inner.h"

namespace vinco {
namespace {
SRWLOCK g_lock = SRWLOCK_INIT;
std::vector<VincoKeyFn> g_handlers;

// Tick thread only.
bool g_down[256];         // what the plugins know
bool g_waiting[256];      // pressed, but not told yet: arrow block or numpad is not known
int g_block[256];         // what was said at the press, for the release
bool g_reloadKey = false; // this press of Insert was ours, its release is, too
struct Stick { float x = 0.f, y = 0.f; };
Stick g_sticks[2];        // left, right; 0 in the middle

constexpr int kFirstPad = VK_GAMEPAD_A, kLastPad = VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT;  // the sticks' directions are among them: never told, see padStick
constexpr struct { uint16_t bit; uint8_t vk; } kPadButtons[] = {
    {XINPUT_GAMEPAD_A, VK_GAMEPAD_A},
    {XINPUT_GAMEPAD_B, VK_GAMEPAD_B},
    {XINPUT_GAMEPAD_X, VK_GAMEPAD_X},
    {XINPUT_GAMEPAD_Y, VK_GAMEPAD_Y},
    {XINPUT_GAMEPAD_LEFT_SHOULDER, VK_GAMEPAD_LEFT_SHOULDER},
    {XINPUT_GAMEPAD_RIGHT_SHOULDER, VK_GAMEPAD_RIGHT_SHOULDER},
    {XINPUT_GAMEPAD_DPAD_UP, VK_GAMEPAD_DPAD_UP},
    {XINPUT_GAMEPAD_DPAD_DOWN, VK_GAMEPAD_DPAD_DOWN},
    {XINPUT_GAMEPAD_DPAD_LEFT, VK_GAMEPAD_DPAD_LEFT},
    {XINPUT_GAMEPAD_DPAD_RIGHT, VK_GAMEPAD_DPAD_RIGHT},
    {XINPUT_GAMEPAD_START, VK_GAMEPAD_MENU},
    {XINPUT_GAMEPAD_BACK, VK_GAMEPAD_VIEW},
    {XINPUT_GAMEPAD_LEFT_THUMB, VK_GAMEPAD_LEFT_THUMBSTICK_BUTTON},
    {XINPUT_GAMEPAD_RIGHT_THUMB, VK_GAMEPAD_RIGHT_THUMBSTICK_BUTTON},
};

// The arrow block and the numpad send the same codes while NumLock is off. 1 the block, 0 the numpad, -1 not known yet.
int arrowBlock(int vk) {
    switch (vk) {
        case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_INSERT: case VK_DELETE:
        case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT: break;
        default: return 0;
    }
    const int side = input::keySide(vk);
    if (side >= 0) return side;
    // Not seen yet. With NumLock on and no Shift the numpad sends digits, so it must be the block.
    return input::numLockOn() && !input::keyDown(VK_SHIFT) ? 1 : -1;
}

void tell(int vk, bool alt, bool isUp) {
    AcquireSRWLockShared(&g_lock);
    const std::vector<VincoKeyFn> handlers = g_handlers;  // a handler may add or drop some
    ReleaseSRWLockShared(&g_lock);
    const auto scan = static_cast<unsigned char>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
    for (const VincoKeyFn handler : handlers)
        if (mayRun(reinterpret_cast<const void*>(handler))) handler(static_cast<unsigned long>(vk), 1, scan, g_block[vk], alt, isUp, isUp);
}

// A stick that nobody touches never rests at exactly 0: inside Windows' own measure for that it counts as the middle.
Stick pushed(int16_t x, int16_t y, float rest) {
    const float way = std::hypot(static_cast<float>(x), static_cast<float>(y));
    if (way <= rest) return {};
    return {std::max(static_cast<float>(x) / 32767.f, -1.f), std::max(static_cast<float>(y) / 32767.f, -1.f)};
}

HMODULE moduleOf(VincoKeyFn handler) {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(handler), &module);
    return module;
}
}  // namespace

int padStick(int right, float* x, float* y) {
    const Stick& s = g_sticks[right ? 1 : 0];
    if (x) *x = s.x;
    if (y) *y = s.y;
    return s.x != 0.f || s.y != 0.f ? 1 : 0;
}

void addKeys(VincoKeyFn handler) {
    if (!handler) return;
    AcquireSRWLockExclusive(&g_lock);
    if (std::find(g_handlers.begin(), g_handlers.end(), handler) == g_handlers.end()) g_handlers.push_back(handler);
    ReleaseSRWLockExclusive(&g_lock);
}
void dropKeys(VincoKeyFn handler) {
    AcquireSRWLockExclusive(&g_lock);
    g_handlers.erase(std::remove(g_handlers.begin(), g_handlers.end(), handler), g_handlers.end());
    ReleaseSRWLockExclusive(&g_lock);
}
void dropKeysOf(HMODULE plugin) {
    AcquireSRWLockExclusive(&g_lock);
    g_handlers.erase(std::remove_if(g_handlers.begin(), g_handlers.end(), [&](VincoKeyFn h) { return moduleOf(h) == plugin; }), g_handlers.end());
    ReleaseSRWLockExclusive(&g_lock);
}

void pollKeys() {
    const bool front = overlay::gameInFront();
    bool now[256] = {};
    g_sticks[0] = g_sticks[1] = {};
    if (front) {
        for (int vk = 1; vk < 255; ++vk)
            if (vk < kFirstPad || vk > kLastPad) now[vk] = input::keyDown(vk) != 0;
        const input::Pads pads = input::pads();
        for (const auto& button : kPadButtons) now[button.vk] = (pads.buttons & button.bit) != 0;
        now[VK_GAMEPAD_LEFT_TRIGGER] = pads.leftTrigger, now[VK_GAMEPAD_RIGHT_TRIGGER] = pads.rightTrigger;
        g_sticks[0] = pushed(pads.leftX, pads.leftY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        g_sticks[1] = pushed(pads.rightX, pads.rightY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
    }
    const bool alt = now[VK_MENU];
    for (int vk = 1; vk < 255; ++vk) {
        const bool waited = g_waiting[vk];
        g_waiting[vk] = false;
        // A key that waited and is up again was pressed all the same: its press now, its release in the next tick.
        const bool pressed = !g_down[vk] && (now[vk] || (waited && front));
        if (pressed) {
            const int block = arrowBlock(vk);
            if (block < 0 && !waited) {
                g_waiting[vk] = true;
                continue;
            }
            g_down[vk] = true, g_block[vk] = std::max(block, 0);
            if (vk == VK_INSERT && !input::keptFromGame(vk)) {
                g_reloadKey = true;
                askReload();
                continue;
            }
            tell(vk, alt, false);
        } else if (g_down[vk] && !now[vk]) {
            g_down[vk] = false;
            if (vk == VK_INSERT && g_reloadKey) {
                g_reloadKey = false;
                continue;
            }
            tell(vk, alt, true);
        }
    }
}

}  // namespace vinco
