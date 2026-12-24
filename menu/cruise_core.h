// The arithmetic of the speedometer's cruise control: no game, no Windows. Tested by tests/cruisetest.cpp.
// Speeds are metres a second and times are seconds everywhere in here; kph and mph exist only for the eye (shown, speedOf, limited).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace vhcruise {

// ---- The number on the screen ----------------------------------------------------------------------------------------------------------
constexpr float unitPerMs(bool mph) { return mph ? 2.23694f : 3.6f; }
constexpr int lowest(bool mph) { return mph ? 15 : 20; }
constexpr int highest(bool mph) { return mph ? 180 : 290; }

inline int shown(float speed, bool mph) { return std::isfinite(speed) ? static_cast<int>(std::lround(std::clamp(speed, -1000.f, 1000.f) * unitPerMs(mph))) : 0; }
inline float speedOf(int number, bool mph) { return static_cast<float>(number) / unitPerMs(mph); }

// The game's estimate of what a car can do counts only when it is a real number above 5.
inline bool topKnown(float top) { return std::isfinite(top) && top > 5.f; }

// A number that may be set: not under the lowest, not over the highest, and not over what the car can do when that is known and above the lowest.
inline int limited(int number, bool mph, float top) {
    int most = highest(mph);
    if (topKnown(top)) {
        const int can = static_cast<int>(std::floor(std::min(top, 1000.f) * unitPerMs(mph)));
        if (can > lowest(mph)) most = std::min(most, can);
    }
    return std::clamp(number, lowest(mph), most);
}

// ---- The speed of the next picture -----------------------------------------------------------------------------------------------------
constexpr float kLongestStep = 0.1f;  // a longer pause is no reason for a jump

inline float nextSpeed(float now, float set, float top, float seconds) {
    const bool known = topKnown(top);
    const float goal = known ? std::min(set, top) : set;
    if (std::fabs(now - goal) <= 1.f) return goal;  // uphill the car loses more in a picture than a gentle pull gives back
    seconds = seconds > 0.f ? std::min(seconds, kLongestStep) : 0.f;
    const float pull = known ? std::clamp(top / 12.f, 2.5f, 6.f) : 50.f / 12.f;
    return now < goal ? std::min(goal, now + pull * seconds) : std::max(goal, now - 3.f * seconds);
}

// More than 7 m/s (25 kph) lost within about a quarter of a second. The peak follows the speed up at once and sinks by 28 m/s each second,
// so it does not matter over how many pictures the crash spreads. A hard brake (12 m/s each second) never gets there.
struct CrashWatch {
    float peak = 0.f;
    void start(float speed) { peak = speed; }
    bool hit(float speed, float seconds) {
        peak = std::max(speed, peak - 28.f * std::max(seconds, 0.f));
        return speed < peak - 7.f;
    }
};

// ---- Holding a speed -------------------------------------------------------------------------------------------------------------------
enum class End { none, left, brake, crash, engine, tank, backwards };
inline const char* reasonOf(End e) {  // what stands behind CRUISE OFF; null: nothing
    switch (e) {
        case End::left: return "LEFT THE CAR";
        case End::brake: return "BRAKE";
        case End::crash: return "CRASH";
        case End::engine: return "ENGINE STOPPED";
        case End::tank: return "TANK EMPTY";
        default: return nullptr;
    }
}

struct Moment {  // one picture
    bool atWheel = true, brake = false, gas = false;
    float speed = 0.f;    // as the game tells it, without a direction
    float forward = 0.f;  // along the car's nose, below 0: it rolls backwards
    float seconds = 0.f;  // since the last picture, 0 in the first one
};

class Holder {
public:
    bool on() const { return on_; }
    float set() const { return set_; }  // m/s, so another unit on the screen changes the number and not the car
    int number(bool mph) const { return shown(set_, mph); }

