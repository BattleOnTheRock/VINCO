// Holding a person on foot up while they fall (menu/foot_fall.h), without the game: how long a fall takes when the force adds to
// the speed, and that nobody is ever pushed upwards.
#include "../menu/foot_fall.h"
#include <cmath>
#include <cstdio>

static int g_bad = 0;
static void ok(bool good, const char* what, double a, double b) {
    printf("%s %s: %.2f, wanted about %.2f\n", good ? "ok  " : "FAIL", what, a, b);
    g_bad += !good;
}
struct Fall { float seconds, highest, landing; };
// strength: how much of the force becomes speed (1: all of it); start: the up speed at the beginning
static Fall fall(float metres, float share, float fps, float strength, float start = 0.f, bool on = true) {
    const float dt = 1.f / fps;
    FootFall f{start, 0.f};
    float z = metres, v = start, t = 0.f, highest = z;
    while (z > 0.f && t < 60.f) {
        v -= 9.8f * dt;
        if (on) v += footFallForce(f, v, share, dt) * strength;
        z += v * dt, t += dt;
        highest = std::max(highest, z);
    }
    return {t, highest, v};
}
int main() {
    const float plain = std::sqrt(2 * 3.4f / 9.8f), low = std::sqrt(2 * 3.4f / 2.45f);
    ok(std::fabs(fall(3.4f, 0.25f, 60, 1, 0, false).seconds - plain) < 0.05f, "a fall without help", fall(3.4f, 0.25f, 60, 1, 0, false).seconds, plain);
    for (float fps : {15.f, 30.f, 60.f, 144.f}) {
        const Fall a = fall(3.4f, 0.25f, fps, 1), weak = fall(3.4f, 0.25f, fps, 0.3f), none = fall(3.4f, 0.f, fps, 1);
        ok(std::fabs(a.seconds - low) < 0.25f, "low, seconds", a.seconds, low);
        ok(weak.seconds > plain * 1.25f, "low, a force that does less", weak.seconds, low);
        ok(a.highest <= 3.4f + 0.01f && weak.highest <= 3.4f + 0.01f, "never pushed up", a.highest, 3.4);
        ok(none.seconds < 4.f && none.seconds > low, "None still comes down", none.seconds, std::sqrt(2 * 3.4f / 0.98f));
        const Fall jump = fall(0.01f, 0.25f, fps, 1, 3.f);
        ok(jump.highest > 1.2f && jump.highest < 2.4f, "a jump goes higher (0.46 m without)", jump.highest, 1.84);
    }
    printf(g_bad ? "footfalltest: %d FAILED\n" : "footfalltest: all passed\n", g_bad);
    return g_bad != 0;
}
