// "Does it last?", asked in the game with nobody at the keyboard (the words keep-1 and keep-2 of VINCO_ReleaseTest.txt).
//   k1   the player's own data go aside; a few small things are bought (better-life/keep.lua); the game saves by itself; the mark is written
//   k2   after a new start: are they still there, and the money? One real death. The same again. Sold and given back. The player's data are put back
// This file decides; menu/release_keep.inc does it in the game, tests/keeptest.cpp plays it outside with the real mods. Nothing in here saves
// or loads the game. When something breaks off, the mark says so, and the next start puts everything back before any mod runs.
//
// Lines of the log: "ROUND k1 begun: ...", "ROUND k1 question <name> done: answered|unclear|skipped <n> s", "ROUND k1 waits: ...",
// "ROUND k1 over: <a> answered, <b> unclear, <c> skipped, <d> left", the same with k2; values "keep: <thing>: before .. after .. expected ..".
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "file_core.h"

namespace vhround {
namespace fs = std::filesystem;
using Fields = std::map<std::string, std::string>;

// ---- What is bought: entries of keep.lua, all of Better Life. COSTS: no more than this may go; a thing is left out when the player has less
struct Thing { const char* id; const char* part; int64_t costs; bool sells; bool undo; };
constexpr Thing kThings[] = {
    {"outdoors:provisions", "outdoors", 200, false, false},   // food for the camp
    {"city:daypass", "city-services", 100, false, false},     // a ticket for a day
    {"city:camping", "city-services", 200, false, false},     // a permit of the town hall
    {"shops:goods", "shops", 100, false, true},               // from the shelf into the game's own bag
    {"shops:gadget-stamps", "shops", 200, false, false},      // a thing that only the part keeps
    {"shops:hotel-small", "shops", 300, false, false},        // a room for the night
    {"outdoors:course", "outdoors", 100, false, false},       // the hunting course: it counts for as long as you live
    {"economy:term", "economy", 2100, false, false},          // a contract: money the bank keeps for ten days
    {"economy:loan", "economy", 0, false, false},             // a contract that brings money
    {"home:home", "home", 40000, true, false},                // a home, and sold again
};
constexpr const char* kPocketMoney = "the money";
inline std::string nameOf(const std::string& id) { std::string s = id; std::replace(s.begin(), s.end(), ':', '-'); return s; }

// ---- The mark: what the first round leaves for the second, and what the next start has to know
struct Mark : Fields {
    std::string text() const {
        std::string all = "VINCO keep round 1\n";
        for (const auto& [key, value] : *this) all += key + "=" + value + "\n";
        return all;
    }
    bool read(const std::string& text) {
        clear();
        std::istringstream in(text);
        std::string l;
        if (!std::getline(in, l) || l.rfind("VINCO keep round 1", 0) != 0) return false;
        while (std::getline(in, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            if (const size_t eq = l.find('='); eq != std::string::npos) (*this)[l.substr(0, eq)] = l.substr(eq + 1);
        }
        return true;
    }
    int64_t number(const std::string& key, int64_t none = -1) const { const auto it = find(key); return it == end() ? none : std::strtoll(it->second.c_str(), nullptr, 10); }
    std::string word(const std::string& key) const { const auto it = find(key); return it == end() ? std::string() : it->second; }
};

// ---- The player's data aside and back. A store that was not there before is gone afterwards.
struct Aside {
    fs::path from, to;                      // the folder with VINCO and scripts in it; the folder of the copies
    // What is the player's: the stores and settings of all mods, the states of the saves, the books beside the menu, which mods are on.
    static std::set<std::string> listOf(const fs::path& root) {
        std::set<std::string> all;
        std::error_code e;
        const auto each = [&e](const fs::path& in, const std::function<void(const std::string&, const fs::path&)>& f) {
            for (fs::directory_iterator it(in, e), end; !e && it != end; it.increment(e)) f(it->path().filename().u8string(), it->path());
            e.clear();
        };
        each(root / "scripts", [&](const std::string& mod, const fs::path& home) {
            for (const char* name : {"store.json", "settings.json"}) if (fs::is_regular_file(home / name, e)) all.insert("scripts/" + mod + "/" + name);
        });
        each(root / "VINCO", [&](const std::string& name, const fs::path& file) {
            const bool text = name.rfind("VINCO_", 0) == 0 && file.extension() == ".txt" && name != "VINCO_ReleaseTest.txt";
            if ((text || name == "account-book.txt" || name == "VINCO_LuaMods.ini") && fs::is_regular_file(file, e)) all.insert("VINCO/" + name);
        });
        each(root / "VINCO" / "save-states", [&](const std::string& name, const fs::path& file) { if (fs::is_regular_file(file, e)) all.insert("VINCO/save-states/" + name); });
        return all;
    }
    static bool goesWhenNew(const std::string& way) { return way.rfind("scripts/", 0) == 0 || way.rfind("VINCO/save-states/", 0) == 0; }
    // A line of whole.txt as listOf makes them: below scripts or VINCO, every step a plain name. The list is a file, and a line of it
    // that led elsewhere ("VINCO/../../x") would be written there.
    static bool ours(const std::string& way) {
        if (way.rfind("scripts/", 0) != 0 && way.rfind("VINCO/", 0) != 0) return false;
        for (size_t at = 0; at <= way.size();) {
            const size_t slash = std::min(way.find('/', at), way.size());
            if (!filecore::oneStep(std::string_view(way).substr(at, slash - at))) return false;
            at = slash + 1;
        }
        return true;
    }
    // Every copy is compared with what it was made from. Only then "whole.txt" is written, and only with it anything is ever put back.
    bool take(std::string* why) const {
        std::error_code e;
        filecore::settle();
        if (fs::exists(to / "whole.txt", e)) return *why = "an older copy is still there", false;
        fs::remove_all(to, e), fs::create_directories(to / "files", e);
        std::string list;
        for (const std::string& way : listOf(from)) {
            const fs::path there = to / "files" / fs::u8path(way);
            std::string was, is;
            fs::create_directories(there.parent_path(), e);
            if (filecore::readWhole(from / fs::u8path(way), was) != filecore::Read::done || !filecore::writeWhole(there, was) || filecore::readWhole(there, is) != filecore::Read::done || is != was)
                return *why = way + " could not be copied", false;
            list += way + "\n";
        }
        if (!filecore::writeWhole(to / "whole.txt", list)) return *why = "the list of the copies could not be written", false;
        return true;
    }
    bool there() const { std::error_code e; return fs::exists(to / "whole.txt", e); }
    bool back(std::string* why) const {     // may be done again when it broke off; the copies stay until all of it is in its place
        std::error_code e;
        std::string list, way, bad;
        filecore::settle();
        if (filecore::readWhole(to / "whole.txt", list) != filecore::Read::done) return *why = "there is no whole copy", false;
        std::set<std::string> mine;
        std::istringstream in(list);
        while (std::getline(in, way)) if (!way.empty()) mine.insert(way);
        for (const std::string& one : mine) {
            std::string was, is;
            if (!ours(one)) { bad += " " + one; continue; }
            const fs::path home = from / fs::u8path(one);
            fs::create_directories(home.parent_path(), e);
            const bool ok = filecore::readWhole(to / "files" / fs::u8path(one), was) == filecore::Read::done &&
                            (filecore::readWhole(home, is) == filecore::Read::done && is == was || filecore::writeWhole(home, was));
            if (!ok) bad += " " + one;
        }
        for (const std::string& one : listOf(from)) if (!mine.count(one) && goesWhenNew(one) && !fs::remove(from / fs::u8path(one), e)) bad += " " + one;
        if (!bad.empty()) return *why = "not put back:" + bad, false;
        fs::remove(to / "whole.txt", e), fs::remove_all(to, e);
        return true;
    }
};

// ---- Money that is still owed to the player in a save the round has left behind: such a save is known by its minute and its money
struct Owed {
    struct One { int64_t minute, cash, bank, owed; };
    std::vector<One> list;
    void read(const std::string& text) {
        list.clear();
        std::istringstream in(text);
        for (One o; in >> o.minute >> o.cash >> o.bank >> o.owed;) list.push_back(o);
    }
    std::string text() const {
        std::ostringstream out;
        for (const One& o : list) out << o.minute << ' ' << o.cash << ' ' << o.bank << ' ' << o.owed << '\n';
        return out.str();
    }
    void add(const One& o) { if (o.owed) list.push_back(o); if (list.size() > 20) list.erase(list.begin()); }
    int64_t of(int64_t minute, int64_t cash, int64_t bank) const {
        for (auto o = list.rbegin(); o != list.rend(); ++o) if (minute >= o->minute - 1 && minute <= o->minute + 10 && cash == o->cash && bank == o->bank) return o->owed;
        return 0;
    }
};

struct Now {
    uint64_t ms = 0;
    bool playing = false, alive = false, holds = false, busy = false;  // busy: a booking is under way; holds: it is not clear yet which save this is
    int64_t minute = -1, cash = -1, bank = -1;
    uint32_t save = 0;                      // the highest number of a state whose save has got its files (vhsave::Book), and what that save holds
    int64_t saveMinute = -1, saveCash = -1, saveBank = -1;
    int64_t total() const { return cash < 0 || bank < 0 ? -1 : cash + bank; }
};
struct Side {
    virtual ~Side() = default;
    virtual void line(const std::string& text) = 0;
    virtual std::string ready() = 0;        // "" or why the round cannot be done here
    virtual bool aside(std::string* why) = 0;     // the player's data are copied, and the mods begin with nothing but the parts of kThings
    virtual bool back(std::string* why) = 0;      // the player's data are put back and their mods run
    virtual bool begin(const Thing& t, const std::string& step, const Fields& memo, std::string* why) = 0;
    virtual int state(Fields* out, std::string* why) = 0;  // 0 it runs, 1 over, -1 broken off
    virtual bool canDie() = 0;
    virtual void die() = 0;
    virtual bool pay(int64_t change, std::string* why) = 0;  // one booking
    virtual bool pocket(int64_t change, std::string* why) = 0;  // one booking of cash
    // What the account book of the mods has booked since booking number SINCE, without that of PART ("": of all). LAST: the newest number.
    virtual int64_t others(uint32_t since, const std::string& part, uint32_t* last) = 0;
    virtual bool write(const std::string& mark) = 0;  // "": there is none any more
    virtual void owe(const Owed::One& one) = 0;
};

constexpr uint64_t kStepMost = 90000, kSaveMost = 300000, kDeathMost = 150000, kSettle = 6000;
constexpr int64_t kPocketLeast = 1000, kPocketFull = 2000;  // cash: some things are paid with nothing else, and a save may hold none
constexpr int64_t kGiveMost = 60000;        // more than all things together cost: then somebody has played in between, and nothing is booked

class Round {
public:
    enum Verdict { ANSWERED, UNCLEAR, SKIPPED };
    Round(Side& side, int number, const Mark& mark) : side_(side), k_(number), mark_(mark) { number == 1 ? first() : second(); }
    bool over() const { return over_; }
    const Mark& mark() const { return mark_; }

