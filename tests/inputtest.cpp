// The rules of hook/blocks.* and hook/pads.*: what is kept from the game and for how long, window messages, raw mouse packets, the
// pointer that stands still, all pads as one. The clock and all pads are made up; no function of Windows is asked, no game is needed.
#include "../hook/blocks.h"
#include "../hook/pads.h"
#include "support/check.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace vinco::input;

namespace {

constexpr uint32_t kKeys = VINCO_BLOCK_KEYBOARD, kNav = VINCO_BLOCK_PAD_NAV, kMouse = VINCO_BLOCK_MOUSE, kLeft = VINCO_BLOCK_LEFT_CLICK,
                   kUp = VINCO_BLOCK_PAD_DPAD_UP;
constexpr int kMouseCodes[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};

std::string number(long long v) { return std::to_string(v); }

// What a block covers, written down a second time from the specification: polled codes, buttons not swapped.
bool shouldCover(uint32_t what, int vk) {
    const bool button = vk == 1 || vk == 2 || vk == 4 || vk == 5 || vk == 6;
    return (what & 1) || ((what & 4) && button) || ((what & 8) && vk == 1);
}

// ---- blocks -----------------------------------------------------------------------------------------------------------------------

void blocks() {
    {
        Blocks b;
        bool nothing = b.idle();
        for (int vk = -1; vk <= 300; ++vk) nothing &= !b.covers(vk, 1000) && !b.heldCovers(vk, 1000);
        check("nothing asked: nothing is taken", nothing && !b.active(1000) && !b.padTaken(1000));
        b.ask(0), b.ask(0xFFFFFF00), b.askKey(0), b.askKey(-1), b.askKey(256), b.hold(0xFFFFFF00, 1000, 1000), b.endTick(1000);
        check("nonsense asks for nothing", b.idle());
    }
    int wrong = 0;
    for (uint32_t what = 0; what < 32; ++what) {
        Blocks tick, held;
        tick.ask(what), tick.endTick(5000), held.hold(what, 2000, 5000);
        for (const uint64_t now : {4000ull, 5000ull, 5499ull})
            for (int vk = 0; vk < 256; ++vk) {
                const bool should = shouldCover(what, vk);
                wrong += tick.covers(vk, now) != should || held.covers(vk, now) != should || tick.polledTaken(vk, now, false) != should;
                wrong += tick.heldCovers(vk, now) || held.heldCovers(vk, now) != shouldCover(what & 5, vk);
            }
        for (int vk = 0; vk < 256; ++vk) wrong += tick.covers(vk, 5500) || held.covers(vk, 7000) || held.heldCovers(vk, 7000);
        wrong += tick.active(5499) != what || tick.active(5500) != 0 || held.active(6999) != what || held.active(7000) != 0 || tick.held(5000) != 0;
    }
    check("every kind of both blocks, all codes, before, at and after the end", wrong == 0, number(wrong));
    {
        Blocks b;
        b.ask(kMouse);
        const bool notYet = !b.active(100);
        b.endTick(100);
        const bool then = b.active(120) == kMouse;
        b.ask(kMouse);  // the next tick asks again and goes on for long
        const bool during = b.active(590) == kMouse;
        b.endTick(590);
        const bool on = b.active(1089) == kMouse;
        b.endTick(1000);
        check("a block of a tick counts from its end to the end of the next one", notYet && then && during && on && b.idle());
        b.ask(kKeys), b.endTick(2000);
        check("the next tick never comes: over after 500 ms", b.covers('W', 2499) && !b.covers('W', 2500) && !b.covers('W', 900000));
        b.ask(kNav), b.ask(kLeft), b.ask(kUp), b.endTick(2600);
        check("wishes of one tick add up", b.active(2600) == (kNav | kLeft | kUp));
    }
    {
        Blocks b;
        b.hold(kKeys, 100, 1000);
        check("a held block counts at once and ends by itself", b.covers('A', 1000) && b.covers('A', 1099) && !b.covers('A', 1100));
        b.hold(kKeys, 4000000000u, 1000);
        check("at most two seconds", b.active(2999) == kKeys && !b.active(3000));
        b.hold(kMouse, 50, 1000);
        check("the last call replaces the one before", b.active(1049) == kMouse && !b.active(1050));
        b.hold(kKeys, 2000, 1000), b.hold(0, 2000, 1001);
        check("0 ends it at once", b.idle());
        b.hold(kKeys, 2000, 1000), b.hold(kKeys, 0, 1001);
        check("no time ends it too", b.idle());
        b.hold(kMouse, 1000, 1000), b.ask(kKeys), b.endTick(1100);
        check("both kinds beside each other", b.active(1200) == (kKeys | kMouse) && b.held(1200) == kMouse && b.active(1600) == kMouse);
        b.endTick(1999);
        const bool stays = !b.idle();
        b.endTick(2000);
        check("a held block that is over is cleared by the next tick", stays && b.idle());
    }
    {
        Blocks b;
        b.askKey(VK_NUMPAD5), b.askKey('B'), b.askKey(255), b.askKey(64), b.askKey(63), b.askKey(1), b.endTick(1000);
        int bad = 0;
        for (int vk = 0; vk < 256; ++vk) bad += b.covers(vk, 1499) != (vk == VK_NUMPAD5 || vk == 'B' || vk == 255 || vk == 64 || vk == 63 || vk == 1);
        check("single keys without any other block, and only these", bad == 0 && !b.active(1100) && !b.padTaken(1100) && !b.heldCovers('B', 1100), number(bad));
        check("a single key runs out too", !b.covers('B', 1500) && !b.covers(255, 1500));
        b.askKey('B'), b.endTick(1100);
        check("a key nobody asks for again is free, the other stays", b.covers('B', 1200) && !b.covers(VK_NUMPAD5, 1200) && !b.covers(255, 1200));
        b.endTick(1200);
        check("the block of a single key ends with the next tick", b.idle() && !b.covers('B', 1201));
        b.askKey('B'), b.askKey('C'), b.ask(kNav), b.endTick(1300), b.hold(kKeys, 2000, 1300), b.askKey('D'), b.ask(kMouse);
        b.endAll();
        b.endTick(1301);
        check("the plugins are gone: nothing is left, not even what was being asked", b.idle() && !b.covers('B', 1301) && !b.covers('D', 1301));
        b.ask(kNav), b.endTick(1400);
        check("keys of an earlier tick do not come back", !b.covers('B', 1400));
    }
    {
        Blocks b;
        b.ask(kKeys), b.endTick(1000);
        check("a stamp newer than the reader's clock is fresh", b.covers('A', 999) && b.covers('A', 0));
        b.askKey('A'), b.endTick(1000);
        check("for a single key too", b.covers('A', 990));
        Blocks zero;
        zero.askKey('A'), zero.endTick(0);
        check("a clock at 0 is a time like any other", zero.covers('A', 0) && !zero.covers('A', 500));
    }
    {
        Blocks b;
        b.ask(kNav), b.endTick(10);
        const uint16_t nav = b.padTaken(10);
        b.ask(kUp), b.endTick(10);
        const uint16_t up = b.padTaken(10);
        b.ask(kKeys | kMouse | kLeft), b.endTick(10);
        const uint16_t nothing = b.padTaken(10);
        const uint16_t should = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_A |
                                XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
        check("pad navigation: d-pad, A, B, X, Y, shoulders; Start, Back and the sticks stay", nav == should, number(nav));
        check("d-pad up alone, and nothing for keyboard and mouse", up == XINPUT_GAMEPAD_DPAD_UP && nothing == 0);
        b.hold(kNav, 100, 10);
        check("a held block takes the pad too", b.padTaken(20) == should && b.padTaken(110) == 0);
    }
    {
        Blocks b;
        b.ask(kLeft), b.endTick(10);
        check("swapped buttons: the press of the main button is the physical right one",
              b.polledTaken(VK_RBUTTON, 10, true) && !b.polledTaken(VK_LBUTTON, 10, true) && !b.polledTaken(VK_MBUTTON, 10, true));
        b.askKey(VK_LBUTTON), b.endTick(10);
        check("a single button is the logical one", b.polledTaken(VK_RBUTTON, 10, true) && !b.polledTaken(VK_LBUTTON, 10, true) && b.covers(VK_LBUTTON, 10));
        b.ask(kMouse), b.endTick(10);
        int all = 0;
        for (const int vk : kMouseCodes) all += b.polledTaken(vk, 10, true);
        check("the mouse block takes all five either way", all == 5 && !b.polledTaken(VK_CANCEL, 10, true) && !b.polledTaken('A', 10, true));
        static int asked, answer;
        const auto metrics = [](int which) -> int { return which == SM_SWAPBUTTON ? (++asked, answer) : 0; };
        MouseSwap swap;
        answer = 1;
        bool ok = swap.on(5000, metrics) && asked == 1;
        answer = 0;
        ok &= swap.on(5999, metrics) && swap.on(4000, metrics) && asked == 1;
        ok &= !swap.on(6000, metrics) && asked == 2 && !swap.on(6500, metrics) && asked == 2;
        check("Windows is asked for swapped buttons once a second at most", ok, number(asked));
    }
}

// Several threads set, others ask. Every wish has its own time, so a pair that was never set gives itself away.
void blocksWithThreads() {
    Blocks b;
    std::atomic<bool> stop{false};
    std::atomic<int> mixed{0}, seen{0};
    std::vector<std::thread> threads;
    // At 3000 only the wishes with a long time are alive: keyboard and pad. Those with a short time are over.
    constexpr uint32_t kSet[4][2] = {{kKeys, 2000}, {kMouse, 100}, {kNav, 1999}, {kLeft | kUp, 1}};
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&, t] { while (!stop) b.hold(kSet[t][0], kSet[t][1], 1500); });
    for (int t = 0; t < 3; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 400000; ++i) {
                const uint32_t what = b.held(3000);
                mixed += what != 0 && what != kKeys && what != kNav;
                seen += what != 0;
            }
        });
    for (size_t t = 4; t < threads.size(); ++t) threads[t].join();
    stop = true;
    for (size_t t = 0; t < 4; ++t) threads[t].join();
    check("four threads hold, three ask: what and when are never mixed", mixed == 0 && seen > 0, number(mixed) + " of " + number(seen));

    Blocks c;
    stop = false, mixed = 0, seen = 0;
    std::thread ticks([&] {
        for (int i = 0; !stop; ++i) {
            if (i & 1) c.ask(kKeys), c.endTick(10000);
            else c.ask(kMouse), c.askKey('Q'), c.endTick(1000);
        }
    });
    threads.clear();
    for (int t = 0; t < 3; ++t)
        threads.emplace_back([&] {
            for (int i = 0; i < 400000; ++i) {
                const uint32_t what = c.active(10100);
                mixed += what != 0 && what != kKeys;
                mixed += c.covers('Q', 10700) || c.held(10100);
                seen += what != 0;
            }
        });
    for (auto& t : threads) t.join();
    stop = true;
    ticks.join();
    check("the same for ticks and single keys", mixed == 0 && seen > 0, number(mixed) + " of " + number(seen));
}

