// The threads of the game and of its layer run through the functions here, some of them thousands of times a second. So in a detour: no lock,
// no memory request, no log line, no call into the core, and nothing but a plain read when nothing is blocked.
#include "input.h"

#include <iterator>

#include "blocks.h"
#include "held.h"
#include "inner.h"
#include "overlay.h"
#include "pads.h"

namespace vinco::input {
namespace {

Originals g_real;
Blocks g_blocks;
Messages g_messages;
RawMouse g_raw;
GamePointer g_pointer;
MouseSwap g_swap;
SdlPads g_sdl;

uint64_t clock() { return GetTickCount64(); }
bool swapped(uint64_t now) { return g_swap.on(now, GetSystemMetrics); }
bool mouseBlocked() { return !g_blocks.idle() && (g_blocks.active(clock()) & VINCO_BLOCK_MOUSE); }
GamePointer::Real pointerFunctions() { return {g_real.where, g_real.move, g_real.clip, g_real.show}; }

// ---- the trigger, for limitShots -------------------------------------------------------------------------------------------------------------
// A pad's trigger that is let go in the middle of a burst is held on by the answers the game gets below. A clock of Windows lets it go, also when
// the game stands. The mouse button is never held on: that would take an input of ours, and with it the burst ends when it is let go.

enum Finger : int { kNobody, kMouse, kXInput, kSdlPad };
constexpr int kRightTriggerAxis = 5;                 // SDL_GAMEPAD_AXIS_RIGHT_TRIGGER
constexpr DWORD kHeldOnAtMost = 1500;                // ms
std::atomic<int> g_finger{kNobody};                  // who held it last
std::atomic<int> g_heldOn{kNobody};                  // whose is held on now
std::atomic<uint64_t> g_pulled[XUSER_MAX_COUNT];     // the right trigger of each XInput pad: when it was read << 1 | held
bool pulledOnXInput(uint64_t now) {
    for (const auto& pad : g_pulled)
        if (const uint64_t p = pad.load(std::memory_order_relaxed); (p & 1) && age(p >> 1, now) < 1000) return true;
    return false;
}

void CALLBACK heldTooLong(PTP_CALLBACK_INSTANCE, void*, PTP_TIMER) { g_heldOn.store(kNobody); }

// ---- keys --------------------------------------------------------------------------------------------------------------------------------

SHORT WINAPI asyncKey(int vk) {
    // Asked under a block, too: Windows remembers "was pressed since the last question", and a press from under the block must not come up
    // after it.
    const SHORT state = g_real.asyncKey(vk);
    if (g_blocks.idle()) return state;
    const uint64_t now = clock();
    return g_blocks.polledTaken(vk, now, swapped(now)) ? SHORT{0} : state;
}

SHORT WINAPI key(int vk) {
    if (!g_blocks.idle() && g_blocks.heldCovers(vk, clock())) return 0;
    return g_real.key(vk);
}

// ---- window messages ---------------------------------------------------------------------------------------------------------------------

void look(MSG& message, bool removed) {
    const UINT kind = message.message;
    if ((kind < WM_KEYFIRST || kind > WM_KEYLAST) && (kind < WM_MOUSEFIRST || kind > WM_MOUSELAST)) return;
    if (GetCurrentThreadId() == overlay::threadId()) return;
    const Messages::Place place{overlay::gameWindow(), overlay::ourWindow(), ::IsChild, removed, overlay::pointerFreed()};
    if (const int turned = g_messages.look(message, place, g_blocks, clock())) overlay::addWheel(turned);
}

BOOL WINAPI peekW(MSG* message, HWND window, UINT first, UINT last, UINT how) {
    const BOOL there = g_real.peekW(message, window, first, last, how);
    if (there && message) look(*message, (how & PM_REMOVE) != 0);
    return there;
}
BOOL WINAPI peekA(MSG* message, HWND window, UINT first, UINT last, UINT how) {
    const BOOL there = g_real.peekA(message, window, first, last, how);
    if (there && message) look(*message, (how & PM_REMOVE) != 0);
    return there;
}
BOOL WINAPI getW(MSG* message, HWND window, UINT first, UINT last) {
    const BOOL answer = g_real.getW(message, window, first, last);
    if (answer > 0 && message) look(*message, true);  // -1: failed, the message says nothing
    return answer;
}
BOOL WINAPI getA(MSG* message, HWND window, UINT first, UINT last) {
    const BOOL answer = g_real.getA(message, window, first, last);
    if (answer > 0 && message) look(*message, true);
    return answer;
}

// ---- raw input ---------------------------------------------------------------------------------------------------------------------------

UINT WINAPI rawData(HRAWINPUT input, UINT command, void* data, UINT* size, UINT header) {
    if (g_raw.idle(g_blocks) || command != RID_INPUT || !data || !size) return g_real.rawData(input, command, data, size, header);
    const UINT space = *size, answer = g_real.rawData(input, command, data, size, header);
    const uint64_t now = clock();
    g_raw.one(command, data, space, answer, g_blocks, now, swapped(now));
    return answer;
}
UINT WINAPI rawBuffer(RAWINPUT* data, UINT* size, UINT header) {
    if (g_raw.idle(g_blocks) || !data || !size) return g_real.rawBuffer(data, size, header);
    const UINT space = *size, count = g_real.rawBuffer(data, size, header);
    const uint64_t now = clock();
    g_raw.many(data, space, count, g_blocks, now, swapped(now));
    return count;
}

// ---- pointer -----------------------------------------------------------------------------------------------------------------------------

BOOL WINAPI where(POINT* point) { return g_pointer.get(point, mouseBlocked(), pointerFunctions()); }
BOOL WINAPI move(int x, int y) { return g_pointer.set(x, y, mouseBlocked(), pointerFunctions()); }
BOOL WINAPI clip(const RECT* area) { return g_pointer.clip(area, mouseBlocked(), pointerFunctions()); }
int WINAPI show(BOOL on) { return g_pointer.show(on, mouseBlocked(), pointerFunctions()); }

// ---- pads --------------------------------------------------------------------------------------------------------------------------------

DWORD WINAPI pad(DWORD place, XINPUT_STATE* state) {
    const DWORD answer = g_real.pad(place, state);
    if (answer == ERROR_SUCCESS && state && place < XUSER_MAX_COUNT) {
        g_pulled[place].store(clock() << 1 | (state->Gamepad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ? 1 : 0), std::memory_order_relaxed);
        if (g_heldOn.load(std::memory_order_relaxed) == kXInput) state->Gamepad.bRightTrigger = 255;
    }
    if (answer == ERROR_SUCCESS && state && !g_blocks.idle()) state->Gamepad.wButtons &= static_cast<WORD>(~g_blocks.padTaken(clock()));
    return answer;
}
bool __cdecl sdlButton(void* pad, int button) {
    const bool down = g_real.sdlButton(pad, button);
    const uint64_t now = clock();
    g_sdl.button(pad, button, down, now);
    return down && !(g_blocks.padTaken(now) & sdlButtonBit(button));
}
int16_t __cdecl sdlAxis(void* pad, int axis) {
    const int16_t value = g_real.sdlAxis(pad, axis);
    g_sdl.axis(pad, axis, value, clock());
    if (axis == kRightTriggerAxis && g_heldOn.load(std::memory_order_relaxed) == kSdlPad) return 32767;
    return value;
}

// ---- setting them ------------------------------------------------------------------------------------------------------------------------

struct Detour {
    const char* name;
    void* replacement;
    void** original;
    const char* without;  // what does not work when it cannot be set
    void* target = nullptr;
    bool told = false;
};
template <class F> void* address(F* function) { return reinterpret_cast<void*>(function); }
template <class F> void** place(F& original) { return reinterpret_cast<void**>(&original); }

constexpr const char* kMessages = "the wheel in the menu, and holding mouse clicks back from the game, may fail";
constexpr const char* kPointer = "the camera may turn while the mouse is in the menu";
Detour g_windows[] = {
    {"GetAsyncKeyState", address(asyncKey), place(g_real.asyncKey), "the game keeps getting the keys while the menu is open"},
    {"GetKeyState", address(key), place(g_real.key), "a few keys may reach the game during the start screen"},
    {"PeekMessageW", address(peekW), place(g_real.peekW), kMessages},
    {"PeekMessageA", address(peekA), place(g_real.peekA), kMessages},
    {"GetMessageW", address(getW), place(g_real.getW), kMessages},
    {"GetMessageA", address(getA), place(g_real.getA), kMessages},
    {"GetRawInputData", address(rawData), place(g_real.rawData), kPointer},
    {"GetRawInputBuffer", address(rawBuffer), place(g_real.rawBuffer), kPointer},
    {"GetCursorPos", address(where), place(g_real.where), kPointer},
    {"SetCursorPos", address(move), place(g_real.move), "the game may move the pointer while the menu is open"},
    {"ClipCursor", address(clip), place(g_real.clip), "the game may lock the pointer in while the menu is open"},
    {"ShowCursor", address(show), place(g_real.show), "a pointer may stay on the game's picture after the menu"},
};
Detour g_pad = {"XInputGetState", address(pad), place(g_real.pad), "pads work in the menu, but the game gets their buttons, too"};
Detour g_sdlButton = {"SDL_GetGamepadButton", address(sdlButton), place(g_real.sdlButton), "the menu does not see PlayStation pads"};
Detour g_sdlAxis = {"SDL_GetGamepadAxis", address(sdlAxis), place(g_real.sdlAxis), "the menu does not see the triggers of PlayStation pads"};

void tellWithout(Detour& d) {
    if (!d.told) d.told = true, say("input: %s has no detour: %s", d.name, d.without);
}
void prepare(Detour& d, void* target) {
    d.target = target;
    if (detours().prepare({d.name, target, d.replacement, d.original})) detours().wish(target, true);
    else tellWithout(d);
}

// SDL belongs to the layer, which loads it long after our start and may load it anew, also at the same address.
class Sdl {
public:
    void look(uint64_t now, bool commit) {
        if (!watch_.due(now)) return;
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(0, L"SDL3.dll", &module)) module = nullptr;  // counted, so it stays as long as we look at it
        void* const button = module ? reinterpret_cast<void*>(GetProcAddress(module, "SDL_GetGamepadButton")) : nullptr;
        void* const axis = module ? reinterpret_cast<void*>(GetProcAddress(module, "SDL_GetGamepadAxis")) : nullptr;
        SdlWatch::Heads heads;
        const bool readable = button && axis && readMemory(button, &heads.button, sizeof heads.button) && readMemory(axis, &heads.axis, sizeof heads.axis);
        if (waits_) waits_ = false, committed();  // those of the start: the core has switched them on meanwhile
        const SdlWatch::Step step = watch_.found(readable ? module : nullptr, heads);
        if (step != SdlWatch::Step::nothing) {
            if (step == SdlWatch::Step::anew) detours().forget(g_sdlButton.target), detours().forget(g_sdlAxis.target);
            prepare(g_sdlButton, button);
            prepare(g_sdlAxis, axis);
            waits_ = !commit;
            if (commit) detours().commit(), committed();
        }
        if (module) FreeLibrary(module);
    }

private:
    void committed() {
        const bool button = detours().isOn(g_sdlButton.target), axis = detours().isOn(g_sdlAxis.target);
        if (button && axis) watch_.placed();
        if (!button) tellWithout(g_sdlButton);
        if (!axis) tellWithout(g_sdlAxis);
    }
    SdlWatch watch_;
    bool waits_ = false;
};
Sdl g_sdlModule;

XInputPlaces g_places;
PadNews g_news;
bool g_started = false, g_checked = false;

// The core switched them on with its own. What it could not switch on is told here, once.
void check() {
    g_checked = true;
    for (Detour& d : g_windows)
        if (!detours().isOn(d.target)) tellWithout(d);
    if (!detours().isOn(g_pad.target)) tellWithout(g_pad);
}

}  // namespace

