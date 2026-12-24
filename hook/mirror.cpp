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
// Build 1.0.2.1 only, found by reading the game file; the bytes at every address are compared before anything is
// detoured. Whose finding the number of the phase is stands in the credits.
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
    memcpy(local, g_corner, sizeof(local));
    ReleaseSRWLockShared(&g_lock);
    if (!glass) return false;
    Record* const r = reinterpret_cast<Record*>(g_base + kRecordRva);
    if (r->name != kNone) return g_games.fetch_add(1), false;  // a mirror of the game's own is in view
    float m[3][4], at[4];
    where(glass, m, at);
    Record mine{};
    if (!vhmirror::place(m, at, local, mine)) return false;
    mine.scale = 0.75f;  // what the game gives a mirror that asks for nothing else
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
void setUpDetour(uint8_t* phase) {
    g_setUp(phase);
    bool own = false;
    if (g_live.load(std::memory_order_relaxed) && g_faults.load(std::memory_order_relaxed) < kMostFaults) {
        __try {
            own = view(phase);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_faults.fetch_add(1);
        }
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
    say("mirror: %s", !on ? "cannot be used in this run" : own ? "in place, with a camera of its own" : "in place, without a camera of its own");
    return on;
}
bool some(const VincoRef* ref) { return ref && (ref->a | ref->b) != 0; }
// Faults in a row while finding the object of the glass, and what the camera is mounted on. Each counts for itself: both are asked for in
// the same tick, and a good answer of the one says nothing about the other.
uint32_t g_glassFaults = 0, g_viewFaults = 0;
const uint8_t* entityOf(const VincoRef* ref, uint32_t& faults) {  // script thread
    const uint32_t depth = lockDepth();
    __try {
        const uint8_t* const at = reinterpret_cast<ToEntity>(g_base + kEntityRva)(ref);
        faults = 0;
        return at;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        giveLockBack(depth, "mirror: finding the object");
        ++faults;
        return nullptr;
    }
}
bool drawnLast() {
    __try {
        return *reinterpret_cast<const uint64_t*>(g_base + kDrawnRva) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}  // namespace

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
    off();
    for (auto* n : {&g_views, &g_frames, &g_drawn, &g_games}) n->store(0);  // the faults stay: hands off means for the whole run
}

}  // namespace vinco::mirror
