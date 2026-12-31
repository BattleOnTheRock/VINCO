#include "moving.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <vector>
#include "../../sdk/vinco/invoke.h"
#include "../game/image.h"
#include "../host.h"
#include "../landmarks.h"
#include "../mission_starts.h"

namespace vinco::moving {
namespace {

// ---- The game's functions used here, each once ------------------------------------------------------------------------
bool exists(Entity e) { return e.valid() && vh::invoke<bool>(0xD1F0E9882BD42914ull, e); }            // DOES_ENTITY_EXIST
bool dead(Entity e) { return vh::invoke<bool>(0x18AFB44582A4E077ull, e); }                           // IS_ENTITY_DEAD; the "dying" one is true for healthy people here
bool inAir(Entity e) { return vh::invoke<bool>(0xB68DFF497791C813ull, e); }                          // IS_ENTITY_IN_AIR
bool inWater(Entity e) { return vh::invoke<bool>(0x53BB98DC221A3EDAull, e); }                        // IS_ENTITY_IN_WATER
bool isVehicle(Entity e) { return vh::invoke<bool>(0xA03313B33C26950Bull, e); }                      // IS_ENTITY_A_VEHICLE
Vector3 coordsOf(Entity e) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, e, FALSE); }          // GET_ENTITY_COORDS
Vector3 frontOf(Entity e) { return vh::invoke<Vector3>(0xA44F6468DBED263Full, e); }                  // GET_ENTITY_FORWARD_VECTOR
Vector3 velocityOf(Entity e) { return vh::invoke<Vector3>(0x95BE623A0D24F67Eull, e, FALSE); }        // GET_ENTITY_SPEED_VECTOR, directions of the world
void setVelocity(Entity e, Vector3 v) { vh::invoke<void>(0x91692E90E3664484ull, e, v); }             // SET_ENTITY_VELOCITY
void freeze(Entity e, bool on) { vh::invoke<void>(0x294E68AB82610485ull, e, on ? TRUE : FALSE); }    // FREEZE_ENTITY_POSITION
void push(Entity e, float right, float ahead) {                                                      // APPLY_FORCE_TO_ENTITY, in its own directions
    vh::invoke<void>(0xCCC0F63B0EA170A2ull, e, 1, Vector3{right, ahead, 0.f, 0.f}, Vector3{0.f, 0.f, 0.f, 0.f}, 0, TRUE, TRUE, TRUE, FALSE, TRUE);
}

bool onFoot(Ped p) { return vh::invoke<bool>(0x4C80A64DFE011982ull, p); }                            // IS_PED_ON_FOOT
bool occupied(Ped p) {                                               // the body does something of its own
    return vh::invoke<bool>(0xA7E3A4AAB81B1688ull, p) ||             // IS_PED_RAGDOLL
           vh::invoke<bool>(0xED6A4B3D621CD89Cull, p) ||             // IS_PED_SWIMMING
           vh::invoke<bool>(0xB74019DCAC1734B0ull, p) ||             // IS_PED_CLIMBING
           vh::invoke<bool>(0x0A8CF4A1EE838F2Eull, p) ||             // IS_PED_VAULTING
           vh::invoke<bool>(0x901064EEAAD847DBull, p) ||             // IS_PED_DIVING
           vh::invoke<bool>(0x0D0FF113D58B1E2Aull, p);               // IS_PED_GETTING_UP
}
float paceOf(Ped p) {
    if (vh::invoke<bool>(0xD3F03E97A81BA832ull, p)) return kSprint;  // IS_PED_SPRINTING
    if (vh::invoke<bool>(0xE890D75D3AD79003ull, p)) return kRun;     // IS_PED_RUNNING
    if (vh::invoke<bool>(0xD464F8E521B3E7B4ull, p)) return kWalk;    // IS_PED_WALKING
    return 0.f;
}

bool usable(Vector3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
template <class... A>
std::string put(const char* format, A... args) {
    char text[320];
    snprintf(text, sizeof text, format, args...);
    return text;
}

}  // namespace

// ---- Pushing somebody who runs ----------------------------------------------------------------------------------------
Shove Pusher::tick(const Runner& r, uint64_t now, float seconds) {
    constexpr float kFadeIn = 0.4f, kCorrect = 1.5f, kTooFast = 0.2f;
    constexpr uint64_t kAfterPush = 600;
    Shove out;
    const float speed = onTheMap(r.velocity.x, r.velocity.y), front = onTheMap(r.front.x, r.front.y);
    if (!r.free || !usable(r.velocity) || !usable(r.front)) return anew(), out;
    if (r.air) {  // nothing brakes up there: a push that still acts would make a flight of every jump
        if (!pushed_ || now - lastPush_ > kAfterPush) return anew(), out;
        if (speed > onGround_ + 0.05f && speed > 0.f) {
            const float share = onGround_ / speed;
            out.slower = true, out.velocity = {r.velocity.x * share, r.velocity.y * share, r.velocity.z, 0.f};
        }
        return out;
    }
    if (!(r.own > 0.f) || !(r.wanted > r.own) || speed < r.own * 0.5f || front < 0.01f) return anew(), out;

    const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, 0.1f) : 0.f, guess = (r.wanted - r.own) / kPerUnit;
    if (!running_ || std::fabs(guess - to_) > 0.01f) from_ = base_, to_ = guess, age_ = 0.f;  // also from a run into a sprint: no jump in the force
    running_ = true;
    const bool settled = age_ >= kFadeIn;  // while the speed still rises there is nothing to correct: that added up to 24.9 instead of 17.5 m/s
    age_ = std::min(age_ + dt, kFadeIn);
    base_ = from_ + (to_ - from_) * (age_ / kFadeIn);
    const float more = kCorrect * (r.wanted - speed) * dt / kPerUnit;
    if (settled && (more < 0.f || base_ + fix_ < kMostForce)) fix_ += more;
    fix_ = std::max(fix_, -to_);
    float force = base_ + fix_;
    if (speed > r.wanted) force *= std::clamp(((1.f + kTooFast) * r.wanted - speed) / (kTooFast * r.wanted), 0.f, 1.f);
    force = std::clamp(force, 0.f, kMostForce);

    const float x = r.velocity.x / speed, y = r.velocity.y / speed, fx = r.front.x / front, fy = r.front.y / front;
    out.ahead = force * (x * fx + y * fy), out.right = force * (x * fy - y * fx);
    pushed_ = true, lastPush_ = now, onGround_ = speed;
    return out;
}

