// The account book of all mods: every dollar a mod moved with vh.cash_add, vh.cash_take, vh.bank_add and vh.bank_take, with the game's time,
// the mod and its reason. The menu writes it, no mod can leave it out, and it never changes money. (menu/game/ledger.* is what books.)
// It belongs to the save: its text lies in the states of the saves like the store of a mod (save_pages.inc), so after a load it is the book
// of that save. No game, no Lua, no disk: tests/accountbooktest.cpp.
//
// - Bounded: beyond kMost entries the oldest one goes into the sum "from before", so a balance stays right to the dollar.
// - A booking may wait for its turn, fit only in part or be given up, while the mod was told that it comes. So the entry is written at once
//   and settled later: what did not come gets an entry of its own. What still waits is in no text: a save made now does not hold that money.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "save_core.h"  // blobName: the last line says whether the text is whole

namespace vhbook {

enum Pot { CASH, BANK, TIED, UNEXPLAINED, kPots };  // the last two are notes: no money moves with them
inline constexpr const char* kPotWords[] = {"cash", "bank", "tied", "unexplained"};
inline constexpr const char* kWhoWords[] = {"", "jason", "lucia"};  // by Entry::who + 1
inline constexpr const char* kNotBooked = "did not go through";     // the entry that takes back what never came
inline constexpr const char* kHead = "vinco account book 1";
inline constexpr const char* kStoreName = ":account-book";          // among the stores of a state; no folder can be called that
constexpr size_t kMost = 2000, kModMost = 60, kWhyMost = 80, kTextMost = 1u << 20;

inline int potOf(const std::string& word) {
    for (int i = 0; i < kPots; ++i) if (word == kPotWords[i]) return i;
    return -1;
}
struct Entry {
    uint32_t id = 0;
    int64_t minute = -1;  // of the game's own clock, day * 1440; -1: it could not be read
    int who = -1;         // 0 Jason, 1 Lucia: each has a wallet and an account
    int pot = CASH;
    int64_t sum = 0;      // above 0: it came in
    std::string mod, why;
    uint32_t ticket = 0;  // above 0: not settled yet
};
struct Sums {
    int64_t pot[kPots] = {};
    uint32_t count = 0;
    uint32_t waits = 0;   // of these, how many are still on their way
};
struct Wish {             // what somebody wants to see
    int64_t since = INT64_MIN, until = INT64_MAX;  // minutes, both count
    std::string mod;      // "": all
    int pot = -1, who = -2;                        // -1 and -2: all
    bool all() const { return since == INT64_MIN && until == INT64_MAX && mod.empty(); }
    bool fits(const Entry& e) const { return e.minute >= since && e.minute <= until && (mod.empty() || e.mod == mod) && (pot < 0 || e.pot == pot) && (who < -1 || e.who == who); }
};

class Book {
public:
    // Writes it down; its number. TICKET: it is settled later.
    uint32_t add(Entry e, uint32_t ticket = 0) {
        clean(e.mod, kModMost), clean(e.why, kWhyMost);
        e.id = ++last_, e.ticket = ticket;
        if (e.who < -1 || e.who > 1) e.who = -1;
        if (ticket) waits_[ticket] = e;
        list_.push_back(std::move(e));
        if (list_.size() > kMost) {
            const auto oldest = std::find_if(list_.begin(), list_.end(), [](const Entry& one) { return !one.ticket; });
            if (oldest != list_.end()) before_[oldest->who + 1].pot[oldest->pot] += oldest->sum, ++before_[oldest->who + 1].count, list_.erase(oldest);
        }
        ++changes_;
        return last_;
    }
    // CAME: what the game really moved for this ticket, with its sign; 0: nothing. The number of the entry this made, 0 for none.
    uint32_t settle(uint32_t ticket, int64_t came) {
        const auto it = waits_.find(ticket);
        if (it == waits_.end()) return 0;
        Entry e = it->second;
        waits_.erase(it);
        ++changes_;
        const auto here = std::find_if(list_.begin(), list_.end(), [ticket](const Entry& one) { return one.ticket == ticket; });
        if (here != list_.end()) {
            here->ticket = 0;
            if (came == e.sum) return 0;
            e.sum = came - e.sum, e.why = kNotBooked;
            return add(std::move(e));
        }
        if (!came) return 0;  // the book of another save came meanwhile, and nothing was moved in it
        e.sum = came;
        return add(std::move(e));
    }
    const std::deque<Entry>& entries() const { return list_; }  // the oldest first
    const Entry* find(uint32_t id) const {
        const auto it = std::find_if(list_.rbegin(), list_.rend(), [id](const Entry& e) { return e.id == id; });
        return it == list_.rend() ? nullptr : &*it;
    }
    // The newest MOST that fit, the newest first; and the sums of all that fit. Those from before count when neither time nor mod is asked for.
    std::vector<const Entry*> look(const Wish& w, size_t most, Sums* sums = nullptr) const {
        std::vector<const Entry*> out;
        Sums all;
        if (w.all())
            for (int who = -1; who <= 1; ++who)
                if (w.who < -1 || w.who == who) {
                    for (int p = 0; p < kPots; ++p) if (w.pot < 0 || w.pot == p) all.pot[p] += before_[who + 1].pot[p];
                    if (w.pot < 0) all.count += before_[who + 1].count;
                }
        for (auto it = list_.rbegin(); it != list_.rend(); ++it) {
            if (!w.fits(*it)) continue;
            all.pot[it->pot] += it->sum, ++all.count, all.waits += it->ticket != 0;
            if (out.size() < most) out.push_back(&*it);
        }
        if (sums) *sums = all;
        return out;
    }
    uint32_t changes() const { return changes_; }  // grows with every change: whoever keeps the file goes by it
    bool empty() const { return !last_; }

