// Fast run, running inside buildings, the teleport that waits for the ground, and health that comes back, against a made-up world:
// natives that keep a runner, a landscape that loads late, and lakes.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../menu/features/moving.h"
#include "../menu/game/image.h"
#include "../menu/host.h"
#include "../menu/landmarks.h"
#include "../menu/mission_starts.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace move = vinco::moving;
using vinco::Outcome;

namespace {

VincoHook g_table;
constexpr Entity kYou{1, 0x100}, kCar{2, 0x200}, kOther{3, 0x300};

struct World {
    // the menu's side
    Ped you = kYou;
    Vehicle car{};
    host::OwnRows rows;
    bool flying = false, menu = false, playing = true;
    std::map<int, bool> keys;
    std::string notes, log;
    int remembered = 0;  // how often "back to where you were" was told a place
    Vector3 back;
    // the game's side
    uint64_t now = 0;
    std::map<uint64_t, Vector3> places{{kYou.b, {0, 0, 1}}, {kCar.b, {0, 0, 1}}, {kOther.b, {9, 9, 1}}};
    std::map<uint64_t, bool> still, gone, flag, wet;
    std::map<uint64_t, Vector3> speed;
    std::map<uint64_t, float> low, high;
    std::map<uint64_t, bool> missing;  // natives this build does not have
    std::map<uint64_t, bool> states;   // yes/no natives about you
    std::function<bool(float, float, float*)> ground = [](float, float, float* z) { return *z = 5.f, true; };
    std::function<bool(float, float, float*)> water = [](float, float, float*) { return false; };
    uint64_t solidAfter = 0;  // collision round you is there from this moment on
    int groundAsked = 0, mostAsked = 0;
    std::vector<Vector3> groundPlaces, holds;  // where ground was asked for, and where you were put
    std::vector<float> waterFrom;              // the heights water was asked from
    float waterReach = 1000.f;                 // it finds nothing that lies further below
    Vector3 requested;                         // the last request for collision
    float jolt = 0;                            // the speed upwards that being put somewhere leaves behind
    int frozen = 0, freed = 0;                 // how often something was made still, and let go
    bool waypoint = false, crooked = false, flagTaken = true;
    std::vector<Vector3> roads;                // the middles of the streets
    float roadHeading = 0;
    std::function<bool(const Vector3&, Vector3*)> pavement = [](const Vector3&, Vector3*) { return false; };
    int roadAsked = 0;
    Vector3 way;
    int interior = 0, health = 100, most = 200, healthSet = 0;
    float rate = 0, stickX = 0, stickY = 0;  // the left stick, as the hook tells it
    Vector3 force;
    int forces = 0, velocities = 0;
} g;

float number(uint64_t cell) {
    float f;
    std::memcpy(&f, &cell, 4);
    return f;
}
Vector3 vector(const uint64_t* c) {
    Vector3 v;
    std::memcpy(&v, c, 12);
    return v;
}
void give(uint64_t* result, const Vector3& v) { std::memcpy(result, &v, 12); }

constexpr uint64_t kSprinting = 0xD3F03E97A81BA832ull, kRunning = 0xE890D75D3AD79003ull, kWalking = 0xD464F8E521B3E7B4ull, kAir = 0xB68DFF497791C813ull,
                   kRagdoll = 0xA7E3A4AAB81B1688ull, kSwims = 0xED6A4B3D621CD89Cull, kClimbs = 0xB74019DCAC1734B0ull, kVaults = 0x0A8CF4A1EE838F2Eull,
                   kDives = 0x901064EEAAD847DBull, kGetsUp = 0x0D0FF113D58B1E2Aull, kOnFoot = 0x4C80A64DFE011982ull, kDead = 0x18AFB44582A4E077ull,
                   kScenario = 0x7F07AEBCA854B5CFull, kAims = 0x46F61F889670BA90ull, kLower = 0x966C42A658E1B4E8ull;

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t*) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    if (g.missing.count(id)) return VINCO_CALL_UNKNOWN;
    switch (id) {
    case kSprinting: case kRunning: case kWalking: case kAir: case kRagdoll: case kSwims: case kClimbs: case kVaults: case kDives: case kGetsUp: case kOnFoot:
    case kDead: case kScenario: case kAims:
        r[0] = 0xABCD00 | (g.states[id] ? 1 : 0);  // only the lowest byte says it
        break;
    case 0xB41E31626C906982ull: case 0x26A8372BB81C7A4Full: break;
    case 0xD1F0E9882BD42914ull: r[0] = c[1] != 0 && !g.gone[c[1]]; break;
    case 0x53BB98DC221A3EDAull: r[0] = g.wet[c[1]]; break;
    case 0xA03313B33C26950Bull: r[0] = c[1] == kCar.b; break;
    case 0x6C660BB25792A0F9ull: give(r, g.places[c[1]]); break;
    case 0xA44F6468DBED263Full: give(r, {0, 1, 0}); break;
    case 0x95BE623A0D24F67Eull: give(r, g.speed[c[1]]); break;
    case 0x91692E90E3664484ull: g.speed[c[1]] = vector(c + 2), ++g.velocities; break;
    case 0x294E68AB82610485ull: g.still[c[1]] = c[2] != 0, (c[2] ? g.frozen : g.freed) += 1; break;
    case 0xA848BFF0F7C2B682ull: r[0] = 0xABCD00 | (g.still[c[1]] ? 1 : 0); break;
    case 0xCCC0F63B0EA170A2ull:
        ++g.forces, g.force = vector(c + 3);
        // you, kind 1, force, place on the body, bone 0, own directions, ..., as the game wants it
        if (c[2] != 1 || c[5] || c[6] || c[7] || !c[8] || !c[9] || !c[10] || c[11] || !c[12]) g.crooked = true;
        break;
    case 0xA89B909E4BE89767ull: r[0] = static_cast<uint64_t>(g.interior); break;
    case 0x376D4AEC811ACEE7ull: r[0] = g.flag[c[1]] && c[2] == 535; break;
    case 0x40BE3B9CE6EC01B3ull: if (c[2] == 535 && g.flagTaken) g.flag[c[1]] = c[3] != 0; break;
    case 0x213B0A1D34B279B2ull: g.high.erase(c[1]); break;
    case 0xBD882D146BFE0D2Dull: g.high[c[1]] = number(c[2]); break;
    case kLower: g.low[c[1]] = number(c[2]); break;
    case 0xE15FC0E50D632A34ull: g.low.erase(c[1]); break;
    case 0x5AF5C62EF7A407F0ull: g.rate = number(c[2]); break;
    case 0x158C3F087DC97878ull: r[0] = static_cast<uint64_t>(g.health); break;
    case 0x92E8F3C3EA28A89Full: r[0] = static_cast<uint64_t>(g.most); break;
    case 0x742054EA53D89812ull: g.health = static_cast<int>(c[2]), ++g.healthSet; break;
    case 0x9D5FCC36F5C8DF0Eull: g.requested = vector(c); break;
    case 0xAD4630A3414E9FF6ull: r[0] = g.now >= g.solidAfter; break;
    case 0x3954A11BDFD4E440ull: r[0] = g.waypoint; break;
    case 0x3C0878C4D64CF2F8ull: give(r, g.way); break;
    case 0x5D9D3FC0230C96F5ull: {
        g.crooked = g.crooked || c[2] % 16 != 0;
        const Vector3 at = vector(c);
        float h[4] = {};
        g.waterFrom.push_back(at.z);
        r[0] = g.water(at.x, at.y, &h[0]) && at.z > h[0] && at.z - h[0] < g.waterReach;  // it finds what lies below the place it is asked from
        std::memcpy(reinterpret_cast<void*>(c[2]), h, sizeof h);
        break;
    }
    case 0x34DBCCABDC3002B3ull: {
        const Vector3 from = vector(c), *best = nullptr;
        ++g.roadAsked;
        for (const Vector3& p : g.roads) if (!best || std::hypot(p.x - from.x, p.y - from.y) < std::hypot(best->x - from.x, best->y - from.y)) best = &p;
        if (best) r[0] = 1, std::memcpy(reinterpret_cast<void*>(c[2]), best, 12), std::memcpy(reinterpret_cast<void*>(c[3]), &g.roadHeading, 4);
        break;
    }
    case 0x75BE663549E37178ull: {
        Vector3 to;
        g.crooked = g.crooked || c[2] != 1 || c[3] % 16 != 0;
        if (g.pavement(vector(c), &to)) r[0] = 1, std::memcpy(reinterpret_cast<void*>(c[3]), &to, 12);
        break;
    }
    default: printf("a native the test does not know: 0x%016llX\n", static_cast<unsigned long long>(id)); return VINCO_CALL_UNKNOWN;
    }
    return VINCO_CALL_DONE;
}

}  // namespace

#include "../menu/pad_state.inc"  // the menu's own memory of the pad

namespace host {
void notify(const std::string& text) { if (!text.empty()) g.notes += text + "\n"; }
void logLine(const std::string& text) { g.log += text + "\n"; }
void tell(const vinco::Answer& answer) { notify(answer.text); }
Ped me() { return g.you; }
Entity mover() { return g.car.valid() ? g.car : g.you; }
void placeAt(Entity thing, Vector3 at) { g.places[thing.b] = at, g.speed[thing.b].z += g.jolt, g.holds.push_back(at); }
void teleport(Entity thing, Vector3 at) { ++g.remembered, g.back = g.places[thing.b], placeAt(thing, at); }
OwnRows ownRows() { return g.rows; }
bool flying() { return g.flying; }
bool playing() { return g.playing; }
bool menuOpen() { return g.menu; }
bool keyDown(int vk) { return vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT ? false : g.keys[vk]; }
bool keyHeld(int vk) { return vhpad::is(vk) ? vhpad::held(vk) : g.keys[vk]; }
bool groundZ(Vector3 at, float* z) { return ++g.groundAsked, g.groundPlaces.push_back(at), g.ground(at.x, at.y, z); }
bool nativeExists(uint64_t id) { return !g.missing.count(id); }
}  // namespace host

