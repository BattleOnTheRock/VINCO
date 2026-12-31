// What the menu made comes down onto the ground: which height, when to look again, when to stop. No game in here: menu/set_down.inc asks the
// game and does what is said here. Followed by tests/setdowntest.cpp.
//
// The game makes a thing at the height it is told and leaves it asleep there, so it hangs. Metres; a height is that of the thing's middle,
// a heading is in radians, forward is (-sin h, cos h). NAN: nobody knows. The game says 0 for a ground it has not loaded: that is NAN here.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace vhdown {
enum class Kind { car, craft, person, animal, thing };  // car: everything on wheels, aircraft too; craft: made for the water, no wheels to ask for
inline bool vehicle(Kind k) { return k == Kind::car || k == Kind::craft; }
inline bool alive(Kind k) { return k == Kind::person || k == Kind::animal; }

// ---- The size of a model: its lowest and its highest point against its middle.
struct Size { float low = NAN, high = NAN; };
struct Reach { float down = 0.f, up = 0.f; bool known = false; };  // known: from the model, else a usual one of its kind
inline Reach reachOf(Kind k, const Size& s) {
    struct Usual { float least, most, down, up; };  // what is believed, and what is taken instead of the unbelievable
    const Usual u = k == Kind::car      ? Usual{0.1f, 8.f, 0.6f, 0.9f}
                    : k == Kind::craft  ? Usual{0.1f, 15.f, 1.f, 1.f}
                    : k == Kind::person ? Usual{0.85f, 1.2f, 1.f, 0.9f}  // a person's middle is about 1 m up, whatever the model says
                    : k == Kind::animal ? Usual{0.02f, 3.f, 0.5f, 0.5f}
                                        : Usual{-1.f, 40.f, 0.5f, 0.5f};  // the middle of a thing may lie on its bottom, or a little under it
    const float down = -s.low, tall = s.high - s.low;
    if (!std::isfinite(down) || !std::isfinite(tall) || tall < 0.01f || tall > 80.f || down < u.least || down > u.most) return {u.down, u.up, false};
    return {down, s.high, true};
}

// ---- The floor of a place. ASK(x, y, from, &z): the first ground below FROM, false when there is none.
constexpr float kHip = 1.f;    // the middle of a standing person over their feet
constexpr float kHead = 1.2f;  // so far over the last ground the next one is looked for: under every ceiling, over every slope one can walk
constexpr float kPace = 0.5f;
template <class Ask> float groundFrom(const Ask& ask, float x, float y, float from) {
    float z = NAN;
    return ask(x, y, from, &z) && std::isfinite(z) && z != 0.f && z <= from ? z : NAN;
}
// Asked from where the player stands, half a metre at a time towards the place: uphill the question climbs along and never begins inside
// the hill, and in a room it stays under the ceiling. It never begins lower than where the player is, so a gap on the way does not count.
struct Spot { float x = 0.f, y = 0.f, z = 0.f; };
template <class Ask> float floorOn(const Spot& you, float x, float y, const Ask& ask) {
    if (!std::isfinite(you.x + you.y + you.z + x + y)) return NAN;
    const float feet = you.z - kHip, far_ = std::hypot(x - you.x, y - you.y);
    const int steps = std::clamp(static_cast<int>(std::ceil(far_ / kPace)), 1, 40);
    float last = feet, z = NAN;
    for (int i = 1; i <= steps; ++i) {
        const float k = static_cast<float>(i) / static_cast<float>(steps);
        z = groundFrom(ask, you.x + (x - you.x) * k, you.y + (y - you.y) * k, std::max(last, feet) + kHead);
        if (std::isfinite(z)) last = z;
    }
    return z;  // of the last step: the place itself
}
// How much higher than FLOOR the ground is under one end of a vehicle, AWAY metres from its middle. Steeper than that is a wall or a kerb.
constexpr float kSteepest = 0.8f;
template <class Ask> float riseAt(float floor, float x, float y, float away, const Ask& ask) {
    const float z = groundFrom(ask, x, y, floor + kSteepest * away + 0.3f);
    return std::isfinite(z) && z > floor && z - floor <= kSteepest * away ? z - floor : 0.f;
}