// ---- the core ----------------------------------------------------------------------------------------------------------------------------

void start() {
    if (g_started) return;  // the functions stand for themselves only before the first time
    g_started = true;
    void* const targets[] = {address(::GetAsyncKeyState), address(::GetKeyState), address(::PeekMessageW), address(::PeekMessageA), address(::GetMessageW), address(::GetMessageA),
                             address(::GetRawInputData), address(::GetRawInputBuffer), address(::GetCursorPos), address(::SetCursorPos), address(::ClipCursor), address(::ShowCursor)};
    static_assert(std::size(targets) == std::size(g_windows));
    for (size_t i = 0; i < std::size(targets); ++i) prepare(g_windows[i], targets[i]);

    // The one the layer uses, if it is there already: it may lie beside the layer. Else that of Windows. Held for good in both cases: pads()
    // calls into it for as long as the game runs, also when the layer lets it go.
    HMODULE xinput = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN, L"xinput1_4.dll", &xinput)) xinput = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    void* const state = xinput ? reinterpret_cast<void*>(GetProcAddress(xinput, "XInputGetState")) : nullptr;
    g_real.pad = reinterpret_cast<decltype(g_real.pad)>(state);
    if (state) prepare(g_pad, state);
    else g_pad.told = true, say("input: there is no xinput1_4.dll with XInputGetState: Xbox pads do not work in the menu");
    g_sdlModule.look(clock(), false);
    onhold::trigger = {triggerHeld, canHoldTrigger, holdTrigger};
}

