// The rounds of the release test (2026-12-25): which question comes next, what is kept beside the menu, and the lines a script outside
// reads (docs/mod-tests.md, "Rounds"). No Windows, no game in here. Tested by tests/releaserulestest.cpp.
//
// The questions stand in probe/rounds.txt, one a line: nr|round|seconds|who|title, and behind it |waits: who needs the
// answer. WHO: "probe" the part Game probe measures it, anything else a part of the release test by its word (release_rounds.inc), or
//   mod:<id>                    the test of that mod or part of Better Life, its own test.lua
//   mod:<id>/<case> ; <case>    only these cases of it, by their names or the beginning of them
//   mod:<id>/!<case> ; <case>   all but these
// A line "stand|<n>|<numbers>": the measuring of these questions was changed. What is kept of them from an older stand counts for nothing.
// VINCO_TestRounds.txt keeps what became of each. It lies beside the menu and not in the store of a mod: it must not follow a save.
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace vhround {
constexpr int kMost = 1500;  // seconds of one block: 25 minutes
constexpr int kTries = 2;    // so often a question is asked that ends the game or gets no answer
struct Asked { int nr = 0; char round = 'b'; int secs = 0; std::string who, title, waits; int stand = 1; bool calm = false; };

inline std::vector<std::string> cells(const std::string& line, size_t most) {
    std::vector<std::string> out;
    size_t from = 0;
    while (out.size() + 1 < most) {
        const size_t at = line.find('|', from);
        if (at == std::string::npos) break;
        out.push_back(line.substr(from, at - from)), from = at + 1;
    }
    out.push_back(line.substr(from));
    return out;
}
inline int whole(const std::string& s) { return s.empty() || s.find_first_not_of("0123456789") != std::string::npos || s.size() > 6 ? -1 : std::atoi(s.c_str()); }
inline bool nextLine(std::istringstream& in, std::string& line) {
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty() && line[0] != '#') return true;
    }
    return false;
}
inline std::vector<Asked> readList(const std::string& text) {
    std::vector<Asked> out;
    std::istringstream in(text);
    std::set<int> seen;
    std::map<int, int> stands;
    std::set<int> calm;
    for (std::string line; nextLine(in, line);) {
        const auto c = cells(line, 6);
        if (c.size() == 3 && c[0] == "stand") {
            std::istringstream numbers(c[2]);
            for (std::string nr; numbers >> nr;) if (whole(nr) > 0) stands[whole(nr)] = std::max(1, whole(c[1]));
        }
        if (c.size() == 3 && c[0] == "calm") {
            std::istringstream numbers(c[2]);
            for (std::string nr; numbers >> nr;) if (whole(nr) > 0) calm.insert(whole(nr));
        }
        if (c.size() < 5 || (c[1] != "a" && c[1] != "b") || c[3].empty()) continue;  // round c is the player's: never asked by itself
        const int nr = whole(c[0]), secs = whole(c[2]);
        if (nr > 0 && secs > 0 && secs <= kMost && seen.insert(nr).second) out.push_back({nr, c[1][0], secs, c[3], c[4], c.size() > 5 ? c[5] : ""});
    }
    for (Asked& q : out) if (const auto it = stands.find(q.nr); it != stands.end()) q.stand = it->second;
    for (Asked& q : out) q.calm = calm.count(q.nr) != 0;
    return out;
}

