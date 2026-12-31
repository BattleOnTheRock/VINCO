// A borrowed body and the save. The save knows only Jason and Lucia, so what is saved in somebody else's body is saved wrong. This decides
//   Guard   what to do while the game's page for saving and loading is up and the body is not your own: close it, or leave it and say so
//   Wish    that you go back to your own body after the page was closed: how long that may take
//   Pause   how long the character replacer keeps its hands off, so that you get your save written
//   Saves   when to say that the game has just saved in the borrowed body all the same (nothing can hold its automatic save up)
// No game and no Windows in here: tests/bodysavetest.cpp plays the cases. The page is watched and closed in menu/esc_menu.inc, on a thread
// of its own because the script may stand still under it; the rest happens in menu/forward/K11.tick.inc.
#pragma once
#include <cstdint>

namespace vhbodysave {

enum class Act { nothing, close, warn };
struct Signs {
    bool page = false;       // the game's page for saving and loading is up, for certain
    bool foreign = false;    // the body is not your own, or you are on the way there or back
    bool canReturn = true;   // your own person still waits, and the last way back did not fail
    bool front = true;       // the game has the keyboard
    bool question = false;   // the game asks something: that is the player's to answer
};
// One answer each time the page opens. Never a trap: twice in a row without your own body in between it is closed, then it stays open.
class Guard {
public:
    static constexpr int kMost = 2;
    Act step(const Signs& s) {
        if (!s.foreign) closed_ = 0;
        if (!s.page) return answered_ = false, Act::nothing;
        if (!s.foreign || answered_) return Act::nothing;
        if (!s.canReturn || closed_ >= kMost) return answered_ = true, Act::warn;
        if (!s.front || s.question) return Act::nothing;  // no key of ours now; looked at again in the next round
        ++closed_;
        return answered_ = true, Act::close;
    }

private:
    bool answered_ = false;
    int closed_ = 0;
};

// The way back after the page was closed.
class Wish {
public:
    static constexpr uint64_t kCalm = 8000, kMost = 25000;  // ms
    enum class Now { nothing, go, there, failed };
    void begin(uint64_t now) { at_ = now ? now : 1, asked_ = false; }
    bool runs() const { return at_ != 0; }
    // foreign: as above. calm: you stand in the world and nothing is black. failed: the way back has just been given up.
    Now step(uint64_t now, bool foreign, bool calm, bool failed) {
        if (!at_) return Now::nothing;
        if (!foreign) return at_ = 0, Now::there;
        if ((asked_ && failed) || now - at_ > kMost) return at_ = 0, Now::failed;
        if (asked_ || (!calm && now - at_ < kCalm)) return Now::nothing;
        asked_ = true;
        return Now::go;
    }

private:
    uint64_t at_ = 0;
    bool asked_ = false;
};

// The replacer rests while a page of the game is up or the game saves. After the page was closed for you it waits until you have been there
// again, or for two minutes.
class Pause {
public:
    static constexpr uint64_t kWait = 120000;  // ms
    void closed(uint64_t now) { until_ = now + kWait, been_ = false; }
    bool rests(uint64_t now, bool savePage, bool anyPage, bool saving) {
        if (now < until_) {
            if (savePage) been_ = true;
            else if (been_ && !anyPage && !saving) until_ = 0;
        }
        return savePage || anyPage || saving || now < until_;
    }

private:
    uint64_t until_ = 0;
    bool been_ = false;
};

// The game has begun to save in a borrowed body. By hand, so with a page of the game just before: said each time. By itself, about once a
// minute: said for the first time, then every ten minutes at most.
class Saves {
public:
    static constexpr uint64_t kByHand = 5000, kAgain = 600000;  // ms
    bool tell(uint64_t now, bool saving, bool foreign, bool page) {
        if (page) pageAt_ = now, paged_ = true;
        const bool begins = saving && !was_;
        was_ = saving;
        if (!begins || !foreign) return false;
        const bool byHand = paged_ && now - pageAt_ <= kByHand;
        if (!byHand && told_ && now - toldAt_ < kAgain) return false;
        told_ = true, toldAt_ = now;
        return true;
    }

private:
    bool was_ = false, told_ = false, paged_ = false;
    uint64_t pageAt_ = 0, toldAt_ = 0;
};

}  // namespace vhbodysave
