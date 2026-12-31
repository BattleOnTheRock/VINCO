// padFeel: the thread that talks to the SDL of the game's layer, and the ears for what the layer itself asks of it. The rules: pad_feel.h.
// Nothing of this exists before the first call that wants something: no thread, no detour. No detour in here takes a lock or remembers memory.
#include "pad_feel.h"

#include <windows.h>

#include <mutex>

#include "inner.h"
#include "log.h"

namespace vinco::feel {
namespace {

using JoystickId = uint32_t;
struct Real {  // as in SDL 3's public headers (d)
    bool(__cdecl* rumbleGamepad)(void*, uint16_t, uint16_t, uint32_t);
    bool(__cdecl* rumbleJoystick)(void*, uint16_t, uint16_t, uint32_t);
    bool(__cdecl* lightGamepad)(void*, uint8_t, uint8_t, uint8_t);
    bool(__cdecl* lightJoystick)(void*, uint8_t, uint8_t, uint8_t);
    bool(__cdecl* sendGamepad)(void*, const void*, int);
    bool(__cdecl* sendJoystick)(void*, const void*, int);
    void(WINAPI* exitProcess)(UINT);
} g_real;

Feel g_feel;                         // step() on our thread only
std::atomic<DWORD> g_thread{0};      // ours: its calls into SDL are not the layer's
std::mutex g_mutex;                  // the wish and the answer. Never taken in a detour
VincoPadFeel g_want{};
uint64_t g_until = 0;
VincoPadState g_state{};
bool g_begun = false, g_blind = false;
HANDLE g_wake = nullptr, g_free = nullptr;  // something is wanted; nothing of ours is on a pad
std::atomic<bool> g_leaving{false};

bool layers() { return GetCurrentThreadId() != g_thread.load(std::memory_order_relaxed); }

template <class F> bool rumble(F real, void* pad, uint16_t low, uint16_t high, uint32_t ms) {
    if (low || high) return g_feel.vibration.began(ms, GetTickCount64()), real(pad, low, high, ms);
    const bool good = real(pad, low, high, ms);
    g_feel.vibration.ended(GetTickCount64());
    return good;
}
bool __cdecl rumbleGamepad(void* pad, uint16_t low, uint16_t high, uint32_t ms) { return rumble(g_real.rumbleGamepad, pad, low, high, ms); }
bool __cdecl rumbleJoystick(void* pad, uint16_t low, uint16_t high, uint32_t ms) { return rumble(g_real.rumbleJoystick, pad, low, high, ms); }
template <class F> bool light(F real, void* pad, uint8_t r, uint8_t g, uint8_t b) {
    if (layers()) g_feel.layerLit(static_cast<uint32_t>(r) << 16 | static_cast<uint32_t>(g) << 8 | b);
    return real(pad, r, g, b);
}
bool __cdecl lightGamepad(void* pad, uint8_t r, uint8_t g, uint8_t b) { return light(g_real.lightGamepad, pad, r, g, b); }
bool __cdecl lightJoystick(void* pad, uint8_t r, uint8_t g, uint8_t b) { return light(g_real.lightJoystick, pad, r, g, b); }
bool __cdecl sendGamepad(void* pad, const void* data, int size) { return layers() ? g_feel.layerSent() : void(), g_real.sendGamepad(pad, data, size); }
bool __cdecl sendJoystick(void* pad, const void* data, int size) { return layers() ? g_feel.layerSent() : void(), g_real.sendJoystick(pad, data, size); }

void giveBack(uint32_t ms) {
    if (GetCurrentThreadId() == g_thread.load()) return;
    g_leaving = true;
    SetEvent(g_wake);
    WaitForSingleObject(g_free, ms);
}
void WINAPI exitProcess(UINT code) {  // the other threads still run here, ours too
    giveBack(250);
    g_real.exitProcess(code);
}

struct LayersSdl final : Sdl {
    void(__cdecl* lockAll)(){};
    void(__cdecl* unlockAll)(){};
    JoystickId*(__cdecl* list)(int*){};
    void*(__cdecl* opened)(JoystickId){};
    void(__cdecl* release)(void*){};
    uint16_t(__cdecl* vendor)(void*){};
    uint16_t(__cdecl* product)(void*){};
    int(__cdecl* connection)(void*){};
    int(__cdecl* player)(void*){};

