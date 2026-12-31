// The real mirror's numbers without the game (2026-12-22): how the glass hangs, which way it looks, and what is written
// into the game's record. Every glass shape, both sides, 4,000 cameras around a car that stands anywhere on the map.
// Then the hook's side of it, mirror.cpp and phases.cpp, on a made-up image of the game with a pretended detour part; and their
// addresses against the game file (argument, else VINCO_GAME_EXE; left out with a word when there is none).
#include "../hook/inner.h"

#include <process.h>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <vector>

#include "../hook/mirror_math.h"

using namespace vhmirror;
namespace {
int g_failed = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    if (g_failed++ < 12) printf("FAILED: %s\n", what);
}
bool near_(float a, float b, float e) { return std::fabs(a - b) <= e; }
V3 apply(const V3 m[3], const V3& a) { return sum(sum(V3{m[0].x * a.x, m[0].y * a.x, m[0].z * a.x}, m[1], a.y), m[2], a.z); }
// pitch about x, roll about y, yaw about z: Rz * Rx * Ry, as the game's rotation order 2
void axesOf(const V3& turn, V3 m[3]) {
    const float cp = std::cos(turn.x), sp = std::sin(turn.x), cr = std::cos(turn.y), sr = std::sin(turn.y), cy = std::cos(turn.z), sy = std::sin(turn.z);
    const auto rot = [&](V3 a) {
        a = {cr * a.x + sr * a.z, a.y, -sr * a.x + cr * a.z};
        a = {a.x, cp * a.y - sp * a.z, sp * a.y + cp * a.z};
        return V3{cy * a.x - sy * a.y, sy * a.x + cy * a.y, a.z};
    };
    m[0] = rot({1, 0, 0}), m[1] = rot({0, 1, 0}), m[2] = rot({0, 0, 1});
}
}  // namespace