    void tick(const Now& now) {
        if (over_) return;
        now_ = now;
        if (began_ && now.save > save_ && mark_.number("cash") >= 0) side_.owe({now.saveMinute, now.saveCash, now.saveBank, mark_.number("cash") + mark_.number("bank") - now.saveCash - now.saveBank});
        save_ = std::max(save_, now.save);
        if (!began_) {
            if (!now.playing || now.holds || now.busy || now.total() < 0) { since_ = now.ms; return waits("the game is not being played yet"); }
            if (now.ms - since_ < 8000) return;
            began_ = true;
            side_.line(head() + "begun: " + std::to_string(list_.size()) + " questions");
            std::string why = side_.ready();
            if (k_ == 1 && why.empty()) {
                mark_.clear(), mark_["phase"] = "aside", mark_["cash"] = std::to_string(now.cash), mark_["bank"] = std::to_string(now.bank);
                if (!side_.write(mark_.text())) why = "the mark cannot be written";
                else if (!side_.aside(&why)) side_.write("");
            } else if (k_ == 2 && why.empty()) {
                if (mark_.word("phase").empty()) why = "there was no round k1";
                else mark_["phase"] = "k2", side_.write(mark_.text());
            }
            if (!why.empty()) {
                side_.line(head() + "waits: not possible: " + why);
                while (at_ < list_.size()) finish(SKIPPED);
                return end();
            }
            begun_ = settled_ = now.ms;
            return;
        }
        // Between two questions nothing is booked any more, and you play.
        if (fresh_) {
            const bool calm = now.playing && now.alive && !now.busy && !now.holds;
            if (!calm) { settled_ = now.ms; if (now.ms - begun_ > kDeathMost) return finish(SKIPPED); return waits("the game is not being played just now, or something is being booked"); }
            if (now.ms - settled_ < (now.total() == last_ ? 1200u : kSettle)) return;
            last_ = now.total();
            fresh_ = false, phase_ = 0, begun_ = now.ms;
        }
        const Question& q = list_[at_];
        const int is = q.run(now.ms - begun_);
        if (is >= 0) return finish(static_cast<Verdict>(is));
        if (now.ms - begun_ > q.most) return finish(UNCLEAR);
        if (now.ms - said_ > 30000) said_ = now.ms, side_.line(head() + "waits: " + q.name + ", " + std::to_string((now.ms - begun_) / 1000) + " s");
    }
    // Somebody stops it: everything goes back all the same.
    void stop(const char* why) {
        if (over_) return;
        left_ = list_.size() - at_, stopped_ = why;
        std::string no;
        if (began_ && !side_.back(&no)) side_.line("keep: the data of the player: " + no);
        end();
    }

private:
    struct Question { std::string name; uint64_t most; std::function<int(uint64_t)> run; };  // -1: not yet
    std::string head() const { return "ROUND k" + std::to_string(k_) + " "; }
    void waits(const char* why) { if (now_.ms - said_ > 30000) said_ = now_.ms, side_.line(head() + "waits: " + why); }
    void finish(Verdict v) {
        ++count_[v];
        side_.line(head() + "question " + list_[at_].name + " done: " + (v == ANSWERED ? "answered " : v == UNCLEAR ? "unclear " : "skipped ") + std::to_string((now_.ms - begun_) / 1000) + " s");
        ++at_, fresh_ = true, phase_ = ready_ = 0, begun_ = settled_ = said_ = now_.ms, last_ = -2;
        if (at_ == list_.size()) end();
    }
    void end() {
        over_ = true;
        side_.line(head() + "over: " + std::to_string(count_[0]) + " answered, " + std::to_string(count_[1]) + " unclear, " + std::to_string(count_[2]) + " skipped, " + std::to_string(left_) + " left" +
                   (stopped_.empty() ? "" : " (stopped: " + stopped_ + ")"));
    }
    void say(const std::string& thing, const std::string& before, const std::string& after, const std::string& expected) {
        side_.line("keep: " + thing + ": before " + before + " after " + after + " expected " + expected + (after == expected ? "" : "  DIFFERENT"));
    }
    void ask(std::string name, uint64_t most, std::function<int(uint64_t)> run) { list_.push_back({std::move(name), most, std::move(run)}); }
    bool bought(const Thing& t) const { return !mark_.word("has." + std::string(t.id)).empty(); }
    // One step of the list in the mod itself. 0 it runs, 1 over, -1 broken off (said)
    int step(const Thing& t, const char* what) {
        std::string why;
        if (phase_ == 0) {
            out_.clear(), phase_ = 1;
            Fields memo;
            for (const auto& [key, value] : mark_) if (const std::string own = "memo." + std::string(t.id) + "."; key.rfind(own, 0) == 0) memo[key.substr(own.size())] = value;
            if (!side_.begin(t, what, memo, &why)) return side_.line("keep: " + std::string(t.id) + ": " + what + " did not begin: " + why), -1;
        }
        const int is = side_.state(&out_, &why);
        if (is < 0) side_.line("keep: " + std::string(t.id) + ": " + what + " broke off: " + why);
        if (is > 0) for (const auto& [key, value] : out_) if (key.rfind("memo.", 0) == 0) mark_["memo." + std::string(t.id) + "." + key.substr(5)] = value;
        return is;
    }
    int64_t said(const char* key) const { const auto it = out_.find(key); return it == out_.end() ? 0 : std::strtoll(it->second.c_str(), nullptr, 10); }
    void from() { from_ = now_.total(), (void)side_.others(0, "", &book_); }
    // What other parts have booked meanwhile (a tax, a bill of the day) is theirs and belongs to what is expected.
    int64_t rest(const std::string& part) {
        uint32_t last = 0;
        const int64_t sum = side_.others(book_, part, &last);
        if (sum) side_.line("keep: other parts booked " + std::to_string(sum) + " meanwhile");
        return sum;
    }
    bool settledNow(uint64_t& since) {      // nothing is booked, and the money stays as it is for a while
        if (now_.busy || !now_.playing || now_.total() != last_) return last_ = now_.total(), since = now_.ms, false;
        return now_.ms - since >= kSettle;
    }

