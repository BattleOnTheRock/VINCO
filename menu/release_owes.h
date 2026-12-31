// Release test: what a run owes the player when the game closes in the middle of a booking (the parts "money", "homes" and the bail of
// "custody"). No game, no Windows in here; tests/releaseclosetest.cpp tries it.
//
// The parts book money and book it back a few seconds later. In between the game may save by itself (a booking of the account is a
// save), and when it closes then, the save holds less than the player had. So a debt is written to VINCO_ReleaseTestOwes.txt BEFORE
// the booking is asked for, and struck when the money is seen back. A save that was written in between is known by whom you play, by
// its clock and by its money (as menu/keep_round.h knows the saves a round left behind): only in such a save anything is booked, and
// there the money goes back to what it was, never more than the test took (vhestate::GiveBack). So nothing is paid twice:
//   closed before the booking came      the save looks as before the test: it is none of the debt's, nothing is booked
//   closed between booking and strike   the money is back, the save looks as before: nothing is booked
//   started twice                       paid at the first start and struck; or not struck, then the save looks as before
//   another save, an older one          not the debt's clock and money: nothing is booked, the debt waits for its own save
// A booking the game refuses is asked for again; the debt stays in the file until the money was seen back, or 30 days.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "estate_core.h"

namespace vhowes {
constexpr int64_t kDaysKept = 30;  // real days: after that the save it was written for is not looked for any more
constexpr size_t kMostDebts = 40, kMostSeen = 16;
constexpr int64_t kMinutesBefore = 1, kMinutesAfter = 10;  // of the game's clock, as vhround::Owed: the save is written a moment after the booking

struct Seen { int64_t minute = -1, cash = -1, bank = -1; };  // how a save looks that was written with the debt in it
struct Debt {
    int id = 0;
    std::string part;                // "money", "homes", "bail": for the lines of the log. One word.
    int who = -1;                    // host::bodyWho() when it was booked
    int64_t wallet = 0, bank = 0;    // before the test's booking: the money goes back to this
    int64_t most = 0, sale = 0;      // never more is given than MOST, never more is taken out of the wallet again than SALE
    int64_t day = 0;                 // the real day it was written, days since 1970
    std::vector<Seen> seen;
    // The save that is played is one of this debt's.
    bool holds(int whoNow, int64_t minute, int64_t cash, int64_t bankNow) const {
        if (whoNow != who || minute < 0 || cash < 0 || bankNow < 0) return false;
        if (cash == wallet && bankNow == bank) return false;  // as before the test: nothing is owed in it
        for (const Seen& s : seen)
            if (s.cash == cash && s.bank == bankNow && minute >= s.minute - kMinutesBefore && minute <= s.minute + kMinutesAfter) return true;
        return false;
    }
    // While the debt is open the money moved: a save from now on looks like this. True: the file has to be written again.
    bool saw(int64_t minute, int64_t cash, int64_t bankNow) {
        if (minute < 0 || cash < 0 || bankNow < 0 || (cash == wallet && bankNow == bank)) return false;
        for (Seen& s : seen)
            if (s.cash == cash && s.bank == bankNow) {
                if (minute <= s.minute + kMinutesAfter / 2) return false;  // still known by this line
                return s.minute = minute, true;
            }
        if (seen.size() >= kMostSeen) seen.erase(seen.begin() + (seen.size() > 2 ? 2 : 0));  // the ways it began with stay
        seen.push_back({minute, cash, bankNow});
        return true;
    }
    vhestate::GiveBack back() const {
        vhestate::GiveBack g;
        g.wallet = wallet, g.bank = bank, g.most = most, g.sale = sale;
        return g;
    }
};
// A purchase of PRICE dollars that the wallet or the account pays: the two ways a save may look right after it.
inline Debt purchase(const std::string& part, int who, int64_t minute, int64_t wallet, int64_t bank, int64_t price, int64_t sale, int64_t day) {
    Debt d;
    d.part = part, d.who = who, d.wallet = wallet, d.bank = bank, d.most = price, d.sale = sale, d.day = day;
    if (price > 0 && wallet >= price) d.seen.push_back({minute, wallet - price, bank});
    if (price > 0 && bank >= price) d.seen.push_back({minute, wallet, bank - price});
    return d;
}
// The game's own arrest: FEE out of the account and what is in the wallet, both at once. MOST: no more than that goes back.
inline Debt arrested(int who, int64_t minute, int64_t wallet, int64_t bank, int64_t fee, int64_t most, int64_t day) {
    Debt d = purchase("arrest", who, minute, wallet, bank, fee, 0, day);
    if (fee > 0 && wallet > 0 && bank >= fee) d.seen.push_back({minute, 0, bank - fee});
    return d.most = most, d;
}
// One booking of CHANGE dollars into (or out of) the wallet or the account, which the test books back.
inline Debt booking(const std::string& part, int who, int64_t minute, int64_t wallet, int64_t bank, bool account, int64_t change, int64_t day) {
    Debt d;
    d.part = part, d.who = who, d.wallet = wallet, d.bank = bank, d.day = day;
    d.most = change < 0 ? -change : 0, d.sale = !account && change > 0 ? change : 0;
    if (account && change > 0) return d;  // money into the account is nothing the test does; it could not be taken back by these rules
    d.seen.push_back({minute, account ? wallet : wallet + change, account ? bank + change : bank});
    return d;
}

struct Book {
    std::vector<Debt> debts;
    int add(Debt d) {  // 0: it has no way a save could look, so nothing could ever be given back by it
        if (d.seen.empty()) return 0;
        int id = 1;
        for (const Debt& o : debts) id = std::max(id, o.id + 1);
        d.id = id;
        debts.push_back(std::move(d));
        if (debts.size() > kMostDebts) debts.erase(debts.begin());
        return id;
    }
    Debt* find(int id) {
        for (Debt& d : debts) if (d.id == id) return &d;
        return nullptr;
    }
    bool strike(int id) {
        const size_t before = debts.size();
        debts.erase(std::remove_if(debts.begin(), debts.end(), [id](const Debt& d) { return d.id == id; }), debts.end());
        return debts.size() != before;
    }
    int tooOld(int64_t today) {  // how many went
        const size_t before = debts.size();
        debts.erase(std::remove_if(debts.begin(), debts.end(), [today](const Debt& d) { return today - d.day > kDaysKept; }), debts.end());
        return static_cast<int>(before - debts.size());
    }
    const Debt* held(int who, int64_t minute, int64_t cash, int64_t bank) const {  // the newest first: it was booked last
        for (auto d = debts.rbegin(); d != debts.rend(); ++d) if (d->holds(who, minute, cash, bank)) return &*d;
        return nullptr;
    }
    // A line a debt: debt id part who wallet bank most sale day, then minute cash bank for each way a save may look.
    std::string text() const {
        std::ostringstream out;
        out << "# VINCO release test: money a run still owes you in a save that was written in the middle of a booking. It is booked back when\n"
               "# that save is played, and this file goes when nothing is owed any more. Do not change it.\n";
        for (const Debt& d : debts) {
            out << "debt " << d.id << ' ' << (d.part.empty() ? "-" : d.part) << ' ' << d.who << ' ' << d.wallet << ' ' << d.bank << ' ' << d.most << ' ' << d.sale << ' ' << d.day;
            for (const Seen& s : d.seen) out << ' ' << s.minute << ' ' << s.cash << ' ' << s.bank;
            out << '\n';
        }
        return out.str();
    }
    // A line that cannot be read is left out: a debt with a wrong number in it would book wrong money.
    void read(const std::string& text) {
        debts.clear();
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);) {
            std::istringstream l(line);
            std::string word;
            Debt d;
            if (!(l >> word) || word != "debt" || !(l >> d.id >> d.part >> d.who >> d.wallet >> d.bank >> d.most >> d.sale >> d.day)) continue;
            bool good = d.id > 0 && d.wallet >= 0 && d.bank >= 0 && d.most >= 0 && d.sale >= 0;
            for (Seen s; l >> s.minute;) {
                if (!(l >> s.cash >> s.bank) || s.cash < 0 || s.bank < 0) { good = false; break; }
                if (d.seen.size() < kMostSeen) d.seen.push_back(s);
            }
            if (good && !d.seen.empty() && debts.size() < kMostDebts) debts.push_back(std::move(d));
        }
    }
};