float rnd(float a, float b) {
    static uint32_t seed = 7;
    seed = seed * 1664525u + 1013904223u;
    return a + (b - a) * static_cast<float>(seed >> 8) / 16777215.f;
}
// The reversing camera (Rear): what it sees where, and the lines on the ground.
void reversing() {
    Rear c;
    c.at = {0.f, -2.5f, 0.45f};
    const float down = 28.f * 0.0174533f;
    c.f = {0.f, -std::cos(down), -std::sin(down)}, c.u = {0.f, -std::sin(down), std::cos(down)};
    c.tx = 1.6f, c.ty = 0.85f;
    // its rows for a car that stands turned and tilted in the world: a right-handed camera that looks back along the car
    for (int n = 0; n < 500; ++n) {
        const float a = rnd(-3.1f, 3.1f), b = rnd(-0.4f, 0.4f);
        const float m[3][4] = {{std::cos(a), std::sin(a), 0.f, 0.f}, {-std::sin(a) * std::cos(b), std::cos(a) * std::cos(b), std::sin(b), 0.f}, {std::sin(a) * std::sin(b), -std::cos(a) * std::sin(b), std::cos(b), 0.f}};
        const float at[4] = {rnd(-4000.f, 4000.f), rnd(-4000.f, 4000.f), rnd(0.f, 60.f), 0.f};
        float w[4][4];
        check(aim(m, at, c, w), "a camera on a car");
        const V3 r = {w[0][0], w[0][1], w[0][2]}, u = {w[1][0], w[1][1], w[1][2]}, back = {w[2][0], w[2][1], w[2][2]};
        const V3 x = cross(r, u);
        check(near_(x.x, back.x, 1e-3f) && near_(x.y, back.y, 1e-3f) && near_(x.z, back.z, 1e-3f), "right x up is back, not a mirrored camera");
        check(dot(back, V3{m[1][0], m[1][1], m[1][2]}) > 0.85f, "it looks back along the car");
        check(dot(r, V3{m[0][0], m[0][1], m[0][2]}) < -0.99f, "its right is the car's left");
        check(near_(w[3][0], at[0] - 2.5f * m[1][0] + 0.45f * m[2][0], 2e-3f) && w[3][3] == 1.f && w[0][3] == 0.f, "its place");
    }
    const auto spot = [&](float x, float y, bool mirrored, float& sx, float& sy) {
        const V3 q[4] = {{x - 0.02f, y - 0.02f, -0.5f}, {x + 0.02f, y - 0.02f, -0.5f}, {x + 0.02f, y + 0.02f, -0.5f}, {x - 0.02f, y + 0.02f, -0.5f}};
        float xy[18];
        const int k = seen(c, q, mirrored, xy);
        sx = sy = 0.f;
        for (int i = 0; i < k; ++i) sx += xy[2 * i] / static_cast<float>(k), sy += xy[2 * i + 1] / static_cast<float>(k);
        return k;
    };
    float x0, y0, x1, y1;
    check(spot(1.f, -4.5f, true, x0, y0) == 4 && x0 > 0.55f, "what is on the car's right is on the right, as in a mirror");
    check(spot(1.f, -4.5f, false, x1, y1) == 4 && near_(x0, 1.f - x1, 1e-4f) && near_(y0, y1, 1e-4f), "and on the left for a camera that takes over the whole screen");
    check(spot(0.f, -3.2f, true, x0, y0) == 4 && spot(0.f, -8.f, true, x1, y1) == 4 && near_(x0, 0.5f, 1e-3f) && y0 > y1 + 0.2f, "near things are low in the picture");
    check(spot(0.f, 1.f, true, x0, y0) == 0, "nothing of what is in front of the car");
    for (int n = 0; n < 2000; ++n) {  // whatever is asked for, nothing is drawn outside the picture
        V3 q[4];
        for (V3& p : q) p = {rnd(-9.f, 9.f), rnd(-14.f, 3.f), -0.5f};
        float xy[20];
        const int k = seen(c, q, n % 2 == 0, xy);
        bool in = k <= 9;
        for (int i = 0; i < 2 * k; ++i) in = in && xy[i] > -1e-3f && xy[i] < 1.001f;
        check(in, "inside the picture, nine corners at most");
    }
    const V3 straight = track(0.9f, -2.5f, -1.4f, 0.f, 3.f, -0.5f), right = track(0.9f, -2.5f, -1.4f, 0.16f, 3.f, -0.5f), left = track(0.9f, -2.5f, -1.4f, -0.16f, 3.f, -0.5f);
    check(near_(straight.x, 0.9f, 1e-4f) && near_(straight.y, -5.5f, 1e-4f), "straight back");
    check(right.x > 1.2f && left.x < 0.6f && right.y < -4.f && left.y < -4.f, "wheels to the right: the tail goes to the right");
    const V3 start = track(-0.9f, -2.5f, -1.4f, 0.16f, 0.f, -0.5f), almost = track(0.9f, -2.5f, -1.4f, 0.0041f, 3.f, -0.5f);
    check(near_(start.x, -0.9f, 1e-4f) && near_(start.y, -2.5f, 1e-4f), "it starts at the bumper");
    check(near_(almost.x, straight.x, 0.06f) && near_(almost.y, straight.y, 0.06f), "no jump from straight to a wide curve");
    // the glass for it: square to the camera, exactly where and as wide as asked
    View v;
    v.at = {0.2f, -6.f, 1.6f}, v.f = unit(V3{0.05f, 1.f, -0.1f}), v.r = unit(cross(v.f, V3{0.f, 0.f, 1.f})), v.u = cross(v.r, v.f), v.t = 0.55f;
    Glass g;
    g.lo[0] = -0.4f, g.hi[0] = 0.4f, g.lo[1] = -0.03f, g.hi[1] = 0.01f, g.lo[2] = -0.2f, g.hi[2] = 0.25f, g.out = 1, g.along = 0, g.up = 2;
    Pose p;
    check(face(v, g, 0.7f, 0.8f, 0.26f, p) && near_(p.w, 0.26f, 1e-3f) && near_(p.x + p.w / 2, 0.7f, 1e-4f) && near_(p.y + p.h / 2, 0.8f, 1e-4f), "as wide as asked, where it was asked");
    for (int i = 0; i < 4; ++i) {
        V3 d = sum(p.offset, v.at, -1.f);
        for (int k = 0; k < 3; ++k) d = sum(d, p.axis[k], p.corner[i][k]);
        const float z = dot(d, v.f), sx = 0.5f + v.sx * dot(d, v.r) / (z * v.t), sy = 0.5f - v.sy * dot(d, v.u) / (z * v.t);
        check(near_(sx, i == 0 || i == 3 ? p.x + p.w : p.x, 1e-3f) && near_(sy, i < 2 ? p.y + p.h : p.y, 1e-3f), "bottom right, bottom left, top left, top right on the screen");
    }
}
// What the release test sets up in the world: an upright glass, a camera at an angle to it, a car where the glass leads the
// camera's look; and the hand mirror, whose glass is only a part of its box and lies flat in the model.
void onItsOwn() {
    const V3 z = {0.f, 0.f, 1.f};
    for (int n = 0; n < 3000; ++n) {
        Glass g;
        g.out = n % 3, g.along = (g.out + 1 + (n / 3) % 2) % 3, g.up = 3 - g.out - g.along, g.turned = (n / 6) % 2 != 0;
        for (int i = 0; i < 3; ++i) g.lo[i] = rnd(-1.f, 0.f), g.hi[i] = g.lo[i] + rnd(0.02f, 1.5f);
        const V3 at = {rnd(-3000.f, 3000.f), rnd(-3000.f, 3000.f), rnd(0.f, 50.f)}, way = turned({0.f, 1.f, 0.f}, rnd(-3.1f, 3.1f));
        const float a = rnd(0.f, 0.8f), d = rnd(0.8f, 3.5f);
        const V3 out = turned(way, a), eye = sum(at, turned(way, 2.f * a), d);
        const Pose p = upright(g, at, out);
        check(dot(bounce(eye, at, out), way) > 0.9999f, "the camera's look leads to the car");
        check(near_(dot(cross(p.axis[0], p.axis[1]), p.axis[2]), 1.f, 1e-3f) && dot(p.axis[g.up], z) > 0.999f, "it stands upright and is not mirrored");
        V3 again[3];
        axesOf(p.turn, again);
        for (int i = 0; i < 3; ++i) check(dot(again[i], p.axis[i]) > 0.9995f, "its angles say the same");
        float m[3][4] = {};
        for (int i = 0; i < 3; ++i) m[i][0] = p.axis[i].x, m[i][1] = p.axis[i].y, m[i][2] = p.axis[i].z;
        const float o[3] = {p.offset.x, p.offset.y, p.offset.z};
        Record r{};
        check(place(m, o, p.corner, r), "the record can be written");
        check(dot(V3{r.plane[0], r.plane[1], r.plane[2]}, out) > 0.999f, "the mirror's plane faces the way it was asked to");
        const Pose raw = untouched(g, at);
        check(raw.axis[0].x > 0.999f && raw.axis[1].y > 0.999f && raw.axis[2].z > 0.999f, "as made: not turned");
        const float flat[3][4] = {{1.f, 0.f, 0.f, 0.f}, {0.f, 1.f, 0.f, 0.f}, {0.f, 0.f, 1.f, 0.f}}, o2[3] = {raw.offset.x, raw.offset.y, raw.offset.z};
        Record r2{};
        check(place(flat, o2, raw.corner, r2) && r2.plane[g.out] * ((g.out == 2) != g.turned ? 1.f : -1.f) > 0.999f, "as made: its plane faces its front");
        V3 mid{};
        for (int c = 0; c < 4; ++c) mid = sum(mid, V3{r.corner[c][0], r.corner[c][1], r.corner[c][2]}, 0.25f);
        check(near_(mid.x, at.x, 2e-3f) && near_(mid.y, at.y, 2e-3f) && near_(mid.z, at.z, 2e-3f), "the glass's middle is where it was asked to be");
    }
    Glass hand;  // as in kGlasses: the handle runs on past the frame at the +y end
    hand.lo[0] = -0.098f, hand.hi[0] = 0.098f, hand.lo[1] = -0.290f, hand.hi[1] = -0.112f, hand.lo[2] = 0.f, hand.hi[2] = 0.016f, hand.out = 2, hand.along = 0, hand.up = 1;
    const Pose p = upright(hand, {0.f, 0.f, 2.f}, {0.f, -1.f, 0.f});
    check(p.axis[1].z > 0.999f && p.axis[2].y < -0.999f, "the hand mirror hangs from its handle, its glass to the front");
}
// The wide interior mirror (2026-12-22): a standing mirror of the game that lies on its side. Its glass leans in the model.
void interior() {
    Glass g;
    g.lo[0] = -0.2955f, g.hi[0] = 0.2955f, g.lo[1] = -0.0726f, g.hi[1] = -0.0725f, g.lo[2] = 0.030f, g.hi[2] = 1.682f, g.out = 1, g.along = 2, g.up = 0, g.lean = 0.175f;
    // picture 260: our camera 2.296 m straight before it, 40 degrees; the glass's edges as measured, in pixels of 1600 x 900
    {
        View v;
        v.at = {0.f, -2.296f, 0.f}, v.f = {0.f, 1.f, 0.f}, v.r = {1.f, 0.f, 0.f}, v.u = {0.f, 0.f, 1.f}, v.t = std::tan(20.f * 0.0174533f);
        const V3 n = {0.f, -1.f, 0.f}, z = {0.f, 0.f, 1.f};
        Glass box = g;  // as the test hung it: square to its box, which begins at y -0.264
        box.lean = 0.f, box.lo[0] = -0.318f, box.hi[0] = 0.318f, box.lo[1] = -0.264f, box.hi[1] = 0.262f, box.lo[2] = 0.f, box.hi[2] = 1.722f;
        Pose p;
        stand(v, box, {0.f, 1.f, 0.f}, n, z, cross(z, n), p);
        p.offset = sum(p.offset, V3{0.f, 1.f, 0.f}, 2.296f - p.far_);
        float x0 = 9999.f, x1 = -9999.f;
        Pose q;
        stand(v, g, {}, n, z, cross(z, n), q);  // only for the corners in the object's own frame
        for (int i = 0; i < 4; ++i) {
            V3 d = sum(p.offset, v.at, -1.f);
            for (int k = 0; k < 3; ++k) d = sum(d, p.axis[k], q.corner[i][k]);
            const float x = 1600.f * (0.5f + v.sx * d.x / (d.y * v.t));
            x0 = std::min(x0, x), x1 = std::max(x1, x);
        }
        check(near_(x0, 415.f, 8.f) && near_(x1, 1241.f, 8.f), "the glass in the model is where picture 260 shows it");
    }
    // Why the game's own mirror picture filled only one end of the glass on 2026-12-22: the plane passed then was the front of the whole
    // box (y -0.266), and the glass leans away from it. Measured on four pictures, the picture ends where the glass is 0.085 to 0.115 m
    // behind that plane. The corners that are passed now lie on the glass, so no place of it is off the plane.
    {
        const Pose q = upright(g, {}, {0.f, -1.f, 0.f});
        const auto off = [&](float lean, float face, float z) { return std::fabs(-0.07255f + 0.175f * (z - 0.856f) - (face + lean * (z - 0.856f))); };
        int near_plane = 0, all_ = 0;
        const float lean = (q.corner[0][1] - q.corner[1][1]) / (q.corner[0][2] - q.corner[1][2]), face = (q.corner[0][1] + q.corner[1][1]) / 2;
        for (float z = 0.030f; z <= 1.682f; z += 0.01f) {
            ++all_, near_plane += off(0.f, -0.266f, z) < 0.1f;
            check(off(lean, face, z) < 0.002f, "the corners that are passed lie on the glass, all along it");
        }
        check(near_plane > all_ / 8 && near_plane < all_ / 2, "the corners of the box leave only one end of it near the plane");
    }
    const Housing h;
    check(h.outX / h.outY > 2.6f && h.outX / h.outY < 3.f && h.inX < longSide(g) / 2 && h.inY < g.hi[0] && h.outX > 0.886f && h.outY > 0.312f, "the housing covers the grey rim and nothing but a little of the glass");
    // the corner of the grey rim (round by 0.10 m) lies within the round corner of the housing
    for (int i = 0; i <= 20; ++i) {
        const float a = 1.5707963f * static_cast<float>(i) / 20.f, x = 0.786f + 0.10f * std::sin(a), y = 0.212f + 0.10f * std::cos(a);
        check(std::hypot(std::max(0.f, x - (h.outX - h.outRound)), std::max(0.f, y - (h.outY - h.outRound))) <= h.outRound, "the rim's round corner is covered");
    }
    for (int q = 0; q < 4; ++q) {
        float xy[4 * kQuarter];
        housing(h, q, xy);
        double area = 0.0;
        for (int i = 0, n = 2 * kQuarter; i < n; ++i) { const int j = (i + 1) % n; area += xy[2 * i] * xy[2 * j + 1] - xy[2 * j] * xy[2 * i + 1]; }
        const double want = h.outX * h.outY - h.inX * h.inY - 0.2146 * (h.outRound * h.outRound - h.inRound * h.inRound);
        check(std::fabs(std::fabs(area) / 2 - want) < 0.003, "a quarter of the housing is a frame and crosses nothing");
        Housing ring;  // the curved mirror's
        ring.outX = ring.outY = 0.385f, ring.inX = ring.inY = 0.352f, ring.power = 2.f;
        housing(ring, q, xy);
        for (int i = 1; i < kQuarter - 1; ++i)
            check(near_(std::hypot(xy[2 * i], xy[2 * i + 1]), 0.385f, 1e-4f) && near_(std::hypot(xy[2 * (kQuarter + i)], xy[2 * (kQuarter + i) + 1]), 0.352f, 1e-4f), "a round mirror gets a round frame");
    }

    // how far ahead: a steady swing goes on, trembling does not
    {
        Lead steady, shaky;
        V3 was = {}, turn = {2e-4f, 0.f, 0.f};
        for (int i = 0; i < 60; ++i) {
            const V3 is = {rnd(-1e-4f, 1e-4f), rnd(-1e-4f, 1e-4f), 0.f};
            steady.saw(turn, {}, turn, {}), shaky.saw(was, {}, is, {}), was = is;
        }
        check(steady.ahead() > 0.99f && shaky.ahead() < 0.5f, "the camera's steady swing is carried on, its trembling is not");
    }
    int hung = 0, looks = 0;
    for (int n = 0; n < 6000; ++n) {
        View v;
        const float yaw = rnd(-0.5f, 0.5f), pitch = rnd(-0.35f, 0.1f);
        v.at = {rnd(-1.f, 1.f), rnd(-8.f, 0.3f), rnd(0.9f, 2.6f)};
        v.f = {-std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), std::sin(pitch)};
        v.r = unit(cross(v.f, V3{0.f, 0.f, 1.f})), v.u = cross(v.r, v.f), v.t = rnd(0.35f, 0.7f);
        const float cx = rnd(0.15f, 0.85f), cy = rnd(0.10f, 0.6f), w = rnd(0.11f, 0.31f);
        Pose p;
        g.flip = n % 2 != 0;
        if (!hang(v, g, cx, cy, w, p)) continue;
        ++hung;
        check(near_(dot(cross(p.axis[0], p.axis[1]), p.axis[2]), 1.f, 1e-3f), "turned, not mirrored");
        V3 again[3];
        axesOf(p.turn, again);
        for (int i = 0; i < 3; ++i) check(dot(again[i], p.axis[i]) > 0.9995f, "the angles of the leaning glass say the same");
        // the glass itself, from the object's axes: its corners lie where the frame is drawn, bottom right first
        for (int i = 0; i < 4; ++i) {
            V3 a = p.offset;
            for (int k = 0; k < 3; ++k) a = sum(a, p.axis[k], p.corner[i][k]);
            const V3 b = sum(sum(p.middle, p.along, (i == 0 || i == 3 ? 0.5f : -0.5f) * longSide(g)), p.up, (i < 2 ? -0.5f : 0.5f) * (g.hi[0] - g.lo[0])), d = sum(a, b, -1.f);
            check(dot(d, d) < 1e-5f, "the leaning glass is square to the way it looks");
            check(std::fabs(dot(sum(a, p.middle, -1.f), p.out)) < 2e-3f, "all of it lies in one plane");
            float sx = 0.f, sy = 0.f;
            check(onScreen(v, p, i == 0 || i == 3 ? h.inX : -h.inX, i < 2 ? -h.inY : h.inY, sx, sy) && sx > p.x - 2e-3f && sx < p.x + p.w + 2e-3f && sy > p.y - 2e-3f && sy < p.y + p.h + 2e-3f, "the opening lies on the glass");
        }
        check(near_(p.x + p.w / 2, cx, 5e-3f) && near_(p.y + p.h / 2, cy, 5e-3f) && near_(p.w, w, w * 0.04f), "where the widget is, as wide as asked");
        check((dot(p.axis[2], p.along) > 0.f) == g.flip, "the stand is on the right, flipped on the left");
        // horizon and road: straight ahead the upper edge looks above the horizon, the lower one down to the road
        const auto slope = [&](float y) { const V3 b = bounce(v.at, sum(p.middle, p.up, y), p.out); return b.z / std::sqrt(b.x * b.x + b.y * b.y); };
        // hung high above the car the middle meets the bonnet of a car 27 m back instead: from near your bumper to far down the road
        const float way = std::hypot(p.middle.x, 27.f + p.middle.y);  // from the glass to the place behind the car
        const bool high = (p.middle.z - 0.1f) / way > 0.375f * (g.hi[0] - g.lo[0]) / p.far_;
        if (std::fabs(cx - 0.5f) < 0.1f && !high) check(slope(0.29f) > 0.f && slope(-0.29f) < -0.02f && slope(0.f) < 0.f, "the horizon and the road are both in it");
        if (std::fabs(cx - 0.5f) < 0.1f && high) check(p.middle.z + slope(0.f) * way < 0.6f || p.middle.z > 4.1f, "hung high its middle looks at the car behind you, not over it");
        // wherever the camera is, the middle looks at one place 27 m behind the middle of the car (told on 2026-12-31: it went along with the camera)
        {
            const V3 b = bounce(v.at, p.middle, p.out);
            const float s = (-27.f - p.middle.y) / b.y;
            check(b.y < 0.f && std::fabs(p.middle.x + s * b.x) < 0.1f, "the middle of the glass looks at the same place behind the car");
        }
        // your own car, 4.8 x 1.9 x 1.45 m: from behind and above, no look that comes back from the glass meets it
        if (v.at.y < -5.f && v.at.z > 1.6f && cy < 0.2f && pitch > -0.2f && std::fabs(cx - 0.5f) < 0.1f)
            for (const float x : {-0.8f, 0.f, 0.8f})
                for (const float y : {-0.28f, 0.f, 0.28f}) {
                    const V3 a = sum(sum(p.middle, p.along, x), p.up, y), b = bounce(v.at, a, p.out);
                    for (float s = 0.f; s < 14.f; s += 0.1f) { const V3 c = sum(a, b, s); check(!(std::fabs(c.x) < 0.95f && std::fabs(c.y) < 2.4f && c.z > -0.6f && c.z < 0.85f), "your own roof is not in it"); }
                }
        // what stands where the middle looks is seen in the middle
        V3 at;
        float metres = 0.f;
        if (looksAt(v.at, p.middle, p.out, 0.f, at, metres)) {
            ++looks;
            const V3 d = sum(imageOf(at, p.middle, p.out), v.at, -1.f), m = sum(p.middle, v.at, -1.f);
            check(dot(unit(d), unit(m)) > 0.99999f && metres > 0.f && near_(at.z, 0.f, 1e-2f), "the car for the proof stands where the glass shows it");
        }
    }
    check(hung > 5000 && looks > 4000, "it hangs for the cameras behind and in the car");
}
// ---- driving and turning the camera (2026-12-24, reported: the glass is a little beside its place and trembles when the camera is
// turned while driving). A made-up game: every picture it moves the car by the step it measured on the picture before, then the
// camera behind the car, then draws. The script runs before that, not in every picture, and reads the car of the last picture and a
// camera that is AGE pictures older still. Measured is where the middle of the glass is in the picture that is drawn, against where it
// was asked to be, in widths of the screen: how far beside, and how much that changes from picture to picture.
namespace drive {
using Car = Follow::Car;
using Cam = Follow::Cam;
struct Way { const char* name; float fps; int age; float skips; bool turns, bumps, stops, shakes, young, late = false; float slips = 0.f; };  // SLIPS: car and camera are read up to so much of a picture apart (a film of 2026-12-29). LATE: the script is told the step of the picture before
struct Told { float off = 0.f, offMost = 0.f, jump = 0.f, jumpMost = 0.f, turnJump = 0.f; int n = 0, turned = 0; float age = 0.f, sayOff = 0.f; int said = 0; bool young = false; };  // SAYOFF: the most by which the menu's own measuring was wrong

// The sum as it was until then (real_mirror.inc, state of 2026-12-24 morning).
struct Before {
    struct Seen { double at; Car car; };
    std::vector<Seen> seen;
    int frames = 0;
    float each = 16.f, age = 0.f;
    Lead lead;
    V3 rateAt, rateF, rateU, lastAt, lastF, lastU;
    bool moving = false, camera = false;
    double viewAt = 0.0;
    Car then(double now, int count, const Car& is) {
        const int ran = count - frames;
        if (!seen.empty() && ran > 0) each += (static_cast<float>(now - seen.back().at) / static_cast<float>(ran) - each) * 0.1f;
        frames = count;
        seen.push_back({now, is});
        if (seen.size() > 12) seen.erase(seen.begin());
        age = 1.4f * std::clamp(each, 4.f, 80.f);
        const double t = now - age;
        for (size_t i = seen.size(); i-- > 1;) {
            const Seen &a = seen[i - 1], &b = seen[i];
            if (t < a.at) continue;
            const float k = static_cast<float>((t - a.at) / std::max(0.001, b.at - a.at));
            Car c;
            c.at = sum(a.car.at, sum(b.car.at, a.car.at, -1.f), k);
            for (int n = 0; n < 3; ++n) c.axis[n] = unit(sum(a.car.axis[n], sum(b.car.axis[n], a.car.axis[n], -1.f), k));
            return c;
        }
        return seen.front().car;
    }
    void view(double now, int count, const Car& is, const Cam& cam, View& v) {
        const Car car = then(now, count, is);
        const auto in = [&](const V3& a) { return V3{dot(a, car.axis[0]), dot(a, car.axis[1]), dot(a, car.axis[2])}; };
        const V3 pos = in(sum(cam.at, car.at, -1.f)), lf = in(cam.f), lu = in(cam.u);
        v.at = pos, v.f = lf, v.u = lu;
        const float passed = static_cast<float>(now - viewAt);
        const V3 step = sum(pos, lastAt, -1.f);
        viewAt = now;
        if (camera && passed > 1.f && passed < 400.f && dot(step, step) < 0.36f && dot(lf, lastF) > 0.97f && dot(lu, lastU) > 0.97f) {
            const float per = 1.f / passed;
            const V3 a = sum({}, step, per), f = sum({}, sum(lf, lastF, -1.f), per), u = sum({}, sum(lu, lastU, -1.f), per);
            if (moving) lead.saw(rateF, rateAt, f, a);
            rateAt = a, rateF = f, rateU = u, moving = true;
            const float on = lead.ahead() * std::clamp(age * (1.f + 1.f / 1.4f), 8.f, 160.f);
            v.at = sum(pos, a, on), v.f = unit(sum(lf, f, on)), v.u = unit(sum(lu, u, on));
        } else moving = false;
        lastAt = pos, lastF = lf, lastU = lu, camera = true;
        v.r = unit(cross(v.f, v.u)), v.u = cross(v.r, v.f);
    }
};
float noise(uint32_t& seed) { seed = seed * 1664525u + 1013904223u; return static_cast<float>(seed >> 8) / 8388607.5f - 1.f; }  // -1 to 1

Told run(const Way& way, bool now_, float seconds = 24.f) {
    uint32_t seed = 11;
    Glass g;
    g.lo[0] = -0.2955f, g.hi[0] = 0.2955f, g.lo[1] = -0.0726f, g.hi[1] = -0.0725f, g.lo[2] = 0.030f, g.hi[2] = 1.682f, g.out = 1, g.along = 2, g.up = 0, g.lean = 0.175f;
    constexpr float cx = 0.5f, cy = 0.118f, wide = 0.179f;
    Before before;
    Follow follow;
    Witness witness;
    std::map<int, std::pair<float, float>> truth;
    Told told;
    std::vector<Car> cars;
    std::vector<Cam> cams;
    float speed = 0.f, heading = 0.4f, orbit = 0.f, orbitRate = 0.f, tilt = 0.f, anchor = 0.f, dist = 5.8f, held = 0.f, phase = 0.f;
    V3 at = {1200.f, -800.f, 20.f};
    double wall = 1000.0;
    float step = 1.f / way.fps, stepWas = step;
    Pose hung;
    bool has = false, first = true;
    float wasX = 0.f, wasY = 0.f, t = 0.f;
    const auto real = [&](int n) {  // how long this picture really takes
        const float base = 1.f / way.fps * (1.f + 0.25f * noise(seed));
        return n % 47 == 46 ? base * 2.4f : base;
    };
    for (int n = 0; t < seconds; ++n) {
        const float lasts = real(n);
        // the script: before the game moves, with what the last pictures left
        if (n > 4 && (noise(seed) + 1.f) * 0.5f >= way.skips) {
            const Car& car = cars.back();
            Cam cam = cams[cams.size() - 1 - static_cast<size_t>(way.age)];
            const Car& past = cars[cars.size() - 1 - static_cast<size_t>(way.age)];
            if (way.slips > 0.f && cars.size() > 4) cam.at = sum(cam.at, sum(past.at, cars[cars.size() - 2 - static_cast<size_t>(way.age)].at, -1.f), way.slips * noise(seed));
            View v;
            v.t = 0.466f;
            const double clock = wall + 1.5 * static_cast<double>(noise(seed));
            bool ok = true;
            if (now_) {
                Cam c;
                witness.stood(n, car);
                View lens;
                lens.t = 0.466f;
                float aside = 0.f, down = 0.f, askew = 0.f;
                const auto then = truth.find(n - 1 - way.age);
                if (follow.judged > 60 && witness.look(n, follow.age, cam, lens, longSide(g), aside, down, askew) && then != truth.end())
                    ++told.said, told.sayOff = std::max(told.sayOff, std::hypot(aside - then->second.first, down - then->second.second));
                follow.next(n, way.late ? stepWas : step, car, cam, way.young ? &cams.back() : nullptr, c);
                v.at = c.at, v.f = c.f, v.u = c.u, v.r = unit(cross(v.f, v.u)), v.u = cross(v.r, v.f), v.top = follow.up;
            } else before.view(clock, n, car, cam, v);
            ok = hang(v, g, cx, cy, wide, hung);
            has = has || ok;
            if (now_ && ok) witness.hung(n, hung, cx, cy);
        }
        // the game: the car
        t += step;
        const float beat = std::fmod(t, 8.f);
        const float wish = way.stops ? (beat < 5.f ? 24.f : 0.f) : 16.f + 8.f * std::sin(t * 0.35f), pull = std::clamp((wish - speed) / 0.25f, -9.5f, 5.f);
        speed = std::max(0.f, speed + pull * step);
        heading += 0.22f * std::sin(t * 0.5f) * std::min(1.f, speed / 8.f) * step;
        phase += speed * step;  // metres driven: the road's bumps
        const float rough = way.bumps ? 1.f : 0.05f;
        const float lift = rough * (0.020f * std::sin(phase * 0.9f) + 0.010f * std::sin(phase * 2.3f + 1.f) + 0.004f * std::sin(phase * 5.1f)) + 0.03f * phase;
        const float nose = rough * (0.010f * std::sin(phase * 0.9f + 0.8f) + 0.004f * std::sin(phase * 2.3f)) + 0.03f - 0.0035f * pull, lean = rough * 0.008f * std::sin(phase * 1.3f) - 0.02f * std::sin(t * 0.5f);
        at.x += -std::sin(heading) * speed * step, at.y += std::cos(heading) * speed * step, at.z = 20.f + lift;
        Car car;
        car.at = at;
        axesOf({nose, lean, heading}, car.axis);
        // the camera: behind the car, on a softened height, swung round by the player
        const float turn = std::fmod(t, 6.f);
        float push = 0.f;
        if (way.turns) push = turn < 1.f ? 0.f : turn < 2.2f ? 1.6f : turn < 2.6f ? 0.f : turn < 4.0f ? -1.9f : turn < 4.5f ? 0.f : 0.7f * std::sin(t * 5.f);
        orbitRate += (push - orbitRate) * step / (step + 0.10f);
        orbit = std::clamp(orbit + orbitRate * step, -1.1f, 1.1f);
        if (push == 0.f) held += step; else held = 0.f;
        if (held > 0.3f) orbit *= 1.f - step / (step + 0.8f);
        tilt += ((way.turns ? 0.10f * std::sin(t * 1.7f) : 0.f) - tilt) * step / (step + 0.15f);
        if (first) anchor = at.z;
        const float climb = 0.03f * speed;
        anchor += climb * step, anchor += (at.z - anchor) * step / (step + 0.15f);
        dist += (5.8f + 0.03f * speed - dist) * step / (step + 0.4f);
        const float tremble = way.shakes ? 0.0008f : 0.0001f, yaw = heading + orbit + tremble * noise(seed), pitch = -0.05f + tilt + tremble * noise(seed);
        Cam cam;
        V3 axis[3];
        axesOf({pitch, 0.f, yaw}, axis);
        cam.f = axis[1], cam.u = axis[2];
        cam.at = sum(sum(V3{at.x, at.y, anchor}, V3{0.f, 0.f, 1.5f}), cam.f, -dist);
        first = false;
        cars.push_back(car), cams.push_back(cam);
        // the picture
        if (has && t > 3.f) {
            View v;
            v.t = 0.466f;
            const auto in = [&](const V3& a) { return V3{dot(a, car.axis[0]), dot(a, car.axis[1]), dot(a, car.axis[2])}; };
            v.at = in(sum(cam.at, car.at, -1.f)), v.f = in(cam.f), v.u = in(cam.u), v.r = unit(cross(v.f, v.u));
            float x = 0.f, y = 0.f;
            if (onScreen(v, hung, 0.f, 0.f, x, y)) {
                truth[n] = {x - cx, (y - cy) * 9.f / 16.f};
                // Beside its place: the box around it, which is what hang() puts there. It hangs along the car, so with the camera to the side
                // the nearer half is the bigger one, and the middle of the glass is not the middle of the box.
                float x0 = 9.f, x1 = -9.f, y0 = 9.f, y1 = -9.f;
                for (int c = 0; c < 4; ++c) {
                    float px = x, py = y;
                    onScreen(v, hung, (c == 0 || c == 3 ? 0.5f : -0.5f) * longSide(g), (c < 2 ? -0.5f : 0.5f) * (g.hi[g.up] - g.lo[g.up]), px, py);
                    x0 = std::min(x0, px), x1 = std::max(x1, px), y0 = std::min(y0, py), y1 = std::max(y1, py);
                }
                x = (x0 + x1) / 2 - cx, y = ((y0 + y1) / 2 - cy) * 9.f / 16.f;
                const float off = std::hypot(x, y), jump = std::hypot(x - wasX, y - wasY);
                if (told.n) {
                    told.jump += jump, told.jumpMost = std::max(told.jumpMost, jump);
                    if (std::fabs(orbitRate) > 0.2f) told.turnJump += jump, ++told.turned;
                }
                told.off += off, told.offMost = std::max(told.offMost, off), ++told.n, wasX = x, wasY = y;
            }
        }
        wall += 1000.0 * static_cast<double>(lasts), stepWas = step, step = lasts;  // the game's next step is as long as this picture took
    }
    told.off /= static_cast<float>(told.n), told.jump /= static_cast<float>(told.n), told.turnJump /= static_cast<float>(std::max(1, told.turned));
    told.age = follow.age, told.young = follow.young;
    return told;
}
void all() {
    const Way ways[] = {
        {"steady road", 24.f, 1, 0.f, false, false, false, false, false}, {"steady road", 60.f, 1, 0.f, false, false, false, false, false},
        {"bumps, the camera trembles", 24.f, 1, 0.12f, false, true, false, true, false}, {"bumps, the camera trembles", 60.f, 1, 0.12f, false, true, false, true, false},
        {"sudden stops", 24.f, 1, 0.12f, false, true, true, true, false}, {"sudden stops", 60.f, 1, 0.f, false, true, true, true, false},
        {"the camera is turned", 20.f, 1, 0.12f, true, true, false, true, false}, {"the camera is turned", 24.f, 1, 0.12f, true, true, false, true, false}, {"the camera is turned", 60.f, 1, 0.12f, true, true, false, true, false}, {"the camera is turned", 144.f, 1, 0.12f, true, true, false, true, false},
        {"turned, stops", 20.f, 1, 0.12f, true, true, true, true, false}, {"turned, stops", 60.f, 1, 0.12f, true, true, true, true, false}, {"turned, stops", 144.f, 1, 0.12f, true, true, true, true, false},
        {"turned, camera not old", 24.f, 0, 0.12f, true, true, false, true, false}, {"turned, camera 2 old", 24.f, 2, 0.12f, true, true, false, true, false},
        {"turned, a younger camera", 24.f, 1, 0.12f, true, true, false, true, true}, {"turned, a younger camera", 60.f, 1, 0.12f, true, true, false, true, true},
        {"turned, the step told late", 24.f, 1, 0.12f, true, true, false, true, false, true}, {"turned, the step told late", 60.f, 1, 0.12f, true, true, false, true, false, true},
        {"read apart", 24.f, 1, 0.f, false, false, false, false, false, false, 0.25f}, {"read apart, bumps, stops", 24.f, 1, 0.12f, false, true, true, true, false, false, 0.25f}, {"read apart, turned", 24.f, 1, 0.12f, true, true, false, true, false, false, 0.25f}, {"read apart, turned", 60.f, 1, 0.12f, true, true, false, true, false, false, 0.25f},
    };
    printf("widths of the screen, before > now: beside its place on average, at most; change from picture to picture on average, at most, while the camera is turned\n");
    for (const Way& w : ways) {
        const Told a = run(w, false), b = run(w, true);
        printf("  %-27s %3.0f/s  %.4f > %.4f  %.4f > %.4f   %.4f > %.4f  %.4f > %.4f  %.4f > %.4f   age %.1f%s\n", w.name, w.fps, a.off, b.off, a.offMost, b.offMost, a.jump, b.jump, a.jumpMost, b.jumpMost, a.turnJump, b.turnJump, b.age, b.young ? " young" : "");
        const bool slow = w.fps < 30.f;
        check(b.off < 0.5f * a.off && b.jump < (w.slips > 0.f ? 0.56f : 0.62f) * a.jump, "nearer to its place than before, and it shakes less");
        // While the camera is turned, a glass that hangs along the car (2026-12-29) moves about a third more than one that hung square to the camera:
        // on average 0.0066 at 20/s where that one had 0.0050, both by this measure. Without a turn the limits are the old ones.
        // Since 2026-12-31 it looks at one place behind the car: 0.0068 at 20/s instead of 0.0066, and the same as before without a turn.
        const float more = w.turns ? 1.f : 0.f;
        check(b.off < (slow ? 0.0065f + 0.0025f * more : 0.0022f + 0.0003f * more) && b.jump < (slow ? 0.0060f + 0.0010f * more : 0.0020f + 0.0001f * more), "beside its place and from picture to picture: under these widths of the screen");
        check(near_(b.age, static_cast<float>(w.age), 0.26f) && b.young == w.young, "how old the camera is was found out, and whether there is a younger one");
        check(b.said > 200 && (b.sayOff < 0.0015f || w.slips > 0.f), "what the menu says about it is what is on the screen");
    }
    // the edges: twice in one frame, a step that is none, a jump across the map
    Follow f;
    Car car;
    car.axis[0] = {1.f, 0.f, 0.f}, car.axis[1] = {0.f, 1.f, 0.f}, car.axis[2] = {0.f, 0.f, 1.f};
    Cam cam{{0.f, -6.f, 1.5f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}, out, again;
    check(!f.next(1, 0.016f, car, cam, nullptr, out) && near_(out.at.y, -6.f, 1e-3f) && near_(out.at.z, 1.5f, 1e-3f), "the first picture: the camera as it is read");
    for (int n = 2; n < 40; ++n) check(f.next(n, n == 20 ? NAN : 0.016f, car, cam, &cam, out) && near_(out.at.y, -6.f, 1e-3f) && near_(out.f.y, 1.f, 1e-5f), "standing still: nothing is carried on");
    check(!f.young, "the same camera twice is no younger one");
    cam.at.y = -9.f;
    check(f.next(39, 0.016f, car, cam, &cam, again) && again.at.y == out.at.y, "asked twice in one frame: the same answer");
    car.at = {900.f, 40.f, 3.f}, cam.at = {900.f, 34.f, 4.5f};
    check(!f.next(40, 0.016f, car, cam, &cam, out) && near_(out.at.y, -6.f, 1e-3f) && near_(out.at.z, 1.5f, 1e-3f), "a jump across the map: from the start, nothing carried over");
    cam.f = {1.f, 0.f, 0.f};
    check(!f.next(41, 0.016f, car, cam, &cam, out) && near_(out.f.x, 1.f, 1e-5f), "a cut to another view: at once, not swung there");
}
}  // namespace drive
// ---- held by the camera of the very picture (2026-12-31) ---------------------------------------------------------------------------
namespace held {
struct Scene { Follow::Car car; V3 rows[3], eye; float tx = 0.8f, ty = 0.45f; };  // the car, and the camera as the game keeps it: right, up, back
// The camera 5.8 m behind the car's place and 1.5 m above it, swung round it by ORBIT.
Scene scene(float heading, float orbit, float pitch, const V3& at) {
    Scene s;
    axesOf({0.03f, -0.02f, heading}, s.car.axis);
    s.car.at = at;
    V3 cam[3];
    axesOf({pitch, 0.f, heading + orbit}, cam);
    s.rows[0] = cam[0], s.rows[1] = cam[2], s.rows[2] = {-cam[1].x, -cam[1].y, -cam[1].z};
    s.eye = sum(sum(at, V3{0.f, 0.f, 1.5f}), cam[1], -5.8f);
    return s;
}
// Where a point of the world is in the picture of this camera, with nothing of mirror_math.h.
bool seen(const Scene& s, const V3& p, float& x, float& y) {
    const V3 d = sum(p, s.eye, -1.f);
    const float z = -dot(d, s.rows[2]);
    if (z < 0.1f) return false;
    x = 0.5f + 0.5f * dot(d, s.rows[0]) / (z * s.tx), y = 0.5f - 0.5f * dot(d, s.rows[1]) / (z * s.ty);
    return true;
}
HoldAsk asked() {  // the wide mirror under the compass, as in the film of 2026-12-29
    HoldAsk a;
    Glass& g = a.box;
    g.lo[0] = -0.2955f, g.hi[0] = 0.2955f, g.lo[1] = -0.0726f, g.hi[1] = -0.0725f, g.lo[2] = 0.030f, g.hi[2] = 1.682f, g.out = 1, g.along = 2, g.up = 0, g.lean = 0.175f;
    a.cx = 0.5f, a.cy = 0.118f, a.width = 0.179f;
    return a;
}
// Where hang() puts the glass for this camera, in the world.
bool stands(const HoldAsk& ask, const Scene& s, Held& h, Pose& p) {
    View v;
    if (!viewOf(s.rows, s.eye, s.tx, s.ty, s.car, ask.top, v) || !hang(v, ask.box, ask.cx, ask.cy, ask.width, p)) return false;
    for (int i = 0; i < 3; ++i) h.axis[i] = apply(s.car.axis, p.axis[i]);
    h.at = sum(s.car.at, apply(s.car.axis, p.offset));
    return true;
}
struct Box { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };  // around the four corners of the glass in the picture: its middle and its size
bool boxOf(const Scene& s, const Held& h, const Pose& p, Box& b) {
    float x0 = 9.f, x1 = -9.f, y0 = 9.f, y1 = -9.f;
    for (int c = 0; c < 4; ++c) {
        float x = 0.f, y = 0.f;
        if (!seen(s, sum(h.at, apply(h.axis, V3{p.corner[c][0], p.corner[c][1], p.corner[c][2]})), x, y)) return false;
        x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    }
    b = {(x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0};
    return true;
}
bool alike(const Held& a, const Held& b, float metres) {
    const V3 d = sum(a.at, b.at, -1.f);
    return dot(d, d) < metres * metres && dot(a.axis[0], b.axis[0]) > 0.99999f && dot(a.axis[1], b.axis[1]) > 0.99999f && dot(a.axis[2], b.axis[2]) > 0.99999f;
}
void all() {
    uint32_t seed = 3;
    const auto some = [&seed](float most) { return most * drive::noise(seed); };
    HoldAsk ask = asked();
    // 1. Wherever the script had it, as long as that is near: in the picture it is where the widget is.
    double scriptOff = 0.0, heldOff = 0.0, told = 0.0;
    float heldMost = 0.f, boxMost = 0.f;
    int n = 0;
    for (int i = 0; i < 2000; ++i) {
        const float heading = some(3.f), orbit = some(0.9f), pitch = -0.05f + some(0.1f);
        const V3 at = {some(30.f), some(30.f), 20.f + some(10.f)};
        Scene now = scene(heading, orbit, pitch, at), thought = scene(heading + some(0.01f), orbit + some(0.02f), pitch + some(0.01f), sum(at, V3{some(0.02f), some(0.02f), some(0.03f)}));
        thought.eye = sum(thought.eye, V3{some(0.25f), some(0.25f), some(0.08f)});  // what reckoning ahead gets wrong at speed: a few points of a metre
        now.tx = thought.tx = 0.7f + some(0.2f), now.ty = thought.ty = now.tx * 9.f / 16.f;
        ask.cx = 0.5f + some(0.25f), ask.cy = 0.15f + some(0.07f), ask.width = 0.18f + some(0.05f);
        ask.lensX = 0.5f / now.tx * (1.f + some(0.03f)), ask.lensY = 0.5f / now.ty;
        Held is, want, to;
        Pose p, q;
        if (!stands(ask, thought, is, q) || !stands(ask, now, want, p)) continue;
        float aside = 0.f, down = 0.f, deep = 0.f;
        const HoldSays says = hold(ask, now.rows, now.eye, now.tx, now.ty, now.car, is, to, aside, down, deep);
        check(says == HoldSays::held && alike(to, want, 1e-5f), "a glass that the script put nearby is held");
        Box was, will;
        if (says != HoldSays::held || !boxOf(now, is, q, was) || !boxOf(now, to, p, will)) continue;
        check(near_(will.x, p.x + p.w / 2, 1e-4f) && near_(will.y, p.y + p.h / 2, 1e-4f) && near_(will.w, p.w, 2e-4f) && near_(will.h, p.h, 2e-4f), "the picture's camera as the game keeps it is the camera that hang() reckons with");
        check(near_(will.x, ask.cx, 4e-3f) && near_(will.y, ask.cy, 6e-3f) && near_(will.w, ask.width, ask.width * 0.04f), "in the picture it is where the widget is, and as wide");
        boxMost = std::max(boxMost, std::hypot(will.x - ask.cx, (will.y - ask.cy) * 9.f / 16.f));
        // what is told about the script's place: the middle of the glass, as this picture would have shown it
        float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f;
        seen(now, sum(is.at, apply(is.axis, p.centre)), x0, y0), seen(now, sum(to.at, apply(to.axis, p.centre)), x1, y1);
        check(near_(aside, x0 - x1, 1e-4f) && near_(down, (y0 - y1) * now.ty / now.tx, 1e-4f), "how far beside its place the script had it is told as the picture would have shown it");
        const float left = std::hypot(will.x - p.x - p.w / 2, (will.y - p.y - p.h / 2) * 9.f / 16.f);
        scriptOff += std::hypot(was.x - ask.cx, (was.y - ask.cy) * 9.f / 16.f), heldOff += left, told += std::hypot(aside, down), ++n;
        heldMost = std::max(heldMost, left);
    }
    scriptOff /= std::max(1, n), heldOff /= std::max(1, n), told /= std::max(1, n);
    printf("held by the picture's camera, %d cameras, widths of the screen: the script's glass %.4f beside its place (told: %.4f), the held one %.6f, at most %.6f; the box of the held one from the widget's middle at most %.4f\n", n, scriptOff, told, heldOff, heldMost, boxMost);
    check(n > 1800 && scriptOff > 0.004 && heldOff < 2e-5 && heldMost < 1e-4f, "the script's glass is points of 4K beside its place, the held one is not");

    // 2. A drive: the camera swings and the car bumps, the script is a little wrong in every picture. From picture to picture the held glass stays.
    ask = asked();
    double jumpScript = 0.0, jumpHeld = 0.0, wideScript = 0.0, wideHeld = 0.0;
    float jumpMost = 0.f;
    Box lastWas, lastWill;
    int pictures = 0;
    V3 at = {100.f, -50.f, 20.f};
    for (int i = 0; i < 600; ++i) {
        const float t = static_cast<float>(i) / 24.f, heading = 0.4f + 0.3f * std::sin(t * 0.5f), orbit = 0.6f * std::sin(t * 0.9f), pitch = -0.05f + 0.05f * std::sin(t * 1.7f);
        at = sum(at, V3{-std::sin(heading), std::cos(heading), 0.f}, 45.f / 24.f);  // 100 mph at 24 pictures a second
        at.z = 20.f + 0.02f * std::sin(t * 11.f);
        const Scene now = scene(heading, orbit, pitch, at);
        Scene thought = scene(heading + some(0.004f), orbit + some(0.01f), pitch + some(0.004f), at);
        thought.eye = sum(thought.eye, V3{some(0.08f), some(0.25f), some(0.04f)});
        Held is, to;
        Pose p, q;
        float aside = 0.f, down = 0.f, deep = 0.f;
        if (!stands(ask, thought, is, q) || hold(ask, now.rows, now.eye, now.tx, now.ty, now.car, is, to, aside, down, deep) != HoldSays::held) { check(false, "held all along the drive"); continue; }
        Held want;
        Box was, will;
        if (!stands(ask, now, want, p) || !boxOf(now, is, q, was) || !boxOf(now, to, p, will)) continue;
        if (pictures++) {
            const float a = std::hypot(was.x - lastWas.x, (was.y - lastWas.y) * 9.f / 16.f), b = std::hypot(will.x - lastWill.x, (will.y - lastWill.y) * 9.f / 16.f);
            jumpScript += a, jumpHeld += b, jumpMost = std::max(jumpMost, b), wideScript += std::fabs(was.w - lastWas.w), wideHeld += std::fabs(will.w - lastWill.w);
        }
        lastWas = was, lastWill = will;
    }
    jumpScript /= pictures, jumpHeld /= pictures, wideScript /= pictures, wideHeld /= pictures;
    printf("  a drive at 100 mph, from picture to picture: the script's glass moves %.4f and changes its width by %.4f, the held one %.6f (at most %.6f) and %.6f\n", jumpScript, wideScript, jumpHeld, jumpMost, wideHeld);
    check(pictures > 590 && jumpScript > 0.003 && jumpHeld < 1e-4 && jumpMost < 4e-4f && wideHeld < 1e-4, "from picture to picture the held glass stays where it is and as wide as it is");

    // 3. When it is left alone.
    ask = asked();
    const Scene now = scene(0.6f, 0.3f, -0.05f, {5.f, 3.5f, 11.f});
    Scene thought = now;
    thought.eye = sum(now.eye, V3{0.12f, -0.2f, 0.05f});
    Held is, to;
    Pose p;
    float aside = 0.f, down = 0.f, deep = 0.f;
    check(stands(ask, thought, is, p), "the script's glass");
    const auto says = [&](const HoldAsk& a, const Scene& s, const Held& h) { return hold(a, s.rows, s.eye, s.tx, s.ty, s.car, h, to, aside, down, deep); };
    check(says(ask, now, is) == HoldSays::held && std::fabs(aside) > 0.005f && std::fabs(deep) > 0.01f, "near: held, and it was beside its place and too near or too far");
    Held away = is;
    away.at.x += kHoldReach + 0.3f;
    check(says(ask, now, away) == HoldSays::far_, "an object that is not where a glass of ours would be: hands off");
    away = is;
    V3 turn[3];
    axesOf({0.f, 0.f, 0.7f}, turn);
    for (int i = 0; i < 3; ++i) away.axis[i] = apply(turn, is.axis[i]);
    check(says(ask, now, away) == HoldSays::far_, "nor one that is turned another way");
    away = is, away.axis[0] = sum({}, is.axis[0], 1.3f);
    check(says(ask, now, away) == HoldSays::far_, "nor what is no object's frame at all");
    HoldAsk other = ask;
    other.lensX = 0.5f / now.tx * 1.1f;
    check(says(other, now, is) == HoldSays::lens, "a lens that is not the one the plugin measured: the camera is not believed");
    other.lensX = 0.5f / now.tx * 1.04f, other.lensY = 0.5f / now.ty * 0.97f;
    check(says(other, now, is) == HoldSays::held, "a view that widens with the speed is the same lens");
    other.lensX = other.lensY = 0.f;
    check(says(other, now, is) == HoldSays::held, "no lens measured: not compared");
    Scene bad = now;
    bad.rows[0] = sum({}, now.rows[0], -1.f);
    check(says(ask, bad, is) == HoldSays::noView, "a mirrored camera is none");
    bad = now, bad.rows[1] = sum(now.rows[1], now.rows[0], 0.2f);
    check(says(ask, bad, is) == HoldSays::noView, "nor a sheared one");
    bad = now, bad.tx = 0.01f;
    check(says(ask, bad, is) == HoldSays::noView, "nor one without a view");
    bad = now, bad.eye.y = NAN;
    check(says(ask, bad, is) == HoldSays::noView, "nor one with a number that is none");
    bad = now, bad.car.axis[2] = {};
    check(says(ask, bad, is) == HoldSays::noView, "nor a car without axes");
    check(says(ask, scene(0.6f, 3.1f, -0.05f, {5.f, 3.5f, 11.f}), is) == HoldSays::noPose, "the camera looks back: no place for a glass");
    HoldTally tally;
    tally.saw(0.003f, 0.004f, -0.02f), tally.saw(0.f, 0.f, 0.01f), ++tally.left;
    check(tally.held == 2 && tally.left == 1 && near_(static_cast<float>(tally.sum), 0.005f, 1e-6f) && near_(tally.most, 0.005f, 1e-6f) && near_(static_cast<float>(tally.deep), 0.03f, 1e-6f) && near_(tally.deepMost, 0.02f, 1e-6f) && tally.aside == 0.f, "what a run of pictures says");
}
}  // namespace held
// ---- the hook's side: a made-up image --------------------------------------------------------------------------------------------
namespace game {
using vinco::mirror::glass;
namespace mirror = vinco::mirror;
namespace phases = vinco::phases;

constexpr size_t kSize = 0xB000000;
constexpr uintptr_t kInvoke = 0x43C3890, kFind = 0xE43A60, kOutdoors = 0xCDFF20, kSetUp = 0x1336F70, kSides = 0x329B720;
constexpr uintptr_t kEntity = 0x7BA630, kCamera = 0x24931B0, kLens = 0x51D15D0, kShift = 0x540F340, kRays = 0x329D0A0, kOrigin = 0x4F2B0E0;
constexpr uintptr_t kRecord = 0x76584A0, kState = 0x68B91B0, kFade = 0x68BEC80, kDrawn = 0x8527E40, kShader = 0x7658660, kShaderNow = 0xA210D10;
uint8_t* g_base = nullptr;
bool g_known = true, g_fault = false;
std::vector<std::string> g_said;
int g_lockGiven = 0;

uint8_t* at(uintptr_t rva, size_t bytes = 16) {
    VirtualAlloc(g_base + rva, bytes, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    return g_base + rva;
}
template <class T> T& value(uintptr_t rva) { return *reinterpret_cast<T*>(at(rva, sizeof(T))); }
uint8_t* put(uintptr_t rva, std::initializer_list<int> bytes) {  // the answer: the place behind them
    uint8_t* p = at(rva, bytes.size() + 32);
    for (const int b : bytes) *p++ = static_cast<uint8_t>(b);
    return p;
}
void jump(uint8_t* from, void* to) {
    const uint8_t code[6] = {0xFF, 0x25};
    memcpy(from, code, 6), memcpy(from + 6, &to, 8);
}

struct Pretended : vinco::Detours {
    struct Spot { void* replacement; bool on = false, wish = false; };
    std::map<void*, Spot> spots;
    std::map<void*, void*> originals;  // what stands behind the detour; none: the target itself
    std::set<void*> refuse, stuck;
    std::vector<std::string> names;
    int commits = 0;
    bool prepare(const vinco::Place& p) override {
        if (refuse.count(p.target) || spots.count(p.target)) return false;
        spots[p.target].replacement = p.replacement;
        *p.original = originals.count(p.target) ? originals[p.target] : p.target;
        names.push_back(p.name);
        return true;
    }
    void wish(void* target, bool on) override { spots.at(target).wish = on; }
    int commit() override {
        ++commits;
        int failed = 0;
        for (auto& [target, s] : spots) {
            if (s.on != s.wish && stuck.count(target)) s.wish = s.on, ++failed;
            s.on = s.wish;
        }
        return failed;
    }
    void forget(void*) override {}
    bool isOn(void* target) override { const auto s = spots.find(target); return s != spots.end() && s->second.on; }
    std::string list() override { return {}; }
} g_detours;
template <class F> F now(uintptr_t rva, F original) {  // what a call of this function runs now
    void* const target = g_base + rva;
    return g_detours.isOn(target) ? reinterpret_cast<F>(g_detours.spots[target].replacement) : original;
}

// ---- the game's functions
alignas(16) uint8_t g_object[0x100], g_car[0x100], g_phase[0x900], g_out[0x700], g_viewOfPhase[0x800];
bool g_ownMirror = false;  // the game has found one itself
std::string g_order;
float g_fov, g_aspect, g_nearAsked, g_farAsked, g_lensAsked[4];
void find() {
    auto& r = value<Record>(kRecord);
    r = {}, r.name = g_ownMirror ? 5 : ~0ull;
}
uint8_t outdoors() { return 0; }
void setUp(uint8_t* phase) {
    now(kFind, &find)();  // the game's set-up calls the search itself (read in the game file, 2026-12-31): what a detour does before it comes before the search
    uint8_t* const cam = phase + 0x20;
    value<uint8_t*>(kDrawn) = cam;
    cam[0x714] = 1;
    const auto num = [&](size_t o) -> float& { return *reinterpret_cast<float*>(cam + o); };
    num(0x6D0) = 0.25f, num(0x6D4) = 800.f, num(0x6F0) = 0.8f, num(0x6F4) = 0.45f, num(0x6F8) = 0.1f, num(0x708) = 0.2f;
    float* const s = value<float[0x180 / 4]>(kShader + 0x180);  // the row in use
    for (int i = 0; i < 0x60; ++i) s[i] = 0.5f;
    value<Record>(kRecord).plane[3] = 7.f;
}
void sides(uint8_t*, uint8_t* out) { for (int i = 0; i < 0x700; ++i) out[i] = static_cast<uint8_t>(i / 0x10); }
const uint8_t* lookUp(const VincoRef* ref) {
    if (g_fault) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
    return reinterpret_cast<const uint8_t*>(ref->a);
}
void camera(uint8_t* cam, const float* a, const float* b) { g_order += a == b ? "camera " : "? ", memcpy(cam, a, 64), memset(cam + 0x40, 0x3F, 64); }
void lens(uint8_t* cam, float fov, float aspect, float near_plane, float far_plane, uint8_t) {
    g_order += "lens ", g_fov = fov, g_aspect = aspect, g_nearAsked = near_plane, g_farAsked = far_plane;
    *reinterpret_cast<float*>(cam + 0x6F0) = aspect * std::tan(fov / 114.591553f), *reinterpret_cast<float*>(cam + 0x6F4) = std::tan(fov / 114.591553f);
}
void shift(uint8_t* cam, float x, float y) {
    g_order += "shift ";
    for (const size_t o : {0x6F8, 0x6FC, 0x708, 0x70C}) *reinterpret_cast<float*>(cam + o) = x + y;
}
void origin(float* out) { g_order += "origin ", out[0] = 1000.f, out[1] = 2000.f, out[2] = 10.f; }
void rays(const uint8_t* cam, const float* l, float* a, float* b, float* c) {
    g_order += cam == g_phase + 0x20 + 0xC0 ? "rays" : "?", memcpy(g_lensAsked, l, 16);
    for (int i = 0; i < 4; ++i) a[i] = 1.f, b[i] = 2.f, c[i] = 3.f;
}

void build() {
    g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_NOACCESS));
    put(kInvoke, {0x8B, 0x51, 0x18, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B, 0x49, 0x10, 0x48, 0xFF, 0xE0});
    put(kFind, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0xF7, 0, 0, 0, 0x90, 0x48, 0x83, 0xC4, 0x28, 0xE9, 0x0D, 0, 0, 0});
    put(kOutdoors, {0x8A, 0x05, 0xAA, 0x12, 0x85, 0x06, 0x24, 0x40, 0xC0, 0xE8, 0x06, 0xC3});
    put(0xE43A8E, {0xC7, 0x05, 0x18, 0x57, 0xA7, 0x05, 3, 0, 0, 0});
    put(0xE43B50, {0xC7, 0x05, 0x26, 0xB1, 0xA7, 0x05, 0, 0, 0x80, 0x3F});
    put(0xE43BE3, {0x48, 0x89, 0x0D, 0xB6, 0x48, 0x81, 0x06});
    put(kSetUp, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xC8, 0x03, 0, 0});
    put(0x1336FDC, {0x48, 0xC7, 0x05, 0x59, 0x0E, 0x1F, 0x07, 0, 0, 0, 0});
    put(0x1337B00, {0x48, 0x89, 0x3D, 0x39, 0x03, 0x1F, 0x07});
    put(0x1337A00, {0xC5, 0xFA, 0x10, 0x86, 0xF0, 0x06, 0, 0, 0xC5, 0xFA, 0x10, 0x8E, 0xF4, 0x06, 0, 0});
    put(kSides, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xB8, 0x01, 0, 0});
    put(0x329BFE8, {0xC5, 0xF8, 0x29, 0x86, 0x20, 0x06, 0, 0, 0x48, 0x81, 0xC4, 0xB8, 0x01, 0, 0});
    put(0x25E7410, {0xC5, 0xF8, 0x28, 0x01, 0x8B, 0x05, 0xF6, 0x98, 0xC2, 0x07, 0x48, 0x8D, 0x15, 0x3F, 0x12, 0x07, 0x05});
    put(0x25E7421, {0x48, 0x8D, 0x04, 0x40, 0x48, 0xC1, 0xE0, 0x07, 0xC5, 0xF8, 0x29, 0x04});
    // what holding the glass by the picture's camera relies on
    put(0x13370A1, {0xE8, 0x9A, 0xE7, 0x31, 0xFF}), put(0x655848, {0xE8, 0x63, 0xBA, 0xB7, 0x04});
    put(0x51D12B8, {0x48, 0x8B, 0x89, 0x68, 0x07, 0, 0, 0x48, 0x85, 0xC9, 0x74, 0x1F, 0xE8, 0xD7, 0xAC, 0xC6, 0xFF});
    put(0x4E3BFA0, {0x48, 0x8D, 0x41, 0x10, 0xC3}), put(0x51D12CD, {0x41, 0xB8, 0x30, 0x07, 0, 0});
    put(0x4FA33B2, {0xC5, 0x78, 0x29, 0x91, 0xC0, 0, 0, 0, 0xC5, 0xF8, 0x29, 0xA9, 0xD0, 0, 0, 0, 0xC5, 0xF8, 0x29, 0x99, 0xE0, 0, 0, 0});
    put(0x4FA33D0, {0xC5, 0xF8, 0x29, 0x89, 0xF0, 0, 0, 0});
    put(0x65585E, {0xC5, 0xF8, 0x28, 0x80, 0xF0, 0, 0, 0}), put(0x65586E, {0xC5, 0xF0, 0x57, 0x88, 0xE0, 0, 0, 0});
    put(0x51D1650, {0xC5, 0xFA, 0x11, 0x86, 0xF4, 0x06, 0, 0}), put(0x51D1665, {0xC5, 0xFA, 0x11, 0x86, 0xF0, 0x06, 0, 0});
    // These six are called: the game's first bytes run, then the stack is put back and a function of ours goes on.
    uint8_t* p = put(kEntity, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x96, 0xCC, 0xC7, 0xFF, 0x48, 0x85, 0xC0});
    const uint8_t back[] = {0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3};
    memcpy(p, back, sizeof(back));
    // How to unwind it (push rsi, sub rsp 0x20), as the game's own table has it: a fault inside has to find its way out.
    put(0x1000, {0x01, 5, 2, 0, 5, 0x32, 1, 0x60});
    static RUNTIME_FUNCTION unwinding = {static_cast<DWORD>(kEntity), static_cast<DWORD>(kEntity + 0x13), {0x1000}};
    RtlAddFunctionTable(&unwinding, 1, reinterpret_cast<DWORD64>(g_base));
    jump(at(0x4372D0, 32), reinterpret_cast<void*>(&lookUp));
    p = put(kCamera, {0x48, 0x83, 0xEC, 0x58, 0xC5, 0x78, 0x29, 0x54, 0x24, 0x40, 0xC5, 0x78, 0x29, 0x4C, 0x24, 0x30, 0x48, 0x83, 0xC4, 0x58});
    jump(p, reinterpret_cast<void*>(&camera));
    p = put(kLens, {0x56, 0x48, 0x83, 0xEC, 0x30, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x20, 0xC5, 0xFA, 0x10, 0x44, 0x24, 0x60, 0x48, 0x83, 0xC4, 0x30, 0x5E});
    jump(p, reinterpret_cast<void*>(&lens));
    p = put(kShift, {0x80, 0xB9, 0x14, 0x07, 0, 0, 0x01, 0x75, 0x17, 0xC4, 0xE3, 0x71, 0x21, 0xC2, 0x10});
    jump(p, reinterpret_cast<void*>(&shift));
    p = put(kRays, {0xC5, 0xFB, 0x10, 0x0A, 0xC5, 0xFB, 0x10, 0x52, 0x08, 0xC5, 0xF8, 0x28, 0x01, 0x48, 0x8B, 0x44, 0x24, 0x28});
    jump(p, reinterpret_cast<void*>(&rays));
    p = put(kOrigin, {0xC5, 0xF9, 0x6F, 0x05, 0x88, 0x1E, 0x10, 0x05, 0xC5, 0xF9, 0x69, 0xC8, 0xC5, 0xF1, 0x72, 0xE1, 0x10});
    at(kOrigin + 8 + 0x5101E88);
    jump(p, reinterpret_cast<void*>(&origin));
    value<uint32_t>(kShaderNow) = 1;
    value<int>(kState) = 0, value<float>(kFade) = 0.f, value<uint64_t>(kDrawn) = 0, at(kShader, 0x300), at(kRecord, sizeof(Record));
    g_detours.originals = {{g_base + kFind, reinterpret_cast<void*>(&find)}, {g_base + kOutdoors, reinterpret_cast<void*>(&outdoors)},
                           {g_base + kSetUp, reinterpret_cast<void*>(&setUp)}, {g_base + kSides, reinterpret_cast<void*>(&sides)}};
}
void stand(uint8_t* object, const V3& x, const V3& y, const V3& z, float px, float py, float pz, int16_t tileX, int16_t tileY) {
    const float m[3][4] = {{x.x, x.y, x.z, 0.f}, {y.x, y.y, y.z, 0.f}, {z.x, z.y, z.z, 0.f}}, place[3] = {px, py, pz};
    const int16_t tile[2] = {tileX, tileY};
    memcpy(object + 0x40, m, sizeof(m)), memcpy(object + 0x70, place, sizeof(place)), memcpy(object + 0x7C, tile, sizeof(tile));
}
struct Seen { bool ours; uint8_t outdoors; };
Seen frame() {
    now(kSetUp, &setUp)(g_phase);
    const uint8_t open = now(kOutdoors, &outdoors)();
    now(kSides, &sides)(g_phase, g_out);
    return {value<Record>(kRecord).name == 0x56494E43304D4952ull, open};
}
bool said(const char* part) {
    for (const std::string& s : g_said)
        if (s.find(part) != std::string::npos) return true;
    return false;
}

