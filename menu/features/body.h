// Another body, and the shape of yours: who you are, the body you borrow while your own person waits hidden, the 36 controls of a
// body's shape. Script thread only. The rows stay in the menu: they call these functions.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include "../../sdk/vinco/values.h"
#include "small.h"

namespace vinco::body {

// ---- Who you are ------------------------------------------------------------------------------------------------------
int who(uint64_t now);  // 0 Jason, 1 Lucia, -1 anybody else or a borrowed body; kept for two seconds a person

// ---- The body you borrow ----------------------------------------------------------------------------------------------
// You move into a new person; your own waits hidden 25 m below you. The save, the missions and the phone know only Jason and Lucia.
enum class Phase { self, going, borrowed, returning };
struct Options {
    bool byItself = true;    // back after the borrowed body died or was arrested
    bool gameFlags = false;  // hand the game's own switch flags to the native instead of ours
};
Phase phase();
bool changing();          // on the way there or back
bool borrowed();          // your own person is hidden, also on the way back
const Ped& ownPerson();   // the hidden one; none while you are yourself. The reference stays good for ever
Ped onTheWay();           // the person made for you who does not have the control yet
// After a reload in a borrowed body: `own` is the person the menu before had hidden. False: you are not there yet.
bool takeUp(const Ped& own, uint64_t now);
// Each answer that changed something has a text for the player.
Answer become(uint64_t model, const char* why, uint64_t now);  // waits for the person without holding the game up: tick goes on with it
Answer back(const Options& options, uint64_t now);  // while nobody is there (a load): as soon as you are
Answer tick(const Options& options, uint64_t now);  // each tick, whatever the menu's switches say. done: a change has ended well
void remove(Ped person);  // deletes somebody; never you nor your hidden person

// The character replacer: three tries in a row that fail make it rest for a minute. A try counts when its end is known.
class Tries {  // pure
public:
    static constexpr int kMost = 3;
    static constexpr uint64_t kRest = 60000;  // ms
    void begun(const Answer& a, uint64_t now) { a.ok() ? void(running_ = true) : lost(now); }  // the answer of become
    void seen(const Answer& a, bool changing, uint64_t now) {                                  // the answer of each tick
        if (a.outcome == Outcome::done) *this = Tries{};
        else if (running_ && !changing) a.outcome == Outcome::nothing ? void(running_ = false) : lost(now);  // nothing: called off
    }
    bool resting(uint64_t now) const { return now < until_; }

private:
    void lost(uint64_t now) {
        running_ = false;
        if (++lost_ >= kMost) lost_ = 0, until_ = now + kRest;
    }
    bool running_ = false;
    int lost_ = 0;
    uint64_t until_ = 0;
};

// ---- The shape --------------------------------------------------------------------------------------------------------
namespace shape {

constexpr int kControls = 36, kRegions = 6;
enum Kind { kForm, kFat, kMuscle };
struct Control {
    uint32_t more, less;  // the game's ids; less is 0 where there is none
    int group;            // 0 chest, 1 belly and waist, 2 hips and seat, 3 legs, 4 arms and shoulders, 5 back and neck
    int kind;
    const char* name;
};
extern const Control kList[kControls];  // the controls of a group stand together
constexpr int kStepPct[] = {-50, -25, 0, 25, 50, 75, 100};  // the steps of the rows
constexpr int kSteps = 7, kOwnStep = 2;
constexpr int kLowest = -50, kHighest = 100, kStep = 5;     // of a single value, per cent
constexpr float kMin = -0.5f, kMax = 1.5f;                  // what is written stays between these
int find(uint32_t id);                                      // the control with this id, more or less; -1: none

struct Rows {  // places in kStepPct
    int fat = kOwnStep, muscle = kOwnStep, group[kRegions] = {kOwnStep, kOwnStep, kOwnStep, kOwnStep, kOwnStep, kOwnStep};
};
int wished(const Rows& rows, int single, int control);  // pure: region + overall fat or muscle + the single value, -100 to 100 per cent
struct Pair {
    float more = 0.f, less = 0.f;
};
Pair aimed(Pair own, bool hasLess, int percent);  // pure: what both ids get. 0 per cent: their own, untouched

// A value that somebody else sets back again and again belongs to an animation: it is left to the game for this session.
class Fights {  // pure
public:
    static constexpr int kPlaces = kControls * 2, kMost = 45;
    static constexpr uint64_t kSpan = 3000;  // ms
    bool again(int place, uint64_t now);     // written once more; true: from now on it is left alone
    bool left(int place) const { return left_[place]; }
    int count() const { return count_; }     // how many are left alone

private:
    struct {
        uint64_t since = 0;
        int times = 0;
    } seen_[kPlaces];
    bool left_[kPlaces] = {};
    int count_ = 0;
};
class Rest {  // pure: never more than 5 % of the time
public:
    void after(double spentMs, double nowMs) { until_ = nowMs + std::clamp(spentMs * 20.0, 0.0, 500.0); }
    bool over(double nowMs) const { return nowMs >= until_; }

private:
    double until_ = 0.0;
};

bool usable();                 // the build is known, the three functions are as expected, nothing faulted
const std::string& whyNot();   // the reason, for "Body shape: locked - ..."

// What the body of somebody has now. The value of control i is at 2 * i, that of its "less" at 2 * i + 1.
struct Values {
    bool has[Fights::kPlaces] = {};
    float value[Fights::kPlaces] = {};
    int count = 0;
};
bool read(const Ped& person, Values& out);  // false: it has no such controls, or they cannot be read now

// The shape of one person: remembers its own values, where they lie, and what was written.
class Shape {
public:
    static constexpr int kNone = -1;
    // One pass with the wishes in per cent. How many values are held now; kNone: this person has no such controls, or they cannot be read.
    int pass(const Ped& person, const int (&percent)[kControls], uint64_t now, Fights& fights);
    bool holds() const { return holding_ > 0; }  // something of this person is still changed
    const Ped& person() const { return person_; }
    int found() const { return found_; }         // how many of its values the person has

private:
    Ped person_{};
    uint64_t store_ = 0, list_ = 0, lookAgain_ = 0, tryAgain_ = 0;
    uint32_t size_ = 0;
    int unreadable_ = 0, found_ = 0, holding_ = 0;  // unreadable_: rounds in a row
    int place_[Fights::kPlaces] = {};   // of the value in the store, -1: not there
    bool known_[Fights::kPlaces] = {};  // own_ is filled
    bool held_[Fights::kPlaces] = {};   // changed by us: put_ is what was written last
    float own_[Fights::kPlaces] = {}, put_[Fights::kPlaces] = {};
};

// ---- Your own shape: the rows and the single values of the character editor ---
// The single values are kept in VINCO_Body.ini beside the menu, by the id of the control.
int (&single())[kControls];             // per cent; what is written here directly counts, but never gets into the file
uint64_t& singleChanged();              // when something was changed that has to be kept; 0: nothing
void setSingle(int control, int percent);
void keepSingle(uint64_t now);          // each tick: reads the file once, writes it a second after the last change
void tick(const Rows& rows, uint64_t now, bool force = false);  // Jason and Lucia only; force: without the rest
int leftToGame();                       // how many values were given up

}  // namespace shape

void startAnew();  // for tests

}  // namespace vinco::body
