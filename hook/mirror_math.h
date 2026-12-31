// The numbers of a mirror, apart from the game (2026-12-22): shared by hook/mirror.cpp, menu/real_mirror.inc and
// tests/mirrortest.cpp, so that signs and the order of the corners can be checked without the game.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace vhmirror {

// What the game keeps about the one mirror it renders (build 1.0.2.1, game+0x76584A0).
struct alignas(16) Record {
    uint64_t place;        // +0x00 the interior it belongs to; none for ours
    uint32_t id, opening;  // +0x08
    float corner[4][4];    // +0x10
    float scale;           // +0x50 size of the picture against the screen's
    uint32_t pad0;
    uint64_t name;         // +0x58
    float rows[3][4];      // +0x60 along the glass, up the glass, out of the glass
    uint32_t flags;        // +0x90
    uint32_t pad1[3];
    float drawn[4][4];     // +0xA0
    float plane[4];        // +0xE0 out of the glass, and minus its distance
    uint8_t visible;       // +0xF0
    uint8_t pad2[15];
};
static_assert(sizeof(Record) == 0x100 && offsetof(Record, name) == 0x58 && offsetof(Record, flags) == 0x90 && offsetof(Record, plane) == 0xE0, "record");

// Three numbers brought to length 1. False, and nothing changed, when they are too short to have a direction (0.01 or less) or no numbers.
inline bool unit(float* v) {
    const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!std::isfinite(length) || length <= 0.01f) return false;
    for (int i = 0; i < 3; ++i) v[i] /= length;
    return true;
}

// The glass in the world. M: the object's right, forward and up, AT: its place, LOCAL: the corners in its own frame, seen
// from the front bottom right, bottom left, top left, top right. The game takes (first - second) x (third - second) as
// the way out of the glass (its search only accepts a mirror when that points at the camera), and so does this.
inline bool place(const float m[3][4], const float* at, const float local[4][3], Record& r) {
    for (int i = 0; i < 3; ++i) {
        const float n = m[i][0] * m[i][0] + m[i][1] * m[i][1] + m[i][2] * m[i][2];
        if (!(n > 0.9f && n < 1.1f) || !std::isfinite(at[i])) return false;
    }
    for (int c = 0; c < 4; ++c)
        for (int k = 0; k < 3; ++k) r.corner[c][k] = at[k] + m[0][k] * local[c][0] + m[1][k] * local[c][1] + m[2][k] * local[c][2];
    float along[3], up[3], out[3];
    // from the object's own axes, not from the difference of two large places: a map coordinate has only half a millimetre
    for (int k = 0; k < 3; ++k) {
        along[k] = up[k] = 0.f;
        for (int i = 0; i < 3; ++i) along[k] += m[i][k] * (local[0][i] - local[1][i]), up[k] += m[i][k] * (local[2][i] - local[1][i]);
    }
    if (!unit(along) || !unit(up)) return false;
    out[0] = along[1] * up[2] - along[2] * up[1], out[1] = along[2] * up[0] - along[0] * up[2], out[2] = along[0] * up[1] - along[1] * up[0];
    if (!unit(out)) return false;
    for (int k = 0; k < 3; ++k) r.rows[0][k] = along[k], r.rows[1][k] = up[k], r.rows[2][k] = r.plane[k] = out[k];
    r.plane[3] = -(out[0] * r.corner[1][0] + out[1] * r.corner[1][1] + out[2] * r.corner[1][2]);
    std::memcpy(r.drawn, r.corner, sizeof(r.drawn));
    return true;
}

