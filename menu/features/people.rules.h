// People: every rule that needs no game. What a person needs to stand and fight, the guns of a set, who waits for one, the bodyguards'
// round, who may be thrown and how, the landing, the held rating. people.cpp and its neighbours ask the game and carry out what is
// decided here; tests/guardstest.cpp and tests/throwstest.cpp try the rules on made-up people.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <tuple>
#include <utility>
#include <vector>
#include "../../sdk/vinco/values.h"
#include "../text_core.h"

namespace vinco::people {

// ---- Names as the game's numbers --------------------------------------------------------------------------------------
constexpr char lowered(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
using textcore::nameHash;  // 32 bits: groups, guns, shakes
constexpr uint64_t modelKey(const char* s) {  // 64 bits: models. The first half of MurmurHash3 x64_128, seed 0, of the small letters
    const auto turn = [](uint64_t v, int by) { return v << by | v >> (64 - by); };
    const auto mix = [](uint64_t v) {
        v ^= v >> 33, v *= 0xFF51AFD7ED558CCDull, v ^= v >> 33, v *= 0xC4CEB9FE1A85EC53ull;
        return v ^ v >> 33;
    };
    constexpr uint64_t a = 0x87C37B91114253D5ull, b = 0x4CF5AD432745937Full;
    uint64_t size = 0, one = 0, two = 0;
    while (s[size]) ++size;
    for (uint64_t from = 0;; from += 16) {
        uint64_t low = 0, high = 0;
        const uint64_t here = size - from < 16 ? size - from : 16;
        for (uint64_t i = 0; i < here; ++i)
            (i < 8 ? low : high) |= static_cast<uint64_t>(static_cast<uint8_t>(lowered(s[from + i]))) << (i % 8 * 8);
        low *= a, low = turn(low, 31), low *= b;
        high *= b, high = turn(high, 33), high *= a;
        one ^= low;
        if (here < 16) {
            two ^= high;
            break;
        }
        one = turn(one, 27), one += two, one = one * 5 + 0x52DCE729u;
        two ^= high;
        two = turn(two, 31), two += one, two = two * 5 + 0x38495AB5u;
    }
    one ^= size, two ^= size, one += two, two += one;
    one = mix(one), two = mix(two);
    return one + two;
}
inline float metresBetween(const Vector3& a, const Vector3& b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// ---- Who stands and fights --------------------------------------------------------------------------------------------
// What every distance and time below is made of. Metres, metres per second, milliseconds.
constexpr float kPistolReach = 60.f;    // a street, its pavements and the front gardens: farther away few shots of a pistol hit
constexpr float kRifleReach = 120.f;    // one block, twice that
constexpr float kRun = 4.5f, kSprint = 7.f;
constexpr uint64_t kTaskBegins = 1000;  // from the call until the person can be seen doing it
constexpr uint64_t timeFor(float metres, float speed) { return static_cast<uint64_t>(metres / speed * 1000.f); }

// What a person is told so that it is a bodyguard: it stays with you, stands and fires, never runs, chases nobody, hits no friend, shoots
// from your car or boat, and leaves people alone who are no danger. The numbers are this game's own and do not mean what they meant in the
// game before it.
//
// Known, and left as the model has them:
//   13 may arrest             nobody asked for prisoners
//   25 investigates           noises do not reach it: it hears only its orders (SET_BLOCKING_OF_NON_TEMPORARY_EVENTS). On the longer list
//   75 may leave vehicles     in a car that stands it is a target, and a rifle cannot be fired from a seat: getting out to fight is right.
//                             When you drive off it is given its seat again
//   90 gives up on a target that flees   whoever you order it to attack will run. Who is no danger any more, the round decides (Opponents)
//   115 may use vehicles      yours is one
//   numbers 44 (distance kept to the target), 61 and 62 (seconds until it charges)   it neither walks up to anybody nor charges, see below
//   numbers 48 and 50 (being pinned down)   nobody knows their scale; switch 48 on the longer list says the same without one
enum class Set { skill, movement, range, lostTarget, flag, number };
struct Setting {
    Set what;
    int id;       // of a switch or a number
    float value;  // of a switch 1 or 0
};
constexpr Setting turnOn(int id) { return {Set::flag, id, 1.f}; }
constexpr Setting turnOff(int id) { return {Set::flag, id, 0.f}; }
constexpr Setting setTo(int id, float value) { return {Set::number, id, value}; }

inline constexpr Setting kBodyguard[] = {
    // how it fights
    {Set::skill, 0, 2.f},       // professional: that is what it was hired for
    {Set::movement, 0, 1.f},    // defends: moves for a clear shot, but does not go forward, away from you
    {Set::range, 0, 3.f},       // very far: with any shorter one it walks up to the opponent first
    {Set::lostTarget, 0, 1.f},  // never loses the target: with 0 it stops at every parked car in between, with 2 it goes searching
    turnOn(7),                  // always fights: it does not weigh up whether to
    turnOn(23),                 // goes against a gun without having one: its own may still be on the way
    turnOn(38),                 // a bullet that passes changes nothing about its order
    setTo(30, kRifleReach),     // shoots at whoever counts as an opponent, without going nearer (Opponents lets go of them before that)
    setTo(12, 0.f),             // keeps its gun when hit: without one it protects nobody
    // it does not run
    turnOff(8),                 // the switch for people who always do
    turnOn(43),                 // not out of a fight
    turnOff(15),                // not from a greater number: that is when you need it
    turnOff(161),               // not because it has no gun yet
    setTo(8, 0.f),              // nor as the last one of you left
    turnOff(123),               // nor later on, for either of two reasons of the game
    turnOff(124),
    turnOff(144),               // whoever was hired behind a counter does not hide there
    turnOff(145),               // nor indoors
    turnOff(64),                // and it does not take your car to get away
    turnOff(65),
    turnOff(122),               // when one of you in the car is hit, it shoots back
    // it stays with you
    turnOff(16),                // no charging
    turnOff(17),                // no chase on foot
    turnOff(19),                // no chase in somebody's car either
    turnOn(54),                 // and no looking around for more
    turnOff(102),               // cover is somewhere else: on the way there it neither shoots nor stands by you. The row for health makes up for it
    // whom it does not hurt
    turnOn(113),                // holds fire while a friend is in the way: up to twenty of them stand around you
    turnOn(50),                 // a shot of one of you that goes wrong is no reason to turn on them
    turnOff(22),                // whoever lies down is out of it
    // on the move
    turnOn(61),                 // shoots from your car
    turnOn(127),                // and from your boat
};
// The longer list: whether these help is not known, so they stay out until a run of the release test has compared both ("Guards: the longer
// list" there, longerList() in people.h). Each says a second time, in the game's other words, what the first list asks for.
inline constexpr Setting kBodyguardLonger[] = {
    turnOff(25),     // does not go and see what a noise was
    turnOn(42),      // a fight that begins beside it is nothing to react to: the order comes
    turnOn(48),      // cannot be pinned down: goes on shooting under fire
    turnOff(76),     // does not step back from somebody who comes near: that somebody comes for you
    turnOff(78),     // does not leave the place it defends,
    turnOff(80),     // whatever the reason
    turnOff(96),     // does not go forward without cover
    setTo(7, 0.f),   // no flinching at bullets
    setTo(55, 0.f),  // stands to fire at any distance
    setTo(69, 0.f),  // no stumbling when hit
};

constexpr bool listed(const Setting& wanted) {
    for (const Setting& s : kBodyguard)
        if (s.what == wanted.what && s.id == wanted.id && s.value == wanted.value) return true;
    return false;
}

// ---- Guns -------------------------------------------------------------------------------------------------------------
struct Gun { uint32_t key; const char* name; };
constexpr int kSets = 4;
constexpr uint32_t kUnarmed = 0x5595784Fu;
inline constexpr Gun kGuns[kSets][2] = {
    // the second one is for whoever does not get the first
    {{0x9B877501u, "Vom Feuer VF5"}, {0x5875B5DCu, "Klose K17 Pistol"}},                       // Basic
    {{0x63900E61u, "Duke Mustang .357 Revolver"}, {0x63701876u, "Duke 1922 Pistol"}},          // Gunslinger
    {{0x298D4E30u, "Duke 556 Assault Rifle"}, {0xF238661Cu, "Fortune & Son Moreland 850"}},    // Heavy
    {{0xE685E32Fu, "Hawk & Little Mediator"}, {0x5875B5DCu, "Klose K17 Pistol"}},              // Stealth
};

struct ArmJob {
    Ped ped;
    int set = 0;
    bool quiet = false;  // one of a crowd
    // where it stands
    int gun = 0;             // 0 the first, 1 the second, 2 whatever it has of its own
    uint32_t drawn = 0;      // the gun it was told to take out
    uint32_t ticket = 0;     // the game is giving it
    bool asked = false, again = false;
    int refused = 0;
    uint64_t dueAt = 0, askedAt = 0;
};
// Who waits for a gun: 96 at most, each once, those who are not one of a crowd first. One step a tick; while one waits for the game the
// next is served.
constexpr std::size_t kMostWaiting = 96;
inline bool queueForGun(std::vector<ArmJob>& list, const Ped& ped, int set, bool quiet) {
    if (!ped.valid()) return false;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].ped == ped) {
            if (list[i].set == set && list[i].quiet == quiet) return true;
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));  // the later wish counts
            break;
        }
    if (list.size() >= kMostWaiting) {
        if (quiet || !list.back().quiet) return false;
        list.pop_back();
    }
    auto at = list.end();
    if (!quiet) at = std::find_if(list.begin(), list.end(), [](const ArmJob& j) { return j.quiet; });
    ArmJob job;
    job.ped = ped, job.set = std::clamp(set, 0, kSets - 1), job.quiet = quiet;
    list.insert(at, job);
    return true;
}
inline std::size_t nextForGun(const std::vector<ArmJob>& list, uint64_t now) {  // list.size(): all of them wait for the game
    std::size_t i = 0;
    while (i < list.size() && now < list[i].dueAt) ++i;
    return i;
}

