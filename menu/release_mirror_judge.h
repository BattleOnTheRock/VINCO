// The comparison of the two pictures of the real mirror (release_mirror_compare.inc), as far as it needs no game: what is measured in a
// series of pictures of the same glass, and what follows from it. A is the reflection as it always was, B the game's own mirror picture.
//   sharp     Noise makes a picture look sharp to any plain measure of its edges. So a series is dealt out to two heaps, each heap is
//             averaged, and an edge counts only as far as BOTH heaps have it: slope in one times slope in the other. Noise is another
//             one in each heap, its products cancel out; what is really there stays. The fine slopes are divided by the coarse ones of
//             the same places, so a brighter picture or one with more contrast is not sharper for that. Only places count in which both
//             A and B show something, nothing moves and nothing is blown out. Noise that stands still from picture to picture is not
//             told from detail, so the pictures are always kept for the eye
//   filled    each third of the glass has to differ from A, by more than A differs from itself
//   ground    below the horizon: white or one flat colour, against the brightness of the ground in the plain view and against a car
//             that comes and goes. Washed out: something is there and is too bright. Missing: nothing is
// Not measured is never a yes. Tested by tests/mirrorcomparetest.cpp on made-up pictures (vhcompare::made, also used by the rehearsal).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace vhcompare {
struct Image { int w = 0, h = 0; std::vector<uint8_t> px; };  // blue, green, red; no gap between the rows
struct Part { float x = 0.f, y = 0.f, w = 1.f, h = 1.f; };    // of the glass, 0 to 1
constexpr Part kLower = {0.f, 1.f / 3.f, 1.f, 2.f / 3.f};
enum class Answer { open, yes, no };
struct Said { Answer is = Answer::open; std::string why; };

inline bool good(const Image& p) { return p.w >= 48 && p.h >= 24 && p.px.size() == static_cast<std::size_t>(p.w) * static_cast<std::size_t>(p.h) * 3; }
inline float light(const Image& p, int x, int y) {
    const uint8_t* c = &p.px[(static_cast<std::size_t>(y) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(x)) * 3];
    return 0.0722f * c[0] + 0.7152f * c[1] + 0.2126f * c[2];
}
struct Rows { int x0, x1, y0, y1; };
inline Rows rowsOf(const Part& of, int w, int h) {
    const auto at = [](float v, int n) { return std::clamp(static_cast<int>(std::lround(v * static_cast<float>(n))), 0, n); };
    return {at(of.x, w), at(of.x + of.w, w), at(of.y, h), at(of.y + of.h, h)};
}
inline double white(const Image& p, const Part& of) {  // percent of the points with every colour at 250 or more; NAN: no picture
    if (!good(p)) return NAN;
    const Rows r = rowsOf(of, p.w, p.h);
    std::size_t n = 0, all = 0;
    for (int y = r.y0; y < r.y1; ++y)
        for (int x = r.x0; x < r.x1; ++x, ++all) {
            const uint8_t* c = &p.px[(static_cast<std::size_t>(y) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(x)) * 3];
            n += std::min({c[0], c[1], c[2]}) >= 250;
        }
    return all ? 100.0 * static_cast<double>(n) / static_cast<double>(all) : NAN;
}
inline double middle(const Image& p, const Part& of) {  // the median brightness, 0 to 255
    if (p.w < 1 || p.h < 1 || p.px.size() != static_cast<std::size_t>(p.w) * static_cast<std::size_t>(p.h) * 3) return NAN;
    const Rows r = rowsOf(of, p.w, p.h);
    std::vector<float> all;
    for (int y = r.y0; y < r.y1; ++y) for (int x = r.x0; x < r.x1; ++x) all.push_back(light(p, x, y));
    if (all.empty()) return NAN;
    std::nth_element(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(all.size() / 2), all.end());
    return all[all.size() / 2];
}

