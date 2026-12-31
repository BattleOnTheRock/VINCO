// When the game is silent behind our launch screen and loading page (2026-12-22, asked for by a player). Only decisions: no
// Windows and no sound in here. menu/launch_sound_win.h asks Windows for the game's sound sessions, does what comes out of
// step() and nothing else; tests/escmenutest.cpp plays every way out through it.
//
// Windows keeps "muted" for a program, also after it has ended. So the one thing that must never happen is that the game
// stays silent:
//   - only sessions that were loud are muted, and only those are switched on again; one the player had muted stays muted. After a
//     run that ended while it was muted nobody can tell the two apart any more: then all of the game's are switched on;
//   - a marker file with their names is written before the first one is muted, and goes when all are loud again. A start that
//     finds it switches those on first, also with the row off;
//   - nobody has to say "loud again": the pages say "still here" every round, and when that stops for five seconds, for
//     whatever reason, the sound comes back. Leaving a page says it at once;
//   - after ten minutes of one page it comes back in any case, and when the game's window goes.
// What somebody else switches meanwhile (the game layer when the window loses the focus, the player in Windows' mixer) is
// left alone, but for one case: loud again within two seconds of the window coming back to the front was the layer.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace vhquiet {
enum Page { NONE, LAUNCH, COVER };  // what is over the game
constexpr uint64_t kStillHere = 5000, kMost = 600000, kFocus = 2000, kLoudFor = 60000;
constexpr int kAgain = 3;

struct Session {
    std::string id;    // this one session
    std::string name;  // the same in the next run of the game: Windows keeps the mute under it
    bool muted = false;
};
struct Signs {
    uint64_t now = 0;
    bool on = true;        // the row "Silent while loading"
    int page = NONE;       // the last thing a page said
    uint64_t saidAt = 0;   // and when
    bool front = true;     // the game is the window in front
    bool window = true;    // it has a window (false only once it had one)
    bool stop = false;     // the plugin goes
};
struct Do {
    std::vector<std::string> loud, quiet;  // sessions (id) to switch on, then those to mute
    bool mark = false;                     // write the marker with names() first; if that fails nothing may be muted
    bool unmark = false;                   // everything is loud again: the marker goes
};
struct Quiet {
    std::string why;  // it became loud again
    // Names of the marker file that lay there at the start.
    void left(const std::vector<std::string>& names) { left_.insert(names.begin(), names.end()), marked_ = marked_ || !names.empty(); }
    bool wants(const Signs& s) const {
        return s.on && !s.stop && s.window && s.page != NONE && s.now - std::min(s.now, s.saidAt) <= kStillHere && !(page_ == s.page && s.now - since_ > kMost);
    }
    bool pending() const { return !ours_.empty() || !left_.empty() || marked_; }  // there is still something to put right
    bool onlyLeft() const { return ours_.empty() && !left_.empty(); }              // ... but nothing of this run
    size_t count() const { return ours_.size(); }
    std::vector<std::string> names() const {  // what belongs into the marker
        std::set<std::string> all = left_;
        for (const auto& o : ours_) all.insert(o.second);
        return {all.begin(), all.end()};
    }

