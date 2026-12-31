// Tests what of all that is told stands on the screen (menu/notes_rules.h): the ranks, the seats, who waits, who takes whose place, how long.
// No game and no drawing: notestest.cpp has the queue that asks these rules, and the pictures.
#include "../menu/notes_rules.h"

#include <cstdio>

using namespace vhnote::rules;

static int g_pass = 0, g_fail = 0;
static void check(const char* what, bool ok) {
    (ok ? g_pass : g_fail)++;
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
}
static std::vector<Seat> row(std::initializer_list<int> ranks) {
    std::vector<Seat> all;
    for (const int r : ranks) all.push_back({r, false, true});
    return all;
}
static int standing(const std::vector<Seat>& all) {
    int n = 0;
    for (const Seat& s : all) n += s.on;
    return n;
}

static void ranks() {
    check("a warning is a danger, a result an answer, the rest news", rank(kAlarm, false, false) == DANGER && rank(kReceipt, false, false) == ANSWER && rank(kInfo, false, false) == NEWS);
    check("what its sender calls background is background", rank(kInfo, true, false) == BACKGROUND);
    check("the same words again are background", rank(kInfo, false, true) == BACKGROUND);
    check("a warning never becomes background", rank(kAlarm, true, true) == DANGER && rank(kReceipt, true, true) == ANSWER);
    check("money is seen: $40, 40 $, the field at the right", hasCost("Paid $40") && hasCost("40 $ gone") && hasCost("Paid", "- $40") && hasCost("Fine: $1,200"));
    check("a dollar sign alone is no sum", !hasCost("Costs $ and nerves") && !hasCost("No money here") && !hasCost("") && !hasCost("$"));
}
static void amounts() {
    bool always = true;
    for (const int amount : {EVERYTHING, NORMAL, LITTLE}) always = always && shows(DANGER, amount, false, false) && shows(ANSWER, amount, false, false);
    check("a danger and an answer show at every amount", always);
    bool money = true, held = true;
    for (const int amount : {EVERYTHING, NORMAL, LITTLE})
        for (const int r : {NEWS, BACKGROUND}) money = money && shows(r, amount, true, false), held = held && shows(r, amount, false, true);
    check("money shows at every amount, whatever its rank", money);
    check("a note that is taken down again shows at every amount", held);
    check("news: not at Little", shows(NEWS, EVERYTHING, false, false) && shows(NEWS, NORMAL, false, false) && !shows(NEWS, LITTLE, false, false));
    check("background: only at Everything", shows(BACKGROUND, EVERYTHING, false, false) && !shows(BACKGROUND, NORMAL, false, false) && !shows(BACKGROUND, LITTLE, false, false));
    check("two notes at once, three at Everything", most(NORMAL) == 2 && most(LITTLE) == 2 && most(EVERYTHING) == 3);
    check("one answer, two dangers", mostOf(ANSWER, NORMAL) == 1 && mostOf(DANGER, EVERYTHING) == 2 && mostOf(NEWS, NORMAL) == 2 && mostOf(NEWS, EVERYTHING) == 3);
    check("four lines of news, three of a warning or a result", rowsMost(kInfo) == 4 && rowsMost(kAlarm) == 3 && rowsMost(kReceipt) == 3);
}
static void seats() {
    {
        auto all = row({NEWS, NEWS, NEWS, NEWS, NEWS});
        seat(all, NORMAL, false, false);
        check("five news: the two oldest stand, three wait", standing(all) == 2 && all[0].on && all[1].on && !all[2].on);
        all = row({NEWS, NEWS, NEWS, NEWS, NEWS}), seat(all, EVERYTHING, false, false);
        check("Everything: three stand", standing(all) == 3 && all[2].on && !all[3].on);
    }
    {
        auto all = row({NEWS, NEWS, DANGER});
        seat(all, NORMAL, false, false);
        check("a danger goes first", all[2].on && all[0].on && !all[1].on);
        all = row({NEWS, NEWS, DANGER}), all[0].on = all[1].on = true;
        seat(all, NORMAL, false, false);
        check("a danger takes the seat of the newest message", all[2].on && all[0].on && !all[1].on && standing(all) == 2);
        all = row({BACKGROUND, NEWS, DANGER}), all[0].on = all[1].on = true;
        seat(all, EVERYTHING, false, false);
        check("with a seat left nobody steps back", standing(all) == 3);
        all = row({BACKGROUND, NEWS, NEWS, ANSWER}), all[0].on = all[1].on = all[2].on = true;
        seat(all, EVERYTHING, false, false);
        check("the lowest rank steps back first", !all[0].on && all[1].on && all[2].on && all[3].on);
    }
    {
        auto all = row({NEWS, NEWS, ANSWER});
        all[0].on = all[1].on = true;
        seat(all, NORMAL, false, false);
        check("the answer to a key does not wait for news", all[2].on && standing(all) == 2);
        all = row({DANGER, DANGER, ANSWER}), all[0].on = all[1].on = true;
        seat(all, NORMAL, false, false);
        check("... and comes on top of two dangers", all[0].on && all[1].on && all[2].on);
        all = row({DANGER, DANGER, DANGER, NEWS});
        seat(all, EVERYTHING, false, false);
        check("two dangers at once, the third waits", all[0].on && all[1].on && !all[2].on && all[3].on);
        all = row({ANSWER, ANSWER});
        seat(all, NORMAL, false, false);
        check("one answer at a time", standing(all) == 1);
        all = row({DANGER, DANGER, NEWS}), all[0].on = all[1].on = true;
        seat(all, NORMAL, false, false);
        check("news never push a danger away", all[0].on && all[1].on && !all[2].on);
    }
    {
        auto all = row({NEWS, NEWS, DANGER, ANSWER});
        all[0].on = true;
        seat(all, EVERYTHING, false, true);
        check("a fight: no message comes up, the one that stands stays, danger and answer come", all[0].on && !all[1].on && all[2].on && all[3].on);
        all = row({NEWS, DANGER, ANSWER});
        seat(all, NORMAL, true, false);
        check("a question is open: the same", !all[0].on && all[1].on && all[2].on);
        all = row({NEWS, ANSWER}), all[0].on = true, all[0].may = false, all[1].may = true;
        seat(all, NORMAL, false, false);
        check("what the moment does not allow leaves the screen", !all[0].on && all[1].on);
        all = row({NEWS, NEWS}), all[0].may = false;
        seat(all, NORMAL, false, false);
        check("... and does not take a seat", !all[0].on && all[1].on);
    }
    {
        bool calm = true;
        for (const int amount : {EVERYTHING, NORMAL, LITTLE})
            for (int mix = 0; mix < 256; ++mix) {  // four notes of every rank, standing or not
                std::vector<Seat> all;
                for (int i = 0; i < 4; ++i) all.push_back({(mix >> (2 * i)) & 3, false, true});
                seat(all, amount, false, false), seat(all, amount, false, false);
                const auto before = all;
                seat(all, amount, false, false);
                for (size_t i = 0; i < all.size(); ++i) calm = calm && all[i].on == before[i].on;  // nothing changes its mind without a reason
                int answers = 0;
                for (const Seat& s : all) answers += s.on && s.rank == ANSWER;
                calm = calm && standing(all) <= most(amount) + (answers ? 1 : 0);
            }
        check("never more than the seats there are, and nobody flickers", calm);
    }
}
static void times() {
    check("a short answer stands two seconds, a long one five", seconds(ANSWER, 12, 0.f, false) == 2.f && seconds(ANSWER, 300, 0.f, false) == 5.f);
    check("news by their length: 3.5 s to 8 s", seconds(NEWS, 10, 0.f, false) == 3.5f && seconds(NEWS, 60, 0.f, false) > 5.f && seconds(NEWS, 60, 0.f, false) < 5.2f && seconds(NEWS, 300, 0.f, false) == 8.f);
    check("a danger stands longer: 5 s to 10 s", seconds(DANGER, 10, 0.f, false) == 5.f && seconds(DANGER, 300, 0.f, false) == 10.f);
    check("what a mod asks for counts, up to ten seconds", seconds(NEWS, 10, 6.f, false) == 6.f && seconds(NEWS, 10, 30.f, false) == 10.f && seconds(DANGER, 10, 30.f, false) == 12.f && seconds(NEWS, 10, 0.2f, false) == 1.f);
    check("a tip that is taken down again may stay a minute", seconds(NEWS, 10, 50.f, true) == 50.f && seconds(NEWS, 10, 90.f, true) == 60.f);
    check("time to read before a newer one takes the place: 1.5 s to 4 s by the length", readTime(10) == 1.5f && readTime(60) > 2.7f && readTime(60) < 2.9f && readTime(300) == 4.f);
    check("an answer waits two seconds, news twenty", patience(ANSWER, false) == 2.f && patience(ANSWER, true) == 2.f && patience(NEWS, false) == 20.f);
    check("after a fight news may be ninety seconds old, not more", patience(NEWS, true) == 90.f && patience(BACKGROUND, true) < patience(NEWS, true) && patience(DANGER, false) == 60.f);
    Calm calm;
    check("calm at first", !calm.quiet(false, 0.016f));
    check("a fight: quiet", calm.quiet(true, 0.016f));
    bool still = true;
    for (int i = 0; i < 60 * 3; ++i) still = still && calm.quiet(false, 1.f / 60.f);
    check("three seconds after it: still quiet", still);
    for (int i = 0; i < 60 * 2; ++i) still = calm.quiet(false, 1.f / 60.f);
    check("five seconds after it: news may come", !still);
    check("a question that comes up by itself waits longer for a key", guard(false) > guard(true) && guard(true) == 0.25f && guard(false) <= 1.f);
}
static void subjects() {
    const std::string mod = "better-life", other = "taxi", police = "Police", bank = "Bank", none;
    const auto of = [](int kind, const std::string& from, const std::string& title, bool cost = false, bool held = false) { return Subject{kind, &from, &title, cost, held}; };
    check("one mod about one thing: joined", joins(of(kInfo, mod, police), of(kInfo, mod, police)));
    check("another thing, another mod: not", !joins(of(kInfo, mod, police), of(kInfo, mod, bank)) && !joins(of(kInfo, mod, police), of(kInfo, other, police)));
    check("without a headline nothing is joined", !joins(of(kInfo, mod, none), of(kInfo, mod, none)));
    check("money is never joined away", !joins(of(kInfo, mod, bank, true), of(kInfo, mod, bank)) && !joins(of(kInfo, mod, bank), of(kInfo, mod, bank, true)));
    check("a warning and a result neither", !joins(of(kAlarm, mod, police), of(kAlarm, mod, police)) && !joins(of(kReceipt, mod, police), of(kInfo, mod, police)));
    check("nor a note that is taken down again", !joins(of(kInfo, mod, police, false, true), of(kInfo, mod, police)));
    check("the menu's own notes with one headline are joined too", joins(of(kInfo, none, bank), of(kInfo, none, bank)));
}

int main() {
    ranks(), amounts(), seats(), times(), subjects();
    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