// ---- Bodyguards -------------------------------------------------------------------------------------------------------
namespace guards {

struct Model { const char* name; uint64_t key; };
#define VINCO_GUARD_MODEL(name) Model{name, modelKey(name)}
inline constexpr Model kModels[] = {
    VINCO_GUARD_MODEL("s_m_x_aa_privatesecurityhighend_00"),
    VINCO_GUARD_MODEL("s_m_x_aa_privatesecurityhigh_00"),
    VINCO_GUARD_MODEL("s_f_x_aa_privatesecurityhighend_00"),
    VINCO_GUARD_MODEL("s_m_m_aa_bouncerhigh_00"),
};
#undef VINCO_GUARD_MODEL

// A round's distances (metres), times (milliseconds) and limits, out of the few numbers at "Who stands and fights".
constexpr std::size_t kMost = 20;                // more do not fit on the page, nor around you
constexpr std::size_t kMostOpponents = kMost;    // one for each: more would be on nobody's sights, they come up as soon as one is down
constexpr int kGroupRoom = 7;                    // the game's own group: you and seven
// Who counts. In reach when they are taken in, still in reach when they are let go of.
constexpr float kNewWithin = kPistolReach;       // so that every guard can answer, whatever it carries
constexpr uint64_t kQuietFor = 8000;             // without a sign: a new magazine (3 s) and 20 m to the next corner at a run (4.5 s) are no end
constexpr float kForgottenBeyond = kNewWithin + kSprint * (kQuietFor / 1000.f);  // 116: from the edge nobody gets there before they are forgotten anyway
// Orders.
constexpr uint64_t kSettle = 2 * kTaskBegins;    // for an order to begin, and for one round to see it: until then the same is not said again
constexpr uint64_t kIdleFor = 2 * kSettle;       // neither shooting nor in combat: one kSettle for the order, one for a few steps to a clear shot
constexpr uint64_t kShootFor = 3 * kSettle;      // one stand-and-shoot task: worth beginning, and short enough for a target that moves on
constexpr uint64_t kFleesWithin = kSettle + timeFor(kNewWithin, kSprint);  // 10.6 s. "Keeps running": again before a sprint would have taken it out of the fight
// Where it belongs. The follow task ends 1.5 m from the place.
constexpr float kOffPlace = 3.f;                 // twice that: somebody may stand in the way
constexpr float kBackBeyond = kNewWithin / 2;    // 30. In a fight: from farther off it does not reach who stands as far on your other side
constexpr uint64_t comesBackIn(float metres) { return kTaskBegins + timeFor(metres, kRun); }  // called back: so long it is given, no longer
constexpr uint64_t kFightsOn = kShootFor;        // and then it fights before it is called again
constexpr float kBesideBeyond = kRun * 10.f;     // 45. In peace: more than ten seconds of running, so it is set down beside you
constexpr float kBesideInFight = kNewWithin;     // in a fight later: from there it reaches nobody who is after you
// Your car.
constexpr float kSeatWithin = kBackBeyond;       // as far off as one that is with you can be, in a fight too
constexpr float kDriving = kSprint;              // metres per second: faster than anybody runs, so nobody is told to
// Turning on you.
constexpr int kTurns = 3;                        // once is a stray shot of yours, twice bad luck
constexpr uint64_t kTurnsWithin = 30000;         // three times in half a minute, on average every ten seconds: it means it

// The steps of "Guard health", as the row saves them (0 to 3). The names stand at the row (menu/forward/K10.guards.inc). The points are those
// of the mods Crew and Partner, so that "Sturdy" is the same everywhere.
struct Health { int points; bool invincible; };
inline constexpr Health kHealth[] = {
    {200, false},  // Ordinary: what the game gives everybody
    {450, false},  // Sturdy: more than two of them, so one fight with a few people
    {750, false},  // Hard to kill: nearly four, for the police or a gang
    {200, true},   // Invincible: nothing takes a point, so it needs no more of them
};

struct Rows {  // the page's switches and choices
    bool follow = true, ride = true, defend = true, stand = true;
    int health = 1;  // of kHealth
    int set = 0;     // of kGuns
};

// The place of a guard, seen from you (x to the right, y ahead): seven beside and behind you, then rows of five, 1.5 m apart.
inline Vector3 placeOf(int slot) {
    constexpr float first[7][2] = {{-1.5f, 0.f}, {1.5f, 0.f}, {0.f, -1.5f}, {-1.5f, -1.5f}, {1.5f, -1.5f}, {-3.f, -1.5f}, {3.f, -1.5f}};
    slot = std::clamp(slot, 0, static_cast<int>(kMost) - 1);
    if (slot < 7) return Vector3{first[slot][0], first[slot][1], 0.f, 0.f};
    const int n = slot - 7;
    return Vector3{static_cast<float>(n % 5 - 2) * 1.5f, -3.f - static_cast<float>(n / 5) * 1.5f, 0.f, 0.f};
}

// Whether somebody can be a bodyguard at all.
struct Candidate { bool there = false, player = false, story = false, dead = false, human = false, police = false; };
enum class Fit { yes, never, police };
inline Fit fit(const Candidate& c) {
    if (!c.there || c.player || c.story || c.dead || !c.human) return Fit::never;
    return c.police ? Fit::police : Fit::yes;  // the game never lets one of them fight the police
}

// What the game shows in one round.
struct You {
    Vector3 at;
    bool inAir = false;
    bool inCar = false;
    float speed = 0;             // of the car
    std::vector<int> freeSeats;  // of the car
};
struct Seen {  // one guard, in the order of all()
    Vector3 at, place;  // where it is and where it belongs
    bool shooting = false, inCombat = false, fightsYou = false, fleeing = false, still = false;
    bool inYourCar = false, inVehicle = false;
};
struct Person {  // a foe we know or somebody near you
    Ped who;
    Vector3 at;
    bool alive = true;
    bool sign = false;   // fights you or a guard, hurt a guard, shoots
    bool yours = false;  // you shoot at them
};
enum class Do {
    enterFight,  // the first order of a fight: out of your group first
    fight,       // the order again, or another foe
    shoot,       // stand and shoot instead: this one keeps running away
    back,        // to its place
    follow,      // to its place, and stay with you
    beside,      // is set there
    seat,        // into your car
    leaveCar,
    peace,       // the fight is over
    calm,        // it turned on you
    halt,        // "Follow me" went off
    sendAway,    // it turned on you once too often
};
struct Order {
    std::size_t guard;
    Do what;
    Ped foe;
    int seat = -1;
};

// ---- Opponents --------------------------------------------------------------------------------------------------------
enum class Why { seen, yours, ordered };  // it fights you or a guard, you shoot at it, you gave the order. The later one counts more
struct Opponent {
    Ped who;
    Vector3 at;
    Why why = Why::seen;
    uint64_t sign = 0;  // the last one
    uint64_t order = 0;  // which of your orders was about it, counted from 1; the last one if there were several
    bool ordered() const { return why == Why::ordered; }
    uint64_t till() const { return ordered() ? UINT64_MAX : sign + kQuietFor; }  // until they are down, or a while after the last sign
};
// Who is against you, each once, and why. Knows nothing of the guards.
class Opponents {
public:
    const std::vector<Opponent>& all() const { return all_; }
    bool empty() const { return all_.empty(); }
    bool has(const Ped& p) const { return std::any_of(all_.begin(), all_.end(), [&](const Opponent& o) { return o.who == p; }); }
    // A sign of theirs or an order of yours. False: there is no room for one like this.
    bool meet(const Ped& p, const Vector3& at, Why why, uint64_t now) {
        if (!p.valid()) return false;
        const uint64_t order = why == Why::ordered ? ++orders_ : 0;
        for (Opponent& o : all_)
            if (o.who == p) {
                o.at = at, o.sign = now, o.why = std::max(o.why, why), o.order = std::max(o.order, order);
                return true;
            }
        if (all_.size() >= kMostOpponents && !makeRoom(why, now)) return false;
        all_.push_back({p, at, why, now, order});
        return true;
    }
    void moved(const Ped& p, const Vector3& at) {
        for (Opponent& o : all_)
            if (o.who == p) o.at = at;
    }
    void drop(const Ped& p) {  // dead, or one of yours now
        all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const Opponent& o) { return o.who == p; }), all_.end());
    }
    // Who is far from you or has been quiet, and with "Defend me" off everybody. Never whom you ordered.
    void letGo(const Vector3& you, bool defend, uint64_t now) {
        all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const Opponent& o) {
            return !o.ordered() && (!defend || now > o.till() || metresBetween(o.at, you) > kForgottenBeyond);
        }), all_.end());
    }
    void clear() { all_.clear(); }

