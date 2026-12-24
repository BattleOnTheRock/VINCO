// hook/keys.cpp: which presses and releases reach the handlers of the plugins, and what they are told. Keyboard, pads and focus are made up.
#include "../hook/keys.h"

#include <windows.h>
#include <xinput.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "../hook/inner.h"
#include "support/check.h"

using namespace vinco;

// ---- the input side ----------------------------------------------------------------------------------------------------------------------
static std::set<int> g_keysDown, g_asked;
static int g_side[256];
static bool g_front = true, g_numLock = true;
static std::set<int> g_kept;
static input::Pads g_pads;
static int g_padsAsked = 0, g_reloads = 0;
static const void* g_waiting = nullptr;  // a handler whose plugin is still in its start
namespace vinco {
bool overlay::gameInFront() { return g_front; }
int input::keyDown(int vk) { return g_asked.insert(vk), g_keysDown.count(vk) ? 1 : 0; }
input::Pads input::pads() { return ++g_padsAsked, g_pads; }
int input::keySide(int vk) { return g_side[vk]; }
bool input::numLockOn() { return g_numLock; }
bool input::keptFromGame(int vk) { return g_kept.count(vk) != 0; }
void askReload() { ++g_reloads; }
bool mayRun(const void* code) { return code != g_waiting; }
}  // namespace vinco

// ---- what a plugin hears ---------------------------------------------------------------------------------------------------------------------
static std::string g_heard;  // "+41" pressed, "-41" let go, in hexadecimal; then a for the arrow block, m for Alt
static bool g_oddArguments = false;
static void hear(unsigned long key, unsigned short repeats, unsigned char scan, int arrowBlock, int alt, int wasDown, int isUp) {
    char text[16];
    std::snprintf(text, sizeof text, "%c%lX%s%s ", isUp ? '-' : '+', key, arrowBlock ? "a" : "", alt ? "m" : "");
    g_heard += text;
    g_oddArguments |= repeats != 1 || (wasDown != 0) != (isUp != 0) || scan != static_cast<unsigned char>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC));
}
static int g_onceCalls = 0;
static void once(unsigned long, unsigned short, unsigned char, int, int, int, int) { ++g_onceCalls, dropKeys(once); }
static int g_lateCalls = 0;
static void late(unsigned long, unsigned short, unsigned char, int, int, int, int) { ++g_lateCalls; }
static void addsLate(unsigned long, unsigned short, unsigned char, int, int, int, int) { addKeys(late); }
static int g_nextCalls = 0, g_lastCalls = 0;
static void next(unsigned long, unsigned short, unsigned char, int, int, int, int) { ++g_nextCalls; }
static void last(unsigned long, unsigned short, unsigned char, int, int, int, int) { ++g_lastCalls; }

static std::string poll(int times = 1) {
    g_heard.clear();
    for (; times; --times) pollKeys();
    return g_heard;
}
static void is(const char* what, const std::string& heard, const std::string& expected) { check(what, heard == expected, "heard: " + heard + " expected: " + expected); }

