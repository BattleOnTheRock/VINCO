// The whole scene of a save: beside you (start_place_core.h) the vehicles and the people round you, staged again after a load. Only what can be
// decided without a game: who of them is noted, the text, whether it belongs to the save that was loaded, and the building step by step.
// scene.inc does it; tests/wholescenetest.cpp plays it. The idea and what is known about the game: mod-planung/22-SZENE-SPEICHERN.md.
//
// In development, off, and nothing in the menu switches it on: only the file VINCO_SceneTest.txt beside the menu (scene.inc).
//
// They are staged, not brought back: the same model, colours, place, direction and doing in simple words. Not the same thoughts, and never
// somebody of the story. A handle is never written down, it is worth nothing after a load.
#pragma once
#include <array>
#include <functional>

#include "start_place_core.h"

namespace vhwhole {
using vhstart::Worn;

inline constexpr const char* kStoreName = ":scene";  // among the stores of a state, beside :start-place
constexpr float kReach = 30.f, kReachDriving = 60.f;  // m; at speed the traffic round you is further away
constexpr size_t kCars = 6, kPeople = 8, kPartsMost = 600;
constexpr float kDrives = 5.f;  // m/s: from here on the save was made on the road

// ---- what is noted ----------------------------------------------------------------------------------------------------------------
enum Does { STANDS, WALKS, RUNS, POSES, FLEES, FIGHTS, DRIVES, RIDES, DOINGS };
inline constexpr const char* kDoesWords[DOINGS] = {"stands", "walks", "runs", "has a posture", "flees", "fights you", "drives", "rides along"};
struct Car {
    uint64_t model = 0;
    float x = 0.f, y = 0.f, z = 0.f, h = 0.f;  // h in radians
    float speed = 0.f;                         // along its nose, m/s
    bool driven = false, police = false, whole = false;
    Worn worn;
    std::vector<uint32_t> parts;
};
struct Person {
    uint64_t model = 0;
    float x = 0.f, y = 0.f, z = 0.f, h = 0.f;
    int does = STANDS;
    uint32_t scene = 0;       // the scenario, for a posture
    int car = -1, seat = -1;  // number among the cars; -1 the wheel
    bool police = false;
};
enum Kind { CALM, DRIVE, CHASE };
inline constexpr const char* kKindWords[] = {"calm", "a drive", "a chase"};
struct Stamp {  // whose scene it is
    uint32_t build = 0;
    vhsave::World at;
};
struct Scene {
    bool any = false;
    Stamp stamp;
    int kind = CALM, stars = 0;
    std::vector<Car> cars;
    std::vector<Person> people;
};

// Somebody or something round you as the game shows it. The reasons why it is left alone come from the game's side.
struct SeenCar { Car car; float away = 0.f; bool yours = false, held = false, dead = false; };  // held: a script of the game, a mod or this menu has it
struct SeenPerson { Person who; float away = 0.f; int inCar = -1; bool yours = false, story = false, held = false, dead = false, animal = false; };  // inCar: number in the list of seen cars, -2 in one that is not there

inline bool usable(float x, float y, float z, float h) { return std::isfinite(x + y + z + h) && std::fabs(x) < vhstart::kEdge && std::fabs(y) < vhstart::kEdge && std::fabs(z) < 5000.f; }
// The carriages of the railways (VINCO_ModelNames.tsv, "train"): one set down beside the rails is a wreck in the road (seen on 2026-12-26 under
// the metro: two of them, one 41 m off the ground).
inline bool isTrain(uint64_t model) {
    constexpr uint64_t kTrains[] = {0x0D9CA116D9C1B64Aull, 0x36D5B35F2DB4DECFull, 0x64784D26585B4C19ull, 0x9C1EF98E53D915CFull,
                                    0x9D6CE81487AAFE39ull, 0xB93E52D4DD9036FFull, 0xDDED95FD84DEC483ull, 0xFC6D3606FCE5C4B4ull};
    return std::find(std::begin(kTrains), std::end(kTrains), model) != std::end(kTrains);
}
// Nearest first, in a chase the police before everybody else (2026-12-26: the car after you was left out, six parked ones were nearer). A car that is driven comes with its driver or not at all: without one it would stand in the lane. Then those on foot, last
// whoever rides along.
inline void choose(const std::vector<SeenCar>& cars, const std::vector<SeenPerson>& people, float reach, Scene& out) {
    out.cars.clear(), out.people.clear();
    const auto order = [](const auto& list) {
        std::vector<size_t> at(list.size());
        for (size_t i = 0; i < at.size(); ++i) at[i] = i;
        std::stable_sort(at.begin(), at.end(), [&](size_t a, size_t b) { return list[a].away < list[b].away; });
        return at;
    };
    const auto fits = [](const SeenPerson& p) { return !p.yours && !p.story && !p.held && !p.dead && !p.animal && p.who.model && usable(p.who.x, p.who.y, p.who.z, p.who.h); };
    std::vector<int> number(cars.size(), -1);
    std::vector<size_t> first = order(cars);
    if (out.stars > 0) std::stable_partition(first.begin(), first.end(), [&](size_t i) { return cars[i].car.police; });
    for (const size_t i : first) {
        const SeenCar& c = cars[i];
        if (out.cars.size() >= kCars) break;
        if (c.yours || c.held || c.dead || !c.car.model || isTrain(c.car.model) || !(c.away <= reach) || !usable(c.car.x, c.car.y, c.car.z, c.car.h)) continue;
        const SeenPerson* driver = nullptr;
        bool known = true;  // everybody in it is somebody of the street
        for (const SeenPerson& p : people) {
            if (p.inCar != static_cast<int>(i)) continue;
            known = known && (fits(p) || p.dead);
            if (p.who.seat == -1) driver = &p;
        }
        if (!known || (c.car.driven && !driver) || (driver && (!fits(*driver) || out.people.size() >= kPeople))) continue;
        number[i] = static_cast<int>(out.cars.size());
        out.cars.push_back(c.car);
        out.cars.back().driven = driver != nullptr;
        if (!driver) { out.cars.back().speed = 0.f; continue; }
        Person p = driver->who;
        p.car = number[i], p.seat = -1, p.does = DRIVES;
        out.people.push_back(p);
    }
    const std::vector<size_t> near_ = order(people);
    for (const size_t i : near_)
        if (const SeenPerson& p = people[i]; out.people.size() < kPeople && p.inCar == -1 && p.away <= kReach && fits(p)) out.people.push_back(p.who), out.people.back().car = -1;
    for (const size_t i : near_)
        if (const SeenPerson& p = people[i]; out.people.size() < kPeople && p.inCar >= 0 && p.who.seat != -1 && number[static_cast<size_t>(p.inCar)] >= 0 && fits(p))
            out.people.push_back(p.who), out.people.back().car = number[static_cast<size_t>(p.inCar)], out.people.back().does = RIDES;
}

// ---- the text ---------------------------------------------------------------------------------------------------------------------
// One entry for each vehicle and each person, so that it reads as a store like any other. In an entry the fields are set apart by blanks.
inline std::string write(const Scene& s) {
    if (!s.any) return "{}";
    char b[320];
    std::snprintf(b, sizeof b, "{\"form\":1,\"build\":%u,\"who\":%d,\"minute\":%lld,\"cash\":%lld,\"bank\":%lld,\"kind\":%d,\"stars\":%d", s.stamp.build, s.stamp.at.who, static_cast<long long>(s.stamp.at.minute),
                  static_cast<long long>(s.stamp.at.cash), static_cast<long long>(s.stamp.at.bank), s.kind, s.stars);
    std::string text = b;
    const auto d = [](float v) { return static_cast<double>(std::isfinite(v) ? v : -1.f); };
    for (size_t i = 0; i < s.cars.size() && i < kCars; ++i) {
        const Car& c = s.cars[i];
        const Worn& w = c.worn;
        std::snprintf(b, sizeof b, ",\"c%zu\":\"%016llX %.3f %.3f %.3f %.4f %.2f %d %d %.3f %.3f %.3f %u %u %u %u %d %d ", i, static_cast<unsigned long long>(c.model), d(c.x), d(c.y), d(c.z), d(c.h), d(c.speed), c.driven ? 1 : 0,
                      c.police ? 1 : 0, d(w.engine), d(w.hull), d(w.dirt), w.open, w.lost, w.flat, w.down, w.runs, w.siren);
        text += b;
        text += c.whole ? "+" : "-";  // its list of parts could be read; an empty list is a list
        for (size_t k = 0; c.whole && k < c.parts.size() && k < kPartsMost; ++k) std::snprintf(b, sizeof b, " %08X", static_cast<unsigned>(c.parts[k])), text += b;
        text += "\"";
    }
    for (size_t i = 0; i < s.people.size() && i < kPeople; ++i) {
        const Person& p = s.people[i];
        std::snprintf(b, sizeof b, ",\"p%zu\":\"%016llX %.3f %.3f %.3f %.4f %d %08X %d %d %d\"", i, static_cast<unsigned long long>(p.model), d(p.x), d(p.y), d(p.z), d(p.h), p.does, static_cast<unsigned>(p.scene), p.car, p.seat,
                      p.police ? 1 : 0);
        text += b;
    }
    return text + "}";
}
struct Words {  // the fields of an entry, one after the other
    const std::string& text;
    size_t at = 0;
    bool good = true;
    std::string next() {
        while (at < text.size() && text[at] == ' ') ++at;
        const size_t end = std::min(text.find(' ', at), text.size());
        if (at >= end) return good = false, std::string();
        std::string word = text.substr(at, end - at);
        return at = end, word;
    }
    bool more() { while (at < text.size() && text[at] == ' ') ++at; return at < text.size(); }
    float number() { const float v = static_cast<float>(std::strtod(next().c_str(), nullptr)); return std::isfinite(v) ? v : (good = false, 0.f); }
    int whole() { return std::atoi(next().c_str()); }
    uint64_t hex() { return std::strtoull(next().c_str(), nullptr, 16); }
};
// Anything it does not know, or a vehicle or person that is not whole, is left out; whoever sat in a vehicle that is left out goes with it.
inline Scene read(const std::string& text) {
    Scene s;
    std::vector<vhsave::Part> list;
    if (!vhsave::partsOf(text, list)) return {};
    std::array<int, kCars> number;
    number.fill(-1);
    std::array<Car, kCars> cars;
    std::array<Person, kPeople> people;
    std::array<bool, kPeople> has{};
    int form = 0;
    for (const vhsave::Part& one : list) {
        const std::string& v = one.value;
        const std::string bare = v.size() >= 2 && v.front() == '"' ? v.substr(1, v.size() - 2) : v;
        if (one.key == "form") form = std::atoi(bare.c_str());
        else if (one.key == "build") s.stamp.build = static_cast<uint32_t>(std::strtoul(bare.c_str(), nullptr, 10));
        else if (one.key == "who") s.stamp.at.who = std::atoi(bare.c_str());
        else if (one.key == "minute") s.stamp.at.minute = std::strtoll(bare.c_str(), nullptr, 10);
        else if (one.key == "cash") s.stamp.at.cash = std::strtoll(bare.c_str(), nullptr, 10);
        else if (one.key == "bank") s.stamp.at.bank = std::strtoll(bare.c_str(), nullptr, 10);
        else if (one.key == "kind") s.kind = std::clamp(std::atoi(bare.c_str()), 0, static_cast<int>(CHASE));
        else if (one.key == "stars") s.stars = std::clamp(std::atoi(bare.c_str()), 0, 6);
        else if (one.key.size() == 2 && one.key[0] == 'c' && one.key[1] >= '0' && one.key[1] < static_cast<char>('0' + kCars)) {
            Words w{bare};
            Car c;
            c.model = w.hex(), c.x = w.number(), c.y = w.number(), c.z = w.number(), c.h = w.number(), c.speed = vhstart::usual(w.number(), vhstart::kFastest), c.driven = w.whole() == 1, c.police = w.whole() == 1;
            const char* const keys[] = {"engine", "hull", "dirt", "open", "lost", "flat", "down"};
            for (const char* key : keys) vhstart::readWorn(key, w.next(), c.worn);
            const int runs = w.whole(), siren = w.whole();
            c.worn.runs = std::clamp(runs, -1, 1), c.worn.siren = std::clamp(siren, -1, 1);
            c.whole = w.next() == "+";
            while (w.good && c.whole && w.more() && c.parts.size() < kPartsMost) c.parts.push_back(static_cast<uint32_t>(w.hex()));
            const size_t i = static_cast<size_t>(one.key[1] - '0');
            if (w.good && c.model && usable(c.x, c.y, c.z, c.h)) cars[i] = std::move(c), number[i] = 0;
        } else if (one.key.size() == 2 && one.key[0] == 'p' && one.key[1] >= '0' && one.key[1] < static_cast<char>('0' + kPeople)) {
            Words w{bare};
            Person p;
            p.model = w.hex(), p.x = w.number(), p.y = w.number(), p.z = w.number(), p.h = w.number(), p.does = std::clamp(w.whole(), 0, DOINGS - 1), p.scene = static_cast<uint32_t>(w.hex());
            p.car = w.whole(), p.seat = std::clamp(w.whole(), -1, 14), p.police = w.whole() == 1;
            const size_t i = static_cast<size_t>(one.key[1] - '0');
            if (w.good && p.model && p.car < static_cast<int>(kCars) && usable(p.x, p.y, p.z, p.h)) people[i] = p, has[i] = true;
        }
    }
    if (form != 1) return {};
    for (size_t i = 0; i < kCars; ++i) if (number[i] >= 0) number[i] = static_cast<int>(s.cars.size()), s.cars.push_back(std::move(cars[i]));
    for (size_t i = 0; i < kPeople; ++i) {
        if (!has[i]) continue;
        Person p = people[i];
        if (p.car >= 0 && (p.car = number[static_cast<size_t>(p.car)]) < 0) continue;
        p.car = std::max(p.car, -1);
        if (p.car < 0 && (p.does == DRIVES || p.does == RIDES)) continue;
        s.people.push_back(p);
    }
    for (size_t i = 0; i < s.cars.size(); ++i)  // no driver any more: it is parked
        if (std::none_of(s.people.begin(), s.people.end(), [&](const Person& p) { return p.car == static_cast<int>(i) && p.seat == -1; })) s.cars[i].driven = false, s.cars[i].speed = 0.f;
    return s.any = true, s;
}

// ---- whose scene it is --------------------------------------------------------------------------------------------------------------
// nullptr: this one belongs to the save that was loaded. The save was found already (MATCHED, save_core.h); this asks once more, because
// people beside you in the wrong place are worse than nobody.
inline const char* foreign(const Scene& s, const Stamp& now) {
    if (!s.any) return "no scene was kept with this save";
    if (s.stamp.build != now.build) return "it is of another version of the game";  // models and parts may mean something else there
    if (s.stamp.at.who < 0 || s.stamp.at.who != now.at.who) return "it belongs to the other character";
    if (!vhsave::nearTo(s.stamp.at, now.at)) return "the clock is another one";
    if (!s.stamp.at.sameMoney(now.at)) return "the money is another one";
    if (s.cars.empty() && s.people.empty()) return "nobody was there";
    return nullptr;
}
// Without the switch for the stars nobody hunts you: the police of a chase drive on, and whoever fought you stands there.
inline int doing(const Person& p, bool stars) { return p.does == FIGHTS && !stars ? static_cast<int>(STANDS) : p.does; }

// ---- the building --------------------------------------------------------------------------------------------------------------------
// One thing at a time: a vehicle or a person is asked for, arrives in one of the next pictures and is made ready there. First the vehicles, the
// nearest first, then who sits in them, then those on foot. All of it in the dark. When all are there, or after twenty seconds, everybody
// begins at one stroke and it gets light; a little later they are the game's again.
struct Job {
    enum State { WAITS, ASKED, ARRIVES, STANDS_THERE, ALREADY, MISSING, GIVEN };
    bool car = false;
    int number = 0;
    State state = WAITS;
    const char* why = "";
    uint64_t askedAt = 0;
    int tries = 0;
    uint32_t ticket = 0;
};
struct Side {  // what the building asks of the game
    enum Room { FREE, THERE, TAKEN };
    virtual ~Side() = default;
    virtual Room room(const Job& j) = 0;               // THERE: the game has brought the very same itself
    virtual uint32_t order(const Job& j) = 0;          // a ticket, 0: refused
    virtual int state(const Job& j) = 0;               // 1 under way, 2 there, 3 refused; 2 and 3 are said once. The side keeps what came
    virtual bool ready(const Job& j) = 0;              // one step of making it ready; true: done
    virtual void begin() = 0;                          // the stroke: everybody does what they did
    virtual void stars(int n) = 0;
    virtual void giveBack(const Job& j) = 0;           // it is the game's now
    virtual void takeAway(const Job& j) = 0;
};
struct Build {
    static constexpr uint64_t kMost = 20000, kSettles = 900, kStarsAfter = 2000, kHeld = 6000, kHeldChase = 25000, kEach = 120, kQuickNo = 1500, kLate = 15000;
    static constexpr int kAtOnce = 2;
    enum Phase { OFF, BUILDS, SETTLES, LIVES, LEAVES };
    enum Do { NOTHING, SHOW, OVER };  // SHOW: the stroke was done, let it get light
    Phase phase = OFF;
    std::vector<Job> jobs;
    int starsWanted = 0;
    uint64_t took = 0;  // ms until the stroke