// ---- a series of pictures of the same glass
struct Look {
    int w = 0, h = 0, pictures = 0;
    std::vector<float> one, two;  // the brightness, averaged over every second picture
    double white = NAN;           // percent of the lower two thirds, on average over the pictures
    double light = NAN;           // median brightness there
    double flat = NAN;            // how much the averaged brightness differs there from its mean; near 0: one colour
    double noise = NAN;           // of a single picture, in levels of 255
    int moved = 0;                // points a picture had to be moved to lie on the first one, at most
    bool ok() const { return pictures >= 2 && !one.empty(); }
    float at(std::size_t i) const { return 0.5f * (one[i] + two[i]); }
};
constexpr int kReach = 3;  // points a glass may sway between two pictures
inline Look look(const std::vector<Image>& pictures) {
    Look out;
    const Image* first = nullptr;
    std::vector<const Image*> all;
    for (const Image& p : pictures) {
        if (!good(p)) continue;
        if (!first) first = &p;
        if (p.w == first->w && p.h == first->h) all.push_back(&p);
    }
    if (all.size() < 2) return out;
    out.w = first->w, out.h = first->h, out.pictures = static_cast<int>(all.size() & ~std::size_t{1});  // the same number for both heaps
    const std::size_t points = static_cast<std::size_t>(out.w) * static_cast<std::size_t>(out.h);
    out.one.assign(points, 0.f), out.two.assign(points, 0.f);
    const auto w = static_cast<std::size_t>(out.w);
    std::vector<float> lights, base(points), is(points);
    for (std::size_t i = 0; i < points; ++i) base[i] = light(*first, static_cast<int>(i % w), static_cast<int>(i / w));
    double whites = 0.0;
    const float share = 2.f / static_cast<float>(out.pictures);
    for (int n = 0; n < out.pictures; ++n) {
        const Image& p = *all[static_cast<std::size_t>(n)];
        for (std::size_t i = 0; i < points; ++i) is[i] = light(p, static_cast<int>(i % w), static_cast<int>(i / w));
        const auto at = [&](int x, int y) { return is[static_cast<std::size_t>(y) * w + static_cast<std::size_t>(x)]; };
        int bx = 0, by = 0;
        double least = 1e30;
        for (int dy = -kReach; n && dy <= kReach; ++dy)
            for (int dx = -kReach; dx <= kReach; ++dx) {
                double sum = 0.0;
                for (int y = kReach; y < out.h - kReach; ++y) for (int x = kReach + y % 2; x < out.w - kReach; x += 2) sum += std::fabs(at(x + dx, y + dy) - base[static_cast<std::size_t>(y) * w + static_cast<std::size_t>(x)]);
                sum *= 1.0 + 0.004 * (std::abs(dx) + std::abs(dy));  // when nothing tells them apart it stays where it is
                if (sum < least) least = sum, bx = dx, by = dy;
            }
        out.moved = std::max({out.moved, std::abs(bx), std::abs(by)});
        std::vector<float>& heap = n % 2 ? out.two : out.one;
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x)
                heap[static_cast<std::size_t>(y) * static_cast<std::size_t>(out.w) + static_cast<std::size_t>(x)] += share * at(std::clamp(x + bx, 0, out.w - 1), std::clamp(y + by, 0, out.h - 1));
        whites += white(p, kLower);
    }
    out.white = whites / out.pictures;
    const Rows r = rowsOf(kLower, out.w, out.h);
    double sum = 0.0, squares = 0.0, apart = 0.0;
    std::size_t many = 0;
    for (int y = r.y0; y < r.y1; ++y)
        for (int x = r.x0; x < r.x1; ++x, ++many) {
            const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(out.w) + static_cast<std::size_t>(x);
            const double v = out.at(i), d = out.one[i] - out.two[i];
            sum += v, squares += v * v, apart += d * d, lights.push_back(out.at(i));
        }
    const double mean = sum / static_cast<double>(many);
    out.flat = std::sqrt(std::max(0.0, squares / static_cast<double>(many) - mean * mean));
    out.noise = std::sqrt(apart / static_cast<double>(many) * out.pictures / 4.0);  // each heap has half of them: the variance of the difference is 4 / n of one picture's
    std::nth_element(lights.begin(), lights.begin() + static_cast<std::ptrdiff_t>(lights.size() / 2), lights.end());
    out.light = lights[lights.size() / 2];
    return out;
}
// Percent of the points in that part whose averaged brightness differs by more than ten levels, and by more than what is left of the noise
// makes likely. NAN: nothing to compare.
inline double changed(const Look& a, const Look& b, const Part& of) {
    if (!a.ok() || !b.ok() || a.w != b.w || a.h != b.h) return NAN;
    const float most = std::max(10.f, 3.f * static_cast<float>(std::sqrt(a.noise * a.noise / a.pictures + b.noise * b.noise / b.pictures)));
    const Rows r = rowsOf(of, a.w, a.h);
    std::size_t n = 0, all = 0;
    for (int y = r.y0; y < r.y1; ++y)
        for (int x = r.x0; x < r.x1; ++x, ++all) {
            const std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(a.w) + static_cast<std::size_t>(x);
            n += std::fabs(a.at(i) - b.at(i)) > most;
        }
    return all > 30 ? 100.0 * static_cast<double>(n) / static_cast<double>(all) : NAN;
}
inline std::array<double, 3> thirds(const Look& a, const Look& b) {  // left, middle, right
    std::array<double, 3> out{};
    for (int i = 0; i < 3; ++i) out[static_cast<std::size_t>(i)] = changed(a, b, {static_cast<float>(i) / 3.f, 0.f, 1.f / 3.f, 1.f});
    return out;
}
inline bool clearly(double change, double calm, double least) { return std::isfinite(change) && std::isfinite(calm) && change > std::max(least, calm * 3.0 + 0.3); }