namespace {

constexpr int kFlagUsualMoves = 535;  // ped config flag: moves inside a building as it does outside
constexpr float kAsFastAsItGoes = 3.f;    // the limits' measure: 1 walk, 2 run, 3 sprint
// Asked for before each use. The numbers stand in the calls themselves: tools/used_natives.py reads them there.
bool flag(Ped p) { return vh::invoke<bool>(0x376D4AEC811ACEE7ull, p, kFlagUsualMoves); }             // GET_PED_CONFIG_FLAG
void setFlag(Ped p, bool on) { vh::invoke<void>(0x40BE3B9CE6EC01B3ull, p, kFlagUsualMoves, on ? TRUE : FALSE); }  // SET_PED_CONFIG_FLAG
bool haveFlag() { return host::nativeExists(0x376D4AEC811ACEE7ull) && host::nativeExists(0x40BE3B9CE6EC01B3ull); }
void mayRun(Ped p) {  // for this picture: no upper limit of a script, ours at a sprint
    if (host::nativeExists(0x213B0A1D34B279B2ull)) vh::invoke<void>(0x213B0A1D34B279B2ull, p);
    if (host::nativeExists(0xBD882D146BFE0D2Dull)) vh::invoke<void>(0xBD882D146BFE0D2Dull, p, kAsFastAsItGoes);  // SET_PED_MAX_MOVE_BLEND_RATIO
}
bool mustRun(Ped p) {  // no slower than a sprint
    if (!host::nativeExists(0x966C42A658E1B4E8ull)) return false;
    vh::invoke<void>(0x966C42A658E1B4E8ull, p, kAsFastAsItGoes);
    return true;
}
void needNotRun(Ped p) {
    if (host::nativeExists(0xE15FC0E50D632A34ull)) vh::invoke<void>(0xE15FC0E50D632A34ull, p);
}
void moveRate(Ped p, float rate) {
    if (host::nativeExists(0x5AF5C62EF7A407F0ull)) vh::invoke<void>(0x5AF5C62EF7A407F0ull, p, rate);  // SET_PED_MOVE_RATE_OVERRIDE
}

struct Foot {
    Ped who{};
    Pusher pusher;
    uint64_t last = 0;
    // fast run: the speed that is written into the log
    float rate = 0.f;
    uint64_t sprintSince = 0;
    std::vector<int> told;  // rates in hundredths
    // inside a building
    bool inside = false, flagTried = false, flagOurs = false, lower = false, walks = false, saidOwn = false, saidPushed = false;
    uint64_t heldSince = 0, runsSince = 0;
    float slow = 0.f, force = 0.f;  // m/s when it was found to walk; the last push
} g_foot;

bool wantsToRun() {  // sprint and a direction, by keyboard or pad; aiming goes slowly
    const auto key = [](int vk) { return host::keyDown(vk); };
    const auto pad = [](int vk) { return host::keyHeld(vk); };
    const bool byKeys = key(VK_SHIFT) && (key('W') || key('A') || key('S') || key('D'));
    const bool byPad = !host::menuOpen() && pad(VK_GAMEPAD_A) &&
                       (pad(VK_GAMEPAD_LEFT_THUMBSTICK_UP) || pad(VK_GAMEPAD_LEFT_THUMBSTICK_DOWN) || pad(VK_GAMEPAD_LEFT_THUMBSTICK_LEFT) || pad(VK_GAMEPAD_LEFT_THUMBSTICK_RIGHT));
    if (!byKeys && !byPad) return false;
    if (vh::invoke<bool>(0x46F61F889670BA90ull)) return false;                                        // IS_AIM_CAM_ACTIVE
    return !vh::invoke<bool>(0xB41E31626C906982ull, vh::invoke<int>(0x26A8372BB81C7A4Full));          // IS_PLAYER_FREE_AIMING(GET_PLAYER_INDEX)
}
void lowerAgain() {
    if (g_foot.lower && exists(g_foot.who)) needNotRun(g_foot.who);
    g_foot.lower = false, g_foot.walks = false, g_foot.heldSince = g_foot.runsSince = 0;
}

// Inside: true when you have to be pushed because the game keeps walking.
bool tickIndoors(uint64_t now) {
    Foot& f = g_foot;
    f.inside = true;
    if (haveFlag() && !flag(f.who)) {
        setFlag(f.who, true);
        const bool took = flag(f.who);
        f.flagOurs = f.flagOurs || took;
        if (!f.flagTried) host::logLine(std::string("VINCO: run indoors: the usual way of moving is ") + (took ? "on" : "not accepted, limits and push only"));
        f.flagTried = true;
    }
    mayRun(f.who);
    if (!wantsToRun()) return lowerAgain(), false;
    f.lower = mustRun(f.who);
    if (!f.heldSince) f.heldSince = now;
    const Vector3 v = velocityOf(f.who);
    const float speed = onTheMap(v.x, v.y);
    constexpr float kRunsItself = 3.2f;
    constexpr uint64_t kPatience = 600;
    if (f.walks) {  // it may only have been a wall: what the body does without our push decides
        if (speed - f.force * kPerUnit < kRunsItself) f.runsSince = 0;
        else if (!f.runsSince) f.runsSince = now;
        else if (now - f.runsSince >= kPatience) f.walks = false, f.heldSince = now, f.runsSince = 0;
    } else if (now - f.heldSince >= kPatience) {
        if (speed < kRunsItself) {
            f.walks = true, f.slow = speed, f.runsSince = 0;
        } else if (!f.saidOwn) {
            f.saidOwn = true;
            host::logLine(put("VINCO: run indoors: %.1f m/s by the game's own running", speed));
        }
    }
    return f.walks;
}
void tellSprint(float rate, float pace, bool pushed, float speed, uint64_t now) {
    Foot& f = g_foot;
    if (!pushed || pace < kSprint || rate != f.rate) f.sprintSince = 0, f.rate = rate;
    if (!pushed || pace < kSprint) return;
    if (!f.sprintSince) f.sprintSince = now;
    const int key = static_cast<int>(std::lround(rate * 100.f));
    if (now - f.sprintSince < 2500 || std::find(f.told.begin(), f.told.end(), key) != f.told.end()) return;
    f.told.push_back(key);
    host::logLine(put("VINCO: fast run: sprint at x%.2f reaches %.1f m/s", rate, speed));  // tools/log_evidence.py looks for this line
}

}  // namespace

void leaveIndoors() {
    Foot& f = g_foot;
    if (!f.inside) return;
    lowerAgain();
    if (f.flagOurs && exists(f.who)) setFlag(f.who, false);
    f.inside = f.flagTried = f.flagOurs = f.saidOwn = f.saidPushed = false;
}

