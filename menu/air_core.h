// The warmth of the air: which of the game's filters brings it to how many degrees, whose the one filter slot is, and what the measured degrees
// say. No game: tests/airtest.cpp tries it. The filters and their degrees are read in the data of build 1794606036; that a filter's strength mixes
// evenly between the weather's degrees and its own is only supposed, and question 577 asks the game.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vinco::air {

struct Filter { const char* name; float degrees; };  // coldest first
constexpr Filter kFilters[] = {{"Temp_highControl_Freezing", -5.f}, {"Temp_highControl_Cold", 5.f}, {"Temp_highControl_VeryCool", 17.f}, {"Temp_highControl_Cool", 21.f}, {"Temp_highControl_Mid", 23.f},
                               {"Temp_highControl_Warm", 25.f}, {"Temp_highControl_VeryWarm", 28.f}, {"Temp_highControl_Hot", 30.f}, {"Temp_highControl_VeryHot", 35.f}};
constexpr int kFilterCount = sizeof(kFilters) / sizeof(kFilters[0]);
constexpr const Filter& kFreezing = kFilters[0];
constexpr const Filter& kVeryHot = kFilters[kFilterCount - 1];

inline bool sensible(float degrees) { return std::isfinite(degrees) && degrees > -60.f && degrees < 70.f; }
inline float mixed(float base, float filter, float strength) { return base + (filter - base) * std::clamp(strength, 0.f, 1.f); }

struct Pick {
    int filter = -1;       // place in kFilters, -1: none is needed, or none helps
    float strength = 0.f;  // 0 to 1
    float degrees = 0.f;   // what comes out
};
// The nearest filter that lies at the wanted degrees or beyond them, as strong as it takes: the picture gets the tint that belongs to them.
inline Pick pickFor(float want, float base) {
    Pick p;
    p.degrees = base;
    if (!sensible(want) || !sensible(base) || std::fabs(want - base) < 0.25f) return p;
    const bool colder = want < base;
    for (int k = 0; k < kFilterCount; ++k) {
        const int i = colder ? kFilterCount - 1 - k : k;  // from the weather's degrees outwards
        const float f = kFilters[i].degrees;
        if (colder ? f >= base : f <= base) continue;     // on the other side
        p.filter = i;                                     // the farthest one stays when none reaches it
        if (colder ? f <= want : f >= want) break;
    }
    if (p.filter < 0) return p;
    p.strength = std::clamp((want - base) / (kFilters[p.filter].degrees - base), 0.f, 1.f);
    p.degrees = mixed(base, kFilters[p.filter].degrees, p.strength);
    return p;
}

// How much of the game's snow cover is drawn at these degrees, by its own two numbers (0x143A0796B). Worked out anew in every picture.
inline float snowShare(float degrees, float noneAbove = 4.f, float allBelow = 2.5f) { return std::clamp((noneAbove - degrees) / (noneAbove - allBelow), 0.f, 1.f); }

// There is one slot for a filter in the game, and everybody uses it. It is only taken when it is empty, and only emptied while the number in it is ours.
class Loan {
public:
    enum State { none, learning, ours, lost };
    static bool may(int number) { return number == -1; }
    void asked(int before, uint64_t now) { on_ = open_ = true, before_ = before, until_ = now + 1000; }  // a filter was sent; `before` stood there
    State look(int number, uint64_t now) {
        if (!on_) return none;
        if (open_) {
            if (number >= 0 && number != before_) number_ = number, open_ = false;
            else if (now < until_) return learning;
            else return open_ = false, lost;  // the game did not take it
        }
        return number_ >= 0 && number == number_ ? ours : lost;
    }
    bool giveBack(int number) {  // true: empty the slot. Once
        const bool fresh = open_ && number >= 0 && number != before_;  // sent, and stopped before anybody looked
        const bool mine = on_ && (fresh || (number_ >= 0 && number == number_));
        *this = {};
        return mine;
    }
private:
    bool on_ = false, open_ = false;
    int before_ = -1, number_ = -1;
    uint64_t until_ = 0;
};

struct Seen { float start, cold, half, hot, end; };  // the measured degrees; one that was not measured is no number
struct Verdict {
    const char* answer = "open";  // yes, no, open
    const char* why = "";
    float share = -1.f;           // where the half strength lies between start and cold, 0 to 1
};
inline Verdict judge(const Seen& s) {
    Verdict v;
    if (!sensible(s.start) || !sensible(s.cold)) return v.why = "the air was not measured", v;
    if (sensible(s.half) && std::fabs(s.start - s.cold) > 5.f) v.share = (s.start - s.half) / (s.start - s.cold);
    if (std::fabs(s.cold - s.start) < 1.f) return v.answer = "no", v.why = "the filter does not move the degrees", v;
    if (std::fabs(s.cold - kFreezing.degrees) > 2.f) return v.why = "the degrees moved, but not to those of the filter", v;
    if (!sensible(s.end)) return v.why = "the way back was not measured", v;
    if (std::fabs(s.end - s.start) > 1.5f) return v.why = "the degrees did not come back", v;
    if (!sensible(s.hot) || std::fabs(s.hot - kVeryHot.degrees) > 2.f) return v.why = "cold works, heat does not or was not measured", v;
    return v.answer = "yes", v.why = "the filter sets the degrees, and they come back", v;
}

}  // namespace vinco::air