// ---- One thing on its way down.
struct Look {  // what the game says of it now
    bool there = true, wet = false;          // wet: it is in the water
    bool held = false;                       // tied to something, or held where it is
    bool taken = false;                      // somebody drives it; it ragdolls; it sits in a vehicle
    float x = 0.f, y = 0.f, z = 0.f;
    float height = NAN;                      // the game's own number for its middle over the ground
    // only looked for while job.asksFloor():
    float floor = NAN, surface = NAN;        // the surface of the water there
    float top = NAN;                         // of the vehicle or thing that stands at this very place
    float rise = 0.f;                        // the highest riseAt() of its ends
};
enum class Do { nothing, wake, put };
struct Order { Do what = Do::nothing; float z = 0.f; bool push = false, wheels = false; };  // push: a little speed downwards
enum class End { none, stands, rests, water, noGround, tooDeep, gone, its_own, held, sinks };
inline const char* said(End e) {
    switch (e) {
        case End::none: return "on its way";
        case End::stands: return "stands";
        case End::rests: return "rests, higher or lower than its model says";
        case End::water: return "left to the water";
        case End::noGround: return "given up, the ground there is not known";
        case End::tooDeep: return "left where it was made, the ground is too far down";
        case End::gone: return "it went away meanwhile";
        case End::its_own: return "it moves by itself or somebody has it";
        case End::held: return "it is tied or held";
        case End::sinks: return "given up, it does not stay on the ground";
    }
    return "?";
}
constexpr uint64_t kAgain = 300, kGroundWaits = 5000, kLongest = 9000;  // ms
constexpr int kMostTries = 4;
constexpr float kDeepest = 100.f, kOwnWay = 0.6f, kDeep = 0.5f;
inline float marginOf(Kind k) { return vehicle(k) ? 0.05f : alive(k) ? 0.02f : 0.f; }  // the last bit is the game's; a thing without physics never falls
inline float hangsFrom(Kind k) { return vehicle(k) ? 0.3f : alive(k) ? 0.2f : 0.1f; }  // more than this under it is hanging

struct Job {
    Kind kind = Kind::thing;
    Reach reach;
    Spot made;
    uint64_t since = 0, next = 0;
    int looks = 0, tries = 0;
    float floor = NAN, placed = NAN, rise = 0.f, last = NAN;  // last: how high it was at the last look
    Spot put;
    bool stacked = false;                       // it stands on something that stood there already
    float before = NAN, after = NAN;            // its middle over the floor
    End end = End::none;

    void begin(Kind k, const Size& size, const Spot& at, uint64_t now) { *this = Job{}, kind = k, reach = reachOf(k, size), made = at, since = next = now; }
    bool over() const { return end != End::none; }
    bool due(uint64_t now) const { return !over() && now >= next; }
    bool asksFloor() const { return !std::isfinite(placed); }

    Order step(const Look& l, uint64_t now) {
        const bool fresh = looks++ == 0;  // right after it was made: the one time it is moved whatever it does
        next = now + kAgain;
        if (!l.there) return finish(End::gone);
        if (!std::isfinite(l.x + l.y + l.z)) return now - since > kGroundWaits ? finish(End::noGround) : Order{};
        if (std::isfinite(placed)) after = middleOver(l);
        if (l.wet) return finish(End::water);
        if (l.held) return finish(End::held);
        const Spot& from = asksFloor() ? made : put;
        if (!fresh && (l.taken || std::hypot(l.x - from.x, l.y - from.y) > kOwnWay)) {
            finish(End::its_own);
            return asksFloor() ? Order{Do::wake} : Order{};  // driven off before the ground was known: it may fall now
        }
        return asksFloor() ? first(l, now, fresh) : again(l, now);
    }
    // After PUT and what the game itself did about the wheels: how high is it now? True: that went wrong, back to where it was put.
    bool strayed(float z) {
        const bool bad = !std::isfinite(z) || z > placed + 0.5f || z < placed - rise - 0.5f;
        last = bad ? placed : z;
        return bad;
    }

private:
    Order finish(End e) { return end = e, Order{}; }
    // The game's own number is proof, but 0 means that it does not know the ground, and it does not know what we stand it on.
    float middleOver(const Look& l) const { return stacked || !std::isfinite(l.height) || l.height == 0.f ? l.z - floor : l.height; }
    Order place(const Spot& at) {
        ++tries, placed = last = floor + rise + reach.down + marginOf(kind), put = {at.x, at.y, placed};
        return {Do::put, placed, alive(kind), kind == Kind::car};
    }
    Order wake() { return ++tries, Order{Do::wake, 0.f, kind != Kind::thing, false}; }