void tickOnFoot(const Ped& you, const FootRows& rows, uint64_t now) {
    Foot& f = g_foot;
    if (you != f.who) leaveIndoors(), f.pusher.forget(), f.sprintSince = 0, f.who = you;
    const float seconds = f.last && now > f.last ? static_cast<float>(std::min<uint64_t>(now - f.last, 100)) / 1000.f : 0.f;
    f.last = now;
    const bool fast = rows.fast && std::isfinite(rows.rate) && rows.rate > 1.f;
    if ((!fast && !rows.indoors) || !you.valid() || !onFoot(you) || dead(you)) {
        leaveIndoors(), f.pusher.forget(), f.sprintSince = 0;
        return;
    }
    const bool inside = rows.indoors && vh::invoke<int>(0xA89B909E4BE89767ull, you) != 0 &&           // GET_INTERIOR_FROM_ENTITY
                        !vh::invoke<bool>(0x7F07AEBCA854B5CFull, you, FALSE);                         // IS_PED_USING_ANY_SCENARIO
    bool walks = false;
    if (inside) walks = tickIndoors(now);
    else leaveIndoors();
    if (!fast && !walks) return f.force = 0.f, f.pusher.forget();

    const float pace = paceOf(you), rate = fast ? rows.rate : 1.f;
    if (fast && pace > 0.f) moveRate(you, std::min(rate, kMoveRateMost));
    Runner r;
    // Whoever is found to walk does walk, also when the game calls it a run or a sprint: our own lower limit may be what makes it say so.
    r.own = walks ? std::min(pace, kWalk) : pace, r.wanted = (walks ? kRun : pace) * rate;
    r.free = !host::flying() && !occupied(you);
    r.velocity = velocityOf(you), r.front = frontOf(you);
    r.air = inAir(you);
    const Shove s = f.pusher.tick(r, now, seconds);
    f.force = onTheMap(s.right, s.ahead);
    if (s.any()) push(you, s.right, s.ahead);
    if (s.any() && walks && !f.saidPushed) {
        f.saidPushed = true;
        host::logLine(put("VINCO: run indoors: %.1f m/s after 0.6 s: pushed, the game kept walking", f.slow));
    }
    if (s.slower) setVelocity(you, s.velocity);
    if (fast && !walks) tellSprint(rate, pace, s.any() || r.air, onTheMap(r.velocity.x, r.velocity.y), now);
}

// ---- Health -----------------------------------------------------------------------------------------------------------
int Healer::tick(const Ped& p, int health, int most, bool isDead, uint64_t now) {
    if (p != who || now - seen > 3000) who = p, last = health, waitUntil = 0;  // somebody else, or the row was off for a while
    seen = now;
    if (health < last) waitUntil = now + 1500;
    last = health;
    if (isDead || health <= 0 || most <= 0 || health >= most || now < waitUntil) return 0;
    return std::min(most, health + std::max(1, most / 25));
}
namespace {
Healer g_healer;
uint64_t g_nextHeal = 0;
}  // namespace
void regenerate(uint64_t now) {
    if (now < g_nextHeal) return;
    g_nextHeal = now + 500;
    const Ped p = host::me();
    if (!p.valid()) return;
    const auto health = [&] { return vh::invoke<int>(0x158C3F087DC97878ull, p); };                    // GET_ENTITY_HEALTH
    const int is = health(), most = vh::invoke<int>(0x92E8F3C3EA28A89Full, p, FALSE);               // GET_ENTITY_MAX_HEALTH
    if (lastCall != VINCO_CALL_DONE) return;
    const int to = g_healer.tick(p, is, most, dead(p), now);
    if (!to) return;
    vh::invoke<void>(0x742054EA53D89812ull, p, to, Entity{}, FALSE, FALSE);                           // SET_ENTITY_HEALTH
    g_healer.took(health());
}

// ---- The heights we know ----------------------------------------------------------------------------------------------
namespace {

// The places of TRAVEL > Landmarks and the starts of the missions: 327 heights over the whole map.
template <class See>
constexpr void eachKnownPlace(See see) {
    for (const LandmarkGroup& group : kLandmarkGroups)
        for (int i = 0; i < group.count; ++i) see(group.places[i]);
    for (const Landmark& start : kMissionStarts) see(start);
}
constexpr float kHighestPlace = [] {  // a mountain, 402 m
    float most = 0.f;
    eachKnownPlace([&most](const Landmark& p) { most = p.z > most ? p.z : most; });
    return most;
}();

// Each number was picked by leaving every place out once and estimating it from the others (tests/movingtest.cpp repeats that).
constexpr int kNeighbours = 8;          // 4 or 6 leave more bad misses, 12 reach over into other country
constexpr float kOneBlock = 60.f;       // places this close stand in one building: one voice, that of the lowest floor. Five in one tower made 184 m of the harbour
constexpr float kNearEnough = 20.f;     // nearer than a house is long is no better: keeps the weight of a place next door finite
constexpr float kSlope = 0.03f;         // metres the land may rise unseen on each metre to the nearest known place
constexpr float kAlwaysUnsure = 3.f;    // a table in metres, taken on floors, ramps and roofs

}  // namespace

GroundGuess guessGround(float x, float y, float without) {
    struct Near { float away, x, y, z; } around[kNeighbours];
    int count = 0;
    eachKnownPlace([&](const Landmark& p) {
        const float away = onTheMap(p.x - x, p.y - y);
        if (away < without) return;
        Near next{away, p.x, p.y, p.z};
        for (int i = 0; i < count; ++i) {  // the same building: the nearer of the two stays, with the lower height
            if (onTheMap(around[i].x - p.x, around[i].y - p.y) >= kOneBlock) continue;
            next.z = std::min(next.z, around[i].z);
            if (around[i].away <= away) {
                around[i].z = next.z;
                return;
            }
            std::copy(around + i + 1, around + count, around + i), --count;
            break;
        }
        if (count == kNeighbours && around[count - 1].away <= away) return;
        int at = count < kNeighbours ? count++ : count - 1;
        for (; at > 0 && around[at - 1].away > away; --at) around[at] = around[at - 1];
        around[at] = next;
    });
    GroundGuess out;
    if (!count) return out;
    out.nearest = around[0].away;
    std::sort(around, around + count, [](const Near& a, const Near& b) { return a.z < b.z; });
    const auto weight = [](const Near& n) { return 1.f / (n.away + kNearEnough); };
    float all = 0.f, sum = 0.f, apart = 0.f;
    for (int i = 0; i < count; ++i) all += weight(around[i]);
    // The middle one by weight, not the mean: one hill or tower among eight must not lift a plain.
    int middle = 0;
    for (sum = weight(around[0]); sum < all / 2.f && middle + 1 < count; sum += weight(around[middle])) ++middle;
    out.height = around[middle].z, out.highest = around[count - 1].z;
    for (int i = 0; i < count; ++i) apart += weight(around[i]) * std::fabs(around[i].z - out.height);
    out.unsure = kAlwaysUnsure + 2.f * apart / all + kSlope * out.nearest;  // twice how far they lie apart: right for 19 of 20 places
    return out;
}