    void first() {
        // From the account into the pocket. The sum stays the same; what goes wrong in between is put right at the end (money-back).
        ask("pocket", kStepMost, [this](uint64_t) {
            const int64_t n = mark_.number("pocket", 0);
            std::string why;
            if (phase_ == 0) {
                if (now_.cash >= kPocketLeast) return int(ANSWERED);
                if (now_.bank < kPocketFull * 2) return side_.line("keep: too little money for cash in the pocket"), int(SKIPPED);
                mark_["pocket"] = std::to_string(kPocketFull - now_.cash), from_ = now_.total();
                if (!side_.pocket(kPocketFull - now_.cash, &why)) return mark_.erase("pocket"), side_.line("keep: no cash: " + why), int(UNCLEAR);
                return phase_ = 1, wait_ = now_.ms, -1;
            }
            if (now_.busy || now_.total() != from_ + (phase_ == 1 ? n : 0)) return -1;
            if (phase_ == 1) {
                if (now_.ms - wait_ < 2000) return -1;
                if (!side_.pay(-n, &why)) return side_.line("keep: the account did not pay the cash: " + why), int(UNCLEAR);
                return phase_ = 2, -1;
            }
            side_.line("keep: " + std::to_string(n) + " taken from the account as cash");
            return int(ANSWERED);
        });
        for (const Thing& t : kThings) ask("buy-" + nameOf(t.id), kStepMost * 2, [this, t](uint64_t) {
            if (!ready_ && now_.cash + std::max<int64_t>(0, now_.bank - 1) < t.costs * 3) return side_.line("keep: " + std::string(t.id) + ": left out, the player has too little money for it"), int(SKIPPED);
            if (!ready_) ready_ = 1;
            if (ready_ == 1) { const int is = step(t, "ready"); if (is < 0) return int(UNCLEAR); if (is) ready_ = 2, phase_ = 0, wait_ = now_.ms; return -1; }
            if (ready_ == 2) { if (!settledNow(wait_)) return -1; ready_ = 3, from(); }
            if (ready_ == 3) { const int is = step(t, "buy"); if (is < 0) return int(UNCLEAR); if (is) ready_ = 4, wait_ = now_.ms, spent_ = said("price") * std::max<int64_t>(1, said("got")); return -1; }
            if (!settledNow(wait_)) return -1;
            if (out_.count("got") && said("got") <= 0) {  // nothing came of it: then nothing may be paid, and there is nothing to look at later
                side_.line("keep: " + std::string(t.id) + ": was not bought");
                say(std::string(t.id) + ", not bought, " + kPocketMoney, std::to_string(from_), std::to_string(now_.total()), std::to_string(from_ + rest(t.part)));
                return int(UNCLEAR);
            }
            mark_["has." + std::string(t.id)] = out_.count("has") ? out_["has"] : "?";
            side_.line("keep: " + std::string(t.id) + ": bought for " + std::to_string(spent_) + ", it says " + mark_["has." + std::string(t.id)]);
            say(std::string(t.id) + ", " + kPocketMoney, std::to_string(from_), std::to_string(now_.total()), std::to_string(from_ - spent_ + rest(t.part)));
            mark_["phase"] = "bought", side_.write(mark_.text());
            return int(ANSWERED);
        });
        ask("save", kSaveMost + 60000, [this](uint64_t t) {
            if (phase_ == 0) phase_ = 1, saveBefore_ = now_.save, mark_["minute"] = std::to_string(now_.minute), mark_["done.cash"] = std::to_string(now_.cash), mark_["done.bank"] = std::to_string(now_.bank);
            const bool came = now_.save > saveBefore_;
            std::string why;
            if (!came && phase_ == 1 && t > 40000 && !now_.busy) {  // a booking of the account makes the game save at once
                phase_ = 2, mark_["minute"] = std::to_string(now_.minute);
                side_.line(side_.pay(-1, &why) ? "keep: one dollar from the account, so that the game saves" : "keep: the dollar was not paid: " + why);
            }
            if (!came && t < kSaveMost) return -1;
            if (came && phase_ == 2) phase_ = 3, wait_ = now_.ms;
            if (came && phase_ == 3) {
                if (now_.busy || now_.ms - wait_ < 3000) return -1;
                mark_["done.cash"] = std::to_string(now_.cash), mark_["done.bank"] = std::to_string(now_.bank);
            }
            mark_["saved"] = came ? "1" : "0", mark_["phase"] = "ready";
            side_.write(mark_.text());
            side_.line(came ? "keep: the game has saved by itself, number " + std::to_string(now_.save) : "keep: the game has not saved within 5 minutes");
            return int(came ? ANSWERED : UNCLEAR);
        });
    }
    void lookAt(const char* when, bool afterDeath) {
        for (const Thing& t : kThings) ask(std::string(when) + "-" + nameOf(t.id), kStepMost, [this, t, when, afterDeath](uint64_t) {
            if (!bought(t) || (afterDeath && !died_)) return int(SKIPPED);
            if (earlier_) return int(UNCLEAR);
            const int is = step(t, "look");
            if (is < 0) return int(UNCLEAR);
            if (!is) return -1;
            const std::string was = mark_.word("has." + std::string(t.id));
            say(std::string(t.id) + (afterDeath ? ", after the death" : ", after the new start"), was, out_.count("has") ? out_["has"] : "?", was);
            return int(ANSWERED);
        });
    }
    void second() {
        ask("load", kStepMost, [this](uint64_t) {  // which save is this? One from before the buying says nothing about it
            const int64_t cash = mark_.number("done.cash"), bank = mark_.number("done.bank"), minute = mark_.number("minute");
            earlier_ = minute < 0 || now_.minute < minute - 1 || mark_.word("saved") != "1";
            if (earlier_) return side_.line("keep: this save is from before the buying, or the game never saved after it: nothing can be said"), int(UNCLEAR);
            say(std::string(kPocketMoney) + ", after the new start", std::to_string(cash + bank), std::to_string(now_.total()), std::to_string(cash + bank));
            return int(ANSWERED);
        });
        lookAt("start", false);
        ask("death", kDeathMost, [this](uint64_t) {
            if (earlier_) return int(UNCLEAR);
            if (phase_ == 0) {
                if (!mark_.word("death").empty()) return side_.line("keep: the last run ended in the death: not once more"), int(SKIPPED);
                if (!side_.canDie()) return int(SKIPPED);
                mark_["death"] = "1", side_.write(mark_.text());
                from(), phase_ = 1, side_.die();
                return -1;
            }
            if (phase_ == 1) { if (!now_.alive || !now_.playing) phase_ = 2; return -1; }
            if (phase_ == 2) { if (now_.alive && now_.playing) phase_ = 3, wait_ = now_.ms; return -1; }
            if (!now_.alive || !now_.playing) return phase_ = 2, -1;
            if (now_.ms - wait_ < 15000 || !settledNow(seen_)) return -1;  // a bill comes a few seconds later
            died_ = true;
            say(std::string(kPocketMoney) + ", after the death", std::to_string(from_), std::to_string(now_.total()), std::to_string(from_ + rest("")));
            return int(ANSWERED);
        });
        lookAt("dead", true);
        for (const Thing& t : kThings) if (t.sells || t.undo) ask("sell-" + nameOf(t.id), kStepMost * 2, [this, t](uint64_t) {
            if (!bought(t)) return int(SKIPPED);
            if (earlier_) return int(UNCLEAR);
            if (ready_ == 0) from(), ready_ = 1;
            if (ready_ == 1) { const int is = step(t, t.undo ? "undo" : "sell"); if (is < 0) return int(UNCLEAR); if (is) ready_ = 2, wait_ = now_.ms, spent_ = said("worth"); return -1; }
            if (!settledNow(wait_)) return -1;
            say(std::string(t.id) + (t.undo ? ", given back, " : ", sold, ") + kPocketMoney, std::to_string(from_), std::to_string(now_.total()), std::to_string(from_ + spent_ + rest(t.part)));
            side_.line("keep: " + std::string(t.id) + ": it says " + (out_.count("has") ? out_["has"] : "?"));
            return int(ANSWERED);
        });
        ask("data-back", kStepMost, [this](uint64_t) {  // first the data: the mods of the round must not book any more
            std::string why;
            const bool ok = side_.back(&why);
            side_.line("keep: the player's data are " + (ok ? "back as they were" : "NOT all back: " + why));
            if (ok) mark_["phase"] = "money", side_.write(mark_.text());
            return int(ok ? ANSWERED : UNCLEAR);
        });
        ask("money-back", kStepMost, [this](uint64_t) {
            if (mark_.word("phase") != "money") return int(UNCLEAR);
            const int64_t want = mark_.number("cash") + mark_.number("bank");
            if (phase_ == 0) {
                from_ = want - now_.total();
                if (!from_ || earlier_) {           // from before the buying: nothing of it was ever paid in this save
                    say(kPocketMoney, std::to_string(want), std::to_string(now_.total()), earlier_ ? std::to_string(now_.total()) : std::to_string(want));
                    return side_.write(""), int(earlier_ ? UNCLEAR : ANSWERED);
                }
                std::string why;
                if (std::llabs(from_) > kGiveMost) return side_.line("keep: " + std::to_string(from_) + " dollars are missing, more than the round can have spent: nothing is booked"), int(UNCLEAR);
                if (!side_.pay(from_, &why)) { if (now_.ms - wait_ > 5000) wait_ = now_.ms, side_.line("keep: the money back: " + why); return -1; }
                phase_ = 1, wait_ = now_.ms;
                return -1;
            }
            if (now_.total() != want || now_.busy) return -1;
            say(kPocketMoney, std::to_string(want - from_), std::to_string(now_.total()), std::to_string(want));
            return side_.write(""), int(ANSWERED);
        });
    }

