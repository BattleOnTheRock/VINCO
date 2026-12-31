// The rim of the real mirror in pictures of the screen (release_mirror_hold.inc, the word "mirrorhold"), as far as it needs no game.
// The owner's three complaints are measured from what the screen shows, not from what the menu believes (2026-12-31):
//   it shakes        find(): the rim is a band that is lighter or darker than what lies on both sides of it, on all four sides of a box
//                    of known shape. The box is sought near the widget's place, in whole points first and then to parts of a point.
//                    movesOf(): a series of such boxes against the widget's place and against their own middle value. The second is the
//                    shaking: a rim that sits two points beside the widget in every picture does not shake.
//   a poor picture   detail(): how much of what changes over four points already changes from one point to the next. A picture that was
//                    made small and stretched has slopes but no fine ones; the same number of the plain view beside it is the yardstick.
//   not flush        the four edges one by one in movesOf(), and seam(): the cut down the middle of the wide glass, as the jump across
//                    its middle column against what the columns around it do.
// tint(): the colours of the glass against those of the plain view, for noon, evening and night.
// It was first written to measure a film of 2026-12-29 (4K, 100 mph): there the rim was found in a third of the pictures, and in those the
// box moved 2.7 points from picture to picture on average and 34 at most, and its width changed by up to 5 %.
// Tested by tests/mirrorrimtest.cpp on made-up pictures.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vhrim {
struct Picture { int w = 0, h = 0; const uint8_t* px = nullptr; };  // blue, green, red; no gap between the rows
struct Box { double left = 0, top = 0, right = 0, bottom = 0; };     // in points of the picture
struct Rim {
    bool ok = false;
    Box at;                // the middle of the band on each side
    double strength = 0;   // the weakest of left, right and top: how far the band stands out, in steps of brightness
    double tilt = 0;       // degrees: the top edge at its right end against its left end, down counted positive
    double cx() const { return (at.left + at.right) / 2; }
    double cy() const { return (at.top + at.bottom) / 2; }
    double wide() const { return at.right - at.left; }
};
inline bool good(const Picture& p) { return p.px && p.w >= 64 && p.h >= 32; }
inline double light(const Picture& p, int x, int y) {
    const uint8_t* c = p.px + (static_cast<std::size_t>(y) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(x)) * 3;
    return 0.0722 * c[0] + 0.7152 * c[1] + 0.2126 * c[2];
}
// The brightness of each column over the rows Y0 to Y1, or of each row over the columns X0 to X1.
inline std::vector<double> columns(const Picture& p, int y0, int y1) {
    std::vector<double> out(static_cast<std::size_t>(p.w), 0.0);
    y0 = std::clamp(y0, 0, p.h - 1), y1 = std::clamp(y1, y0, p.h - 1);
    for (int y = y0; y <= y1; ++y)
        for (int x = 0; x < p.w; ++x) out[static_cast<std::size_t>(x)] += light(p, x, y);
    for (double& v : out) v /= y1 - y0 + 1;
    return out;
}
inline std::vector<double> rows(const Picture& p, int x0, int x1) {
    std::vector<double> out(static_cast<std::size_t>(p.h), 0.0);
    x0 = std::clamp(x0, 0, p.w - 1), x1 = std::clamp(x1, x0, p.w - 1);
    for (int y = 0; y < p.h; ++y) {
        double s = 0;
        for (int x = x0; x <= x1; ++x) s += light(p, x, y);
        out[static_cast<std::size_t>(y)] = s / (x1 - x0 + 1);
    }
    return out;
}
struct Band { int half = 3, from = 8, to = 12; };  // the band's middle is 2*half+1 wide; its sides are looked at FROM to TO points away
// For a rim that is BAND points wide. In the film it was 9 of a box of 705.
inline Band bandOf(double band) {
    Band b;
    b.half = std::max(1, static_cast<int>(std::lround(band / 3.0)));
    b.from = std::max(b.half + 2, static_cast<int>(std::lround(band * 0.9)));
    b.to = std::max(b.from + 1, static_cast<int>(std::lround(band * 1.35)));
    return b;
}
// How far a band at I stands out from BOTH its sides, lighter or darker: the rim is cream in the sun and dark grey in the shade.
inline double ridge(const std::vector<double>& p, int i, const Band& b) {
    if (i < b.to + 1 || i + b.to + 1 >= static_cast<int>(p.size())) return 0.0;
    double c = 0, l = 0, r = 0;
    for (int k = -b.half; k <= b.half; ++k) c += p[static_cast<std::size_t>(i + k)];
    for (int k = b.from; k <= b.to; ++k) l += p[static_cast<std::size_t>(i - k)], r += p[static_cast<std::size_t>(i + k)];
    c /= 2 * b.half + 1, l /= b.to - b.from + 1, r /= b.to - b.from + 1;
    const double dl = c - l, dr = c - r;
    return dl * dr <= 0 ? 0.0 : std::min(std::fabs(dl), std::fabs(dr));
}
// The strongest band between LO and HI, to parts of a point: the middle of what stands out from its sides.
inline double peak(const std::vector<double>& p, int lo, int hi, const Band& b, double& strength) {
    int best = -1;
    double most = -1.0;
    lo = std::max(lo, b.to + 1), hi = std::min(hi, static_cast<int>(p.size()) - b.to - 2);
    for (int i = lo; i <= hi; ++i)
        if (const double v = ridge(p, i, b); v > most) most = v, best = i;
    strength = std::max(0.0, most);
    if (best < 0) return -1.0;
    double l = 0, r = 0, c = 0;
    for (int k = b.from; k <= b.to; ++k) l += p[static_cast<std::size_t>(best - k)], r += p[static_cast<std::size_t>(best + k)];
    for (int k = -b.half; k <= b.half; ++k) c += p[static_cast<std::size_t>(best + k)];
    l /= b.to - b.from + 1, r /= b.to - b.from + 1, c /= 2 * b.half + 1;
    const bool lighter = c > l;
    const double base = lighter ? std::max(l, r) : std::min(l, r);
    double sum = 0, weight = 0;
    for (int k = -(b.from - 1); k <= b.from - 1; ++k) {
        const double w = std::max(0.0, lighter ? p[static_cast<std::size_t>(best + k)] - base : base - p[static_cast<std::size_t>(best + k)]);
        sum += w * (best + k), weight += w;
    }
    return weight > 0 ? sum / weight : best;
}
constexpr double kLeast = 6.0;  // steps of brightness: a band that stands out less is none (noise of a grabbed picture is 2 to 3)
// The rim near WHERE, which is where the widget is: at most SEARCH points beside it and up to 6 % larger or smaller, the shape kept.
// A sign or a lamp that crosses the place has one bright edge, not four that fit: three sides have to stand out together.
inline Rim find(const Picture& p, const Box& where, int search, double least = kLeast) {
    Rim out;
    const double w = where.right - where.left, h = where.bottom - where.top;
    if (!good(p) || !(w >= 40) || !(h >= 16)) return out;
    const Band band = bandOf(w * 9.0 / 705.0);
    const std::vector<double> mid = columns(p, static_cast<int>(where.top + 0.25 * h), static_cast<int>(where.bottom - 0.25 * h));
    const std::vector<double> across = rows(p, static_cast<int>(where.left + 0.15 * w), static_cast<int>(where.right - 0.15 * w));
    std::vector<double> rc(mid.size()), rr(across.size());
    for (int x = 0; x < p.w; ++x) rc[static_cast<std::size_t>(x)] = std::min(40.0, ridge(mid, x, band));
    for (int y = 0; y < p.h; ++y) rr[static_cast<std::size_t>(y)] = std::min(40.0, ridge(across, y, band));
    const int edge = band.to + 1, x0 = static_cast<int>(std::lround(where.left)), y0 = static_cast<int>(std::lround(where.top));
    double best = -1, scale = 1;
    int bx = x0, by = y0;
    for (int s = -15; s <= 15; ++s) {
        const double sc = 1.0 + 0.004 * s;
        const int ww = static_cast<int>(std::lround(w * sc)), hh = static_cast<int>(std::lround(h * sc));
        for (int x = x0 - search; x <= x0 + search; ++x) {
            if (x < edge || x + ww >= p.w - edge) continue;
            const double a = rc[static_cast<std::size_t>(x)], b = rc[static_cast<std::size_t>(x + ww)];
            for (int y = y0 - search; y <= y0 + search; ++y) {
                if (y < edge || y + hh >= p.h - edge) continue;
                const double t = rr[static_cast<std::size_t>(y)];
                const double v = a + b + t + rr[static_cast<std::size_t>(y + hh)] + 3.0 * std::min(std::min(a, b), t);
                if (v > best) best = v, bx = x, by = y, scale = sc;
            }
        }
    }
    if (best < 0) return out;
    const int ww = static_cast<int>(std::lround(w * scale)), hh = static_cast<int>(std::lround(h * scale)), near_ = std::max(2, band.half + 1);
    double sl = 0, sr = 0, st = 0, sb = 0, any = 0;
    out.at.left = peak(mid, bx - near_, bx + near_, band, sl), out.at.right = peak(mid, bx + ww - near_, bx + ww + near_, band, sr);
    out.at.top = peak(across, by - near_, by + near_, band, st), out.at.bottom = peak(across, by + hh - near_, by + hh + near_, band, sb);
    if (out.at.left < 0 || out.at.right < 0 || out.at.top < 0) return out;
    if (out.at.bottom < 0 || sb < least * 0.5) out.at.bottom = out.at.top + h * scale;  // what hangs under the glass may hide the lower edge
    out.strength = std::min(std::min(sl, sr), st);
    out.ok = out.strength >= least;
    // askew: the top edge over the left and over the right third
    const double gw = out.at.right - out.at.left;
    const std::vector<double> left = rows(p, static_cast<int>(out.at.left + 0.10 * gw), static_cast<int>(out.at.left + 0.35 * gw));
    const std::vector<double> right = rows(p, static_cast<int>(out.at.right - 0.35 * gw), static_cast<int>(out.at.right - 0.10 * gw));
    const int top = static_cast<int>(std::lround(out.at.top)), reach = std::max(3, band.from);
    const double tl = peak(left, top - reach, top + reach, band, any), tr = peak(right, top - reach, top + reach, band, any);
    if (tl >= 0 && tr >= 0) out.tilt = std::atan2(tr - tl, 0.55 * gw) * 57.29577951;
    return out;
}

