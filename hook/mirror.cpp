// A real mirror on an object of a plugin (2026-12-22). [Lab]
//
// The game draws true mirrors: its render phase 43 renders the scene once more, seen from the mirrored camera, for one
// mirror at a time. It only ever looks for one among the openings of the interior the player stands in, so a mirror
// object out on the road stays blind. What it found is kept in one small record (four corners, the plane, a visible
// flag); everything after that, the second camera, its scan of the world and the drawing, works from this record.
//
// This file fills the record for an object of ours, after the game's own search has come back empty:
//   game+0xE43A60  the search, once a frame before the mirrored camera is built. Detoured: it runs first and always wins.
//   game+0xCDFF20  "this mirror sees the outdoors", asked by the mirror phase only. Detoured: yes, while ours is in use.
//   game+0x76584A0 the record, game+0x68B91B0 its state (3 = in use), game+0x68BEC80 how far it is faded in.
// The object's place is read at that moment and not when the script ran, or the picture would trail behind a moving car.
// The record is emptied by the game itself in every frame, so nothing is left behind once the plugin stops asking.
//
// A camera instead of a reflection (mirrorView, 2026-12-22): the glass shows whatever the second camera saw, by its place
// on the screen. So right after the game has set that camera up, it can be given a place, a direction and a field of view
// of its own, a reversing camera at the tail of the car for one:
//   game+0x1336F70 sets the mirrored camera up. Detoured: afterwards the camera, its projection and what the shaders are told
//                  about both are replaced, with the game's own functions and in its own order.
//   game+0x329B720 the sides of the space the scan looks through. Detoured: only those of the camera, not of the glass.
// Whatever lies behind the plane of the glass is cut away in a mirror; with a camera of its own that would be the road
// right behind the car, so the plane is moved far away.
//
// The four detours are placed at the first use with one stop of the game and stay in place. On and off is a flag that each of them
// reads first: placing them or taking them away costs a pause of 100 ms and more.
//
// Held by the camera of the very picture (mirrorHold, 2026-12-31) [Lab]: a glass that a script hangs on a car is put by a tick that runs
// before the game moves the car and the camera for the picture, so it is where the script reckoned the camera would be (mirror_math.h, Held).
// The set-up above runs once in every picture, whether there is a mirror or not, after both have moved: it copies the camera of the picture
// from the view the phase belongs to. Read in the game file (2026-12-31):
//   game+0x13370A1 the set-up calls game+0x655840 with the phase, that one game+0x51D12B0, which takes the pointer at phase+0x768,
//                  asks game+0x4E3BFA0 for its camera (the pointer plus 0x10) and copies 0x730 bytes of it to phase+0x20.
//   a camera       its right, up and back at +0xC0, +0xD0, +0xE0, its place at +0xF0 (written at game+0x4FA33B2 from the matrix that
//                  game+0x24931B0 is given; game+0x65586E takes the forward as minus +0xE0); the tangents of half its view across and up
//                  at +0x6F0 and +0x6F4 (written at game+0x51D1665 and game+0x51D1650).
// So right before the game's own set-up the detour reads that camera and the car, reckons the same place as the script did, now for the
// picture that is being made, and writes it into the object: its three axes at +0x40 and its place at +0x70, the tile left as it is (or,
// asked only to measure, writes nothing and counts how far the script's place was from it: the release test's measure of the old way). No
// detour of its own and no stop of the game: it is one more thing the set-up's detour does, while a plugin asks for it. What is NOT known
// without the game: whether everything that draws the object takes its place after this moment. If not, nothing is worse than before.
//
// Build 1.0.2.1 only, found by reading the game file; the bytes at every address are compared before anything is
// detoured. Whose finding the number of the phase is stands in the credits.
#include "crash.h"
#include "inner.h"
#include "mirror_math.h"

#include <atomic>
#include <cmath>

