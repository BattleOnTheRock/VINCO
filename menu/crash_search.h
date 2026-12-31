// The search for the mod that makes the game crash: which of the suspects run in the next step, and what the answers mean. No game, no
// files, no Lua: tests/crashsearchtest.cpp plays whole searches. The menu's side: menu/crash_search.inc.
//
// Every step switches some of the suspects off, the player plays and says "crashed" or "fine". Each answer is kept as a fact about a set of
// suspects. Two rules carry the rest: what crashed with few mods crashes with more, and what was fine with many is fine with fewer. So
// nothing is asked twice, a step can be taken back by dropping its fact, and nothing has to be remembered beside the facts.
// A crash is certain, "fine" is not: the crash may only not have come. So a "fine" with more mods than a later crash had does not count any more.
//   1  the suspects in a row; half of the row runs, then half of what is left, until one more or one less decides: that one belongs to it
//   2  it runs alone. It crashes: found. It does not: it needs a second one, looked for in the same way among those before it.
//      That one runs alone, too, before a pair is accused: maybe it is the only one, and an answer was wrong
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "mod_text.h"

namespace vhcrash {

using Set = std::vector<char>;  // for each unit 1: it runs

// What is switched as one: a mod with those that need it or are needed by it, or a part of a bundle.
struct Unit {
    std::vector<std::string> keys;  // folders of mods; "better-life/needs": a part
    std::string name;               // for the player
    int host = -1;                  // a part: the unit of its bundle, which has to run with it and stands before it
};
struct Fact {
    Set ran;
    bool crashed = false;
};

inline bool within(const Set& small, const Set& large) {
    for (size_t i = 0; i < small.size(); ++i)
        if (small[i] && (i >= large.size() || !large[i])) return false;
    return true;
}
inline size_t countOf(const Set& set) { return static_cast<size_t>(std::count(set.begin(), set.end(), char{1})); }

struct Plan {
    enum What {
        TRY,       // `on` runs now, and the player says how it was
        CULPRIT,   // guilty: one
        PAIR,      // guilty: two that only crash together
        NOT_OURS,  // it crashes with all of them off
        NOTHING,   // with all of them on it was fine
        UNCLEAR    // more than two, or the answers do not fit together
    } what = NOTHING;
    Set on;
    std::vector<size_t> guilty, suspects;  // suspects: where it can still be
    int step = 0, about = 0;               // "step 3 of about 7"
    size_t doubted = 0;                    // so many "fine" do not count any more
};

namespace inside {
enum Known { UNKNOWN, FINE, CRASHED };
inline Known known(const std::vector<Fact>& facts, const Set& set) {
    for (const Fact& f : facts) {
        if (f.crashed && within(f.ran, set)) return CRASHED;
        if (!f.crashed && within(set, f.ran)) return FINE;
    }
    return UNKNOWN;
}
inline int halvings(size_t n) {  // questions until one of n is left
    int out = 0;
    for (size_t most = 1; most < n; most *= 2) ++out;
    return out;
}
}  // namespace inside

inline std::vector<Fact> thatCount(const std::vector<Fact>& facts) {
    std::vector<Fact> out;
    for (const Fact& f : facts)
        if (f.crashed || std::none_of(facts.begin(), facts.end(), [&f](const Fact& c) { return c.crashed && within(c.ran, f.ran); })) out.push_back(f);
    return out;
}

// named: the units a crash report speaks of. They come first: the first step runs them and nothing else.
inline Plan planOf(const std::vector<Unit>& units, const std::vector<size_t>& named, const std::vector<Fact>& answers) {
    using namespace inside;
    const std::vector<Fact> facts = thatCount(answers);
    Plan plan;
    const size_t n = units.size();
    plan.step = static_cast<int>(answers.size()) + 1, plan.doubted = answers.size() - facts.size();
    const Set none(n, 0), all(n, 1);
    const auto with = [&units](Set set, size_t i) {  // and its bundle
        set[i] = 1;
        if (units[i].host >= 0) set[static_cast<size_t>(units[i].host)] = 1;
        return set;
    };
    const auto end = [&plan, &answers](Plan::What what) {
        plan.what = what, plan.step = plan.about = static_cast<int>(answers.size());
        plan.on.clear();
        return plan;
    };
    if (!n) return end(Plan::NOTHING);
    // It lies in the smallest set that has crashed; without one: in all of them, because the player says that it crashes.
    const Set* smallest = &all;
    for (const Fact& f : facts)
        if (f.crashed && countOf(f.ran) <= countOf(*smallest)) smallest = &f.ran;
    std::vector<size_t> row;
    size_t first = 0;  // so many of them are named
    {
        Set placed = none;
        const auto put = [&](size_t i) {
            const int host = units[i].host;
            if (host >= 0 && (*smallest)[static_cast<size_t>(host)] && !placed[static_cast<size_t>(host)]) placed[static_cast<size_t>(host)] = 1, row.push_back(static_cast<size_t>(host));
            if ((*smallest)[i] && !placed[i]) placed[i] = 1, row.push_back(i);
        };
        for (const size_t i : named) if (i < n) put(i);
        first = row.size();
        for (size_t i = 0; i < n; ++i) put(i);
    }
    const auto ask = [&](Set set, const std::vector<size_t>& suspects, int after) {
        plan.what = Plan::TRY, plan.on = std::move(set), plan.suspects = suspects, plan.about = plan.step + after;
        return plan;
    };
    Set found = none;
    for (int member = 0; member < 2; ++member) {
        std::vector<Set> until{found};  // until[k]: what was found and the first k of the row
        for (const size_t i : row) until.push_back(with(until.back(), i));
        size_t fine = 0, crashed = row.size();  // fine: nobody has seen it for 0 yet; crashed: nor for all of them
        for (size_t k = 0; k <= row.size(); ++k) {
            const Known is = known(facts, until[k]);
            if (is == FINE) fine = k;
            else if (is == CRASHED) { crashed = k; break; }
        }
        if (crashed == 0) return end(Plan::NOT_OURS);  // only while nothing is found: what was found was fine alone
        const auto left = [&](size_t from, size_t to) {
            std::vector<size_t> out(plan.guilty);
            out.insert(out.end(), row.begin() + static_cast<std::ptrdiff_t>(from), row.begin() + static_cast<std::ptrdiff_t>(to));
            return out;
        };
        if (crashed - fine > 1) {
            const size_t at = member == 0 && fine == 0 && first > 0 && first < crashed ? first : fine + (crashed - fine) / 2;
            return ask(until[at], left(fine, crashed), halvings(std::max(at - fine, crashed - at)) + 1);
        }
        // One more or one less decides. What only the player's word stands for is tried now, before anybody is accused.
        const Known full = known(facts, until[crashed]), empty = known(facts, until[fine]);
        if (full == FINE) return end(member ? Plan::UNCLEAR : Plan::NOTHING);
        if (full == UNKNOWN) return ask(until[crashed], left(fine, crashed), 1);
        if (empty == UNKNOWN) return ask(until[fine], left(fine, crashed), 0);
        const size_t one = row[crashed - 1];
        plan.guilty.push_back(one);
        found = with(found, one);
        const Known alone = known(facts, found);
        for (const size_t each : plan.guilty)  // tried itself, not only a part of what was fine once
            if (const Set just = with(none, each); alone == CRASHED && member && std::none_of(facts.begin(), facts.end(), [&just](const Fact& f) { return f.ran == just; })) return ask(just, plan.guilty, 0);
        if (alone == CRASHED) return plan.suspects = plan.guilty, end(member ? Plan::PAIR : Plan::CULPRIT);
        if (alone == UNKNOWN) return ask(found, plan.guilty, 0);
        row.resize(crashed - 1), first = 0;
    }
    return end(Plan::UNCLEAR);
}

// ---- who belongs together --------------------------------------------------------------------------------------------------------
// A mod that runs, as the menu found it. The suspects keep the order of this list.
struct Mod {
    std::string folder, name, id;                                // id: what others call it in "requires"
    std::vector<std::string> needs;                              // ids
    std::vector<std::pair<std::string, std::string>> parts;      // of a bundle: id and name of each part that runs
};
inline std::vector<Unit> unitsOf(const std::vector<Mod>& mods) {
    std::vector<size_t> group(mods.size());
    for (size_t i = 0; i < mods.size(); ++i) group[i] = i;
    const auto top = [&group](size_t i) { while (group[i] != i) i = group[i]; return i; };
    for (size_t i = 0; i < mods.size(); ++i)
        for (const std::string& need : mods[i].needs)
            for (size_t k = 0; k < mods.size(); ++k)
                if (k != i && mods[k].id == need) group[std::max(top(i), top(k))] = std::min(top(i), top(k));
    std::vector<Unit> out;
    std::map<size_t, size_t> made;
    for (size_t i = 0; i < mods.size(); ++i) {
        const auto [at, fresh] = made.emplace(top(i), out.size());
        if (fresh) out.emplace_back();
        Unit& u = out[at->second];
        u.keys.push_back(mods[i].folder), u.name += (u.name.empty() ? "" : " + ") + mods[i].name;
    }
    for (size_t i = 0; i < mods.size(); ++i)
        for (const auto& [id, name] : mods[i].parts) out.push_back({{mods[i].folder + "/" + id}, name, static_cast<int>(made[top(i)])});
    return out;
}
// The units a crash report speaks of: by the line with what was done last ("Last action: Built-in > Taxi").
inline std::vector<size_t> namedIn(const std::vector<Unit>& units, const std::string& report) {
    std::vector<size_t> out;
    const std::string start = "Last action: ";
    const size_t at = report.find(start);
    if (at == std::string::npos) return out;
    const std::string line = vhmods::lower(report.substr(at + start.size(), report.find_first_of("\r\n", at) - at - start.size()));
    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || (c & 0x80) != 0; };
    const auto holds = [&](const std::string& word) {
        for (size_t p = word.size() < 3 ? std::string::npos : line.find(word); p != std::string::npos; p = line.find(word, p + 1))
            if ((!p || !letter(line[p - 1])) && (p + word.size() >= line.size() || !letter(line[p + word.size()]))) return true;
        return false;
    };
    for (size_t i = 0; i < units.size(); ++i) {
        if (std::any_of(units.begin(), units.end(), [i](const Unit& u) { return u.host == static_cast<int>(i); })) continue;  // a bundle: which part it was is what counts
        bool is = holds(vhmods::lower(units[i].name));
        for (const std::string& key : units[i].keys) is = is || holds(vhmods::lower(key));
        if (is) out.push_back(i);
    }
    if (out.size() > 3) out.clear();  // it says nothing then
    return out;
}
inline std::string timeOfReport(const std::string& report) {  // "2026-12-26 14:03:11", empty: none
    const size_t at = report.find("\nTime: ");
    return at == std::string::npos || report.size() < at + 26 ? std::string() : report.substr(at + 7, 19);
}

