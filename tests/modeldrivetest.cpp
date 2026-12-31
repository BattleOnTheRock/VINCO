// How a car drives, kept for its model: the file, the sets, and what counts while you sit in a car (menu/model_drive_core.h). No game.
#include "../menu/model_drive_core.h"

#include <string>

#include "support/check.h"

using namespace vinco::modeldrive;

int main() {
    // ---- one line of the file
    const Line whole = readLine("0x1E4C5B339626C217|engine=5|control=2|grip=3|weight=1.5|top=25|name=Gauntlet Hellfire\r");
    check("a whole line", whole.is == Line::good && whole.kept.model == 0x1E4C5B339626C217ull && whole.kept.values == Values{{2, 2, 3, 2, 2}} && whole.kept.name == "Gauntlet Hellfire", whole.why);
    check("written back it is the same", writeLine(whole.kept) == "0x1E4C5B339626C217|engine=5|control=2|grip=3|weight=1.5|top=25|name=Gauntlet Hellfire", writeLine(whole.kept));
    for (int set = 0; set < kSets; ++set) {
        const Line again = readLine(writeLine({0x12, readySet(set), "a|b\nc", ""}));
        check(std::string("the set ") + kSetName[set] + " comes back out of the file", again.is == Line::good && again.kept.values == readySet(set) && again.kept.name == "a b c", again.why);
    }
    check("as the maker built it is normal", readySet(3).stock() && readySet(3) == Values{} && shown(readySet(3)).empty() && !readySet(0).stock());
    check("a model alone: all normal", readLine("0x12").is == Line::good && readLine("0x12").kept.values == Values{});
    for (const char* const bad : {"", "12|grip=2", "0x|grip=2", "0x0|grip=2", "0xZZ|grip=2", "grip=2", "0x11112222333344445|grip=2"}) check(std::string("no model, no line: ") + bad, readLine(bad).is == Line::refused);
    for (const char* const bad : {"grip=99", "grip=-3", "grip=nan", "grip=inf", "grip=-inf", "grip=", "grip", "grip=3x", "grip=1e40", "engine=3", "weight=0", "weight=1000000", "top=400", "control=7", "brakes=2", "=1"}) {
        const std::string text = std::string("0x12|engine=2|") + bad + "|name=Car";
        const Line l = readLine(text);
        const bool engine = std::string(bad).rfind("engine", 0) == 0;
        check(std::string("left out, the rest counts: ") + bad, l.is == Line::partly && !l.why.empty() && l.kept.values[grip] == 0 && l.kept.values[weight] == 0 && l.kept.values[top] == 0 && (engine || l.kept.values[power] == 1), l.why);
        check(std::string("... and the line is written back as it was: ") + bad, writeLine(l.kept) == text, writeLine(l.kept));
    }
    check("twice: the first one counts", readLine("0x12|grip=2|grip=3").kept.values[grip] == 2 && readLine("0x12|grip=2|grip=3").is == Line::partly);
    check("the words for it", shown(Values{{2, 0, kLoose, 2, 1}}) == "engine x5, grip x0.7, weight x1.5, top speed -50%", shown(Values{{2, 0, kLoose, 2, 1}}));
    check("an entry that is none is the normal one", clean(Values{{77, -1, 7, 4, 6}}) == Values{} && number(Values{{77, 0, 0, 0, 0}}, power) == 1.f);

    // ---- the list
    Models m;
    check("nothing kept", !m.find(1) && !m.forget(1) && !m.keep({0, {}, "", ""}));
    check("kept", m.keep({2, readySet(0), "Zebra", ""}) && m.keep({1, readySet(1), "Adder", ""}) && m.all().size() == 2 && m.all()[0].model == 1);
    check("kept anew takes the place of the old one", m.keep({2, readySet(2), "Zebra", ""}) && m.all().size() == 2 && m.find(2)->values == readySet(2));
    check("each to be taken away", m.forget(1) && !m.find(1) && m.find(2));
    Models full;
    for (uint64_t n = 1; n <= Models::kMost; ++n) full.keep({n, {}, "", ""});
    check("a full list takes no more, but changes what it has", !full.keep({9999, {}, "", ""}) && full.keep({7, readySet(0), "", ""}) && full.all().size() == Models::kMost);

    // ---- what counts
    const Kept kept{2, readySet(0), "Zebra", ""};
    int asked = 0;
    const auto has = [&] { return ++asked, &kept; };
    const auto none = [&]() -> const Kept* { return ++asked, nullptr; };
    Values rows;
    Seat s;
    s.step(0, 0, true, rows, has);
    check("on foot: the rows, nobody is asked", !s.on() && asked == 0);
    s.step(10, 1, true, rows, has);
    check("into a car of the model: what is kept", s.on() && s.fromList() && s.values() == kept.values && asked == 1);
    for (int i = 0; i < 50; ++i) s.step(10, 1, true, rows, has);
    check("asked once for each time you get in", asked == 1);
    s.step(10, 1, false, rows, has);
    check("a mission: only the rows count", !s.on() && s.own());
    s.step(10, 1, true, rows, has);
    check("after it the car has its own again", s.on() && s.values() == kept.values && asked == 1);
    rows.at[grip] = 5;
    s.step(10, 1, true, rows, has);
    check("a row changed in the car counts for it", s.on() && !s.fromList() && s.values()[grip] == 5 && s.values()[power] == kept.values[power]);
    s.step(10, 2, true, rows, none);
    check("another car: the rows", !s.on() && asked == 2);
    s.use(readySet(1));
    check("a set to try", s.own() && s.values() == readySet(1) && !s.fromList());
    s.step(10, 2, true, rows, has);
    check("... stays while you sit there, also when something is kept", s.on() && s.values() == readySet(1) && asked == 2);
    s.step(0, 0, true, rows, has);
    check("out: nothing is left of it", !s.on() && !s.own());
    s.step(10, 2, true, rows, has);
    check("in again: what is kept, not what was tried", s.on() && s.values() == kept.values);
    s.rowsAgain(), s.step(10, 2, true, rows, has);
    check("taken off the list: the rows, at once", !s.on());
    s.leave(), s.use(readySet(1));
    check("no car, no set", !s.own());
    s.step(11, 1, false, rows, has);
    check("into a car in a mission: nothing", !s.on() && !s.own());
    s.step(11, 1, true, rows, has);
    check("the mission is over: what is kept", s.on() && s.fromList());

    Now now;
    check("off: the entry of the row", now.of(grip, 4) == 4);
    now.on = true, now.values = readySet(1);
    check("on: the one of the car", now.of(grip, 4) == kLoose && now.of(control, 1) == 0);
    return vtest::finish("modeldrivetest");
}