float holdHeight(int number, bool known, float goal, const GroundGuess& guess) {
    constexpr float kAbove = 10.f, kAboveMost = 30.f;  // over the roof of a usual house; higher up only the ground of fewer places is in reach
    constexpr float kLowest = 10.f;                    // clear of the sea and its waves
    constexpr float kReach = 100.f;                    // ground 200 m away may never load: half of it counts on, and each height takes in half of the last one's
    const float estimated = guess.height + std::clamp(guess.unsure, kAbove, kAboveMost);
    const float first = std::max(known ? goal + kAbove : estimated, kLowest), highest = std::max({first, estimated, kHighestPlace});
    constexpr float kNew = kReach / 2.f;               // closer than this to a height that failed there is hardly any ground it did not reach: left out
    constexpr int kMost = 8;                           // twice what the longest time has room for
    float heights[kMost];
    int count = 0;
    const auto add = [&](float height) {
        height = std::clamp(height, kLowest, highest);
        for (int i = 0; i < count; ++i)
            if (std::fabs(heights[i] - height) < kNew) return;
        if (count < kMost) heights[count++] = height;
    };
    add(first);
    if (known && std::fabs(estimated - first) > kReach) add(estimated);  // a height that does not fit the land round it: that land comes second
    for (float step = kReach; count < kMost && (first + step < highest + kReach || first - step > kLowest - kReach); step += kReach) add(first + step), add(first - step);
    return heights[std::max(number, 0) % count];  // all of them tried: from the first again
}

// ---- Water ------------------------------------------------------------------------------------------------------------
bool waterAbove(float x, float y, float ground, float* height) {
    constexpr float kDamp = 0.3f;       // no deeper than this is a puddle: you stand in it
    constexpr float kSeaLowest = -6.f;  // the row "Water level" takes the sea 5 m down and 20 m up, and it is not quite at 0
    constexpr float kSeaHighest = 21.f;
    constexpr float kDeepest = 60.f;    // a lake behind a dam. More is the water of another place
    constexpr float kFirstAsk = 2.f;    // above the ground, then 6, 14, 30, 62: never from far above, and soon over every shallow water
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(ground)) return false;
    // Water lies no higher than the land that holds it, and that is about what we know round there.
    const GroundGuess land = guessGround(x, y);
    const float bottom = std::max(ground, kSeaLowest), top = std::min(bottom + kDeepest, std::max(kSeaHighest, land.highest + land.unsure));
    if (top <= bottom) return false;
    for (float up = kFirstAsk;; up = up * 2.f + kFirstAsk) {
        const float from = std::min(bottom + up, top + kFirstAsk);
        Out<float> cell;
        const bool found = vh::invoke<bool>(0x5D9D3FC0230C96F5ull, Vector3{x, y, from, 0.f}, cell.cell());  // GET_WATER_HEIGHT_NO_WAVES
        if (lastCall != VINCO_CALL_DONE) return false;
        const float surface = cell.value();
        if (found && std::isfinite(surface) && surface > ground + kDamp && surface >= bottom && surface <= std::min(from, top)) {
            if (height) *height = surface;
            return true;
        }
        if (bottom + up >= top + kFirstAsk) return false;
    }
}

// ---- The waypoint -----------------------------------------------------------------------------------------------------
Waypoint waypointPlace(Vector3* out) {
    constexpr uint32_t kMapsOwnCopy = 0x76CFCE0;  // three floats
    static constexpr float kEdge = 20000.f;
    const auto good = [](Vector3 v) { return usable(v) && std::fabs(v.x) <= kEdge && std::fabs(v.y) <= kEdge && std::fabs(v.z) <= kEdge && (v.x != 0.f || v.y != 0.f); };
    if (!vh::invoke<bool>(0x3954A11BDFD4E440ull)) return Waypoint::none;                              // IS_WAYPOINT_ACTIVE
    Vector3 at = vh::invoke<Vector3>(0x3C0878C4D64CF2F8ull);                                          // _GET_WAYPOINT_COORDS
    if (!good(at)) {
        float copy[3] = {};
        const uint64_t from = image::place(kMapsOwnCopy);
        if (!from || !image::copyOut(from, copy, sizeof copy)) return Waypoint::unreadable;
        at = {copy[0], copy[1], copy[2], 0.f};
        if (!good(at)) return Waypoint::unreadable;
    }
    if (out) *out = {at.x, at.y, at.z, 0.f};
    return Waypoint::found;
}

