// Auto-drive: first its decisions alone, on made-up drives over a made-up town with lights and a wall, also with other measures than
// ours (the table it prints says how those ended); then the tasks it gives to a made-up game.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../menu/features/autodrive.h"
#include "../menu/features/moving.h"
#include "../menu/features/viewing.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace ad = vinco::autodrive;
using ad::End;
using ad::Task;
using vinco::Outcome;
using vinco::moving::Waypoint;

namespace {

constexpr float kMph = 0.44704f;
bool near2(float a, float b, float by = 0.01f) { return std::fabs(a - b) <= by; }
std::string say(float v) {
    char text[32];
    snprintf(text, sizeof text, "%.2f", v);
    return text;
}
const char* name(End e) {
    constexpr const char* kNames[] = {"drives on", "left", "died", "no waypoint", "arrived", "stuck"};
    return kNames[static_cast<int>(e)];
}

// ---- The styles -------------------------------------------------------------------------------------------------------
void styles() {
    const auto has = [](int style, uint32_t bits) { return (ad::flagsOf(style) & bits) == bits; };
    const auto none = [](int style, uint32_t bits) { return (ad::flagsOf(style) & bits) == 0; };
    check("style: careful and normal stop at red lights", has(0, ad::kStopAtLights) && has(1, ad::kStopAtLights));
    check("style: hurried and ignores lights do not", none(2, ad::kStopAtLights) && none(3, ad::kStopAtLights));
    check("style: careful overtakes nobody", none(0, ad::kSwerveRoundCars | ad::kAgainstTraffic));
    check("style: only hurried takes the other side", has(2, ad::kAgainstTraffic | ad::kSwerveRoundCars) && none(1, ad::kAgainstTraffic) && none(3, ad::kAgainstTraffic));
    check("style: ignores lights is normal but for the lights", ad::flagsOf(3) == (ad::flagsOf(1) & ~static_cast<uint32_t>(ad::kStopAtLights)));
    for (int i = 0; i < ad::kStyles; ++i) {
        const std::string who = std::string("style: ") + ad::styleName(i);
        check(who + ": stops for cars and people, steers round people and things, round what blocks the lane",
              has(i, ad::kStopForCars | ad::kStopForPeople | ad::kRoundPeople | ad::kRoundThings | ad::kRoundParkedCars | ad::kChangeLanes));
        check(who + ": does not leave the road, nor drive backwards, nor take the line by itself", none(i, 256u | 1024u | 0x200000u | 0x400000u | ad::kAlongTheLine));
    }
    check("style: a number that is none is normal", ad::flagsOf(-1) == ad::flagsOf(1) && ad::flagsOf(4) == ad::flagsOf(1));
}

// ---- Single decisions -------------------------------------------------------------------------------------------------
struct Try {  // a drive whose looks are written by hand
    ad::Drive d;
    ad::Seen s;
    ad::Step last;
    explicit Try(float metres, ad::Way way = ad::Way::waypoint, int style = 3) {
        d.way = way, d.style = style, d.chosen = 50.f * kMph;
        s.waypoint = Waypoint::found, s.waypointAt = {0, 0, 0}, s.passed = 0, s.car = {metres, 0, 30}, s.speed = 20;
        last = ad::next(d, s);
        s.passed = 250;
    }
    ad::Step look() { return last = ad::next(d, s); }
    ad::Step at(float x, float y = 0.f) { return s.car = {x, y, 30}, look(); }
    int stand(int looks) {  // how many tasks that gives; stops at the end of the drive
        int tasks = 0;
        for (int i = 0; i < looks && last.end == End::none; ++i) tasks += look().give;
        return tasks;
    }
};
constexpr int kLooksStand = 48, kLooksRed = 180;  // 12 s and 45 s

void line() {
    {
        Try t(2000);
        check("drive: begins along the line", t.last.give && t.d.task == Task::line && near2(t.d.pace, 50 * kMph) && near2(t.d.metres, 2000));
        const ad::Step s = t.at(1990);
        check("drive: nothing on the way", s.end == End::none && !s.give && !s.pace);
        int tasks = 0, paces = 0;
        for (float x = 1980; x > 76; x -= 5) tasks += t.at(x).give, paces += t.last.pace;
        check("drive: near, still on the line", t.d.task == Task::line && tasks == 0);
        check("drive: slower towards the goal, in few steps", paces >= 1 && paces <= 5 && t.d.pace < 50 * kMph, std::to_string(paces));
        t.at(74);
        check("drive: the last block by goal, slowly", t.last.give && t.d.task == Task::place && t.d.goal.x == 0.f && t.d.pace <= ad::paceAt(74) + 0.01f && t.d.pace < 17, say(t.d.pace));
        t.s.speed = 5;
        check("drive: by goal it is given once", !t.at(60).give && !t.at(40).give && t.at(20).end == End::none);
        check("drive: arrived within half a road and half a second of rolling", t.at(12.6f).end == End::none && t.at(12.4f).end == End::arrived);
        t.s.speed = 0;
        Try stop(300);
        stop.s.speed = 0;
        check("drive: whoever stands is there within 10 m", stop.at(12).end == End::none && stop.at(9.9f).end == End::arrived);
        Try fast(300);
        fast.s.speed = 60;
        check("drive: too fast is there earlier, but not more than 10 m", fast.at(21).end == End::none && fast.at(19.9f).end == End::arrived);
    }
    {
        Try slow(3000);
        slow.d.chosen = 20 * kMph, slow.d.pace = 20 * kMph;
        check("drive: a slow car is not made faster there", !slow.at(90).pace && near2(slow.d.pace, 20 * kMph) && slow.at(74).give && slow.d.pace <= 20 * kMph);
    }
    {
        Try t(60);
        check("drive: a near goal begins by goal", t.last.give && t.d.task == Task::place);
        Try there(4);
        check("drive: over before it began: you stand there", there.last.end == End::arrived);
    }
    {  // the road beside the waypoint
        Try t(400);
        t.s.road = true, t.s.roadAt = {121, 0, 12};
        t.look();
        check("road: farther than 120 m from the waypoint: one answer is not enough", !t.d.hasRoad && t.d.goal.x == 0.f);
        Try field = t;
        field.s.roadAt = {150, 0, 12};
        check("road: nor are two different ones", (field.look(), !field.d.hasRoad));
        field.s.roadAt = {151, 0, 12}, field.look();
        check("road: the same one twice, and the car is near: no road goes nearer to the waypoint", field.d.hasRoad && field.d.goal.x == 151.f && !field.last.give);
        field.s.roadAt = {90, 0, 12}, field.look();
        check("road: a better one takes its place", field.d.goal.x == 90.f);
        Try bay(700);
        bay.s.road = true, bay.s.roadAt = {690, 0, 12}, bay.look(), bay.look();
        check("road: far from the waypoint the nearest loaded one is not the waypoint's, also when the car is on it", !bay.d.hasRoad && bay.last.end == End::none);
        bay.d.task = Task::place, bay.look();
        check("road: ... but when the car was sent to the waypoint and is there, it is as near as a road goes", bay.last.end == End::arrived);
        t.s.roadAt = {0, 60, 12};
        t.look();
        check("road: within 120 m it is the goal", t.d.hasRoad && t.d.goal.y == 60.f && t.d.goal.z == 12.f && !t.last.give);
        t.s.roadAt = {0, 52, 12};
        t.look();
        check("road: a little nearer changes nothing", t.d.goal.y == 60.f);
        t.at(70);
        check("drive: the road next to the waypoint becomes the goal", t.last.give && t.d.task == Task::place && t.d.goal.y == 60.f);
        t.s.roadAt = {0, 30, 12};
        check("drive: by goal the task is given anew for a better one", t.look().give && t.d.goal.y == 30.f && !t.look().give);
        t.s.speed = 0;
        Try there = t;
        check("drive: arrived on that road", there.at(5, 35).end == End::arrived);
        check("drive: or at the waypoint itself", t.at(5, 5).end == End::arrived);
    }
    {  // who ends it
        Try t(2000);
        t.s.atWheel = false;
        check("drive: you left the wheel", t.look().end == End::leftWheel);
        t.s.alive = false;
        check("drive: you died", t.look().end == End::died);
        Try c(2000, ad::Way::cruise);
        check("drive: cruising: around, as fast as chosen", c.last.give && c.d.task == Task::around && near2(c.d.pace, 50 * kMph));
        c.s.waypoint = Waypoint::none;
        bool quiet = true;
        for (int i = 0; i < 40; ++i) quiet = quiet && !c.at(2000.f - 9.f * static_cast<float>(i)).give && c.last.end == End::none;
        check("drive: cruising needs no waypoint", quiet);
        c.s.atWheel = false;
        check("drive: cruising: you left the wheel", c.look().end == End::leftWheel);
    }
    {  // the waypoint goes or moves
        Try t(2000);
        t.s.waypoint = Waypoint::none;
        check("drive: one or two looks without a waypoint are nothing", t.look().end == End::none && t.look().end == End::none);
        t.s.waypoint = Waypoint::found, t.look(), t.s.waypoint = Waypoint::none;
        t.look(), t.look();
        check("drive: the third in a row: no waypoint any more", t.last.end == End::none && t.look().end == End::noWaypoint);
        Try map(2000);
        map.s.waypoint = Waypoint::none, map.s.passed = 0;
        for (int i = 0; i < 40; ++i) map.look();
        check("drive: gone while the world stands still is nothing: its map is open", map.last.end == End::none && !map.last.give);
        map.s.waypoint = Waypoint::found, map.s.waypointAt = {0, 900, 0};
        check("drive: ... and the one that is set there is the new goal", map.look().give && map.d.waypoint.y == 900.f);
        map.s.waypoint = Waypoint::none, map.s.passed = 250;
        map.look(), map.look();
        check("drive: ... none is set there: ended when the world goes on", map.last.end == End::none && map.look().end == End::noWaypoint);
        Try u(2000);
        u.s.waypoint = Waypoint::unreadable;
        bool on = true;
        for (float x = 1995; x > 1500; x -= 5) on = on && u.at(x).end == End::none;
        check("drive: a waypoint that cannot be read ends nothing", on && !u.last.give);
        Try n(200);
        n.at(70), n.s.waypoint = Waypoint::none;
        n.s.speed = 5;
        bool goesOn = true;
        for (float x = 66; x > 13; x -= 2) goesOn = goesOn && n.at(x).end == End::none && !n.last.give;
        check("drive: the waypoint goes away in the last block: on to the goal, it is known", goesOn, name(n.last.end));
        Try led = n;
        check("drive: ... and arrived there, not earlier", n.at(12).end == End::arrived);
        check("drive: ... led away from it again: no waypoint any more", led.at(76).end == End::noWaypoint);
        Try m(2000);
        m.s.waypointAt = {0, 30, 0};
        check("drive: moved by 30 m: the same one", !m.look().give && m.d.waypoint.y == 0.f);
        m.at(1000), m.at(74);
        m.s.waypointAt = {0, 31, 0};
        m.s.car = {500, 0, 0};
        check("drive: moved by more: a new goal, along the line again", m.look().give && m.d.task == Task::line && m.d.waypoint.y == 31.f && !m.d.hasRoad);
        m.s.car = {900, 0, 0};
        check("drive: you were moved: begun again", m.look().give && m.d.task == Task::line && m.d.tries == 0);
    }
}
// Question 714, 2026-12-28, 03:14: 74 m before the waypoint, 100 m of the line to go. It was sent to the waypoint itself and stood on the crossing.
void toTheEndOfTheLine() {
    const std::vector<Vector3> map = {{300, 0, 0}, {60, 0, 0}, {60, 60, 0}, {0, 60, 0}};
    const auto begin = [&] {
        Try t(300);
        t.s.waypointAt = {0, 64, 0}, t.s.line = map;
        t.d = ad::Drive{}, t.d.way = ad::Way::waypoint, t.d.style = 1, t.d.chosen = 16.f;
        t.s.passed = 0, t.look(), t.s.passed = 250;
        return t;
    };
    const auto inTheBlock = [&] {  // 69 m before the waypoint, 90 m of the line to go
        Try t = begin();
        for (float x = 296; x >= 60; x -= 4) t.at(x);
        t.at(60, 30);
        return t;
    };
    const ad::OnLine o = ad::onLine(map, {62, 30, 0});
    check("line's end: where you are on it", o.any && near2(o.off, 2) && near2(o.along, 270) && near2(o.left, 90) && o.points == 2, say(o.left));
    check("line's end: a point further on", near2(ad::pointOf(map, 310).x, 50) && near2(ad::pointOf(map, 310).y, 60) && ad::pointOf(map, 999).x == 0.f && ad::pointOf({}, 5).x == 0.f);
    check("line's end: none is none", !ad::onLine({}, {1, 2, 3}).any && !ad::onLine({{1, 1, 1}}, {1, 2, 3}).any);

    Try t = begin();
    int tasks = 0;
    for (float x = 296; x >= 60; x -= 4) tasks += t.at(x).give;
    for (float y = 4; y <= 60; y += 4) tasks += t.at(60, y).give;
    for (float x = 56; x > 24; x -= 4) tasks += t.at(x, 60).give;
    check("line's end: along it, also in the last block", tasks == 0 && t.d.task == Task::line, std::to_string(tasks));
    check("line's end: its last 20 m to the road it ends on", t.at(20, 60).give && t.d.task == Task::place && t.d.hasRoad && t.d.goal.x == 0.f && t.d.goal.y == 60.f);

    t = inTheBlock();
    t.s.line.clear();
    check("line's end: gone for two looks is still there", !t.look().give && !t.look().give && t.d.task == Task::line);
    check("line's end: gone: from point to point of the last one", t.look().give && t.d.task == Task::points && near2(t.d.point.x, 60) && near2(t.d.point.y, 60), say(t.d.point.y));
    check("line's end: the next point before it is reached", !t.at(60, 44).give && t.at(60, 47).give && near2(t.d.point.x, 43), say(t.d.point.x));
    t.s.speed = 5, t.at(50, 60), t.at(34, 60);
    check("line's end: then the place", t.at(18, 60).give && t.d.task == Task::place && t.d.goal.y == 60.f);
    t = inTheBlock();
    t.s.line.clear(), t.s.waypoint = Waypoint::none, t.stand(6);
    check("line's end: line and waypoint gone in the last block: it goes on", t.last.end == End::none && t.d.task == Task::points);

    t = inTheBlock();
    t.d.task = Task::place, t.look();
    check("line's end: sent to the place, stands 8 s with nothing before it: back to the line", t.stand(30) == 0 && t.stand(2) == 1 && t.d.task == Task::line && t.d.tries == 1 && !t.d.passing);
    check("line's end: stands there as well: point by point, not the place again", t.stand(kLooksStand) == 1 && t.d.task == Task::points && t.d.tries == 2);
    t.d.tries = 4, t.d.stood = 0;
    check("line's end: and not for ever", t.stand(kLooksStand) == 0 && t.last.end == End::stuck);
    t = inTheBlock();
    t.d.task = Task::place, t.s.ahead.light = true, t.look();
    check("line's end: at a light it waits", t.stand(40) == 0 && t.d.task == Task::place);
    t = inTheBlock();
    check("line's end: beside the line it does not count", t.at(20, 20).give && t.d.task == Task::place);
}

void patience() {
    {  // round and round, 1000 m away: 600 m of driving are nothing, then the rest by goal
        Try t(1000);
        float turn = 0, driven = 0;
        while (driven < 590) turn += 0.01f, driven += 10, t.at(1000 * std::cos(turn), 1000 * std::sin(turn));
        check("drive: 590 m of driving without coming nearer: patience", t.d.task == Task::line, say(t.d.driven));
        for (int i = 0; i < 3; ++i) turn += 0.01f, t.at(1000 * std::cos(turn), 1000 * std::sin(turn));
        check("drive: 600 m: the rest by goal", t.d.task == Task::place);
        const int before = t.stand(4);
        check("drive: and only once", before == 0);
        int tasks = 0;
        for (int i = 0; i < 1000 && t.last.end == End::none; ++i) turn += 0.01f, tasks += t.at(1000 * std::cos(turn), 1000 * std::sin(turn)).give;
        check("drive: by goal round and round as well: four more tasks, then it gives up", tasks == 4 && t.last.end == End::stuck, std::to_string(tasks));
    }
    {
        Try long_(6000);  // far away a way round may be longer: half of what is left, 1500 m at most
        float turn = 0;
        for (float driven = 0; driven < 1480; driven += 10) turn += 10.f / 6000, long_.at(6000 * std::cos(turn), 6000 * std::sin(turn));
        check("drive: far away there is more patience", long_.d.task == Task::line);
        for (int i = 0; i < 4; ++i) turn += 10.f / 6000, long_.at(6000 * std::cos(turn), 6000 * std::sin(turn));
        check("drive: but not for ever", long_.d.task == Task::place);
    }
    {
        Try t(1000, ad::Way::waypoint, 0);
        t.stand(kLooksRed - 10);
        check("drive: standing does not count against the line", t.d.task == Task::line && t.d.driven == 0.f);
        float turn = 0;
        for (float driven = 0; driven < 500; driven += 10) turn += 0.01f, t.at(1000 * std::cos(turn), 1000 * std::sin(turn));
        t.at(980 * std::cos(turn), 980 * std::sin(turn));
        check("drive: 20 m nearer: counted anew", t.d.driven == 0.f);
    }
    {
        Try t(400);
        t.at(300), t.at(200), t.at(150), t.at(200), t.at(224);
        check("drive: 75 m farther again: patience", t.d.task == Task::line);
        check("drive: more: the rest by goal", t.at(226).give && t.d.task == Task::place);
        Try u(400);
        u.at(300), u.at(230), u.at(300), u.at(400);
        check("drive: never nearer than 225 m: it may go round", u.d.task == Task::line);
    }
    {
        Try t(1000);
        check("stands: 12 s of patience", t.stand(kLooksStand - 1) == 0);
        check("stands: another way", t.look().give && t.d.task == Task::place && !t.d.passing && t.d.tries == 1);
        check("stands: then past it", t.stand(kLooksStand) == 1 && t.d.task == Task::place && t.d.passing);
        check("stands: the line again", t.stand(kLooksStand) == 1 && t.d.task == Task::line && !t.d.passing);
        check("stands: and past it there: four times", t.stand(kLooksStand) == 1 && t.d.task == Task::line && t.d.passing && t.d.tries == 4 && t.last.end == End::none);
        check("stands: then it is stuck", t.stand(kLooksStand) == 0 && t.last.end == End::stuck);
        for (const int style : {0, 1}) {
            Try c(1000, ad::Way::waypoint, style);
            check(std::string("stands: ") + ad::styleName(style) + " waits 45 s at a red light", c.stand(kLooksRed - 1) == 0 && c.look().give);
            check("stands: not longer after that", c.stand(kLooksStand) == 1);
        }
    }
    {  // what stands before it
        Try p(1000, ad::Way::waypoint, 1);
        p.s.ahead = {ad::Block::empty, 6, 1, false};
        check("ahead: a car with nobody in it: 12 s, then past it on the same way", p.stand(kLooksStand - 1) == 0 && p.look().give && p.d.task == Task::line && p.d.passing);
        const auto way = [](const Try& t) { return std::pair(t.d.task, t.d.passing); };
        std::vector<std::pair<Task, bool>> seen{way(p)};
        for (int i = 0; i < 3; ++i) p.stand(kLooksStand), seen.push_back(way(p));
        bool differ = true;
        for (std::size_t i = 0; i < seen.size(); ++i) differ = differ && std::count(seen.begin(), seen.end(), seen[i]) == 1;
        check("ahead: four tries, no two the same", differ && p.d.tries == 4 && p.last.end == End::none);
        check("ahead: then it is stuck", (p.stand(kLooksStand), p.last.end == End::stuck));

        Try o(1000, ad::Way::waypoint, 1);
        o.s.ahead = {ad::Block::empty, 6, 1, false};
        o.stand(kLooksStand), o.s.ahead = {};
        o.at(990);
        check("ahead: on its way past it still may", o.d.passing && !o.last.style && o.d.tries == 0);
        check("ahead: 40 m on it keeps to its side again", o.at(959).style && !o.d.passing && !o.last.give && !o.at(950).style);

        Try r(1000, ad::Way::waypoint, 1);
        r.s.ahead = {ad::Block::waits, 6, 3, true};
        check("ahead: a light: 90 s without a new task", r.stand(360) == 0 && r.d.tries == 0 && r.last.end == End::none);
        check("ahead: a light for ever is none: then 45 s more", r.stand(kLooksRed - 1) == 0 && r.look().give && r.d.tries == 1);
        Try green(1000, ad::Way::waypoint, 1);
        green.s.ahead = {ad::Block::waits, 6, 3, true};
        green.stand(300), green.s.ahead.light = false;
        check("ahead: green: the queue has its time", green.stand(kLooksRed - 1) == 0 && green.d.tries == 0);
        Try q(1000, ad::Way::waypoint, 1);
        q.s.ahead = {ad::Block::waits, 6, 3, false};
        check("ahead: a driver waits and there is no light: 45 s, then another way on its own side", q.stand(kLooksRed - 1) == 0 && q.look().give && q.d.task == Task::place && !q.d.passing);
        Try c(1000, ad::Way::cruise, 1);
        c.s.ahead = {ad::Block::empty, 6, 1, false};
        check("ahead: cruising: past it, and it stays cruising", (c.stand(kLooksStand), c.d.passing) && c.d.task == Task::around);

        const float east = -1.5707963f;
        check("lane: before you", near2(ad::inLane({10, 5, 0}, east, {17, 5.5f, 0.4f}), 7));
        check("lane: not behind you, beside you, above you or far away", ad::inLane({10, 5, 0}, east, {3, 5, 0}) < 0 && ad::inLane({10, 5, 0}, east, {17, 8.5f, 0}) < 0 &&
              ad::inLane({10, 5, 0}, east, {17, 5, 6}) < 0 && ad::inLane({10, 5, 0}, east, {60, 5, 0}) < 0);
        // by the real widths
        const ad::Body muscle{1.f, 2.5f}, van{1.05f, 2.7f}, lorry{1.3f, 5.f};
        const auto gapTo = [&](float ahead, float right, const ad::Body& its, float turned = 0.f) {  // the car looks along x, so right is -y
            return ad::inTheWay({10, 5, 0}, east, muscle, {10 + ahead, 5 - right, 0}, east + turned, its);
        };
        check("width: the parked van of 2026-12-28, 1.5 m to the right, its front to you", near2(gapTo(5.2f, 1.5f, van, 3.14159f), 5.2f));
        check("width: a van 2.2 m beside is in the way, and was not before", gapTo(5.2f, 2.2f, van) > 0 && ad::inLane({10, 5, 0}, east, {15.2f, 2.8f, 0}) < 0);
        check("width: a car in the next lane is not, on either side", gapTo(6, 3.5f, muscle) < 0 && gapTo(6, -3.5f, muscle) < 0 && gapTo(6, 3.f, lorry) < 0);
        check("width: a car across the road is as wide as it is long", gapTo(6, 3.f, muscle, 1.5708f) > 0 && gapTo(6, 4.f, muscle, 1.5708f) < 0);
        check("width: not behind you, above you or far away", gapTo(-5, 0, van) < 0 && gapTo(60, 0, van) < 0 && ad::inTheWay({10, 5, 0}, east, muscle, {15, 5, 6}, east, van) < 0);
        const ad::Place spot = ad::placeOf({10, 5, 0}, east, {15, 3.5f, 0});
        check("width: ahead and to the right", near2(spot.ahead, 5) && near2(spot.right, 1.5f), say(spot.ahead) + " " + say(spot.right));
        // going back
        check("back: 4 m, 5 s, or something behind it", ad::back(3.9f, 2500, true) == ad::Backing::goesOn && ad::back(4.f, 2500, true) == ad::Backing::done &&
              ad::back(2, 5000, true) == ad::Backing::done && ad::back(1, 700, false) == ad::Backing::done);
        check("back: something holds it", ad::back(0.1f, 1400, true) == ad::Backing::goesOn && ad::back(0.1f, 1500, true) == ad::Backing::done);
        for (const ad::Block what : {ad::Block::empty, ad::Block::thing, ad::Block::none}) {
            Try b(1000, ad::Way::waypoint, 3);
            b.s.ahead = {what, 5, 1, false}, b.s.behindFree = true;
            const std::string kind = std::to_string(static_cast<int>(what));
            check("back: not at the first try, " + kind, b.stand(kLooksStand) == 1 && !b.last.back);
            check("back: at the second, and then past it, " + kind, b.stand(kLooksStand) == 1 && b.last.back && b.d.passing && b.d.tries == 2);
            int backs = 0;
            while (b.last.end == End::none) b.look(), backs += b.last.back;
            check("back: once in a place, then it is stuck as before, " + kind, backs == 0 && b.last.end == End::stuck);
        }
        const auto backs = [](ad::Ahead a, bool free) {
            Try b(1000, ad::Way::waypoint, 3);
            b.s.ahead = a, b.s.behindFree = free;
            int n = 0;
            for (int i = 0; i < 2000 && b.last.end == End::none; ++i) b.look(), n += b.last.back;
            return n;
        };
        check("back: not with something behind it", backs({ad::Block::empty, 5, 1, false}, false) == 0);
        check("back: not from behind somebody who waits, nor at a light", backs({ad::Block::waits, 5, 1, false}, true) == 0 && backs({ad::Block::empty, 5, 1, true}, true) == 0);
        {
            Try b(1000, ad::Way::waypoint, 3);
            b.s.ahead = {ad::Block::empty, 5, 1, false}, b.s.behindFree = true;
            b.stand(2 * kLooksStand), b.at(990), b.stand(kLooksStand);
            check("back: in another place it may again", b.stand(kLooksStand) == 1 && b.last.back);
        }
        check("ahead: the words for a wall", ad::wordsOf({ad::Block::thing, 0.4f, 0, false}) == "something that is no car 0.4 m before the bumper, at no light the game tells of");
        check("ahead: its words", ad::wordsOf({ad::Block::waits, 6.94f, 3, true}) == "a car with a driver 6.9 m ahead, 3 in the row, at a light" &&
              ad::wordsOf({}) == "nothing within 14 m in this lane, at no light the game tells of", ad::wordsOf({}));
    }
    {
        Try t(1000);
        t.stand(2 * kLooksStand);
        t.at(1000.5f), t.at(1001), t.at(1001.5f);
        check("stands: creeping on by half a metre is not free", t.d.tries == 2);
        t.at(1009.5f);
        check("stands: free again: the tries begin anew", t.d.tries == 0 && t.d.stood == 0);
    }
    {
        Try w(1000);
        int tasks = 0, looks = 0;
        for (; w.last.end == End::none && looks < 1000; ++looks) tasks += w.at(1000.f + static_cast<float>(looks % 5)).give;  // the wheels turn, it shuffles 4 m to and fro
        check("wall: wheels that turn on the spot are standing, too", tasks == 4 && looks == 5 * kLooksStand, std::to_string(looks));
        check("wall: and it is stuck in the end", w.last.end == End::stuck);
        Try p(1000);
        p.s.passed = 0;
        check("pause: while the world stands nobody is stuck", p.stand(5000) == 0 && p.last.end == End::none);
    }
}
void pace() {
    check("pace: at the goal the last pace", near2(ad::paceAt(0), 4) && near2(ad::paceAt(16), 4));
    bool holds = true, rises = true;
    for (float d = 10; d < 1500; d += 1) {
        const float v = ad::paceAt(d), stop = v * 1.f + (v * v - 16.f) / (2.f * 2.5f);
        holds = holds && (v <= 4.001f || stop <= d - 16.f + 0.1f), rises = rises && ad::paceAt(d + 1) >= v;
    }
    check("pace: a second later and with 2.5 m/s2 it has the last pace in time, from everywhere", holds);
    check("pace: farther away never slower", rises);
    check("pace: 100 mph need less than 470 m", ad::paceAt(470) >= 100 * kMph && ad::paceAt(400) < 100 * kMph, say(ad::paceAt(470)));
    Try t(60);
    check("pace: 60 m away it still goes slowly", t.d.pace < 15 && t.d.pace > 4, say(t.d.pace));
    const float was = t.d.pace;
    check("pace: a small change is not sent", !t.at(64).pace && t.d.pace == was);
    check("pace: farther away it may go faster again", t.at(110).pace && t.d.pace > was + 2);
}

// ---- Indicators and parking, alone ------------------------------------------------------------------------------------
constexpr float kHalfTurn = 3.14159265f;
void turns() {
    using ad::Turn;
    const auto at = [](float rate, float speed) { return ad::turning(1.f + rate * 0.25f, 1.f, speed, 0.25f); };
    check("turn: more than 0.18 rad/s to the left is left, to the right is right", at(0.19f, 8) == Turn::left && at(-0.19f, 8) == Turn::right);
    check("turn: less is a bend of the road", at(0.17f, 8) == Turn::none && at(-0.17f, 8) == Turn::none);
    check("turn: from 2 to 14 m/s, both sides", at(0.3f, 2) == Turn::left && at(0.3f, 14) == Turn::left && at(0.3f, 1.9f) == Turn::none && at(0.3f, 14.1f) == Turn::none);
    check("turn: over the seam of the circle", ad::turning(-kHalfTurn + 0.03f, kHalfTurn - 0.03f, 8, 0.25f) == Turn::left && ad::turning(kHalfTurn - 0.03f, -kHalfTurn + 0.03f, 8, 0.25f) == Turn::right);
    check("turn: no time and no number is no turn", ad::turning(2, 1, 8, 0) == Turn::none && ad::turning(std::nanf(""), 1, 8, 0.25f) == Turn::none);

    ad::Blinking b;
    float heading = 0;
    const auto look = [&](float rate, uint32_t ms = 200) { const float before = heading; heading += rate * static_cast<float>(ms) / 1000.f; return ad::blink(b, heading, before, 8, ms); };
    check("indicator: on when the turn begins", look(0.05f) == Turn::none && look(0.4f) == Turn::left);
    check("indicator: stays while it still turns a little", look(0.1f) == Turn::left && look(0.1f, 2000) == Turn::left);
    check("indicator: stays 0.6 s after it", look(0) == Turn::left && look(0.05f) == Turn::left && look(-0.05f) == Turn::left);
    check("indicator: out after 0.8 s straight on", look(0) == Turn::none);
    look(0.4f), look(0), look(0), look(0), look(0.1f);
    check("indicator: the time begins anew when it goes on turning", look(0) == Turn::left && look(0) == Turn::left && look(0) == Turn::left && look(0) == Turn::none);
    look(0.4f);
    check("indicator: a turn the other way takes over", look(-0.4f) == Turn::right);
    check("indicator: nothing changes while the world stands", ad::blink(b, 2, 1, 8, 0) == Turn::right);
}
void places() {
    float along = 9;
    const ad::RoadPoint north{{100, 200, 5}, 0.f};  // leads along y
    check("park: the way of the road when you drive with it", ad::roadAlong(north, {102, 210, 5}, 0.1f, &along) && near2(along, 0));
    const Vector3 first = ad::parkPlace(north, along, {102, 210, 5}, 0), second = ad::parkPlace(north, along, {102, 210, 5}, 1);
    check("park: 12 m ahead, 2.8 m right of the middle", near2(first.x, 102.8f) && near2(first.y, 222) && near2(first.z, 5), say(first.x) + ", " + say(first.y));
    check("park: the next one 12 m on", near2(second.x, 102.8f) && near2(second.y, 234));
    check("park: against the way it is told", ad::roadAlong(north, {98, 210, 5}, kHalfTurn, &along) && near2(std::cos(along), -1));
    {  // the van of 2026-12-28 as it was measured: 11.0 m on, 1.8 m to the right, 2.8 m wide
        const ad::Body van{1.4f, 3.f}, car{1.f, 2.4f};
        const ad::Round l = ad::roundIt({11.f, 1.8f}, car, van, true), r = ad::roundIt({11.f, 1.8f}, car, van, false);
        check("round: the van of the yard: to the left it fits, to the right the curve is too tight", l.can && near2(l.right, -1.f) && near2(l.first, 5.1f) && !r.can, say(l.right) + ", " + say(l.first));
        check("round: from 6.8 m there is no room for the curve", !ad::roundIt({6.8f, 1.9f}, car, van, true).can);
        {  // the second run of that day: 7.3 m on, 2.8 m to the right, 2.8 m wide, turned a little, free to the left
            const ad::Body turned = ad::turnedBody(van, 0.25f);
            const ad::Round now = ad::roundIt({7.3f, 2.8f}, car, turned, true);
            const float more = ad::backFor(now);
            check("round: the second van: too near by a little, not by a whole lane", !now.can && now.right < -0.4f && now.right > -1.f && more > 1.f && more < 4.f, say(now.right) + ", " + say(now.first) + ", " + say(more));
            check("round: and from there it can", ad::roundIt({7.3f + more, 2.8f}, car, turned, true).can && !ad::roundIt({7.3f + more - 0.5f, 2.8f}, car, turned, true).can && ad::backFor(ad::roundIt({7.3f + more, 2.8f}, car, turned, true)) == 0.f);
        }
        check("curve: longer the farther aside, and never without a number", near2(ad::curveFor(0), 1) && ad::curveFor(-1) > 4.5f && ad::curveFor(1) < 4.7f && ad::curveFor(3) > ad::curveFor(2) && near2(ad::curveFor(40), 11));
        check("back: farther takes longer", ad::back(6, 7000, true, 8) == ad::Backing::goesOn && ad::back(6, 10000, true, 8) == ad::Backing::done && ad::back(8, 100, true, 8) == ad::Backing::done);
        const ad::Body across = ad::turnedBody(van, 1.5707963f);
        check("round: a car that stands across is as wide as it is long", near2(across.wide, 3.f) && near2(across.along, 1.4f));
    }
    const Vector3 back = ad::parkPlace(north, along, {98, 210, 5}, 0);
    check("park: ... then the right side is the other one", near2(back.x, 97.2f) && near2(back.y, 198), say(back.x) + ", " + say(back.y));
    check("park: not across the road", !ad::roadAlong(north, {102, 210, 5}, 0.4f, &along) && ad::roadAlong(north, {102, 210, 5}, 0.3f, &along));
    check("park: not from more than half a road beside it", ad::roadAlong(north, {109.9f, 210, 5}, 0, &along) && !ad::roadAlong(north, {110.1f, 210, 5}, 0, &along));
    check("park: no number is no road", !ad::roadAlong({{100, 200, 5}, std::nanf("")}, {102, 210, 5}, 0, &along));
    check("park: the road goes straight on there", ad::sameRoad({{100, 230, 5}, 0}, 0, first) && ad::sameRoad({{100, 230, 5}, kHalfTurn}, 0, first));
    check("park: a bend or a side street is no place", !ad::sameRoad({{100, 230, 5}, 0.4f}, 0, first) && !ad::sameRoad({{105, 222, 5}, kHalfTurn / 2}, 0, first));
    check("park: nor another road beside it", !ad::sameRoad({{97.9f, 230, 5}, 0}, 0, first) && ad::sameRoad({{98.1f, 230, 5}, 0}, 0, first));

    ad::Parking p{true, {0, 0, 0}, 0};
    check("park: rolling is not standing", ad::park(p, {0, 1, 0}, 0.4f, 250) == ad::Parked::goesOn);
    check("park: standing elsewhere is not there", ad::park(p, {0, 3.6f, 0}, 0, 250) == ad::Parked::goesOn && ad::park(p, {0, 3.4f, 0}, 0.3f, 250) == ad::Parked::stands);
    p.went = 14500;
    check("park: 15 s and no longer", ad::park(p, {0, 9, 0}, 0, 499) == ad::Parked::goesOn && ad::park(p, {0, 9, 0}, 0, 1) == ad::Parked::gaveUp);
}

// ---- Whole drives over a made-up town ---------------------------------------------------------------------------------
using Road = std::vector<Vector3>;
float gap(const Vector3& a, const Vector3& b) { return vinco::onTheMap(a.x - b.x, a.y - b.y); }

struct Light { Vector3 at; float red, green; };  // seconds; begins with red
struct Town {
    const char* name;
    Road line;                   // what the map draws; the car goes on along its last piece for ever
    Vector3 waypoint, road;      // the road beside it
    float mph = 50;
    int style = 1;
    std::vector<Light> lights;
    Vector3 wall{};
    int wallGives = 0;           // after so many tasks that were given at it; 0: there is no wall; 99: never
    bool shuffles = false;       // at the wall it backs up 4 m and tries once more, again and again
    float jam[2] = {0, 0};       // between these x nothing goes faster than 0.7 m/s
    bool circles = false;        // no line on the map: "along the line" is a round trip along `line`
    End end = End::arrived;      // how it has to end
    bool field = false;          // no way from the road to the waypoint: a task to it ends at the road
};
struct Report {
    End end = End::none;
    float seconds = 0, speed = 0, off = 0, hardest = 0;  // at the end; where it stands then, from the goal; m/s2
    int tasks = 0, paces = 0;
    bool ranLight = false;
};
// A driver who does what he is told: takes a new speed after half a second, gains 3 m/s2, brakes for it with what is needed for 1 s,
// stops at red lights if his style says so, and at the wall.
// READ: the line the map draws can be read, as far as it ends near the waypoint. GOES: only until 90 m before the waypoint.
enum class Reads { nothing, line, goes };
Report drive(const Town& t, const ad::Measures& m, Reads reads = Reads::nothing) {
    constexpr float dt = 0.05f;
    Report r;
    ad::Drive d;
    d.way = ad::Way::waypoint, d.style = t.style, d.chosen = t.mph * kMph;
    Road way = t.line;
    std::size_t piece = 1;
    Vector3 car = way[0];
    float speed = 0, atWall = 0, back = 0;
    std::vector<float> said(10, 0.f);  // the speeds of the last half second
    int tasksAtWall = 0;
    for (int n = 0; n < 20 * 1200; ++n) {
        const float now = static_cast<float>(n) * dt;
        if (n % 5 == 0) {
            ad::Seen s;
            s.passed = n ? 250u : 0u, s.car = car, s.speed = speed, s.waypoint = Waypoint::found, s.waypointAt = t.waypoint;
            s.road = n % 40 == 0 && gap(car, t.field ? t.road : t.waypoint) < 400, s.roadAt = t.road;  // farther away the roads are not loaded
            if (reads != Reads::nothing && !t.circles && gap(t.line.back(), t.waypoint) < 150 && (reads == Reads::line || gap(car, t.waypoint) > 90)) s.line = t.line;
            const ad::Step step = ad::next(d, s, m);
            r.end = step.end, r.seconds = now, r.speed = speed;
            if (step.end != End::none) break;
            if (step.give) {
                ++r.tasks;
                if (atWall > 0) ++tasksAtWall;
                if (d.task == Task::points) way = {car, d.point}, piece = 1;
                if (d.task == Task::place) {
                    const Vector3 to = t.field ? t.road : d.goal;
                    way = {car, {to.x, car.y, 0}, to}, piece = 1;  // first along, then across
                }
            }
            if (step.pace) ++r.paces;
        }
        const float told = said[static_cast<std::size_t>(n) % said.size()];
        said[static_cast<std::size_t>(n) % said.size()] = d.pace;
        // what lies ahead on this piece of road
        float limit = told, free = 1e9f;
        const Vector3 to = way[piece];
        const float left = gap(car, to);
        const auto ahead = [&](const Vector3& what) {
            const float a = gap(car, what);
            return a <= left + 0.5f && gap(what, to) <= left + 0.5f && std::fabs(a + gap(what, to) - left) < 0.5f ? a : 1e9f;
        };
        for (const Light& l : t.lights)
            if (std::fmod(now, l.red + l.green) < l.red && ad::flagsOf(t.style) & ad::kStopAtLights) free = std::min(free, std::max(0.f, ahead(l.at) - 3.f) + (ahead(l.at) < 1.f ? 1e9f : 0.f));
        const bool wall = t.wallGives > 0 && tasksAtWall < t.wallGives;
        if (wall) free = std::min(free, std::max(0.f, ahead(t.wall) - 3.f));
        if (d.task == Task::place && piece + 1 == way.size()) free = std::min(free, std::max(0.f, left - m.stopShort));  // the game's own stop
        const bool jam = car.x > t.jam[0] && car.x < t.jam[1];
        if (jam) limit = std::min(limit, 0.7f);
        if (free < 1e8f) limit = std::min(limit, std::sqrt(2.f * 4.f * free));
        atWall = wall && ahead(t.wall) < 3.5f ? atWall + dt : 0.f;
        const float before = speed;
        speed = limit > speed ? std::min(limit, speed + 3.f * dt) : std::max(limit, speed - std::max(4.f, speed - limit) * dt);
        if (free > 1e8f && !jam) r.hardest = std::max(r.hardest, (before - speed) / dt);
        // move
        if (t.shuffles && atWall > 1.f) back = 2.f;
        if (back > 0) {
            back -= dt, atWall = 0, speed = 0, car.x -= 2.f * dt;
            continue;
        }
        float go = speed * dt;
        while (go > 0) {
            const float rest = gap(car, way[piece]);
            if (go < rest) {
                car.x += (way[piece].x - car.x) * go / rest, car.y += (way[piece].y - car.y) * go / rest;
                break;
            }
            go -= rest, car = way[piece];
            if (piece + 1 < way.size()) ++piece;
            else if (d.task == Task::line && t.circles) piece = 0;
            else if (d.task == Task::line) way.push_back({car.x + (way[piece].x - way[piece - 1].x) * 50, car.y + (way[piece].y - way[piece - 1].y) * 50, 0}), ++piece;
            else break;
        }
    }
    r.off = std::min(gap(car, t.waypoint), gap(car, t.road)) - r.speed * r.speed / (2 * m.braking);  // it rolls out, braked gently
    return r;
}

const std::vector<Town>& towns() {
    static const std::vector<Town> all = {
        {"town with lights", {{0, 0}, {600, 0}, {600, 500}, {1200, 500}, {1200, 900}}, {1200, 900}, {1205, 900}, 50, 0, {{{300, 0}, 40, 25}, {{600, 250}, 40, 25}, {{900, 500}, 42, 20}}},
        {"100 mph, straight on", {{0, 0}, {4000, 0}}, {4000, 0}, {4000, 6}, 100, 2},
        {"60 m into a block", {{0, 0}, {900, 0}, {900, 400}}, {960, 340}, {900, 340}, 35, 1, {{{500, 0}, 30, 30}}},
        {"the line ends early", {{0, 0}, {1000, 0}, {1000, 300}}, {1140, 180}, {1140, 100}, 50, 1},
        {"motorway round a bay", {{0, 0}, {-450, 0}, {-450, 800}, {1500, 800}, {1500, 0}}, {1500, 0}, {1500, 0}, 80, 1},
        {"no line at all", {{0, 0}, {150, 0}, {150, 150}, {0, 150}}, {1600, 700}, {1600, 705}, 50, 1, {}, {}, 0, false, {}, true},
        {"a wall that gives way", {{0, 0}, {1500, 0}}, {1500, 0}, {1500, 4}, 50, 1, {}, {700, 0}, 2},
        {"a wall that stays", {{0, 0}, {1500, 0}}, {1500, 0}, {1500, 4}, 50, 3, {}, {700, 0}, 99, false, {}, false, End::stuck},
        {"to and fro at a wall", {{0, 0}, {1500, 0}}, {1500, 0}, {1500, 4}, 50, 3, {}, {700, 0}, 99, true, {}, false, End::stuck},
        {"a jam", {{0, 0}, {1500, 0}}, {1500, 0}, {1500, 4}, 50, 3, {}, {}, 0, false, {400, 500}},
        {"110 m into a field", {{0, 0}, {900, 0}}, {900, 110}, {900, 0}, 50, 1, {}, {}, 0, false, {}, false, End::arrived, true},
        {"130 m into a field", {{0, 0}, {900, 0}}, {900, 130}, {900, 0}, 50, 1, {}, {}, 0, false, {}, false, End::arrived, true},
        {"200 m into a field", {{0, 0}, {900, 0}}, {900, 200}, {900, 0}, 50, 1, {}, {}, 0, false, {}, false, End::arrived, true},
        {"400 m into a field", {{0, 0}, {900, 0}}, {900, 400}, {900, 0}, 50, 1, {}, {}, 0, false, {}, false, End::arrived, true},
        {"900 m out at sea", {{0, 0}, {900, 0}}, {900, 900}, {900, 0}, 50, 1, {}, {}, 0, false, {}, false, End::arrived, true},
        {"a wall in the last block", {{0, 0}, {1500, 0}}, {1500, 0}, {1500, 4}, 50, 3, {}, {1450, 0}, 3},
    };
    return all;
}

void drives() {
    for (const Town& t : towns()) {
        const Report r = drive(t, ad::kMeasures);
        const std::string who = std::string("made-up drive, ") + t.name;
        const std::string how = std::string(name(r.end)) + " after " + say(r.seconds) + " s, " + say(r.speed) + " m/s, " + std::to_string(r.tasks) + " tasks, " + std::to_string(r.paces) + " speeds, off by " + say(r.off);
        printf("      %s: %s\n", who.c_str(), how.c_str());
        check(who + ": ends as it should", r.end == t.end, how);
        if (t.end != End::arrived) continue;
        check(who + ": slow in the end", r.speed <= 6.5f, how);
        check(who + ": stands on the road by the waypoint", r.off <= 15.f && r.off >= -5.f, how);
        check(who + ": braked gently for the goal", r.hardest <= 4.1f, say(r.hardest));
        check(who + ": few calls", r.tasks <= 6 && r.paces <= 25, how);
    }
    for (const Reads reads : {Reads::line, Reads::goes})
        for (const Town& t : towns()) {
            const Report r = drive(t, ad::kMeasures, reads);
            const std::string who = std::string("made-up drive, the line can be read") + (reads == Reads::goes ? " and then goes, " : ", ") + t.name;
            const std::string how = std::string(name(r.end)) + " after " + say(r.seconds) + " s, " + say(r.speed) + " m/s, " + std::to_string(r.tasks) + " tasks, off by " + say(r.off) + ", brakes " + say(r.hardest);
            check(who + ": ends as it should", r.end == t.end, how);
            if (t.end == End::arrived) check(who + ": slow, on the road, gently", r.speed <= 6.5f && r.off <= 15.f && r.off >= -5.f && r.hardest <= 4.1f && r.tasks <= 16, how);
        }
    // The same drives with other measures.
    struct Other { const char* name; std::function<void(ad::Measures&)> set; };
    const std::vector<Other> others = {
        {"ours", [](ad::Measures&) {}},
        {"braking 1", [](ad::Measures& m) { m.braking = 1; }},
        {"braking 7", [](ad::Measures& m) { m.braking = 7; }},
        {"reaction 0 s", [](ad::Measures& m) { m.reaction = 0; }},
        {"last pace 2", [](ad::Measures& m) { m.lastPace = 2; }},
        {"last pace 15", [](ad::Measures& m) { m.lastPace = 15; }},
        {"pace step 0.2", [](ad::Measures& m) { m.paceStep = 0.2f; }},
        {"pace step 8", [](ad::Measures& m) { m.paceStep = 8; }},
        {"half road 3 m", [](ad::Measures& m) { m.roadHalf = 3; }},
        {"half road 30 m", [](ad::Measures& m) { m.roadHalf = 30; }},
        {"block 25 m", [](ad::Measures& m) { m.block = 25; }},
        {"block 300 m", [](ad::Measures& m) { m.block = 300; }},
        {"detour 100 m", [](ad::Measures& m) { m.detour = 100, m.detourShare = 0; }},
        {"detour 5000 m", [](ad::Measures& m) { m.detour = m.detourMost = 5000; }},
        {"road beside 40 m", [](ad::Measures& m) { m.roadBeside = 40; }},
        {"stand 3 s", [](ad::Measures& m) { m.stand = 3000; }},
        {"red light 5 s", [](ad::Measures& m) { m.redLight = 5000, m.stand = 5000; }},
        {"one try", [](ad::Measures& m) { m.tries = 1; }},
        {"free 0.5 m", [](ad::Measures& m) { m.free = 0.5f; }},
        {"free 60 m", [](ad::Measures& m) { m.free = 60; }},
    };
    puts("      how the same drives end with other measures (those that got worse: end, seconds, m/s in the end, metres off, tasks, speeds sent):");
    std::vector<int> good(others.size());
    for (std::size_t i = 0; i < others.size(); ++i) {
        ad::Measures m;
        others[i].set(m);
        for (const Town& t : towns()) {
            const Report r = drive(t, m);
            const bool fine = r.end == t.end && (r.end != End::arrived || (r.speed <= 6.5f && r.off <= 15.f && r.off >= -5.f && r.hardest <= 4.1f && r.tasks <= 6 && r.paces <= 25));
            good[i] += fine;
            if (!fine) printf("        %-16s %-26s %-11s %5.0f s %5.1f m/s %6.1f m %3d %3d  brakes %.1f\n", others[i].name, t.name, name(r.end), r.seconds, r.speed, r.off, r.tasks, r.paces, r.hardest);
        }
        printf("      %-16s %d of %zu as they should be\n", others[i].name, good[i], towns().size());
    }
    check("made-up drives: none of the other measures does better", good[0] == static_cast<int>(towns().size()) && *std::max_element(good.begin(), good.end()) == good[0]);
}

// ---- The tasks, given to a made-up game -------------------------------------------------------------------------------
constexpr Entity kYou{1, 0x100}, kCar{2, 0x200}, kOther{3, 0x300};
constexpr uint64_t kWander = 0x62CC82FFB7FEBD6Aull, kToCoord = 0x9A6288581D5D55D0ull, kStyleOf = 0x827750982531E41Cull, kPaceOf = 0x82CE26F7A3647B42ull, kClear = 0xE9500D321E10C3EDull,
                   kNode = 0x34DBCCABDC3002B3ull, kSeat = 0x8F49AC9944BF22DDull, kDead = 0x18AFB44582A4E077ull, kCoords = 0x6C660BB25792A0F9ull, kSpeed = 0x5ACC207E04945AEFull,
                   kTimer = 0x582C0998B0981713ull, kExists = 0xD1F0E9882BD42914ull, kIsWaypoint = 0x3954A11BDFD4E440ull, kWaypointAt = 0x3C0878C4D64CF2F8ull, kGetsOut = 0x9FEA8FB799F9C643ull,
                   kHeading = 0x91D0AAF83DCF226Aull, kOccupied = 0xBC7CEFEA7DA35C12ull, kLight = 0xA6F8F9EADD35F464ull,
                   kModel = 0x6DEF2C9A2589560Cull, kSizeOf = 0x2FAB58182347222Aull, kOnCar = 0x4F1ED7B7E7660CD7ull, kPush = 0x60ED09180606D50Bull, kIsCar = 0xA03313B33C26950Bull, kRay = 0x5CE1AA79C886F927ull,
                   kHalt = 0x61CD95DFD9F4170Full, kLetGo = 0x0225E7D183F9CCF4ull;

VincoHook g_table;
struct Call { uint64_t id; std::vector<uint64_t> c; };
struct World {
    Ped you = kYou, driver = kYou;
    Vehicle car = kCar;
    bool menu = false, playing = true, studio = false, filmed = false, stands = false, dead = false, carGone = false, waypoint = true, getsOut = false, crooked = false;
    std::map<int, bool> keys;
    std::map<uint64_t, bool> missing, faults;
    Vector3 at{1000, 0, 40}, way{0, 1, 0};
    float speed = 10, ground = 25;
    bool hasGround = true;
    std::vector<Vector3> line;
    std::function<bool(const Vector3&, Vector3*)> node = [](const Vector3&, Vector3*) { return false; };
    std::vector<float> asked;  // heights
    float heading = 1.5707963f;  // looks towards the waypoint
    std::function<float(const Vector3&)> along = [](const Vector3&) { return 1.5707963f; };  // the way of the road at a place
    std::function<bool(const Vector3&)> taken = [](const Vector3&) { return false; };
    int headings = 0, takens = 0;  // how often they were asked
    struct Other { Entity car; Vector3 at; float speed; bool driver, light; };
    std::vector<Other> others;     // cars round you
    bool light = false;            // your own car stands at one
    std::function<vinco::viewing::Hit(const Vector3&, const Vector3&)> ray = [](const Vector3&, const Vector3&) { return vinco::viewing::Hit{}; };
    float pushed = 0;              // the last speed it was given by hand
    int pushes = 0;
    float brakes = 100;            // m/s it loses at once when it is brought to a halt
    int halts = 0, letGo = 0;
    const Other* other(uint64_t b) const { for (const Other& o : others) if (o.car.b == b) return &o; return nullptr; }
    std::vector<Call> calls;   // what was changed
    int goneAsked = 0;         // how often a car that is gone was asked about
    std::string notes, log;
    uint32_t timer = 0xFFFFFF00u;  // about to begin again at 0
    bool timerRuns = true;
    uint64_t now = 0;
} w;

float number(uint64_t cell) {
    float f;
    std::memcpy(&f, &cell, 4);
    return f;
}
Vector3 vector(const uint64_t* c) {
    Vector3 v;
    std::memcpy(&v, c, 12);
    return v;
}
int native(uint64_t id, const uint64_t* c, int count, uint64_t* r, uint32_t*) {
    std::memset(r, 0, 16 * sizeof(uint64_t));
    if (w.missing.count(id)) return VINCO_CALL_UNKNOWN;
    if (w.faults.count(id)) return VINCO_CALL_FAULT;
    switch (id) {
    case kWander: case kToCoord: case kStyleOf: case kPaceOf: case kClear:
        if (c[0] != kYou.a || c[1] != kYou.b) w.crooked = true;
        w.calls.push_back({id, std::vector<uint64_t>(c, c + count)});
        break;
    case kNode: {
        w.crooked = w.crooked || count != 7 || c[2] % 16 || c[3] % 16 || c[4] != 1 || number(c[5]) != 3.f || c[6];
        const Vector3 from = vector(c);
        w.asked.push_back(from.z);
        Vector3 to;
        const bool is = w.node(from, &to);
        const float way = w.along(from);
        if (is) std::memcpy(reinterpret_cast<void*>(c[2]), &to, 16), std::memcpy(reinterpret_cast<void*>(c[3]), &way, 4);
        r[0] = 0xAB00 | (is ? 1 : 0);
        break;
    }
    case kSeat:
        w.crooked = w.crooked || static_cast<int>(c[2]) != -1;
        if (const auto* o = w.other(c[1])) { if (o->driver) r[0] = 9, r[1] = 0x900; break; }
        r[0] = w.driver.a, r[1] = w.driver.b; break;
    case kDead: r[0] = w.dead && c[1] == kYou.b; break;
    case kCoords: std::memcpy(r, w.other(c[1]) ? &w.other(c[1])->at : &w.at, 12); break;
    case kModel: r[0] = 0xAB00000000ull + c[1]; break;
    case kSizeOf: {
        w.crooked = w.crooked || count != 3 || c[1] % 16 || c[2] % 16;
        const bool van = c[0] == 0xAB00000C00ull;  // the one of the second run
        const float x = van ? 1.4f : 1.f, y = van ? 3.f : 2.5f, lo[4] = {-x, -y, -0.5f, 0}, hi[4] = {x, y, 1.f, 0};
        std::memcpy(reinterpret_cast<void*>(c[1]), lo, 16), std::memcpy(reinterpret_cast<void*>(c[2]), hi, 16);
        break;
    }
    case kOnCar: {
        const Vector3 off = vector(c + 2);
        const float s = std::sin(w.heading), k = std::cos(w.heading);
        const Vector3 to{w.at.x + k * off.x - s * off.y, w.at.y + s * off.x + k * off.y, w.at.z + off.z, 0.f};
        std::memcpy(r, &to, 12);
        break;
    }
    case kPush: w.crooked = w.crooked || count != 4 || c[1] != kCar.b, w.pushed = number(c[2]), ++w.pushes; break;
    case kHalt:
        w.crooked = w.crooked || count != 6 || c[1] != kCar.b || !(number(c[2]) >= 2.f && number(c[2]) <= 12.f) || c[3] != 1 || c[4] || c[5];
        ++w.halts, w.speed = std::max(0.f, w.speed - w.brakes);
        break;
    case kLetGo: w.crooked = w.crooked || count != 2 || c[1] != kCar.b, ++w.letGo; break;
    case kIsCar: r[0] = c[1] != 0x999; break;
    case kLight: r[0] = w.other(c[1]) ? w.other(c[1])->light : w.light; break;
    case kSpeed: std::memcpy(r, w.other(c[1]) ? &w.other(c[1])->speed : &w.speed, 4); break;
    case kHeading: {
        const float turned = w.heading + (c[1] == 0xC00 ? 0.25f : 0.f);
        ++w.headings, std::memcpy(r, &turned, 4);
        break;
    }
    case kOccupied: ++w.takens, r[0] = w.taken(vector(c)); break;
    case kTimer: r[0] = w.timer; break;
    case kExists: r[0] = c[1] != 0 && !(w.carGone && c[1] == kCar.b); break;
    case kIsWaypoint: r[0] = w.waypoint; break;
    case kWaypointAt: std::memcpy(r, &w.way, 12); break;
    case kGetsOut: r[0] = w.getsOut, w.goneAsked += w.carGone; break;
    default: printf("a native the test does not know: 0x%016llX\n", static_cast<unsigned long long>(id)); return VINCO_CALL_UNKNOWN;
    }
    return VINCO_CALL_DONE;
}

}  // namespace

