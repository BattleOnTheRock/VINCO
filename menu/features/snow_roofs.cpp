#include "snow_roofs.h"
#include <algorithm>
#include <cmath>

namespace vinco::snowroofs {
namespace {
constexpr int kMoved = 6;  // metres after which it begins again with the nearest
int square(float v) { return static_cast<int>(std::floor(v)); }
}  // namespace

static_assert((kKept & (kKept - 1)) == 0 && kKept > 2 * (kReach + kMoved), "what is looked at must not fall on what is remembered from the other side");

Roofs::Roofs() : squares_(static_cast<std::size_t>(kKept) * kKept) {
    for (int y = -kReach; y <= kReach; ++y)
        for (int x = -kReach; x <= kReach; ++x)
            if (x * x + y * y <= kReach * kReach) order_.push_back({static_cast<int8_t>(x), static_cast<int8_t>(y)});
    std::stable_sort(order_.begin(), order_.end(), [](const Step& a, const Step& b) { return a.x * a.x + a.y * a.y < b.x * b.x + b.y * b.y; });
}
int Roofs::next(float x, float y, Spot* out, int most) {
    if (!std::isfinite(x) || !std::isfinite(y) || std::fabs(x) > 100000.f || std::fabs(y) > 100000.f) return 0;
    const int cx = square(x), cy = square(y);
    if (std::abs(cx - middleX_) > kMoved || std::abs(cy - middleY_) > kMoved) middleX_ = cx, middleY_ = cy, at_ = 0;
    int n = 0;
    for (; at_ < order_.size() && n < most; ++at_) {
        const int sx = middleX_ + order_[at_].x, sy = middleY_ + order_[at_].y;
        const Square& s = squareOf(sx, sy);
        if (s.is == kNever || s.x != sx || s.y != sy) out[n++] = {static_cast<float>(sx) + 0.5f, static_cast<float>(sy) + 0.5f};
    }
    return n;
}
void Roofs::tell(const Spot& at, float air) {
    const int x = square(at.x), y = square(at.y);
    Square& s = const_cast<Square&>(squareOf(x, y));
    s.x = x, s.y = y, s.is = air >= 0.f && air <= kLowest ? kCovered : kOpen;
    ++looked_, count_ += s.is == kCovered;
}
bool Roofs::covered(int x, int y) const {
    const Square& s = squareOf(x, y);
    return s.is == kCovered && s.x == x && s.y == y;
}
float Roofs::openAt(float x, float y) const {
    if (!count_) return 1.f;
    const int cx = square(x), cy = square(y);
    int n = 0;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) n += covered(cx + dx, cy + dy);
    return n <= 3 ? 1.f : std::clamp(1.f - static_cast<float>(n - 3) / 3.f, -1.f, 1.f);  // six of nine: the rim; all nine: bare. Some snow blows in under the edge
}
void Roofs::forget() {
    std::fill(squares_.begin(), squares_.end(), Square{});
    at_ = 0, count_ = looked_ = 0;
}

}  // namespace vinco::snowroofs
