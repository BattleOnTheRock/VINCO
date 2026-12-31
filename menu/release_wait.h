// What the mods are done with (vh.release): people, cars and things that wait until nobody looks, and then go. Who waits, who goes now,
// how many in one frame. No game, no window: tests/releasewaittest.cpp tries it; menu/platform_pages.inc asks the game and removes.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vhrelease {

constexpr std::size_t kMost = 256;  // so many wait; one more, and the one that waits longest goes with the next pass, seen or not
constexpr int kAFrame = 6;          // removed in one frame at most: 69 in one frame were followed by an error of the game (2026-12-19)

// Deleted when nobody looks: beyond 70 m and off the screen, beyond 250 m in any case, after four minutes as soon as it is off the
// screen and 15 m away.
constexpr bool goes(float metres, bool seen, uint64_t waitedMs) {
    return metres > 250.f || (!seen && (metres > 70.f || (metres > 15.f && waitedMs > 240000)));
}

enum class Look { stays, forget, remove };  // forget: it is gone already, or it is the player's car now

template <class E>
class Waiting {
public:
    struct One { E e; uint64_t since; bool now; };  // now: there was no room for it any more, it goes without being asked about
    bool empty() const { return list_.empty(); }
    std::size_t size() const { return list_.size(); }
    const std::vector<One>& all() const { return list_; }

    // One more waits. Nothing is ever left out of the list: what is not in it stays in the world for good.
    void add(const E& e, uint64_t now) {
        list_.push_back({e, now, false});
        if (list_.size() <= kMost) return;
        for (One& o : list_)
            if (!o.now) { o.now = true; break; }
    }
    // All that wait go with the next passes, seen or not: a test is over, and the next one needs the place (2026-12-26).
    void hurry() { for (One& o : list_) o.now = true; }
    // One of them is wanted again (vh.take_back): out of the list. false: it does not wait, or not any more.
    template <class Same>
    bool take(Same&& same) {
        for (std::size_t i = 0; i < list_.size(); ++i) {
            if (!same(list_[i].e)) continue;
            list_.erase(list_.begin() + static_cast<std::ptrdiff_t>(i));
            if (i < from_) --from_;  // a pass that stopped behind it goes on with the same one
            return true;
        }
        return false;
    }
    // One pass through those that wait. LOOK(one) -> Look, REMOVE(e). Not more than kAFrame are removed; true: there is more to look
    // at, come again with the next frame (the pass goes on where it stopped).
    template <class LookAt, class Remove>
    bool pass(LookAt&& look, Remove&& remove) {
        int removed = 0;
        std::size_t i = from_ < list_.size() ? from_ : 0;
        while (i < list_.size()) {
            const Look l = look(list_[i]);
            if (l == Look::stays) { ++i; continue; }
            if (l == Look::remove) {
                if (removed == kAFrame) return from_ = i, true;
                remove(list_[i].e), ++removed;
            }
            list_.erase(list_.begin() + static_cast<std::ptrdiff_t>(i));
        }
        return from_ = 0, false;
    }

private:
    std::vector<One> list_;
    std::size_t from_ = 0;
};

}  // namespace vhrelease
