// Your own radio station, the source "What plays on this PC": what is decided about a program that plays music beside the game, and never
// how Windows is asked (features/radio_apps.cpp does that). tests/radiotest.cpp plays it through with a stand-in for Windows.
//
// The program was started by you and stays yours. It is only told what the media keys of a keyboard tell it, and its slider in Windows'
// volume mixer is turned down for a while and given back exactly.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "radio_core.h"

namespace vinco::radio {

struct App {
    std::string id;         // what Windows calls it
    std::string name;       // what a person calls it
    bool plays = false, canNext = false, canBack = false, canPause = false;
    bool current = false;   // the one Windows' own media keys would reach
};
enum class Press { play, pause, next, back };
struct System {  // Windows, or a stand-in
    virtual ~System() = default;
    virtual bool apps(std::vector<App>& out) = 0;                          // false: Windows does not answer
    virtual void song(const std::string& id, std::string& artist, std::string& title) = 0;
    virtual bool press(const std::string& id, Press what) = 0;
    virtual std::vector<Slider> sliders(const std::string& id) = 0;        // all there are; mine: those of this program
    virtual void set(std::size_t slider, float level) = 0;                 // one of the list just given
    virtual bool note(const std::vector<std::string>& lines) = 0;          // on the disk before this comes back; none: the note goes
};
struct AppsWish {
    std::string id;   // empty: the one Windows takes for the current one
    Share share;
    bool on = true;   // false: everything is given back, and it ends
    bool hurry = false;  // at once, not softly: the menu goes
};
struct AppsNow {
    bool answers = false;  // Windows knows the interface
    std::vector<App> apps;
    std::string id, name, artist, title;
    bool plays = false, waits = false;  // waits: we paused it for a break
    int sliders = 0;       // of this program, that follow the game
    uint32_t list = 0;     // counts how often APPS became another list
};

class Watcher {
public:
    explicit Watcher(System& s, const std::vector<std::string>& left = {}) : s_(s), noted_(left) { volumes_.left(left), marked_ = !left.empty(); }
    AppsNow now;
    void press(Press p) { if (presses_.size() < 8) presses_.push_back(p); }
    void toggle() { toggle_ = !toggle_; }
    // One round. The answer: how many ms until the next one.
    unsigned round(const AppsWish& w, uint64_t t) {
        const bool moving = volumes(w, t);
        if (w.on && (t >= look_ || !presses_.empty() || toggle_ || w.share.pause != paused_ || w.id != asked_)) {
            const bool pressed = players(w);
            look_ = t + (pressed ? 250 : 1000);
        } else if (!w.on) players(w);
        return moving ? 50 : 250;
    }
    bool done() const { return !volumes_.pending() && !marked_ && !paused_; }  // nothing of ours is left anywhere

private:
    bool volumes(const AppsWish& w, uint64_t t) {
        const float part = w.on ? w.share.part : 1.f;
        if (part >= 1.f && !volumes_.pending() && !marked_ && (counted_ || !w.on)) return false;  // nothing to do, and nothing is asked
        if (part == part_ && t < slow_) return false;
        part_ = part, counted_ = true;
        const std::vector<Slider> all = s_.sliders(now.id);
        now.sliders = static_cast<int>(std::count_if(all.begin(), all.end(), [](const Slider& x) { return x.mine; }));
        if (volumes_.prepare(all, part)) {
            if (s_.note(volumes_.lines())) volumes_.noted(), marked_ = true, noted_ = volumes_.lines();
            else volumes_.notNoted();  // a game that ends now would leave the program quiet for good
        }
        const auto sets = volumes_.step(all, part, w.hurry ? 1.f : 0.08f);
        for (const Borrowed::Set& x : sets) s_.set(x.at, x.level);
        if (marked_ && volumes_.lines() != noted_) {
            noted_ = volumes_.lines();
            if (s_.note(noted_)) marked_ = !noted_.empty();
        }
        if (!volumes_.pending() && marked_ && s_.note({})) marked_ = false, noted_.clear();
        slow_ = t + (sets.empty() ? 1000 : 0);
        return !sets.empty();
    }
    bool players(const AppsWish& w) {
        std::vector<App> all;
        now.answers = s_.apps(all);
        asked_ = w.id;
        if (all.size() > 20) all.resize(20);
        const auto sameList = [](const std::vector<App>& a, const std::vector<App>& b) { return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const App& x, const App& y) { return x.id == y.id && x.name == y.name; }); };
        if (!sameList(all, now.apps)) ++now.list;
        now.apps = std::move(all);
        const App* a = nullptr;
        for (const App& x : now.apps) if (w.id.empty() ? x.current : x.id == w.id) { a = &x; break; }
        if (!a && w.id.empty() && !now.apps.empty()) a = &now.apps.front();
        const std::string before = now.id;
        const bool played = now.plays;
        now.id = a ? a->id : std::string(), now.name = a ? a->name : std::string(), now.plays = a && a->plays;
        if (now.id != before) paused_ = false, theirs_ = false, slow_ = 0, counted_ = false;  // another program: the last one goes on as it is
        if (now.plays != played) counted_ = false;  // some have a slider only while they play
        bool pressed = false;
        if (a) {
            s_.song(a->id, now.artist, now.title);
            now.artist = cleanName(now.artist), now.title = cleanName(now.title);
            const bool stop = w.on && w.share.pause;
            if (toggle_) pressed = s_.press(a->id, a->plays ? Press::pause : Press::play), theirs_ = stop, paused_ = false;
            for (const Press p : presses_) pressed = s_.press(a->id, p) || pressed;
            // For a break it is paused once. Who starts it again meanwhile wants to hear it, and who paused it before finds it paused after.
            if (stop && !paused_ && !theirs_ && !toggle_) {
                if (a->plays && a->canPause && s_.press(a->id, Press::pause)) paused_ = pressed = true, since_ = 0;
                theirs_ = !paused_;
            } else if (stop && paused_ && a->plays && ++since_ > 2) paused_ = false, theirs_ = true;
            if (!stop) {
                if (paused_ && !a->plays) pressed = s_.press(a->id, Press::play) || pressed;
                paused_ = theirs_ = false;
            }
        } else now.artist.clear(), now.title.clear(), paused_ = theirs_ = false;
        toggle_ = false, presses_.clear();
        now.waits = paused_;
        return pressed;
    }
    System& s_;
    std::vector<std::string> noted_;
    Borrowed volumes_;
    std::vector<Press> presses_;
    std::string asked_;
    bool toggle_ = false, paused_ = false, theirs_ = false, marked_ = false, counted_ = false;
    int since_ = 0;
    float part_ = -1.f;
    uint64_t look_ = 0, slow_ = 0;
};

}  // namespace vinco::radio
