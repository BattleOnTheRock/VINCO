// With whom you can talk (menu/talk_reach.h): how far, how high, what is between you, and no flicker at the edge.
#include "../menu/talk_reach.h"

#include <functional>

#include "support/check.h"

using namespace vhtalk;
namespace {
using vtest::check;

struct Wall { float x0, x1, y, from, to; };  // stands across the way at Y, from X0 to X1, from the height FROM to TO
bool cuts(const Line& l, const Wall& w) {
    if ((l.from.y - w.y) * (l.to.y - w.y) > 0.f) return false;
    const float part = (w.y - l.from.y) / (l.to.y - l.from.y), x = l.from.x + (l.to.x - l.from.x) * part, z = l.from.z + (l.to.z - l.from.z) * part;
    return x >= w.x0 && x <= w.x1 && z >= w.from && z <= w.to;
}
bool clearPast(const std::vector<Wall>& walls, const Point& you, const Point& they) {  // as the menu draws them
    for (int i = 0; i < kLines; ++i) {
        const Line l = lineOf(you, they, i);
        if (std::none_of(walls.begin(), walls.end(), [&](const Wall& w) { return cuts(l, w); })) return true;
    }
    return false;
}
void between() {
    const Point you{0, 0, 1.65f}, they{0, 2.4f, 1.65f}, sits{0, 2.4f, 1.2f};
    check("nothing between you", clearPast({}, you, they));
    check("a wall", !clearPast({{-5, 5, 1.2f, 0, 3}}, you, they));
    check("a wall right behind which they lean", !clearPast({{-5, 5, 2.15f, 0, 3}}, you, they));
    check("a counter as high as the chest", clearPast({{-5, 5, 1.2f, 0, 1.15f}}, you, they));
    check("a counter with a till right before the face", clearPast({{-5, 5, 1.2f, 0, 1.15f}, {-0.2f, 0.2f, 1.2f, 1.1f, 1.8f}}, you, they));
    check("a desk, and they sit at it", clearPast({{-5, 5, 1.6f, 0, 0.8f}}, you, sits));
    check("a lamp post", clearPast({{-0.1f, 0.1f, 1.2f, 0, 5}}, you, they));
    check("a door that stands half open", clearPast({{-1.f, 0.1f, 1.2f, 0, 2.1f}}, you, they));
    check("a door that is shut, in a wall", !clearPast({{-5, -0.45f, 1.2f, 0, 3}, {-0.45f, 0.45f, 1.2f, 0, 2.1f}, {0.45f, 5, 1.2f, 0, 3}}, you, they));
    check("the hat of the one, the phone of the other", clearPast({{-5, 5, 0.1f, 0, 3}, {-5, 5, 2.3f, 0, 3}}, you, they));
    const Line right = lineOf({3, 3, 1.6f}, {3, 3, 1.6f}, 1);
    check("somebody in the very same place: still numbers", std::isfinite(right.from.x) && std::isfinite(right.to.x) && std::isfinite(right.to.z));
    check("a pane counts for everybody but the staff behind it", paneCounts(false, 1.f) && !paneCounts(true, 2.f) && paneCounts(true, 3.5f));
}

uint64_t g_now = 1000;
int g_lines = 0;
std::function<bool(uint64_t)> g_clear = [](uint64_t) { return true; };
int step(Reach& r, const std::vector<Somebody>& all, uint64_t ms = 60) {
    g_now += ms;
    return r.look(g_now, all, [&](size_t i) { return ++g_lines, g_clear(all[i].who); });
}
Somebody at(uint64_t who, float off, float flat, float up = 0.f) { return {who, off, flat, up}; }
// Does the hint stand for one who stays there a second?
bool shown(float flat, float up = 0.f, float off = 0.2f) {
    Reach r;
    for (int i = 0; i < 17; ++i) step(r, {at(7, off, flat, up)});
    return r.ready(g_now) && r.who() == 7;
}
void howFar() {
    g_clear = [](uint64_t) { return true; };
    check("beside you, across a counter, at the far end of a talk", shown(0.6f) && shown(2.4f) && shown(3.9f));
    check("not from five metres and not from nine", !shown(5.f) && !shown(8.9f));
    check("three steps up, or sitting", shown(2.f, 0.8f) && shown(2.f, -0.6f));
    check("not on another floor, above or below", !shown(1.f, 2.7f) && !shown(1.f, -2.7f) && !shown(3.f, 1.8f));
    check("not at the edge of the view", !shown(2.f, 0.f, 1.05f));
    g_clear = [](uint64_t) { return false; };
    check("not behind a wall, however near", !shown(0.8f));
    g_clear = [](uint64_t) { return true; };
}
void theEdge() {
    Reach r;
    step(r, {at(7, 0.2f, 3.9f)});
    check("found, but the hint waits a moment, and so does the click", r.who() == 7 && !r.ready(g_now));
    for (int i = 0; i < 4; ++i) step(r, {at(7, 0.2f, 3.9f)});
    check("not yet", !r.ready(g_now));
    step(r, {at(7, 0.2f, 3.9f)});
    check("a quarter of a second later", r.ready(g_now));
    bool stays = true;
    for (int i = 0; i < 60; ++i) step(r, {at(7, i % 2 ? 0.95f : 1.1f, i % 2 ? 3.8f : 4.4f, i % 2 ? 1.5f : 1.8f)}), stays = stays && r.ready(g_now);
    check("to and fro over the edge: it does not flicker", stays);
    step(r, {at(7, 0.2f, 4.7f)});
    check("further than that: gone", r.who() == 0 && !r.ready(g_now));
    step(r, {at(7, 0.2f, 4.4f)});
    check("and it comes back only from nearer", r.who() == 0);
    // somebody walks through between you
    for (int i = 0; i < 8; ++i) step(r, {at(7, 0.2f, 3.f)});
    g_clear = [](uint64_t) { return false; };
    stays = true;
    for (int i = 0; i < 4; ++i) step(r, {at(7, 0.2f, 3.f)}), stays = stays && r.ready(g_now);
    check("the line is cut for a quarter of a second: it stays", stays);
    for (int i = 0; i < 4; ++i) step(r, {at(7, 0.2f, 3.f)});
    check("for longer: gone", r.who() == 0);
    g_clear = [](uint64_t) { return true; };
    int looks = 0;
    while (r.who() != 7 && ++looks < 40) step(r, {at(7, 0.2f, 3.f)});
    check("clear again: found within a second", looks < 16, [&] { return std::to_string(looks); });
}
void several() {
    Reach r;
    for (int i = 0; i < 10; ++i) step(r, {at(1, 0.5f, 2.f), at(2, 0.4f, 2.f)});
    check("the one nearer to the middle", r.who() == 2);
    bool same = true;
    for (int i = 0; i < 40; ++i) step(r, {at(1, i % 2 ? 0.45f : 0.5f, 2.f), at(2, 0.5f, 2.f)}), same = same && r.who() == 2;
    check("two side by side do not take turns", same);
    for (int i = 0; i < 6; ++i) step(r, {at(1, 0.1f, 2.f), at(2, 0.5f, 2.f)});
    check("a look at the other one, and it is them", r.who() == 1 && r.ready(g_now));
    g_clear = [](uint64_t who) { return who != 3; };
    same = true;
    for (int i = 0; i < 40; ++i) step(r, {at(3, 0.f, 1.f), at(1, 0.5f, 2.f)}), same = same && r.who() == 1 && r.ready(g_now);
    check("somebody behind a wall in the middle of the view does not take it away from the one beside it", same);
    g_clear = [](uint64_t who) { return who == 9; };
    Reach fresh;
    std::vector<Somebody> all;
    for (uint64_t i = 1; i <= 9; ++i) all.push_back(at(i, 0.1f * static_cast<float>(i), 2.f));
    int looks = 0;
    while (!fresh.who() && ++looks < 60) step(fresh, all);
    check("eight behind a wall, the ninth not: found", fresh.who() == 9 && looks <= 10, [&] { return std::to_string(looks); });
    g_clear = [](uint64_t) { return true; };
}
void theClick() {
    Reach r;
    for (int i = 0; i < 8; ++i) step(r, {at(7, 0.2f, 2.f)});
    check("the button goes down on them and up again", r.ready(g_now) && r.still(g_now, 7));
    step(r, {at(7, 1.4f, 2.f)});
    check("they step aside while it is down: still them", r.still(g_now, 7) && !r.still(g_now, 8) && !r.still(g_now, 0));
    for (int i = 0; i < 6; ++i) step(r, {});
    check("later no more", !r.still(g_now, 7));
    for (int i = 0; i < 8; ++i) step(r, {at(7, 0.2f, 2.f)});
    r.nobody(g_now);
    check("a gun in your hand, a page of the menu: nobody", !r.ready(g_now) && r.who() == 0);
}
void howMuch() {
    Reach r;
    g_clear = [](uint64_t) { return true; };
    std::vector<Somebody> all;
    for (uint64_t i = 1; i <= 12; ++i) all.push_back(at(i, 0.05f * static_cast<float>(i), 2.f));
    g_lines = 0;
    for (int i = 0; i < 167; ++i) step(r, all);
    check("twelve people near, ten seconds: at most nine people a second are looked at", g_lines <= 90 && g_lines > 20, [] { return std::to_string(g_lines); });
    g_clear = [](uint64_t) { return false; };
    Reach walled;
    g_lines = 0;
    for (int i = 0; i < 167; ++i) step(walled, all);
    check("all of them behind a wall: at most one each look", g_lines <= 167, [] { return std::to_string(g_lines); });
    g_clear = [](uint64_t) { return true; };
}
}  // namespace

int main() {
    between(), howFar(), theEdge(), several(), theClick(), howMuch();
    return vtest::finish("talkreachtest");
}