    Order first(const Look& l, uint64_t now, bool fresh) {
        if (!fresh && std::fabs(l.z - made.z) > (kind == Kind::thing ? 0.04f : 0.3f)) return finish(End::its_own);  // it falls or flies, or the player moves it
        const bool late = now - since >= kGroundWaits;
        // What stands there already carries it: a car, a pier or a platform made of things, also where the game knows no ground under it.
        stacked = std::isfinite(l.top) && !(l.top <= l.floor + 0.1f) && !(l.top <= l.surface);
        // Over water nothing is put down: it drops in by itself. Water far over it is none, that is a cellar beside the sea. Without any
        // ground it may only be ground that is not loaded yet, and it would fall through: that is waited for first.
        const bool water = !stacked && std::isfinite(l.surface) && l.surface < l.z + 1.5f && (std::isfinite(l.floor) ? l.floor <= l.surface - kDeep : late);
        if (water) return finish(End::water), Order{Do::wake};
        const float base = stacked ? l.top : l.floor;
        if (!std::isfinite(base)) return late ? finish(End::noGround) : Order{};
        before = l.z - base;
        if (before > kDeepest) return after = before, finish(End::tooDeep);
        floor = base;
        rise = vehicle(kind) && !stacked && std::isfinite(l.rise) ? std::clamp(l.rise, 0.f, 2.5f) : 0.f;
        return place({l.x, l.y, l.z});
    }
    Order again(const Look& l, uint64_t now) {
        const float was = std::exchange(last, l.z), gap = after - reach.down;
        if (now - since > kLongest) return finish(gap > hangsFrom(kind) ? End::rests : End::stands);
        if (l.z < floor - 0.3f && l.z < floor + reach.down - kDeep)  // it fell through
            return tries < kMostTries ? place({l.x, l.y, l.z}) : finish(End::sinks);
        if (gap <= hangsFrom(kind)) return finish(End::stands);
        // The game has put it back to where it was made.
        if (std::fabs(l.z - made.z) < 0.05f && std::fabs(placed - made.z) > 0.2f) return tries < kMostTries ? place({l.x, l.y, l.z}) : finish(End::rests);
        if (l.z > was + 0.3f) return finish(End::its_own);     // it flies up, or the player lifts it
        if (std::fabs(l.z - was) > 0.03f) return {};           // it still comes down
        if (std::fabs(l.z - placed) < 0.05f && tries < kMostTries) return wake();  // asleep where we let go of it
        return finish(End::rests);  // the ground holds it there: its wheels or feet reach lower than the model says
    }
};

// How high the top of J is when it stands at this very place, for the next one: two in one place would throw each other away.
inline float topOf(const Job& j, float x, float y) {
    if (alive(j.kind) || !std::isfinite(j.placed) || std::hypot(x - j.put.x, y - j.put.y) > 1.f || j.reach.down + j.reach.up > 3.5f) return NAN;
    return j.placed + j.reach.up;
}

// ---- For the release test: is the gap that was measured under it one that nobody sees?
inline bool looksDown(Kind k, float gap) { return std::isfinite(gap) && gap > -0.15f && gap <= hangsFrom(k); }
}  // namespace vhdown
