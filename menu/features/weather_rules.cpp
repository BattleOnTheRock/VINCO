#include "weather_rules.h"
#include <algorithm>
#include <cmath>

namespace vinco::weather {

const char* const kRankNames[kRanks] = {"Early winter", "Late winter", "Early spring", "Late spring", "Early summer", "Late summer", "Early autumn", "Late autumn"};

int64_t clockOf(int64_t epoch, int32_t dayShift, float dayPart) {
    if (epoch <= 0 || !std::isfinite(dayPart) || std::fabs(dayPart) > 1e6f) return -1;
    const int64_t clock = epoch + dayShift * kDay + static_cast<int64_t>(static_cast<double>(dayPart) * static_cast<double>(kDay));
    return clock > 0 ? clock : -1;
}
bool holdIsWrong(int32_t holdUntil, int64_t clock) { return holdUntil != 0 && clock >= 0 && (holdUntil < clock || holdUntil - clock > kDay); }

// ---- The care ---------------------------------------------------------------------------------------------------------
void Care::begin(uint64_t now) {
    readyAt_ = now + kSettle, asked_ = -1, lastClock_ = -1, freeSince_ = 0;
    forget();
}
void Care::note(bool mission, bool loading, uint64_t now) {
    if (!noted_) noted_ = true, loadEnd_ = now;  // the menu begins behind a load
    if (inMission_ && !mission) missionEnd_ = now, missionLately_ = true;
    if (loading_ && !loading) loadEnd_ = now, missionLately_ = false;  // what was before the load does not count any more
    if (loading) asked_ = -1;
    if (mission || loading) forget();
    inMission_ = mission, loading_ = loading;
}
Todo Care::step(const Seen& seen, const Rows& rows) {
    Todo todo;
    const uint64_t now = seen.now, passed = std::min<uint64_t>(now - last_, 2000);
    const State& s = seen.state;
    last_ = now;
    const bool clockRuns = s.clock >= 0 && lastClock_ >= 0 && s.clock != lastClock_;
    lastClock_ = s.clock;

    if (asked_ >= 0) {  // read back a second later: it may take the game some frames
        (s.rank() == asked_ ? todo.seasonTaken : todo.seasonRefused) = asked_;
        asked_ = -1;
    }
    if (tried_ && !s.stuck()) todo.freed = true;
    if (s.stuck() && s.sameHold(held_) && tries_ >= kTries && !told_) todo.stays = told_ = true;
    tried_ = false;

    if (now < readyAt_ || seen.resting) return todo;
    if (seen.ours || s.theirs()) {
        running_ = 0;
        return todo;
    }

    const int rank = s.rank();
    const int want = rows.season >= 1 && rows.season <= kRanks ? rows.season - 1 : seen.story > rank ? std::min(seen.story, kRanks - 1) : rank;
    if (want != rank && now >= seasonRest_) {
        while (count_ && now - changes_[0] >= kLately) std::copy(changes_ + 1, changes_ + count_, changes_), --count_;
        if (count_ == kSeasonsLately) {
            seasonRest_ = now + kLately;
            todo.tooOften = true;
        } else if (!count_ || now - changes_[count_ - 1] >= kSeasonGap) {
            changes_[count_++] = now;
            todo.season = asked_ = want;
        }
    }
    todo.clearHold = holdIsWrong(s.holdUntil, s.clock);

    if (!s.stuck()) {  // free. Whoever takes it again at once is not to be fought for ever, so the tries count on for a while
        if (!freeSince_) freeSince_ = now;
        running_ = 0;
        if (now - freeSince_ >= kFreeFor) forget();
        return todo;
    }
    freeSince_ = 0;
    if (!s.sameHold(held_)) held_ = s, forget();
    if (clockRuns) running_ += passed;
    if (!rows.letGo || tries_ >= kTries) return todo;
    todo.why = missionLately_ && now - missionEnd_ < kLately ? Why::mission : now - loadEnd_ < kLately ? Why::load : Why::longAgo;
    if (running_ < (tries_ ? kAgain : waitFor(todo.why))) return todo;
    running_ = 0, ++tries_;
    todo.letGo = tried_ = true;
    return todo;
}

// ---- The look of the rain ---------------------------------------------------------------------------------------------
bool RainLook::own(int number) const { return number >= 0 && std::find(std::begin(own_), std::end(own_), number) != std::end(own_); }
void RainLook::asked(int number, uint64_t now, bool onAlready) {
    if (now > until_) open_ = 0;
    before_ = number, wanted_ = true, until_ = now + kWindow;
    learnUntil_ = onAlready ? now + kFollow : until_;
    open_ = std::min(open_ + 1, 4);
}
bool RainLook::takeBack(int number) {
    wanted_ = false;
    return own(number);
}
bool RainLook::tick(int number, int notThis, uint64_t now) {
    if (!open_) return false;
    if (now > until_) return open_ = 0, false;
    if (number < 0 && own(before_)) before_ = -1;  // ours went: when it comes again, that is a look still under way
    if (number < 0 || number == before_ || number == notThis) return false;
    const bool ours = own(number);
    if (!ours && now > learnUntil_) return false;
    before_ = number, --open_, learnUntil_ = std::min(learnUntil_, now + kFollow);
    if (!ours) {
        std::rotate(std::begin(own_), std::end(own_) - 1, std::end(own_));
        own_[0] = number;
    }
    return !wanted_;
}

}  // namespace vinco::weather
