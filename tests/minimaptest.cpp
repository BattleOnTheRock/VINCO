// The menu's own minimap without the game: the roads that are made of single points are laid beside the roads of a made-up town
// (tests/minimap_town.h), then the questions a tick may ask, the edge of the map, the names, the water, the loan of the game's own map.
// At the end the pictures, painted by the hook's own painter:
//   minimaptest [folder [4k]]    the folder gets them as PNG; day.png and night.png in it, when they are there, lie under them; 4k: all on a
//                                window of 3840 pixels, for looking at them closely
#include "minimap_town.h"
#include "paint_harness.h"
#include "support/check.h"
#include "support/hook_table.h"

#include "../hook/drawing.h"
#include "../menu/minimap_draw.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

using namespace vhminimap;

namespace {

std::string fmt(const char* f, ...) {
    char b[400];
    va_list a;
    va_start(a, f);
    std::vsnprintf(b, sizeof b, f, a);
    va_end(a);
    return b;
}
const char* nameOf(uint32_t code) {
    for (const vhstreet::Road& r : vhstreet::kRoads)
        if (r.code == code) return r.name;
    return nullptr;
}

const town::Town& theTown() {
    static const town::Town t;
    return t;
}

// ---- asking -----------------------------------------------------------------------------------------------------------------
struct Asked { int roads = 0, names = 0, ticks = 0, most = 0; double micros = 0, worst = 0; };
// As the menu does it: so many questions a tick, until there is nothing to ask, or ENOUGH says so.
Asked explore(Roads& r, Spot me, float reach, int each, const std::function<bool(const Asked&)>& enough = {}) {
    Asked a;
    const town::Town& t = theTown();
    for (; a.ticks < 20000; ++a.ticks) {
        int n = 0;
        double own = 0;
        for (; n < each; ++n) {
            const auto from = std::chrono::steady_clock::now();
            const Question q = r.next(me, 0.f, reach);
            own += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count();
            if (!q.what) break;
            town::Point p{};
            const bool found = t.nearest(q.at, p);
            const auto back = std::chrono::steady_clock::now();
            if (q.what == Question::NAME) ++a.names, r.name(q, p.street, classOf(nameOf(p.street)));
            else ++a.roads, r.road(q, found, p.at, 0.f, p.way);
            own += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - back).count();
        }
        const auto from = std::chrono::steady_clock::now();
        const bool fresh = r.work(48);
        own += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count();
        a.micros += own, a.worst = std::max(a.worst, own), a.most = std::max(a.most, n);
        if (enough && enough(a)) break;
        if (!n && !fresh) break;
    }
    return a;
}
float toRoads(const Roads& r, Spot p) {
    float best = 1e9f;
    for (const Road& w : r.roads()) {
        if (p.x < w.low.x - 10.f || p.x > w.high.x + 10.f || p.y < w.low.y - 10.f || p.y > w.high.y + 10.f) continue;
        for (size_t i = 0; i + 1 < w.at.size(); ++i) {
            const Spot u = w.at[i + 1] - w.at[i];
            const float t = std::clamp(dot(p - w.at[i], u) / std::max(dot(u, u), 0.001f), 0.f, 1.f);
            best = std::min(best, apart(p, w.at[i] + u * t));
        }
    }
    return best;
}
struct Share { float there = 0, wrong = 0; };
Share compare(const Roads& r, Spot me, float reach) {
    const town::Town& t = theTown();
    int all = 0, have = 0, drawn = 0, wrong = 0;
    for (const town::Way& w : t.ways)
        for (const Spot& p : w.at)
            if (apart(p, me) < reach) ++all, have += toRoads(r, p) < 6.f;
    for (const Road& w : r.roads())
        for (size_t i = 0; i + 1 < w.at.size(); ++i) {
            const float d = apart(w.at[i], w.at[i + 1]);
            for (float s = 0; s < d; s += 5.f) {
                const Spot p = w.at[i] + (w.at[i + 1] - w.at[i]) * (s / d);
                if (apart(p, me) >= reach) continue;
                float best = 1e9f;
                for (const town::Way& o : t.ways)
                    for (const Spot& q : o.at) best = std::min(best, apart(p, q));
                ++drawn, wrong += best > 7.f;
            }
        }
    return {all ? static_cast<float>(have) / static_cast<float>(all) : 0.f, drawn ? static_cast<float>(wrong) / static_cast<float>(drawn) : 0.f};
}

