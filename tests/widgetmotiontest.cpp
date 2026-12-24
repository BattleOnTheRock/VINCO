// The motion of the widgets (menu/widget_motion.inc) against a clock of its own: values arrive, never overshoot, and stand
// still afterwards, so the overlay has nothing to repaint; widgets come, go and step back in the time they should.
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
static ULONGLONG g_clock = 100000;
#define GetTickCount64() g_clock
#include "../menu/hud_scene.h"
#include "../menu/widget_motion.inc"
#undef GetTickCount64

static int g_bad = 0;
static void check(bool ok, const char* what) {
    if (!ok) ++g_bad, printf("FAIL: %s\n", what);
}

int main() {
    // The game's menu runs at about 21 ticks a second; a light scene at 60; a stall may take a third of a second.
    for (const int step : {16, 48, 330}) {
        const uint32_t key = glideKey("bar", static_cast<uint32_t>(step));
        check(glideBar(key, 1.f) == 1.f, "a new value starts at its target");
        float last = 1.f;
        int moving = 0;
        bool order = true;
        for (int t = 0; t < 4000; t += step) {
            g_clock += step;
            const float v = glideBar(key, 0.25f);
            order = order && v <= last && v >= 0.25f && trailOf(key, v) >= v;
            if (v != last) moving = t + step;
            last = v;
        }
        check(order, "a falling value falls steadily and does not overshoot");
        check(last == 0.25f && moving <= 1100, "it arrives within about a second");
        check(trailOf(key, last) == last, "the lost part is gone at the end");
        bool still = true;
        for (int t = 0; t < 2000; t += step) g_clock += step, still = still && glideBar(key, 0.25f) == 0.25f && trailOf(key, 0.25f) == 0.25f;
        check(still, "a value that has arrived stands still");
    }
    {  // what was just lost stays visible for a moment
        const uint32_t key = glideKey("trail", 0);
        glideBar(key, 0.9f);
        g_clock += 48, glideBar(key, 0.4f);
        g_clock += 300;
        const float v = glideBar(key, 0.4f);
        check(trailOf(key, v) > 0.85f && v < 0.5f, "the lost part shows while the bar has already dropped");
        g_motion = 1;
        check(trailOf(key, v) == v, "calm motion shows no lost part");
        g_motion = 0;
        check(glideBar(key, 0.1f) == 0.1f, "motion off: at once");
        g_motion = 2;
    }
    check(!(glide(glideKey("nan", 0), std::nan(""), 9.0, 0.002) == 0.0) && std::isnan(glide(glideKey("nan", 0), std::nan(""), 9.0, 0.002)),
          "a broken value is passed through and not kept");
    check(glideBar(glideKey("nan", 0), 0.5f) == 0.5f, "and the next good one is right at once");
    for (int i = 0; i < 400; ++i) glideBar(glideKey("many", static_cast<uint32_t>(i)), 0.5f);  // more names than slots
    g_clock += 48;
    check(glideBar(glideKey("many", 399), 0.5f) == 0.5f, "the slots are used again");

    int in = 0, out = 0;
    while (appear(3, true) && presenceOf(3) < 1.f && in < 2000) g_clock += 48, in += 48;
    check(in > 150 && in < 450, "a widget comes in within half a second");
    while (appear(3, false) && out < 2000) g_clock += 48, out += 48;
    check(out > 200 && out < 500 && presenceOf(3) == 0.f, "and goes out as softly");
    for (int t = 0; t < 9000; t += 48) g_clock += 48, appear(3, true);
    check(g_here[3].rest == 1.f, "no stepping back unless asked for");
    g_stepBack = true;
    for (int t = 0; t < 9000; t += 48) g_clock += 48, appear(3, true);
    check(g_here[3].rest == 0.42f, "an idle widget steps back and stays there");
    stirOn(3, 77u, 10.0, 1.0), stirOn(3, 77u, 10.4, 1.0);
    g_clock += 48, appear(3, true);
    check(g_here[3].rest == 0.42f, "a small change does not wake it");
    stirOn(3, 77u, 12.0, 1.0);
    for (int t = 0; t < 700; t += 48) g_clock += 48, appear(3, true);
    check(g_here[3].rest == 1.f, "a real change brings it back");
    g_still = true;
    check(appear(3, true) && !appear(3, false) && presenceOf(3) == 1.f && glideBar(glideKey("bar", 48), 0.7f) == 0.7f, "the arrange screen stands still");
    printf(g_bad ? "FAIL: %d\n" : "widget motion test passed\n", g_bad);
    return g_bad ? 1 : 0;
}
