// Who holds their hands up in a way that leaves something behind, and who is kept at a run (menu/ped_tasks_core.h), without a game: over by
// the clock or when the task ends, told apart from one that never began; a later order counts; everything is given back once.
#include "../menu/ped_tasks_core.h"

#include <cstdio>
#include <string>

using namespace vhpeds;
static int g_bad = 0, g_all = 0;
static void check(bool ok, const std::string& what) { ++g_all, g_bad += ok ? 0 : 1; std::printf("%s %s\n", ok ? "pass" : "FAIL", what.c_str()); }

static void runners() {
    using R = Runners<int>;
    R r;
    int hurried = 0;
    const auto run = [&](uint64_t now, bool flees) { r.tick(now, [&](int) { return flees; }, [&](int) { ++hurried; }); };
    r.add(1, 1000);
    run(1100, false);
    check(r.count() == 1 && hurried == 0, "running: the task may need a moment to begin");
    run(1200, true), run(1216, true);
    check(hurried == 2, "running: the pace in every frame");
    run(1000 + R::kStart + 1, false);
    check(r.count() == 0, "running: over when they do not run away any more");
    r.add(1, 5000), r.add(1, 6000);
    check(r.count() == 1, "running: the same person is there once");
    run(6000 + R::kLongest + 1, true);
    check(r.count() == 0, "running: a minute at most");
    r.add(1, 5000), r.add(2, 5000), r.drop(1);
    check(r.count() == 1, "running: a later word counts");
    for (int i = 10; i < 100; ++i) r.add(i, 5000);
    check(r.count() == R::kMost, "running: not more than forty");
    r.clear();
    check(r.count() == 0, "running: cleared");
}
static void raised() {
    using R = Raised<int>;
    std::vector<R::One> gone;
    const auto over = [&](const R::One& o) { gone.push_back(o); };
    const auto run = [&](R& r, uint64_t now, bool on) { r.tick(now, [&](const R::One&) { return on; }, over); };
    {
        R r;
        r.add(1, HANDS_VALUE, 9, 8000, 1000, over);
        run(r, 1100, false);
        check(r.count() == 1 && gone.empty(), "hands: the task may need a moment to begin");
        run(r, 1200, true), run(r, 8999, true);
        check(r.count() == 1 && gone.empty(), "hands: up for as long as they were told");
        run(r, 9000, true);
        check(r.count() == 0 && gone.size() == 1 && gone[0].ran && gone[0].left(9000) == 0 && gone[0].towards == 9, "hands: down by the clock, even when the task has no end of its own");
        run(r, 9100, true);
        check(gone.size() == 1, "hands: given back once");
    }
    gone.clear();
    {
        R r;
        r.add(1, HANDS_INTIMIDATED, 9, 8000, 1000, over);
        run(r, 1000 + R::kStart, false);
        check(gone.size() == 1 && !gone[0].ran && gone[0].left(1000 + R::kStart) == 8000 - static_cast<int>(R::kStart), "hands: a task that never began is told apart, with the time that is left");
    }
    gone.clear();
    {
        R r;
        r.add(1, HANDS_INTIMIDATED, 9, 8000, 1000, over);
        run(r, 1100, true), run(r, 1200, false);
        check(gone.size() == 1 && gone[0].ran, "hands: over as soon as the task ends by itself");
    }
    gone.clear();
    {
        R r;
        r.add(1, HANDS_VALUE, 0, 8000, 1000, over), r.add(2, HANDS_VALUE, 0, 8000, 1000, over);
        r.add(1, HANDS_INTIMIDATED, 0, 3000, 2000, over);
        check(r.count() == 2 && gone.size() == 1 && gone[0].who == 1 && gone[0].way == HANDS_VALUE, "hands: a second order takes the first one back before");
        r.drop(2, over), r.drop(7, over);
        check(r.count() == 1 && gone.size() == 2 && gone[1].who == 2, "hands: a later word counts, a stranger changes nothing");
    }
    gone.clear();
    {
        R r;
        r.add(1, HANDS_VALUE, 0, 60000, 0, over);
        run(r, 59999, true);
        check(gone.empty(), "hands: a long order lasts, also over the 20 s of the game");
        run(r, 60000, true);
        check(gone.size() == 1, "hands: and ends in time");
        r.add(1, HANDS_VALUE, 0, -1, 0, over);
        run(r, R::kEndless - 1, true);
        check(r.count() == 1, "hands: for good is ten minutes");
        run(r, R::kEndless, true);
        check(r.count() == 0, "hands: and no longer");
    }
    gone.clear();
    {
        R r;
        for (int i = 0; i < 40; ++i) r.add(i, HANDS_VALUE, 0, 1000, 0, over);
        check(r.count() == R::kMost && gone.size() == 40 - R::kMost && gone[0].who == 0, "hands: a crowd: 32 at most, the first ones are given back");
    }
}
int main() {
    runners();
    raised();
    check(kHandsValue == 0x7066E9F8u && kSurrenderValue == 0xAA0F41A2u && kValueFlags == 0x8000 && kKinds == 12, "the values read in the game's file");
    check(T_HANDS_UP == 0x61 && T_INTIMIDATED == 0x6A && T_COWER == 0x1C && T_COMBAT == 0x15 && T_FLEE == 0x37, "the numbers read in the game's file");
    check(kHandsKind >= 0 && kHandsKind < kKinds, "the chosen kind is one of the table");
    std::printf("%d of %d\n", g_all - g_bad, g_all);
    return g_bad ? 1 : 0;
}