// ---- window messages --------------------------------------------------------------------------------------------------------------

const HWND kGame = reinterpret_cast<HWND>(0x100), kChild = reinterpret_cast<HWND>(0x110), kOurs = reinterpret_cast<HWND>(0x200),
           kDialog = reinterpret_cast<HWND>(0x300);
BOOL WINAPI isChildHere(HWND parent, HWND child) { return parent == kGame && child == kChild; }

struct Queue {
    Messages messages;
    Blocks blocks;
    Messages::Place place{kGame, kOurs, isChildHere, true, false};
    uint64_t now = 1000;
    int wheel = 0;
    bool gets(UINT kind, WPARAM w = 0, LPARAM l = 0, HWND window = kGame) {  // does the message reach the game?
        MSG m{};
        m.hwnd = window, m.message = kind, m.wParam = w, m.lParam = l;
        wheel += messages.look(m, place, blocks, now);
        if (m.message != kind && m.message != WM_NULL) check("a message becomes nothing else", false);
        return m.message == kind;
    }
    void tick(uint32_t what) { blocks.ask(what), blocks.endTick(now); }
    void hold(uint32_t what) { blocks.hold(what, 2000, now); }
    void free() { blocks.endAll(); }
};

struct Button { int vk; UINT down, twice, up; WPARAM w; };
constexpr Button kButtons[] = {{VK_LBUTTON, WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, WM_LBUTTONUP, 0},
                               {VK_RBUTTON, WM_RBUTTONDOWN, WM_RBUTTONDBLCLK, WM_RBUTTONUP, 0},
                               {VK_MBUTTON, WM_MBUTTONDOWN, WM_MBUTTONDBLCLK, WM_MBUTTONUP, 0},
                               {VK_XBUTTON1, WM_XBUTTONDOWN, WM_XBUTTONDBLCLK, WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON1)},
                               {VK_XBUTTON2, WM_XBUTTONDOWN, WM_XBUTTONDBLCLK, WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON2)}};

LPARAM keyInfo(int scan, bool arrowBlock = false, bool repeat = false) {
    return static_cast<LPARAM>(1u | static_cast<unsigned>(scan) << 16 | (arrowBlock ? 1u << 24 : 0) | (repeat ? 1u << 30 : 0));
}

