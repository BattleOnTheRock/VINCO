#pragma once
// Which mods and parts belong together, for MODS > Library: mods-builtin/scripts/better-life/links.txt, read here and by tests/links_test.py.
// "needs" is what one cannot work without, "better" what it does more with. Nothing here switches anything: it says what would stop or lose
// something, and what is missing, and the page asks (menu/lua/mod_links_page.inc). Without the file there are no links, and all goes on as
// before. No game, no page: tests/modlinkstest.cpp.
#include <algorithm>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace vhlinks {
enum State { MISSING, OFF, ON };          // MISSING: not in the mods folder
struct Link {
    std::string who, other, words;        // words: what does not happen without it, or what it gets from it
    bool needs = false;
};
struct Is {
    std::string name;                     // as the library shows it
    State state = MISSING;
};
using Ask = std::function<Is(const std::string& id)>;
struct Row {                              // one line of a card or of the question
    std::string id, name, words;
    State state = MISSING;
};

inline std::string cut(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
// "who | needs | other | words", "who | better | other | words"; "small" lines are for the test. Anything else is passed over.
inline std::vector<Link> parse(const std::string& text) {
    std::vector<Link> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line) && out.size() < 2000;) {
        if (line = cut(line); line.empty() || line[0] == '#') continue;
        std::vector<std::string> part;
        std::istringstream cells(line);
        for (std::string cell; std::getline(cells, cell, '|');) part.push_back(cut(cell));
        if (part.size() != 4 || (part[1] != "needs" && part[1] != "better") || part[0].empty() || part[2].empty() || part[0] == part[2]) continue;
        out.push_back({part[0], part[2], part[3], part[1] == "needs"});
    }
    return out;
}

struct Book {
    std::vector<Link> all;

    // What WHO needs (NEEDS) or does more with, in the order of the file.
    std::vector<Row> of(const std::string& who, bool needs, const Ask& ask) const {
        std::vector<Row> out;
        for (const Link& l : all)
            if (l.who == who && l.needs == needs) { const Is is = ask(l.other); out.push_back({l.other, is.name, l.words, is.state}); }
        return out;
    }
    // Who needs WHO, or does more with it.
    std::vector<Row> neededBy(const std::string& who, bool needs, const Ask& ask) const {
        std::vector<Row> out;
        for (const Link& l : all)
            if (l.other == who && l.needs == needs) { const Is is = ask(l.who); out.push_back({l.who, is.name, l.words, is.state}); }
        return out;
    }
    // What runs and stops when WHO goes off: whoever needs it, and whoever needs those.
    std::vector<Row> stops(const std::string& who, const Ask& ask) const {
        std::vector<Row> out;
        std::set<std::string> seen{who};
        std::vector<std::string> todo{who};
        while (!todo.empty()) {
            const std::string one = todo.back();
            todo.pop_back();
            for (Row& r : neededBy(one, true, ask))
                if (r.state == ON && seen.insert(r.id).second) todo.push_back(r.id), out.push_back(std::move(r));
        }
        return out;
    }
    // What runs, goes on, and gets less without WHO.
    std::vector<Row> loses(const std::string& who, const Ask& ask) const {
        const auto gone = stops(who, ask);
        std::vector<Row> out;
        for (Row& r : neededBy(who, false, ask))
            if (r.state == ON && std::none_of(gone.begin(), gone.end(), [&](const Row& g) { return g.id == r.id; })) out.push_back(std::move(r));
        return out;
    }
    // What WHO cannot do without and does not have, and what that needs in turn. The deepest first: they are switched on in this order.
    std::vector<Row> lacks(const std::string& who, const Ask& ask) const {
        std::vector<Row> out;
        std::set<std::string> seen{who};
        const std::function<void(const std::string&)> walk = [&](const std::string& one) {
            for (Row& r : of(one, true, ask)) {
                if (!seen.insert(r.id).second) continue;
                walk(r.id);
                if (r.state != ON) out.push_back(std::move(r));
            }
        };
        walk(who);
        return out;
    }
    // What is there, is off, and would give WHO more.
    std::vector<Row> couldHave(const std::string& who, const Ask& ask) const {
        std::vector<Row> out;
        for (Row& r : of(who, false, ask)) if (r.state == OFF) out.push_back(std::move(r));
        return out;
    }
};

// "A, B +3", each name through SAY
inline std::string names(const std::vector<Row>& rows, size_t most = 4, std::string (*say)(const std::string&) = nullptr) {
    std::string out;
    for (size_t i = 0; i < rows.size() && i < most; ++i) out += (i ? ", " : "") + (say ? say(rows[i].name) : rows[i].name);
    return rows.size() > most ? out + " +" + std::to_string(rows.size() - most) : out;
}

// The question before a switch. It is asked, never decided: every button says what it does.
enum Act { KEEP, ONLY_THIS, WITH_THEM };
struct Question {
    bool open = false, on = false;        // on: something is to be switched on; else off
    std::string id, name;
    std::vector<Row> hard, soft;          // off: what stops, what loses something. on: what is missing, what it would do more with
    bool asks(bool onlyHard) const { return !hard.empty() || (!on && !onlyHard && !soft.empty()); }
    bool canAll() const { return std::any_of(hard.begin(), hard.end(), [&](const Row& r) { return on ? r.state == OFF : r.state == ON; }); }
    // What is switched after ACT, in this order: (id, on).
    std::vector<std::pair<std::string, bool>> after(Act act) const {
        std::vector<std::pair<std::string, bool>> out;
        if (act == KEEP) return out;
        if (act == WITH_THEM)
            for (const Row& r : hard) if (r.state == (on ? OFF : ON)) out.push_back({r.id, on});
        if (!on) std::reverse(out.begin(), out.end());   // the last in the chain first
        out.push_back({id, on});
        return out;
    }
};
inline Question before(const Book& book, const std::string& id, bool on, const Ask& ask) {
    Question q;
    q.id = id, q.name = ask(id).name, q.on = on;
    if (on) q.hard = book.lacks(id, ask), q.soft = book.couldHave(id, ask);
    else q.hard = book.stops(id, ask), q.soft = book.loses(id, ask);
    return q;
}
}  // namespace vhlinks
