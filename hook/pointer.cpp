#include "pointer.h"

#include <algorithm>

namespace vinco {
namespace {
constexpr int kMostRaised = 64;
constexpr uint64_t kNever = ~0ull;
bool within(const PointerArea& a, const PointerArea& b) { return a.left >= b.left && a.top >= b.top && a.right <= b.right && a.bottom <= b.bottom; }
bool apart(const PointerArea& a, const PointerArea& b) { return a.left > b.right || a.top > b.bottom || a.right < b.left || a.bottom < b.top; }
}  // namespace

uint32_t Pointer::round(uint64_t now, bool shown, bool inFront) {
    now = now_ = std::max(now, now_);
    noteGame();
    const bool wish = wish_.load(std::memory_order_acquire);
    if (freed()) {
        const bool again = shown && hidden_;
        if (!shown && !hidden_) hiddenAt_ = now;
        hidden_ = !shown;
        // An empty list for a moment is no reason; a plugin that died with its wish set is one.
        if (!wish || !inFront || (hidden_ && now - hiddenAt_ >= kGap)) giveBack(now);
        else stayFree(shown, again);
    }
    if (!inFront) ownSince_ = kNever;
    else if (ownSince_ == kNever) ownSince_ = now;
    if (freed()) return hidden_ ? static_cast<uint32_t>(kGap - (now - hiddenAt_)) : kNoHurry;

    if (inFront) settleClip();
    if (wish && shown && inFront) {
        free(now);
        return kNoHurry;
    }
    if (now >= settleUntil_) return kNoHurry;
    if (now >= settleNext_) {
        settleNext_ = now + kSettleStep;
        // The game wants none but one is left on its picture. Only the shape goes, never the counter: a screen of the game that
        // wants a pointer sets its own shape with the next movement.
        const int wanted = desktop_.gameWish();
        if ((wanted == 0 || (wanted < 0 && !wasDrawn_)) && desktop_.drawnOverGame()) desktop_.clearShape();
    }
    return static_cast<uint32_t>(std::min(settleNext_, settleUntil_) - now);
}

void Pointer::release(uint64_t now) {
    now_ = std::max(now, now_);
    if (freed()) giveBack(now_);
}

void Pointer::free(uint64_t now) {
    // First note, then change. What is drawn now is the game's own only when it had the pointer to itself for a while; before that it
    // may be our leftover or another program's, and the older note counts. None drawn is none, unless the game has just come back.
    const uint64_t own = now - ownSince_;
    const bool drawn = desktop_.drawn();
    if (!noted_ || own >= kSettle || (own > 0 && !drawn)) wasDrawn_ = drawn;
    noted_ = true;
    settleUntil_ = 0;
    confined_ = desktop_.clipped(clip_);
    hadPlace_ = seen_, place_ = seenAt_;

    desktop_.clip(nullptr);
    show();
    desktop_.takeMouse(true);
    hidden_ = false;
    wheel_.store(0, std::memory_order_relaxed);
    freed_.store(true, std::memory_order_release);  // before the nudge: from here on our window answers with the arrow
    desktop_.nudge();
}

void Pointer::stayFree(bool shown, bool again) {
    // Windows is asked, not the game's last call: one that no block kept away may be followed by one that was kept away, and the
    // detour counts a call only after Windows has done it.
    PointerArea clip;
    if (desktop_.clipped(clip)) desktop_.clip(nullptr);
    show();
    if (!shown) return;
    if (again) {
        desktop_.takeMouse(true);
        desktop_.nudge();
    } else if (desktop_.arrowMissing()) {
        desktop_.setArrow();
    }
}

void Pointer::giveBack(uint64_t now) {
    noteGame();
    freed_.store(false, std::memory_order_release);
    hidden_ = false;
    desktop_.takeMouse(false);
    owed_ = true;  // for round(): only there it is known who is in front
    for (; raised_ > 0; --raised_) desktop_.countShown(false);  // exactly ours, never "until it looks hidden"
    wheel_.store(0, std::memory_order_relaxed);
    desktop_.focusToGame();
    desktop_.nudge();
    settleUntil_ = now + kSettle;
    settleNext_ = now + kSettleStep;
    ownSince_ = now;
}

void Pointer::show() {
    for (; raised_ < kMostRaised && !desktop_.visible(); ++raised_) desktop_.countShown(true);
}

// What the game asked ClipCursor for since the last look, and where its window stands. Every round, so that both belong together.
void Pointer::noteGame() {
    PointerArea at;
    const bool has = desktop_.gameArea(at);
    const GameClip game = desktop_.gameClip();
    if (game.calls != calls_) {
        calls_ = game.calls;
        owed_ = !game.reached;  // kept away by a block, also by one that lasts a little longer than the pointer
        confined_ = game.confined;
        clip_ = game.area;
        // Window and call both since the last look: which came first? A clip for the old client area, or one that reaches out of the
        // window, was asked before it moved.
        const bool before = seen_ && !(has && at == seenAt_) && (!has || clip_ == seenAt_ || !within(clip_, at));
        hadPlace_ = before || has, place_ = before ? seenAt_ : at;
    }
    if (has) seen_ = true, seenAt_ = at;
}

// Brings the clip to what the game wants. Only while the game is in front: in another program a clip would lock the pointer in, so
// until then it stays owed.
void Pointer::settleClip() {
    if (!owed_) return;
    owed_ = false;
    PointerArea at;
    const bool has = desktop_.gameArea(at);
    const bool same = has == hadPlace_ && (!has || (at == place_ && !apart(clip_, at)));
    if (!confined_) desktop_.clip(nullptr);
    else if (same) desktop_.clip(&clip_);
    else desktop_.clip(has && hadPlace_ && clip_ == place_ ? &at : nullptr);  // the window has moved: an old place would lock the pointer out of it
}

}  // namespace vinco
