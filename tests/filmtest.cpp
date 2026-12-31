// The arithmetic of a camera ride (menu/film_core.h): it meets every point, has no kink and no leap, turns the short way, keeps an even speed when
// asked to, stands where it shall stand, and refuses broken numbers.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "../menu/film_core.h"
#include "support/check.h"

namespace film = vinco::film;
using vtest::check;

namespace {

double apart(const Vector3& a, const Vector3& b) { return std::sqrt(std::pow(double(a.x) - b.x, 2) + std::pow(double(a.y) - b.y, 2) + std::pow(double(a.z) - b.z, 2)); }
std::string text(double v) { return std::to_string(v); }
film::Point point(float x, float y, float z, float yaw = 0.f, int ms = 2000, float lens = 50.f, float world = 1.f, float pitch = 0.f) {
    film::Point p;
    p.at = Vector3{x, y, z, 0.f}, p.yaw = yaw, p.ms = ms, p.lens = lens, p.world = world, p.pitch = pitch;
    return p;
}
film::Ride winding() {
    film::Ride r;
    r.points = {point(100, 200, 10, 0.2f, 1500, 60, 1.f), point(110, 215, 14, 1.4f, 2500, 30, 0.25f, -0.4f), point(104, 230, 12, 3.0f, 900, 30, 0.5f, 0.3f), point(90, 228, 20, -2.6f, 3100, 90, 1.f), point(80, 200, 11, -1.f)};
    return r;
}
film::Path pathOf(const film::Ride& r) {
    film::Path p;
    p.set(r);
    return p;
}
struct Walk { double fastest = 0, slowest = 1e9, jerk = 0, turn = 0, metres = 0; };
Walk walk(const film::Path& p, double step = 5.0, double from = 0.0, double to = 0.0) {  // speeds in metres a second
    Walk w;
    if (to <= 0.0) to = p.ms();
    double last = -1;
    for (double t = from + step; t <= to; t += step) {
        const film::Shot a = p.at(t - step), b = p.at(t);
        const double v = apart(a.at, b.at) / step * 1000.0;
        w.metres += apart(a.at, b.at);
        w.fastest = std::max(w.fastest, v), w.slowest = std::min(w.slowest, v);
        if (last >= 0) w.jerk = std::max(w.jerk, std::fabs(v - last));
        w.turn = std::max(w.turn, std::fabs(double(b.yaw) - a.yaw) / step * 1000.0);
        last = v;
    }
    return w;
}

void points() {
    for (const bool soft : {false, true})
        for (const bool even : {false, true}) {
            film::Ride r = winding();
            r.soft = soft, r.even = even;
            const film::Path p = pathOf(r);
            const std::string how = std::string(soft ? "soft" : "plain") + (even ? ", even" : "");
            double worst = 0, before = -1;
            bool order = true, values = true;
            for (std::size_t i = 0; i < r.points.size(); ++i) {
                const double when = p.msOf(i);
                const film::Shot s = p.at(when);
                worst = std::max(worst, apart(s.at, r.points[i].at));
                values = values && std::fabs(s.lens - r.points[i].lens) < 0.2f && std::fabs(s.world - r.points[i].world) < 0.01f && std::fabs(s.pitch - r.points[i].pitch) < 0.01f &&
                         std::fabs(std::remainder(double(s.yaw) - r.points[i].yaw, film::kTurn)) < 0.01;
                order = order && when > before, before = when;
            }
            check("it meets every point: " + how, worst < 0.03, text(worst));
            check("with view, lens and pace: " + how, values);
            check("one after the other, the last one at the end: " + how, order && std::fabs(before - 8000.0) < 0.5 && std::fabs(p.ms() - 8000.0) < 0.01, text(before));
        }
    const film::Path p = pathOf(winding());
    check("each at its own time", std::fabs(p.msOf(1) - 1500) < 0.01 && std::fabs(p.msOf(3) - 4900) < 0.01 && p.msOf(99) == p.msOf(4));
    check("before the start and behind the end it stands", apart(p.at(-500).at, p.at(0).at) == 0 && apart(p.at(1e9).at, p.at(p.ms()).at) == 0);
    check("the pace of the world is asked for only when one is another", p.paced() && !pathOf([] { film::Ride r = winding(); for (auto& q : r.points) q.world = 1.f; return r; }()).paced());
}

void smooth() {
    for (const bool even : {false, true}) {
        film::Ride r = winding();
        r.even = even;
        const Walk w = walk(pathOf(r));
        // 5 ms further the speed is nearly the same. A kink would be seen as a leap of whole metres a second.
        check(even ? "no leap in the speed, even" : "no leap in the speed", w.jerk < w.fastest * 0.05, text(w.jerk) + " of " + text(w.fastest));
    }
    film::Ride r = winding();
    const film::Path p = pathOf(r);
    double kink = 0;
    for (std::size_t i = 1; i + 1 < r.points.size(); ++i) {
        const double t = p.msOf(i);
        const Vector3 a = p.at(t - 1).at, m = p.at(t).at, b = p.at(t + 1).at;
        kink = std::max(kink, apart(Vector3{b.x - m.x, b.y - m.y, b.z - m.z, 0}, Vector3{m.x - a.x, m.y - a.y, m.z - a.z, 0}) / std::max(1e-6, apart(a, m)));
    }
    check("no kink at a point: the same direction before and behind it", kink < 0.08, text(kink));
    const double start = apart(p.at(0).at, p.at(50).at), later = apart(p.at(700).at, p.at(750).at), end = apart(p.at(p.ms() - 50).at, p.at(p.ms()).at);
    check("a gentle start and a gentle end", start < later * 0.2 && end < later * 0.2, text(start) + " " + text(later) + " " + text(end));
    r.soft = false;
    const film::Path hard = pathOf(r);
    check("without it the camera moves from the first moment", apart(hard.at(0).at, hard.at(50).at) > start * 3);
}

void shortWay() {
    film::Ride r;
    r.points = {point(0, 0, 0, 3.0f), point(5, 0, 0, -3.0f), point(10, 0, 0, 2.9f)};
    const Walk w = walk(pathOf(r));
    check("round the back it turns 16 degrees and not 344", w.turn < 0.5, text(w.turn));
    r.points = {point(0, 0, 0, 0.1f), point(5, 0, 0, 0.1f + 7 * 6.2831853f)};
    check("whole turns more are none", walk(pathOf(r)).turn < 0.01);
}

void limits() {
    film::Ride r;
    r.points = {point(0, 0, 0, 0, 500, 10, 0.1f, -1.55f), point(1, 0, 0, 0, 500, 120, 1.f, 1.55f), point(30, 0, 0, 0, 4000, 120, 1.f, 1.55f), point(31, 0, 0, 0, 300, 10, 0.1f, -1.55f)};
    bool inside = true;
    for (const bool soft : {false, true}) {
        r.soft = soft;
        const film::Path p = pathOf(r);
        for (double t = 0; t <= p.ms(); t += 7) {
            const film::Shot s = p.at(t);
            inside = inside && s.lens >= 9.999f && s.lens <= 120.001f && s.world >= 0.0999f && s.world <= 1.0001f && std::fabs(s.pitch) <= 1.5501f;
        }
    }
    check("between the points no value goes beyond them", inside);
    r.points = {point(0, 0, 5), point(10, 0, 5, 0, 1000), point(10, 0, 5, 1.f, 1000), point(20, 8, 5)};
    for (const bool even : {false, true}) {
        r.even = even, r.soft = true;
        const film::Path p = pathOf(r);
        double off = 0;
        for (double t = p.msOf(1); t <= p.msOf(2); t += 5) off = std::max(off, apart(p.at(t).at, Vector3{10, 0, 5, 0}));
        check(even ? "two equal points are a stop, even" : "two equal points are a stop", off < 0.02 && p.msOf(2) - p.msOf(1) > 700, text(off) + " " + text(p.msOf(2) - p.msOf(1)));
    }
    r.points = {point(3, 4, 5, 0.f), point(3, 4, 5, 1.f)};
    for (const bool even : {false, true}) {
        r.even = even;
        const film::Path p = pathOf(r);
        check("only turning on the spot", apart(p.at(1000).at, Vector3{3, 4, 5, 0}) < 0.001 && std::fabs(p.at(1000).yaw - 0.5f) < 0.02f, text(p.at(1000).yaw));
    }
}

void evenSpeed() {
    film::Ride r;
    r.points = {point(0, 0, 0, 0, 4000), point(5, 0, 0, 0, 1000), point(60, 10, 0, 0, 3000), point(60, 40, 5)};
    r.even = true, r.soft = false;
    const Walk w = walk(pathOf(r));
    check("even: the same speed all along", w.fastest / w.slowest < 1.15, text(w.slowest) + " to " + text(w.fastest));
    r.even = false;
    const Walk own = walk(pathOf(r));
    check("else each leg has its own", own.fastest / std::max(0.01, own.slowest) > 3);
    r.even = r.soft = true;
    const film::Path p = pathOf(r);
    const Walk middle = walk(p, 5, 1100, p.ms() - 1100);
    check("even and gentle: even between the ends", middle.fastest / middle.slowest < 1.15, text(middle.slowest) + " to " + text(middle.fastest));
    check("and still from the first to the last point", apart(p.at(0).at, r.points[0].at) < 0.001 && apart(p.at(p.ms()).at, r.points[3].at) < 0.001);
    check("easing keeps both ends and goes only forward", film::eased(0, 0.2) == 0 && std::fabs(film::eased(1, 0.2) - 1) < 1e-12 && std::fabs(film::eased(0.5, 0.2) - 0.5) < 1e-12 &&
                                                              std::fabs(film::eased(0.2, 0.2) - film::eased(0.2 - 1e-9, 0.2)) < 1e-6 && film::eased(0.3, 0) == 0.3);
}

void broken() {
    const Vector3 here{100, 200, 10, 0};
    const float none = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
    const auto why = [&](const film::Ride& r) { return film::wrong(r, here, 150.f); };
    check("a good one", why(winding()).empty(), why(winding()));
    film::Ride r;
    check("no point", !why(r).empty());
    r.points = {point(100, 200, 10)};
    check("one point", !why(r).empty());
    r.points.assign(20, point(100, 200, 10, 0, 500));
    check("twenty", why(r).empty(), why(r));
    r.points.assign(21, point(100, 200, 10, 0, 500));
    check("twenty-one", !why(r).empty());
    const auto with = [&](auto change) {
        film::Ride one = winding();
        change(one);
        return !why(one).empty();
    };
    for (const float bad : {none, endless, -endless})
        check("numbers that are none", with([&](film::Ride& x) { x.points[1].at.y = bad; }) && with([&](film::Ride& x) { x.points[4].yaw = bad; }) && with([&](film::Ride& x) { x.points[0].pitch = bad; }) &&
                                           with([&](film::Ride& x) { x.points[2].lens = bad; }) && with([&](film::Ride& x) { x.points[2].world = bad; }) && with([&](film::Ride& x) { x.hand = bad; }));
    check("too far away", with([](film::Ride& x) { x.points[3].at.x = 300; }) && with([](film::Ride& x) { x.points[3].at.z = 3e38f; }));
    check("a lens, a pace, a view out of bounds", with([](film::Ride& x) { x.points[1].lens = 5; }) && with([](film::Ride& x) { x.points[1].lens = 130; }) && with([](film::Ride& x) { x.points[1].world = 0; }) &&
                                                      with([](film::Ride& x) { x.points[1].world = 2; }) && with([](film::Ride& x) { x.points[1].pitch = 2; }) && with([](film::Ride& x) { x.points[1].yaw = 1e6f; }));
    check("times", with([](film::Ride& x) { x.points[1].ms = 0; }) && with([](film::Ride& x) { x.points[1].ms = -5; }) && with([](film::Ride& x) { x.points[0].ms = 60000; }) &&
                       !with([](film::Ride& x) { x.points[4].ms = -5; }));
    film::Ride brief;
    brief.points = {point(100, 200, 10, 0, 900), point(101, 200, 10)};
    check("less than a second in all", !why(brief).empty());
    check("nothing set: it answers all the same", film::Path{}.empty() && film::Path{}.ms() == 0 && film::Path{}.at(5).lens == 50.f && film::Path{}.msOf(3) == 0);
}

void byTheGame() {
    film::Ride r;
    r.soft = false, r.points = {point(0, 0, 10, 0.5f, 4000), point(8, 4, 12, 1.5f)};
    const auto straight = [](const film::Ride& x) { film::Path p; p.set(x); return p.straight(); };
    film::Path p;
    p.set(r);
    bool line = true;
    for (int i = 0; i <= 10; ++i) line = line && apart(p.at(400.0 * i).at, Vector3{0.8f * i, 0.4f * i, 10.f + 0.2f * i, 0.f}) < 0.001 && std::fabs(p.at(400.0 * i).yaw - (0.5 + 0.1 * i)) < 0.001;
    check("two points, no gentle start: a line at one speed, the game can go along it", straight(r) && line);
    const auto with = [&](auto change) { film::Ride x = r; change(x); return straight(x); };
    check("not with a gentle start, a third point or a slow world", !with([](film::Ride& x) { x.soft = true; }) && !with([](film::Ride& x) { x.points.push_back(point(9, 9, 9)); }) && !with([](film::Ride& x) { x.points[1].world = 0.5f; }));
    check("not across the south, where the game's angles leap", !with([](film::Ride& x) { x.points[0].yaw = 3.0f, x.points[1].yaw = -3.0f; }) && !with([](film::Ride& x) { x.points[0].yaw = 5.f, x.points[1].yaw = 5.5f; }));
    check("nothing set: nobody goes", !film::Path{}.straight());
}

void hand() {
    const film::Shot s{Vector3{1, 2, 3, 0}, 0.1f, 0.2f, 50.f, 1.f};
    const film::Shot still = film::shaken(s, 1234, 0.f);
    check("a tripod does not move", apart(still.at, s.at) == 0 && still.yaw == s.yaw && still.pitch == s.pitch);
    double turned = 0, moved = 0, leap = 0, closer = 0;
    for (double t = 0; t < 60000; t += 10) {
        const film::Shot a = film::shaken(s, t, 1.f), b = film::shaken(s, t + 10, 1.f);
        film::Shot tele = s;
        tele.lens = 15.f;
        turned = std::max(turned, std::fabs(double(a.yaw) - s.yaw)), moved = std::max(moved, apart(a.at, s.at)), leap = std::max(leap, std::fabs(double(b.yaw) - a.yaw));
        closer = std::max(closer, std::fabs(double(film::shaken(tele, t, 1.f).yaw) - s.yaw));
    }
    check("a hand sways by a degree or so and a few centimetres", turned > 0.012 && turned < 0.03 && moved > 0.015 && moved < 0.08, text(turned) + " " + text(moved));
    check("without a leap", leap < 0.0015, text(leap));
    check("less with a close lens", closer < turned * 0.4, text(closer));
    check("the second take is like the first", film::shaken(s, 4321, 0.5f).yaw == film::shaken(s, 4321, 0.5f).yaw && film::shaken(s, 4321, 9.f).yaw == film::shaken(s, 4321, 1.f).yaw);
}

void bars() {
    check("2.39 on 16:9", std::fabs(film::barHeight(2.39f, 16.f / 9.f) - 0.1281f) < 0.0005f, text(film::barHeight(2.39f, 16.f / 9.f)));
    check("1.85 on 16:9", std::fabs(film::barHeight(1.85f, 16.f / 9.f) - 0.0195f) < 0.0005f, text(film::barHeight(1.85f, 16.f / 9.f)));
    check("none on a wide screen, none for nonsense", film::barHeight(2.35f, 21.f / 9.f + 0.1f) == 0.f && film::barHeight(0.f, 1.78f) == 0.f && film::barHeight(std::nanf(""), 1.78f) == 0.f && film::barHeight(2.39f, 0.f) == 0.f);
}

}  // namespace

int main() {
    points(), smooth(), shortWay(), limits(), evenSpeed(), broken(), byTheGame(), hand(), bars();
    return vtest::finish("filmtest");
}
