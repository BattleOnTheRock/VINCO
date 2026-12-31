// The pad's buttons and triggers held right now (2026-12-22). Windows' own key state knows no pad, so everything that asked
// for a held key was blind to it: cruise control and auto-drive did not notice a pad's brake. VINCOHook tells each press and
// release to onKey as VK_GAMEPAD_*; this keeps them, a bit each. The sticks never come as presses: for their directions the hook is
// asked at the moment. It only answers questions: no button here is a menu key.
namespace vhpad {
volatile LONG g_held = 0;
volatile LONG g_padLast = 0;  // 1: the last button pressed was the pad's, 0: a key
bool is(int vk) { return vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; }
// Up, down, right and left, first of the left stick, then of the right one. One in between is two directions: each eighth of the circle
// has its own answer. An older hook cannot tell: then no stick is ever pushed.
bool isStick(int vk) { return vk >= VK_GAMEPAD_LEFT_THUMBSTICK_UP && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; }
bool pushed(int vk) {
    if (!vinco::has(&VincoHook::padStick)) return false;
    const int way = vk - VK_GAMEPAD_LEFT_THUMBSTICK_UP;
    float x = 0.f, y = 0.f;
    if (!vinco::hook->padStick(way / 4, &x, &y)) return false;
    const float along = way % 4 == 0 ? y : way % 4 == 1 ? -y : way % 4 == 2 ? x : -x;
    return along > 0.3827f * std::sqrt(x * x + y * y);  // the sine of 22.5 degrees
}
bool held(int vk) { return isStick(vk) ? pushed(vk) : is(vk) && (g_held >> (vk - VK_GAMEPAD_A) & 1); }
void note(int vk, bool up) {
    if (!up) InterlockedExchange(&g_padLast, is(vk) ? 1 : 0);
    if (!is(vk)) return;
    const LONG bit = 1L << (vk - VK_GAMEPAD_A);
    if (up) InterlockedAnd(&g_held, ~bit);
    else InterlockedOr(&g_held, bit);
}
// You play with the pad: a stick is pushed, or the last button was one of its own. The game's own answer (PAD::IS_USING_KEYBOARD_AND_MOUSE)
// is no use: in build 1794606036 that function writes 0 whatever you hold (read at 144BD2520, 2026-12-28).
bool inUse() {
    for (int vk = VK_GAMEPAD_LEFT_THUMBSTICK_UP; vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; ++vk) if (pushed(vk)) return InterlockedExchange(&g_padLast, 1), true;
    return g_padLast != 0;
}
bool brake() { return held(VK_GAMEPAD_LEFT_TRIGGER); }
bool gas() { return held(VK_GAMEPAD_RIGHT_TRIGGER); }
}  // namespace vhpad