private:
    std::vector<Opponent> all_;
    uint64_t orders_ = 0;
    // The one longest without a sign goes; an ordered one only for another ordered one, and then the oldest order. Among those of the same
    // moment nobody goes: else they would push each other out in every round.
    bool makeRoom(Why why, uint64_t now) {
        const auto goes = std::min_element(all_.begin(), all_.end(), [](const Opponent& a, const Opponent& b) {
            return std::tie(a.order, a.sign) < std::tie(b.order, b.sign);
        });
        if (why != Why::ordered && (goes->ordered() || goes->sign >= now)) return false;
        all_.erase(goes);
        return true;
    }
};

struct Report {  // a fight that is over
    uint64_t lasted = 0;
    std::size_t guards = 0;                 // the most there were in it
    int foes = 0, shotAt = 0, ordered = 0;  // all of them; those you shot at, those you ordered
    std::vector<std::pair<Ped, int>> fled;  // who of the guards ran away, and how often. A run counts once, however long
};
// One fight, from the first opponent to the last, or until no guard is left.
class Fight {
public:
    // True: it is over with this look, and `out` tells about it.
    bool look(const std::vector<Opponent>& against, std::size_t guards, uint64_t now, Report& out) {
        if (!on_ && against.empty()) return false;
        if (!on_) on_ = true, since_ = now;
        guards_ = std::max(guards_, guards);
        for (const Opponent& o : against) {
            const auto known = std::find_if(met_.begin(), met_.end(), [&](const auto& m) { return m.first == o.who; });
            if (known == met_.end()) met_.push_back({o.who, o.why});
            else known->second = std::max(known->second, o.why);
        }
        if (!against.empty()) return false;
        const auto those = [&](Why why) { return static_cast<int>(std::count_if(met_.begin(), met_.end(), [&](const auto& m) { return m.second == why; })); };
        out = {now - since_, guards_, static_cast<int>(met_.size()), those(Why::yours), those(Why::ordered), std::move(fled_)};
        *this = {};
        return true;
    }
    void ran(const Ped& guard) {
        const auto at = std::find_if(fled_.begin(), fled_.end(), [&](const auto& f) { return f.first == guard; });
        if (at == fled_.end()) fled_.push_back({guard, 1});
        else ++at->second;
    }

private:
    bool on_ = false;
    uint64_t since_ = 0;
    std::size_t guards_ = 0;
    std::vector<std::pair<Ped, Why>> met_;  // each once, whoever goes and comes back
    std::vector<std::pair<Ped, int>> fled_;
};