// ---- Teleport ---------------------------------------------------------------------------------------------------------
namespace {

// A step above the ground: the game sinks nobody into a floor that way, and nobody is hurt.
constexpr float kPersonUp = 1.f, kVehicleUp = 1.5f;
constexpr uint64_t kWatch = 2000;       // falling through shows within one second
constexpr uint64_t kWatchBlind = 8000;  // no ground yet: as long as a fall may take until it comes
// The table hits 98 of 100 places within reach of the first height (holdHeight), so that one gets the most time; what still does not
// come is mostly late and seldom elsewhere. The release test gives a way 16 s, the look afterwards included, and what starts the way
// and each stage of it take a tick: half a second for those. That leaves 13.5 s, room for four heights. Only a landing without any
// ground and a second try take longer, and those are worth a line in the test's log.
constexpr uint64_t kTestAllows = 16000, kTicksBetween = 500;
constexpr uint64_t kFirstHeight = 5000, kNextHeight = 3000, kLongest = kTestAllows - kTicksBetween - kWatch;
constexpr uint64_t kSettle = 600;       // the ground has to stay the same for so long: roofs come in after the terrain
constexpr float kSame = 0.5f;           // m; less is the same ground
constexpr uint64_t kSolidWait = 3000;   // over water "solid" may never come: after this it goes on without
constexpr uint64_t kSecondTry = 5000;   // the longest time for the second try
constexpr uint64_t kBreak = 1000;       // ticks further apart than this: the game stood still or loaded
constexpr uint64_t kPlayedOn = 2000;    // after a break: so long you play and are still frozen, then it is our hold and not the game's
constexpr float kElsewhere = 30.f;      // m from where you are held: somebody else moved you. Being set down shifts a thing by a few metres at most
constexpr float kGoneAway = 8.f;        // m to the side after the landing: you walk or drive
constexpr float kBelow = 3.f;           // m under the ground you were stood on: no kerb, no crouching
constexpr float kFalls = 2.f;           // m/s downwards
constexpr float kSeabed = -1.f;         // ground lower than this is under the sea, whatever the game says about water
constexpr float kWorldEdge = 20000.f;   // the waypoint's limit, twice the map

// The way to dry land: places on a spiral of equal density, each a little further out than the one before.
constexpr float kShoreGrain = 8.f;      // m; about 14 m from place to place, the size of a small island
constexpr float kShoreFar = 200.f;      // further out hardly any ground is loaded
constexpr int kShorePlaces = 625;       // (kShoreFar / kShoreGrain) squared
constexpr int kShoreATick = 8;          // each asks once for ground and up to five times for water; all of them take 1.3 s at 60 pictures
constexpr float kGoldenTurn = 2.39996323f;  // radians
constexpr float kAboveWater = 1.f;      // the shore has to be this much higher than the water: waves

// The way off a roof.
constexpr float kRoof = 4.f;            // m over the height of the goal, and over the street
constexpr float kStreetFar = 150.f;     // m from the goal
constexpr float kCovered = 2.5f;        // m: with the topmost ground so far over a street there is a bridge or a roof over it
constexpr float kKerb = 6.f, kPavement = 25.f;  // m from the middle of the road: beside it, and as far a pavement may be
constexpr int kYardPlaces = 351;         // (kStreetFar / kShoreGrain) squared: no street, so open ground at the height of the goal
constexpr float kYardFlat = 0.6f, kYardStep = 1.5f;  // m: so even the ground has to be so far round it
constexpr float kEdge = 3.f, kEdgeStep = 2.f;        // m: a roof ends in a drop like that within one step, a hill does not
constexpr uint64_t kStreetWait = 3000, kStreetEach = 250;  // ms: the ground there may still be loading

struct Trip {
    enum class Leg { none, held, watched };
    Leg leg = Leg::none;
    Entity thing;                // what is moved: you or your vehicle
    Ped who;                     // you
    Vector3 goal;
    std::string name;
    bool tell = true, ownHeight = false, afloat = false;
    GroundGuess guess;
    uint64_t begun = 0, until = 0, last = 0;  // the clock starts with the first tick

    Vector3 hold;                // where the thing is kept
    bool arrived = false;        // it was seen there
    int height = 0;              // the how many-eth height is tried
    uint64_t heightSince = 0;

    float x = 0.f, y = 0.f;      // where you are to stand: over the goal, or on dry land
    bool found = false;          // there is ground
    float ground = 0.f;
    uint64_t foundAt = 0, sameSince = 0;

    bool shore = false, noShore = false, looking = false;
    int shoreNext = 1;
    float middleX = 0.f, middleY = 0.f, middleGround = 0.f;  // round which it is looked for

    bool street = false, streetDone = false;  // off a roof, onto a street
    uint64_t streetFrom = 0, streetNext = 0;
    int yardNext = 0;            // the how many-eth place beside the building is tried; 0: a street is still looked for
    bool yard = false;           // set down there

