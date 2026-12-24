// Sentences with a name in the middle (2026-12-22), for menu/lang.h: "Buddy found a wallet with $15 in it".
//
// A line of a table may have gaps, written {}:   {} found a wallet with ${} in it => {} hat eine Brieftasche mit {} $ gefunden
// A gap takes any text, a number too; # takes a number as everywhere. What stood in a gap is looked up by itself and put
// back in order; {1}, {2} ... in the translation names a gap when the order is another one. A gap may be empty, wherever it
// stands: "(# parts{})" is "(12 parts, 2 refused)" and "(12 parts)", so a piece that is only there sometimes needs one line.
// A gap ends at the first place where the rest of the line can go on. When what is cut like that cannot stay ("everything (no permissions
// line in manifest", cut at the dot of "manifest.ini"), the next place is tried, and so on.
// Only asked when the whole text is in no table, and only once for each text (vhlang::tr remembers the result).
// A line that begins with a gap knows the end of a text, not its beginning: "Lua mod Taxi waits: store.json is in use by another program" is
// one for "Lua mod {} waits: {}", though "{} is in use by another program" has more letters. So such a line comes last when its
// first gap would hold the head of something else, a ": " or a " - ", unless what it holds is known as a whole.
// A gap in brackets, "({})", holds an aside: a reason, often in the words of Windows. A whole sentence may stay English there. What Lua says
// about a fault ("main.lua:226: attempt to compare number with nil") may stay in every gap: it is for the author of the mod.
// A gap behind a backslash, "scripts\{}", holds the name of a folder or a file. It is never looked up: scripts\pet is not scripts\Haustier.
// Native-free and without Windows. Tested by tests/langtest.cpp.
#pragma once
#include <algorithm>
#include <bitset>
#include <cstring>
#include <string>
#include <vector>

namespace vhlang::detail {
// Which two letters stand side by side somewhere in a text, roughly: a line with a pair the text does not have cannot fit. That spares nearly every search.
using Pairs = std::bitset<256>;
inline Pairs pairsOf(const std::string& s) {
    Pairs out;
    for (size_t i = 1; i < s.size(); ++i) out.set((static_cast<unsigned char>(s[i - 1]) * 31u + static_cast<unsigned char>(s[i])) & 255u);
    return out;
}
struct Gap {
    std::string key, value;
    size_t solid = 0;  // letters outside the gaps: the line that says the most wins
    std::string must;  // the longest piece outside the gaps and numbers: a text without it cannot fit
    std::vector<bool> aside;  // for each gap: it stands in brackets
    std::vector<bool> path;   // for each gap: it stands behind a backslash
    Pairs pairs;              // of MUST
};
using Gaps = std::vector<Gap>;

inline bool gapDigit(char c) { return c >= '0' && c <= '9'; }

inline void addGap(Gaps& out, const std::string& key, const std::string& value) {
    if (key.find("{}") == std::string::npos) return;
    Gap g{key, value, 0, {}, {}, {}, {}};
    std::string piece;
    for (size_t i = 0; i < key.size(); ++i) {
        const bool gap = key.compare(i, 2, "{}") == 0;
        if (gap) g.aside.push_back(i && key[i - 1] == '(' && key.compare(i + 2, 1, ")") == 0), g.path.push_back(i && key[i - 1] == '\\');
        if (gap || key[i] == '#') piece.clear();
        else piece += key[i];
        if (gap) ++i;
        else if (piece.size() > g.must.size()) g.must = piece;
        const unsigned char c = static_cast<unsigned char>(key[i]);
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80) ++g.solid;
    }
    g.pairs = pairsOf(g.must);
    if (g.solid >= 3 || key[0] == '[') out.push_back(std::move(g));  // "{} m": too little to know a sentence by; "[ON] {}" is a mark
}
inline void sortGaps(Gaps& all) {
    std::sort(all.begin(), all.end(), [](const Gap& a, const Gap& b) {
        if (a.solid != b.solid) return a.solid > b.solid;
        return a.key.size() != b.key.size() ? a.key.size() > b.key.size() : a.key < b.key;
    });
}