void testRoads() {
    check("the names of the made-up town are in the menu's list", town::codeOf("Rialto Cswy") && town::codeOf("I-97") && town::codeOf("Shore Dr") && town::codeOf("SR-27") && town::codeOf("Seaview Blvd"));
    static const struct { const char* what; Spot me; float reach, there, wrong; } kPlaces[] = {
        {"the middle of the town", {0.f, 0.f}, 300.f, 0.93f, 0.03f},
        {"the shore", {760.f, -60.f}, 300.f, 0.93f, 0.03f},
        {"the motorway", {-820.f, 120.f}, 300.f, 0.93f, 0.03f},
        {"the country", {-1500.f, 100.f}, 450.f, 0.93f, 0.03f},
        {"the town from far off", {100.f, 100.f}, 600.f, 0.93f, 0.03f}};
    for (const auto& p : kPlaces) {
        Roads r;
        const Asked a = explore(r, p.me, p.reach, 6);
        const Share s = compare(r, p.me, p.reach * 0.9f);
        std::printf("      %s: %d questions for roads, %d for names, %d ticks of 6, %zu points, %zu roads; %.1f %% of the roads are there, %.1f %% of the drawn ones are wrong; own work %.1f us a tick, the longest %.0f us\n",
                    p.what, a.roads, a.names, a.ticks, r.live(), r.roads().size(), s.there * 100.f, s.wrong * 100.f, a.micros / std::max(1, a.ticks), a.worst);
        check(fmt("roads: %s, what is there is drawn", p.what), s.there >= p.there, fmt("%.3f", s.there));
        check(fmt("roads: %s, what is drawn is there", p.what), s.wrong <= p.wrong, fmt("%.3f", s.wrong));
    }
    {  // the near ones first: after a second of 20 ticks the streets around you are there
        Roads r;
        const Asked a = explore(r, {0.f, 0.f}, 300.f, 6, [](const Asked& x) { return x.roads + x.names >= 360; });
        r.work(5000);
        const Share s = compare(r, {0.f, 0.f}, 130.f);
        check("roads: near you first", s.there > 0.85f, fmt("%.3f after %d questions", s.there, a.roads + a.names));
    }
    {  // a drive: what lies behind is thrown away, what lies ahead comes in time
        Roads r;
        explore(r, {-2300.f, 660.f}, 300.f, 6);
        size_t most = 0;
        int asked = 0, ticks = 0;
        float worst = 1.f;
        for (float x = -2300.f; x < 600.f; x += 1.4f, ++ticks) {  // 28 m/s at 20 ticks a second
            const Spot me{x, x < -700.f ? 520.f : 60.f};
            for (int k = 0; k < 6; ++k) {
                const Question q = r.next(me + Spot{90.f, 0.f}, 0.f, 300.f);
                if (!q.what) break;
                town::Point p{};
                const bool found = theTown().nearest(q.at, p);
                ++asked;
                if (q.what == Question::NAME) r.name(q, p.street, classOf(nameOf(p.street)));
                else r.road(q, found, p.at, 0.f, p.way);
            }
            r.work(48);
            most = std::max(most, r.live());
            if (ticks % 200 == 199) worst = std::min(worst, compare(r, me, 170.f).there);
        }
        std::printf("      a drive of %d ticks: %.1f questions a tick, at most %zu points kept, at the worst moment %.1f %% of the roads within 170 m\n", ticks, static_cast<double>(asked) / ticks, most, worst * 100.f);
        check("roads: on a drive they are there in time", worst > 0.85f, fmt("%.3f", worst));
        check("roads: what lies behind is thrown away", most < 1200 && r.squares() < 60, fmt("%zu points, %zu squares", most, r.squares()));
    }
    {
        Roads r;
        Question q = r.next({0.f, 0.f}, 0.f, 200.f);
        int n = 0;
        for (; q.what && n < 100; ++n) r.road(q, false, {}, 0.f, {}), q = r.next({0.f, 0.f}, 0.f, 200.f);
        check("roads: the open sea takes one question a square", !q.what && n <= 16 && r.live() == 0, fmt("%d", n));
        r.clear();
        check("roads: cleared", r.live() == 0 && r.roads().empty() && r.squares() == 0);
    }
    check("the kind of a street by its name", classOf("I-97") == MOTORWAY && classOf("Rialto Cswy") == MOTORWAY && classOf("Mariner's Hwy") == MOTORWAY && classOf("SR-27") == MOTORWAY &&
                                                  classOf("Seaview Blvd") == MAIN && classOf("Omega Pkwy") == MAIN && classOf("NE 2nd St") == STREET && classOf("Ibis Rd") == STREET && classOf(nullptr) == LANE);
}

void testBudget() {
    Budget b;
    int asked = 0;
    float spent = 0;
    for (int i = 0; i < 400; ++i) {  // the game takes 20 us for each
        b.tick(60.f);
        const int n = b.may();
        if (n) b.told(n, static_cast<float>(n) * 20.f);
        if (i >= 200) asked += n, spent += static_cast<float>(n) * 20.f;
    }
    check("budget: three of 20 us fit into 60 us", asked > 560 && asked < 620, fmt("%d", asked));
    check("budget: it is kept", spent / 200.f <= 62.f, fmt("%.1f", spent / 200.f));
    Budget slow;
    asked = 0;
    for (int i = 0; i < 1000; ++i) {
        slow.tick(60.f);
        const int n = slow.may();
        if (n) slow.told(n, static_cast<float>(n) * 170.f);
        if (i >= 500) asked += n;
    }
    check("budget: a slow game is asked now and then", asked > 130 && asked < 190, fmt("%d", asked));
    Budget fast;
    for (int i = 0; i < 300; ++i) {
        fast.tick(60.f);
        if (const int n = fast.may()) fast.told(n, static_cast<float>(n) * 0.4f);
    }
    fast.tick(60.f);
    check("budget: never more than the most of a tick", fast.may() == Budget::kMost);
    b.told(3, 5000.f);  // another program had the processor
    check("budget: one long tick does not count for ever", b.each() < 35.f, fmt("%.1f", b.each()));
}

