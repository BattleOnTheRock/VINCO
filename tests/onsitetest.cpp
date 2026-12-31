// What the studios decide at a place of the game (menu/onsite_core.h): which way a place has, when the offer stands, the bill and its purse,
// what is paid back, leaving, the note for the next menu and the change of windows. No game.
#include "../menu/onsite_core.h"
#include "../menu/studio_clear.h"

#include <cstdio>
#include <fstream>
#include <map>

using namespace onsite;
static int g_bad = 0, g_all = 0;
static void check(const char* what, bool ok) {
    ++g_all;
    if (!ok) ++g_bad, std::printf("FAIL %s\n", what);
}

int main(int argc, char** argv) {
    // The studio's camera and what stands in its way.
    {
        using studioclear::clearView;
        int asked = 0;
        const auto open = clearView(9.f, 6.2f, true, [&](float, float) { ++asked; return 6.55f; });
        check("nothing there: the view as wanted, one look", open.pitch == 9.f && open.dist == 6.2f && asked == 1);
        const auto wall = clearView(9.f, 6.2f, true, [](float, float) { return 6.0f; });
        check("a wall just before it: a little nearer", wall.pitch == 9.f && wall.dist > 5.6f && wall.dist < 5.7f);
        const auto van = clearView(9.f, 6.2f, true, [](float, float p) { return p < 30.f ? 3.4f : 6.55f; });
        check("a van before the car: over it, as far away as wanted", van.pitch == 33.f && van.dist == 6.2f);
        const auto garage = clearView(9.f, 6.2f, true, [](float, float p) { return p < 20.f ? 4.0f : 2.0f; });
        check("a narrow garage: where the most room is", garage.pitch == 9.f && garage.dist > 3.6f && garage.dist < 3.7f);
        const auto shut = clearView(9.f, 6.2f, true, [](float, float) { return 0.5f; });
        const auto box = [](float turn, float p) { return turn > -40.f && p < 50.f ? 3.4f : 6.55f; };
        const auto round = clearView(9.f, 6.2f, true, box);
        check("something before it that leaves one side free: round it, not over it", round.pitch == 9.f && round.turn == -45.f && round.dist == 6.2f);
        const auto hand = clearView(9.f, 6.2f, false, box);
        check("a view turned by hand is not turned", hand.turn == 0.f && hand.pitch == 57.f);
        const auto tight = clearView(9.f, 6.2f, true, [](float turn, float p) { return turn == 0.f && p < 10.f ? 3.9f : 4.3f; });
        check("little more room is not worth the turn", tight.turn == 0.f && tight.pitch == 9.f);
        check("no room at all: never inside of the car itself, never over the top", shut.dist > 2.7f && shut.pitch <= 60.f);
    }

    // The way of a place.
    check("off stays off", wayNow(OFF, true) == OFF && wayNow(OFF, false) == OFF);
    check("instead is beside until it is proven", wayNow(INSTEAD, false) == BESIDE && wayNow(INSTEAD, true) == INSTEAD);
    check("a number of nowhere is held in", wayNow(-4, false) == OFF && wayNow(9, false) == BESIDE);

    // Places.
    Spot s;
    check("a clothes shop", spotOf("clothes|-203.5|398|7|Eris\r", &s) && s.place == WARDROBE && s.x == -203.5f && s.height && s.z == 7.f && s.name == "Eris");
    check("a repair shop without a height", spotOf("repair|1|2|-|A | B", &s) && s.place == WORKSHOP && !s.height && s.name == "A | B");
    check("everything else is no place of ours", !spotOf("hotel|1|2|3|X", &s) && !spotOf("# clothes|1|2|3|X", &s) && !spotOf("clothes|x|2|3|X", &s) && !spotOf("clothes|1|2", &s) && !spotOf("", &s));
    const std::vector<Spot> two = {{WARDROBE, 0, 0, 5, true, "a"}, {WARDROBE, 10, 0, 5, true, "b"}, {WORKSHOP, 0, 0, 0, false, "c"}};
    check("the closest one", spotAt(two, WARDROBE, 6, 0, 5) == 1 && spotAt(two, WARDROBE, 4, 0, 5) == 0);
    {
        Spot o;
        check("a pawn shop is another one", otherOf("pawn|1|2|3|Vice City Pawn", &o) && o.x == 1.f && o.name == "Vice City Pawn");
        check("clothes and a cash machine are not", !otherOf("clothes|1|2|3|Suburban", &o) && !otherOf("atm|1|2|3|A", &o) && !otherOf("", &o));
        const Spot shop{WARDROBE, 10, 0, 5, true, "clothes"};
        check("in the pawn shop next door", closerOther({{WARDROBE, 0, 0, 5, true, "pawn"}}, shop, 2, 0, 5));
        check("in the clothes shop", !closerOther({{WARDROBE, 0, 0, 5, true, "pawn"}}, shop, 8, 0, 5) && !closerOther({}, shop, 2, 0, 5));
        check("one on another floor does not count", !closerOther({{WARDROBE, 0, 0, 40, true, "pawn"}}, shop, 2, 0, 5));
    }
    check("of its own kind", spotAt(two, WORKSHOP, 1, 1, 90) == 2);
    check("not on another floor", spotAt(two, WARDROBE, 0, 0, 20) == -1);
    check("not out of reach, a little farther when it is offered already", spotAt(two, WARDROBE, 25, 0, 5) == -1 && spotAt(two, WARDROBE, 25, 0, 5, 3.f) == 1);
    check("inside a large shop, 26 m behind its door", spotAt({{WARDROBE, -179.2f, 409.6f, 6, true, "Eris"}}, WARDROBE, -203, 398, 7) == -1 && spotAt({{WARDROBE, -179.2f, 409.6f, 6, true, "Eris"}}, WARDROBE, -203, 398, 7, kIndoors) == 0);
    if (argc > 1) {  // the file that ships
        std::ifstream in(argv[1]);
        std::map<int, int> n;
        for (std::string line; std::getline(in, line);) if (spotOf(line, &s)) ++n[s.place];
        check("the file of places has both kinds", n[WARDROBE] > 50 && n[WORKSHOP] > 20);
    }

    // When.
    World w;
    w.there = true, w.mission = false;
    const auto no = [&](int place, bool open = false) { return *whyNot(place, w, open) != 0; };
    check("on foot: the wardrobe, not the workshop", !no(WARDROBE) && no(WORKSHOP));
    check("without word about a mission nothing opens", World{}.mission && *whyNot(WARDROBE, World{}, false));
    for (bool World::*one : {&World::loading, &World::dead, &World::scene, &World::paused, &World::mission, &World::wanted, &World::fighting, &World::screen}) {
        w.*one = true;
        check("one sign is enough, before and while it is open", no(WARDROBE) && no(WARDROBE, true));
        w.*one = false;
    }
    w.menu = true;
    check("the menu hides the offer and does not close ours", no(WARDROBE) && !no(WARDROBE, true));
    w.menu = false, w.car = w.road = true;
    check("in a car: the workshop, not the wardrobe", no(WARDROBE) && !no(WORKSHOP));
    w.stolen = true;
    check("not for a stolen one", no(WORKSHOP));
    w.stolen = false, w.moving = true;
    check("not on the move", no(WORKSHOP));
    w.moving = false, w.road = false;
    check("not for a boat or a plane", no(WORKSHOP));

    // The bill.
    for (int g = 0; g < 7; ++g) check("each group has a price", partPrice(g) > 0);
    check("an unknown group counts as the rest", partPrice(-1) == partPrice(6) && partPrice(99) == partPrice(6));
    check("a whole car costs the base only", repairPrice({}) == kRepairBase && repairPrice({1000.f, 1000.f, 1000.f, 0}) == kRepairBase);
    check("a wreck costs all of it", repairPrice({0.f, 1.f, 1.f, 0}) == kRepairBase + kRepairShare && repairPrice({-400.f, 1.f, 1.f, 0}) == kRepairBase + kRepairShare);
    check("both scales are the same", repairPrice({0.5f, 1.f, 1.f, 0}) == repairPrice({500.f, 1000.f, 1000.f, 0}));
    check("a tyre more, to full tens", repairPrice({1.f, 1.f, 1.f, 2}) == 250 && repairPrice({0.777f, 1.f, 1.f, 1}) % 10 == 0);
    check("no number charges nothing", repairPrice({std::nanf(""), 1.f, 1.f, 0}) == kRepairBase);
    check("a repair that did something", better({0.5f, 1.f, 1.f, 0}, {1.f, 1.f, 1.f, 0}) && better({1.f, 1.f, 1.f, 2}, {1.f, 1.f, 1.f, 0}));
    check("a repair that did nothing", !better({0.5f, 1.f, 1.f, 1}, {0.5f, 1.f, 1.f, 1}));
    check("the wallet first, whole", purseFor(500, 500, 9000) == WALLET);
    check("else the account, whole", purseFor(500, 499, 500) == ACCOUNT);
    check("never half of each", purseFor(500, 300, 300) == NO_PURSE);
    check("a balance that cannot be read pays nothing", purseFor(500, -1, -1) == NO_PURSE && purseFor(500, -1, 800) == ACCOUNT);
    check("nothing to pay, no purse", purseFor(0, 100, 100) == NO_PURSE);
    check("dollars", dollars(0) == "$0" && dollars(950) == "$950" && dollars(1800) == "$1,800" && dollars(1234567) == "$1,234,567" && dollars(-1800) == "-$1,800");

    // What did not stay on.
    {
        Receipts r;
        r.add({11, 1, 900, WALLET, "Mesh"}), r.add({12, 2, 1200, ACCOUNT, "Hood"}), r.add({13, 0, 150, WALLET, "No place"});
        std::map<uint32_t, int> on = {{11, 1}, {12, 0}, {13, -1}};
        const auto holds = [&](uint32_t item, int) { return on[item]; };
        auto gone = r.lost(holds);
        check("only what is gone comes back, to its purse", gone.size() == 1 && gone[0].item == 12 && gone[0].price == 1200 && gone[0].purse == ACCOUNT);
        check("and only once", r.lost(holds).empty() && r.size() == 2);
        r.replaced(1, 99), on[11] = 0;
        check("what you replaced yourself is not owed", r.lost(holds).empty() && r.size() == 1);
        r.add({14, 2, 100, WALLET, "A"}), r.add({15, 2, 100, WALLET, "B"});
        on[14] = 0, on[15] = 0;
        gone = r.lost(holds);
        check("two for one place: the later one counts", gone.size() == 1 && gone[0].item == 15);
    }

    // Leaving.
    {
        Leaving l;
        check("nothing unpaid: at once", l.ask(false, 100));
        check("unpaid: the first time it only says so", !l.ask(true, 1000));
        check("the second time it goes", l.ask(true, 3000));
        check("and asks anew afterwards", !l.ask(true, 3100));
        check("too late is a first time again", !l.ask(true, 10000));
        l.stay();
        check("something else in between is one as well", !l.ask(true, 10100));
    }

    // The note.
    {
        const Note n{0x1234567890ABCDEFull, 7, 0x1E4C5B339626C217ull, {0xFFFFFFFFu, 0x10u, 0xABCDEFu}};
        Note back;
        const std::string text = noteText(n);
        check("the note comes back", noteRead(text, &back) && back.a == n.a && back.b == n.b && back.model == n.model && back.parts == std::vector<uint32_t>{0x10u, 0xABCDEFu, 0xFFFFFFFFu});
        for (size_t cut = 0; cut < text.size(); ++cut) if (noteRead(text.substr(0, cut), &back)) check("half a note is none", false);
        check("one without parts or without a car is none", !noteRead(noteText({1, 2, 3, {}}), &back) && !noteRead(noteText({0, 0, 3, {5}}), &back) && !noteRead("", &back) && !noteRead("2 1 2 3 4 .", &back));
    }

    // Instead of the game's window.
    {
        using Do = Swap::Do;
        Swap a;
        check("nothing up, nothing done", a.look(false, true, 1000) == Do::nothing);
        check("it comes up: closed first", a.look(true, true, 1100) == Do::closeTheirs);
        check("as long as it is there ours waits, and it is closed once", a.look(true, true, 1200) == Do::nothing);
        check("gone: ours opens", a.look(false, true, 1300) == Do::openOurs && a.look(false, true, 1400) == Do::nothing);
        Swap m;
        check("in a mission it stays", m.look(true, false, 1000) == Do::nothing && m.look(true, true, 1100) == Do::nothing);
        m.look(false, true, 1200);
        check("the next one is ours again", m.look(true, true, 1300) == Do::closeTheirs);
        check("a mission in the middle: ours does not open", m.look(true, false, 1400) == Do::nothing && m.look(false, true, 1500) == Do::nothing);
        Swap f;
        f.look(false, true, 1);
        for (int i = 0; i < 2; ++i) {
            const uint64_t t = 10000ull * (i + 1);
            check("tried", f.look(true, true, t) == Do::closeTheirs);
            check("it does not close", f.look(true, true, t + 2600) == Do::nothing);
            f.look(false, true, t + 3000);
        }
        check("after two failures it is left alone", f.givenUp() && f.look(true, true, 90000) == Do::nothing);
    }
    std::printf("onsitetest: %s (%d checks)\n", g_bad ? "FAIL" : "PASS", g_all);
    return g_bad != 0;
}
