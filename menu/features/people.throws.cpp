// Throwing people and cars, the shockwave, the stomp on landing, the held rating of the two story characters. The rules: people.rules.h.
#include <cstdio>
#include "../../sdk/vinco/natives.h"
#include "../fault_guard.h"
#include "../host.h"
#include "people.h"

namespace vinco::people {
namespace {

constexpr float kFarScan = 35.f;           // from here on the lists of others are asked for as well
constexpr std::size_t kOthersAsked = 8;
constexpr float kShake = 1.5f;
constexpr uint32_t kShakeName = nameHash("JOLT_SHAKE");  // the only one that moves the picture in this game; short, by itself

struct Kept {
    Hash hash = 0;
    bool any = false;
    float score = 0;
    int condition = 0;
};
struct State {
    Throws throws;
    Landing landing;
    bool noKnocks = false;  // the game's function for it failed: not again in this session
    uint64_t ratingAt = 0;
    bool loading = false;
    Kept kept[2];
    RatingWatch watch[2];
};
State& state() {
    static State s;
    return s;
}
void line(const std::string& text) { host::logLine("VINCO: " + text); }
bool there(const Entity& e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e) != FALSE; }
bool rides(const Ped& p) { return PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE; }

bool spared(const Ped& p) {
    return p == host::me() || p == host::otherCharacter() || guards::is(p) || PED::IS_PED_A_PLAYER(p) || !PED::IS_PED_HUMAN(p);
}
ThrowFacts look(const Entity& e, bool forMod = false) {
    ThrowFacts f;
    f.there = there(e);
    if (!f.there) return f;
    const Ped you = host::me();
    const Vehicle car = host::myVehicle();
    f.you = e == you, f.yourVehicle = car.valid() && e == car, f.story = e == host::otherCharacter(), f.guard = guards::is(e);
    if (f.you || f.yourVehicle || f.story || f.guard) return f;
    f.vehicle = ENTITY::IS_ENTITY_A_VEHICLE(e) != FALSE;
    if (f.vehicle) {
        for (int seat = -1, seats = passengerSeats(e); seat < seats && !f.sparedInside; ++seat) {
            if (VEHICLE::IS_VEHICLE_SEAT_FREE(e, seat)) continue;
            const Ped inside = VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, seat);
            if (!there(inside)) continue;
            f.storyInside = inside == host::otherCharacter() || (forMod && host::ofStory(inside));
            f.sparedInside = f.storyInside || spared(inside);
        }
        return f;
    }
    f.person = ENTITY::IS_ENTITY_A_PED(e) != FALSE;
    if (!f.person) return f;
    if (forMod && host::ofStory(e)) return f.story = true, f;
    f.player = PED::IS_PED_A_PLAYER(e) != FALSE;
    f.human = PED::IS_PED_HUMAN(e) != FALSE;
    f.dead = !host::alivePed(e);
    if (f.player || !f.human || f.dead) return f;
    f.inVehicle = rides(e);
    f.falling = !f.inVehicle && PED::IS_PED_RAGDOLL(e);
    f.metres = you.valid() ? host::distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), ENTITY::GET_ENTITY_COORDS(you, FALSE)) : 1e9f;
    return f;
}
// Knocking somebody over, so that a push can move them, in three steps. Only for a living human who is near and stands (howToThrow), and
// never twice within 600 ms (Throws).
// First: nothing may hold them up. Somebody can be protected against going limp. And a person who runs from a shot or is in a fight does so
// out of a reaction, which counts more than a task from outside: only this way of clearing takes reactions away, too, and at once. (It would
// throw somebody out of a car, but nobody who sits in one gets here.)
void readyToFall(const Ped& ped) {
    PED::SET_PED_CAN_RAGDOLL(ped, TRUE);
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(ped, FALSE, FALSE);
}
// Then the game's own function, TASK_KNOCKED_OUT(person, how long as a fraction, for good). It reads the person's mind without asking whether
// there is one, so it can fault. natives.h has a whole number for the second value, but the game takes one with a point: called directly.
constexpr uint64_t kKnockedOut = 0xF5B6A5D706FBD80Full;
bool goLimp(const Ped& ped) {
    constexpr float asLongAsUsual = 1.f;  // longer than the 600 ms in which the push is given
    vh::invoke<void>(kKnockedOut, ped, asLongAsUsual, FALSE);  // not for good: they get up by themselves
    return vinco::lastCall == VINCO_CALL_DONE;
}
// A function that has failed once is not trusted again: who falls already and vehicles are still thrown, nobody else. The person is left
// alone: whatever is wrong with them, another call would not mend it.
void noMoreKnocks(int how, uint32_t code) {
    state().noKnocks = true, ::vhfault::guard(::vhfault::Guard::throwPeople);
    char b[200];
    snprintf(b, sizeof b, "throw: TASK_KNOCKED_OUT 0x%016llX failed (%d, 0x%08X): no more people are knocked over until the next start", kKnockedOut, how, code);
    line(b);
    host::notify("Throwing people: switched off for this session after a fault (see the VINCOHook log)");
}
bool knockOut(const Ped& ped) {
    if (state().noKnocks) return false;
    readyToFall(ped);
    if (goLimp(ped)) return true;
    noMoreKnocks(vinco::lastCall, vinco::lastFault);
    return false;
}
void addOnce(std::vector<Entity>& all, const Entity& e) {
    if (e.valid() && std::find(all.begin(), all.end(), e) == all.end()) all.push_back(e);
}
bool finite(const Vector3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// Behind a grade: the score, and a state somebody has forced on the person (0: none).
float scoreOf(Hash who) { return PLAYER::_0xDBC5FD94E329B1B7(static_cast<int>(who)); }
int conditionOf(Hash who) { return PLAYER::_0x8E7E5529D775CC9F(static_cast<int>(who)); }

}  // namespace