namespace vinco::mirror {
namespace {
using vhmirror::Record;
constexpr uintptr_t kFindRva = 0xE43A60, kOutdoorsRva = 0xCDFF20, kEntityRva = 0x7BA630;
constexpr uintptr_t kRecordRva = 0x76584A0, kStateRva = 0x68B91B0, kFadeRva = 0x68BEC80, kDrawnRva = 0x8527E40;
constexpr uintptr_t kSetUpRva = 0x1336F70, kSidesRva = 0x329B720, kCameraRva = 0x24931B0, kLensRva = 0x51D15D0, kShiftRva = 0x540F340;
constexpr uintptr_t kRaysRva = 0x329D0A0, kOriginRva = 0x4F2B0E0, kShaderRva = 0x7658660, kShaderNowRva = 0xA210D10;
constexpr uint32_t kMostFaults = 3;  // then it keeps failing: hands off for this run
constexpr uint64_t kNone = ~0ull, kOurs = 0x56494E43304D4952ull;  // the record's name for a mirror: no mirror, ours

struct Expect { uintptr_t rva; uint8_t bytes[20]; size_t count; };
const Expect kExpect[] = {
    {kFindRva, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0xF7, 0x00, 0x00, 0x00, 0x90, 0x48, 0x83, 0xC4, 0x28, 0xE9, 0x0D, 0x00, 0x00, 0x00}, 19},
    {kOutdoorsRva, {0x8A, 0x05, 0xAA, 0x12, 0x85, 0x06, 0x24, 0x40, 0xC0, 0xE8, 0x06, 0xC3}, 12},
    {kEntityRva, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x96, 0xCC, 0xC7, 0xFF, 0x48, 0x85, 0xC0}, 13},
    {0xE43A8E, {0xC7, 0x05, 0x18, 0x57, 0xA7, 0x05, 0x03, 0x00, 0x00, 0x00}, 10},  // state = 3
    {0xE43B50, {0xC7, 0x05, 0x26, 0xB1, 0xA7, 0x05, 0x00, 0x00, 0x80, 0x3F}, 10},  // faded in = 1.0
    {0xE43BE3, {0x48, 0x89, 0x0D, 0xB6, 0x48, 0x81, 0x06}, 7},                     // the record's first field
};
const Expect kExpectView[] = {
    {kSetUpRva, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xC8, 0x03, 0x00, 0x00}, 15},
    {0x1336FDC, {0x48, 0xC7, 0x05, 0x59, 0x0E, 0x1F, 0x07, 0x00, 0x00, 0x00, 0x00}, 11},  // no mirrored camera yet
    {0x1337B00, {0x48, 0x89, 0x3D, 0x39, 0x03, 0x1F, 0x07}, 7},                            // this one is it
    {0x1337A00, {0xC5, 0xFA, 0x10, 0x86, 0xF0, 0x06, 0x00, 0x00, 0xC5, 0xFA, 0x10, 0x8E, 0xF4, 0x06, 0x00, 0x00}, 16},  // near and far
    {kSidesRva, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xB8, 0x01, 0x00, 0x00}, 12},
    {0x329BFE8, {0xC5, 0xF8, 0x29, 0x86, 0x20, 0x06, 0x00, 0x00, 0x48, 0x81, 0xC4, 0xB8, 0x01, 0x00, 0x00}, 15},  // the plane of the glass
    {kCameraRva, {0x48, 0x83, 0xEC, 0x58, 0xC5, 0x78, 0x29, 0x54, 0x24, 0x40, 0xC5, 0x78, 0x29, 0x4C, 0x24, 0x30}, 16},
    {kLensRva, {0x56, 0x48, 0x83, 0xEC, 0x30, 0xC5, 0xF8, 0x29, 0x74, 0x24, 0x20, 0xC5, 0xFA, 0x10, 0x44, 0x24, 0x60}, 17},
    {kShiftRva, {0x80, 0xB9, 0x14, 0x07, 0x00, 0x00, 0x01, 0x75, 0x17, 0xC4, 0xE3, 0x71, 0x21, 0xC2, 0x10}, 15},
    {kRaysRva, {0xC5, 0xFB, 0x10, 0x0A, 0xC5, 0xFB, 0x10, 0x52, 0x08, 0xC5, 0xF8, 0x28, 0x01, 0x48, 0x8B, 0x44, 0x24, 0x28}, 18},
    {kOriginRva, {0xC5, 0xF9, 0x6F, 0x05, 0x88, 0x1E, 0x10, 0x05, 0xC5, 0xF9, 0x69, 0xC8, 0xC5, 0xF1, 0x72, 0xE1, 0x10}, 17},
    {0x25E7410, {0xC5, 0xF8, 0x28, 0x01, 0x8B, 0x05, 0xF6, 0x98, 0xC2, 0x07, 0x48, 0x8D, 0x15, 0x3F, 0x12, 0x07, 0x05}, 17},  // the shaders' table and which of its rows
    {0x25E7421, {0x48, 0x8D, 0x04, 0x40, 0x48, 0xC1, 0xE0, 0x07, 0xC5, 0xF8, 0x29, 0x04}, 12},                                 // 0x180 bytes each
};
// What the holding relies on. Nothing of it is detoured or called, it is only read: but a camera read from the wrong place would move the glass.
const Expect kExpectHold[] = {
    {0x13370A1, {0xE8, 0x9A, 0xE7, 0x31, 0xFF}, 5},                                  // the set-up: call game+0x655840
    {0x655848, {0xE8, 0x63, 0xBA, 0xB7, 0x04}, 5},                                   // which calls game+0x51D12B0
    {0x51D12B8, {0x48, 0x8B, 0x89, 0x68, 0x07, 0x00, 0x00, 0x48, 0x85, 0xC9, 0x74, 0x1F}, 12},  // the view of the phase: the pointer at +0x768, may be none
    {0x51D12C4, {0xE8, 0xD7, 0xAC, 0xC6, 0xFF}, 5},                                  // its camera: call game+0x4E3BFA0
    {0x4E3BFA0, {0x48, 0x8D, 0x41, 0x10, 0xC3}, 5},                                  // the pointer plus 0x10
    {0x51D12CD, {0x41, 0xB8, 0x30, 0x07, 0x00, 0x00}, 6},                            // 0x730 bytes of it are the phase's camera
    {0x4FA33B2, {0xC5, 0x78, 0x29, 0x91, 0xC0, 0x00, 0x00, 0x00, 0xC5, 0xF8, 0x29, 0xA9, 0xD0, 0x00, 0x00, 0x00}, 16},  // a camera's right and up
    {0x4FA33C2, {0xC5, 0xF8, 0x29, 0x99, 0xE0, 0x00, 0x00, 0x00}, 8},                // its back
    {0x4FA33D0, {0xC5, 0xF8, 0x29, 0x89, 0xF0, 0x00, 0x00, 0x00}, 8},                // its place
    {0x65585E, {0xC5, 0xF8, 0x28, 0x80, 0xF0, 0x00, 0x00, 0x00}, 8},                 // the place is read from there
    {0x65586E, {0xC5, 0xF0, 0x57, 0x88, 0xE0, 0x00, 0x00, 0x00}, 8},                 // and forward is minus the back
    {0x51D1650, {0xC5, 0xFA, 0x11, 0x86, 0xF4, 0x06, 0x00, 0x00}, 8},                // the tangent of half the view, up
    {0x51D1665, {0xC5, 0xFA, 0x11, 0x86, 0xF0, 0x06, 0x00, 0x00}, 8},                // and across
};