namespace vinco::viewing {
Hit ray(Vector3 from, Vector3 to, Entity ignore, int what, int) {
    w.crooked = w.crooked || (ignore != kCar && !w.other(ignore.b)) || what != (kWorld | kVehicles | kThings);
    return w.ray(from, to);
}
}  // namespace vinco::viewing

namespace host {
void notify(const std::string& text) { if (!text.empty()) w.notes += text + "\n"; }
void logLine(const std::string& text) { w.log += text + "\n"; }
void tell(const vinco::Answer& answer) { notify(answer.text); }
Ped me() { return w.you; }
Vehicle myVehicle() { return w.car; }
Entity mover() { return w.car.valid() ? w.car : w.you; }
void placeAt(Entity, Vector3) {}
void teleport(Entity, Vector3) {}
OwnRows ownRows() { return {}; }
bool flying() { return false; }
bool playing() { return w.playing && !w.studio; }  // no while one of our studios films, away() knows better
Away away() { return w.playing ? Away::no : Away::scene; }
bool onlyFilmed() { return w.filmed; }
bool worldStands() { return w.stands; }
bool menuOpen() { return w.menu; }
bool keyDown(int vk) { return w.keys[vk]; }
bool keyHeld(int vk) { return w.keys[vk]; }
bool groundZ(Vector3, float* z) { return w.hasGround && (*z = w.ground, true); }
bool nativeExists(uint64_t id) { return !w.missing.count(id); }
bool mapLine(const Vector3&, std::vector<Vector3>* out) { return *out = w.line, !w.line.empty(); }
void nearbyListOf(const Ped&, std::vector<Entity>& out, bool peds) { if (!peds) { out.push_back(kCar); for (const auto& o : w.others) out.push_back(o.car); } }
}  // namespace host