void windowMessages() {
    int wrong = 0;
    for (const Button& b : kButtons)
        for (uint32_t what = 0; what < 32; ++what)
            for (const bool held : {false, true})
                for (const UINT press : {b.down, b.twice}) {
                    Queue q;
                    held ? q.hold(what) : q.tick(what);
                    const bool taken = shouldCover(what, b.vk);
                    wrong += q.gets(press, b.w) == taken;
                    q.free();
                    wrong += q.gets(b.up, b.w) == taken;  // the release follows its press, also after the block
                    wrong += !q.gets(b.up, b.w);          // and only this one
                    wrong += !q.gets(press, b.w) || !q.gets(b.up, b.w);
                    wrong += !q.gets(press, b.w);         // now the button was down before the block began
                    held ? q.hold(what) : q.tick(what);
                    wrong += !q.gets(b.up, b.w);
                }
    check("every button, every block of both kinds: a press is taken as when polled, its release goes the same way", wrong == 0, number(wrong));
    {
        Queue q;
        q.tick(kMouse);
        const bool first = !q.gets(WM_LBUTTONDOWN) && !q.gets(WM_RBUTTONDOWN);
        q.free();
        check("each button has its own release", first && q.gets(WM_MBUTTONUP) && !q.gets(WM_RBUTTONUP) && !q.gets(WM_LBUTTONUP) && q.gets(WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON1)));
        q.blocks.askKey(VK_RBUTTON), q.blocks.endTick(q.now);
        check("a button that is blocked as a single key", !q.gets(WM_RBUTTONDOWN) && q.gets(WM_LBUTTONDOWN) && !q.gets(WM_RBUTTONUP) && q.gets(WM_LBUTTONUP));
        check("an X button that does not exist passes", (q.hold(kMouse), q.gets(WM_XBUTTONDOWN, MAKEWPARAM(0, 7))));
    }
    {
        Queue q;
        q.tick(kMouse | kKeys);
        check("block of a tick: movement, wheel and keys pass, the layer's own keys must work",
              q.gets(WM_MOUSEMOVE) && q.gets(WM_MOUSEWHEEL, MAKEWPARAM(0, 120)) && q.gets(WM_MOUSEHWHEEL) && q.gets(WM_KEYDOWN, VK_F5, keyInfo(0x3F)) &&
                  q.gets(WM_KEYUP, VK_F5, keyInfo(0x3F)) && q.gets(WM_CHAR, 'a'));
        q.free(), q.hold(kMouse);
        check("held mouse block: movement and wheel are taken, keys pass", !q.gets(WM_MOUSEMOVE) && !q.gets(WM_MOUSEWHEEL, MAKEWPARAM(0, 120)) &&
              !q.gets(WM_MOUSEHWHEEL) && q.gets(WM_KEYDOWN, 'A', keyInfo(30)) && q.gets(WM_CHAR, 'a') && q.gets(WM_KEYUP, 'A', keyInfo(30)));
        q.hold(kLeft);
        check("held press of the left button: only that", q.gets(WM_MOUSEMOVE) && q.gets(WM_MOUSEWHEEL) && q.gets(WM_RBUTTONDOWN) && !q.gets(WM_LBUTTONDOWN));
        q.hold(kKeys);
        check("held keyboard block: keys, letters, buttons; movement and wheel pass", !q.gets(WM_KEYDOWN, 'A', keyInfo(30)) && !q.gets(WM_CHAR, 'a') &&
              !q.gets(WM_KEYUP, 'A', keyInfo(30)) && !q.gets(WM_RBUTTONDOWN) && q.gets(WM_MOUSEMOVE) && q.gets(WM_MOUSEWHEEL));
        q.hold(31);
        check("Alt+Tab, Alt+F4 and Alt+Enter always pass", q.gets(WM_SYSKEYDOWN, VK_TAB, keyInfo(15)) && q.gets(WM_SYSKEYUP, VK_TAB, keyInfo(15)) &&
              q.gets(WM_SYSKEYDOWN, VK_F4, keyInfo(0x3E)) && q.gets(WM_SYSCHAR, 13));
        check("other messages are not looked at", q.gets(WM_PAINT) && q.gets(WM_CLOSE) && q.gets(WM_ACTIVATE) && q.gets(WM_INPUT) && q.gets(WM_SETCURSOR));
        check("a held block does not run out into the wheel sum", q.wheel == 0);
    }
    {
        Queue q;
        const auto A = keyInfo(30), again = keyInfo(30, false, true);
        bool ok = q.gets(WM_KEYDOWN, 'A', A);
        q.hold(kKeys);
        ok &= !q.gets(WM_KEYDOWN, 'A', again) && !q.gets(WM_KEYDOWN, 'A', again);
        check("a key held down when the block begins: repeats are taken, the release passes", ok && q.gets(WM_KEYUP, 'A', A));
        ok = !q.gets(WM_KEYDOWN, 'A', A) && !q.gets(WM_KEYDOWN, 'A', again);
        q.free();
        check("the release of a taken press is taken, also after the block", ok && !q.gets(WM_KEYUP, 'A', A) && q.gets(WM_KEYUP, 'A', A));
        q.hold(kKeys), ok = !q.gets(WM_KEYDOWN, 'A', A), q.free();
        check("a repeat that passes after the block brings the press: then the release passes", ok && q.gets(WM_KEYDOWN, 'A', again) && q.gets(WM_KEYUP, 'A', A));
        q.hold(kKeys);
        ok = !q.gets(WM_KEYDOWN, 'A', A) && q.gets(WM_SYSKEYUP, 'A', A);  // Alt came between
        check("the way out over Alt leaves no mark", ok && q.gets(WM_KEYUP, 'A', A));
        ok = q.gets(WM_SYSKEYDOWN, 'A', A);
        check("a press with Alt passed, its release without Alt passes too", ok && q.gets(WM_KEYUP, 'A', A));
        ok = !q.gets(WM_KEYDOWN, VK_RETURN, keyInfo(28));
        q.free();
        ok &= q.gets(WM_KEYDOWN, VK_RETURN, keyInfo(28, true)) && q.gets(WM_KEYUP, VK_RETURN, keyInfo(28, true));
        check("two keys with one code are two keys", ok && !q.gets(WM_KEYUP, VK_RETURN, keyInfo(28)));
        q.hold(kKeys);
        ok = !q.gets(WM_KEYDOWN, VK_NUMPAD2, keyInfo(80));
        check("a numpad key that changes its code while it is down is one key", ok && !q.gets(WM_KEYUP, VK_DOWN, keyInfo(80)));
        ok = !q.gets(WM_KEYDOWN, 'A', 0) && !q.gets(WM_KEYDOWN, 'B', 0);
        q.free();
        check("sent without a scan code: told apart by code", ok && !q.gets(WM_KEYUP, 'A', 0) && !q.gets(WM_KEYUP, 'B', 0) && q.gets(WM_KEYUP, 'C', 0));
    }
    {
        Queue q;
        q.hold(kMouse | kKeys);
        check("a child of the game's window is the game", !q.gets(WM_LBUTTONDOWN, 0, 0, kChild) && !q.gets(WM_KEYDOWN, 'A', keyInfo(30), kChild));
        check("dialogs, our own window and messages without a window are left alone",
              q.gets(WM_RBUTTONDOWN, 0, 0, kDialog) && q.gets(WM_CHAR, 'a', 0, kDialog) && q.gets(WM_RBUTTONDOWN, 0, 0, kOurs) && q.gets(WM_RBUTTONDOWN, 0, 0, nullptr));
        q.place.game = nullptr;
        check("while the game's window is not known: every window but ours", !q.gets(WM_RBUTTONDOWN, 0, 0, kDialog) && q.gets(WM_RBUTTONDOWN, 0, 0, kOurs) &&
              q.gets(WM_RBUTTONDOWN, 0, 0, nullptr));
        q.place.game = kGame, q.place.isChild = nullptr;
        check("without a function for children only the window itself", q.gets(WM_MOUSEMOVE, 0, 0, kChild) && !q.gets(WM_MOUSEMOVE));
    }
    {
        Queue q;
        q.place.pointerFreed = true;
        const WPARAM up = MAKEWPARAM(0, 120), down = MAKEWPARAM(MK_CONTROL, static_cast<WORD>(-240));
        bool ok = !q.gets(WM_MOUSEWHEEL, up) && !q.gets(WM_MOUSEWHEEL, up) && !q.gets(WM_MOUSEWHEEL, down) && !q.gets(WM_MOUSEWHEEL, up);
        ok &= !q.gets(WM_MOUSEHWHEEL, up) && q.gets(WM_MOUSEWHEEL, up, 0, kDialog);
        check("pointer freed: the wheel is ours, 120 a notch, sideways does not count", ok && q.wheel == 120, number(q.wheel));
        check("the pointer alone takes nothing else", q.gets(WM_MOUSEMOVE) && q.gets(WM_LBUTTONDOWN) && q.gets(WM_LBUTTONUP));
        q.place.pointerFreed = false;
        check("else the game keeps it", q.gets(WM_MOUSEWHEEL, up) && q.wheel == 120);
    }
    {
        Queue q;  // PeekMessage without PM_REMOVE
        q.hold(kKeys | kMouse), q.place.pointerFreed = true, q.place.removed = false;
        bool ok = !q.gets(WM_LBUTTONDOWN) && !q.gets(WM_KEYDOWN, VK_DOWN, keyInfo(80, true)) && !q.gets(WM_MOUSEWHEEL, MAKEWPARAM(0, 120));
        ok &= q.wheel == 0 && q.messages.keySide(VK_DOWN, q.now) == -1;
        check("a look that leaves the message gets the same answer and changes nothing", ok && q.gets(WM_LBUTTONUP) && q.gets(WM_KEYUP, VK_DOWN, keyInfo(80, true)));
        q.place.removed = true;
        ok = !q.gets(WM_LBUTTONDOWN) && !q.gets(WM_KEYDOWN, 'A', keyInfo(30));
        q.place.removed = false;
        ok &= !q.gets(WM_LBUTTONUP) && !q.gets(WM_LBUTTONUP) && !q.gets(WM_KEYUP, 'A', keyInfo(30));
        q.place.removed = true;
        check("the release is still taken when it is fetched", ok && !q.gets(WM_LBUTTONUP) && !q.gets(WM_KEYUP, 'A', keyInfo(30)));
    }
}

