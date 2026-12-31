// Throwing: who may be thrown and how, how many and how long, the shockwave, the landing. First the rules (people.rules.h), then the
// same through a made-up game.
#include <windows.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "../menu/features/people.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace people = vinco::people;
using people::Throw;

namespace {

Entity thing(uint64_t n) { return Entity{7, n}; }
Vector3 at(float x, float y, float z = 0) { return Vector3{x, y, z, 0}; }
bool near2(float a, float b) { return std::fabs(a - b) < 0.01f; }

// ===================================================================== The rules
people::ThrowFacts person(float metres = 10) {
    people::ThrowFacts f;
    f.there = f.person = f.human = true, f.metres = metres;
    return f;
}
void who() {
    using F = people::ThrowFacts;
    check("a person who stands: knocked out", howToThrow(person()) == Throw::knockDown);
    const auto with = [](bool F::*what, F f) { return f.*what = true, howToThrow(f); };
    check("never you", with(&F::you, person()) == Throw::no);
    check("never the other story person", with(&F::story, person()) == Throw::no);
    check("never a player", with(&F::player, person()) == Throw::no);
    check("never a guard", with(&F::guard, person()) == Throw::no);
    check("never the dead", with(&F::dead, person()) == Throw::no);
    check("nobody who sits in a vehicle", with(&F::inVehicle, person()) == Throw::no);
    F animal = person();
    animal.human = false;
    check("never an animal", howToThrow(animal) == Throw::no && with(&F::falling, animal) == Throw::no);
    check("who falls already is only pushed", with(&F::falling, person()) == Throw::push && with(&F::falling, person(90)) == Throw::push);
    check("80 m is the limit", howToThrow(person(80)) == Throw::knockDown && howToThrow(person(80.5f)) == Throw::runAway);
    F car;
    car.there = car.vehicle = true;
    check("a car", howToThrow(car) == Throw::push);
    check("never your vehicle", with(&F::yourVehicle, car) == Throw::no);
    check("no car with one of these in it", with(&F::sparedInside, car) == Throw::no);
    F other;
    other.there = true;
    check("nothing else, and nothing that is gone", howToThrow(other) == Throw::no && howToThrow(F{}) == Throw::no);
}
void howLong() {
    people::Throws t;
    using Took = people::Throws::Took;
    int fresh = 0, full = 0;
    for (uint64_t i = 1; i <= 200; ++i) {
        const Took k = t.take(thing(i), at(1, 0), true, 1000);
        fresh += k == Took::fresh, full += k == Took::full;
    }
    check("200 at once: 160", fresh == 160 && full == 40 && t.size() == 160);
    t.forget(thing(2));
    check("one that could not be done is no throw", !t.has(thing(2), 1000) && t.has(thing(3), 1000) && t.size() == 159);
    check("not again within its 600 ms", t.take(thing(1), at(2, 0), true, 1599) == Took::again);
    check("then again", t.take(thing(1), at(2, 0), true, 1600) == Took::fresh && t.size() == 1);

    people::Throws p;
    p.take(thing(1), at(5, 0), true, 1000), p.take(thing(2), at(6, 0), false, 1000);
    bool falls = false;
    int pushed = 0, cars = 0;
    const auto tick = [&](uint64_t now) {
        p.tick(now, [&](const people::Thrown& o) { return !o.person || falls; }, [&](const people::Thrown& o) { ++(o.person ? pushed : cars); });
    };
    for (uint64_t now = 1000; now < 1200; now += 20) tick(now);
    check("a car: three pictures of pushing", cars == 3);
    check("a person: not before they fall", pushed == 0);
    falls = true;
    for (uint64_t now = 1200; now < 1590; now += 20) tick(now);
    check("a person: three pictures once they fall", pushed == 3);
    check("both are forgotten after 600 ms", (tick(1600), p.size() == 0));
    p.take(thing(1), at(5, 0), true, 2000);
    falls = false;
    for (uint64_t now = 2000; now < 3000; now += 20) tick(now), falls = now > 2700;
    check("a person who does not fall in time is not pushed", pushed == 3);
}
void shock() {
    const Vector3 you = at(100, 100, 10);
    check("reach: the radius over ground", people::shockReaches(you, at(112, 100, 10), 12) && !people::shockReaches(you, at(112.1f, 100, 10), 12));
    check("reach: height 0.6 r + 3 m", people::shockReaches(you, at(100, 100, 20.1f), 12) && !people::shockReaches(you, at(100, 100, 20.4f), 12) &&
                                           !people::shockReaches(you, at(100, 100, -0.4f), 12));
    const Vector3 close = people::shockSpeed(you, at(101, 100, 10), 20, 1);
    check("speed: 18 m/s close by, away from you, half of it upwards", near2(close.x, 18) && near2(close.y, 0) && near2(close.z, 9));
    const Vector3 half = people::shockSpeed(you, at(100, 90, 10), 20, 2);
    check("speed: 1.15 less the part of the way", near2(half.y, -36 * 0.65f) && near2(half.z, 18 * 0.65f));
    const Vector3 edge = people::shockSpeed(you, at(120, 100, 10), 20, 1);
    check("speed: never less than 0.4 of it", near2(edge.x, 18 * 0.4f));
    const Vector3 above = people::shockSpeed(you, at(100, 100, 12), 20, 1);
    check("speed: right above you is a direction, too", std::isfinite(above.x) && near2(above.y, 18));
}
void landing() {
    people::Landing l;
    const auto fall = [&](uint64_t ms, bool foot = true) {
        uint64_t now = 5000;
        for (; now < 5000 + ms; now += 20) l.tick(true, foot || now < 5000 + ms / 2, now);
        return l.tick(false, foot, 5000 + ms);
    };
    check("landing: 0.6 s", fall(600) && !l.tick(false, true, 9000));
    check("landing: not after 0.58 s", !fall(580));
    check("landing: a vehicle in between", !fall(2000, false) && !l.tick(false, true, 9000));
}

// ===================================================================== A made-up game
struct One {
    Vector3 at, speed;
    bool vehicle = false, player = false, human = true, dead = false, rides = false, falls = false;
    uint64_t driver = 0;
    int knocked = 0, pushed = 0, woken = 0;
    bool flees = false, canFall = false, cleared = false, readyInTime = false, forGood = false;
};
struct World {
    std::map<uint64_t, One> all;
    Vehicle car;
    bool faulty = false, air = false;
    uint32_t shake = 0;
    float strength = 0, howLong = 0;
    std::string log, notes;
    int asked = 0;  // the function that knocks somebody over
    std::set<uint64_t> story;  // of the story or of a mission, as the menu says it of them
} g;
float number(uint64_t c) {
    float f;
    std::memcpy(&f, &c, 4);
    return f;
}
int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t* fault) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    One none;
    const auto it = g.all.find(c[1]);
    One& o = it == g.all.end() ? none : it->second;
    switch (id) {
    case 0xD1F0E9882BD42914ull: r[0] = it != g.all.end(); break;       // exists
    case 0xA03313B33C26950Bull: r[0] = o.vehicle; break;
    case 0xD225B15A307E896Eull: r[0] = !o.vehicle; break;
    case 0x6C660BB25792A0F9ull: std::memcpy(r, &o.at, 12); break;
    case 0x73934974EDACB3CBull: r[0] = o.player; break;
    case 0x566D8862467FF9E2ull: r[0] = o.human; break;
    case 0xE2DA35F466854298ull: r[0] = o.rides; break;
    case 0xE5D157829F6B52FEull: if (o.rides) r[0] = 7, r[1] = 999; break;
    case 0xA7E3A4AAB81B1688ull: r[0] = o.falls; break;                 // falls
    case 0x355B131B1FAD3E4Eull: r[0] = c[2] != static_cast<uint32_t>(-1) || !o.driver; break;  // seat free
    case 0x8F49AC9944BF22DDull: if (o.driver) r[0] = 7, r[1] = o.driver; break;
    case 0xA95AB1D54ED7C88Full: o.canFall = c[2] != 0; break;
    case 0x834CDF67555CB075ull: o.cleared = true; break;
    case 0xF5B6A5D706FBD80Full:
        ++g.asked;
        if (g.faulty) return *fault = 0xC0000005u, VINCO_CALL_FAULT;
        ++o.knocked, g.howLong = number(c[2]), o.readyInTime = o.canFall && o.cleared, o.forGood = c[3] != 0;
        break;
    case 0x91692E90E3664484ull: ++o.pushed, std::memcpy(&o.speed, c + 2, 12); break;
    case 0x0F1DF8CF8EFCEE52ull: ++o.woken; break;
    case 0x9202831602BAE8A5ull: o.flees = true; break;
    case 0xAFADFAD6264CE4B9ull: g.shake = static_cast<uint32_t>(c[0]), g.strength = number(c[1]); break;
    case 0xB68DFF497791C813ull: r[0] = g.air; break;
    default: break;
    }
    return VINCO_CALL_DONE;
}

}  // namespace