const float kCorners[4][3] = {{0.4f, 0.f, -0.2f}, {-0.4f, 0.f, -0.2f}, {-0.4f, 0.f, 0.2f}, {0.4f, 0.f, 0.2f}};
const float kEye[11] = {0.f, -2.5f, 0.9f, 0.f, -1.f, 0.f, 0.f, 0.f, 1.f, 1.2f, 0.6f};

// ---- phases
int g_painted = 0;
struct PhaseRecord { uint64_t a; void* call; void* with; uint32_t arg, id; };
void* painted(void*) { return ++g_painted, &g_painted; }
bool paint(uint32_t id) {  // was it drawn?
    PhaseRecord r{0, reinterpret_cast<void*>(&painted), nullptr, 1, id};
    const int before = g_painted;
    using Call = void* (*)(void*);
    now(kInvoke, reinterpret_cast<Call>(g_base + kInvoke))(&r);
    return g_painted == before + 1;
}
void phase() {
    static uint8_t open = 0;
    check(phases::hide(-1, 1) == 0 && phases::hide(64, 1) == 0, "phases from 0 to 63");
    check(phases::hide(30, 0) == 1 && g_detours.commits == 0, "nothing hidden yet: nothing to do");
    check(phases::possible() && g_detours.commits == 0, "a phase can be hidden: asked, nothing touched");
    check(phases::hide(30, 1) == 1 && g_detours.commits == 1 && !paint(30) && paint(2) && paint(31) && paint(64) && paint(0xFFFFFFFF), "one phase is left out, the others are drawn");
    check(phases::hide(2, 1) == 1 && !paint(2) && !paint(30), "two of them");
    phases::show(30, 1, nullptr);
    check(paint(30) && !paint(2), "shown while its flag is set");
    phases::show(30, 1, &open);
    check(!paint(30), "with a byte to watch: hidden while it is 0");
    open = 1;
    check(paint(30), "and drawn as soon as it is not");
    phases::show(30, 0, &open);
    check(!paint(30), "the flag taken away");
    phases::show(-1, 1, nullptr), phases::show(64, 1, nullptr);
    for (int i = 0; i < 20; ++i) phases::hide(30, i % 2);
    check(phases::hide(30, 0) == 1 && paint(30) && phases::hide(30, 1) == 1 && !paint(30), "on and off again");
    phases::show(2, 1, nullptr);
    phases::resetAfterPlugin();
    check(paint(30) && paint(2) && phases::hide(2, 1) == 1 && !paint(2), "after a reload everything is drawn and no flag is left");
    phases::resetAfterPlugin();
    check(g_detours.commits == 1 && g_detours.names == std::vector<std::string>{"render phase call"}, "the game was stopped once for all of it");
}