    bool find(HMODULE sdl) {
        const auto get = [sdl](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(reinterpret_cast<void*>(GetProcAddress(sdl, name)));
            return function != nullptr;
        };
        return get(lockAll, "SDL_LockJoysticks") && get(unlockAll, "SDL_UnlockJoysticks") && get(list, "SDL_GetGamepads") && get(opened, "SDL_GetGamepadFromID") &&
               get(release, "SDL_free") && get(vendor, "SDL_GetGamepadVendor") && get(product, "SDL_GetGamepadProduct") &&
               get(connection, "SDL_GetGamepadConnectionState") && get(player, "SDL_GetGamepadPlayerIndex");
    }
    void lock() override { lockAll(); }
    void unlock() override { unlockAll(); }
    int pads(Pad* out, int most) override {
        int count = 0, there = 0;
        JoystickId* const ids = list(&count);
        for (int i = 0; ids && i < count && there < most; ++i) {
            void* const pad = opened(ids[i]);
            if (!pad) continue;  // the layer has not opened it: not ours to touch
            const uint16_t kind = product(pad);
            out[there++] = {ids[i], pad, vendor(pad) == 0x054C && (kind == 0x0CE6 || kind == 0x0DF2), connection(pad) == 1, player(pad)};  // DualSense, DualSense Edge
        }
        if (ids) release(ids);
        return there;
    }
    bool light(void* pad, uint8_t r, uint8_t g, uint8_t b) override { return g_real.lightGamepad(pad, r, g, b); }
    bool send(void* pad, const Report& report) override { return g_real.sendGamepad(pad, report.data(), kReport); }
} g_sdl;

// All or nothing: without one of the ears we would not know whether we are in the way of a vibration or of the layer's own light.
bool listen() {
    HMODULE sdl = nullptr;
    // For good: the detours and our thread stay in it. The layer may end SDL and begin it again as it likes; it is the same code.
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN, L"SDL3.dll", &sdl) || !g_sdl.find(sdl)) return say("pad feel: the layer has no SDL3 with all that is needed"), false;
    const auto in = [sdl](const char* name) { return reinterpret_cast<void*>(GetProcAddress(sdl, name)); };
    const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    const Place places[] = {
        {"SDL_RumbleGamepad", in("SDL_RumbleGamepad"), reinterpret_cast<void*>(rumbleGamepad), reinterpret_cast<void**>(&g_real.rumbleGamepad)},
        {"SDL_RumbleJoystick", in("SDL_RumbleJoystick"), reinterpret_cast<void*>(rumbleJoystick), reinterpret_cast<void**>(&g_real.rumbleJoystick)},
        {"SDL_SetGamepadLED", in("SDL_SetGamepadLED"), reinterpret_cast<void*>(lightGamepad), reinterpret_cast<void**>(&g_real.lightGamepad)},
        {"SDL_SetJoystickLED", in("SDL_SetJoystickLED"), reinterpret_cast<void*>(lightJoystick), reinterpret_cast<void**>(&g_real.lightJoystick)},
        {"SDL_SendGamepadEffect", in("SDL_SendGamepadEffect"), reinterpret_cast<void*>(sendGamepad), reinterpret_cast<void**>(&g_real.sendGamepad)},
        {"SDL_SendJoystickEffect", in("SDL_SendJoystickEffect"), reinterpret_cast<void*>(sendJoystick), reinterpret_cast<void**>(&g_real.sendJoystick)},
        {"ExitProcess", kernel ? reinterpret_cast<void*>(GetProcAddress(kernel, "ExitProcess")) : nullptr, reinterpret_cast<void*>(exitProcess), reinterpret_cast<void**>(&g_real.exitProcess)}};
    bool good = true;
    for (const Place& p : places) good = good && p.target && detours().prepare(p);
    if (!good) return say("pad feel: the calls of the layer cannot be listened to"), false;
    for (const Place& p : places) detours().wish(p.target, true);
    detours().commit();
    for (const Place& p : places) good = good && detours().isOn(p.target);
    if (good) return true;
    for (const Place& p : places) detours().wish(p.target, false);  // half of them are no use
    detours().commit();
    return say("pad feel: not all calls of the layer can be listened to"), false;
}