void arrowOrNumpad() {
    Queue q;
    const auto side = [&](int vk) { return q.messages.keySide(vk, q.now); };
    check("no press seen: not known", side(VK_DOWN) == -1 && side(-1) == -1 && side(256) == -1);
    q.gets(WM_KEYDOWN, VK_DOWN, keyInfo(80, true));
    const bool arrow = side(VK_DOWN) == 1 && side(VK_UP) == -1;
    q.gets(WM_KEYDOWN, VK_DOWN, keyInfo(80));
    check("arrow block 1, numpad 0, the last press counts", arrow && side(VK_DOWN) == 0);
    q.gets(WM_KEYUP, VK_DOWN, keyInfo(80, true));
    check("a release says nothing", side(VK_DOWN) == 0);
    q.now += 400;
    const bool still = side(VK_DOWN) == 0;
    q.now += 1;
    check("for 400 ms", still && side(VK_DOWN) == -1);
    q.now -= 1000;
    check("a stamp from another thread that is a little newer counts", side(VK_DOWN) == 0);
    q.now += 1000, q.hold(kKeys);
    check("noted although the message is taken", !q.gets(WM_KEYDOWN, VK_INSERT, keyInfo(82)) && side(VK_INSERT) == 0);
    q.gets(WM_SYSKEYDOWN, VK_HOME, keyInfo(71, true));
    q.gets(WM_KEYDOWN, VK_END, keyInfo(79, true), kDialog);
    q.gets(WM_KEYDOWN, 5000, keyInfo(79, true));
    check("with Alt held and in every window", side(VK_HOME) == 1 && side(VK_END) == 1);
}

// ---- raw mouse packets ------------------------------------------------------------------------------------------------------------

constexpr UINT kMouseBytes = offsetof(RAWINPUT, data) + sizeof(RAWMOUSE);

RAWINPUT mousePacket(USHORT buttons, LONG x = 0, LONG y = 0, USHORT data = 0, USHORT flags = MOUSE_MOVE_RELATIVE) {
    RAWINPUT r{};
    r.header.dwType = RIM_TYPEMOUSE, r.header.dwSize = kMouseBytes;
    r.data.mouse.usFlags = flags, r.data.mouse.usButtonFlags = buttons, r.data.mouse.usButtonData = data;
    r.data.mouse.lLastX = x, r.data.mouse.lLastY = y;
    return r;
}
bool same(const RAWINPUT& a, const RAWINPUT& b) { return std::memcmp(&a, &b, kMouseBytes) == 0; }

struct Raw {
    RawMouse raw;
    Blocks blocks;
    bool swapped = false;
    RAWINPUT through(RAWINPUT r) {
        raw.one(RID_INPUT, &r, sizeof r, r.header.dwSize, blocks, 1000, swapped);
        return r;
    }
    USHORT buttons(USHORT flags) { return through(mousePacket(flags)).data.mouse.usButtonFlags; }
    void tick(uint32_t what) { blocks.ask(what), blocks.endTick(1000); }
};

