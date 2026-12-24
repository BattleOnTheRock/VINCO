#include "blocks.h"

#include <intrin.h>

#include <algorithm>
#include <cstddef>

namespace vinco::input {
namespace {

constexpr uint32_t kAllBlocks = VINCO_BLOCK_KEYBOARD | VINCO_BLOCK_PAD_NAV | VINCO_BLOCK_MOUSE | VINCO_BLOCK_LEFT_CLICK | VINCO_BLOCK_PAD_DPAD_UP;
constexpr uint32_t kSingleKeys = 0x80;  // in tick_: some of keys_ are set
static_assert((kAllBlocks & kSingleKeys) == 0 && kAllBlocks < 0x100, "what fits into the lowest byte");

constexpr uint64_t pack(uint64_t time, uint32_t what) { return time << 8 | what; }
constexpr uint32_t whatOf(uint64_t word) { return static_cast<uint32_t>(word & 0xFF); }
constexpr uint64_t timeOf(uint64_t word) { return word >> 8; }

// One bit for each physical key, whatever code it sends at the moment (the numpad changes its codes with NumLock and Shift). Sent by a
// program without a scan code: the key code instead, in the upper half.
uint32_t keyPlace(const MSG& m) {
    const uint32_t place = static_cast<uint32_t>(m.lParam >> 16) & 0x1FF;
    return (place & 0xFF) ? place : 0x200 | (static_cast<uint32_t>(m.wParam) & 0xFF) | (place & 0x100);
}

bool blocksKey(uint32_t what, int vk) {
    return (what & VINCO_BLOCK_KEYBOARD) || ((what & VINCO_BLOCK_MOUSE) && isMouseButton(vk)) || ((what & VINCO_BLOCK_LEFT_CLICK) && vk == VK_LBUTTON);
}

}  // namespace

// ---- swapped buttons --------------------------------------------------------------------------------------------------------------

bool MouseSwap::on(uint64_t now, int(WINAPI* systemMetrics)(int)) {
    uint64_t was = state_.load(std::memory_order_relaxed);
    if ((was & 2) && age(was >> 2, now) < kSwapAskedEvery) return was & 1;
    // One thread asks, the others go on with what was known.
    if (!state_.compare_exchange_strong(was, now << 2 | 2 | (was & 1), std::memory_order_relaxed)) return was & 1;
    const bool swapped = systemMetrics(SM_SWAPBUTTON) != 0;
    state_.store(now << 2 | 2 | (swapped ? 1 : 0), std::memory_order_relaxed);
    return swapped;
}

// ---- blocks -----------------------------------------------------------------------------------------------------------------------

void Blocks::ask(uint32_t what) { asked_.fetch_or(what & kAllBlocks, std::memory_order_relaxed); }

void Blocks::askKey(int vk) {
    if (vk >= 1 && vk <= 255) askedKeys_[vk / 64].fetch_or(1ull << (vk % 64), std::memory_order_relaxed);
}

void Blocks::hold(uint32_t what, uint32_t ms, uint64_t now) {
    what &= kAllBlocks;
    held_.store(what && ms ? pack(now + std::min(ms, kHeldAtMost), what) : 0, std::memory_order_release);
}

void Blocks::endTick(uint64_t now) {
    uint32_t what = asked_.exchange(0, std::memory_order_relaxed);
    std::array<uint64_t, 4> dropped{};
    for (size_t i = 0; i < 4; ++i) {
        const uint64_t asked = askedKeys_[i].exchange(0, std::memory_order_relaxed);
        dropped[i] = set_[i] & ~asked, set_[i] = asked;
        if (asked) what |= kSingleKeys;
        for (int bit = 0; asked && bit < 64; ++bit)
            if (asked >> bit & 1) keys_[i * 64 + bit].store(now << 1 | 1, std::memory_order_relaxed);
    }
    tick_.store(what ? pack(now, what) : 0, std::memory_order_release);  // after its keys: who sees the word finds them
    for (size_t i = 0; i < 4; ++i)
        for (int bit = 0; dropped[i] && bit < 64; ++bit)
            if (dropped[i] >> bit & 1) keys_[i * 64 + bit].store(0, std::memory_order_relaxed);
    // A held block that is over goes away, so that idle() is true again. Another thread may have asked anew meanwhile: then not.
    uint64_t held = held_.load(std::memory_order_relaxed);
    if (held && now >= timeOf(held)) held_.compare_exchange_strong(held, 0, std::memory_order_relaxed);
}

void Blocks::endAll() {
    asked_ = 0, tick_ = 0, held_ = 0;
    for (auto& keys : askedKeys_) keys = 0;
    for (auto& key : keys_) key = 0;
    set_ = {};
}

uint32_t Blocks::ofTick(uint64_t now) const {
    const uint64_t word = tick_.load(std::memory_order_acquire);
    return word && age(timeOf(word), now) < kTickBlockLasts ? whatOf(word) : 0;
}

uint32_t Blocks::held(uint64_t now) const {
    const uint64_t word = held_.load(std::memory_order_acquire);
    return now < timeOf(word) ? whatOf(word) : 0;
}

uint32_t Blocks::active(uint64_t now) const { return (ofTick(now) | held(now)) & kAllBlocks; }

bool Blocks::covers(int vk, uint64_t now) const {
    if (idle()) return false;
    const uint32_t tick = ofTick(now);
    if (blocksKey(tick | held(now), vk)) return true;
    if (!(tick & kSingleKeys) || vk < 1 || vk > 255) return false;
    const uint64_t key = keys_[vk].load(std::memory_order_relaxed);
    return key && age(key >> 1, now) < kTickBlockLasts;
}

bool Blocks::heldCovers(int vk, uint64_t now) const {
    return blocksKey(held(now) & (VINCO_BLOCK_KEYBOARD | VINCO_BLOCK_MOUSE), vk);
}

uint16_t Blocks::padTaken(uint64_t now) const {
    const uint32_t what = idle() ? 0 : active(now);
    // XInput's bits: 1 up, 2 down, 4 left, 8 right, 0x100 and 0x200 shoulders, 0x1000 A, 0x2000 B, 0x4000 X, 0x8000 Y.
    return static_cast<uint16_t>((what & VINCO_BLOCK_PAD_NAV ? 0xF30F : 0) | (what & VINCO_BLOCK_PAD_DPAD_UP ? 1 : 0));
}

// ---- window messages --------------------------------------------------------------------------------------------------------------

bool Messages::forGame(HWND window, const Place& place) const {
    if (!window || window == place.ours) return false;
    return !place.game || window == place.game || (place.isChild && place.isChild(place.game, window));
}

// A release reaches the game exactly when its press did. Else a button that was held down when the block began stays pressed in the game,
// or the game sees the end of a click it never saw begin.
bool Messages::buttonTaken(int vk, bool press, bool removed, const Blocks& blocks, uint64_t now) {
    const uint32_t bit = 1u << vk;
    const bool taken = press ? blocks.covers(vk, now) : (buttons_.load(std::memory_order_relaxed) & bit) != 0;
    if (removed) {
        if (press && taken) buttons_.fetch_or(bit, std::memory_order_relaxed);
        else buttons_.fetch_and(~bit, std::memory_order_relaxed);
    }
    return taken;
}

// The same for keys. A repeat of a key that is held down is taken too, but says nothing about its first press, and that one counts.
bool Messages::keyTaken(const MSG& m, bool removed, const Blocks& blocks, uint64_t now) {
    const uint32_t place = keyPlace(m);
    std::atomic<uint64_t>& word = pressed_[place / 64];
    const uint64_t bit = 1ull << (place % 64);
    const bool press = m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN;
    const bool system = m.message == WM_SYSKEYDOWN || m.message == WM_SYSKEYUP;  // Alt+Tab, Alt+F4, Alt+Enter must always work
    const bool taken = !system && (press ? (blocks.held(now) & VINCO_BLOCK_KEYBOARD) != 0 : (word.load(std::memory_order_relaxed) & bit) != 0);
    if (removed) {
        const bool repeat = press && (m.lParam >> 30 & 1);
        if (!press || !taken) word.fetch_and(~bit, std::memory_order_relaxed);
        else if (!repeat) word.fetch_or(bit, std::memory_order_relaxed);
    }
    return taken;
}

int Messages::look(MSG& m, const Place& place, const Blocks& blocks, uint64_t now) {
    const UINT kind = m.message;
    const bool mouse = kind >= WM_MOUSEFIRST && kind <= WM_MOUSELAST;
    if (!mouse && (kind < WM_KEYFIRST || kind > WM_KEYLAST)) return 0;  // nearly all messages end here
    if (place.removed && (kind == WM_KEYDOWN || kind == WM_SYSKEYDOWN) && m.wParam < sides_.size())
        sides_[m.wParam].store(now << 2 | 2 | (m.lParam >> 24 & 1), std::memory_order_relaxed);
    if (!forGame(m.hwnd, place)) return 0;

    int wheel = 0;
    bool taken = false;
    switch (kind) {
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: taken = buttonTaken(VK_LBUTTON, true, place.removed, blocks, now); break;
        case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: taken = buttonTaken(VK_RBUTTON, true, place.removed, blocks, now); break;
        case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: taken = buttonTaken(VK_MBUTTON, true, place.removed, blocks, now); break;
        case WM_LBUTTONUP: taken = buttonTaken(VK_LBUTTON, false, place.removed, blocks, now); break;
        case WM_RBUTTONUP: taken = buttonTaken(VK_RBUTTON, false, place.removed, blocks, now); break;
        case WM_MBUTTONUP: taken = buttonTaken(VK_MBUTTON, false, place.removed, blocks, now); break;
        case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK: case WM_XBUTTONUP: {
            const int which = GET_XBUTTON_WPARAM(m.wParam);
            if (which == XBUTTON1 || which == XBUTTON2)
                taken = buttonTaken(which == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2, kind != WM_XBUTTONUP, place.removed, blocks, now);
            break;
        }
        case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL:
            if (place.pointerFreed && place.removed && kind == WM_MOUSEWHEEL) wheel = GET_WHEEL_DELTA_WPARAM(m.wParam);
            taken = place.pointerFreed || (blocks.held(now) & VINCO_BLOCK_MOUSE);
            break;
        case WM_MOUSEMOVE: taken = (blocks.held(now) & VINCO_BLOCK_MOUSE) != 0; break;
        case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP: taken = keyTaken(m, place.removed, blocks, now); break;
        case WM_CHAR: taken = (blocks.held(now) & VINCO_BLOCK_KEYBOARD) != 0; break;
        default: break;
    }
    if (taken) m.message = WM_NULL;
    return wheel;
}

int Messages::keySide(int vk, uint64_t now) const {
    if (vk < 0 || vk > 255) return -1;
    const uint64_t seen = sides_[vk].load(std::memory_order_relaxed);
    return seen && age(seen >> 2, now) <= kSideKnownFor ? static_cast<int>(seen & 1) : -1;
}

// ---- raw mouse packets ------------------------------------------------------------------------------------------------------------

void RawMouse::packet(RAWINPUT& raw, size_t bytes, const Blocks& blocks, uint64_t now, bool swapped) {
    constexpr size_t kMouseBytes = offsetof(RAWINPUT, data) + sizeof(RAWMOUSE);
    if (bytes < sizeof(RAWINPUTHEADER) || raw.header.dwType != RIM_TYPEMOUSE || raw.header.dwSize > bytes || raw.header.dwSize < kMouseBytes) return;
    RAWMOUSE& mouse = raw.data.mouse;
    static constexpr struct { int vk; USHORT down, up; } kButtons[] = {
        {VK_LBUTTON, RI_MOUSE_LEFT_BUTTON_DOWN, RI_MOUSE_LEFT_BUTTON_UP},     {VK_RBUTTON, RI_MOUSE_RIGHT_BUTTON_DOWN, RI_MOUSE_RIGHT_BUTTON_UP},
        {VK_MBUTTON, RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP}, {VK_XBUTTON1, RI_MOUSE_BUTTON_4_DOWN, RI_MOUSE_BUTTON_4_UP},
        {VK_XBUTTON2, RI_MOUSE_BUTTON_5_DOWN, RI_MOUSE_BUTTON_5_UP}};
    // The mark of a taken press stays until the next press: the same packet may be read more than once.
    ULONG state = 0;  // of ulRawButtons, bit 0 the left one
    for (size_t i = 0; i < std::size(kButtons); ++i) {
        const auto& button = kButtons[i];
        const bool covered = blocks.polledTaken(button.vk, now, swapped);
        if (covered) state |= 1ul << i;
        if (mouse.usButtonFlags & button.down) {
            if (covered) buttons_.fetch_or(button.down, std::memory_order_relaxed);
            else buttons_.fetch_and(~static_cast<uint32_t>(button.down), std::memory_order_relaxed);
        }
        if (buttons_.load(std::memory_order_relaxed) & button.down) mouse.usButtonFlags &= static_cast<USHORT>(~(button.down | button.up));
    }
    mouse.ulRawButtons &= ~state;
    if (!(blocks.active(now) & VINCO_BLOCK_MOUSE)) return;
    mouse.ulRawButtons = 0;
    mouse.usFlags &= static_cast<USHORT>(~(MOUSE_MOVE_ABSOLUTE | MOUSE_VIRTUAL_DESKTOP));  // an absolute 0 would be the upper left corner
    mouse.lLastX = mouse.lLastY = 0;
    mouse.usButtonFlags &= static_cast<USHORT>(~(RI_MOUSE_WHEEL | RI_MOUSE_HWHEEL));
    mouse.usButtonData = 0;
}

void RawMouse::one(UINT command, void* data, UINT space, UINT result, const Blocks& blocks, uint64_t now, bool swapped) {
    if (command != RID_INPUT || !data || result == static_cast<UINT>(-1) || result > space || idle(blocks)) return;
    packet(*static_cast<RAWINPUT*>(data), result, blocks, now, swapped);
}

void RawMouse::many(void* data, UINT space, UINT count, const Blocks& blocks, uint64_t now, bool swapped) {
    if (!data || count == static_cast<UINT>(-1) || idle(blocks)) return;
    auto* at = static_cast<uint8_t*>(data);
    for (size_t left = space; count > 0 && left >= sizeof(RAWINPUTHEADER); --count) {
        auto& raw = *reinterpret_cast<RAWINPUT*>(at);
        const size_t bytes = raw.header.dwSize, step = (bytes + sizeof(ULONG_PTR) - 1) & ~(sizeof(ULONG_PTR) - 1);
        if (bytes < sizeof(RAWINPUTHEADER) || bytes > left) return;
        packet(raw, bytes, blocks, now, swapped);
        if (step > left) return;
        at += step, left -= step;
    }
}

// ---- pointer ----------------------------------------------------------------------------------------------------------------------

namespace {

constexpr uint64_t kPointSet = 1ull << 62, kSettling = 1ull << 63;

uint64_t packPoint(int x, int y) {
    const auto part = [](int v) { return static_cast<uint64_t>(std::clamp(v, -(1 << 30), (1 << 30) - 1) + (1 << 30)); };  // 31 bits
    return kPointSet | part(x) << 31 | part(y);
}
POINT unpackPoint(uint64_t word) {
    const auto part = [](uint64_t v) { return static_cast<LONG>(v & 0x7FFFFFFF) - (1 << 30); };
    return {part(word >> 31), part(word)};
}

int64_t packArea(const RECT& r) {  // no desktop is wider than 16 bits; games also ask for "everything" with huge numbers
    const auto part = [](LONG v) { return static_cast<uint64_t>(static_cast<uint16_t>(std::clamp<LONG>(v, -32768, 32767))); };
    return static_cast<int64_t>(part(r.left) << 48 | part(r.top) << 32 | part(r.right) << 16 | part(r.bottom));
}

}  // namespace

BOOL GamePointer::get(POINT* point, bool blocked, const Real& real) {
    if (!point) return real.get(point);
    uint64_t fixed = fixed_.load(std::memory_order_relaxed);
    if (!fixed) {
        if (!real.get(point)) return FALSE;
        if (!blocked) return TRUE;
        const uint64_t here = packPoint(point->x, point->y);  // the first question under the block
        if (fixed_.compare_exchange_strong(fixed, here, std::memory_order_relaxed)) fixed = here;
        *point = unpackPoint(fixed);
        return TRUE;
    }
    *point = unpackPoint(fixed);
    // The block has ended: the real pointer goes back to where the game thinks it is, so the camera does not jump. One thread moves it.
    if (!blocked && !(fixed & kSettling) && fixed_.compare_exchange_strong(fixed, fixed | kSettling)) {
        real.set(point->x, point->y);
        settle(fixed | kSettling, real);
    }
    return TRUE;
}

BOOL GamePointer::set(int x, int y, bool blocked, const Real& real) {
    const uint64_t point = packPoint(x, y);
    if (blocked) {
        fixed_.store(point);  // also takes the mark away: whoever is settling leaves it to the new block
        return TRUE;
    }
    // After the block the game's own point counts and nothing moves back. Until the real pointer is there, others are told this point.
    uint64_t was = fixed_.load();
    while (was && !fixed_.compare_exchange_weak(was, point | kSettling)) {}
    const BOOL done = real.set(x, y);
    if (was && !(was & kSettling)) settle(point | kSettling, real);  // else the thread that set the mark sees the new point
    return done;
}

// The real pointer was put on the point in "word". The game may have placed it on another thread meanwhile, and Windows may have done
// that one first: then it is put there once more, so the game's last point always wins.
void GamePointer::settle(uint64_t word, const Real& real) {
    while (!fixed_.compare_exchange_strong(word, 0)) {
        if (!(word & kSettling)) return;  // a new block has its own point
        const POINT last = unpackPoint(word);
        real.set(last.x, last.y);
    }
}

BOOL GamePointer::clip(const RECT* area, bool blocked, const Real& real) {
    if (!blocked && !real.clip(area)) return FALSE;
    if (area && (area->left > area->right || area->top > area->bottom)) return TRUE;  // cannot be: no wish
    const int64_t sides = area ? packArea(*area) : 0;
    int64_t was[2] = {clip_[0], clip_[1]};  // may be a mix: then the exchange fails and brings the true ones
    while (!_InterlockedCompareExchange128(clip_, (((was[1] >> 2) + 1) & 0xFFFFFFFF) << 2 | (blocked ? 0 : 2) | (area ? 1 : 0), sides, was)) {}
    return TRUE;
}

int GamePointer::show(BOOL on, bool blocked, const Real& real) {
    wish_.store(on ? 1 : 0, std::memory_order_relaxed);
    return blocked ? (on ? 1 : -1) : real.show(on);
}

GameClip GamePointer::gameClip() const {
    int64_t is[2] = {0, 0};
    _InterlockedCompareExchange128(clip_, 0, 0, is);  // reads both halves at once, changes nothing
    const auto side = [&is](int shift) { return static_cast<long>(static_cast<int16_t>(is[0] >> shift & 0xFFFF)); };
    GameClip clip;
    clip.calls = static_cast<uint32_t>(is[1] >> 2), clip.reached = (is[1] & 2) != 0, clip.confined = (is[1] & 1) != 0;
    if (clip.confined) clip.area = {side(48), side(32), side(16), side(0)};
    return clip;
}

}  // namespace vinco::input
