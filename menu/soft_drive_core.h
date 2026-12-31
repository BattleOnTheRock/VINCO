// Smooth driving with the keyboard: what W, S, A and D become on their way to the car. Only rules; tests/softdrivetest.cpp tries them.
// A key is 0 or 1. Here it grows into a pedal pushed down and a wheel turned, in a time you choose. What never waits:
//   braking      S while the car rolls ahead is the whole brake at once, and the key itself goes to the game. Only below walking pace, where S
//                means driving backwards, it grows. W while the car rolls backwards is a brake too
//   letting go   the wheel is let go at once; a pedal comes up in a third of its time, at once when the other one is pushed
//   the other way  from left to right goes straight to as much of the other side
//   the handbrake  not ours
// How the game is told. Read in the game's program, seen in the game only as far as it says so:
//   it takes the larger one of a key and of what a script gives (1441C5E80), so a key that is only partly pushed has to be kept from it meanwhile
//   a given value counts for one frame: with each frame it becomes the present one and the place for the next is emptied (140A04D40). In question
//   782 (2026-12-28) 41 of 515 looks found nothing, which fits: a frame that passes without a tick of the menu has no value
// So: a key that is all the way down goes to the game by itself, and frames without a tick can only be felt while a pedal or the wheel is on its way.
// Too many of them (Gaps), and the keys count again. All that was ever given is taken back with a 0, several times (Giver), whatever the reason to
// stop is: should a value stand after all, no pedal and no wheel stays pushed. A key is only kept when the game has shown that it is the one for
// this control (Proof): another layout of the keyboard, or keys you gave other jobs, stay as they are. When the game does not take what it is
// given (Watch), the key itself counts again.
#pragma once
#include <algorithm>
#include <cmath>

namespace vinco::softdrive {

enum Strength { kOff, kLight, kMedium, kStrong, kStrengths };  // saved: the numbers of the row
struct Times { float pedal, wheel, far_; };  // seconds from the first touch to all of it: pedals; wheel at rest; so much of that again at 30 m/s
constexpr Times kTimes[kStrengths] = {{0.f, 0.f, 0.f}, {0.3f, 0.12f, 0.6f}, {0.6f, 0.25f, 1.f}, {1.f, 0.4f, 1.4f}};
constexpr Times timesOf(int strength) { return kTimes[strength > kOff && strength < kStrengths ? strength : 0]; }

constexpr float kFirstPush = 0.35f;     // a pedal, at the touch of the key: the car answers in the same frame
constexpr float kFirstTurn = 0.3f;      // the wheel
constexpr float kComesUp = 0.35f;       // of the time down: how long a pedal that is let go takes
constexpr float kWalking = 3.f;         // m/s ahead: above it S is a brake
constexpr float kBackwards = -1.f;      // m/s: below it W is a brake
constexpr float kLongestStep = 0.1f;    // s: a hitch is no reason for a jump

enum Key { kGas, kBrake, kLeft, kRight, kKeys };
struct Hands { bool down[kKeys] = {}; };
struct Feet {
    float value[kKeys] = {};   // 0 to 1
    bool whole[kKeys] = {};    // the key itself counts: nothing is kept from the game
};

class Driver {
public:
    // forward: m/s along the nose; speed: in whatever direction. A car that slides sideways is braked, too.
    Feet step(int strength, const Hands& h, float forward, float seconds, float speed = 0.f) {
        const Times t = timesOf(strength);
        if (t.pedal <= 0.f) return let(), Feet{};
        seconds = seconds > 0.f ? std::min(seconds, kLongestStep) : 0.f;
        const bool known = std::isfinite(forward);
        Feet out;
        pedal(kGas, h, kBrake, !known || forward < kBackwards, t, seconds, out);
        pedal(kBrake, h, kGas, !known || forward > kWalking || (speed > kWalking && forward > kBackwards), t, seconds, out);
        if (!h.down[kBrake] && known && forward <= kWalking) at_[kBrake] = out.value[kBrake] = 0.f;  // stands: no foot is left on "backwards"
        turn(h, known ? std::fabs(forward) : 30.f, t, seconds, out);
        return out;
    }
    void let() { *this = {}; }

private:
    void pedal(Key k, const Hands& h, Key other, bool brakes, const Times& t, float seconds, Feet& out) {
        float& v = at_[k];
        if (!h.down[k]) {
            whole_[k] = false;
            v = h.down[other] ? 0.f : std::max(0.f, v - seconds / (t.pedal * kComesUp));
        } else {
            whole_[k] = whole_[k] || brakes;  // once whole it stays so until the key is let go
            v = whole_[k] ? 1.f : v < kFirstPush ? kFirstPush : std::min(1.f, v + seconds * (1.f - kFirstPush) / t.pedal);
        }
        out.value[k] = v, out.whole[k] = brakes || whole_[k];  // also before the key is touched: a full brake does not lose its first frame
    }
    void turn(const Hands& h, float speed, const Times& t, float seconds, Feet& out) {
        const int way = static_cast<int>(h.down[kRight]) - static_cast<int>(h.down[kLeft]);
        const float all = t.wheel * (1.f + t.far_ * std::min(speed / 30.f, 1.5f));
        if (!way) turned_ = 0.f;
        else turned_ = std::fabs(turned_) < kFirstTurn ? kFirstTurn : std::min(1.f, std::fabs(turned_) + ((turned_ > 0.f) == (way > 0) ? seconds * (1.f - kFirstTurn) / all : 0.f));
        if (way < 0) turned_ = -turned_;
        out.value[kLeft] = std::max(0.f, -turned_), out.value[kRight] = std::max(0.f, turned_);
    }

