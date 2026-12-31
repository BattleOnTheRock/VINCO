// Where the arrows on the road lie (menu/route_path.h): bends, slopes, a bridge over a road, crossings. The roads are made up here.
#include "../menu/route_path.h"

#include <chrono>
#include <string>

#include "support/check.h"

using namespace vhroute;
using vtest::check;

namespace {
std::string num(double v) { return std::to_string(v); }
struct Road {
    std::vector<Point> at;
    std::vector<float> cum;
    explicit Road(std::vector<Point> p) : at(std::move(p)) {
        for (size_t i = 0; i < at.size(); ++i) cum.push_back(i ? cum[i - 1] + std::hypot(at[i].x - at[i - 1].x, at[i].y - at[i - 1].y) : 0.f);
    }
    Way<Point> way() const { return {at.data(), cum.data(), static_cast<int>(at.size())}; }
};
const auto flat = [](float, float, float from, float* z) { return *z = 0.f, from > 0.f; };
float off(const Road& r, float x, float y) {  // how far from the line
    float best = 1e9f;
    for (size_t i = 0; i + 1 < r.at.size(); ++i) {
        const float vx = r.at[i + 1].x - r.at[i].x, vy = r.at[i + 1].y - r.at[i].y, l = vx * vx + vy * vy;
        const float t = std::clamp(((x - r.at[i].x) * vx + (y - r.at[i].y) * vy) / l, 0.f, 1.f);
        best = std::min(best, std::hypot(x - r.at[i].x - vx * t, y - r.at[i].y - vy * t));
    }
    return best;
}

FILE* g_out = nullptr;  // with a file as the argument: what lies where, for a picture
void tell(const char* scene, const std::vector<Arrow>& all, const Road& road) {
    if (!g_out) return;
    for (const Point& p : road.at) std::fprintf(g_out, "%s\troad\t%.3f\t%.3f\t%.3f\n", scene, p.x, p.y, p.z);
    for (const Arrow& a : all) std::fprintf(g_out, "%s\tarrow\t%.3f\t%.3f\t%.3f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%d\n", scene, a.x, a.y, a.z, a.heading, a.pitch, a.dist, a.to, a.turn, a.goal);
}

void straight() {
    const Road r({{0, 0, 0}, {0, 300, 0}});
    std::vector<Arrow> a;
    lay(r.way(), {4.f, 140.f, 10.f, 1.7f}, flat, &a);
    bool lane = true, even = true;
    for (size_t i = 0; i < a.size(); ++i) {
        lane = lane && std::fabs(a[i].x - 1.7f) < 0.01f && std::fabs(a[i].heading) < 0.01f && std::fabs(a[i].pitch) < 0.01f && a[i].z == 0.f;
        even = even && (!i || std::fabs(a[i].y - a[i - 1].y - 10.f) < 0.01f);
    }
    check("straight: on the right, ten metres apart, flat", a.size() == 14 && lane && even, std::to_string(a.size()));
    std::vector<Arrow> b;
    lay(r.way(), {14.f, 140.f, 10.f, 1.7f}, flat, &b);
    bool same = false;
    for (const Arrow& p : a) for (const Arrow& q : b) if (p.id == q.id) same = std::fabs(p.y - q.y) < 0.001f;
    check("straight: ten metres on, each lies where it lay", same && a[1].id == b[0].id);
    const Road back({{0, 300, 0}, {0, 0, 0}});
    lay(back.way(), {4.f, 100.f, 10.f, 1.7f}, flat, &a);
    check("straight: going the other way it is the other side", std::fabs(a[0].x + 1.7f) < 0.01f && std::fabs(std::fabs(a[0].heading) - 180.f) < 0.01f);
    lay(r.way(), {250.f, 140.f, 10.f, 1.7f}, flat, &a);
    check("goal: the last one is the mark, at the end itself", a.size() == 5 && a.back().goal && a.back().id == 0 && a.back().x == 0.f && a.back().y == 300.f && !a[3].goal);
    Wish cut{250.f, 140.f, 10.f, 1.7f};
    cut.whole = false, cut.end = 1003.f;
    lay(r.way(), cut, flat, &a);
    bool none = true;
    for (const Arrow& p : a) none = none && !p.goal && std::fabs(std::fmod(1003.f - p.y, 10.f)) < 0.01f;
    check("goal: a route that is known only in part has none yet, and its places are counted from the real end", none && !a.empty());
}

void bends() {
    std::vector<Point> p;
    for (int i = 0; i <= 30; ++i) p.push_back({-60.f + 60.f * std::cos(i * 0.0524f), 60.f * std::sin(i * 0.0524f), 0.f});  // a quarter circle of 60 m, to the left
    const Road r(p);
    std::vector<Arrow> a;
    lay(r.way(), {0.f, 200.f, 10.f, 1.7f}, flat, &a);
    bool on = true, along = true;
    for (size_t i = 0; i + 1 < a.size(); ++i) {
        const float out = std::hypot(a[i].x + 60.f, a[i].y);
        on = on && std::fabs(out - 61.7f) < 0.5f;
        along = along && std::fabs(between(headingOf(-a[i].y, a[i].x + 60.f), a[i].heading)) < 4.f;
    }
    tell("bend", a, r);
    check("bend: each on the outer lane, in the direction of the road there", a.size() >= 9 && on && along, std::to_string(a.size()));

    // a crossing: 100 m north, then right, points only at the corners
    const Road c({{0, 0, 0}, {0, 100, 0}, {150, 100, 0}});
    const Turn turns[1] = {{100.f, 2}};
    Wish w{20.f, 160.f, 10.f, 1.7f, turns, 1};
    lay(c.way(), w, flat, &a);
    bool near = true, apart = true, before = true, behind = true;
    float worst = 0.f, sharp = 0.f;
    int here = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const float at = w.along + a[i].dist;
        near = near && off(c, a[i].x, a[i].y) < 2.8f, worst = std::max(worst, off(c, a[i].x, a[i].y));
        if (i) apart = apart && std::hypot(a[i].x - a[i - 1].x, a[i].y - a[i - 1].y) > 4.f, sharp = std::max(sharp, std::fabs(between(a[i - 1].heading, a[i].heading)));
        if (at < 100.f) before = before && std::fabs(a[i].to - (100.f - at)) < 0.01f && a[i].kind == 2;
        if (at > 100.f + kBehind + 0.5f) behind = behind && a[i].to < 0.f;
        here += a[i].turn == 2;
    }
    tell("crossing", a, c);
    const auto from = std::chrono::steady_clock::now();
    std::vector<Arrow> b;
    for (int i = 0; i < 2000; ++i) lay(c.way(), w, flat, &b);
    std::printf("      laying %zu arrows: %.1f us, without the game's answers\n", b.size(), std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count() / 2000);
    check("crossing: all of them on the road, none on another one", near && apart, num(worst));
    check("crossing: the corner is taken round, not in one step", sharp < 80.f, num(sharp));
    check("crossing: after it on the right again", a.back().goal || a.back().y < 99.f, num(a.back().y));
    check("crossing: every arrow knows how far the turn is, and those behind it are past it", before && behind && here == 1, std::to_string(here));
    const Road l({{0, 0, 0}, {0, 100, 0}, {-150, 100, 0}});
    lay(l.way(), {20.f, 160.f, 10.f, 1.7f}, flat, &a);
    bool right = true;
    for (const Arrow& q : a) if (!q.goal && q.dist > 95.f) right = right && q.y > 101.f;
    check("crossing: to the left, and there on the right side too", right);
    // back the way you came: the arrows do not fold over each other
    const Road u({{0, 0, 0}, {0, 100, 0}, {9, 104, 0}, {9, 0, 0}});
    lay(u.way(), {60.f, 90.f, 5.f, 3.5f}, flat, &a);
    bool fold = false;
    for (size_t i = 1; i < a.size(); ++i) fold = fold || std::hypot(a[i].x - a[i - 1].x, a[i].y - a[i - 1].y) < 0.8f;
    check("a turn back: no two in one place", !fold);
}