using Find = void (*)();
using Outdoors = uint8_t (*)();
using ToEntity = uint8_t* (*)(const VincoRef*);
using SetUp = void (*)(uint8_t*);
using Sides = void (*)(uint8_t*, uint8_t*);
Find g_find = nullptr;
Outdoors g_outdoors = nullptr;
SetUp g_setUp = nullptr;
Sides g_sides = nullptr;
uint8_t* g_base = nullptr;
int g_made = 0;  // 0 not tried, 1 in place, -1 refused for this run
std::atomic<bool> g_wanted{false};  // on: a plugin asks for a mirror. Every detour does nothing of its own without it

SRWLOCK g_lock = SRWLOCK_INIT;
const uint8_t* g_glass = nullptr;  // the object, as the script thread found it
float g_corner[4][3];              // its glass in its own frame
ULONGLONG g_at = 0;                // when the plugin last asked
const uint8_t* g_on = nullptr;     // a camera of its own: what it is mounted on (none: a mirror), and how
vhmirror::Rear g_view;
ULONGLONG g_viewAt = 0;
int g_viewMade = 0;                // 0 not tried, 1 possible, -1 not with this game file
std::atomic<bool> g_live{false};   // the record holds our mirror in this frame
std::atomic<bool> g_own{false};    // and the camera in it is not the mirrored one
std::atomic<uint32_t> g_views{0};
std::atomic<uint32_t> g_frames{0}, g_drawn{0}, g_games{0}, g_faults{0};

// Held by the camera of the picture. The wish is the script's, said anew at every tick; the detour of the set-up reads it.
std::atomic<bool> g_holdWanted{false};  // on: a plugin asks for it. Without it the detour does nothing more than before
bool g_setUpOn = false;                 // the set-up's detour is in place
int g_holdMade = 0;                     // 0 not tried, 1 the game file is as it was read, -1 not in this run
uint8_t* g_holdGlass = nullptr;         // under g_lock, as are the next three
const uint8_t* g_holdCar = nullptr;
vhmirror::HoldAsk g_holdAsk;
ULONGLONG g_holdAt = 0;
std::atomic<uint32_t> g_holdFaults{0};
std::atomic<ULONGLONG> g_heldAt{0};     // when a picture last had it held
SRWLOCK g_tallyLock = SRWLOCK_INIT;
vhmirror::HoldTally g_tally;            // under g_tallyLock, as are the next four
uint32_t g_holdWhy[4] = {};
float g_holdLens[2] = {}, g_holdMs = 0.f, g_holdMsMost = 0.f;
double g_perTick = 0.0;                 // milliseconds for a tick of the clock that counts them