    Side& side_;
    const int k_;
    Mark mark_;
    Now now_;
    std::vector<Question> list_;
    size_t at_ = 0, left_ = 0;
    bool began_ = false, over_ = false, fresh_ = true, earlier_ = false, died_ = false;
    int count_[3] = {}, phase_ = 0, ready_ = 0;
    uint64_t begun_ = 0, settled_ = 0, since_ = 0, said_ = 0, wait_ = 0, seen_ = 0;
    int64_t last_ = -2, from_ = 0, spent_ = 0;
    uint32_t saveBefore_ = 0, save_ = 0, book_ = 0;
    Fields out_;
    std::string stopped_;
};

// What the store of Better Life says while a round goes on: the parts of kThings are on and nothing else is. PARTS: the folders that are there.
inline std::string partsStore(const std::vector<std::string>& parts) {
    std::string text = "{";
    for (const std::string& id : parts) {
        const bool on = std::any_of(std::begin(kThings), std::end(kThings), [&](const Thing& t) { return id == t.part; });
        text += (text.size() > 1 ? ",\"on." : "\"on.") + id + (on ? "\":true" : "\":false");
    }
    return text + "}";
}
// What stands before the text of keep.lua for one step (it reads these three names).
inline std::string stepHead(const std::string& id, const std::string& step, const Fields& memo) {
    const auto quoted = [](const std::string& s) {
        std::string out = "\"";
        for (const char c : s) {
            if (c == '"' || c == '\\') out += '\\';
            if (c == '\n') out += "\\n"; else out += c;
        }
        return out + "\"";
    };
    std::string head = "T.noSweep = true local THING, STEP, MEMO = " + quoted(id) + ", " + quoted(step) + ", {";
    for (const auto& [key, value] : memo) head += "[" + quoted(key) + "] = " + quoted(value) + ", ";
    return head + "} ";
}
// At the start of the program, before any mod has read its store: a round that was broken off is undone, unless its second half begins now.
// True: files were put back.
inline bool undoBroken(const Aside& aside, int word, Mark* mark, std::string* said) {
    if (!aside.there() || (word == 2 && !mark->word("phase").empty())) return false;
    std::string why;
    const bool ok = aside.back(&why);
    *said = ok ? "the last keep round did not come to its end: the data of the player are back" : "the data of the player from before the keep round: " + why;
    if (ok) mark->clear();
    return ok;
}

// The sum of the bookings after number SINCE that are not PART's ("": of all): wallet and account of WHO, settled or still on their way.
template <class Entries>
int64_t others(const Entries& entries, int who, uint32_t since, const std::string& part, uint32_t* last) {
    int64_t sum = 0;
    for (const auto& e : entries) {
        *last = std::max(*last, e.id);
        if (e.id > since && e.who == who && (e.pot == 0 || e.pot == 1) && (part.empty() || e.mod != part)) sum += e.sum;
    }
    return sum;
}
// The words of the file, taken out of it: 0 none, 1 keep-1, 2 keep-2.
inline int wordOf(const std::string& text) {
    std::istringstream in(text);
    for (std::string w; in >> w;) if (w == "keep-1") return 1; else if (w == "keep-2") return 2;
    return 0;
}
}  // namespace vhround
