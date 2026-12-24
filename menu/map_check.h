// Release test: do the names of the world map sit where the game puts its own markers? The test puts the same marker at places
// whose position is known, takes the picture of the open map and looks for each marker in it; this file finds them and says how far
// they are from where menu/map_camera.h expected them. No Windows, no game in here. Tested by tests/cityprobetest.cpp.
//
// Two ways to find a marker: the difference of two pictures, with and without the markers (when scripts run under the open map),
// or, from one picture, what all the places have in common.
// A marker's picture need not have its middle on its place (a pin stands on its tip). That is told apart from names that are really
// off by looking at several zoom levels: the icon's own offset is the same number of pixels on each, a shift of the map is the same
// number of metres, so it grows as you zoom in.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace vhmapcheck {
struct Image {  // blue, green, red
    int w = 0, h = 0, stride = 0;
    std::vector<uint8_t> px;
    const uint8_t* at(int x, int y) const { return &px[static_cast<std::size_t>(y) * static_cast<std::size_t>(stride) + static_cast<std::size_t>(x) * 3]; }
};
struct Spot { float x = 0, y = 0; };                       // where the marker should be, in pixels of the picture
struct Found { bool ok = false; float dx = 0, dy = 0; int size = 0; };  // how far from there it is; its size in pixels
inline int apart(const uint8_t* a, const uint8_t* b) { return std::max({std::abs(a[0] - b[0]), std::abs(a[1] - b[1]), std::abs(a[2] - b[2])}); }

