// The bodyguards: first the rules of a round over made-up people (people.rules.h), then the whole way through a made-up game: hiring,
// guns, a fight, running away, turning on you, dismissing. Also who is ignored and the held rating.
#include <windows.h>

#include <cstdarg>
#include <fstream>
#include <iterator>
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
namespace guards = vinco::people::guards;
using guards::Do;

namespace {

Ped ped(uint64_t n) { return Ped{7, n}; }
Vector3 at(float x, float y, float z = 0) { return Vector3{x, y, z, 0}; }
std::string text(double v) { return std::to_string(v); }

// ===================================================================== The rules
constexpr uint64_t kStart = 1000000;

struct Table {  // you at 0, 0; the guards at their places; foes in a row
    guards::Round round;
    guards::You you;
    guards::Rows rows;
    std::vector<guards::Seen> seen;
    std::vector<guards::Person> people;
    uint64_t now = kStart;

    explicit Table(int count) {
        for (int i = 0; i < count; ++i) round.add(ped(100 + static_cast<uint64_t>(i)));
        for (const guards::Guard& g : round.all()) {
            guards::Seen s;
            s.at = s.place = guards::placeOf(g.slot);
            seen.push_back(s);
        }
    }
    void foe(uint64_t n, float metres, bool sign = true) {
        guards::Person p;
        p.who = ped(n), p.at = at(0, metres), p.sign = sign;
        people.push_back(p);
    }
    guards::Person& person(uint64_t n) {
        for (guards::Person& p : people)
            if (p.who == ped(n)) return p;
        static guards::Person none;
        return none = {};
    }
    std::vector<guards::Order> step(uint64_t later = 500) { return now += later, round.step(you, seen, people, rows, now); }
    std::vector<guards::Order> steps(int count, uint64_t later = 500) {
        std::vector<guards::Order> all;
        for (int i = 0; i < count; ++i)
            for (const guards::Order& o : step(later)) all.push_back(o);
        return all;
    }
};
int count(const std::vector<guards::Order>& orders, Do what) {
    return static_cast<int>(std::count_if(orders.begin(), orders.end(), [&](const guards::Order& o) { return o.what == what; }));
}
int on(const guards::Round& r, uint64_t foe) {
    return static_cast<int>(std::count_if(r.all().begin(), r.all().end(), [&](const guards::Guard& g) { return g.foe == ped(foe); }));
}

// ---- Names, settings, numbers, places, who can be hired
void numbers() {
    check("names: 32 bits, the project's one function", people::nameHash("COP") == 0xA49E591Cu && people::nameHash("cop") == people::nameHash("Cop") && people::nameHash("") == 0);
    check("models: small letters and capitals are one, short and long",
          people::modelKey("s_m_m_aa_bouncerhigh_00") == people::modelKey("S_M_M_AA_BouncerHigh_00") && people::modelKey("Ab") == people::modelKey("aB") &&
              people::modelKey("ab") != people::modelKey("abc"));
    std::set<uint64_t> keys;
    for (const guards::Model& m : guards::kModels) keys.insert(m.key);
    check("models: four, with the keys of the game (as in VINCO_ModelNames.tsv)",
          std::size(guards::kModels) == 4 && keys == std::set<uint64_t>{0x338C29CB996D7D58u, 0x416BE529F9324D33u, 0x1DB6838691F188B1u, 0xF63449A8E51DB6A3u});

    using people::Set;
    std::set<std::pair<int, int>> seen;
    bool sane = true, once = true;
    for (const auto& list : {std::vector<people::Setting>(std::begin(people::kBodyguard), std::end(people::kBodyguard)),
                             std::vector<people::Setting>(std::begin(people::kBodyguardLonger), std::end(people::kBodyguardLonger))})
        for (const people::Setting& s : list) {
            once = once && seen.insert({static_cast<int>(s.what), s.id}).second;
            sane = sane && s.id >= 0 && s.id < 200 && (s.what != Set::flag || s.value == 0.f || s.value == 1.f) && s.value >= 0.f;
        }
    check("settings: none twice, in neither list nor in both", once);
    check("settings: switches are 0 or 1, no number that cannot be", sane);
    const auto all = [](std::initializer_list<int> ids, float value) {
        for (const int id : ids)
            if (!people::listed({Set::flag, id, value})) return false;
        return true;
    };
    check("settings: never runs, for no reason the game has", all({43, 7, 23}, 1) && all({8, 15, 64, 65, 122, 123, 124, 144, 145, 161}, 0) && people::listed(people::setTo(8, 0)));
    check("settings: does not chase", all({16, 17, 19}, 0) && all({54}, 1) && people::listed({Set::movement, 0, 1}));
    check("settings: does not hit friends, nor who lies down", all({113, 50}, 1) && all({22}, 0));
    check("settings: shoots from your car and boat", all({61, 127}, 1));
    check("settings: shoots as far as anybody counts", people::listed(people::setTo(30, people::kRifleReach)) && guards::kForgottenBeyond <= people::kRifleReach);
    check("settings: 90 and 75 stay the model's: whoever you order it to attack runs, and it may get out to fight", !seen.count({static_cast<int>(Set::flag), 90}) && !seen.count({static_cast<int>(Set::flag), 75}));

    // The numbers of a round fit together.
    check("numbers: a new opponent is in reach of a pistol, a forgotten one was still in reach of a rifle",
          guards::kNewWithin <= people::kPistolReach && guards::kForgottenBeyond > guards::kNewWithin && guards::kForgottenBeyond <= people::kRifleReach);
    check("numbers: nobody comes from the edge of the one to the edge of the other before they are quiet for too long",
          people::timeFor(guards::kForgottenBeyond - guards::kNewWithin, people::kSprint) >= guards::kQuietFor);
    check("numbers: called back while it still reaches those around you, and set down later than that",
          guards::kBackBeyond < guards::kNewWithin && guards::kBackBeyond < guards::kBesideInFight && guards::kBesideInFight <= guards::kForgottenBeyond && guards::kBackBeyond < guards::kBesideBeyond);
    bool there = true;
    for (float m = 1; m <= guards::kBesideInFight; m += 1) there = there && static_cast<float>(guards::comesBackIn(m) - people::kTaskBegins) / 1000.f * people::kRun >= m - 0.1f;
    check("numbers: a guard called back can be there in its time", there);
    check("numbers: an order begins before it is said again, and is idle later than that", guards::kSettle > people::kTaskBegins && guards::kIdleFor > guards::kSettle && guards::kShootFor > guards::kIdleFor);
    check("numbers: running again counts longer than an order needs", guards::kFleesWithin > guards::kSettle);
    check("numbers: three turns fit into their time", (guards::kTurns - 1) * guards::kSettle < guards::kTurnsWithin);
    check("numbers: your car: nobody runs as fast, and whoever is with you can get in", guards::kDriving >= people::kSprint && guards::kSeatWithin >= guards::kBackBeyond);

    check("health: four steps, the first the game's own, the last cannot be hurt", std::size(guards::kHealth) == 4 && guards::kHealth[0].points == 200 && guards::kHealth[3].invincible);
    check("health: each step lasts longer, only the last is invincible", guards::kHealth[1].points > guards::kHealth[0].points && guards::kHealth[2].points > guards::kHealth[1].points &&
                                                                             !guards::kHealth[0].invincible && !guards::kHealth[1].invincible && !guards::kHealth[2].invincible);

    float tight = 1000, ahead = -1000, wide = 0;
    for (int i = 0; i < static_cast<int>(guards::kMost); ++i) {
        const Vector3 a = guards::placeOf(i);
        ahead = std::max(ahead, a.y), wide = std::max(wide, people::metresBetween(a, Vector3{}));
        tight = std::min(tight, people::metresBetween(a, Vector3{}));
        for (int k = 0; k < i; ++k) tight = std::min(tight, people::metresBetween(a, guards::placeOf(k)));
    }
    check("places: twenty, 1.5 m apart and from you, none ahead of you", guards::kMost == 20 && std::fabs(tight - 1.5f) < 0.01f && ahead <= 0, text(tight));
    check("places: nobody is called back or set down from its own place", wide + guards::kOffPlace < guards::kBackBeyond, text(wide));

    guards::Candidate c;
    c.there = c.human = true;
    check("hiring: somebody from the street", guards::fit(c) == guards::Fit::yes);
    const auto with = [&](bool guards::Candidate::*what, bool on) { guards::Candidate o = c; o.*what = on; return guards::fit(o); };
    check("hiring: never the police", with(&guards::Candidate::police, true) == guards::Fit::police);
    check("hiring: nobody, players, the other character, the dead, animals",
          with(&guards::Candidate::there, false) == guards::Fit::never && with(&guards::Candidate::player, true) == guards::Fit::never && with(&guards::Candidate::story, true) == guards::Fit::never &&
              with(&guards::Candidate::dead, true) == guards::Fit::never && with(&guards::Candidate::human, false) == guards::Fit::never);
}

// ---- Who counts as an opponent, and who takes whom
void opponents() {
    using guards::Why;
    guards::Opponents o;
    const Vector3 you = at(0, 0), near10 = at(0, 10);
    check("opponents: nobody is nobody", !o.meet(Ped{}, near10, Why::seen, kStart) && o.empty());
    check("opponents: each once", o.meet(ped(1), near10, Why::seen, kStart) && o.meet(ped(1), at(0, 12), Why::yours, kStart + 5) && o.all().size() == 1 && o.has(ped(1)));
    check("opponents: the last place and sign, the weightier reason", o.all()[0].at.y == 12 && o.all()[0].sign == kStart + 5 && o.all()[0].why == Why::yours);
    o.meet(ped(1), near10, Why::seen, kStart + 6);
    check("opponents: a lesser reason does not take the weightier one away", o.all()[0].why == Why::yours);
    check("opponents: until when", o.all()[0].till() == kStart + 6 + guards::kQuietFor && (o.meet(ped(1), near10, Why::ordered, kStart + 6), o.all()[0].till() == UINT64_MAX));
    o.drop(ped(1)), o.drop(ped(2));
    check("opponents: taken out", o.empty() && !o.has(ped(1)));

    for (uint64_t n = 1; n <= guards::kMostOpponents; ++n) o.meet(ped(n), near10, Why::seen, kStart + n);
    check("opponents: full: nobody of the same moment pushes another out", (o.meet(ped(90), near10, Why::seen, kStart + 1), !o.has(ped(90))) && o.all().size() == guards::kMostOpponents);
    check("opponents: full: the one longest without a sign goes", o.meet(ped(91), near10, Why::seen, kStart + 100) && !o.has(ped(1)) && o.has(ped(2)) && o.all().size() == guards::kMostOpponents);
    check("opponents: full: an ordered one finds room, whenever", o.meet(ped(92), near10, Why::ordered, kStart) && !o.has(ped(2)) && o.has(ped(92)));
    for (uint64_t n = 200; n < 200 + guards::kMostOpponents; ++n) o.meet(ped(n), near10, Why::ordered, kStart + n);
    check("opponents: full of ordered ones: no seen one, another order for the oldest", !o.meet(ped(93), near10, Why::seen, kStart + 9999) && !o.has(ped(92)) && o.has(ped(200)) &&
                                                                                          o.meet(ped(94), near10, Why::ordered, kStart + 9999) && !o.has(ped(200)));
    o.letGo(at(5000, 0), false, kStart + 999999);
    check("opponents: an ordered one is never let go of", o.all().size() == guards::kMostOpponents);
    o.clear();
    // Among ordered ones the order counts, not the last sign: the oldest one goes although it still fights.
    for (uint64_t n = 1; n <= guards::kMostOpponents; ++n) o.meet(ped(n), near10, Why::ordered, kStart + n);
    o.meet(ped(1), near10, Why::seen, kStart + 5000);
    check("opponents: full of ordered ones: the oldest order goes, whatever its last sign", o.meet(ped(95), near10, Why::ordered, kStart + 6000) && !o.has(ped(1)) && o.has(ped(2)) &&
                                                                                                o.has(ped(95)) && o.all().size() == guards::kMostOpponents);
    o.meet(ped(2), near10, Why::ordered, kStart + 6000);
    check("opponents: full of ordered ones: whom you order again is not the oldest any more", o.meet(ped(96), near10, Why::ordered, kStart + 6000) && o.has(ped(2)) && !o.has(ped(3)));
    o.clear();
    o.meet(ped(1), at(0, guards::kForgottenBeyond), Why::seen, kStart), o.meet(ped(2), at(0, guards::kForgottenBeyond + 1), Why::yours, kStart);
    o.letGo(you, true, kStart);
    check("opponents: far ones are let go of", o.has(ped(1)) && !o.has(ped(2)));
    o.letGo(you, true, kStart + guards::kQuietFor);
    check("opponents: a quiet one counts to the last moment", o.has(ped(1)));
    o.letGo(you, true, kStart + guards::kQuietFor + 1);
    check("opponents: and then no more", o.empty());

    guards::Fight f;
    guards::Report r;
    check("fight: nobody, no fight", !f.look(o.all(), 9, kStart, r));
    o.meet(ped(1), near10, Why::seen, kStart), o.meet(ped(2), near10, Why::yours, kStart);
    f.look(o.all(), 9, kStart, r);
    f.ran(ped(100)), f.ran(ped(101)), f.ran(ped(100));
    o.drop(ped(1)), f.look(o.all(), 3, kStart + 500, r);
    o.meet(ped(1), near10, Why::seen, kStart), o.meet(ped(3), near10, Why::ordered, kStart);
    check("fight: goes on while there is one", !f.look(o.all(), 3, kStart + 1000, r));
    o.clear();
    check("fight: over with the last one: how long, how many and why, who comes back is not counted twice",
          f.look(o.all(), 3, kStart + 4000, r) && r.lasted == 4000 && r.guards == 9 && r.foes == 3 && r.shotAt == 1 && r.ordered == 1);
    check("fight: who ran away and how often", r.fled.size() == 2 && r.fled[0] == std::make_pair(ped(100), 2) && r.fled[1] == std::make_pair(ped(101), 1));
    check("fight: told once", !f.look(o.all(), 3, kStart + 4500, r));
}
void choice() {
    {
        Table t(9);
        for (uint64_t n = 1; n <= 5; ++n) t.foe(n, 20 + static_cast<float>(n));
        t.step();
        int most = 0, least = 99;
        for (uint64_t n = 1; n <= 5; ++n) most = std::max(most, on(t.round, n)), least = std::min(least, on(t.round, n));
        check("choice: nine guards, five foes: each foe has one, none more than two", most == 2 && least == 1);
        std::vector<Ped> had;
        for (const guards::Guard& g : t.round.all()) had.push_back(g.foe);
        for (guards::Seen& s : t.seen) s.inCombat = true;
        const auto more = t.steps(10);
        bool same = true;
        for (std::size_t i = 0; i < had.size(); ++i) same = same && t.round.all()[i].foe == had[i];
        check("choice: stays while the foe lives, and nobody is told anew", same && more.empty());
        t.person(1).alive = false;
        const int freed = on(t.round, 1);
        const auto again = t.step();
        check("choice: a foe that is down is replaced", on(t.round, 1) == 0 && count(again, Do::fight) == freed && freed > 0);
        bool none = false;
        for (const guards::Guard& g : t.round.all()) none = none || !g.foe.valid();
        check("choice: nobody is left without a foe", !none);
    }
    {
        Table t(3);
        t.foe(1, 10), t.foe(2, 40);
        t.step();
        check("choice: the nearest first, the least taken before", on(t.round, 1) == 2 && on(t.round, 2) == 1);
        check("ordered: taken", t.round.order(ped(3), at(0, 50), t.now));
        t.step();
        check("ordered: has somebody of its own first", t.round.all()[0].foe == ped(3) && on(t.round, 3) == 1);
        check("ordered: the others are shared out", on(t.round, 1) == 1 && on(t.round, 2) == 1);
        check("ordered: not nobody, nor one of yours", !t.round.order(Ped{}, at(0, 0), t.now) && !t.round.order(ped(100), at(0, 0), t.now));
    }
    {
        Table t(2);
        t.rows.defend = false;
        t.round.order(ped(9), at(0, 30), t.now);
        t.step();
        check("ordered: with 'Defend me' off, and seen by nobody", on(t.round, 9) == 2);
        t.foe(9, 400, false);
        t.steps(100, 1000);
        check("ordered: stays until down, however far and quiet", on(t.round, 9) == 2);
        t.person(9).alive = false;
        const auto end = t.step();
        check("ordered: and then it is over", t.round.foes().empty() && count(end, Do::peace) == 2);
    }
    // Your last order counts most, also among people you ordered: with fewer guards than orders, it gets one and the oldest waits.
    for (const int few : {1, 2, 3}) {
        Table o(few);
        for (uint64_t n = 1; n <= static_cast<uint64_t>(few); ++n) o.foe(n, 9 + static_cast<float>(n)), o.round.order(ped(n), o.person(n).at, o.now), o.step();
        o.foe(60, 30, false), o.round.order(ped(60), at(0, 30), o.now);
        const auto told = o.step();
        const bool went = std::any_of(told.begin(), told.end(), [](const guards::Order& x) { return x.foe == ped(60); });
        const std::string with = std::to_string(few) + " guard(s), as many ordered before";
        check("ordered: a new order goes before older, nearer ones: " + with, went && on(o.round, 60) == 1 && on(o.round, 1) == 0, std::to_string(on(o.round, 60)));
        o.steps(40);
        check("ordered: and it stays so, although the older ones still fight: " + with, on(o.round, 60) == 1 && on(o.round, 1) == 0);
        o.round.order(ped(1), o.person(1).at, o.now), o.step();
        check("ordered: the same person once more is the last order again: " + with, on(o.round, 1) == 1 && on(o.round, 60) == (few > 1 ? 1 : 0));
        o.person(1).alive = false, o.step();
        check("ordered: down: the order before it is next: " + with, on(o.round, 60) == 1);
    }
}
// What the row "Attack what I aim at" says about it, in numbers.
void sharing(const std::string& source) {
    bool all = true, first = true, most = true;
    for (int count = 1; count <= static_cast<int>(guards::kMost); ++count)
        for (uint64_t others = 0; others < guards::kMostOpponents; ++others) {
            Table t(count);
            for (uint64_t n = 1; n <= others; ++n) t.foe(n, 10);
            t.step(), t.round.order(ped(77), at(0, 50), t.now), t.step();
            const int his = on(t.round, 77);
            all = all && (others || his == count), first = first && his >= 1;
            for (uint64_t n = 1; n <= others; ++n) most = most && his >= on(t.round, n);
        }
    check("ordered: all of the guards while nobody else is against you", all);
    check("ordered: the first guard, however many others there are, and nobody gets more", first && most);
    if (source.empty()) return;
    std::ifstream file(source + "/menu/menu.cpp", std::ios::binary);
    const std::string menu{std::istreambuf_iterator<char>(file), {}};
    const std::size_t row = menu.find("buttonFor(\"Attack what I aim at\"");
    const std::string help = row == std::string::npos ? "" : menu.substr(row, 700);
    check("ordered: the row says so", help.find("your first guard, and all of them while nobody else is against you") != std::string::npos && help.find("Every guard") == std::string::npos, help);
    // guardsAttack tells what became of it; a sentence of the row's own would be said even when nothing did.
    check("ordered: the row leaves the answer to guardsAttack", help.find("[] { guardsAttack(livingTarget()); }") != std::string::npos && help.substr(0, help.find("This person gets")).find("notify(") == std::string::npos, help);
}
void counts() {
    const auto known = [](Table& t, uint64_t n) { return std::any_of(t.round.foes().begin(), t.round.foes().end(), [&](const guards::Opponent& o) { return o.who == ped(n); }); };
    {
        Table t(2);
        t.foe(1, 20), t.foe(2, 20, false), t.foe(100, 5), t.foe(3, guards::kNewWithin), t.foe(4, guards::kNewWithin + 1);
        t.step();
        check("foes: who gives a sign, near enough", known(t, 1) && known(t, 3));
        check("foes: nobody quiet, nobody new from too far away", !known(t, 2) && !known(t, 4));
        check("foes: never a guard", !known(t, 100));
        t.person(3).at = at(0, guards::kForgottenBeyond);
        t.step();
        check("foes: a known one counts up to where one is forgotten", known(t, 3));
        t.person(3).at = at(0, guards::kForgottenBeyond + 1);
        t.step();
        check("foes: and not beyond, whatever they do", !known(t, 3));
        t.person(2).yours = true, t.person(4).sign = false, t.person(4).yours = true, t.person(3).sign = false, t.person(3).yours = true;
        t.step();
        check("foes: whom you shoot at, as far as anybody counts", known(t, 2) && known(t, 4) && !known(t, 3));
        check("foes: hired they are none any more", t.round.add(ped(1)) && !known(t, 1));
    }
    {
        Table t(1);
        t.foe(1, 20), t.step();
        t.person(1).sign = false;
        t.step(guards::kQuietFor);
        check("foes: remembered for a while without a sign", known(t, 1));
        t.step(1);
        check("foes: then forgotten", !known(t, 1));
        t.person(1).sign = true, t.step(), t.people.clear(), t.step(guards::kQuietFor + 1);
        check("foes: whom nobody sees any more, too", !known(t, 1));
    }
    {
        Table t(1);
        t.foe(1, 20), t.step();
        t.rows.defend = false, t.foe(2, 10), t.person(2).yours = true;
        const auto end = t.step();
        check("foes: 'Defend me' off: only ordered ones", t.round.foes().empty() && count(end, Do::peace) == 1);
        check("foes: ordered with 'Defend me' off", t.round.order(ped(1), at(0, 20), t.now) && (t.step(), known(t, 1)) && !known(t, 2));
    }
    {
        Table t(2);
        for (uint64_t n = 1; n <= 30; ++n) t.foe(n, 20);
        t.step();
        std::vector<Ped> had;
        for (const guards::Opponent& o : t.round.foes()) had.push_back(o.who);
        check("foes: no more than there is room for", had.size() == guards::kMostOpponents);
        std::reverse(t.people.begin(), t.people.end());
        t.steps(5);
        bool same = had.size() == t.round.foes().size();
        for (std::size_t i = 0; same && i < had.size(); ++i) same = t.round.foes()[i].who == had[i];
        check("foes: and the same ones stay while all of them fight, in whatever order they are seen", same);
        t.round.order(ped(77), at(0, 30), t.now);
        t.step();
        check("foes: an ordered one always finds room", known(t, 77) && t.round.foes().size() == guards::kMostOpponents);
        t.round.remove(ped(100)), t.round.remove(ped(101));
        guards::Report r;
        check("foes: without guards there are none, and the fight is over", t.round.foes().empty() && t.round.over(r) && r.guards == 2 && !t.round.over(r));
    }
}

// ---- One guard in a fight
void fights() {
    {
        Table t(1);
        t.foe(1, 20);
        const auto first = t.step(1);
        check("fight: out of the group first", first.size() == 1 && first[0].what == Do::enterFight && first[0].foe == ped(1));
        check("fight: nothing new until it counts as idle", t.step(guards::kIdleFor - 1).empty());
        const auto idle = t.step(1);
        check("fight: neither shooting nor in combat for so long: told again", idle.size() == 1 && idle[0].what == Do::fight);
        t.seen[0].shooting = true;
        const auto shooting = t.steps(20);
        t.seen[0].shooting = false, t.seen[0].inCombat = true;
        check("fight: not while it shoots or is in combat", shooting.empty() && t.steps(20).empty());
    }
    {
        Table t(1);
        t.foe(1, 20), t.step();
        guards::Seen& s = t.seen[0];
        s.inCombat = true, s.at = at(guards::kBackBeyond, 0);
        check("fight: as far off as it may be", t.step().empty());
        s.at = at(guards::kBackBeyond + 1, 0);
        const auto called = t.step();
        check("fight: farther: back to its place", called.size() == 1 && called[0].what == Do::back);
        const uint64_t way = guards::comesBackIn(people::metresBetween(s.at, s.place));
        check("fight: it is given the time it needs to run there", t.step(way - 1).empty());
        const auto on1 = t.step(1);
        check("fight: then it goes on, there or not", on1.size() == 1 && on1[0].what == Do::fight);
        check("fight: and for as long it is not called back", t.step(guards::kFightsOn - 1).empty());
        check("fight: then again", count(t.step(1), Do::back) == 1);
        s.at = at(s.place.x + guards::kOffPlace, s.place.y);
        check("fight: at its place it goes on at once", count(t.step(), Do::fight) == 1);
        s.at = at(guards::kBesideInFight + 1, 0);
        check("fight: very far away it is set beside you", count(t.step(), Do::beside) == 1);
        t.step(guards::kSettle), t.you.inAir = true;
        t.step(60000);
        check("fight: not while you are in the air", count(t.steps(5, 60000), Do::beside) == 0);
        Table u(1);
        u.foe(1, 20), u.step(), u.rows.follow = false, u.seen[0].inCombat = true, u.seen[0].at = at(200, 0);
        check("fight: 'Follow me' off: nobody is called back", u.steps(20).empty());
    }
    {
        Table t(2);
        t.foe(1, 20), t.step();
        for (guards::Seen& s : t.seen) s.inCombat = true;
        t.step();
        t.seen[0].fleeing = true;
        const auto once = t.step();
        check("flees: told to fight again, the other guard is left alone", once.size() == 1 && once[0].guard == 0 && once[0].what == Do::fight);
        check("flees: that order has its time", t.step(guards::kSettle - 1).empty());
        const auto twice = t.step(1);
        check("flees: goes on running: stands and shoots", twice.size() == 1 && twice[0].what == Do::shoot);
        t.seen[0].fleeing = false;
        check("flees: that task has an end", t.step(guards::kShootFor - 1).empty());
        const auto more = t.step(1);
        check("flees: and is given again", more.size() == 1 && more[0].what == Do::shoot);
        t.round.noShooting();
        check("flees: without such a task the fight goes on", count(t.steps(20), Do::shoot) == 0 && (t.seen[0].fleeing = true, count(t.steps(8), Do::fight) > 0));
        t.seen[0].fleeing = false, t.seen[1].fleeing = true, t.step(), t.seen[1].fleeing = false, t.step();
        t.person(1).alive = false;
        const auto end = t.step();
        guards::Report r;
        check("fight over: everybody is told", count(end, Do::peace) == 2);
        check("fight over: one report, with how often each one fled", t.round.over(r) && r.foes == 1 && r.fled.size() == 2 && r.fled[0].first == ped(100) && r.fled[0].second == 2 && r.fled[1].second == 1 &&
                                                                          r.lasted > 0 && !t.round.over(r));
    }
    {
        Table t(1);
        t.foe(1, 20), t.step(), t.seen[0].inCombat = t.seen[0].fleeing = true;
        const int told = static_cast<int>(t.steps(40).size());
        t.seen[0].fleeing = false, t.step(), t.seen[0].fleeing = true, t.step();
        t.rows.stand = false, t.seen[0].fleeing = false, t.step(), t.seen[0].fleeing = true, t.steps(10);
        t.person(1).alive = false, t.step();
        guards::Report r;
        check("flees: told again and again, but a run counts once, however long, and with 'Stand your ground' off too", told >= 9 && t.round.over(r) && r.fled.size() == 1 && r.fled[0].second == 3,
              std::to_string(told) + " orders, " + (r.fled.empty() ? "no run" : std::to_string(r.fled[0].second)));
    }
    {
        Table t(1);
        t.foe(1, 20), t.step(), t.seen[0].inCombat = true;
        int stood = 0;
        for (int i = 0; i < 4; ++i) {
            t.seen[0].fleeing = true, stood += count(t.step(), Do::shoot);
            t.seen[0].fleeing = false, t.step(guards::kFleesWithin);
        }
        check("flees: now and then is still a fight", stood == 0);
        t.seen[0].fleeing = true, t.step(), t.seen[0].fleeing = false, t.step(), t.seen[0].fleeing = true;
        check("flees: twice in a short time is not", count(t.step(), Do::shoot) == 1);
        Table u(1);
        u.foe(1, 20), u.step(), u.rows.stand = false, u.seen[0].inCombat = u.seen[0].fleeing = true;
        check("flees: 'Stand your ground' off: left alone", u.steps(20).empty());
    }
    {  // running away while too far from you
        Table t(1);
        t.foe(1, 20), t.step();
        guards::Seen& s = t.seen[0];
        s.inCombat = true, s.at = at(guards::kBackBeyond + 2, 0), s.fleeing = true;
        const auto once = t.step();
        check("flees far off: the order again, at once", once.size() == 1 && once[0].what == Do::fight);
        const auto twice = t.step(guards::kSettle);
        check("flees far off: goes on running: stands and shoots", twice.size() == 1 && twice[0].what == Do::shoot);
        s.fleeing = false;
        check("flees far off: is not called back out of that task", t.step(guards::kShootFor - 1).empty());
        check("flees far off: afterwards it is", count(t.step(1), Do::back) == 1);
        s.fleeing = true;
        check("flees on its way back: stands and shoots", count(t.step(), Do::shoot) == 1);
        t.person(1).alive = false, t.step();
        guards::Report r;
        check("flees far off: each time is counted, not each word about it", t.round.over(r) && r.fled.size() == 1 && r.fled[0].second == 2);
        Table u(1);
        u.round.noShooting(), u.foe(1, 20), u.step();
        u.seen[0].at = at(guards::kBackBeyond + 2, 0), u.seen[0].fleeing = true;
        const auto runs = u.steps(60);
        check("flees far off without such a task: fights and comes back by turns", count(runs, Do::back) >= 2 && count(runs, Do::fight) >= 4 && count(runs, Do::shoot) == 0,
              std::to_string(count(runs, Do::back)) + " " + std::to_string(count(runs, Do::fight)));
        u.seen[0].at = at(guards::kBesideInFight + 1, 0);
        check("flees very far off: set beside you", count(u.steps(2), Do::beside) == 1);
        Table v(1);
        v.foe(1, 20), v.step(), v.rows.stand = false, v.seen[0].fleeing = true, v.step(), v.person(1).alive = false, v.step();
        check("flees: 'Stand your ground' off: counted all the same", v.round.over(r) && r.fled.size() == 1);
    }
    {  // the last guard goes
        Table t(2);
        guards::Report r;
        t.foe(1, 20), t.step();
        t.seen[0].fleeing = true, t.step(), t.step(guards::kSettle);
        t.round.remove(ped(100));
        check("the first of two falls: the fight goes on", !t.round.over(r));
        t.round.remove(ped(101));
        check("the last one falls: the report comes all the same", t.round.over(r) && r.guards == 2 && r.foes == 1 && r.lasted == 500 + guards::kSettle && r.fled.size() == 1 && r.fled[0].second == 1);
        check("the last one falls: one report", !t.round.over(r));
        Table u(1);
        u.step(), u.round.remove(ped(100));
        check("the last one goes in peace: no report", !u.round.over(r));
    }
}

// ---- One fight after the other
void nextFight() {
    const auto ranTwice = [](Table& t) {  // in the first fight, so that it stands and shoots
        t.foe(1, 20), t.step(), t.seen[0].fleeing = true, t.step();
        check("next fight: the guard stands and shoots in the first one", count(t.step(guards::kSettle), Do::shoot) == 1);
        t.seen[0].fleeing = false;
    };
    const auto driving = [](Table& t, float speed) { t.you.inCar = t.seen[0].inVehicle = t.seen[0].inYourCar = true, t.you.speed = speed; };
    guards::Report r;
    {
        Table t(1);
        ranTwice(t), driving(t, guards::kDriving + 1), t.step();
        t.person(1).alive = false;
        check("next fight: the first one ends while you drive: nobody is told", t.step().empty() && t.round.over(r) && r.fled.size() == 1);
        t.foe(2, 20);
        check("next fight: begins while you drive: nobody is told", t.step(1000).empty());
        t.seen[0].fleeing = true, t.step(), t.seen[0].fleeing = false;
        driving(t, 0);
        const auto first = t.step(1000);
        check("next fight: begins like every fight", first.size() == 1 && first[0].what == Do::enterFight && first[0].foe == ped(2));
        t.seen[0].inCombat = true;
        check("next fight: whoever has not fled in it does not stand and shoot", t.steps(40).empty());
        t.seen[0].inCombat = false, t.seen[0].fleeing = true;
        check("next fight: fled once in it: the combat task", count(t.step(), Do::fight) == 1);
        t.seen[0].fleeing = false, t.person(2).alive = false;
        check("next fight: over: peace, once", count(t.step(), Do::peace) == 1 && count(t.steps(20), Do::peace) == 0);
    }
    {
        Table t(1);
        ranTwice(t), driving(t, guards::kDriving + 1), t.step();
        t.person(1).alive = false, t.steps(10), driving(t, 0);
        check("a fight ends while you drive and no other comes: peace as soon as you are slow, once", count(t.step(), Do::peace) == 1 && count(t.steps(20), Do::peace) == 0);
    }
    {  // ended while the word was another: it is put into your car
        Table t(1);
        ranTwice(t), t.you.inCar = true, t.you.freeSeats = {0}, t.person(1).alive = false;
        check("next fight: the first one ends while it gets in", count(t.step(), Do::seat) == 1);
        t.seen[0].inVehicle = t.seen[0].inYourCar = true, t.you.freeSeats.clear(), t.foe(2, 20);
        const auto first = t.step();
        check("next fight: begins like every fight there, too", first.size() == 1 && first[0].what == Do::enterFight);
    }
}

// ---- A guard who turns on you
void turning() {
    Table t(1);
    t.seen[0].fightsYou = true;
    const auto first = t.step();
    check("turns on you: peace again", first.size() == 1 && first[0].what == Do::calm);
    check("turns on you: the word needs a moment", t.step(guards::kSettle - 1).empty());
    check("turns on you: the second time", count(t.step(1), Do::calm) == 1);
    check("turns on you: the third time in a short while: sent away", count(t.step(guards::kSettle), Do::sendAway) == 1);
    Table u(1);
    u.seen[0].fightsYou = true;
    const auto slow = u.steps(10, guards::kTurnsWithin / 2 + 1);
    check("turns on you: now and then: stays", count(slow, Do::calm) == 10 && count(slow, Do::sendAway) == 0);
    Table v(1);
    v.seen[0].fightsYou = true, v.step(), v.step(guards::kTurnsWithin - guards::kSettle);
    check("turns on you: three times to the last moment count", count(v.step(guards::kSettle), Do::sendAway) == 1);
}

// ---- Following, cars, being set beside you
void peace() {
    {
        Table t(3);
        const auto first = t.step();
        check("peace: one task each", first.size() == 3 && count(first, Do::follow) == 3);
        check("peace: and no second one", t.steps(20).empty());
        guards::Seen& s = t.seen[0];
        s.at = at(s.place.x - guards::kOffPlace - 1, s.place.y);
        check("peace: not while it walks", t.steps(5).empty());
        s.still = true;
        const auto again = t.step();
        check("peace: stands still too far from its place: told again", again.size() == 1 && again[0].guard == 0 && again[0].what == Do::follow);
        check("peace: with time to begin", t.step(guards::kSettle - 1).empty() && count(t.step(1), Do::follow) == 1);
        s.at = at(s.place.x - guards::kOffPlace, s.place.y);
        check("peace: near enough is near enough", t.steps(20).empty());
        s.at = at(guards::kBesideBeyond + 1, 0), t.you.inAir = true;
        check("peace: nobody is set beside you in the air", t.steps(5).empty());
        t.you.inAir = false;
        check("peace: far away: set beside you", count(t.step(), Do::beside) == 1);
        s.at = s.place;
        check("peace: then it follows again", count(t.step(), Do::follow) == 1);
        t.rows.follow = false;
        check("peace: 'Follow me' off ends the task, once", count(t.step(), Do::halt) == 3 && t.steps(5).empty());
    }
    {
        Table t(4);
        t.step();
        t.you.inCar = true, t.you.freeSeats = {0, 1, 2};
        t.seen[1].at = at(guards::kSeatWithin + 1, 0);
        const auto in = t.step();
        std::set<int> seats;
        for (const guards::Order& o : in) if (o.what == Do::seat) seats.insert(o.seat), check("car: nobody from too far away", o.guard != 1);
        check("car: one seat each", seats.size() == 3 && count(in, Do::seat) == 3);
        check("car: said once, with time to sit down", count(t.step(guards::kSettle - 1), Do::seat) == 0);
        for (const std::size_t i : {0u, 2u, 3u}) t.seen[i].inVehicle = t.seen[i].inYourCar = true;
        t.you.freeSeats.clear();
        t.steps(3);
        t.you.speed = guards::kDriving + 1, t.foe(1, 20);
        check("car: at a drive nobody is given a task", t.steps(20).empty());
        t.you.speed = guards::kDriving;
        check("car: slower they fight", count(t.step(), Do::enterFight) == 4);
        t.person(1).alive = false, t.step();
        t.you = {};
        check("car: you get out, they get out", count(t.step(), Do::leaveCar) == 3);
        check("car: said once, with time to get out", count(t.step(guards::kSettle + people::kTaskBegins - 1), Do::leaveCar) == 0 && count(t.step(1), Do::leaveCar) == 3);
        Table u(1);
        u.rows.ride = false, u.you.inCar = true, u.you.freeSeats = {0};
        check("car: 'Ride with me' off", count(u.steps(5), Do::seat) == 0);
    }
    {
        Table t(1);
        t.foe(1, 20), t.step(), t.seen[0].inCombat = true;
        t.you.inCar = true, t.you.freeSeats = {0};
        check("car: in a fight nobody gets in while it stands", count(t.steps(5), Do::seat) == 0);
        t.you.speed = guards::kDriving + 1;
        check("car: but when you drive off", count(t.step(), Do::seat) == 1);
    }
    {
        Table t(0);
        int in = 0;
        for (uint64_t n = 1; n <= 30; ++n) in += t.round.add(ped(n));
        check("twenty at most", in == 20 && t.round.all().size() == guards::kMost);
        t.round.remove(ped(5)), t.round.remove(ped(9));
        const int kept = t.round.all()[5].slot;
        t.round.add(ped(50));
        check("places: the free one is taken, the others keep theirs", t.round.all().back().slot == 4 && t.round.all()[5].slot == kept);
        check("nobody twice", !t.round.add(ped(50)) && !t.round.add(Ped{}));
    }
}

void rating() {
    people::RatingWatch w;
    uint64_t now = kStart;
    check("rating: fits", !w.wants(3, 0, 3, now));
    check("rating: another grade or a forced state", w.wants(2, 0, 3, now) && w.wants(3, 2, 3, now));
    check("rating: two failures", !w.tried(now) && !w.tried(now));
    check("rating: the third begins a minute of rest", w.tried(now) && !w.wants(2, 0, 3, now + 59999) && w.wants(2, 0, 3, now + 60000));
    w = {};
    w.tried(now), w.tried(now), w.wants(3, 0, 3, now);
    check("rating: once it fits the count starts anew", !w.tried(now) && !w.tried(now) && w.tried(now));
}

void guns() {
    std::vector<people::ArmJob> list;
    for (uint64_t i = 0; i < 120; ++i) people::queueForGun(list, ped(i + 1), 2, true);
    check("guns: 96 wait at most", list.size() == 96);
    people::queueForGun(list, ped(500), 0, false), people::queueForGun(list, ped(501), 0, false);
    check("guns: guards before the crowd, and there is room for them", list.size() == 96 && list[0].ped == ped(500) && list[1].ped == ped(501));
    check("guns: each once", people::queueForGun(list, ped(500), 0, false) && list.size() == 96);
    list[0].dueAt = 50, list[1].dueAt = 50;
    check("guns: while one waits the next is served", people::nextForGun(list, 10) == 2 && people::nextForGun(list, 50) == 0);
}

// ===================================================================== A made-up game
struct One {
    Vector3 at;
    int health = 200;
    bool there = true, human = true, player = false, seen = true, invincible = false;
    uint64_t model = 0x51;  // which person it is
    bool mission = false;   // kept by the game for a script
    uint32_t group = 0x1234, homeGroup = 0x1234, own = 0, hand = 0;  // the group of now, the one it falls back to, the best gun, the gun in the hand
    std::set<uint32_t> guns;
    std::map<int, bool> flags;
    std::map<int, float> numbers;
    Entity fights, flees, hurtBy, car;
    bool shoots = false, inGroup = false, blocked = false, still = false, defends = false;
    std::string task;
    int tasks = 0, movement = 2, range = 1;
    uint64_t profileAt = 0;  // the combat task loads the model's own settings a few pictures after the call
};
struct World {
    std::map<uint64_t, One> all;
    Ped you = ped(1), other = ped(2);
    Vehicle car;
    Entity aim;
    std::string log, notes;
    std::map<uint32_t, std::pair<int, Entity>> tickets;  // state, thing
    std::map<uint32_t, std::pair<Ped, uint32_t>> gives;
    uint32_t nextTicket = 1;
    uint64_t nextPed = 900;
    std::set<uint32_t> refusedGuns;
    std::set<uint64_t> missing, faulty;
    bool spawns = true;
    int spawnTakes = 0;
    std::vector<Ped> deleted;
    int members = 0;
    bool noGroup = false, loading = false;
    int calls = 0;
    std::map<uint32_t, int> tier, condition;
    std::map<uint32_t, float> score;
    float carSpeed = 0;
    std::vector<std::pair<uint64_t, bool>> ignores;  // cells, on
} g;
uint64_t g_now = 5000000;

One& who(const uint64_t* c) { return g.all[c[1]]; }
float number(uint64_t c) {
    float f;
    std::memcpy(&f, &c, 4);
    return f;
}
void giveNumber(uint64_t* r, float f) { std::memcpy(r, &f, 4); }
void giveEntity(uint64_t* r, Entity e) { r[0] = e.a, r[1] = e.b; }
void task(One& o, const char* what) { o.task = what, ++o.tasks; }

int native(uint64_t id, const uint64_t* c, int, uint64_t* r, uint32_t* fault) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    ++g.calls;
    if (g.missing.count(id)) return VINCO_CALL_UNKNOWN;
    if (g.faulty.count(id)) return *fault = 0xC0000005u, VINCO_CALL_FAULT;
    switch (id) {
    case 0xD1F0E9882BD42914ull: r[0] = c[1] && who(c).there; break;                      // exists
    case 0xD225B15A307E896Eull: r[0] = 1; break;                                         // is a person
    case 0x6C660BB25792A0F9ull: std::memcpy(r, &who(c).at, 12); break;                   // where
    case 0x566D8862467FF9E2ull: r[0] = who(c).human; break;
    case 0x73934974EDACB3CBull: r[0] = who(c).player; break;
    case 0x9D26A0FB82422FB7ull: r[0] = who(c).group; break;
    case 0x7D62226D37F58B53ull: who(c).group = static_cast<uint32_t>(c[2]); break;
    case 0xE84E1C71BD022F0Full: r[0] = who(c).homeGroup; break;
    case 0xAE786617524C0DF9ull: who(c).homeGroup = static_cast<uint32_t>(c[2]); break;
    case 0xEF8BAF568B2B1FD7ull: if (!c[2]) who(c).defends = false; break;                // the place it defends
    case 0xF86A1FE660886B8Cull: who(c).flags[static_cast<int>(c[2])] = c[3] != 0; break;
    case 0x91D61B1C33D4DFA6ull: r[0] = who(c).flags[static_cast<int>(c[2])]; break;
    case 0xBE1267E300BE4B4Eull: who(c).numbers[static_cast<int>(c[2])] = number(c[3]); break;
    case 0xFAF7F6F5AD20075Eull: giveNumber(r, who(c).numbers[static_cast<int>(c[2])]); break;
    case 0x65042FA8B2635EFFull: who(c).movement = static_cast<int>(c[2]); break;
    case 0x03514C0A2156DBEDull: r[0] = static_cast<uint64_t>(who(c).movement); break;
    case 0x4DC1B684C39F98B8ull: who(c).range = static_cast<int>(c[2]); break;
    case 0x2471D05F0626080Dull: r[0] = static_cast<uint64_t>(who(c).range); break;
    case 0x4B18598A0E9D1ECCull: if (!g.noGroup) giveEntity(r, {9, 9}); break;            // your group
    case 0x060BF4418394F3DDull: r[0] = 1; break;
    case 0xA35F65BA7219601Cull: std::memcpy(reinterpret_cast<void*>(c[3]), &g.members, 4); break;
    case 0xCB98EE6E644FE1C7ull: case 0x2B53008BA76E353Aull: r[0] = who(c).inGroup; break;
    case 0x9A24CE4A60CB7F01ull: who(c).inGroup = true, ++g.members; break;
    case 0x04EB943D128BFF80ull: who(c).inGroup = false, --g.members; break;
    case 0x9268240B607556B2ull: who(c).blocked = c[2] != 0; break;
    case 0x32F80E5ECB9E97D7ull: r[0] = who(c).shoots; break;
    case 0x9959D871B7A60E03ull: r[0] = c[3] && who(c).fights.b == c[3]; break;            // in combat with
    case 0x07956039D15A7F34ull: who(c).fights = {}; break;
    case 0xC7E07B7D44331FF4ull: r[0] = who(c).flees.valid(); break;
    case 0xEEBC537984918413ull: r[0] = who(c).hurtBy.b == c[3]; break;
    case 0xB23102F044E65382ull: who(c).hurtBy = {}; break;
    case 0x5ACC207E04945AEFull: giveNumber(r, c[1] == g.car.b && g.car.valid() ? g.carSpeed : who(c).still ? 0.f : 1.f); break;           // speed
    case 0xE5D157829F6B52FEull: giveEntity(r, who(c).car); break;
    case 0xE2DA35F466854298ull: r[0] = who(c).car.valid(); break;
    case 0x4F1ED7B7E7660CD7ull: { Vector3 v; std::memcpy(&v, c + 2, 12); const Vector3 a = who(c).at; v = at(a.x + v.x, a.y + v.y, a.z + v.z); std::memcpy(r, &v, 12); break; }
    case 0x742054EA53D89812ull: who(c).health = static_cast<int>(c[2]); break;
    case 0x3BD903475A3C78C9ull: who(c).invincible = c[2] != 0; break;
    case 0x37B27ED0E86B4B03ull: who(c).seen = c[2] != 0; break;
    case 0xE9D4698BB68E2D07ull: { Entity e; std::memcpy(&e, reinterpret_cast<const void*>(c[0]), 16); g.log += "given back " + std::to_string(e.b) + "\n"; break; }
    case 0xF8453B7B0E991B7Bull: {                                                        // combat
        One& o = who(c);
        o.fights = {c[2], c[3]}, task(o, c[5] == 2 ? "fight" : "think about it");
        o.profileAt = g_now + 100;
        break;
    }
    case 0xCA847381CFB51BD1ull: who(c).fights = {}, task(who(c), "follow"); break;
    case 0xC090DDB8AFB2AB20ull: task(who(c), "leave"), who(c).car = {}; break;
    case 0xD8B095E444631F88ull: task(who(c), "wander"); break;
    case 0xCE08AD99DBE913D0ull: task(who(c), "shoot"), who(c).fights = {}; break;
    case 0xE9500D321E10C3EDull: who(c).task.clear(), who(c).fights = {}; break;           // no task
    case 0x770BD74372134FD0ull: r[0] = who(c).guns.count(static_cast<uint32_t>(c[2])); break;
    case 0x465FE2ABC5781BB4ull: std::memcpy(reinterpret_cast<void*>(c[2]), &who(c).hand, 4); break;
    case 0xAB6883F352096D4Dull: who(c).hand = static_cast<uint32_t>(c[2]); break;
    case 0x7477751D7B7C1671ull: r[0] = who(c).own ? who(c).own : people::kUnarmed; break;
    case 0x114246A28FA41D68ull: r[0] = c[0] != people::kUnarmed; break;
    case 0xF47CF152597E83EEull: r[0] = g.aim.valid(), std::memcpy(reinterpret_cast<void*>(c[1]), &g.aim, 16); break;
    case people::kIgnorePolice: case people::kIgnoreEveryone: g.ignores.push_back({c[0], c[0] == g.you.a ? c[2] != 0 : c[1] != 0}); break;
    case 0x6F9A64F38E2B40A7ull: r[0] = g.loading; break;
    case 0x6DEF2C9A2589560Cull: r[0] = who(c).model; break;                              // the model
    case 0xB24B442EEC7E6F09ull: r[0] = who(c).mission; break;
    case 0xF7D1A79123E63D77ull: who(c).mission = c[2] != 0; break;
    case 0x8E7E5529D775CC9Full: r[0] = static_cast<uint64_t>(g.condition[static_cast<uint32_t>(c[0])]); break;
    case 0xDBC5FD94E329B1B7ull: giveNumber(r, g.score[static_cast<uint32_t>(c[0])]); break;
    case 0x4FA3A918D3A62600ull: g.score[static_cast<uint32_t>(c[0])] = number(c[1]); break;
    case 0xB99BA0E3611EFFBBull: g.condition[static_cast<uint32_t>(c[0])] = static_cast<int>(c[1]); break;
    default: break;  // only told, nothing to answer
    }
    return VINCO_CALL_DONE;
}
uint32_t startGive(const VincoRef* p, uint32_t gun) {
    g.gives[g.nextTicket] = {{p->a, p->b}, gun};
    return g.nextTicket++;
}
int taskState(uint32_t ticket, VincoRef*) {
    const auto it = g.gives.find(ticket);
    if (it == g.gives.end()) return 3;
    const auto [p, gun] = it->second;
    g.gives.erase(it);
    if (g.refusedGuns.count(gun)) return 3;
    g.all[p.b].guns.insert(gun);
    return 2;
}

}  // namespace

