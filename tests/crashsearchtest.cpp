// The search for the mod that makes the game crash (menu/crash_search.h): whole searches with a pretended player. No game.
#include "../menu/crash_search.h"

#include <functional>
#include <string>
#include <vector>

#include "support/check.h"

using namespace vhcrash;

namespace {
std::vector<Unit> plain(size_t n) {
    std::vector<Unit> out;
    for (size_t i = 0; i < n; ++i) out.push_back({{"mod-" + std::to_string(i)}, "Mod " + std::to_string(i), -1});
    return out;
}
struct Played {
    Plan end;
    int steps = 0, about = 0;  // about: what the first step said
    bool sound = true;         // a part never without its bundle, nothing asked twice, the count of steps never falls behind
};
// Plays to the end; the file is written and read between all steps, as if the game had ended each time.
Played play(Search s, const std::function<bool(const Set&, int)>& crashes) {
    Played out;
    for (;; ++out.steps) {
        Search again;
        if (!readSearch(writeSearch(s), &again)) return out.sound = false, out;
        s = again;
        const Plan p = s.plan();
        if (p.what != Plan::TRY || out.steps > 60) return out.end = p, out;
        if (!out.steps) out.about = p.about;
        out.sound = out.sound && p.about >= p.step && p.step == out.steps + 1 && !p.suspects.empty();
        for (size_t i = 0; i < s.units.size(); ++i) out.sound = out.sound && (!p.on[i] || s.units[i].host < 0 || p.on[static_cast<size_t>(s.units[i].host)]);
        for (const Fact& f : s.facts) out.sound = out.sound && f.ran != p.on;
        s.answer(crashes(p.on, out.steps));
    }
}
Search searchOf(std::vector<Unit> units, std::vector<size_t> named = {}) {
    Search s;
    s.units = std::move(units), s.named = std::move(named);
    return s;
}
int log2up(size_t n) { return inside::halvings(n); }
}  // namespace

