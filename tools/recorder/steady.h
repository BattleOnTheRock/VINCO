// A steady picture: how far each picture of a film has slipped against the one before, and by how much it has to be moved back so that the slow way of
// the camera stays and the shaking goes. Only numbers: small grey pictures in, shares of the width and height out. Tried by tests/steadytest.cpp.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace rec::steady {
constexpr int kW = 160, kH = 90;  // the small picture
using Grey = std::vector<uint8_t>;
struct Move { double x = 0, y = 0; };

// Block by block, and the middle of what they say: a car in the middle, a speedometer and passers-by are outvoted by the world around them.
class Slip {
public:
    Move next(const Grey& now) {
        Move m;
        if (before_.size() == now.size()) m = between(before_, now);
        before_ = now;
        return m;
    }

private:
    static constexpr int kBlock = 16, kReach = 9;
    static long differ(const Grey& a, const Grey& b, int x, int y, int dx, int dy) {
        long sum = 0;
        for (int v = 0; v < kBlock; ++v) for (int u = 0; u < kBlock; ++u) sum += std::abs(int(a[size_t(y + v) * kW + x + u]) - int(b[size_t(y + dy + v) * kW + x + dx + u]));
        return sum;
    }
    static double fine(long low, long mid, long high) {  // where the valley lies between three heights
        const double bend = double(low) + high - 2. * mid;
        return bend <= 0 ? 0 : std::clamp((low - high) / (2 * bend), -0.5, 0.5);
    }
    static double middle(std::vector<double>& v) { std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); return v[v.size() / 2]; }
    static Move between(const Grey& a, const Grey& b) {
        std::vector<double> xs, ys;
        int blocks = 0, lost = 0;
        for (int y = kReach + 1; y + kBlock + kReach + 1 < kH; y += kBlock - 4) for (int x = kReach + 1; x + kBlock + kReach + 1 < kW; x += kBlock) {
            int low = 255, high = 0;
            for (int v = 0; v < kBlock; ++v) for (int u = 0; u < kBlock; ++u) low = std::min<int>(low, a[size_t(y + v) * kW + x + u]), high = std::max<int>(high, a[size_t(y + v) * kW + x + u]);
            if (high - low < 18) continue;  // sky: it says nothing
            ++blocks;
            long best = differ(a, b, x, y, 0, 0);
            int bx = 0, by = 0;
            for (int dy = -kReach; dy <= kReach; ++dy) for (int dx = -kReach; dx <= kReach; ++dx) {
                const long d = differ(a, b, x, y, dx, dy);
                if (d < best) best = d, bx = dx, by = dy;
            }
            if (best > 14L * kBlock * kBlock || std::abs(bx) == kReach || std::abs(by) == kReach) { ++lost; continue; }  // another picture altogether
            if (!best) { xs.push_back(bx), ys.push_back(by); continue; }  // the very same: nothing between two points
            xs.push_back(bx + fine(differ(a, b, x, y, bx - 1, by), best, differ(a, b, x, y, bx + 1, by)));
            ys.push_back(by + fine(differ(a, b, x, y, bx, by - 1), best, differ(a, b, x, y, bx, by + 1)));
        }
        if (xs.size() < 6 || lost * 2 > blocks) return {};  // a cut, the dark, a wall: nothing is moved
        return {middle(xs) / kW, middle(ys) / kH};
    }
    Grey before_;
};

// How far each picture is moved: from its own way to the smooth one, never further than ROOM of the picture.
inline std::vector<Move> smooth(const std::vector<Move>& slips, double fps, double room, double seconds = 0.45) {
    const int n = static_cast<int>(slips.size()), reach = std::max(1, static_cast<int>(std::lround(2.5 * seconds * fps)));
    std::vector<Move> way(slips.size()), out(slips.size());
    Move at;
    for (int i = 0; i < n; ++i) at.x += slips[i].x, at.y += slips[i].y, way[i] = at;
    std::vector<double> weight(size_t(reach) + 1);
    for (int k = 0; k <= reach; ++k) weight[k] = std::exp(-0.5 * (k / (seconds * fps)) * (k / (seconds * fps)));
    const auto soft = [room](double v) { return room * std::tanh(v / room); };  // no hard stop at the edge
    for (int i = 0; i < n; ++i) {
        double x = 0, y = 0, all = 0;
        for (int k = -reach; k <= reach; ++k) {
            const int j = i + k, in = std::clamp(j, 0, n - 1);
            // beyond both ends the way goes on as a mirror of itself: the first and the last picture stay where they are
            const Move& m = way[std::clamp(2 * in - j, 0, n - 1)];
            const double w = weight[std::abs(k)];
            x += w * (j == in ? m.x : 2 * way[in].x - m.x), y += w * (j == in ? m.y : 2 * way[in].y - m.y), all += w;
        }
        out[i] = {soft(x / all - way[i].x), soft(y / all - way[i].y)};
    }
    return out;
}
}  // namespace rec::steady
