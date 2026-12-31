// The bodyguards in the game: what they see, what they are told, how they join and how they leave. Who fights whom, when somebody is told
// anew and who is sent away decides guards::Round (people.rules.h).
#include <cstdio>
#include <deque>
#include <map>
#include <string>
#include "../../sdk/vinco/natives.h"
#include "../fault_guard.h"
#include "../host.h"
#include "people.h"

namespace vinco::people::guards {
namespace {

constexpr std::size_t kSearched = 24;       // people looked at in one round
constexpr std::size_t kInOneTick = 10;      // more guards than this: the search takes two ticks
constexpr std::size_t kTold = 4;            // orders carried out in one tick
constexpr uint64_t kCalmRound = 1000, kFightRound = 500, kKeepEvery = 2000;
constexpr uint64_t kSettledAfter = 300;     // the combat task starts a few pictures after the call and loads the model's profile then
constexpr uint64_t kNewOneTakes = 21000, kLateOneTakes = 60000;
constexpr int kMostFailures = 3;
constexpr uint64_t kProofAfter = kSettle + kTaskBegins;  // by then a stand-and-shoot task has to show
static_assert(kProofAfter < kShootFor && kProofAfter < kIdleFor, "judged before the task ends or is given again");
constexpr int kMostQuiet = 2;               // trials without a shot by a guard that stands: once it may have had no clear view. Those at the same time are one
constexpr int kFallsNever = 1 | 16;         // knocked over by bullets, by bumps

struct More {  // what the game's side keeps of one guard
    uint32_t group = 0, own = 0;  // the relationship groups it came with: the one of that moment, and the one it falls back to
    uint64_t model = 0;       // of the person when it joined, 0: the game did not say. Another one under its number is not the guard (small.h)
    uint64_t settleAt = 0;    // the settings are set once more then
    // The stand-and-shoot task on trial: only while nothing else is told to the guard and its foe lives.
    uint64_t proofFrom = 0, proofAt = 0;
    Ped proofFoe;
};
struct Coming {  // a security person the game is making
    uint32_t ticket = 0;
    const Model* model = nullptr;
    uint64_t since = 0;
    bool wanted = true;
};
struct State {
    Round round;
    std::map<uint64_t, More> more;  // by the second number of the person
    std::deque<Order> orders;       // still to be carried out
    std::vector<Ped> told;          // who each of them is for
    uint64_t next = 0, keepAt = 0;
    std::vector<Ped> around;          // the search
    std::size_t looked = 0;
    std::vector<Person> people;
    std::vector<Coming> coming;
    int toMake = 0, model = 0, failures = 0;
    int shoots = 0;                 // the stand-and-shoot task: 0 not tried, 1 it works, -1 not in this game
    int quiet = 0;                  // its trials in which the guard stood and did nothing
    uint64_t quietAt = 0;           // the end of the last one that was counted
    std::map<std::string, int> changed;  // settings the game had changed, in this fight
    bool longer = false;                 // this fight is fought with the longer list
    Rows rows;
};
State& state() {
    static State s;
    return s;
}

std::string name(const Ped& p) { return host::personName(p); }
void line(const std::string& text) { host::logLine("VINCO: " + text); }
bool there(const Ped& p) { return p.valid() && ENTITY::DOES_ENTITY_EXIST(p) != FALSE; }
bool riding(const Ped& p) { return PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE; }
Vector3 where(const Entity& e) { return ENTITY::GET_ENTITY_COORDS(e, FALSE); }
Answer answer(Outcome o, int64_t n, std::string text) { return {o, n, std::move(text)}; }
Answer full() { return answer(Outcome::refused, 0, "Bodyguards: " + std::to_string(kMost) + " is the most"); }

// ---- Your group --------------------------------------------------------------------------------------------------------
Entity playerGroup() {
    const Entity group = PED::GET_PED_GROUP_INDEX(host::me());
    return group.valid() && PED::DOES_GROUP_EXIST(group) ? group : Entity{};
}
enum class Joined { yes, isFull, noGroup };
Joined joinGroup(const Ped& p) {
    const Entity group = playerGroup();
    if (!group.valid()) return Joined::noGroup;  // the game takes it away during a chase
    if (PED::IS_PED_GROUP_MEMBER(p, group, FALSE)) return Joined::yes;
    Out<int> leaders, members;
    PED::GET_GROUP_SIZE(group, leaders.cell(), members.cell());
    if (members.value() < 0 || members.value() >= kGroupRoom) return Joined::isFull;
    PED::SET_PED_AS_GROUP_MEMBER(p, group);
    PED::SET_PED_CAN_TELEPORT_TO_GROUP_LEADER(p, group, FALSE);
    return PED::IS_PED_GROUP_MEMBER(p, group, FALSE) ? Joined::yes : Joined::noGroup;
}
uint32_t mySide() {  // your relationship group
    const Ped you = host::me();
    return you.valid() ? PED::GET_PED_RELATIONSHIP_GROUP_HASH(you) : 0;
}
void leaveGroup(const Ped& p) {
    if (PED::IS_PED_IN_GROUP(p, FALSE)) PED::REMOVE_PED_FROM_GROUP(p);
}
void yourSide(const Ped& p, uint32_t side) {  // again and again: scripts set it back
    if (!side) return;
    LAW::_SET_PED_LAW_BEHAVIOUR(p, 0);
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, side);
    PED::SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(p, side);
    ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(p, FALSE, side);
}

// ---- Joining and leaving ----------------------------------------------------------------------------------------------
void welcome(const Ped& p, const Rows& rows) {
    State& s = state();
    const uint32_t side = mySide();
    s.more[p.b] = {}, s.more[p.b].group = PED::GET_PED_RELATIONSHIP_GROUP_HASH(p), s.more[p.b].own = PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(p);
    s.more[p.b].model = ENTITY::GET_ENTITY_MODEL(p);
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    if (!riding(p)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);  // hired out of a fright they run
    yourSide(p, side);
    PED::REMOVE_PED_DEFENSIVE_AREA(p, FALSE);  // a doorman's place: from now on it goes where you go
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    PED::SET_PED_KEEP_TASK(p, TRUE);
    PED::SET_PED_ACCURACY(p, 100);
    PED::SET_PED_SHOOT_RATE(p, 400);
    PED::SET_RAGDOLL_BLOCKING_FLAGS(p, kFallsNever);
    PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 1);
    if (rows.stand) steady(p);
    applyHealth(p, rows.health);
    const Joined j = rows.follow ? joinGroup(p) : Joined::noGroup;
    arm(p, rows.set);
    line("bodyguard recruited: " + name(p) + (j == Joined::yes ? " (in your group)" : j == Joined::isFull ? " (your group is full, follows by task)" :
                                              rows.follow ? " (no player group, follows by task)" : " (does not follow, as the row says)"));
    s.next = 0;
}
void tellReport();
// Off our lists, and nothing is done to the person: what we kept of it comes back for whoever gives it back.
More struckOff(const Ped& p) {
    State& s = state();
    s.round.remove(p);
    tellReport();  // the last one of them ends the fight
    if (s.round.all().empty())  // nothing of this goes to those who come later
        s.orders.clear(), s.told.clear(), s.people.clear(), s.around.clear(), s.looked = 0, s.changed.clear();
    const auto more = s.more.find(p.b);
    const More kept = more == s.more.end() ? More{} : more->second;
    if (more != s.more.end()) s.more.erase(more);
    std::vector<ArmJob>& guns = waiting();
    guns.erase(std::remove_if(guns.begin(), guns.end(), [&](const ArmJob& j) { return j.ped == p; }), guns.end());
    return kept;
}
// The number of a guard that is gone may name somebody else, at the latest after a load: another model under it is not the guard.
bool stillTheGuard(const Ped& p) {
    const State& s = state();
    const auto more = s.more.find(p.b);
    return more == s.more.end() || !there(p) || stillThatModel(more->second.model, ENTITY::GET_ENTITY_MODEL(p));
}
void farewell(const Ped& p) {
    const More kept = struckOff(p);
    const uint32_t group = kept.group, own = kept.own;
    if (!there(p)) return;
    if (host::alivePed(p)) {
        const uint32_t side = mySide();
        leaveGroup(p);
        if (side) ENTITY::SET_ENTITY_CAN_BE_DAMAGED_BY_RELATIONSHIP_GROUP(p, TRUE, side);
        if (group && group != side) PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, group);
        if (const uint32_t back = own ? own : group; back && back != side) PED::SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH(p, back);
        mayRunAgain(p);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
        PED::SET_PED_KEEP_TASK(p, FALSE);
        PED::CLEAR_RAGDOLL_BLOCKING_FLAGS(p, static_cast<Hash>(kFallsNever));
        PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 0);
        WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, FALSE);
        ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE);
        TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        if (riding(p)) TASK::TASK_LEAVE_ANY_VEHICLE(p, 0, 0);  // on foot the game lets them walk on by itself
        else TASK::TASK_WANDER_STANDARD(p, 10.f, 10);
    }
    Out<Entity> gone(p);
    ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(gone.cell());
}
Candidate looksLike(const Ped& p) {
    Candidate c;
    c.there = there(p) && ENTITY::IS_ENTITY_A_PED(p);
    if (!c.there) return c;
    c.player = p == host::me() || PED::IS_PED_A_PLAYER(p);
    c.story = p == host::otherCharacter();
    c.dead = !host::alivePed(p);
    c.human = PED::IS_PED_HUMAN(p) != FALSE;
    c.police = isPolice(p);
    return c;
}