// ---- mirror
void reflection() {
    const float a = 0.7f;
    stand(g_object, {std::cos(a), std::sin(a), 0.f}, {-std::sin(a), std::cos(a), 0.f}, {0.f, 0.f, 1.f}, 3.f, 31.f, 12.f, -40, 25);
    stand(g_car, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, 5.f, 6.f, 11.f, 30, -20);
    const VincoRef object{reinterpret_cast<uint64_t>(g_object), 0}, car{reinterpret_cast<uint64_t>(g_car), 0}, none{0, 0};
    const int commits = g_detours.commits;
    uint32_t n[4] = {9, 9, 9, 9};
    mirror::off();
    check(glass(&object, nullptr, n) == -1 && mirror::view(&car, nullptr, nullptr) == 0 && g_detours.commits == commits, "no corners, no camera: nothing is placed");
    check(!frame().ours, "the game without us");
    check(glass(&none, kCorners[0], n) == 0 && glass(nullptr, kCorners[0], nullptr) == 0 && n[0] == 0 && n[3] == 0, "no object: none");
    check(g_detours.commits == commits + 1 && g_detours.names.size() >= 4 && g_detours.names[g_detours.names.size() - 4] == "mirror search" && g_detours.names.back() == "mirror sides", "all four are placed with one stop");
    check(!frame().ours && frame().outdoors == 0, "in place, but not asked for: the game as it is");

    check(glass(&object, kCorners[0], n) == 1, "waiting for the next frame");
    Seen f = frame();
    check(f.ours && f.outdoors == 1 && value<int>(kState) == 3 && value<float>(kFade) == 1.f, "our mirror is in the record, and it sees the outdoors");
    const Record& r = value<Record>(kRecord);
    const float wantX = 3.f - 40 * 32.f + 0.4f * std::cos(a), wantY = 31.f + 25 * 32.f + 0.4f * std::sin(a);
    check(near_(r.corner[0][0], wantX, 1e-3f) && near_(r.corner[0][1], wantY, 1e-3f) && near_(r.corner[0][2], 11.8f, 1e-4f), "its corner is where the object is, in tiles of 32 m");
    check(r.visible == 1 && r.flags == 0x300 && r.scale == 1.f && r.plane[3] == 7.f, "the rest of the record; the plane as the game keeps it for a reflection");
    check(g_order.empty() && g_out[0x40] == 4, "a reflection leaves the camera and its sides alone");
    check(glass(&object, kCorners[0], n) == 2, "in use");
    glass(&object, kCorners[0], n);
    check(n[0] == 1 && n[1] == 1 && n[2] == 0 && n[3] == 0, "frames, seen drawn, the game's own, faults");
    g_ownMirror = true, f = frame();
    check(!f.ours && f.outdoors == 0 && glass(&object, kCorners[0], n) == 1, "a mirror of the game's own always wins");
    glass(&object, kCorners[0], n);
    check(n[2] == 1, "and is counted");
    g_ownMirror = false;
    check(frame().ours, "ours is back");
    Sleep(300);
    check(!frame().ours && frame().outdoors == 0, "a quarter of a second without a call ends it");
    glass(&object, kCorners[0], n);
    check(frame().ours, "asked for again");
    mirror::off();
    check(now(kOutdoors, &outdoors)() == 0 && !frame().ours, "off works at once");

    // a camera of its own
    uint32_t views = 9;
    glass(&object, kCorners[0], n);
    check(mirror::view(&car, kEye, &views) == 1 && views == 0, "a camera of its own is waiting");
    f = frame();
    check(f.ours && mirror::view(&car, kEye, &views) == 2, "and in use");
    check(r.scale == 0.75f, "with the game's usual number of picture points");
    mirror::view(&car, kEye, &views);
    check(views == 1 && g_order == "camera lens shift origin rays", "the game's own functions in its own order");
    check(near_(g_fov, 2.f * 57.29578f * std::atan(0.6f), 1e-3f) && near_(g_aspect, 2.f, 1e-5f) && g_nearAsked == 0.25f && g_farAsked == 800.f, "its lens: degrees, sides, near and far as before");
    const float* const s = &value<float>(kShader + 0x180);
    check(near_(s[0], 5.f + 960.f - 1000.f, 1e-2f) && near_(s[1], 3.5f - 640.f - 2000.f, 1e-2f) && near_(s[2], 11.9f - 10.f, 1e-3f), "the shaders hear where it is");
    check(s[0x10] == 1.f && s[0x14] == 2.f && s[0x18] == 3.f, "and the corners of its picture");
    // the picture fills PART of its target: 0.5 * -2 * 0.8 across and 0.5 * 2 * 0.45 up
    check(near_(s[0x1C], -0.8f / (-2.f * 1.2f), 1e-5f) && near_(s[0x1D], 0.45f / (2.f * 0.6f), 1e-5f) && s[0x1E] == 0.5f && s[0x1F] == 0.5f, "and a direction's place in it");
    check(near_(s[0x2D], -636.5f, 1e-2f) && s[0x2F] == 1.f && s[0x57] == 1e5f && s[0x5B] == 1e5f && s[0x5F] == 1e5f && r.plane[3] == 1e5f, "nothing is cut away at the glass");
    check(near_(s[0x42], -0.25f * 800.f / 799.75f, 1e-5f) && near_(s[0x43], -800.f / 799.75f, 1e-6f) && near_(g_lensAsked[2], 1.2f, 1e-5f) && near_(g_lensAsked[3], 0.6f, 1e-5f), "its depth and its lens");
    check(s[0x60] == 0.f && value<float>(kShader) == 0.f, "nothing outside its row of the table");
    check(g_out[0x40] == 0 && g_out[0x7F] == 3 && g_out[0x190] == 0x09 && g_out[0x350] == 0x29 && *reinterpret_cast<float*>(g_out + 0x62C) == 1e5f, "the scan looks through the sides of the camera, not of the glass");
    float bad[11];
    for (const int i : {0, 4, 8, 9}) {
        memcpy(bad, kEye, sizeof(bad)), bad[i] = i == 4 ? INFINITY : NAN;
        check(mirror::view(&car, bad, nullptr) == -1, "a number that is none");
    }
    memcpy(bad, kEye, sizeof(bad)), bad[9] = 7.f;
    check(mirror::view(&car, bad, nullptr) == -1 && mirror::view(&none, kEye, nullptr) == -1 && mirror::view(nullptr, kEye, nullptr) == -1, "too wide, or on nothing");
    glass(&object, kCorners[0], n), g_order.clear();
    check(frame().ours && g_order.empty(), "then it is a reflection again");
    mirror::view(&car, kEye, nullptr), glass(&object, kCorners[0], n), value<uint32_t>(kShaderNow) = 2;
    check(frame().ours && g_order.empty() && mirror::view(&car, kEye, nullptr) == 1, "a row the table does not have: hands off");
    value<uint32_t>(kShaderNow) = 1;

    mirror::resetAfterPlugin();
    check(!frame().ours && glass(&object, kCorners[0], n) == 1 && n[0] == 0 && n[1] == 0 && n[2] == 0 && frame().ours, "after a reload: off, counted from 0, usable");
    for (int i = 0; i < 10; ++i) glass(&object, kCorners[0], n), frame(), mirror::off();
    check(g_detours.commits == commits + 1, "the game was stopped once for all of it");

    // The camera's car faults at every tick, the glass is found: the camera ends after three, the mirror goes on.
    const int given = g_lockGiven;
    const auto tick = [&](bool carFaults) {  // as the menu asks: first the camera, then the glass
        g_fault = carFaults;
        const int own = mirror::view(&car, kEye, nullptr);
        g_fault = false;
        return glass(&object, kCorners[0], n) >= 1 ? own : -9;
    };
    check(tick(true) == -1 && tick(true) == -1 && tick(false) >= 1 && tick(true) == -1 && tick(true) == -1 && tick(false) >= 1 && g_lockGiven == given + 4, "two faults of the car, then a good one");
    for (int i = 0; i < 100; ++i) tick(true);
    check(g_lockGiven == given + 7 && tick(false) == -1 && said("no camera of its own in this run"), "three in a row: the car is not looked for any more");
    check(frame().ours && glass(&object, kCorners[0], n) == 2 && n[3] == 0, "the mirror goes on");
    mirror::resetAfterPlugin();
    check(tick(false) == -1, "no camera after a reload either");
    g_lockGiven = 0;

    // an object that faults: three in a row, then hands off for the whole run
    g_fault = true;
    check(glass(&object, kCorners[0], n) == 0 && glass(&object, kCorners[0], n) == 0 && g_lockGiven == 2, "a fault: no object, the game's lock is given back");
    g_fault = false;
    check(glass(&object, kCorners[0], n) == 1 && frame().ours, "a good one between them");
    g_fault = true;
    for (int i = 0; i < 3; ++i) glass(&object, kCorners[0], n);
    g_fault = false;
    check(glass(&object, kCorners[0], n) == -1 && n[3] == 3 && !frame().ours && said("there is none in this run"), "three in a row: not in this run any more");
    mirror::resetAfterPlugin();
    check(glass(&object, kCorners[0], n) == -1, "nor after a reload");
}