void rawPackets() {
    constexpr struct { int vk; USHORT down, up; } kRaw[] = {{VK_LBUTTON, 1, 2}, {VK_RBUTTON, 4, 8}, {VK_MBUTTON, 0x10, 0x20}, {VK_XBUTTON1, 0x40, 0x80}, {VK_XBUTTON2, 0x100, 0x200}};
    int wrong = 0;
    for (const auto& b : kRaw)
        for (uint32_t what = 0; what < 32; ++what)
            for (const bool held : {false, true})
                for (const bool swapped : {false, true}) {
                    Raw r;
                    r.swapped = swapped;
                    const auto on = [&] { held ? r.blocks.hold(what, 2000, 1000) : r.tick(what); };
                    const int logical = !swapped ? b.vk : b.vk == VK_LBUTTON ? VK_RBUTTON : b.vk == VK_RBUTTON ? VK_LBUTTON : b.vk;
                    const bool taken = shouldCover(what, logical);
                    on();
                    wrong += r.buttons(b.down) != (taken ? 0 : b.down);
                    r.blocks.endAll();
                    wrong += r.buttons(b.up) != (taken ? 0 : b.up);
                    wrong += r.buttons(b.up) != (taken ? 0 : b.up);  // the same packet read twice
                    wrong += r.buttons(b.down) != b.down;
                    on();
                    wrong += r.buttons(b.up) != b.up;                // was down before the block began
                    r.blocks.endAll();
                    wrong += r.buttons(b.down | b.up) != (b.down | b.up);
                    on();
                    wrong += r.buttons(b.down | b.up) != (taken ? 0 : (b.down | b.up));
                }
    check("every button, every block, swapped or not: the release goes the way of its press", wrong == 0, number(wrong));
    {
        Raw r;
        const RAWINPUT moved = mousePacket(RI_MOUSE_WHEEL, 12, -7, 120);
        check("nothing blocked: nothing changes", same(r.through(moved), moved) && r.raw.idle(r.blocks));
        r.tick(kKeys);
        check("keyboard block: movement and wheel stay, one looks around with the free camera", same(r.through(moved), moved) && !r.raw.idle(r.blocks));
        r.tick(kLeft);
        RAWINPUT both = mousePacket(RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN | RI_MOUSE_WHEEL, 3, 4, 120);
        both.data.mouse.ulRawButtons = 7;
        const RAWINPUT left = r.through(both);
        check("press of the left button: only that goes", left.data.mouse.usButtonFlags == (RI_MOUSE_RIGHT_BUTTON_DOWN | RI_MOUSE_WHEEL) && left.data.mouse.lLastX == 3 &&
              left.data.mouse.lLastY == 4 && left.data.mouse.usButtonData == 120 && left.data.mouse.ulRawButtons == 6);
        r.tick(kNav | kUp);
        check("pad blocks do not touch the mouse", same(r.through(moved), moved));
        r.tick(kMouse);
        RAWINPUT tablet = mousePacket(RI_MOUSE_WHEEL | RI_MOUSE_HWHEEL, 30000, 20000, 120, MOUSE_MOVE_ABSOLUTE | MOUSE_VIRTUAL_DESKTOP | MOUSE_MOVE_NOCOALESCE);
        tablet.data.mouse.ulRawButtons = 5;
        RAWMOUSE m = r.through(tablet).data.mouse;
        check("mouse block: no movement, no wheel, an absolute packet becomes a relative one",
              m.lLastX == 0 && m.lLastY == 0 && m.usButtonFlags == 0 && m.usButtonData == 0 && m.ulRawButtons == 0 && m.usFlags == MOUSE_MOVE_NOCOALESCE);
    }
    {
        Raw r;
        r.tick(kKeys | kMouse);
        const RAWINPUT press = mousePacket(RI_MOUSE_LEFT_BUTTON_DOWN, 5, 5);
        const auto untouched = [&](RAWINPUT p, UINT command, UINT space, UINT result) {
            RAWINPUT copy = p;
            r.raw.one(command, &copy, space, result, r.blocks, 1000, false);
            return std::memcmp(&copy, &p, sizeof p) == 0;
        };
        check("only packets, not their heads or names", untouched(press, RID_HEADER, kMouseBytes, kMouseBytes));
        check("a failed call", untouched(press, RID_INPUT, kMouseBytes, static_cast<UINT>(-1)));
        check("an answer that does not fit the buffer", untouched(press, RID_INPUT, kMouseBytes - 1, kMouseBytes));
        check("an answer shorter than a head, or than the packet says", untouched(press, RID_INPUT, 100, sizeof(RAWINPUTHEADER) - 1) && untouched(press, RID_INPUT, 100, kMouseBytes - 1) && untouched(press, RID_INPUT, 100, 0));
        RAWINPUT odd = press;
        odd.header.dwSize = kMouseBytes - 1;
        check("a packet too short for a mouse", untouched(odd, RID_INPUT, sizeof odd, sizeof odd));
        odd.header.dwSize = 0xFFFFFFFF;
        check("a packet that claims to be endless", untouched(odd, RID_INPUT, sizeof odd, sizeof odd));
        odd = press, odd.header.dwType = RIM_TYPEKEYBOARD;
        check("keyboard packets are never touched", untouched(odd, RID_INPUT, sizeof odd, kMouseBytes));
        odd.header.dwType = RIM_TYPEHID;
        check("nor those of other devices", untouched(odd, RID_INPUT, sizeof odd, kMouseBytes));
        r.raw.one(RID_INPUT, nullptr, 0, kMouseBytes, r.blocks, 1000, false);
        r.raw.many(nullptr, 0, 3, r.blocks, 1000, false);
        check("a question for the size only", true);
    }
    {
        // Mouse, keyboard with an odd length, mouse, a device with 5 bytes, mouse; then bytes that nobody may touch.
        std::vector<uint64_t> room(64, 0x7777777777777777);
        auto* bytes = reinterpret_cast<uint8_t*>(room.data());
        std::vector<size_t> at;
        size_t end = 0;
        const auto add = [&](DWORD type, DWORD size) {
            RAWINPUT r = mousePacket(RI_MOUSE_LEFT_BUTTON_DOWN, 9, 9);
            r.header.dwType = type, r.header.dwSize = size;
            std::memcpy(bytes + end, &r, std::min<size_t>(size, sizeof r));
            at.push_back(end), end += (size + 7) & ~7u;
        };
        add(RIM_TYPEMOUSE, kMouseBytes), add(RIM_TYPEKEYBOARD, sizeof(RAWINPUTHEADER) + 13), add(RIM_TYPEMOUSE, kMouseBytes);
        add(RIM_TYPEHID, sizeof(RAWINPUTHEADER) + 5), add(RIM_TYPEMOUSE, kMouseBytes);
        const std::vector<uint64_t> before = room;
        const auto cleaned = [&](size_t i) { return reinterpret_cast<RAWINPUT*>(bytes + at[i])->data.mouse.lLastX == 0; };
        const auto kept = [&](size_t from, size_t to) { return std::memcmp(bytes + from, reinterpret_cast<const uint8_t*>(before.data()) + from, to - from) == 0; };
        Raw r;
        r.tick(kMouse);
        r.raw.many(bytes, static_cast<UINT>(end), 5, r.blocks, 1000, false);
        check("several packets in one buffer: the mouse ones are cleaned, those between are not", cleaned(0) && cleaned(2) && cleaned(4) &&
              kept(at[1], at[2]) && kept(at[3], at[4]) && kept(end, room.size() * 8));
        room = before;
        r.raw.many(bytes, static_cast<UINT>(end), 1, r.blocks, 1000, false);
        check("not more than Windows filled in", cleaned(0) && kept(at[1], room.size() * 8));
        room = before;
        r.raw.many(bytes, static_cast<UINT>(at[4] + kMouseBytes - 8), 500, r.blocks, 1000, false);
        check("never past the end of the buffer", cleaned(2) && kept(at[4], room.size() * 8));
        // The last packet ends with the buffer, its rounded length does not; Windows is said to have filled in more. What follows looks
        // like one more packet, and then a length that ends every walk.
        room = before;
        const RAWINPUT trap = mousePacket(RI_MOUSE_LEFT_BUTTON_DOWN, 9, 9);
        std::memcpy(bytes + at[4], &trap, kMouseBytes);
        std::memset(bytes + at[4] + kMouseBytes, 0, sizeof(RAWINPUTHEADER));
        const std::vector<uint64_t> trapped = room;
        r.raw.many(bytes, static_cast<UINT>(at[3] + sizeof(RAWINPUTHEADER) + 5), 500, r.blocks, 1000, false);
        check("nor when the last packet has an odd length and the count is too large",
              cleaned(0) && cleaned(2) && std::memcmp(bytes + at[3], reinterpret_cast<const uint8_t*>(trapped.data()) + at[3], room.size() * 8 - at[3]) == 0);
        room = before;
        r.raw.many(bytes, static_cast<UINT>(end), static_cast<UINT>(-1), r.blocks, 1000, false);
        check("a failed call for the buffer", room == before);
        reinterpret_cast<RAWINPUT*>(bytes + at[1])->header.dwSize = 3;
        std::vector<uint64_t> broken = room;
        r.raw.many(bytes, static_cast<UINT>(end), 5, r.blocks, 1000, false);
        check("a wrong length ends the walk", cleaned(0) && std::memcmp(bytes + at[1], reinterpret_cast<uint8_t*>(broken.data()) + at[1], room.size() * 8 - at[1]) == 0);
        room = before;
        reinterpret_cast<RAWINPUT*>(bytes + at[1])->header.dwSize = 0xFFFFFFF9;  // rounded up in 32 bits this would be 0
        broken = room;
        r.raw.many(bytes, static_cast<UINT>(end), 5, r.blocks, 1000, false);
        check("so does an absurd one", cleaned(0) && std::memcmp(bytes + at[1], reinterpret_cast<uint8_t*>(broken.data()) + at[1], room.size() * 8 - at[1]) == 0);
    }
}

// ---- pointer ----------------------------------------------------------------------------------------------------------------------

struct Desktop { POINT at{100, 100}; int moves = 0, clips = 0, counter = 0; bool works = true, null = false; RECT area{}; } desktop;
const GamePointer::Real kReal{
    [](POINT* p) -> BOOL { if (!p || !desktop.works) return FALSE; *p = desktop.at; return TRUE; },
    [](int x, int y) -> BOOL { desktop.at = {x, y}, ++desktop.moves; return TRUE; },
    [](const RECT* r) -> BOOL { if (!desktop.works) return FALSE; ++desktop.clips, desktop.null = !r; if (r) desktop.area = *r; return TRUE; },
    [](BOOL on) -> int { return desktop.counter += on ? 1 : -1; }};

// A desktop on which something else happens while a pointer is being placed: before Windows has moved it, or just after.
GamePointer* racing = nullptr;
void (*meanwhile)() = nullptr;
bool windowsFirst = false;
const GamePointer::Real kRacing{
    kReal.get,
    [](int x, int y) -> BOOL {
        const auto other = std::exchange(meanwhile, nullptr);
        if (other && !windowsFirst) other();
        kReal.set(x, y);
        if (other && windowsFirst) other();
        return TRUE;
    },
    kReal.clip, kReal.show};