// ---- New security people ------------------------------------------------------------------------------------------------
void failed(const char* model, const char* why) {
    State& s = state();
    line(std::string("guards: ") + model + ": " + why);
    host::notify(std::string("Bodyguards: the game did not create ") + model);
    if (++s.failures >= kMostFailures) s.toMake = 0, s.failures = 0;  // it will not make the others either
}
void makeNew(const Ped& you, uint64_t now) {
    State& s = state();
    for (std::size_t i = 0; i < s.coming.size();) {
        Coming& c = s.coming[i];
        Entity made;
        const int how = host::spawnPersonState(c.ticket, &made);
        const uint64_t waited = now - c.since;
        if (how == 1 && c.wanted && waited > kNewOneTakes) c.wanted = false, failed(c.model->name, "not there after 21 s");
        if (how == 1 && waited <= kLateOneTakes) {
            ++i;
            continue;
        }
        const Coming was = c;
        s.coming.erase(s.coming.begin() + static_cast<std::ptrdiff_t>(i));
        if (how != 2 || !made.valid()) {
            if (was.wanted) failed(was.model->name, "refused by the game");
            continue;
        }
        if (!was.wanted || s.round.all().size() >= kMost) {  // dismissed meanwhile
            host::deletePerson(made);
            continue;
        }
        ENTITY::SET_ENTITY_VISIBLE(made, TRUE);  // the game makes people hidden
        s.failures = 0;
        if (s.round.add(made)) welcome(made, s.rows);
    }
    const bool busy = std::any_of(s.coming.begin(), s.coming.end(), [](const Coming& c) { return c.wanted; });
    if (s.toMake <= 0 || busy) return;
    if (s.round.all().size() >= kMost) {
        s.toMake = 0;
        return;
    }
    const Entity mover = host::mover();
    if (ENTITY::IS_ENTITY_IN_AIR(mover) || ENTITY::GET_ENTITY_SPEED(mover) > 15.f) return;  // they would be left behind or fall
    --s.toMake;
    const Model& m = kModels[static_cast<std::size_t>(s.model++) % std::size(kModels)];
    Vector3 place = placeOf(static_cast<int>(s.round.all().size()));
    if (mover != you) place.x *= 2.f, place.y -= 3.f;  // beside the car, not in it
    place.y -= 1.5f;
    const uint32_t ticket = host::spawnPersonSoon(m.key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mover, place), ENTITY::GET_ENTITY_HEADING(you));
    if (ticket) s.coming.push_back({ticket, &m, now, true});
    else failed(m.name, "not taken");
}

