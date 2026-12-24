// People on command (2026-12-22): the numbers, who holds their hands up in which way, and who is kept at a run. No game calls in here
// (tests/pedtaskstest.cpp). The game's side is ped_tasks.inc.
//
// Read in the game's file, build 1.0.2.1:
//   raised hands  TASK_HANDS_UP of a person of the street plays no clips by itself. It sets the value "HandsUp" (0x7066E9F8) of the person's
//                 animation graph and holds it for as long as the task runs, 20 s at most; the arms are up to the graph. Only a person without
//                 such a graph gets the three clips of the set 0xA680B1E8, which never came into memory in the game on 2026-12-22. So there is
//                 nothing to load and nothing to wait for. The task alone leaves the arms down (run of 2026-12-23, 00:21); with the values
//                 "SurrenderEnabled" (0xAA0F41A2) and "HandsUp" set by the script as well the hands are up beside the shoulders, palms to
//                 the front, and stay there. That is HANDS_VALUE.
//   held at gunpoint  the game's own task for it has the number 0x6A, started by _TASK_INTIMIDATED_2(person, by whom, kind, ...). The kind is
//                 a row of a table with the numbers 0 to 11. Seen in that run: 1, 5, 8 and 10 kneel with the hands out, 0 and 6 sit on the
//                 ground, 2, 4, 7 and 9 stand with the arms half out, 3 and 11 do nothing.
//   a fight       TASK_COMBAT_PED starts the game's answer to a threat, which picks between fighting and running: armed people fight, unarmed
//                 ones run. The fourth value of the native are flags: 2 means fight, whatever they carry, and not to think of running.
//   running away  TASK_FLEE_PED alone lets people walk away (1.6 m/s, measured on 2026-12-22). With the wanted pace at 3 in every frame
//                 they run (7.1 m/s).
//   the status    GET_SCRIPT_TASK_STATUS wants the number of a task, not joaat("SCRIPT_TASK_..."). With a hash the answer is always 7.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vhpeds {
inline constexpr uint32_t kHandsValue = 0x7066E9F8u;      // "HandsUp", what TASK_HANDS_UP itself sets
inline constexpr uint32_t kSurrenderValue = 0xAA0F41A2u;  // "SurrenderEnabled", set by two tasks of the game no native starts
inline constexpr int kValueFlags = 0x8000;                // the fourth value of the native, as the game's own code always gives it
inline constexpr int kKinds = 12;                         // of "held at gunpoint"
inline constexpr int kStandFight = 2;  // the fourth value of TASK_COMBAT_PED
enum TaskNumber : int { T_COMBAT = 0x15, T_COWER = 0x1C, T_FLEE = 0x37, T_HANDS_UP = 0x61, T_INTIMIDATED = 0x6A, T_STAND_STILL = 0xB4, T_SCENARIO = 0xB6, T_FACE = 0xBC, T_WANDER = 0xFC };

// How hands go up: chosen from the run of the part "hands" on 2026-12-23.
enum HandsWay : int {
    HANDS_TASK,         // TASK_HANDS_UP and nothing else
    HANDS_VALUE,        // the task, and the two values set from the side of the scripts
    HANDS_INTIMIDATED,  // held at gunpoint, in the kind kHandsKind; the task when the game does not start that
};
inline constexpr HandsWay kHandsWay = HANDS_VALUE;
inline constexpr int kHandsKind = 0;

// Who holds their hands up in one of the two ways that leave something behind, so that it is taken back: the value, or a task without an end.
template <class Who> class Raised {
public:
    static constexpr uint64_t kStart = 700;       // the task may need a moment to begin
    static constexpr uint64_t kEndless = 600000;  // "until told otherwise": ten minutes
    static constexpr int kGame = 20000;           // the task itself stops here; a longer order is given to it as "for good" and ended by tick()
    static constexpr size_t kMost = 32;
    struct One {
        Who who{};
        HandsWay way = HANDS_TASK;
        Who towards{};
        uint64_t since = 0, until = 0;
        bool ran = false;
        int left(uint64_t now) const { return now < until ? static_cast<int>(until - now) : 0; }
    };
    // over(one): somebody had to leave the full list.
    template <class Over> void add(const Who& w, HandsWay way, const Who& towards, int ms, uint64_t now, Over over) {
        drop(w, over);
        if (all_.size() >= kMost) { const One o = all_.front(); all_.erase(all_.begin()); over(o); }
        all_.push_back({w, way, towards, now, now + (ms < 0 ? kEndless : static_cast<uint64_t>(ms)), false});
    }
    template <class Over> void drop(const Who& w, Over over) {
        for (size_t i = all_.size(); i-- > 0;)
            if (all_[i].who == w) { const One o = all_[i]; all_.erase(all_.begin() + static_cast<std::ptrdiff_t>(i)); over(o); }
    }
    // runs(one): their task runs. over(one): it is over, by the clock or because the task ended; one.ran is false when it never began.
    template <class Runs, class Over> void tick(uint64_t now, Runs runs, Over over) {
        std::vector<One> done;
        for (size_t i = 0; i < all_.size();) {
            One& o = all_[i];
            const bool on = runs(o);
            o.ran |= on;
            if (now < o.until && (on || (!o.ran && now - o.since < kStart))) { ++i; continue; }
            done.push_back(o);
            all_.erase(all_.begin() + static_cast<std::ptrdiff_t>(i));
        }
        for (const One& o : done) over(o);
    }
    size_t count() const { return all_.size(); }

private:
    std::vector<One> all_;
};

// Who runs away and is kept at a run until they are told something else, have stopped running away or a minute has passed.
template <class Who> class Runners {
public:
    static constexpr uint64_t kStart = 1500;  // the task may need a moment to begin
    static constexpr uint64_t kLongest = 60000;
    static constexpr size_t kMost = 40;

    void add(const Who& w, uint64_t now) {
        drop(w);
        if (all_.size() >= kMost) all_.erase(all_.begin());
        all_.push_back({w, now});
    }
    void drop(const Who& w) {
        for (size_t i = all_.size(); i-- > 0;)
            if (all_[i].who == w) all_.erase(all_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    // flees(who): they are there and still run away. hurry(who): the pace, once a frame.
    template <class Flees, class Hurry> void tick(uint64_t now, Flees flees, Hurry hurry) {
        for (size_t i = 0; i < all_.size();) {
            const bool on = flees(all_[i].who);
            if (now - all_[i].since > kLongest || (!on && now - all_[i].since > kStart)) { all_.erase(all_.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
            if (on) hurry(all_[i].who);
            ++i;
        }
    }
    size_t count() const { return all_.size(); }
    void clear() { all_.clear(); }

private:
    struct One { Who who{}; uint64_t since = 0; };
    std::vector<One> all_;
};
}  // namespace vhpeds