namespace {

bool said(const char* text) { return w.notes == std::string("Auto-drive: ") + text + "\n"; }
bool logged(const char* text) { return w.log.find(text) != std::string::npos; }
int count(uint64_t id) { return static_cast<int>(std::count_if(w.calls.begin(), w.calls.end(), [id](const Call& c) { return c.id == id; })); }
int tasks() { return count(kWander) + count(kToCoord); }
void fresh() {
    w = World{};
    ad::startAnew();
}
vinco::Answer go(ad::Way way = ad::Way::waypoint, int style = 1, float mph = 50) {
    const vinco::Answer a = ad::start(way, {style, mph});
    w.now = GetTickCount64();
    return a;
}
void ticks(uint64_t ms, float metresASecond = 0) {  // every 50 ms; towards the waypoint
    for (uint64_t t = 0; t < ms; t += 50) {
        w.now += 50, w.at.x -= metresASecond * 0.05f;
        if (w.timerRuns) w.timer += 50;
        ad::tick(w.now);
    }
}

void starts() {
    fresh();
    vinco::Answer a = go();
    check("start: on the way", a.ok() && a.text == "Auto-drive: on the way to your waypoint (W or S takes over)" && ad::way() == ad::Way::waypoint, a.text);
    check("start: three calls", w.calls.size() == 3 && w.calls[0].id == kWander && w.calls[1].id == kStyleOf && w.calls[2].id == kPaceOf);
    const std::vector<uint64_t>& c = w.calls[0].c;
    const uint32_t flags = ad::flagsOf(1) | 0x4000000u;
    check("start: you, the car, 50 mph, normal along the line", c.size() == 7 && c[2] == kCar.a && c[3] == kCar.b && near2(number(c[4]), 22.352f) && c[5] == flags && c[6] == 1);
    check("start: the same values again", w.calls[1].c[2] == flags && near2(number(w.calls[2].c[2]), 22.352f));
    check("start: the log says what was given", logged("VINCO: auto-drive: along the line on the map, 1000 m left, 50 mph, normal, try 1"), w.log);
    const size_t callsSoFar = w.calls.size();
    const ad::Shown on = ad::shown();
    check("shown: the way, what is left and the pace, without a question to the game", on.way == ad::Way::waypoint && near2(on.metres, 1000.f) && near2(on.mph, 50.f) && on.tries == 0 && w.calls.size() == callsSoFar,
          say(on.metres) + " m, " + say(on.mph) + " mph");
    check("road: asked with the waypoint's height, the car's and the ground's", w.asked == std::vector<float>{0, 40, 25} && !w.crooked);

    w.calls.clear();
    ad::retune({2, 80});
    check("retune: style and speed at once, no new task", w.calls.size() == 2 && w.calls[0].id == kStyleOf && w.calls[0].c[2] == (ad::flagsOf(2) | 0x4000000u) && near2(number(w.calls[1].c[2]), 80 * kMph));
    ad::retune({2, 500});
    check("retune: never above 100 mph", near2(number(w.calls.back().c[2]), 100 * kMph));
    ad::retune({2, 1});
    check("retune: never below 20 mph", near2(number(w.calls.back().c[2]), 20 * kMph));
    ad::retune({2, std::nanf("")});
    check("retune: no number is 50 mph", near2(number(w.calls.back().c[2]), 50 * kMph));
    w.playing = false, w.calls.clear();
    ad::retune({0, 30});
    check("retune: in a film nothing is told", w.calls.empty());
    w.playing = true;
    ticks(300);
    check("retune: but afterwards", w.calls.size() == 2 && near2(number(w.calls[1].c[2]), 30 * kMph));
    ticks(1000);
    check("retune: once", w.calls.size() == 2);

    fresh();
    w.car = {};
    check("start: no vehicle", go().text == "Auto-drive: sit in a vehicle first" && ad::way() == ad::Way::none);
    w.car = kCar, w.driver = kOther;
    check("start: a passenger", go().text == "Auto-drive: sit in the driver's seat");
    w.driver = kYou, w.waypoint = false;
    a = go();
    check("start: no waypoint", a.text == "Auto-drive: set a waypoint on the map first" && a.outcome == Outcome::refused);
    w.waypoint = true, w.way = {};
    check("start: a waypoint that cannot be read", go().outcome == Outcome::unreadable);
    w.way = {0, 1, 0}, w.dead = true;
    check("start: not when you are dead", !go().ok());
    w.dead = false, w.playing = false;
    a = go();
    check("start: not in a scene or a load, and says so", a.outcome == Outcome::busy && a.text == "Auto-drive: not while the game loads or shows a scene", a.text);
    w.filmed = true, w.you = {};
    check("start: nobody there", go().text == "Auto-drive: sit in a vehicle first");
    w.filmed = false, w.you = kYou;
    check("start: nothing was given", w.calls.empty() && ad::way() == ad::Way::none);
    w.playing = true, w.at = {3, 0, 0};
    check("start: you are there already", go().text == "Auto-drive: you have arrived" && w.calls.empty() && ad::way() == ad::Way::none);
    w.at = {1000, 0, 0}, w.missing[kWander] = true;
    const vinco::Answer notTaken = go();
    check("start: a game without this task: said, and nothing runs", notTaken.outcome == Outcome::failed && ad::way() == ad::Way::none && logged("did not take it"));
    check("start: and it is not called a stuck car", notTaken.text == "Auto-drive: the game did not take the driving task (see the VINCOHook log)", notTaken.text);

    fresh();
    go(ad::Way::cruise);
    w.waypoint = false, w.calls.clear();
    check("start: refused while another drive is under way: that one goes on", !go().ok() && ad::way() == ad::Way::cruise && w.calls.empty());
}
void startsInAPause() {  // over the game's map, where the waypoint has just been set, or over its pause menu
    fresh();
    w.stands = true, w.timerRuns = false;
    const vinco::Answer a = go();
    ticks(3000);
    check("start in the pause: on the way, but the task waits", a.ok() && ad::way() == ad::Way::waypoint && w.calls.empty(), a.text + "\n" + w.log);
    w.way = {0, 500, 0};
    ad::retune({3, 70});
    ticks(500);
    check("start in the pause: neither the map nor the rows change that", w.calls.empty());
    w.stands = false, w.timerRuns = true;
    ticks(300);
    check("start in the pause: given when the world goes on, once, with what was chosen last", tasks() == 1 && w.calls[0].id == kWander && near2(number(w.calls[0].c[4]), 70 * kMph) && w.calls[0].c[5] == (ad::flagsOf(3) | 0x4000000u) &&
          logged("along the line on the map, 1118 m left"), w.log);
    ticks(2000);
    check("start in the pause: and it drives on", tasks() == 1 && ad::way() == ad::Way::waypoint && w.notes.empty(), w.notes);
    fresh();
    w.stands = true;
    go(ad::Way::cruise);
    ad::stop("switched off");
    w.stands = false;
    ticks(600);
    check("start in the pause, and stopped there: nothing was given, nothing is taken back", w.calls.empty() && ad::way() == ad::Way::none);
    fresh();
    go(ad::Way::cruise);
    w.stands = true, w.calls.clear();
    go();
    w.waypoint = false;
    w.stands = false;
    ticks(1200);
    check("start in the pause over another drive: that one's task is taken back when the new one ends before it began", tasks() <= 1 && count(kClear) == 1 && said("ended, no waypoint is set any more"), w.notes + w.log);
    fresh();
    w.stands = true, w.missing[kWander] = true;
    go(ad::Way::cruise);
    w.stands = false;
    ticks(300);
    check("start in the pause: a game without this task: said when it is tried", said("the game did not take the driving task (see the VINCOHook log)") && ad::way() == ad::Way::none, w.notes);
}
void lastMetres() {
    fresh();
    w.node = [](const Vector3& from, Vector3* to) { return *to = from.z == 40.f ? Vector3{0, 35, 33, 0} : Vector3{0, 90, 12, 0}, true; };
    go();
    w.at.x = 80, w.speed = 12;
    ticks(300);
    w.calls.clear();
    w.at.x = 50;
    ticks(300);
    check("last metres: one task to the road by the waypoint", tasks() == 1 && count(kToCoord) == 1 && logged("to the road by the waypoint, 50 m left"), w.log);
    check("shown: near the goal the metres and the slower pace", ad::shown().metres > 40.f && ad::shown().metres < 60.f && ad::shown().mph < 30.f && ad::shown().mph >= 8.f, say(ad::shown().metres) + " m, " + say(ad::shown().mph) + " mph");
    if (count(kToCoord)) {
        const std::vector<uint64_t>& c = w.calls[0].c;
        const Vector3 goal = vector(c.data() + 4);
        check("last metres: the nearest of the roads that were found", goal.x == 0.f && goal.y == 35.f && goal.z == 33.f);
        check("last metres: slowly, the style as the seventh value, stops within 6 m", c.size() == 12 && number(c[6]) < 13 && number(c[6]) >= 4 && !c[7] && !c[8] && c[9] == ad::flagsOf(1) && number(c[10]) == 6.f && number(c[11]) == 0.f);
    }
    ad::retune({1, 100});
    check("last metres: a faster gear does not make it fast here", number(w.calls.back().c[2]) < 14);
    w.calls.clear(), w.speed = 5, w.at = {4, 30, 33};
    ticks(300);
    check("arrived: first it brakes to a stand, without a word", w.halts == 1 && count(kClear) == 1 && w.notes.empty() && ad::way() == ad::Way::waypoint && logged("it brakes to a stand from 5.0 m/s"), w.notes + w.log);
    ticks(300);
    check("arrived: it stands: said, and only then", logged("VINCO: auto-drive: the car stands") && w.halts == 1 && w.letGo == 0);
    check("arrived: the wheel is yours", said("you have arrived") && w.calls.size() == 1 && w.calls[0].id == kClear && !w.calls[0].c[2] && !w.calls[0].c[3] && ad::way() == ad::Way::none, w.notes);
    check("arrived: the log", logged("VINCO: auto-drive: off"));
    check("shown: nothing when it is off", ad::shown().way == ad::Way::none && ad::shown().metres == -1.f && ad::shown().mph == 0.f);

    fresh();
    w.asked.clear();
    go();
    const std::size_t once = w.asked.size();
    ticks(1500, 10);
    check("road: not in every tick", w.asked.size() == once);
    ticks(700, 10);
    check("road: again every 2 s", w.asked.size() == 2 * once);
    w.way = {0, 500, 0};
    ticks(250, 10);
    check("road: at once for a new waypoint", w.asked.size() == 3 * once && tasks() == 2);
    fresh();
    w.missing[kNode] = true;
    go();
    check("road: a build without it: none is asked for", w.asked.empty() && ad::way() == ad::Way::waypoint);
}
vinco::Answer goPark(bool indicators = true, bool park = true) {
    const vinco::Answer a = ad::start(ad::Way::waypoint, {1, 50, indicators, park});
    w.now = GetTickCount64();
    return a;
}
void toTheGoal(bool indicators = true, bool park = true) {  // a straight road at y = 8, and the car is there
    w.node = [](const Vector3& from, Vector3* to) { return *to = {from.x, 8, 40, 0}, true; };
    goPark(indicators, park);
    w.calls.clear(), w.at = {9, 8, 40}, w.speed = 2;
    ticks(300);
}
void parking() {
    using ad::Turn;
    fresh();
    toTheGoal();
    check("parking: at the goal it goes on to the side of the road, without a word", ad::way() == ad::Way::waypoint && w.notes.empty() && tasks() == 1 && count(kToCoord) == 1 && count(kClear) == 0, w.notes + w.log);
    if (count(kToCoord)) {
        const std::vector<uint64_t>& c = w.calls[0].c;
        const Vector3 to = vector(c.data() + 4);
        check("parking: 12 m ahead, 2.8 m right of the middle, 3 m/s", near2(to.x, -3) && near2(to.y, 10.8f) && near2(to.z, 40) && near2(number(c[6]), 3), say(to.x) + ", " + say(to.y));
    }
    check("parking: the right indicator meanwhile", ad::lamps().turn == Turn::right && !ad::lamps().hazards && ad::lamps().car == kCar);
    ad::retune({1, 100, true, true});
    check("parking: a faster gear does not make it fast here", near2(number(w.calls.back().c[2]), 3));
    w.waypoint = false;
    ticks(2000);
    check("parking: the game takes the waypoint away: it goes on", ad::way() == ad::Way::waypoint && w.notes.empty());
    w.at = {-2, 10.5f, 40}, w.speed = 0;
    ticks(300);
    check("parking: it stands: the wheel is yours", said("you have arrived") && count(kClear) == 1 && ad::way() == ad::Way::none && logged("VINCO: auto-drive: parked"), w.notes + w.log);
    check("parking: hazard lights for a moment", ad::lamps().hazards && ad::lamps().turn == Turn::none && ad::lamps().car == kCar);
    ticks(2500);
    check("parking: ... 3 s", ad::lamps().hazards);
    ticks(600);
    check("parking: ... and out", !ad::lamps().hazards && !ad::lamps().car.valid());

    fresh();
    w.taken = [](const Vector3& p) { return p.x > -10; };
    toTheGoal();
    check("parking: somebody stands there: 12 m further", count(kToCoord) == 1 && near2(vector(w.calls[0].c.data() + 4).x, -15) && w.takens == 2, std::to_string(w.takens));
    fresh();
    w.taken = [](const Vector3& p) { return p.x > -38; };
    toTheGoal();
    check("parking: the fourth place is the last", count(kToCoord) == 1 && near2(vector(w.calls[0].c.data() + 4).x, -39) && w.takens == 4);
    fresh();
    w.taken = [](const Vector3&) { return true; };
    toTheGoal();
    ticks(300);
    check("parking: all taken: it ends as without it", said("you have arrived") && count(kToCoord) == 0 && count(kClear) == 1 && w.takens == 4 && !ad::lamps().hazards, w.notes);
    fresh();
    w.missing[kOccupied] = true;
    toTheGoal();
    ticks(300);
    check("parking: whether it is free cannot be asked: it ends as without it", said("you have arrived") && count(kToCoord) == 0);
    fresh();
    w.along = [](const Vector3& p) { return p.x < 5 ? 0.f : 1.5707963f; };
    toTheGoal();
    ticks(300);
    check("parking: the road bends away: it ends as without it", said("you have arrived") && count(kToCoord) == 0 && w.takens == 0);
    fresh();
    w.heading = 0;
    toTheGoal();
    ticks(300);
    check("parking: the car stands across the road: it ends as without it", said("you have arrived") && count(kToCoord) == 0);
    fresh();
    toTheGoal(true, false);
    ticks(300);
    check("parking: the row is off: as before", said("you have arrived") && count(kToCoord) == 0 && count(kClear) == 1 && w.takens == 0);

    fresh();
    toTheGoal();
    ticks(14000);
    check("parking: it does not get there: patience", ad::way() == ad::Way::waypoint);
    ticks(1500);
    ticks(300);
    check("parking: 15 s: it ends where it is, no hazard lights", said("you have arrived") && ad::way() == ad::Way::none && !ad::lamps().hazards && logged("parking took too long"), w.notes);
    for (const int key : {static_cast<int>('W'), static_cast<int>('S')}) {
        fresh();
        toTheGoal();
        ticks(1000);
        w.keys[key] = true;
        ticks(100);
        check("parking: W or S takes the wheel", said("you took the wheel") && count(kClear) == 1 && !ad::lamps().hazards && ad::lamps().turn == Turn::none, w.notes);
    }
    fresh();
    toTheGoal();
    w.driver = kOther;
    ticks(300);
    check("parking: you left the wheel", said("stopped, you left the wheel") && ad::way() == ad::Way::none);
    fresh();
    toTheGoal();
    w.dead = true;
    ticks(300);
    check("parking: you died: nothing is said and nothing taken back", w.notes.empty() && count(kClear) == 0 && ad::way() == ad::Way::none);
    fresh();
    toTheGoal();
    w.stands = true, w.timerRuns = false;
    ticks(20000);
    w.stands = false, w.timerRuns = true;
    ticks(300);
    check("parking: a pause does not count", ad::way() == ad::Way::waypoint && w.notes.empty(), w.notes);
    ad::stop("stopped");
    check("parking: stopped by the row", count(kClear) == 1 && ad::way() == ad::Way::none);
}
void halting() {
    const auto there = [] { fresh(), w.brakes = 0, toTheGoal(true, false); };
    there();
    check("halt: it rolls: nothing is said yet", w.halts == 1 && w.notes.empty() && ad::way() == ad::Way::waypoint && !w.crooked, w.notes);
    ad::retune({2, 100, true, false});
    check("halt: a new gear gives nothing", w.calls.size() == 1 && count(kClear) == 1);
    ticks(4000);
    check("halt: asked for again every 2 s", w.halts == 3 && w.notes.empty(), std::to_string(w.halts));
    ticks(5000);
    check("halt: after 8 s it ends anyway, nothing holds the car", said("you have arrived") && logged("does not come to a stand") && w.letGo == 1 && count(kClear) == 1, w.notes);
    there();
    w.keys['W'] = true;
    ticks(700);
    check("halt: W takes the wheel, nothing holds the car", said("you took the wheel") && w.letGo == 1 && ad::way() == ad::Way::none, w.notes);
    there();
    w.driver = kOther;
    ticks(300);
    check("halt: you left the wheel", said("stopped, you left the wheel") && w.letGo == 1, w.notes);
    there();
    ad::stop("stopped");
    check("halt: switched off", ad::way() == ad::Way::none && w.letGo == 1);
    fresh();
    w.missing[kHalt] = true;
    toTheGoal(true, false);
    check("halt: a build without it: as before", said("you have arrived") && w.halts == 0 && count(kClear) == 1, w.notes);
}
void indicating() {
    using ad::Turn;
    fresh();
    goPark();
    ticks(1000, 8);
    check("indicators: straight on: none", ad::lamps().car == kCar && ad::lamps().turn == Turn::none);
    const auto bend = [](float by, int looks) { for (int i = 0; i < looks; ++i) w.heading += by, ticks(250, 8); };
    bend(0.1f, 3);
    check("indicators: it turns left", ad::lamps().turn == Turn::left);
    ticks(500, 8);
    check("indicators: still on right after it", ad::lamps().turn == Turn::left);
    ticks(1000, 8);
    check("indicators: out when it drives straight on", ad::lamps().turn == Turn::none);
    bend(-0.1f, 3);
    check("indicators: it turns right", ad::lamps().turn == Turn::right);
    ad::retune({1, 50, false, true});
    check("indicators: the row off: out at once", ad::lamps().turn == Turn::none && !ad::lamps().car.valid());
    ad::retune({1, 50, true, true});
    ticks(500, 8), bend(0.1f, 3);
    ad::stop("stopped");
    check("indicators: out when the drive ends", ad::lamps().turn == Turn::none && !ad::lamps().car.valid());
    fresh();
    goPark(false, false);
    const int asked = w.headings;
    ticks(2000, 8);
    check("indicators: off: the heading is not even asked for", w.headings == asked && asked == 0);
    fresh();
    w.missing[kHeading] = true;
    goPark();
    bend(0.1f, 4);
    check("indicators: a build that does not tell the heading: none, and it drives on", ad::lamps().turn == Turn::none && ad::way() == ad::Way::waypoint);
}
void cruising() {
    fresh();
    w.waypoint = false;
    const vinco::Answer a = go(ad::Way::cruise, 0, 35);
    check("cruise: said", a.text == "Auto-drive: cruising (W or S takes over)");
    check("shown: cruising has no goal", ad::shown().way == ad::Way::cruise && ad::shown().metres == -1.f && near2(ad::shown().mph, 35.f), say(ad::shown().mph));
    check("cruise: one task, no line", tasks() == 1 && w.calls[0].id == kWander && w.calls[0].c[6] == 0 && w.calls[0].c[5] == ad::flagsOf(0) && near2(number(w.calls[0].c[4]), 35 * kMph));
    ad::retune({3, 35});
    check("cruise: the style without the line, too", w.calls[3].id == kStyleOf && w.calls[3].c[2] == ad::flagsOf(3));
    ticks(5000, 12);
    check("cruise: goes on, no road is asked for", tasks() == 1 && w.asked.empty() && ad::way() == ad::Way::cruise);
    w.calls.clear();
    const vinco::Answer s = ad::stop(nullptr);
    check("cruise: stopped by the menu, quietly", s.outcome == Outcome::done && s.text.empty() && count(kClear) == 1 && w.notes.empty() && ad::way() == ad::Way::none);
    check("stop: nothing runs", ad::stop("stopped").text == "Auto-drive: it is off" && ad::stop(nullptr).text.empty() && count(kClear) == 1);
    go(ad::Way::cruise);
    check("stop: with a word", ad::stop("stopped").text == "Auto-drive: stopped");
}
void ends() {
    fresh();
    go();
    w.keys['W'] = true;
    ticks(500);
    check("ends: your keys do not count in the first moment", ad::way() == ad::Way::waypoint);
    ticks(200);
    check("ends: then you have the wheel", said("you took the wheel") && count(kClear) == 1 && ad::way() == ad::Way::none, w.notes);
    for (const int key : {static_cast<int>('S'), VK_GAMEPAD_LEFT_TRIGGER, VK_GAMEPAD_RIGHT_TRIGGER}) {
        fresh();
        go(ad::Way::cruise);
        ticks(1000, 10);
        w.keys[key] = true;
        ticks(50, 10);
        check("ends: at once, also while cruising, by key and pad", said("you took the wheel") && count(kClear) == 1);
    }
    fresh();
    go();
    w.menu = true, w.keys['W'] = true;
    ticks(2000, 10);
    check("ends: not by W in the menu", ad::way() == ad::Way::waypoint);
    w.menu = false, w.keys.clear();
    w.way = {};
    ticks(3000, 10);
    check("ends: not because the waypoint's place cannot be read", ad::way() == ad::Way::waypoint && tasks() == 1);
    w.waypoint = false;
    ticks(500, 10);
    check("ends: nor by two looks without a waypoint", ad::way() == ad::Way::waypoint);
    ticks(300, 10);
    check("ends: but after three", said("ended, no waypoint is set any more") && count(kClear) == 1, w.notes);

    fresh();
    go();
    w.driver = {};
    ticks(300);
    check("ends: you left the wheel: nothing is taken from you", said("stopped, you left the wheel") && count(kClear) == 0);
    fresh();
    go();
    w.you = kOther;
    ticks(300);
    check("ends: another body", said("stopped, you left the wheel") && count(kClear) == 0 && !w.crooked);
    fresh();
    go();
    w.carGone = true;
    ticks(300);
    check("ends: the car is gone", said("stopped, you left the wheel") && count(kClear) == 0);
    check("ends: a car that is gone is not asked whether you are getting out of it", w.goneAsked == 0);
    fresh();
    go();
    w.dead = true;
    ticks(300);
    check("ends: you died: no word, the log has it", ad::way() == ad::Way::none && w.notes.empty() && count(kClear) == 0 && logged("you died"));
    fresh();
    go();
    w.faults[kSeat] = true, w.driver = {};
    ticks(1000);
    check("ends: not by a look that failed", ad::way() == ad::Way::waypoint);

    fresh();
    go();
    w.getsOut = true, w.way = {0, 500, 0};
    ticks(2000, 10);
    check("wheel: no new task for somebody who is getting out", tasks() == 1);
    w.driver = {}, w.getsOut = false;
    ticks(300);
    check("wheel: out: over", said("stopped, you left the wheel") && count(kClear) == 0);
    fresh();
    go();
    w.getsOut = true, w.way = {0, 500, 0};
    ticks(10000, 10);
    check("wheel: a game that says so for ever does not stop the drive's decisions", tasks() == 2 && ad::way() == ad::Way::waypoint);
    fresh();
    go();
    w.getsOut = true;
    ad::stop("stopped");
    ticks(1000);
    check("wheel: not taken from somebody who is getting out", count(kClear) == 0);
    w.driver = {};
    ticks(5000);
    check("wheel: nor when out", count(kClear) == 0);
    w.driver = kYou, w.getsOut = false;
    ticks(5000);
    check("wheel: nor later when you sit in it again", count(kClear) == 0);
    fresh();
    go();
    w.getsOut = true;
    ad::stop("stopped");
    ticks(6000);
    check("wheel: whoever gets out for more than 4 s and still sits there has it back", count(kClear) == 1);
    fresh();
    go();
    w.playing = false;
    ad::stop("stopped");
    ticks(3000);
    check("wheel: nothing is taken back in a film", ad::way() == ad::Way::none && count(kClear) == 0);
    w.playing = true;
    ticks(300);
    check("wheel: but after it", count(kClear) == 1);
    ticks(3000);
    check("wheel: once", count(kClear) == 1);
}
// The menu is loaded anew in the middle of a drive: the new one's globals are empty, and the game still drives you.
void reload() {
    fresh();
    check("reload: no drive, nothing to leave", !ad::held().you.valid());
    go(ad::Way::cruise), ticks(3000);
    const auto calls = w.calls.size();
    const ad::Held left = ad::held();
    check("reload: you and the car are known, without a native", left.you == kYou && left.car == kCar && w.calls.size() == calls);
    ad::startAnew(), ad::takeOver(left);
    check("reload: nothing before the first tick, no drive runs", count(kClear) == 0 && ad::way() == ad::Way::none);
    w.playing = false, w.you = {}, ticks(2000);  // the menu does not know yet that you play
    check("reload: nor before you play", count(kClear) == 0);
    w.playing = true, w.you = kYou, ticks(300);
    check("reload: then you have the wheel, and it is said", count(kClear) == 1 && w.notes == "Auto-drive: stopped\n", w.notes);
    ticks(3000);
    check("reload: once", count(kClear) == 1 && !ad::held().you.valid());

    fresh();
    go(ad::Way::cruise), w.stands = true, ad::stop(nullptr);
    check("reload: a drive that is over but still has to be taken back is left, too", ad::held().you == kYou && ad::held().car == kCar);
    fresh();
    w.stands = true, go(ad::Way::cruise);
    check("reload: one that was never given is not", !ad::held().you.valid());

    fresh();
    ad::takeOver(left), w.driver = kOther, ticks(1000), w.driver = kYou, ticks(1000);
    check("reload: you do not drive that car any more: nothing is taken from you", count(kClear) == 0 && w.notes.empty());
    fresh();
    ad::takeOver({kYou, {}}), ticks(300);
    check("reload: no car known: the one you drive, quietly", count(kClear) == 1 && w.notes.empty());
    fresh();
    go(ad::Way::cruise), ad::takeOver(left), ticks(1000);
    check("reload: a new drive stays", count(kClear) == 0 && ad::way() == ad::Way::cruise);
    fresh();
    ad::takeOver(left), go(ad::Way::cruise), ticks(1000);
    check("reload: also one that begins before the old one is taken back", count(kClear) == 0 && ad::way() == ad::Way::cruise);
}
void standing() {
    fresh();
    go(ad::Way::waypoint, 3);
    w.timerRuns = false;
    ticks(300000);
    check("pause: the game's clock stands: the car is not stuck", tasks() == 1 && ad::way() == ad::Way::waypoint);
    w.keys['S'] = true;
    ticks(50);
    check("pause: but your keys count there, too", said("you took the wheel") && count(kClear) == 1);
    fresh();
    go(ad::Way::waypoint, 3);
    w.playing = false;
    ticks(300000);
    w.playing = true;
    ticks(5000);
    check("pause: nor in a film or a load", tasks() == 1 && ad::way() == ad::Way::waypoint);
    w.playing = false, w.keys['W'] = true;
    ticks(50);
    check("pause: the keys count in a film", said("you took the wheel"));

    // The game's own pause with its map: the clock stands, W, S and the triggers move and zoom the map.
    for (const int key : {static_cast<int>('W'), static_cast<int>('S'), VK_GAMEPAD_LEFT_TRIGGER, VK_GAMEPAD_RIGHT_TRIGGER}) {
        fresh();
        go();
        ticks(2000, 10);
        w.stands = true, w.timerRuns = false, w.keys[key] = true;
        ticks(3000);
        check("map: its keys do not take the wheel", ad::way() == ad::Way::waypoint && w.notes.empty(), w.notes);
        w.stands = false, w.timerRuns = true;
        ticks(400, 10);
        check("map: nor does a finger that is just leaving the key", ad::way() == ad::Way::waypoint);
        ticks(400, 10);
        check("map: one that stays on it does", said("you took the wheel") && count(kClear) == 1, w.notes);
    }
    fresh();
    go();
    ticks(2000, 10);
    w.stands = true, w.timerRuns = false, w.waypoint = false;
    ticks(5000);
    w.waypoint = true, w.way = {0, 900, 0};
    ticks(5000);
    check("map: a waypoint taken away and set elsewhere: nothing is given or ended while it is open", tasks() == 1 && ad::way() == ad::Way::waypoint && w.notes.empty(), w.notes);
    w.stands = false, w.timerRuns = true;
    ticks(300, 10);
    check("map: afterwards the drive goes there", tasks() == 2 && ad::way() == ad::Way::waypoint);
    w.stands = true, w.timerRuns = false;
    ad::stop("stopped");
    ticks(1000);
    check("map: stopped in it: nothing is taken from you yet", ad::way() == ad::Way::none && count(kClear) == 0);
    w.stands = false, w.timerRuns = true;
    ticks(300);
    check("map: but after it", count(kClear) == 1);
    {  // the car looks towards the waypoint, so along -x
        const auto flagsGiven = [] { return static_cast<uint32_t>(w.calls.back().id == kPaceOf ? w.calls[w.calls.size() - 2].c[2] : 0); };
        fresh();
        go();
        w.speed = 0, w.others = {{{5, 0x500}, {994, 0, 40}, 0, false, false}, {{6, 0x600}, {980, 0.5f, 40}, 0, true, false}, {{7, 0x700}, {993, 4, 40}, 0, true, true}};
        ticks(2500);
        check("ahead: a short stop is not worth a line", !logged("stands for"), w.log);
        ticks(8000);
        check("ahead: an empty car: the log says so", logged("s: a car with nobody at the wheel 6.0 m ahead, 2 in the row, at no light the game tells of"), w.log);
        check("ahead: and once in ten seconds", w.log.find("stands for") == w.log.rfind("stands for"));
        check("ahead: nothing is done yet", tasks() == 1);
        ticks(3000);
        check("ahead: after 12 s past it, the other side allowed", tasks() == 2 && logged("normal, past what stands there, try 2") && (flagsGiven() & ad::kAgainstTraffic) && (flagsGiven() & ad::kStopAtLights), w.log);
        w.speed = 10, w.others.clear();
        ticks(5000, 10);
        check("ahead: and past it on its own side again", tasks() == 2 && !(flagsGiven() & ad::kAgainstTraffic) && !w.crooked);
        // The van of 2026-12-28, which the game's list did not hold: the ray finds it, the car goes back once and then past it.
        const auto rolls = [](uint64_t ms) {  // the car goes as fast as it is pushed
            for (uint64_t t = 0; t < ms; t += 50) {
                ticks(50);
                if (w.pushed < 0) w.at.x -= w.pushed * 0.05f, w.speed = -w.pushed;
                else w.speed = 0;
            }
        };
        const auto van = [](const Vector3& from, const Vector3& to) {
            vinco::viewing::Hit h;
            if (to.x < from.x && from.x > 996.f && to.x < 996.f) h.any = true, h.at = {996.f, from.y, from.z}, h.distance = from.x - 996.f, h.thing = {8, 0x800};
            return h;
        };
        fresh();
        go(ad::Way::waypoint, 1, 35);
        w.speed = 0, w.ray = van;
        rolls(11000);
        check("van: the ray sees what the list does not hold", ad::shown().ahead.what == ad::Block::waits || ad::shown().ahead.what == ad::Block::empty, ad::wordsOf(ad::shown().ahead));
        check("van: the log says so", logged("0 other cars in the game's list, none of them before it; 1.5 m before the bumper: a car, model 0xAB00000800"), w.log);
        fresh();
        go(ad::Way::waypoint, 1, 35);
        w.speed = 0, w.others = {{{8, 0x800}, {994, 1.5f, 40}, 0, false, false}};
        rolls(13000);
        check("van: past it first", tasks() == 2 && w.pushes == 0 && logged("the nearest is model 0xAB00000800, 6.0 m ahead and 1.5 m to the right, 2.0 m wide"), w.log);
        rolls(12500);
        check("van: then it goes back, without a task against it", ad::shown().back && w.pushed < -1.f && count(kClear) == 1 && tasks() == 2, w.log);
        rolls(4000);
        check("van: some 4 m, it stands, and then past it", !ad::shown().back && w.pushed == 0.f && w.at.x > 1003.9f && w.at.x < 1005.f && tasks() == 3 && logged("went back 4.") && (flagsGiven() & ad::kAgainstTraffic), say(w.at.x) + w.log);
        const int pushes = w.pushes;
        rolls(20000);
        check("van: once in a place", w.pushes == pushes && !w.crooked);
        // The same van, but the ground is known: after going back the car goes round it by itself.
        const auto comes = [&](const std::function<vinco::viewing::Hit(const Vector3&, const Vector3&)>& ray) {
            fresh();
            go(ad::Way::waypoint, 1, 35);
            w.ground = 39.5f, w.ray = ray;
            w.speed = 0, w.others = {{{8, 0x800}, {994, 1.5f, 40}, 0, false, false}};
            for (int i = 0; i < 700 && w.log.find("way round it") == std::string::npos && w.log.find("goes round it") == std::string::npos && ad::way() != ad::Way::none; ++i) rolls(50);
        };
        const auto goal = [] { for (auto c = w.calls.rbegin(); c != w.calls.rend(); ++c) if (c->id == kToCoord) return vector(&c->c[4]); return Vector3{}; };
        const auto stretch = [](float x0, float x1, float y0, float y1) {  // a block there; the rays are short enough to be looked at in steps
            return [=](const Vector3& a, const Vector3& b) {
                vinco::viewing::Hit h;
                for (int i = 0; i <= 200 && !h.any; ++i) {
                    const float k = static_cast<float>(i) / 200.f, x = a.x + (b.x - a.x) * k, y = a.y + (b.y - a.y) * k;
                    if (x > x0 && x < x1 && y > y0 && y < y1) h.any = true, h.at = {x, y, a.z}, h.distance = std::hypot(x - a.x, y - a.y);
                }
                return h;
            };
        };
        const auto nothing = [](const Vector3&, const Vector3&) { return vinco::viewing::Hit{}; };
        const auto drives = [&](float metres, float aside) { for (float gone = 0; gone < metres; gone += 0.75f) w.at.x -= 0.75f, w.at.y = aside, w.speed = 3, ticks(250); };
        comes(nothing);
        check("round: to the left of it, where the way is shorter", ad::shown().round && logged("goes round it by itself, to the left: 0.9 m aside"), w.log);
        check("round: next to its rear first, slowly and straight", near2(goal().y, -0.9f) && goal().x < 1000.5f && goal().x > 998.f && near2(number(w.calls.back().c[2]), 3) && (flagsGiven() & 0x1000000u) && !(flagsGiven() & ad::kStopForCars) && (flagsGiven() & ad::kStopForPeople), say(goal().x) + ", " + say(goal().y));
        drives(4.5f, -0.9f);
        check("round: then on behind it", ad::shown().round && goal().x < 988.f && near2(goal().y, -0.9f), say(goal().x));
        const int given = tasks();
        drives(14, -0.9f);
        check("round: and then the way goes on as before", !ad::shown().round && logged("is round it") && tasks() > given && !(flagsGiven() & 0x1000000u) && (flagsGiven() & ad::kStopForCars) && !w.crooked, w.log);
        comes(stretch(980, 1003, -9, -1.2f));
        check("round: a fence to the left: some more back, then to the right", ad::shown().round && logged("m more for the curve to the right") && logged("goes round it by itself, to the right"), w.log);
        // The second run of 2026-12-28: after the first 4 m the van is 7.3 m away, 2.8 m to the right, 2.8 m wide, and free to the left.
        const auto second = [&](const std::function<vinco::viewing::Hit(const Vector3&, const Vector3&)>& ray, float behind = 1e9f) {
            fresh();
            go(ad::Way::waypoint, 1, 35);
            w.ground = 39.5f, w.ray = ray, w.taken = [=](const Vector3& p) { return p.x > behind; };
            w.speed = 0, w.others = {{{12, 0xC00}, {996.8f, 2.8f, 40}, 0, false, false}};
            for (int i = 0; i < 900 && w.log.find("no way round it") == std::string::npos && w.log.find("goes round it") == std::string::npos && ad::way() != ad::Way::none; ++i) rolls(50);
        };
        second(nothing);
        check("round: the second van: some more back for the curve, then round it to the left", ad::shown().round && logged("went back 4.") && logged("m more for the curve to the left") && logged("goes round it by itself, to the left") && w.at.x > 1005.f && w.at.x < 1008.f && w.pushed == 0.f && !w.crooked, say(w.at.x) + w.log);
        drives(25, goal().y);
        check("round: ... and past it", logged("is round it"), w.log);
        // The third run: two trolleys behind the van, 13.8 m on by the log, that reach 1 m over the middle of the lane. 8 m are free to the left.
        const auto trolleys = stretch(986, 988.2f, -1, 2);
        second(trolleys);
        check("round: trolleys behind the van: further to the left, and back as far as that needs", ad::shown().round && logged("m more for the curve to the left") && logged("goes round it by itself, to the left") && goal().y < -2.f && goal().y > -3.f &&
              w.at.x < 1012.6f && w.pushed == 0.f && !w.crooked, say(w.at.x) + ", " + say(goal().y) + w.log);
        const float side = goal().y;
        drives(30, side);
        check("round: ... and past both", logged("is round it"), w.log);
        second(stretch(986, 988.2f, -9, 2));
        check("round: all of it taken: not back for nothing, and the log says how far it looked", !ad::shown().round && !logged("more for the curve to the left") && logged("to the left: something stands there") && logged("looked at up to 5."), w.log);
        second(trolleys, 1008.5f);
        check("round: free further aside, but no room behind for that", !ad::shown().round && !logged("more for the curve to the left") && logged("to the left: too near for the curve"), w.log);
        second(nothing, 1007.5f);
        check("round: no room behind for that: it stays, and the log has the numbers", !ad::shown().round && !logged("more for the curve") && logged("no way round it: to the left: too near for the curve (") && logged("8.0 m free beside it, it needs 2.8 m") && logged("m of 12 m"), w.log);
        second(stretch(980, 1003, -9, -1.5f));
        check("round: a fence there: it does not go back for nothing", !ad::shown().round && !logged("more for the curve to the left") && logged("to the left: something stands there"), w.log);
        comes(nothing);
        drives(1.5f, -0.3f);
        w.speed = 0, ticks(5000);
        check("round: it does not move: it gives up, and the old way counts again", !ad::shown().round && logged("did not get round it") && !(flagsGiven() & 0x1000000u), w.log);
        const auto times = [] { int n = 0; for (std::size_t at = 0; (at = w.log.find("goes round it", at)) != std::string::npos; ++at) ++n; return n; };
        rolls(60000);
        check("round: once for the same car", times() == 1);
        comes(nothing);
        drives(1.5f, -0.3f);
        w.ray = stretch(w.at.x - 3.3f, w.at.x - 2.6f, -9, 9), w.speed = 0, ticks(300);
        check("round: something at the bumper: it stops at once", !ad::shown().round && logged("something is at the bumper"), w.log);
        comes(nothing);
        w.keys['W'] = true, ticks(1000);
        check("round: W takes over there as well", ad::way() == ad::Way::none && said("you took the wheel"), w.notes);
        comes(nothing);
        ad::retune({1, 80, false, false});
        check("round: a faster gear does not make it fast there", near2(number(w.calls.back().c[2]), 3));
        fresh();
        go(ad::Way::waypoint, 1, 35);
        w.ground = 39.5f, w.speed = 0, w.others = {{{8, 0x800}, {994, 1.5f, 40}, 0, false, false}, {{9, 0x910}, {985, 0, 40}, 0, true, false}};
        rolls(60000);
        check("round: not in a queue", !logged("round it"), w.log);
        fresh();
        go(ad::Way::waypoint, 1, 35);
        w.speed = 0, w.hasGround = false, w.others = {{{8, 0x800}, {994, 1.5f, 40}, 0, false, false}};
        rolls(35000);
        check("round: not where the ground is not known", logged("the ground there is not known") && !ad::shown().round, w.log);
        const auto stuckWith = [&](auto set) {  // pushes in a drive that stays stuck
            fresh();
            go(ad::Way::waypoint, 3, 35);
            w.speed = 0, w.others = {{{8, 0x800}, {994, 1.5f, 40}, 0, false, false}};
            set();
            rolls(62000);
            return w.pushes;
        };
        check("back: not when somebody stands behind it", stuckWith([] { w.taken = [](const Vector3& p) { return p.x > 1003; }; }) == 0 && ad::way() == ad::Way::none);
        check("back: not with a wall behind it", stuckWith([] { w.ray = [](const Vector3& a, const Vector3& b) { vinco::viewing::Hit h; if (b.x > a.x) h.any = true, h.distance = 3; return h; }; }) == 0);
        check("back: not in a game without the ray", stuckWith([] { w.missing[kRay] = true; }) == 0);
        check("back: the end has its words", ad::lastEnd() == "stopped, the car is stuck - drive it free, then switch it on again", ad::lastEnd());
        fresh();
        go(ad::Way::waypoint, 3, 35);
        w.speed = 0, w.others = {{{8, 0x800}, {994, 1.5f, 40}, 0, false, false}};
        rolls(25500);
        const bool began = ad::shown().back;
        w.taken = [](const Vector3& p) { return p.x > 1003; };
        rolls(500);
        check("back: somebody steps behind it: it stops at once", began && !ad::shown().back && w.pushed == 0.f && w.at.x < 1003.f);
        fresh();
        go(ad::Way::waypoint, 3, 35);
        w.speed = 0, w.others = {{{8, 0x800}, {994, 1.5f, 40}, 0, false, false}};
        rolls(25500);
        const int before_ = w.pushes;
        w.keys['W'] = true;
        rolls(1000);
        check("back: W takes over there as well", before_ > 0 && ad::way() == ad::Way::none && w.pushes <= before_ + 1 && said("you took the wheel"), w.notes);
        fresh();
        go();
        w.speed = 0, w.others = {{{5, 0x500}, {994, 0, 40}, 0, true, false}, {{6, 0x600}, {987, 0, 40}, 0, true, true}};
        ticks(85000);
        check("ahead: a queue at a light is waited for", tasks() == 1 && logged("a car with a driver 6.0 m ahead, 2 in the row, at a light"), w.log);
        fresh();
        go();
        w.missing[kLight] = true, w.speed = 0, w.others = {{{5, 0x500}, {994, 0, 40}, 0, true, true}};
        ticks(44000);
        const int before = tasks();
        ticks(2000);
        check("ahead: a build that knows no lights waits 45 s as before", before == 1 && tasks() == 2 && !w.crooked);
    }
    for (const bool clock : {true, false}) {
        fresh();
        if (!clock) w.missing[kTimer] = true;
        go(ad::Way::waypoint, 3);
        ticks(55000);
        const std::string where = clock ? "stuck: " : "stuck, a build without the game's clock: ";
        check(where + "four more tasks first", tasks() == 5 && ad::way() == ad::Way::waypoint && logged("normal, try 5") == false && logged("ignores lights, past what stands there, try 5"), std::to_string(tasks()));
        ticks(7000);
        check(where + "said", said("stopped, the car is stuck - drive it free, then switch it on again") && count(kClear) == 1 && ad::way() == ad::Way::none, w.notes);
    }
    fresh();
    go(ad::Way::waypoint, 0);
    ticks(44000);
    check("stands: careful at a red light", tasks() == 1);
    ticks(2000);
    check("stands: not longer than 45 s", tasks() == 2);
    ticks(10000, 10);
    check("stands: and on", tasks() == 2 && ad::way() == ad::Way::waypoint);
}
// The idle camera comes after 50 s without a key and stays; the cinema camera is the same to us. The world goes on.
void filmed() {
    fresh();
    w.at = {2500, 0, 40}, w.speed = 0, w.brakes = 0;
    go();
    int n = 0;
    for (; n < 4000 && ad::way() != ad::Way::none; ++n) {
        if (n == 1000) w.playing = false, w.filmed = true;
        const float told = w.halts ? 0.f : number(std::find_if(w.calls.rbegin(), w.calls.rend(), [](const Call& c) { return c.id == kPaceOf; })->c[2]);
        w.speed += std::clamp(told - w.speed, -0.2f, 0.15f);
        ticks(50, w.speed);
    }
    check("filmed: the drive slows down and arrives", said("you have arrived") && w.at.x > -5 && w.at.x < 25 && w.speed < 0.5f && w.letGo == 0, say(w.at.x) + " m, " + say(w.speed) + " m/s, " + w.notes);
    check("filmed: near the goal it changed from the line to the place", count(kToCoord) == 1 && tasks() == 2);
    check("filmed: the wheel is yours at once, not after the film", !w.playing && count(kClear) == 1);

    fresh();
    go(ad::Way::waypoint, 3);
    w.playing = false, w.filmed = true;
    ticks(62000);
    check("filmed: a wall is noticed", said("stopped, the car is stuck - drive it free, then switch it on again") && tasks() == 5 && count(kClear) == 1, w.notes);
    fresh();
    go();
    w.playing = false, w.filmed = true;
    w.way = {0, 900, 0};
    ticks(300, 10);
    check("filmed: a moved waypoint is followed", tasks() == 2);
    w.calls.clear();
    ad::retune({0, 30});
    check("filmed: a new gear is told at once", w.calls.size() == 2);
    ticks(1000, 10);
    w.keys['S'] = true;
    ticks(50, 10);
    check("filmed: your keys count", said("you took the wheel") && count(kClear) == 1);

    fresh();
    w.playing = false, w.filmed = true;
    check("filmed: a drive can begin there", go().ok() && tasks() == 1 && ad::way() == ad::Way::waypoint);
    ad::stop("stopped");
    check("filmed: and be stopped there at once", count(kClear) == 1);

    // The game's clock stands, but no pause is known: another build. A waypoint that is moved on the map is gone for a second.
    fresh();
    go();
    ticks(1000, 10);
    w.timerRuns = false, w.waypoint = false;
    ticks(1000);
    w.waypoint = true, w.way = {0, 900, 0};
    ticks(300);
    check("map: also where the pause cannot be read a waypoint may be moved", ad::way() == ad::Way::waypoint && tasks() == 2 && w.notes.empty(), w.notes);

    // One of our studios is opened on the way: its camera is no scene.
    fresh();
    go();
    w.studio = true, w.way = {0, 900, 0};
    ticks(300, 10);
    check("studio: a moved waypoint is followed", tasks() == 2 && ad::way() == ad::Way::waypoint);
    w.studio = false;

    // A scene or a load: the game leads, whatever the car does.
    fresh();
    go();
    w.playing = false, w.way = {0, 900, 0}, w.calls.clear();
    ticks(5000, 10);
    check("filmed: in a scene nothing is given", w.calls.empty() && ad::way() == ad::Way::waypoint);
    w.playing = true;
    ticks(300, 10);
    check("filmed: but after it", tasks() == 1);
}
void lineInTheGame() {
    fresh();
    w.at = {140, 0, 40}, w.line = {{140, 0, 40}, {60, 0, 40}, {60, -60, 40}, {0, -60, 40}};
    go();
    ticks(4000, 18.5f);
    check("the line in the game: 66 m left, still along it", tasks() == 1 && count(kWander) == 1 && !logged("another task"), w.log);
    w.line.clear();
    ticks(1000);
    check("the line in the game: gone: to its next point, and the log says why", count(kToCoord) == 1 && logged("another task: 66 m as the crow flies, the line is gone, 126 m and 3 points of it left") && logged("to the next point of the line"), w.log);
    check("the line in the game: every call as the game wants it", !w.crooked);
}
void wholeWay() {  // the made-up game drives as it was told last
    fresh();
    w.at = {2500, 0, 40}, w.speed = 0, w.brakes = 0;
    w.node = [](const Vector3&, Vector3* to) { return w.at.x < 500 && (*to = {0, 8, 40, 0}, true); };
    go(ad::Way::waypoint, 2, 100);
    int n = 0;
    for (; n < 4000 && ad::way() != ad::Way::none; ++n) {
        const float told = w.halts ? 0.f : number(std::find_if(w.calls.rbegin(), w.calls.rend(), [](const Call& c) { return c.id == kPaceOf; })->c[2]);
        w.speed += std::clamp(told - w.speed, -0.2f, 0.15f);  // 4 and 3 m/s2
        ticks(50, w.speed);
    }
    check("whole way: from 2500 m at 100 mph to the goal", said("you have arrived") && w.at.x > -5 && w.at.x < 25 && w.speed < 0.5f && w.letGo == 0, say(w.at.x) + " m, " + say(w.speed) + " m/s, " + w.notes);
    check("whole way: two tasks, few speeds, a hundred seconds at most", tasks() == 2 && count(kPaceOf) < 30 && n < 2000, std::to_string(count(kPaceOf)));
    check("whole way: every call as the game wants it", !w.crooked);
}

}  // namespace

int main() {
    g_table = vtest::makeHook();
    g_table.callNative = native;
    vinco::hook = &g_table;
    styles();
    line();
    patience();
    toTheEndOfTheLine();
    pace();
    turns();
    places();
    drives();
    starts();
    startsInAPause();
    lastMetres();
    parking();
    halting();
    indicating();
    cruising();
    ends();
    reload();
    standing();
    filmed();
    lineInTheGame();
    wholeWay();
    return vtest::finish("autodrivetest");
}
