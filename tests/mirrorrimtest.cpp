// The rim of the real mirror in pictures of the screen (menu/release_mirror_rim.h), on made-up pictures: a road scene with noise, on it a
// rim of known place, to parts of a point; a light one and a dark one, one that is larger, one that is askew, none, and a lamp post that
// crosses the place. Then what a series says, the cut down the middle, how fine a picture is, and its colours.
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "../menu/release_mirror_rim.h"
#include "support/check.h"

using namespace vhrim;
using vtest::check;

namespace {
struct Made {
    int w = 900, h = 420;
    std::vector<uint8_t> px;
    Picture picture() const { return {w, h, px.data()}; }
};
uint32_t g_seed = 5;
double noise() {  // -1 to 1
    g_seed = g_seed * 1664525u + 1013904223u;
    return static_cast<double>(g_seed >> 8) / 8388607.5 - 1.0;
}
void put(Made& m, int x, int y, double v) {
    if (x < 0 || y < 0 || x >= m.w || y >= m.h) return;
    const uint8_t c = static_cast<uint8_t>(std::clamp(v, 0.0, 255.0));
    uint8_t* p = &m.px[(static_cast<std::size_t>(y) * static_cast<std::size_t>(m.w) + static_cast<std::size_t>(x)) * 3];
    p[0] = p[1] = p[2] = c;
}
double get(const Made& m, int x, int y) { return m.px[(static_cast<std::size_t>(y) * static_cast<std::size_t>(m.w) + static_cast<std::size_t>(x)) * 3]; }
// Sky above, road below, a few houses, and noise at every point.
Made scene(double sky = 150, double grain = 2.5) {
    Made m;
    m.px.assign(static_cast<std::size_t>(m.w) * static_cast<std::size_t>(m.h) * 3, 0);
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            double v = y < 300 ? sky - 0.08 * y : 70 + 0.05 * x;
            if (y > 220 && y < 300 && (x / 60) % 3 == 0) v = 95 + 10.0 * ((x / 60) % 5);
            put(m, x, y, v + grain * noise());
        }
    return m;
}
// How much of the point X lies within A to B.
double share(double x, double a, double b) { return std::clamp(std::min(x + 0.5, b) - std::max(x - 0.5, a), 0.0, 1.0); }
// A rim whose band has its middle on BOX, BAND points wide, of brightness V; inside it the glass with a picture of its own. SLOPE: its
// right end hangs so many points lower than its left one.
void rim(Made& m, const Box& box, double band, double v, double slope = 0.0, double glass = 110.0, double lively = 1.0) {
    const double half = band / 2;
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            const double shift = slope * (x - box.left) / (box.right - box.left), top = box.top + shift, bottom = box.bottom + shift;
            const double inX = share(x, box.left - half, box.right + half), inY = share(y, top - half, bottom + half), outer = inX * inY;
            const double holeX = share(x, box.left + half, box.right - half), holeY = share(y, top + half, bottom - half), hole = holeX * holeY;
            if (outer <= 0) continue;
            const double inside = glass + lively * (12.0 * std::sin(x * 0.11) + 8.0 * std::sin(y * 0.23)) + 2.0 * noise();
            const double was = get(m, x, y);
            put(m, x, y, was * (1 - outer) + (v * (outer - hole) + inside * hole));
        }
}
std::string say(const Rim& r) {
    char b[160];
    std::snprintf(b, sizeof b, "ok %d, left %.2f top %.2f right %.2f bottom %.2f, strength %.1f, tilt %.2f", r.ok, r.at.left, r.at.top, r.at.right, r.at.bottom, r.strength, r.tilt);
    return b;
}
bool at(const Rim& r, const Box& b, double within) {
    return r.ok && std::fabs(r.at.left - b.left) < within && std::fabs(r.at.right - b.right) < within && std::fabs(r.at.top - b.top) < within && std::fabs(r.at.bottom - b.bottom) < within;
}
}  // namespace

