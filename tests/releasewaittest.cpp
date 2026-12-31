// What the mods are done with (menu/release_wait.h, vh.release): nothing is dropped from the list, the oldest goes when there is no
// room, and never more than six are removed in one frame. No game.
#include "../menu/release_wait.h"

#include <algorithm>
#include <string>
#include <vector>

#include "support/check.h"

namespace {
using vhrelease::Look;
using List = vhrelease::Waiting<int>;

void rule() {
    using vhrelease::goes;
    check("rule: near and seen stays", !goes(10.f, true, 0) && !goes(200.f, true, 999999));
    check("rule: beyond 250 m it goes, seen or not", goes(250.5f, true, 0) && goes(251.f, false, 0));
    check("rule: beyond 70 m and off the screen", goes(70.5f, false, 0) && !goes(70.f, false, 0) && !goes(70.5f, true, 0));
    check("rule: after four minutes, off the screen and 15 m away", goes(15.5f, false, 240001) && !goes(15.5f, false, 240000) && !goes(15.f, false, 240001) && !goes(15.5f, true, 240001));
}
void room() {
    List list;
    for (int i = 1; i <= static_cast<int>(vhrelease::kMost); ++i) list.add(i, 1000u + static_cast<unsigned>(i));
    check("room: 256 wait, none is asked to go", list.size() == vhrelease::kMost && std::none_of(list.all().begin(), list.all().end(), [](const List::One& o) { return o.now; }));
    list.add(257, 2000), list.add(258, 2001), list.add(259, 2002);
    check("room: three more are in the list as well", list.size() == vhrelease::kMost + 3 && list.all().back().e == 259, std::to_string(list.size()));
    check("room: the three that wait longest go now, the new ones wait", list.all()[0].now && list.all()[1].now && list.all()[2].now && !list.all()[3].now && !list.all().back().now);
    std::vector<int> removed;
    int looked = 0;
    // everybody stands in front of the player: only those without room go
    const bool more = list.pass([&](const List::One& o) { return ++looked, o.now ? Look::remove : Look::stays; }, [&](int e) { removed.push_back(e); });
    check("room: those three are removed, not forgotten", !more && removed == std::vector<int>({1, 2, 3}) && list.size() == vhrelease::kMost && list.all()[0].e == 4, std::to_string(removed.size()));
    check("room: every one was looked at once", looked == static_cast<int>(vhrelease::kMost) + 3, std::to_string(looked));
}
void tidied() {  // after a case of a test: eleven cars stood in one place on 2026-12-26
    List list;
    for (int i = 1; i <= 8; ++i) list.add(i, 0);
    list.hurry(), list.add(9, 1);
    std::vector<int> removed;
    const auto look = [](const List::One& o) { return o.now ? Look::remove : Look::stays; };
    const auto take = [&](int e) { removed.push_back(e); };
    check("tidy: six go at once, two with the next frame", list.pass(look, take) && removed.size() == 6 && !list.pass(look, take) && removed.size() == 8);
    check("tidy: what comes afterwards waits as ever", list.size() == 1 && list.all()[0].e == 9);
}
void aFrame() {
    List list;
    for (int i = 1; i <= 20; ++i) list.add(i, 0);
    std::vector<int> removed;
    const auto away = [](const List::One& o) { return o.e % 2 ? Look::remove : o.e == 4 ? Look::forget : Look::stays; };  // the player went far away; 4 is gone by itself
    const auto take = [&](int e) { removed.push_back(e); };
    check("a frame: six are removed, and there is more to do", list.pass(away, take) && removed == std::vector<int>({1, 3, 5, 7, 9, 11}), std::to_string(removed.size()));
    check("a frame: the others still wait", list.size() == 13 && list.all()[0].e == 2 && list.all()[1].e == 6);
    list.add(21, 5);
    check("a frame: the next one goes on where it stopped, the new one is seen too", !list.pass(away, take) && removed == std::vector<int>({1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21}));
    check("a frame: those that stay are all there", list.size() == 9 && list.all().back().e == 20);
    int looked = 0;
    check("a frame: a pass with nothing to do looks at each once", !list.pass([&](const List::One&) { return ++looked, Look::stays; }, take) && looked == 9 && removed.size() == 11);
    List many;
    for (int i = 0; i < 69; ++i) many.add(i, 0);  // the number that was followed by an error of the game
    int frames = 0, most = 0;
    for (bool more = true; more && frames < 100; ++frames) {
        int now = 0;
        more = many.pass([](const List::One&) { return Look::remove; }, [&](int) { ++now; });
        most = std::max(most, now);
    }
    check("a frame: 69 go in twelve frames, never more than six in one", many.empty() && frames == 12 && most == vhrelease::kAFrame, std::to_string(frames) + " " + std::to_string(most));
    List gone;
    for (int i = 0; i < 40; ++i) gone.add(i, 0);
    check("a frame: those that are gone already cost nothing", !gone.pass([](const List::One&) { return Look::forget; }, take) && gone.empty() && removed.size() == 11);
}
// vh.take_back: one that waits is wanted again.
void wantedAgain() {
    List list;
    for (int i = 1; i <= 20; ++i) list.add(i, 0);
    check("again: one that waits is taken out, once", list.take([](int e) { return e == 7; }) && !list.take([](int e) { return e == 7; }) && list.size() == 19);
    check("again: one that never waited is not", !list.take([](int e) { return e == 99; }) && list.size() == 19);
    std::vector<int> removed;
    const auto away = [](const List::One&) { return Look::remove; };
    const auto take = [&](int e) { removed.push_back(e); };
    check("again: a pass stops after six", list.pass(away, take) && removed == std::vector<int>({1, 2, 3, 4, 5, 6}));
    // The pass goes on with 8. Taking one that stands behind the place where it stopped must not make it skip one.
    check("again: taken while a pass waits to go on", list.take([](int e) { return e == 9; }) && list.pass(away, take) && removed == std::vector<int>({1, 2, 3, 4, 5, 6, 8, 10, 11, 12, 13, 14}));
    std::vector<int> all;
    while (list.pass(away, [&](int e) { all.push_back(e); })) {}
    check("again: and it is never removed", std::find(all.begin(), all.end(), 9) == all.end() && std::find(removed.begin(), removed.end(), 7) == removed.end() && list.empty());
    List stopped;  // a pass that stopped in the middle: those in front of it stay, one of them is taken
    for (int i = 1; i <= 12; ++i) stopped.add(i, 0);
    std::vector<int> went;
    const auto odd = [](const List::One& o) { return o.e > 2 ? Look::remove : Look::stays; };
    check("again: a pass stops behind two that stay", stopped.pass(odd, [&](int e) { went.push_back(e); }) && went.size() == 6);
    check("again: one in front of that place is taken, and the pass goes on with the same one", stopped.take([](int e) { return e == 1; }) && !stopped.pass(odd, [&](int e) { went.push_back(e); }) && went == std::vector<int>({3, 4, 5, 6, 7, 8, 9, 10, 11, 12}) && stopped.size() == 1);
}
}  // namespace

int main() {
    rule();
    room();
    tidied(), aFrame();
    wantedAgain();
    return vtest::finish("releasewaittest");
}
