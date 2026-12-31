// The zoom of the menu's own minimap and its signs that would lie on each other (menu/minimap_follow.h). No game: drives are made up here.
#include "../menu/minimap_follow.h"

#include <functional>
#include <string>

#include "support/check.h"

using namespace vhminimap;
using vtest::check;

namespace {
std::string num(double v) { return std::to_string(v); }
struct Seen { float first = 0, last = 0, low = 1e9f, high = 0, step = 0, jerk = 0; int back = 0; };
// MOMENT(t) for SECONDS at 60 pictures a second. STEP: the largest change of one picture as a share, BACK: how often it turned round.
Seen drive(Follow& f, const FollowChoice& c, float seconds, const std::function<FollowNow(float)>& moment, float each = 1.f / 60.f, bool jump = false) {
    Seen s;
    float was = f.of(moment(0.f), c, each, jump), way = 0.f, speed = 0.f;
    s.first = was;
    for (float t = each; t < seconds; t += each) {
        const float now = f.of(moment(t), c, each), d = (now - was) / was;
        s.step = std::max(s.step, std::fabs(d)), s.jerk = std::max(s.jerk, std::fabs(d - speed)), speed = d;
        if (std::fabs(d) > 1e-5f) s.back += way * d < 0.f, way = d;
        s.low = std::min(s.low, now), s.high = std::max(s.high, now), was = now;
    }
    s.last = was;
    return s;
}
FollowNow car(float kph, float turnIn = -1.f) { return {kph, true, false, 0.f, turnIn, false}; }
FollowNow foot(float kph = 5.f) { return {kph, false, false, 0.f, -1.f, false}; }
FollowNow fly(float kph, float height) { return {kph, true, height > 0.5f, height, -1.f, false}; }

void zoom() {
    const FollowChoice all;
    {
        Follow f;
        const Seen s = drive(f, all, 1.f, [](float) { return foot(); }, 1.f / 60.f, true);
        check("zoom: it is there at once when the map comes up", s.step == 0.f && s.first > 70.f && s.first < 95.f, num(s.first));
    }
    {
        Follow f;
        drive(f, all, 1.f, [](float) { return car(0.f); }, 1.f / 60.f, true);
        const Seen s = drive(f, all, 25.f, [](float t) { return car(std::min(t * 10.f, 140.f)); });
        check("zoom: speeding up, it opens", s.last > s.first * 1.8f, num(s.first) + " to " + num(s.last));
        check("zoom: one way, never back", s.back == 0, std::to_string(s.back));
        check("zoom: no jump, less than 2 percent in a picture", s.step < 0.02f, num(s.step));
        check("zoom: and it does not start with a jerk", s.jerk < 0.004f, num(s.jerk));
    }
    {
        Follow f;
        drive(f, all, 6.f, [](float) { return car(80.f); }, 1.f / 60.f, true);
        const Seen s = drive(f, all, 60.f, [](float t) { return car(80.f + 7.f * std::sin(t * 1.7f) + 3.f * std::sin(t * 9.f)); });
        check("zoom: a speed that wavers does not move it", s.high - s.low < 0.01f, num(s.low) + " to " + num(s.high));
        const Seen light = drive(f, all, 14.f, [](float t) { return car(t < 3.f ? 80.f - t * 26.f : t < 4.f ? 0.f : std::min(80.f, (t - 4.f) * 22.f)); });
        check("zoom: a short stop does not move it", light.back == 0 && light.low > light.first * 0.99f, num(light.low) + " of " + num(light.first) + ", " + std::to_string(light.back));
        const Seen park = drive(f, all, 24.f, [](float) { return car(0.f); });
        check("zoom: a long stop brings it near", park.last < park.first * 0.8f && park.back <= 1, num(park.last));
    }
    {
        Follow f;
        drive(f, all, 5.f, [](float) { return car(60.f, 900.f); }, 1.f / 60.f, true);
        // 60 kph towards a turn 300 m away, round it, and on
        const auto turn = [](float t) {
            const float way = t * 16.67f;
            return car(way < 240.f ? 60.f : way < 340.f ? 40.f : 60.f, way < 300.f ? 300.f - way : 1100.f - way);
        };
        const Seen before = drive(f, all, 9.f, turn);
        check("zoom: far from the turn nothing changes", before.last > before.first * 0.97f, num(before.last));
        const Seen near = drive(f, all, 8.5f, [&](float t) { return turn(9.f + t); });
        check("zoom: it comes near before the turn", near.last < near.first * 0.62f && near.back == 0, num(near.first) + " to " + num(near.last) + ", " + std::to_string(near.back));
        check("zoom: softly", near.step < 0.02f && near.jerk < 0.004f, num(near.step) + ", " + num(near.jerk));
        const Seen after = drive(f, all, 12.f, [&](float t) { return turn(18.f + t); });
        check("zoom: and goes back once behind it", after.last > after.low * 1.4f && after.back <= 1, num(after.last) + ", " + std::to_string(after.back));
        FollowChoice no;
        no.beforeTurn = false;
        Follow g;
        drive(g, no, 5.f, [](float) { return car(60.f); }, 1.f / 60.f, true);
        const Seen off = drive(g, no, 10.f, [](float t) { return car(60.f, 150.f - t * 14.f); });
        check("zoom: not with its switch off", off.high - off.low < 0.01f);
    }
    {
        Follow f;
        drive(f, all, 3.f, [](float) { return fly(60.f, 0.f); }, 1.f / 60.f, true);
        const Seen hop = drive(f, all, 4.f, [](float t) { return fly(60.f, 20.f * std::sin(t * 0.785f)); });
        check("zoom: a hop is no flight", !f.flying() && hop.high - hop.low < 0.01f);
        const Seen up = drive(f, all, 40.f, [](float t) { return fly(180.f, t * 8.f); });
        check("zoom: in the air it goes by the height", f.flying() && up.last > 400.f && up.back == 0 && up.step < 0.02f, num(up.last) + ", " + num(up.step));
        int flips = 0;
        bool was = f.flying();
        for (int i = 0; i < 600; ++i) {
            f.of(fly(100.f, 26.f + 6.f * std::sin(static_cast<float>(i) * 0.2f)), all, 1.f / 60.f);
            flips += f.flying() != was, was = f.flying();
        }
        check("zoom: low over the ground it stays a flight", flips == 0 && was, std::to_string(flips));
        FollowChoice no;
        no.inAir = false;
        Follow g;
        const Seen off = drive(g, no, 40.f, [](float t) { return fly(100.f, t * 8.f); }, 1.f / 60.f, true);
        check("zoom: the height does not count with its switch off", off.last < 260.f, num(off.last));
    }
    {
        FollowChoice no = all;
        no.onFoot = false;
        Follow a, b;
        check("zoom: on foot nearer, and not with its switch off", a.of(foot(), all, 0.f, true) < 0.85f * b.of(foot(), no, 0.f, true));
        no = all, no.bySpeed = false;
        Follow c;
        const float slow = c.of(car(20.f), no, 0.f, true);
        check("zoom: the speed does not count with its switch off", c.of(car(200.f), no, 0.f, true) == slow);
        FollowChoice near = all, wide = all;
        near.step = 0, wide.step = 4;
        check("zoom: your choice counts everywhere", a.of(car(50.f, 40.f), near, 0.f, true) < b.of(car(50.f, 40.f), wide, 0.f, true) && a.of(foot(), near, 0.f, true) < b.of(foot(), wide, 0.f, true));
        Follow d;
        drive(d, all, 2.f, [](float) { return car(50.f); }, 1.f / 60.f, true);
        const Seen look = drive(d, all, 8.f, [](float) { FollowNow n = car(50.f); n.wide = true; return n; });
        const Seen back = drive(d, all, 4.f, [](float) { return car(50.f); });
        check("zoom: looking around opens it at once, and it comes back at once", look.last > look.first * 2.f && back.last < look.last * 0.6f && look.back == 0, num(look.last) + ", " + num(back.last));
    }
    {
        Follow a, b;
        const auto go = [](float t) { return car(std::min(t * 12.f, 120.f)); };
        drive(a, all, 1.f, [](float) { return car(0.f); }, 1.f / 60.f, true), drive(b, all, 1.f, [](float) { return car(0.f); }, 1.f / 60.f, true);
        const float fast = drive(a, all, 12.f, go, 1.f / 144.f).last, slow = drive(b, all, 12.f, go, 1.f / 25.f).last;
        check("zoom: as fast at 25 as at 144 pictures", std::fabs(fast - slow) < fast * 0.03f, num(fast) + " and " + num(slow));
    }
}

void crowd() {
    const auto mark = [](uint64_t key, float u, float v, float metres, bool edge = true, bool first = false) { return CrowdMark{key, {u, v}, 0.08f, metres, edge, first}; };
    Crowd c;
    c.settle({mark(1, 0.f, -0.89f, 900.f, true, true), mark(2, 0.03f, -0.88f, 200.f), mark(3, 0.05f, -0.87f, 300.f), mark(4, 0.89f, 0.f, 400.f)}, -1.f);
    check("edge: your goal keeps its place, whatever is nearer", c.of(1).room == 1.f && c.of(2).room == 0.f && c.of(3).room == 0.f);
    check("edge: it says how many are behind it", c.of(1).more == 2, std::to_string(c.of(1).more));
    check("edge: what stands elsewhere is not touched", c.of(4).room == 1.f && c.of(4).more == 0);
    // thirty places all round: of those that are shown no two lie on each other
    std::vector<CrowdMark> many;
    for (int i = 0; i < 30; ++i) {
        const float a = static_cast<float>(i * i) * 0.37f;
        many.push_back(mark(100 + i, 0.89f * std::sin(a), 0.89f * std::cos(a), 100.f + static_cast<float>((i * 71) % 300)));
    }
    Crowd d;
    d.settle(many, -1.f);
    bool free = true;
    int shown = 0, behind = 0;
    for (size_t i = 0; i < many.size(); ++i) {
        if (d.of(many[i].key).room < 1.f) continue;
        ++shown, behind += d.of(many[i].key).more;
        for (size_t j = 0; j < i; ++j) free = free && (d.of(many[j].key).room < 1.f || apart(many[i].at, many[j].at) >= 0.15f);
    }
    check("edge: no two on each other, and nobody is forgotten", free && shown >= 8 && shown + behind == 30, std::to_string(shown) + " and " + std::to_string(behind));
    // two that are about as far away: who is shown does not change with every step
    Crowd e;
    int changes = 0;
    float was = -1.f;
    for (int i = 0; i < 400; ++i) {
        const float sway = 10.f * std::sin(static_cast<float>(i) * 0.3f);
        e.settle({mark(1, 0.f, 0.89f, 200.f + sway), mark(2, 0.02f, 0.89f, 200.f - sway)}, 1.f / 60.f);
        const float now = e.of(1).room > 0.5f ? 1.f : 0.f;
        changes += was >= 0.f && now != was, was = now;
    }
    check("edge: who is shown does not change to and fro", changes == 0, std::to_string(changes));
    // they part again: softly, and only when there is clearly room
    e.settle({mark(1, 0.f, 0.89f, 200.f), mark(2, 0.155f, 0.89f, 210.f)}, 1.f / 60.f);
    check("edge: a hair of room is not enough", e.of(2).room == 0.f || e.of(1).room == 0.f);
    e.settle({mark(1, 0.f, 0.89f, 200.f), mark(2, 0.3f, 0.89f, 210.f)}, 0.05f);
    const float half = std::min(e.of(1).room, e.of(2).room);
    for (int i = 0; i < 10; ++i) e.settle({mark(1, 0.f, 0.89f, 200.f), mark(2, 0.3f, 0.89f, 210.f)}, 0.05f);
    check("edge: it comes back softly", half > 0.f && half < 0.5f && e.of(1).room == 1.f && e.of(2).room == 1.f, num(half));
    e.settle({}, 0.05f);
    check("edge: what is gone is forgotten", e.of(1).key == 0);

    std::vector<Waiting> w = {{1, 100.f}, {2, 200.f}, {3, 300.f}, {4, 310.f}};
    nearestWait(w, 3);
    const auto waits = [&](uint64_t key) { return std::any_of(w.begin(), w.end(), [&](const Waiting& a) { return a.key == key && a.waits; }); };
    check("edge: the nearest wait", waits(1) && waits(2) && waits(3) && !waits(4));
    for (Waiting& a : w) a.metres = a.key == 4 ? 290.f : a.key == 3 ? 300.f : a.metres;
    nearestWait(w, 3);
    check("edge: a little nearer does not change them", waits(3) && !waits(4));
    for (Waiting& a : w) a.metres = a.key == 4 ? 200.f : a.metres;
    nearestWait(w, 3);
    check("edge: clearly nearer does", !waits(3) && waits(4));
}
}  // namespace

int main() {
    zoom();
    crowd();
    return vtest::finish("minimapfollowtest");
}