void pointerAfterTheBlock() {
    POINT p{};
    const auto stands = [](LONG x) { return desktop.at.x == x && desktop.at.y == x; };
    int wrong[4]{};
    for (const bool after : {false, true}) {
        const auto start = [&](GamePointer& g, void (*other)()) {
            desktop = {}, racing = &g, windowsFirst = after;
            g.set(5, 5, true, kRacing);
            meanwhile = other;
        };
        static constexpr auto kPlace = [](int x, bool blocked) { racing->set(x, x, blocked, kRacing); };
        {
            GamePointer g;  // the fault: 5 came after 700
            start(g, [] { kPlace(700, false); });
            g.get(&p, false, kRacing);
            wrong[0] += !stands(700) || !g.get(&p, false, kRacing) || p.x != 700;
            desktop.at = {1, 1};
            wrong[0] += !g.get(&p, false, kRacing) || p.x != 1;  // and it is over
        }
        {
            GamePointer g;
            start(g, [] { kPlace(700, false), kPlace(800, false); });
            g.get(&p, false, kRacing);
            wrong[1] += !stands(800);
            start(g, [] { kPlace(700, false); });  // two threads place it: whoever came last
            g.set(600, 600, false, kRacing);
            wrong[1] += !stands(700);
            desktop.at = {1, 1};
            wrong[1] += !g.get(&p, false, kRacing) || p.x != 1;
        }
        {
            GamePointer g;  // asked by others while it is on its way: the point, and nobody else moves it
            static POINT seen;
            seen = {};
            start(g, [] { racing->get(&seen, false, kRacing); });
            g.get(&p, false, kRacing);
            wrong[2] += seen.x != 5 || p.x != 5 || desktop.moves != 1 || !stands(5);
            seen = {};
            start(g, [] { racing->get(&seen, false, kRacing); });
            g.set(700, 700, false, kRacing);
            wrong[2] += seen.x != 700 || desktop.moves != 1 || !stands(700);
        }
        {
            GamePointer g;  // a new block begins meanwhile: its point stays
            start(g, [] { kPlace(300, true); });
            g.get(&p, false, kRacing);
            wrong[3] += desktop.moves != 1 || !g.get(&p, true, kRacing) || p.x != 300 || desktop.moves != 1;
            wrong[3] += !g.get(&p, false, kRacing) || !stands(300);
        }
    }
    check("the game places it on another thread while it goes back: the game's point wins", wrong[0] == 0, number(wrong[0]));
    check("placed twice meanwhile, or by two threads: the last point wins", wrong[1] == 0, number(wrong[1]));
    check("asked meanwhile: the point it goes to, moved once", wrong[2] == 0, number(wrong[2]));
    check("a new block meanwhile keeps its own point", wrong[3] == 0, number(wrong[3]));

    // The same with threads that run freely. The made-up Windows moves the pointer as one number.
    static std::atomic<int> real, holds;
    static const GamePointer::Real kFree{
        [](POINT* q) -> BOOL { q->x = q->y = real; return TRUE; },
        [](int x, int) -> BOOL { for (int i = holds; i > 0; --i) YieldProcessor(); real = x; return TRUE; }, kReal.clip, kReal.show};
    GamePointer g;
    std::atomic<int> round{0}, done{0};
    constexpr int kRounds = 30000;
    std::vector<std::thread> threads;
    for (int who = 0; who < 2; ++who)
        threads.emplace_back([&, who] {
            for (int n = 1; n <= kRounds; ++n) {
                while (round.load() < n) std::this_thread::yield();
                POINT q{};
                for (int i = n * (who + 3) % 61; i > 0; --i) YieldProcessor();
                if (who == 0) g.get(&q, false, kFree);
                else g.set(700, 700, false, kFree);
                ++done;
            }
        });
    int undone = 0;
    for (int n = 1; n <= kRounds; ++n) {
        real = 9, holds = n % 40, done = 0;
        g.set(5, 5, true, kFree);
        round = n;
        while (done.load() < 2) std::this_thread::yield();
        POINT q{};
        undone += real != 700 || !g.get(&q, false, kFree) || q.x != 700;
    }
    for (auto& thread : threads) thread.join();
    check("30,000 ends of a block, asked and placed on two threads: the game's point is never undone", undone == 0, number(undone));
}

void pointer() {
    desktop = {};
    GamePointer g;
    POINT p{};
    const auto at = [&](LONG x, LONG y) { return p.x == x && p.y == y; };
    check("nothing blocked: the real pointer", g.get(&p, false, kReal) && at(100, 100) && g.set(50, 60, false, kReal) && desktop.at.x == 50 && desktop.moves == 1);
    bool ok = g.get(&p, true, kReal) && at(50, 60);
    desktop.at = {900, 700};
    check("under the block it stands where it was at the first question", ok && g.get(&p, true, kReal) && at(50, 60) && g.get(&p, true, kReal) && at(50, 60));
    ok = g.set(-1920, 540, true, kReal) && desktop.at.x == 900 && desktop.moves == 1;
    check("the game's own point becomes the fixed one, the real pointer stays with the menu", ok && g.get(&p, true, kReal) && at(-1920, 540));
    ok = g.get(&p, false, kReal) && at(-1920, 540) && desktop.at.x == -1920 && desktop.at.y == 540 && desktop.moves == 2;
    desktop.at = {1, 2};
    check("after the block the first question puts it back, once", ok && g.get(&p, false, kReal) && at(1, 2) && desktop.moves == 2);
    g.get(&p, true, kReal), desktop.at = {900, 700};
    ok = g.set(33, 44, false, kReal) && desktop.at.x == 33 && desktop.moves == 3;
    check("the game places it first after the block: that counts, nothing moves back", ok && g.get(&p, false, kReal) && at(33, 44) && desktop.moves == 3);
    desktop.works = false;
    check("an error of Windows stays an error, blocked or not", !g.get(&p, false, kReal) && !g.get(&p, true, kReal) && !g.get(nullptr, true, kReal));
    desktop.works = true;
    g.set(5, 5, true, kReal);
    check("no place for the answer: no crash", !g.get(nullptr, true, kReal) && !g.get(nullptr, false, kReal) && g.get(&p, true, kReal) && at(5, 5));
    g.set(2147483647, -2147483647 - 1, true, kReal);
    check("a point far outside does not turn round", g.get(&p, true, kReal) && p.x > 1000000 && p.y < -1000000);
    g.set(0, 0, true, kReal);
    check("the upper left corner is a point too", g.get(&p, true, kReal) && at(0, 0));

    desktop = {};
    GamePointer c;
    const auto is = [&](uint32_t calls, bool reached, bool confined, long l = 0, long t = 0, long r = 0, long b = 0) {
        const vinco::GameClip clip = c.gameClip();
        return clip.calls == calls && clip.reached == reached && clip.confined == confined && clip.area == vinco::PointerArea{l, t, r, b};
    };
    check("no clip asked for", is(0, false, false));
    const RECT screen{-1920, -5, 1920, 1080};
    ok = c.clip(&screen, true, kReal) && desktop.clips == 0;
    check("under the block the clip is noted and success told", ok && is(1, false, true, -1920, -5, 1920, 1080));
    ok = c.clip(nullptr, true, kReal) && desktop.clips == 0;
    check("lifting the clip is a wish too", ok && is(2, false, false));
    const RECT small{10, 10, 20, 20}, wild{-2147483647, -2147483647, 2147483647, 2147483647}, wrong{9, 9, 3, 3};
    ok = c.clip(&small, false, kReal) && desktop.clips == 1 && desktop.area.right == 20;
    check("nothing blocked: it reaches Windows and is noted as well", ok && is(3, true, true, 10, 10, 20, 20));
    desktop.works = false;
    check("a clip Windows refuses is an error and changes nothing", !c.clip(nullptr, false, kReal) && is(3, true, true, 10, 10, 20, 20));
    ok = c.clip(&wrong, true, kReal) && is(3, true, true, 10, 10, 20, 20);
    check("an area that cannot be is no wish; a huge one means the whole desktop", ok && c.clip(&wild, true, kReal) && is(4, false, true, -32768, -32768, 32767, 32767));

    desktop = {};
    GamePointer s;
    ok = s.wish() == -1 && s.show(FALSE, true, kReal) == -1 && s.wish() == 0 && s.show(TRUE, true, kReal) == 1 && s.wish() == 1 && desktop.counter == 0;
    check("ShowCursor under the block: 1 and -1, the counter is not touched, the wish is noted", ok);
    check("else it passes", s.show(FALSE, false, kReal) == -1 && s.wish() == 0 && s.show(FALSE, false, kReal) == -2 && s.show(TRUE, false, kReal) == -1 && s.wish() == 1);

    GamePointer many;
    std::vector<std::thread> clippers;
    std::atomic<int> mixed{0}, working{2};
    for (int i = 1; i <= 2; ++i)
        clippers.emplace_back([&, i] {
            const RECT mine{i, i, i * 100, i * 100};
            for (int n = 0; n < 100000; ++n) many.clip(i == 2 && n % 3 == 0 ? nullptr : &mine, true, kReal);
            --working;
        });
    while (working) {
        const vinco::GameClip clip = many.gameClip();
        mixed += clip.confined ? clip.area.left != clip.area.top || clip.area.right != clip.area.left * 100 || clip.area.bottom != clip.area.right : clip.area.right != 0;
    }
    for (auto& thread : clippers) thread.join();
    check("clips from two threads: each is counted, none is mixed", mixed == 0 && many.gameClip().calls == 200000, number(many.gameClip().calls));

    // Several threads place it, others ask: never half of one point and half of another.
    GamePointer t;
    std::atomic<bool> stop{false};
    std::atomic<int> torn{0};
    t.set(1, 1, true, kReal);
    std::vector<std::thread> threads;
    for (int i = 1; i <= 2; ++i) threads.emplace_back([&, i] { while (!stop) t.set(i * 1000, i * 1000, true, kReal); });
    std::thread asks([&] {
        for (int i = 0; i < 400000; ++i) {
            POINT q{};
            t.get(&q, true, kReal);
            torn += q.x != q.y;
        }
    });
    asks.join(), stop = true;
    for (auto& thread : threads) thread.join();
    check("asked and placed on several threads: one number", torn == 0, number(torn));
}