// ---- sharp
constexpr int kBlock = 16;
struct Slopes { double fine = 0.0, coarse = 0.0, noise = 0.0, high = 0.0; };
inline Slopes slopes(const Look& l, int bx, int by) {  // of one block, BX and BY its corner; one point of the picture is left free round it
    Slopes s;
    const auto at = [&l](const std::vector<float>& v, int x, int y) { return static_cast<double>(v[static_cast<std::size_t>(y) * static_cast<std::size_t>(l.w) + static_cast<std::size_t>(x)]); };
    for (int y = by; y < by + kBlock; ++y)
        for (int x = bx; x < bx + kBlock; ++x) {
            const double a = at(l.one, x, y), b = at(l.two, x, y);
            s.fine += (at(l.one, x + 1, y) - a) * (at(l.two, x + 1, y) - b) + (at(l.one, x, y + 1) - a) * (at(l.two, x, y + 1) - b);
            s.noise += (a - b) * (a - b), s.high = std::max(s.high, 0.5 * (a + b));
        }
    double c[2][4][4] = {};
    for (int y = 0; y < kBlock; ++y) for (int x = 0; x < kBlock; ++x) c[0][y / 4][x / 4] += at(l.one, bx + x, by + y) / 16.0, c[1][y / 4][x / 4] += at(l.two, bx + x, by + y) / 16.0;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            if (x < 3) s.coarse += (c[0][y][x + 1] - c[0][y][x]) * (c[1][y][x + 1] - c[1][y][x]);
            if (y < 3) s.coarse += (c[0][y + 1][x] - c[0][y][x]) * (c[1][y + 1][x] - c[1][y][x]);
        }
    return s.fine /= kBlock * kBlock, s.coarse /= 24.0, s.noise /= kBlock * kBlock, s;
}
struct Sharp { double a = NAN, b = NAN, plain = 0.0; int places = 0; bool ok() const { return std::isfinite(a) && std::isfinite(b) && a > 0.0; } double gain() const { return ok() ? b / a : NAN; } };
// The sharpness of both, over the blocks in which both have something to be sharp about. PLACES: how many those are.
inline Sharp sharpness(const Look& a, const Look& b) {
    Sharp out;
    if (!a.ok() || !b.ok() || a.w != b.w || a.h != b.h || a.pictures < 4 || b.pictures < 4) return out;
    double fa = 0.0, fb = 0.0, ca = 0.0, cb = 0.0;
    for (int y = 1; y + kBlock + 1 < a.h; y += kBlock)
        for (int x = 1; x + kBlock + 1 < a.w; x += kBlock) {
            const Slopes p = slopes(a, x, y), q = slopes(b, x, y);
            const auto counts = [](const Slopes& s, const Look& l) { return s.coarse > 6.0 && s.high < 247.0 && s.noise < 30.0 + 8.0 * l.noise * l.noise / l.pictures; };
            if (!counts(p, a) || !counts(q, b)) continue;
            fa += p.fine, fb += q.fine, ca += p.coarse, cb += q.coarse, ++out.places;
        }
    if (out.places < 6) return out;
    out.a = std::sqrt(std::max(0.0, fa) / ca), out.b = std::sqrt(std::max(0.0, fb) / cb);
    return out;
}