namespace host {
void notify(const std::string& t) { g.notes += t + "\n"; }
void tell(const vinco::Answer& a) { if (!a.text.empty()) notify(a.text); }
void logLine(const std::string& t) { g.log += t + "\n"; }
Ped me() { return g.you; }
Vehicle myVehicle() { return g.car; }
Entity mover() { return g.car.valid() ? g.car : g.you; }
Ped otherCharacter() { return g.other; }
bool ofStory(const Ped&) { return false; }
void placeAt(Entity e, Vector3 a) { g.all[e.b].at = a; }
float distanceBetween(const Vector3& a, const Vector3& b) { return people::metresBetween(a, b); }
bool alivePed(const Ped& p) { return p.valid() && g.all[p.b].there && g.all[p.b].health > 0; }
std::vector<Ped> peopleNearby(float radius, std::size_t max, std::size_t, std::vector<float>*) {
    std::vector<Ped> out;
    for (auto& [n, o] : g.all)
        if (n >= 10 && o.there && o.health > 0 && !o.player && distanceBetween(o.at, g.all[g.you.b].at) <= radius && out.size() < max) out.push_back(ped(n));
    return out;
}
void nearbyListOf(const Ped&, std::vector<Entity>&, bool) {}
std::string personName(const Ped& p) { return "p" + std::to_string(p.b); }
std::string shownPersonName(const Ped&) { return "Stranger"; }
bool deletePerson(Ped p) { return g.deleted.push_back(p), g.all[p.b].there = false, true; }
uint32_t spawnPersonSoon(uint64_t, const Vector3& a, float) {
    if (!g.spawns) return 0;
    const Ped p = ped(g.nextPed++);
    g.all[p.b].at = a, g.all[p.b].seen = false;
    g.tickets[g.nextTicket] = {1, p};
    return g.nextTicket++;
}
int spawnPersonState(uint32_t ticket, Entity* out) {
    auto& t = g.tickets[ticket];
    if (g.spawnTakes < 0) return 1;
    if (t.first == 1) return t.first = 2, 1;
    return *out = t.second, 2;
}
bool nativeExists(uint64_t id) { return !g.missing.count(id); }
}  // namespace host