// ---- What is to be seen -------------------------------------------------------------------------------------------------
Person lookAt(const Ped& p, const Ped& you, uint32_t side) {
    State& s = state();
    Person seen;
    seen.who = p, seen.alive = host::alivePed(p);
    if (!seen.alive) return seen;
    seen.at = where(p);
    if (PED::IS_PED_IN_COMBAT(p, you)) return seen.sign = true, seen;
    if (side && PED::GET_PED_RELATIONSHIP_GROUP_HASH(p) == side) return seen;  // your own side, a mod's companion for one
    if (PED::IS_PED_SHOOTING(p)) return seen.sign = true, seen;
    for (const Guard& g : s.round.all())
        if (PED::IS_PED_IN_COMBAT(p, g.who) || ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(g.who, p, TRUE, TRUE)) return seen.sign = true, seen;
    return seen;
}
// Whoever you shoot at. Asked in every tick: a shot is over before the next round.
void yourTarget(const Ped& you) {
    State& s = state();
    if (!s.rows.defend || !PED::IS_PED_SHOOTING(you)) return;
    Out<Entity> target;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), target.cell())) return;
    const Ped p = target.value();
    if (!there(p) || !ENTITY::IS_ENTITY_A_PED(p) || p == you || p == host::otherCharacter() || s.round.is(p) || PED::IS_PED_A_PLAYER(p)) return;
    if (!PED::IS_PED_HUMAN(p)) return;  // your hunt is yours; an animal that goes for you is found by the search
    for (Person& known : s.people)
        if (known.who == p) {
            known.yours = true;
            return;
        }
    Person seen;
    seen.who = p, seen.at = where(p), seen.alive = host::alivePed(p), seen.yours = true;
    if (seen.alive) s.people.push_back(seen);
}
// The search. False: the other half comes in the next tick.
bool search(const Ped& you) {
    State& s = state();
    if (s.around.empty() && !s.looked) {
        if (s.rows.defend) s.around = host::peopleNearby(kNewWithin, kSearched, 5);
        s.around.erase(std::remove_if(s.around.begin(), s.around.end(), [&](const Ped& p) { return s.round.is(p); }), s.around.end());
        for (const Opponent& f : s.round.foes())
            if (std::find(s.around.begin(), s.around.end(), f.who) == s.around.end()) s.around.push_back(f.who);
    }
    const uint32_t side = mySide();
    const std::size_t share = s.round.all().size() > kInOneTick ? (s.around.size() + 1) / 2 : s.around.size();
    const std::size_t till = std::min(s.around.size(), s.looked + std::max<std::size_t>(share, 1));
    for (; s.looked < till; ++s.looked) {
        const Person seen = lookAt(s.around[s.looked], you, side);
        const auto known = std::find_if(s.people.begin(), s.people.end(), [&](const Person& p) { return p.who == seen.who; });
        if (known == s.people.end()) s.people.push_back(seen);
        else known->at = seen.at, known->alive = seen.alive, known->sign = known->sign || seen.sign;
    }
    return s.looked >= s.around.size();
}
You lookAtYou(const Ped& you) {
    You y;
    y.at = where(you);
    const Vehicle car = host::myVehicle();
    y.inCar = car.valid() && riding(you);
    y.inAir = ENTITY::IS_ENTITY_IN_AIR(host::mover()) != FALSE;
    if (!y.inCar) return y;
    y.speed = ENTITY::GET_ENTITY_SPEED(car);
    if (state().rows.ride)
        for (int seat = 0, seats = passengerSeats(car); seat < std::min(seats, 8); ++seat)
            if (VEHICLE::IS_VEHICLE_SEAT_FREE(car, seat)) y.freeSeats.push_back(seat);
    return y;
}
Seen lookAtGuard(const Guard& g, const Ped& you, const Vehicle& car) {
    Seen s;
    s.at = where(g.who);
    s.place = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(you, placeOf(g.slot));
    s.shooting = PED::IS_PED_SHOOTING(g.who) != FALSE;
    s.fightsYou = PED::IS_PED_IN_COMBAT(g.who, you) != FALSE;
    s.inCombat = g.foe.valid() && PED::IS_PED_IN_COMBAT(g.who, g.foe);
    s.fleeing = PED::IS_PED_FLEEING(g.who) != FALSE;
    s.still = ENTITY::GET_ENTITY_SPEED(g.who) < 0.3f;
    const Vehicle in = PED::GET_VEHICLE_PED_IS_USING(g.who, FALSE);
    s.inVehicle = in.valid() && riding(g.who);
    s.inYourCar = s.inVehicle && in == car;
    return s;
}