// ---- Throwing ---------------------------------------------------------------------------------------------------------
bool mayBeThrown(const Entity& thing) { return howToThrow(look(thing)) != Throw::no; }
// After a no. What may be thrown and was not: there was no room for one more, or nobody is knocked over any more in this session.
const char* notThrown(const Entity& thing, bool forMod) {
    const char* const word = notThrownWord(look(thing, forMod));
    return *word ? word : "busy";
}
bool throwOut(const Entity& thing, Vector3 speed, bool forMod) {
    if (!finite(speed)) return false;
    State& s = state();
    const uint64_t now = GetTickCount64();
    const ThrowFacts f = look(thing, forMod);
    const Throw how = howToThrow(f);
    if (how == Throw::no) return false;
    if (how == Throw::runAway) {
        if (!s.throws.has(thing, now)) TASK::TASK_FLEE_PED(thing, host::me(), 0, 0);
        return false;
    }
    if (how == Throw::knockDown && s.noKnocks && !s.throws.has(thing, now)) return false;
    switch (s.throws.take(thing, speed, f.person, now)) {
    case Throws::Took::full: return false;
    case Throws::Took::again: return true;
    case Throws::Took::fresh: break;
    }
    if (how == Throw::knockDown) {
        if (knockOut(thing)) return true;
        s.throws.forget(thing);
        return false;
    }
    if (f.vehicle) ENTITY::SET_ENTITY_DYNAMIC(thing, TRUE), PHYSICS::ACTIVATE_PHYSICS(thing);
    return true;
}
void tickThrows(uint64_t now) {
    state().throws.tick(now,
        [](const Thrown& t) { return there(t.who) && (!t.person || PED::IS_PED_RAGDOLL(t.who)); },
        [](const Thrown& t) {
            if (!t.person) ENTITY::SET_ENTITY_DYNAMIC(t.who, TRUE), PHYSICS::ACTIVATE_PHYSICS(t.who);
            ENTITY::SET_ENTITY_VELOCITY(t.who, t.speed);
        });
}

