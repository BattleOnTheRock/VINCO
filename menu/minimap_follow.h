// How far the menu's own minimap reaches, and which of its signs give way to each other. No game and no drawing in here:
// tests/minimapfollowtest.cpp includes this file alone. Lengths in metres, times in seconds, speeds in kph, places in half maps.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "minimap_core.h"

namespace vhminimap {

// ---- The zoom ------------------------------------------------------------------------------------------------------------------
// It follows what you do: near on foot, far at speed, near again before you turn off, wide in the air. Each of the four can be switched off
// by itself. It goes softly and never to and fro: a small change is no change, stopping at a light does not pull the map in at once, and the
// way there begins and ends slowly.
struct FollowChoice {
    int step = 2;  // 0 the nearest .. 4 the farthest
    bool onFoot = true, bySpeed = true, beforeTurn = true, inAir = true;
};
struct FollowNow {
    float kph = 0.f;
    bool inVehicle = false, inAir = false;  // inAir: the game says that nothing touches the ground
    float height = 0.f;                     // over the road you were on last
    float turnIn = -1.f;                    // to the next turn of the route, below 0: none, or not yours to drive
    bool wide = false;                      // looking around for a moment
};
class Follow {
public:
    // The reach of the map now. JUMP: at once, after a load or when the map comes up.
    float of(const FollowNow& now, const FollowChoice& choice, float seconds, bool jump = false) {
        const float dt = std::clamp(seconds, 0.f, 0.1f);
        // A flight begins 30 m up and ends below 18: a hop over a hill is none.
        flying_ = now.inVehicle && (flying_ ? now.height > 18.f : now.inAir && now.height > 30.f);
        const float want = wanted(now, choice, dt);
        if (jump || !(aim_ > 0.f)) {
            aim_ = want, x_ = std::log(want), speed_ = 0.f, lower_ = 0.f;
            return want;
        }
        // Out: as soon as it matters. In: only when it stays so for a while, or at once before a turn and when you have asked for it.
        const bool asked = now.wide != wide_ || choice.step != step_ || now.inVehicle != inVehicle_;
        lower_ = want < aim_ * 0.92f ? lower_ + dt : 0.f;
        if (asked || want > aim_ * 1.08f || lower_ > kPatience || (turning_ && want < aim_ * 0.95f)) aim_ = want, lower_ = 0.f;
        wide_ = now.wide, step_ = choice.step, inVehicle_ = now.inVehicle;
        // A spring that never swings past its goal, in the logarithm: from 80 to 160 m takes as long as from 160 to 320.
        const float goal = std::log(aim_), w = now.wide ? 3.4f : 2.2f, off = x_ - goal, push = (speed_ + w * off) * dt, e = std::exp(-w * dt);
        speed_ = (speed_ - w * push) * e, x_ = goal + (off + push) * e;
        if (std::fabs(x_ - goal) < 0.0015f && std::fabs(speed_) < 0.002f) x_ = goal, speed_ = 0.f;
        if (x_ == goal) return aim_;  // there: from now on nothing moves
        return std::exp(x_);
    }
    bool flying() const { return flying_; }
    bool turning() const { return turning_; }
    float aim() const { return aim_; }
    static constexpr float kPatience = 8.f, kAfterTurn = 1.2f;
    static float turnFrom(float kph) { return std::clamp(kph / 3.6f * 8.f, 70.f, 240.f); }  // from how far away a turn counts: eight seconds

private:
    float wanted(const FollowNow& now, const FollowChoice& c, float dt) {
        if (now.wide) return turning_ = false, std::min(metresFor(now.kph, now.inVehicle, flying_, now.height, 4, c.bySpeed) * 1.5f, 620.f);
        const float usual = metresFor(now.kph, now.inVehicle || !c.onFoot, flying_ && c.inAir, now.height, c.step, c.bySpeed);
        const float from = turnFrom(now.kph) * (turning_ ? 1.15f : 1.f);
        const bool turn = c.beforeTurn && now.inVehicle && !flying_ && now.turnIn >= 0.f && now.turnIn < from;
        after_ = turn ? kAfterTurn : std::max(0.f, after_ - dt);
        if (!c.beforeTurn || !now.inVehicle || flying_) after_ = 0.f;
        turning_ = after_ > 0.f;
        if (!turning_) return usual;
        if (turn) near_ = metresFor(0.f, false, false, 0.f, c.step, false) * (0.72f + 0.0085f * now.turnIn);
        return std::min(usual, near_);
    }
    float aim_ = 0.f, x_ = 0.f, speed_ = 0.f, lower_ = 0.f, after_ = 0.f, near_ = 0.f;
    int step_ = 2;
    bool flying_ = false, turning_ = false, wide_ = false, inVehicle_ = false;
};

// ---- Signs that would lie on each other ---------------------------------------------------------------------------------------------
// The first keeps its place: your goal, then the nearest. One that would lie on it becomes a dot, or goes when it stands at the edge, and the
// one at the edge says how many are behind it. Which of two is shown does not change back and forth while both are about as far away.
struct CrowdMark {
    uint64_t key = 0;
    Spot at;              // where it is drawn
    float r = 0.08f;      // how large
    float metres = 0.f;   // from you
    bool edge = false, first = false;  // first: your goal
};
class Crowd {
public:
    struct Room {
        uint64_t key = 0;
        float room = 1.f;     // 1 it has its place, 0 it gave way
        int more = 0;         // so many are behind it, at the edge
        bool away = false, here = false;
    };
    // SECONDS below 0: at once.
    void settle(const std::vector<CrowdMark>& marks, float seconds) {
        for (Room& r : rooms_) r.here = false;
        order_.clear();
        for (const CrowdMark& m : marks) {
            Room* r = find(m.key);
            const bool fresh = !r;
            if (fresh) rooms_.push_back({m.key}), r = &rooms_.back();
            r->here = true, r->more = 0;
            order_.push_back({&m, m.first ? -1.f : m.metres * (r->away || fresh ? 1.f : 0.85f), fresh});
        }
        std::stable_sort(order_.begin(), order_.end(), [](const Rank& a, const Rank& b) { return a.rank < b.rank; });
        for (size_t i = 0; i < order_.size(); ++i) {
            const CrowdMark& m = *order_[i].mark;
            Room& own = *find(m.key);
            Room* over = nullptr;
            for (size_t j = 0; j < i && !over; ++j) {
                const CrowdMark& o = *order_[j].mark;
                Room& other = *find(o.key);
                if (!other.away && apart(m.at, o.at) < (m.r + o.r) * (own.away ? 1.12f : 0.96f)) over = &other, over->more += m.edge && o.edge;
            }
            own.away = over != nullptr;
            const float to = own.away ? 0.f : 1.f;
            own.room = seconds < 0.f || order_[i].fresh ? to : own.room + std::clamp(to - own.room, -seconds / 0.25f, seconds / 0.25f);
        }
        rooms_.erase(std::remove_if(rooms_.begin(), rooms_.end(), [](const Room& r) { return !r.here; }), rooms_.end());
    }
    Room of(uint64_t key) const {
        for (const Room& r : rooms_) if (r.key == key) return r;
        return {};
    }

private:
    struct Rank { const CrowdMark* mark; float rank; bool fresh; };
    Room* find(uint64_t key) {
        for (Room& r : rooms_) if (r.key == key) return &r;
        return nullptr;
    }
    std::vector<Room> rooms_;
    std::vector<Rank> order_;
};

// Which of the places you marked wait at the edge: the nearest MOST. One that waits already stays until another is clearly nearer.
struct Waiting {
    uint64_t key = 0;
    float metres = 0.f;
    bool waits = false;  // in: until now. Out: from now on
};
inline void nearestWait(std::vector<Waiting>& all, size_t most) {
    std::stable_sort(all.begin(), all.end(), [](const Waiting& a, const Waiting& b) { return a.metres * (a.waits ? 0.85f : 1.f) < b.metres * (b.waits ? 0.85f : 1.f); });
    for (size_t i = 0; i < all.size(); ++i) all[i].waits = i < most;
}

}  // namespace vhminimap
