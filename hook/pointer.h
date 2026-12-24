// VINCO: frees the mouse pointer while a plugin asks for it and gives it back as the game had it. The rules only: what they do to
// the desktop goes through PointerDesktop, the time is a parameter.
// Plugins wish from any thread; the overlay thread calls round() each time it wakes and acts.
#pragma once
#include <atomic>
#include <cstdint>

namespace vinco {

struct PointerArea {
    long left = 0, top = 0, right = 0, bottom = 0;
    bool operator==(const PointerArea& o) const { return left == o.left && top == o.top && right == o.right && bottom == o.bottom; }
};

// What the game did with ClipCursor. Counts every call, also those that a mouse block kept from Windows.
struct GameClip {
    uint32_t calls = 0;    // so far
    bool reached = false;  // the last call went through to Windows
    bool confined = false; // the last call asked for `area`; false: for no clip
    PointerArea area;
};

// The desktop as the pointer sees it. All of it is called on the overlay thread, uses the real functions behind our detours, and must
// be harmless while there is no window of ours or of the game.
// Every PointerArea is in the units of the GAME's window (its scale awareness), also while sharp drawing gives the overlay thread others.
struct PointerDesktop {
    virtual bool visible() = 0;                      // not hidden by the display counter
    virtual bool drawn() = 0;                        // visible, and its shape is not empty
    virtual void countShown(bool up) = 0;            // this thread's display counter one up or down
    virtual bool clipped(PointerArea& clip) = 0;     // false: free on the whole desktop
    virtual void clip(const PointerArea* clip) = 0;  // null: none
    virtual GameClip gameClip() = 0;
    virtual int gameWish() = 0;                      // the game's last ShowCursor, blocked or not: 1 shown, 0 hidden, -1 never said
    virtual bool gameArea(PointerArea& area) = 0;    // client area of the game's window on the screen; false: none, or empty
    virtual void takeMouse(bool on) = 0;             // our window gets the mouse; false: it is click-through
    virtual bool arrowMissing() = 0;                 // over our window and visible, but its shape is empty
    virtual void setArrow() = 0;
    virtual void nudge() = 0;                        // one pixel aside and back: Windows asks the window below for the shape
    virtual bool drawnOverGame() = 0;                // drawn() over the client area of the game's window, and that window is the foreground one
    virtual void clearShape() = 0;                   // no shape, set on the input queue of the game's window
    virtual void focusToGame() = 0;                  // under Wine, and only when our window has the focus: give it to the game's window

protected:
    ~PointerDesktop() = default;
};

class Pointer {
public:
    static constexpr uint64_t kGap = 500, kSettle = 1500, kSettleStep = 50;
    static constexpr uint32_t kNoHurry = 0xFFFFFFFFu;

    explicit Pointer(PointerDesktop& desktop) : desktop_(desktop) {}

    // ---- any thread
    // True: the wish is another one now, so wake the overlay thread. It stays until it is taken back, also while another program is in front.
    bool setWish(bool on) { return wish_.exchange(on, std::memory_order_acq_rel) != on; }
    // Our window answers the question for the shape with an arrow, and a plugin gets a position, only while this is true.
    bool freed() const { return freed_.load(std::memory_order_acquire); }
    void addWheel(int turned) { if (freed()) wheel_.fetch_add(turned, std::memory_order_relaxed); }  // 120 a notch, up is positive
    int takeWheel() { const int sum = wheel_.exchange(0, std::memory_order_relaxed); return freed() ? sum : 0; }

    // ---- overlay thread
    // After our window has been shown or hidden. shown: it is on the screen now. inFront: the game is in front.
    // now: milliseconds of a clock that never goes back. The answer: call again after so many milliseconds at the latest.
    uint32_t round(uint64_t now, bool shown, bool inFront);
    // Before our window goes, before sharp drawing switches, and when the game's window is gone: back to the game at once.
    // Only the game's clip waits for the next round(), which knows whether the game is still in front: call it right afterwards.
    // The wish stays, so the next round with a shown window frees the pointer again.
    void release(uint64_t now);

private:
    void free(uint64_t now);
    void stayFree(bool shown, bool again);
    void giveBack(uint64_t now);
    void show();
    void noteGame();
    void settleClip();

    PointerDesktop& desktop_;
    std::atomic<bool> wish_{false}, freed_{false};
    std::atomic<int> wheel_{0};
    // overlay thread only
    uint64_t now_ = 0;
    bool hidden_ = false;         // freed, but our window is not on the screen
    uint64_t hiddenAt_ = 0;
    int raised_ = 0;              // how often our display counter was raised
    bool wasDrawn_ = true;        // before we freed it
    bool noted_ = false;          // wasDrawn_ has been looked at once
    uint64_t ownSince_ = 0;       // since then the game is in front and has the pointer to itself; all bits set: it is not in front
    bool owed_ = false;           // the noted clip has to go back
    bool confined_ = false;       // the noted clip
    PointerArea clip_, place_;    // it, and where the game's window was then
    bool hadPlace_ = false;
    bool seen_ = false;           // where the game's window stood in the last round that saw it
    PointerArea seenAt_;
    uint32_t calls_ = 0;          // of the game's ClipCursor that are dealt with
    uint64_t settleUntil_ = 0, settleNext_ = 0;
};

}  // namespace vinco
