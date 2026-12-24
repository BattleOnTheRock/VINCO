// What is kept from the game, and until when: keys, mouse buttons, window messages, raw mouse packets, the pointer.
// Only rules. The clock (milliseconds that never go back, GetTickCount64) and the functions of Windows come from the caller, so
// tests/inputtest.cpp tries all of it without a game. hook/input.cpp stands in front of the game's functions and asks here.
//
// The threads of the game and of the layer run through this. So: no lock, no memory request, no log line, and a block always ends by itself.
// Codes of mouse buttons: plugins and window messages mean the logical button (VK_LBUTTON is the main one), GetAsyncKeyState and raw
// packets the physical one. swapButtons() turns one into the other.
#pragma once
#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>

#include "pointer.h"  // GameClip
#include "vinco/hook.h"

namespace vinco::input {

constexpr uint64_t kTickBlockLasts = 500;  // ms after the last tick ended
constexpr uint32_t kHeldAtMost = 2000;     // ms for one call of hold()
constexpr uint64_t kSideKnownFor = 400;    // ms after the message of a press
constexpr uint64_t kSwapAskedEvery = 1000; // ms

// How long ago, and 0 for a stamp that is newer than the reader's clock: another thread was faster, the stamp is fresh.
constexpr uint64_t age(uint64_t stamp, uint64_t now) { return now > stamp ? now - stamp : 0; }

constexpr bool isMouseButton(int vk) { return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2; }

constexpr int swapButtons(int vk, bool swapped) {
    if (!swapped) return vk;
    return vk == VK_LBUTTON ? VK_RBUTTON : vk == VK_RBUTTON ? VK_LBUTTON : vk;
}

// Whether the player has swapped the two main buttons. Asks Windows once a second at most, any thread.
class MouseSwap {
public:
    bool on(uint64_t now, int(WINAPI* systemMetrics)(int));

private:
    std::atomic<uint64_t> state_{0};  // time << 2 | asked before | swapped
};

// The two kinds of blocks.
//   of a tick: ask(), askKey() during a tick; counts from the end of that tick to the end of the next one, 500 ms at most
//   held:      hold(); counts at once, 2000 ms at most; the last call replaces the one before
class Blocks {
public:
    // ---- plugins ----
    void ask(uint32_t what);  // VINCO_BLOCK_..., added to what others asked for in this tick
    void askKey(int vk);      // 1..255, everything else is ignored
    void hold(uint32_t what, uint32_t ms, uint64_t now);  // any thread; what 0 or ms 0 ends it

    // ---- hook ----
    void endTick(uint64_t now);  // also after a tick that faulted
    void endAll();               // the plugins are gone

    // ---- questions, any thread ----
    // Nothing at all is blocked: two plain reads, before anybody asks for the time.
    bool idle() const { return (tick_.load(std::memory_order_relaxed) | held_.load(std::memory_order_relaxed)) == 0; }
    uint32_t active(uint64_t now) const;  // VINCO_BLOCK_... of both kinds
    uint32_t held(uint64_t now) const;    // of the held block alone
    bool covers(int vk, uint64_t now) const;      // this key or logical button; the answer to keptFromGame()
    bool heldCovers(int vk, uint64_t now) const;  // for GetKeyState
    // For GetAsyncKeyState: physical buttons.
    bool polledTaken(int vk, uint64_t now, bool swapped) const { return covers(swapButtons(vk, swapped), now); }
    uint16_t padTaken(uint64_t now) const;  // XINPUT_GAMEPAD_... bits

private:
    uint32_t ofTick(uint64_t now) const;  // with kSingleKeys