// ---- What they are told ---------------------------------------------------------------------------------------------------
void goToPlace(const Guard& g) {
    TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY(g.who, host::me(), placeOf(g.slot), 3.f, -1, 1.5f, TRUE, FALSE, FALSE, FALSE, FALSE);
}
void counted(const Ped& p) {
    for (const std::string& what : changedSettings(p)) ++state().changed[what];
}
void goFor(const Guard& g, const Ped& foe, uint64_t now) {
    fight(g.who, foe);
    if (!state().rows.stand) return;
    steady(g.who);
    state().more[g.who.b].settleAt = now + kSettledAfter;
}
// Whoever keeps running away stands and shoots instead. Nobody has seen this native at work yet, so it is tried once and judged by what
// the guard does; when it does nothing, the combat task goes on, which is told not to think of running.
void standAndShoot(const Guard& g, const Ped& foe, uint64_t now) {
    State& s = state();
    constexpr uint64_t native = 0xCE08AD99DBE913D0ull;  // _TASK_FORCE_FIRE_AT_ENTITY_WHILE_AIMING
    if (!host::nativeExists(native)) s.shoots = -1, s.round.noShooting();
    if (s.shoots < 0 || riding(g.who)) return goFor(g, foe, now);
    TASK::CLEAR_PED_TASKS(g.who, FALSE, FALSE);
    TASK::_TASK_FORCE_FIRE_AT_ENTITY_WHILE_AIMING(g.who, foe, static_cast<int>(kShootFor), 0, FALSE);
    if (vinco::lastCall != VINCO_CALL_DONE) {
        s.shoots = -1, s.round.noShooting(), ::vhfault::guard(::vhfault::Guard::guardsStand);
        char b[120];
        snprintf(b, sizeof b, "guards: stand and shoot: the game's function failed (%d, 0x%08X), not used again", vinco::lastCall, vinco::lastFault);
        line(b);
        host::notify("Bodyguards: stand and shoot switched off for this session after a fault (see the VINCOHook log)");
        return goFor(g, foe, now);
    }
    if (s.rows.stand) steady(g.who);
    More& m = s.more[g.who.b];
    if (s.shoots || (m.proofAt && m.proofFoe == foe)) return;  // told again because it runs on: the trial goes on
    m.proofFrom = now, m.proofAt = now + kProofAfter, m.proofFoe = foe;
}
void peaceAgain(const Guard& g) {
    PED::_CLEAR_PED_COMBAT_TARGETS(g.who);
    if (!riding(g.who)) TASK::CLEAR_PED_TASKS(g.who, FALSE, FALSE);
    yourSide(g.who, mySide());
    if (state().rows.stand) steady(g.who);
}
// An order waits a few pictures for its turn: until then its foe may have been hired, or be down.
bool stillAgainst(const Ped& foe) {
    const std::vector<Opponent>& foes = state().round.foes();
    return std::any_of(foes.begin(), foes.end(), [&](const Opponent& o) { return o.who == foe; }) && host::alivePed(foe);
}
void carryOut(const Order& o, const Guard& g, uint64_t now) {
    State& s = state();
    const bool against = stillAgainst(o.foe);  // if not, the next round finds somebody else or ends the fight
    if (o.what != Do::shoot || riding(g.who)) s.more[g.who.b].proofAt = 0;  // what it does from now on says nothing about that task
    switch (o.what) {
    case Do::enterFight:
        leaveGroup(g.who);  // the group's own task to follow you would end the fight
        s.longer = longerList();
        if (s.rows.stand) counted(g.who);
        if (against) goFor(g, o.foe, now);
        break;
    case Do::fight:
        if (against) goFor(g, o.foe, now);
        break;
    case Do::shoot:
        if (against) standAndShoot(g, o.foe, now);
        break;
    case Do::back: goToPlace(g); break;
    case Do::follow: joinGroup(g.who), goToPlace(g); break;
    case Do::beside: host::placeAt(g.who, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(host::me(), placeOf(g.slot))); break;
    case Do::seat: {
        const Vehicle car = host::myVehicle();
        if (car.valid() && VEHICLE::IS_VEHICLE_SEAT_FREE(car, o.seat)) PED::SET_PED_INTO_VEHICLE(g.who, car, o.seat);
        break;
    }
    case Do::leaveCar: TASK::TASK_LEAVE_ANY_VEHICLE(g.who, 0, 0); break;
    case Do::peace: peaceAgain(g); break;
    case Do::calm:
        peaceAgain(g);
        line("guards: " + name(g.who) + " turned on you: put back on your side");
        break;
    case Do::halt:
        leaveGroup(g.who);
        if (!riding(g.who)) TASK::CLEAR_PED_TASKS(g.who, FALSE, FALSE);
        break;
    case Do::sendAway:
        line("guards: " + name(g.who) + " kept turning on you: sent away");
        host::notify("A bodyguard kept turning on you: sent away");
        farewell(Ped(g.who));
        break;
    }
}
void someOrders(uint64_t now) {
    State& s = state();
    for (std::size_t n = 0; n < kTold && !s.orders.empty(); ++n) {
        const Order o = s.orders.front();
        const Ped who = s.told.front();
        s.orders.pop_front(), s.told.erase(s.told.begin());
        for (const Guard& g : s.round.all())
            if (g.who == who) {
                if (host::alivePed(who)) carryOut(o, Guard(g), now);
                break;
            }
    }
}