// ---- After a start of the game: the look at the save that is played, and the way the money goes back. One look a second while you
// play and no run is on. No game in here: release_owes.inc feeds it and does what it says.
struct Now {
    uint64_t ms = 0;    // a clock that goes on
    int load = 0;       // another number for every save that is loaded
    int who = -1;
    int64_t minute = -1, cash = -1, bank = -1;
    bool busy = false;  // another booking is under way
};
struct Act {
    enum What {
        NONE,
        FOUND,     // this save was written with the debt in it: the money goes back from now on
        BANK,      // book AMOUNT into the account (and call refused() if the game does not take it)
        WALLET,    // book AMOUNT into the wallet; less than zero: out of it
        PAID,      // seen back and struck: say so
        NOT_PAID,  // not back within the minute it has: the debt stays, and it is tried again
        MOVED      // the money moved otherwise meanwhile: what is owed cannot be told from your own money any more; the debt stays for its save
    } what = NONE;
    int64_t amount = 0;
    int debt = 0;
    bool write = false;  // the book changed: the file has to be written
};
class Settle {
public:
    static constexpr uint64_t kLookMs = 15000, kTryMs = 60000, kAgainMs = 30000, kBookedMs = 6000;
    bool pays() const { return debt_ != 0; }
    // MINE: debts of this start of the game. Their parts give the money back themselves.
    Act look(Book& book, const std::set<int>& mine, const Now& n) {
        if (n.minute < 0 || n.cash < 0 || n.bank < 0) return {};
        if (n.load != load_) *this = Settle(), load_ = n.load, lookUntil_ = n.ms + kLookMs;  // the clock of a save counts only right after it was loaded
        if (!debt_) {
            if (n.ms > lookUntil_) return {};
            const Debt* d = book.held(n.who, n.minute, n.cash, n.bank);
            if (!d || mine.count(d->id)) return {};
            debt_ = d->id, give_ = d->back(), trying_ = true, until_ = n.ms + kTryMs, askAt_ = n.ms;
            return {Act::FOUND, 0, debt_};
        }
        Debt* d = book.find(debt_);
        if (!d) return debt_ = 0, Act{};
        if (trying_) {
            const bool late = n.ms > until_;
            if (n.busy || n.ms < askAt_) return late ? fail(*d, n) : seen(*d, n, {});
            const vhestate::GiveBack::Step step = give_.next(n.cash, n.bank);
            using Step = vhestate::GiveBack::Step;
            if (step.what == Step::DONE) {
                const int id = debt_;
                book.strike(id);
                debt_ = 0, trying_ = false, lookUntil_ = n.ms + kLookMs;  // the same save may hold a second debt
                return {Act::PAID, 0, id, true};
            }
            if (step.what == Step::GIVE_UP || late) return fail(*d, n);
            if (step.what == Step::WAIT) return seen(*d, n, {});
            asked_ = step, askAt_ = n.ms + kBookedMs;  // the game books a moment later: only then it is read again
            return seen(*d, n, {step.what == Step::BANK ? Act::BANK : Act::WALLET, step.amount, debt_});
        }
        // between two tries: the money has to stand as the last try left it, else it is not the debt's alone any more
        if (n.cash != cash_ || n.bank != bank_) return debt_ = 0, lookUntil_ = 0, Act{Act::MOVED, 0, d->id};
        if (n.ms >= againAt_ && !n.busy) give_ = d->back(), trying_ = true, until_ = n.ms + kTryMs, askAt_ = n.ms;
        return seen(*d, n, {});
    }
    void refused(uint64_t ms) { give_.refused(asked_), askAt_ = ms + 1000; }  // the booking look() asked for was not taken: asked again
private:
    // As long as the debt is open, the money as it stands is what a save holds that the game writes now: so it is known at the next start.
    static Act seen(Debt& d, const Now& n, Act act) { return act.write = d.saw(n.minute, n.cash, n.bank), act; }
    Act fail(Debt& d, const Now& n) {
        trying_ = false, cash_ = n.cash, bank_ = n.bank, againAt_ = n.ms + kAgainMs;
        return seen(d, n, {std::exchange(told_, true) ? Act::NONE : Act::NOT_PAID, 0, d.id});
    }
    int load_ = -1, debt_ = 0;
    bool trying_ = false, told_ = false;
    uint64_t lookUntil_ = 0, until_ = 0, askAt_ = 0, againAt_ = 0;
    int64_t cash_ = -1, bank_ = -1;
    vhestate::GiveBack give_;
    vhestate::GiveBack::Step asked_;
};
}  // namespace vhowes