// ---- The round --------------------------------------------------------------------------------------------------------
struct Guard {
    Ped who;
    int slot = 0;
    Ped foe, given;  // chosen, and who the last order was about
    bool fighting = false, following = false, back = false, standing = false, fled = false;
    bool peaceDue = false;  // its fight is over and it has not been told yet
    uint64_t taskAt = 0, busyAt = 0, fledAt = 0;
    uint64_t backTill = 0, backFrom = 0;  // called back until then; not again before
    uint64_t followAt = 0, besideAt = 0, seatAt = 0, leaveAt = 0, calmAt = 0;
    std::array<uint64_t, kTurns> turns{};  // when it turned on you, the oldest first
};

// The guards, their foes and what everybody was told last. Knows nothing of the game: step() gets what is to be seen and answers what to
// tell whom, one thing for each guard at most.
class Round {
public:
    const std::vector<Guard>& all() const { return guards_; }
    const std::vector<Opponent>& foes() const { return foes_.all(); }
    bool is(const Ped& p) const { return index(p) < guards_.size(); }

    bool add(const Ped& p) {
        if (!p.valid() || guards_.size() >= kMost || is(p)) return false;
        Guard g;
        g.who = p;
        for (bool taken = true; taken; g.slot += taken ? 1 : 0)  // the first free place; everybody keeps theirs
            taken = std::any_of(guards_.begin(), guards_.end(), [&](const Guard& o) { return o.slot == g.slot; });
        guards_.push_back(g);
        foes_.drop(p);
        return true;
    }
    void remove(const Ped& p) {
        const std::size_t i = index(p);
        if (i < guards_.size()) guards_.erase(guards_.begin() + static_cast<std::ptrdiff_t>(i));
        if (!guards_.empty()) return;
        foes_.clear();  // nobody is left to fight them
        if (fight_.look(foes_.all(), 0, last_, report_)) done_ = true;
    }
    void clear() { *this = Round{}; }

