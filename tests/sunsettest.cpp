// Longer sunsets: the clock never jumps, and its own pace comes back exactly, whatever happens in between (menu/sunset_core.h).
// A small clock of the game stands in: it counts real ms, and one minute of it takes as many as its pace says.
#include "../menu/sunset_core.h"

#include <cmath>
#include <functional>
#include <string>

#include "support/check.h"

using namespace vinco::sunset;
namespace {
struct Clock {
    int pace = 2000, minute = 0;
    double part = 0;
    int jumps = 0, sets = 0;
    Sunset row;
    Now now;
    explicit Clock(int hour) { minute = hour * 60, now.may = true, now.factor = 3, now.dusk = 19.f, now.dawn = 6.f; }
    void set(int p) { pace = p, ++sets; }
    // Real time goes by in frames of 50 ms, the row looks every quarter of a second.
    void run(double realSeconds, const std::function<void(double)>& on = nullptr) {
        for (int i = 0; i < realSeconds * 20; ++i) {
            if (on) on(i / 20.0);
            const int was = minute;
            part += 50.0 / pace;
            while (part >= 1) part -= 1, minute = (minute + 1) % kDay;
            jumps += minute != was && minute != (was + 1) % kDay;
            if (i % 5) continue;
            now.minute = minute, now.pace = pace;
            if (const int p = row.step(now)) set(p);
        }
    }
};
}  // namespace

int main() {
    check("hours that cannot be: the usual ones", duskHour(-24.f) == kUsualDusk && duskHour(NAN) == kUsualDusk && duskHour(2.f) == kUsualDusk && dawnHour(-24.f) == kUsualDawn && dawnHour(12.f) == kUsualDawn);
    check("hours that can be are taken", duskHour(20.25f) == 20.25f && dawnHour(5.5f) == 5.5f);
    check("the window, also across midnight", within(18 * 60, 19.f, kDusk) && !within(18 * 60 - 1, 19.f, kDusk) && !within(19 * 60 + 40, 19.f, kDusk) && within(5, 23.5f, kDusk) && !within(12 * 60, 23.5f, kDusk));

    for (const int f : {2, 3, 5}) {
        Clock c(17);
        c.now.factor = f;
        const std::string x = " x" + std::to_string(f);
        double inside = 0;
        c.run(60 * 2 + 100 * 2 * f + 60, [&](double) { inside += c.pace == 2000 * f ? 0.05 : 0; });
        check("slower for the hundred minutes round it" + x, std::fabs(inside - 100.0 * 2 * f) < 2.0, std::to_string(inside));
        check("two changes, no jump, and exactly its own pace again" + x, c.sets == 2 && !c.jumps && c.pace == 2000 && !c.row.before());
    }
    {
        Clock c(5);
        c.run(120);
        check("sunrise: not when it was not chosen", c.sets == 0);
        Clock d(5);
        d.now.dawnToo = true;
        d.run(40 + 100 * 6 + 20);
        check("sunrise: when it was", d.sets == 2 && d.pace == 2000);
    }
    const auto middle = [](const char* what, const std::function<void(Clock&)>& then, int sets, int pace) {
        Clock c(18);
        c.run(20);
        const bool held = c.pace == 6000;
        then(c);
        c.run(5);
        check(what, held && c.sets == sets && c.pace == pace, std::to_string(c.sets) + ", " + std::to_string(c.pace));
    };
    middle("switched off in the middle: back at once", [](Clock& c) { c.now.factor = 1; }, 2, 2000);
    middle("a mission, death, a load, the clock stopped: back", [](Clock& c) { c.now.may = false; }, 2, 2000);
    middle("another factor: from its own pace, not from ours", [](Clock& c) { c.now.factor = 5; }, 3, 10000);
    middle("the hour is moved on by sleep: back", [](Clock& c) { c.minute = 7 * 60; }, 2, 2000);
    middle("a mod sets another pace: that one stays", [](Clock& c) { c.pace = 500; }, 1, 500);
    middle("a load brings the game's own pace back: nothing to give back, and not fought about", [](Clock& c) { c.pace = 2000; }, 1, 2000);
    {
        Clock c(18);
        c.run(20), c.pace = 500, c.run(3000);
        check("somebody else set it: left alone for this sunset, the next day it is slower again", c.sets >= 2, std::to_string(c.sets));
        Clock d(18);
        d.run(20), d.pace = 500, d.run(30);
        check("... and not before", d.sets == 1 && d.row.aside());
        d.now.factor = 1, d.run(1), d.now.factor = 2, d.run(1);
        check("... but switched off and on by you it begins anew", d.pace == 1000);
    }
    {
        Clock c(18);
        c.pace = 0x7FFFFFFF;
        c.now.pace = 0x7FFFFFFF, c.now.minute = 18 * 60 + 30;
        const bool huge = c.row.step(c.now) == 0;
        c.now.pace = 0;
        check("a pace that cannot be: left alone", huge && c.row.step(c.now) == 0);
        Clock off(18);
        off.now.factor = 1, off.run(300);
        check("off: nothing", off.sets == 0);
    }
    return vtest::finish("sunsettest");
}