    // The whole book as text, "" for one in which nothing ever stood. What still waits is left out.
    std::string text() const {
        if (empty()) return {};
        std::string t = std::string(kHead) + "\nlast " + std::to_string(last_) + "\n";
        for (int i = 0; i < 3; ++i) {
            const Sums& s = before_[i];
            if (!s.count) continue;
            t += "before " + std::to_string(i - 1) + " " + std::to_string(s.count);
            for (const int64_t v : s.pot) t += " " + std::to_string(v);
            t += "\n";
        }
        for (const Entry& e : list_)
            if (!e.ticket) t += std::to_string(e.id) + " " + std::to_string(e.minute) + " " + std::to_string(e.who) + " " + std::to_string(e.pot) + " " + std::to_string(e.sum) + "\t" + e.mod + "\t" + e.why + "\n";
        return t + "end " + vhsave::blobName(t) + "\n";
    }
    // All of it, or nothing: false leaves the book as it is. "" is an empty book: a save from before there was one. What waits goes on waiting.
    bool read(const std::string& t) {
        Book b;
        if (!t.empty() && !b.parse(t)) return false;
        list_ = std::move(b.list_), last_ = b.last_;
        for (int i = 0; i < 3; ++i) before_[i] = b.before_[i];
        ++changes_;
        return true;
    }

private:
    static void clean(std::string& s, size_t most) {
        for (char& c : s) if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F) c = ' ';
        if (s.size() <= most) return;
        while (most && (static_cast<unsigned char>(s[most]) & 0xC0) == 0x80) --most;  // never inside a character
        s.resize(most);
    }
    static bool numbers(const std::string& line, size_t from, int64_t* out, int count) {  // exactly so many, one blank between two
        const char* p = line.c_str() + from;
        for (int i = 0; i < count; ++i) {
            char* end = nullptr;
            if (*p != '-' && (*p < '0' || *p > '9')) return false;
            out[i] = std::strtoll(p, &end, 10);
            if (end == p || (i + 1 < count && *end != ' ')) return false;
            p = i + 1 < count ? end + 1 : end;
        }
        return *p == 0;
    }
    bool parse(const std::string& t) {
        const size_t last = t.rfind("end ");
        if (t.size() > kTextMost || last == std::string::npos || !last || t.compare(last, std::string::npos, "end " + vhsave::blobName(t.substr(0, last)) + "\n") != 0) return false;
        int number = 0;
        for (size_t from = 0; from < last; ++number) {
            const size_t to = t.find('\n', from);
            const std::string line = t.substr(from, to - from);
            from = to + 1;
            int64_t v[6] = {};
            if (number == 0) {
                if (line != kHead) return false;
            } else if (number == 1) {
                if (line.rfind("last ", 0) != 0 || !numbers(line, 5, v, 1) || v[0] < 1 || v[0] > UINT32_MAX) return false;
                last_ = static_cast<uint32_t>(v[0]);
            } else if (line.rfind("before ", 0) == 0) {
                if (!numbers(line, 7, v, 2 + kPots) || v[0] < -1 || v[0] > 1) return false;
                Sums& s = before_[v[0] + 1];
                s.count = static_cast<uint32_t>(v[1]);
                for (int p = 0; p < kPots; ++p) s.pot[p] = v[2 + p];
            } else {
                const size_t one = line.find('\t'), two = one == std::string::npos ? one : line.find('\t', one + 1);
                if (two == std::string::npos || !numbers(line.substr(0, one), 0, v, 5)) return false;
                if (v[0] < 1 || v[0] > last_ || v[2] < -1 || v[2] > 1 || v[3] < 0 || v[3] >= kPots || list_.size() >= 2 * kMost) return false;
                Entry e;
                e.id = static_cast<uint32_t>(v[0]), e.minute = v[1], e.who = static_cast<int>(v[2]), e.pot = static_cast<int>(v[3]), e.sum = v[4];
                e.mod = line.substr(one + 1, two - one - 1), e.why = line.substr(two + 1);
                list_.push_back(std::move(e));
            }
        }
        return number >= 2;
    }

    std::deque<Entry> list_;
    Sums before_[3];                   // of those that were too many, by who + 1
    std::map<uint32_t, Entry> waits_;  // by ticket: the same entries once more, because another book may take the place of this one
    uint32_t last_ = 0, changes_ = 0;
};

}  // namespace vhbook
