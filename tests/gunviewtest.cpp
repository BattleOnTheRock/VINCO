// The camera of the weapon workshop (menu/gun_view.h): the whole gun in the free part of the screen, past the body. No game.
#include <cstdio>
#include <string>
#include "../menu/gun_view.h"
#include "support/check.h"
using namespace gunview;
using vtest::check;

namespace {
const Room kRoom{0.194f, 0.08f, 0.805f, 0.527f};
bool inside(const Room& a, const Room& r) { return a.left >= r.left - 0.002f && a.top >= r.top - 0.002f && a.right <= r.right + 0.002f && a.bottom <= r.bottom + 0.002f; }
std::string words(const Room& r) { char b[80]; std::snprintf(b, sizeof b, "%.3f %.3f to %.3f %.3f", r.left, r.top, r.right, r.bottom); return b; }
P unit(P a) { return a * (1.f / length(a)); }
P cross(P a, P b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
Box held(P at, P barrel, P up, P lo, P hi) {
    Box b;
    b.at = at, b.x = unit(barrel), b.y = unit(cross(up, b.x)), b.z = cross(b.x, b.y), b.lo = lo, b.hi = hi;
    return b;
}
// You, looking to +y, hips at 0 0 1.
const std::vector<Limb> kYou{{{0.f, 0.f, 1.f}, {0.f, 0.f, 1.5f}, 0.2f}, {{0.f, 0.02f, 1.62f}, {0.f, 0.02f, 1.72f}, 0.13f}, {{0.1f, 0.f, 0.95f}, {0.12f, 0.f, 0.1f}, 0.1f}, {{-0.1f, 0.f, 0.95f}, {-0.12f, 0.f, 0.1f}, 0.1f}};
}  // namespace

int main() {
    // As in the logs of 2026-12-28: the pistol hangs beside the right leg, a gun carried low before the body, and one held level at the shoulder.
    struct { const char* name; Box box; } guns[] = {
        {"pistol beside the leg", held({0.3f, 0.02f, 0.85f}, {0.25f, 0.34f, -0.91f}, {0.f, 1.f, 0.3f}, {-0.05f, -0.02f, -0.12f}, {0.17f, 0.02f, 0.05f})},
        {"rifle before the body", held({0.15f, 0.32f, 1.1f}, {-0.84f, 0.1f, 0.5f}, {0.f, 0.f, 1.f}, {-0.32f, -0.03f, -0.2f}, {0.55f, 0.03f, 0.1f})},
        {"rifle at the shoulder", held({0.12f, 0.35f, 1.5f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {-0.32f, -0.03f, -0.2f}, {0.55f, 0.03f, 0.1f})}};
    struct { const char* name; float yaw, pitch; } views[] = {{"left", 90.f, 4.f}, {"right", -90.f, 4.f}, {"muzzle", 32.f, 8.f}, {"sights", 160.f, 26.f}};
    for (const auto& g : guns)
        for (const float aspect : {16.f / 9.f, 21.f / 9.f, 16.f / 10.f})
            for (const auto& v : views) {
                const Lens lens{40.f, aspect};
                const float yaw = std::atan2(-g.box.x.x, g.box.x.y) / kDegree + v.yaw;
                const Aside a = wayRound(g.box, yaw, v.pitch, lens, kRoom, kYou, nullptr, [](const Eye&) { return true; });
                const Eye eye = place(g.box, yaw + a.turn, v.pitch + a.rise, lens, kRoom);
                const Room is = around(g.box, eye, lens);
                const std::string of = std::string(": ") + g.name + ", " + v.name + ", " + std::to_string(aspect);
                check("the whole gun is in the free part" + of, inside(is, kRoom), words(is));
                check("... in its middle" + of, std::fabs((is.left + is.right) / 2 - 0.4995f) < 0.01f && std::fabs((is.top + is.bottom) / 2 - 0.3035f) < 0.01f, words(is));
                check("... and not tiny" + of, eye.dist <= kNearest + 0.001f || (is.right - is.left) > 0.45f || (is.bottom - is.top) > 0.3f, words(is) + " from " + std::to_string(eye.dist));
                check("the body does not hide it" + of, a.hidden <= 0.21f, std::to_string(a.hidden) + ", turned " + std::to_string(a.turn) + ", risen " + std::to_string(a.rise));
            }
    const Lens lens;
    const Box& pistol = guns[0].box;
    int asked = 0;
    const Aside free = wayRound(pistol, 0.f, 4.f, lens, kRoom, {}, nullptr, [&](const Eye&) { ++asked; return true; });
    check("nobody in the way: the view as wished, one look", free.turn == 0.f && free.rise == 0.f && free.free && asked == 1);
    const Aside wall = wayRound(pistol, 0.f, 4.f, lens, kRoom, {}, nullptr, [&](const Eye& e) { return e.at.x > pistol.at.x + 0.2f; });
    check("a wall on one side: round it", wall.free && wall.turn < 0.f, std::to_string(wall.turn));
    const Aside shut = wayRound(pistol, 0.f, 4.f, lens, kRoom, {}, nullptr, [](const Eye&) { return false; });
    check("walls all round: the way past the body, and it says so", !shut.free && shut.turn == 0.f);
    const Aside was{30.f, 0.f, 0.f, true};
    check("the way of the last look is kept", wayRound(pistol, 0.f, 4.f, lens, kRoom, {}, &was, [](const Eye&) { return true; }).turn == 30.f);
    check("... but not behind the body", wayRound(guns[2].box, 90.f, 4.f, lens, kRoom, {{{-0.9f, 0.9f, 0.f}, {-0.9f, 0.9f, 3.f}, 0.4f}}, &was, [](const Eye&) { return true; }).hidden < 0.5f);
    const Eye far_ = place(guns[2].box, 90.f, 4.f, lens, kRoom), near_ = place(guns[2].box, 90.f, 4.f, lens, kRoom, 2.f);
    check("zoomed in it is nearer", near_.dist < far_.dist * 0.7f);
    check("no size, no box", !sane({}, {}) && !sane({0, 0, 0}, {30, 30, 30}) && !sane({NAN, 0, 0}, {0.2f, 0.1f, 0.1f}) && sane({-0.05f, -0.02f, -0.1f}, {0.17f, 0.02f, 0.05f}));
    check("two lines that cross touch", apart({-1, 0, 0}, {1, 0, 0}, {0, -1, 0.1f}, {0, 1, 0.1f}) < 0.101f && apart({0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {1, 0, 1}) > 0.99f);
    return vtest::finish("gunviewtest");
}
