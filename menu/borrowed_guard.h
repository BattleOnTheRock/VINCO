// Protection that is only lent. A test, a tour or a row may make the player invulnerable, hold him in place or take his protection away for
// a while; giveBack() then brings him to what the player's own switches say at that moment, whether that is on or off.
// Pure: what it does to the game goes through a World:
//   bool there(Entity)          the game still knows this one
//   Guards guards()             the player's switches as they are
//   void setGuards(Guards)      puts the switches there, and the player's body with them
//   void whole(Entity, bool)    cannot be hurt / can be hurt
//   void still(Entity, bool)    held in place / free
//   bool wantsStill(Entity)     a switch of the player holds this one
//   bool reached()              the game can be called now; not while the menu is being unloaded
//   void leave(Left)            keeps for the next menu what cannot be given back now (left_behind.h)
// The next menu (giveLeftBack) needs some more of it:
//   bool wantsWhole, wantsGhost, wantsUnseen(Entity)   a switch or a part of the menu that runs now wants him so
//   void solid(Entity)          touches things again
//   void seen(Entity, bool)
//   void proofs(Entity, int)    the marks "nothing harms him" as they were
//   void hurts(Entity)          damage counts again
//   void noticed(Entity)        the police and everybody else see you again, unless a switch says no. Also when he is gone: the game
//                               keeps it with the player, whoever that is
//   bool goOn(Entity, Vector3)  takes over somebody on his way there, held high above it. False: not possible just now
//   void settle(Entity)         let go in the air or under the ground: puts him on the ground
//   void takeAway(Entity)       something the menu had made for itself
//   bool takeUp(Entity)         your own person, hidden while you play another body. False: not yet
#pragma once
#include <utility>

#include "../sdk/vinco/values.h"

namespace vinco {

struct Guards {  // the player's switches that keep him from harm
    bool god = false, zeroDamage = false, proofs = false;
    friend constexpr bool operator==(const Guards& a, const Guards& b) { return a.god == b.god && a.zeroDamage == b.zeroDamage && a.proofs == b.proofs; }
};

struct Left {  // what is still lent to somebody
    Entity who{};
    bool whole = false, still = false;
    bool ghost = false, unseen = false;  // touches nothing; not drawn
    bool onward = false;                 // on his way to `goal`, held high above it: he must not fall from there
    bool away = false;                   // not somebody: a helper the menu had made for itself
    bool own = false;                    // your own person, hidden while you play another body
    bool row = false;                    // a switch of the player did it: that may be on again as soon as the switches are read
    bool unhurt = false;                 // his damage counts nothing
    bool ignored = false;                // the police or everybody else do not care about him
    long long proofs = -1;               // his marks "nothing harms him" before the menu set them all; -1: it did not
    Vector3 goal{};
    bool any() const { return whole || still || ghost || unseen || onward || away || own || unhurt || ignored || proofs >= 0; }
};
// The next menu gives back what the last one left. `ground`: he may be let go; `switches`: the player's switches are read again. What
// waits for one of them stays in `l`. True: nothing is lent any more, or he is gone.
// Somebody on his way is asked for at every look until he can go on. For him `ground` says that there was time enough for that: the ground
// round him says nothing, he is high above it.
template <class World>
bool giveLeftBack(World& world, Left& l, bool ground, bool switches) {
    if (l.ignored && switches) l.ignored = false, world.noticed(l.who);
    if (!world.there(l.who)) return !l.ignored;
    if (l.own) return world.takeUp(l.who);
    if (l.away) return world.takeAway(l.who), true;
    if (l.proofs >= 0) world.proofs(l.who, static_cast<int>(std::exchange(l.proofs, -1)));
    if (std::exchange(l.unhurt, false)) world.hurts(l.who);
    if (l.onward && world.goOn(l.who, l.goal)) {
        l.onward = l.still = false;
        if (std::exchange(l.ghost, false)) world.solid(l.who);
    }
    if ((l.still || l.ghost) && ground && (switches || !l.row)) {
        const bool held = world.wantsStill(l.who);
        if (l.ghost && !world.wantsGhost(l.who)) world.solid(l.who);
        if (l.still) world.still(l.who, held);
        if (!held && (l.ghost || l.row || l.onward)) world.settle(l.who);
        l.still = l.ghost = false;
    }
    if (ground && !l.still && !l.ghost) l.onward = false;
    if (l.unseen && switches) l.unseen = false, world.seen(l.who, !world.wantsUnseen(l.who));
    if (l.whole && switches) l.whole = false, world.whole(l.who, world.wantsWhole(l.who));
    return !l.any();
}

template <class World>
class BorrowedGuard {
public:
    explicit BorrowedGuard(World world = {}) : world_(world) {}
    BorrowedGuard(const BorrowedGuard&) = delete;
    BorrowedGuard& operator=(const BorrowedGuard&) = delete;

    // Nobody can hurt `who`. To be called each tick: the game's scripts take it back. Another one than before: the one before is given back.
    void protect(const Entity& who) {
        take(who);
        whole_ = true;
        world_.whole(who, true);
    }
    void hold(const Entity& who, bool on) {
        take(who);
        held_ = on;
        world_.still(who, on || world_.wantsStill(who_));
    }
    // The other way round: the player can be hurt although his switches say no.
    void expose() {
        if (!exposed_) saved_ = world_.guards();
        exposed_ = true;
        world_.setGuards({});
    }
    bool exposed() const { return exposed_; }

    void giveBack() {
        if (exposed_) world_.setGuards(saved_);
        if (!world_.reached()) {
            if (who_.valid() && (whole_ || held_)) world_.leave({who_, whole_, held_});
        } else if (who_.valid() && world_.there(who_)) {
            if (whole_) world_.whole(who_, world_.guards().god);
            if (held_) world_.still(who_, world_.wantsStill(who_));
        }
        who_ = {}, whole_ = held_ = exposed_ = false;
    }

private:
    void take(const Entity& who) {
        if (who_.valid() && !(who_ == who)) {
            const bool exposed = exposed_;  // that is about the player's switches, not about this body
            exposed_ = false;
            giveBack();
            exposed_ = exposed;
        }
        who_ = who;
    }
    World world_;
    Entity who_{};
    Guards saved_{};
    bool whole_ = false, held_ = false, exposed_ = false;
};

}  // namespace vinco