    // This one counts until they are down, wherever they are. Everybody chooses anew, and this one is the first to get a guard (choose), before
    // whoever you ordered earlier: all of them while nobody else is against you; beside others a share of them, and nobody gets a greater one.
    bool order(const Ped& p, const Vector3& at, uint64_t now) {
        if (!p.valid() || guards_.empty() || is(p)) return false;
        foes_.meet(p, at, Why::ordered, now);
        for (Guard& g : guards_) g.foe = Ped{};
        return true;
    }

    std::vector<Order> step(const You& you, const std::vector<Seen>& seen, const std::vector<Person>& people, const Rows& rows, uint64_t now) {
        std::vector<Order> orders;
        if (guards_.empty() || seen.size() != guards_.size()) return orders;
        last_ = now;
        look(you, people, rows, now);
        choose(seen);
        std::vector<int> seats = you.freeSeats;
        for (std::size_t i = 0; i < guards_.size(); ++i) decide(i, you, seen[i], rows, now, seats, orders);
        return orders;
    }
    // The game has no stand-and-shoot task that works: whoever runs away gets the combat task again and again.
    void noShooting() { shoots_ = false; }
    // Once after a fight, then false until the next one is over.
    bool over(Report& out) {
        if (!done_) return false;
        out = std::move(report_), done_ = false, report_ = {};
        return true;
    }

private:
    std::vector<Guard> guards_;
    Opponents foes_;
    Fight fight_;
    uint64_t last_ = 0;  // the last round
    bool done_ = false, shoots_ = true;
    Report report_;