const char* word(int state) {
    return state == VINCO_PAD_WORKS ? "works" : state == VINCO_PAD_WAITS ? "waits for the end of a vibration" : state == VINCO_PAD_REFUSED ? "refused by SDL"
         : state == VINCO_PAD_TAKEN ? "the layer does it itself" : "off";
}
DWORD WINAPI work(void*) {
    g_thread = GetCurrentThreadId();
    const bool good = listen();
    {
        const std::lock_guard<std::mutex> hold(g_mutex);
        g_blind = !good;
        if (!good) g_state.light = g_state.triggers = VINCO_PAD_BLIND;
    }
    if (!good) return 0;
    letGo = giveBack;
    VincoPadState told{};
    uint64_t behindSince = 0;
    for (;;) {
        const uint64_t now = GetTickCount64();
        VincoPadFeel want;
        bool asked;
        {
            const std::lock_guard<std::mutex> hold(g_mutex);
            want = g_want, asked = now < g_until && !g_leaving;
        }
        if (overlay::gameInFront()) behindSince = 0;
        else if (!behindSince) behindSince = now;
        const bool wanted = asked && !(behindSince && now - behindSince > 500);
        if (g_leaving) g_feel.vibration.ended(now);  // the last vibration of the game may be cut short, a stiff trigger must not stay
        const bool more = g_feel.step(g_sdl, wanted ? &want : nullptr, now);
        const VincoPadState s = g_feel.state();
        {
            const std::lock_guard<std::mutex> hold(g_mutex);
            g_state = s;
        }
        if (wanted && (s.wired != told.wired || s.wireless != told.wireless || s.others != told.others || s.triggers != told.triggers || s.light != told.light) &&
            s.triggers != VINCO_PAD_WAITS) {
            told = s;
            say("pad feel: DualSense pads by cable %d, by Bluetooth %d, other pads %d; light: %s, triggers: %s", s.wired, s.wireless, s.others, word(s.light), word(s.triggers));
        }
        if (more) ResetEvent(g_free);
        else SetEvent(g_free);
        // Without a wish and with nothing left on a pad it sleeps until the next one.
        WaitForSingleObject(g_wake, more ? 30 : asked ? 100 : INFINITE);
    }
}

}  // namespace

int set(const VincoPadFeel* want, int ms, VincoPadState* out) {
    const std::lock_guard<std::mutex> hold(g_mutex);
    const bool any = want && ms > 0 && (want->light || want->triggers);
    if (any && !g_begun) {
        g_begun = true;
        g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr), g_free = CreateEventW(nullptr, TRUE, TRUE, nullptr);
        const HANDLE thread = g_wake && g_free ? CreateThread(nullptr, 0, work, nullptr, 0, nullptr) : nullptr;
        if (thread) CloseHandle(thread);
        else g_blind = true, g_state.light = g_state.triggers = VINCO_PAD_BLIND;
    }
    const uint64_t now = GetTickCount64();
    const bool slept = now >= g_until;
    if (any) g_want = *want, g_until = now + static_cast<uint64_t>(ms > 3000 ? 3000 : ms);
    else g_until = 0;
    if (g_begun && !g_blind && g_wake && (any ? slept : !slept)) SetEvent(g_wake);
    if (out) *out = g_state;
    return g_begun && !g_blind;
}

}  // namespace vinco::feel