void testView() {
    View v;
    v.me = {100.f, 200.f}, v.up = {0.f, 1.f}, v.metres = 100.f;
    float u, w, s;
    check("view: north up, east is right", v.place({200.f, 200.f}, u, w, s) && std::fabs(u - 1.f) < 1e-4f && std::fabs(w) < 1e-4f);
    check("view: north is at the top", v.place({100.f, 300.f}, u, w, s) && std::fabs(u) < 1e-4f && std::fabs(w + 1.f) < 1e-4f);
    v.up = {1.f, 0.f};  // you look east
    check("view: looking east, south is right", v.place({100.f, 100.f}, u, w, s) && std::fabs(u - 1.f) < 1e-4f && std::fabs(w) < 1e-4f);
    v.tilt = 1.f, v.down = 0.35f, v.up = unit({0.3f, 0.8f});
    bool back = true;
    for (float a = -0.9f; a <= 0.9f; a += 0.3f)
        for (float b = -0.9f; b <= 0.9f; b += 0.3f) back = back && v.place(v.world(a, b), u, w, s) && std::fabs(u - a) < 1e-3f && std::fabs(w - b) < 1e-3f;
    check("view: there and back again, laid back", back);
    float u2, w2, s2;
    v.place(v.me + v.up * 150.f, u, w, s), v.place(v.me + v.up * -40.f, u2, w2, s2);
    check("view: what is far looks smaller", s < 1.f && s2 > 1.f);
    check("view: far behind you there is no place", !v.place(v.me + v.up * -900.f, u, w, s));
    check("zoom: it grows with the speed", metresFor(0, true, false, 0, 2, true) < metresFor(100, true, false, 0, 2, true) && metresFor(100, true, false, 0, 2, true) < metresFor(200, true, false, 0, 2, true));
    check("zoom: closer by hand", metresFor(50, true, false, 0, 0, true) < metresFor(50, true, false, 0, 4, true) && metresFor(300, true, true, 900, 4, true) <= 620.f);
    check("zoom: without the speed it stays", metresFor(0, true, false, 0, 2, false) == metresFor(200, true, false, 0, 2, false));
    Mover m;
    float worst = 0.f, step = 0.f;
    Spot last;
    for (uint64_t t = 1000; t < 5000; t += 16) {  // a car at 20 m/s, read five times a second
        const float x = static_cast<float>(t - 1000) * 0.02f;
        if ((t - 1000) % 208 == 0) m.told({x, 0.f}, t);
        const Spot p = m.now(t, 0.016f);
        if (t > 2500) worst = std::max(worst, std::fabs(p.x - x)), step = std::max(step, std::fabs(p.x - last.x - 0.32f));
        last = p;
    }
    check("movers: between two readings they go on, evenly", worst < 1.2f && step < 0.12f, fmt("%.2f m off, a step %.2f m uneven", worst, step));
    m.told({900.f, 0.f}, 5200);
    check("movers: set down somewhere else, they do not fly there", m.now(5200, 0.016f).x == 900.f);
    Calm calm;
    calm.of(1.f, 0.1f);
    check("calm: what trembles does not move", calm.of(1.05f, 0.1f) == 1.f && calm.of(1.2f, 0.1f) == 1.2f);
}

float areaOf(const std::vector<Spot>& p) {
    float a = 0;
    for (size_t i = 0; i < p.size(); ++i) a += cross(p[i], p[(i + 1) % p.size()]);
    return std::fabs(a) / 2.f;
}
void testEdge() {
    for (const bool square : {false, true}) {
        const char* const what = square ? "square" : "circle";
        const std::vector<Spot> e = outline(square);
        bool right = true;
        for (const Spot& p : e) right = right && std::fabs(outness(square, p.x, p.y) - 1.f) < 0.004f;
        check(fmt("edge, %s: its outline is the edge", what), right && e.size() <= 64);
        std::vector<Spot> whole{{-0.2f, -0.2f}, {0.2f, -0.2f}, {0.2f, 0.2f}, {-0.2f, 0.2f}}, all{{-3.f, -3.f}, {3.f, -3.f}, {3.f, 3.f}, {-3.f, 3.f}}, none{{2.f, 2.f}, {3.f, 2.f}, {3.f, 3.f}},
            half{{-2.f, -0.1f}, {2.f, -0.1f}, {2.f, 0.1f}, {-2.f, 0.1f}};
        crop(whole, e), crop(all, e), crop(none, e), crop(half, e);
        check(fmt("edge, %s: inside nothing is cut", what), whole.size() == 4);
        check(fmt("edge, %s: a shape over all of it becomes the map", what), std::fabs(areaOf(all) - areaOf(e)) < 0.01f, fmt("%f of %f", areaOf(all), areaOf(e)));
        check(fmt("edge, %s: outside nothing is left", what), none.size() < 3);
        right = !half.empty();
        for (const Spot& p : half) right = right && outness(square, p.x, p.y) < 1.003f;
        check(fmt("edge, %s: a street ends at it", what), right && std::fabs(areaOf(half) - 0.4f) < 0.02f, fmt("%f", areaOf(half)));
        float u = 3.f, v = -4.f;
        const bool out = toEdge(square, u, v, 0.1f);
        check(fmt("edge, %s: what is far goes to it, in its direction", what), out && std::fabs(outness(square, u, v) - 0.9f) < 0.01f && std::fabs(u / v + 0.75f) < 0.01f);
        u = 0.2f, v = 0.1f;
        check(fmt("edge, %s: what is near stays", what), !toEdge(square, u, v, 0.1f) && u == 0.2f);
    }
    // a line as shapes: as long and as wide as it is, no gap in a bend
    std::vector<Bead> line;
    for (int i = 0; i <= 40; ++i) line.push_back({{std::cos(static_cast<float>(i) * 0.05f), std::sin(static_cast<float>(i) * 0.05f)}, 0.02f});
    float area = 0;
    size_t parts = 0, corners = 0;
    ribbon(line, 0.f, 12, [&](std::vector<Spot>& p) { area += areaOf(p), ++parts, corners = std::max(corners, p.size()); });
    check("line: as large as it is long and wide", std::fabs(area - 2.f * 0.04f) < 0.002f && corners <= 12, fmt("%f, %zu parts of %zu", area, parts, corners));
}