// The spots that can be measured: inside the picture, away from its middle (the cursor stands there) and from each other.
inline std::vector<int> usable(const std::vector<Spot>& all, int w, int h, int reach) {
    std::vector<int> out;
    for (int i = 0; i < static_cast<int>(all.size()); ++i) {
        const Spot& s = all[static_cast<std::size_t>(i)];
        const float in = static_cast<float>(reach) + 2.f;
        if (s.x < in || s.y < in || s.x > static_cast<float>(w) - in || s.y > static_cast<float>(h) - in) continue;
        if (std::hypot(s.x - static_cast<float>(w) / 2, s.y - static_cast<float>(h) / 2) < static_cast<float>(reach) * 1.6f) continue;
        bool alone = true;
        for (int k = 0; k < static_cast<int>(all.size()) && alone; ++k) alone = k == i || std::max(std::fabs(all[static_cast<std::size_t>(k)].x - s.x), std::fabs(all[static_cast<std::size_t>(k)].y - s.y)) > static_cast<float>(reach) * 1.7f;
        if (alone) out.push_back(i);
    }
    return out;
}
#include "forward/K1.map.inc"
inline Found byDifference(const Image& with, const Image& without, Spot s, int reach) {
    const int n = reach * 2 + 1, cx = static_cast<int>(std::lround(s.x)), cy = static_cast<int>(std::lround(s.y));
    if (with.w != without.w || with.h != without.h || cx < reach || cy < reach || cx + reach >= with.w || cy + reach >= with.h) return {};
    std::vector<uint8_t> mask(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) mask[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)] = apart(with.at(cx - reach + x, cy - reach + y), without.at(cx - reach + x, cy - reach + y)) > 36;
    Found f = biggest(mask, n, 24);
    f.dx += static_cast<float>(cx) - s.x, f.dy += static_cast<float>(cy) - s.y;
    return f;
}
// From one picture: the icon is what stands at the same place beside every spot. Needs four spots or more.
inline std::vector<Found> byLikeness(const Image& img, const std::vector<Spot>& spots, int reach) {
    std::vector<Found> out(spots.size());
    const int n = reach * 2 + 1;
    const auto cell = [n](int x, int y) { return static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x); };
    if (spots.size() < 4) return out;
    std::vector<std::vector<const uint8_t*>> patch;
    std::vector<std::vector<int>> odd;  // how much each pixel differs from the ground round the patch
    for (const Spot& s : spots) {
        const int cx = static_cast<int>(std::lround(s.x)), cy = static_cast<int>(std::lround(s.y));
        if (cx < reach || cy < reach || cx + reach >= img.w || cy + reach >= img.h) return out;
        auto& p = patch.emplace_back();
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) p.push_back(img.at(cx - reach + x, cy - reach + y));
    }
    // two spots show the same colour there, and it is not that of their own surroundings
    std::vector<uint8_t> mask(static_cast<std::size_t>(n) * static_cast<std::size_t>(n)), shade(mask.size() * 3);
    for (const auto& p : patch) {
        std::vector<int> ring[3];
        for (int i = 0; i < n; ++i)
            for (const std::size_t k : {cell(i, 0), cell(i, n - 1), cell(0, i), cell(n - 1, i)}) for (int c = 0; c < 3; ++c) ring[c].push_back(p[k][c]);
        uint8_t ground[3];
        for (int c = 0; c < 3; ++c) std::nth_element(ring[c].begin(), ring[c].begin() + static_cast<long long>(ring[c].size() / 2), ring[c].end()), ground[c] = static_cast<uint8_t>(ring[c][ring[c].size() / 2]);
        auto& o = odd.emplace_back();
        for (const uint8_t* q : p) o.push_back(apart(q, ground));
    }
    for (std::size_t k = 0; k < mask.size(); ++k) {
        std::vector<int> v[3];
        int strange = 0;
        for (std::size_t i = 0; i < patch.size(); ++i) {
            for (int c = 0; c < 3; ++c) v[c].push_back(patch[i][k][c]);
            strange += odd[i][k] > 60;  // icons are bright on a dark map
        }
        for (int c = 0; c < 3; ++c) std::nth_element(v[c].begin(), v[c].begin() + static_cast<long long>(v[c].size() / 2), v[c].end()), shade[k * 3 + static_cast<std::size_t>(c)] = static_cast<uint8_t>(v[c][v[c].size() / 2]);
        int like = 0;
        for (const auto& p : patch) like += apart(p[k], &shade[k * 3]) < 30;
        const int most = static_cast<int>(patch.size()) - static_cast<int>(patch.size()) / 4;  // one in four may be covered by something
        mask[k] = strange >= most && like >= most;
    }
    const Found common = biggest(mask, n, 24);
    if (!common.ok) return out;
    const int half = static_cast<int>(std::sqrt(static_cast<float>(common.size)) * 0.5f) + 4, slack = 12;
    const int mx = reach + static_cast<int>(std::lround(common.dx)), my = reach + static_cast<int>(std::lround(common.dy));
    for (std::size_t i = 0; i < patch.size(); ++i) {  // each one by itself: where does that common picture fit best
        long long best = -1;
        int bx = 0, by = 0, used = 0;
        for (int oy = -slack; oy <= slack; ++oy)
            for (int ox = -slack; ox <= slack; ++ox) {
                long long sum = 0;
                int count = 0;
                for (int y = -half; y <= half; ++y)
                    for (int x = -half; x <= half; ++x) {
                        const int tx = mx + x, ty = my + y, px = tx + ox, py = ty + oy;
                        if (tx < 0 || ty < 0 || tx >= n || ty >= n || !mask[cell(tx, ty)]) continue;
                        if (px < 0 || py < 0 || px >= n || py >= n) { sum += 255, ++count; continue; }
                        sum += apart(patch[i][cell(px, py)], &shade[cell(tx, ty) * 3]), ++count;
                    }
                sum = sum * 1000 + std::abs(ox) + std::abs(oy);  // of equals the nearest
                if (count && (best < 0 || sum < best)) best = sum, bx = ox, by = oy, used = count;
            }
        const float cx = static_cast<float>(std::lround(spots[i].x)) - spots[i].x, cy = static_cast<float>(std::lround(spots[i].y)) - spots[i].y;
        out[i] = {used > 0 && best / 1000 < 40ll * used, common.dx + static_cast<float>(bx) + cx, common.dy + static_cast<float>(by) + cy, common.size};
    }
    return out;
}

