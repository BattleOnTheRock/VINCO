// The steady picture of the recorder (tools/recorder/steady.h): a made-up world is filmed by a hand that shakes; the shaking goes, the slow way stays,
// a cut and a sky move nothing.
#include "../tools/recorder/steady.h"

#include "support/check.h"

using namespace rec::steady;
namespace {
double hash(int x, int y) { unsigned h = unsigned(x) * 374761393u + unsigned(y) * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.; }
double ground(double x, double y) {  // hills of some eight points
    x /= 5, y /= 5;
    const int a = int(std::floor(x)), b = int(std::floor(y));
    double u = x - a, v = y - b;
    u = u * u * (3 - 2 * u), v = v * v * (3 - 2 * v);
    return (hash(a, b) * (1 - u) + hash(a + 1, b) * u) * (1 - v) + (hash(a, b + 1) * (1 - u) + hash(a + 1, b + 1) * u) * v;
}
Grey film(double x, double y, bool car = false) {
    Grey g(size_t(kW) * kH);
    for (int v = 0; v < kH; ++v) for (int u = 0; u < kW; ++u)
        g[size_t(v) * kW + u] = uint8_t(20 + 200 * (car && u > 60 && u < 100 && v > 45 ? ground(u + 900, v) : ground(u + x, v + y)));
    return g;
}
}  // namespace

int main() {
    using vtest::check;
    Slip s;
    s.next(film(0, 0));
    const Move m = s.next(film(3.4, -2.2));
    check("a slip is seen, finer than a point", std::abs(m.x * kW + 3.4) < 0.35 && std::abs(m.y * kH - 2.2) < 0.35);
    const Move same = s.next(film(3.4, -2.2));
    check("the same picture twice: none", std::abs(same.x) < 1e-6 && std::abs(same.y) < 1e-6);
    const Move cut = s.next(film(5000, 7000));
    check("a cut moves nothing", cut.x == 0 && cut.y == 0);
    const Move sky = (s.next(Grey(size_t(kW) * kH, 90)), s.next(Grey(size_t(kW) * kH, 90)));
    check("the sky moves nothing", sky.x == 0 && sky.y == 0);
    Slip c;
    c.next(film(0, 0, true));
    const Move behind = c.next(film(4, 0, true));
    check("a car that stands in the picture does not hide the world's way", std::abs(behind.x * kW + 4) < 0.4);

    std::vector<Move> slips;
    Slip film_;
    std::vector<double> at;
    for (int i = 0; i < 240; ++i) {  // four seconds, a slow turn and a hand that shakes seven times a second
        const double t = i / 60., x = 10 * t + 1.6 * std::sin(t * 44), y = 1.2 * std::sin(t * 51 + 1);
        at.push_back(-x / kW), slips.push_back(film_.next(film(x, y)));
    }
    const auto moved = smooth(slips, 60, 0.04);
    double before = 0, after = 0, most = 0;
    for (int i = 40; i < 200; ++i) {
        const auto bend = [&](auto f) { return std::abs(f(i + 4) + f(i - 4) - 2 * f(i)); };
        before += bend([&](int k) { return at[k]; }), after += bend([&](int k) { return at[k] + moved[k].x; });
    }
    for (const Move& v : moved) most = std::max({most, std::abs(v.x), std::abs(v.y)});
    std::printf("shaking: %.4f before, %.4f after; moved by %.3f at most\n", before, after, most);
    check("the shaking is less than a quarter", after < before / 4);
    check("the slow turn stays", std::abs((at[200] + moved[200].x) - (at[40] + moved[40].x) - (at[200] - at[40])) < 0.03);
    check("never further than there is room", most <= 0.04);
    check("one picture and none", smooth({}, 60, 0.04).empty() && smooth({{0.01, 0}}, 60, 0.04).size() == 1);
    return vtest::finish("steadytest");
}