namespace host {
void notify(const std::string& t) { g.notes += t + "\n"; }
void logLine(const std::string& t) { g.log += t + "\n"; }
Ped me() { return thing(1); }
Vehicle myVehicle() { return g.car; }
Entity mover() { return g.car.valid() ? g.car : me(); }
Ped otherCharacter() { return thing(2); }
bool ofStory(const Ped& p) { return g.story.count(p.b) != 0; }
void placeAt(Entity, Vector3) {}
float distanceBetween(const Vector3& a, const Vector3& b) { return people::metresBetween(a, b); }
bool alivePed(const Ped& p) { return g.all.count(p.b) && !g.all[p.b].dead; }
std::vector<Ped> peopleNearby(float radius, std::size_t max, std::size_t, std::vector<float>*) {
    std::vector<Ped> out;
    for (const auto& [n, o] : g.all)
        if (n > 2 && !o.vehicle && !o.player && !o.dead && distanceBetween(o.at, g.all[1].at) <= radius && out.size() < max) out.push_back(thing(n));
    return out;
}
void nearbyListOf(const Ped& p, std::vector<Entity>& out, bool peds) {  // like the game's: only what is close to that person
    for (const auto& [n, o] : g.all)
        if (o.vehicle != peds && distanceBetween(o.at, g.all[p.b].at) < 25) out.push_back(thing(n));
}
std::string personName(const Ped&) { return "somebody"; }
std::string shownPersonName(const Ped&) { return "somebody"; }
bool deletePerson(Ped) { return true; }
uint32_t spawnPersonSoon(uint64_t, const Vector3&, float) { return 0; }
int spawnPersonState(uint32_t, Entity*) { return 3; }
bool nativeExists(uint64_t) { return true; }
void tell(const vinco::Answer&) {}
}  // namespace host

