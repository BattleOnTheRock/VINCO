// VINCO: the picture over the game. When it is shown and painted, over which window it lies, and the lists of threads that draw without a tick.
// The functions for the plugins and the core stand in inner.h, the thread and the window in overlay.cpp.
#pragma once
#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "draw_list.h"

namespace vinco::overlay {

// The class of our window. The menu's search for the game's window leaves it out by this name (kOverlayClass there; windowtest compares them).
constexpr wchar_t kWindowClass[] = L"VINCOHookOverlay", kWindowTitle[] = L"VINCOHook";

// ---- for the detours of the input side: any thread, plain reads --------------------------------------------------------------------------
HWND gameWindow();        // the window our picture lies over; null: not known (yet)
HWND ourWindow();
bool pointerFreed();      // the wheel is ours then
void addWheel(int turned);  // 120 a notch

// Layers that take the first visible window of the process for the game's (issue 16): ours stays hidden there until the game's scripts run.

// ---- when our window is shown and painted ------------------------------------------------------------------------------------------------
// Only the rules: what the thread sees goes in, what it has to do comes out. Microseconds of a clock that never goes back.
class Schedule {
public:
    static constexpr int64_t kIdle = 250'000;         // nothing shown
    static constexpr int64_t kShown = 50'000;         // nobody tells us when the game loses the focus or is moved
    static constexpr int64_t kMostBetween = 50'000;   // two pictures are never further apart while there is news
    static constexpr int64_t kFastScreen = 8'000, kSlowScreen = 17'000;  // limits for the time between two refreshes

    struct Seen {
        bool items = false;     // some list has something to show
        bool owner = false;     // there is one: visible, not minimised
        int left = 0, top = 0, width = 0, height = 0;  // its client area on the screen
        bool inFront = false;   // the game is
        bool stays = false;     // a page is among them that stays while another program is in front
        bool news = false;      // since the last round a list came or went, or a picture got pixels
        bool lost = false;      // what stood on the window does not count any more: sharp drawing was switched, the painter started again
        int64_t refresh = 0;    // of the screen; 0: not known
    };
    enum class Paint { nothing, changes, everything };
    struct Plan {
        bool show = false;      // else our window has to be hidden now
        bool move = false;      // the window follows without a new picture
        Paint paint = Paint::nothing;
    };
    Plan round(const Seen& seen, int64_t now);

    // What became of Plan::paint: one of these before the next round.
    void painted(int64_t began, int64_t ended);  // painted and handed over
    void same();                                 // nothing that can be seen had changed
    void failed(int64_t notBefore, bool lost);   // still to be done, but not before that moment

    bool owes() const { return news_ || lost_; } // the newest lists do not stand on the window yet
    int64_t wait(int64_t now) const;             // until the next round
    int64_t between() const { return between_; } // the time from one picture to the next at present

private:
    bool shown_ = false, news_ = false, lost_ = true, placed_ = false;
    int left_ = 0, top_ = 0, width_ = 0, height_ = 0;  // of the window
    int nowWidth_ = 0, nowHeight_ = 0;                 // of the owner in the last round
    int64_t refresh_ = kSlowScreen, cost_ = 0, between_ = kSlowScreen, due_ = 0, notBefore_ = 0;
};

// ---- which window is the game's ----------------------------------------------------------------------------------------------------------
// The visible top-level window of this process with the largest client area. While the game starts, small windows come first, so it looks
// again. Milliseconds.
class OwnerChoice {
public:
    static constexpr uint64_t kLookEvery = 500;
    struct Window { HWND handle = nullptr; int64_t area = 0; };  // visible, of this process, no console window, not ours
    enum class State { good, minimised, hidden, gone };          // of the owner

