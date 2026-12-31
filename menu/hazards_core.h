// Hazard lights: which of the two ways a car gets, and the side that is lit now. No game: tests/hazardstest.cpp tries it.
//   light   the car's own hazard light: one state of the game that lights the left and the right indicator together
//   turns   the game lights one indicator at a time, so left and right take turns, a second each: what a car gets that has no such light
#pragma once
#include <cstdint>

namespace vinco::hazards {

enum class Way : uint8_t { light, turns };
// The proof on the car itself: the hazard light goes on and both indicators are read. In the running game 201 of 202 cars had a hazard state whose
// mask holds left and right as well (2026-12-26). Until then a left indicator that was on was taken for a failure, and it was put out again.
constexpr Way wayOf(bool leftOn, bool rightOn) { return leftOn && rightOn ? Way::light : Way::turns; }

constexpr uint32_t kTurn = 1000, kSettle = 600, kLookAgain = 100;  // ms

class Hazards {
public:
    enum class Do : uint8_t { nothing, left, right, settle };  // settle: read both indicators and put them as they are wanted
    void on(Way way, uint64_t now) { way_ = way, on_ = true, left_ = false, next_ = now, until_ = 0; }
    // The game brings back what was lit before its hazard light, a moment later: so for a while both sides are looked after.
    void off(uint64_t now) { on_ = false, next_ = now, until_ = now + kSettle; }
    bool isOn() const { return on_; }
    bool done() const { return !on_ && !until_; }
    Way way() const { return way_; }
    Do step(uint64_t now) {
        if (done() || now < next_) return Do::nothing;
        if (!on_) {
            next_ = now + kLookAgain;
            if (now >= until_) until_ = 0;  // this is the last look
            return Do::settle;
        }
        if (way_ == Way::light) return Do::nothing;
        next_ = now + kTurn, left_ = !left_;
        return left_ ? Do::left : Do::right;
    }

private:
    Way way_ = Way::turns;
    bool on_ = false, left_ = false;
    uint64_t next_ = 0, until_ = 0;
};

}  // namespace vinco::hazards