// ---- a series of them
struct Moves {
    int grabs = 0, found = 0;
    double offX = 0, offY = 0;       // the middle value of the box's middle against the widget's: where it sits, in points
    double shake = 0, shake90 = 0, shakeMost = 0;  // how far its middle is from its own middle value: on average, in nine of ten, at most
    double step = 0, stepMost = 0;   // from one picture of the series to the next
    double edge[4] = {};             // the same average for left, top, right and bottom alone
    double width = 0, widthChange = 0, widthMost = 0;  // its middle width in points; how far the width is from it, in percent
    double tilt = 0, tiltMost = 0;   // degrees, without a sign
    bool ok() const { return found >= 5; }
};
inline double middleOf(std::vector<double> v) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    return v.size() % 2 ? v[v.size() / 2] : 0.5 * (v[v.size() / 2 - 1] + v[v.size() / 2]);
}
inline Moves movesOf(const std::vector<Rim>& all, const Box& where) {
    Moves m;
    m.grabs = static_cast<int>(all.size());
    std::vector<double> x, y, w, e[4];
    for (const Rim& r : all) {
        if (!r.ok) continue;
        x.push_back(r.cx()), y.push_back(r.cy()), w.push_back(r.wide());
        e[0].push_back(r.at.left), e[1].push_back(r.at.top), e[2].push_back(r.at.right), e[3].push_back(r.at.bottom);
        m.tilt += std::fabs(r.tilt), m.tiltMost = std::max(m.tiltMost, std::fabs(r.tilt));
    }
    m.found = static_cast<int>(x.size());
    if (!m.found) return m;
    const double mx = middleOf(x), my = middleOf(y), mw = middleOf(w), n = static_cast<double>(m.found);
    m.offX = mx - (where.left + where.right) / 2, m.offY = my - (where.top + where.bottom) / 2, m.width = mw, m.tilt /= n;
    std::vector<double> far_;
    for (std::size_t i = 0; i < x.size(); ++i) {
        far_.push_back(std::hypot(x[i] - mx, y[i] - my));
        m.shake += far_.back() / n, m.shakeMost = std::max(m.shakeMost, far_.back());
        const double change = mw > 0 ? 100.0 * std::fabs(w[i] - mw) / mw : 0.0;
        m.widthChange += change / n, m.widthMost = std::max(m.widthMost, change);
        if (i) {
            const double d = std::hypot(x[i] - x[i - 1], y[i] - y[i - 1]);
            m.step += d / (n - 1), m.stepMost = std::max(m.stepMost, d);
        }
    }
    std::sort(far_.begin(), far_.end());
    m.shake90 = far_[std::min(far_.size() - 1, static_cast<std::size_t>(0.9 * static_cast<double>(far_.size())))];
    for (int k = 0; k < 4; ++k) {
        const double mid = middleOf(e[k]);
        for (const double v : e[k]) m.edge[k] += std::fabs(v - mid) / n;
    }
    return m;
}