// "mod:<id>/<case> ; <case>": the test a mod brings itself, and which cases of it.
struct ModAsk {
    std::string id;        // "": not the test of a mod but a part of the release test, and that is WORD
    std::string word;
    std::vector<std::string> cases;
    bool without = false;  // all but these
    bool placed = false;   // "@x,y,z" at the end: you are taken there first
    float at[3] = {};
};
inline ModAsk modAsk(const std::string& who) {
    ModAsk m;
    const auto cutPlace = [&m](std::string& text) {
        const size_t place = text.rfind('@');
        if (place == std::string::npos || sscanf_s(text.c_str() + place, "@%f,%f,%f", &m.at[0], &m.at[1], &m.at[2]) != 3) return;
        m.placed = true, text.erase(place);
    };
    if (who.rfind("mod:", 0) != 0) return m.word = who, cutPlace(m.word), m;
    const size_t cut = who.find('/');
    m.id = who.substr(4, cut == std::string::npos ? cut : cut - 4);
    if (cut == std::string::npos) return m;
    std::string rest = who.substr(cut + 1);
    cutPlace(rest);
    if (!rest.empty() && rest[0] == '!') m.without = true, rest.erase(0, 1);
    for (size_t from = 0; from <= rest.size();) {
        const size_t at = std::min(rest.find(" ; ", from), rest.size());
        if (at > from) m.cases.push_back(rest.substr(from, at - from));
        from = at + 3;
    }
    return m;
}
// A case stands in the test as T.case("name or, through a little function of the test's own, as panelCase("name. Until 2026-12-26 only the first
// was found, and a dozen questions were left out without a word to anybody.
inline bool brings(const std::string& test, const std::string& name) {
    return test.find("T.case(\"" + name) != std::string::npos || test.find("Case(\"" + name) != std::string::npos ||
           test.find("K.real(\"" + name) != std::string::npos;      // eyes_test.lua: a case that is only in the game
}
// Why it cannot be asked in this package: "" it can. TEST is the test.lua of the mod, INSTALLED whether the mod is there at all.
inline std::string notThere(const ModAsk& m, bool installed, const std::string& test) {
    if (!installed) return m.id + " is not installed";
    if (test.empty()) return m.id + " brings no test";
    if (!m.without)
        for (const std::string& c : m.cases) if (!brings(test, c)) return "case not there: " + m.id + ", \"" + c + "\"";
    return "";
}
// In front of the test.lua, on its first line so that its line numbers stay: only the wanted cases are taken, and no switch is turned.
inline std::string only(const ModAsk& m) {
    if (m.cases.empty()) return "";
    std::string list;
    for (const std::string& c : m.cases) {
        list += '"';
        for (const char ch : c) { if (ch == '"' || ch == '\\') list += '\\'; list += ch; }
        list += "\",";
    }
    return "do local add, names = T.case, {" + list + "} T.case = function(name, fn) local hit = false for _, n in ipairs(names) do hit = hit or tostring(name):sub(1, #n) == n end if hit == " +
           (m.without ? "false" : "true") + " then return add(name, fn) end end end " + (m.without ? "" : "T.noSweep = true ");
}

class Book {
public:
    struct Kept { std::string how; int tries = 0; bool begun = false, crashed = false, absent = false; int stand = 1; };  // how: answered, unclear, skipped, "" never came to an end

    void read(const std::string& text) {
        all_.clear();
        std::istringstream in(text);
        for (std::string line; nextLine(in, line);) {
            const auto c = cells(line, 5);
            const int nr = c.size() >= 4 ? whole(c[0]) : -1, tries = c.size() >= 4 ? whole(c[1]) : -1;
            if (nr <= 0 || tries < 0) continue;
            Kept k;
            k.tries = tries, k.begun = c[2] == "begun", k.crashed = c[3] == "crashed", k.absent = c[3] == "absent";
            if (c[2] == "answered" || c[2] == "unclear" || c[2] == "skipped") k.how = c[2];
            if (c.size() > 4) k.stand = std::max(1, whole(c[4]));
            all_[nr] = k;
        }
    }
    // Questions that are measured in another way now: forgotten and asked anew. -> their numbers
    std::vector<int> changed(const std::vector<Asked>& list) {
        std::vector<int> out;
        for (const Asked& q : list) {
            const auto it = all_.find(q.nr);
            if (it != all_.end() && it->second.stand < q.stand) all_.erase(it), out.push_back(q.nr);
            if (q.stand > 1) stands_[q.nr] = q.stand;
        }
        return out;
    }
    std::string text() const {
        std::string out = "# VINCO test rounds: number|times asked|answered, unclear, skipped, begun or open|crashed when it ended the game, absent when this package does not bring it|the stand of its measuring when that was changed. Delete this file to begin from the start.\n";
        for (const auto& [nr, k] : all_)
            out += std::to_string(nr) + '|' + std::to_string(k.tries) + '|' + (k.begun ? "begun" : k.how.empty() ? "open" : k.how) + '|' + (k.crashed ? "crashed" : k.absent ? "absent" : "-") + (k.stand > 1 ? '|' + std::to_string(k.stand) : "") + '\n';
        return out;
    }
    // Begun and never ended: the game went away in the middle of it. Said once, then it is an open question that was asked once more.
    std::vector<int> broken() {
        std::vector<int> out;
        for (auto& [nr, k] : all_)
            if (k.begun) k.begun = false, k.crashed = true, k.how.clear(), out.push_back(nr);
        return out;
    }
    void begin(int nr) { Kept& k = all_[nr]; ++k.tries, k.begun = true, k.stand = standOf(nr); }
    void done(int nr, const std::string& how) { Kept& k = all_[nr]; k.begun = false, k.crashed = false, k.how = how; }
    // What this package does not bring: skipped, but that was no try. It stays away until READY says that it is there now.
    void absent(int nr) { Kept& k = all_[nr]; k = {"skipped", std::max(0, k.tries - 1), false, false, true, standOf(nr)}; }
    bool isAbsent(int nr) const { const auto it = all_.find(nr); return it != all_.end() && it->second.absent; }
    void ready(int nr) { const auto it = all_.find(nr); if (it != all_.end() && it->second.absent) it->second.absent = false, it->second.how.clear(); }
    void neverMind(int nr) {  // you stopped it: that was no try
        const auto it = all_.find(nr);
        if (it == all_.end() || !it->second.begun) return;
        it->second.begun = false, it->second.tries = std::max(0, it->second.tries - 1);
        if (!it->second.tries && it->second.how.empty()) all_.erase(it);
    }
    bool open(int nr) const {
        const auto it = all_.find(nr);
        return it == all_.end() || (it->second.how != "answered" && !it->second.absent && it->second.tries < kTries);
    }
    int tries(int nr) const { const auto it = all_.find(nr); return it == all_.end() ? 0 : it->second.tries; }
    bool leftOut(int nr) const { const auto it = all_.find(nr); return it != all_.end() && it->second.crashed && it->second.tries >= kTries; }
    // Round b takes over what round a left open. What was never asked comes first, then what was asked once.
    std::vector<Asked> todo(const std::vector<Asked>& list, char round) const {
        std::vector<Asked> out;
        for (const char r : {'a', 'b'})
            for (const Asked& q : list)
                if (q.round == r && (r == round || round == 'b') && open(q.nr)) out.push_back(q);
        std::stable_sort(out.begin(), out.end(), [this](const Asked& x, const Asked& y) { return tries(x.nr) < tries(y.nr); });
        return out;
    }
    int left(const std::vector<Asked>& list, char round) const { return static_cast<int>(todo(list, round).size()); }
    void again(const std::vector<Asked>& list, char round) {
        for (const Asked& q : list) if (q.round == round) all_.erase(q.nr);
    }

private:
    int standOf(int nr) const { const auto it = stands_.find(nr); return it == stands_.end() ? 1 : it->second; }
    std::map<int, Kept> all_;
    std::map<int, int> stands_;
};

