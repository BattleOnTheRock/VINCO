// Training: strength, cardio and focus of Jason and Lucia, as the phone's Fitness app shows them (it counts from 1, we from 0).
// Set to a level, shown, or frozen: what the game takes away because nobody trained is put back within a second.
//
// Everything runs on the script thread. The values lie in the memory of the story's script machine (menu/game/story_memory.h); a row that needs
// them may have to wait a second or two for the search. They are part of the save, so the saves are copied once before the first change.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>
#include "small.h"  // Answer

namespace vinco::training {

// ---- What is written there --------------------------------------------------------------------------------------------
enum Skill { kStrength, kCardio, kFocus, kSkills };
constexpr int kPersons = 2;  // 0 Jason, 1 Lucia
constexpr int kTopLevel = 3;
constexpr int kSpecialLevel = 4;  // Lucia's strength only. The game gives it, once: no row sets it, and only "Set low" takes it, which asks first

struct Value {  // focus has no workouts: always 0
    int32_t level = 0, points = 0, workouts = 0;
    friend bool operator==(const Value& a, const Value& b) { return a.level == b.level && a.points == b.points && a.workouts == b.workouts; }
    friend bool operator!=(const Value& a, const Value& b) { return !(a == b); }
};
struct Record {
    uint32_t character;
    int32_t build;  // of the body: 4 for each level of strength and the weight
    int32_t weight, weightPoints;
    float weightChange;
    Value strength, cardio;
    int32_t focusLevel, focusPoints;
    uint32_t stamp;
};
static_assert(sizeof(Record) == 56 && offsetof(Record, strength) == 20 && offsetof(Record, cardio) == 32 && offsetof(Record, focusLevel) == 44 && offsetof(Record, stamp) == 52,
              "as the game writes it");

// ---- Rules without the game -------------------------------------------------------------------------------------------
constexpr int highest(int person, int skill) { return person == 1 && skill == kStrength ? kSpecialLevel : kTopLevel; }
bool within(int person, int skill, const Value& value);   // the points have no limit we know; more than a million is no value
bool within(int person, const Record& record);
Value valueOf(const Record& record, int skill);
constexpr int buildFor(int level, int weight) { return 4 * level + weight < 16 ? 4 * level + weight : 16; }
constexpr int musclesFor(int person, int level) {
    constexpr int kByLevel[] = {40, 60, 80, 90, 100};
    return person == 0 && level == kTopLevel ? 100 : kByLevel[level < 0 ? 0 : level > kSpecialLevel ? kSpecialLevel : level];
}
constexpr int rewarded(int now, int levels) {  // health or stamina after so many levels more or less
    const int then = now + 10 * levels;
    return then < 1 ? 1 : then > 1000 ? 1000 : then;
}

// What is frozen, and its file: who.skill=level,points,workouts. A line that is none or lies outside the limits is left out.
struct Frozen {
    struct One {
        bool on = false;
        Value value;
    };
    std::array<std::array<One, kSkills>, kPersons> of;
    bool any(int person) const;
};
Frozen readFrozen(std::string_view text);
std::string writeFrozen(const Frozen& frozen);

// How often a level is put back: when something takes it away again and again, it is left alone for a minute. Each time health or
// stamina would follow, and two that pull at the same value must not climb to the end of the scale.
class Patience {
public:
    bool may(uint64_t now) const { return now >= restUntil_; }
    bool enough(uint64_t now);    // asked before the next one. true: it was put back three times within a minute, now it rests
    void putBack(uint64_t now);   // it was written; one that could not be written does not count

private:
    uint64_t first_ = 0, restUntil_ = 0;
    int tries_ = 0;
};

// What changed by itself: a level that came or went, a workout the game counted. Not told: points alone, which tick while you run, and what
// a row, a freeze or a test has written.
struct Gained {
    int person, skill;
    Value was, is;
};
struct Told { std::string title, text; float progress = 0.f, before = -1.f; };  // English; progress and before: 0 to 1 of the levels
Told words(const Gained& gained);
class Watch {
public:
    void look(int person, const Record* now, std::vector<Gained>& out);  // null: cannot be read, what was known counts no more
    void forget();
    void ours(int person, int skill, const Value& now);                  // written by us: nothing to tell

private:
    struct Known { bool there = false; Record last{}; } known_[kPersons];
};

// ---- The rows ---------------------------------------------------------------------------------------------------------
struct Rows {
    int who = 0;           // starts on whoever you play; never saved with the other choices of the menu
    int skill = 0;         // 0 all three, then 1 + Skill
    int level = kTopLevel; // "Level": what "Set this level" writes
    bool frozen = false;   // "Freeze training": all that is chosen is frozen
};
Rows& rows();
int who();                         // the person chosen
std::vector<std::string> names();
void refresh(uint64_t now);        // another person or skill was chosen: the switch shows what is frozen there
void followYou();                  // `who` stands on whoever you play again, from the next tick on
std::string lowQuestion();         // what "Set low" asks: whose, which skills, what goes with it

// `waiting`: the values are being looked for; what came of it is told as a notification then.
// 0 to 3, of the chosen person and skills; the progress in it becomes 0. `special`: Lucia's fifth level of strength may go with it.
Answer setLevel(int level, uint64_t now, bool special = false);
Answer freeze(bool on, uint64_t now);      // off also takes back a freeze that still waits for the values
Answer whenFound(int person, std::function<void()> then, uint64_t now);  // runs it at once or as soon as the values are there
void watch(bool on);                       // look once a second how the one you play has trained; costs a search after each load
std::vector<Gained> gained();              // since the last question
std::string text(int person);              // "Jason: strength 4 (frozen) . cardio 2 . focus 1", counted from 1

// ---- For tests, in the game too ---------------------------------------------------------------------------------------
// read() and setOne() of a person who is not known (any more) make the tick look for them, as long as somebody goes on asking.
bool read(int person, Record& out);        // the record as it is now; false: not known, or not to be read
int bodyValue(int person, int attribute);  // 29 muscles, 30 health, 31 stamina: as the game has them, -1: cannot be read
Answer setOne(int person, int skill, const Value& value);  // exactly this one, now or not at all; frozen values stay as they are
// A test says in the same tick in which it changes a level: it was `was`, and the test makes `changed` of it. From then on a load is noticed,
// a loading screen, another body of yours without a switch of characters, or another value after the ticks stood still
// (a few points more are yours). It ends what was
// lent, the clicks that still wait for it and, with `freezes`, the test's own freeze of that value.
void lend(int person, int skill, const Value& was, int changed, bool freezes = false);
bool lent(int person, int skill);          // false after a load: what is there now is not the test's
// It goes back as soon as that can be done, by itself, also after the test has ended. Nothing lent (any more): nothing happens.
// The person's clicks that still wait are the test's and are dropped. Another level there by now ends it: then it is not ours.
void giveBack(int person, int skill);
int statistic(int person, int skill);       // the level as the game's own statistics have it, only read; -1: not there
bool off();                                // the game's code faulted: nothing is written any more in this session
bool givingBack();                         // it was asked for, and something has not gone back yet
Frozen frozenNow();
void tick(uint64_t now);
void startAnew();

}  // namespace vinco::training