void slopes() {
    // a hill the route knows only by its foot and its end: the ground tells the rest
    const auto hill = [](float, float y, float from, float* z) { return *z = 14.f * std::sin(std::clamp(y / 280.f, 0.f, 1.f) * 3.1416f), from >= *z; };
    std::vector<Point> p;
    for (int i = 0; i <= 14; ++i) { float z = 0.f; hill(0, i * 20.f, 1e9f, &z), p.push_back({0.f, i * 20.f, z + 0.4f}); }
    const Road r(p);
    std::vector<Arrow> a;
    lay(r.way(), {0.f, 280.f, 10.f, 1.7f}, hill, &a);
    bool on = true, tilt = true;
    for (size_t i = 1; i + 1 < a.size(); ++i) {
        float z = 0.f;
        hill(0, a[i].y, 1e9f, &z);
        on = on && std::fabs(a[i].z - z) < 0.02f && a[i].sure;
        const float real = std::atan(14.f * 3.1416f / 280.f * std::cos(a[i].y / 280.f * 3.1416f)) * kDegrees;
        tilt = tilt && std::fabs(a[i].pitch - real) < 0.6f;
    }
    tell("hill", a, r);
    check("slope: each on the ground", on);
    check("slope: each as steep as the road there, up and down", tilt && a[2].pitch > 5.f && a[a.size() - 3].pitch < -5.f, num(a[2].pitch));
    // a box lies on the road
    const auto box = [&](float x, float y, float from, float* z) { const bool ok = hill(x, y, from, z); if (std::fabs(y - 100.f) < 2.f) *z += 1.1f; return ok; };
    lay(r.way(), {0.f, 280.f, 10.f, 1.7f}, box, &a);
    float z = 0.f, worst = 0.f;
    for (const Arrow& q : a) hill(0, q.y, 1e9f, &z), worst = std::max(worst, std::fabs(q.z - z));
    check("slope: what lies on the road does not lift one", worst < 0.3f, num(worst));
    // far ahead nothing is loaded yet
    const auto part = [&](float x, float y, float from, float* out) { return y < 90.f && hill(x, y, from, out); };
    lay(r.way(), {0.f, 200.f, 10.f, 1.7f}, part, &a);
    worst = 0.f;
    bool told = true, calm = true;
    for (const Arrow& q : a) {
        hill(0, q.y, 1e9f, &z), worst = std::max(worst, std::fabs(q.z - z)), told = told && q.sure == (q.y < 90.f);
        calm = calm && std::fabs(q.pitch) < 11.f;
    }
    check("slope: where nothing is loaded they go on with the route, without a step", worst < 0.35f && told && calm, num(worst));
}