// What still fits when so many seconds are gone; what was asked in this block is not asked again in it. Later ones may be shorter: they go first then.
inline std::vector<Asked> fits(const std::vector<Asked>& todo, const std::set<int>& asked, double gone) {
    std::vector<Asked> out;
    for (const Asked& q : todo)
        if (!asked.count(q.nr) && gone + q.secs <= kMost) out.push_back(q), gone += q.secs;
    return out;
}
inline int seconds(const std::vector<Asked>& list) { int s = 0; for (const Asked& q : list) s += q.secs; return s; }

// The lines, word for word as the script reads them. The log puts its time and "release test: " in front.
inline std::string head(char round) { return std::string("ROUND ") + round + ' '; }
inline std::string begun(char round, size_t n, int secs) { return head(round) + "begun: " + std::to_string(n) + " questions, about " + std::to_string((secs + 59) / 60) + " min"; }
inline std::string asks(char round, int nr) { return head(round) + "question " + std::to_string(nr) + " begun"; }
inline std::string answers(char round, int nr, const std::string& how, int secs) { return head(round) + "question " + std::to_string(nr) + " done: " + how + ' ' + std::to_string(secs) + " s"; }
inline std::string over(char round, int answered, int unclear, int skipped, int left) {
    return head(round) + "over: " + std::to_string(answered) + " answered, " + std::to_string(unclear) + " unclear, " + std::to_string(skipped) + " skipped, " + std::to_string(left) + " left";
}

// The test of the part Game probe is over, and nobody said what became of its last question. It was asked: only when the test itself broke
// off is it skipped. On 2026-12-25 the last word of M49 was lost, and a measured question counted as skipped.
inline std::string untold(bool brokeOff) { return brokeOff ? "skipped" : "unclear"; }