    HWND owner() const { return owner_; }
    bool due(uint64_t now, State state) const { return state == State::hidden || state == State::gone || now - looked_ >= kLookEvery; }
    bool look(uint64_t now, State state, const Window* found, size_t count);  // true: owner() is another one now

private:
    HWND owner_ = nullptr;
    uint64_t looked_ = 0;
};

// ---- a script that waits in the middle of its drawing --------------------------------------------------------------------------------------
// It asks for a person or a car and waits some thirty ticks for it: the lists of these ticks are empty, those of the first and the last one not
// whole. Each such tick is asked to leave the picture as it is, or every display goes away for half a second (seen on 2026-12-25).
class Stays {
public:
    static constexpr uint64_t kAtMost = 3000;  // ms in a row: something that hangs does not leave an old picture behind
    void ask() { asked_ = true; }
    bool end(uint64_t now) {  // of the tick. true: its list is left out
        if (!asked_) return since_ = 0, false;
        asked_ = false;
        if (!since_) since_ = now ? now : 1;
        return now - since_ < kAtMost;
    }

private:
    bool asked_ = false;
    uint64_t since_ = 0;
};

// ---- lists of threads that draw without a tick -------------------------------------------------------------------------------------------
// Each thread has its own; the one that appeared last lies on top. A list that is not renewed goes, whether ticks run or not.
class DirectLists {
public:
    static constexpr int kMost = 8;
    static constexpr uint64_t kLasts = 500;  // ms without a new list

    // ---- any thread
    List* begin(uint64_t now);                  // of the calling thread, empty; null: eight others are at it
    bool end(uint64_t now, uint64_t stamp);     // hands it over; true: the painting thread has to know. Without a begin(): nothing
    void stay();                                // the list of the calling thread that is being filled: see directStays
    void dropAll();                             // the plugins are gone

    // ---- the painting thread
    bool look(uint64_t now);                    // true: something came, went or changed
    bool stays() const { return stays_; }       // one of those shown does
    const std::vector<int>& shown() const { return shown_; }  // places of the lists that are there, the lowest first
    Source& lists(int place) { return slots_[place].lists; }
    uint64_t runsOut(uint64_t now) const { return shown_.empty() ? kLasts : until_ > now ? until_ - now : 0; }  // ms until the next one goes

private:
    struct Slot {
        Source lists;
        DWORD thread = 0;         // 0: free
        HANDLE alive = nullptr;   // of that thread
        bool open = false;        // between begin() and end()
        bool dropped = false;     // dropAll() came in between
        bool wants = false, stays = false;  // the list being filled, the one that is shown
        uint64_t renewed = 0;     // 0: nothing to show
        uint64_t order = 0;       // of its appearance
    };
    static bool ended(const Slot& s) { return s.alive && WaitForSingleObject(s.alive, 0) == WAIT_OBJECT_0; }  // its thread
    static bool there(const Slot& s, uint64_t now) { return s.renewed && (now < s.renewed || now - s.renewed < kLasts); }
    Slot* own(DWORD thread);
    Slot* take(DWORD thread, uint64_t now);

    std::mutex lock_;  // of everything in the slots but the lists; held for a moment
    Slot slots_[kMost];
    uint64_t orders_ = 0;
    std::vector<int> shown_, before_;
    uint64_t until_ = 0;
    bool stays_ = false;
};

// ---- the line for the log ----------------------------------------------------------------------------------------------------------------
class Statistics {
public:
    static constexpr int64_t kEvery = 10'000'000;  // of the time in which something was painted
    struct Pictures { unsigned reads = 0, scales = 0; double readMs = 0, scaleMs = 0; };  // since the start

    // share: of the window that was painted, 1 for all of it. delay: the longest from handing in a list to now, below 0: no new list was in it.
    void painted(int64_t now, double share, int64_t paint, int64_t handOver, int64_t delay);
    // Empty as long as it is not time.
    std::string line(int64_t now, const Pictures& pictures, int width, int height, int64_t between);

private:
    int64_t since_ = 0;
    unsigned count_ = 0, parts_ = 0, lists_ = 0;
    double share_ = 0, paint_ = 0, paintMost_ = 0, handOver_ = 0, delay_ = 0, delayMost_ = 0;
    Pictures before_;
};

// For windowtest only: may turn the result of a painting pass into a failure (PainterOptions::endOfPass). Before start().
extern long (*endOfPass)(void* with, long result);

}  // namespace vinco::overlay