    std::size_t index(const Ped& p) const {
        std::size_t i = 0;
        while (i < guards_.size() && guards_[i].who != p) ++i;
        return i;
    }
    // Who is against you now: first what is new about those we know, so that they are not taken for quiet when the list is full.
    void look(const You& you, const std::vector<Person>& people, const Rows& rows, uint64_t now) {
        for (const Person& p : people) {
            if (!p.alive) foes_.drop(p.who);
            else if (foes_.has(p.who)) {
                foes_.moved(p.who, p.at);
                if (p.sign || p.yours) foes_.meet(p.who, p.at, p.yours ? Why::yours : Why::seen, now);
            }
        }
        if (rows.defend)
            for (const Person& p : people) {
                if (!p.alive || is(p.who) || foes_.has(p.who)) continue;
                const float away = metresBetween(p.at, you.at);
                if (p.yours && away <= kForgottenBeyond) foes_.meet(p.who, p.at, Why::yours, now);
                else if (p.sign && away <= kNewWithin) foes_.meet(p.who, p.at, Why::seen, now);
            }
        foes_.letGo(you.at, rows.defend, now);
        if (!fight_.look(foes_.all(), guards_.size(), now, report_)) return;
        done_ = true;
        for (Guard& g : guards_) endFight(g);
    }
    // Nothing of a fight goes into the next one, even when that begins before the guard could be told of the peace: you may be driving.
    static void endFight(Guard& g) {
        g.peaceDue = g.peaceDue || g.fighting;
        g.fighting = g.back = g.standing = g.fled = false, g.given = Ped{}, g.backFrom = g.fledAt = 0;
    }
    // Whoever has the fewest guards; then your last order, the one before it and so on; then the nearest.
    void choose(const std::vector<Seen>& seen) {
        const std::vector<Opponent>& foes = foes_.all();
        std::vector<int> on(foes.size(), 0);
        for (Guard& g : guards_) {
            std::size_t f = 0;
            while (f < foes.size() && foes[f].who != g.foe) ++f;
            if (f < foes.size()) ++on[f];
            else g.foe = Ped{};
        }
        for (std::size_t i = 0; i < guards_.size(); ++i) {
            if (guards_[i].foe.valid()) continue;
            std::size_t best = foes.size();
            float metres = 0;
            for (std::size_t f = 0; f < foes.size(); ++f) {
                const float away = metresBetween(foes[f].at, seen[i].at);
                const auto rank = [&](std::size_t n, float m) { return std::make_tuple(on[n], UINT64_MAX - foes[n].order, m); };
                if (best == foes.size() || rank(f, away) < rank(best, metres)) best = f, metres = away;
            }
            if (best < foes.size()) guards_[i].foe = foes[best].who, ++on[best];
        }
    }
    void decide(std::size_t i, const You& you, const Seen& s, const Rows& rows, uint64_t now, std::vector<int>& seats, std::vector<Order>& out) {
        Guard& g = guards_[i];
        const auto say = [&](Do what, int seat = -1) { out.push_back({i, what, g.foe, seat}); };
        const float away = metresBetween(s.at, you.at);
        const bool driving = you.inCar && you.speed > kDriving;

        if (s.fightsYou) {
            if (g.calmAt && now - g.calmAt < kSettle) return;
            g.calmAt = now;
            for (std::size_t t = 1; t < g.turns.size(); ++t) g.turns[t - 1] = g.turns[t];
            g.turns.back() = now;
            const bool often = g.turns.front() && now - g.turns.front() <= kTurnsWithin;
            endFight(g), g.foe = Ped{}, g.following = g.peaceDue = false;  // this order is the peace, too
            return say(often ? Do::sendAway : Do::calm);
        }
        const bool ran = g.fighting && g.foe.valid() && ranAway(g, s, now);
        if (you.inCar && rows.ride && !s.inYourCar && away <= kSeatWithin && !seats.empty() && now - g.seatAt >= kSettle &&
            (driving || !g.foe.valid())) {
            const int seat = seats.front();
            seats.erase(seats.begin());
            g.seatAt = now, g.following = g.back = false, g.given = Ped{};
            return say(Do::seat, seat);
        }
        if (driving) return;
        if (!you.inCar && s.inVehicle && (rows.follow || rows.ride)) {
            if (now - g.leaveAt < kSettle + kTaskBegins) return;
            g.leaveAt = now, g.following = g.back = false, g.given = Ped{};
            return say(Do::leaveCar);
        }
        if (g.foe.valid()) fight(g, s, ran, away, you, rows, now, say);
        else peace(g, s, away, you, rows, now, say);
    }
    // Whether it has begun to run away, or still does a while after it was told. A run is counted when it begins, wherever the guard is and
    // whatever it does; how often it is told to stop does not count.
    bool ranAway(Guard& g, const Seen& s, uint64_t now) {
        if (!s.fleeing) return g.fled = false;
        if (!g.fled) fight_.ran(g.who);
        else if (now - g.fledAt < kSettle) return false;
        if (g.fledAt && now - g.fledAt <= kFleesWithin) g.standing = true;
        g.fled = true, g.fledAt = now;
        return true;
    }
    template <class Say>
    void fight(Guard& g, const Seen& s, bool ran, float away, const You& you, const Rows& rows, uint64_t now, const Say& say) {
        const auto task = [&](Do what) { g.given = g.foe, g.taskAt = g.busyAt = now, say(what); };
        if (!g.fighting) {
            g.fighting = true, g.following = g.peaceDue = false;
            return task(Do::enterFight);
        }
        if (s.shooting || s.inCombat) g.busyAt = now;
        const Do how = g.standing && rows.stand && shoots_ ? Do::shoot : Do::fight;
        const bool tooFar = rows.follow && !s.inVehicle && away > kBackBeyond;
        if (tooFar && away > kBesideInFight && !you.inAir && now - g.besideAt >= kSettle) {  // you are somewhere else altogether
            g.besideAt = now, g.back = false, g.given = Ped{};
            return say(Do::beside);
        }
        // Whoever runs is told at once, however far it is, and gets the time to do it before it is called back. Only when it runs again and
        // there is no stand-and-shoot task, the way back is the better answer.
        const bool wayBack = tooFar && g.standing && how == Do::fight && (g.back || now >= g.backFrom);
        if (rows.stand && ran && !wayBack) {
            g.back = false, g.backFrom = std::max(g.backFrom, now + (how == Do::shoot ? kShootFor : kSettle));
            return task(how);
        }
        if (g.back) {
            if (metresBetween(s.at, s.place) > kOffPlace && now < g.backTill) return;
            g.back = false, g.backFrom = now + kFightsOn;  // so long it fights from where it stands
            return task(how);
        }
        if (tooFar && now >= g.backFrom) {
            g.back = true, g.backTill = now + comesBackIn(metresBetween(s.at, s.place));
            return say(Do::back);
        }
        if (rows.stand && s.fleeing) return;  // what it was told needs a moment
        if (g.given != g.foe) return task(how);
        if (how == Do::shoot && now - g.taskAt >= kShootFor) return task(how);
        if (now - g.busyAt >= kIdleFor) return task(how);
    }
    template <class Say>
    void peace(Guard& g, const Seen& s, float away, const You& you, const Rows& rows, uint64_t now, const Say& say) {
        if (g.peaceDue) {
            g.peaceDue = g.following = false;
            return say(Do::peace);
        }
        if (!rows.follow) {
            if (!g.following) return;
            g.following = false;
            return say(Do::halt);
        }
        if (s.inVehicle) {
            g.following = false;
            return;
        }
        if (away > kBesideBeyond) {
            if (you.inAir || now - g.besideAt < kSettle) return;
            g.besideAt = now, g.following = false;
            return say(Do::beside);
        }
        if (g.following && !(s.still && metresBetween(s.at, s.place) > kOffPlace && now - g.followAt >= kSettle)) return;
        g.following = true, g.followAt = now;
        say(Do::follow);
    }
};

}  // namespace guards