// ---- the file ----------------------------------------------------------------------------------------------------------------------
// VINCO_CrashSearch.ini beside the menu, only while a search is on. It holds the player's own choice of mods and parts as well.
struct Search {
    enum Run { NONE, LOADED, MINUTE, LEFT };   // the last run with this step: not begun, mods loaded, a minute later, left in the ordinary way
    std::vector<Unit> units;
    std::vector<size_t> named;
    std::vector<Fact> facts;
    std::map<std::string, bool> mods, parts;   // the player's: folder -> on; "better-life/needs" -> on
    Run run = NONE;
    bool trial = false;                        // begun by the release test: never goes on after a restart
    std::string loaded;                        // when the mods were loaded with this step, as in a crash report

    bool on() const { return !units.empty(); }
    Plan plan() const { return planOf(units, named, facts); }
    void answer(bool crashed) {
        const Plan p = plan();
        if (p.what == Plan::TRY) facts.push_back({p.on, crashed}), run = NONE, loaded.clear();
    }
    bool back() {
        if (facts.empty()) return false;
        facts.pop_back(), run = NONE, loaded.clear();
        return true;
    }
    std::vector<std::string> heldBack() const {  // what must not run now
        std::vector<std::string> out;
        const Plan p = plan();
        for (size_t i = 0; i < units.size(); ++i) {
            const bool guilty = std::find(p.guilty.begin(), p.guilty.end(), i) != p.guilty.end();
            // At the end: only who was found. When it is over without one, everything runs again.
            if (p.what == Plan::TRY ? !p.on[i] : (p.what == Plan::CULPRIT || p.what == Plan::PAIR) && guilty) out.insert(out.end(), units[i].keys.begin(), units[i].keys.end());
        }
        return out;
    }
};