    // From the lowest number on, forwards; the speed of this moment becomes the set one. False: nothing happens.
    bool start(float speed, float forward, bool mph, float top) {
        if (!std::isfinite(speed) || shown(speed, mph) < lowest(mph) || forward < kBackwards) return false;
        *this = Holder{};
        on_ = true, top_ = top;
        set_ = speedOf(limited(shown(speed, mph), mph, top), mph);
        crash_.start(speed);
        return true;
    }
    void stop() { on_ = false; }
    void change(int by, bool mph) {
        if (on_) set_ = speedOf(limited(number(mph) + by, mph, top_), mph);
    }

    // Every picture. Anything but none: it is off now.
    End look(const Moment& m) {
        if (!on_) return End::none;
        if (!m.atWheel) return end(End::left);
        if (m.brake) return end(End::brake);
        if (!std::isfinite(m.speed)) return End::none;
        if (crash_.hit(m.speed, std::min(m.seconds, kLongestStep))) return end(End::crash);
        return m.forward < kBackwards ? end(End::backwards) : End::none;
    }
    // Twice a second. A "no" of the engine counts only after a "yes": a game that always says no must not end it.
    // Capacity 0 or less: the car has no tank we can read.
    End lookUnder(bool engineRuns, float capacity, float level, float top) {
        if (!on_) return End::none;
        top_ = top;
        if (engineRuns) ran_ = true;
        else if (ran_) return end(End::engine);
        return capacity > 0.f && level <= 0.f ? end(End::tank) : End::none;
    }
    // The speed to ask the game for, after look() and with all wheels on the ground; nothing: leave the car alone.
    std::optional<float> wish(const Moment& m) const {
        if (!on_ || !std::isfinite(m.speed) || (m.gas && m.speed > set_)) return std::nullopt;
        return nextSpeed(m.speed, set_, top_, m.seconds);
    }

private:
    static constexpr float kBackwards = -1.f;
    End end(End why) { return on_ = false, why; }

    bool on_ = false, ran_ = false;
    float set_ = 0.f, top_ = 0.f;
    CrashWatch crash_;
};

// ---- What it says ----------------------------------------------------------------------------------------------------------------------
// The last message, 2.5 s on the screen. The pill is not drawn while the menu is open, so what is said there (the row, a car that is taken
// away) waits, and its time begins when the menu closes. Clock: milliseconds.
struct Notice {
    static constexpr std::uint64_t kStays = 2500;
    std::string say;
    std::uint64_t sayUntil = 0;
    bool sayOff = false, sayWaits = false;

    void tell(std::string what, bool off, std::uint64_t now, bool menuOpen) { say = std::move(what), sayOff = off, sayUntil = now + kStays, sayWaits = menuOpen; }
    void tick(std::uint64_t now, bool menuOpen) {  // once a tick, before it is drawn
        if (sayWaits) sayUntil = now + kStays, sayWaits = menuOpen;
    }
    bool says(std::uint64_t now) const { return now < sayUntil; }
};

inline std::string holdsText(int number, bool mph) { return "CRUISE  " + std::to_string(number) + (mph ? " mph" : " kph"); }  // the languages know it as "CRUISE  # kph"

// Where it is drawn. The dial and the simple line carry it; without them the pill stands alone in the dial's place: for the set speed while
// you drive with the speedometer off, and for a message wherever you are (GET IN A VEHICLE on foot, LEFT THE CAR beside the car).
enum class Pill { none, dial, line, alone };
struct Look {
    bool shown = false;   // the row Speedometer
    bool simple = false;  // its look is the simple line, or the picture of the dial is missing
    bool rides = false;   // somebody else drives you: no displays of the driver
    bool drives = false;  // you sit at the wheel
};
constexpr Pill pillPlace(const Look& l, bool on, bool says) {
    if (l.shown && l.simple && !l.rides) return Pill::line;  // on foot as well
    if (l.shown && l.drives) return Pill::dial;
    return says || (on && l.drives) ? Pill::alone : Pill::none;
}

}  // namespace vhcruise