// ---- pads -------------------------------------------------------------------------------------------------------------------------

int bits(uint32_t v) { int n = 0; for (; v; v &= v - 1) ++n; return n; }
void* pad(int i) { return reinterpret_cast<void*>(static_cast<uintptr_t>(0x5000 + i * 0x40)); }

void merging() {
    XINPUT_GAMEPAD all{}, a{}, b{};
    a.wButtons = XINPUT_GAMEPAD_A, a.bLeftTrigger = 200, a.bRightTrigger = 10, a.sThumbLX = 100, a.sThumbLY = -200, a.sThumbRX = -32768, a.sThumbRY = -32768;
    b.wButtons = XINPUT_GAMEPAD_B, b.bLeftTrigger = 100, b.bRightTrigger = 31, b.sThumbLX = 0, b.sThumbLY = 301, b.sThumbRX = 32767, b.sThumbRY = 32767;
    mergePad(all, a), mergePad(all, b);
    check("two pads: buttons together, each trigger and each stick from the stronger one",
          all.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B) && all.bLeftTrigger == 200 && all.bRightTrigger == 31 && all.sThumbLX == 0 && all.sThumbLY == 301 &&
              all.sThumbRX == -32768 && all.sThumbRY == -32768);
    XINPUT_GAMEPAD first{}, second{};
    first.sThumbLX = 300, second.sThumbLX = -180, second.sThumbLY = 240;
    first.sThumbRX = -7, first.sThumbRY = 24, second.sThumbRX = 25;
    XINPUT_GAMEPAD none{}, turned{};
    mergePad(none, first), mergePad(none, second), mergePad(turned, second), mergePad(turned, first);
    check("sticks pushed equally far: the first pad's, never a mix",
          none.sThumbLX == 300 && none.sThumbLY == 0 && none.sThumbRX == -7 && none.sThumbRY == 24 && turned.sThumbLX == -180 && turned.sThumbLY == 240 &&
              turned.sThumbRX == 25 && turned.sThumbRY == 0);
    XINPUT_GAMEPAD straight{}, slanted{}, both{};
    straight.sThumbLX = -290, slanted.sThumbLX = 200, slanted.sThumbLY = 200;
    mergePad(both, slanted), mergePad(both, straight);
    check("how far is the distance from the middle, not the sum of the axes", both.sThumbLX == -290 && both.sThumbLY == 0);
    XINPUT_GAMEPAD corner{}, edge{}, ends{};
    corner.sThumbLX = corner.sThumbLY = -32768, edge.sThumbLX = 32767, edge.sThumbLY = -32767;
    mergePad(ends, edge), mergePad(ends, corner);
    check("both axes at their end do not run over", ends.sThumbLX == -32768 && ends.sThumbLY == -32768);
    XINPUT_GAMEPAD alone{};
    mergePad(alone, a);
    check("one pad alone comes out as it is", std::memcmp(&alone, &a, sizeof a) == 0);
    XINPUT_GAMEPAD t{};
    t.bLeftTrigger = 30, t.bRightTrigger = 31;
    const bool one = triggersPressed(t) == kRightTrigger;
    t.bLeftTrigger = 255, t.bRightTrigger = 0;
    check("a trigger counts above 30", one && triggersPressed(t) == kLeftTrigger);
}

void xinputPlaces() {
    XInputPlaces x;
    bool ok = true;
    for (int i = 0; i < 4; ++i) ok &= x.due(i, 10000), x.answered(i, i == 1, 10000);
    check("all four at the first tick", ok && !x.due(-1, 10000) && !x.due(4, 10000));
    for (const uint64_t step : {16ull, 40ull, 700ull, 2500ull}) {
        XInputPlaces y;
        std::vector<uint64_t> asked[4];
        uint64_t lastEmpty = 0;
        int close = 0, soon = 0;
        for (uint64_t now = 50000; now < 150000; now += step)
            for (int i = 0; i < 4; ++i) {
                if (!y.due(i, now)) continue;
                if (i != 1 && !asked[i].empty()) close += now - lastEmpty < 500 , soon += now - asked[i].back() < 2000;
                if (i != 1) lastEmpty = now;
                asked[i].push_back(now), y.answered(i, i == 1, now);
            }
        const size_t least = std::min({asked[0].size(), asked[2].size(), asked[3].size()}), rounds = (100000 + step - 1) / step;
        check("a tick every " + number(step) + " ms: the pad each tick, an empty place after 2 s, never two within half a second, none forgotten",
              asked[1].size() == rounds && close == 0 && soon == 0 && least >= std::min<size_t>(12, rounds / 4), number(least));
    }
    XInputPlaces z;
    for (int i = 0; i < 4; ++i) z.answered(i, i == 0, 1000);
    z.answered(0, false, 1500);
    ok = !z.due(0, 3499) && z.due(1, 3000);
    z.answered(1, true, 3000);
    check("a pad that is pulled out becomes an empty place, a new one is there at once", ok && z.due(1, 3001) && !z.due(0, 3001));
}