    bool blind = false;          // let go without ground
    bool second = false;
    Vector3 landed;
    uint64_t watchUntil = 0;
} g_trip;
Landing g_landing;

struct Stand {
    float z = 0.f;               // the ground or the surface of the water
    const char* where = "";
    bool wet = false;
};
Stand standOver(float x, float y, float ground) {
    Stand s;
    if (waterAbove(x, y, ground, &s.z)) s.where = " (on the water)", s.wet = true;
    else if (ground < kSeabed) s.z = 0.f, s.where = " (sea level)", s.wet = true;
    else s.z = ground;
    return s;
}
float up(const Trip& t) { return t.thing == t.who ? kPersonUp : kVehicleUp; }
bool groundAt(float x, float y, float* z) {
    float is = 0.f;
    if (!host::groundZ({x, y, 0.f, 0.f}, &is) || !std::isfinite(is)) return false;
    *z = is;
    return true;
}
float apart(Vector3 a, Vector3 b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

void keep(Trip& t, Vector3 at) {
    t.hold = at, t.arrived = false;
    host::placeAt(t.thing, at);
}
void letGo(const Trip& t) {
    if (t.leg != Trip::Leg::held || !exists(t.thing)) return;
    if (host::flying() || (t.thing == t.who && host::ownRows().still)) return;  // these go on holding
    freeze(t.thing, false);
}
void over() { g_trip = Trip{}; }
void giveUp(const char* why) {
    host::logLine(std::string("VINCO: teleport: ") + why);
    over();
}

// Lets go at `z` (the ground or the surface there) and looks on for a moment.
void setDown(Trip& t, float z, const std::string& message, uint64_t now) {
    const Vector3 at{t.x, t.y, z + up(t), 0.f};
    host::placeAt(t.thing, at);
    setVelocity(t.thing, {});
    letGo(t);
    if (t.tell && !t.second) host::notify(message);
    host::logLine(put("VINCO: teleport: %s at %.1f %.1f %.1f after %llu ms%s", message.c_str(), at.x, at.y, at.z, static_cast<unsigned long long>(now - t.begun),
                      t.second ? " (second try)" : ""));
    if (t.second || host::flying()) return over();
    t.leg = Trip::Leg::watched, t.landed = at, t.watchUntil = now + (t.blind ? kWatchBlind : kWatch);
}
std::string arrivedText(const Trip& t, const Stand& s) {
    std::string text = "Teleported to " + t.name + s.where;
    if (t.street && g_landing.street) return text + put(" (nearest street, %ld m)", std::lround(onTheMap(t.x - t.goal.x, t.y - t.goal.y)));
    if (t.yard) return text + put(" (nearest open ground, %ld m)", std::lround(onTheMap(t.x - t.goal.x, t.y - t.goal.y)));
    if (t.shore && !s.wet) text += put(" (nearest dry ground, %ld m)", std::lround(onTheMap(t.x - t.goal.x, t.y - t.goal.y)));
    return text;
}
void tellEstimate(const Trip& t, uint64_t now, bool found) {
    const std::string expected = put("VINCO: teleport: ground estimated at %.1f m (+- %.0f m, the nearest known place is %.0f m away)%s", t.guess.height, t.guess.unsure, t.guess.nearest,
                                     t.ownHeight ? put(", the goal says %.1f m", t.goal.z).c_str() : "");
    host::logLine(expected + (found ? put(", found at %.1f m after %llu ms, held at %.0f m, height no. %d", t.ground, static_cast<unsigned long long>(now - t.begun), t.hold.z, t.height + 1)
                                    : put(", found none, %d heights tried", t.height + 1)));
}

// No ground within the longest time.
void setDownBlind(Trip& t, uint64_t now) {
    tellEstimate(t, now, false);
    t.blind = true;
    // A goal's own height is that of a floor: water further below is under a pier, a bridge or a bank whose ground is late, and there you
    // would be caught. 2 m: the table is in whole metres, and a place saved in a boat or swimming lies about so near to the surface.
    constexpr float kOwnUnsure = 2.f;
    const float likely = t.ownHeight ? t.goal.z : t.guess.height;
    float surface = 0.f;
    if (waterAbove(t.x, t.y, likely - (t.ownHeight ? kOwnUnsure : t.guess.unsure), &surface)) return setDown(t, surface, "Teleported to " + t.name + " (on the water)", now);
    setDown(t, likely, put("Ground did not load: placed at the height of %.0f m", likely), now);
}

// A few places further on the spiral. True: there is dry land, and that is where you will stand.
bool lookForShore(Trip& t, uint64_t now) {
    if (!t.looking) t.looking = true, t.middleX = t.x, t.middleY = t.y, t.middleGround = t.ground;
    for (int i = 0; i < kShoreATick; ++i, ++t.shoreNext) {
        if (t.shoreNext > kShorePlaces) {  // none: back over the goal, onto the water
            t.noShore = true, t.shore = false;
            t.x = t.middleX, t.y = t.middleY, t.ground = t.middleGround, t.sameSince = now;
            return false;
        }
        const float n = static_cast<float>(t.shoreNext), away = kShoreGrain * std::sqrt(n), turn = kGoldenTurn * n;
        const float x = t.middleX + away * std::cos(turn), y = t.middleY + away * std::sin(turn);
        float z = 0.f;
        if (!groundAt(x, y, &z) || z <= 0.f || waterAbove(x, y, z - kAboveWater, nullptr)) continue;
        ++t.shoreNext;  // should this one not last, the next is taken
        t.shore = true, t.x = x, t.y = y, t.ground = z, t.foundAt = t.sameSince = now;
        return true;
    }
    return false;
}

// ---- Off a roof -------------------------------------------------------------------------------------------------------
bool inPuddle(float x, float y, float ground) { return waterAbove(x, y, ground - 0.4f, nullptr); }  // also water that is not deep
bool openGround(float x, float y, float about, float by, float* z) {  // ground at this height, nothing over it, dry
    return groundAt(x, y, z) && std::fabs(*z - about) <= by && !inPuddle(x, y, *z);
}
struct Road { Vector3 at; float heading = 0.f; };
bool roadNear(Vector3 from, Road* out) {
    Out<Vector3> node;
    Out<float> heading;
    const bool is = vh::invoke<bool>(0x34DBCCABDC3002B3ull, from, node.cell(), heading.cell(), 1, 3.f, FALSE);  // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING
    const Vector3 at = node.value();
    if (lastCall != VINCO_CALL_DONE || !is || !usable(at) || (at.x == 0.f && at.y == 0.f)) return false;
    *out = {{at.x, at.y, at.z, 0.f}, heading.value()};
    return true;
}
// Where a person stands beside this road: on its pavement, else 6 m to its right, else on it.
Vector3 besideRoad(const Road& r, float ground) {
    float z = 0.f;
    if (host::nativeExists(0x75BE663549E37178ull)) {
        Out<Vector3> cell;
        const bool is = vh::invoke<bool>(0x75BE663549E37178ull, r.at, TRUE, cell.cell(), 0);                       // GET_SAFE_COORD_FOR_PED
        const Vector3 p = cell.value();
        if (lastCall == VINCO_CALL_DONE && is && usable(p) && onTheMap(p.x - r.at.x, p.y - r.at.y) <= kPavement && std::fabs(p.z - ground) <= kRoof && openGround(p.x, p.y, ground, 2.f, &z)) return {p.x, p.y, z, 0.f};
    }
    const float x = r.at.x + kKerb * std::cos(r.heading), y = r.at.y + kKerb * std::sin(r.heading);
    if (std::isfinite(r.heading) && openGround(x, y, ground, 0.6f, &z)) return {x, y, z, 0.f};
    return {r.at.x, r.at.y, ground, 0.f};
}
enum class Street { found, none, high };  // high: no street lies lower than this, so it is no roof but a hill
Street lookForStreet(const Trip& t, bool roof, Vector3* out) {
    if (!host::nativeExists(0x34DBCCABDC3002B3ull)) return Street::none;
    float best = kStreetFar;
    Road road;
    float ground = 0.f;
    bool any = false, lower = false;
    // The nearest one may lie under a bridge or be too high: so it is asked from places round the goal as well.
    for (int i = 0; i < 13; ++i) {
        const float away = i == 0 ? 0.f : i < 7 ? 45.f : 100.f, turn = 1.0471976f * static_cast<float>(i);
        Road r;
        if (!roadNear({t.goal.x + away * std::cos(turn), t.goal.y + away * std::sin(turn), t.goal.z, 0.f}, &r)) continue;
        const float far_ = onTheMap(r.at.x - t.goal.x, r.at.y - t.goal.y);
        if (far_ > kStreetFar) continue;
        any = true;
        if (roof && t.ground <= r.at.z + kRoof) continue;
        lower = true;
        float z = 0.f;
        if (far_ < best && openGround(r.at.x, r.at.y, r.at.z, kCovered, &z)) best = far_, road = r, ground = z;
    }
    if (best >= kStreetFar) return any && !lower ? Street::high : Street::none;
    *out = t.thing == t.who ? besideRoad(road, ground) : Vector3{road.at.x, road.at.y, ground, 0.f};
    return Street::found;
}
// Between the goal and this place the topmost ground drops like the edge of a roof. Else it is a slope, and you stand on a hill.
bool edgeBetween(const Trip& t, float x, float y) {
    const float far_ = onTheMap(x - t.x, y - t.y);
    float before = t.ground;
    for (float way = kEdgeStep; way < far_ + kEdgeStep; way += kEdgeStep) {
        const float part = std::min(way / far_, 1.f);
        float z = 0.f;
        if (!groundAt(t.x + (x - t.x) * part, t.y + (y - t.y) * part, &z)) continue;
        if (before - z > kEdge) return true;
        before = z;
    }
    return false;
}
// On a roof and no street near (2026-12-28: the airport, the prison, the observatory): open ground as high as the goal, a few places each tick.
// True: it is still being looked for, or you are taken there.
bool toYard(Trip& t, uint64_t now) {
    for (int i = 0; i < kShoreATick && t.yardNext <= kYardPlaces; ++i) {
        const float n = static_cast<float>(t.yardNext++), away = kShoreGrain * std::sqrt(n), turn = kGoldenTurn * n;
        const float x = t.goal.x + away * std::cos(turn), y = t.goal.y + away * std::sin(turn);
        float z = 0.f, side = 0.f;
        if (!openGround(x, y, t.goal.z, kRoof, &z)) continue;
        bool flat = true;
        for (int k = 0; k < 4 && flat; ++k) flat = groundAt(x + (k < 2 ? kYardStep - 2.f * kYardStep * static_cast<float>(k) : 0.f), y + (k < 2 ? 0.f : kYardStep - 2.f * kYardStep * static_cast<float>(k - 2)), &side) && std::fabs(side - z) <= kYardFlat;
        if (!flat) continue;
        t.streetDone = true;
        if (!edgeBetween(t, x, y)) {
            host::logLine(put("VINCO: teleport: the ground falls gently to %.1f %.1f %.1f: a hill, it stays", x, y, z));
            return false;
        }
        host::logLine(put("VINCO: teleport: a roof, %.1f m over the goal's height, no street near is free: to open ground at %.1f %.1f %.1f", t.ground - t.goal.z, x, y, z));
        t.yard = true, t.x = x, t.y = y, t.ground = z, t.foundAt = t.sameSince = now;
        return true;
    }
    if (t.yardNext <= kYardPlaces) return true;
    t.streetDone = true, g_landing.roof = true;
    host::logLine(put("VINCO: teleport: the ground is %.1f m over the goal's height, no street near is free and no open ground: it stays", t.ground - t.goal.z));
    return false;
}
// True: it is still being looked for, or you are taken there.
bool toStreet(Trip& t, uint64_t now) {
    if (!t.street || t.streetDone) return false;
    const bool roof = t.ground > t.goal.z + kRoof;
    if (!roof && !inPuddle(t.x, t.y, t.ground)) return t.streetDone = true, false;
    if (t.yardNext) return toYard(t, now);
    if (!t.streetFrom) t.streetFrom = now;
    if (now < t.streetNext) return true;
    t.streetNext = now + kStreetEach;
    Vector3 to;
    const Street is = lookForStreet(t, roof, &to);
    if (is == Street::none && now - t.streetFrom < kStreetWait) return true;
    if (roof && is == Street::none) return t.yardNext = 1, true;
    t.streetDone = true;
    if (is != Street::found) {
        host::logLine(put("VINCO: teleport: %s %.1f m over the goal's height, %s", roof ? "the ground is" : "shallow water,", t.ground - t.goal.z, is == Street::high ? "but no street lies lower: a hill" : "and no street near is free: it stays"));
        return false;
    }
    host::logLine(put("VINCO: teleport: %s %.1f m over the goal's height: to the street at %.1f %.1f %.1f", roof ? "a roof," : "shallow water,", t.ground - t.goal.z, to.x, to.y, to.z));
    g_landing.street = true;
    t.x = to.x, t.y = to.y, t.ground = to.z, t.foundAt = t.sameSince = now;
    return true;
}

// After a break you are elsewhere, with the same body. Was a save loaded, nothing of it is ours to touch; did the game only move you, our
// hold is still on you and nobody else would take it off. What tells the two apart: a loaded game does not leave you frozen once you play.
struct Left {
    Entity thing;
    Ped who;
    uint64_t playsSince = 0, last = 0;
} g_left;
void tickLeft(uint64_t now) {
    Left& l = g_left;
    if (!l.thing.valid()) return;
    const uint64_t since = now > l.last ? now - l.last : 0;
    l.last = now;
    if (!host::playing() || since > kBreak) {
        l.playsSince = 0;
        return;
    }
    const bool yours = host::me() == l.who && host::mover() == l.thing && exists(l.thing);
    const bool heldAnyway = host::flying() || (l.thing == l.who && host::ownRows().still);
    if (!yours || heldAnyway || !host::nativeExists(0xA848BFF0F7C2B682ull) || !vh::invoke<bool>(0xA848BFF0F7C2B682ull, l.thing)) return void(l = Left{});  // _IS_ENTITY_FROZEN
    if (!l.playsSince) l.playsSince = now;
    if (now - l.playsSince < kPlayedOn) return;
    freeze(l.thing, false);
    host::logLine("VINCO: teleport: let go, you were still held after the break");
    l = Left{};
}

void tickHeld(Trip& t, uint64_t now) {
    const Vector3 at = coordsOf(t.thing);
    if (!usable(at) || apart(at, t.hold) > kElsewhere) {
        if (t.arrived) return letGo(t), giveUp("given up, something else moved you");
        host::placeAt(t.thing, t.hold);
    } else {
        t.arrived = true;
    }
    freeze(t.thing, true);  // each tick: a row that goes off lets go of you
    setVelocity(t.thing, {});

    float z = 0.f;
    const bool there = groundAt(t.x, t.y, &z), late = now >= t.until;
    if (there && (!t.found || std::fabs(z - t.ground) > kSame)) {
        const bool first = !t.found;
        t.found = true, t.ground = z, t.sameSince = now;
        if (first) t.foundAt = now, tellEstimate(t, now, true);
    } else if (!there) {
        t.sameSince = now;
    }
    vh::invoke<void>(0x9D5FCC36F5C8DF0Eull, Vector3{t.x, t.y, t.found ? t.ground : t.hold.z, 0.f});       // REQUEST_COLLISION_AT_COORD
    if (!t.found) {
        if (late) return setDownBlind(t, now);
        if (now - t.heightSince < (t.height ? kNextHeight : kFirstHeight)) return;
        ++t.height, t.heightSince = now;
        return keep(t, {t.x, t.y, holdHeight(t.height, t.ownHeight, t.goal.z, t.guess), 0.f});
    }

    // There is ground: you are kept where you will stand, so that this place loads completely.
    Stand s = standOver(t.x, t.y, t.ground);
    const auto down = [&] {
        const Vector3 to{t.x, t.y, s.z + up(t), 0.f};
        if (apart(to, t.hold) > kSame) keep(t, to);
    };
    down();
    if (late) return g_landing.roof = t.street && !t.streetDone && !s.wet && t.ground > t.goal.z + kRoof, setDown(t, s.z, arrivedText(t, s), now);
    if (now - t.sameSince < kSettle) return;
    const bool solid = vh::invoke<bool>(0xAD4630A3414E9FF6ull, t.thing);                                  // HAS_COLLISION_LOADED_AROUND_ENTITY
    if (s.wet && !t.afloat && !t.noShore) {
        if (!t.looking && !solid && now - t.foundAt < kSolidWait) return;
        if (lookForShore(t, now) || t.noShore) s = standOver(t.x, t.y, t.ground), down();
        return;
    }
    if (!t.shore && !s.wet && toStreet(t, now)) return;
    if (solid || (s.wet && now - t.foundAt >= kSolidWait)) setDown(t, s.z, arrivedText(t, s), now);
}

// Up again, once: onto this ground, held until it is solid.
void putUp(Trip& t, float x, float y, float ground, uint64_t now) {
    t.leg = Trip::Leg::held, t.second = true, t.until = now + kSecondTry;
    t.blind = false;  // the search for dry land has not begun then: it needs ground
    t.x = x, t.y = y, t.ground = ground, t.found = true, t.foundAt = t.sameSince = now;
    freeze(t.thing, true);
    keep(t, {x, y, standOver(x, y, ground).z + up(t), 0.f});
}
void tickWatched(Trip& t, uint64_t now) {
    const Vector3 at = coordsOf(t.thing);
    if (host::flying() || !usable(at) || onTheMap(at.x - t.landed.x, at.y - t.landed.y) > kGoneAway) return over();
    float z = 0.f;
    const bool there = groundAt(at.x, at.y, &z);
    if (t.blind) {
        if (there) {
            if (at.z < z || velocityOf(t.thing).z < -kFalls) return putUp(t, at.x, at.y, z, now);
            if (at.z - z < kBelow) return over();  // you stand on it; higher up the fall may only be beginning
        }
    } else if (at.z < t.ground - kBelow && (!there || at.z < z - kBelow)) {  // the second half: no, you stepped off an edge
        return putUp(t, t.x, t.y, t.ground, now);
    }
    if (now >= t.watchUntil) over();
}

}  // namespace

Answer teleportTo(Vector3 place, const std::string& name, bool tell, bool street) {
    const auto no = [tell](Outcome outcome, const char* why) {
        const Answer a{outcome, 0, why};
        if (tell) host::tell(a);
        return a;
    };
    if (!usable(place) || std::fabs(place.x) > kWorldEdge || std::fabs(place.y) > kWorldEdge || std::fabs(place.z) > kWorldEdge)
        return no(Outcome::refused, "Teleport: this place cannot be read");
    const Ped who = host::me();
    const Entity thing = host::mover();
    if (!exists(who) || !exists(thing) || dead(who)) return no(Outcome::refused, "Teleport: only while you play");

    const Trip was = g_trip;
    const bool underWay = was.leg != Trip::Leg::none;
    if (underWay && was.thing != thing) letGo(was);
    Trip t;
    t.leg = Trip::Leg::held, t.thing = thing, t.who = who;
    t.goal = {place.x, place.y, place.z, 0.f}, t.x = place.x, t.y = place.y, t.name = name, t.tell = tell, t.street = street;
    t.ownHeight = place.z != 0.f;
    const bool vehicle = thing != who;
    // A boat held in the air, or let go there because no ground came, is still a boat.
    if (was.thing == thing && (was.leg == Trip::Leg::held || was.blind)) t.afloat = was.afloat;
    else t.afloat = vehicle ? inWater(thing) : vh::invoke<bool>(0xED6A4B3D621CD89Cull, who);           // IS_PED_SWIMMING
    t.guess = guessGround(place.x, place.y);
    t.hold = {place.x, place.y, holdHeight(0, t.ownHeight, place.z, t.guess), 0.f};
    const Vector3 from = coordsOf(thing);
    host::logLine(put("VINCO: teleport: begins at %.1f %.1f %.1f, %s, to %.1f %.1f %.1f", from.x, from.y, from.z, t.afloat ? "afloat" : vehicle ? "in a vehicle" : "on foot", place.x, place.y,
                      place.z));
    // "Undo last teleport" leads to where it all began, not into the air over the first goal.
    underWay ? host::placeAt(thing, t.hold) : host::teleport(thing, t.hold);
    freeze(thing, true);
    setVelocity(thing, {});
    g_trip = std::move(t), g_left = Left{}, g_landing = Landing{};
    return {Outcome::waiting, 0, ""};
}
Answer teleportToWaypoint() {
    Vector3 at{};
    switch (waypointPlace(&at)) {
    case Waypoint::found: return teleportTo(at, "the waypoint");
    case Waypoint::none: {
        const Answer a{Outcome::refused, 0, "No waypoint set"};
        return host::tell(a), a;
    }
    case Waypoint::unreadable: break;
    }
    const Answer a{Outcome::unreadable, 0, "Waypoint position not readable"};
    return host::tell(a), a;
}
Landing lastLanding() { return g_landing; }
bool teleportRunning() { return g_trip.leg != Trip::Leg::none; }
Held held() {
    if (g_trip.leg == Trip::Leg::held) return {g_trip.thing, true, g_trip.goal};
    return {g_left.thing, false, {}};
}
void stopTeleport() {
    letGo(g_trip);
    over();
}

void tickTeleport(uint64_t now) {
    Trip& t = g_trip;
    if (t.leg == Trip::Leg::none) return tickLeft(now);
    const bool held = t.leg == Trip::Leg::held;
    if (!t.begun) t.begun = t.heightSince = t.last = now, t.until = now + kLongest;
    const uint64_t since = now > t.last ? now - t.last : 0;
    t.last = std::max(t.last, now);
    if (since > kBreak) {  // before all else: after a load the numbers of old things may belong to new ones
        const Vector3 at = exists(t.thing) ? coordsOf(t.thing) : Vector3{};
        const bool still = exists(t.thing) && usable(at) && (held ? apart(at, t.hold) <= kElsewhere : onTheMap(at.x - t.landed.x, at.y - t.landed.y) <= kElsewhere);
        if (!still) {
            if (held && exists(t.thing)) g_left = {t.thing, t.who, 0, now};
            return giveUp("given up after a break");
        }
        for (uint64_t* time : {&t.begun, &t.until, &t.heightSince, &t.foundAt, &t.sameSince, &t.watchUntil}) *time += since;  // a pause is no waiting
    }
    if (!exists(t.thing)) return giveUp("given up, what was moved is gone");
    if (exists(t.who) && dead(t.who)) return letGo(t), giveUp("given up, you died");
    if (host::me() != t.who || host::mover() != t.thing) {
        if (!held) return over();  // you have arrived: getting out is your business
        letGo(t);
        const std::string message = "Teleport stopped: you changed vehicle or character";
        if (t.tell && !t.second) host::notify(message);
        host::logLine("VINCO: teleport: " + message);
        return over();
    }
    held ? tickHeld(t, now) : tickWatched(t, now);
}

void startAnew() { g_trip = Trip{}, g_landing = Landing{}, g_left = Left{}, g_foot = Foot{}, g_healer = Healer{}, g_nextHeal = 0; }

}  // namespace vinco::moving