// Does AT stand inside a word, or inside a letter of more than one byte? Two gaps side by side never cut a text there: "Taxi" is not "Tax" and "i".
inline bool insideWord(const char* from, const char* at) {
    const auto more = [](char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; };
    const auto letter = [](char c) {  // \xC2 and \xE2 begin signs, like the dot and the arrow of a list
        const unsigned char u = static_cast<unsigned char>(c);
        return gapDigit(c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (u >= 0x80 && u != 0xC2 && u != 0xE2);
    };
    if (more(*at)) return true;
    const char* before = at - 1;
    while (before > from && more(*before)) --before;
    return letter(*before) && letter(*at);
}

constexpr size_t kGood = static_cast<size_t>(-1);
struct GapFit {
    std::vector<std::string> texts, numbers;
    int steps = 0, tried = 0;
    size_t bad = kGood;  // the gap whose text cannot stay: only another end of this one or of one before it can help
    bool spent() const { return steps > 20000 || tried > 64; }
};
// Does the text fit the line? Fills what stood in the gaps and the numbers. GOOD(fit) looks at a way to cut the text: kGood, or the number of the
// first gap with a text that cannot stay. Then the next way is tried.
template <typename Good>
inline bool fitGap(const char* p, const char* s, GapFit& fit, Good good) {
    const auto whole = [&] { return ++fit.tried, (fit.bad = good(fit)) == kGood; };
    for (; *p; ++p) {
        if (++fit.steps, fit.spent()) return false;
        if (p[0] == '{' && p[1] == '}') {
            const char* rest = p + 2;
            const size_t texts = fit.texts.size(), numbers = fit.numbers.size();
            if (!*rest) return fit.texts.emplace_back(s), whole();
            for (const char* e = s; *e && e - s < 1600;) {
                ++e;
                if (*rest == '#' ? gapDigit(e[-1]) || !(*e == '#' || gapDigit(*e)) : *rest == '{' ? insideWord(s, e) : *rest != *e) continue;
                fit.texts.emplace_back(s, static_cast<size_t>(e - s));
                if (fitGap(rest, e, fit, good)) return true;
                fit.texts.resize(texts), fit.numbers.resize(numbers);
                if (fit.spent() || (fit.bad != kGood && fit.bad < texts)) return false;
                fit.bad = kGood;
            }
            fit.texts.emplace_back();  // last of all: the piece is not there
            return fitGap(rest, s, fit, good);
        }
        if (*p == '#' && gapDigit(*s)) {
            const char* e = s;
            while (gapDigit(*e) || ((*e == '.' || *e == ',') && gapDigit(e[1]))) ++e;
            fit.numbers.emplace_back(s, static_cast<size_t>(e - s));
            s = e;
            continue;
        }
        if (*p != *s) return false;
        ++s;
    }
    return !*s && whole();
}
inline bool unitWord(const std::string& s) { return s == "km" || s == "mi" || s == "yd" || s == "ft" || s == "mph" || s == "kph"; }
// Words that begin with a small letter, those of a list ("files, menu, spawn") and the units of a number ("1.2 km") left out; a unit that
// is the whole piece has its number in the gap before it ("avg {} {}"). A piece with four or more reads like a part of a sentence: when one
// side of "ON: a few seconds later it ..." is such a piece without a translation, translating only the "ON" would give half a sentence in
// each language.
inline int smallWords(const std::string& s) {
    int words = 0;
    if (unitWord(s)) return 0;
    for (size_t i = 0; i + 1 < s.size(); ++i) {
        if (s[i] < 'a' || s[i] > 'z' || (i && s[i - 1] != ' ')) continue;
        const size_t end = s.find_first_of(" ,", i);
        const std::string word = s.substr(i, end == std::string::npos ? end : end - i);
        if (i > 1 && gapDigit(s[i - 2]) && unitWord(word)) continue;
        if (end == std::string::npos || s[end] != ',') ++words;
    }
    return words;
}
// "main.lua:226: attempt to compare number with nil": a fault in the words of Lua, with the file and the line at its beginning.
inline bool luaFault(const std::string& s) {
    const size_t at = s.find(".lua:");
    if (at == std::string::npos || at + 5 >= s.size() || !gapDigit(s[at + 5])) return false;
    const size_t head = (std::min)(s.find(": "), s.find(". "));
    return head == std::string::npos || head > at;
}
inline bool sentence(const std::string& s) { return smallWords(s) >= 4 && !luaFault(s); }

// The translation with the gaps filled again. SAY(piece, out) turns what stood in a gap into the language, false when it
// has none. A name may stay as it is, a sentence may not; and a line that says little itself ("{} and {}") only takes
// pieces that are translated or names, or it would turn one word in the middle of any English sentence.
// STRICT: only names may stay. PASS(piece): what a line has in a gap at its beginning says that the line comes later.
inline bool headInside(const std::string& piece) { return piece.find(": ") != std::string::npos || piece.find(" - ") != std::string::npos; }
template <typename Say, typename Pass>
inline bool lookupGap(const Gaps& all, const std::string& s, std::string& out, bool strict, Say say, Pass pass) {
    const Pairs pairs = pairsOf(s);
    for (const Gap& line : all) {
        if ((line.pairs & ~pairs).any()) continue;
        if (line.key[0] != '{' && line.key[0] != '#' && line.key[0] != s[0]) continue;
        if (s.find(line.must) == std::string::npos) continue;
        std::vector<std::string> told;  // what stands in the gaps afterwards
        const auto good = [&](const GapFit& way) {
            told.assign(way.texts.size(), {});
            for (size_t n = 0; n < way.texts.size(); ++n) {
                const std::string& piece = way.texts[n];
                if (n == 0 && line.key.compare(0, 2, "{}") == 0 && pass(piece)) return n;
                if (!line.path[n] && say(piece, told[n])) continue;
                if (!line.path[n] && (strict || line.solid < 12 ? smallWords(piece) >= 1 : !line.aside[n] && sentence(piece))) return n;
                told[n] = piece;
            }
            return kGood;
        };
        GapFit fit;
        if (!fitGap(line.key.c_str(), s.c_str(), fit, good)) continue;
        out.clear();
        size_t text = 0, number = 0;
        for (size_t i = 0; i < line.value.size(); ++i) {
            const char c = line.value[i];
            if (c == '{' && line.value.compare(i, 2, "{}") == 0) {
                if (text < told.size()) out += told[text++];
                ++i;
            } else if (c == '{' && i + 2 < line.value.size() && line.value[i + 1] >= '1' && line.value[i + 1] <= '9' && line.value[i + 2] == '}') {
                const size_t n = static_cast<size_t>(line.value[i + 1] - '1');
                if (n < told.size()) out += told[n];
                i += 2;
            } else if (c == '#' && number < fit.numbers.size()) {
                out += fit.numbers[number++];
            } else {
                out += c;
            }
        }
        return true;
    }
    return false;
}
}  // namespace vhlang::detail
