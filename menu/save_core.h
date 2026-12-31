// What belongs to which save of the game: the mods' stores as they were when the game saved, and the way back to them after a load.
// The game's save holds your money and its own clock; the store of a mod holds the car, the job, the home. Load an older save, and the
// two no longer fit together. So whenever the game saves, the stores are kept as they are at that moment, and come back with that save.
// Here is only what can be decided without a game and without a disk; save_states.cpp does the rest. No game, no window: tests/savecoretest.cpp.
//
// Nothing here goes by the computer's clock: states are counted, and files are only asked whether they are still the same.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace vhsave {

using Texts = std::map<std::string, std::string>;  // folder of a mod -> its store.json; "": it has none
using Slots = std::map<std::string, std::string>;  // place of a save ("<folders>/SARC0007") -> what its files look like (sizes and times)

// ---- One store ----------------------------------------------------------------------------------------------------------
struct Part { std::string key, value; };  // as they stand in the file; the key without its quotes

// The entries of a store, uninterpreted. False: that is no store (broken, a list, cut off). An empty text is an empty store.
inline bool partsOf(const std::string& text, std::vector<Part>& out) {
    out.clear();
    size_t i = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
    const auto blank = [&] { while (i < text.size() && (text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n')) ++i; };
    const auto quoted = [&] {  // from the quote on; i stands behind the closing one
        if (i >= text.size() || text[i] != '"') return false;
        for (++i; i < text.size(); ++i) {
            if (text[i] == '\\') ++i;
            else if (text[i] == '"') return ++i, true;
        }
        return false;
    };
    const auto value = [&] {
        const size_t from = i;
        int depth = 0;
        while (i < text.size()) {
            const char c = text[i];
            if (c == '"') { if (!quoted()) return false; }
            else if (c == '{' || c == '[') ++depth, ++i;
            else if (c == '}' || c == ']') { if (!depth) break; --depth, ++i; }
            else if (c == ',' && !depth) break;
            else ++i;
        }
        return !depth && i > from;
    };
    blank();
    if (i == text.size()) return true;
    if (text[i] == '[') return ++i, blank(), i < text.size() && text[i] == ']' && (++i, blank(), i == text.size());  // the host writes an empty table as a list at times
    if (text[i++] != '{') return false;
    blank();
    if (i < text.size() && text[i] == '}') return ++i, blank(), i == text.size();
    for (;;) {
        blank();
        const size_t key = i;
        if (!quoted()) return out.clear(), false;
        Part part{text.substr(key + 1, i - key - 2), {}};
        blank();
        if (i >= text.size() || text[i++] != ':') return out.clear(), false;
        blank();
        const size_t from = i;
        if (!value()) return out.clear(), false;
        size_t end = i;
        while (end > from && static_cast<unsigned char>(text[end - 1]) <= ' ') --end;
        if (end == from) return out.clear(), false;
        part.value = text.substr(from, end - from);
        out.push_back(std::move(part));
        blank();
        if (i >= text.size()) return out.clear(), false;
        if (text[i] == ',') { ++i; continue; }
        if (text[i++] != '}') return out.clear(), false;
        blank();
        return i == text.size() || (out.clear(), false);
    }
}
// What the player has set and no save of the game knows: values of page:settings, keys, the switches of the parts of a bundle. They stay as
// they are now, whatever save is loaded.
inline bool isSetting(const std::string& key) {
    const auto starts = [&key](const char* with) { return key.rfind(with, 0) == 0; };
    const auto ends = [&key](const std::string& with) { return key.size() >= with.size() && key.compare(key.size() - with.size(), with.size(), with) == 0; };
    return starts("cfg.") || starts("key.") || starts("on.") || key == "cfg" || ends(".cfg") || key.find(".cfg.") != std::string::npos;
}
// The store as it was THEN, with the settings of NOW.
inline std::string backTo(const std::string& then, const std::string& now) {
    std::vector<Part> old, present;
    if (!partsOf(then, old) || !partsOf(now, present)) return then;
    std::map<std::string, std::string> all;
    for (Part& p : old) if (!isSetting(p.key)) all[p.key] = std::move(p.value);
    for (Part& p : present) if (isSetting(p.key)) all[p.key] = std::move(p.value);
    if (all.empty()) return then.empty() && now.empty() ? std::string() : "{}";
    std::string text = "{";
    for (const auto& [key, value] : all) text += (text.size() > 1 ? ",\"" : "\"") + key + "\":" + value;
    return text + "}";
}
inline bool alike(const std::string& a, const std::string& b) {  // whatever the order of the entries
    if (a == b) return true;
    std::vector<Part> one, two;
    if (!partsOf(a, one) || !partsOf(b, two) || one.size() != two.size()) return false;
    const auto byKey = [](const Part& x, const Part& y) { return x.key < y.key; };
    std::sort(one.begin(), one.end(), byKey), std::sort(two.begin(), two.end(), byKey);
    return std::equal(one.begin(), one.end(), two.begin(), [](const Part& x, const Part& y) { return x.key == y.key && x.value == y.value; });
}

// ---- One text on the disk: its name says what is in it, so the same text lies there once ----------------------------------
inline uint64_t digest(const std::string& text, uint64_t h = 0xcbf29ce484222325ull) {
    for (const char c : text) h = (h ^ static_cast<unsigned char>(c)) * 0x100000001b3ull;
    return h;
}
inline std::string blobName(const std::string& text) {
    char name[48];
    std::snprintf(name, sizeof name, "%016llx-%llu", static_cast<unsigned long long>(digest(text)), static_cast<unsigned long long>(text.size()));
    return name;
}
inline uint64_t blobSize(const std::string& name) {
    const size_t dash = name.find('-');
    return dash == std::string::npos ? 0 : std::strtoull(name.c_str() + dash + 1, nullptr, 10);
}
inline bool isBlobName(const std::string& name) {
    return name.size() > 17 && name.size() < 40 && name[16] == '-' && name.find_first_not_of("0123456789abcdef") == 16 && name.find_first_not_of("0123456789", 17) == std::string::npos;
}

// ---- What is kept -------------------------------------------------------------------------------------------------------
struct World {                    // how a save is known again: nothing the game shows says which one was loaded
    int who = -1;                 // 0 Jason, 1 Lucia, -1 not known
    int64_t minute = -1;          // of the game's own clock, with its date
    int64_t cash = -1, bank = -1;
    bool whole() const { return minute >= 0 && cash >= 0 && bank >= 0; }
    bool sameMoney(const World& o) const { return cash >= 0 && bank >= 0 && cash == o.cash && bank == o.bank; }
};
struct State {
    uint32_t no = 0;              // counted on for ever: a higher one is newer
    World at;
    bool left = false;            // not of a save: the stores as they were when a load took their place
    std::string slot, stamp;      // which save it belongs to, and what its files looked like; empty: that was not seen
    std::map<std::string, std::string> stores;  // folder of a mod -> name of the text
};
struct Book {
    uint32_t no = 0, here = 0;    // the last number given; the state that the running game goes on from
    std::vector<State> states;    // the oldest first
    const State* find(uint32_t number) const {
        for (const State& s : states) if (s.no == number) return &s;
        return nullptr;
    }
};
// Days since a fixed one, as stage.lua counts them (M from 1).
inline int64_t dayOf(int64_t y, int m, int d) {
    if (m <= 2) --y;
    const int64_t era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy;
}
constexpr const char* kBookHead = "vinco save states 1";

inline std::string writeBook(const Book& b) {
    std::string text = std::string(kBookHead) + "\nhere " + std::to_string(b.no) + " " + std::to_string(b.here) + "\n";
    for (const State& s : b.states) {
        text += "state " + std::to_string(s.no) + " " + std::to_string(s.at.who) + " " + std::to_string(s.at.minute) + " " + std::to_string(s.at.cash) + " " + std::to_string(s.at.bank) + " " +
                (s.left ? "1 " : "0 ") + (s.stamp.empty() ? "-" : s.stamp) + " " + (s.slot.empty() ? "-" : s.slot) + "\n";
        for (const auto& [folder, blob] : s.stores) text += "store " + blob + " " + folder + "\n";
    }
    return text + "end " + blobName(text) + "\n";
}
inline bool readBook(const std::string& text, Book& out) {  // all of it, or nothing
    const size_t last = text.rfind("end ");
    if (last == std::string::npos || !last || text.compare(last, std::string::npos, "end " + blobName(text.substr(0, last)) + "\n") != 0) return false;
    Book b;
    int number = 0;
    for (size_t from = 0; from < last; ++number) {
        const size_t to = text.find('\n', from);
        const std::string line = text.substr(from, to - from);
        from = to + 1;
        std::vector<std::string> word;
        const auto split = [&](size_t most) {  // the last one keeps its blanks
            size_t at = 0;
            while (word.size() + 1 < most) {
                const size_t blank = line.find(' ', at);
                if (blank == std::string::npos) break;
                word.push_back(line.substr(at, blank - at)), at = blank + 1;
            }
            word.push_back(line.substr(at));
            return word.size() == most;
        };
        const auto whole = [&](size_t i) { return std::strtoll(word[i].c_str(), nullptr, 10); };
        if (number == 0) {
            if (line != kBookHead) return false;
        } else if (line.rfind("here ", 0) == 0) {
            if (!split(3)) return false;
            b.no = static_cast<uint32_t>(whole(1)), b.here = static_cast<uint32_t>(whole(2));
        } else if (line.rfind("state ", 0) == 0) {
            if (!split(9)) return false;
            State s;
            s.no = static_cast<uint32_t>(whole(1)), s.at = {static_cast<int>(whole(2)), whole(3), whole(4), whole(5)}, s.left = word[6] == "1";
            if (word[7] != "-") s.stamp = word[7];
            if (word[8] != "-") s.slot = word[8];
            b.states.push_back(std::move(s));
        } else if (line.rfind("store ", 0) == 0) {
            if (!split(3) || b.states.empty() || !isBlobName(word[1])) return false;
            b.states.back().stores[word[2]] = word[1];
        } else {
            return false;
        }
    }
    out = std::move(b);
    return true;
}

// ---- What may go ----------------------------------------------------------------------------------------------------------
constexpr size_t kStatesMost = 40, kLooseMost = 8, kLeftMost = 3;
constexpr uint64_t kBytesMost = 64ull << 20;

inline std::set<std::string> blobsOf(const Book& b) {
    std::set<std::string> all;
    for (const State& s : b.states) for (const auto& [folder, blob] : s.stores) all.insert(blob);
    return all;
}
// A state whose save is still there stays as long as there is room. Of those whose save was written over the newest few stay: a player
// who puts a copy of the saves back has such a save again. The newest state of all never goes.
inline void prune(Book& b, const Slots& slots, size_t most = kStatesMost, uint64_t bytes = kBytesMost) {
    std::set<std::string> live;
    for (const auto& [slot, stamp] : slots) live.insert(stamp);
    const auto loose = [&](const State& s) { return !s.left && (s.stamp.empty() || !live.count(s.stamp)); };
    const auto dropOldest = [&](auto&& which, size_t keep) {
        size_t count = static_cast<size_t>(std::count_if(b.states.begin(), b.states.end(), which));
        for (size_t i = 0; i + 1 < b.states.size() && count > keep;)
            if (which(b.states[i])) b.states.erase(b.states.begin() + static_cast<std::ptrdiff_t>(i)), --count;
            else ++i;
    };
    dropOldest([](const State& s) { return s.left; }, kLeftMost);
    dropOldest(loose, kLooseMost);
    const auto tooMuch = [&] {
        uint64_t sum = 0;
        for (const std::string& blob : blobsOf(b)) sum += blobSize(blob);
        return b.states.size() > most || sum > bytes;
    };
    while (b.states.size() > 1 && tooMuch()) {
        const size_t before = b.states.size();
        const auto isLeft = [](const State& s) { return s.left; };
        if (std::any_of(b.states.begin(), b.states.end() - 1, loose)) dropOldest(loose, static_cast<size_t>(std::count_if(b.states.begin(), b.states.end(), loose)) - 1);
        else if (std::any_of(b.states.begin(), b.states.end() - 1, isLeft)) dropOldest(isLeft, static_cast<size_t>(std::count_if(b.states.begin(), b.states.end(), isLeft)) - 1);
        if (b.states.size() == before) b.states.erase(b.states.begin());
    }
}

// ---- Which save was loaded --------------------------------------------------------------------------------------------------
constexpr int64_t kBefore = 2, kAfter = 40;  // minutes of the game that a loaded save's clock may be off: it runs on before we look

inline bool nearTo(const World& saved, const World& now) {
    return saved.minute >= 0 && now.minute >= 0 && now.minute >= saved.minute - kBefore && now.minute <= saved.minute + kAfter;
}
// The game showed a loading screen, and goes on where it was: a journey, a cutscene, a scene of a mission.
inline bool goesOn(const World& last, const World& now) { return last.minute < 0 || now.minute < 0 || now.minute >= last.minute - 1; }

// The clock stands later than a moment ago. A journey, or a later save that was loaded from an earlier one? Then the clock jumped to the very
// minute of that save (AT), past where the game was, and person and money are those of it. Money that changed says it alone; with the same
// money the jump has to be a long one. Somebody who changes the character and comes back finds a save from before, never one ahead.
constexpr int64_t kLands = 3, kJump = 10;
inline bool jumpedTo(const World& at, const World& last, const World& now) {
    if (!now.whole() || !last.whole() || !at.sameMoney(now) || (at.who >= 0 && now.who >= 0 && at.who != now.who)) return false;
    const bool other = !now.sameMoney(last) && now.who == last.who;      // then a save of this very minute counts, too
    if (at.minute < last.minute || (at.minute == last.minute && !other) || now.minute < at.minute - 1 || now.minute > at.minute + kLands) return false;
    return !now.sameMoney(last) || now.who != last.who || now.minute - last.minute >= kJump;
}

struct Found {
    enum What {
        none,   // no state fits: a save from before this was there, or one of a game without us
        sure,   // states[0]: person, clock and money are those of this save
        ask,    // these could be meant, the best one first
        fresh   // a game from before everything that is known: a new game
    } what = none;
    std::vector<uint32_t> states;
};
// SLOTS: the saves there are now; not KNOWN: the folder was not found. Then every state may be the one.
inline Found findSave(const Book& b, const World& now, const Slots& slots, bool known) {
    Found f;
    std::set<std::string> live, ours;
    for (const auto& [slot, stamp] : slots) live.insert(stamp);
    for (const State& s : b.states) if (!s.stamp.empty()) ours.insert(s.stamp);
    const bool strangers = !known || std::any_of(live.begin(), live.end(), [&](const std::string& stamp) { return !ours.count(stamp); });
    struct Fit { const State* s; bool sure, money; int64_t off; };
    std::vector<Fit> fits;
    int64_t first = -1;
    for (const State& s : b.states) {
        if (s.left) continue;
        if (s.at.minute >= 0 && (first < 0 || s.at.minute < first)) first = s.at.minute;
        // one that never got its files: the game ended right after it saved, and one of the saves is not known
        if (known && (s.stamp.empty() ? !strangers : !live.count(s.stamp))) continue;
        const bool time = nearTo(s.at, now), money = s.at.sameMoney(now), who = s.at.who == now.who || s.at.who < 0 || now.who < 0;
        if (!time && !(money && !strangers)) continue;  // the same money alone says little when there are saves nobody knows
        const int64_t off = s.at.minute < 0 || now.minute < 0 ? INT64_MAX : std::llabs(now.minute - s.at.minute);
        fits.push_back({&s, time && money && who, money, off});
    }
    std::stable_sort(fits.begin(), fits.end(), [](const Fit& x, const Fit& y) {
        if (x.sure != y.sure) return x.sure;
        if (x.off != y.off) return x.off < y.off;
        return x.s->no > y.s->no;
    });
    for (const Fit& fit : fits) f.states.push_back(fit.s->no);
    if (!fits.empty() && fits[0].sure) {
        f.what = Found::sure, f.states.resize(1);
        // Without the files two saves of the same minutes cannot be told apart, unless they hold the same.
        if (!known && fits.size() > 1 && fits[1].sure && fits[1].s->stores != fits[0].s->stores) {
            f.what = Found::ask, f.states.clear();
            for (const Fit& fit : fits) if (fit.sure) f.states.push_back(fit.s->no);
        }
    } else if (!fits.empty()) {
        f.what = Found::ask;
    } else if (first >= 0 && now.minute >= 0 && now.minute < first - kBefore) {
        f.what = Found::fresh;
    }
    if (f.states.size() > 4) f.states.resize(4);
    return f;
}

// "<folders>/SARC0007" -> "save 8", as the game counts them; SARC0015 is the one the game writes by itself.
inline constexpr const char* kFoundWords[] = {"no state fits", "found", "not certain", "from before everything that is known"};  // Found::What, for the log
inline std::string slotWords(const std::string& slot) {
    const size_t at = slot.rfind("SARC");
    if (at == std::string::npos || slot.size() < at + 8) return "unknown";
    const int number = std::atoi(slot.c_str() + at + 4);
    return number == 15 ? "autosave" : "save " + std::to_string(number + 1);
}
inline std::string clockWords(int64_t minute) {
    if (minute < 0) return "?";
    char text[16];
    std::snprintf(text, sizeof text, "%02d:%02d", static_cast<int>(minute / 60 % 24), static_cast<int>(minute % 60));
    return text;
}
// What the save page lists, so that the player sees before he loads a save what comes back with it: for every save the newest state
// that was kept for it, the newest first. A state that is no save (left) and one whose save was not seen are left out: no load
// asks for them by name. The money is cash and bank together, as a help to know the save again.
struct KeptLine {
    std::string slot, clock;
    int64_t money = -1;  // -1: not known
    size_t mods = 0;
    bool here = false;   // the running game goes on from this one
};
inline std::vector<KeptLine> keptLines(const Book& b, size_t most = 16) {
    std::vector<KeptLine> out;
    std::vector<const State*> newest;
    for (const State& s : b.states) newest.push_back(&s);
    std::stable_sort(newest.begin(), newest.end(), [](const State* a, const State* c) { return a->no > c->no; });
    std::vector<std::string> seen;
    for (const State* s : newest) {
        if (s->left || s->slot.empty() || slotWords(s->slot) == "unknown") continue;
        if (std::find(seen.begin(), seen.end(), s->slot) != seen.end()) continue;
        seen.push_back(s->slot);
        if (out.size() >= most) break;
        out.push_back({slotWords(s->slot), clockWords(s->at.minute), s->at.cash < 0 || s->at.bank < 0 ? -1 : s->at.cash + s->at.bank, s->stores.size(), s->no == b.here});
    }
    return out;
}

}  // namespace vhsave
