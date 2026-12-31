// The pure parts of the menu's world helpers. The last group reads the game's own file when VINCO_GAME_EXE names it; it is only read.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "../menu/aim_memory.h"
#include "../menu/borrowed_guard.h"
#include "../menu/game/first_bytes.h"
#include "../menu/left_behind.h"
#include "../menu/saved_places.h"
#include "../menu/sky_kinds.h"
#include "../menu/wallet_code.h"
#include "../menu/world_math.h"
#include "support/check.h"

namespace {

constexpr float kNan = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
Entity thing(uint64_t n) { return Entity{n, 1}; }

// ---- What was aimed at -----------------------------------------------------------------------------------------------
using vinco::AimMemory;
constexpr auto kAnything = AimMemory::What::anything, kPerson = AimMemory::What::person;
void aim() {
    const auto any = [](const Entity&) { return true; };
    AimMemory m;
    check("aim: nothing yet", !m.last(kAnything, 1000, 60000, any) && !m.last(kPerson, 1000, 60000, any));
    m.feed(Entity{}, true, 1000);
    check("aim: nobody is not remembered", !m.last(kAnything, 1000, 60000, any));

    m.feed(thing(1), true, 1000);
    check("aim: found with its age", m.last(kAnything, 4000, 30000, any).who == thing(1) && m.last(kAnything, 4000, 30000, any).age == 3000);
    check("aim: the last moment of the span counts", static_cast<bool>(m.last(kPerson, 31000, 30000, any)));
    check("aim: a millisecond later it is over", !m.last(kPerson, 31001, 30000, any));
    check("aim: a clock behind gives age 0", m.last(kAnything, 500, 0, any).age == 0 && m.last(kAnything, 500, 0, any));

    m.feed(thing(2), false, 2000);  // a car
    check("aim: the last thing is the car", m.last(kAnything, 2500, 30000, any).who == thing(2));
    check("aim: a person is found behind the car", m.last(kPerson, 2500, 30000, any).who == thing(1) && m.last(kPerson, 2500, 30000, any).age == 1500);
    m.feed(thing(1), true, 3000);
    check("aim: aimed at again it is the last one", m.last(kAnything, 3000, 0, any).who == thing(1));

    for (uint64_t i = 10; i < 60; ++i) m.feed(thing(i), false, 3000 + i);
    check("aim: fifty things do not push the last person out", m.last(kPerson, 4000, 30000, any).who == thing(1));
    check("aim: the last of them is there", m.last(kAnything, 4000, 30000, any).who == thing(59));
    m.feed(thing(1), false, 6000);
    check("aim: what it is now counts", !m.last(kPerson, 6000, 30000, any));
    m.forget();
    check("aim: forgotten", !m.last(kAnything, 6000, 60000, any));
}
// The one aimed at last or nobody: never the one before.
void aimGone() {
    AimMemory m;
    m.feed(thing(1), true, 5000), m.feed(thing(2), true, 29000);
    std::vector<uint64_t> asked;
    const auto secondIsGone = [&](const Entity& e) { return asked.push_back(e.a), e != thing(2); };
    check("aim: the last thing is gone: nothing", !m.last(kAnything, 30000, 30000, secondIsGone));
    check("aim: the last person is gone or dead: nobody", !m.last(kPerson, 30000, 30000, secondIsGone));
    check("aim: nobody else was asked about", asked == std::vector<uint64_t>{2, 2});
    m.feed(thing(3), false, 29500);
    check("aim: a car behind them changes nothing", !m.last(kPerson, 30000, 30000, secondIsGone) && m.last(kAnything, 30000, 30000, secondIsGone).who == thing(3));
}

// ---- Saved places ----------------------------------------------------------------------------------------------------
bool close(float a, float b, float by = 0.002f) { return std::fabs(a - b) <= by; }

void savedPlaces() {
    using namespace vinco::places;
    const Book old = read("\xEF\xBB\xBF# made by an older version\r\n"
                          "-1234.567 890.125 12.5 1.5708 My  house by the sea\r\n"
                          "\r\n"
                          "100 200 30 0\r\n"
                          "  1.0 2.0 3.0 -1.5708   Pier  \n"
                          "7\t8\t9\t0.5\tby hand\n"
                          "5 6 7 0 Position 1");
    check("places: the old form is read", old.places.size() == 5 && old.unusable.empty() && !old.noNumber && !old.offTheMap, std::to_string(old.places.size()));
    if (old.places.size() != 5) return;
    check("places: name with blanks inside", old.places[0].name == "My  house by the sea", old.places[0].name);
    check("places: point and heading", close(old.places[0].at.x, -1234.567f) && close(old.places[0].at.y, 890.125f) && close(old.places[0].at.z, 12.5f) && close(old.places[0].heading, 1.5708f));
    check("places: without a name the next free one", old.places[1].name == "Position 2", old.places[1].name);
    check("places: a heading below zero becomes the same way in a whole turn", old.places[2].name == "Pier" && close(old.places[2].heading, 4.71239f));
    check("places: old order with tabs between", old.places[3].name == "by hand" && old.places[3].at.z == 9.f);
    check("places: last line without an end", old.places[4].name == "Position 1");

    const std::string text = written(old);
    const Book again = read(text);
    bool same = again.places.size() == old.places.size();
    for (size_t i = 0; same && i < old.places.size(); ++i) {
        const Place &a = old.places[i], &b = again.places[i];
        same = a.name == b.name && close(a.at.x, b.at.x) && close(a.at.y, b.at.y) && close(a.at.z, b.at.z) && close(a.heading, b.heading);
    }
    check("places: written in the new form and read again the same", same && text.find("Pier\t1.000\t2.000\t3.000\t4.71") != std::string::npos, text);
    check("places: a second writing changes nothing", written(again) == text);

    const Book bad = read("1 2 x 0 letter\n1 2 3\nnan 2 3 0 no number\n1 inf 3 0 endless\n1e99 2 3 0 too big\n12a 2 3 0 half\n"
                          "20001 0 0 0 east\n0 -20001 0 0 south\n0 0 -1001 0 deep\n0 0 10001 0 high\nA\t1\t2\t3\n"
                          "20000 -20000 -1000 0 the corner\nGood\t1\t2\t3\t0\n");
    check("places: what is no number is counted", bad.noNumber == 7, std::to_string(bad.noNumber));
    check("places: what is outside the map is counted", bad.offTheMap == 4, std::to_string(bad.offTheMap));
    check("places: the good ones between them are read", bad.places.size() == 2 && bad.places[0].name == "the corner" && bad.places[1].name == "Good");
    const Book kept = read(written(bad));
    check("places: unusable lines stay in the file", kept.unusable == bad.unusable && kept.unusable.size() == 11 && kept.places.size() == 2);
    check("places: and are not counted again", kept.noNumber == 0 && kept.offTheMap == 0);

    Book odd;
    odd.places.push_back({"# number one", {1, 2, 3}, 0.f});
    odd.places.push_back({"1 2 3 4 5", {4, 5, 6}, 1.f});
    const Book oddAgain = read(written(odd));
    check("places: a name with # or numbers survives", oddAgain.places.size() == 2 && oddAgain.places[0].name == "# number one" && oddAgain.places[1].name == "1 2 3 4 5" && oddAgain.places[1].at.x == 4.f);
    check("places: an empty text and one of blanks", read("").places.empty() && read("  \n\t\n\r\n").places.empty() && !read(" \n").noNumber);

    const Book aside = read("\xEF\xBB\xBF#? 1 2 x 0 letter\r\n#?no blank behind it: a remark\n#? \n#\n\t\n 1 2 3\r\r\n");
    check("places: lines set aside earlier are kept without their mark", aside.unusable == std::vector<std::string>({"1 2 x 0 letter", " 1 2 3"}) && aside.noNumber == 1 && aside.places.empty());
    const Book nameless = read("1 2 3 0\n4 5 6 0\nPosition 2\t7\t8\t9\t0\n\t1\t1\t1\t0\n1 1 1 0 Position 1\n");
    check("places: names given at last pass over those that stand further down", nameless.places.size() == 5 && nameless.places[0].name == "Position 3" && nameless.places[1].name == "Position 4" &&
                                                                                     nameless.places[2].name == "Position 2" && nameless.places[3].name == "Position 5");

    const std::string own = "# my own remark\r\n1 2 3 0 a\n#1 2 3 0 taken out\n# Bars\nb\t4\t5\t6\t0\nx\n#? 1 2 3\n#\n# the end";
    Book remarks = read(own);
    const std::string head = written(Book{}), as = "a\t1.000\t2.000\t3.000\t0.00000\n", bs = "b\t4.000\t5.000\t6.000\t0.00000\n", tail = "#\n# the end\n#? x\n#? 1 2 3\n";
    check("places: remarks of the player stay above their places", written(remarks) == head + "# my own remark\n" + as + "#1 2 3 0 taken out\n# Bars\n" + bs + tail, written(remarks));
    check("places: written again the same, with one head", written(read(written(remarks))) == written(remarks) && read(head).remarks.empty());
    remarks.places.push_back({"c", {7, 8, 9}, 0.f});
    check("places: a new place comes behind them", written(remarks).find("# the end\nc\t7.000") != std::string::npos, written(remarks));
    forget(remarks, 2), forget(remarks, 0);
    check("places: a forgotten place leaves its remarks", written(remarks) == head + "# my own remark\n#1 2 3 0 taken out\n# Bars\n" + bs + tail, written(remarks));
    forget(remarks, 1), forget(remarks, 0);
    check("places: also when it was the last one", remarks.places.empty() && written(remarks) == head + "# my own remark\n#1 2 3 0 taken out\n# Bars\n" + tail, written(remarks));

    std::string many;
    for (int i = 0; i < 1500; ++i) many += "1 2 3 0\n";
    const Book full = read(many);
    check("places: more than the limit in a file are all kept", full.places.size() == 1500 && full.places.back().name == "Position 1500" && kMost == 1000);

    const std::vector<Place> have = {{"Position 1", {}, 0}, {"Home", {}, 0}, {"Home 2", {}, 0}, {"Position 3", {}, 0}};
    check("names: without a wish the first free number", freeName(have, "") == "Position 2" && freeName(have, "  ") == "Position 2");
    check("names: a wish that is free stays", freeName(have, " Beach ") == "Beach");
    check("names: a wish that is taken gets a number", freeName(have, "Home") == "Home 3" && freeName(have, "Position 1") == "Position 1 2");

    check("heading: whole turns", close(wholeTurn(-0.5f), 5.78319f) && close(wholeTurn(7.f), 0.71681f) && wholeTurn(6.28318531f) < 0.001f && wholeTurn(-1e-9f) < 6.2832f);
}

// ---- Weather names ---------------------------------------------------------------------------------------------------
void weatherNames() {
    using namespace vinco::skies;
    const std::pair<const char*, Sky> table[] = {
        {"", UNKNOWN}, {"something", UNKNOWN},
        {"am_hurricane_su", HURRICANE}, {"am_sandstorm_su", SAND},  // before "storm"
        {"tropical", STORM}, {"thunder_lightning", STORM}, {"thunder_storm", STORM}, {"storm_rain", STORM}, {"lightning", STORM},
        {"hail", HAIL}, {"hail_shower", HAIL}, {"heavyrain", HEAVY}, {"heavyshowera", HEAVY}, {"heavyshowerb", HEAVY},
        {"shower_mixedh", RAIN}, {"shower_thick", RAIN}, {"shower_clear", SUNSHOWER}, {"shower_thin", SUNSHOWER}, {"shower_mixed", SUNSHOWER}, {"shower_mixed_su", SUNSHOWER},
        {"drizzle", DRIZZLE}, {"rain", RAIN}, {"am_shower_w", RAIN}, {"veryfoggy", FOG}, {"seafog", FOG}, {"patchymist", FOG}, {"veryhaze", HAZE},
        {"mixedh", PARTLY}, {"am_scattered_clouds_su", PARTLY}, {"convection", PARTLY}, {"overcastdark", CLOUDY}, {"cloudy", CLOUDY},
        {"sunny", CLEAR}, {"clear", CLEAR}, {"highpressure", CLEAR}, {"clear_foggy", FOG}, {"sunny_haze", HAZE}};
    for (const auto& [name, want] : table) check(std::string("sky: \"") + name + "\"", skyNamed(name) == want, std::to_string(skyNamed(name)));

    check("change: none", Change{5, 0, 0.8f}.seen() == 5 && Change{5, 0, 0.8f}.coming() == 0 && !Change{5, 5, 1.f}.done());
    check("change: at first the old one, with the new one coming", Change{5, 7, 0.49f}.seen() == 5 && Change{5, 7, 0.49f}.coming() == 7);
    check("change: from half way on the new one", Change{5, 7, 0.5f}.seen() == 7 && Change{5, 7, 0.5f}.coming() == 0 && !Change{5, 7, 0.5f}.done());
    check("change: done but not swapped yet", Change{5, 7, 1.f}.seen() == 7 && Change{5, 7, 1.f}.done());
    struct Row { Sky named; float rain; bool night; Sky sky; Falls how; };
    const Row rows[] = {{CLEAR, 0.f, false, CLEAR, Falls::AsNamed}, {CLEAR, 0.3f, false, SUNSHOWER, Falls::Unnamed}, {CLEAR, 0.3f, true, RAIN, Falls::Unnamed}, {CLOUDY, 0.3f, false, RAIN, Falls::Unnamed},
        {CLOUDY, 0.6f, false, HEAVY, Falls::Unnamed}, {CLOUDY, 0.03f, false, CLOUDY, Falls::AsNamed}, {RAIN, 0.f, false, CLOUDY, Falls::DrySpell}, {SUNSHOWER, 0.f, false, PARTLY, Falls::DrySpell},
        {HEAVY, 0.f, false, CLOUDY, Falls::DrySpell}, {RAIN, 0.35f, false, RAIN, Falls::AsNamed}, {RAIN, 1.f, false, HEAVY, Falls::AsNamed}, {HEAVY, 0.3f, false, RAIN, Falls::AsNamed},
        {HEAVY, 0.8f, false, HEAVY, Falls::AsNamed}, {STORM, 0.f, false, STORM, Falls::AsNamed}, {STORM, 1.f, false, STORM, Falls::AsNamed}, {HAIL, 0.6f, false, HAIL, Falls::AsNamed}};
    for (const Row& r : rows) {
        const Fall f = withRain(r.named, r.rain, r.night);
        check("rain " + std::to_string(r.rain) + " under sky " + std::to_string(r.named), f.sky == r.sky && f.how == r.how, std::to_string(f.sky));
    }
}

// ---- Lent protection -------------------------------------------------------------------------------------------------
struct Body { bool whole = false, still = false, there = true, ghost = false, unseen = false, unhurt = false; int proofs = 0; bool ignored = false; };
struct Pretended {
    vinco::Guards now{};
    bool holds = false, reached = true;
    bool flies = false, hides = false;        // the rows that make a ghost of you and hide you
    bool canGoOn = true, knowsYou = true, ignores = false;
    std::string done;
    Body body[3];
    int player = 1;
};
struct PretendedWorld {
    Pretended* p = nullptr;
    Body& of(const Entity& e) { return p->body[e.a]; }
    bool there(const Entity& e) { return of(e).there; }
    vinco::Guards guards() { return p->now; }
    void setGuards(const vinco::Guards& g) { p->now = g, p->body[p->player].whole = g.god; }
    void whole(const Entity& e, bool on) { of(e).whole = on; }
    void still(const Entity& e, bool on) { of(e).still = on; }
    bool wantsStill(const Entity&) { return p->holds; }
    bool reached() const { return p->reached; }
    void leave(const vinco::Left& l) { vinco::leftbehind::leave(l); }
    bool wantsWhole(const Entity&) { return p->now.god; }
    bool wantsGhost(const Entity&) { return p->flies; }
    bool wantsUnseen(const Entity&) { return p->hides; }
    void solid(const Entity& e) { of(e).ghost = false; }
    void seen(const Entity& e, bool on) { of(e).unseen = !on; }
    void proofs(const Entity& e, int mask) { of(e).proofs = mask; }
    void hurts(const Entity& e) { of(e).unhurt = false; }
    void noticed(const Entity& e) { of(e).ignored = p->ignores; }
    bool goOn(const Entity&, const Vector3& to) { return p->done += "on to " + std::to_string(static_cast<int>(to.x)) + ";", p->canGoOn; }
    void settle(const Entity&) { p->done += "settled;"; }
    void takeAway(const Entity& e) { of(e).there = false; }
    bool takeUp(const Entity&) { return p->knowsYou && (p->done += "taken up;", true); }
};
using Guard = vinco::BorrowedGuard<PretendedWorld>;
void lent() {
    for (const bool god : {false, true})
        for (const bool holds : {false, true}) {
            const std::string how = std::string(" (god mode ") + (god ? "on" : "off") + ", freeze " + (holds ? "on)" : "off)");
            Pretended p;
            p.now.god = god, p.holds = holds;
            Guard g(PretendedWorld{&p});
            g.protect(thing(1)), g.hold(thing(1), true);
            check("lent: protected and held" + how, p.body[1].whole && p.body[1].still);
            g.hold(thing(1), false);
            check("lent: let go in between only when no switch holds" + how, p.body[1].still == holds && p.body[1].whole);
            g.hold(thing(1), true), g.giveBack();
            check("lent: given back as the switches say" + how, p.body[1].whole == god && p.body[1].still == holds);
        }
    {
        Pretended p;
        Guard g(PretendedWorld{&p});
        g.protect(thing(1)), p.now.god = true, g.giveBack();
        check("lent: a switch flipped meanwhile counts", p.body[1].whole);
        p.body[1].whole = false, g.giveBack();
        check("lent: a second giving back does nothing", !p.body[1].whole);
    }
    {
        Pretended p;
        Guard g(PretendedWorld{&p});
        g.protect(thing(1)), g.hold(thing(1), true), g.protect(thing(2));
        check("lent: another body: the first is free again", !p.body[1].whole && !p.body[1].still && p.body[2].whole);
        p.body[2].there = false, g.giveBack();
        check("lent: one that is gone is left alone", p.body[2].whole);
    }
    {
        Pretended p;
        p.now = {true, true, true};
        Guard g(PretendedWorld{&p});
        g.expose();
        check("lent: exposed: every switch is off", p.now == vinco::Guards{} && g.exposed());
        p.now = {}, g.expose();
        g.protect(thing(1)), g.protect(thing(2));
        check("lent: another body does not end that", g.exposed() && p.now == vinco::Guards{});
        g.giveBack();
        check("lent: exposed twice, given back once: all as before", p.now == vinco::Guards{true, true, true} && !g.exposed() && p.body[2].whole);
    }
    {
        Pretended p;
        p.now = {false, true, false};
        Guard g(PretendedWorld{&p});
        g.expose(), g.giveBack();
        check("lent: what was off stays off", p.now == vinco::Guards{false, true, false} && !p.body[1].whole);
    }
}

// The menu is unloaded while something is lent: the game cannot be called any more. The next menu gives it back.
void afterReload() {
    namespace left = vinco::leftbehind;
    SetEnvironmentVariableW(left::kNote, nullptr);
    check("reload: nothing lent, nothing left", left::take().empty());
    for (const bool god : {false, true}) {
        Pretended p;
        {
            Guard tour(PretendedWorld{&p}), arrival(PretendedWorld{&p}), idle(PretendedWorld{&p});
            tour.protect(thing(1)), tour.hold(thing(1), true), arrival.hold(thing(2), true);
            p.reached = false;
            tour.giveBack(), arrival.giveBack(), idle.giveBack(), tour.giveBack();
        }
        const std::string how = god ? " (god mode on)" : " (god mode off)";
        check("reload: the old menu could change nothing" + how, p.body[1].whole && p.body[1].still && p.body[2].still);
        p.reached = true;
        std::vector<vinco::Left> all = left::take();
        if (!check("reload: the next menu knows both" + how, all.size() == 2 && all[0].who == thing(1) && all[0].whole && all[0].still && all[1].who == thing(2) && !all[1].whole && all[1].still)) return;
        check("reload: once only" + how, left::take().empty());
        PretendedWorld w{&p};
        check("reload: held until the ground is there" + how, !giveLeftBack(w, all[0], false, false) && !giveLeftBack(w, all[1], false, true) && p.body[1].still && p.body[2].still && p.body[1].whole);
        check("reload: let go, protected until the switches are back" + how, !giveLeftBack(w, all[0], true, false) && giveLeftBack(w, all[1], true, false) && !p.body[1].still && !p.body[2].still && p.body[1].whole);
        p.now.god = god;
        check("reload: then as the switches say" + how, giveLeftBack(w, all[0], true, true) && p.body[1].whole == god);
    }
    Pretended p;
    PretendedWorld w{&p};
    p.body[1] = {true, true, false};
    vinco::Left gone{thing(1), true, true};
    check("reload: one that is gone is left alone", giveLeftBack(w, gone, false, false) && p.body[1].whole && p.body[1].still);

    const vinco::Left large{Entity{0xFFFFFFFFFFFFFFFFull, 0x8000000000000001ull}, true, false};
    check("reload: whole handles", left::leave(large) && left::take()[0].who == large.who);
    SetEnvironmentVariableW(left::kNote, L"rubbish;1 1 1;0 0 1 1;5 1 0 0;5 1 0 1;6 1 1");
    const std::vector<vinco::Left> read = left::take();
    check("reload: what is no line of ours is left out", read.size() == 1 && read[0].who == thing(5) && read[0].still && !read[0].whole);
    int room = 0;
    while (room < 1000 && left::leave(large)) ++room;
    check("reload: a full note refuses and stays good", room > 10 && room < 1000 && left::take().size() == static_cast<size_t>(room), std::to_string(room));
}

// What a menu had in the middle of something: no-clip, a teleport, the free camera, helpers of its own, rows, mods.
vinco::Left left(const Entity& who) {
    vinco::Left l;
    l.who = who;
    return l;
}
void heldInTheMiddle() {
    namespace note = vinco::leftbehind;
    SetEnvironmentVariableW(note::kNote, nullptr);
    vinco::Left all = left(thing(1));
    all.whole = all.still = all.ghost = all.unseen = all.onward = all.away = all.own = all.row = all.unhurt = all.ignored = true;
    all.proofs = 0xFFFFFFFFll, all.goal = {-9389.25f, 2480.5f, 12.f, 0.f};
    note::leave(all);
    const std::vector<vinco::Left> read = note::take();
    check("held: the note keeps everything", read.size() == 1 && read[0].whole && read[0].still && read[0].ghost && read[0].unseen && read[0].onward && read[0].away && read[0].own && read[0].row &&
                                                 read[0].unhurt && read[0].ignored && read[0].proofs == 0xFFFFFFFFll && close(read[0].goal.x, -9389.25f) && close(read[0].goal.y, 2480.5f) && read[0].goal.z == 12.f);
    note::leave(left(thing(1)));
    check("held: nothing to say, nothing noted", note::take().empty());
    for (int bit = 0; bit < 8; ++bit) {
        vinco::Left one = left(thing(1));
        bool* const of[] = {&one.ghost, &one.unseen, &one.onward, &one.away, &one.own, &one.row, &one.unhurt, &one.ignored};
        *of[bit] = true, one.still = true;
        note::leave(one);
        const std::vector<vinco::Left> back = note::take();
        const bool got[] = {back.at(0).ghost, back.at(0).unseen, back.at(0).onward, back.at(0).away, back.at(0).own, back.at(0).row, back.at(0).unhurt, back.at(0).ignored};
        bool alone = true;
        for (int i = 0; i < 8; ++i) alone = alone && got[i] == (i == bit);
        check("held: each mark for itself, no. " + std::to_string(bit), alone && back[0].proofs == -1);
    }
    SetEnvironmentVariableW(note::kNote, L"5 1 0 1;6 1 1 0 3;7 1 0 0 1 -1 0.00 0.00 0.00;");
    const std::vector<vinco::Left> older = note::take();
    check("held: the lines of older menus are read, half a line is not", older.size() == 2 && older[0].who == thing(5) && older[0].still && older[1].who == thing(7) && older[1].ghost);

    // No-clip, with its row on again after the reload or not
    for (const bool again : {false, true}) {
        Pretended p;
        PretendedWorld w{&p};
        p.body[1].still = p.body[1].ghost = true;
        vinco::Left l = left(thing(1));
        l.still = l.ghost = l.row = true;
        check("held: no-clip waits for the ground", !giveLeftBack(w, l, false, true) && p.body[1].still && p.body[1].ghost);
        check("held: no-clip waits for the switches", !giveLeftBack(w, l, true, false) && p.body[1].still && p.body[1].ghost);
        p.flies = p.holds = again;
        check(again ? "held: no-clip that is on again goes on" : "held: no-clip: solid, free and put on the ground",
              giveLeftBack(w, l, true, true) && p.body[1].still == again && p.body[1].ghost == again && p.done == (again ? "" : "settled;"), p.done);
    }
    // A teleport on its way
    {
        Pretended p;
        PretendedWorld w{&p};
        p.body[1].still = p.body[1].ghost = true;
        vinco::Left l = left(thing(1));
        l.still = l.onward = l.ghost = true, l.goal = {7, 8, 9, 0};
        check("held: a teleport goes on at once, and is not let go up there", giveLeftBack(w, l, false, false) && p.done == "on to 7;" && p.body[1].still && !p.body[1].ghost, p.done);
        l.still = l.onward = l.ghost = true, p.body[1].ghost = true, p.canGoOn = false, p.done.clear();
        check("held: it cannot go on: he waits for the ground", !giveLeftBack(w, l, false, false) && p.body[1].still);
        check("held: and is free then", giveLeftBack(w, l, true, false) && !p.body[1].still && !p.body[1].ghost && p.done == "on to 7;on to 7;settled;");
        p.done.clear(), p.body[1].still = true;
        l = left(thing(1)), l.still = l.onward = true, l.goal = {7, 8, 9, 0};
        check("held: a teleport cannot go on at the first look: he stays up there", !giveLeftBack(w, l, false, true) && p.body[1].still && l.onward);
        p.canGoOn = true;
        check("held: it is tried again at the next", giveLeftBack(w, l, false, true) && p.done == "on to 7;on to 7;" && p.body[1].still);
        p.done.clear(), p.canGoOn = false;
        l = left(thing(1)), l.still = l.onward = true, l.goal = {7, 8, 9, 0};
        check("held: it never can: he is let go and put on the ground", giveLeftBack(w, l, true, true) && p.done == "on to 7;settled;" && !p.body[1].still);
    }
    // The police or everybody else ignored him
    for (const bool on : {false, true}) {
        Pretended p;
        PretendedWorld w{&p};
        p.body[1].ignored = true, p.ignores = on;
        vinco::Left l = left(thing(1));
        l.ignored = true;
        check("held: ignored until the switches are back", !giveLeftBack(w, l, true, false) && p.body[1].ignored);
        check(on ? "held: ignored: the row is on again" : "held: ignored: noticed again", giveLeftBack(w, l, false, true) && p.body[1].ignored == on);
        p.body[1].there = false, p.body[1].ignored = true, p.ignores = false, l.ignored = true;
        check("held: ignored: he is gone, but the game keeps it with the player", !giveLeftBack(w, l, true, false) && giveLeftBack(w, l, true, true) && !p.body[1].ignored);
    }
    // Rows that were not saved leave nothing on the body; those that are on stay
    for (const bool on : {false, true}) {
        Pretended p;
        PretendedWorld w{&p};
        p.body[1] = {true, true, true, false, true, true, 0xFF};
        vinco::Left l = left(thing(1));
        l.whole = l.still = l.unseen = l.unhurt = l.row = true, l.proofs = 3;
        p.now.god = p.holds = p.hides = on;
        check("held: marks and damage are as before at once", !giveLeftBack(w, l, false, false) && p.body[1].proofs == 3 && !p.body[1].unhurt && p.body[1].whole && p.body[1].unseen);
        p.body[1].proofs = 0xFF;  // the row did it again
        check(on ? "held: rows that are on again" : "held: rows that are not", giveLeftBack(w, l, true, true) && p.body[1].whole == on && p.body[1].still == on && p.body[1].unseen == on && p.body[1].proofs == 0xFF);
    }
    {
        Pretended p;
        PretendedWorld w{&p};
        vinco::Left helper = left(thing(2)), own = left(thing(1));
        helper.away = helper.still = own.own = true, p.knowsYou = false;
        check("held: a helper goes", giveLeftBack(w, helper, false, false) && !p.body[2].there);
        check("held: your own person waits until you are there", !giveLeftBack(w, own, true, true) && p.done.empty());
        p.knowsYou = true;
        check("held: and is taken up then", giveLeftBack(w, own, false, false) && p.done == "taken up;");
    }
    note::takeCamera(), note::leaveCamera();
    check("held: a camera is noted once", note::takeCamera() && !note::takeCamera());
    note::takeTime(), note::leaveTime();
    check("held: another pace of the world as well, and it is no camera", !note::takeCamera() && note::takeTime() && !note::takeTime());

    // What mods hold
    note::Tally mods;
    const auto yes = [](const Entity&) { return true; };
    const auto no = [](const Entity&) { return false; };
    constexpr uint64_t kStill = 0x294E68AB82610485ull, kSolid = 0xF6BAC47309907DF6ull, kWhole = 0x3BD903475A3C78C9ull, kSeen = 0x37B27ED0E86B4B03ull;
    check("mods: only four natives matter", note::Tally::concerns(kStill) && note::Tally::concerns(kSolid) && note::Tally::concerns(kWhole) && note::Tally::concerns(kSeen) && !note::Tally::concerns(1));
    mods.told(thing(1), kStill, false, yes, yes), mods.told(thing(1), kSolid, true, yes, yes), mods.told(thing(1), kSeen, true, yes, yes), mods.told(thing(2), kStill, true, no, yes);
    check("mods: giving free and things that are nobody count nothing", mods.all().empty());
    mods.told(thing(1), kStill, true, yes, yes), mods.told(thing(1), kSolid, false, no, yes), mods.told(thing(1), kWhole, true, no, yes), mods.told(thing(1), kSeen, false, no, yes);
    const vinco::Left held = mods.of(thing(1));
    check("mods: held, without collision, protected, hidden: one entry", mods.all().size() == 1 && held.still && held.ghost && held.whole && held.unseen && !mods.of(thing(2)).any());
    mods.told(thing(1), kStill, false, no, yes), mods.told(thing(1), kSolid, true, no, yes), mods.told(thing(1), kWhole, false, no, yes);
    check("mods: taken back one by one", mods.of(thing(1)).unseen && !mods.of(thing(1)).still && !mods.of(thing(1)).ghost && !mods.of(thing(1)).whole);
    mods.told(thing(1), kSeen, true, no, yes);
    check("mods: all taken back", mods.all().empty());
    for (uint64_t i = 1; i <= 200; ++i) mods.told(thing(i), kStill, true, yes, yes);
    check("mods: no more than the note has room for", mods.all().size() == note::Tally::kMost);
    check("mods: the world goes at its own pace", !mods.otherPace());
    mods.paced(0.f);
    check("mods: one has stopped it", mods.otherPace());
    mods.paced(0.25f), mods.paced(1.f);
    check("mods: and given it back", !mods.otherPace());
    mods.told(thing(300), kStill, true, yes, no);
    check("mods: those that are gone make room", mods.all().size() == 1 && mods.of(thing(300)).still);
}

// ---- Places on screen and map ----------------------------------------------------------------------------------------
struct Mod { std::string folder; };
void sums() {
    using namespace vinco;
    check("screen: the middle", judgedPlace(true, 0.5f, 0.25f).seen && judgedPlace(true, 0.5f, 0.25f).y == 0.25f);
    check("screen: the game says no", !judgedPlace(false, 0.5f, 0.5f));
    check("screen: a little outside is still seen", judgedPlace(true, -0.05f, 1.05f) && judgedPlace(true, 1.05f, -0.05f));
    check("screen: more is not", !judgedPlace(true, -0.051f, 0.5f) && !judgedPlace(true, 0.5f, 1.051f) && !judgedPlace(true, 1.06f, 0.5f) && !judgedPlace(true, 0.5f, -0.06f));
    check("screen: no number is not", !judgedPlace(true, kNan, 0.5f) && !judgedPlace(true, 0.5f, kInf) && !judgedPlace(true, -kInf, 0.5f));
    check("map: the height does not count", mapDistance({0, 0, 0}, {3, 4, 500}) == 5.f && mapDistance({3, 4, -9}, {0, 0, 9}) == 5.f);
    check("map: finite", finite({1, 2, 3}) && !finite({kNan, 0, 0}) && !finite({0, kInf, 0}) && !finite({0, 0, -kInf}));

    std::vector<std::unique_ptr<Mod>> mods;
    check("mods: an empty list", modNumberIn(mods, "a") == SIZE_MAX);
    for (const char* n : {"crew", "prison", "crew"}) mods.push_back(std::make_unique<Mod>(Mod{n}));
    check("mods: the first with that folder", modNumberIn(mods, "crew") == 0 && modNumberIn(mods, std::string("prison")) == 1);
    check("mods: the whole name", modNumberIn(mods, "pris") == SIZE_MAX && modNumberIn(mods, "Crew") == SIZE_MAX && modNumberIn(mods, "") == SIZE_MAX);
}

// ---- The game's code that the wallet calls ----------------------------------------------------------------------------
void walletTable() {
    using namespace vhwallet;
    for (const CodeStretch& s : kWalletCode) {
        bool good = s.length <= kLongestStretch && walletCode(s.rva) == &s;
        for (const Distance& d : s.moving) good = good && (!d.at || d.at + 4 <= s.length);
        check(std::string("code: the row \"") + s.name + "\" holds together", good);
    }

    // "pay in", the whole of it: its first bytes from the table, then its last two
    const vinco::image::Code& payIn = vinco::image::rowOf(0x011FC930)->build[0].first;
    std::vector<uint8_t> memory(payIn.byte, payIn.byte + payIn.size);
    memory.insert(memory.end(), {0x02, 0xC3});
    bool readable = true;
    const auto read = [&](uint64_t, uint8_t* out, size_t bytes) { return readable && bytes == memory.size() && (std::memcpy(out, memory.data(), bytes), true); };
    const auto right = [&] { return walletCodeRight(0x011FC930, read); };
    check("code: as it should be", right());
    memory[6] ^= 1;
    check("code: a jump of another length is allowed", right());
    memory[6] ^= 1, memory[12] ^= 1;
    check("code: a value elsewhere than the menu reads it is not", !right());
    memory[12] ^= 1, memory[0] = 0xE9;
    check("code: another first byte is not", !right());
    memory[0] = 0x4D, memory[17] = 0xCC;
    check("code: another last byte is not", !right());
    memory[17] = 0xC3, readable = false;
    check("code: what cannot be read is not", !right());
    readable = true;
    check("code: a place without a row is never right", !walletCodeRight(0x1234, [](uint64_t, uint8_t*, size_t) { return true; }));

    char* path = nullptr;
    size_t length = 0;
    FILE* game = nullptr;
    if (_dupenv_s(&path, &length, "VINCO_GAME_EXE") || !path || fopen_s(&game, path, "rb") || !game) {
        std::puts("not run: the table against the game's file (VINCO_GAME_EXE names none that can be read)");
        std::free(path);
        return;
    }
    std::free(path);
    // Which part of the file holds which part of the image: the section table of the format of all Windows programs.
    uint8_t head[4096] = {};
    const bool whole = std::fread(head, 1, sizeof head, game) == sizeof head;
    uint32_t pe = 0, stamp = 0;
    std::memcpy(&pe, head + 0x3C, 4);
    if (check("game file: its head is there", whole && pe < 1024 && head[pe] == 'P')) {
        std::memcpy(&stamp, head + pe + 8, 4);
        check("game file: it is the build of the table", stamp == 1794606036u, std::to_string(stamp));
        uint16_t sections = 0, optional = 0;
        std::memcpy(&sections, head + pe + 6, 2), std::memcpy(&optional, head + pe + 20, 2);
        const auto fromFile = [&](uint64_t rva, uint8_t* out, size_t bytes) {
            for (size_t i = 0; i < sections && pe + 24 + optional + (i + 1) * 40 <= sizeof head; ++i) {
                uint32_t v[4];  // size in memory, place in memory, size in the file, place in the file
                std::memcpy(v, head + pe + 24 + optional + i * 40 + 8, sizeof v);
                if (rva < v[1] || rva + bytes > static_cast<uint64_t>(v[1]) + v[2]) continue;
                return _fseeki64(game, static_cast<long long>(rva - v[1] + v[3]), SEEK_SET) == 0 && std::fread(out, 1, bytes, game) == bytes;
            }
            return false;
        };
        for (const CodeStretch& s : kWalletCode) check(std::string("game file: \"") + s.name + "\" is where the table says", walletCodeRight(s.rva, fromFile));
    }
    std::fclose(game);
}

// ---- The source: what only the menu itself can do wrong ---------------------------------------------------------------
std::string textOf(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), {});
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}
std::string bodyOf(const std::string& text, const std::string& head) {
    const size_t from = text.find("\n" + head), to = from == std::string::npos ? from : text.find("\n}", from);
    return to == std::string::npos ? std::string() : text.substr(from, to - from);
}
void source(const std::string& root) {
    const std::string menu = textOf(root + "/menu/menu.cpp"), studio = textOf(root + "/menu/character_studio.inc");
    const auto has = [](const std::string& text, const char* what) { return text.find(what) != std::string::npos; };
    check("source: the studio's hint asks as its row does", has(bodyOf(studio, "float drawOther() {"), "= aimedPerson(true);") && !has(studio, "g_aims") && has(bodyOf(menu, "void becomeAimed() {"), "= aimedPerson(true);"));
    const std::string end = bodyOf(menu, "void shutdownMenuPlugin() {"), stop = bodyOf(menu, "extern \"C\" __declspec(dllexport) void vincoStop(void) {");
    check("source: the end gives back or leaves a note", has(end, "\n    arrivalOver();") && has(end, "\n    keepLeftBehind();") && has(end, "vhrt::shutdown();"));
    check("source: vincoStop says first that natives are over", !stop.empty() && stop.find("g_gameOutOfReach = true;") < stop.find("shutdownMenuPlugin()"));
    check("source: the next menu reads the note and goes through it", has(bodyOf(menu, "void scriptMainImpl() {"), "\n    takeLeftBehind();") && has(bodyOf(menu, "void scriptMainImpl() {"), "tickLeftBehind(!g_restorePending)"));
    // In a reload the game cannot be asked any more, so everything that holds somebody between two ticks has to be in this one list.
    const std::string leaving = textOf(root + "/menu/leaving.inc"), now = bodyOf(leaving, "std::vector<vinco::Left> heldNow() {"), test = textOf(root + "/menu/release_test.inc");
    check("source: the end first collects what is held", has(end, "\n    leaveWhatIsHeld();") && end.find("leaveWhatIsHeld();") < end.find("vhrt::shutdown();"));
    for (const char* part : {"g_wish.you.rooted", "g_wish.you.unharmed", "g_wish.you.unseen", "g_noclipHeld", "g_proofsSaved", "g_vehGodApplied", "g_vehInvisApplied", "g_aiFrozenPeds", "g_aiFrozenCars",
                             "moving::held()", "viewing::held()", "body::ownPerson()", "fleet::helpers()", "dresser::helpers()", "istudio::g_ent", "g_rm.glass", "g_modsHeld", "vhrt::heldBy(all"})
        check(std::string("source: held at the end: ") + part, has(now, part));
    for (const char* part : {"viewing::freeCameraHandle()", "viewing::wideViewHandle()", "host::cameraTaken()", "g_wish.clock.pace", "g_modsHeld.otherPace()", "autodrive::held()", "vhrt::g_on"})
        check(std::string("source: looked at at the end: ") + part, has(bodyOf(leaving, "void leaveWhatIsHeld() {"), part));
    check("source: whoever ignores you is in that list", has(now, "you.ignored = g_wish.law.blindPolice || g_wish.law.blindPeople;"));
    check("source: nothing in that list calls the game", !has(now, "::GET_") && !has(now, "::IS_") && !has(now, "me()") && !has(now, "mover()") && !has(now, "myVehicle()"));
    check("source: the release test gives you back", has(bodyOf(test, "void heldBy("), "l.whole = l.unseen = true;") && has(bodyOf(test, "void heldBy("), "l.still = l.onward = true"));
    check("source: the ghost's switches are not saved as yours", has(bodyOf(menu, "std::string settingsText(size_t& rows) {"), "savedValue(page, item)") && has(bodyOf(menu, "int savedValue("), "return rowValue(item);") &&
              has(menu, "int rowValue(const MenuRow& item) { return item.onOff.at ? (yourSwitch(item.onOff.at)"));
    check("source: a row a mod gives back right after the start reaches the settings file",
          has(bodyOf(textOf(root + "/menu/platform_pages.inc"), "    bool runRow("), "if (early && settingsNumber() != before) g_keepClock.owe();"));
    check("source: a row a mod switched on is not saved as yours",
          has(bodyOf(menu, "bool yourSwitch(const bool* at) {"), "if (hiddenByMod(at)) return false;"));
    check("source: no mod starts before the saved rows are back: it would give a row back too early, and the file would switch it on again",
          textOf(root + "/menu/platform_pages.inc").find("const bool waits = vhsaves::wait() || (!g_luaLoaded && g_restorePending);") != std::string::npos);
    // That no comment around the money names another project: tests/other_names_test.py, for menu.cpp, menu/game and the tables of the wallet.
    const std::string ledger = textOf(root + "/menu/game/ledger.cpp");
    check("source: the wallet's pay-out is the ledger's alone, and looks at the game's code first",
          has(bodyOf(ledger, "Result payOut("), "code.look({kPayOut.id, kPayOutInside})") && !has(menu, "kPayOut") && has(menu, "vinco::ledger::wallet("));
}

}  // namespace

int main(int argc, char** argv) {
    aim();
    aimGone();
    savedPlaces();
    weatherNames();
    lent();
    afterReload();
    heldInTheMiddle();
    sums();
    walletTable();
    if (argc > 1) source(argv[1]);
    else std::puts("not run: the look at the source (its folder is the argument)");
    return vtest::finish("worldhelperstest");
}
