// The whole scene of a save (menu/scene_core.h) without the game: who is noted, the text, whose scene it is, and the building against a made-up
// game that takes its time, says no, loses somebody or has the place taken. What it cannot see: how it looks, and whether the game lets the
// people stand. That is for the measuring round.
#include "../menu/scene_core.h"

#include <map>
#include <set>

#include "support/check.h"

using namespace vhwhole;
using vtest::check;

namespace {
SeenCar car(uint64_t model, float away, bool driven = false) { SeenCar c; c.car.model = model, c.car.x = 100.f + away, c.car.y = 50.f, c.car.z = 5.f, c.car.driven = driven, c.car.speed = driven ? 12.f : 0.f, c.away = away; return c; }
SeenPerson person(uint64_t model, float away, int in = -1, int seat = -1) { SeenPerson p; p.who.model = model, p.who.x = 100.f + away, p.who.y = 60.f, p.who.z = 5.f, p.who.seat = seat, p.who.does = WALKS, p.away = away, p.inCar = in; return p; }

Scene street() {
    Scene s;
    s.any = true, s.stamp.build = 1794606036u, s.stamp.at.who = 1, s.stamp.at.minute = 5000000, s.stamp.at.cash = 123, s.stamp.at.bank = 4567;
    choose({car(0xA1, 5.f), car(0xA2, 9.f, true)}, {person(0xB1, 9.f, 1, -1), person(0xB2, 9.f, 1, 0), person(0xB3, 4.f)}, kReach, s);
    return s;
}

// A game that is not there. Tickets come after LAG steps.
struct Game : Side {
    struct Thing { bool car; int number; int left; bool out = false; };
    std::map<uint32_t, Thing> tickets;
    std::set<std::pair<bool, int>> there, given, taken;     // stand in the world; given back; taken away
    std::map<std::pair<bool, int>, int> no;                 // so often refused at once
    std::set<std::pair<bool, int>> occupied, same, never;   // never: ordered, and nothing comes
    std::map<std::pair<bool, int>, int> steps;
    int lag = 4, dressing = 3, busiest = 0, orders = 0, begun = 0, starsNow = 0, startedWith = 0;
    uint32_t last = 0;
    std::vector<std::pair<bool, int>> asked;
    int thisStep = 0, mostInOneStep = 0;
    static std::pair<bool, int> key(const Job& j) { return {j.car, j.number}; }
    void did() { mostInOneStep = std::max(mostInOneStep, ++thisStep); }
    Room room(const Job& j) override { return occupied.count(key(j)) ? TAKEN : same.count(key(j)) ? THERE : FREE; }
    uint32_t order(const Job& j) override {
        did(), ++orders, asked.push_back(key(j));
        int now = 0;
        for (const auto& [t, one] : tickets) now += !one.out;
        busiest = std::max(busiest, now + 1);
        tickets[++last] = {j.car, j.number, no[key(j)] > 0 ? 1 : lag};
        return last;
    }
    int state(const Job& j) override {
        Thing& t = tickets.at(j.ticket);
        if (never.count(key(j))) return 1;
        if (--t.left > 0) return 1;
        t.out = true;
        if (no[key(j)]-- > 0) return 3;
        there.insert(key(j));
        return 2;
    }
    bool ready(const Job& j) override { return did(), ++steps[key(j)] >= dressing; }
    void begin() override { ++begun, startedWith = static_cast<int>(there.size()); }
    void stars(int n) override { starsNow = n; }
    void giveBack(const Job& j) override { did(), given.insert(key(j)); }
    void takeAway(const Job& j) override { taken.insert(key(j)), there.erase(key(j)); }
};
struct Played { bool shown = false, over = false, darkAtShow = false; uint64_t shownAt = 0, overAt = 0; };
Played play(Build& b, Game& g, const Scene& s, bool stars = false, uint64_t stopAt = ~0ull) {
    Played p;
    b.begin(s, stars, 0);
    for (uint64_t t = 0; t < 90000 && b.runs(); t += 16) {
        g.thisStep = 0;
        if (t >= stopAt) { b.stop(g); break; }
        const Build::Do d = b.step(t, g);
        if (d == Build::SHOW) p.shown = true, p.shownAt = t, p.darkAtShow = b.dark();
        if (d == Build::OVER) p.over = true, p.overAt = t;
    }
    return p;
}
}  // namespace