void endTick() {
    if (g_started && !g_checked) check();
    g_blocks.endTick(clock());
}

int keyDown(int vk) {
    if (vk < 1 || vk > 255) return 0;
    // The function counts the physical buttons, the player means the logical ones.
    return g_real.asyncKey(isMouseButton(vk) ? swapButtons(vk, swapped(clock())) : vk) & 0x8000 ? 1 : 0;
}

bool triggerHeld() {
    const uint64_t now = clock();
    XINPUT_GAMEPAD sdl{};
    g_sdl.merge(sdl, now);
    const int finger = keyDown(VK_LBUTTON) ? kMouse : pulledOnXInput(now) ? kXInput : triggersPressed(sdl) & kRightTrigger ? kSdlPad : kNobody;
    if (finger != kNobody) g_finger.store(finger, std::memory_order_relaxed);
    return finger != kNobody;
}
bool canHoldTrigger() {
    const int finger = g_finger.load(std::memory_order_relaxed);
    return (finger == kXInput || finger == kSdlPad) && overlay::gameInFront() && !overlay::pointerFreed();
}
void holdTrigger(bool on) {
    if (!on) return g_heldOn.store(kNobody);
    if (!canHoldTrigger()) return;
    static PTP_TIMER const timer = CreateThreadpoolTimer(heldTooLong, nullptr, nullptr);
    if (!timer || g_heldOn.exchange(g_finger.load(std::memory_order_relaxed)) != kNobody) return;
    FILETIME due;
    const int64_t wait = -static_cast<int64_t>(kHeldOnAtMost) * 10000;  // from now on, in 100 ns
    due.dwLowDateTime = static_cast<DWORD>(wait), due.dwHighDateTime = static_cast<DWORD>(wait >> 32);
    SetThreadpoolTimer(timer, &due, 0, 0);
}