// ---- How the object has to hang, in the car's own frame (x right, y forward, z up) ----
struct V3 { float x = 0.f, y = 0.f, z = 0.f; };
inline float dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// A mirror H high whose upper edge is at Y of the screen: its middle is in the lower half, where no car has one and where your own car hides it.
inline bool belongsUp(float y, float h) { return y + h / 2 > 0.5f; }
inline V3 cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 sum(const V3& a, const V3& b, float k = 1.f) { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
inline V3 unit(const V3& a) { const float n = std::sqrt(dot(a, a)); return n > 1e-6f ? V3{a.x / n, a.y / n, a.z / n} : V3{0.f, 0.f, 1.f}; }

struct View {              // the camera
    V3 at, f, r, u;        // its place; forward, right, up
    float t = 1.f;         // tangent of half its field of view
    float sx = 0.5f * 9.f / 16.f, sy = 0.5f;  // screen (0..1) per tangent of the view, across and up
    V3 top = {0.f, 0.f, 1.f};  // what counts as up for the way the glass looks (Follow: the car's own up without its bumps)
};
struct Glass {             // the object
    float lo[3] = {}, hi[3] = {};  // its box
    int out = 1, along = 0, up = 2;  // which of its axes goes through the glass, along its long and along its short side
    bool turned = false;   // the other side is the front
    float lean = 0.f;      // the glass is not square in its box: how far it goes along OUT for a metre along ALONG (a standing mirror leans back)
    bool flip = false;     // turned half round in its own plane, so that what is behind it (a stand) sticks out at the other end
};
inline float longSide(const Glass& g) { return (g.hi[g.along] - g.lo[g.along]) * std::sqrt(1.f + g.lean * g.lean); }
struct Pose {
    V3 axis[3];            // the object's own axes
    V3 offset, turn;       // where its origin goes, and pitch, roll, yaw in radians (order 2)
    V3 centre;             // the middle of the glass in the object's own frame
    V3 middle, along, up, out;  // the same middle in the frame of the view; to the right and up on the glass, and away from it
    float far_ = 0.f;      // how far ahead it hangs
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;  // the box around the glass on the screen: left, top, width, height
    float corner[4][3] = {};  // for place()
};
constexpr float kFarthest = 16.f;  // metres from the camera
// Pitch, roll and yaw in radians (order 2) of an object that has these axes.
inline V3 turnOf(const V3 axis[3]) {
    // straight up or down (a hand mirror that hangs from its handle): roll and yaw are the same turn then, so yaw takes it all
    if (std::fabs(axis[1].z) > 0.99995f) return {axis[1].z > 0.f ? 1.5707963f : -1.5707963f, 0.f, std::atan2(axis[0].y, axis[0].x)};
    return {std::asin(std::clamp(axis[1].z, -1.f, 1.f)), std::atan2(-axis[0].z, axis[2].z), std::atan2(-axis[1].x, axis[1].y)};
}
// The object's own axes, place, angles and corners for a glass that looks along OUT, with UP and ALONG as its sides, in the
// middle of RAY at the distance p.far_.
inline void stand(const View& v, const Glass& g, const V3& ray, const V3& out, const V3& up, const V3& along, Pose& p) {
    const float side = (g.out == 2 ? 1.f : -1.f) * (g.turned ? -1.f : 1.f);  // a wall object of this game faces -y
    const float c0 = 1.f / std::sqrt(1.f + g.lean * g.lean), s0 = g.lean * c0;
    const auto turnTo = [&](float way) {  // WAY: 1 its long side runs to the right, -1 to the left
        const V3 a = {along.x * way, along.y * way, along.z * way};
        p.axis[g.along] = sum(V3{a.x * c0, a.y * c0, a.z * c0}, out, -s0 * side), p.axis[g.out] = sum(V3{a.x * s0, a.y * s0, a.z * s0}, out, c0 * side);
    };
    p.axis[g.up] = g.flip ? V3{-up.x, -up.y, -up.z} : up;
    turnTo(1.f);
    const bool mirrored = dot(cross(p.axis[0], p.axis[1]), p.axis[2]) < 0.f;  // the long side then runs the other way
    if (mirrored) turnTo(-1.f);
    float c[3];
    c[g.out] = side > 0.f ? g.hi[g.out] : g.lo[g.out];
    c[g.along] = (g.lo[g.along] + g.hi[g.along]) / 2, c[g.up] = (g.lo[g.up] + g.hi[g.up]) / 2;
    p.centre = {c[0], c[1], c[2]};
    p.offset = p.middle = sum(v.at, ray, p.far_);
    p.along = along, p.up = up, p.out = out;
    for (int i = 0; i < 3; ++i) p.offset = sum(p.offset, p.axis[i], -c[i]);
    p.turn = turnOf(p.axis);
    for (int i = 0; i < 4; ++i) {
        const bool right = i == 0 || i == 3;
        const bool far_ = right != mirrored;
        p.corner[i][g.out] = c[g.out] + (far_ ? 0.5f : -0.5f) * g.lean * (g.hi[g.along] - g.lo[g.along]);
        p.corner[i][g.along] = far_ ? g.hi[g.along] : g.lo[g.along];
        p.corner[i][g.up] = (i < 2) != g.flip ? g.lo[g.up] : g.hi[g.up];
    }
}
// CX, CY: the middle of the glass on the screen, WIDTH: how wide it should be there. False: you look back yourself, so no
// glass can show what is behind the car (from a right angle to the car on), or it would hang edge on or too close to the camera.
// A flat mirror shows everything in its true size, so only as many degrees as it covers itself. It looks down by three eighths of
// its height on the screen: the horizon then runs through its upper eighth and the road fills the rest. Above the car it looks down more.
// What it shows goes by the car and not by the camera, as asked on 2026-12-29 ("the place in it changes with the camera"): look to the side,
// and it still shows the road behind the car. For that it turns by half of what the camera is turned, so one end comes nearer in a bend.
// From 2026-12-22 until then it looked back past the camera. Its long side runs along the screen all the same. The height goes by the
// horizon and not by the car's own nose, or every bump would shake the picture.
// Since 2026-12-31 it looks at one place, kBehind metres behind the middle of the car, and no longer only the way the car's tail points: with the
// camera swung round the glass hangs up to two metres beside the car's line, and what stood 27 m behind the car wandered from the middle of
// the glass to its edge (seen in the game with a car put there: 0.52 of its width at -40 degrees, 0.16 at 60; now 0.42 everywhere).
constexpr float kBehind = 27.f, kBonnet = 0.1f;  // metres; the second over the middle of your own car
inline bool hang(const View& v, const Glass& g, float cx, float cy, float width, Pose& p) {
    const V3 ahead = {0.f, 1.f, 0.f}, level = unit(sum(ahead, v.top, -dot(ahead, v.top)));
    V3 back;
    const float wide = longSide(g), tall = g.hi[g.up] - g.lo[g.up];
    width = std::max(0.02f, width);
    p.far_ = std::clamp(wide * v.sx / (width * v.t), 0.35f, kFarthest);
    // How far away it has the width asked for, and where it has to hang so that the box around it is in the middle of the
    // widget: it hangs at an angle, so one side is nearer than the other. Measured as the screen shows the corners.
    V3 ray, out, up, along;
    float aimX = cx, aimY = cy;
    for (int step = 0;; ++step) {
        ray = sum(sum(v.f, v.r, (aimX - 0.5f) * v.t / v.sx), v.u, (0.5f - aimY) * v.t / v.sy);
        const V3 eye = unit(ray);
        // Hung high it has to look down more: told on 2026-12-26 ("too high, you do not really see anything"), of a car five metres behind only
        // the roof was in it. Its middle now meets the bonnet of a car kBehind metres back.
        const V3 from = sum(v.at, ray, p.far_);
        V3 to = sum(sum({}, level, -kBehind), from, -1.f);  // from the glass to the place behind the car, level
        to = sum(to, v.top, -dot(to, v.top));
        const float way = std::sqrt(dot(to, to));
        if (!(way > 5.f)) return false;
        back = unit(sum(unit(to), v.top, -std::clamp(std::max(0.375f * tall / p.far_, (from.z - kBonnet) / way), 0.02f, 0.15f)));
        if (dot(eye, V3{0.f, -1.f, -0.035f}) > 0.f || dot(eye, back) > 0.f) return false;
        out = unit(sum(back, eye, -1.f));  // half way between where it is seen from and where it looks
        along = unit(cross(cross(v.r, eye), out));  // in the plane of the eye and the screen's own horizontal: so it is level on the screen
        if (dot(along, v.r) < 0.f) along = {-along.x, -along.y, -along.z};
        up = cross(out, along);
        const V3 middle = sum({}, ray, p.far_);
        float x0 = 9.f, x1 = -9.f, y0 = 9.f, y1 = -9.f, nearest = 99.f;
        for (int c = 0; c < 4; ++c) {
            const V3 d = sum(sum(middle, along, c == 0 || c == 3 ? wide / 2 : -wide / 2), up, c < 2 ? -tall / 2 : tall / 2);
            const float z = std::max(0.05f, dot(d, v.f)), sx = 0.5f + v.sx * dot(d, v.r) / (z * v.t), sy = 0.5f - v.sy * dot(d, v.u) / (z * v.t);
            x0 = std::min(x0, sx), x1 = std::max(x1, sx), y0 = std::min(y0, sy), y1 = std::max(y1, sy), nearest = std::min(nearest, dot(d, v.f));
        }
        p.x = x0, p.y = y0, p.w = x1 - x0, p.h = y1 - y0;
        if (step == 10) {
            if (nearest < 0.15f || p.w > width * 1.2f) return false;  // edge on, right at the side: it would fill the view
            break;
        }
        p.far_ = std::clamp(p.far_ * std::clamp(p.w / width, 0.5f, 2.f), 0.35f, kFarthest);
        aimX = std::clamp(aimX + std::clamp(cx - (x0 + x1) / 2, -0.05f, 0.05f), cx - 0.15f, cx + 0.15f);
        aimY = std::clamp(aimY + std::clamp(cy - (y0 + y1) / 2, -0.05f, 0.05f), cy - 0.15f, cy + 0.15f);
    }
    stand(v, g, ray, out, up, along, p);
    return true;
}
// The glass straight in front of the camera, square to it: for a picture that is no reflection.
inline bool face(const View& v, const Glass& g, float cx, float cy, float width, Pose& p) {
    const float wide = longSide(g), tall = g.hi[g.up] - g.lo[g.up];
    width = std::max(0.02f, width);
    p.far_ = std::clamp(wide * v.sx / (width * v.t), 0.35f, kFarthest);
    const V3 ray = sum(sum(v.f, v.r, (cx - 0.5f) * v.t / v.sx), v.u, (0.5f - cy) * v.t / v.sy), out = sum({}, v.f, -1.f);
    p.w = wide * v.sx / (p.far_ * v.t), p.h = tall * v.sy / (p.far_ * v.t), p.x = cx - p.w / 2, p.y = cy - p.h / 2;
    stand(v, g, ray, out, v.u, v.r, p);
    return true;
}

// Is the mirror phase worth going on with? Asked at every tick while a glass is meant to show its picture. COUNTS as mirrorGlass
// gives them: frames with our mirror in the record, seen drawn, frames with one of the game's own, faults. A mirror of the game's
// own in view is no failure: it wins, and ours is back when it is gone.
struct Trial {
    enum Verdict { GOES_ON, REFUSED, FAULTED, NOT_TAKEN, NOT_DRAWN };
    static constexpr float kEvery = 3000.f;  // milliseconds for one judgement
    uint32_t from[4] = {};
    uint32_t faults = 0;
    float asked = 0.f;
    void begin(const uint32_t (&counts)[4]) { *this = {}, std::memcpy(from, counts, sizeof(from)), faults = counts[3]; }
    Verdict look(int state, const uint32_t (&counts)[4], float ms) {
        if (state < 0) return REFUSED;
        if (counts[3] != faults) return FAULTED;
        asked += ms;
        if (asked < kEvery) return GOES_ON;
        const uint32_t frames = counts[0] - from[0], drawn = counts[1] - from[1], theirs = counts[2] - from[2];
        std::memcpy(from, counts, sizeof(from)), asked = 0.f;
        if (!frames && !theirs) return NOT_TAKEN;
        if (frames >= 10 && !drawn) return NOT_DRAWN;
        return GOES_ON;
    }
};

// ---- For the release test, in the world: a glass on its own, a camera beside it and what that camera must see in it ----
inline V3 turned(const V3& a, float yaw) { return {a.x * std::cos(yaw) - a.y * std::sin(yaw), a.x * std::sin(yaw) + a.y * std::cos(yaw), a.z}; }
// The glass with its middle at AT, upright, looking along OUT (which must not be straight up or down).
inline Pose upright(const Glass& g, const V3& at, const V3& out) {
    Pose p;
    View v;
    v.at = at;
    const V3 n = unit(out), z = {0.f, 0.f, 1.f}, up = unit(sum(z, n, -dot(z, n)));
    stand(v, g, {}, n, up, cross(up, n), p);
    return p;
}
// The glass as the game makes it, not turned at all, with its middle at AT; G.turned: seen from its other side.
inline Pose untouched(Glass g, const V3& at) {
    g.lean = 0.f, g.flip = false;
    const V3 axis[3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}};
    g.up = g.out == 2 ? 1 : 2, g.along = 3 - g.out - g.up;
    Pose p;
    View v;
    v.at = at;
    const V3 n = sum({}, axis[g.out], (g.out == 2 ? 1.f : -1.f) * (g.turned ? -1.f : 1.f));
    stand(v, g, {}, n, axis[g.up], cross(axis[g.up], n), p);
    return p;
}
// Which way EYE looks on after the glass (its middle at AT, looking along OUT).
inline V3 bounce(const V3& eye, const V3& at, const V3& out) {
    const V3 d = unit(sum(at, eye, -1.f));
    return sum(d, out, -2.f * dot(d, out));
}