int main() {
    const Box widget = {100, 80, 805, 346.6};  // where the menu says the mirror is: 705 by 266.6, as in the film
    // 1. Found to parts of a point, wherever it is within the search
    double worst = 0;
    int found = 0;
    for (int i = 0; i < 40; ++i) {
        const double dx = 30.0 * noise(), dy = 25.0 * noise(), grow = 1.0 + 0.04 * noise();
        const double w = 705.0 * grow, h = 266.6 * grow;
        const Box is = {widget.left + dx, widget.top + dy, widget.left + dx + w, widget.top + dy + h};
        Made m = scene();
        rim(m, is, 9.0 * grow, i % 2 ? 215.0 : 40.0);
        const Rim r = find(m.picture(), widget, 40);
        if (!r.ok) continue;
        ++found;
        worst = std::max({worst, std::fabs(r.at.left - is.left), std::fabs(r.at.right - is.right), std::fabs(r.at.top - is.top), std::fabs(r.at.bottom - is.bottom)});
    }
    check("a light rim and a dark one, moved by up to 30 points and 4 % larger or smaller: found every time", found == 40, std::to_string(found));
    check("and to less than half a point on every side", worst < 0.5, std::to_string(worst));
    {
        Made m = scene();
        const Box is = {widget.left + 12.3, widget.top - 7.6, widget.right + 12.3, widget.bottom - 7.6};
        rim(m, is, 9.0, 215.0);
        const Rim r = find(m.picture(), widget, 40);
        check("parts of a point", at(r, is, 0.3) && std::fabs(r.cx() - (is.left + is.right) / 2) < 0.2 && std::fabs(r.tilt) < 0.15, say(r));
        Made askew = scene();
        rim(askew, is, 9.0, 215.0, 12.0);
        const Rim t = find(askew.picture(), widget, 40);
        check("askew: its right end 12 points lower is one degree", t.ok && t.tilt > 0.6 && t.tilt < 1.4, say(t));
    }
    {
        const Made empty = scene();
        const Rim r = find(empty.picture(), widget, 40);
        check("no rim: none is found", !r.ok, say(r));
        Made post = scene();
        for (int y = 0; y < post.h; ++y)
            for (int x = 108; x < 117; ++x) put(post, x, y, 230);  // a lamp post right where the left side would be
        const Rim p = find(post.picture(), widget, 40);
        check("a lamp post across the place is no rim", !p.ok, say(p));
        Made night = scene();
        for (int y = 0; y < night.h; ++y)
            for (int x = 0; x < night.w; ++x) put(night, x, y, 20 + 1.5 * noise());
        rim(night, widget, 9.0, 24.0, 0.0, 20.0, 0.0);
        const Rim n = find(night.picture(), widget, 40);
        check("at night a rim that stands out by four steps is not claimed", !n.ok, say(n));
        Made far_ = scene();
        rim(far_, {widget.left + 70, widget.top, widget.right + 70, widget.bottom}, 9.0, 215.0);
        const Rim f = find(far_.picture(), widget, 40);
        check("further away than the search reaches: not found, and no other box is made up", !f.ok, say(f));
        check("a picture that is none", !find({}, widget, 40).ok && !find(empty.picture(), {0, 0, 10, 5}, 40).ok);
    }
    {  // under the glass hang the distance and the siren light: the lower edge may be hidden, the other three decide
        Made m = scene();
        rim(m, widget, 9.0, 215.0);
        for (int y = 340; y < 356; ++y)
            for (int x = 90; x < 820; ++x) put(m, x, y, get(m, x, 360 + (y - 340)));
        const Rim r = find(m.picture(), widget, 40);
        check("the lower edge hidden: found by the other three", r.ok && std::fabs(r.at.left - widget.left) < 0.5 && std::fabs(r.at.top - widget.top) < 0.5 && std::fabs(r.at.bottom - widget.bottom) < 3.0, say(r));
    }

    // 2. A series: one that shakes and one that hangs still two points beside the widget
    std::vector<Rim> shaking, still;
    double meant = 0;
    for (int i = 0; i < 30; ++i) {
        const double dx = i % 10 == 9 ? 24.0 : 6.0 * noise(), dy = 3.0 * noise(), grow = 1.0 + 0.02 * noise();
        const Box is = {widget.left + dx, widget.top + dy, widget.left + dx + 705.0 * grow, widget.top + dy + 266.6 * grow};
        Made m = scene();
        rim(m, is, 9.0, 215.0);
        shaking.push_back(find(m.picture(), widget, 40));
        meant += std::hypot(dx, dy) / 30;
        Made calm = scene();
        rim(calm, {widget.left + 2.0, widget.top + 1.0, widget.right + 2.0, widget.bottom + 1.0}, 9.0, 215.0);
        still.push_back(find(calm.picture(), widget, 40));
    }
    still.push_back({});  // one picture without a rim: a sign in front of it
    const Moves a = movesOf(shaking, widget), b = movesOf(still, widget);
    const auto told = [](const Moves& m) {
        char t[260];
        std::snprintf(t, sizeof t, "found %d of %d, off %.2f %.2f, shake %.2f / %.2f / %.2f, step %.2f / %.2f, edges %.2f %.2f %.2f %.2f, width %.1f +- %.2f %% (%.2f), tilt %.2f", m.found, m.grabs, m.offX, m.offY, m.shake, m.shake90,
                      m.shakeMost, m.step, m.stepMost, m.edge[0], m.edge[1], m.edge[2], m.edge[3], m.width, m.widthChange, m.widthMost, m.tilt);
        return std::string(t);
    };
    check("a glass that shakes: the numbers say by how much", a.ok() && a.found == 30 && a.shake > 0.5 * meant && a.shake < 1.6 * meant && a.shakeMost > 15 && a.shake90 > a.shake && a.step > 2 && a.widthChange > 0.3 && a.widthMost < 3.5 && a.edge[0] > 1, told(a));
    check("one that hangs still beside the widget: where it sits, and that it does not shake", b.ok() && b.found == 30 && b.grabs == 31 && std::fabs(b.offX - 2.0) < 0.3 && std::fabs(b.offY - 1.0) < 0.3 && b.shake < 0.25 && b.shakeMost < 0.6 && b.step < 0.3 && b.widthChange < 0.06 && b.edge[1] < 0.2 && std::fabs(b.width - 705.0) < 0.5, told(b));
    const Said s = steadier(a, b), same = steadier(a, a), other = steadier(b, a), calm = steadier(b, b), none = steadier(a, Moves{});
    check("the still one is steadier, the same is not, the other way round is not", s.is == Answer::yes && same.is == Answer::no && other.is == Answer::no);
    check("two that hang still, or one that was not found: open", calm.is == Answer::open && none.is == Answer::open);

    // 3. The picture in the glass
    {
        Made fine = scene(150, 0.0), coarse = fine;
        const Box part = {200, 120, 700, 300};
        for (int y = 0; y < fine.h; ++y)
            for (int x = 0; x < fine.w; ++x) put(fine, x, y, 120 + 60.0 * noise());
        for (int y = 0; y < coarse.h; ++y)  // the same kind of picture, made at a quarter of the size and stretched
            for (int x = 0; x < coarse.w; ++x) {
                const double fx = x / 4.0, fy = y / 4.0;
                const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
                const auto v = [&](int cx, int cy) { return get(fine, std::min(cx * 4, fine.w - 1), std::min(cy * 4, fine.h - 1)); };
                const double tx = fx - x0, ty = fy - y0;
                put(coarse, x, y, (v(x0, y0) * (1 - tx) + v(x0 + 1, y0) * tx) * (1 - ty) + (v(x0, y0 + 1) * (1 - tx) + v(x0 + 1, y0 + 1) * tx) * ty);
            }
        const double f = detail(fine.picture(), part), c = detail(coarse.picture(), part);
        check("a picture with a detail at every point against one stretched from a quarter", f > 0.8 && c > 0.15 && c < 0.45 && f > 2.0 * c, std::to_string(f) + " and " + std::to_string(c));
        Made flat = scene(150, 0.0);
        for (int y = 0; y < flat.h; ++y)
            for (int x = 0; x < flat.w; ++x) put(flat, x, y, 128);
        check("nothing to see: no number", std::isnan(detail(flat.picture(), part)) && std::isnan(detail({}, part)) && std::isnan(seam(flat.picture(), part)));
    }
    {
        Made whole = scene(), cut = scene();
        const Box glass = {150, 100, 750, 320};
        for (Made* m : {&whole, &cut})
            for (int y = 100; y <= 320; ++y)
                for (int x = 150; x <= 750; ++x) {
                    const int shift = m == &cut && x >= 450 ? 12 : 0;  // the right half shows its picture 12 points lower
                    put(*m, x, y, 120 + 50.0 * std::sin((y + shift) * 0.13) + 20.0 * std::sin(x * 0.05) + 2.0 * noise());
                }
        const double w = seam(whole.picture(), glass), c = seam(cut.picture(), glass);
        check("no cut down the middle: about 1; a picture that jumps there: several times that", w > 0.5 && w < 1.6 && c > 3.0, std::to_string(w) + " and " + std::to_string(c));
    }
    {
        Made m = scene();
        const Box part = {100, 100, 200, 200};
        for (int y = 100; y <= 200; ++y)
            for (int x = 100; x <= 200; ++x) {
                uint8_t* p = &m.px[(static_cast<std::size_t>(y) * static_cast<std::size_t>(m.w) + static_cast<std::size_t>(x)) * 3];
                const bool white = x < 120;
                p[0] = white ? 255 : 160, p[1] = white ? 255 : 100, p[2] = white ? 255 : 130;  // blue, green, red: bluish pink
            }
        const Tint t = tint(m.picture(), part);
        check("colours: more blue and red than green, and a fifth of it white", t.blue > 1.25 && t.red > 1.1 && std::fabs(t.white - 19.8) < 1.5 && t.light > 110 && t.light < 160, std::to_string(t.blue) + " " + std::to_string(t.red) + " " + std::to_string(t.white));
        check("no picture: no colours", std::isnan(tint({}, part).light));
    }
    return vtest::finish("mirrorrimtest");
}