    // What and when lie in one number each, so nobody ever pairs the wish of one call with the time of another.
    std::atomic<uint64_t> tick_{0};  // end of the tick << 8 | what
    std::atomic<uint64_t> held_{0};  // when it is over << 8 | what
    std::array<std::atomic<uint64_t>, 256> keys_{};  // per key: end of the tick << 1 | 1, 0: free
    std::atomic<uint32_t> asked_{0};                 // collected in this tick
    std::array<std::atomic<uint64_t>, 4> askedKeys_{};
    std::array<uint64_t, 4> set_{};  // keys_ that are in use; tick thread only
};

// Window messages, after Windows has filled them in. Not to be asked on the overlay thread.
class Messages {
public:
    struct Place {
        HWND game = nullptr, ours = nullptr;  // the game's window (null: not known yet) and our own
        BOOL(WINAPI* isChild)(HWND parent, HWND child) = nullptr;
        bool removed = true;       // false: PeekMessage without PM_REMOVE, the same message comes again
        bool pointerFreed = false; // Pointer::freed(): the wheel is ours
    };
    // Turns a message the game must not get into WM_NULL. The answer: how far the wheel was turned for us, for Pointer::addWheel().
    int look(MSG& message, const Place& place, const Blocks& blocks, uint64_t now);

    // Which side the last press of this code came from: 1 the arrow block, 0 the numpad, -1 no press in the last 400 ms.
    int keySide(int vk, uint64_t now) const;

private:
    bool forGame(HWND window, const Place& place) const;
    bool buttonTaken(int vk, bool press, bool removed, const Blocks& blocks, uint64_t now);
    bool keyTaken(const MSG& message, bool removed, const Blocks& blocks, uint64_t now);

    std::atomic<uint32_t> buttons_{0};                  // bit = logical button whose press was taken
    std::array<std::atomic<uint64_t>, 16> pressed_{};   // the same for keys, one bit for each physical key
    std::array<std::atomic<uint64_t>, 256> sides_{};    // time << 2 | 2 | side, 0: never
};

// Raw mouse packets, after GetRawInputData or GetRawInputBuffer has filled them in. Everything else is left alone.
class RawMouse {
public:
    // GetRawInputData: space = *size before the call, result = its answer.
    void one(UINT command, void* data, UINT space, UINT result, const Blocks& blocks, uint64_t now, bool swapped);
    // GetRawInputBuffer: space = *size before the call, count = its answer.
    void many(void* data, UINT space, UINT count, const Blocks& blocks, uint64_t now, bool swapped);
    // Nothing to do for a packet, so the time need not be asked.
    bool idle(const Blocks& blocks) const { return blocks.idle() && buttons_.load(std::memory_order_relaxed) == 0; }

private:
    void packet(RAWINPUT& raw, size_t bytes, const Blocks& blocks, uint64_t now, bool swapped);

    std::atomic<uint32_t> buttons_{0};  // bit = RI_MOUSE_..._DOWN of a button whose press was taken
};

// The pointer as the game sees it. The game turns its camera by the way the pointer moved from where the game put it last, so under a
// mouse block it is shown a pointer that stands still. "blocked": the mouse block counts now.
class GamePointer {
public:
    struct Real {  // the functions of Windows behind our detours
        BOOL(WINAPI* get)(POINT*);
        BOOL(WINAPI* set)(int, int);
        BOOL(WINAPI* clip)(const RECT*);
        int(WINAPI* show)(BOOL);
    };
    BOOL get(POINT* point, bool blocked, const Real& real);
    BOOL set(int x, int y, bool blocked, const Real& real);
    BOOL clip(const RECT* area, bool blocked, const Real& real);
    int show(BOOL on, bool blocked, const Real& real);

    // For PointerDesktop: the game's last ShowCursor (1 show, 0 hide, -1 never asked) and what it did with ClipCursor.
    int wish() const { return static_cast<int>(wish_.load(std::memory_order_relaxed)); }
    GameClip gameClip() const;

private:
    // Several threads ask and tell, so the point is one number, and the clip one of 128 bits that is only touched as a whole.
    alignas(16) mutable int64_t clip_[2]{};  // the area with 16 bits a side; calls << 2 | reached << 1 | confined
    void settle(uint64_t word, const Real& real);

    std::atomic<uint64_t> fixed_{0};         // 0: none; kSettling: the block is over, one thread puts the real pointer there
    std::atomic<int64_t> wish_{-1};          // 64 bits: fills the class up to its alignment
};

}  // namespace vinco::input