// Where P is seen in a flat glass with its middle at MIDDLE that looks along OUT: the picture of it behind the glass.
inline V3 imageOf(const V3& p, const V3& middle, const V3& out) { return sum(p, out, -2.f * dot(sum(p, middle, -1.f), out)); }
// Where the middle of the glass looks: from EYE to it and on, until the height HIGH. False: it never comes down there.
inline bool looksAt(const V3& eye, const V3& middle, const V3& out, float high, V3& at, float& metres) {
    const V3 d = bounce(eye, middle, out);
    if (d.z > -0.004f || middle.z <= high) return false;
    metres = (high - middle.z) / d.z, at = sum(middle, d, metres);
    return true;
}

// ---- Where the camera will be when the next picture is made. It is read once a script tick, and the picture that follows it is
// already the next one. How much of its last movement goes on is learnt from the movements themselves: a camera that swings
// steadily goes on by all of it, one that only trembles by nothing. Rates of a direction (radians) and of a place (metres).
struct Lead {
    float cross = 1e-9f, power = 1e-9f;
    void saw(const V3& wasTurn, const V3& wasMove, const V3& isTurn, const V3& isMove) {
        constexpr float metre = 1.f / 30.f;  // at five and a half metres a metre aside is as much as 0.18 radians
        cross = cross * 0.93f + dot(wasTurn, isTurn) + dot(wasMove, isMove) * metre;
        power = power * 0.93f + dot(wasTurn, wasTurn) + dot(wasMove, wasMove) * metre + 1e-12f;
    }
    float ahead() const { return std::clamp(cross / power, 0.f, 1.f); }
};