// ---- how long a picture takes
struct Pace { double middle = NAN, worst = NAN; int pictures = 0; };
inline Pace paceOf(std::vector<float> ms) {  // the middle one, and the worst of a hundred
    Pace out;
    out.pictures = static_cast<int>(ms.size());
    if (ms.size() < 60) return out;
    std::sort(ms.begin(), ms.end());
    return out.middle = ms[ms.size() / 2], out.worst = ms[ms.size() - 1 - ms.size() / 100], out;
}

// ---- the ground
enum class Ground { unknown, there, washed, missing };
constexpr const char* kGround[] = {"cannot be told", "there", "there but washed out", "missing"};
struct GroundSeen {
    double white = NAN, whiteA = NAN, flat = NAN;  // of the lower two thirds
    double road = NAN;                             // brightness of the ground in the plain view beside the glass
    double car = NAN, calm = NAN;                  // percent changed where the car behind has to show, and without it
};
inline Ground groundOf(const GroundSeen& g) {
    if (!std::isfinite(g.white) || !std::isfinite(g.whiteA) || !std::isfinite(g.flat)) return Ground::unknown;
    const bool car = clearly(g.car, g.calm, 8.0), asked = std::isfinite(g.car) && std::isfinite(g.calm) && g.calm < 20.0;
    if (car) return g.white < 10.0 && g.white <= g.whiteA + 5.0 ? Ground::there : Ground::washed;
    // Nothing of the car. A blown out picture of a bright road looks like that as well, one of a road that is dark in the plain view does not.
    if (asked && (g.white > 50.0 || g.flat < 1.5) && std::isfinite(g.road) && g.road < 200.0) return Ground::missing;
    return Ground::unknown;
}