// ---- The tick's other parts -------------------------------------------------------------------------------------------------
void missing() {  // the dead and the vanished
    State& s = state();
    int dead = 0, gone = 0, others = 0;
    for (std::size_t i = 0; i < s.round.all().size();) {
        const Ped p = s.round.all()[i].who;
        if (!stillTheGuard(p)) {  // somebody else has its number: that one is left alone, in every way
            struckOff(p), ++others;
            continue;
        }
        if (host::alivePed(p)) {
            ++i;
            continue;
        }
        const bool body = there(p);
        if (body) line("guards: " + name(p) + " is down");
        ++(body ? dead : gone);
        farewell(p);
    }
    const std::string left = std::to_string(s.round.all().size());
    if (dead) host::notify("Bodyguard down, " + left + " left");
    if (gone) line("guards: " + std::to_string(gone) + " gone from the world, " + left + " left");
    if (others) line("guards: " + std::to_string(others) + " gone, somebody else has the number now, " + left + " left");
}
// After a load the world is another one. A guard of ours is a person the game keeps for a script, of the model it joined with; whoever is
// not, under the same number, was never hired and is not touched. Should a loading screen ever come without a new world, the guards stay.
// So do they when the game does not answer the question: then only the model can tell.
bool keptForUs(const Ped& p) {
    const bool kept = ENTITY::IS_ENTITY_A_MISSION_ENTITY(p) != FALSE;
    return kept || vinco::lastCall != VINCO_CALL_DONE;
}
void forgetGuards() {
    State& s = state();
    int others = 0;
    for (std::size_t i = 0; i < s.round.all().size();) {
        const Ped p = s.round.all()[i].who;
        if (there(p) && stillTheGuard(p) && keptForUs(p)) ++i;
        else struckOff(p), ++others;
    }
    if (others) line("guards: a load - " + std::to_string(others) + " of before are forgotten, " + std::to_string(s.round.all().size()) + " left");
}
const bool g_forgetsAtLoad = forgetAtLoad(&forgetGuards);
void keepSettled(uint64_t now) {
    State& s = state();
    std::size_t done = 0;
    for (const Guard& g : s.round.all()) {
        if (done >= kTold) return;  // the others in the next tick
        More& m = s.more[g.who.b];
        if (!m.settleAt || now < m.settleAt) continue;
        ++done, m.settleAt = 0;
        if (s.rows.stand && g.foe.valid() && host::alivePed(g.who)) counted(g.who), steady(g.who);
    }
}
// Whether the stand-and-shoot task works. One shot by a guard that has it and does not run is enough, whenever it falls. It is given up for
// the session only after a whole trial that nothing disturbed: the same foe, alive, and no other word to the guard.
void judgeShooting(uint64_t now) {
    State& s = state();
    for (const Guard& g : s.round.all()) {
        if (s.shoots) return;
        More& m = s.more[g.who.b];
        if (!m.proofAt || now < m.proofFrom + kSettledAfter) continue;
        if (g.foe != m.proofFoe || g.back || !host::alivePed(g.who) || !host::alivePed(m.proofFoe)) {
            m.proofAt = 0;
            continue;
        }
        const bool runs = PED::IS_PED_FLEEING(g.who) != FALSE, over = now >= m.proofAt;
        if (!runs && (PED::IS_PED_SHOOTING(g.who) || (over && PED::IS_PED_IN_COMBAT(g.who, m.proofFoe)))) {
            s.shoots = 1;
            line("guards: stand and shoot works");
        } else if (over) {
            m.proofAt = 0;
            if (!runs) {
                if (m.proofFrom < s.quietAt) continue;  // began before the last one was over: the same moment, maybe the same wall
                s.quietAt = now;
                if (++s.quiet < kMostQuiet) continue;
            }
            s.shoots = -1, s.round.noShooting();
            line("guards: stand and shoot shows nothing, the combat task goes on");
        }
    }
}
void tellReport() {
    State& s = state();
    Report r;
    if (!s.round.over(r)) return;
    char head[160];
    snprintf(head, sizeof head, "guards: fight over after %.0f s%s: %zu guards%s, %d foes (%d you shot at, %d ordered); ", static_cast<double>(r.lasted) / 1000.0,
             s.longer ? " with the longer list" : "", r.guards, s.round.all().empty() ? " (none left)" : "", r.foes, r.shotAt, r.ordered);
    std::string text = head;
    if (r.fled.empty()) text += "nobody fled";
    else {
        text += "fled: ";
        for (std::size_t i = 0; i < r.fled.size(); ++i)
            text += (i ? ", " : "") + (there(r.fled[i].first) ? name(r.fled[i].first) : "one who is gone") + " " + std::to_string(r.fled[i].second) + "x";
    }
    if (!s.changed.empty()) {
        text += "; settings the game had changed: ";
        int n = 0;
        for (const auto& [what, times] : s.changed) {
            if (n == 12) {
                text += ", ...";
                break;
            }
            text += (n++ ? ", " : "") + what + " " + std::to_string(times) + "x";
        }
    }
    s.changed.clear();
    line(text);
}

}  // namespace