    float at_[2] = {};
    bool whole_[2] = {};
    float turned_ = 0.f;  // left is below 0
};

// ---- Is this key the one of this control? -----------------------------------------------------------------------------------------------
// Each key has up to two controls that may stand for it. While the key goes to the game as it is, the game says how far each of them is pushed:
// up and down with the key, a few times in a row, is a proof. What they read then is what a pushed key means to the game (-1: to the left).
constexpr int kNames = 2;
class Proof {
public:
    static constexpr int kInRow = 3;
    void look(bool down, const float (&reads)[kNames]) {
        if (given_) return;
        for (int i = 0; i < kNames; ++i) {
            const bool pushed = std::isfinite(reads[i]) && std::fabs(reads[i]) >= 0.9f;
            const bool rests = std::isfinite(reads[i]) && std::fabs(reads[i]) <= 0.1f;
            rest_[i] = down ? rest_[i] : rests ? std::min(rest_[i] + 1, kInRow) : 0;
            if (!down || !pushed) push_[i] = 0;
            else if (rest_[i] >= kInRow) ++push_[i], full_[i] = reads[i];
        }
        if (push_[0] >= kInRow || push_[1] >= kInRow) {
            given_ = true;
            for (int i = 0; i < kNames; ++i) if (push_[i] < kInRow) full_[i] = 0.f;
        }
    }
    bool given() const { return given_; }
    float full(int name) const { return given_ ? full_[name] : 0.f; }  // 0: this name is none of the key's
    void forget() { *this = {}; }

private:
    bool given_ = false;
    int rest_[kNames] = {}, push_[kNames] = {};
    float full_[kNames] = {};
};

// ---- Does the game take it? --------------------------------------------------------------------------------------------------------------
// What was given and what the game reads in the frame after. Too little for six looks in a row: the key was kept from the game and nothing came
// in its place, so the keys count again at once, and each has to be proven anew. Three times, and it stays at that until the row is changed; a
// scene of the game that took the wheel from you now and then does not add up to that: a thousand good looks wipe it out.
class Watch {
public:
    static constexpr int kMissed = 6, kTries = 3, kSound = 1000;
    // True: stop now.
    bool look(float given, float read) {
        if (given < 0.3f) return false;  // says little; the count stays
        const bool came = std::isfinite(read) && std::fabs(read) >= given * 0.5f;
        missed_ = came ? 0 : missed_ + 1;
        if (came && !gaveUp() && ++sound_ >= kSound) sound_ = failed_ = 0;
        if (missed_ < kMissed) return false;
        missed_ = sound_ = 0, ++failed_;
        return true;
    }
    bool gaveUp() const { return failed_ >= kTries; }
    int failed() const { return failed_; }
    void forget() { *this = {}; }

private:
    int missed_ = 0, failed_ = 0, sound_ = 0;
};

// ---- How many frames pass without us? -----------------------------------------------------------------------------------------------------
// In such a frame a key that is kept is not pushed at all. There is no way around it from a tick. The share is one of ticks, over about the last
// hundred. The two limits are chosen, not measured.
class Gaps {
public:
    static constexpr int kWindow = 100;
    static constexpr float kMost = 0.25f, kFine = 0.1f;
    // frames: how far the game's count went since the tick before; 1: none is missing. True: it has just become too many.
    bool look(int frames) {
        share_ += ((frames > 1 ? 1.f : 0.f) - share_) / static_cast<float>(kWindow);
        const bool was = many_;
        many_ = share_ > kMost || (many_ && share_ > kFine);
        return many_ && !was;
    }
    bool many() const { return many_; }
    float share() const { return share_; }
    void forget() { *this = {}; }

private:
    float share_ = 0.f;
    bool many_ = false;
};

// ---- What is given is taken back ---------------------------------------------------------------------------------------------------------
enum Control { kAccelerate, kCarAccelerate, kBrakes, kMoveLr, kMoveLeft, kMoveRight, kControls };
constexpr int kControlOf[kKeys][kNames] = {{kAccelerate, kCarAccelerate}, {kBrakes, -1}, {kMoveLr, kMoveLeft}, {kMoveLr, kMoveRight}};
// One value for each control and tick: A and D share one, and the 0 of the one must not wipe out the other. A 0 never holds a real key or a pad
// back: the game takes the larger one.
class Giver {
public:
    static constexpr int kRepeat = 3;
    void want(int control, float value) {
        if (std::fabs(value) > std::fabs(want_[control])) want_[control] = value;
    }
    void hand(bool (&give)[kControls], float (&value)[kControls]) {
        for (int c = 0; c < kControls; ++c) {
            value[c] = want_[c];
            give[c] = want_[c] != 0.f || owes_[c] > 0;
            if (want_[c] != 0.f) owes_[c] = kRepeat, ever_[c] = true;
            else if (owes_[c] > 0) --owes_[c];
            want_[c] = 0.f;
        }
    }
    void again() {  // a game was loaded: all of it once more
        for (int c = 0; c < kControls; ++c) if (ever_[c]) owes_[c] = kRepeat;
    }

private:
    float want_[kControls] = {};
    int owes_[kControls] = {};
    bool ever_[kControls] = {};
};

// ---- A tick ------------------------------------------------------------------------------------------------------------------------------
struct In {
    int strength = kOff;
    bool rests = false;             // the keys have to be the game's: not at the wheel, the menu is open, ...
    Hands hands;                    // the real keys
    float reads[kControls] = {};    // how far the game says each control is pushed
    float forward = 0.f, speed = 0.f, seconds = 0.f;
    int frames = 1;                 // since the tick before
};
enum Said { kNothing, kNotTaken, kGaveUp, kTooManyGaps };
struct Out {
    bool keep[kKeys] = {};          // from the game, until the next tick
    bool give[kControls] = {};      // also a 0
    float value[kControls] = {};
    Said said = kNothing;
};
struct Looks { unsigned looked = 0, late = 0, afterGap = 0, stood = 0; };  // values alone, without the key; stood: still there behind a frame without a tick
class Smooth {
public:
    Out step(const In& in) {
        Out out;
        if (in.strength <= kOff || in.rests || watch_.gaveUp()) return rest(out);
        if (gaps_.look(in.frames)) out.said = kTooManyGaps;
        if (gaps_.many()) return rest(out);
        for (int k = 0; k < kKeys; ++k) {
            Proof& p = proof_[k];
            float reads[kNames] = {};
            for (int i = 0; i < kNames; ++i) if (kControlOf[k][i] >= 0) reads[i] = in.reads[kControlOf[k][i]];
            if (!p.given()) {
                p.look(in.hands.down[k], reads);
                continue;
            }
            const float asked = asked_[k], read = reads[p.full(0) != 0.f ? 0 : 1];
            if (asked == 0.f) continue;
            const bool there = std::fabs(read) >= std::fabs(asked) * 0.5f;
            if (in.frames > 1) {  // what was given went to a frame we did not see
                ++looks_.afterGap, looks_.stood += there;
                continue;
            }
            ++looks_.looked, looks_.late += !there;
            if (!watch_.look(std::fabs(asked), read)) continue;
            for (Proof& one : proof_) one.forget();
            out.said = watch_.gaveUp() ? kGaveUp : kNotTaken;
            return rest(out);
        }
        const Feet f = driver_.step(in.strength, in.hands, in.forward, in.seconds, in.speed);
        for (int k = 0; k < kKeys; ++k) {
            const Proof& p = proof_[k];
            asked_[k] = 0.f;
            if (!p.given()) continue;
            const bool down = in.hands.down[k], whole = k <= kBrake && f.whole[k], full = down && f.value[k] >= 1.f;
            out.keep[k] = !whole && !full;  // also while it is up: the first frame of a press is ours then
            if (whole && down) continue;
            if (full && k > kBrake) continue;  // let go, it has to be straight in the same frame. A pedal comes up slowly, so it is given along with the key
            for (int i = 0; i < kNames; ++i) if (p.full(i) != 0.f) giver_.want(kControlOf[k][i], f.value[k] * p.full(i));
            if (out.keep[k] || !down) asked_[k] = f.value[k] * (p.full(0) != 0.f ? p.full(0) : p.full(1));
        }
        steers_ = in.hands.down[kLeft] || in.hands.down[kRight];
        giver_.hand(out.give, out.value);
        return out;
    }
    void changed(int strength) {  // the row. What the keys do stays known from one strength to the next, and is asked anew after Off
        watch_.forget(), gaps_.forget(), looks_ = {};
        if (strength <= kOff) for (Proof& p : proof_) p.forget();
    }
    void loaded() {
        rest_(), giver_.again();
        for (Proof& p : proof_) p.forget();
    }
    bool steers() const { return steers_; }
    bool proven(int key) const { return proof_[key].given(); }
    const Watch& watch() const { return watch_; }
    const Gaps& gaps() const { return gaps_; }
    const Looks& looks() const { return looks_; }

private:
    void rest_() {
        driver_.let(), steers_ = false;
        for (float& a : asked_) a = 0.f;
    }
    Out& rest(Out& out) {
        rest_(), giver_.hand(out.give, out.value);
        return out;
    }
    Driver driver_;
    Proof proof_[kKeys];
    Watch watch_;
    Gaps gaps_;
    Giver giver_;
    Looks looks_;
    float asked_[kKeys] = {};  // in the tick before, for keys that were kept
    bool steers_ = false;
};

}  // namespace vinco::softdrive