void bridge() {
    // the road north at 0 m, a bridge across it at 6 m, 12 m wide; the bridge has ramps
    const auto deck = [](float x) { return std::clamp(6.f - std::max(0.f, std::fabs(x) - 30.f) * 0.10f, 0.f, 6.f); };
    const auto world = [&](float x, float y, float from, float* z) {
        const float up = deck(x);
        if (std::fabs(y - 100.f) < 6.f && up > 0.f && from >= up) return *z = up, true;
        return *z = 0.f, from >= 0.f;
    };
    const Road under({{0, 0, 0.2f}, {0, 200, 0.2f}});
    std::vector<Arrow> a;
    lay(under.way(), {0.f, 200.f, 5.f, 1.7f}, world, &a);
    bool low = true;
    for (const Arrow& q : a) low = low && q.z == 0.f && std::fabs(q.pitch) < 0.1f;
    tell("under a bridge", a, under);
    check("bridge: the road under it stays under it", low && a.size() > 30);
    std::vector<Point> p;
    for (int i = -6; i <= 6; ++i) p.push_back({i * 20.f, 100.f, deck(i * 20.f) + 0.3f});
    const Road over(p);
    lay(over.way(), {0.f, 240.f, 5.f, 1.7f}, world, &a);
    bool on = true;
    float worst = 0.f;
    for (const Arrow& q : a) worst = std::max(worst, std::fabs(q.z - deck(q.x))), on = on && q.sure;
    tell("over a bridge", a, over);
    check("bridge: the road over it stays on it, up the ramp and down", on && worst < 0.05f, num(worst));
    // the points of the route far apart: up the ramp it cuts through the ground, by more than the game's question allows for
    const Road rough({{-120, 100, 0.2f}, {0, 100, 6.2f}, {120, 100, 0.2f}});
    lay(rough.way(), {0.f, 240.f, 5.f, 1.7f}, world, &a);
    worst = 0.f;
    for (const Arrow& q : a) if (std::fabs(q.x) < 110.f) worst = std::max(worst, std::fabs(q.z - deck(q.x)));
    check("bridge: also with a rough route", worst < 0.6f, num(worst));
}

void lanes() {
    Lane l;
    check("lane: before it knows, half a lane to the right", l.goal() == Lane::kStart);
    for (int i = 0; i < 40; ++i) l.told(i % 7 == 0 ? -3.4f : 3.5f + 0.2f * static_cast<float>(i % 3), 2.f, 60.f, 8.f);  // now and then you overtake
    check("lane: it learns where you drive", std::fabs(l.goal() - 3.7f) < 0.3f, num(l.goal()));
    const float from = l.now(0.f), to = l.now(0.1f);
    check("lane: and goes there slowly", to - from > 0.f && to - from < 0.05f, num(to - from));
    Lane in;
    for (int i = 0; i < 40; ++i) in.told(0.1f * static_cast<float>(i % 5) - 0.2f, 1.f, 50.f, 8.f);
    check("lane: a route that runs in the lane needs no step aside", std::fabs(in.goal()) < 0.2f, num(in.goal()));
    Lane wrong;
    for (int i = 0; i < 40; ++i) wrong.told(-2.f, 1.f, 50.f, 8.f), wrong.told(4.f, 60.f, 50.f, 8.f), wrong.told(4.f, 0.f, 6.f, 8.f), wrong.told(20.f, 0.f, 50.f, 8.f);
    check("lane: the wrong side, a turn, walking pace and a car park teach it nothing", wrong.goal() == Lane::kStart && wrong.readings() == 0);
    const Road r({{0, 0, 0}, {0, 100, 0}, {100, 100, 0}});
    float way = 0.f;
    check("lane: how far to the right you are", std::fabs(rightOf(r.way(), 50.f, 2.f, 50.f, &way) - 2.f) < 0.01f && std::fabs(way) < 0.01f);
    check("lane: and going east", std::fabs(rightOf(r.way(), 150.f, 50.f, 97.f, &way) - 3.f) < 0.01f && std::fabs(way + 90.f) < 0.01f, num(way));
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && fopen_s(&g_out, argv[1], "w")) return 2;
    straight(), bends(), slopes(), bridge(), lanes();
    if (g_out) std::fclose(g_out);
    return vtest::finish("routepathtest");
}