namespace menu_side {  // the menu's names for the bodyguards, as menu.cpp pulls them in, with what they need of it
int g_loadout = 0, g_peopleRadius = 1, g_guardCount = 2;
bool g_guardsFollow = true, g_guardsRide = true, g_guardsDefend = true, g_peopleDirty = false;
const float kPeopleRadii[] = {15.f, 30.f, 60.f, 120.f};
std::vector<Ped> g_guards;
#include "../menu/forward/K10.guards.inc"
}  // namespace menu_side

namespace {

guards::Rows g_rows;
void fresh() {
    g = World{};
    g_rows = {};
    g.all[1] = One{}, g.all[2] = One{};
    g.all[1].player = true, g.all[1].group = 0x6F0783F5;
    people::startAnew();
    g_now += 1000000;
}
void run(uint64_t ms, uint64_t by = 20) {
    for (uint64_t till = g_now + ms; g_now < till;) {
        g_now += by;
        for (auto& [n, o] : g.all)
            if (o.profileAt && g_now >= o.profileAt) o.profileAt = 0, o.flags[43] = false, o.flags[8] = true;
        people::tickArming(g_now);
        guards::tick(g.you, g_rows, g_now);
    }
}
bool said(const std::string& t) { return g.notes.find(t) != std::string::npos; }
int lines(const std::string& t) {
    int n = 0;
    for (std::size_t p = g.log.find(t); p != std::string::npos; p = g.log.find(t, p + 1)) ++n;
    return n;
}
Ped stranger(uint64_t n, float x, float y) { return g.all[n] = One{}, g.all[n].at = at(x, y), ped(n); }

void hiring() {
    fresh();
    const Ped p = stranger(10, 2, 0);
    g.all[10].task = "run";
    check("hire: done", guards::hire(p, g_rows).ok() && guards::is(p) && guards::all().size() == 1);
    check("hire: the log says it as tools/log_evidence.py looks for it", lines("bodyguard recruited: p10 (in your group)") == 1, g.log);
    const One& o = g.all[10];
    check("hire: your side, deaf, tough, the fright is over", o.group == 0x6F0783F5 && o.blocked && o.health == guards::kHealth[1].points && o.task.empty());
    check("hire: stands and fights", o.flags.at(43) && o.flags.at(7) && !o.flags.at(8) && o.numbers.at(30) == people::kRifleReach && o.movement == 1 && o.range == 3);
    check("hire: the longer list is not said by itself", !o.flags.count(48) && !o.numbers.count(55) && !people::longerList());
    run(3000);
    check("settings: the log says which are only set", lines("flee setting, ability and loss of target are only set") == 1, g.log);
    check("hire: has the gun in hand", o.hand == 0x9B877501u && lines("(gun in hand)") == 1, g.log);
    check("hire: follows with one task", o.task == "follow" && o.tasks == 1, std::to_string(o.tasks));
    g.all[11] = One{}, g.all[11].group = people::nameHash("COP");
    g.all[12] = One{}, g.all[12].human = false;
    check("hire: refuses", guards::hire(ped(11), g_rows).text == "Police can't be bodyguards in this game" && !guards::hire(ped(12), g_rows).ok() &&
                               !guards::hire(g.you, g_rows).ok() && !guards::hire(g.other, g_rows).ok() && !guards::hire(Ped{}, g_rows).ok());
    fresh();
    for (uint64_t n = 10; n < 40; ++n) stranger(n, static_cast<float>(n) / 10, 0);
    g.all[10].group = people::nameHash("COP");
    const vinco::Answer five = guards::hireNearest(5, 30, g_rows);
    check("hire the nearest: five, no police", five.amount == 5 && five.text == "Recruited 5 bodyguard(s)" && !guards::is(ped(10)), five.text);
    check("hire the nearest: twenty at most", guards::hireNearest(20, 30, g_rows).amount == 15 && guards::hireNearest(1, 30, g_rows).text == "Bodyguards: 20 is the most");
    check("hire: seven in the group, the others by task", g.members == 7 && lines("(in your group)") == 7);
    fresh();
    check("hire the nearest: nobody", guards::hireNearest(3, 30, g_rows).text == "Nobody nearby to recruit - use Hire security guards");
    stranger(10, 1, 0), g.all[10].group = people::nameHash("COP");
    check("hire the nearest: only police", guards::hireNearest(3, 30, g_rows).text == "Only police nearby (1): police can't be bodyguards - use Hire security guards");
    fresh();
    g.noGroup = true;
    guards::hire(stranger(10, 2, 0), g_rows);
    check("hire: without a group", lines("bodyguard recruited: p10 (no player group, follows by task)") == 1);

    // A doorman in a scene: for the moment in a group of the scene, with a place of his own to defend.
    fresh();
    stranger(10, 2, 0), g.all[10].group = 0x5CE0E, g.all[10].defends = true;
    guards::hire(ped(10), g_rows);
    check("hire: your side also as the group they fall back to, and no place of their own to defend", g.all[10].homeGroup == 0x6F0783F5 && !g.all[10].defends);
    guards::dismiss(ped(10));
    check("dismissed: each of the two groups as it was", g.all[10].group == 0x5CE0E && g.all[10].homeGroup == 0x1234);

    fresh();
    guards::orderNew(3);
    run(2000);
    check("new ones: three, visible", guards::all().size() == 3 && g.all[900].seen && g.all[902].seen && guards::ordered() == 0);
    guards::orderNew(50);
    run(5000);
    check("new ones: twenty at most", guards::all().size() == 20);
    fresh();
    guards::orderNew(2);
    run(20);
    check("dismissed before they came", guards::dismissAll().text == "Bodyguards dismissed: 0");
    run(1000);
    check("dismissed before they came: deleted", g.deleted.size() == 1 && guards::all().empty() && guards::ordered() == 0);
    fresh();
    g.spawnTakes = -1;
    guards::orderNew(1);
    run(20900, 100);
    check("new ones: waited for", g.notes.empty());
    run(400, 100);
    check("new ones: 21 s at most", said("Bodyguards: the game did not create s_m_x_aa_privatesecurityhighend_00"), g.notes);
    fresh();
    g.spawns = false;
    guards::orderNew(20);
    run(2000);
    check("new ones: a game that makes none is not asked for ever", lines("not taken") == 3);
}

void untilItShoots() {  // guard 10 against 50, who stands 25 m away; it runs until it has the stand-and-shoot task
    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    run(1500);
    g.all[10].flees = ped(50);
    for (int i = 0; i < 500 && g.all[10].task != "shoot"; ++i) run(20);
    check("trial: has the task", g.all[10].task == "shoot");
    g.all[10].flees = {};
}
void runsAgain(const char* what) {  // the next fight: the task has to be there still
    g.all[10].shoots = false, g.all[10].at = at(0, -2);
    for (uint64_t n = 50; n < 55; ++n) g.all[n].health = 0;
    run(3000);
    stranger(55, 0, 25), g.all[55].fights = g.you;
    run(1500);
    g.all[10].flees = ped(55);
    run(3500);
    check(what, g.all[10].task == "shoot" && lines("shows nothing") == 0, g.all[10].task + "\n" + g.log);
}
void proof() {
    untilItShoots();
    stranger(51, 3, 25), g.all[51].fights = g.you;
    g.all[10].shoots = true;
    run(2400);
    g.all[50].health = 0, g.all[10].shoots = false;  // aims at the next one while the trial would end
    run(3000);
    check("trial: shot, then another foe: it works", lines("stand and shoot works") == 1, g.log);
    runsAgain("trial: shot, then another foe: used in the next fight");

    untilItShoots();
    run(2400);
    stranger(51, 3, 25), g.all[51].fights = g.you, g.all[50].health = 0;  // fell before it got to shoot
    run(1500);
    check("trial: its foe fell before the first shot: not judged", lines("shows nothing") == 0 && lines("shoot works") == 0, g.log);
    runsAgain("trial: its foe fell before the first shot: used in the next fight");

    untilItShoots();
    run(1000);
    g.all[10].at = at(0, -guards::kBesideInFight - 5);
    run(2600);
    check("trial: set beside you in it: not judged", g.all[10].at.y > -5 && lines("shows nothing") == 0 && lines("shoot works") == 0, g.log);
    runsAgain("trial: set beside you in it: used in the next fight");

    untilItShoots();
    run(3500);
    check("trial: stands without a shot once: may not see its foe", lines("shows nothing") == 0);
    run(5000);
    check("trial: twice: the combat task goes on", lines("shows nothing") == 1, g.log);

    // two guards behind the same wall
    fresh();
    guards::hire(stranger(10, 0, -2), g_rows), guards::hire(stranger(11, 1, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    run(1500);
    g.all[10].flees = g.all[11].flees = ped(50);
    for (int i = 0; i < 500 && (g.all[10].task != "shoot" || g.all[11].task != "shoot"); ++i) run(20);
    check("trial of two at once: both have the task", g.all[10].task == "shoot" && g.all[11].task == "shoot");
    g.all[10].flees = g.all[11].flees = {};
    run(3300);
    check("trial of two at once: without a shot it counts as one", lines("shows nothing") == 0, g.log);
    run(5000);
    check("trial of two at once: the next one counts: the combat task goes on", lines("shows nothing") == 1, g.log);

    // the second one begins when the first is half over: still the same moment
    fresh();
    guards::hire(stranger(10, 0, -2), g_rows), guards::hire(stranger(11, 1, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    run(1500);
    g.all[10].flees = ped(50);
    for (int i = 0; i < 500 && g.all[10].task != "shoot"; ++i) run(20), g.all[11].flees = i > 40 ? ped(50) : Entity{};
    g.all[10].flees = {};
    for (int i = 0; i < 500 && g.all[11].task != "shoot"; ++i) run(20);
    g.all[11].flees = {};
    const int before = g.all[10].tasks;
    run(3000);
    check("trial of two, one later than the other: counts as one", g.all[10].tasks <= before + 1 && lines("shows nothing") == 0, g.log);
}
// The first fight ends while you drive, the next one begins before you are slow.
void fightsOnTheWay() {
    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    run(1500);
    g.all[10].flees = ped(50), run(2600), g.all[10].flees = {};
    g.all[10].shoots = true, run(600), g.all[10].shoots = false;
    check("on the way: stands and shoots in the first fight", g.all[10].task == "shoot" && lines("shoot works") == 1, g.log);
    g.all[3] = One{}, g.car = g.all[1].car = g.all[10].car = ped(3), g.carSpeed = 20;
    run(1500);
    g.all[50].health = 0;
    run(3000);
    check("on the way: the first fight is over", lines("fight over after") == 1, g.log);
    g.log.clear();
    stranger(51, 0, 25), g.all[51].fights = g.you;
    run(1000);
    g.car = g.all[1].car = g.all[10].car = {}, g.carSpeed = 0;
    run(1500);
    check("on the way: the combat task in the second one, it has not fled in it", g.all[10].task == "fight" && g.all[10].fights.b == 51, g.all[10].task);
    g.all[51].health = 0;
    run(2500);
    check("on the way: its line says what the game had changed", lines("nobody fled; settings the game had changed: 43 off") == 1, g.log);
}
void lastOnes() {
    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    run(2000);
    g.all[10].at = at(0, -guards::kBackBeyond - 3), g.all[10].flees = ped(50);
    run(5500);
    g.all[10].health = 0;
    run(2000);
    check("the last one falls in a fight: one line, with its flights far from you", lines("fight over after") == 1 && lines("1 guards (none left), 1 foes (0 you shot at, 0 ordered); fled: p10 1x") == 1, g.log);
    check("the last one falls in a fight: and what the game had changed", lines("43 off") == 1, g.log);
    g.log.clear(), g.all[50].fights = {};
    run(9000);
    guards::hire(stranger(11, 0, -2), g_rows);
    run(1500);
    check("the next one: no fight left over from before", g.all[11].fights.b == 0 && lines("fight over") == 0, g.log);
    g.all[50].fights = g.you;
    run(1500);
    g.all[50].health = 0;
    run(3000);
    check("the next one: a report of its own", lines("1 guards, 1 foes (0 you shot at, 0 ordered); nobody fled") == 1 && lines("43 off 1x") == 1, g.log);

    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    run(1500);
    g.all[10].flees = ped(50);
    run(6000);
    guards::dismissAll();
    check("dismissed in a fight: one line, too", lines("fight over after") == 1 && lines("fled: p10 ") == 1, g.log);
    guards::dismissAll();
    check("dismissed again: no second one", lines("fight over after") == 1);

    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    run(3000);
    g.all[10].there = false;
    run(3000);
    check("the last one vanishes in a fight: one line", lines("fight over after") == 1, g.log);
}

void aFight() {
    fresh();
    for (uint64_t n = 10; n < 19; ++n) guards::hire(stranger(n, static_cast<float>(n - 10), -2), g_rows);
    run(5000);
    for (uint64_t n = 50; n < 55; ++n) stranger(n, static_cast<float>(n - 50) * 3, 25), g.all[n].fights = g.you;
    run(1500);
    std::map<uint64_t, int> on;
    bool fight = true, steady = true;
    for (uint64_t n = 10; n < 19; ++n) {
        const One& o = g.all[n];
        ++on[o.fights.b], fight = fight && o.task == "fight" && !o.inGroup, steady = steady && o.flags.at(43) && !o.flags.at(8);
    }
    check("fight: nine against five", fight && on.size() == 5 && !on.count(0));
    check("fight: the settings are there again after the order", steady);
    const int before = g.all[10].tasks;
    run(20000);
    check("fight: nobody is told anew while it fights", g.all[10].tasks == before);
    g.all[12].flees = ped(50);
    run(1200);
    check("fight: one flees and is told again", g.all[12].tasks == before + 1 && g.all[12].task == "fight", std::to_string(g.all[12].tasks - before));
    run(2000);
    check("fight: it flees on: stand and shoot", g.all[12].task == "shoot", g.all[12].task);
    g.all[12].flees = {}, g.all[12].shoots = true;
    run(3500);
    check("fight: that is seen to work", lines("stand and shoot works") == 1);
    for (uint64_t n = 50; n < 55; ++n) g.all[n].health = 0;
    g.all[12].shoots = false;
    run(3000);
    check("fight over: one line, with who fled", lines("fight over after") == 1 && lines("fled: p12 1x") == 1, g.log);
    check("fight over: with what the game had changed", lines("43 off") == 1 && lines("8 on") == 1, g.log);
    check("fight over: they follow again", g.all[10].task == "follow" && g.all[10].inGroup);

    // what the game's function does when it fails
    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    g.faulty.insert(0xCE08AD99DBE913D0ull);
    g.all[10].flees = ped(50);
    run(8000);
    check("fight: a stand-and-shoot task that fails is not asked for again", lines("the game's function failed") == 1 && g.all[10].task == "fight");
    check("fight: and you are told, once", g.notes == "Bodyguards: stand and shoot switched off for this session after a fault (see the VINCOHook log)\n", g.notes);
    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), g.all[50].fights = g.you;
    g.all[10].flees = ped(50);
    run(12000);
    check("fight: nor one that shows nothing", lines("shows nothing") == 1 && g.all[10].task == "fight", g.log);
    proof();
    lastOnes();
    fightsOnTheWay();

    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    stranger(50, 0, 25), stranger(51, 5, 25);
    run(1000);
    check("fight: people who do nothing are left alone", g.all[10].fights.b == 0);
    g.all[1].shoots = true, g.aim = ped(51);
    run(20);
    g.all[1].shoots = false;
    run(1500);
    check("fight: one shot at somebody is enough", g.all[10].fights.b == 51);
    check("attack: the ordered one instead", guards::attack(ped(50)).text == "Guards attack Stranger");
    run(1000);
    check("attack: at once", g.all[10].fights.b == 50);
    check("attack: nobody", guards::attack(Ped{}).text == "Aim at a person first" && guards::attack(ped(10)).text == "Aim at a person first");
    stranger(51, 0, 40), g.notes.clear();
    menu_side::guardsAttack(ped(51));
    run(1000);
    check("attack: another order while the first one is alive: the only guard goes there, and you are told whom", g.all[10].fights.b == 51 && g.notes == "Guards attack Stranger\n", g.notes);
    run(20000);
    check("attack: and it stays there", g.all[10].fights.b == 51);
    g.notes.clear(), menu_side::guardsAttack(ped(10));
    check("attack: nobody to attack: the row says so", g.notes == "Aim at a person first\n", g.notes);
    g.all[10].health = 0;
    run(1500);
    check("down: told", said("Bodyguard down, 0 left") && guards::all().empty());

    fresh();
    stranger(50, 0, 10);
    menu_side::guardsAttack(ped(50));
    check("attack: without guards: nothing is promised, the row says what is missing", g.notes == "No bodyguards yet: hire or recruit some first\n" && guards::attack(ped(50)).outcome == vinco::Outcome::nothing, g.notes);

    // somebody is hired, or falls, while the order to fight them still waits for its turn
    for (const bool hired : {true, false}) {
        fresh();
        for (uint64_t n = 10; n < 19; ++n) guards::hire(stranger(n, static_cast<float>(n - 10), -2), g_rows);
        run(5000);
        stranger(50, 0, 15), g.all[50].fights = g.you;
        const auto after = [] {
            int n = 0;
            for (uint64_t i = 10; i < 19; ++i) n += g.all[i].fights == ped(50);
            return n;
        };
        for (int i = 0; i < 200 && !after(); ++i) run(20);
        const int early = after();
        if (hired) guards::hire(ped(50), g_rows);
        else g.all[50].health = 0;
        g.all[50].fights = {};
        run(60);
        check(hired ? "orders that wait: nobody goes for who is one of you now" : "orders that wait: nor for who is down", early > 0 && early < 9 && after() <= early, std::to_string(early) + ", then " + std::to_string(after()));
        run(3000);
        bool back = after() == 0;
        for (uint64_t n = 10; n < 19; ++n) back = back && g.all[n].task == "follow";
        check("orders that wait: and all of them follow you again, the group full", back && g.members == guards::kGroupRoom && lines("fight over after") == 1, g.log);
    }

    fresh();
    guards::hire(stranger(10, 0, -2), g_rows);
    run(2000);
    for (int i = 0; i < 3; ++i) g.all[10].fights = g.you, run(2500);
    check("turns on you three times: sent away", said("A bodyguard kept turning on you: sent away") && guards::all().empty() && g.all[10].task == "wander", g.log);
    check("turns on you: put back before that", lines("turned on you: put back on your side") == 2);

    fresh();
    for (uint64_t n = 10; n < 30; ++n) guards::hire(stranger(n, static_cast<float>(n % 5), -2), g_rows);
    for (uint64_t n = 50; n < 74; ++n) stranger(n, static_cast<float>(n - 50), 25);
    run(3000);
    int most = 0;
    for (int i = 0; i < 200; ++i) g.calls = 0, run(20), most = std::max(most, g.calls);
    check("twenty guards, 24 people: the questions of one tick", most < 1800, std::to_string(most));
    for (uint64_t n = 50; n < 74; ++n) g.all[n].fights = g.you;
    for (int i = 0; i < 200; ++i) g.calls = 0, run(20), most = std::max(most, g.calls);
    check("twenty guards, 24 foes: the same when the fight begins", most < 1800, std::to_string(most));
    for (uint64_t n = 50; n < 74; ++n) g.all[n].there = false;
    const vinco::Answer bye = guards::dismissAll();
    check("dismissed: twenty", bye.text == "Bodyguards dismissed: 20" && bye.amount == 20 && guards::all().empty() && lines("given back") == 20);
    const One& o = g.all[10];
    bool free = true;
    for (const people::Setting& s : people::kBodyguard) free = free && (s.what != people::Set::flag || !o.flags.at(s.id));
    check("dismissed: a normal person again", o.group == 0x1234 && !o.blocked && free && !o.inGroup && o.task == "wander" && !o.invincible);

    // the settings: the longer list, reading back, a game that does not answer
    fresh();
    people::useLongerList(true);
    guards::hire(stranger(10, 0, -2), g_rows);
    bool all = true;
    for (const people::Setting& s : people::kBodyguardLonger)
        all = all && (s.what == people::Set::flag ? g.all[10].flags.count(s.id) && g.all[10].flags[s.id] == (s.value != 0.f) : g.all[10].numbers.count(s.id) && g.all[10].numbers[s.id] == s.value);
    check("the longer list: said when it is on", all && people::longerList());
    check("settings: read back, nothing has changed", lines("what was set can be read back") == 1 && people::changedSettings(ped(10)).empty());
    g.all[10].flags[43] = false, g.all[10].flags[16] = true, g.all[10].numbers[30] = 25.f, g.all[10].movement = 3, g.all[10].range = 0, g.all[10].flags[48] = false;
    std::string changed;
    for (const std::string& one : people::changedSettings(ped(10))) changed += one + ";";
    check("settings: what the game has changed", changed == "movement;range;number 30;43 off;16 on;48 off;", changed);
    people::useLongerList(false);
    check("settings: without the longer list that one is not looked at", people::changedSettings(ped(10)).size() == 5);
    stranger(50, 0, 25), g.all[50].fights = g.you, people::useLongerList(true);
    run(2000), g.all[50].health = 0, run(2000);
    check("the longer list: the line about the fight says so", lines("with the longer list: 1 guards, 1 foes (0 you shot at, 0 ordered)") == 1, g.log);
    g.log.clear(), g.all[50].health = 200, g.all[50].fights = g.you;
    run(2000), people::useLongerList(false), guards::dismissAll();
    check("the longer list: switched off before the guards are dismissed, the line still says it", lines("with the longer list: 1 guards (none left)") == 1, g.log);
    for (const uint64_t silent : {0x91D61B1C33D4DFA6ull, 0xFAF7F6F5AD20075Eull}) {
        fresh();
        g.missing.insert(silent);
        guards::hire(stranger(10, 0, -2), g_rows);
        check("settings: a game that does not answer: only set, nothing is called changed", lines("cannot be read back") == 1 && people::changedSettings(ped(10)).empty());
    }
    fresh();
    guards::Rows hard = g_rows;
    hard.health = 2, guards::hire(stranger(10, 0, 0), hard), hard.health = 3, guards::hire(stranger(11, 0, 0), hard);
    guards::applyHealth(ped(10), 99), guards::applyHealth(ped(10), 2), guards::applyHealth(ped(12), 2);
    check("health: the step of the row, and off again", g.all[10].health == guards::kHealth[2].points && !g.all[10].invincible && g.all[11].invincible);
}

void theRest() {
    // guns
    fresh();
    g.refusedGuns = {0x298D4E30u};
    stranger(10, 0, 0), people::arm(ped(10), 2);
    run(2500);
    check("guns: the second one when the first does not come", g.all[10].hand == 0xF238661Cu && lines("Fortune & Son Moreland 850 (gun in hand)") == 1, g.log);
    g.refusedGuns.insert(0xF238661Cu);
    stranger(11, 0, 0), g.all[11].own = 0x777, people::arm(ped(11), 2);
    run(3000);
    check("guns: its own when neither comes", g.all[11].hand == 0x777 && lines("the game ignored the set, keeps its own 0x00000777") == 1, g.log);
    for (uint64_t n = 100; n < 130; ++n) stranger(n, 0, 0), people::arm(ped(n), 2, true);
    run(20000);
    check("guns: of a crowd only the first ten are in the log", lines("the game ignored the set; unarmed, best weapon") == 10 && people::waiting().empty());
    for (uint64_t n = 130; n < 160; ++n) stranger(n, 0, 0), people::arm(ped(n), 2, true);
    run(5000);
    check("guns: of the next crowd the first ten as well", lines("the game ignored the set; unarmed, best weapon") == 20, g.log);
    for (uint64_t n = 160; n < 180; ++n) stranger(n, 0, 0), people::arm(ped(n), 2, true), run(2000);
    check("guns: who joins a crowd late is no new crowd", lines("the game ignored the set; unarmed, best weapon") == 20);

    // ignored
    fresh();
    people::ignored(people::kIgnorePolice, g.you, true);
    check("ignored: with your ped and with your number", g.ignores.size() == 2 && g.ignores[0].second && g.ignores[1].second);
    stranger(10, 5, 0), stranger(11, 6, 0), stranger(12, 7, 0), stranger(13, 119, 0);
    for (uint64_t n : {10, 11, 12, 13}) g.all[n].fights = g.you;
    g.all[11].group = people::nameHash("COP");
    guards::hire(ped(12), g_rows);
    g.all[12].fights = g.you;
    people::calm(true);
    check("ignored by the police: only they stop", g.all[10].fights == g.you && g.all[11].fights.b == 0);
    people::calm(false);
    check("ignored by everyone: all but the guards", g.all[10].fights.b == 0 && g.all[13].fights.b == 0 && g.all[12].fights == g.you);

    // the held rating
    fresh();
    static int applied;
    static bool works;
    applied = 0, works = true;
    const people::ApplyRating apply = [](Hash h, int wish) { return ++applied, g.condition[h] = 0, works ? (g.tier[h] = wish, g.score[h] = 5.f, true) : false; };
    g.tier[1] = 1, g.score[1] = -60.f, g.condition[1] = 2, g.tier[2] = 3;
    const auto hold = [&](uint64_t ms) {
        for (uint64_t till = g_now + ms; g_now < till;) {
            g_now += 100;
            if (!people::ratingDue(g_now)) continue;
            const people::StoryPerson both[2] = {{"Jason", 1, g.tier[1], 3}, {"Lucia", 2, g.tier[2], 3}};
            people::holdRating(both, apply, g_now);
        }
    };
    hold(10000);
    check("rating: set once, then left alone", applied == 1 && lines("criminal hold Jason: ") == 1 && lines("(held)") == 1, g.log);
    g.tier[1] = 0;
    hold(3100);
    check("rating: held", applied == 2 && g.tier[1] == 3);
    people::releaseRating();
    check("rating: off: score and forced state as before the first change", g.score[1] == -60.f && g.condition[1] == 2 && g.score[2] == 0);
    people::releaseRating();
    works = false, applied = 0, g.tier[1] = 0;
    hold(60000);
    check("rating: three tries, then a minute of rest, one line for it", applied == 3 && lines("not reached three times") == 1, std::to_string(applied));
    hold(12000);
    check("rating: then again", applied > 3);
    // the game takes every new grade and puts the old one back
    works = true, applied = 0, g.log.clear();
    people::releaseRating();
    for (int i = 0; i < 20; ++i) g.tier[1] = 0, hold(3000);
    check("rating: put back by the game each time: three tries and a rest, too", applied == 3 && lines("the game puts it back") == 1, std::to_string(applied));
    g.loading = true, hold(500), g.loading = false;
    g.score[1] = 77.f;
    people::releaseRating();
    check("rating: nothing of an old save goes into a new one", g.score[1] == 77.f);
}

}  // namespace

// The number of a guard that is gone may name somebody else, at the latest after a load.
void otherPeople() {
    const auto untouched = [](const One& o) { return o.task == "walk" && o.tasks == 0 && o.group == 0x1234 && !o.blocked && o.health == 200 && !o.mission; };
    fresh();
    guards::hire(stranger(10, 2, 0), g_rows), guards::hire(stranger(11, 3, 0), g_rows);
    run(3000);
    check("another person: a guard is kept by the game for us", g.all[10].mission && guards::all().size() == 2);
    g.all[10] = One{}, g.all[10].model = 0x77, g.all[10].at = at(2, 0), g.all[10].task = "walk";
    run(3000);
    check("another person: another model under a guard's number is no guard", !guards::is(ped(10)) && guards::is(ped(11)) && guards::all().size() == 1 && lines("somebody else has the number now") == 1, g.log);
    check("another person: and nothing is done to that one", untouched(g.all[10]), g.all[10].task + " " + std::to_string(g.all[10].tasks));
    check("another person: the others are told nothing about a fallen guard", !said("Bodyguard down"), g.notes);

    fresh();
    guards::hire(stranger(10, 2, 0), g_rows), guards::orderNew(1);
    run(3000);
    check("a load: one hired and one made before it", guards::all().size() == 2 && guards::is(ped(900)));
    g.all[10] = One{}, g.all[10].at = at(2, 0), g.all[10].task = "walk";  // the world of the save: the same model under the number, never hired
    g.all[900].there = false;                                             // and the one we made went with the old world
    vinco::loadCame();
    check("a load: who was never hired is no guard, whatever the model", guards::all().empty() && lines("a load - 2 of before are forgotten, 0 left") == 1, g.log);
    run(3000);
    check("a load: and is left alone", untouched(g.all[10]) && guards::all().empty(), g.all[10].task + " " + std::to_string(g.all[10].tasks));

    fresh();
    guards::hire(stranger(10, 2, 0), g_rows);
    run(1000);
    vinco::loadCame();
    run(1000);
    check("a loading screen without a new world: the guards stay", guards::is(ped(10)) && lines("a load -") == 0, g.log);

    fresh();
    guards::hire(stranger(10, 2, 0), g_rows);
    run(1000);
    g.all[10].mission = false, g.missing.insert(0xB24B442EEC7E6F09ull);  // a game that does not say whom it keeps
    vinco::loadCame();
    check("a load: a question the game does not answer forgets nobody of the same model", guards::is(ped(10)) && lines("a load -") == 0, g.log);
    g.all[10].model = 0x77;
    vinco::loadCame();
    check("a load: but another model does", !guards::is(ped(10)) && lines("a load - 1 of before are forgotten, 0 left") == 1, g.log);
}

int main(int argc, char** argv) {
    VincoHook table = vtest::makeHook();
    table.callNative = native, table.startGive = startGive, table.taskState = taskState;
    vinco::hook = &table;
    numbers();
    opponents();
    choice();
    sharing(argc > 1 ? argv[1] : "");
    counts();
    fights();
    nextFight();
    turning();
    peace();
    rating();
    guns();
    hiring();
    aFight();
    theRest();
    otherPeople();
    return vtest::finish("guardstest");
}
