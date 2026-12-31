// With whom can you talk from where you stand? One rule for the hint and for the right click, so that they never disagree (2026-12-30: the hint
// came up through walls and from nine metres). No game in here: menu/talk_menu.inc gives the numbers and draws the lines, tests/talkreachtest.cpp tries it.
//
//   how far    4 m over the ground, and 4.6 m for the one who has the hint already. Strangers talk from one to about three and a half metres; half
//              a metre more leaves room for a counter or the bonnet of a car between you. Further off you would have to shout.
//   how high   1.6 m, then 1.9 m. Two storeys are at least 2.6 m apart; three metres further up a stair is 1.6 m.
//   clear      nothing of the world, no door, no pane between your head and theirs. If something is, the lines past both shoulders are tried: a till
//              on the counter, a post or a door standing half open hides a head and not a person; a wall hides all three. Vehicles and people are
//              left out of it. The pane before somebody at their work does not count within 3 m: a teller and a kiosk have one, and are there to be talked to.
//   the edge   the hint comes a quarter of a second after the line is clear and stays a third of a second after it is not
//
// Only one new person is looked at with lines in each look, and the one who has the hint every 120 ms: usually eight lines a second.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vhtalk {
constexpr float kFar = 4.f, kFarKeeps = 4.6f, kHigh = 1.6f, kHighKeeps = 1.9f, kPane = 3.f;
constexpr float kShoulder = 0.38f, kEnds = 0.2f;  // how far beside the head the other two lines run; how much of both ends is left out: a hat, a phone at the ear
constexpr uint64_t kComes = 250, kStays = 350, kAgain = 120, kHidden = 600, kClick = 300;

inline bool inReach(float flat, float up, bool had) { return flat <= (had ? kFarKeeps : kFar) && std::fabs(up) <= (had ? kHighKeeps : kHigh); }
inline bool paneCounts(bool atWork, float flat) { return !(atWork && flat <= kPane); }

struct Point { float x = 0.f, y = 0.f, z = 0.f; };
struct Line { Point from, to; };
constexpr int kLines = 3;
inline Line lineOf(const Point& you, const Point& they, int which) {  // from head to head; past one shoulder, past the other. Yours begins half as far
                                                                      // beside the head: that is still within you, and never in the wall you stand at
    const float dx = they.x - you.x, dy = they.y - you.y, dz = they.z - you.z, flat = std::hypot(dx, dy), all = std::max(0.01f, std::hypot(flat, dz));
    const float side = which == 0 || flat < 0.01f ? 0.f : (which == 1 ? kShoulder : -kShoulder) / std::max(0.01f, flat);
    const Point from{you.x - dy * side / 2, you.y + dx * side / 2, you.z}, to{they.x - dy * side, they.y + dx * side, they.z - (which ? 0.25f : 0.f)};
    const float cut = std::min(kEnds / all, 0.4f);
    const auto on = [&](float part) { return Point{from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part, from.z + (to.z - from.z) * part}; };
    return {on(cut), on(1.f - cut)};
}

// OFF: how far they are from the middle of the view, 1 is the edge of the part that counts.
struct Somebody { uint64_t who = 0; float off = 9.f, flat = 99.f, up = 0.f; };

class Reach {
public:
    // One look. CLEAR(i): draws the lines to all[i]. Returns the one you can talk to, -1: nobody.
    template <class Clear> int look(uint64_t now, const std::vector<Somebody>& all, Clear&& clear) {
        hidden_.erase(std::remove_if(hidden_.begin(), hidden_.end(), [now](const Hidden& h) { return now >= h.until; }), hidden_.end());
        std::vector<size_t> order;
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].who && inReach(all[i].flat, all[i].up, had(all[i])) && all[i].off < (had(all[i]) ? 1.15f : 1.f)) order.push_back(i);
        const auto place = [&](size_t i) { return all[i].off * (had(all[i]) ? 0.8f : 1.f); };  // two side by side do not take turns
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return place(a) < place(b); });
        bool asked = false;
        for (const size_t i : order) {
            const uint64_t who = all[i].who;
            if (who == who_) {
                if (now - lookedAt_ >= kAgain) {
                    lookedAt_ = now;
                    if (clear(i)) clearAt_ = now;
                }
                if (now - clearAt_ <= kStays) return static_cast<int>(i);
                hide(now, who), forget(now);
            } else if (!asked && !isHidden(who)) {
                asked = true;
                if (!clear(i)) { hide(now, who); continue; }
                forget(now);
                who_ = who, since_ = clearAt_ = lookedAt_ = now;
                return static_cast<int>(i);
            }
        }
        forget(now);
        return -1;
    }
    void nobody(uint64_t now) { forget(now); }
    uint64_t who() const { return who_; }
    bool ready(uint64_t now) const { return who_ && now - since_ >= kComes; }  // the hint is there, and a click counts
    // The button is let go: is it still a click on WHO? They may have gone out of the middle of the view while it was down.
    bool still(uint64_t now, uint64_t who) const { return who && (who == who_ || (who == was_ && now - wasAt_ <= kClick)); }

private:
    struct Hidden { uint64_t who, until; };
    bool had(const Somebody& s) const { return who_ && s.who == who_; }
    bool isHidden(uint64_t who) const { return std::any_of(hidden_.begin(), hidden_.end(), [who](const Hidden& h) { return h.who == who; }); }
    void hide(uint64_t now, uint64_t who) { hidden_.push_back({who, now + kHidden}); }
    void forget(uint64_t now) {
        if (who_) was_ = who_, wasAt_ = now;
        who_ = 0;
    }
    uint64_t who_ = 0, since_ = 0, clearAt_ = 0, lookedAt_ = 0, was_ = 0, wasAt_ = 0;
    std::vector<Hidden> hidden_;  // behind something a moment ago: not asked again at once
};
}  // namespace vhtalk
