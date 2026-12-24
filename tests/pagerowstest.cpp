// The makers of rows, the texts of a choice and what the store of switches begins with (menu/page_rows.h, menu/wishes.h).
#include <type_traits>

#include "../menu/page_rows.h"
#include "../menu/wishes.h"
#include "support/check.h"

namespace {

// Everything a row holds as one text, so that a maker cannot fill in more than it says.
std::string filled(const MenuRow& r) {
    std::string s;
    const auto add = [&s](bool there, const char* what) { if (there) (s += s.empty() ? "" : " ") += what; };
    add(!r.caption.empty(), "caption"), add(!r.help.empty(), "help"), add(!r.formerly.empty(), "formerly"), add(r.testing, "testing");
    add(r.onOff.at, "onOff.at"), add(static_cast<bool>(r.onOff.then), "onOff.then");
    add(r.oneOf.at, "oneOf.at"), add(!r.oneOf.texts.empty(), "oneOf.texts"), add(static_cast<bool>(r.oneOf.then), "oneOf.then");
    add(static_cast<bool>(r.button.run), "button.run"), add(!r.button.word.empty(), "button.word");
    add(r.opens != -1, "opens");
    add(r.read.heading, "heading"), add(r.read.lines, "lines"), add(r.read.details, "details"), add(static_cast<bool>(r.read.live), "live");
    add(r.held.locked, "locked"), add(r.held.lab, "lab"), add(r.held.red, "red"), add(!r.held.question.empty(), "question"), add(static_cast<bool>(r.held.askAnew), "askAnew"), add(!r.held.reach.empty(), "reach");
    add(r.stands.page != -1, "stands.page"), add(!r.stands.caption.empty(), "stands.caption"), add(r.stands.index != -1, "stands.index"), add(!r.stands.parts.empty(), "parts");
    return s;
}
void is(const char* what, const MenuRow& r, const std::string& want) {
    const std::string got = filled(r);
    check(what, got == want, got + " instead of " + want);
}

void makers() {
    bool on = false;
    int chosen = 0, told = 0;
    is("a row by itself says nothing", {}, "");
    is("onOff", onOff("A", &on), "caption onOff.at");
    is("onOff with something to do", onOff("A", &on, [&told](bool now) { told = now ? 1 : 2; }), "caption onOff.at onOff.then");
    is("oneOf", oneOf("A", &chosen, {"x", "y"}), "caption oneOf.at oneOf.texts");
    is("oneOf with something to do", oneOf("A", &chosen, {"x", "y"}, [&told](int i) { told = 10 + i; }), "caption oneOf.at oneOf.texts oneOf.then");
    is("buttonFor", buttonFor("A", [&told] { told = 5; }), "caption button.run");
    is("opensPage", opensPage("A", 7), "caption opens");
    is("opensPage, the first page", opensPage("A", 0), "caption opens");
    is("headline", headline("A"), "caption heading");
    is("outOfReach", outOfReach("A"), "caption locked");
    is("explain adds the help and nothing else", onOff("A", &on).explain("why"), "caption help onOff.at");

    const MenuRow row = onOff("A", &on, [&told](bool now) { told = now ? 1 : 2; }).explain("why");
    row.onOff.then(true);
    check("the switch keeps its caption, its help, its bool and what it does", row.caption == "A" && row.help == "why" && row.onOff.at == &on && told == 1);
    oneOf("A", &chosen, {"x", "y"}, [&told](int i) { told = 10 + i; }).oneOf.then(1);
    check("a choice says which one", told == 11);
    buttonFor("A", [&told] { told = 5; }).explain("why").button.run();
    check("a button runs", told == 5);
    check("a page is opened by its number", opensPage("A", 7).opens == 7);
    check("later help takes the place of the first", onOff("A", &on).explain("one").explain("two").help == "two");

    std::string target = "Jason";
    MenuRow asking = asks(buttonFor("A", [] {}), [&target] { return target.empty() ? "" : "Pay " + target + "?"; });
    is("asks: the row counts as one that asks", asking, "caption button.run question askAnew");
    askNow(asking);
    const std::string first = asking.held.question;
    target = "Lucia", askNow(asking);
    check("two presses with another setting in between: two questions", first == "Pay Jason?" && asking.held.question == "Pay Lucia?", first + " " + asking.held.question);
    target.clear(), askNow(asking);
    check("a question without words is none: the last one stands", asking.held.question == "Pay Lucia?");
    MenuRow fixed = buttonFor("A", [] {});
    fixed.held.question = "Sure?", askNow(fixed);
    check("a fixed question stays as it is", fixed.held.question == "Sure?");

    MenuBook book;
    check("the book opens at the first page, with nothing in it", book.sheets.empty() && book.way == std::vector<int>{0} && book.chosen.empty());
}

void texts() {
    constexpr const char* kFew[] = {"one", "two"};
    constexpr float kNumbers[] = {0.f, 0.25f, 1.f, 1000.f};
    using List = std::vector<std::string>;
    check("textsOf an array of texts", textsOf(kFew) == List{"one", "two"});
    check("textsOf a list", textsOf(List{"a"}) == List{"a"});
    check("numbersAs two decimals", numbersAs("x%.2f", kNumbers) == List{"x0.00", "x0.25", "x1.00", "x1000.00"});
    check("numbersAs with a unit", numbersAs("%.0f m", kNumbers) == List{"0 m", "0 m", "1 m", "1000 m"});
    check("numbersAs is cut and never runs over", numbersAs("%.0f", List{}.empty() ? std::vector<float>{1e30f} : std::vector<float>{})[0].size() == 15);
}

void store() {
    static_assert(!std::is_copy_constructible_v<PlayerWishes> && !std::is_move_constructible_v<PlayerWishes> && !std::is_copy_assignable_v<PlayerWishes>);
    const PlayerWishes w;
    const bool switches[] = {w.you.unharmed, w.you.sureFooted, w.you.tireless, w.you.swift, w.you.leaps, w.you.unseen, w.you.rooted, w.you.throughWalls, w.law.noStars, w.law.sixStars, w.law.blindPolice,
                             w.law.blindPeople, w.law.noPatrols, w.gun.neverEmpty, w.gun.blastHits, w.gun.deadlyHits, w.car.unbreakable, w.car.mendsItself, w.car.strappedIn, w.car.unseen,
                             w.clock.stands, w.clock.likeThePc, w.nature.skyStays, w.streets.emptyRails, w.streets.emptyWater, w.streets.panic, w.screen.place, w.screen.dial};
    bool any = false;
    for (const bool s : switches) any |= s;
    check("a new player has every switch off", !any);
    check("Fast run begins with the third rate", w.you.swiftness == 2);
    check("traffic and people begin with the fifth step, the game's own", w.streets.cars == 4 && w.streets.walkers == 4);
    check("every other choice begins with its first entry", !w.law.starsToGive && !w.car.push && !w.clock.pace && !w.nature.sky && !w.nature.pull);
    check("no highest level of stars is remembered", w.law.topBefore < 1);
}

}  // namespace

int main() {
    makers();
    texts();
    store();
    return vtest::finish("pagerowstest");
}