// ---- Where the camera will be when the next picture is made (2026-12-24, asked for: the glass slid and trembled when the camera was
// turned while driving). The glass is held on to the car and gets its place once a script tick, for a picture that is still to come; the
// camera that can be read belongs to a picture that is already done. Until now three things were mixed in that sum:
//   the clock    the car's place of then was looked up by the clock on the wall. The game moves the car by its own step, which is as long
//                as the frame BEFORE, so every uneven frame put the car, and with it the glass, in a wrong place. Now frames are counted
//   the bumps    the camera's movement was carried on in the car's frame, where every bump of the car looks like a movement of the
//                camera, and that was carried on two and a half frames. Now the camera goes on in the world and the car by itself
//   the turning  the last step alone said how fast the camera turns, so a hand that trembles was made larger. Now the speed is
//                smoothed, much while it is slow and hardly while it is fast, and a turn the other way is taken at once
// How old the camera is, in frames, is found out while driving: with the right age its place against the car hardly changes from
// frame to frame. A second, younger camera is used as soon as it has proved to be what the first one shows a frame later.
struct Follow {
    struct Car { V3 at, axis[3]; };  // in the world: its place; its right, forward and up
    struct Cam { V3 at, f, u; };     // in the world: its place; forward and up
    static constexpr int kKept = 12, kAges = 7;
    static constexpr float kStep = 0.5f;  // ages asked: 0 to 3 frames

    float age = 1.f;          // frames between the car that is read and the camera that is read; pictures 614 and 625 of 2026-12-24
    float told[kAges] = {};   // how much the camera seemed to jump with each age, in metres (smoothed)
    int judged = 0;           // frames that went into that
    bool young = false;       // the second camera is used
    int turns = 0;            // turned the other way: counted for the log
    V3 up = {0.f, 0.f, 1.f};  // the car's up without its bumps, in the frame OUT is in

    void forget() { const float a = aim_; *this = Follow{}; age = aim_ = a; }  // another car, a jump: what was learnt about the age stays
    V3 upright() const { return upright_; }  // UP in the world, for who knows the car of the very picture (Hold)

    // FRAME: the game's count; STEP: how long it says a frame is, in seconds. FIRST: the camera the last picture was made with, SECOND: one
    // that may be younger, or none. OUT: the camera at the next picture, in the frame of the car as it will stand there. False: a cut.
    bool next(int frame, float step, const Car& car, const Cam& first, const Cam* second, Cam& out) {
        step = std::clamp(std::isfinite(step) ? step : 0.016f, 0.002f, 0.15f);
        const int ran = frame - at_;
        const V3 went = count_ ? sum(car.at, car_[0].at, -1.f) : V3{};
        if (count_ && (ran < 0 || ran > 8 || dot(went, went) > 144.f)) forget();
        if (count_ && ran == 0) return out = out_, steady_;  // twice in one frame
        push(frame, step, car);
        const bool useYoung = judge(ran, first, second);
        if (useYoung != young) young = useYoung, haveCam_ = false;
        judgeAge(ran, step, first.at);
        const Cam& cam = young ? *second : first;
        const float old = std::max(0.f, young ? age - 1.f : age);

        // the camera in its own axes, from the car of then: it hardly changes, however the camera is swung round the car
        const V3 r = unit(cross(cam.f, cam.u)), u = cross(r, cam.f), axis[3] = {r, cam.f, u};
        const Kept was = place(old);
        V3 then = was.at;
        then.z = lift_ + liftRate_ * was.time;
        const float passed = std::max(0.001f, haveCam_ ? since_ + was.time - camTime_ : step);  // between this camera and the last one
        const V3 from = steadied(sum(cam.at, then, -1.f), axis, passed), own = {dot(from, r), dot(from, cam.f), dot(from, u)};
        bool cut = !haveCam_;
        if (haveCam_) {
            const V3 far_ = sum(own, own_, -1.f);
            cut = dot(cam.f, axis_[1]) < 0.93f || dot(u, axis_[2]) < 0.93f || dot(far_, far_) > 0.64f || passed > 0.4f;
        }
        if (cut) turn_ = drift_ = {};
        else {
            V3 w{};
            for (int i = 0; i < 3; ++i) w = sum(w, cross(axis_[i], axis[i]), 0.5f / passed);  // radians a second, in the world
            const V3 is = {dot(w, r), dot(w, cam.f), dot(w, u)};
            turn_ = {smooth(turn_.x, is.x, passed), smooth(turn_.y, is.y, passed), smooth(turn_.z, is.z, passed)};
            const float k = passed / (passed + 0.6f);
            for (int i = 0; i < 3; ++i) { float& d = (&drift_.x)[i]; d += ((&own.x)[i] - (&own_.x)[i]) / passed * k - d * k; }
        }
        for (int i = 0; i < 3; ++i) axis_[i] = axis[i];
        own_ = own, camTime_ = was.time, haveCam_ = true;

        const float time = step - was.time;  // from this camera to the next picture
        const V3 by = {carried(turn_.x) * time, carried(turn_.y) * time, carried(turn_.z) * time};  // about its own axes
        const V3 about = sum(sum(sum({}, r, by.x), cam.f, by.y), u, by.z);
        V3 to[3];
        for (int i = 0; i < 3; ++i) to[i] = turned(axis[i], about);
        const V3 reach = sum(own, drift_, time);
        V3 rel = sum(sum(sum({}, to[0], reach.x), to[1], reach.y), to[2], reach.z);  // from the car, as the camera sees it
        // The car itself, a frame on: where it goes along its way does not matter, the glass goes with it; its bumps do.
        const float rise = car.at.z + carRise_ * step * goesOn_[1].ahead() * 0.5f;  // half: a bump is over soon
        rel.z += lift_ + liftRate_ * step - rise;
        const V3 roll = sum({}, carTurn_, step * goesOn_[0].ahead());
        V3 stands[3];
        for (int i = 0; i < 3; ++i) stands[i] = turned(car.axis[i], roll);
        const auto in = [&](const V3& a) { return V3{dot(a, stands[0]), dot(a, stands[1]), dot(a, stands[2])}; };
        out_ = {in(rel), in(to[1]), in(to[2])}, up = unit(in(upright_)), steady_ = !cut;
        return out = out_, steady_;
    }

private:
    struct Kept { V3 at; float frame = 0.f, time = 0.f; } car_[kKept];  // the newest first; TIME: the game's seconds, backwards from the newest
    int count_ = 0, at_ = 0;
    float step_ = 0.016f, since_ = 0.016f, camTime_ = 0.f;
    bool haveCam_ = false, steady_ = false, haveRate_ = false;
    V3 axisWas_[3], carTurn_, upright_ = {0.f, 0.f, 1.f};
    float carRise_ = 0.f, lift_ = 0.f, liftRate_ = 0.f;
    Lead goesOn_[2];           // the car's turning and its rising: how much of it goes on
    V3 axis_[3], own_, turn_, drift_;
    Cam out_{}, second_{};
    bool haveSecond_ = false;
    int proof_ = 0;
    float aim_ = 1.f;
    V3 against_[kAges][2];
    int row_ = 0;

