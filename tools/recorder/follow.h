#pragma once
// Which part of the picture an upright, portrait or square film shows, when it follows what matters. The panel says a few times a second where that stands;
// the film gets a calm way out of it: as long as it stands near the middle nothing moves, then the picture goes after it, softly at the start and at the
// end, and never faster than somebody would turn a camera. Only numbers; tried by tests.cpp.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rec {
class Follow {  // all places and widths are shares of the width of the game's window, times are in 100 ns
public:
    static constexpr double kZone = 0.14, kTime = 0.32, kFast = 1.1, kHolds = 3.0;  // of the part's width; seconds; window widths a second; seconds without a word
    // It stands at X at this moment and goes V a second. CUT: another number, the camera has jumped: the film jumps with it.
    void sees(double x, double v, int cut, int64_t when) {
        if (!known_ || cut != cut_) jump_ = true;
        x_ = x, v_ = v, cut_ = cut, when_ = when, known_ = true;
    }
    void loses(int64_t) { known_ = false; }  // nothing to be seen: slowly back to the middle
    void restart() { last_ = 0; }
    // The middle of the part that is PART wide, for the picture of this moment.
    double at(int64_t when, double part) {
        const double low = part / 2, high = 1 - part / 2;
        if (low >= high) return 0.5;
        if (known_ && seconds(when - when_) > kHolds) known_ = false;
        double to = 0.5;
        if (known_) {
            const double is = x_ + v_ * std::clamp(seconds(when - when_) + 0.1, 0., 0.35), zone = kZone * part;  // a little ahead: the word is on its way for a while
            to = std::clamp(goal_, is - zone, is + zone);
        }
        goal_ = to = std::clamp(to, low, high);
        const double dt = seconds(when - last_);
        if (!last_ || dt < 0 || dt > 0.5 || (jump_ && known_)) {
            if (known_) goal_ = to = std::clamp(x_, low, high);
            at_ = to, speed_ = 0;
        } else {  // a spring that never swings beyond its goal, in its closed form: the same way at 30 and at 120 pictures a second
            const double w = 2 / kTime, off = std::clamp(at_ - to, -kFast * kTime, kFast * kTime), e = std::exp(-w * dt), k = (speed_ + w * off) * dt;
            const double before = at_;
            at_ = (at_ - off) + (off + k) * e, speed_ = (speed_ - w * k) * e;
            if ((to - before > 0) == (at_ > to)) at_ = to, speed_ = 0;
        }
        jump_ = false, last_ = when;
        return at_ = std::clamp(at_, low, high);
    }
    bool still() const { return std::fabs(speed_) < 0.002; }

private:
    static double seconds(int64_t t) { return static_cast<double>(t) / 1e7; }
    double x_ = 0.5, v_ = 0, goal_ = 0.5, at_ = 0.5, speed_ = 0;
    int cut_ = 0;
    int64_t when_ = 0, last_ = 0;
    bool known_ = false, jump_ = false;
};
}  // namespace rec