Answer shockwave(float radius, float strength) {
    const Ped you = host::me();
    if (!you.valid()) return {};
    const Vector3 from = ENTITY::GET_ENTITY_COORDS(you, FALSE);
    const bool wide = radius >= kFarScan;
    std::vector<Entity> people, cars, more;
    for (const Ped& p : host::peopleNearby(radius + 1.f, kMostThrown, wide ? kOthersAsked : 3)) addOnce(people, p);
    host::nearbyListOf(you, more, false);
    if (wide)  // the game's own list holds only what is close to whom it is asked for
        for (std::size_t i = 0; i < std::min(people.size(), kOthersAsked); ++i)
            host::nearbyListOf(people[people.size() <= kOthersAsked ? i : i * people.size() / kOthersAsked], more, false);
    for (const Entity& c : more)
        if (there(c) && ENTITY::IS_ENTITY_A_VEHICLE(c)) addOnce(cars, c);
    int reached = 0, thrown = 0;
    for (const auto* all : {&people, &cars})
        for (const Entity& e : *all) {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
            if (!shockReaches(from, at, radius)) continue;
            ++reached;
            thrown += throwOut(e, shockSpeed(from, at, radius, strength));
        }
    CAM::SHAKE_GAMEPLAY_CAM(static_cast<int>(kShakeName), kShake);
    std::string text = "Shockwave: " + std::to_string(thrown) + " thrown (scan found " + std::to_string(people.size()) + " people, " +
                       std::to_string(cars.size()) + " vehicles; " + std::to_string(reached) + " in range)";
    char how[80];
    snprintf(how, sizeof how, "shockwave: radius %.0f m, strength %.1f; ", static_cast<double>(radius), static_cast<double>(strength));
    line(how + std::to_string(people.size()) + " people and " + std::to_string(cars.size()) + " vehicles found, " + std::to_string(reached) +
         " in range, " + std::to_string(thrown) + " thrown");
    if (people.empty() && cars.empty()) text += " - the nearby scan returned nothing (details in the VINCOHook log)";
    return {thrown ? Outcome::done : Outcome::nothing, thrown, text};
}
bool tickStomp(bool on, uint64_t now) {
    Landing& l = state().landing;
    const Ped you = host::me();
    if (!on || !you.valid()) return l = Landing{}, false;
    return l.tick(ENTITY::IS_ENTITY_IN_AIR(you) != FALSE, !rides(you) && !PED::GET_VEHICLE_PED_IS_USING(you, FALSE).valid(), now);
}

// ---- The held rating --------------------------------------------------------------------------------------------------
bool ratingDue(uint64_t now) {
    State& s = state();
    if (DLC::GET_IS_LOADING_SCREEN_ACTIVE()) {
        if (!s.loading) {  // another save: what was remembered belongs to the old one and must never be written into the new one
            for (Kept& k : s.kept) k = Kept{};
            for (RatingWatch& w : s.watch) w = RatingWatch{};
        }
        s.loading = true, s.ratingAt = now + kRatingEvery;
        return false;
    }
    s.loading = false;
    if (now < s.ratingAt || !host::me().valid()) return false;
    s.ratingAt = now + kRatingEvery;
    return true;
}
void holdRating(const StoryPerson (&both)[2], ApplyRating apply, uint64_t now) {
    State& s = state();
    for (int i = 0; i < 2; ++i) {
        const StoryPerson& p = both[i];
        if (!p.hash) continue;  // not in this save
        const int condition = conditionOf(p.hash);
        if (!s.watch[i].wants(p.grade, condition, p.wish, now)) continue;
        Kept& k = s.kept[i];
        if (!k.any || k.hash != p.hash) k = {p.hash, true, scoreOf(p.hash), condition};
        const bool held = apply(p.hash, p.wish) && conditionOf(p.hash) == 0;
        const bool rest = s.watch[i].tried(now);
        const std::string what = std::string("criminal hold ") + p.name + ": grade " + std::to_string(p.grade) + ", condition " +
                                 std::to_string(condition) + " -> wish " + std::to_string(p.wish);
        if (rest) line(what + (held ? " (set, but the game puts it back: the next try in a minute)" : " (not reached three times: the next try in a minute)"));
        else if (held) line(what + " (held)");
        else if (s.watch[i].failed == 1) line(what + " (not reached)");
    }
}
void releaseRating() {
    State& s = state();
    for (int i = 0; i < 2; ++i) {
        const Kept k = s.kept[i];
        s.kept[i] = Kept{}, s.watch[i] = RatingWatch{};
        if (!k.any) continue;
        PLAYER::_0xB99BA0E3611EFFBB(static_cast<int>(k.hash), 0);  // with a forced state the score would not count
        PLAYER::_0x4FA3A918D3A62600(k.hash, k.score);
        if (k.condition) PLAYER::_0xB99BA0E3611EFFBB(static_cast<int>(k.hash), k.condition);
        char b[120];
        snprintf(b, sizeof b, "criminal hold off: 0x%08X back to score %.1f, condition %d; now %.1f, %d", k.hash, static_cast<double>(k.score), k.condition,
                 static_cast<double>(scoreOf(k.hash)), conditionOf(k.hash));
        line(b);
    }
}

void startAnewFighting();
namespace guards { void startAnewGuards(); }
void startAnew() {
    state() = State{};
    startAnewFighting();
    guards::startAnewGuards();
}

}  // namespace vinco::people