// An object's matrix: right, forward, up, and its place as metres within a 32 m tile plus the tile's two numbers.
void where(const uint8_t* object, float (&m)[3][4], float (&at)[4]) {
    int16_t tile[2];
    memcpy(m, object + 0x40, sizeof(m)), memcpy(at, object + 0x70, sizeof(at)), memcpy(tile, object + 0x7C, sizeof(tile));
    at[0] += 32.f * tile[0], at[1] += 32.f * tile[1];
}
bool put() {
    float local[4][3];
    const uint8_t* glass;
    AcquireSRWLockShared(&g_lock);
    glass = GetTickCount64() - g_at < 250 ? g_glass : nullptr;
    const bool reflection = !g_on || GetTickCount64() - g_viewAt >= 250;
    memcpy(local, g_corner, sizeof(local));
    ReleaseSRWLockShared(&g_lock);
    if (!glass) return false;
    Record* const r = reinterpret_cast<Record*>(g_base + kRecordRva);
    if (r->name != kNone) return g_games.fetch_add(1), false;  // a mirror of the game's own is in view
    float m[3][4], at[4];
    where(glass, m, at);
    Record mine{};
    if (!vhmirror::place(m, at, local, mine)) return false;
    // Picture points for each point on the screen. The game gives a mirror that asks for nothing else 0.75 and multiplies it by its
    // graphics setting; what comes out is cut off at the size of the target (read in the set-up at game+0x1336F70), so 1 cannot
    // write beyond it. It counts for our record alone: every mirror of the game's own brings its own number.
    mine.scale = reflection ? 1.f : 0.75f;
    mine.name = kOurs;
    mine.flags = 0x300;  // the scan then takes in as much as it does for the game's larger mirrors
    mine.visible = 1;
    *r = mine;
    *reinterpret_cast<int32_t*>(g_base + kStateRva) = 3;
    *reinterpret_cast<float*>(g_base + kFadeRva) = 1.f;
    g_frames.fetch_add(1);
    return true;
}
void findDetour() {
    g_find();
    bool live = false;
    if (g_wanted.load(std::memory_order_relaxed) && g_faults.load(std::memory_order_relaxed) < kMostFaults) {
        __try {
            live = put();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_faults.fetch_add(1);
        }
    }
    g_live.store(live, std::memory_order_relaxed);
}
uint8_t outdoorsDetour() {
    const uint8_t own = g_outdoors();
    return g_live.load(std::memory_order_relaxed) ? 1 : own;
}
// The camera of our own in the place of the mirrored one. PHASE: the game's mirror phase, its camera 0x20 into it.
bool view(uint8_t* phase) {
    vhmirror::Rear c;
    AcquireSRWLockShared(&g_lock);
    const uint8_t* const on = GetTickCount64() - g_viewAt < 250 ? g_on : nullptr;
    c = g_view;
    ReleaseSRWLockShared(&g_lock);
    uint8_t* const cam = phase + 0x20;
    if (!on || *reinterpret_cast<uint8_t**>(g_base + kDrawnRva) != cam || cam[0x714] != 1) return false;
    float m[3][4], at[4];
    where(on, m, at);
    alignas(32) float world[4][4];
    if (!vhmirror::aim(m, at, c, world)) return false;
    const auto num = [&](size_t o) -> float& { return *reinterpret_cast<float*>(cam + o); };
    const float wasX = num(0x6F0), wasY = num(0x6F4), near_ = num(0x6D0), far_ = num(0x6D4);
    if (!(near_ > 0.f && far_ > near_ && wasX > 0.f && wasY > 0.f)) return false;
    const uint32_t row = *reinterpret_cast<const uint32_t*>(g_base + kShaderNowRva);
    if (row > 1) return false;  // the table has two
    // Camera, lens, no shift to the side: in the game's own order.
    reinterpret_cast<void (*)(uint8_t*, const float*, const float*)>(g_base + kCameraRva)(cam, world[0], world[0]);
    reinterpret_cast<void (*)(uint8_t*, float, float, float, float, uint8_t)>(g_base + kLensRva)(cam, 114.591553f * std::atan(c.ty), c.tx / c.ty, near_, far_, 0);
    reinterpret_cast<void (*)(uint8_t*, float, float)>(g_base + kShiftRva)(cam, 0.f, 0.f);
    // What the shaders are told about this camera. Where the glass is on the screen stays as the game reckoned it.
    float* const s = reinterpret_cast<float*>(g_base + kShaderRva + row * 0x180);
    alignas(16) float origin[4];
    reinterpret_cast<void (*)(float*)>(g_base + kOriginRva)(origin);
    for (int k = 0; k < 3; ++k) s[k] = world[3][k] - origin[k];
    const float shiftX = num(0x6F8) + num(0x708), shiftY = num(0x6FC) + num(0x70C), tx = num(0x6F0), ty = num(0x6F4), deep = far_ / (far_ - near_);
    alignas(16) const float lens[4] = {shiftX, shiftY, tx, ty};
    alignas(16) float ray[3][4];
    reinterpret_cast<void (*)(const uint8_t*, const float*, float*, float*, float*)>(g_base + kRaysRva)(cam + 0xC0, lens, ray[0], ray[1], ray[2]);
    memcpy(s + 0x10, ray, sizeof(ray));                                                   // +0x40 the picture's corners in the world
    const float partX = s[0x1C] * -2.f * wasX, partY = s[0x1D] * 2.f * wasY;              // how much of its target the picture fills
    s[0x1C] = partX / (-2.f * tx), s[0x1D] = partY / (2.f * ty);                          // +0x70 a direction's place in it
    s[0x1E] = 0.5f - 0.5f * partX * shiftX, s[0x1F] = 0.5f + 0.5f * partY * shiftY;
    memcpy(s + 0x20, world, sizeof(world));                                               // +0x80 the camera
    memcpy(s + 0x30, cam + 0x40, 64);                                                     // +0xC0 and its inverse
    const float depth[4] = {tx, ty, -near_ * deep, -deep};
    memcpy(s + 0x40, depth, sizeof(depth)), memcpy(s + 0x44, lens, sizeof(lens));         // +0x100, +0x110
    s[0x57] = s[0x5B] = s[0x5F] = 1e5f;                                                   // +0x15C, +0x16C, +0x17C: nothing is cut away at the glass
    reinterpret_cast<Record*>(g_base + kRecordRva)->plane[3] = 1e5f;                       // the same for effects that ask the record
    g_views.fetch_add(1);
    return true;
}
// An object from the tile ORIGIN: the numbers stay small, so nothing of a millimetre is lost far out on the map.
void whereFrom(const uint8_t* object, const int16_t origin[2], vhmirror::V3 axis[3], vhmirror::V3& at) {
    float m[3][4], p[3];
    int16_t tile[2];
    memcpy(m, object + 0x40, sizeof(m)), memcpy(p, object + 0x70, sizeof(p)), memcpy(tile, object + 0x7C, sizeof(tile));
    for (int i = 0; i < 3; ++i) axis[i] = {m[i][0], m[i][1], m[i][2]};
    at = {p[0] + 32.f * static_cast<float>(tile[0] - origin[0]), p[1] + 32.f * static_cast<float>(tile[1] - origin[1]), p[2]};
}
// The glass where the camera of this picture has to see it. PHASE: the game's mirror phase, before its own set-up has run.
void pin(const uint8_t* phase) {
    using namespace vhmirror;
    LARGE_INTEGER began, ended;
    QueryPerformanceCounter(&began);
    AcquireSRWLockShared(&g_lock);
    const bool fresh = GetTickCount64() - g_holdAt < 250;
    uint8_t* const glass = fresh ? g_holdGlass : nullptr;
    const uint8_t* const car = fresh ? g_holdCar : nullptr;
    const HoldAsk ask = g_holdAsk;
    ReleaseSRWLockShared(&g_lock);
    if (!glass || !car) return;
    HoldSays says = HoldSays::noView;
    float aside = 0.f, down = 0.f, deep = 0.f, lens[2] = {};
    if (const uint8_t* const view = *reinterpret_cast<const uint8_t* const*>(phase + 0x768)) {
        const uint8_t* const cam = view + 0x10;
        int16_t tile[2];
        memcpy(tile, glass + 0x7C, sizeof(tile));
        float c[4][4];
        memcpy(c, cam + 0xC0, sizeof(c)), memcpy(lens, cam + 0x6F0, sizeof(lens));
        const V3 rows[3] = {{c[0][0], c[0][1], c[0][2]}, {c[1][0], c[1][1], c[1][2]}, {c[2][0], c[2][1], c[2][2]}};
        const V3 eye = {c[3][0] - 32.f * static_cast<float>(tile[0]), c[3][1] - 32.f * static_cast<float>(tile[1]), c[3][2]};
        Follow::Car stands;
        Held is, to;
        whereFrom(car, tile, stands.axis, stands.at), whereFrom(glass, tile, is.axis, is.at);
        says = vhmirror::hold(ask, rows, eye, lens[0], lens[1], stands, is, to, aside, down, deep);
        if (says == HoldSays::held && !ask.measure) {
            float m[3][4];
            memcpy(m, glass + 0x40, sizeof(m));  // the fourth number of each row stays the game's
            for (int i = 0; i < 3; ++i) m[i][0] = to.axis[i].x, m[i][1] = to.axis[i].y, m[i][2] = to.axis[i].z;
            const float at[3] = {to.at.x, to.at.y, to.at.z};
            memcpy(glass + 0x40, m, sizeof(m)), memcpy(glass + 0x70, at, sizeof(at));
        }
        if (says == HoldSays::held) g_heldAt.store(GetTickCount64(), std::memory_order_relaxed);
    }
    QueryPerformanceCounter(&ended);
    AcquireSRWLockExclusive(&g_tallyLock);
    if (says == HoldSays::held) g_tally.saw(aside, down, deep);
    else ++g_tally.left, ++g_holdWhy[static_cast<int>(says) - 1];
    if (lens[0] > 0.f && lens[1] > 0.f) g_holdLens[0] = 0.5f / lens[0], g_holdLens[1] = 0.5f / lens[1];
    const float ms = static_cast<float>(static_cast<double>(ended.QuadPart - began.QuadPart) * g_perTick);
    g_holdMs += ms, g_holdMsMost = std::max(g_holdMsMost, ms);
    ReleaseSRWLockExclusive(&g_tallyLock);
}
void setUpDetour(uint8_t* phase) {
    if (g_holdWanted.load(std::memory_order_relaxed) && g_holdFaults.load(std::memory_order_relaxed) < kMostFaults) {
        Fault fault;
        __try {
            pin(phase);
        } __except (keepFault(GetExceptionInformation(), &fault)) {
            afterFault(fault);
            g_holdFaults.fetch_add(1);
        }
    }
    g_setUp(phase);
    bool own = false;
    if (g_live.load(std::memory_order_relaxed) && g_faults.load(std::memory_order_relaxed) < kMostFaults) {
        Fault fault;
        __try {
            own = view(phase);
        } __except (keepFault(GetExceptionInformation(), &fault)) {
            g_faults.fetch_add(1);
        }
        afterFault(fault);  // view() calls the game's own camera functions
    }
    g_own.store(own, std::memory_order_relaxed);
}
// OUT holds eight sides, the camera's four and four through the edges of the glass: 0x40 bytes each, every number of them
// spread over 0x10 bytes from 0x90 on, their sizes from 0x290 on, and at 0x620 the plane of the glass.
void sidesDetour(uint8_t* phase, uint8_t* out) {
    g_sides(phase, out);
    if (!g_own.load(std::memory_order_relaxed)) return;
    __try {
        memcpy(out + 0x40, out, 0x40), memcpy(out + 0x190, out + 0x90, 0x100), memcpy(out + 0x350, out + 0x290, 0xC0);
        *reinterpret_cast<float*>(out + 0x62C) = 1e5f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faults.fetch_add(1);
    }
}
bool same(const Expect& e) {
    uint8_t is[sizeof(e.bytes)];
    if (readMemory(g_base + e.rva, is, e.count) && memcmp(is, e.bytes, e.count) == 0) return true;
    say("mirror: other bytes at game+0x%llX", static_cast<unsigned long long>(e.rva));
    return false;
}
template <class F>
bool prepare(const char* name, uintptr_t rva, F replacement, F& original) {
    Place p{};
    p.name = name;
    p.target = g_base + rva;
    p.replacement = reinterpret_cast<void*>(replacement);
    p.original = reinterpret_cast<void**>(&original);
    return detours().prepare(p);
}
bool place() {
    if (g_made) return g_made == 1;
    g_made = g_viewMade = -1;
    g_base = gameBase();
    if (!g_base || !knownBuild()) {
        say("mirror: not the game build the addresses were read from, nothing changed");
        return false;
    }
    for (const Expect& e : kExpect)
        if (!same(e)) return false;
    // The camera of its own is an extra: without it the mirror still works.
    bool own = true;
    for (const Expect& e : kExpectView) own = own && same(e);
    Detours& d = detours();
    const auto isOn = [&](uintptr_t rva) { return d.isOn(g_base + rva); };
    bool on = prepare("mirror search", kFindRva, &findDetour, g_find) && prepare("mirror outdoors", kOutdoorsRva, &outdoorsDetour, g_outdoors);
    own = on && own && prepare("mirror camera", kSetUpRva, &setUpDetour, g_setUp) && prepare("mirror sides", kSidesRva, &sidesDetour, g_sides);
    if (on) {
        d.wish(g_base + kFindRva, true), d.wish(g_base + kOutdoorsRva, true);
        if (own) d.wish(g_base + kSetUpRva, true), d.wish(g_base + kSidesRva, true);
        d.commit();
        on = isOn(kFindRva) && isOn(kOutdoorsRva);
        own = on && own && isOn(kSetUpRva) && isOn(kSidesRva);
    }
    if (on) g_made = 1;
    if (own) g_viewMade = 1;
    g_setUpOn = on && isOn(kSetUpRva);
    say("mirror: %s", !on ? "cannot be used in this run" : own ? "in place, with a camera of its own" : "in place, without a camera of its own");
    return on;
}
bool some(const VincoRef* ref) { return ref && (ref->a | ref->b) != 0; }
// Faults in a row while finding the object of the glass, and what the camera is mounted on. Each counts for itself: both are asked for in
// the same tick, and a good answer of the one says nothing about the other.
uint32_t g_glassFaults = 0, g_viewFaults = 0;
const uint8_t* entityOf(const VincoRef* ref, uint32_t& faults) {  // script thread
    const uint32_t depth = lockDepth();
    Fault fault;
    __try {
        const uint8_t* const at = reinterpret_cast<ToEntity>(g_base + kEntityRva)(ref);
        faults = 0;
        return at;
    } __except (keepFault(GetExceptionInformation(), &fault)) {
    }
    afterFault(fault);
    giveLockBack(depth, "mirror: finding the object");
    ++faults;
    return nullptr;
}
bool drawnLast() {
    __try {
        return *reinterpret_cast<const uint64_t*>(g_base + kDrawnRva) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
constexpr int kSaidMost = 6;  // on and off are said so often in a run: it goes off with every menu
int g_holdSaid = 0;
void holdOff() {
    if (!g_holdWanted.exchange(false)) return;
    AcquireSRWLockExclusive(&g_lock);
    g_holdGlass = nullptr, g_holdCar = nullptr, g_holdAt = 0;
    ReleaseSRWLockExclusive(&g_lock);
    if (g_holdSaid < kSaidMost) say("mirror: the glass is not held by the picture's camera any more");
}
// The plugin's wish in the words of mirror_math.h. False: numbers that are none.
bool askOf(const VincoMirrorHold& h, vhmirror::HoldAsk& a) {
    const float all[] = {h.lo[0], h.lo[1], h.lo[2], h.hi[0], h.hi[1], h.hi[2], h.lean, h.cx, h.cy, h.width, h.top[0], h.top[1], h.top[2], h.lensX, h.lensY};
    for (const float f : all)
        if (!std::isfinite(f)) return false;
    if (h.out < 0 || h.out > 2 || h.along < 0 || h.along > 2 || h.up < 0 || h.up > 2 || h.out == h.along || h.out == h.up || h.along == h.up) return false;
    for (int i = 0; i < 3; ++i) {
        if (!(h.hi[i] >= h.lo[i]) || h.hi[i] - h.lo[i] > 12.f || std::fabs(h.lo[i]) > 12.f) return false;
        a.box.lo[i] = h.lo[i], a.box.hi[i] = h.hi[i];
    }
    a.box.out = h.out, a.box.along = h.along, a.box.up = h.up, a.box.turned = h.turned != 0, a.box.flip = h.flip != 0, a.box.lean = h.lean;
    if (!(a.box.hi[a.box.along] - a.box.lo[a.box.along] > 0.05f) || !(a.box.hi[a.box.up] - a.box.lo[a.box.up] > 0.02f) || std::fabs(h.lean) > 2.f) return false;
    if (!(h.cx > -0.5f && h.cx < 1.5f && h.cy > -0.5f && h.cy < 1.5f && h.width > 0.01f && h.width < 1.f)) return false;
    float top[3] = {h.top[0], h.top[1], h.top[2]};
    if (!vhmirror::unit(top) || h.lensX < 0.f || h.lensY < 0.f) return false;
    a.cx = h.cx, a.cy = h.cy, a.width = h.width, a.top = {top[0], top[1], top[2]}, a.lensX = h.lensX, a.lensY = h.lensY, a.measure = h.measure != 0;
    return true;
}
uint32_t g_holdGlassFaults = 0, g_holdCarFaults = 0;  // script thread, in a row
}  // namespace

int hold(const VincoRef* glassRef, const VincoRef* carRef, const VincoMirrorHold* how, VincoMirrorHeld* out) {
    if (out) {
        *out = {};
        AcquireSRWLockShared(&g_tallyLock);
        const vhmirror::HoldTally t = g_tally;
        out->held = t.held, out->left = t.left, out->aside = t.aside, out->down = t.down, out->most = t.most, out->deepMost = t.deepMost;
        if (t.held) out->mean = static_cast<float>(t.sum / t.held), out->deep = static_cast<float>(t.deep / t.held);
        memcpy(out->why, g_holdWhy, sizeof(out->why)), out->ms = g_holdMs, out->msMost = g_holdMsMost, out->lensX = g_holdLens[0], out->lensY = g_holdLens[1];
        ReleaseSRWLockShared(&g_tallyLock);
        out->faults = g_holdFaults.load();
    }
    if (!how || !some(glassRef) || !some(carRef)) return holdOff(), 0;
    if (g_holdMade < 0 || !place() || !g_setUpOn) return holdOff(), -1;
    if (!g_holdMade) {
        g_holdMade = 1;
        for (const Expect& e : kExpectHold)
            if (!same(e)) g_holdMade = -1;
        LARGE_INTEGER hz;
        QueryPerformanceFrequency(&hz);
        g_perTick = hz.QuadPart > 0 ? 1000.0 / static_cast<double>(hz.QuadPart) : 0.0;
        say("mirror: holding the glass by the picture's camera: %s", g_holdMade == 1 ? "possible" : "not with this game file");
        if (g_holdMade < 0) return -1;
    }
    const auto never = [](const char* why) {
        g_holdMade = -1;
        say("mirror: %u faults in a row %s, so the glass is not held by the picture's camera in this run", kMostFaults, why);
        return holdOff(), -1;
    };
    if (g_holdFaults.load() >= kMostFaults) return never("while holding it");
    vhmirror::HoldAsk ask;
    if (!askOf(*how, ask)) return holdOff(), 0;
    const uint8_t* const glass = entityOf(glassRef, g_holdGlassFaults);
    const uint8_t* const car = glass ? entityOf(carRef, g_holdCarFaults) : nullptr;
    if (g_holdGlassFaults >= kMostFaults || g_holdCarFaults >= kMostFaults) return never("while finding the glass or the car");
    if (!glass || !car || glass == car) return holdOff(), 0;
    AcquireSRWLockExclusive(&g_lock);
    g_holdGlass = const_cast<uint8_t*>(glass), g_holdCar = car, g_holdAsk = ask, g_holdAt = GetTickCount64();
    ReleaseSRWLockExclusive(&g_lock);
    if (!g_holdWanted.exchange(true) && ++g_holdSaid <= kSaidMost) say("mirror: the glass is held by the picture's camera%s", g_holdSaid == kSaidMost ? " (not said again in this run)" : "");
    return GetTickCount64() - g_heldAt.load() < 250 ? 2 : 1;
}
void off() {
    const bool was = g_wanted.exchange(false);
    g_live.store(false), g_own.store(false);
    AcquireSRWLockExclusive(&g_lock);
    g_glass = nullptr, g_at = 0, g_on = nullptr, g_viewAt = 0;
    ReleaseSRWLockExclusive(&g_lock);
    if (was) say("mirror: off");
}
int glass(const VincoRef* ref, const float* corners, uint32_t* counts) {
    if (!corners || !place()) return -1;
    if (counts) counts[0] = g_frames.load(), counts[1] = g_drawn.load(), counts[2] = g_games.load(), counts[3] = g_faults.load();
    if (g_faults.load() >= kMostFaults) return off(), -1;
    const uint8_t* const at = some(ref) ? entityOf(ref, g_glassFaults) : nullptr;
    if (g_glassFaults >= kMostFaults && g_faults.exchange(kMostFaults) < kMostFaults)
        say("mirror: %u faults in a row while finding its object, so there is none in this run", kMostFaults);
    if (!at) return 0;
    AcquireSRWLockExclusive(&g_lock);
    g_glass = at, g_at = GetTickCount64();
    memcpy(g_corner, corners, sizeof(g_corner));
    ReleaseSRWLockExclusive(&g_lock);
    if (!g_wanted.exchange(true)) say("mirror: on");
    const bool live = g_live.load();
    if (live && drawnLast()) g_drawn.fetch_add(1);
    return live ? 2 : 1;
}
int view(const VincoRef* on, const float* v, uint32_t* count) {
    if (count) *count = g_views.load();
    const uint8_t* const at = v && some(on) && place() && g_viewMade == 1 && g_faults.load() < kMostFaults ? entityOf(on, g_viewFaults) : nullptr;
    if (g_viewFaults >= kMostFaults && g_viewMade == 1) {  // the mirror itself goes on
        g_viewMade = -1;
        say("mirror: %u faults in a row while finding what the camera is mounted on, so it has no camera of its own in this run", kMostFaults);
    }
    vhmirror::Rear c;
    bool good = at != nullptr;
    for (int i = 0; good && i < 11; ++i) good = std::isfinite(v[i]);
    if (good) {
        c = {{v[0], v[1], v[2]}, vhmirror::unit(vhmirror::V3{v[3], v[4], v[5]}), vhmirror::unit(vhmirror::V3{v[6], v[7], v[8]}), v[9], v[10]};
        good = c.tx > 0.05f && c.tx < 6.f && c.ty > 0.05f && c.ty < 6.f;
    }
    AcquireSRWLockExclusive(&g_lock);
    g_on = good ? at : nullptr, g_view = c, g_viewAt = good ? GetTickCount64() : 0;
    ReleaseSRWLockExclusive(&g_lock);
    if (!v) return 0;
    return !good ? -1 : g_own.load() ? 2 : 1;
}
void resetAfterPlugin() {
    off(), holdOff();
    for (auto* n : {&g_views, &g_frames, &g_drawn, &g_games}) n->store(0);  // the faults stay: hands off means for the whole run
    AcquireSRWLockExclusive(&g_tallyLock);
    g_tally = {}, g_holdMs = g_holdMsMost = 0.f;
    for (uint32_t& n : g_holdWhy) n = 0;
    ReleaseSRWLockExclusive(&g_tallyLock);
}

}  // namespace vinco::mirror
