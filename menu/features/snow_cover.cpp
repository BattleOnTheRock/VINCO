#include "snow_cover.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include "snow_bare_data.h"

namespace vinco::snowcover {
namespace {
constexpr float kPatch = 28.f;      // metres from island to island
constexpr float kSoft = 0.22f;      // so much of `lying` lies between the first flake on a piece of ground and all of it
constexpr float kStation = 26.f;    // the shop and the roof over the pumps beside it
constexpr float kRim = 6.f;         // metres over which a free piece ends
constexpr float kStep = 1.f / 40.f;  // a new picture when `lying` has moved so far

float at(int32_t x, int32_t y) {  // 0 to 1 for a corner of the lattice, always the same
    uint32_t h = static_cast<uint32_t>(x) * 0x9E3779B1u ^ static_cast<uint32_t>(y) * 0x85EBCA77u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du, h = (h ^ h >> 12) * 0x297A2D39u;
    return static_cast<float>((h ^ h >> 15) & 0xFFFFFF) / 16777215.f;
}
float lattice(float x, float y) {
    const float fx = std::floor(x), fy = std::floor(y);
    const auto smooth = [](float t) { return t * t * (3.f - 2.f * t); };
    const float u = smooth(x - fx), v = smooth(y - fy);
    const int32_t ix = static_cast<int32_t>(fx), iy = static_cast<int32_t>(fy);
    const float south = at(ix, iy) * (1.f - u) + at(ix + 1, iy) * u, north = at(ix, iy + 1) * (1.f - u) + at(ix + 1, iy + 1) * u;
    return south * (1.f - v) + north * v;
}
}  // namespace

float heightAt(float x, float y, float patch) {
    const float px = x / patch, py = y / patch;
    const float sum = lattice(px, py) * 0.55f + lattice(px * 2.7f + 31.4f, py * 2.7f - 17.2f) * 0.3f + lattice(px * 7.1f - 5.8f, py * 7.1f + 63.f) * 0.15f;
    return std::clamp((sum - 0.5f) * 1.7f + 0.5f, 0.f, 1.f);  // sums crowd round the middle: drawn apart, so that it does not all come at once
}
float coverAt(float x, float y, float lying, float finest) {
    if (lying <= 0.f) return -1.f;
    if (lying >= 1.f) return 1.f;
    const float grown = lying * (1.f + kSoft);
    return std::clamp((grown - heightAt(x, y, std::max(kPatch, finest * 6.f))) / kSoft, -1.f, 1.f);
}
float keepFree(const Bare& b, float x, float y, float cover) {
    const float away = std::hypot(x - b.x, y - b.y) - b.radius + (heightAt(x + 700.f, y, 9.f) - 0.5f) * kRim;
    return away >= kRim ? cover : std::min(cover, std::clamp(away / kRim, -1.f, 1.f));
}
float valueOf(float cover, const Measured& m) {
    const float c = std::clamp(cover, -1.f, 1.f);
    return c <= 0.f ? m.threshold * (1.f + c) : m.threshold + c * (0.15f + 0.85f * c) * (m.whole - m.threshold);  // a road is white long before the grass is: slowly at first
}
Plan planFor(const Measured& m, float x, float y, const Plan& now, bool fine, bool close) {
    if (!snowmap::mayPatch(m)) return {};
    if (!m.small) return {snowmap::kWorld, m.points};
    const int side = std::clamp(fine ? close ? 0 : 256 : m.points, std::max(m.leastSide, snowmap::kLeastSide), snowmap::kWorld.side);  // a metre for each point, or as small as it may be
    const float reach = static_cast<float>(side) * (fine ? 0.1875f : 0.125f);  // the small one is left later: at 200 kph there would be a new one each second
    if (now.points == m.points && now.area.side == side && std::fabs(x - now.area.x) < reach && std::fabs(y - now.area.y) < reach) return now;
    return {snowmap::around(x, y, side, m.points), m.points};
}
std::vector<Bare> bareIn(const Plan& p) {
    std::vector<Bare> out;
    if (p.points <= 0 || snowmap::metresPerPoint(p.area, p.points) > kStation / 5.f) return out;
    const float reach = static_cast<float>(p.area.side) * 0.5f + kStation + 2.f * kRim;
    for (const Spot& s : kPetrolStations)
        if (std::fabs(s.x - p.area.x) < reach && std::fabs(s.y - p.area.y) < reach) out.push_back({s.x, s.y, kStation});
    return out;
}

void Painter::begin(const Plan& p, float lying, const Measured& m, const snowroofs::Roofs* roofs) {
    roofs_ = roofs && roofs->count() && p.points > 0 && snowmap::metresPerPoint(p.area, p.points) <= snowroofs::kNeed ? roofs : nullptr;
    plan_ = p, measured_ = m, lying_ = lying, row_ = 0, bare_ = bareIn(p);
    out_.resize(static_cast<std::size_t>(p.points) * static_cast<std::size_t>(p.points));
}
bool Painter::work(int points) {
    const float m = snowmap::metresPerPoint(plan_.area, plan_.points), half = static_cast<float>(plan_.area.side) * 0.5f;
    // What lies beyond a small area is its outermost point, drawn on for ever. So towards the rim it all becomes one even value.
    const float rest = lying_ <= 0.f ? -1.f : lying_ >= 1.f ? 1.f : std::clamp((lying_ * (1.f + kSoft) - 0.5f) / kSoft, -1.f, 1.f);
    const auto finish = [&](float cover, const Spot& s) {
        for (const Bare& b : bare_) cover = keepFree(b, s.x, s.y, cover);
        const float mix = snowmap::rimAt(plan_.area, s.x, s.y);
        return snowmap::byteOf(valueOf(mix > 0.f ? cover + (rest - cover) * mix : cover, measured_));
    };
    for (const int end = std::min(plan_.points, row_ + std::max(1, plan_.points > 0 ? points / plan_.points : 1)); row_ < end; ++row_) {
        uint8_t* const to = out_.data() + static_cast<std::size_t>(row_) * static_cast<std::size_t>(plan_.points);
        const float y = snowmap::worldOf(plan_.area, plan_.points, 0, row_).y;
        if (!even()) {
            for (int c = 0; c < plan_.points; ++c) {
                const Spot s = snowmap::worldOf(plan_.area, plan_.points, c, row_);
                float cover = coverAt(s.x, s.y, lying_, m);
                if (roofs_) cover = std::min(cover, roofs_->openAt(s.x, s.y));
                to[c] = finish(cover, s);
            }
            continue;
        }
        std::fill(to, to + plan_.points, snowmap::byteOf(valueOf(rest, measured_)));
        for (const Bare& b : bare_) {  // only round these is there anything to work out
            const float reach = b.radius + 2.f * kRim;
            if (std::fabs(y - b.y) > reach || std::fabs(b.x - plan_.area.x) > half + reach) continue;
            const int from = std::max(0, static_cast<int>(snowmap::pointOf(plan_.area, plan_.points, b.x - reach, y).x));
            const int last = std::min(plan_.points - 1, static_cast<int>(snowmap::pointOf(plan_.area, plan_.points, b.x + reach, y).x));
            for (int c = from; c <= last; ++c) to[c] = finish(rest, snowmap::worldOf(plan_.area, plan_.points, c, row_));
        }
    }
    return !busy();
}

void Course::forget() { *this = Course(measured_); }
void Course::rest() {
    const float lying = lying_;
    forget(), lying_ = lying;
}
void Course::paint() {
    const int from = painter_.row();
    painter_.work(painter_.even() ? kEvenPointsATick / (1 + static_cast<int>(tracks_.count()) / 1000) : kPointsATick);
    stained_ = stained_ || wear_.count() || tracks_.count();
    wear_.press(painter_.plan().area, painter_.plan().points, measured_, from, painter_.row(), painter_.points().data());
    tracks_.press(painter_.plan().area, painter_.plan().points, measured_, from, painter_.row(), painter_.points().data());
    if (!painter_.busy()) points_.swap(painter_.points()), plan_ = painter_.plan(), whole_ = true;
}
bool Course::give(const In& in) {
    if (in.waits || points_.empty()) return false;
    if (!whole_) {
        const uint64_t least = tracks_.freshOwn() ? kTracksBetween : tracks_.freshOther() || worn_ ? kOthersBetween : 0;
        if (!least || in.now < given_ + std::max(least, static_cast<uint64_t>(in.makes / kShare))) return false;
    }
    stained_ = stained_ || tracks_.count();
    tracks_.pressFresh(plan_.area, plan_.points, measured_, points_.data());
    whole_ = worn_ = false, ready_ = true, given_ = in.now, ++pictures_;
    return true;
}
bool Course::tick(const In& in) {
    if (!open() || !in.on) return forget(), false;
    const float gone = last_ && in.now > last_ ? std::min(static_cast<float>(in.now - last_) / 1000.f, 1.f) : 0.f;  // a game that stood still does not grow snow meanwhile
    last_ = in.now;
    lying_ = in.grows ? std::clamp(lying_ + (in.ground ? gone / kGrowSeconds : -gone / kThawSeconds) * std::max(in.speed, 0.f), 0.f, 1.f) : in.ground ? 1.f : 0.f;
    In is = in;
    is.tracks = in.tracks && openForTracks();
    if (!is.tracks) tracks_.forget(), wear_.forget();
    else tracks_.age(gone * std::max(in.speed, 0.f), in.falls), wear_.age(gone * std::max(in.speed, 0.f), in.falls);
    if (painter_.busy()) return paint(), !painter_.busy() && give(is);
    if (whole_ && give(is)) return true;
    if (lying_ <= 0.f && painted_ <= 0.f) return false;  // nothing lies and nothing did
    const Plan want = planFor(measured_, in.x, in.y, shown_, is.tracks, in.close);
    const bool moved = !(want.area == shown_.area) || want.points != shown_.points;
    const uint32_t roofs = in.roofs ? in.roofs->count() : 0;
    const bool changed = std::fabs(lying_ - painted_) >= kStep || (lying_ != painted_ && (lying_ <= 0.f || lying_ >= 1.f)) || (lying_ > 0.f && roofs != roofs_ && in.now >= begun_ + kRoofsBetween);
    const bool filled = tracks_.wantsWhole() || wear_.wantsWhole() || (stained_ && !tracks_.count() && !wear_.count());
    if (!moved && !filled && !changed) {
        if (!points_.empty() && wear_.pressFresh(plan_.area, plan_.points, measured_, points_.data(), kSquaresATick)) worn_ = stained_ = true;
        return give(is);
    }
    if (!moved && !filled && begun_ && in.now < begun_ + kLeastBetween) return give(is);
    begun_ = in.now, painted_ = lying_, shown_ = want, roofs_ = roofs;
    tracks_.wholeBegins(), wear_.wholeBegins();
    painter_.begin(want, lying_, measured_, in.roofs), stained_ = false;
    paint();
    return !painter_.busy() && give(is);
}

}  // namespace vinco::snowcover