// What the end of the last run says by itself.
enum class Last { NOTHING, CRASHED, ASK };
inline Last judge(const Search& s, const std::string& reportTime) {
    if (s.run == Search::NONE || s.plan().what != Plan::TRY) return Last::NOTHING;
    if (!s.loaded.empty() && reportTime >= s.loaded) return Last::CRASHED;
    return s.run == Search::LOADED ? Last::CRASHED : Last::ASK;  // LOADED: it did not get through the first minute, and nobody left it
}

inline constexpr const char* kRuns[] = {"none", "loaded", "minute", "left"};
inline std::string writeSearch(const Search& s) {
    std::string out = "# VINCO: the search for the mod that makes the game crash. Your own choice of mods stands in here, too (mod=, part=).\n"
                      "# Without this file the search is over and your mods are as you have them.\n";
    const auto bits = [](const Set& set) { std::string t; for (const char c : set) t += c ? '1' : '0'; return t; };
    for (const Unit& u : s.units) {
        out += "unit=";
        for (size_t i = 0; i < u.keys.size(); ++i) out.append(i ? 1 : 0, '|').append(u.keys[i]);
        out += "\t" + std::to_string(u.host) + "\t" + u.name + "\n";
    }
    for (const size_t i : s.named) out += "named=" + std::to_string(i) + "\n";
    for (const Fact& f : s.facts) out += std::string(f.crashed ? "crashed=" : "fine=") + bits(f.ran) + "\n";
    for (const auto& [folder, on] : s.mods) out += "mod=" + folder + "\t" + (on ? "on" : "off") + "\n";
    for (const auto& [key, on] : s.parts) out += "part=" + key + "\t" + (on ? "on" : "off") + "\n";
    if (s.trial) out += "trial=1\n";
    return out + "run=" + kRuns[s.run] + "\t" + s.loaded + "\nend=1\n";
}
// False: no search, or a file that is not whole. Then none is on: the player's mods were never written over.
inline bool readSearch(const std::string& text, Search* out) {
    Search s;
    bool whole = false, good = true;
    const auto split = [](const std::string& t, char at) {
        std::vector<std::string> parts;
        size_t from = 0;
        for (size_t to; (to = t.find(at, from)) != std::string::npos; from = to + 1) parts.push_back(t.substr(from, to - from));
        parts.push_back(t.substr(from));
        return parts;
    };
    for (std::string line : split(text, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#') continue;
        if (eq == std::string::npos) { good = false; break; }
        const std::string key = line.substr(0, eq);
        const std::vector<std::string> v = split(line.substr(eq + 1), '\t');
        const auto number = [](const std::string& t) { return t.empty() || t.size() > 4 || t.find_first_not_of("0123456789") != std::string::npos ? -1 : std::stoi(t); };
        if (key == "unit") {
            if (v.size() != 3 || v[0].empty() || s.units.size() >= 1000) { good = false; break; }
            Unit u{split(v[0], '|'), v[2], v[1] == "-1" ? -1 : number(v[1])};
            if (u.host >= static_cast<int>(s.units.size()) || (u.host < 0 && v[1] != "-1")) { good = false; break; }
            s.units.push_back(std::move(u));
        } else if (key == "named") {
            if (const int i = number(v[0]); i >= 0 && i < static_cast<int>(s.units.size())) s.named.push_back(static_cast<size_t>(i));
        } else if (key == "crashed" || key == "fine") {
            Fact f;
            f.crashed = key == "crashed";
            for (const char c : v[0]) f.ran.push_back(c == '1' ? 1 : 0);
            if (f.ran.size() != s.units.size()) { good = false; break; }
            s.facts.push_back(std::move(f));
        } else if (key == "mod" || key == "part") {
            if (v.size() == 2) (key == "mod" ? s.mods : s.parts)[v[0]] = v[1] == "on";
        } else if (key == "run") {
            for (int i = 0; i < 4; ++i) if (v[0] == kRuns[i]) s.run = static_cast<Search::Run>(i);
            if (v.size() > 1) s.loaded = v[1];
        } else if (key == "trial") s.trial = true;
        else if (key == "end") whole = true;
    }
    if (!good || !whole || !s.on()) return false;
    *out = std::move(s);
    return true;
}

}  // namespace vhcrash