// The menu's names for all this, as menu.cpp pulls them in: what a mod gets as the answer of vh.throw comes through them.
const float kShockRadii[] = {6.f, 12.f};
const float kShockStrengths[] = {1.f, 1.5f};
int g_shockRadius = 1, g_shockStrength = 0;
#include "../menu/forward/K10.throws.inc"

namespace {

void fresh() {
    g = World{};
    g.all[1].player = true, g.all[2] = One{};
    people::startAnew();
}
void inTheGame() {
    fresh();
    One& p = g.all[10];
    p.at = at(5, 0);
    check("throw: a person falls, loses the task and is knocked out", people::mayBeThrown(thing(10)) && people::throwOut(thing(10), at(9, 0, 4)) && p.canFall && p.cleared && p.knocked == 1);
    check("throw: 1.0 is a number with a point", g.howLong == 1.0f);
    check("throw: made ready before the blow, and not down for good", p.readyInTime && !p.forGood);
    uint64_t now = GetTickCount64();
    people::tickThrows(now);
    check("throw: no speed before the fall", p.pushed == 0);
    p.falls = true;
    for (int i = 0; i < 6; ++i) people::tickThrows(now);
    check("throw: then three times", p.pushed == 3 && near2(p.speed.x, 9) && near2(p.speed.z, 4));
    people::throwOut(thing(10), at(1, 0));
    people::tickThrows(now);
    check("throw: again at once: the new speed, not a second blow", p.knocked == 1 && p.pushed == 4 && near2(p.speed.x, 1));
    g.all[11].at = at(0, 90);
    check("throw: beyond 80 m they only run", !people::throwOut(thing(11), at(9, 0)) && g.all[11].flees && !g.all[11].knocked);
    g.all[12].vehicle = true, g.all[13].vehicle = true, g.all[13].driver = 2, g.all[14].vehicle = true, g.all[14].driver = 15, g.all[15].rides = true;
    check("throw: a car", people::throwOut(thing(12), at(3, 0)) && g.all[12].woken == 1);
    people::tickThrows(now);
    check("throw: a car gets its speed in the next picture", g.all[12].pushed == 1);
    check("throw: not with the other story person at the wheel, but with a stranger", !people::mayBeThrown(thing(13)) && people::mayBeThrown(thing(14)) && !people::mayBeThrown(thing(15)));
    check("throw: no speed that is none", !people::throwOut(thing(12), at(std::nanf(""), 0)));
    check("throw: never you or the other", !people::throwOut(thing(1), at(1, 0)) && !people::throwOut(thing(2), at(1, 0)) && !people::throwOut(Entity{}, at(1, 0)));
    fresh();
    g.faulty = true, g.all[10].at = at(1, 0), g.all[11].at = at(2, 0), g.all[12].falls = true;
    check("throw: a function that fails is not called again", !people::throwOut(thing(10), at(1, 0)) && (g.faulty = false, !people::throwOut(thing(11), at(1, 0))) && !g.all[11].knocked);
    check("throw: nor is the one it failed for counted as thrown", !people::throwOut(thing(10), at(1, 0)) && g.asked == 1 && !g.all[11].cleared);
    check("throw: one line names the call, the code and what follows, and you are told once",
          g.log == "VINCO: throw: TASK_KNOCKED_OUT 0xF5B6A5D706FBD80F failed (4, 0xC0000005): no more people are knocked over until the next start\n" &&
              g.notes == "Throwing people: switched off for this session after a fault (see the VINCOHook log)\n", g.log + g.notes);
    check("throw: but who falls is still thrown", people::throwOut(thing(12), at(1, 0)));

    // vh.throw: the menu's name for it says what became of it, not only whether it may be tried
    fresh();
    g.all[10].at = at(79, 0), g.all[11].at = at(81, 0), g.all[12].vehicle = true, g.all[13].rides = true;
    check("the menu's name: near, and a car: yes", throwEntity(thing(10), at(0, 0, 0.1f)) && throwEntity(thing(12), at(0, 0, 0.1f)));
    check("the menu's name: too far away: no, they only run", people::mayBeThrown(thing(11)) && !throwEntity(thing(11), at(0, 0, 0.1f)) && g.all[11].flees);
    check("the menu's name: never you, nor somebody in a vehicle", !throwEntity(thing(1), at(1, 0)) && !throwEntity(thing(13), at(1, 0)));
    fresh();
    g.faulty = true, g.all[10].at = at(1, 0), g.all[11].at = at(2, 0);
    check("the menu's name: nobody can be knocked out in this session: no", !throwEntity(thing(10), at(1, 0)) && !throwEntity(thing(11), at(1, 0)));
    fresh();
    for (uint64_t n = 0; n < 161; ++n) g.all[20 + n].vehicle = true;
    int flying = 0;
    for (uint64_t n = 0; n < 160; ++n) flying += throwEntity(thing(20 + n), at(1, 0));
    check("the menu's name: no room for one more: no", flying == 160 && !throwEntity(thing(180), at(1, 0)));
    check("the menu's name: ... and that is the reason a mod hears", std::string(notThrown(thing(180))) == "busy");

    // vh.throw leaves the story alone: somebody of it, and a car one of them sits in. The mods asked for each themselves before.
    fresh();
    g.story = {10, 16};
    g.all[10].at = at(1, 0), g.all[11].at = at(2, 0), g.all[12].vehicle = true, g.all[12].driver = 16, g.all[14].vehicle = true, g.all[14].driver = 11, g.all[16].rides = true;
    check("a mod: nobody of the story, nor the car one of them drives; a stranger and their car: yes",
          !throwEntity(thing(10), at(1, 0)) && !throwEntity(thing(12), at(1, 0)) && throwEntity(thing(11), at(1, 0)) && throwEntity(thing(14), at(1, 0)) && !g.all[10].knocked && !g.all[12].woken);
    check("a mod hears why not: story", std::string(notThrown(thing(10))) == "story" && std::string(notThrown(thing(12))) == "story", notThrown(thing(12)));
    check("the menu's own throw is as it was", people::mayBeThrown(thing(10)) && people::mayBeThrown(thing(12)));
    g.all[13].rides = true, g.all[17].human = false, g.all[18].dead = true, g.all[19].at = at(0, 90), g.all[20].vehicle = true, g.all[20].driver = 2, g.car = thing(21), g.all[21].vehicle = true;
    const auto why = [](uint64_t n) { return std::string(notThrown(thing(n))); };
    check("the other reasons, each in a word", why(1) == "yours" && why(21) == "yours" && why(2) == "story" && why(20) == "story" && why(13) == "seated" && why(17) == "animal" && why(18) == "dead" && why(19) == "far" && why(99) == "gone" && std::string(notThrown(Entity{})) == "gone",
          why(1) + " " + why(21) + " " + why(2) + " " + why(20) + " " + why(13) + " " + why(17) + " " + why(18) + " " + why(19) + " " + why(99));

    fresh();
    g.all[10].at = at(5, 0), g.all[11].at = at(18, 0), g.all[12].at = at(3, 3), g.all[12].human = false;
    g.all[13].vehicle = true, g.all[13].at = at(0, 8);
    const vinco::Answer a = people::shockwave(12, 1);
    check("shockwave: who, how many, said in the words of the menu", a.amount == 2 && a.text == "Shockwave: 2 thrown (scan found 2 people, 1 vehicles; 3 in range)", a.text);
    check("shockwave: a shake that is to be seen", g.shake == people::nameHash("JOLT_SHAKE") && g.strength == 1.5f);
    fresh();
    const vinco::Answer none = people::shockwave(12, 1);
    check("shockwave: nobody there", none.amount == 0 && none.text == "Shockwave: 0 thrown (scan found 0 people, 0 vehicles; 0 in range) - the nearby scan returned nothing (details in the VINCOHook log)", none.text);
    fresh();
    for (uint64_t n = 0; n < 6; ++n) g.all[10 + n].at = at(8.f * static_cast<float>(n + 1), 0), g.all[30 + n].vehicle = true, g.all[30 + n].at = at(8.f * static_cast<float>(n + 1), 4);
    const vinco::Answer wide = people::shockwave(50, 1);
    check("shockwave: from 35 m on the cars around the others, each once", wide.text.find("6 vehicles") != std::string::npos && wide.amount == 12, wide.text);
    check("shockwave: up to 35 m only your own list", (fresh(), g.all[10].at = at(20, 0), g.all[30].vehicle = true, g.all[30].at = at(29, 0), people::shockwave(30, 1).amount == 1));
    fresh();
    for (uint64_t n = 0; n < 200; ++n) g.all[10 + n].at = at(1.f + static_cast<float>(n) / 10, 0);
    check("shockwave: 200 people: 160 fly", people::shockwave(50, 1).amount == 160);

    fresh();
    bool landed = false;
    const auto stomp = [&](bool on, uint64_t from) {
        landed = false, g.air = true;
        for (uint64_t t = 0; t < 700; t += 20) landed = landed || people::tickStomp(on, from + t);
        g.air = false;
        return people::tickStomp(on, from + 700) && !landed;
    };
    check("stomp: after a jump", stomp(true, 1000));
    check("stomp: not with the row off", !stomp(false, 5000));
    g.all[1].rides = true;
    check("stomp: not in a vehicle", !stomp(true, 9000));
}

}  // namespace

int main() {
    VincoHook table = vtest::makeHook();
    table.callNative = native;
    vinco::hook = &table;
    who();
    howLong();
    shock();
    landing();
    inTheGame();
    return vtest::finish("throwstest");
}