int main() {
    // ---- who is noted
    {
        Scene s;
        choose({car(1, 40.f), car(2, 10.f), car(3, 3.f)}, {person(9, 31.f), person(8, 29.f), person(7, 2.f)}, kReach, s);
        check("within thirty metres, the nearest first", s.cars.size() == 2 && s.cars[0].model == 3 && s.cars[1].model == 2 && s.people.size() == 2 && s.people[0].model == 7);
        choose({car(1, 40.f)}, {person(9, 40.f)}, kReachDriving, s);
        check("on the road cars from further away, people not", s.cars.size() == 1 && s.people.empty());
        choose({car(0xFC6D3606FCE5C4B4ull, 3.f), car(0xFC6D3606FCE5C4B4ull, 4.f, true), car(4, 9.f)}, {person(7, 4.f, 1, -1), person(8, 4.f, 1, 0)}, kReach, s);
        check("the train overhead stays the game's, with everybody in it", s.cars.size() == 1 && s.cars[0].model == 4 && s.people.empty());
        std::vector<SeenCar> many;
        std::vector<SeenPerson> crowd;
        for (int i = 0; i < 20; ++i) many.push_back(car(static_cast<uint64_t>(i) + 1, static_cast<float>(i) + 1.f, true)), crowd.push_back(person(100, 1.f, i, -1)), crowd.push_back(person(200, 2.f)), crowd.push_back(person(300, 1.f, i, 0));
        choose(many, crowd, kReach, s);
        int drivers = 0, riders = 0;
        for (const Person& p : s.people) drivers += p.does == DRIVES, riders += p.does == RIDES;
        check("at most six vehicles and eight people, each vehicle with its driver", s.cars.size() == kCars && s.people.size() == kPeople && drivers == 6 && riders == 0);
        std::vector<SeenCar> parked;
        for (int i = 0; i < 8; ++i) parked.push_back(car(static_cast<uint64_t>(i) + 1, static_cast<float>(i) + 1.f));
        parked.push_back(car(99, 29.f, true)), parked.back().car.police = true;
        const auto noted = [&] { return std::any_of(s.cars.begin(), s.cars.end(), [](const Car& c) { return c.model == 99; }); };
        s.stars = 2, choose(parked, {person(7, 29.f, 8, -1)}, kReachDriving, s);
        check("a chase: the police car is noted, also when six others are nearer", s.cars.size() == kCars && s.cars[0].model == 99 && s.cars[0].driven && s.people.size() == 1);
        s.stars = 0, choose(parked, {person(7, 29.f, 8, -1)}, kReachDriving, s);
        check("without stars the nearest come first", !noted());
    }
    const auto one = [](void (*change)(SeenPerson&)) { SeenPerson p = person(5, 3.f); change(p); Scene s; choose({}, {p}, kReach, s); return s.people.size(); };
    check("somebody of the street", one([](SeenPerson&) {}) == 1);
    check("never somebody of the story", one([](SeenPerson& p) { p.story = true; }) == 0);
    check("not you, nobody a mod or this menu has, nobody dead, no animal", one([](SeenPerson& p) { p.yours = true; }) + one([](SeenPerson& p) { p.held = true; }) + one([](SeenPerson& p) { p.dead = true; }) + one([](SeenPerson& p) { p.animal = true; }) == 0);
    check("a broken place is nobody", one([](SeenPerson& p) { p.who.x = NAN; }) + one([](SeenPerson& p) { p.who.model = 0; }) == 0);
    {
        Scene s;
        SeenPerson story = person(5, 3.f, 0, -1);
        story.story = true;
        choose({car(1, 3.f, true)}, {story}, kReach, s);
        check("a car the story drives stays out altogether", s.cars.empty() && s.people.empty());
        story.who.seat = 0;
        choose({car(1, 3.f, true)}, {person(6, 3.f, 0, -1), story}, kReach, s);
        check("... also when somebody of the story only rides along", s.cars.empty() && s.people.empty());
        choose({car(1, 3.f, true)}, {}, kReach, s);
        check("driven, and nobody could be read at the wheel: left out", s.cars.empty());
        SeenCar yours = car(1, 0.f);
        yours.yours = true;
        choose({yours}, {person(5, 1.f, 0, 1)}, kReach, s);
        check("your own car is not part of it, nor who sits in it", s.cars.empty() && s.people.empty());
        choose({car(1, 3.f)}, {person(5, 3.f, -2, -1)}, kReach, s);
        check("somebody in a vehicle that is not on the list is not put on the road", s.people.empty() && s.cars.size() == 1);
    }

    // ---- the text
    {
        Scene s = street();
        s.kind = DRIVE, s.stars = 2;
        s.cars[0].whole = true, s.cars[0].parts = {1u, 0xFFFFFFFFu, 0xABCDu}, s.cars[0].h = -2.5f, s.cars[0].worn.engine = .5f, s.cars[0].worn.open = 5, s.cars[0].worn.runs = 0, s.cars[0].worn.siren = 1, s.cars[1].whole = true;
        s.people[2].does = POSES, s.people[2].scene = 0x74A70E3Au;
        const std::string text = write(s);
        const Scene q = read(text);
        check("written and read: whose it is", q.any && q.stamp.build == 1794606036u && q.stamp.at.who == 1 && q.stamp.at.minute == 5000000 && q.stamp.at.cash == 123 && q.stamp.at.bank == 4567 && q.kind == DRIVE && q.stars == 2, text);
        check("... the vehicles", q.cars.size() == 2 && q.cars[0].model == 0xA1 && q.cars[0].h == -2.5f && q.cars[0].parts == s.cars[0].parts && q.cars[0].worn.engine == .5f && q.cars[0].worn.open == 5 && q.cars[0].worn.runs == 0 && q.cars[0].worn.siren == 1 && q.cars[1].driven && q.cars[1].speed == 12.f, text);
        check("... a list of parts that is empty is not one that is unknown", q.cars[1].whole && q.cars[1].parts.empty());
        check("... the people, in the order driver, on foot, passenger", q.people.size() == 3 && q.people[0].does == DRIVES && q.people[0].car == 1 && q.people[1].does == WALKS && q.people[1].car == -1 && q.people[2].does == POSES && q.people[2].scene == 0x74A70E3Au && q.people[2].car == 1 && q.people[2].seat == 0, text);
        std::vector<vhsave::Part> parts;
        check("it is a store like any other", vhsave::partsOf(text, parts) && parts.size() == 13, std::to_string(parts.size()));
        check("no handle and no path in it", text.find('\\') == std::string::npos && text.find("handle") == std::string::npos);
        check("the same text again", write(q) == text);
        std::string cut = text;
        cut.erase(cut.find("\"c1\""), cut.find("\"p0\"") - cut.find("\"c1\""));
        const Scene c = read(cut);
        check("a vehicle is missing in it: who sat in it goes with it", c.any && c.cars.size() == 1 && c.people.size() == 1 && c.people[0].car == -1);
        for (const char* bad : {"", "{}", "x", "[]", "{\"form\":2}", "{\"build\":5}"}) check(std::string("no scene: ") + bad, !read(bad).any);
        const Scene odd = read("{\"form\":1,\"kind\":77,\"stars\":99,\"c0\":\"1 2 3\",\"c1\":\"nan nan\",\"c9\":\"1\",\"p0\":\"0000000000000005 1 2 3 0 99 0 44 0 0\",\"p1\":\"5 nan 1 1 1 0 0 -1 -1 0\",\"p2\":\"0000000000000005 1 2 3 0 6 0 -7 0 0\"}");
        check("nonsense in it: nobody", odd.any && odd.cars.empty() && odd.people.empty() && odd.kind <= CHASE && odd.stars <= 6);
        check("nothing is written as nothing", write({}) == "{}");
    }

    // ---- whose scene it is
    {
        const Scene s = street();
        Stamp now = s.stamp;
        now.at.minute += 3;
        check("the save it belongs to", !foreign(s, now));
        const auto but = [&](void (*change)(Stamp&)) { Stamp n = now; change(n); return foreign(s, n) != nullptr; };
        check("another version of the game", but([](Stamp& n) { n.build = 1; }));
        check("the other character", but([](Stamp& n) { n.at.who = 0; }) && but([](Stamp& n) { n.at.who = -1; }));
        check("another time", but([](Stamp& n) { n.at.minute += 600; }) && but([](Stamp& n) { n.at.minute -= 30; }));
        check("other money", but([](Stamp& n) { n.at.cash = 124; }) && but([](Stamp& n) { n.at.bank = -1; }));
        check("no scene, or an empty one", foreign({}, now) && foreign([&] { Scene e = s; e.cars.clear(), e.people.clear(); return e; }(), now));
    }
    {
        Person p;
        p.does = FIGHTS;
        check("without the switch for the stars nobody attacks you", doing(p, false) == STANDS && doing(p, true) == FIGHTS);
    }

    // ---- the building
    const Scene s = street();  // two vehicles, one driven by one of three people, one rides along
    {
        Build b;
        Game g;
        const Played p = play(b, g, s);
        check("everybody comes", p.shown && p.over && g.there.size() == 5 && g.startedWith == 5 && b.count(Job::GIVEN) == 5 && g.begun == 1, std::to_string(g.there.size()));
        check("the vehicles first, then who sits in them, last who walks", g.asked.size() == 5 && g.asked[0].first && g.asked[1].first && g.asked[4] == std::make_pair(false, 1), std::to_string(g.asked.size() > 4 ? g.asked[4].second : -1));
        check("never more than one thing in a picture, two on their way at most", g.mostInOneStep == 1 && g.busiest <= Build::kAtOnce);
        check("all are given back, nobody is taken away", g.given.size() == 5 && g.taken.empty());
        check("light only after they stand", !p.darkAtShow && p.shownAt >= Build::kSettles && b.took == p.shownAt);
        check("no stars", g.starsNow == 0);
    }
    {
        Build b;
        Game g;
        g.no[{false, 1}] = 1;
        play(b, g, s);
        check("the game says no at once: asked once more", g.there.count({false, 1}) && g.orders == 6);
        Game h;
        h.no[{false, 1}] = 9;
        const Played p = play(b, h, s);
        check("... and then left out", !h.there.count({false, 1}) && h.orders == 6 && b.count(Job::MISSING) == 1 && p.over);
    }
    {
        Build b;
        Game g;
        g.occupied = {{true, 0}, {false, 1}};
        const Played p = play(b, g, s);
        check("a place that is taken stays with whoever has it", p.over && !g.there.count({true, 0}) && !g.there.count({false, 1}) && g.there.size() == 3 && g.taken.empty());
        Game h;
        h.same = {{true, 1}};
        const Played q = play(b, h, s);
        check("the game brought that very car itself: counted in, with its own driver", q.over && h.there.size() == 2 && b.count(Job::ALREADY) == 1 && b.count(Job::MISSING) == 2);
    }
    {
        Build b;
        Game g;
        g.no[{false, 0}] = 9;
        play(b, g, s);
        check("the driver does not come: no car without one stands in the lane", !g.there.count({true, 1}) && g.taken.count({true, 1}) && !g.there.count({false, 2}) && g.there.size() == 2);
    }
    {
        Build b;
        Game g;
        g.never = {{false, 1}};
        const Played p = play(b, g, s);
        check("somebody never comes: it gets light all the same", p.shown && p.shownAt >= Build::kMost && p.shownAt < Build::kMost + 2000 && g.startedWith == 4, std::to_string(p.shownAt));
        check("... and that one is waited for a while, then forgotten", p.over && !b.waitsForLate());
        Game h;
        h.lag = 1500;  // 24 s
        const Played q = play(b, h, s);
        check("a slow game: whoever comes too late is taken away again", q.over && h.startedWith == 0 && h.there.empty() && !h.taken.empty() && h.given.empty());
    }
    {
        Build b;
        Game g;
        play(b, g, s, false, 300);
        check("stopped in the dark: what was made is taken away", !b.runs() && g.given.empty() && (g.there.empty() || b.waitsForLate()));
        for (uint64_t t = 300; t < 40000 && b.waitsForLate(); t += 16) b.orphans(t, g);
        check("... also what was still on its way", !b.waitsForLate() && g.there.empty() && !g.taken.empty());
        Game h;
        play(b, h, s, false, 4000);
        check("stopped in the light: nobody vanishes before your eyes", !b.runs() && h.taken.empty() && h.given.size() == 5);
    }
    {
        Scene c = s;
        c.kind = CHASE, c.stars = 3;
        Build b;
        Game g;
        const Played p = play(b, g, c, false);
        check("a chase without the switch: no stars", g.starsNow == 0 && p.over);
        Game h;
        const Played q = play(b, h, c, true);
        check("with it they come, and the police are kept longer", h.starsNow == 3 && q.over && q.overAt > p.overAt + 10000);
        c.kind = CALM;
        Game i;
        play(b, i, c, true);
        check("a calm save has none, whatever stands in it", i.starsNow == 0);
    }
    {
        Build b;
        Game g;
        Scene none;
        const Played p = play(b, g, none);
        check("nobody at all: over at once", p.over && g.orders == 0 && p.overAt < 10000);
        check("nothing runs: nothing happens", b.step(99999, g) == Build::NOTHING);
    }
    return vtest::finish("wholescenetest");
}
