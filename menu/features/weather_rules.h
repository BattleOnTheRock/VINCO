// The care for the game's weather: what is to be done, once a second, decided without the game. And which screen look is the rain's.
// Pure: gets the clock and what was read handed in. weather_care.cpp reads and carries out.
#pragma once
#include <cstdint>

namespace vinco::weather {

struct Rows {         // the switches of the menu
    bool on = false;
    bool letGo = true;    // "Let go of stuck weather"
    bool timed = true;    // "Timed weather ends properly"
    int season = 0;       // 0 follow the story, 1..8 = rank + 1
};

// A rank counts through the year: season * 2 + part, 0 early winter ... 7 late autumn.
constexpr int kRanks = 8;
extern const char* const kRankNames[kRanks];

struct State {  // the game's weather as it stands; kinds are numbers of its own list, -1 none
    int32_t forced = -1, overridden = -1;  // two ways to hold a weather
    bool frozen = false;                   // the cycle stands still
    int32_t scripted = -1;                 // a script has the weather
    int32_t timed = -1;                    // set for a time ...
    bool stayAfter = false;                // ... to be kept afterwards
    bool releasing = false;                // ... and just ending
    int32_t holdUntil = 0;                 // no change before this time of the game's clock, seconds; 0 none
    int64_t clock = -1;                    // the clock that is compared with it; -1 not known
    int season = 0, part = 0;              // 0..3 from winter, 0 early 1 late
    int rank() const { return season * 2 + part; }
    bool theirs() const { return scripted >= 0 || timed >= 0 || releasing; }
    bool stuck() const { return forced >= 0 || overridden >= 0 || frozen; }
    bool sameHold(const State& o) const { return forced == o.forced && overridden == o.overridden && frozen == o.frozen; }
};

constexpr int64_t kDay = 86400;
// Seconds of the clock that "hold until" is measured with: the date of the game and what was added to it.
int64_t clockOf(int64_t epoch, int32_t dayShift, float dayPart);  // -1: not known
bool holdIsWrong(int32_t holdUntil, int64_t clock);               // over already, or more than a day ahead

enum class Why { mission, load, longAgo };  // how long the weather has been left alone before it is let go
constexpr uint64_t kSettle = 5000;       // ms after switching on before anything is done
constexpr uint64_t kLately = 600000;     // "lately" for a mission, a load and the changes of season
constexpr uint64_t kSeasonGap = 10000;   // between two changes of season
constexpr uint64_t kAgain = 10000;       // before the second and third try to let a weather go
constexpr uint64_t kFreeFor = 60000;     // free for this long: the same hold counts as a new one
constexpr uint64_t waitFor(Why why) { return why == Why::mission ? 20000 : why == Why::load ? 30000 : 180000; }
constexpr int kSeasonsLately = 8, kTries = 3;

struct Seen {
    uint64_t now = 0;
    bool resting = false;  // the screen is dark, characters are switched, a mission, an activity, a scene: hands off
    bool ours = false;     // the menu has set a weather or holds one
    int story = -1;        // rank of the story, -1 not known
    State state;
};
struct Todo {
    int season = -1;         // this rank
    bool clearHold = false;
    bool letGo = false;
    Why why = Why::longAgo;
    // what became of the last ones, each told once
    int seasonTaken = -1, seasonRefused = -1;
    bool freed = false;      // the weather goes its way again
    bool stays = false;      // tried three times: left alone until something else holds it
    bool tooOften = false;   // the season does not keep: ten minutes of rest
};

class Care {
public:
    void begin(uint64_t now);  // the switch went on
    // Each second, also while the switch is off: when a mission or a load ended decides how soon a weather counts as left behind.
    void note(bool mission, bool loading, uint64_t now);
    Todo step(const Seen& seen, const Rows& rows);
private:
    void forget() { tries_ = 0, running_ = 0, tried_ = told_ = false; }
    uint64_t readyAt_ = 0, last_ = 0;
    bool noted_ = false, inMission_ = false, loading_ = false, missionLately_ = false;
    uint64_t missionEnd_ = 0, loadEnd_ = 0;
    // season
    int asked_ = -1, count_ = 0;
    uint64_t changes_[kSeasonsLately] = {}, seasonRest_ = 0;
    // stuck weather
    State held_;
    int64_t lastClock_ = -1;
    uint64_t running_ = 0, freeSince_ = 0;  // ms it has stood like this while the game's clock ran
    int tries_ = 0;
    bool tried_ = false, told_ = false;
};

// The rain is a look of the screen, as the vision filters are: only one can be on. The game tells its number some frames after it was
// asked for; the look may only be taken off by its number, or somebody else's goes with it. Of several asked for quickly it may show
// only the last, so once one was seen the others have half a second to follow. A number that comes later is somebody else's.
class RainLook {
public:
    void asked(int number, uint64_t now, bool onAlready = false);  // a look was sent; `number` was on before. onAlready: that one's
    bool takeBack(int number);                    // true: clear the look that is on now
    bool tick(int number, int notThis, uint64_t now);  // the same; notThis: the night vision's
    bool waiting() const { return open_ > 0; }          // tick has something to look for
    bool learning(uint64_t now) const { return open_ > 0 && now <= learnUntil_; }  // a number not seen before would be ours
    bool own(int number) const;
private:
    static constexpr uint64_t kWindow = 4000, kFollow = 500;
    int own_[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
    int before_ = -1, open_ = 0;  // sent and not seen yet
    bool wanted_ = false;
    uint64_t until_ = 0, learnUntil_ = 0;
};

}  // namespace vinco::weather