// ---- cases that need a fresh start: each in a process of its own
int other(const std::string& what, const char* path) {
    const VincoRef object{reinterpret_cast<uint64_t>(g_object), 0};
    stand(g_object, {1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, 0.f, 0.f, 0.f, 0, 0);
    if (what == "file") {
        const HMODULE m = LoadLibraryExA(path, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
        if (!m) { printf("cannot open %s (%lu)\n", path, GetLastError()); return 2; }
        g_base = reinterpret_cast<uint8_t*>(reinterpret_cast<uintptr_t>(m) & ~uintptr_t{0xFFFF});
        check(phases::hide(30, 1) == 1 && said("in place at game+0x43C3890"), "the render phases in the game file");
        check(glass(nullptr, kCorners[0], nullptr) == 0 && said("in place, with a camera of its own") && g_detours.names.size() == 5, "all 19 places of the mirror in the game file");
        const VincoMirrorHold nothing{};  // a wish that is none: the bytes are compared, and nothing of the game file is run
        check(mirror::hold(&object, &object, &nothing, nullptr) == 0 && said("holding the glass by the picture's camera: possible") && g_detours.names.size() == 5, "the 13 places that holding the glass relies on, in the game file");
        for (const std::string& s : g_said) printf("  %s\n", s.c_str());
        return g_failed ? 1 : 0;
    }
    build();
    const auto refused = [&] { return glass(&object, kCorners[0], nullptr) == -1 && glass(&object, kCorners[0], nullptr) == -1 && mirror::view(&object, kEye, nullptr) == -1 && !frame().ours; };
    if (what == "build") {
        g_known = false;
        check(!phases::possible(), "another build of the game: a phase cannot be hidden, and that is known without trying");
        check(refused() && phases::hide(30, 1) == 0 && phases::hide(30, 1) == 0 && paint(30) && g_detours.names.empty() && g_detours.commits == 0, "another build of the game: nothing is touched");
    } else if (what == "bytes") {
        g_base[0xE43BE3] = 0x4C, g_base[kInvoke + 13] = 0xE1;
        check(!phases::possible(), "other bytes: known without trying");
        check(refused() && said("other bytes at game+0xE43BE3") && phases::hide(30, 1) == 0 && g_detours.names.empty(), "other bytes: nothing is touched");
    } else if (what == "unreadable") {
        DWORD before;
        VirtualProtect(g_base + kInvoke, 16, PAGE_NOACCESS, &before), VirtualProtect(g_base + kFind, 16, PAGE_NOACCESS, &before);
        check(refused() && phases::hide(30, 1) == 0 && g_detours.names.empty(), "memory that cannot be read: nothing is touched, no fault");
    } else if (what == "view") {
        g_base[0x25E7421] = 0x4C;
        uint32_t n[4];
        check(glass(&object, kCorners[0], n) == 1 && frame().ours && mirror::view(&object, kEye, nullptr) == -1 && g_detours.names.size() == 2 && said("without a camera of its own"), "the mirror works without a camera of its own");
    } else if (what == "stuck") {
        g_detours.stuck = {g_base + kOutdoors, g_base + kInvoke};
        check(refused() && g_detours.commits == 1 && phases::hide(30, 1) == 0 && !phases::possible() && phases::hide(30, 1) == 0 && g_detours.commits == 2 && paint(30), "the switching fails: refused, and not tried at every tick");
    } else if (what == "stuckview") {
        g_detours.stuck = {g_base + kSides};
        check(glass(&object, kCorners[0], nullptr) == 1 && mirror::view(&object, kEye, nullptr) == -1 && frame().ours && g_order.empty(), "one of the camera's places fails: a reflection only");
    } else if (what == "refuse") {
        g_detours.refuse = {g_base + kOutdoors, g_base + kInvoke};
        check(refused() && phases::hide(30, 1) == 0 && g_detours.commits == 0 && !g_detours.isOn(g_base + kFind), "a refused place: nothing is switched");
    } else if (what == "hold" || what == "holdbytes" || what == "holdstuck") {
        using namespace held;
        const VincoRef car{reinterpret_cast<uint64_t>(g_car), 0};
        static constexpr int16_t kTileX = 30, kTileY = -20;  // everything below is counted from this tile of the map
        HoldAsk ask = asked();
        const Scene here = scene(0.6f, 0.3f, -0.05f, {5.f, 3.5f, 11.f});
        Scene thought = here;
        thought.eye = sum(here.eye, V3{0.12f, -0.2f, 0.05f});
        ask.lensX = 0.5f / here.tx, ask.lensY = 0.5f / here.ty;
        VincoMirrorHold how{};
        for (int i = 0; i < 3; ++i) how.lo[i] = ask.box.lo[i], how.hi[i] = ask.box.hi[i];
        how.out = ask.box.out, how.along = ask.box.along, how.up = ask.box.up, how.lean = ask.box.lean, how.cx = ask.cx, how.cy = ask.cy, how.width = ask.width, how.top[2] = 1.f, how.lensX = ask.lensX, how.lensY = ask.lensY;
        Held is, want;
        Pose p, q;
        check(stands(ask, thought, is, q) && stands(ask, here, want, p), "a place for the glass");
        const auto standAt = [](uint8_t* object, const Held& h, int16_t tileX, int16_t tileY) {
            stand(object, h.axis[0], h.axis[1], h.axis[2], h.at.x - 32.f * static_cast<float>(tileX - kTileX), h.at.y - 32.f * static_cast<float>(tileY - kTileY), h.at.z, tileX, tileY);
        };
        const auto looks = [](const Scene& s) {  // the camera of the picture, where the game keeps it
            uint8_t* const cam = g_viewOfPhase + 0x10;
            const float m[4][4] = {{s.rows[0].x, s.rows[0].y, s.rows[0].z, 0.f}, {s.rows[1].x, s.rows[1].y, s.rows[1].z, 0.f}, {s.rows[2].x, s.rows[2].y, s.rows[2].z, 0.f}, {s.eye.x + 32.f * kTileX, s.eye.y + 32.f * kTileY, s.eye.z, 1.f}};
            memcpy(cam + 0xC0, m, sizeof(m)), memcpy(cam + 0x6F0, &s.tx, 4), memcpy(cam + 0x6F4, &s.ty, 4);
            *reinterpret_cast<uint8_t**>(g_phase + 0x768) = g_viewOfPhase;
        };
        const auto read = [] {
            Held h;
            float m[3][4], at[3];
            memcpy(m, g_object + 0x40, sizeof(m)), memcpy(at, g_object + 0x70, sizeof(at));
            for (int i = 0; i < 3; ++i) h.axis[i] = {m[i][0], m[i][1], m[i][2]};
            h.at = {at[0], at[1], at[2]};
            return h;
        };
        uint8_t before[0x100];
        const auto set = [&](const Held& glassAt) {
            Held c;
            std::copy(here.car.axis, here.car.axis + 3, c.axis), c.at = here.car.at;
            memset(g_object, 0x5A, sizeof(g_object)), standAt(g_object, glassAt, kTileX, kTileY), standAt(g_car, c, kTileX, kTileY), looks(here);
            memcpy(before, g_object, sizeof(before));
        };
        const auto untouched = [&] { return memcmp(before, g_object, sizeof(before)) == 0; };
        VincoMirrorHeld out{};
        uint32_t n[4] = {};
        set(is);
        if (what == "holdbytes") {
            g_base[0x51D12B8 + 3] = 0x70;
            check(mirror::hold(&object, &car, &how, &out) == -1 && mirror::hold(&object, &car, &how, &out) == -1 && said("other bytes at game+0x51D12B8") && said("not with this game file"), "other bytes where the camera is read: refused, and said once");
            frame();
            check(untouched() && glass(&object, kCorners[0], n) == 1 && frame().ours && untouched() && g_detours.commits == 1, "nothing is written, and the mirror itself works");
            return g_failed ? 1 : 0;
        }
        if (what == "holdstuck") {
            g_detours.stuck = {g_base + kSetUp};
            check(mirror::hold(&object, &car, &how, &out) == -1 && g_detours.commits == 1, "the set-up cannot be listened to: refused");
            frame();
            check(untouched() && mirror::hold(&object, &car, &how, &out) == -1 && g_detours.commits == 1, "nothing is written, and it is not tried at every tick");
            return g_failed ? 1 : 0;
        }
        check(mirror::hold(&object, &car, nullptr, &out) == 0 && mirror::hold(nullptr, &car, &how, &out) == 0 && g_detours.commits == 0 && g_said.empty(), "not asked for: nothing is placed, nothing compared");
        frame();
        check(untouched(), "and nothing is written");
        check(mirror::hold(&object, &car, &how, &out) == 1 && g_detours.commits == 1 && said("holding the glass by the picture's camera: possible") && out.held == 0 && out.left == 0, "asked for: one stop of the game for everything, then it waits for a picture");
        frame();
        check(alike(read(), want, 2e-4f), "in the picture the glass stands where the camera of this picture has to see it");
        check(memcmp(before, g_object, 0x40) == 0 && memcmp(before + 0x7C, g_object + 0x7C, sizeof(before) - 0x7C) == 0 && g_object[0x4C] == 0 && g_object[0x5C] == 0 && g_object[0x6C] == 0, "its tile, the fourth number of each row and everything else of the object are as they were");
        check(mirror::hold(&object, &car, &how, &out) == 2 && out.held == 1 && out.left == 0 && out.faults == 0 && out.most > 0.005f && near_(out.mean, out.most, 1e-6f) && std::fabs(out.aside) > 0.003f && out.deepMost > 0.01f, "held, and how far the script was beside its place is told");
        check(near_(out.lensX, ask.lensX, 1e-5f) && near_(out.lensY, ask.lensY, 1e-5f) && out.ms >= 0.f && out.msMost < 5.f, "the picture's own lens, and what it took");
        // The game's own mirror picture is made from the place the glass is held at: the search runs inside the set-up, after the detour's own step.
        set(is);
        mirror::hold(&object, &car, &how, &out), glass(&object, kCorners[0], n), frame();
        mirror::hold(&object, &car, &how, &out), glass(&object, kCorners[0], n);
        set(is);
        const bool ours = frame().ours;
        const Record& r = value<Record>(kRecord);
        const V3 corner = sum(want.at, apply(want.axis, V3{kCorners[0][0], kCorners[0][1], kCorners[0][2]}));
        check(ours && near_(r.corner[0][0], corner.x + 32.f * kTileX, 2e-3f) && near_(r.corner[0][1], corner.y + 32.f * kTileY, 2e-3f) && near_(r.corner[0][2], corner.z, 1e-3f), "the game's mirror picture is made for the place the glass is held at");
        mirror::off();
        check(g_detours.commits == 1, "still one stop of the game");
        // only measured: nothing is written, the count is the same
        set(is);
        how.measure = 1;
        VincoMirrorHeld was{}, then{};
        mirror::hold(&object, &car, &how, &was), frame();
        check(untouched() && mirror::hold(&object, &car, &how, &then) == 2 && then.held == was.held + 1 && then.left == was.left && near_(then.aside, out.aside, 1e-5f), "asked only to measure: nothing is written, and how far the script had it beside its place is counted");
        how.measure = 0;
        // the car in another tile of the map than the glass
        set(is);
        Held c;
        std::copy(here.car.axis, here.car.axis + 3, c.axis), c.at = here.car.at;
        standAt(g_car, c, kTileX + 1, kTileY - 2);
        mirror::hold(&object, &car, &how, &out), frame();
        check(alike(read(), want, 2e-4f), "the car in another tile of the map: the same place");
        // left alone
        const auto left = [&](int why, const char* text) {
            VincoMirrorHeld a{}, b{};
            mirror::hold(&object, &car, &how, &a), frame(), mirror::hold(&object, &car, &how, &b);
            check(untouched() && b.left == a.left + 1 && b.held == a.held && b.why[why] == a.why[why] + 1, text);
        };
        Held away = is;
        away.at.x += kHoldReach + 0.5f;
        set(away), left(3, "an object far from where a glass of ours would be is left alone");
        set(is), how.lensX *= 1.1f, left(1, "another lens than the plugin measured: left alone");
        how.lensX = ask.lensX;
        set(is), *reinterpret_cast<uint8_t**>(g_phase + 0x768) = nullptr, left(0, "the phase has no view: left alone");
        set(is), looks(scene(0.6f, 3.1f, -0.05f, {5.f, 3.5f, 11.f})), left(2, "the camera looks back: left alone");
        set(is);
        VincoMirrorHold odd = how;
        odd.width = NAN;
        check(mirror::hold(&object, &car, &odd, nullptr) == 0, "a number that is none: off");
        odd = how, odd.along = odd.out;
        check(mirror::hold(&object, &car, &odd, nullptr) == 0 && mirror::hold(&object, &object, &how, nullptr) == 0, "axes that are none, or the glass hung on itself: off");
        frame();
        check(untouched(), "and nothing is written");
        // a quarter of a second without a call
        mirror::hold(&object, &car, &how, &out), Sleep(300), frame();
        check(untouched(), "a quarter of a second without a call ends it");
        mirror::hold(&object, &car, &how, &out), frame();
        check(alike(read(), want, 2e-4f), "asked for again");
        set(is);
        check(mirror::hold(&object, &car, &how, &out) == 2 && mirror::hold(&object, &car, nullptr, &out) == 0 && said("not held by the picture's camera any more"), "off");
        frame();
        check(untouched(), "off works at once");
        // The object faults at every tick: after three in a row it is not tried any more.
        g_fault = true;
        for (int i = 0; i < 3; ++i) mirror::hold(&object, &car, &how, &out);
        g_fault = false;
        check(mirror::hold(&object, &car, &how, &out) == -1 && said("while finding the glass or the car") && g_lockGiven == 3, "three faults in a row while finding the glass: not in this run, the game's lock is given back");
        frame();
        check(untouched() && glass(&object, kCorners[0], n) >= 1 && frame().ours, "the mirror itself goes on");
        mirror::resetAfterPlugin();
        check(mirror::hold(&object, &car, &how, &out) == -1 && out.held == 0 && out.left == 0, "nor after a reload, and it is counted from 0");
    } else if (what == "holdfault") {
        // The picture's camera cannot be read: counted, and after three the glass is left to the script for the whole run.
        using namespace held;
        const VincoRef car{reinterpret_cast<uint64_t>(g_car), 0};
        HoldAsk ask = asked();
        VincoMirrorHold how{};
        for (int i = 0; i < 3; ++i) how.lo[i] = ask.box.lo[i], how.hi[i] = ask.box.hi[i];
        how.out = ask.box.out, how.along = ask.box.along, how.up = ask.box.up, how.lean = ask.box.lean, how.cx = ask.cx, how.cy = ask.cy, how.width = ask.width, how.top[2] = 1.f;
        *reinterpret_cast<uintptr_t*>(g_phase + 0x768) = 0x10;
        uint8_t before[0x100];
        memcpy(before, g_object, sizeof(before));
        VincoMirrorHeld out{};
        for (int i = 0; i < 5; ++i) mirror::hold(&object, &car, &how, &out), frame();
        check(mirror::hold(&object, &car, &how, &out) == -1 && out.faults == 3 && said("faults in a row while holding it") && memcmp(before, g_object, sizeof(before)) == 0, "three faults while the camera is read: counted, nothing written, not in this run");
        uint32_t n[4];
        check(glass(&object, kCorners[0], n) == 1 && frame().ours && glass(&object, kCorners[0], n) == 2 && n[3] == 0, "the mirror itself goes on, and the game's set-up ran every time");
    } else if (what == "jump") {  // the layer's own jump at the entry
        const uint8_t e9[5] = {0xE9, 1, 2, 3, 4};
        memcpy(g_base + kInvoke, e9, 5);
        check(phases::hide(30, 1) == 1 && !paint(30) && said("in front of the layer's jump"), "a jump of the layer at the phase call is no obstacle");
    } else return 2;
    return g_failed ? 1 : 0;
}
void hookSide(const char* self, const char* file) {
    build();
    phase();
    reflection();
    std::vector<std::string> cases = {"build", "bytes", "unreadable", "view", "stuck", "stuckview", "refuse", "jump", "hold", "holdbytes", "holdstuck", "holdfault"};
    std::string path = file ? file : "";
    if (path.empty()) {
        char b[MAX_PATH] = {};
        size_t n = 0;
        if (!getenv_s(&n, b, "VINCO_GAME_EXE") && n) path = b;
    }
    if (path.empty()) printf("LEFT OUT: the addresses in the game file (no argument, no VINCO_GAME_EXE)\n");
    else cases.push_back("file");
    for (const std::string& c : cases) {
        fflush(stdout);
        const std::string quoted = '"' + path + '"';
        check(_spawnl(_P_WAIT, self, "mirrortest", "--case", c.c_str(), quoted.c_str(), nullptr) == 0, ("the case " + c).c_str());
    }
}
}  // namespace game

namespace vinco {
void say(const char* format, ...) {
    char b[300];
    va_list a;
    va_start(a, format);
    vsnprintf(b, sizeof b, format, a);
    va_end(a);
    game::g_said.push_back(b);
}
uint8_t* gameBase() { return game::g_base; }
bool knownBuild() { return game::g_known; }
bool readMemory(const void* from, void* to, size_t bytes) {
    MEMORY_BASIC_INFORMATION m;
    if (!VirtualQuery(from, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    memcpy(to, from, bytes);
    return true;
}
uint32_t lockDepth() { return 5; }
void giveLockBack(uint32_t before, const char*) { game::g_lockGiven += before == 5; }
Detours& detours() { return game::g_detours; }
}  // namespace vinco

// Three numbers to length 1.
void lengths() {
    float a[3] = {3.f, 0.f, -4.f}, small[3] = {0.f, 0.01f, 0.f}, more[3] = {0.f, 0.011f, 0.f}, odd[3] = {NAN, 1.f, 0.f}, huge[3] = {INFINITY, 1.f, 0.f};
    check(unit(a) && near_(a[0], 0.6f, 1e-6f) && a[1] == 0.f && near_(a[2], -0.8f, 1e-6f), "three numbers to length 1");
    check(!unit(small) && small[1] == 0.01f && unit(more) && near_(more[1], 1.f, 1e-6f), "0.01 is too short, a little more is not");
    check(!unit(odd) && !unit(huge) && odd[1] == 1.f && huge[1] == 1.f, "no numbers: refused and left alone");
}
// When the game's own mirror picture is given up for the reflection.
void trial() {
    using T = Trial;
    const uint32_t start[4] = {500, 400, 7, 1};
    const auto after = [&](uint32_t frames, uint32_t drawn, uint32_t theirs, uint32_t faults, int state = 2, float ms = 3000.f) {
        T t;
        t.begin(start);
        const uint32_t now[4] = {500 + frames, 400 + drawn, 7 + theirs, 1 + faults};
        return t.look(state, now, ms);
    };
    check(after(180, 178, 0, 0) == T::GOES_ON && after(180, 1, 0, 0) == T::GOES_ON, "drawn: it goes on");
    check(after(0, 0, 0, 0, -1, 16.f) == T::REFUSED && after(9, 9, 0, 1, 2, 16.f) == T::FAULTED, "refused, or a fault: at once");
    check(after(0, 0, 0, 0, 1) == T::NOT_TAKEN && after(180, 0, 0, 0) == T::NOT_DRAWN, "nothing comes of it in three seconds");
    check(after(0, 0, 0, 0, 1, 2900.f) == T::GOES_ON && after(180, 0, 0, 0, 2, 2900.f) == T::GOES_ON, "but not sooner");
    check(after(0, 0, 180, 0, 1) == T::GOES_ON && after(4, 0, 170, 0, 1) == T::GOES_ON, "a mirror of the game's own is in view: no failure");
    T t;
    t.begin(start);
    uint32_t n[4] = {500, 400, 7, 1};
    for (int i = 0; i < 600; ++i) n[0] += 1, n[1] += 1, check(t.look(2, n, 16.f) == T::GOES_ON, "ten seconds");
    int more = 0;
    for (; more < 1000; ++more) { ++n[0]; if (t.look(2, n, 16.f) != T::GOES_ON) break; }
    check(more * 16.f > 3000.f && more * 16.f < 6100.f, "it stops being drawn later on: noticed within six seconds");
}
int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--case") return game::other(argv[2], argv[3]);
    std::mt19937 rnd(7);
    const auto in = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rnd); };
    int hung = 0, refused = 0, aside = 0, ahead = 0;
    for (int n = 0; n < 4000; ++n) {
        V3 cam[3];
        const float yaw = in(-3.14f, 3.14f);
        axesOf({in(-0.5f, 0.3f), in(-0.1f, 0.1f), yaw}, cam);
        View v;
        v.at = {in(-6.f, 6.f), in(-8.f, 2.f), in(0.5f, 3.f)}, v.r = cam[0], v.f = cam[1], v.u = cam[2], v.t = std::tan(in(0.35f, 0.75f));
        Glass g;
        const int shape = n % 6;
        g.out = shape % 3, g.along = (g.out + 1 + shape / 3) % 3, g.up = 3 - g.out - g.along, g.turned = (n / 6) % 2 != 0;
        const float wide = in(0.3f, 1.8f), tall = wide * in(0.25f, 1.f), thick = in(0.01f, 0.06f);
        const float size[3] = {thick, wide, tall};
        const int which[3] = {g.out, g.along, g.up};
        for (int i = 0; i < 3; ++i) g.lo[which[i]] = in(-1.f, 0.f), g.hi[which[i]] = g.lo[which[i]] + size[i];
        const float cx = in(0.2f, 0.8f), cy = in(0.08f, 0.6f), width = in(0.12f, 0.35f);
        Pose p;
        const V3 ray = unit(sum(sum(v.f, v.r, (cx - 0.5f) * v.t / v.sx), v.u, (0.5f - cy) * v.t / v.sy));
        if (!hang(v, g, cx, cy, width, p)) { ++refused; aside += dot(ray, unit(V3{0.f, -1.f, -0.035f})) <= 0.f; ahead += dot(ray, V3{0.f, 1.f, 0.f}) > 0.8f; continue; }
        ++hung;
        // the object is turned, never mirrored, and the three angles say the same as its axes
        check(near_(dot(cross(p.axis[0], p.axis[1]), p.axis[2]), 1.f, 1e-3f), "the axes are a rotation");
        V3 again[3];
        axesOf(p.turn, again);
        for (int i = 0; i < 3; ++i) check(dot(again[i], p.axis[i]) > 0.9995f, "pitch, roll and yaw give the same axes");

        // the car somewhere on the map, turned: the object's matrix as the game would hold it
        V3 car[3];
        axesOf({in(-0.3f, 0.3f), in(-0.2f, 0.2f), in(-3.f, 3.f)}, car);
        const V3 where = {in(-4000.f, 4000.f), in(-4000.f, 4000.f), in(0.f, 90.f)};
        float m[3][4] = {}, at[3];
        for (int i = 0; i < 3; ++i) { const V3 a = apply(car, p.axis[i]); m[i][0] = a.x, m[i][1] = a.y, m[i][2] = a.z; }
        const V3 origin = sum(where, apply(car, p.offset));
        at[0] = origin.x, at[1] = origin.y, at[2] = origin.z;
        Record r{};
        check(place(m, at, p.corner, r), "the record can be written");
        const V3 out = {r.plane[0], r.plane[1], r.plane[2]}, eye = sum(where, apply(car, v.at));
        check(dot(out, eye) + r.plane[3] > 0.05f, "the glass faces the camera");
        for (int c = 0; c < 4; ++c) check(near_(r.corner[c][0] * out.x + r.corner[c][1] * out.y + r.corner[c][2] * out.z + r.plane[3], 0.f, 4e-3f), "every corner lies in the plane");
        const V3 rows[3] = {{r.rows[0][0], r.rows[0][1], r.rows[0][2]}, {r.rows[1][0], r.rows[1][1], r.rows[1][2]}, {r.rows[2][0], r.rows[2][1], r.rows[2][2]}};
        check(dot(cross(rows[0], rows[1]), rows[2]) > 0.999f, "the record's rows are a rotation");
        // what it shows lies behind the car, wherever the camera looks and wherever the glass hangs (2026-12-29)
        const bool aheadish = dot(ray, V3{0.f, 1.f, 0.f}) > 0.75f;
        const V3 look = apply(car, unit(sum(p.middle, v.at, -1.f))), seen = sum(look, out, -2.f * dot(look, out)), back = apply(car, unit(sum(unit(V3{-p.middle.x, -27.f - p.middle.y, 0.f}), V3{0.f, 0.f, -0.085f})));
        check(dot(seen, back) > 0.997f, "the reflection looks at the place behind the car");  // down by 0.02 to 0.15
        // on the screen: the corners around the widget's middle, the first at the right and below, as wide as asked for
        float sx[4], sy[4], mx = 0.f, my = 0.f;
        for (int c = 0; c < 4; ++c) {
            const V3 d = sum(V3{r.corner[c][0], r.corner[c][1], r.corner[c][2]}, eye, -1.f);
            const float z = dot(d, apply(car, v.f));
            check(z > 0.05f, "a corner is behind the camera");
            sx[c] = 0.5f + v.sx * dot(d, apply(car, v.r)) / (z * v.t), sy[c] = 0.5f - v.sy * dot(d, apply(car, v.u)) / (z * v.t);
            mx += sx[c] / 4, my += sy[c] / 4;
        }
        check(sx[0] > sx[1] && sx[3] > sx[2] && sy[0] > sy[3] && sy[1] > sy[2], "bottom right, bottom left, top left, top right");
        // level on the screen, whatever the camera does: its long side through the middle, and its edges but for the perspective
        const auto lean = [&](int l0, int l1, int r0, int r1) {
            float lx = 0.f, ly = 0.f, rx = 0.f, ry = 0.f;
            const auto at_ = [&](int a, int b, float& ox, float& oy) {
                V3 d = {(r.corner[a][0] + r.corner[b][0]) / 2, (r.corner[a][1] + r.corner[b][1]) / 2, (r.corner[a][2] + r.corner[b][2]) / 2};
                d = sum(d, eye, -1.f);
                const float z = dot(d, apply(car, v.f)) * v.t;
                ox = v.sx * dot(d, apply(car, v.r)) / z, oy = v.sy * dot(d, apply(car, v.u)) / z;
            };
            at_(l0, l1, lx, ly), at_(r0, r1, rx, ry);
            return std::fabs(std::atan2((ry - ly) * v.sx / v.sy, rx - lx)) * 57.29578f;
        };
        check(lean(1, 2, 0, 3) < 0.5f, "its long side is level on the screen");
        // hung along the car, one end is nearer: the two edges then lean, and the more the further the glass is turned out of the screen
        const float turned = std::acos(std::clamp(-dot(out, apply(car, v.f)), -1.f, 1.f)) * 57.29578f, most = 3.f + 0.6f * turned;
        check(lean(1, 1, 0, 0) < most && lean(2, 2, 3, 3) < most, "and so are its edges, as far as the glass is not turned");
        const float x0 = std::min(sx[1], sx[2]), x1 = std::max(sx[0], sx[3]), y0 = std::min(sy[2], sy[3]), y1 = std::max(sy[0], sy[1]);
        check(near_(x0, p.x, 4e-3f) && near_(x1, p.x + p.w, 4e-3f) && near_(y0, p.y, 6e-3f) && near_(y1, p.y + p.h, 6e-3f), "the frame is drawn where the glass is");
        if (p.far_ > 0.36f && p.far_ < 8.9f) check(near_(p.w, width, width * (aheadish ? 0.03f : 0.2f)), "the glass is as wide as the widget");
        if (dot(ray, V3{0.f, 1.f, 0.f}) > 0.8f) check(near_((x0 + x1) / 2, cx, 0.005f) && near_((y0 + y1) / 2, cy, 0.006f), "the glass is where the widget is");
    }
    check(belongsUp(0.8811f, 0.117f) && belongsUp(0.46f, 0.117f) && !belongsUp(0.06f, 0.117f) && !belongsUp(0.40f, 0.117f), "a place in the lower half goes to the top, one above stays");
    check(hung > 1500 && refused > 1500 && aside < 200 && ahead == 0, "only refused when you look back or the glass is too close");
    reversing();
    onItsOwn();
    interior();
    drive::all();
    held::all();
    lengths();
    trial();
    game::hookSide(argv[0], argc > 1 ? argv[1] : nullptr);
    printf("mirrortest: %d cameras with a glass, %d without (%d of them looking ahead, %d aside), %d failed\n", hung, refused, ahead, aside, g_failed);
    return g_failed ? 1 : 0;
}
