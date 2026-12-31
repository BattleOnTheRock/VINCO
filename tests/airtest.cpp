// The warmth of the air: from degrees to filter and strength, whose the filter slot is, and what the measured degrees say (menu/air_core.h). No game.
#include "../menu/air_core.h"

#include <limits>
#include <string>

#include "support/check.h"

using namespace vinco::air;

namespace {
bool close(float a, float b, float by = 0.01f) { return std::fabs(a - b) < by; }
void picks() {
    bool rising = true;
    for (int i = 1; i < kFilterCount; ++i) rising &= kFilters[i].degrees > kFilters[i - 1].degrees;
    check("the filters stand from cold to hot", rising);
    const Pick frost = pickFor(-5.f, 30.f), ten = pickFor(10.f, 30.f), hot = pickFor(33.f, 30.f), mild = pickFor(21.f, 30.f);
    check("-5 degrees: Freezing at full strength", frost.filter == 0 && close(frost.strength, 1.f));
    check("10 degrees out of 30: Cold at 0.8", ten.filter == 1 && close(ten.strength, 0.8f) && close(ten.degrees, 10.f));
    check("33 degrees out of 30: VeryHot at 0.6", hot.filter == kFilterCount - 1 && close(hot.strength, 0.6f));
    check("a filter that has just these degrees: at full strength", mild.filter == 3 && close(mild.strength, 1.f));
    check("nothing to do: none", pickFor(30.1f, 30.f).filter == -1 && close(pickFor(30.1f, 30.f).degrees, 30.f));
    const Pick deep = pickFor(-20.f, 30.f), oven = pickFor(50.f, 30.f), beyond = pickFor(50.f, 38.f);
    check("colder than any filter: the coldest, and it says how far it comes", deep.filter == 0 && close(deep.strength, 1.f) && close(deep.degrees, -5.f));
    check("hotter than any filter: the hottest", oven.filter == kFilterCount - 1 && close(oven.degrees, 35.f));
    check("the weather is hotter than the hottest: none helps", beyond.filter == -1 && close(beyond.degrees, 38.f));
    const float bad = std::numeric_limits<float>::quiet_NaN();
    check("no number: none", pickFor(bad, 30.f).filter == -1 && pickFor(10.f, bad).filter == -1);
    bool all = true;
    for (float base = 8.f; base <= 34.f; base += 1.f)
        for (float want = -5.f; want <= 35.f; want += 1.f) {
            const Pick p = pickFor(want, base);
            all &= p.strength >= 0.f && p.strength <= 1.f && close(p.degrees, want);
        }
    check("every whole degree from -5 to 35 is reached in every weather", all);
}
void snow() {
    check("snow: all of it up to 2.5 degrees, none from 4", close(snowShare(-5.f), 1.f) && close(snowShare(2.5f), 1.f) && close(snowShare(3.25f), 0.5f) && close(snowShare(4.f), 0.f) && close(snowShare(30.f), 0.f));
}
void slot() {
    check("only an empty slot is taken", Loan::may(-1) && !Loan::may(0) && !Loan::may(4374));
    Loan l;
    check("nothing asked for: nothing is ours, nothing is emptied", l.look(7, 0) == Loan::none && !l.giveBack(7));
    l.asked(-1, 1000);
    check("the number comes later", l.look(-1, 1100) == Loan::learning && l.look(4374, 1200) == Loan::ours && l.look(4374, 9000) == Loan::ours);
    l.asked(4374, 10000);
    check("another one of ours: the old number is not taken for it", l.look(4374, 10010) == Loan::learning && l.look(4398, 10020) == Loan::ours);
    check("somebody else takes the slot: lost, and his filter stays", l.look(55, 11000) == Loan::lost && !l.giveBack(55));
    l.asked(-1, 0), l.look(4374, 10);
    check("ours is emptied, once", l.giveBack(4374) && !l.giveBack(4374));
    l.asked(-1, 0);
    check("stopped before anybody looked: emptied all the same", l.giveBack(4374));
    l.asked(-1, 0);
    check("stopped before the game had it: nothing to empty", !l.giveBack(-1));
    l.asked(-1, 0);
    check("the game does not take it: lost", l.look(-1, 1000) == Loan::lost && !l.giveBack(-1));
    l.asked(-1, 0), l.look(4374, 10), l.asked(4374, 100);
    check("the second one is not taken: the first one is still ours to empty", l.look(4374, 1100) == Loan::lost && l.giveBack(4374));
}
void verdicts() {
    const float no = std::numeric_limits<float>::quiet_NaN();
    const auto says = [](Seen s) { return std::string(judge(s).answer); };
    check("all as read: yes", says({30.8f, -5.f, 12.9f, 35.f, 30.5f}) == "yes");
    check("half strength lies in the middle", close(judge({30.8f, -5.f, 12.9f, 35.f, 30.5f}).share, 0.5f));
    check("nothing moves: no", says({30.8f, 30.8f, 30.8f, 30.8f, 30.8f}) == "no");
    check("somewhere else, not back, no heat or not measured: open", says({30.8f, 15.f, 20.f, 35.f, 30.8f}) == "open" && says({30.8f, -5.f, 12.9f, 35.f, 20.f}) == "open" &&
                                                                         says({30.8f, -5.f, 12.9f, 30.8f, 30.8f}) == "open" && says({30.8f, -5.f, no, no, no}) == "open" && says({no, no, no, no, no}) == "open");
}
}  // namespace

int main() {
    picks(), snow(), slot(), verdicts();
    return vtest::finish("airtest");
}