    // The car and the camera that can be read are not always of the very same moment: a few milliseconds between them, and at 80 mph the camera
    // seems to be a third of a metre nearer to the car for one picture. The car stood still in the film, the glass grew by 6 % and shrank again
    // (2026-12-29). So what the distance does along the way the car goes is believed only bit by bit; everything across it at once, as before.
    V3 steadied(const V3& from, const V3* axis, float passed) const {
        if (!haveCam_ || count_ < 3) return from;
        V3 way = sum(car_[0].at, car_[1].at, -1.f);
        way.z = 0.f;
        const float went = std::sqrt(dot(way, way)), fast = went / std::max(0.001f, since_);
        if (fast < 3.f) return from;
        way = sum({}, way, 1.f / went);
        const V3 hoped = sum(own_, drift_, passed);
        const float off = dot(sum(from, sum(sum(sum({}, axis[0], hoped.x), axis[1], hoped.y), axis[2], hoped.z), -1.f), way);
        if (std::fabs(off) > 0.5f * went + 0.05f) return from;  // more than half a picture's way: that is a movement, or a cut
        return sum(from, way, -off * (1.f - passed / (passed + kSlow)));
    }
    static constexpr float kSlow = 0.12f;  // seconds. More steadies hardly better and leaves the glass further beside its place while the camera is turned
    static V3 turned(const V3& a, const V3& by) {  // BY: about that axis, by its length in radians
        const float n = std::sqrt(dot(by, by));
        if (n < 1e-7f) return a;
        const V3 k = {by.x / n, by.y / n, by.z / n};
        return sum(sum(V3{a.x * std::cos(n), a.y * std::cos(n), a.z * std::cos(n)}, cross(k, a), std::sin(n)), k, dot(k, a) * (1.f - std::cos(n)));
    }
    // The speed of a turn. Slow: smoothed over a tenth of a second or more; fast: hardly at all.
    float smooth(float was, float is, float passed) {
        if (was * is < 0.f && std::fabs(is) > 0.12f && std::fabs(was) > 0.12f) return ++turns, is * 0.5f;
        const float often = 1.2f + 9.f * std::max(std::fabs(was), std::fabs(is)), k = passed / (passed + 1.f / (6.2831853f * often));
        return was + (is - was) * k;
    }
    static float carried(float w) { return std::clamp(w, -6.f, 6.f) * w * w / (w * w + 0.0009f); }  // trembling is not carried on
    Kept place(float old) const {  // where the car was OLD frames ago, and how long that is
        for (int i = 1; i < count_; ++i) {
            const Kept &a = car_[i], &b = car_[i - 1];
            if (a.frame > -old) continue;
            const float k = (-old - a.frame) / std::max(1.f, b.frame - a.frame);
            return {sum(a.at, sum(b.at, a.at, -1.f), k), -old, a.time + (b.time - a.time) * k};
        }
        return car_[count_ - 1];
    }
    void push(int frame, float step, const Car& car) {
        for (int i = kKept - 1; i > 0; --i) car_[i] = car_[i - 1];
        car_[0] = {car.at};
        const float frames = static_cast<float>(std::max(1, count_ ? frame - at_ : 1)), passed = step_ * frames;  // it moved by the step of then
        for (int i = 1; i < kKept; ++i) car_[i].frame -= frames, car_[i].time -= passed;
        since_ = passed, step_ = step;
        if (!count_) lift_ = car.at.z, liftRate_ = 0.f, upright_ = car.axis[2], haveRate_ = false;
        else {
            V3 w{};
            for (int i = 0; i < 3; ++i) w = sum(w, cross(axisWas_[i], car.axis[i]), 0.5f / passed);
            const float up_ = (car.at.z - car_[1].at.z) / passed;
            if (haveRate_) goesOn_[0].saw(carTurn_, {}, w, {}), goesOn_[1].saw({}, {0.f, 0.f, carRise_}, {}, {0.f, 0.f, up_});
            carTurn_ = w, carRise_ = up_, haveRate_ = true;
            const float a = passed / (passed + 0.10f), hoped = lift_ + liftRate_ * passed, off = car.at.z - hoped;
            lift_ = hoped + a * off, liftRate_ += a * a * 0.5f * off / passed;
            upright_ = unit(sum(upright_, sum(car.axis[2], upright_, -1.f), passed / (passed + 0.5f)));
        }
        for (int i = 0; i < 3; ++i) axisWas_[i] = car.axis[i];
        at_ = frame, count_ = std::min(count_ + 1, kKept);
    }
    // SECOND is younger when what it said a frame ago is what FIRST says now. Only movement proves it, and one frame that does not fit ends it.
    bool judge(int ran, const Cam& first, const Cam* second) {
        if (!second) return haveSecond_ = false, proof_ = 0, false;
        if (haveSecond_ && ran == 1) {
            const V3 a = sum(first.at, second_.at, -1.f), b = sum(first.at, second->at, -1.f);
            const float late = std::sqrt(dot(a, a)) + 3.f * (1.f - dot(first.f, second_.f)), now = std::sqrt(dot(b, b));
            if (now > 0.05f && late < 0.004f + 0.03f * now) proof_ = std::min(proof_ + 1, 30);
            else if (late > 0.02f + 0.1f * now) proof_ = 0;
        }
        second_ = *second, haveSecond_ = true;
        return proof_ >= 12;
    }
    // The camera goes along with the car. Reckoned from the car of the right moment its place changes smoothly; from that of a wrong one it
    // jumps with every uneven frame, all the more the faster you drive. The jump is the change of the change, so that speeding up is none.
    void judgeAge(int ran, float step, const V3& at) {
        const V3 went = count_ > 1 ? sum(car_[0].at, car_[1].at, -1.f) : V3{};
        row_ = ran == 1 && count_ >= 6 && dot(went, went) > 9.f * step * step ? row_ + 1 : 0;
        int best = 0;
        for (int i = 0; i < kAges; ++i) {
            V3 is = sum(at, place(kStep * static_cast<float>(i)).at, -1.f);
            is.z = 0.f;
            if (row_ > 2) {
                const V3 jump = sum(sum(is, against_[i][0], -2.f), against_[i][1]);
                told[i] += (std::min(1.f, std::sqrt(dot(jump, jump))) - told[i]) * (judged < 30 ? 1.f / static_cast<float>(judged + 1) : 0.03f);
            }
            against_[i][1] = against_[i][0], against_[i][0] = is;
            if (told[i] < told[best]) best = i;
        }
        if (row_ > 2) ++judged;
        const int now = std::clamp(static_cast<int>(aim_ / kStep + 0.5f), 0, kAges - 1);
        if (judged > 30 && told[best] < 0.6f * told[now]) aim_ = kStep * static_cast<float>(best);
        age += std::clamp(aim_ - age, -0.1f, 0.1f);  // never at once, the glass would jump
    }
};