void testLabels() {
    Roads r;
    explore(r, {0.f, 0.f}, 300.f, 6);
    View v;
    v.metres = 150.f, v.tilt = 0.6f, v.down = 0.3f, v.up = unit({0.2f, 1.f});
    const auto wide = [](uint32_t c) { return nameOf(c) ? 0.06f * static_cast<float>(std::strlen(nameOf(c))) : 0.f; };
    std::vector<Label> now = labels(r.roads(), v, false, {}, 5, 0.09f, wide, {});
    check("names: some are there", now.size() >= 3, fmt("%zu", now.size()));
    bool once = true, inside = true;
    for (size_t i = 0; i < now.size(); ++i) {
        for (size_t k = 0; k < i; ++k) once = once && now[i].street != now[k].street;
        float a, b, s;
        inside = inside && v.place(now[i].at, a, b, s) && outness(false, a, b) < 0.93f && toRoads(r, now[i].at) < 1.f;
    }
    check("names: each once", once);
    check("names: inside, on the road", inside);
    const std::vector<Label> first = now;
    v.me = {6.f, 9.f};
    now = labels(r.roads(), v, false, first, 5, 0.09f, wide, {});
    size_t stayed = 0;
    for (const Label& l : now)
        for (const Label& o : first) stayed += l.street == o.street && apart(l.at, o.at) < 0.01f;
    check("names: they stay where they are in the world", stayed + 1 >= first.size(), fmt("%zu of %zu", stayed, first.size()));
    Label l;
    l.at = {0.f, 40.f}, l.way = {0.f, 1.f};
    int turns = 0;
    bool was = false, readable = true;
    v = View{};
    for (int k = 0; k < 720; ++k) {  // the map turns once round, trembling
        const float a = (static_cast<float>(k) * 0.5f + (k % 2 ? 1.5f : 0.f)) * 0.0174533f;
        v.up = {std::sin(a), std::cos(a)};
        const float at = labelAngle(l, v);
        readable = readable && std::fabs(at) <= 100.f;
        turns += l.turned != was, was = l.turned;
    }
    check("names: always readable, and turned over only twice in a full turn", readable && turns <= 3, fmt("%d", turns));
}

void testWater() {
    WaterRule rule;
    check("water: without answers nothing is decided", rule.judge() == 0);
    for (int i = 0; i < 30; ++i) rule.told(true, i == 3 ? 4.f : 0.02f * static_cast<float>(i % 3)), rule.told(false, 1.1f + 0.1f * static_cast<float>(i % 9));
    check("water: a height that parts them is found", rule.judge() == 1 && rule.wet(0.03f) && !rule.wet(1.1f), fmt("%f", rule.level()));
    WaterRule none;
    for (int i = 0; i < 40; ++i) none.told(i % 2 == 0, static_cast<float>(i % 7));
    check("water: a table that does not tell them apart draws none", none.judge() == -1);
    WaterRule bad;
    for (int i = 0; i < 40; ++i) bad.told(i % 2 == 0, NAN);
    check("water: what is no number does not count", bad.judge() == 0);
    Water w;
    Spot at;
    int n = 0;
    while (w.next({820.f, 0.f}, 300.f, at) && n < 5000) w.told(at, town::Town::height(at)), ++n;
    check("water: every spot is asked once", n == 15 * 15, fmt("%d", n));
    check("water: the shapes are made once", w.build({820.f, 0.f}, 300.f, 0.4f) && !w.build({820.f, 0.f}, 300.f, 0.4f) && !w.shapes().empty());
    int right = 0, all = 0;
    for (float x = 560.f; x < 1080.f; x += 13.f)
        for (float y = -260.f; y < 260.f; y += 13.f) {
            bool wet = false;
            for (const auto& s : w.shapes()) {
                bool in = true;
                for (size_t i = 0; i < s.size(); ++i) in = in && cross(s[(i + 1) % s.size()] - s[i], Spot{x, y} - s[i]) >= 0.f;
                wet = wet || in;
            }
            ++all, right += wet == town::Town::water({x, y});
        }
    check("water: the shore is where it is", static_cast<float>(right) / static_cast<float>(all) > 0.94f, fmt("%d of %d", right, all));
    // 200 m on and back again: every height there is still known, nothing is told, and the water behind you has to be drawn all the same.
    Water v;
    const auto covered = [&v](float fromX, float toX) {
        int in = 0, sea = 0;
        for (float x = fromX; x < toX; x += 13.f)
            for (float y = -260.f; y < 260.f; y += 13.f) {
                if (!town::Town::water({x, y})) continue;
                bool wet = false;
                for (const auto& s : v.shapes()) {
                    bool inside = true;
                    for (size_t i = 0; i < s.size(); ++i) inside = inside && cross(s[(i + 1) % s.size()] - s[i], Spot{x, y} - s[i]) >= 0.f;
                    wet = wet || inside;
                }
                ++sea, in += wet;
            }
        return sea ? static_cast<float>(in) / static_cast<float>(sea) : -1.f;
    };
    const Spot here{1120.f, 0.f}, there{1320.f, 0.f};
    for (n = 0; v.next(here, 300.f, at) && n < 5000; ++n) v.told(at, town::Town::height(at));
    v.build(here, 300.f, 0.4f);
    const float before = covered(900.f, 960.f);
    for (n = 0; v.next(there, 300.f, at) && n < 5000; ++n) v.told(at, town::Town::height(at));
    v.build(there, 300.f, 0.4f);
    const bool nothingToAsk = !v.next(here, 300.f, at);
    v.build(here, 300.f, 0.4f);
    check("water: back where you were nothing has to be asked again", nothingToAsk && before > 0.9f, fmt("%f", before));
    check("water: ... and the water behind you is drawn again", covered(900.f, 960.f) >= before - 0.001f, fmt("%f, before %f", covered(900.f, 960.f), before));
    check("water: ... and the shapes are still made once", !v.build(here, 300.f, 0.4f));
}