void sdlPads() {
    constexpr uint16_t kShould[] = {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_BACK, 0, XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_LEFT_THUMB,
                                    XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
                                    XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT};
    int wrong = 0;
    for (int n = -2; n < 30; ++n) {
        SdlPads s;
        XINPUT_GAMEPAD on{}, off{};
        s.button(pad(1), n, true, 100), s.merge(on, 100), s.button(pad(1), n, false, 101), s.merge(off, 101);
        const uint16_t should = n >= 0 && n < 15 ? kShould[n] : uint16_t{0};
        wrong += on.wButtons != should || off.wButtons != 0 || sdlButtonBit(n) != should;
    }
    check("all of SDL's buttons, those we do not know are left out", wrong == 0, number(wrong));
    {
        SdlPads s;
        constexpr struct { int16_t in; int stick, turned, trigger; } kValues[] = {{0, 0, 0, 0},           {32767, 32767, -32767, 255}, {-32768, -32768, 32767, 0}, {-1, -1, 1, 0},
                                                                                 {127, 127, -127, 0}, {128, 128, -128, 1},         {-32767, -32767, 32767, 0}, {3968, 3968, -3968, 31}};
        wrong = 0;
        for (const auto& v : kValues) {
            for (int n = -1; n < 8; ++n) s.axis(pad(1), n, v.in, 100);
            XINPUT_GAMEPAD g{};
            s.merge(g, 100);
            wrong += g.sThumbLX != v.stick || g.sThumbLY != v.turned || g.sThumbRX != v.stick || g.sThumbRY != v.turned || g.bLeftTrigger != v.trigger || g.bRightTrigger != v.trigger;
        }
        check("axes: up is positive for XInput, triggers from 0 to 255", wrong == 0, number(wrong));
        for (int n = 0; n < 6; ++n) s.axis(pad(1), n, static_cast<int16_t>((n + 1) * 1000), 100);
        XINPUT_GAMEPAD g{};
        s.merge(g, 100);
        check("each axis in its place", g.sThumbLX == 1000 && g.sThumbLY == -2000 && g.sThumbRX == 3000 && g.sThumbRY == -4000 && g.bLeftTrigger == 39 && g.bRightTrigger == 46);
    }
    {
        SdlPads s;
        s.button(nullptr, 0, true, 100);
        XINPUT_GAMEPAD g{};
        check("no pad: nothing", s.merge(g, 100) == 0 && g.wButtons == 0);
        s.button(pad(1), 0, true, 1000), s.button(pad(2), 1, true, 1000);
        check("two pads together", bits(s.merge(g, 1000)) == 2 && g.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B));
        s.axis(pad(2), 0, 0, 1900);
        g = {};
        const bool before = bits(s.merge(g, 1999)) == 2;
        g = {};
        check("not read for a second: left out, the other stays", before && bits(s.merge(g, 2000)) == 1 && g.wButtons == XINPUT_GAMEPAD_B);
        s.axis(pad(1), 0, 5, 2500), g = {};
        check("it comes back without the button that was down then", bits(s.merge(g, 2500)) == 2 && g.wButtons == XINPUT_GAMEPAD_B && g.sThumbLX == 5);
        g = {};
        check("a reading newer than our clock is fresh", bits(s.merge(g, 100)) == 2);
    }
    {
        SdlPads s;
        XINPUT_GAMEPAD g{};
        for (int i = 0; i < 9; ++i) s.button(pad(i), i == 8 ? 1 : 0, true, 1000);
        check("eight pads, the ninth is not seen", s.merge(g, 1000) == 0xFF && g.wButtons == XINPUT_GAMEPAD_A);
        for (int i = 0; i < 8; ++i) if (i != 3) s.button(pad(i), 0, false, 5999);
        s.axis(pad(3), 4, 32767, 1000), s.button(pad(8), 1, true, 5999);
        g = {};
        const bool full = bits(s.merge(g, 5999)) == 7 && g.wButtons == 0;
        s.button(pad(8), 6, true, 6000), g = {};
        check("after five seconds a place goes to another pad, without what was left in it", full && s.merge(g, 6000) == 0xFF && g.wButtons == XINPUT_GAMEPAD_START && g.bLeftTrigger == 0);
        s.button(pad(3), 0, true, 6000), g = {}, s.merge(g, 6000);
        check("the old pad finds no place now", g.wButtons == XINPUT_GAMEPAD_START);
    }
    {
        // Two threads bring the same new pad in the same moment, 100,000 times.
        std::vector<SdlPads> tables(1000);
        int twice = 0, lost = 0;
        for (int big = 0; big < 100; ++big) {
            for (auto& table : tables) table.~SdlPads(), new (&table) SdlPads;
            std::atomic<int> turn[2]{};
            const auto run = [&](int me) {
                for (int i = 0; i < 1000; ++i) {
                    turn[me] = i + 1;
                    while (turn[1 - me] < i + 1) {}
                    tables[i].button(pad(1), me, true, 1000);
                }
            };
            std::thread other(run, 1);
            run(0), other.join();
            for (auto& table : tables) {
                XINPUT_GAMEPAD g{};
                twice += bits(table.merge(g, 1000)) != 1;
                table.button(pad(1), 0, true, 1001), table.button(pad(1), 1, true, 1001), g = {};  // the layer asks again a millisecond later
                table.merge(g, 1001), lost += g.wButtons != (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B);
            }
        }
        check("the same new pad from two threads, 100,000 times: always one place", twice == 0 && lost == 0, number(twice) + " twice, " + number(lost) + " lost");
    }
    {
        PadNews news;
        std::string told;
        const auto tell = [&](bool came, bool sdl, int n) { told += (came ? "+" : "-") + std::string(sdl ? "s" : "x") + number(n) + " "; };
        news.now(0, tell), news.now(1 | 1 << 4, tell), news.now(1 | 1 << 4, tell), news.now(8 | 1 << 11, tell), news.now(0, tell);
        check("each pad that comes or goes is told once", told == "+x1 +s1 -x1 +x4 -s1 +s8 -x4 -s8 ", told);
    }
    {
        SdlWatch w;
        const int one = 0, two = 0;
        using Step = SdlWatch::Step;
        check("SDL3.dll is looked for at the start and every two seconds", w.due(5) && !w.due(2004) && w.due(2005) && !w.due(2006));
        const SdlWatch::Heads none, fresh{0x1111, 0x2222}, ours{0xE9, 0xE9}, half{0x1111, 0xE9}, otherHalf{0xE9, 0x2222}, foreign{0x25FF, 0x25FF};
        bool ok = w.found(nullptr, none) == Step::nothing && w.found(&one, fresh) == Step::place;
        w.placed();
        ok &= w.found(&one, ours) == Step::nothing && w.found(&two, fresh) == Step::anew;
        w.placed();
        check("placed once, anew for another module", ok && w.found(&two, ours) == Step::nothing);
        ok = w.found(nullptr, none) == Step::nothing && w.found(nullptr, none) == Step::nothing && w.found(&two, fresh) == Step::anew;
        w.placed();
        check("anew also when it was gone and comes back at the same address", ok && w.found(&two, ours) == Step::nothing);
        ok = w.found(&two, fresh) == Step::anew;
        w.placed();
        check("anew when it was loaded again between two looks: the bytes are fresh", ok && w.found(&two, ours) == Step::nothing);
        check("somebody else's detour on top of ours is no reload", w.found(&two, foreign) == Step::nothing && w.found(&two, half) == Step::nothing && w.found(&two, otherHalf) == Step::nothing);
        ok = w.found(&two, fresh) == Step::anew;
        check("a commit that failed is not tried anew at every look", ok && w.found(&two, fresh) == Step::nothing && w.found(&two, fresh) == Step::nothing);
    }
}

// The best of many rounds, so that a busy machine does not fail the test.
template <class Work> double nanoseconds(Work work) {
    double best = 1e9;
    for (int round = 0; round < 50; ++round) {
        const auto from = std::chrono::steady_clock::now();
        for (int i = 0; i < 10000; ++i) work(i);
        best = std::min(best, std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - from).count() / 10000);
    }
    return best;
}

void costs() {
    static Blocks b;
    static SdlPads s;
    static volatile int sink;
    const double idle = nanoseconds([](int i) { sink = b.idle() ? 0 : b.covers(i & 255, 1000); });
    b.ask(31), b.askKey('A'), b.endTick(1000);
    const double blocked = nanoseconds([](int i) { sink = b.polledTaken(i & 255, 1000, false); });
    const double noted = nanoseconds([](int i) { s.button(pad(3), i % 15, i & 1, 1000 + i / 25); });
    std::printf("      one question: %.1f ns with nothing blocked, %.1f ns with everything blocked; one SDL answer noted: %.1f ns\n", idle, blocked, noted);
    check("a question costs less than 50 ns", idle < 50 && blocked < 50 && noted < 50);
}

}  // namespace

int main() {
    blocks();
    blocksWithThreads();
    windowMessages();
    arrowOrNumpad();
    rawPackets();
    pointer();
    pointerAfterTheBlock();
    merging();
    xinputPlaces();
    sdlPads();
    costs();
    return vtest::finish("inputtest");
}