Pads pads() {
    const uint64_t now = clock();
    g_sdlModule.look(now, true);
    XINPUT_GAMEPAD all{};
    uint32_t there = 0;
    for (int i = 0; g_real.pad && i < XInputPlaces::kCount; ++i) {
        if (!g_places.due(i, now)) continue;
        XINPUT_STATE state{};
        const bool answers = g_real.pad(static_cast<DWORD>(i), &state) == ERROR_SUCCESS;
        g_places.answered(i, answers, now);
        if (answers) mergePad(all, state.Gamepad), there |= 1u << i;
    }
    there |= g_sdl.merge(all, now) << XInputPlaces::kCount;
    g_news.now(there, [](bool came, bool sdl, int number) { say("input: pad %d of %s %s", number, sdl ? "the layer (SDL)" : "Windows (XInput)", came ? "is there" : "is gone"); });
    const uint8_t triggers = triggersPressed(all);
    return {all.wButtons, (triggers & kLeftTrigger) != 0, (triggers & kRightTrigger) != 0, all.sThumbLX, all.sThumbLY, all.sThumbRX, all.sThumbRY};
}

// The pages before the game's scripts run have no tick that calls pads(). An XInput pad answers at any time; what the layer reads through SDL is
// known once our detours are in it, which is with the first tick (g_sdlModule belongs to that thread).
int padButtons(uint32_t* buttons) {
    static std::mutex lock;
    static XInputPlaces places;
    if (buttons) *buttons = 0;
    if (!g_started || !overlay::gameInFront()) return 0;
    std::lock_guard<std::mutex> alone(lock);
    const uint64_t now = clock();
    XINPUT_GAMEPAD all{};
    bool there = false;
    for (int i = 0; g_real.pad && i < XInputPlaces::kCount; ++i) {
        if (!places.due(i, now)) continue;
        XINPUT_STATE state{};
        const bool answers = g_real.pad(static_cast<DWORD>(i), &state) == ERROR_SUCCESS;
        places.answered(i, answers, now);
        if (answers) mergePad(all, state.Gamepad), there = true;
    }
    there = g_sdl.merge(all, now) != 0 || there;
    if (buttons) *buttons = all.wButtons;
    return there ? 1 : 0;
}

int keySide(int vk) { return g_messages.keySide(vk, clock()); }
bool numLockOn() { return (g_real.key(VK_NUMLOCK) & 1) != 0; }
bool keptFromGame(int vk) { return g_blocks.covers(vk, clock()); }
void blockInput(uint32_t what) { g_blocks.ask(what); }
void blockInputFor(uint32_t what, uint32_t ms) { g_blocks.hold(what, ms, clock()); }
void blockKey(int vk) { g_blocks.askKey(vk); }
int pointerWish() { return g_pointer.wish(); }
GameClip clipWish() { return g_pointer.gameClip(); }
void resetAfterPlugin() { g_blocks.endAll(); }

namespace real {
BOOL pointerAt(POINT* out) { return g_real.where(out); }
BOOL clip(const RECT* area) { return g_real.clip(area); }
int show(BOOL on) { return g_real.show(on); }
BOOL moveTo(int x, int y) { return g_real.move(x, y); }
}  // namespace real

}  // namespace vinco::input