// ---- the loan of the game's own map ------------------------------------------------------------------------------------------
struct Game { int map = 1; int file = -1; int writes = 0; };  // its setting; the note on the disk
void play(Lent& l, Game& g, bool want, int calls = 4) {
    for (int i = 0; i < calls; ++i) switch (l.step(want, g.map)) {
            case Lent::NOTE: g.file = l.before = g.map; break;
            case Lent::HIDE: g.map = Lent::kOff, ++g.writes; break;
            case Lent::GIVE_BACK: g.map = l.before, ++g.writes; break;
            case Lent::FORGET: g.file = l.before = -1; break;
            case Lent::NOTHING: break;
        }
}
void testLent() {
    Lent l;
    Game g;
    play(l, g, false);
    check("the game's map: untouched while nobody asks", g.map == 1 && g.file == -1 && g.writes == 0);
    check("the game's map: written down before it is hidden", l.step(true, g.map) == Lent::NOTE);
    play(l, g, true);
    check("the game's map: hidden, and what it was stands on the disk", g.map == Lent::kOff && g.file == 1 && g.writes == 1);
    play(l, g, true, 20);
    check("the game's map: once is enough", g.writes == 1);
    play(l, g, false);
    check("the game's map: given back, and the note is gone", g.map == 1 && g.file == -1);
    // a crash
    g.map = 0;
    play(l, g, true);
    Lent after;
    after.found(g.file);
    play(after, g, false);
    check("the game's map: given back at the next start", g.map == 0 && g.file == -1);
    // a crash, and the rows are still on
    play(after, g, true);
    Lent again;
    again.found(g.file);
    play(again, g, true);
    check("the game's map: still hidden after a crash with the row on", g.map == Lent::kOff && g.file == 0);
    play(again, g, false);
    check("the game's map: and given back as it was", g.map == 0);
    // off by your own choice
    Game own;
    own.map = Lent::kOff;
    Lent none;
    play(none, own, true), play(none, own, false);
    check("the game's map: off by your own choice stays off", own.map == Lent::kOff && own.writes == 0 && own.file == -1);
    // you switch it on again in the game's menu
    Game you;
    Lent m;
    play(m, you, true);
    you.map = 0;
    play(m, you, true, 10);
    check("the game's map: your own change in the game's menu counts", you.map == 0 && you.file == -1);
    play(m, you, false), play(m, you, true);
    check("the game's map: the row used again hides it again", you.map == Lent::kOff && you.file == 0);
    // a mission so short that the menu still waits for the game's answer when it is over
    Game brief;
    Lent s;
    play(s, brief, true);
    play(s, brief, false, 1);
    check("the game's map: a mission begins, it is back", brief.map == 1);
    play(s, brief, true, 10);
    check("the game's map: and it is hidden again after a short mission", brief.map == Lent::kOff && brief.file == 1);
    Lent quiet;
    check("the game's map: nothing while the setting cannot be read", quiet.step(true, -1) == Lent::NOTHING);
}

// ---- pictures ------------------------------------------------------------------------------------------------------------------
vtest::Stage* g_stage = nullptr;
VincoHook drawingHook() {
    VincoHook h = vtest::makeHook();
    h.fill = [](const VincoArea* area, uint32_t rgba) { vinco::addFill(g_stage->list, area, rgba); };
    h.text = [](const char* s, float x, float y, const VincoTextLook* look) { vinco::addText(g_stage->list, s, x, y, look, nullptr); };
    h.polygon = [](const float* xy, int corners, uint32_t rgba) { g_stage->list.shape(xy, corners, rgba); };
    h.polygonBlend = [](const float* xy, int corners, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) { g_stage->list.blend(xy, corners, from, to, x0, y0, x1, y1); };
    return h;
}

struct Ground {
    Roads roads;
    Water water;
    Spot me;
};
Ground& groundAt(Spot me, float reach) {
    static std::vector<std::unique_ptr<Ground>> all;
    for (auto& g : all) if (apart(g->me, me) < 0.1f) return *g;
    all.push_back(std::make_unique<Ground>());
    Ground& g = *all.back();
    g.me = me;
    explore(g.roads, me, reach, 24);
    Spot at;
    while (g.water.next(me, reach, at)) g.water.told(at, town::Town::height(at));
    g.water.build(me, reach, 0.4f);
    return g;
}
Spot onRoad(Spot p) {
    Spot best = p;
    float d = 1e9f;
    for (const town::Way& w : theTown().ways)
        for (const Spot& q : w.at) if (apart(p, q) < d) d = apart(p, q), best = q;
    return best;
}
// Along the made-up roads from one spot to another: the shortest way over their points.
std::vector<Spot> way(Spot from, Spot to) {
    static std::vector<Spot> at;
    static std::vector<std::vector<int>> next;
    if (at.empty()) {
        for (const town::Way& w : theTown().ways)
            for (size_t i = 0; i < w.at.size(); ++i) at.push_back(w.at[i]);
        std::unordered_map<int64_t, std::vector<int>> grid;
        const auto key = [](Spot p, int dx, int dy) { return static_cast<int64_t>(std::floor(p.x / 6.f) + static_cast<float>(dx)) * 100000 + static_cast<int64_t>(std::floor(p.y / 6.f) + static_cast<float>(dy)); };
        for (size_t i = 0; i < at.size(); ++i) grid[key(at[i], 0, 0)].push_back(static_cast<int>(i));
        next.resize(at.size());
        for (size_t i = 0; i < at.size(); ++i)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (const auto it = grid.find(key(at[i], dx, dy)); it != grid.end())
                        for (const int k : it->second) if (k != static_cast<int>(i) && apart(at[i], at[static_cast<size_t>(k)]) < 5.2f) next[i].push_back(k);
    }
    const auto nearest = [&](Spot p) {
        int b = 0;
        for (size_t i = 0; i < at.size(); ++i) if (apart(at[i], p) < apart(at[static_cast<size_t>(b)], p)) b = static_cast<int>(i);
        return b;
    };
    const int a = nearest(from), b = nearest(to);
    std::vector<float> d(at.size(), 1e9f);
    std::vector<int> back(at.size(), -1);
    std::vector<std::pair<float, int>> heap{{0.f, a}};
    d[static_cast<size_t>(a)] = 0;
    while (!heap.empty()) {
        std::pop_heap(heap.begin(), heap.end(), std::greater<>());
        const auto [away, i] = heap.back();
        heap.pop_back();
        if (i == b) break;
        if (away > d[static_cast<size_t>(i)]) continue;
        for (const int k : next[static_cast<size_t>(i)]) {
            const float t = away + apart(at[static_cast<size_t>(i)], at[static_cast<size_t>(k)]);
            if (t < d[static_cast<size_t>(k)]) d[static_cast<size_t>(k)] = t, back[static_cast<size_t>(k)] = i, heap.push_back({t, k}), std::push_heap(heap.begin(), heap.end(), std::greater<>());
        }
    }
    std::vector<Spot> out;
    for (int i = b; i >= 0; i = back[static_cast<size_t>(i)]) out.push_back(at[static_cast<size_t>(i)]);
    std::reverse(out.begin(), out.end());
    std::vector<Spot> thin;  // about as far apart as the game's own points
    for (size_t i = 0; i < out.size(); ++i) if (i % 3 == 0 || i + 1 == out.size()) thin.push_back(out[i]);
    return thin;
}