struct Level {            // one zoom level
    float metres = 0;     // to a pixel
    int spots = 0;
    float dx = 0, dy = 0; // of all of them
    float worst = 0;      // of a single one from that
    float grows = 0;      // how much further out they are than they should be, 0.01 = 1 % too far from the middle
};
inline Level levelOf(float metres, const std::vector<Spot>& spots, const std::vector<Found>& found, float midX, float midY) {
    Level l;
    l.metres = metres;
    double sx = 0, sy = 0;
    for (std::size_t i = 0; i < spots.size(); ++i) if (found[i].ok) sx += found[i].dx, sy += found[i].dy, ++l.spots;
    if (!l.spots) return l;
    l.dx = static_cast<float>(sx / l.spots), l.dy = static_cast<float>(sy / l.spots);
    double mx = 0, my = 0, up = 0, down = 0;
    for (std::size_t i = 0; i < spots.size(); ++i) if (found[i].ok) mx += spots[i].x - midX, my += spots[i].y - midY;
    mx /= l.spots, my /= l.spots;
    for (std::size_t i = 0; i < spots.size(); ++i) {
        if (!found[i].ok) continue;
        const double ex = found[i].dx - l.dx, ey = found[i].dy - l.dy, x = spots[i].x - midX - mx, y = spots[i].y - midY - my;
        l.worst = std::max(l.worst, static_cast<float>(std::hypot(ex, ey)));
        up += ex * x + ey * y, down += x * x + y * y;
    }
    if (down > 0) l.grows = static_cast<float>(up / down);
    return l;
}
struct Answer {
    int levels = 0;
    bool apart = false;               // icon and shift could be told apart (two zoom levels or more)
    float iconX = 0, iconY = 0;       // pixels: the icon's own middle beside its place
    float east = 0, south = 0;        // metres: the names stand that far from their places (minus: the other way)
    float offPixels = 0;              // that in pixels, on the closest level
    float worst = 0;                  // pixels, a single marker from the rest
    bool good = false;
};
inline Answer answerOf(const std::vector<Level>& all, float height) {
    Answer a;
    const float unit = height / 1080.f;
    std::vector<Level> use;
    for (const Level& l : all) if (l.spots >= 3 && l.metres > 0) use.push_back(l);
    a.levels = static_cast<int>(use.size());
    if (use.empty()) return a;
    float least = use[0].metres, most = use[0].metres;
    double n = 0, u = 0, uu = 0, x = 0, y = 0, ux = 0, uy = 0;
    for (const Level& l : use) {
        const double k = 1.0 / l.metres;
        least = std::min(least, l.metres), most = std::max(most, l.metres), a.worst = std::max(a.worst, l.worst);
        n += 1, u += k, uu += k * k, x += l.dx, y += l.dy, ux += k * l.dx, uy += k * l.dy;
    }
    const double d = n * uu - u * u;
    a.apart = most > least * 1.4f && d > 0;
    if (a.apart) {
        // the marker is right, so what is left of the shift belongs to the names, the other way round
        const double bx = (n * ux - u * x) / d, by = (n * uy - u * y) / d;
        a.iconX = static_cast<float>((x - bx * u) / n), a.iconY = static_cast<float>((y - by * u) / n);
        a.east = static_cast<float>(-bx), a.south = static_cast<float>(-by);
        a.offPixels = static_cast<float>(std::hypot(bx, by)) / least;
    } else a.iconX = static_cast<float>(x / n), a.iconY = static_cast<float>(y / n);
    a.good = a.worst <= 6.f * unit && a.offPixels <= 8.f * unit && std::hypot(a.iconX, a.iconY) <= 32.f * unit;
    return a;
}
}  // namespace vhmapcheck
