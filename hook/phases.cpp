// Render phases (2026-12-21): lets a plugin leave out one of the game's numbered render phases, so that the game's
// own HUD (phase 30) or its radar (phase 2) is not drawn. [Lab]
//
// Build 1.0.2.1 only. The game calls every phase through one small function (game+0x43C3890):
//     mov edx, [rcx+18h] ; mov rax, [rcx+8] ; mov rcx, [rcx+10h] ; jmp rax
// with the phase's record in rcx; the phase's number is the 32-bit value at record+0x1C. (Whose finding these facts are
// stands in the credits; the bytes were checked in the game file.)
// The detour is placed when a phase is first hidden, after the bytes at the address were
// compared, and stays from then on: only the flags below change, because placing it or taking it away stops the whole
// game for up to 80 ms. A hidden phase is simply not called. Nothing is written into the game's data.
#include "inner.h"

#include <atomic>

namespace vinco::phases {
namespace {
constexpr uintptr_t kInvokeRva = 0x43C3890;
constexpr size_t kIdOffset = 0x1C;
constexpr uint8_t kEntry[] = {0x8B, 0x51, 0x18, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B, 0x49, 0x10, 0x48, 0xFF, 0xE0};

using Invoke = void* (*)(void* record);
Invoke g_original = nullptr;
std::atomic<int> g_state{0};  // 0 not tried, 1 in place, -1 refused for this run. Written by a script only
std::atomic<bool> g_hidden[kPhases];
// A hidden phase is still drawn while the byte named here is not 0 (a screen of the game is open in it): read at the moment of
// drawing, so nothing flashes up in the frame a menu closes. One pointer says it all, so there is no moment between two flags.
std::atomic<const uint8_t*> g_drawnWhile[kPhases];  // null: stays hidden
constexpr uint8_t kAlways = 1;

bool drawNow(uint32_t phase) {
    const uint8_t* const flag = g_drawnWhile[phase].load(std::memory_order_acquire);
    return flag && *static_cast<const volatile uint8_t*>(flag) != 0;
}
void* invoke(void* record) {
    const uint32_t phase = *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(record) + kIdOffset);
    if (phase < kPhases && g_hidden[phase].load(std::memory_order_relaxed) && !drawNow(phase)) return nullptr;
    return g_original(record);
}

// The layer may have put its own jump on the function: then the first byte is E9, and our detour goes in front of it.
bool isInvoke(const uint8_t* target, bool& jump) {
    uint8_t is[sizeof(kEntry)];
    if (!readMemory(target, is, sizeof(is))) return false;
    jump = is[0] == 0xE9;
    return std::memcmp(is, kEntry, sizeof(kEntry)) == 0 || (jump && std::memcmp(is + 7, kEntry + 7, sizeof(kEntry) - 7) == 0);
}
bool place() {
    if (g_state) return g_state == 1;
    g_state = -1;
    uint8_t* const base = gameBase();
    if (!base || !knownBuild()) {
        say("phases: not the game build the address was read from, nothing changed");
        return false;
    }
    uint8_t* const target = base + kInvokeRva;
    bool jump = false;
    if (!isInvoke(target, jump)) {
        say("phases: other bytes at game+0x%llX, nothing changed", static_cast<unsigned long long>(kInvokeRva));
        return false;
    }
    Place p{};
    p.name = "render phase call";
    p.target = target;
    p.replacement = reinterpret_cast<void*>(&invoke);
    p.original = reinterpret_cast<void**>(&g_original);
    Detours& d = detours();
    if (!d.prepare(p)) return false;  // it has said why
    d.wish(target, true);
    d.commit();
    if (!d.isOn(target)) {
        say("phases: the detour did not come on, no phase can be hidden in this run");
        return false;
    }
    g_state = 1;
    say("phases: in place at game+0x%llX%s", static_cast<unsigned long long>(kInvokeRva), jump ? ", in front of the layer's jump" : "");
    return true;
}
}  // namespace

// Any thread: reads only, so it can be asked while the scripts run.
bool possible() {
    const int state = g_state;
    bool jump = false;
    return state ? state == 1 : gameBase() && knownBuild() && isInvoke(gameBase() + kInvokeRva, jump);
}
int hide(int phase, int on) {
    if (phase < 0 || phase >= kPhases) return 0;
    if (!on && g_state != 1) return 1;  // nothing was ever hidden
    if (!place()) return 0;
    if (g_hidden[phase].exchange(on != 0) != (on != 0)) say("phases: %d %s", phase, on ? "hidden" : "drawn again");
    return 1;
}
// The pause menu and the map are drawn in the HUD phase too (seen in the game 2026-12-21): the caller lifts the hiding while one
// is open. Only a flag, so it costs nothing to call every frame.
void show(int phase, int on, const uint8_t* onlyWhile) {
    if (phase < 0 || phase >= kPhases) return;
    g_drawnWhile[phase].store(!on ? nullptr : onlyWhile ? onlyWhile : &kAlways, std::memory_order_release);
}
void resetAfterPlugin() {
    for (int i = 0; i < kPhases; ++i) hide(i, 0);
    for (auto& flag : g_drawnWhile) flag.store(nullptr);
}

}  // namespace vinco::phases