struct Shot { const char* name; Spot me; Spot look; float metres; bool drives; };
const Shot kTownShot{"town", {-35.f, -120.f}, {-0.087f, 0.996f}, 165.f, true};
const Shot kShoreShot{"shore", {806.f, -190.f}, {-0.05f, 0.99f}, 200.f, true};
const Shot kLandShot{"country", {-1240.f, 372.f}, {-0.97f, -0.12f}, 330.f, true};
const Shot kFootShot{"foot", {130.f, 42.f}, {0.7f, 0.7f}, 85.f, false};

Scene sceneOf(const Shot& shot, int look, bool square, bool night) {
    Scene s;
    s.look = look, s.square = square, s.light = night ? 0.f : 1.f;
    s.x = 0.012f, s.y = 1.f - kTall - 0.080f, s.tall = kTall;
    const Spot me = shot.drives ? onRoad(shot.me) : shot.me;
    s.view.me = me, s.view.up = unit(shot.look), s.view.metres = shot.metres, s.view.tilt = shot.drives ? 1.f : 0.f, s.view.down = shot.drives ? 0.36f : 0.f;
    s.facing = s.seeing = s.view.up;
    Ground& g = groundAt(shot.me, 650.f);
    s.roads = &g.roads.roads(), s.water = &g.water.shapes();
    return s;
}
void nameStreets(Scene& s) {  // when everything else is there
    s.labels.clear(), s.names.clear();
    if (!s.roads) return;
    const auto wide = [&](uint32_t c) { return nameOf(c) ? vhfont::width(nameOf(c), Picture::kNameTall * s.tall / kTall) / (s.tall / 2.f) : 0.f; };
    s.labels = labels(*s.roads, s.view, s.square, {}, 4, 0.10f, wide, Picture(s).kept());
    for (const Label& l : s.labels) s.names.push_back({l.street, nameOf(l.street)});
}
void routeTo(Scene& s, Spot to, const char* away) {
    s.route = way(s.view.me, to);
    if (!s.route.empty()) s.route.front() = s.view.me;
    Sign goal;
    goal.what = GOAL, goal.at = s.route.empty() ? to : s.route.back(), goal.stays = true, goal.text = away;
    s.signs.push_back(goal);
    // the first real bend on the way, as the navigation says it
    float at = 0, turnAt = 0;
    const auto along = [&](float m) {
        for (size_t i = 1; i < s.route.size(); ++i) {
            const float d = apart(s.route[i], s.route[i - 1]);
            if (m <= d) return s.route[i - 1] + (s.route[i] - s.route[i - 1]) * (m / std::max(d, 0.01f));
            m -= d;
        }
        return s.route.back();
    };
    s.turnKind = -1;
    for (float m = 30.f; m < 900.f && s.route.size() > 2; m += 4.f) {
        const Spot a = unit(along(m) - along(m - 24.f)), b = unit(along(m + 24.f) - along(m));
        if (dot(a, b) > 0.6f) continue;
        turnAt = m, s.turnKind = cross(a, b) > 0.f ? 6 : 2;
        s.turnIn = fmt("%.0f m", std::round(m / 10.f) * 10.f);
        break;
    }
    if (s.turnKind < 0) return;
    for (size_t i = 1; i < s.route.size(); ++i) {
        const float d = apart(s.route[i], s.route[i - 1]);
        if (at + d > turnAt - 18.f && at < turnAt + 24.f) s.turn.push_back(s.route[i]);
        at += d;
    }
}

double g_paint = 0;
bool save(vtest::Stage& stage, const std::filesystem::path& folder, const std::string& name, bool night) {
    if (folder.empty()) return true;
    const std::filesystem::path under = folder / (night ? "night.png" : "day.png");
    const std::filesystem::path bands;
    if (!stage.ground(std::filesystem::exists(under) ? &under : &bands)) return false;
    vtest::Image seen;
    const bool ok = stage.paint(seen) && vtest::savePng(folder / (name + ".png"), seen);
    stage.ground(nullptr);
    return ok;
}