// ---- Throwing ---------------------------------------------------------------------------------------------------------
constexpr std::size_t kMostThrown = 160;
constexpr uint64_t kThrownFor = 600;
constexpr int kPushes = 3;            // pictures in which the speed is set
constexpr float kKnockWithin = 80.f;  // farther away nobody is knocked out

struct ThrowFacts {
    bool there = false, person = false, vehicle = false;
    bool you = false, yourVehicle = false, story = false, player = false, guard = false;
    bool human = false, dead = false, inVehicle = false, falling = false;  // of a person
    bool sparedInside = false;  // of a vehicle: one of those above sits in it, or an animal
    bool storyInside = false;   // and it is somebody of the story
    float metres = 0;
};
enum class Throw {
    no,
    push,       // only its speed is set: a vehicle, or somebody who falls already
    knockDown,  // knocked out first; the speed follows when they fall
    runAway,    // too far for that: they only flee
};
inline Throw howToThrow(const ThrowFacts& f) {
    if (!f.there || f.you || f.yourVehicle || f.story || f.player || f.guard) return Throw::no;
    if (f.vehicle) return f.sparedInside ? Throw::no : Throw::push;
    if (!f.person || !f.human || f.dead || f.inVehicle) return Throw::no;
    if (f.falling) return Throw::push;
    return f.metres <= kKnockWithin ? Throw::knockDown : Throw::runAway;
}
// Why not, in a word for a mod (vh.throw). "": it may be thrown; "far": only so that they run away.
inline const char* notThrownWord(const ThrowFacts& f) {
    if (!f.there) return "gone";
    if (f.you || f.yourVehicle) return "yours";
    if (f.story || f.player) return "story";
    if (f.guard) return "guard";
    if (f.vehicle) return f.storyInside ? "story" : f.sparedInside ? "seated" : "";
    if (!f.person) return "object";
    if (!f.human) return "animal";
    if (f.dead) return "dead";
    if (f.inVehicle) return "seated";
    return !f.falling && f.metres > kKnockWithin ? "far" : "";
}