// ---- For everybody ----------------------------------------------------------------------------------------------------
std::vector<Ped> all() {
    std::vector<Ped> out;
    for (const Guard& g : state().round.all()) out.push_back(g.who);
    return out;
}
bool is(const Ped& ped) { return ped.valid() && state().round.is(ped); }

Answer hire(const Ped& ped, const Rows& rows) {
    State& s = state();
    if (is(ped)) return {};
    switch (fit(looksLike(ped))) {
    case Fit::never: return answer(Outcome::refused, 0, "This person can't be a bodyguard");
    case Fit::police: return answer(Outcome::refused, 0, "Police can't be bodyguards in this game");
    case Fit::yes: break;
    }
    if (s.round.all().size() >= kMost) return full();
    s.rows = rows;
    s.round.add(ped);
    welcome(ped, rows);
    return answer(Outcome::done, 1, "");
}
Answer hireNearest(int count, float radius, const Rows& rows) {
    State& s = state();
    if (s.round.all().size() >= kMost) return full();
    int hired = 0, police = 0;
    for (const Ped& p : host::peopleNearby(radius, 32)) {
        if (hired >= count || s.round.all().size() >= kMost) break;
        if (is(p)) continue;
        const Fit f = fit(looksLike(p));
        police += f == Fit::police;
        if (f == Fit::yes) hired += hire(p, rows).ok();
    }
    if (hired) return answer(Outcome::done, hired, "Recruited " + std::to_string(hired) + " bodyguard(s)");
    if (police)
        return answer(Outcome::refused, 0, "Only police nearby (" + std::to_string(police) + "): police can't be bodyguards - use Hire security guards");
    return answer(Outcome::nothing, 0, "Nobody nearby to recruit - use Hire security guards");
}
void orderNew(int count) {
    State& s = state();
    const int coming = static_cast<int>(std::count_if(s.coming.begin(), s.coming.end(), [](const Coming& c) { return c.wanted; }));
    s.toMake = std::clamp(count, 0, std::max(0, static_cast<int>(kMost - std::min(kMost, s.round.all().size())) - coming));
    s.failures = 0;
}
int ordered() {
    const State& s = state();
    return s.toMake + static_cast<int>(std::count_if(s.coming.begin(), s.coming.end(), [](const Coming& c) { return c.wanted; }));
}
void dismiss(const Ped& ped) {
    if (!is(ped)) return;
    line("guards: " + name(ped) + " dismissed");
    farewell(Ped(ped));
}
Answer dismissAll() {
    State& s = state();
    s.toMake = 0;
    for (Coming& c : s.coming) c.wanted = false;  // deleted when the game has made them
    const std::vector<Ped> everybody = all();
    for (const Ped& p : everybody) farewell(p);
    line("guards: " + std::to_string(everybody.size()) + " dismissed");
    return answer(Outcome::done, static_cast<int64_t>(everybody.size()), "Bodyguards dismissed: " + std::to_string(everybody.size()));
}
Answer attack(const Ped& foe) {
    State& s = state();
    if (s.round.all().empty()) return answer(Outcome::nothing, 0, "No bodyguards yet: hire or recruit some first");
    if (!host::alivePed(foe) || foe == host::me() || foe == host::otherCharacter() || is(foe) || PED::IS_PED_A_PLAYER(foe))
        return answer(Outcome::refused, 0, "Aim at a person first");
    if (!s.round.order(foe, where(foe), GetTickCount64())) return answer(Outcome::nothing, 0, "");
    s.next = 0;
    line("guards: ordered to attack " + name(foe));
    return answer(Outcome::done, 1, "Guards attack " + host::shownPersonName(foe));
}