// ---- what follows
struct Measured {
    std::string refused;                 // why it went back to the reflection by itself; empty: it did not
    int refusals = 0, tries = 0;         // how often it was switched on, and how often it did not stay
    uint32_t faults = 0;
    double drawn = NAN;                  // percent of the pictures of the glass that the game drew
    std::array<std::array<double, 3>, 2> third{}, calm{};  // at noon and in the evening: B against A, and A against itself
    std::array<bool, 2> compared{};
    std::array<Ground, 2> ground{};
    std::array<double, 2> road = {NAN, NAN};
    double drivingWhite = NAN, drivingWhiteA = NAN;  // below the horizon while driving, the worse of the two steps
    std::array<Sharp, 2> sharp{};
    double sway = NAN;                   // the sharpness of A before and after, how much it differs by itself (0.05: 5 %)
    std::vector<double> paceA, paceB;    // ms a picture, one entry for each step in which both were measured
    Answer steady = Answer::open, back = Answer::open;  // it came back after the menu and a look back; the reflection is back at the end
};
struct Verdict { Said filled, ground, sharper, cost, steady; std::string word, why; };
inline std::string say(const char* f, double a = 0.0, double b = 0.0, double c = 0.0) {
    char t[240];
    std::snprintf(t, sizeof(t), f, a, b, c);
    return t;
}
constexpr double kSharper = 1.20, kDearer = 15.0;  // limits proposed in the report, not known from the game
inline Verdict judge(const Measured& m) {
    Verdict v;
    // filled: a third that never differs from the reflection while another one clearly does was never drawn
    std::array<double, 3> most = {NAN, NAN, NAN}, calm = {NAN, NAN, NAN};
    for (std::size_t s = 0; s < 2; ++s)
        for (std::size_t i = 0; i < 3 && m.compared[s]; ++i) {
            if (!std::isfinite(m.third[s][i]) || !std::isfinite(m.calm[s][i])) continue;
            if (!std::isfinite(most[i]) || m.third[s][i] - 3.0 * m.calm[s][i] > most[i] - 3.0 * calm[i]) most[i] = m.third[s][i], calm[i] = m.calm[s][i];
        }
    int clear = 0, same = 0;
    double high = 0.0;
    for (const double x : most) if (std::isfinite(x)) high = std::max(high, x);
    for (std::size_t i = 0; i < 3; ++i) clear += clearly(most[i], calm[i], 8.0), same += std::isfinite(most[i]) && !clearly(most[i], calm[i], 8.0) && most[i] * 4.0 < high;
    const std::string shares = say("changed against the reflection: left %.0f %%, middle %.0f %%, right %.0f %%", most[0], most[1], most[2]);
    if (!std::isfinite(most[0]) || !std::isfinite(most[1]) || !std::isfinite(most[2])) v.filled.why = "not measured";
    else if (clear == 3) v.filled = {Answer::yes, shares};
    else if (clear && same) v.filled = {Answer::no, "only a part of the glass has it; " + shares};
    else v.filled.why = "it cannot be told from the reflection everywhere; " + shares;
    // ground: the evening decides, there the ground cannot be blown out
    const Ground noon = m.ground[0], late = m.ground[1];
    const std::string both = std::string("at noon ") + kGround[static_cast<int>(noon)] + ", in the evening " + kGround[static_cast<int>(late)];
    if (late == Ground::missing || (late != Ground::there && noon == Ground::missing)) v.ground = {Answer::no, both};
    else if (late == Ground::there && noon == Ground::there) v.ground = {Answer::yes, both};
    else if (late == Ground::there && noon == Ground::washed && m.road[0] >= 235.0) v.ground = {Answer::yes, both + ", and there the plain view is that bright as well"};
    else v.ground.why = both;
    if (v.ground.is == Answer::yes && !(m.drivingWhite < 10.0 && m.drivingWhite <= m.drivingWhiteA + 5.0))
        v.ground = {Answer::open, both + (std::isfinite(m.drivingWhite) ? say("; but %.0f %% white below the horizon while driving, the reflection %.0f %%", m.drivingWhite, m.drivingWhiteA) : std::string("; while driving it was not measured"))};
    // sharper
    int up = 0, down = 0, seen = 0;
    double gain = 0.0;
    const double sway = std::isfinite(m.sway) ? m.sway : 0.10;
    for (const Sharp& s : m.sharp) {
        if (!s.ok()) continue;
        ++seen, gain += s.gain();
        up += s.gain() >= std::max(kSharper, 1.0 + 2.0 * sway), down += s.gain() < 1.0 + std::max(0.05, sway);
    }
    if (!seen) v.sharper.why = "not measured, look at the pictures";
    else {
        v.sharper.why = say("%.2f times the sharpness of the reflection, noise taken out; the reflection itself differs by %.0f %%; ", gain / seen, 100.0 * sway) + (seen == 2 ? "measured at noon and in the evening" : "measured once");
        v.sharper.is = up == seen ? Answer::yes : down == seen && seen == 2 ? Answer::no : Answer::open;
    }
    // A picture that the game hardly drew is the reflection still: nothing is known about B then, whatever the pictures say
    if (!(m.drawn >= 50.0)) v.filled = v.ground = v.sharper = {Answer::open, std::isfinite(m.drawn) ? say("not measured, the game drew it in %.0f %% of the pictures only", m.drawn) : std::string("not measured")};
    // what it costs
    if (m.paceA.empty() || m.paceA.size() != m.paceB.size()) v.cost.why = "not measured";
    else {
        double a = 0.0, b = 0.0, worst = -1e9;
        for (std::size_t i = 0; i < m.paceA.size(); ++i) a += m.paceA[i], b += m.paceB[i], worst = std::max(worst, 100.0 * (m.paceB[i] / m.paceA[i] - 1.0));
        const double more = 100.0 * (b / a - 1.0), n = static_cast<double>(m.paceA.size());
        v.cost.is = more <= kDearer ? Answer::yes : Answer::no;
        v.cost.why = say("a picture takes %.2f ms instead of %.2f ms", b / n, a / n) + say(" (%+.1f %%, in the worst step %+.1f %%)", more, worst);
        if (std::fabs(more) < 1.0) v.cost.why += "; a frame limit would hide a small cost";
    }
    if (m.steady == Answer::no || m.back == Answer::no) v.steady = {Answer::no, m.steady == Answer::no ? "it did not come back after the menu or a look back" : "the reflection did not come back"};
    else if (m.steady == Answer::yes && m.back == Answer::yes) v.steady = {Answer::yes, "it comes back after the menu and a look back, and so does the reflection at the end"};
    else v.steady.why = "not measured";
    // all of it
    const auto is = [&v](const char* word, const std::string& why) { v.word = word, v.why = why; return v; };
    if (m.tries && m.refusals >= 2) return is("REMOVE", "it went back to the reflection by itself " + std::to_string(m.refusals) + " times: " + m.refused);
    if (m.faults) return is("REMOVE", std::to_string(m.faults) + " faults");
    if (v.filled.is == Answer::no) return is("REMOVE", v.filled.why);
    if (v.ground.is == Answer::no) return is("REMOVE", "there is no ground in it: " + v.ground.why);
    if (v.sharper.is == Answer::no && v.filled.is == Answer::yes) return is("REMOVE", "nothing is gained: " + v.sharper.why);
    std::string open;
    const auto lacks = [&open](const Said& s, const char* what) { if (s.is != Answer::yes) open += (open.empty() ? "" : "; ") + std::string(what) + ": " + s.why; };
    if (m.refusals) open = "it went back to the reflection by itself once: " + m.refused;
    if (m.drawn >= 50.0 && m.drawn < 90.0) open += (open.empty() ? "" : "; ") + say("drawn in %.0f %% of the pictures only", m.drawn);
    lacks(v.filled, "whole glass"), lacks(v.ground, "ground"), lacks(v.sharper, "sharper"), lacks(v.cost, "cost"), lacks(v.steady, "steady");
    if (!open.empty()) return is("LOOK", open);
    return is("KEEP", "the whole glass is filled, the ground is there; " + v.sharper.why + "; " + v.cost.why);
}
inline const char* wordOf(Answer a) { return a == Answer::yes ? "yes" : a == Answer::no ? "no" : "open"; }