struct Thrown {
    Entity who;
    Vector3 speed;
    uint64_t until = 0;
    int pushes = 0;
    bool person = false;
};
class Throws {
public:
    enum class Took { fresh, again, full };
    // `again`: it flies already; it gets the new speed and nothing else. A person is never knocked out twice within its 600 ms.
    Took take(const Entity& who, const Vector3& speed, bool person, uint64_t now) {
        clean(now);
        for (Thrown& t : all_)
            if (t.who == who) {
                t.speed = speed, t.pushes = 0;
                if (!person) t.until = now + kThrownFor;
                return Took::again;
            }
        if (all_.size() >= kMostThrown) return Took::full;
        all_.push_back({who, speed, now + kThrownFor, 0, person});
        return Took::fresh;
    }
    void forget(const Entity& who) {  // it could not be done
        all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const Thrown& t) { return t.who == who; }), all_.end());
    }
    bool has(const Entity& who, uint64_t now) const {
        return std::any_of(all_.begin(), all_.end(), [&](const Thrown& t) { return t.who == who && now < t.until; });
    }
    // One picture: ready(one) says whether its speed can be set now (a person has to fall), push(one) sets it.
    template <class Ready, class Push>
    void tick(uint64_t now, Ready ready, Push push) {
        clean(now);
        for (Thrown& t : all_)
            if (t.pushes < kPushes && ready(t)) ++t.pushes, push(t);
    }
    std::size_t size() const { return all_.size(); }
    void clear() { all_.clear(); }

private:
    std::vector<Thrown> all_;
    void clean(uint64_t now) {
        all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const Thrown& t) { return now >= t.until; }), all_.end());
    }
};

// The shockwave: where it reaches and what it does to somebody at `at`.
inline bool shockReaches(const Vector3& from, const Vector3& at, float radius) {
    const float dx = at.x - from.x, dy = at.y - from.y;
    return dx * dx + dy * dy <= radius * radius && std::fabs(at.z - from.z) <= 0.6f * radius + 3.f;
}
inline Vector3 shockSpeed(const Vector3& from, const Vector3& at, float radius, float strength) {
    float dx = at.x - from.x, dy = at.y - from.y;
    const float away = std::sqrt(dx * dx + dy * dy);
    if (away > 0.01f) dx /= away, dy /= away;
    else dx = 0.f, dy = 1.f;  // right above or below you
    const float speed = 18.f * strength * std::clamp(1.15f - away / std::max(radius, 0.1f), 0.4f, 1.f);
    return Vector3{dx * speed, dy * speed, speed * 0.5f, 0.f};
}

// The stomp: at least 0.6 s in the air on foot, then on the ground.
struct Landing {
    uint64_t since = 0;
    bool tick(bool inAir, bool onFoot, uint64_t now) {
        if (!onFoot) return since = 0, false;
        if (inAir) {
            if (!since) since = now;
            return false;
        }
        const bool landed = since && now - since >= 600;
        since = 0;
        return landed;
    }
};

// ---- The held rating --------------------------------------------------------------------------------------------------
// One story person. A try has worked when the rating still fits at the next look: the game may put it back at once. Three in a row that
// have not: a minute of rest instead of a try every three seconds for ever.
struct RatingWatch {
    static constexpr int kTries = 3;
    static constexpr uint64_t kRest = 60000;
    int failed = 0;  // tries since it last fitted
    uint64_t restTill = 0;
    bool wants(int grade, int condition, int wish, uint64_t now) {
        if (grade == wish && condition == 0) return failed = 0, restTill = 0, false;
        return now >= restTill;
    }
    bool tried(uint64_t now) {  // true: the rest begins
        if (++failed < kTries) return false;
        failed = 0, restTill = now + kRest;
        return true;
    }
};

}  // namespace vinco::people