int main() {
    std::fill(std::begin(g_side), std::end(g_side), -1);
    addKeys(hear), addKeys(hear), addKeys(nullptr);

    is("nothing pressed: nothing heard", poll(2), "");
    g_keysDown = {'A'};
    is("a press, once, though the handler was added twice", poll(), "+41 ");
    is("held: nothing more", poll(5), "");
    g_keysDown = {};
    is("let go", poll(), "-41 ");
    g_keysDown = {1, 254, 0, 255, 256};
    is("the codes 1 to 254", poll(), "+1 +FE ");
    check("... no others are asked", !g_asked.count(0) && !g_asked.count(255) && g_asked.count(1) && g_asked.count(254));
    g_keysDown = {};
    poll();

    g_keysDown = {'A', VK_MENU, VK_LMENU};
    is("Alt is told with it", poll(), "+12m +41m +A4m ");
    g_keysDown = {};
    is("... as long as it is held", poll(), "-12 -41 -A4 ");
    check("the other arguments: one press, the key's scan code, what it was before", !g_oddArguments);

    // Focus.
    g_keysDown = {'A', VK_SHIFT};
    poll();
    g_front = false;
    g_padsAsked = 0;
    is("another program comes to the front: everything is let go", poll(), "-10 -41 ");
    check("... and the pads are not asked", g_padsAsked == 0);
    g_keysDown = {'B'};
    is("... keys for that program are not told", poll(3), "");
    g_front = true;
    is("back in front with a key held: a press", poll(), "+42 ");
    g_keysDown = {};
    poll();

    // Arrow block or numpad.
    g_side[VK_UP] = 1, g_keysDown = {VK_UP};
    is("arrow key of the block", poll(), "+26a ");
    g_side[VK_UP] = 0, g_keysDown = {};
    is("... its release says the same as its press", poll(), "-26a ");
    g_keysDown = {VK_UP};
    is("the same key of the numpad", poll(), "+26 ");
    g_keysDown = {};
    poll();
    g_side[VK_UP] = -1, g_keysDown = {VK_UP};
    is("not known yet, NumLock on: the numpad would send digits, so it is the block", poll(), "+26a ");
    g_keysDown = {};
    poll();
    g_numLock = false, g_keysDown = {VK_DOWN};
    is("not known yet, NumLock off: it waits", poll(), "");
    g_side[VK_DOWN] = 1;
    is("... one tick, then the answer is there", poll(), "+28a ");
    g_side[VK_DOWN] = -1, g_keysDown = {};
    poll();
    g_keysDown = {VK_DOWN};
    poll();
    is("... or it counts as the numpad", poll(), "+28 ");
    g_keysDown = {};
    is("... let go", poll(), "-28 ");
    g_keysDown = {VK_DOWN};
    poll();
    g_keysDown = {};
    is("a short press while it waited is not lost", poll(), "+28 ");
    is("... nor its release", poll(), "-28 ");
    is("... and that is all", poll(3), "");
    g_keysDown = {VK_DOWN};
    poll();
    g_front = false;
    is("the focus goes while it waits: nothing", poll(2), "");
    g_front = true, g_keysDown = {};
    is("... nothing later either", poll(2), "");
    g_numLock = true, g_keysDown = {VK_SHIFT, VK_LEFT};
    is("NumLock on with Shift: numpad 4 sends the arrow, so it waits, too", poll(), "+10 ");
    is("... and is the numpad", poll(), "+25 ");
    g_keysDown = {};
    poll();

    // Insert.
    for (const int side : {0, 1}) {
        const std::string what = side ? "Insert of the block" : "Insert of the numpad";
        g_side[VK_INSERT] = side, g_reloads = 0, g_keysDown = {VK_INSERT};
        is((what + ", free: no plugin hears it").c_str(), poll(4), "");
        check("... it asks for one reload", g_reloads == 1);
        g_kept = {VK_INSERT};  // the menu opens while it is held
        g_keysDown = {};
        is("... nor its release", poll(2), "");
        g_reloads = 0, g_keysDown = {VK_INSERT};
        is((what + ", kept by a plugin: that is its key").c_str(), poll(), side ? "+2Da " : "+2D ");
        g_kept = {};
        g_keysDown = {};
        is("... with its release", poll(), side ? "-2Da " : "-2D ");
        check("... and no reload", g_reloads == 0);
    }
    g_kept = {VK_DELETE}, g_side[VK_DELETE] = 1, g_keysDown = {VK_DELETE}, g_reloads = 0;
    is("any other key is told, kept or not", poll(), "+2Ea ");
    check("... and never reloads", g_reloads == 0);
    g_kept = {}, g_keysDown = {};
    poll();

    // Pads.
    g_pads.buttons = 0xF3FF, g_pads.leftTrigger = g_pads.rightTrigger = true;
    g_keysDown = {VK_GAMEPAD_LEFT_THUMBSTICK_UP, VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT};
    is("every button and both triggers", poll(), "+C3 +C4 +C5 +C6 +C7 +C8 +C9 +CA +CB +CC +CD +CE +CF +D0 +D1 +D2 ");
    g_pads = {}, g_keysDown = {VK_GAMEPAD_A};
    is("... let go; what Windows says about these codes does not count", poll(), "-C3 -C4 -C5 -C6 -C7 -C8 -C9 -CA -CB -CC -CD -CE -CF -D0 -D1 -D2 ");
    g_keysDown = {};
    struct { uint16_t bit; const char* heard; } const buttons[] = {
        {XINPUT_GAMEPAD_A, "+C3 "}, {XINPUT_GAMEPAD_B, "+C4 "}, {XINPUT_GAMEPAD_X, "+C5 "}, {XINPUT_GAMEPAD_Y, "+C6 "},
        {XINPUT_GAMEPAD_RIGHT_SHOULDER, "+C7 "}, {XINPUT_GAMEPAD_LEFT_SHOULDER, "+C8 "}, {XINPUT_GAMEPAD_DPAD_UP, "+CB "},
        {XINPUT_GAMEPAD_DPAD_DOWN, "+CC "}, {XINPUT_GAMEPAD_DPAD_LEFT, "+CD "}, {XINPUT_GAMEPAD_DPAD_RIGHT, "+CE "},
        {XINPUT_GAMEPAD_START, "+CF "}, {XINPUT_GAMEPAD_BACK, "+D0 "}, {XINPUT_GAMEPAD_LEFT_THUMB, "+D1 "}, {XINPUT_GAMEPAD_RIGHT_THUMB, "+D2 "},
    };
    std::string wrong;
    for (const auto& b : buttons) {
        g_pads.buttons = b.bit;
        if (poll() != b.heard) wrong += b.heard;
        g_pads.buttons = 0;
        poll();
    }
    check("each button has its own code", wrong.empty(), wrong);
    g_pads.leftTrigger = true;
    is("left trigger", poll(), "+C9 ");
    g_pads = {};
    poll();

    // The sticks: no keys, they are asked for.
    const auto stick = [](int right) {
        float x = 9.f, y = 9.f;
        const int is = padStick(right, &x, &y);
        char text[48];
        std::snprintf(text, sizeof text, "%d %.2f %.2f", is, x, y);
        return std::string(text);
    };
    g_pads.leftY = 32767, g_pads.rightX = -32768;
    is("a stick is no key", poll(), "");
    is("the left one, up", stick(0), "1 0.00 1.00");
    is("the right one, to the left", stick(1), "1 -1.00 0.00");
    g_pads = {}, g_pads.leftX = 5000, g_pads.leftY = -5000, g_pads.rightY = 8600;
    poll();
    is("a stick that is let go never rests at 0: that is the middle", stick(0) + ", " + stick(1), "0 0.00 0.00, 0 0.00 0.00");
    g_pads.leftX = 6000, g_pads.leftY = -6000;
    poll();
    is("the way counts, not each axis alone", stick(0), "1 0.18 -0.18");
    g_front = false;
    poll();
    is("another window is in front: in the middle", stick(0), "0 0.00 0.00");
    g_front = true, g_pads = {};
    poll();
    check("nobody has to ask for both", padStick(0, nullptr, nullptr) == 0);

    // Handlers.
    addKeys(once), addKeys(late);
    dropKeys(late);
    addKeys(next), addKeys(last), addKeys(addsLate);
    g_keysDown = {'A', 'B'};
    is("a handler that takes itself away does not stop the others", poll(), "+41 +42 ");
    check("... each one behind it hears of both keys, once", g_nextCalls == 2 && g_lastCalls == 2, std::to_string(g_nextCalls) + " " + std::to_string(g_lastCalls));
    check("... and is not called again", g_onceCalls == 1);
    check("one that is added by a handler hears from the next key on", g_lateCalls == 1);
    g_waiting = reinterpret_cast<const void*>(next), g_nextCalls = g_lastCalls = 0;
    g_keysDown = {'A', 'B', 'C'};
    is("one whose plugin is still in its start hears nothing", poll(), "+43 ");
    check("... the others do", g_nextCalls == 0 && g_lastCalls == 1);
    g_waiting = nullptr, g_keysDown = {'A', 'B'};
    is("... and it hears again when the plugin has come back", poll(), "-43 ");
    check("... from the next key on", g_nextCalls == 1 && g_lastCalls == 2);
    dropKeysOf(GetModuleHandleW(L"kernel32.dll"));
    g_keysDown = {};
    is("the handlers of another plugin go: these stay", poll(), "-41 -42 ");
    dropKeysOf(GetModuleHandleW(nullptr));
    g_keysDown = {'C'};
    g_lateCalls = 0;
    check("the plugin's handlers go: all of them", poll().empty() && g_lateCalls == 0);
    addKeys(hear);
    is("a new plugin does not hear of a key that is held already", poll(), "");
    g_keysDown = {};
    is("... only of its release", poll(), "-43 ");
    return vtest::finish("keytest");
}