void tick(const Ped& you, const Rows& rows, uint64_t now) {
    State& s = state();
    s.rows = rows;
    if (!you.valid()) return;
    if (s.toMake || !s.coming.empty()) makeNew(you, now);
    if (s.round.all().empty()) return;
    if (now >= s.keepAt || now >= s.next) missing();
    if (now >= s.keepAt) {
        s.keepAt = now + kKeepEvery;
        const uint32_t side = mySide();
        for (const Guard& g : s.round.all()) yourSide(g.who, side);
    }
    yourTarget(you);
    keepSettled(now);
    judgeShooting(now);
    if (!s.orders.empty()) return someOrders(now);
    if (now < s.next || !search(you)) return;
    // The people of this round are known: decide.
    s.around.clear(), s.looked = 0;
    std::vector<Seen> seen;
    const Vehicle car = host::myVehicle();
    for (const Guard& g : s.round.all()) seen.push_back(lookAtGuard(g, you, car));
    for (const Order& o : s.round.step(lookAtYou(you), seen, s.people, rows, now)) s.orders.push_back(o), s.told.push_back(s.round.all()[o.guard].who);
    s.people.clear();
    for (const Guard& g : s.round.all()) ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(g.who);  // who hurt them now has been counted
    s.next = now + (s.round.foes().empty() ? kCalmRound : kFightRound);
    tellReport();
}

void startAnewGuards() { state() = State{}; }

}  // namespace vinco::people::guards
