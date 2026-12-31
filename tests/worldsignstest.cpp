// Signs over places of the world (menu/world_signs.h): the projection, and a steady turn that stays steady between the ticks.
#include "../menu/world_signs.h"

#include <cstdio>

static int bad = 0;
static void check(const char* what, bool ok) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    bad += !ok;
}
int main() {
    using namespace vhsigns;
    float x = 0, y = 0;
    const Lens lens;
    Eye e;
    check("straight ahead is the middle", project(e, lens, 0, 50, 0, x, y) && std::fabs(x - .5f) < 1e-4f && std::fabs(y - .5f) < 1e-4f);
    check("east is right when you look north, up is up", project(e, lens, 5, 50, 5, x, y) && x > .5f && y < .5f);
    check("behind you there is nothing", !project(e, lens, 0, -50, 0, x, y));
    e.yaw = 1.5707963f;
    check("turned to the left you look west", project(e, lens, -50, 0, 0, x, y) && std::fabs(x - .5f) < 1e-3f);
    e = Eye{};
    e.pitch = .3f;
    check("looking up, the horizon goes down", project(e, lens, 0, 50, 0, x, y) && y > .5f);

    EyeTrack t;
    Eye out;
    check("nothing yet", !t.at(1, out));
    // a steady turn over the back of the circle, 20 ticks a second
    for (int i = 0; i < 40; ++i) {
        Eye k;
        k.yaw = 3.0f + i * .02f;
        if (k.yaw > 3.14159265f) k.yaw -= 6.2831853f;
        t.add(i * .05, k);
    }
    check("it knows the pace of the ticks", std::fabs(t.tick() - .05) < .002);
    check("a good tick and a half behind", t.behind() > .07 && t.behind() < .09);
    float most = 0, least = 9, last = 0;
    for (int i = 0; i < 60; ++i) {
        t.at(.9 + i / 60.0, out);
        if (i) most = std::max(most, turn(last, out.yaw)), least = std::min(least, turn(last, out.yaw));
        last = out.yaw;
    }
    check("every sixtieth of a second the same step, no jumps", most - least < .0005f && std::fabs(most - .02f * 20 / 60) < .0005f);
    Eye far;
    far.x = 900;
    t.add(2.0, far);
    check("a cut is no movement", t.at(1.98, out) && out.x == 900);
    t.add(3.0, Eye{});
    check("after a pause it begins anew", t.at(2.5, out) && out.x == 0);
    return bad ? 1 : 0;
}