    Do step(const Signs& s, const std::vector<Session>& sessions) {
        Do out;
        if (s.page != page_) page_ = s.page, since_ = s.now;
        if (s.front && !front_) focusAt_ = s.now;
        front_ = s.front;
        if (wants(s)) {
            why.clear();
            for (const Session& x : sessions) {
                if (ours_.count(x.id)) {
                    if (x.muted) continue;
                    // Somebody made it loud. The layer, when the window came back to the front? Then once more; else it is let be.
                    if (!(focusAt_ && s.now - focusAt_ <= kFocus && tries_[x.id] < kAgain)) {
                        ours_.erase(x.id), theirs_.insert(x.id), let_.insert(x.id);
                        continue;
                    }
                    ++tries_[x.id];
                } else if (theirs_.count(x.id)) {
                    if (x.muted || let_.count(x.id)) continue;
                    theirs_.erase(x.id);  // it was muted by somebody and is loud now: like a new one
                } else if (x.muted) {
                    // Muted before we came: the player's own wish, and left alone. But not if it carries a name we muted, in this
                    // run or in the last: Windows gave it our mute, so it is ours to switch on again.
                    // After a run that ended while we had muted it, that is true of every muted one: Windows may keep the mute under another name (another output).
                    if (!left_.empty() || ourName(x.name)) ours_[x.id] = x.name;
                    else theirs_.insert(x.id);
                    continue;
                }
                ours_[x.id] = x.name;
                out.quiet.push_back(x.id);
            }
            // left_ stays while the page is up: the game opens more sessions, and each may come muted
            quietSince_ = 0;
            out.mark = !out.quiet.empty();
            marked_ = marked_ || out.mark || !ours_.empty();
        } else {
            if (!ours_.empty() && why.empty())
                why = s.stop ? "the menu is unloaded" : !s.on ? "the row was switched off" : !s.window ? "the game's window has gone" : s.page == NONE ? "the page has gone"
                      : s.now - std::min(s.now, s.saidAt) > kStillHere ? "the page does not answer" : "the limit";
            // Switched on, and off the list only when it was read back as loud. One that is not there stays on the list, unless
            // another session has its name: Windows keeps the mute under that.
            const std::map<std::string, std::string> before = ours_;
            for (const auto& o : before) {
                bool there = false, muted = false;
                for (const Session& x : sessions)
                    if (x.id == o.first || (x.name == o.second && !here(sessions, o.first))) there = true, muted = muted || x.muted, x.muted ? want(out.loud, x.id) : void();
                if (there && !muted) ours_.erase(o.first);
            }
            // The last run ended while it was muted: every session of the game is switched on, whatever its name. The name in the marker was that of one
            // output, and on another one the game stayed silent until the player went into Windows' mixer (2026-12-29). Over when all have been loud for a while.
            if (!left_.empty()) {
                bool muted = false;
                for (const Session& x : sessions)
                    if (x.muted) muted = true, want(out.loud, x.id);
                if (!muted && s.stop) left_.clear();  // nobody looks any longer, and what there is can be heard
                else if (muted || sessions.empty()) quietSince_ = 0;
                else if (!quietSince_) quietSince_ = s.now ? s.now : 1;
                else if (s.now - quietSince_ >= kLoudFor) left_.clear();
            } else quietSince_ = 0;
            theirs_.clear(), let_.clear(), tries_.clear();
        }
        if (marked_ && ours_.empty() && left_.empty()) out.unmark = true, marked_ = false;
        return out;
    }
    // The marker could not be written: what step() wanted to mute stays loud.
    void notMuted(const std::vector<std::string>& ids) {
        for (const auto& id : ids) ours_.erase(id), theirs_.insert(id), let_.insert(id);
        if (ours_.empty() && left_.empty()) marked_ = false;
    }

private:
    int page_ = NONE;
    bool front_ = true, marked_ = false;
    uint64_t since_ = 0, focusAt_ = 0, quietSince_ = 0;
    std::set<std::string> left_;               // names from the marker of the last run
    std::map<std::string, std::string> ours_;  // id and name of those we muted
    std::set<std::string> theirs_, let_;       // not ours: muted by somebody; let_: made loud by somebody, never again
    std::map<std::string, int> tries_;
    static bool here(const std::vector<Session>& all, const std::string& id) {
        return std::any_of(all.begin(), all.end(), [&](const Session& x) { return x.id == id; });
    }
    bool ourName(const std::string& name) const {
        return std::any_of(ours_.begin(), ours_.end(), [&](const auto& o) { return o.second == name; });
    }
    static void want(std::vector<std::string>& list, const std::string& id) {
        if (std::find(list.begin(), list.end(), id) == list.end()) list.push_back(id);
    }
};
}  // namespace vhquiet