// ---- the picture in the glass
// How much of what changes over four points changes from one point to the next already, in the part IN of the picture: about 0.25 for a
// picture that was stretched from a quarter of its size, towards 1 for one with a detail at every point. NAN: nothing to see there.
inline double detail(const Picture& p, const Box& in) {
    if (!good(p)) return NAN;
    const int x0 = std::clamp(static_cast<int>(in.left), 0, p.w - 1), x1 = std::clamp(static_cast<int>(in.right), 0, p.w - 1);
    const int y0 = std::clamp(static_cast<int>(in.top), 0, p.h - 1), y1 = std::clamp(static_cast<int>(in.bottom), 0, p.h - 1);
    double fine = 0, coarse = 0;
    for (int y = y0; y + 4 <= y1; y += 2)
        for (int x = x0; x + 4 <= x1; x += 2) {
            const double a = light(p, x, y);
            fine += std::fabs(light(p, x + 1, y) - a) + std::fabs(light(p, x, y + 1) - a);
            coarse += std::fabs(light(p, x + 4, y) - a) + std::fabs(light(p, x, y + 4) - a);
        }
    return coarse > 1e-6 ? fine / coarse : NAN;
}
// The cut down the middle: the jump from column to column, the largest within 3 % of the box's width around its middle, against the
// middle value of the jumps between 25 % and 75 %. About 1: no cut. NAN: nothing to see there.
inline double seam(const Picture& p, const Box& glass) {
    if (!good(p)) return NAN;
    const int x0 = std::clamp(static_cast<int>(glass.left), 1, p.w - 2), x1 = std::clamp(static_cast<int>(glass.right), 1, p.w - 2);
    const int y0 = std::clamp(static_cast<int>(glass.top + 0.15 * (glass.bottom - glass.top)), 0, p.h - 1), y1 = std::clamp(static_cast<int>(glass.bottom - 0.15 * (glass.bottom - glass.top)), 0, p.h - 1);
    if (x1 - x0 < 40 || y1 - y0 < 8) return NAN;
    const auto jump = [&](int x) {
        double s = 0;
        for (int y = y0; y <= y1; ++y) s += std::fabs(light(p, x + 1, y) - light(p, x - 1, y));
        return s / (y1 - y0 + 1);
    };
    const int w = x1 - x0, mid = (x0 + x1) / 2, near_ = std::max(2, static_cast<int>(0.03 * w));
    std::vector<double> usual;
    double most = 0;
    for (int x = x0 + w / 4; x <= x1 - w / 4; ++x) {
        const double j = jump(x);
        if (std::abs(x - mid) <= near_) most = std::max(most, j);
        else usual.push_back(j);
    }
    const double m = middleOf(usual);
    return m > 0.05 ? most / m : NAN;
}
struct Tint { double light = NAN, red = NAN, blue = NAN, white = NAN; };  // brightness 0 to 255; red and blue against green; percent of white points
inline Tint tint(const Picture& p, const Box& in) {
    Tint t;
    if (!good(p)) return t;
    const int x0 = std::clamp(static_cast<int>(in.left), 0, p.w - 1), x1 = std::clamp(static_cast<int>(in.right), 0, p.w - 1);
    const int y0 = std::clamp(static_cast<int>(in.top), 0, p.h - 1), y1 = std::clamp(static_cast<int>(in.bottom), 0, p.h - 1);
    double b = 0, g = 0, r = 0, white = 0, n = 0;
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            const uint8_t* c = p.px + (static_cast<std::size_t>(y) * static_cast<std::size_t>(p.w) + static_cast<std::size_t>(x)) * 3;
            b += c[0], g += c[1], r += c[2], white += c[0] >= 250 && c[1] >= 250 && c[2] >= 250, ++n;
        }
    if (n < 16) return t;
    t.light = (0.0722 * b + 0.7152 * g + 0.2126 * r) / n, t.white = 100.0 * white / n;
    if (g > n) t.red = r / g, t.blue = b / g;
    return t;
}

// ---- what follows from it: the old way A against the new way B, on the same road
enum class Answer { open, yes, no };
struct Said { Answer is = Answer::open; double a = NAN, b = NAN; };
// Steadier: B shakes less than half as much as A, or under a point where A shook more than that. No: B shakes as much as A or more.
// Open: the rim was not found often enough in one of them, or A hung still already.
inline Said steadier(const Moves& a, const Moves& b) {
    Said s;
    if (!a.ok() || !b.ok()) return s;
    s.a = a.shake, s.b = b.shake;
    if (a.shake < 0.5 && b.shake < 0.5) return s;  // nothing to cure at this speed
    s.is = b.shake <= 0.5 * a.shake || (b.shake < 1.0 && a.shake >= 1.5) ? Answer::yes : b.shake >= 0.9 * a.shake ? Answer::no : Answer::open;
    return s;
}
}  // namespace vhrim