// ---- Held by the camera of the very picture (2026-12-31) -----------------------------------------------------------------------
// Everything above reckons where the camera WILL be: the script runs before the game moves the car and the camera for a picture, and the
// glass hangs on the car, some six metres from the camera. 1.75 m of glass are 0.18 of the screen there, so one picture point of 3840 is
// 2.5 mm of the camera's place against the car. At 45 m/s and 24 pictures a second the car goes 1.9 m from picture to picture: the script
// would have to know a thousandth of that a picture ahead, with the length of that picture, the bumps and the camera's own springs all
// unknown. Measured in a film of 2026-12-29 (4K, 100 mph): 10 points beside its place on average, 28 in every tenth picture, 100 at most,
// and its width changed by up to 5 % from one picture to the next. No way of reckoning ahead cures that, only its size.
// So the glass is put once more when the camera of the picture is known: VINCOHook does it where the game sets up its mirror phase, which
// is once in each picture, after the car and the camera have moved and before anything is drawn (hook/mirror.cpp, hold). It is the same
// hang() with the same wishes, only with the camera and the car as they ARE. What the script did before stays as it was and is the way
// back: the correction is small by nature, and one that is not small is not made.
struct Held {              // an object in the world
    V3 axis[3];            // its right, forward and up
    V3 at;                 // its place, from any point that the camera and the car are counted from as well
};
struct HoldAsk {           // what the menu wishes, said at every tick
    Glass box;
    float cx = 0.5f, cy = 0.2f, width = 0.1f;  // as hang() takes them
    V3 top = {0.f, 0.f, 1.f};                  // up in the world: Follow::upright()
    float lensX = 0.f, lensY = 0.f;            // the screen for a tangent as the menu measured it through the game's own projection (0: not known)
    bool measure = false;                      // nothing is to be written: only how far the script had it beside its place is asked
};
enum class HoldSays { held, noView, lens, noPose, far_ };  // far_: the object is not where a glass of ours would be, hands off
constexpr float kHoldReach = 2.f;      // metres: further than that from where the script put it is no correction any more
constexpr float kHoldTurn = 0.90f;     // and its axes at least so much alike (26 degrees)
constexpr float kLensSlack = 0.06f;    // the menu's lens and the picture's may differ by that: the view gets wider with the speed, a picture later for the menu
// Three directions of length 1, square to each other, and A x B = C: no mirrored and no sheared frame.
inline bool frameOf(const V3& a, const V3& b, const V3& c, float slack = 0.02f) {
    const float la = dot(a, a), lb = dot(b, b), lc = dot(c, c);
    if (!std::isfinite(la + lb + lc)) return false;
    if (std::fabs(la - 1.f) > slack || std::fabs(lb - 1.f) > slack || std::fabs(lc - 1.f) > slack) return false;
    if (std::fabs(dot(a, b)) > slack || std::fabs(dot(a, c)) > slack || std::fabs(dot(b, c)) > slack) return false;
    return dot(cross(a, b), c) > 1.f - 3.f * slack;
}
// The camera of a picture as the game keeps it, ROWS: right, up and back, at AT, with the tangents of half its view, seen from CAR.
inline bool viewOf(const V3 rows[3], const V3& at, float tx, float ty, const Follow::Car& car, const V3& top, View& v) {
    if (!(tx > 0.05f && tx < 6.f && ty > 0.05f && ty < 6.f)) return false;
    if (!frameOf(rows[0], rows[1], rows[2]) || !frameOf(car.axis[0], car.axis[1], car.axis[2])) return false;
    const auto in = [&car](const V3& a) { return V3{dot(a, car.axis[0]), dot(a, car.axis[1]), dot(a, car.axis[2])}; };
    v.at = in(sum(at, car.at, -1.f));
    v.f = in(V3{-rows[2].x, -rows[2].y, -rows[2].z});
    v.r = unit(cross(v.f, in(rows[1]))), v.u = cross(v.r, v.f);
    v.t = 1.f, v.sx = 0.5f / tx, v.sy = 0.5f / ty;
    v.top = unit(in(top));
    return std::isfinite(v.at.x + v.at.y + v.at.z) && dot(v.at, v.at) < 250000.f;
}
// Where the object has to stand in this picture: TO. IS: where it stands now, as the script's last word left it. ASIDE, DOWN: how far beside
// its place IS would have been seen, in widths of the screen; DEEP: how much too far away (0.05: it would have looked 5 % smaller).
// Those three are the measure of what reckoning ahead got wrong in this very picture. Anything but held: TO is not to be used.
inline HoldSays hold(const HoldAsk& ask, const V3 rows[3], const V3& camAt, float tx, float ty, const Follow::Car& car, const Held& is, Held& to, float& aside, float& down,
                     float& deep) {
    View v;
    if (!viewOf(rows, camAt, tx, ty, car, ask.top, v)) return HoldSays::noView;
    if (ask.lensX > 0.f && std::fabs(ask.lensX / v.sx - 1.f) > kLensSlack) return HoldSays::lens;
    if (ask.lensY > 0.f && std::fabs(ask.lensY / v.sy - 1.f) > kLensSlack) return HoldSays::lens;
    Pose p;
    if (!hang(v, ask.box, ask.cx, ask.cy, ask.width, p)) return HoldSays::noPose;
    const auto out = [&car](const V3& a) { return sum(sum(sum({}, car.axis[0], a.x), car.axis[1], a.y), car.axis[2], a.z); };
    for (int i = 0; i < 3; ++i) to.axis[i] = out(p.axis[i]);
    to.at = sum(car.at, out(p.offset));
    if (!frameOf(is.axis[0], is.axis[1], is.axis[2]) || !frameOf(to.axis[0], to.axis[1], to.axis[2])) return HoldSays::far_;
    const V3 gone = sum(to.at, is.at, -1.f);
    if (!(dot(gone, gone) < kHoldReach * kHoldReach)) return HoldSays::far_;
    for (int i = 0; i < 3; ++i)
        if (dot(to.axis[i], is.axis[i]) < kHoldTurn) return HoldSays::far_;
    // the middle of the glass, as it stands and as it will: both through this picture's camera
    const auto in = [&car](const V3& a) { return V3{dot(a, car.axis[0]), dot(a, car.axis[1]), dot(a, car.axis[2])}; };
    const V3 mid = in(sum(sum(sum(sum(is.at, is.axis[0], p.centre.x), is.axis[1], p.centre.y), is.axis[2], p.centre.z), car.at, -1.f));
    const V3 was = sum(mid, v.at, -1.f), will = sum(p.middle, v.at, -1.f);
    const float z0 = dot(was, v.f), z1 = dot(will, v.f);
    aside = down = deep = 0.f;
    if (z0 > 0.1f && z1 > 0.1f) {
        aside = v.sx * (dot(was, v.r) / z0 - dot(will, v.r) / z1);
        down = -v.sy * (dot(was, v.u) / z0 - dot(will, v.u) / z1) * v.sx / v.sy;
        deep = z0 / z1 - 1.f;
    }
    return HoldSays::held;
}
// What a run of pictures says about it, kept by the hook and read by the menu and the release test.
struct HoldTally {
    uint32_t held = 0, left = 0;     // pictures in which the glass was put; in which it was left alone
    float aside = 0.f, down = 0.f;   // of the last one
    double sum = 0.0, deep = 0.0;    // of all of them: how far beside its place, and how much too far or too near (both without a sign)
    float most = 0.f, deepMost = 0.f;
    void saw(float x, float y, float z) {
        const float off = std::hypot(x, y);
        ++held, aside = x, down = y, sum += off, deep += std::fabs(z), most = std::max(most, off), deepMost = std::max(deepMost, std::fabs(z));
    }
};

