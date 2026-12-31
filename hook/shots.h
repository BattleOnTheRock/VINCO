// So many shots a pull and no more: when the game is told not to shoot, and when a trigger that was let go early is held on for it.
// Only rules, once for every frame of the game; tests/shotstest.cpp tries them. held.cpp asks the game, input.cpp the trigger.
// The trigger is the game's in every case that is not known for certain: nothing is stopped before a shot of this very pull was seen.
#pragma once
#include <cstdint>

namespace vinco::shots {

constexpr uint64_t kNoShotFor = 400;  // ms: a trigger that is held on for a burst and brings no shot for so long is let go: empty, reloading

// Whether a shot fell since the last frame. The game's own sign for it may stay on for longer than a frame, so the time since the last
// shot has to have begun anew as well. All in seconds of the game: since the last shot, and how long the last frame took.
class Shot {
public:
    bool fell(bool sign, float since, float frame) {
        const bool anew = since < last_ * 0.5f + frame;
        last_ = since;
        return sign && anew;
    }

private:
    float last_ = 1e6f;
};

struct Frame {
    uint64_t at = 0;       // ms
    bool trigger = false;  // it is held: by the player, or by us
    bool shot = false;     // one fell since the last frame
    int most = 0;          // shots a pull, 0: as the game likes
    bool finish = false;   // a pull that was let go early goes on until it has all of them
};
struct Order {
    bool stop = false;  // no shot in this frame
    bool hold = false;  // the trigger is to be held for the player
};

class Pull {
public:
    Order step(const Frame& f) {
        if (f.most <= 0) return on_ = holds_ = spent_ = false, Order{};  // what was counted stays, to be read afterwards
        if (!on_) {  // a shot of this frame still belongs to what was before
            if (f.trigger) on_ = true, holds_ = spent_ = false, count_ = 0, last_ = f.at, ++pulls_;
            return {};
        }
        if (f.shot) ++count_, last_ = f.at;
        spent_ = spent_ || count_ >= f.most;
        if (holds_ && (spent_ || !f.finish || f.at - last_ >= kNoShotFor)) return holds_ = false, spent_ = true, Order{true, false};  // until it is seen let go
        if (!holds_ && !f.trigger) {
            if (spent_ || !f.finish) return on_ = false, Order{};
            holds_ = true, last_ = f.at;
        }
        return {spent_, holds_};
    }
    int count() const { return count_; }  // shots of this pull, or of the last one
    int pulls() const { return pulls_; }

private:
    bool on_ = false, holds_ = false, spent_ = false;
    int count_ = 0, pulls_ = 0;
    uint64_t last_ = 0;
};

}  // namespace vinco::shots
