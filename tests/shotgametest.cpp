// limitShots as the game would meet it: hook/held.cpp with pretended natives. The rules themselves are tried by tests/shotstest.cpp.
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

#include "../hook/held.h"
#include "../hook/crash.h"
#include "../hook/natives.h"
#include "support/check.h"

using namespace vinco;
namespace {
struct Game {
    bool sign = false, breaks = false, missing = false;
    float since = 1000.f, frame = 0.05f;
    int closed = 0;       // frames in which the two controls were shut
    uint64_t asked = 0, on = 0;
} g;
std::string g_said;
bool g_finger = false, g_pad = true;
int g_holds = 0, g_letGo = 0;
int32_t g_frame = 1;
void give(NativeCall* c, float v) { std::memcpy(c->results, &v, sizeof v); }
void isShooting(NativeCall* c) {
    if (g.breaks) *reinterpret_cast<volatile int*>(8) = 1;
    g.asked = c->cells[0], c->results[0] = g.sign;
}
void sinceShot(NativeCall* c) { give(c, g.since); }
void frameTime(NativeCall* c) { give(c, g.frame); }
void noFiring(NativeCall* c) { g.on = c->count == 3 && c->cells[1] == 0x07CE1E61 ? c->cells[2] : 0, ++g.closed; }
void frame(bool shot = false) {
    g.sign = shot, g.since = shot ? g.frame : g.since + g.frame;
    if (onhold::any && onhold::wants(++g_frame)) onhold::draw(g_frame);
}
const VincoRef kPed{7, 8};
int limit(int most, int finish = 0, int ms = 1000, VincoShots* out = nullptr) { return onhold::limitShots(&kPed, most, finish, ms, out); }
}  // namespace

int main() {
    VincoShots s;
    check("without the trigger's side: not possible", !limit(1) && !onhold::any);
    onhold::trigger = {[] { return g_finger; }, [] { return g_pad; }, [](bool on) { ++(on ? g_holds : g_letGo); }};
    g.missing = true;
    check("a native is missing: not possible", !limit(1));
    g.missing = false;
    check("nonsense is refused", !limit(-1) && !limit(1, 0, 0) && !onhold::limitShots(nullptr, 1, 0, 500, nullptr) && !onhold::any);

    check("one a pull", limit(1) == 1 && onhold::any);
    frame(), g_finger = true, frame(), frame();
    check("nothing is shut before a shot", !g.closed && g.asked == 7);
    frame(true);
    check("shut in the very frame that sees the shot", g.closed == 1 && g.on == 1);
    frame(), frame(), limit(1, 0, 1000, &s);
    check("and in each one while it is held", g.closed == 3 && s.pulls == 1 && s.shots == 1 && s.stopped == 1 && !s.held);
    g_finger = false, frame(), frame();
    check("let go: open", g.closed == 3);

    limit(3, 1), g_finger = true, frame(), frame(true), g_finger = false, frame();
    check("a burst let go early: held on", g_holds == 1 && !g_letGo);
    frame(true), frame(true);
    check("three shots: let go and shut", g_holds == 1 && g_letGo == 1 && g.closed == 4);
    frame(), g_finger = true, frame(), g_finger = false, frame();
    check("the next one is held on", g_holds == 2);
    check("most 0 ends it at once", limit(0) && g_letGo == 2 && !onhold::any);
    g_pad = false, limit(3, 1), g_finger = true, frame(), frame(true), g_finger = false, frame();
    check("the mouse button let go early: the burst ends there", g_holds == 2 && g_letGo == 2 && g.closed == 4);
    g_finger = true, frame(), frame(true), limit(3, 1, 1000, &s);
    check("and the next pull has all three again", s.shots == 1 && !s.stopped && !s.held);
    g_finger = false, frame(), limit(0), g_pad = true;
    limit(1, 0, 40), g_finger = true, frame(), Sleep(80), frame(true), frame();
    check("not said again: over", !onhold::any && g.closed == 4);

    limit(3, 1), frame(), g_finger = false, frame();
    g.breaks = true, frame();
    check("a fault in the game: let go, told, and not again in this run", g_letGo == 3 && !onhold::any && !limit(1) && g_said.find("shots a pull") != std::string::npos, g_said);
    check("the way out is never refused", limit(0) == 1);
    return vtest::finish("shotgametest");
}

// ---- the rest of the hook --------------------------------------------------------------------------------------------------------------------
namespace vinco {
void say(const char* format, ...) {
    char line[1024];
    va_list values;
    va_start(values, format);
    std::vsnprintf(line, sizeof line, format, values);
    va_end(values);
    g_said += line;
}
NativeHandler handlerOf(uint64_t id) {
    return g.missing ? nullptr : id == 0x32F80E5ECB9E97D7ull ? isShooting : id == 0x38D4FA96D7A2C93Aull ? sinceShot : id == 0xEB31C3C7A18DFDD6ull ? frameTime : id == 0xF863094301664992ull ? noFiring : nullptr;
}
DWORD tickThread() { return GetCurrentThreadId(); }
uint32_t lockDepth() { return 0; }
void giveLockBack(uint32_t, const char*) {}
uint8_t* gameBase() { return nullptr; }
uint64_t gameSize() { return 0; }
}  // namespace vinco
