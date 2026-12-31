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
        std::vector<uint64_t> told;
        R l;
        l.add(1, HANDS_VALUE, 0, -1, 0, over), l.add(2, HANDS_VALUE, 0, R::kGame, 0, over), l.add(3, HANDS_VALUE, 0, 30000, 0, over);
        std::vector<int> who;
        for (uint64_t t = 100; t < 60000; t += 100) l.tick(t, [](const R::One&) { return true; }, [](const R::One&) {}, [&](const R::One& o) { told.push_back(t), who.push_back(o.who); });
        check(told == std::vector<uint64_t>{18500, 18500, 37000, 55500} && who == std::vector<int>{1, 3, 1, 1}, "hands: told again before the game lets them down, and only who has to go on");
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
void boarders() {
    using B = Boarders<int>;
    struct World { float x = 20.f; bool there = true, in = false, entering = false, free = true, stands = true; } w;
    int walks = 0, sits = 0, seat = -9;
    const auto look = [&](const B::One&) {
        B::Seen s;
        s.there = w.there, s.in = w.in, s.entering = w.entering, s.free = w.free, s.stands = w.stands, s.x = w.x, s.away = w.x;
        return s;
    };
    const auto run = [&](B& b, uint64_t from, uint64_t to, float speed) {
        for (uint64_t t = from; t <= to; t += 250) {
            if (speed > 0.f && w.x > 2.5f) w.x -= speed * 0.25f;
            b.tick(t, look, [&](const B::One&) { ++walks; }, [&](const B::One& o) { ++sits, seat = o.seat; });
        }
    };
    {
        B b;
        b.add(1, 9, 2, 1000);
        run(b, 1000, 9000, 1.5f);
        check(walks == 0 && b.count() == 1, "boarding: whoever walks by themselves is left alone");
        w.entering = true;
        run(b, 9250, 16000, 0.f);
        check(sits == 0, "boarding: whoever is getting in is left alone");
        w.in = true;
        run(b, 16250, 16250, 0.f);
        check(b.count() == 0 && sits == 0, "boarding: seated: done");
    }
    w = {}, walks = sits = 0;
    {
        B b;
        b.add(1, 9, 2, 1000);
        run(b, 1000, 4250, 0.f);
        check(walks == 0, "boarding: 3.5 s of patience");
        run(b, 4500, 4500, 0.f);
        check(walks == 1 && sits == 0, "boarding: far off and standing still: walks up to it");
        b.add(1, 9, 2, 5000);  // the mod says it again, which ends the walk
        run(b, 5000, 5000, 0.f);
        check(walks == 2 && b.count() == 1, "boarding: said again: the walk goes on at once");
        run(b, 5250, 24000, 1.5f);
        check(sits == 1 && seat == 2 && b.count() == 0, "boarding: beside it and still not in: onto the seat they were told");
    }
    w = {}, walks = sits = 0, w.x = 2.5f;
    {
        B b;
        w.free = false;
        b.add(1, 9, -1, 1000);
        run(b, 1000, 20000, 0.f);
        check(sits == 0 && b.count() == 1, "boarding: a taken seat is never cleared");
        w.free = true, w.stands = false;
        run(b, 20250, 25000, 0.f);
        check(sits == 0, "boarding: not into a vehicle that rolls");
        run(b, 25250, 31250, 0.f);
        check(b.count() == 0 && walks == 0, "boarding: after half a minute it is over");
        w.stands = true;
        b.add(1, 9, -1, 40000), b.drop(1);
        run(b, 40000, 50000, 0.f);
        check(sits == 0, "boarding: a later word counts");
        w.x = 90.f, b.add(1, 9, 0, 60000);
        run(b, 60000, 70000, 0.f);
        check(walks == 0 && sits == 0 && b.count() == 0, "boarding: too far away to walk");
        w.there = false, b.add(1, 9, 0, 80000);
        run(b, 80000, 80000, 0.f);
        check(b.count() == 0, "boarding: gone or dead: over");
        for (int i = 0; i < 40; ++i) b.add(i, 9, 0, 90000);
        check(b.count() == B::kMost, "boarding: 24 at most");
    }
}
int main() {
    runners();
    raised();
    boarders();
    check(kHandsValue == 0x7066E9F8u && kSurrenderValue == 0xAA0F41A2u && kValueFlags == 0x8000 && kKinds == 12, "the values read in the game's file");
    check(T_HANDS_UP == 0x61 && T_INTIMIDATED == 0x6A && T_COWER == 0x1C && T_COMBAT == 0x15 && T_FLEE == 0x37, "the numbers read in the game's file");
    check(kHandsKind >= 0 && kHandsKind < kKinds, "the chosen kind is one of the table");
    std::printf("%d of %d\n", g_all - g_bad, g_all);
    return g_bad ? 1 : 0;
}