    void begin(const Scene& s, bool stars, uint64_t now) {
        *this = Build{};
        for (size_t i = 0; i < s.cars.size() && i < kCars; ++i) add(true, i);
        for (const bool seated : {true, false})
            for (size_t i = 0; i < s.people.size() && i < kPeople; ++i)
                if ((s.people[i].car >= 0) == seated) add(false, i);
        for (const Person& p : s.people) sits.push_back({p.car, p.seat == -1});
        starsWanted = stars && s.kind == CHASE ? s.stars : 0;
        phase = BUILDS, since = now;
    }
    bool runs() const { return phase != OFF; }
    bool dark() const { return phase == BUILDS || phase == SETTLES; }
    int count(Job::State s) const { return static_cast<int>(std::count_if(jobs.begin(), jobs.end(), [&](const Job& j) { return j.state == s; })); }

    Do step(uint64_t now, Side& side) {
        if (phase == OFF) return NOTHING;
        if (phase == BUILDS) {
            const bool late = now - since >= kMost;
            if (!late && build(now, side)) return NOTHING;
            for (Job& j : jobs) {
                if (settled(j)) continue;
                if (j.state == Job::ARRIVES) side.takeAway(j);
                if (j.state == Job::ASKED) late_.push_back(j), late_.back().askedAt = now;
                missing(j, "it took too long");
            }
            driverless(side);
            phase = SETTLES, at = now;
            return NOTHING;
        }
        orphans(now, side);
        if (phase == SETTLES) {
            if (now - at < kSettles) return NOTHING;
            phase = LIVES, at = now, took = now - since;
            side.begin();
            return SHOW;
        }
        if (phase == LIVES) {
            if (starsWanted && !starsGiven && now - at >= kStarsAfter) starsGiven = true, side.stars(starsWanted);
            if (now - at < (starsWanted ? kHeldChase : kHeld)) return NOTHING;
            phase = LEAVES, next = now;
        }
        if (now < next) return NOTHING;
        next = now + kEach;
        for (Job& j : jobs) if (j.state == Job::STANDS_THERE) return side.giveBack(j), j.state = Job::GIVEN, NOTHING;
        if (!late_.empty()) return NOTHING;
        return phase = OFF, OVER;
    }
    // A load, a death, a mission: SEEN is what the player has seen already; that is given back, the rest is taken away.
    void stop(Side& side) {
        const bool seen = phase == LIVES || phase == LEAVES;
        for (Job& j : jobs) {
            if (j.state == Job::STANDS_THERE || j.state == Job::ARRIVES) seen ? side.giveBack(j) : side.takeAway(j);
            if (j.state == Job::ASKED) late_.push_back(j), late_.back().askedAt = 0;
            j.state = Job::MISSING;
        }
        phase = OFF;
    }
    bool waitsForLate() const { return !late_.empty(); }
    void orphans(uint64_t now, Side& side) {  // what comes after all is taken away at once; also when nothing runs any more
        for (size_t i = 0; i < late_.size();) {
            Job& j = late_[i];
            if (!j.askedAt) j.askedAt = now;
            const int is = j.ticket ? side.state(j) : 2;
            if (is == 2) side.takeAway(j);
            if (is != 1 || now - j.askedAt > kLate) late_.erase(late_.begin() + static_cast<std::ptrdiff_t>(i));
            else ++i;
        }
    }

private:
    uint64_t since = 0, at = 0, next = 0;
    bool starsGiven = false;
    struct Sits { int car; bool wheel; };
    std::vector<Sits> sits;  // for each person: the number of the vehicle, -1 on foot
    std::vector<Job> late_;
    void add(bool car, size_t i) { Job j; j.car = car, j.number = static_cast<int>(i), jobs.push_back(j); }
    static bool settled(const Job& j) { return j.state == Job::STANDS_THERE || j.state == Job::ALREADY || j.state == Job::MISSING; }
    static void missing(Job& j, const char* why) { j.state = Job::MISSING, j.why = why; }
    const Job* carJob(const Job& j) const {
        const int car = j.car ? -1 : sits[static_cast<size_t>(j.number)].car;
        for (const Job& other : jobs) if (car >= 0 && other.car && other.number == car) return &other;
        return nullptr;
    }
    void driverless(Side& side) {  // its driver did not come: it would stand in the lane
        for (Job& driver : jobs) {
            if (driver.car || driver.state != Job::MISSING || !sits[static_cast<size_t>(driver.number)].wheel) continue;
            const int car = sits[static_cast<size_t>(driver.number)].car;
            if (car < 0) continue;
            for (Job& j : jobs)
                if (j.state == Job::STANDS_THERE && (j.car ? j.number : sits[static_cast<size_t>(j.number)].car) == car) side.takeAway(j), missing(j, "its driver did not come");
        }
    }
    // One thing. False: there is nothing left to do.
    bool build(uint64_t now, Side& side) {
        for (Job& j : jobs) if (j.state == Job::ARRIVES) return (side.ready(j) ? void(j.state = Job::STANDS_THERE) : void()), true;
        int under = 0;
        for (Job& j : jobs) {
            if (j.state != Job::ASKED) continue;
            const int is = side.state(j);
            if (is == 2) return j.state = Job::ARRIVES, true;
            if (is != 3) { ++under; continue; }
            j.ticket = 0;  // sometimes the game says no at once and yes to the next one (messwerte.md)
            if (j.tries < 2 && now - j.askedAt < kQuickNo) return j.state = Job::WAITS, true;
            missing(j, "the game made none");
        }
        bool left = under > 0;
        for (Job& j : jobs) {
            if (j.state != Job::WAITS) continue;
            left = true;
            if (under >= kAtOnce) return true;
            if (const Job* const car = carJob(j)) {
                if (!settled(*car)) return true;
                if (car->state != Job::STANDS_THERE) { missing(j, "without the vehicle"); continue; }  // one the game brought has its own driver
            }
            const Side::Room room = side.room(j);
            if (room == Side::THERE) return j.state = Job::ALREADY, true;
            if (room == Side::TAKEN) return missing(j, "somebody else is there"), true;
            ++j.tries, j.askedAt = now;
            if (!(j.ticket = side.order(j))) return missing(j, "the game refused it"), true;
            return j.state = Job::ASKED, true;
        }
        return left;
    }
};
}  // namespace vhwhole