int main() {
    for (const size_t n : {size_t{1}, size_t{2}, size_t{7}, size_t{25}, size_t{60}}) {
        const std::string of = " of " + std::to_string(n);
        bool found = true, sound = true, near = true;
        int most = 0;
        for (size_t bad = 0; bad < n; ++bad) {
            const Played p = play(searchOf(plain(n)), [bad](const Set& on, int) { return on[bad] != 0; });
            found = found && p.end.what == Plan::CULPRIT && p.end.guilty == std::vector<size_t>{bad};
            sound = sound && p.sound, most = std::max(most, p.steps), near = near && std::abs(p.steps - p.about) <= 2;
        }
        check("one culprit" + of + ": always found", found);
        check("one culprit" + of + ": every step sound, and the first one says about how many", sound && near);
        check("one culprit" + of + ": few steps", most <= log2up(n) + 2, std::to_string(most));
        const Played none = play(searchOf(plain(n)), [](const Set&, int) { return false; });
        check("it never crashes again" + of + ": nobody is accused", none.end.what == Plan::NOTHING && none.end.guilty.empty() && none.sound && none.steps <= log2up(n) + 2, std::to_string(none.steps));
        const Played other = play(searchOf(plain(n)), [](const Set&, int) { return true; });
        check("it always crashes" + of + ": none of ours", other.end.what == Plan::NOT_OURS && other.end.guilty.empty() && other.sound && other.steps <= log2up(n) + 2, std::to_string(other.steps));
    }
    for (const size_t n : {size_t{2}, size_t{7}, size_t{25}}) {
        bool found = true, sound = true;
        int most = 0;
        for (size_t a = 0; a < n; ++a)
            for (size_t b = a + 1; b < n; ++b) {
                const Played p = play(searchOf(plain(n)), [a, b](const Set& on, int) { return on[a] && on[b]; });
                std::vector<size_t> guilty = p.end.guilty;
                std::sort(guilty.begin(), guilty.end());
                found = found && p.end.what == Plan::PAIR && guilty == std::vector<size_t>{a, b};
                sound = sound && p.sound, most = std::max(most, p.steps);
            }
        check("a pair of " + std::to_string(n) + ": always both", found && sound);
        check("a pair of " + std::to_string(n) + ": few steps", most <= 2 * log2up(n) + 4, std::to_string(most));
    }
    {
        const Played p = play(searchOf(plain(12)), [](const Set& on, int) { return on[1] && on[5] && on[9]; });
        check("three that only crash together: no wrong name", p.end.what == Plan::UNCLEAR && p.sound);
        // One answer is wrong: fine, though it had crashed. It may end without a result, but it never goes on for ever.
        int unclear = 0, right = 0;
        for (int wrong = 0; wrong < 6; ++wrong) {
            const Played w = play(searchOf(plain(25)), [wrong](const Set& on, int step) { return step != wrong && on[3]; });
            unclear += w.end.what == Plan::UNCLEAR || w.end.what == Plan::NOTHING, right += w.end.what == Plan::CULPRIT && w.end.guilty == std::vector<size_t>{3};
            check("a wrong answer in step " + std::to_string(wrong + 1) + ": an end, and never one alone who is innocent", w.steps < 20 && (w.end.what != Plan::CULPRIT || w.end.guilty[0] == 3), std::to_string(w.steps));
        }
        check("... and most of the time the right one is found all the same", right >= 4, std::to_string(unclear) + " " + std::to_string(right));
        Search s = searchOf(plain(4));
        s.facts = {{{1, 1, 0, 0}, true}, {{1, 1, 1, 0}, false}};
        check("answers against each other: the crash counts, and it is said", s.plan().what == Plan::TRY && s.plan().doubted == 1 && countOf(s.plan().on) == 1);
        check("... and steps can be taken back", s.back() && s.plan().what == Plan::TRY && !s.plan().doubted && s.back() && !s.back());
        check("nobody to suspect", planOf({}, {}, {}).what == Plan::NOTHING);
    }
    {   // a crash report names somebody
        const Plan first = planOf(plain(25), {17}, {});
        check("named by the report: runs first, alone", first.what == Plan::TRY && countOf(first.on) == 1 && first.on[17]);
        const Played p = play(searchOf(plain(25), {17}), [](const Set& on, int) { return on[17] != 0; });
        check("... two steps when it is right", p.end.what == Plan::CULPRIT && p.end.guilty == std::vector<size_t>{17} && p.steps <= 2, std::to_string(p.steps));
        const Played q = play(searchOf(plain(25), {17}), [](const Set& on, int) { return on[4] != 0; });
        check("... and found all the same when it is not", q.end.what == Plan::CULPRIT && q.end.guilty == std::vector<size_t>{4} && q.steps <= 8, std::to_string(q.steps));
        // It is named in the middle of a search: no answer is lost.
        Search s = searchOf(plain(25));
        s.answer(true), s.named = {2};
        check("named later: next, alone", countOf(s.plan().on) == 1 && s.plan().on[2]);
    }
    {   // who belongs together
        const std::vector<Unit> u = unitsOf({{"better-life", "Better Life", "better-life", {}, {{"needs", "Needs"}, {"pet", "Pet"}}}, {"crew", "Crew", "crew", {}, {}},
                                             {"heist", "Heist", "heist", {"crew"}, {}}, {"far", "Far", "far", {"heist", "gone"}, {}}, {"taxi", "Taxi", "taxi", {}, {}}});
        check("mods that need each other are one", u.size() == 5 && u[1].keys == std::vector<std::string>{"crew", "heist", "far"} && u[1].name == "Crew + Heist + Far" && u[2].keys[0] == "taxi");
        check("parts know their bundle", u[3].keys[0] == "better-life/needs" && u[3].host == 0 && u[4].name == "Pet" && u[4].host == 0 && u[0].host == -1);
        const auto finds = [&u](size_t bad) {
            const Played p = play(searchOf(u), [bad](const Set& on, int) { return on[bad] != 0; });
            return p.sound && p.end.what == Plan::CULPRIT && p.end.guilty == std::vector<size_t>{bad};
        };
        check("a part, the bundle itself, a mod: each is told apart", finds(0) && finds(1) && finds(2) && finds(3) && finds(4));
        const Played pair = play(searchOf(u), [](const Set& on, int) { return on[2] && on[4]; });
        check("a part and a mod that only crash together", pair.sound && pair.end.what == Plan::PAIR && pair.end.guilty.size() == 2);
        check("the report names a mod or a part", namedIn(u, "x\nLast action: Built-in > Taxi\r\nDetours: Needs") == std::vector<size_t>{2} && namedIn(u, "x\nLast action: better-life > NEEDS > Settings") == std::vector<size_t>{3});
        check("... not a part of a word, and nobody without a report", namedIn(u, "\nLast action: Taxis and petrol\n").empty() && namedIn(u, "").empty());
    }
    {   // what does not run, step by step
        Search s = searchOf(plain(4));
        check("half of them", s.heldBack() == std::vector<std::string>({"mod-2", "mod-3"}));
        s.answer(false), s.answer(true), s.answer(true);
        check("at the end only the one that was found stays off", s.plan().what == Plan::CULPRIT && s.heldBack() == std::vector<std::string>{"mod-2"});
        s.answer(true);
        check("an answer after the end changes nothing", s.facts.size() == 3);
        s.facts.clear(), s.facts.push_back({{0, 0, 0, 0}, true});
        check("none of ours: all of them run again", s.plan().what == Plan::NOT_OURS && s.heldBack().empty());
    }
    {   // the file
        Search s = searchOf(unitsOf({{"better-life", "Better Life", "better-life", {}, {{"needs", "Needs"}}}, {"a", "A = b", "a", {}, {}}, {"b", "B", "b", {"a"}, {}}}), {1});
        s.mods = {{"a", true}, {"old", false}}, s.parts = {{"better-life/needs", true}, {"better-life/pet", false}};
        s.answer(true), s.run = Search::MINUTE, s.loaded = "2026-12-26 14:00:00";
        Search r;
        const std::string text = writeSearch(s);
        check("written and read: the same", readSearch(text, &r) && writeSearch(r) == text && r.mods == s.mods && r.parts == s.parts && r.units[1].name == "A = b + B" && r.run == Search::MINUTE);
        bool never = true;
        for (size_t cut = 0; cut + 6 < text.size(); ++cut) never = never && !readSearch(text.substr(0, cut), &r);
        check("a file that is cut off anywhere: no search", never);
        check("nonsense: no search", !readSearch("", &r) && !readSearch("unit=a\t9\tA\nend=1\n", &r) && !readSearch("unit=a\t-1\tA\ncrashed=11\nend=1\n", &r) && !readSearch("hello\nend=1\n", &r));
    }
    {   // the end of the last run
        Search s = searchOf(plain(4));
        s.run = Search::MINUTE, s.loaded = "2026-12-26 14:00:00";
        check("a crash report after the mods were loaded: crashed", judge(s, "2026-12-26 14:20:00") == Last::CRASHED);
        check("an older one: the player is asked", judge(s, "2026-12-26 13:59:59") == Last::ASK && judge(s, "") == Last::ASK);
        s.run = Search::LEFT;
        check("left in the ordinary way: asked", judge(s, "") == Last::ASK);
        s.run = Search::LOADED;
        check("gone within the first minute: crashed", judge(s, "") == Last::CRASHED);
        s.run = Search::NONE, s.loaded.clear();
        check("the step has not run yet: nothing", judge(s, "2026-12-26 14:20:00") == Last::NOTHING);
        check("the time of a report", timeOfReport("File: x\nVINCO crash report\r\nTime: 2026-12-26 14:03:11\r\n") == "2026-12-26 14:03:11" && timeOfReport("x").empty() && timeOfReport("\nTime: 2026").empty());
    }
    return vtest::finish("crashsearchtest");
}