void testPictures(const std::filesystem::path& folder, bool allLarge) {
    vtest::Stage stage;
    if (!stage.open() || !stage.size(1920, 1080)) {
        check("pictures: the painter starts", false);
        return;
    }
    g_stage = &stage;
    const VincoHook hook = drawingHook();
    const VincoHook* const before = vinco::hook;
    vinco::hook = &hook;
    static const char* const kNames[kLooks] = {"vinco", "dark", "light", "clear", "glass", "pulse", "slate", "modern"};
    size_t most = 0;
    double slowest = 0, sum = 0, make = 0, huge = 0;
    int pictures = 0;
    const auto picture = [&](Scene s, const std::string& name, bool night, bool big) {
        const bool large = big || allLarge;
        nameStreets(s);
        stage.size(large ? 3840 : 1920, large ? 2160 : 1080);
        stage.list.clear();
        auto from = std::chrono::steady_clock::now();
        Picture(s).draw();
        make += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
        most = std::max(most, stage.list.items().size());
        // only the part of the window the map lies in is painted anew in the game
        vtest::Image seen;
        const vinco::Area part{0, static_cast<int>((s.y - 0.02f) * static_cast<float>(stage.h)), static_cast<int>((s.x + s.tall * 9.f / 16.f + 0.02f) * static_cast<float>(stage.w)), stage.h};
        stage.paint(stage.list, seen, {part});  // once for the letters
        from = std::chrono::steady_clock::now();
        stage.paint(stage.list, seen, {part});
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
        if (large) huge = ms;
        else sum += ms, slowest = std::max(slowest, ms), ++pictures;
        size_t outside = 0, inside = 0;
        const float cx = (s.x + s.tall * 9.f / 32.f) * static_cast<float>(stage.w), cy = (s.y + s.tall / 2.f) * static_cast<float>(stage.h), r = s.tall / 2.f * static_cast<float>(stage.h);
        for (int y = 0; y < stage.h; ++y)
            for (int x = 0; x < stage.w; ++x)
                if (seen.at(x, y)) (std::max(std::fabs(static_cast<float>(x) - cx), std::fabs(static_cast<float>(y) - cy)) > r * 1.32f && static_cast<float>(y) < cy ? outside : inside)++;
        check(fmt("picture %s: there is one, and it stays in its place", name.c_str()), inside > 8000 && outside == 0, fmt("%zu in, %zu out", inside, outside));
        check(fmt("picture %s: saved", name.c_str()), save(stage, folder, name, night));
    };
    for (int look = 0; look < kLooks; ++look)
        for (const bool night : {false, true}) {
            if (look == L_SLATE) continue;  // not offered for the map
            const bool square = look % 2 == 1;
            Scene s = sceneOf(kTownShot, look, square, night);
            routeTo(s, {240.f, 330.f}, "640 m");
            s.street = "Glenwood Ave", s.area = "Ocean Beach, Vice Beach", s.blue = night;
            s.signs.push_back({MARK, {-120.f, 20.f}, {0, 1}, 0, 1, true, false, 0, 0xE05297FF, "cup", ""});
            s.signs.push_back({MARK, {-480.f, -260.f}, {0, 1}, 0, 1, true, false, 0, 0xF28C28FF, "wrench", "480 m"});
            s.signs.push_back({FRIEND, s.view.me + Spot{-14.f, -26.f}, {0, 1}, 0, 1, true, false, 0, 0, nullptr, ""});
            s.signs.push_back({PLACE, {60.f, -10.f}, {0, 1}, 0, 1, false, false, 0, 0xF28C28FF, "pump", ""});
            picture(s, std::string("town-") + kNames[look] + (night ? "-night" : "-day"), night, false);
        }
    for (const bool square : {false, true}) {  // garages in a row at the edge, one behind the other
        Scene s = sceneOf(kTownShot, L_VINCO, square, false);
        const Spot me = s.view.me, there = unit(Spot{1.f, 0.35f}), side{-there.y, there.x};
        for (int i = 0; i < 4; ++i)
            s.signs.push_back({MARK, me + there * (290.f + 20.f * static_cast<float>(i)) + side * (12.f * static_cast<float>(i)), {0, 1}, 0, 1, true, false, 0, 0xE05297FF, "garage", fmt("%d yd", 290 + 20 * i)});
        s.signs.push_back({MARK, me - there * 700.f, {0, 1}, 0, 1, true, false, 0, 0xF28C28FF, "wrench", "770 yd"});
        const auto told = Picture(s).distances();
        std::string bad;
        for (size_t i = 0; i < told.size(); ++i)
            for (size_t j = 0; j < i; ++j)
                if (std::fabs(told[i].u - told[j].u) < told[i].w + told[j].w && std::fabs(told[i].v - told[j].v) < told[i].h + told[j].h) bad += " " + std::to_string(j) + " on " + std::to_string(i);
        check("distances: no number on another one", bad.empty(), bad);
        check("distances: the nearest of a row says how far, and so does the one on the other side", told.size() == 2, std::to_string(told.size()));
        {  // what the widget does before it draws (mapRoom): none of them lies on another one, and the one that is shown counts the rest
            Scene crowded = s;
            for (int turn = 0; turn < 2; ++turn) {
                if (turn) routeTo(crowded, me + there * 420.f, "460 yd");
                Crowd crowd;
                std::vector<CrowdMark> marks;
                const Picture first(crowded);
                for (size_t i = 0; i < crowded.signs.size(); ++i) {
                    CrowdMark m;
                    if (first.spotOf(crowded.signs[i], m)) m.key = i + 1, marks.push_back(m);
                }
                crowd.settle(marks, -1.f);
                int shown = 0, behind = 0;
                for (size_t i = 0; i < crowded.signs.size(); ++i) {
                    const Crowd::Room r = crowd.of(i + 1);
                    crowded.signs[i].room = r.room, crowded.signs[i].more = r.more, shown += r.room > 0.5f, behind += r.more;
                }
                check(turn ? "the edge: your goal is shown, the garages behind it are counted" : "the edge: of a row the nearest is shown and counts the others", 
                      shown == 2 && behind == (turn ? 4 : 3) && (!turn || crowded.signs.back().room == 1.f), fmt("%d shown, %d behind", shown, behind));
                check("the edge: a number for each that is shown", Picture(crowded).distances().size() == 2);
                picture(crowded, std::string(turn ? "edge-goal" : "edge-row") + (square ? "-square" : ""), turn == 1, false);
            }
        }
        routeTo(s, me + there * 420.f, "460 yd");
        check("distances: that of your goal goes first", Picture(s).distances().size() == 2, std::to_string(Picture(s).distances().size()));
        picture(s, square ? "marks-in-a-row-square" : "marks-in-a-row", false, false);
    }
    {
        Scene s = sceneOf(kShoreShot, L_VINCO, false, false);
        routeTo(s, {1250.f, 320.f}, "710 m");
        s.street = "Shore Dr  /  5th St", s.area = "Ocean Beach, Vice Beach";
        picture(s, "shore-vinco", false, false);
        s.look = L_PULSE, s.square = true;
        picture(s, "shore-pulse", true, false);
        s.look = L_GAME_LIGHT;
        picture(s, "shore-light", false, false);
        s.look = L_GLASS, s.square = false;
        picture(s, "shore-glass", false, false);
        s.look = L_CLEAR;
        picture(s, "shore-clear", true, false);
    }
    for (const int look : {static_cast<int>(L_VINCO), static_cast<int>(L_GAME_DARK), static_cast<int>(L_GAME_LIGHT)}) {
        Scene s = sceneOf(kLandShot, look, look == L_GAME_DARK, look == L_VINCO);
        routeTo(s, {-2050.f, -90.f}, "1.2 km");
        s.street = "SR-27", s.area = "Grassrivers, Leonard County";
        picture(s, std::string("country-") + kNames[look], look == L_VINCO, false);
    }
    for (const int look : {static_cast<int>(L_VINCO), static_cast<int>(L_CLEAR), static_cast<int>(L_GLASS)}) {  // the police search, on foot
        Scene s = sceneOf(kFootShot, look, false, look == L_VINCO);
        s.street = "NE 16th St", s.area = "Little Cuba, Vice City", s.blue = true, s.seeing = unit({1.f, 0.35f});
        const Spot me = s.view.me;
        s.signs.push_back({OFFICER, me + Spot{34.f, 30.f}, unit({-0.7f, -0.7f}), 0, 1, true, true, 40.f, 0, nullptr, ""});
        s.signs.push_back({OFFICER, me + Spot{-52.f, 12.f}, unit({-1.f, 0.3f}), 5.f, 1, true, false, 40.f, 0, nullptr, ""});
        s.signs.push_back({POLICE_CAR, me + Spot{10.f, -58.f}, unit({0.1f, 1.f}), 0, 1, true, false, 0, 0, nullptr, ""});
        s.signs.push_back({POLICE_CAR, me + Spot{170.f, 40.f}, unit({-1.f, 0.1f}), 0, 1, true, false, 0, 0, nullptr, ""});
        s.signs.push_back({ENEMY, me + Spot{25.f, -22.f}, {0, 1}, -6.f, 1, true, false, 0, 0, nullptr, ""});
        s.signs.push_back({FRIEND, me + Spot{-9.f, -8.f}, {0, 1}, 0, 1, true, false, 0, 0, nullptr, ""});
        for (int i = 0; i < 9; ++i) s.signs.push_back({static_cast<uint8_t>(i % 3 ? PERSON : VEHICLE), me + Spot{std::cos(static_cast<float>(i) * 2.4f), std::sin(static_cast<float>(i) * 2.4f)} * (22.f + 7.f * static_cast<float>(i)), {0.1f, 1.f}, 0, 1, false, false, 0, 0, nullptr, ""});
        picture(s, std::string("police-") + kNames[look], look == L_VINCO, false);
    }
    for (const int look : {static_cast<int>(L_VINCO), static_cast<int>(L_PULSE), static_cast<int>(L_GAME_LIGHT)}) {  // the radar
        Scene s = sceneOf(kTownShot, look, false, look != L_GAME_LIGHT);
        s.radar = true, s.roads = nullptr, s.water = nullptr;
        routeTo(s, {240.f, 330.f}, "640 m");
        s.ringAt[0] = 50.f, s.ringAt[1] = 100.f, s.ring[0] = "50 m", s.ring[1] = "100 m";
        s.street = "Glenwood Ave", s.area = "Ocean Beach, Vice Beach";
        s.signs.push_back({MARK, {-120.f, 20.f}, {0, 1}, 0, 1, true, false, 0, 0xE05297FF, "cup", ""});
        for (int i = 0; i < 7; ++i) s.signs.push_back({VEHICLE, s.view.me + Spot{std::cos(static_cast<float>(i) * 2.4f), std::sin(static_cast<float>(i) * 2.4f)} * (26.f + 13.f * static_cast<float>(i)), {0.1f, 1.f}, 0, 1, false, false, 0, 0, nullptr, ""});
        picture(s, std::string("radar-") + kNames[look], look != L_GAME_LIGHT, false);
    }
    {  // north up, seen from above, and one at the size of a television
        Scene s = sceneOf(kTownShot, L_VINCO, true, false);
        s.view.up = {0.f, 1.f}, s.view.tilt = 0.f, s.view.down = 0.f, s.view.metres = 260.f, s.facing = unit({-0.09f, 1.f}), s.seeing = unit({0.6f, 0.7f});
        routeTo(s, {240.f, 330.f}, "640 m");
        s.street = "Glenwood Ave", s.area = "Ocean Beach, Vice Beach";
        picture(s, "north-vinco", false, false);
        s = sceneOf(kTownShot, L_VINCO, false, true);
        routeTo(s, {240.f, 330.f}, "640 m");
        s.street = "Glenwood Ave", s.area = "Ocean Beach, Vice Beach";
        const double was = make;
        picture(s, "large-vinco", true, true);
        make = was;
    }
    std::printf("      %d pictures: the list of one is made in %.2f ms, painted in %.1f ms (the slowest %.1f; %.1f on a window of 3840), at most %zu pieces\n", pictures, make / std::max(1, pictures), sum / std::max(1, pictures), slowest, huge, most);
    check("pictures: few enough pieces for every frame", most < 2500, fmt("%zu", most));
    vinco::hook = before;
    g_stage = nullptr;
}

}  // namespace

int main(int argc, char** argv) {
    testBudget();
    testView();
    testEdge();
    testRoads();
    testLabels();
    testWater();
    testLent();
    testPictures(argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::path(), argc > 2);
    return vtest::finish("minimaptest");
}
