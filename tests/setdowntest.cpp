// What the menu made comes down onto the ground (menu/set_down_core.h), in a small made-up world: floors above each other, ground that is not
// loaded, water, things that sleep in the air until they are woken, that walk off, are driven away or vanish.
#include "../menu/set_down_core.h"

#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "support/check.h"

using namespace vhdown;

namespace {
constexpr float kNan = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
std::string num(float v) { return std::to_string(v); }

struct World {
    std::vector<std::function<float(float, float)>> floors;  // ground, floors and roofs: NAN where there is none
    bool loaded = true, zero = true;                         // zero: what is not known is answered with "yes, 0"
    float water = kNan;
    mutable int asked = 0;
    bool operator()(float x, float y, float from, float* z) const {
        ++asked;
        float best = kNan;
        if (loaded) for (const auto& f : floors) if (const float h = f(x, y); std::isfinite(h) && h <= from && !(h <= best)) best = h;
        if (!std::isfinite(best)) return zero ? (*z = 0.f, true) : false;
        return *z = best, true;
    }
};
World flat(float z) { return {{[z](float, float) { return z; }}}; }
World slope(float level, float perMetre) { return {{[=](float, float y) { return level + perMetre * y; }}}; }  // uphill to the north

// Something the game made. It sleeps where it is until it is woken; then it falls until its own feet stand.
struct Body {
    Kind kind = Kind::car;
    Size size{-0.4f, 0.9f};
    float feet = 0.4f;           // how far it really reaches down
    float x = 0.f, y = 4.f, z = 0.f, vx = 0.f, vz = 0.f;
    bool there = true, awake = false, driven = false, stubborn = false;  // stubborn: waking it does nothing
    float heading = 0.f, longer = 2.2f, wide = 0.9f;
    std::function<void(Body&, uint64_t)> also;
    int puts = 0, wakes = 0;
    float lowest = 1e9f, highest = -1e9f;
    Job job;
};
struct Run {
    World world;
    Spot you{0.f, 0.f, 1.f};
    std::vector<Body> all;
    uint64_t now = 1000000;
    float under(const Body& b) const {  // the ground that carries it: the first one below its middle, or it is stuck in it
        float g = kNan;
        for (const auto& f : world.floors) if (const float h = f(b.x, b.y); std::isfinite(h) && h <= b.z + 0.01f && !(h <= g)) g = h;
        return g;
    }
    void look(Body& b) {
        Look l;
        if (!(l.there = b.there)) return void(b.job.step(l, now));
        l.x = b.x, l.y = b.y, l.z = b.z, l.taken = b.driven;
        l.wet = std::isfinite(world.water) && b.z - b.feet < world.water;
        const float g = world.loaded ? under(b) : kNan;
        l.height = std::isfinite(g) ? b.z - g : 0.f;
        if (b.job.asksFloor()) {
            l.floor = floorOn(you, b.x, b.y, world);
            if (std::isfinite(world.water) && (!std::isfinite(l.floor) || world.water > l.floor)) l.surface = world.water;
            for (const Body& o : all) if (const float t = &o == &b ? kNan : topOf(o.job, b.x, b.y); std::isfinite(t) && !(t <= l.top)) l.top = t;
            if (vehicle(b.kind) && std::isfinite(l.floor))
                for (const float way : {1.f, -1.f}) {
                    const float sx = -std::sin(b.heading), sy = std::cos(b.heading), a = b.longer * 0.7f * way, s = b.wide * 0.8f * way;
                    l.rise = std::max({l.rise, riseAt(l.floor, b.x + sx * a, b.y + sy * a, std::fabs(a), world), riseAt(l.floor, b.x + sy * s, b.y - sx * s, std::fabs(s), world)});
                }
        }
        const Order o = b.job.step(l, now);
        if (o.what == Do::put) ++b.puts, b.z = o.z, b.vz = 0.f, b.job.strayed(b.z);
        if (o.what == Do::wake) ++b.wakes;
        if (o.what != Do::nothing && !b.stubborn) b.awake = true;
    }
    Body& make(Body b) {
        b.job.begin(b.kind, b.size, {b.x, b.y, b.z}, now);
        all.push_back(std::move(b));
        look(all.back());
        return all.back();
    }
    void run(uint64_t ms) {
        for (const uint64_t until = now + ms; now < until;) {
            now += 16;
            for (Body& b : all) {
                if (!b.there) { if (b.job.due(now)) look(b); continue; }
                if (b.awake) {
                    b.vz -= 9.8f * 0.016f, b.z += b.vz * 0.016f;
                    float g = under(b);
                    for (const Body& o : all)  // it may stand on another one
                        if (&o != &b && o.there && std::hypot(o.x - b.x, o.y - b.y) < 1.f && o.z + o.size.high <= b.z && !(o.z + o.size.high <= g)) g = o.z + o.size.high;
                    if (std::isfinite(g) && b.z < g + b.feet) b.z = g + b.feet, b.vz = 0.f;
                }
                b.x += b.vx * 0.016f;
                if (b.also) b.also(b, now);
                b.lowest = std::min(b.lowest, b.z), b.highest = std::max(b.highest, b.z);
                if (b.job.due(now)) look(b);
            }
        }
    }
};
Body car(float z) { Body b; b.z = z; return b; }
Body person(float z) { Body b; b.kind = Kind::person, b.size = {-1.f, 0.9f}, b.feet = 1.f, b.z = z; return b; }
Body animal(float z, float feet) { Body b; b.kind = Kind::animal, b.size = {-feet, feet}, b.feet = feet, b.z = z; return b; }
Body thing(float z, float down, float up) { Body b; b.kind = Kind::thing, b.size = {-down, up}, b.feet = down, b.z = z, b.stubborn = true; return b; }  // the game holds it fixed

bool ends(const char* what, const Body& b, End want) { return check(what, b.job.end == want, said(b.job.end)); }
bool stands(const char* what, const Run& r, const Body& b, float slack = 0.06f) {
    const float gap = b.z - r.under(b) - b.feet;
    return ends(what, b, End::stands) & check(std::string(what) + ": nothing under it, and it is not in the ground", gap > -0.03f && gap < slack, "gap " + num(gap));
}

void sizes() {
    const auto is = [](const char* what, Kind k, Size s, float down, bool known) {
        const Reach r = reachOf(k, s);
        check(what, std::fabs(r.down - down) < 0.001f && r.known == known && std::isfinite(r.up), num(r.down) + (r.known ? " known" : " usual"));
    };
    is("a car by its model", Kind::car, {-0.4f, 0.9f}, 0.4f, true);
    is("a car without a size", Kind::car, {0.f, 0.f}, 0.6f, false);
    is("a car, not a number", Kind::car, {kNan, kNan}, 0.6f, false);
    is("a car, endless", Kind::car, {-kInf, kInf}, 0.6f, false);
    is("a car, huge", Kind::car, {-500.f, 500.f}, 0.6f, false);
    is("a car whose lowest point is over its middle", Kind::car, {0.3f, 1.6f}, 0.6f, false);
    is("a big plane", Kind::car, {-3.2f, 6.f}, 3.2f, true);
    is("a yacht", Kind::craft, {-9.f, 12.f}, 9.f, true);
    is("a person", Kind::person, {-0.98f, 0.9f}, 0.98f, true);
    is("a person whose size begins at the feet", Kind::person, {0.f, 1.9f}, 1.f, false);
    is("a person of three metres", Kind::person, {-3.f, 3.f}, 1.f, false);
    is("a cat", Kind::animal, {-0.15f, 0.2f}, 0.15f, true);
    is("an animal without a size", Kind::animal, {0.f, 0.f}, 0.5f, false);
    is("a thing whose middle is its bottom", Kind::thing, {0.f, 1.2f}, 0.f, true);
    is("a thing whose middle lies a little under it", Kind::thing, {0.05f, 1.2f}, -0.05f, true);
    is("a thing far over its middle", Kind::thing, {7.f, 9.f}, 0.5f, false);
    is("a flat thing of a millimetre", Kind::thing, {0.f, 0.001f}, 0.5f, false);
    is("a thing, not a number", Kind::thing, {-1.f, kNan}, 0.5f, false);
}

void floors() {
    const Spot you{0.f, 0.f, 11.f};
    const auto is = [](const char* what, float got, float want) { check(what, std::isnan(want) ? std::isnan(got) : std::fabs(got - want) < 0.01f, num(got)); };
    is("level", floorOn(you, 0.f, 4.f, flat(10.f)), 10.f);
    is("uphill, 45 degrees over six metres", floorOn(you, 0.f, 6.f, slope(10.f, 1.f)), 16.f);
    is("uphill, 60 degrees", floorOn(you, 0.f, 4.f, slope(10.f, 1.73f)), 16.92f);
    is("downhill, 45 degrees", floorOn(you, 0.f, 6.f, slope(10.f, -1.f)), 4.f);
    World house = flat(10.f);
    house.floors.push_back([](float, float) { return 12.6f; }), house.floors.push_back([](float, float) { return 18.f; });
    is("a room: its floor, not the next one and not the roof", floorOn(you, 0.f, 4.f, house), 10.f);
    is("the upper floor", floorOn({0.f, 0.f, 13.6f}, 0.f, 4.f, house), 12.6f);
    World tunnel = slope(10.f, 0.8f);
    tunnel.floors.push_back([](float, float) { return 2.f; });
    is("uphill with a tunnel under the hill", floorOn(you, 0.f, 5.f, tunnel), 14.f);
    World stairs{{[](float, float y) { return 10.f + 0.18f * std::floor(y / 0.28f); }, [](float, float) { return 25.f; }}};
    is("stairs", floorOn(you, 0.f, 4.f, stairs), 10.f + 0.18f * 14.f);
    World canal{{[](float, float y) { return y > 1.2f && y < 3.4f ? 5.f : 10.f; }, [](float, float) { return 3.f; }}};
    is("beyond a canal", floorOn(you, 0.f, 4.f, canal), 10.f);
    is("over the edge of a roof", floorOn(you, 0.f, 4.f, World{{[](float, float y) { return y < 2.f ? 10.f : -20.f; }}}), -20.f);
    World shelf = flat(10.f);  // a cupboard on the way must not lift the question over the ceiling
    shelf.floors.push_back([](float, float y) { return y > 1.f && y < 1.7f ? 11.f : kNan; }), shelf.floors.push_back([](float, float) { return 12.4f; });
    is("past a cupboard in a low room", floorOn(you, 0.f, 4.f, shelf), 10.f);
    World none = flat(10.f);
    none.loaded = false;
    is("not loaded, the game says 0", floorOn(you, 0.f, 4.f, none), kNan);
    none.zero = false;
    is("not loaded, the game says no", floorOn(you, 0.f, 4.f, none), kNan);
    is("the way is not loaded, the place is", floorOn(you, 0.f, 4.f, World{{[](float, float y) { return y > 3.9f ? 10.f : kNan; }}}), 10.f);
    is("the place is not loaded, the way is", floorOn(you, 0.f, 4.f, World{{[](float, float y) { return y < 3.9f ? 10.f : kNan; }}}), kNan);
    is("below the sea level", floorOn({0.f, 0.f, -4.f}, 0.f, 4.f, flat(-5.f)), -5.f);
    is("a place that is no number", floorOn(you, kNan, 4.f, flat(10.f)), kNan);
    const World far_ = flat(10.f);
    floorOn(you, 0.f, 5000.f, far_);
    check("far away: not more than forty questions", far_.asked <= 40, std::to_string(far_.asked));
    is("your own height is all that is taken from you: high in the air", floorOn({0.f, 0.f, 90.f}, 0.f, 4.f, flat(10.f)), 10.f);
    is("one end of a car uphill", riseAt(10.f, 0.f, 1.5f, 1.5f, slope(10.f, 0.4f)), 0.6f);
    is("downhill is no rise", riseAt(10.f, 0.f, 1.5f, 1.5f, slope(10.f, -0.4f)), 0.f);
    is("a wall is no slope", riseAt(10.f, 0.f, 1.5f, 1.5f, flat(11.4f)), 0.f);
}

void ordinary() {
    for (const float height : {-7.f, 0.5f, 12.f, 340.f}) {
        const std::string at = " at " + std::to_string(static_cast<int>(height * 10)) + " dm";
        for (const Body& one : {car(height + 1.f), person(height + 1.f), animal(height + 1.f, 0.15f), animal(height + 1.f, 1.1f), thing(height + 1.f, 0.f, 0.3f), thing(height + 1.f, 1.5f, 1.5f)}) {
            Run r{flat(height), {0.f, 0.f, height + 1.f}};
            const Body& b = r.make(one);
            const std::string what = "level" + at + ", kind " + std::to_string(static_cast<int>(one.kind)) + " reaching " + num(one.feet);
            check(what + ": down at once", b.puts == 1 && std::fabs(b.z - height - b.feet) < 0.06f, num(b.z));
            r.run(3000);
            stands(what.c_str(), r, b);
            check(what + ": once is enough", b.puts == 1 && b.wakes == 0);
            check(what + ": no long fall and never in the ground", b.lowest > height + b.feet - 0.03f && b.highest < height + b.feet + 0.1f, num(b.lowest) + " to " + num(b.highest));
        }
    }
    for (const float steep : {0.2f, -0.2f, 0.5f, -0.5f, 0.75f, -0.75f}) {
        const std::string what = "slope " + num(steep);
        Run r{slope(10.f, steep), {0.f, 0.f, 11.f}};
        const Body& b = r.make(car(11.f));
        const float middle = 10.f + steep * 4.f, end = std::fabs(steep) * b.longer * 0.7f;
        check(what + ": a car's higher end is over the ground at first", b.z - b.feet >= middle + end && b.z - b.feet < middle + end + 0.1f, num(b.z));
        r.run(3000);
        stands(what.c_str(), r, b);
        Run p{slope(10.f, steep), {0.f, 0.f, 11.f}};
        const Body& who = p.make(person(11.f));
        p.run(3000);
        stands((what + ", a person").c_str(), p, who);
        Run t{slope(10.f, steep), {0.f, 0.f, 11.f}};
        const Body& box = t.make(thing(11.f, 0.2f, 0.2f));
        t.run(3000);
        stands((what + ", a thing").c_str(), t, box);
    }
    Run room{flat(20.f), {0.f, 0.f, 21.f}};
    room.world.floors.push_back([](float, float) { return 22.5f; }), room.world.floors.push_back([](float, float) { return 40.f; });
    const Body& inside = room.make(person(21.f));
    room.run(3000);
    check("under a roof: on the floor of the room", std::fabs(inside.z - 21.f) < 0.05f, num(inside.z));
    Run below{slope(10.f, 0.7f), {0.f, 0.f, 11.f}};  // made inside the hill
    const Body& buried = below.make(car(11.f));
    below.run(3000);
    stands("made below the ground: up onto it", below, buried);
}

void unknown() {
    Run r{flat(30.f), {0.f, 0.f, 31.f}};
    r.world.loaded = false;
    r.make(car(31.f)), r.run(1500);
    check("ground not loaded: it stays where it was made", r.all[0].z == 31.f && !r.all[0].job.over() && !r.all[0].awake);
    r.world.loaded = true, r.run(3000);
    stands("... and comes down when the ground is there", r, r.all[0]);
    Run never{flat(30.f), {0.f, 0.f, 31.f}};
    never.world.loaded = false;
    never.make(car(31.f)), never.run(4500);
    check("not given up too soon", !never.all[0].job.over());
    never.run(1500);
    ends("ground never known: given up", never.all[0], End::noGround);
    check("... and nothing was moved or let fall", never.all[0].z == 31.f && never.all[0].puts == 0 && !never.all[0].awake);
    for (const bool zero : {true, false}) {
        Run gone{flat(30.f), {0.f, 0.f, 31.f}};
        gone.world.loaded = false, gone.world.zero = zero;
        gone.make(thing(31.f, 0.f, 1.f)), gone.run(1000);
        gone.all[0].z += 0.25f;  // the prop editor
        gone.world.loaded = true, gone.run(2000);
        check("a thing the player has moved meanwhile stays there", gone.all[0].job.end == End::its_own && std::fabs(gone.all[0].z - 31.25f) < 0.001f);
    }
    Run seat{flat(30.f), {0.f, 0.f, 31.f}};
    seat.world.loaded = false;
    seat.make(car(31.f)), seat.all[0].driven = true, seat.run(600);
    check("somebody at the wheel before the ground is known: never moved, only woken", seat.all[0].job.end == End::its_own && seat.all[0].puts == 0 && seat.all[0].wakes == 1 && seat.all[0].awake,
          std::string(said(seat.all[0].job.end)) + " " + std::to_string(seat.all[0].wakes));
    Run deep{flat(-400.f), {0.f, 0.f, 31.f}};
    ends("the ground is 430 m down", deep.make(car(31.f)), End::tooDeep);
    check("... left where it was made", deep.all[0].z == 31.f && deep.all[0].puts == 0);
}

void water() {
    Run sea{flat(-12.f), {0.f, 0.f, 1.5f}};
    sea.world.water = 0.f;
    Body boat = car(1.5f);
    boat.kind = Kind::craft, boat.size = {-0.8f, 1.f}, boat.feet = 0.8f;
    const Body& b = sea.make(boat);
    ends("a boat over the sea", b, End::water);
    check("... is not put on the bottom, it only drops in", b.puts == 0 && b.awake && b.z == 1.5f);
    Run in{flat(-12.f), {0.f, 0.f, -0.2f}};
    in.world.water = 0.f;
    const Body& fish = in.make(animal(-0.2f, 0.2f));
    ends("a fish in the water", fish, End::water);
    check("... is left alone altogether", fish.puts == 0 && fish.wakes == 0 && !fish.awake);
    Run lawn{flat(5.f), {0.f, 0.f, 6.f}};
    Body aground = boat;
    aground.z = 6.f;
    const Body& a = lawn.make(aground);
    lawn.run(3000);
    stands("a boat on a lawn", lawn, a);
    Run beach{flat(-0.2f), {0.f, 0.f, 0.8f}};
    beach.world.water = 0.f;
    check("shallow water is land", beach.make(car(1.8f)).puts == 1);
    Look l;
    l.x = 0.f, l.y = 4.f, l.z = -5.f, l.floor = -6.f, l.surface = 0.f;
    Job j;
    j.begin(Kind::person, {-1.f, 0.9f}, {0.f, 4.f, -5.f}, 5);
    check("a cellar below the sea is no water", j.step(l, 5).what == Do::put);
    Job q;  // the ground of the deep sea may never be known
    l.floor = kNan, l.z = 1.f;
    q.begin(Kind::craft, {-0.8f, 1.f}, {0.f, 4.f, 1.f}, 5);
    check("no ground, but water: waited for first", q.step(l, 5).what == Do::nothing && !q.over());
    check("... then it may drop in", q.step(l, 5 + kGroundWaits).what == Do::wake && q.end == End::water);
    Job pier;
    l.top = 0.6f, l.floor = -9.f, l.z = 1.6f;
    pier.begin(Kind::person, {-1.f, 0.9f}, {0.f, 4.f, 1.6f}, 5);
    const Order o = pier.step(l, 5);
    check("on a pier made of things, over water", o.what == Do::put && std::fabs(o.z - 1.62f) < 0.001f && pier.stacked, num(o.z));
}

void ownWill() {
    Run r{flat(10.f), {0.f, 0.f, 11.f}};
    r.make(car(11.f));
    r.all[0].there = false, r.run(1000);
    ends("it vanishes midway", r.all[0], End::gone);
    Run early{flat(10.f), {0.f, 0.f, 11.f}};
    Body ghost = car(11.f);
    ghost.there = false;
    ends("it was never there", early.make(ghost), End::gone);

    Run drive{flat(10.f), {0.f, 0.f, 11.f}};
    Body away = car(11.f);
    away.stubborn = true, away.size = {-0.4f, 0.9f}, away.feet = 0.4f;
    drive.make(away);
    drive.all[0].driven = true, drive.all[0].vx = 8.f, drive.all[0].z = 14.f;  // over a jump
    drive.run(3000);
    check("a car that is driven away is not touched again", drive.all[0].job.end == End::its_own && drive.all[0].puts == 1 && drive.all[0].wakes == 0 && drive.all[0].z == 14.f);

    Run walk{flat(10.f), {0.f, 0.f, 11.f}};
    walk.world.loaded = false;
    walk.make(person(11.f)), walk.all[0].vx = 1.5f;
    walk.run(1200), walk.world.loaded = true, walk.run(3000);
    check("a person who walks off before the ground is known is not put anywhere", walk.all[0].job.end == End::its_own && walk.all[0].puts == 0);
    Run after{flat(10.f), {0.f, 0.f, 11.f}};
    after.make(person(11.f)), after.all[0].vx = 3.f, after.run(3000);
    check("nor one who walks off afterwards", after.all[0].puts == 1 && after.all[0].job.over() && after.all[0].wakes == 0);

    Run bird{flat(10.f), {0.f, 0.f, 11.f}};
    bird.make(animal(11.f, 0.15f));
    bird.all[0].also = [](Body& b, uint64_t) { b.awake = false, b.z += 0.03f; };
    bird.run(3000);
    check("a bird that flies up is left to fly", bird.all[0].job.end == End::its_own && bird.all[0].puts == 1 && bird.all[0].z > 13.f);

    Run fall{flat(10.f), {0.f, 0.f, 11.f}};
    fall.make(person(11.f)), fall.all[0].driven = true;  // ragdoll
    fall.run(1000);
    ends("a person who falls over", fall.all[0], End::its_own);
    Look tied;
    tied.z = 11.f, tied.floor = 10.f, tied.held = true;
    Job j;
    j.begin(Kind::thing, {0.f, 1.f}, {0.f, 0.f, 11.f}, 5);
    check("a thing that is tied to something is never moved", j.step(tied, 5).what == Do::nothing && j.end == End::held);
}

void stubborn() {
    Run tyres{flat(10.f), {0.f, 0.f, 11.f}};  // wheels that reach lower than the model says
    Body big = car(11.f);
    big.size = {-0.6f, 2.f}, big.feet = 1.2f;
    tyres.make(big), tyres.run(5000);
    check("wheels that reach half a metre lower than the model: not pressed into the ground again", tyres.all[0].job.over() && tyres.all[0].puts == 1 && std::fabs(tyres.all[0].z - 11.2f) < 0.02f,
          std::to_string(tyres.all[0].puts) + " puts, " + said(tyres.all[0].job.end));

    Run asleep{slope(10.f, 0.5f), {0.f, 0.f, 11.f}};  // it does not wake up: asked again a few times, then given up
    Body lazy = car(11.f);
    lazy.stubborn = true;
    asleep.make(lazy), asleep.run(9000);
    check("one that does not wake up is woken a few times and never pushed into the hill", asleep.all[0].puts == 1 && asleep.all[0].wakes == kMostTries - 1 && asleep.all[0].job.end == End::rests, std::to_string(asleep.all[0].wakes));

    Run back{flat(10.f), {0.f, 0.f, 11.f}};  // the game puts it back once
    Body moved = person(12.f);
    moved.stubborn = true;
    moved.also = [done = false](Body& b, uint64_t) mutable { if (!done) done = true, b.z = 12.f; };
    back.make(moved), back.run(5000);
    check("put back by the game: put down again", back.all[0].puts == 2 && back.all[0].job.end == End::stands && std::fabs(back.all[0].z - 11.02f) < 0.01f);
    Run always{flat(10.f), {0.f, 0.f, 11.f}};
    moved.also = [](Body& b, uint64_t) { b.z = 12.f; };
    always.make(moved), always.run(9500);
    check("... but not for ever", always.all[0].job.over() && always.all[0].puts <= kMostTries, std::to_string(always.all[0].puts));

    Run hole{flat(10.f), {0.f, 0.f, 11.f}};
    Body falls = car(11.f);
    falls.stubborn = true;
    falls.also = [](Body& b, uint64_t) { b.z -= 0.2f; };
    hole.make(falls), hole.run(9500);
    check("it falls through the ground again and again: given up", hole.all[0].job.end == End::sinks && hole.all[0].puts == kMostTries, said(hole.all[0].job.end));

    Job j;
    j.begin(Kind::car, {-0.4f, 0.9f}, {0.f, 4.f, 11.f}, 5);
    Look l;
    l.y = 4.f, l.z = 11.f, l.floor = 10.f;
    const Order o = j.step(l, 5);
    check("a car is asked for its wheels", o.wheels && !o.push);
    check("the game's own call leaves it a little lower: fine", !j.strayed(o.z - 0.05f));
    check("the game's own call lifts it onto a roof: back", j.strayed(o.z + 3.f) && j.strayed(kNan) && j.strayed(o.z - 3.f));
    Job n;
    n.begin(Kind::craft, {-0.4f, 0.9f}, {0.f, 4.f, 11.f}, 5);
    check("a boat is not", !n.step(l, 5).wheels);
    Job p;
    p.begin(Kind::person, {-1.f, 0.9f}, {0.f, 4.f, 11.f}, 5);
    check("a person gets the small push", p.step(l, 5).push);
    Job odd;
    odd.begin(Kind::car, {-0.4f, 0.9f}, {0.f, 4.f, 11.f}, 5);
    l.z = kNan;
    check("a place that is no number moves nothing", odd.step(l, 5).what == Do::nothing);
    check("... and comes to an end", odd.step(l, 5 + kGroundWaits + 1).what == Do::nothing && odd.over());
}

void together() {
    Run r{flat(10.f), {0.f, 0.f, 11.f}};
    r.all.reserve(16);
    for (int i = 0; i < 8; ++i) {
        Body b = i % 4 == 0 ? car(11.f) : i % 4 == 1 ? person(11.f) : i % 4 == 2 ? animal(11.f, 0.4f) : thing(11.f, 0.f, 0.5f);
        b.x = static_cast<float>(i) * 3.f;
        r.make(b);
    }
    r.run(3000);
    int good = 0;
    for (const Body& b : r.all) good += b.job.end == End::stands && std::fabs(b.z - 10.f - b.feet) < 0.06f;
    check("eight things at once, side by side", good == 8, std::to_string(good));

    Run same{flat(10.f), {0.f, 0.f, 11.f}};
    same.all.reserve(16);
    for (int i = 0; i < 8; ++i) same.make(car(11.f));
    bool clear = true;
    for (size_t i = 1; i < same.all.size(); ++i) clear &= same.all[i].z + same.all[i].size.low >= same.all[i - 1].z + same.all[i - 1].size.high;
    check("eight cars at one place in one moment: none inside another", clear);
    same.run(3000);
    for (const Body& b : same.all) clear &= b.job.end == End::stands && b.puts == 1;
    check("... and all of them are done", clear);
    Run two{flat(10.f), {0.f, 0.f, 11.f}};
    two.all.reserve(4);
    two.make(person(11.f));
    check("a person is no ground for the next one", !two.make(person(11.f)).job.stacked);

    Job quiet;
    check("nothing is due of one that is over", (quiet.end = End::stands, !quiet.due(~0ull)));
    check("what the release test calls down", looksDown(Kind::car, 0.05f) && looksDown(Kind::person, 0.f) && !looksDown(Kind::car, 0.8f) && !looksDown(Kind::person, 0.4f) && !looksDown(Kind::animal, -0.4f) && !looksDown(Kind::thing, kNan));
}
}  // namespace

int main() {
    sizes();
    floors();
    ordinary();
    unknown();
    water();
    ownWill();
    stubborn();
    together();
    return vtest::finish("setdowntest");
}