// The camera looks level again before the next picture: after a dive or a fall it stayed straight down, and nine pictures of 2026-12-25 showed
// the ground. No function of the game turns it, so the mouse does, a little each picture. Which way the mouse turns it, it finds out by itself.
struct LevelCamera {
    static constexpr float kTilted = 0.6f, kLevel = 0.25f;  // radians: it begins above the first and rests below the second
    int way = 1, worse = 0, steps = 0;
    bool on = false;
    float last = 0;
    int step(float pitch) {  // how far the mouse goes this picture, up or down; 0 = leave it
        if (!(pitch > -4.f && pitch < 4.f)) return 0;  // no number, or degrees
        const float off = pitch < 0 ? -pitch : pitch;
        if (!on && off < kTilted) return steps = 0;
        if (on && off < kLevel) return on = false, steps = 0;
        if (steps > 600) return 0;  // something else holds it: not for ever. It may try again once it was level
        if (!on) on = true, worse = 0, last = off;
        if (++steps % 6 == 0) {
            if (off > last - 0.002f && ++worse >= 2) way = -way, worse = 0;
            last = off;
        }
        return (pitch < 0 ? -14 : 14) * way;
    }
};

// What the part Game probe says while it measures (kind "round" of its log): "begun 38", "done 38 unclear", "waits <why>".
struct Said { enum What { nothing, begins, ends, waits, hand, look } what = nothing; int nr = 0; std::string text; int dx = 0, dy = 0; };
inline Said heard(const std::string& line) {
    std::istringstream in(line);
    std::string word, how;
    in >> word;
    if (word == "waits") {
        const size_t at = line.find("waits ");
        return at == std::string::npos ? Said{} : Said{Said::waits, 0, line.substr(at + 6)};
    }
    if (word == "hand") {  // the buttons of the real mouse: nr 1 fire, 2 aim, 3 both, 0 none
        int held = 0;
        while (in >> how) held |= how == "fire" ? 1 : how == "aim" ? 2 : how == "run" ? 4 : 0;
        return {Said::hand, held, ""};
    }
    if (word == "look") {  // the real mouse moves by so many units, right and down
        Said s{Said::look, 0, ""};
        if (!(in >> s.dx >> s.dy)) return {};
        s.dx = std::clamp(s.dx, -80, 80), s.dy = std::clamp(s.dy, -80, 80);
        return s;
    }
    std::string nr;
    in >> nr >> how;
    if (word == "begun" && whole(nr) > 0) return {Said::begins, whole(nr), ""};
    if (word == "done" && whole(nr) > 0 && (how == "answered" || how == "unclear" || how == "skipped")) return {Said::ends, whole(nr), how};
    return {};
}
// The rear-view mirror (release_mirror.inc) as one question. It says PASS, FAIL, LOOK or SKIP of each glass and at the end a verdict; whether
// ray tracing is on nobody can ask the game. So when not one glass showed the car behind you, that is no "no" but "unclear".
struct MirrorTold {
    bool verdict = false, faults = false, turned = false;  // the line VERDICT came, and with FAULTS; the camera was turned while driving, and that was measured
    int fails = 0, ran = 0;                                // RESULT FAIL, and how many were no SKIP
    int showed = 0;                                        // glasses that showed the car behind you
    double beside = 0, jump = 0;                           // while turning, on average, in widths of the screen
    std::string skipped;                                   // why something did not run
};
struct Verdict { std::string how, answer, text; };         // answered, unclear or skipped; yes, no or open
inline Verdict mirrorSays(const MirrorTold& m) {
    char b[120];
    snprintf(b, sizeof(b), "%.4f beside its place and %.4f from picture to picture while turning, %d glasses showed the car, %d faults", m.beside, m.jump, m.showed, m.fails);
    const std::string why = m.skipped.empty() ? "" : "; not run: " + m.skipped;
    if (!m.ran) return {"skipped", "open", "nothing was run" + why};
    if (!m.verdict) return {"unclear", "open", "it did not come to its verdict" + why};
    if (!m.showed) return {"unclear", "open", "no glass showed the car behind you: is ray tracing on? " + std::string(b) + why};
    if (m.faults || m.fails || (m.turned && (m.beside > 0.008 || m.jump > 0.008))) return {"answered", "no", b + why};
    if (!m.turned) return {"unclear", "open", "without a fault, but turning the camera while driving was not measured" + why};
    return {"answered", "yes", b + why};
}
// The words of VINCO_ReleaseTest.txt: "round-a", "round-b", with ":again" from the start. 0: no round.
struct Word { char round = 0; bool again = false; };
inline Word word(const std::string& w) {
    if (w.rfind("round-", 0) != 0 || w.size() < 7 || (w[6] != 'a' && w[6] != 'b')) return {};
    const std::string rest = w.substr(7);
    return rest.empty() ? Word{w[6], false} : rest == ":again" ? Word{w[6], true} : Word{};
}
}  // namespace vhround
