// The rules of every booking into the game's inventory, without the game: amounts and limits, how an amount is spread over rooms and
// stacks, one booking at a time, when a booking counts as seen. ledger.cpp carries them out; tests/ledgertest.cpp tries them.
//
// The inventory is what a save consists of. Whoever changes a number here changes what may happen to somebody's save.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include "../features/small.h"
#include "bag.h"

namespace vinco::ledger {

// ---- What the game calls things ---------------------------------------------------------------------------------------
constexpr uint32_t kMoney = 0x7C407083, kMoneySlot = 0xF8248DC6, kAnySlot = 0xA1212100;
constexpr uint32_t kWallet = 0x96F2DE61, kAccount = 0x545AA73A, kSavings = 0x3CC9BCDC, kStash = 0xA1768710;             // where money lies
constexpr uint32_t kReasonIn = 0xBC9403C8, kReasonOut = 0x3B8F078A, kReasonUsedUp = 0x518E5C1C, kReasonDefault = 0xE4DF46D5;  // why it moves

// ---- Limits -----------------------------------------------------------------------------------------------------------
constexpr int64_t kWalletLimit = 20000;     // the game cuts more off when the save loads
constexpr int64_t kAccountLimit = 2000000;  // the highest limit of the story; what fits today only the game knows
constexpr int64_t kModCashIn = 5000;        // of one payment of a mod into the wallet
constexpr int kPiecesInOne = 25, kPiecesPerClick = 100, kPiecesForMod = 10;
constexpr int kMoneyRooms = 64, kGoodsRooms = 256;  // looked at, of those the game offers
constexpr int kMostStacks = 16;

// ---- One booking at a time over all ways ------------------------------------------------------------------------------
// The game books a moment later. Until the new number can be read, the next booking would start from the old one.
enum class Kind : uint8_t { wallet, account, goods, wardrobe, garage, parts };  // parts: of a weapon
constexpr int kKinds = 6;
struct Times {
    uint32_t least, most;  // ms the gate stays shut: at least, and at most when the new number never shows
};
constexpr Times timesOf(Kind kind) {
    switch (kind) {
    case Kind::wallet: return {1500, 4000};
    case Kind::account: return {2500, 5000};
    default: return {1200, 1200};
    }
}
class Gate {
public:
    bool shut(uint64_t now) const { return now < until_ && !(seen_ && now >= from_); }
    // `series`: bookings of one kind that belong together (parts of one gun, the cars of a garage, a list of clothes) may follow each other.
    bool allows(Kind kind, bool series, uint64_t now) const { return !shut(now) || (series && kind == kind_); }
    void take(Kind kind, uint64_t now) { kind_ = kind, from_ = now + timesOf(kind).least, until_ = now + timesOf(kind).most, seen_ = false; }
    void seen() { seen_ = true; }  // the new number was read
    uint64_t opens(uint64_t now) const { return !shut(now) ? now : seen_ ? from_ : until_; }  // at the latest
    void open() { until_ = 0; }
private:
    Kind kind_ = Kind::goods;
    uint64_t from_ = 0, until_ = 0;
    bool seen_ = false;
};

// ---- Amounts ----------------------------------------------------------------------------------------------------------
struct Allowed {
    Outcome outcome = Outcome::done;  // done: go on with `amount`
    int64_t amount = 0;
    std::string text;
    bool ok() const { return outcome == Outcome::done; }
};
// asked: above 0 into the wallet, below 0 out of it. balance and getter: the game's two ways to read it, -1 = cannot be read.
inline Allowed walletMove(int64_t asked, int64_t balance, int64_t getter) {
    if (asked == 0) return {Outcome::nothing, 0, "Wallet: amount must be above $0"};
    if (asked < -kWalletLimit) return {Outcome::refused, 0, "Wallet: an amount from $1 to $20,000"};
    const bool in = asked > 0;
    if (balance < 0 || getter < 0) return {Outcome::unreadable, 0, in ? "Wallet: balance not readable - nothing added" : "Wallet: balance not readable right now - nothing taken"};
    if (balance != getter)
        return {Outcome::unreadable, 0, in ? "Wallet: balance reads disagree (inventory $" + std::to_string(balance) + ", game getter $" + std::to_string(getter) + ") - nothing added, try again shortly"
                                           : "Wallet: balance not readable right now - nothing taken"};
    if (!in) return balance + asked < 0 ? Allowed{Outcome::refused, 0, "Wallet: not enough cash ($" + std::to_string(balance) + " of $" + std::to_string(-asked) + ")"} : Allowed{Outcome::done, -asked, {}};
    if (balance >= kWalletLimit) return {Outcome::refused, 0, "Wallet: full ($20,000 is the game's wallet limit) - nothing added"};
    return {Outcome::done, std::min(asked, kWalletLimit - balance), {}};
}
// What the account holds for the limit. Three readers: the account alone, the savings alone, and the game's own number for both together.
// When they do not fit each other, the larger number counts: then less goes in.
struct AccountRead {
    int64_t holds = -1;
    bool agree = false;
};
inline AccountRead accountHolds(int64_t account, int64_t savings, int64_t both) {
    if (account < 0 || both < 0) return {};
    if (savings >= 0 && account + savings == both) return {account, true};
    return {std::max(account, both), false};
}
inline Allowed accountIn(int64_t asked, int64_t holds) {
    if (asked < 1 || asked > kAccountLimit) return {Outcome::refused, 0, "Bank: an amount up to $2,000,000"};
    if (holds < 0) return {Outcome::unreadable, 0, "Bank: balance not readable - nothing changed"};
    if (holds >= kAccountLimit) return {Outcome::refused, 0, "Bank: full - the account already holds the most it can ($2,000,000)"};
    return {Outcome::done, std::min(asked, kAccountLimit - holds), {}};
}
struct Stack {  // money in one place of the account
    uint64_t at = 0;
    int64_t count = 0;
    Guid guid;
    uint32_t slot = 0;
};
constexpr bool stackCounts(const Stack& s, uint32_t goods, int64_t balance) { return goods == kMoney && s.count > 1 && s.count <= balance && !s.guid.none(); }
struct Take {
    std::size_t stack;
    int64_t amount;
};
// Which stacks give how much: the largest first and as few as possible, all of them in one booking. One dollar stays in the largest one,
// because the game deletes a stack of 0 and without any stack the account is gone. Sorts the stacks. Less than asked when there is less.
inline std::vector<Take> takeFrom(std::vector<Stack>& stacks, int64_t asked) {
    std::vector<Take> takes;
    std::stable_sort(stacks.begin(), stacks.end(), [](const Stack& l, const Stack& r) { return l.count > r.count; });
    for (std::size_t i = 0; i < stacks.size() && asked > 0; ++i) {
        const int64_t gives = std::min(asked, stacks[i].count - (i == 0 ? 1 : 0));
        if (gives < 1) continue;
        takes.push_back({i, gives});
        asked -= gives;
    }
    return takes;
}
inline Allowed accountOut(int64_t asked, int64_t account, const std::vector<Stack>& stacks) {
    if (asked < 1 || asked > kAccountLimit) return {Outcome::refused, 0, "Bank: an amount up to $2,000,000"};
    if (account < 0) return {Outcome::unreadable, 0, "Bank: account not readable right now - nothing changed"};
    int64_t sum = 0;
    for (const Stack& s : stacks) sum += s.count;
    if (stacks.empty() || sum < 2) return {Outcome::refused, 0, "Bank: there is nothing to take - one dollar always stays"};
    if (sum > account) return {Outcome::unreadable, 0, "Bank: account not readable right now - nothing changed"};  // then it is not only the account we see
    return {Outcome::done, std::min(asked, sum - 1), {}};
}
// asked: above 0 in, below 0 out. have: -1 = cannot be read, which only matters on the way out.
inline Allowed goodsMove(int64_t asked, int64_t have, int most) {
    if (asked == 0) return {Outcome::nothing, 0, "Items: nothing to do"};
    if (asked > most || asked < -most) return {Outcome::refused, 0, "Items: at most " + std::to_string(most) + " at a time"};
    if (asked < 0 && have < 0) return {Outcome::unreadable, 0, "Items: no inventory right now"};
    if (asked < 0 && have + asked < 0) return {Outcome::refused, 0, "Items: not there"};
    return {Outcome::done, asked < 0 ? -asked : asked, {}};
}

// ---- Rooms: where the game would put something ------------------------------------------------------------------------
struct Room {
    Guid owner;
    uint8_t unknown1[0x10];
    int64_t free;  // how much still fits
    uint8_t unknown2[8];
    uint32_t slot;
    uint32_t unknown3;
};
static_assert(sizeof(Room) == 0x38 && offsetof(Room, free) == 0x20 && offsetof(Room, slot) == 0x30, "as the game writes them");
constexpr bool named(const Room& r) { return r.slot != 0 && r.owner.a != 0 && r.owner.b != 0; }
constexpr bool counts(const Room& r) { return named(r) && r.free > 0; }
struct Share {
    std::size_t room;
    int64_t amount;
};
inline std::vector<Share> spread(int64_t amount, const std::vector<Room>& rooms) {
    std::vector<Share> shares;
    for (std::size_t i = 0; i < rooms.size() && amount > 0; ++i) {
        if (!counts(rooms[i])) continue;
        shares.push_back({i, std::min(amount, rooms[i].free)});
        amount -= shares.back().amount;
    }
    return shares;
}
struct Fitting {
    int room = -1;      // -1: none
    bool full = false;  // there is one, and nothing fits any more
};
// The room of one owner, in either spelling of its name. slot 0: any of them.
inline Fitting roomOf(const Guid& owner, uint32_t slot, const std::vector<Room>& rooms) {
    Fitting f;
    for (std::size_t i = 0; i < rooms.size(); ++i) {
        if (!named(rooms[i]) || !sameName(rooms[i].owner, owner) || (slot && rooms[i].slot != slot)) continue;
        if (rooms[i].free > 0) return {static_cast<int>(i), false};
        f.full = true;
    }
    return f;
}

// ---- Whose inventory --------------------------------------------------------------------------------------------------
struct BodyList {  // the game's list of living things of one sort
    uint64_t first = 0;
    uint32_t size = 0, count = 0;
    uint64_t flags = 0;
    uint32_t alive = 0;  // bits that are all set for a living one
};
// The number of a body in the list; -1 when its address is not the start of an entry.
constexpr int64_t entryOf(uint64_t body, const BodyList& list) {
    if (list.size < 0x10 || list.size > 0x100000 || !list.count || list.count > 0x20000 || !list.first || body < list.first) return -1;
    const uint64_t distance = body - list.first, entry = distance / list.size;
    return distance % list.size == 0 && entry < list.count ? static_cast<int64_t>(entry) : -1;
}
constexpr bool isAlive(uint32_t flags, uint32_t alive) { return alive != 0 && (flags & alive) == alive; }

// ---- Seen in the balance ----------------------------------------------------------------------------------------------
// Money may come and go for other reasons while a booking runs. So it counts as seen when the balance moved by at least the amount, when
// this and the other purse together did, or when the balance made one step of at least the amount between two looks.
struct Watch {
    int64_t before = 0, amount = 0;  // amount below 0: money out
    int64_t otherBefore = -1;        // the other purse, -1: not known
    int64_t last = -1;               // the look before
    bool look(int64_t now, int64_t other = -1) {
        if (now < 0) return false;
        const int64_t step = last < 0 ? 0 : now - last;
        last = now;
        if (reached(now - before) || reached(step)) return true;
        return otherBefore >= 0 && other >= 0 && reached(now + other - before - otherBefore);
    }
private:
    bool reached(int64_t change) const { return amount > 0 ? change >= amount : amount < 0 && change <= amount; }
};

// ---- What mods took out of the account, and a load ----------------------------------------------------------------------
// A mod takes money out and brings it back a moment later. A load in between may bring a save in which that money never left; paid in on
// top of it, it would come from nothing. So for a minute after a booking out the numbers of the account are remembered, each with how much
// of the mods' money had left by then. After a load the number says which of these moments the save is from.
//
// Whether a booking out has left the account only its number tells, and what is earned in the same moment hides it. So for the first seconds
// it is looked at in every tick. When nobody could look then, and the number is another one afterwards, the money has left: the game took the
// booking, and it needs less than a second for it. Only a number that was watched all the time and never fell says that it is still there.
class Past {  // of one person
public:
    static constexpr uint64_t kMinute = 60000, kShows = 5000;  // ms; what has not left within the second one the game did not carry out
    static constexpr std::size_t kMost = 512;
    bool any() const { return !moments_.empty(); }
    int64_t openBefore() const { return open_ ? openBefore_ : 0; }               // a booking out that has not shown yet: the number before it, else 0
    // The number for BankLater, which pays back as soon as less is there than before: a booking out that has not shown has not left, whatever
    // else was spent since.
    int64_t forLater(int64_t holds) const { return holds < 0 ? holds : std::max(holds, openBefore()); }
    int64_t stillThere() const { return std::max<int64_t>(0, taken_ - left_); }  // taken out by mods, and all the same in the account
    bool leaves(uint64_t now) const { return open_ && now - since_ < kShows; }   // look at the number in every tick
    void booked(int64_t before, int64_t change, uint64_t now) {  // the game took a booking; change below 0: money out
        if (change >= 0 && !any()) return;
        if (any()) read(before, now);
        else remember(before, 0, now);
        if (change < 0 && open_) stillSince_ = now;  // the one before never showed
        if (change < 0) open_ = -change, openBefore_ = before, taken_ += open_, since_ = now, last_ = before, lastAt_ = now, away_ = false;
        remember(before + change, change < 0 ? left_ + open_ : left_, now);  // as it will look, should a load come before it is read
    }
    void seen() { left_ += open_, open_ = 0; }  // the booking out has shown
    void read(int64_t holds, uint64_t now) {    // the number of now, below 0: none
        if (!any() || holds < 0) return;
        if (load_ == kSurely || (load_ && !open_)) find(holds), since_ = stillSince_ = now;
        else if (open_ && (holds <= openBefore_ - open_ || (lastAt_ - since_ < kShows && (away_ ? holds != last_ : holds - last_ <= -open_)))) seen();
        load_ = 0, last_ = holds, lastAt_ = now, away_ = false;
        remember(holds, left_, now);
    }
    void away() { away_ = true; }  // nobody can look: no body, a load, the other person
    // surely: a loading screen. Without one only your body was gone for a moment, and that may be a mere return to life in the same game.
    void load(bool surely) {
        if (any()) load_ = surely ? kSurely : std::max(load_, 1);
    }
    void settled(int64_t amount) {  // so much of what is still there was not paid in on top. The rest may be asked for later
        taken_ -= amount;
        if (!stillThere()) open_ = 0;
    }
    void expire(uint64_t now) {
        while (moments_.size() > 1 && now - moments_[1].at >= kMinute) moments_.pop_front();
        if (now - stillSince_ >= kMinute) taken_ = std::min(taken_, left_ + open_);
        if (now - since_ >= kMinute) *this = Past{};
    }
private:
    static constexpr int kSurely = 2;
    struct Moment {
        int64_t holds, left;
        uint64_t at;  // since when
    };
    void remember(int64_t holds, int64_t left, uint64_t now) {
        if (any() && moments_.back().holds == holds && moments_.back().left == left) return;
        if (moments_.size() >= kMost) moments_.pop_front();
        moments_.push_back({holds, left, now});
    }
    // The last moment with this very number. When there is none, the save is older than all of them. But without a loading screen the game went
    // on, and paid something in or took something meanwhile: what had left stays gone, however much there is now.
    void find(int64_t holds) {
        const Moment* is = nullptr;
        for (const Moment& m : moments_)
            if (m.holds == holds) is = &m;
        if (!is && load_ == kSurely)
            for (const Moment& m : moments_)
                if (!is || m.left < is->left) is = &m;
        if (is) left_ = is->left;
        open_ = 0;
    }
    std::deque<Moment> moments_;
    int64_t taken_ = 0, left_ = 0;       // by mods in all; of that gone from the account in the game as it is now
    int64_t open_ = 0, openBefore_ = 0;  // the whole booking, also when a part of it was settled
    int64_t last_ = 0;                   // the number at the last look, and when that was; of use while open_
    uint64_t lastAt_ = 0;
    bool away_ = false;                  // nobody could look since
    uint64_t since_ = 0;                 // when the last booking out or load was
    uint64_t stillSince_ = 0;            // when something came back or never showed
    int load_ = 0;                       // one came, and no number has been read since
};

// ---- Goods that are gone and still counted ----------------------------------------------------------------------------
// The game takes goods out of the bag a moment after it has accepted the booking. Whoever asks before the count shows it would get the same
// goods a second time. So a booking out is taken off the count until it has shown: the count came down to what is left then, or fell by at
// least as much between two looks. What comes in meanwhile may hide that; then a few seconds long fewer count as there than there are, and
// never more, unless the player uses up as many himself in that very moment.
class Leaving {  // of one person
public:
    static constexpr uint64_t kPatience = 5000;  // ms; what has not shown by then the game did not carry out
    bool any() const { return !list_.empty(); }
    // How many are really left when the count says `have` (below 0: it cannot be read, and nothing can be said).
    int64_t left(uint32_t goods, int64_t have, uint64_t now) {
        const auto forget = [this](auto over) { list_.erase(std::remove_if(list_.begin(), list_.end(), over), list_.end()); };
        forget([now](const One& o) { return now >= o.until; });
        std::vector<One*> these;
        for (One& o : list_)
            if (o.goods == goods) these.push_back(&o);
        if (have < 0 || these.empty()) return have;
        // The game takes them in this order. So when one has shown those before it have as well, and a fall belongs to the first that has not.
        std::size_t shown = 0;
        for (std::size_t i = 0; i < these.size(); ++i)
            if (have <= these[i]->then) shown = i + 1;
        int64_t fell = these[0]->last - have, left = have;
        for (std::size_t i = 0; i < these.size(); ++i) {
            if (i < shown || (i == shown && fell >= these[i]->amount)) shown = std::max(shown, i + 1), fell -= these[i]->amount, these[i]->amount = 0;
            left -= these[i]->amount, these[i]->last = have;
        }
        forget([](const One& o) { return o.amount == 0; });
        return std::max<int64_t>(0, left);
    }
    void booked(uint32_t goods, int64_t have, int64_t amount, uint64_t now) {  // the game took a booking out; have: the count right before
        const int64_t then = left(goods, have, now) - amount;
        list_.push_back({goods, amount, then, have, now + kPatience});
    }
    template <class Count>
    void look(Count count, uint64_t now) {  // every tick, so that a fall is seen as one
        std::vector<uint32_t> goods;
        for (const One& o : list_)
            if (std::find(goods.begin(), goods.end(), o.goods) == goods.end()) goods.push_back(o.goods);
        for (const uint32_t one : goods) left(one, count(one), now);
    }
private:
    struct One {
        uint32_t goods;
        int64_t amount, then, last;  // then: the count when it has shown; last: at the look before
        uint64_t until;
    };
    std::vector<One> list_;  // in the order the game took them
};

// ---- Goods that wait for their turn -----------------------------------------------------------------------------------
struct Wish {
    uint32_t goods = 0;
    int count = 0;  // below 0: out of the bag
    std::string name;
};
struct Order {
    Wish wish;
    int left = 0;         // pieces that are still to be booked, without a sign
    int batch = 0;        // orders of one click belong together
    bool mod = false;
    bool alone = false;   // in a transaction of its own: together with others the game did not take it
    uint64_t since = 0;   // when its turn came
};
struct Piece {
    std::size_t order;
    int count;
};
class GoodsLine {  // of one person
public:
    static constexpr std::size_t kMost = 64, kMostOfMods = 8;
    static constexpr uint64_t kPatience = 20000;  // ms the first one may be put off (a load, a cutscene, the other person is played)
    std::deque<Order> list;
    Leaving leaving;  // those that had their turn and are still counted
    bool room(bool mod, std::size_t more) const {
        std::size_t mods = 0;
        for (const Order& o : list) mods += o.mod;
        return list.size() + more <= kMost && (!mod || mods + more <= kMostOfMods);
    }
    void add(const Wish& wish, int batch, bool mod, uint64_t now) { list.push_back({wish, wish.count < 0 ? -wish.count : wish.count, batch, mod, false, now}); }
    // How many of these goods are left for a further one, when so many are there now. Who wants more than there is gets none and takes none
    // from the others; whether something finds room nobody knows, so what comes in does not add to what is there.
    int64_t after(uint32_t goods, int64_t have) const {
        int64_t then = have;
        for (const Order& o : list) {
            if (o.wish.goods != goods) continue;
            if (o.wish.count > 0) then += o.left;
            else if (then >= o.left) then -= o.left;
        }
        return std::min(have, then);
    }
    // The same when the count says `have`, 0 or more, and may not show yet what is on its way out. That is taken off last: whether those that
    // wait get theirs is judged by the count, or one that was promised already would be given away again as soon as fewer count as there.
    int64_t left(uint32_t goods, int64_t have, uint64_t now) {
        const int64_t gone = have - leaving.left(goods, have, now);
        return std::max<int64_t>(0, after(goods, have) - gone);
    }
    // What the next transaction holds: from the front, what goes in, up to 25 pieces. Out goes one order at a time.
    std::vector<Piece> next() const {
        std::vector<Piece> pieces;
        int space = kPiecesInOne;
        for (std::size_t i = 0; i < list.size() && space > 0; ++i) {
            const Order& o = list[i];
            const bool own = o.alone || o.wish.count < 0;
            if (own && i) break;
            pieces.push_back({i, std::min(o.left, space)});
            space -= pieces.back().count;
            if (own) break;
        }
        return pieces;
    }
    bool impatient(uint64_t now) const { return !list.empty() && now - list.front().since >= kPatience; }
    void drop(uint64_t now) {  // the first one goes, the turn of the next one begins
        if (list.empty()) return;
        list.pop_front();
        if (!list.empty()) list.front().since = now;
    }
};

// ---- Why a file could not be copied -----------------------------------------------------------------------------------
// In our own words: those of Windows come in its language and its code page, and the screen wants UTF-8. code: an error number of Windows.
inline std::string fileTrouble(int code) {
    switch (code) {
    case 2:
    case 3: return "a file or folder is gone";
    case 5:
    case 19: return "Windows does not allow it";
    case 32:
    case 33: return "another program holds a file";
    case 39:
    case 112: return "the disk is full";
    default: return "Windows error " + std::to_string(code);
    }
}

}  // namespace vinco::ledger