// ---- made-up pictures, for the test and for the rehearsal without the game
namespace made {
enum Kind { reflection, sharp, noisy, whiteGround, strip, washedOut };
struct Scene {
    Kind kind = reflection;
    bool car = false, evening = false;
    unsigned seed = 1;
    int w = 480, h = 168;
};
constexpr Part kCar = {0.42f, 0.45f, 0.18f, 0.35f};  // where the car behind shows
inline Image picture(const Scene& s) {
    unsigned state = s.seed * 2654435761u + 12345u;
    const auto next = [&state] { return state = state * 1103515245u + 12345u, static_cast<int>(state >> 16 & 0x7FFF); };
    const int horizon = s.h / 3;
    const float dim = s.evening ? 0.45f : 0.85f;
    const auto scene = [&](int x, int y) {  // what is really behind you
        const bool sky = y < horizon;
        float v = sky ? 200.f - 0.2f * static_cast<float>(y) : 130.f + 0.15f * static_cast<float>(y);
        if (x % 60 > 52 && y > s.h / 8 && y < s.h * 2 / 3) v = 70.f;                          // posts
        if (!sky && ((x + y) / 13) % 2) v -= 35.f;                                             // the road's pattern
        const float cx = static_cast<float>(x) / static_cast<float>(s.w), cy = static_cast<float>(y) / static_cast<float>(s.h);
        if (s.car && cx > kCar.x && cx < kCar.x + kCar.w && cy > kCar.y && cy < kCar.y + kCar.h) v = (y / 7) % 2 ? 25.f : 60.f;
        return v * dim;
    };
    const auto soft = [&](int x, int y) {
        float sum = 0.f;
        for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) sum += scene(std::clamp(x + i, 0, s.w - 1), std::clamp(y + j, 0, s.h - 1));
        return sum / 25.f;
    };
    Image p;
    p.w = s.w, p.h = s.h, p.px.resize(static_cast<std::size_t>(s.w) * static_cast<std::size_t>(s.h) * 3);
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x) {
            Kind k = s.kind;
            if (k == strip) k = x > s.w * 3 / 4 ? sharp : reflection;
            float v = k == reflection || k == noisy ? soft(x, y) : scene(x, y);
            if (k != reflection && k != noisy) v += 14.f;  // another picture, a little brighter
            if (k == whiteGround && y >= horizon) v = 255.f;
            else if (k == washedOut && y >= horizon) v = std::min(255.f, 215.f + 0.45f * v);
            else v += static_cast<float>(next() % 61 - 30) * (k == noisy ? 1.6f : k == reflection ? 0.7f : 0.08f);
            const uint8_t b = static_cast<uint8_t>(std::clamp(v, 0.f, 255.f));
            std::fill_n(p.px.begin() + (static_cast<std::ptrdiff_t>(y) * s.w + x) * 3, 3, b);
        }
    return p;
}
inline std::vector<Image> series(Scene s, int many) {
    std::vector<Image> out;
    for (int i = 0; i < many; ++i) out.push_back(picture(s)), s.seed = s.seed * 31u + 7u;
    return out;
}
}  // namespace made
}  // namespace vhcompare