// A point of the glass (metres to the right and up from its middle) on the screen.
inline bool onScreen(const View& v, const Pose& p, float x, float y, float& sx, float& sy) {
    const V3 d = sum(sum(sum(p.middle, p.along, x), p.up, y), v.at, -1.f);
    const float z = dot(d, v.f);
    if (z < 0.1f) return false;
    sx = 0.5f + v.sx * dot(d, v.r) / (z * v.t), sy = 0.5f - v.sy * dot(d, v.u) / (z * v.t);
    return true;
}

// Where the glass was in a picture that is done: the camera that is read now belongs to it, the car and the pose of then are kept. So
// this is measured and not reckoned from what was hoped. It is only as right as the age of the camera is.
struct Witness {
    struct Kept { int read = -99, put = -99; Follow::Car car; Pose pose; float x = 0.f, y = 0.f; } kept[8];
    void stood(int frame, const Follow::Car& car) { Kept& k = kept[(frame - 1) & 7]; k.car = car, k.read = frame - 1; }  // read by the script of FRAME: it stood so in the picture before
    void hung(int frame, const Pose& pose, float x, float y) { Kept& k = kept[frame & 7]; k.pose = pose, k.put = frame, k.x = x, k.y = y; }  // X, Y: where it is meant to be
    // LENS: only its tangents. ASIDE, DOWN: how far off, in widths of the screen; TILT: how far from level, in degrees.
    bool look(int frame, float age, const Follow::Cam& cam, const View& lens, float wide, float& aside, float& down, float& tilt) const {
        const int of = frame - 1 - static_cast<int>(age + 0.5f);
        const Kept& k = kept[of & 7];
        if (k.read != of || k.put != of) return false;  // no script ran in that picture, or nothing hung
        const auto in = [&k](const V3& a) { return V3{dot(a, k.car.axis[0]), dot(a, k.car.axis[1]), dot(a, k.car.axis[2])}; };
        View v = lens;
        v.at = in(sum(cam.at, k.car.at, -1.f)), v.f = in(cam.f), v.r = unit(cross(v.f, in(cam.u))), v.u = cross(v.r, v.f);
        float x, y, lx, ly, rx, ry;
        if (!onScreen(v, k.pose, 0.f, 0.f, x, y) || !onScreen(v, k.pose, -0.4f * wide, 0.f, lx, ly) || !onScreen(v, k.pose, 0.4f * wide, 0.f, rx, ry)) return false;
        const float square = lens.sx / lens.sy;
        aside = x - k.x, down = (y - k.y) * square, tilt = std::fabs(std::atan2((ry - ly) * square, rx - lx)) * 57.29578f;
        return true;
    }
};