namespace {

bool near2(float a, float b, float by = 0.01f) { return std::fabs(a - b) <= by; }
bool said(const char* text) { return g.notes.find(text) != std::string::npos; }
bool logged(const char* text) { return g.log.find(text) != std::string::npos; }
int count(const std::string& in, const char* what) {
    int n = 0;
    for (std::size_t at = in.find(what); at != std::string::npos; at = in.find(what, at + 1)) ++n;
    return n;
}
std::string say(float v) { return std::to_string(v); }
std::string say(const Vector3& v) { return say(v.x) + " " + say(v.y) + " " + say(v.z); }
void fresh() {
    g = World{};
    g.states[kOnFoot] = true;
    vhpad::g_held = 0;
    move::startAnew();
}

// ---- The push, against a runner ---------------------------------------------------------------------------------------
// The body goes towards "own pace plus 0.8 m/s for each unit", with the delay of a body that has weight.
struct Body {
    float own = 7.f, delay = 0.25f, speed = 7.f, most = 0.f, lastForce = 0.f;
    move::Pusher push;
    uint64_t now = 1000;
    bool wall = false, air = false;
    move::Shove step(float wanted, uint64_t ms = 16) {
        now += ms;
        const float dt = static_cast<float>(ms) / 1000.f;
        move::Runner r;
        r.own = own, r.wanted = wanted, r.velocity = {0, speed, 0}, r.front = {0, 1, 0}, r.air = air;
        const move::Shove s = push.tick(r, now, dt);
        if (s.slower) speed = s.velocity.y;
        lastForce = s.ahead;
        if (!air) speed += (own + 0.8f * s.ahead - speed) * std::min(1.f, dt / delay);
        else speed += s.ahead * dt;
        if (wall) speed = 0.f;
        most = std::max(most, speed);
        return s;
    }
    void run(float wanted, uint64_t ms, uint64_t each = 16) {
        for (uint64_t t = 0; t < ms; t += each) step(wanted, each);
    }
};
void pushing() {
    for (const float delay : {0.05f, 0.15f, 0.25f, 0.4f}) {
        Body b;
        b.delay = delay;
        b.run(17.5f, 2000);
        const std::string who = "push: a sprint times 2.5, body with a delay of " + say(delay) + " s";
        check(who + ": there within 2 s", near2(b.speed, 17.5f, 0.5f), say(b.speed));
        check(who + ": never more than 10 % too fast", b.most <= 17.5f * 1.1f, say(b.most));
        b.run(17.5f, 6000);
        check(who + ": and stays there", near2(b.speed, 17.5f, 0.2f) && b.most <= 17.5f * 1.1f, say(b.speed) + " most " + say(b.most));
    }
    for (const uint64_t each : {7ull, 33ull, 100ull}) {
        Body b;
        b.run(14.f, 3000, each);
        check("push: " + std::to_string(1000 / each) + " pictures a second", near2(b.speed, 14.f, 0.5f) && b.most <= 15.4f, say(b.speed) + " most " + say(b.most));
    }
    {
        Body b;
        b.own = 5.5f, b.speed = 5.5f;  // uphill the animation itself is slower: the correction makes up for it
        move::Runner r;
        for (int i = 0; i < 400; ++i) {
            b.now += 16;
            r.own = 7.f, r.wanted = 14.f, r.velocity = {0, b.speed, 0}, r.front = {0, 1, 0};
            b.speed += (5.5f + 0.8f * b.push.tick(r, b.now, 0.016f).ahead - b.speed) * 0.016f / 0.25f;
        }
        check("push: uphill as fast", near2(b.speed, 14.f, 0.3f), say(b.speed));
    }
    {
        Body b;
        b.run(7.f * 5.f, 4000);
        check("push: five times a sprint", near2(b.speed, 35.f, 1.f) && b.most <= 38.5f, say(b.speed) + " most " + say(b.most));
        b.run(200.f, 3000);
        check("push: never more than 70", b.lastForce <= 70.f, say(b.lastForce));
    }
    {
        Body b;
        b.step(14.f);
        const float first = b.lastForce;
        b.run(14.f, 200);
        const float half = b.lastForce;
        b.run(14.f, 216);
        check("push: fades in over 0.4 s", first < 0.6f && half > 3.f && half < 6.f && near2(b.lastForce, 8.75f, 1.f), say(first) + " " + say(half) + " " + say(b.lastForce));
        b.wall = true, b.step(14.f), b.step(14.f);
        check("push: not against a wall", b.lastForce == 0.f, say(b.lastForce));
        b.wall = false, b.speed = 7.f, b.step(14.f);
        check("push: begins anew after it", b.lastForce < 0.6f && b.lastForce > 0.f, say(b.lastForce));
    }
    {
        Body b;
        b.run(14.f, 1000);
        const auto once = [&](auto change) {
            move::Runner r;
            r.own = 7, r.wanted = 14, r.velocity = {0, 7, 0}, r.front = {0, 1, 0};
            change(r);
            Body fresh_;
            fresh_.run(14.f, 1000);
            const bool none = !fresh_.push.tick(r, fresh_.now + 16, 0.016f).any();
            r.own = 7, r.wanted = 14, r.velocity = {0, 7, 0}, r.free = true;
            return none && fresh_.push.tick(r, fresh_.now + 32, 0.016f).ahead < 0.6f;
        };
        check("push: standing pace: none, and anew", once([](move::Runner& r) { r.own = 0; }));
        check("push: nothing more wanted: none, and anew", once([](move::Runner& r) { r.wanted = 7; }));
        check("push: stopping: none, and anew", once([](move::Runner& r) { r.velocity.y = 3.4f; }));
        check("push: something else holds the body: none, and anew", once([](move::Runner& r) { r.free = false; }));
        check("push: a speed that is no number: none, and anew", once([](move::Runner& r) { r.velocity.x = std::nanf(""); }));
    }
    {
        Body b;
        b.own = 4.5f, b.speed = 4.5f;
        b.run(9.f, 1000);
        const float before = b.lastForce;
        b.own = 7.f;
        b.step(14.f);
        const float first = b.lastForce;
        b.run(14.f, 2500);
        check("push: from a run into a sprint without a jump of the force", std::fabs(first - before) < 1.5f, say(before) + " " + say(first));
        check("push: and to the new speed", near2(b.speed, 14.f, 0.4f) && b.most <= 15.4f, say(b.speed) + " most " + say(b.most));
    }
    {  // the direction: north-east while the body looks east
        move::Pusher p;
        move::Runner r;
        r.own = 7, r.wanted = 14, r.velocity = {5, 5, 0}, r.front = {1, 0, 0};
        move::Shove s;
        for (uint64_t t = 0; t < 60; ++t) s = p.tick(r, 1000 + t * 16, 0.016f);
        check("push: the way you move, in your own directions", s.ahead > 3.f && near2(s.right, -s.ahead), say(s.right) + " " + say(s.ahead));
    }
    {  // a jump
        Body b;
        b.run(14.f, 2000);
        const float ground = b.speed;
        b.air = true;
        const bool none = !b.step(14.f).any();
        b.speed = ground + 6.f;
        const move::Shove s = b.step(14.f);
        check("jump: no push in the air", none && !s.any());
        check("jump: what is faster than on the ground goes", s.slower && near2(b.speed, ground, 0.6f), say(b.speed) + " ground " + say(ground));
        move::Runner r;
        r.own = 7, r.wanted = 14, r.velocity = {0, ground + 6.f, 4.f}, r.front = {0, 1, 0}, r.air = true;
        check("jump: sideways only", near2(b.push.tick(r, b.now + 10, 0.01f).velocity.z, 4.f));
        r.free = false;
        check("jump: a ragdoll flies as the game wants", !b.push.tick(r, b.now + 20, 0.01f).slower);
        r.free = true;
        check("jump: after 0.6 s nothing is braked any more", !b.push.tick(r, b.now + 700, 0.01f).slower);
        move::Pusher never;
        check("jump: whoever was not pushed is not braked", !never.tick(r, 100, 0.01f).slower);
    }
}

// ---- On foot, with natives --------------------------------------------------------------------------------------------
uint64_t g_clock = 500000;
void walk(const move::FootRows& rows, uint64_t ms, float follow = 0.25f) {
    for (uint64_t t = 0; t < ms; t += 16) {
        g_clock += 16;
        g.force = {};
        move::tickOnFoot(g.you, rows, g_clock);
        const float own = g.states[kSprinting] ? 7.f : g.states[kRunning] ? 4.5f : g.states[kWalking] ? 1.6f : 0.f;
        Vector3& v = g.speed[g.you.b];
        v.y += (own + 0.8f * g.force.y - v.y) * 0.016f / follow;
    }
}
void fastRun() {
    fresh();
    g.states[kSprinting] = true, g.speed[kYou.b] = {0, 7, 0};
    walk({true, 2.5f, false}, 2400);
    check("fast run: no line before 2.5 s", !logged("fast run"));
    walk({true, 2.5f, false}, 400);
    check("fast run: the speed that is reached is logged", logged("fast run: sprint at x2.50 reaches 17.") && near2(g.speed[kYou.b].y, 17.5f, 0.5f), g.log);
    check("fast run: the force as the game wants it, no more than 1.15 as move rate", !g.crooked && near2(g.rate, 1.15f), say(g.rate));
    walk({true, 2.5f, false}, 6000);
    check("fast run: one line for a rate", count(g.log, "fast run") == 1);
    walk({true, 1.25f, false}, 5000);
    check("fast run: another rate, another line", logged("sprint at x1.25 reaches 8.") && count(g.log, "fast run") == 2, g.log);
    for (const uint64_t state : {kRagdoll, kSwims, kClimbs, kVaults, kDives, kGetsUp}) {
        g.states[state] = true;
        g.forces = 0;
        walk({true, 2.f, false}, 48);
        check("fast run: the body does something else", g.forces == 0);
        g.states[state] = false;
    }
    g.flying = true, g.forces = 0;
    walk({true, 2.f, false}, 48);
    check("fast run: not while flying", g.forces == 0);
    g.flying = false, g.states[kOnFoot] = false;
    walk({true, 2.f, false}, 48);
    check("fast run: not in a vehicle", g.forces == 0);
    g.states[kOnFoot] = true;
    walk({false, 2.f, false}, 48);
    check("fast run: off is off", g.forces == 0);
    g.rate = 0, g.missing[0x5AF5C62EF7A407F0ull] = true;
    walk({true, 2.f, false}, 48);
    check("fast run: a build without the move rate is pushed all the same", g.forces > 0 && g.rate == 0.f);
}
void indoors() {
    const move::FootRows on{false, 1.f, true};
    fresh();
    g.states[kWalking] = true, g.speed[kYou.b] = {0, 1.6f, 0};
    walk(on, 160);
    check("indoors: nothing outside", g.flag.empty() && g.high.empty());
    g.interior = 77;
    walk(on, 1600);
    check("indoors: the usual way of moving is on, limit 3, no lower one and no push", g.flag[kYou.b] && g.high[kYou.b] == 3.f && g.low.empty() && g.forces == 0 && logged("the usual way of moving is on"));
    g.keys[VK_SHIFT] = true;
    walk(on, 160);
    check("indoors: Shift alone does not run", g.low.empty());
    g.keys['D'] = true;
    walk(on, 480);
    check("indoors: Shift and a direction: no slower than a sprint", g.low[kYou.b] == 3.f && g.forces == 0);
    walk(on, 2500);
    check("indoors: still walking after 0.6 s: pushed to 4.5 m/s", near2(g.speed[kYou.b].y, 4.5f, 0.3f) && logged("pushed, the game kept walking"), say(g.speed[kYou.b].y));
    walk({true, 2.f, true}, 3000);
    check("indoors: times the rate of Fast run", near2(g.speed[kYou.b].y, 9.f, 0.5f), say(g.speed[kYou.b].y));
    g.states[kAims] = true, g.forces = 0;
    walk(on, 48);
    check("indoors: aiming goes slowly", g.low.empty() && g.forces == 0);
    g.states[kAims] = false;
    walk(on, 900);
    g.keys['D'] = false, g.forces = 0;
    walk(on, 48);
    check("indoors: let go: the lower limit goes, and the push", g.low.empty() && g.forces == 0);
    g.interior = 0;
    walk(on, 16);
    check("indoors: outside the flag is taken back", !g.flag[kYou.b]);

    fresh();
    g.interior = 77, g.states[kRunning] = true, g.speed[kYou.b] = {0, 4.5f, 0};
    vhpad::note(VK_GAMEPAD_A, false);
    walk(on, 160);
    check("indoors: A without the stick does not run", g.low.empty());
    g.stickX = 0.3f, g.stickY = -0.4f;
    walk(on, 1600);
    check("indoors: the pad runs, too", g.low[kYou.b] == 3.f && g.forces == 0 && logged("by the game's own running"), g.log);
    g.menu = true;
    walk(on, 16);
    check("indoors: not with the pad in the menu", g.low.empty());
    g.menu = false;
    walk(on, 32);
    move::leaveIndoors();
    check("indoors: the row goes off", g.low.empty() && !g.flag[kYou.b]);

    for (const uint64_t state : {kWalking, kRunning, kSprinting}) {  // the game may call it what it likes: the body is slow
        for (const float stuck : {1.6f, 2.2f, 3.f}) {
            fresh();
            g.interior = 77, g.states[state] = true, g.keys[VK_SHIFT] = g.keys['W'] = true;
            for (int t = 0; t < 2000; t += 16) g.speed[kYou.b] = {0, stuck, 0}, walk(on, 16);
            check("indoors: slower than 3.2 m/s is pushed, whatever the game calls it", g.forces > 60 && g.force.y > 0.f && logged("pushed, the game kept walking"), say(stuck) + " " + std::to_string(g.forces));
        }
        // The body goes 1.6 m/s by itself, the rest comes from the push.
        fresh();
        g.interior = 77, g.states[state] = true, g.keys[VK_SHIFT] = g.keys['W'] = true, g.speed[kYou.b] = {0, 1.6f, 0};
        const auto slowBody = [&](const move::FootRows& rows, uint64_t ms) {
            for (uint64_t t = 0; t < ms; t += 16) {
                const float v = g.speed[kYou.b].y;
                walk(rows, 16);
                g.speed[kYou.b].y = v + (1.6f + 0.8f * g.force.y - v) * 0.016f / 0.25f;
            }
        };
        slowBody(on, 3000);
        check("indoors: ... to 4.5 m/s", near2(g.speed[kYou.b].y, 4.5f, 0.3f), say(g.speed[kYou.b].y));
        slowBody({true, 1.5f, true}, 3000);
        check("indoors: ... times the rate of Fast run", near2(g.speed[kYou.b].y, 6.75f, 0.4f), say(g.speed[kYou.b].y));
    }
    {
        fresh();  // held up by a wall at first
        g.interior = 77, g.states[kSprinting] = true, g.keys[VK_SHIFT] = g.keys['W'] = true;
        const move::FootRows both{true, 2.f, true};
        for (int t = 0; t < 1500; t += 16) g.speed[kYou.b] = {}, walk(both, 16);
        check("indoors: a wall: no push, and none is claimed", g.forces == 0 && !logged("pushed"), g.log);
        walk(both, 6000);
        check("indoors: past the wall it is Fast run again, not the slow push", near2(g.speed[kYou.b].y, 14.f, 0.6f), say(g.speed[kYou.b].y));
    }

    fresh();
    g.interior = 77, g.flag[kYou.b] = true;
    walk(on, 48);
    g.states[kDead] = true;
    walk(on, 16);
    check("indoors: a flag of the game stays", g.flag[kYou.b]);

    fresh();
    g.interior = 77, g.keys[VK_SHIFT] = g.keys['W'] = true;
    walk(on, 48);
    g.you = kOther, g.interior = 0;
    walk(on, 16);
    check("indoors: another body: the first one gets it back", !g.flag[kYou.b] && !g.low.count(kYou.b));

    fresh();
    g.interior = 77, g.states[kScenario] = true;
    walk(on, 48);
    check("indoors: not in a scene", g.flag.empty() && g.high.empty());

    fresh();
    g.interior = 77, g.flagTaken = false;
    walk(on, 320);
    check("indoors: a flag that is not accepted is told once and not taken back", count(g.log, "not accepted") == 1);
    fresh();
    for (const uint64_t id : {0x376D4AEC811ACEE7ull, 0x40BE3B9CE6EC01B3ull, 0x213B0A1D34B279B2ull, 0xBD882D146BFE0D2Dull, 0x966C42A658E1B4E8ull, 0xE15FC0E50D632A34ull}) g.missing[id] = true;
    g.interior = 77, g.states[kWalking] = true, g.speed[kYou.b] = {0, 1.6f, 0}, g.keys[VK_SHIFT] = g.keys['W'] = true;
    walk(on, 3000);
    check("indoors: a build without all of it: pushed", near2(g.speed[kYou.b].y, 4.5f, 0.3f), say(g.speed[kYou.b].y));
}

void sticks() {
    fresh();
    const auto down = [] {
        std::string all;
        for (int vk = VK_GAMEPAD_LEFT_THUMBSTICK_UP; vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; ++vk) all += vhpad::held(vk) ? '1' : '0';
        return all;  // up, down, right, left of the left stick, then of the right one
    };
    const struct { float x, y; const char* want; } all[] = {{0, 0, "00000000"},   {0, 1, "10000000"},          {0, -0.3f, "01000000"},     {0.5f, 0, "00100000"},        {-1, 0, "00010000"},
                                                            {0.7f, 0.7f, "10100000"}, {-0.2f, -0.2f, "01010000"}, {0.3f, 0.95f, "10000000"}, {0.45f, 0.89f, "10100000"}};
    for (const auto& s : all) {
        g.stickX = s.x, g.stickY = s.y;
        check("stick: its directions", down() == s.want, say(s.x) + " " + say(s.y) + ": " + down());
    }
    check("stick: no press of a button", !vhpad::g_held);
    g.stickX = g.stickY = 0.f;
    vhpad::note('W', false);
    check("pad or keys: a key was last", !vhpad::inUse());
    vhpad::note(VK_GAMEPAD_A, false), vhpad::note(VK_GAMEPAD_A, true);
    check("pad or keys: the pad's button was last", vhpad::inUse());
    vhpad::note('W', true);
    check("pad or keys: letting go of a key says nothing", vhpad::inUse());
    vhpad::note('W', false);
    check("pad or keys: back to the keys", !vhpad::inUse());
    g.stickX = 0.9f;
    check("pad or keys: a pushed stick is the pad", vhpad::inUse());
    g.stickX = 0.f;
    check("pad or keys: and stays so until a key", vhpad::inUse());
    const uint32_t size = g_table.size;
    g_table.size = offsetof(VincoHook, padStick);
    check("stick: a hook that cannot tell: none", down() == "00000000");
    g_table.size = size;
}

// ---- Health -----------------------------------------------------------------------------------------------------------
void health() {
    fresh();
    uint64_t now = 900000;
    const auto run = [&](uint64_t ms) {
        for (uint64_t t = 0; t < ms; t += 50) move::regenerate(now += 50);
    };
    g.health = 104, g.most = 175;
    run(5000);
    check("health: 104 to 174 in 5 s", g.health == 174, std::to_string(g.health));
    run(1000);
    check("health: up to the maximum and no further", g.health == 175, std::to_string(g.health));
    const int set = g.healthSet;
    run(3000);
    check("health: full: nothing is set", g.healthSet == set);
    g.health = 90;
    run(1450);
    check("health: not within 1.5 s after a hit", g.health == 90, std::to_string(g.health));
    run(700);
    check("health: then again", g.health > 90 && g.health <= 104, std::to_string(g.health));
    g.states[kDead] = true;
    const int before = g.health;
    run(3000);
    check("health: the dead stay dead", g.health == before);
    g.states[kDead] = false, g.health = 0;
    run(3000);
    check("health: nor at 0", g.health == 0);

    struct Case { const char* what; int health, most; bool dead; int want; };
    for (const Case& c : {Case{"health: a small maximum gives at least 1", 3, 10, false, 4}, Case{"health: 1/25", 100, 200, false, 108}, Case{"health: the last bit", 199, 200, false, 200},
                          Case{"health: full", 200, 200, false, 0}, Case{"health: more than full", 260, 200, false, 0}, Case{"health: dead", 50, 200, true, 0}, Case{"health: no maximum", 50, 0, false, 0}}) {
        move::Healer h;
        const int got = h.tick(kYou, c.health, c.most, c.dead, 10000);
        check(c.what, got == c.want, std::to_string(got));
    }
    move::Healer h;
    h.tick(kYou, 100, 200, false, 10000);
    check("health: another body is not a hit", h.tick(kOther, 50, 200, false, 10500) == 58);
}

// ---- Teleport ---------------------------------------------------------------------------------------------------------
uint64_t g_start = 0;
void ticks(uint64_t ms, uint64_t each = 50) {
    for (uint64_t t = 0; t < ms; t += each) {
        g.now += each, g.groundAsked = 0;
        move::tickTeleport(g.now);
        g.mostAsked = std::max(g.mostAsked, g.groundAsked);
    }
}
uint64_t untilThere(uint64_t most = 40000) {  // until you are let go
    while (g.now - g_start < most && (g.still[host::mover().b] || g.now == g_start)) ticks(50);
    return g.now - g_start;
}
void go(Vector3 to, const char* name = "the pier") {
    g.now = g_start = GetTickCount64();
    move::teleportTo(to, name);
}
Vector3 at(Entity e = kYou) { return g.places[e.b]; }

// What a reload in the middle of it has to know.
void heldAtTheEnd() {
    fresh();
    check("held: nobody at first", !move::held().thing.valid());
    g.ground = [](float, float, float*) { return false; };
    go({500, 600, 7});
    const move::Held on = move::held();
    check("held: on the way, and where to", on.thing == kYou && on.onward && on.goal.x == 500.f && on.goal.y == 600.f && on.goal.z == 7.f && g.still[kYou.b]);
    move::stopTeleport();
    check("held: over", !move::held().thing.valid() && !g.still[kYou.b]);
    fresh();
    go({500, 600, 7}), ticks(1500);
    check("held: arrived: looked after, not held", move::teleportRunning() && !move::held().thing.valid() && !g.still[kYou.b]);
}

// The estimate against the table it comes from: each place is left out once and estimated from the others.
void estimate() {
    std::vector<Landmark> all;
    for (const LandmarkGroup& group : kLandmarkGroups) all.insert(all.end(), group.places, group.places + group.count);
    all.insert(all.end(), std::begin(kMissionStarts), std::end(kMissionStarts));
    struct { float without; const char* what; float median, most90; float reach, covered; } const kinds[] = {
        {0.01f, "the place itself left out", 2.5f, 25.f, 0.97f, 0.93f},
        {60.f, "everything within 60 m left out", 3.f, 30.f, 0.95f, 0.93f},
    };
    for (const auto& kind : kinds) {
        std::vector<float> off;
        int reached = 0, covered = 0;
        for (const Landmark& p : all) {
            const move::GroundGuess guess = move::guessGround(p.x, p.y, kind.without);
            off.push_back(std::fabs(guess.height - p.z));
            covered += off.back() <= guess.unsure;
            reached += std::fabs(move::holdHeight(0, false, 0.f, guess) - p.z) <= 100.f;
        }
        std::sort(off.begin(), off.end());
        const std::size_t n = off.size();
        const float share = 1.f / static_cast<float>(n), median = off[n / 2], most90 = off[n * 9 / 10];
        const float reach = static_cast<float>(reached) * share, sure = static_cast<float>(covered) * share;
        printf("      estimate of the ground, %zu places, %s: off by %.1f m (median), %.1f m (90 %%), %.1f m (95 %%), %.0f m at most; the first height is within 100 m of the ground for %.1f %%, \"unsure\" holds for %.1f %%\n",
               n, kind.what, median, most90, off[n * 95 / 100], off.back(), reach * 100.f, sure * 100.f);
        check(std::string("estimate: median and 90 %, ") + kind.what, n > 300 && median <= kind.median && most90 <= kind.most90, say(median) + " " + say(most90));
        check(std::string("estimate: the first height is in reach, ") + kind.what, reach >= kind.reach, say(reach));
        check(std::string("estimate: it knows how unsure it is, ") + kind.what, sure >= kind.covered, say(sure));
    }
    const move::GroundGuess harbour = move::guessGround(511.3f, -649.4f), hill = move::guessGround(-3430.5f, 6370.6f), furthest = move::guessGround(19000.f, 19000.f);
    check("estimate: a tower with five missions does not lift the harbour", harbour.height < 20.f, say(harbour.height));
    check("estimate: a place we know is found", near2(hill.height, 402.f) && hill.nearest < 1.f, say(hill.height));
    check("estimate: far off the map it is a number, and very unsure", std::isfinite(furthest.height) && furthest.unsure > 100.f, say(furthest.unsure));
    check("estimate: with nothing known round it", move::guessGround(0, 0, 1e9f).unsure >= 1000.f);

    const auto row = [](bool known, float goal, const move::GroundGuess& guess) {
        std::string out;
        for (int i = 0; i < 6; ++i) out += std::to_string(std::lround(move::holdHeight(i, known, goal, guess))) + " ";
        return out;
    };
    const move::GroundGuess plain{4.f, 12.f, 100.f, 9.f}, hills{150.f, 90.f, 300.f, 297.f};
    check("heights: a little above the estimate, then up, down, up", row(false, 0, hills) == "180 280 80 380 10 180 ", row(false, 0, hills));
    check("heights: in the plain nothing is below: up only, and the first again at the end", row(false, 0, plain) == "16 116 216 316 402 16 ", row(false, 0, plain));
    check("heights: a goal's own height counts first", row(true, 188.f, hills) == "198 298 98 398 10 198 ", row(true, 188.f, hills));
    check("heights: does it not fit the land round it, that comes second", row(true, 188.f, plain) == "198 16 298 98 398 198 ", row(true, 188.f, plain));
    check("heights: a goal above the highest place we know", row(true, 900.f, plain) == "910 16 810 710 610 510 ", row(true, 900.f, plain));
    check("heights: a goal below the sea", near2(move::holdHeight(0, true, -40.f, plain), 10.f));
    check("heights: a goal as high as may be ends, too", near2(move::holdHeight(7, true, 20000.f, plain), 19410.f) && near2(move::holdHeight(8, true, 20000.f, plain), 20010.f), say(move::holdHeight(7, true, 20000.f, plain)));
    // The four heights there is time for: none twice, and they reach the ground of every place in the table.
    int twice = 0, never = 0;
    for (const Landmark& p : all) {
        const move::GroundGuess guess = move::guessGround(p.x, p.y, 0.01f);
        for (const bool known : {false, true}) {
            bool reached = false;
            for (int i = 0; i < 4; ++i) {
                const float height = move::holdHeight(i, known, p.z, guess);
                reached = reached || std::fabs(height - p.z) <= 100.f;
                for (int k = 0; k < i; ++k) twice += std::fabs(height - move::holdHeight(k, known, p.z, guess)) < 50.f;
            }
            never += !reached;
        }
    }
    check("heights: over the whole table none is tried twice", twice == 0, std::to_string(twice));
    check("heights: and four of them reach the ground of every place", never == 0, std::to_string(never));
}

// Ground that is there from a moment on, and only while you are held near its height.
void groundFrom(uint64_t ms, float height, float reach = 1000.f) {
    g.ground = [ms, height, reach](float, float, float* z) {
        if (g.now - g_start < ms || std::fabs(at(host::mover()).z - height) > reach) return false;
        return *z = height, true;
    };
}
uint64_t untilOver(uint64_t most = 60000) {
    while (g.now - g_start < most && move::teleportRunning()) ticks(50);
    return g.now - g_start;
}
void teleports() {
    fresh();
    groundFrom(1000, 5.f);
    const vinco::Answer begun = [] { g.now = g_start = GetTickCount64(); return move::teleportTo({300, 400, 0}, "the pier"); }();
    check("teleport: runs, answers waiting, holds you above", begun.outcome == Outcome::waiting && move::teleportRunning() && g.still[kYou.b] && at().x == 300.f && at().y == 400.f && at().z >= 10.f, say(at()));
    check("teleport: the log says from where to where", logged("VINCO: teleport: begins at 0.0 0.0 1.0, on foot, to 300.0 400.0 0.0"), g.log);
    ticks(900);
    check("teleport: held while there is no ground, and nothing said", g.still[kYou.b] && g.notes.empty() && g.requested.z > 0.f);
    check("teleport: asks for the ground over the goal", g.requested.x == 300.f && g.requested.y == 400.f, say(g.requested));
    uint64_t took = untilThere();
    check("teleport: a moment after the ground came", took >= 1500 && took <= 2000, std::to_string(took));
    check("teleport: remembers where you were, once", g.remembered == 1 && g.back.x == 0.f && g.back.z == 1.f);
    check("teleport: stands you 1 m above the ground, at rest", near2(at().z, 6.f) && !g.still[kYou.b] && g.speed[kYou.b].z == 0.f, say(at()));
    check("teleport: says so", g.notes == "Teleported to the pier\n" && logged("VINCO: teleport: Teleported to the pier at 300.0 400.0 6.0 after "), g.notes + g.log);
    check("teleport: the log compares the estimate with what was found", logged("ground estimated at ") && logged(", found at 5.0 m after 950 ms, held at "), g.log);
    check("teleport: watches whether you stand", move::teleportRunning());
    ticks(1900);
    check("teleport: for two seconds", move::teleportRunning());
    ticks(200);
    check("teleport: and ends", !move::teleportRunning() && count(g.notes, "\n") == 1);

    fresh();
    g.car = kCar;
    go({300, 400, 0});
    untilThere();
    check("teleport: a vehicle 1.5 m above it, you stay in it", near2(at(kCar).z, 6.5f) && at().x == 0.f && logged(", in a vehicle, to "), say(at(kCar)));

    // which heights, and for how long
    fresh();
    g.ground = [](float, float, float*) { return false; };
    g.water = [](float, float, float*) { return false; };
    const float first = move::holdHeight(0, false, 0, move::guessGround(300, 400));
    go({300, 400, 0});
    ticks(5000);
    check("teleport: the first height for five seconds", near2(at().z, first), say(at()));
    ticks(100);
    check("teleport: then a higher one", near2(at().z, first + 100.f), say(at()));
    took = untilThere();
    std::vector<float> heights;
    for (const Vector3& h : g.holds) heights.push_back(h.z);
    check("teleport: nothing lies below in flat country: higher still, and once more", heights.size() == 5 && near2(heights[2], first + 200.f) && near2(heights[3], first + 300.f), std::to_string(heights.size()));
    check("teleport: no ground for 13.5 s: let go", took >= 13500 && took <= 13700, std::to_string(took));
    const float guessed = move::guessGround(300, 400).height;
    check("teleport: no ground and no height: at the estimate, and it says so", near2(at().z, guessed + 1.f) && said("Ground did not load: placed at the height of ") && logged("found none, 4 heights tried"), say(at()) + g.notes);
    check("teleport: still watched while you fall", move::teleportRunning());
    g.speed[kYou.b] = {0, 0, -20}, g.places[kYou.b].z = -60.f;
    ticks(3000);
    check("teleport: nothing to catch you with yet", move::teleportRunning() && near2(at().z, -60.f));
    g.ground = [](float, float, float* z) { return *z = 7.f, true; };
    ticks(100);
    check("teleport: caught when the ground comes", near2(at().z, 8.f) && g.still[kYou.b] && g.speed[kYou.b].z == 0.f, say(at()));
    ticks(1000);
    check("teleport: let go on it, said once, over", !g.still[kYou.b] && !move::teleportRunning() && count(g.notes, "\n") == 1 && logged("(second try)"), g.notes + g.log);

    fresh();
    g.ground = [](float, float, float*) { return false; };
    go({300, 400, 60});
    check("teleport: a goal with a height: a little above it", near2(at().z, 70.f), say(at()));
    untilThere();
    check("teleport: no ground: at the goal's own height, and it says so", near2(at().z, 61.f) && g.notes == "Ground did not load: placed at the height of 60 m\n", say(at()) + g.notes);
    g.ground = [](float, float, float* z) { return *z = 20.f, true; };
    ticks(50);
    check("teleport: the ground came below you, but you do not fall yet: watched on", move::teleportRunning() && near2(at().z, 61.f));
    g.speed[kYou.b] = {0, 0, -9}, g.places[kYou.b].z = 50.f;
    ticks(50);
    check("teleport: falling towards it: set down", near2(at().z, 21.f), say(at()));
    fresh();
    g.ground = [](float, float, float*) { return false; };
    go({300, 400, 60});
    untilThere();
    g.ground = [](float, float, float* z) { return *z = 60.f, true; };
    ticks(50);
    check("teleport: the ground came where you stand: over", !move::teleportRunning() && near2(at().z, 61.f));
    fresh();
    g.ground = [](float, float, float*) { return false; };
    go({300, 400, 60});
    untilThere();
    check("teleport: the watch ends by itself", untilOver() <= 21800 && !move::teleportRunning());

    fresh();
    groundFrom(0, 300.f, 100.f);
    go({300, 400, 0});
    took = untilThere();
    check("teleport: ground far above the estimate is found by a later height", near2(at().z, 301.f) && took < 13500, say(at()) + " " + std::to_string(took));
    fresh();
    groundFrom(0, 3.f, 100.f);
    go({300, 400, 700});
    took = untilThere();
    check("teleport: a goal whose height is wrong: the estimate is next", near2(at().z, 4.f) && took < 7000, say(at()) + " " + std::to_string(took));

    fresh();
    g.ground = [](float, float, float*) { return false; };
    g.water = [](float, float, float* h) { return *h = 0.2f, true; };
    go({300, 400, 0});
    untilThere();
    check("teleport: no ground but water: on it", near2(at().z, 1.2f) && g.notes == "Teleported to the pier (on the water)\n", say(at()) + g.notes);

    for (const float own : {8.f, 1.f, -6.f}) {  // a pier, a boat that was saved, a dive
        fresh();
        g.ground = [](float, float, float*) { return false; };
        g.water = [](float, float, float* h) { return *h = 0.f, true; };
        go({300, 400, own});
        untilThere();
        if (own > 2.f) check("teleport: no ground, a goal high over water: at its own height, not under the pier", near2(at().z, 9.f) && g.notes == "Ground did not load: placed at the height of 8 m\n", say(at()) + g.notes);
        else check("teleport: no ground, a goal at the water or in it: on it", near2(at().z, 1.f) && said("(on the water)"), say(at()) + g.notes);
    }

    fresh();
    g.ground = [](float, float, float* z) { return *z = g.now - g_start < 500 ? 5.f : 19.f, true; };
    go({300, 400, 0});
    took = untilThere();
    check("teleport: a roof that came in later counts, and the time anew", near2(at().z, 20.f) && took >= 1100 && took <= 1400, say(at()) + " " + std::to_string(took));

    fresh();
    go({300, 400, 0});
    g.solidAfter = g.now + 4000;
    took = untilThere();
    check("teleport: waits until the world round you is solid", took >= 4000 && took <= 4200, std::to_string(took));
    check("teleport: held where you will stand meanwhile", near2(g.holds[g.holds.size() - 2].z, 6.f));
    fresh();
    go({300, 400, 0});
    g.solidAfter = UINT64_MAX;
    took = untilThere();
    check("teleport: but at most 13.5 s", took >= 13500 && took <= 13700 && near2(at().z, 6.f), std::to_string(took));
    fresh();
    g.ground = [](float, float, float* z) { return *z = (g.now / 400) % 2 ? 5.f : 9.f, true; };
    go({300, 400, 0});
    took = untilThere();
    check("teleport: a ground that changes for ever ends, too", took >= 13500 && took <= 13700 && said("Teleported to the pier"), std::to_string(took));
    fresh();
    g.ground = [](float, float, float* z) { return *z = 5.f, (g.now - g_start) % 1000 < 100; };
    go({300, 400, 0});
    took = untilThere();
    check("teleport: a ground that comes and goes: on the last one that was there", took <= 13700 && near2(at().z, 6.f), say(at()));
    // The release test counts from teleportTo on and gives a way 16 s, the look afterwards included; its first tick is the next picture.
    for (const bool flickers : {false, true})
        for (const uint64_t each : {7ull, 16ull, 33ull, 50ull, 100ull}) {
            fresh();
            g.solidAfter = UINT64_MAX;
            if (flickers) g.ground = [](float, float, float* z) { return *z = (g.now / 400) % 2 ? 5.f : 9.f, true; };
            go({300, 400, 0});
            while (move::teleportRunning() && g.now - g_start < 60000) ticks(each, each);
            check("teleport: the longest landing and the look afterwards fit into the 16 s of the release test", said("Teleported") && g.now - g_start < 16000, std::to_string(g.now - g_start));
        }
    fresh();
    g.ground = [](float, float, float* z) { return *z = 5.f, g.now - g_start < 400 || g.now - g_start >= 1400; };
    go({300, 400, 0});
    took = untilThere();
    check("teleport: a ground that was gone has to stay anew", took >= 1950 && took <= 2200, std::to_string(took));
    fresh();
    g.jolt = -3.f;
    go({300, 400, 0});
    untilThere();
    check("teleport: at rest, whatever being put there did to you", g.speed[kYou.b].z == 0.f, say(g.speed[kYou.b]));
    fresh();
    g.ground = [](float, float, float* z) { return *z = std::nanf(""), true; };
    go({300, 400, 0});
    untilThere();
    check("teleport: a ground that is no number is none", std::isfinite(at().z) && said("Ground did not load"), say(at()));

    // afterwards
    fresh();
    go({300, 400, 0});
    untilThere();
    g.places[kYou.b].z = 2.f;
    ticks(50);
    check("teleport: less than 3 m under the ground is none of our business", !g.still[kYou.b] && near2(at().z, 2.f));
    g.places[kYou.b].z = 1.5f, g.speed[kYou.b] = {0, 0, -5};
    ticks(50);
    check("teleport: more than that: once more", near2(at().z, 6.f) && g.still[kYou.b], say(at()));
    ticks(1000);
    check("teleport: said once, and over", !g.still[kYou.b] && !move::teleportRunning() && count(g.notes, "\n") == 1 && logged("ms (second try)"), g.notes + g.log);
    g.places[kYou.b].z = -9.f;
    ticks(1000);
    check("teleport: no third time", near2(at().z, -9.f));
    fresh();
    go({300, 400, 0});
    untilThere();
    g.ground = [](float, float, float*) { return false; };
    g.places[kYou.b].z = -9.f;
    ticks(50);
    check("teleport: the world went away under you: up, and held", near2(at().z, 6.f) && g.still[kYou.b]);
    ticks(5100);
    check("teleport: five seconds at most", !g.still[kYou.b] && !move::teleportRunning());
    fresh();
    go({300, 400, 0});
    untilThere();
    g.places[kYou.b] = {309, 400, -20};
    ticks(50);
    check("teleport: whoever has gone away is left alone", !move::teleportRunning() && near2(at().z, -20.f));
    fresh();
    g.ground = [](float x, float, float* z) { return *z = x > 303.f ? -20.f : 5.f, true; };
    go({300, 400, 0});
    untilThere();
    g.places[kYou.b] = {305, 400, -10};
    ticks(50);
    check("teleport: whoever stepped off an edge, too", near2(at().z, -10.f) && !g.still[kYou.b]);
    fresh();
    go({300, 400, 0});
    untilThere();
    g.ground = [](float, float, float* z) { return *z = 30.f, true; };
    ticks(3000);
    check("teleport: a roof that comes in over you is no reason to lift you", near2(at().z, 6.f) && !move::teleportRunning());
}

// ---- Water ------------------------------------------------------------------------------------------------------------
// A lake with its surface at 0, `radius` round (300, 400), 20 m deep, and land 4 m high round it.
void lake(float radius) {
    const auto away = [](float x, float y) { return std::hypot(x - 300.f, y - 400.f); };
    g.ground = [=](float x, float y, float* z) { return *z = away(x, y) < radius ? -20.f : 4.f, true; };
    g.water = [=](float x, float y, float* h) { return *h = 0.f, away(x, y) < radius; };
}
void lakes() {
    fresh();
    lake(70.f);
    go({300, 400, 0});
    g.mostAsked = 0;
    const uint64_t took = untilThere();
    const float shore = std::hypot(at().x - 300.f, at().y - 400.f);
    check("lake: to dry land, on its ground", near2(at().z, 5.f) && shore >= 70.f, say(at()));
    check("lake: the nearest one, as fine as the places lie", shore <= 80.f && took < 4000, say(shore) + " " + std::to_string(took));
    const std::string metres = std::to_string(std::lround(shore));
    check("lake: says how far", g.notes == "Teleported to the pier (nearest dry ground, " + metres + " m)\n", g.notes);
    check("lake: at most 9 places a tick, 8 and the goal", g.mostAsked <= 9 && g.mostAsked > 1, std::to_string(g.mostAsked));
    float before = 0.f, back = 0.f, furthest = 0.f;
    int places = 0;
    for (const Vector3& p : g.groundPlaces) {
        const float d = std::hypot(p.x - 300.f, p.y - 400.f);
        if (near2(d, 0.f) || near2(d, shore)) continue;
        if (d < before) back = std::max(back, before - d);
        before = d, furthest = std::max(furthest, d), ++places;
    }
    check("lake: in growing distance", places > 40 && back < 0.01f && furthest < shore + 0.01f, std::to_string(places) + " " + say(back) + " " + say(furthest));

    fresh();
    lake(1e6f);
    go({300, 400, 0});
    const uint64_t open = untilThere();
    check("lake: no dry land: on the water", near2(at().x, 300.f) && near2(at().z, 1.f) && g.notes == "Teleported to the pier (on the water)\n", say(at()) + g.notes);
    check("lake: the search ends", open < 6500, std::to_string(open));
    furthest = 0.f;
    for (const Vector3& p : g.groundPlaces) furthest = std::max(furthest, std::hypot(p.x - 300.f, p.y - 400.f));
    check("lake: looked 200 m far", furthest > 195.f && furthest < 201.f, say(furthest));

    fresh();
    lake(1e6f);
    g.solidAfter = UINT64_MAX;
    go({300, 400, 0});
    check("lake: over water it goes on without solid ground", untilThere() < 10000 && said("(on the water)"));

    for (const float bed : {-12.f, -3.f, -1.5f}) {
        fresh();
        g.ground = [bed](float, float, float* z) { return *z = bed, true; };
        go({300, 400, 0});
        untilThere();
        check("lake: a seabed without water: sea level", near2(at().z, 1.f) && g.notes == "Teleported to the pier (sea level)\n", say(at()) + g.notes);
    }
    fresh();
    g.ground = [](float, float, float* z) { return *z = -0.5f, true; };
    go({300, 400, 0});
    untilThere();
    check("lake: a hollow half a metre deep is no seabed", near2(at().z, 0.5f) && g.notes == "Teleported to the pier\n", say(at()) + g.notes);

    for (const float beach : {0.5f, -0.5f}) {  // from 70 to 90 m a beach the waves reach, or one below the sea that the game knows no water over
        fresh();
        const auto away = [](float x, float y) { return std::hypot(x - 300.f, y - 400.f); };
        g.ground = [=](float x, float y, float* z) { return *z = away(x, y) < 70.f ? -20.f : away(x, y) < 90.f ? beach : 4.f, true; };
        g.water = [=](float x, float y, float* h) { return *h = 0.f, away(x, y) < (beach > 0.f ? 90.f : 70.f); };
        go({300, 400, 0});
        untilThere();
        check("lake: the shore is 1 m above the water, and above the sea", away(at().x, at().y) >= 90.f && near2(at().z, 5.f), say(at()));
        check("lake: asks for the ground over the shore", g.requested.x == at().x && g.requested.y == at().y, say(g.requested));
    }
    fresh();
    lake(70.f);
    go({300, 400, 0});
    g.solidAfter = g.now + 2000;
    ticks(1900);
    bool early = false;
    for (const Vector3& p : g.groundPlaces) early = early || p.x != 300.f || p.y != 400.f;
    check("lake: looks for the shore once the world round the goal is solid", !early && g.still[kYou.b]);
    untilThere();
    check("lake: and then finds it", said("nearest dry ground"), g.notes);

    fresh();  // no ground at first, and then it is a lake
    g.ground = [](float, float, float*) { return false; };
    go({300, 400, 0});
    untilThere();
    lake(70.f);
    g.places[kYou.b].z = -9.f, g.speed[kYou.b] = {0, 0, -9};
    untilOver();
    check("lake: let go without ground and caught over a lake: to dry land", std::hypot(at().x - 300.f, at().y - 400.f) >= 70.f && near2(at().z, 5.f) && count(g.notes, "\n") == 1 && logged("nearest dry ground"), say(at()) + g.log);

    fresh();
    lake(70.f);
    g.car = kCar, g.wet[kCar.b] = true;
    go({300, 400, 0});
    untilThere();
    check("lake: a boat stays on the water", near2(at(kCar).x, 300.f) && near2(at(kCar).z, 1.5f) && said("(on the water)") && logged(", afloat, to "), say(at(kCar)));
    fresh();
    lake(70.f);
    g.car = kCar;
    go({300, 400, 0});
    untilThere();
    check("lake: a car does not", std::hypot(at(kCar).x - 300.f, at(kCar).y - 400.f) >= 70.f && near2(at(kCar).z, 5.5f), say(at(kCar)));
    fresh();
    lake(70.f);
    g.states[kSwims] = true;
    go({300, 400, 0});
    untilThere();
    check("lake: whoever came swimming swims on", near2(at().x, 300.f) && said("(on the water)"));

    fresh();
    lake(70.f);
    const auto dry = g.ground;
    g.ground = [dry](float x, float y, float* z) {  // the first dry places turn out to be under water once you are there
        const float d = std::hypot(x - 300.f, y - 400.f);
        return dry(x, y, z) && (d >= 70.f && d < 78.f && std::hypot(x - at().x, y - at().y) < 1.f ? (*z = -5.f, true) : true);
    };
    g.water = [](float x, float y, float* h) { return *h = 0.f, std::hypot(x - 300.f, y - 400.f) < 78.f; };
    go({300, 400, 0});
    untilThere();
    check("lake: a shore that does not last: on to the next", near2(at().z, 5.f) && std::hypot(at().x - 300.f, at().y - 400.f) >= 78.f && said("nearest dry ground"), say(at()));

    // the question itself
    fresh();
    float h = 77.f;
    const auto surface = [](float is) { g.water = [is](float, float, float* out) { return *out = is, true; }; };
    surface(10.f);
    check("water: under the ground is none", !move::waterAbove(300, 400, 12, &h) && h == 77.f);
    check("water: a puddle of 0.3 m is none", !move::waterAbove(300, 400, 9.8f, &h) && h == 77.f);
    check("water: above it", move::waterAbove(300, 400, 9, &h) && h == 10.f);
    check("water: without asking for the height", move::waterAbove(300, 400, 9, nullptr));
    g.waterFrom.clear();
    h = 0.f;
    check("water: seen from the third height", move::waterAbove(300, 400, 0, &h) && h == 10.f && g.waterFrom.size() == 3 && near2(g.waterFrom[0], 2.f) && near2(g.waterFrom[1], 6.f) && near2(g.waterFrom[2], 14.f));
    g.waterReach = 8.f;
    check("water: found from near above it only", move::waterAbove(300, 400, 0, &h));
    g.waterReach = 1000.f;
    surface(0.f);
    check("water: the sea, from the deepest ground", move::waterAbove(300, 400, -150, &h) && h == 0.f);
    surface(-5.f);
    check("water: the sea lowered by 5 m", move::waterAbove(300, 400, -25, &h) && h == -5.f);
    surface(20.f);
    check("water: the sea raised by 20 m", move::waterAbove(300, 400, 2, &h) && h == 20.f);
    surface(58.f);
    check("water: higher than the land round it is none", !move::waterAbove(300, 400, 2, &h));
    check("water: a lake among hills is one", move::waterAbove(-4577.5f, 5826.2f, 30, &h) && h == 58.f);
    surface(95.f);
    check("water: more than 60 m above the ground is none", !move::waterAbove(-4577.5f, 5826.2f, 30, &h));
    surface(-7.f);
    check("water: nor below -6", !move::waterAbove(300, 400, -25, &h));
    for (const float bad : {std::nanf(""), INFINITY, -INFINITY, -9999.f, 1e30f}) {
        surface(bad);
        check("water: nor for nonsense", !move::waterAbove(300, 400, 2, &h));
    }
    surface(10.f);
    check("water: a place that is no number has none", !move::waterAbove(std::nanf(""), 400, 2, &h) && !move::waterAbove(300, 400, std::nanf(""), &h) && !move::waterAbove(300, 400, -INFINITY, &h));
    g.missing[0x5D9D3FC0230C96F5ull] = true;
    check("water: a build without the question has none", !move::waterAbove(300, 400, 2, &h));
    check("water: the cell lies where the game can write", !g.crooked);
}

// ---- What can come between --------------------------------------------------------------------------------------------
void late(uint64_t ms) {  // under way, and no ground yet
    fresh();
    groundFrom(ms, 5.f);
}
const char* const kChanged = "Teleport stopped: you changed vehicle or character\n";
// A house of 40 m round (300, 400) on ground at 5, its roof at 41; streets where the test says so.
void roofs() {
    const auto house = [](float x, float y) { return std::hypot(x - 300.f, y - 400.f) < 40.f; };
    const auto begin = [&](std::vector<Vector3> roads, Vector3 to = {300, 400, 5}) {
        fresh();
        g.ground = [=](float x, float y, float* z) { return *z = house(x, y) ? 41.f : 5.f, true; };
        g.roads = std::move(roads);
        g.now = g_start = GetTickCount64();
        move::teleportTo(to, "the arena", true, true);
        untilThere();
    };
    begin({{360, 400, 5}, {300, 540, 5}});
    check("roof: to the nearest street, beside it", near2(at().x, 366.f) && near2(at().y, 400.f) && near2(at().z, 6.f) && move::lastLanding().street && !move::lastLanding().roof && !g.still[kYou.b] && !g.crooked, say(at()) + g.log);
    check("roof: says so", said("Teleported to the arena (nearest street, 66 m)") && logged("a roof, 36.0 m over the goal's height"), g.notes + g.log);
    fresh();
    g.pavement = [](const Vector3& p, Vector3* out) { return *out = {p.x + 9, p.y + 3, 5}, true; };
    const auto pavement = g.pavement;
    begin({{360, 400, 5}});
    g.pavement = pavement;
    move::startAnew();
    move::teleportTo({300, 400, 5}, "the arena", true, true), untilThere();
    check("roof: onto the pavement where the game names one", near2(at().x, 369.f) && near2(at().y, 403.f), say(at()));
    begin({{300, 560, 5}});
    check("roof: no street within 150 m: onto open ground beside the building", near2(at().z, 6.f) && std::hypot(at().x - 300.f, at().y - 400.f) >= 40.f && std::hypot(at().x - 300.f, at().y - 400.f) < 55.f &&
              !move::lastLanding().roof && !move::lastLanding().street && said("nearest open ground"), say(at()) + g.notes + g.log);
    const auto alone = [&](std::function<float(float)> height) {  // no street at all, the ground by how far it is from the goal
        fresh();
        g.ground = [=](float x, float y, float* z) { return *z = height(std::hypot(x - 300.f, y - 400.f)), true; };
        g.now = g_start = GetTickCount64();
        move::teleportTo({300, 400, 5}, "the arena", true, true);
        untilThere();
    };
    alone([](float) { return 41.f; });
    check("roof: a roof as far as one can see: it stays, and is called a roof", near2(at().z, 42.f) && at().x == 300.f && move::lastLanding().roof && said("Teleported to the arena\n"), say(at()) + g.notes);
    alone([](float away) { return std::max(5.f, 17.f - 0.2f * away); });
    check("roof: the ground falls gently: a hill, it stays", near2(at().z, 18.f) && at().x == 300.f && !move::lastLanding().roof && logged("a hill"), say(at()) + g.log);
    begin({{360, 400, 39}});
    check("roof: a street as high: that is a hill and no roof", near2(at().z, 42.f) && at().x == 300.f && !move::lastLanding().roof, say(at()));
    begin({{360, 400, -6}, {300, 500, 5}});
    check("roof: a street under something: the next one", near2(at().y, 500.f) && near2(at().z, 6.f), say(at()));
    begin({{360, 400, 5}}, {300, 400, 40});
    check("roof: a goal that is up there stays, and no street is asked for", near2(at().z, 42.f) && at().x == 300.f && !g.roadAsked, say(at()));
    begin({{390, 400, 5}}, {345, 400, 5});
    check("roof: a goal on the ground stays", at().x == 345.f && !g.roadAsked, say(at()));
    fresh();
    g.ground = [=](float x, float y, float* z) { return *z = house(x, y) ? 41.f : 5.f, true; };
    g.roads = {{360, 400, 5}};
    go({300, 400, 5}), untilThere();
    check("roof: a waypoint or a place of yours is left alone", near2(at().z, 42.f) && at().x == 300.f && !g.roadAsked, say(at()));
    fresh();
    g.water = [](float x, float y, float* h) { return *h = 5.2f, std::hypot(x - 300.f, y - 400.f) < 20.f; };
    g.roads = {{360, 400, 5}};
    g.now = g_start = GetTickCount64(), move::teleportTo({300, 400, 5}, "the speedway", true, true), untilThere();
    check("roof: shallow water at the goal: to the street as well", near2(at().x, 366.f) && move::lastLanding().street, say(at()) + g.log);
    fresh();
    g.car = kCar, g.ground = [=](float x, float y, float* z) { return *z = house(x, y) ? 41.f : 5.f, true; };
    g.roads = {{360, 400, 5}};
    g.now = g_start = GetTickCount64(), move::teleportTo({300, 400, 5}, "the arena", true, true), untilThere();
    check("roof: a vehicle stands on the street itself", near2(at(kCar).x, 360.f) && near2(at(kCar).z, 6.5f), say(at(kCar)));
}
void interrupted() {
    late(4000);
    go({300, 400, 0});
    ticks(500);
    g.car = kCar;
    ticks(50);
    check("teleport: into a vehicle: stopped and let go", !g.still[kYou.b] && !move::teleportRunning() && g.notes == kChanged && at(kCar).x == 0.f, g.notes);
    late(4000);
    g.car = kCar;
    go({300, 400, 0});
    ticks(500);
    g.car = {};
    ticks(50);
    check("teleport: out of it: the vehicle is let go", !g.still[kCar.b] && !move::teleportRunning() && g.notes == kChanged);
    late(4000);
    g.now = g_start = GetTickCount64();
    move::teleportTo({300, 400, 0}, "the pier", false);
    ticks(500);
    g.car = kCar;
    ticks(50);
    check("teleport: into a vehicle, and quiet when asked to be", !g.still[kYou.b] && !move::teleportRunning() && g.notes.empty() && logged("Teleport stopped: you changed vehicle or character"), g.notes);
    late(4000);
    go({300, 400, 0});
    ticks(500);
    g.you = kOther;
    ticks(50);
    check("teleport: another character: the first one is let go", !g.still[kYou.b] && !g.still[kOther.b] && g.notes == kChanged && at(kOther).x == 9.f);
    fresh();
    go({300, 400, 0});
    untilThere();
    g.car = kCar;
    ticks(50);
    check("teleport: into a vehicle after the landing: no word", !move::teleportRunning() && count(g.notes, "\n") == 1 && !g.still[kCar.b]);

    late(4000);
    g.car = kCar;
    go({300, 400, 0});
    ticks(500);
    g.gone[kCar.b] = true;
    const Vector3 was = at(kCar);
    g.frozen = 0, g.velocities = 0;
    ticks(500);
    check("teleport: what is gone is not touched", !move::teleportRunning() && g.frozen == 0 && g.velocities == 0 && g.still[kCar.b] && at(kCar).z == was.z && g.notes.empty());

    late(4000);
    go({300, 400, 0});
    ticks(500);
    g.states[kDead] = true;
    ticks(50);
    check("teleport: ends when you die", !move::teleportRunning() && !g.still[kYou.b] && g.notes.empty() && logged("VINCO: teleport: given up, you died"));
    check("teleport: the dead go nowhere", [] { go({1, 2, 3}); return !move::teleportRunning() && at().x == 300.f && said("Teleport: only while you play"); }());

    late(23000);  // 20 s of them are the pause
    go({300, 400, 0});
    ticks(2000);
    g.now += 20000;
    ticks(500);
    check("teleport: a pause is no waiting", move::teleportRunning() && g.still[kYou.b] && near2(at().z, g.holds[0].z));
    untilThere();
    check("teleport: goes on after a pause", near2(at().z, 6.f) && said("Teleported to the pier") && g.holds.size() == 3, say(at()));
    late(23000);
    go({300, 400, 0});
    ticks(2000);
    g.now += 20000, g.places[kYou.b] = {-50, 60, 9}, g.frozen = g.freed = 0, g.velocities = 0;
    g.playing = false;  // the game itself holds you while it loads
    ticks(6000);
    g.still[kYou.b] = false, g.playing = true;
    ticks(6000);
    check("teleport: a save was loaded: given up without a word and without touching you",
          !move::teleportRunning() && g.notes.empty() && at().x == -50.f && g.frozen == 0 && g.freed == 0 && g.velocities == 0 && logged("VINCO: teleport: given up after a break"));
    g.still[kYou.b] = true;  // something else holds you, much later
    ticks(6000);
    check("teleport: and what holds you afterwards is not ours", g.still[kYou.b] && g.freed == 0);
    // The game moves you while it stands still for a moment, with the same body: our hold is still on you.
    const auto movedInABreak = [](Vehicle car) {
        late(23000);
        g.car = car;
        go({300, 400, 0});
        ticks(500);
        g.now += 1200, g.places[host::mover().b] = {0, 0, 1}, g.freed = 0;
        ticks(50);
    };
    movedInABreak({});
    check("teleport: moved in a break: given up, and at first not touched", !move::teleportRunning() && g.freed == 0 && at().x == 0.f);
    g.playing = false;
    ticks(5000);
    check("teleport: moved in a break: not touched while you do not play", g.still[kYou.b] && g.freed == 0);
    g.playing = true;
    ticks(1500);
    check("teleport: moved in a break: nor at once", g.still[kYou.b] && g.freed == 0);
    ticks(700);
    check("teleport: moved in a break: then our hold is taken off you, once", !g.still[kYou.b] && g.freed == 1 && at().x == 0.f && g.notes.empty() && logged("still held after the break"), g.log);
    movedInABreak(kCar);
    ticks(2500);
    check("teleport: moved in a break: your vehicle, too", !g.still[kCar.b] && g.freed == 1);
    movedInABreak(kCar);
    g.car = {};
    ticks(2500);
    check("teleport: moved in a break: a vehicle that is no longer yours is not touched", g.freed == 0);
    movedInABreak({});
    g.rows.still = true;
    ticks(2500);
    check("teleport: moved in a break: Hold your position holds on", g.still[kYou.b] && g.freed == 0);
    movedInABreak({});
    g.missing[0xA848BFF0F7C2B682ull] = true;
    ticks(2500);
    check("teleport: moved in a break: a build that cannot say whether you are held: not touched", g.freed == 0);
    movedInABreak({});
    ticks(1500);
    g.ground = [](float, float, float* z) { return *z = 5.f, true; };
    go({300, 400, 0});
    untilOver();
    g.still[kYou.b] = true, g.freed = 0;  // a mission holds you right after the landing
    ticks(4000);
    check("teleport: moved in a break: forgotten with the next teleport", !move::teleportRunning() && g.still[kYou.b] && g.freed == 0);
    movedInABreak({});
    go({300, 400, 0});
    ticks(3000);
    check("teleport: moved in a break: the next teleport holds you as long as it needs", move::teleportRunning() && g.still[kYou.b] && g.freed == 0);
    late(23000);
    go({300, 400, 0});
    ticks(2000);
    g.now += 20000, g.gone[kYou.b] = true, g.you = kOther, g.frozen = 0;
    ticks(500);
    check("teleport: a save with another body, too", !move::teleportRunning() && g.notes.empty() && g.frozen == 0);
    fresh();
    go({300, 400, 0});
    untilThere();
    g.now += 5000, g.places[kYou.b] = {-50, 60, -90};
    ticks(50);
    check("teleport: a save loaded right after the landing", !move::teleportRunning() && near2(at().z, -90.f));

    late(4000);
    go({300, 400, 0});
    ticks(500);
    g.places[kYou.b] = {-50, 60, 9};
    ticks(50);
    check("teleport: something else moves you: let go where it put you", !move::teleportRunning() && !g.still[kYou.b] && at().x == -50.f && g.notes.empty() && logged("something else moved you"));
    for (const float by : {25.f, 40.f}) {
        late(4000);
        go({300, 400, 0});
        ticks(500);
        g.places[kYou.b].x += by;
        ticks(50);
        check("teleport: a few metres are the game's own, 40 are not", move::teleportRunning() == (by < 30.f) && g.still[kYou.b] == (by < 30.f), say(by));
    }
    late(1000);
    go({300, 400, 0});
    g.places[kYou.b] = {0, 0, 1};  // the game did not take the first move
    ticks(50);
    check("teleport: a move that was not taken is made again", at().x == 300.f && move::teleportRunning());

    late(1000);
    g.rows.still = true;
    go({300, 400, 0});
    ticks(2500);
    check("teleport: Hold your position holds on", g.still[kYou.b] && near2(at().z, 6.f) && said("Teleported"));
    late(1000);
    g.rows.still = true, g.car = kCar;
    go({300, 400, 0});
    ticks(2500);
    check("teleport: but it holds you, not your vehicle", !g.still[kCar.b] && said("Teleported"));
    late(1000);
    g.flying = true;
    go({300, 400, 0});
    ticks(2500);
    check("teleport: flying mode holds on, and nobody watches", g.still[kYou.b] && near2(at().z, 6.f) && !move::teleportRunning());
    late(1000);
    go({300, 400, 0});
    ticks(200);
    g.still[kYou.b] = false;  // the row goes off meanwhile
    ticks(50);
    check("teleport: held again when something let go of you", g.still[kYou.b]);

    late(1000);
    go({300, 400, 0});
    ticks(500);
    move::teleportTo({-700, 800, 0}, "the hill");
    check("teleport: a second goal while the first is under way: back is where it all began", g.remembered == 1 && g.back.x == 0.f && at().x == -700.f);
    ticks(2500);
    check("teleport: and you come to the second", at().x == -700.f && near2(at().z, 6.f) && g.notes == "Teleported to the hill\n", g.notes);
    move::teleportTo({300, 400, 0}, "the pier");
    check("teleport: also while you are only watched", g.remembered == 1);
    untilOver();
    go({1, 1, 0});
    check("teleport: the next one remembers anew", g.remembered == 2 && g.back.x == 300.f);
    late(1000);
    g.car = kCar;
    go({300, 400, 0});
    g.car = {};
    move::teleportTo({-700, 800, 0}, "the hill");
    check("teleport: a second goal out of the vehicle: that one is let go", !g.still[kCar.b] && g.still[kYou.b] && at().x == -700.f && g.remembered == 1);
    fresh();
    lake(70.f);
    g.car = kCar, g.wet[kCar.b] = true;
    go({900, 900, 0});
    g.wet[kCar.b] = false;
    ticks(50);
    move::teleportTo({300, 400, 0}, "the lake");
    untilThere();
    check("teleport: a boat is still one at the second goal", near2(at(kCar).x, 300.f) && said("Teleported to the lake (on the water)"), g.notes);

    for (const bool boat : {true, false}) {  // let go in the air because no ground came, and a second goal while it falls
        fresh();
        g.ground = [](float, float, float*) { return false; };
        g.car = kCar, g.wet[kCar.b] = boat;
        go({900, 900, 0});
        g.wet[kCar.b] = false;
        untilThere();
        const bool watched = move::teleportRunning();
        lake(70.f);
        move::teleportTo({300, 400, 0}, "the lake");
        g_start = g.now;
        untilThere();
        if (boat) check("teleport: a boat let go in the air is still one at the second goal", watched && near2(at(kCar).x, 300.f) && said("Teleported to the lake (on the water)"), g.notes);
        else check("teleport: a car let go in the air is none", watched && said("Teleported to the lake (nearest dry ground"), g.notes);
    }

    late(4000);
    go({300, 400, 0});
    ticks(500);
    const Vector3 there = at();
    move::stopTeleport();
    check("teleport: stopped by the menu: let go where you are, no word", !g.still[kYou.b] && !move::teleportRunning() && at().z == there.z && g.notes.empty());
    ticks(500);
    check("teleport: and stays so", at().z == there.z && g.notes.empty());
    move::stopTeleport();
    check("teleport: stopping nothing does nothing", !move::teleportRunning());

    fresh();
    g.now = g_start = GetTickCount64();
    move::teleportTo({300, 400, 0}, "the pier", false);
    untilThere();
    check("teleport: quiet when asked to be", near2(at().z, 6.f) && g.notes.empty() && logged("Teleported to the pier at "));
    check("teleport: quiet about a refusal, too", !move::teleportTo({std::nanf(""), 0, 0}, "x", false).ok() && g.notes.empty());

    fresh();
    for (const Vector3& bad : {Vector3{std::nanf(""), 0, 0}, Vector3{0, INFINITY, 0}, Vector3{1, 1, std::nanf("")}, Vector3{1e7f, 0, 0}, Vector3{0, 0, -1e9f}}) {
        g.notes.clear();
        const vinco::Answer a = move::teleportTo(bad, "nowhere");
        check("teleport: nonsense is refused", a.outcome == Outcome::refused && !move::teleportRunning() && g.notes == "Teleport: this place cannot be read\n" && at().x == 0.f && !g.still[kYou.b], g.notes);
    }
    late(4000);
    go({300, 400, 0});
    move::teleportTo({std::nanf(""), 0, 0}, "nowhere");
    check("teleport: and leaves the one under way alone", move::teleportRunning() && g.still[kYou.b]);
    fresh();
    g.you = {};
    check("teleport: nobody there", move::teleportTo({1, 1, 0}, "x").outcome == Outcome::refused && g.notes == "Teleport: only while you play\n");
    ticks(100);
    check("teleport: a tick without one does nothing", !move::teleportRunning() && g.holds.empty());
}
void waypoints() {
    fresh();
    Vector3 to{7, 7, 7};
    check("waypoint: none", move::waypointPlace(&to) == move::Waypoint::none && to.x == 7.f);
    check("waypoint: teleport says so", move::teleportToWaypoint().outcome == Outcome::refused && g.notes == "No waypoint set\n");
    g.waypoint = true, g.way = {120, -340, 0};
    check("waypoint: the game's native", move::waypointPlace(&to) == move::Waypoint::found && to.x == 120.f && to.y == -340.f);
    g.now = g_start = GetTickCount64();
    move::teleportToWaypoint();
    untilThere();
    check("waypoint: there, and the line the evidence tool looks for", at().x == 120.f && logged("teleport: Teleported to the waypoint at 120.0 -340.0 6.0 after "), g.log);
    g.way = {}, g.notes.clear();
    check("waypoint: unreadable", !move::teleportToWaypoint().ok() && g.notes == "Waypoint position not readable\n");

    constexpr uint32_t kSize = 0xB06D000, kCopy = 0x76CFCE0;
    uint8_t* const game = static_cast<uint8_t*>(VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_NOACCESS));
    if (!check("waypoint: room for a made-up game", game && VirtualAlloc(game + kCopy, 256, MEM_COMMIT, PAGE_READWRITE))) return;
    g_table.gameBase = game, g_table.gameSize = kSize;
    float* const copy = reinterpret_cast<float*>(game + kCopy);
    copy[0] = 55, copy[1] = -66, copy[2] = 7;
    check("waypoint: the map's own copy", move::waypointPlace(&to) == move::Waypoint::found && to.x == 55.f && to.y == -66.f && to.z == 7.f);
    copy[1] = 20001;
    check("waypoint: off the map is none", move::waypointPlace(&to) == move::Waypoint::unreadable);
    copy[0] = copy[1] = 0;
    check("waypoint: 0, 0 is none", move::waypointPlace(&to) == move::Waypoint::unreadable);
    copy[0] = std::nanf(""), copy[1] = 5;
    check("waypoint: nor is a value that is no number", move::waypointPlace(&to) == move::Waypoint::unreadable);
    copy[0] = 55, copy[1] = -66;
    g_table.gameBuild = 1;
    check("waypoint: another build is not read by address", move::waypointPlace(&to) == move::Waypoint::unreadable);
    g_table.gameBuild = 1794606036u, g_table.gameBase = nullptr, g_table.gameSize = 0;
    VirtualFree(game, 0, MEM_RELEASE);
}

}  // namespace

int main() {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    g_table.padStick = [](int right, float* x, float* y) {
        *x = right ? 0.f : g.stickX, *y = right ? 0.f : g.stickY;
        return *x != 0.f || *y != 0.f ? 1 : 0;
    };
    vinco::hook = &g_table;
    pushing();
    fastRun();
    indoors();
    sticks();
    health();
    estimate();
    teleports();
    lakes();
    roofs();
    interrupted();
    waypoints();
    heldAtTheEnd();
    return vtest::finish("movingtest");
}