// ---- The housing: drawn by the overlay in Arrange, where nothing hangs; until 2026-12-22 also over the rim of the object, but the
// overlay has its own rhythm and slid beside the glass at every move. In metres on the glass, from its middle; half sizes. Those of the interior mirror: its rim was measured in pictures 260 and 264 of 2026-12-22 (17:42) as
// 1.75 x 0.62 m, its corners round by 0.10 m, the glass in it 1.68 x 0.59 m.
struct Housing {
    float outX = 0.915f, outY = 0.340f, inX = 0.820f, inY = 0.283f;
    float mount = 0.450f, thick = 0.055f;  // how high the mount goes and half its width
    float outRound = 0.118f, inRound = 0.085f;
    float power = 0.f;  // not 0: a curve instead, |x/X|^power + |y/Y|^power = 1. 2 is an ellipse, 4 a square with bulging sides
};
constexpr int kQuarter = 12;  // corners of a quarter of one outline
// A quarter of the outline from the middle of the top or bottom to the middle of the end; it starts and ends a hair beyond, or the joints would show.
inline void quarter(const Housing& h, bool inner, int which, float* xy) {
    const float X = inner ? h.inX : h.outX, Y = inner ? h.inY : h.outY, round = inner ? h.inRound : h.outRound, hair = 0.003f;
    const float sx = which == 0 || which == 3 ? 1.f : -1.f, sy = which < 2 ? 1.f : -1.f;
    int k = 0;
    const auto put = [&](float x, float y) { xy[2 * k] = sx * x, xy[2 * k + 1] = sy * y, ++k; };
    put(-hair, Y);
    for (int i = 0; i < kQuarter - 2; ++i) {
        const float a = 1.5707963f * static_cast<float>(i) / static_cast<float>(kQuarter - 3), s = std::max(0.f, std::sin(a)), c = std::max(0.f, std::cos(a));
        if (h.power > 0.f) put(X * std::pow(s, 2.f / h.power), Y * std::pow(c, 2.f / h.power));
        else put(X - round + round * s, Y - round + round * c);
    }
    put(X, -hair);
}
inline void housing(const Housing& h, int which, float* xy) {  // that quarter as one polygon of 2 * kQuarter corners
    float in[2 * kQuarter];
    quarter(h, false, which, xy), quarter(h, true, which, in);
    for (int i = 0; i < kQuarter; ++i) xy[2 * (kQuarter + i)] = in[2 * (kQuarter - 1 - i)], xy[2 * (kQuarter + i) + 1] = in[2 * (kQuarter - 1 - i) + 1];
}
inline void mountOf(const Housing& h, float* xy) {  // 6 corners: a foot on the housing that gets narrow, then straight up
    const float p[12] = {-2.7f * h.thick, h.outY * 0.97f, -h.thick, h.outY * 1.12f, -h.thick, h.mount, h.thick, h.mount, h.thick, h.outY * 1.12f, 2.7f * h.thick, h.outY * 0.97f};
    std::copy(p, p + 12, xy);
}
// ---- The reversing camera: a camera of its own in the mirror's picture (the car's frame) ----
struct Rear {
    V3 at, f, u;              // its place, the way it looks, up
    float tx = 1.f, ty = 1.f; // tangent of half its field of view, across and up
};
// The camera as the game keeps one: right, up and back as rows, then its place in the world. M, AT as in place().
inline bool aim(const float m[3][4], const float* at, const Rear& c, float out[4][4]) {
    const V3 r = unit(cross(c.f, c.u)), u = cross(r, c.f), row[3] = {r, u, {-c.f.x, -c.f.y, -c.f.z}};
    for (int i = 0; i < 3; ++i) {
        const float n = m[i][0] * m[i][0] + m[i][1] * m[i][1] + m[i][2] * m[i][2];
        if (!(n > 0.9f && n < 1.1f) || !std::isfinite(at[i])) return false;
    }
    for (int k = 0; k < 3; ++k) {
        for (int i = 0; i < 3; ++i) out[i][k] = m[0][k] * row[i].x + m[1][k] * row[i].y + m[2][k] * row[i].z;
        out[3][k] = at[k] + m[0][k] * c.at.x + m[1][k] * c.at.y + m[2][k] * c.at.z;
    }
    out[0][3] = out[1][3] = out[2][3] = 0.f, out[3][3] = 1.f;
    return true;
}
// A flat piece of the ground (four corners in the car's frame) as the camera sees it, cut off at the edges of the picture.
// XY: up to 9 corners, 0..1 from the picture's top left. MIRRORED: your left is on the left, as in a car's own display.
inline int seen(const Rear& c, const V3* q, bool mirrored, float* xy) {
    const V3 r = unit(cross(c.f, c.u)), u = cross(r, c.f);
    V3 a[10], b[10];
    int n = 4;
    for (int i = 0; i < 4; ++i) { const V3 d = sum(q[i], c.at, -1.f); a[i] = {dot(d, r) / c.tx, dot(d, u) / c.ty, dot(d, c.f)}; }
    const V3 side[5] = {{0.f, 0.f, 1.f}, {1.f, 0.f, 1.f}, {-1.f, 0.f, 1.f}, {0.f, 1.f, 1.f}, {0.f, -1.f, 1.f}};
    for (int s = 0; s < 5 && n; ++s) {
        const float least = s ? 0.f : 0.05f;
        int k = 0;
        for (int i = 0; i < n; ++i) {
            const V3& p = a[i];
            const V3& next = a[(i + 1) % n];
            const float d0 = dot(p, side[s]) - least, d1 = dot(next, side[s]) - least;
            if (d0 >= 0.f) b[k++] = p;
            if ((d0 >= 0.f) != (d1 >= 0.f)) b[k++] = sum(p, sum(next, p, -1.f), d0 / (d0 - d1));
        }
        n = k;
        for (int i = 0; i < n; ++i) a[i] = b[i];
    }
    if (n < 3) return 0;
    for (int i = 0; i < n; ++i) xy[2 * i] = 0.5f + (mirrored ? -0.5f : 0.5f) * a[i].x / a[i].z, xy[2 * i + 1] = 0.5f - 0.5f * a[i].y / a[i].z;
    return n;
}
// Where a point of the car (SIDE, REAR in its frame) comes to stand after rolling back S metres on a circle: CURVE is one
// over its radius, above nought with the wheels to the right. The axle that does not steer is at AXLE.
inline V3 track(float side, float rear, float axle, float curve, float s, float ground) {
    if (std::fabs(curve) < 0.004f) return {side, rear - s, ground};
    const float r = 1.f / curve, x = side - r, y = rear - axle, a = curve * s;
    return {r + x * std::cos(a) - y * std::sin(a), axle + x * std::sin(a) + y * std::cos(a), ground};
}

}  // namespace vhmirror
