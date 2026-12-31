// Languages of the menu (2026-12-21): English, German, Spanish, and every other one somebody puts into the folder lang (lang_list.h).
//
// The code keeps its English texts: they stay the keys of the saved settings, of the search, of the logs and of the
// tests. A text is only replaced on its way to the screen, by looking it up in the chosen language's table
// (lang/de.txt, lang/es.txt ... beside the menu; one "English => translation" per line, UTF-8). What a table does not
// have stays English, so a table may be incomplete and anybody can add to it.
//
// Besides the whole text three forms are tried, so that composed texts are found too:
//   numbers      "Lua mods: 3 of 16 running"  ->  key "Lua mods: # of # running", each # is put back in order
//   label: value "Speed: fast"                ->  both sides on their own
//   paths        "MODS > Built-in > Pet dog"  ->  each part on its own
//   gaps         "Buddy is with you"          ->  key "{} is with you" (lang_gaps.h)
// Native-free and without Windows, like theme.h, so the test programs can include it. Used from the script fiber
// only (the launch screen's thread loads its own copy of a table with loadFile). Untested in game when written.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "lang_gaps.h"
#include "lang_list.h"
#include "text_core.h"

namespace vhlang {
inline std::atomic<int>& current() {
    static std::atomic<int> lang{EN};
    return lang;
}
using Table = std::unordered_map<std::string, std::string>;
// Reads one table (UTF-8) into OUT and returns how many entries were read; a later one takes the place of an earlier one. A file that
// is not there has none. The path stays a path all the way: turned into narrow text it throws when a folder has letters that the code
// page of Windows does not know.
template <typename Map>
inline size_t loadFile(const std::filesystem::path& path, Map& out) {
    textcore::Lines lines{path};
    size_t read = 0;
    for (std::string_view line; lines.next(line);)
        if (auto entry = entryOf(line)) out[std::move(entry->first)] = std::move(entry->second), ++read;
    return read;
}
// The file of a language, built in or not (FOLDER: the one that holds "lang"). Of a file somebody made, lines with a mistake are left out.
inline std::filesystem::path fileOf(const std::filesystem::path& folder, int lang) { return folder / "lang" / std::filesystem::u8path(codeOf(lang) + ".txt"); }
template <typename Map>
inline size_t loadWords(const std::filesystem::path& folder, int lang, Map& out) {
    if (lang <= EN) return 0;
    if (lang < kCount) return loadFile(fileOf(folder, lang), out);
    std::string text;
    if (!languages().there(lang) || filecore::readWhole(fileOf(folder, lang), text, files::kLargest) != filecore::Read::done) return 0;
    const files::Seen seen = files::read(text, [&out](std::string&& english, std::string&& own) { out[std::move(english)] = std::move(own); });
    return seen.fault ? 0 : seen.texts;
}

namespace detail {
struct Store {
    Table table[kMost];                                   // [EN] stays empty; those of the files are there once they were chosen
    Table upper[kMost];                                   // the same in capitals: "VITALS" finds "Vitals"
    Gaps gaps[kMost];                                     // the lines with {} in them
    std::unordered_map<std::string, std::string> done[kMost];  // what was asked before: the result, or "" for "stays English"
    std::unordered_map<std::string, std::string> gone[kMost];  // the answers before the last new beginning: somebody may still hold one
    std::unordered_set<std::string> missing;              // texts shown without a translation (for the list)
    bool loaded = false;
};
inline Store& store() {
    static Store s;
    return s;
}
inline bool hasLetter(const std::string& s) {
    for (unsigned char c : s)
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 0x80) return true;
    return false;
}
// Capitals in every writing that has them (letters.h; not the sharp s). DOTTED: as in Turkish, where i becomes a capital with a dot.
inline std::string capitals(const std::string& s, bool dotted = false) { return vhletters::capitals(s, dotted); }
inline bool dotted(int lang) {
    if (lang < kCount) return false;
    const std::string code = codeOf(lang);
    return code == "tr" || code == "az";
}
inline bool noSmallLetters(const std::string& s) {
    for (unsigned char c : s)
        if (c >= 'a' && c <= 'z') return false;
    return true;
}
// Capitals of a text that is in the chosen language already.
inline std::string capitalsHere(const std::string& s) { return capitals(s, dotted(current().load(std::memory_order_relaxed))); }
inline const std::string* exact(const Table& t, const std::string& s) {
    const auto it = t.find(s);
    return it == t.end() || it->second.empty() ? nullptr : &it->second;
}
// "Lua mods: 3 of 16 running" -> "Lua mods: # of # running" and the numbers; false when there is no number.
inline bool numberForm(const std::string& s, std::string& form, std::string numbers[], int& count, int most) {
    count = 0;
    form.clear();
    for (size_t i = 0; i < s.size();) {
        if (s[i] >= '0' && s[i] <= '9') {
            size_t j = i;
            while (j < s.size() && ((s[j] >= '0' && s[j] <= '9') ||
                                    ((s[j] == '.' || s[j] == ',') && j + 1 < s.size() && s[j + 1] >= '0' && s[j + 1] <= '9')))
                ++j;
            if (count >= most) return false;
            numbers[count++] = s.substr(i, j - i);
            form += '#';
            i = j;
        } else {
            form += s[i++];
        }
    }
    return count > 0;
}
// The text as it stands in a table: itself, in capitals, or with # for its numbers.
inline bool direct(const Table& t, const Table& caps, const std::string& s, std::string& out) {
    if (const std::string* hit = exact(t, s)) return out = *hit, true;
    if (noSmallLetters(s))
        if (const std::string* hit = exact(caps, s)) return out = *hit, true;
    std::string form, numbers[16];
    int count = 0;
    if (!numberForm(s, form, numbers, count, 16)) return false;
    const std::string* hit = exact(t, form);
    if (!hit && noSmallLetters(form)) hit = exact(caps, form);
    if (!hit) return false;
    out.clear();
    int used = 0;
    for (char ch : *hit) {
        if (ch == '#' && used < count) out += numbers[used++];
        else out += ch;
    }
    return true;
}
// Whole sentences one after the other, each in a table: a description and the "locked until ..." behind it.
inline bool joined(const Table& t, const Table& caps, const std::string& s, std::string& out, int most = 4) {
    if (direct(t, caps, s, out)) return true;
    if (most <= 0) return false;
    for (size_t i = 1; i + 1 < s.size(); ++i) {
        const bool line = s[i] == '\n';
        if (!line && (s[i] != ' ' || (s[i - 1] != '.' && s[i - 1] != '!' && s[i - 1] != '?' && s[i - 1] != ')'))) continue;
        size_t next = i;
        while (next < s.size() && s[next] == s[i]) ++next;
        std::string l, r;
        if (!direct(t, caps, s.substr(0, i), l) || !joined(t, caps, s.substr(next), r, most - 1)) continue;
        return out = l + s.substr(i, next - i) + r, true;
    }
    return false;
}
// What the pieces of one text gave: the same piece comes back with nearly every line and every place it can be cut at.
struct Asked {
    std::unordered_map<std::string, std::optional<std::string>> of[2][8];  // whole or not, and how deep: both decide what is tried
};
// WHOLE: only an answer without a word of English in it, names apart. tr() asks for that first, and only when no way through the text leads to one
// it takes the first that is good enough. So the order of the steps below decides nothing as long as one of them has the whole text.
inline bool lookup(const Table& t, const Table& caps, const Gaps& gaps, const std::string& s, std::string& out, bool whole, Asked& asked, int depth = 0) {
    if (s.empty() || !hasLetter(s)) return false;
    if (joined(t, caps, s, out)) return true;
    const auto mayStay = [whole](const std::string& piece) { return whole ? smallWords(piece) == 0 : !sentence(piece); };
    static constexpr const char* kSeparators[] = {" > ", "  \xE2\x80\xBA  ", " \xE2\x80\xBA ", "  \xC2\xB7  ", " \xC2\xB7 ", ": ", " - ", " \xE2\x80\x94 "};
    for (const char* sep : kSeparators)  // "Garage: car: which one ...": the split where both sides are known, not just the first
        for (size_t at = s.find(sep); at != std::string::npos; at = s.find(sep, at + 1)) {
            std::string l, r;
            if (at == 0 || !direct(t, caps, s.substr(0, at), l) || !joined(t, caps, s.substr(at + std::strlen(sep)), r)) continue;
            return out = l + sep + r, true;
        }
    if (s.find(", ") != std::string::npos) {  // "Broken leg, Bleeding, $40": every entry known by itself
        std::string all, one;
        bool ok = true;
        for (size_t from = 0, at = 0; ok && at != std::string::npos; from = at + 2) {
            at = s.find(", ", from);
            const std::string piece = s.substr(from, at == std::string::npos ? at : at - from);
            const bool plain = !hasLetter(piece);
            ok = plain || direct(t, caps, piece, one);
            all += (from ? ", " : "") + (plain ? piece : one);
        }
        if (ok) return out = all, true;
    }
    // A list with dots between its entries, of any length: entry by entry. With an unknown entry the lines with {} go first.
    static constexpr const char* kDot = "  \xC2\xB7  ";
    std::string list;
    if (depth == 0 && s.find(kDot) != std::string::npos) {
        std::string one;
        int entries = 0, known = 0;
        bool good = true;
        for (size_t from = 0, at = 0; at != std::string::npos; from = at + std::strlen(kDot)) {
            at = s.find(kDot, from);
            const std::string piece = s.substr(from, at == std::string::npos ? at : at - from);
            const bool got = lookup(t, caps, gaps, piece, one, whole, asked, depth + 1);
            if (!got && !mayStay(piece)) good = false;
            list += (from ? kDot : "") + (got ? one : piece);
            ++entries, known += got;
        }
        if (known == entries) return out = list, true;
        if (!good || !known) list.clear();
    }
    const auto say = [&](const std::string& piece, std::string& said) {
        auto& known = asked.of[whole][depth];
        if (const auto it = known.find(piece); it != known.end()) return it->second && (said = *it->second, true);
        const bool got = lookup(t, caps, gaps, piece, said, whole, asked, depth + 1);
        known.emplace(piece, got ? std::optional(said) : std::nullopt);
        return got;
    };
    if (s.size() > 2 && s.front() == '"' && s.find('"', 1) == s.size() - 1) {  // what somebody says: "Good to see you"
        if (!say(s.substr(1, s.size() - 2), out)) return false;
        return out = '"' + out + '"', true;
    }
    if (depth >= (whole ? 4 : 3)) return false;
    bool headed = false;  // a line fits, but only with the head of another text in its first gap
    if (lookupGap(gaps, s, out, whole, say, [&](const std::string& piece) {
            std::string known;
            const bool later = headInside(piece) && !direct(t, caps, piece, known);
            return headed |= later, later;
        }))
        return true;
    // Where the text can be cut, the first place first: the head of "Friends: Alma did not come. Is SETTINGS > Labs ..." is "Friends".
    std::vector<std::pair<size_t, const char*>> cuts;
    for (const char* sep : kSeparators)
        if (const size_t at = s.find(sep); at != std::string::npos && at != 0) cuts.emplace_back(at, sep);
    std::stable_sort(cuts.begin(), cuts.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    // "Taxi: store.json is in use by another program": the head by itself and what is behind it. First a head that is known, then a line
    // whose first gap is, then a head that is a name, and at last any line that fits.
    for (int step = 0; headed && step < 4; ++step) {
        if (step % 2) {
            if (lookupGap(gaps, s, out, whole, say, [&](const std::string& piece) {
                    std::string known;
                    return step == 1 && headInside(piece) && !say(piece, known);
                }))
                return true;
            continue;
        }
        for (const auto& [at, sep] : cuts) {
            std::string l, r;
            if (!say(s.substr(at + std::strlen(sep)), r)) continue;
            const std::string head = s.substr(0, at);
            if (!say(head, l)) {
                if (step == 0 || smallWords(head)) continue;
                l = head;
            }
            return out = l + sep + r, true;
        }
    }
    if (!list.empty()) return out = list, true;
    if (whole && s.find(", ") != std::string::npos) {  // "Clinic is late: $15 fee, you may drive again": every entry in its own way
        std::string all, one;
        bool good = true, known = false;
        for (size_t from = 0, at = 0; good && at != std::string::npos; from = at + 2) {
            at = s.find(", ", from);
            const std::string piece = s.substr(from, at == std::string::npos ? at : at - from);
            const bool got = say(piece, one);
            known |= got, good = got || mayStay(piece);
            all += (from ? ", " : "") + (got ? one : piece);
        }
        if (good && known) return out = all, true;
    }
    if (whole) {  // "Money: open bills $42. Homes: 1, rent since last time $120": every sentence in its own way, however many there are
        std::string all, one;
        size_t from = 0;
        for (size_t i = 1; i + 1 < s.size(); ++i) {
            if (s[i] != ' ' || !std::strchr(".!?\"", s[i - 1])) continue;
            const bool dot = s[i - 1] == '.' && say(s.substr(from, i - from - 1), one);
            if (dot || say(s.substr(from, i - from), one)) all += one + (dot ? ". " : " "), from = i + 1;
        }
        if (from && say(s.substr(from), one)) return out = all + one, true;
    }
    for (const char* sep : kSeparators) {  // a number behind a text that is known: "Bus: too late - the line was cancelled - $500"
        const size_t at = s.rfind(sep);
        std::string l;
        if (at == std::string::npos || at == 0 || hasLetter(s.substr(at + std::strlen(sep))) || !direct(t, caps, s.substr(0, at), l)) continue;
        return out = l + s.substr(at), true;
    }
    for (const auto& [at, sep] : cuts) {
        const std::string left = s.substr(0, at), right = s.substr(at + std::strlen(sep));
        std::string l, r;
        const bool gotL = say(left, l), gotR = say(right, r);
        if (!gotL && !gotR) continue;
        if ((!gotL && !mayStay(left)) || (!gotR && !mayStay(right))) continue;  // no half sentences
        out = (gotL ? l : left) + sep + (gotR ? r : right);
        return true;
    }
    for (const char* tail : {"  [Lab]", "  \xE2\x80\xBA", " \xE2\x80\xBA", " \xE2\x80\xA6", "\xE2\x80\xA6", "...", ":", "."}) {  // "OPEN  >", "ADD ...", "Label:"
        const size_t n = std::strlen(tail);
        if (s.size() <= n || s.compare(s.size() - n, n, tail) != 0) continue;
        std::string head;
        if (say(s.substr(0, s.size() - n), head)) return out = head + tail, true;
    }
    return false;
}
}  // namespace detail

// The table of one language, ready to be looked up in. It takes a moment to make (a file has up to 27,000 lines), so a language that is
// chosen while the game runs is made on another thread and handed over with install().
struct Words {
    Table table, upper;
    detail::Gaps gaps;
};
inline Words wordsOf(const std::filesystem::path& folder, int lang) {
    Words w;
    loadWords(folder, lang, w.table);
    const bool dotted = detail::dotted(lang);
    for (const auto& [k, v] : w.table) {
        const std::string K = detail::capitals(k);
        if (K != k && !w.table.count(K)) w.upper.emplace(K, detail::capitals(v, dotted));
        detail::addGap(w.gaps, k, v);
    }
    detail::sortGaps(w.gaps);
    return w;
}
inline void install(int lang, Words&& w) {  // from the thread that draws
    if (lang <= EN || lang >= kMost) return;
    auto& s = detail::store();
    s.table[lang] = std::move(w.table), s.upper[lang] = std::move(w.upper), s.gaps[lang] = std::move(w.gaps);
    s.done[lang].clear(), s.gone[lang].clear(), s.missing.clear();
}
// Loads the built-in tables once (DIR: the folder that holds "lang"). A missing file is no error: that language stays English.
inline void load(const std::filesystem::path& dir) {
    for (int l = 1; l < kCount; ++l) install(l, wordsOf(dir, l));
    detail::store().loaded = true;
}
inline size_t entries(int lang) { return lang > EN && lang < kMost ? detail::store().table[lang].size() : 0; }

// The text in the chosen language, or the text itself. The reference stays good until the next load(), or until 20,000 other texts
// have been asked for: more than anything holds while it puts one line together.
inline const std::string& tr(const std::string& english) {
    const int lang = current().load(std::memory_order_relaxed);
    auto& s = detail::store();
    if (lang <= EN || lang >= kMost || !s.loaded || s.table[lang].empty()) return english;
    auto& done = s.done[lang];
    const auto it = done.find(english);
    if (it != done.end()) return it->second.empty() ? english : it->second;
    // Texts with running numbers: start again rather than grow. The answers given so far live one round longer: "needs: " + tr(a) + tr(b)
    // holds the first while the second is looked up, and cleared at once it read freed memory.
    if (done.size() > 20000) s.gone[lang] = std::move(done), done.clear();
    std::string out;
    detail::Asked asked;
    const auto look = [&](bool whole) { return detail::lookup(s.table[lang], s.upper[lang], s.gaps[lang], english, out, whole, asked); };
    const bool known = look(true) || look(false), got = known && out != english;
    if (!known && s.missing.size() < 6000 && detail::hasLetter(english) && english.size() < 400) s.missing.insert(english);
    const auto& kept = done.emplace(english, got ? out : std::string()).first->second;
    return got ? kept : english;
}
// A text as it goes to the screen: in the chosen language already, or typed by the player. A translation, or the piece that is left of
// one, can be an English text of the table by itself ("WARN" is what German has for HAZARDS): looked up once more it would become
// another word. So the shared cuts and line breaks (hub_ui.h) give this back, and what draws knows it by its type.
struct Shown {
    std::string text;
};
inline Shown shown(const std::string& english) { return {tr(english)}; }
// What the overlay asks for every text the menu draws on the script's thread (launch_screen.inc). While an AsItIs lives, the texts of its
// thread stay what they are.
namespace detail {
inline bool& asItIs() {
    static thread_local bool on = false;
    return on;
}
}  // namespace detail
class AsItIs {
public:
    AsItIs() { detail::asItIs() = true; }
    ~AsItIs() { detail::asItIs() = before_; }
    AsItIs(const AsItIs&) = delete;
    AsItIs& operator=(const AsItIs&) = delete;

private:
    bool before_ = detail::asItIs();
};
// Once a tick, before anything is drawn: a fault of the game in the middle of a drawing leaves no AsItIs behind.
inline void screenTextBegin() { detail::asItIs() = false; }
// A short text that means two things ("BACK": a button, a part of the body): the line "ROW | TEXT => ..." of the table, for
// the control that belongs to that row. nullptr: no such line, the text is translated as everywhere else.
inline const std::string* named(const std::string& row, const std::string& text) {
    const int lang = current().load(std::memory_order_relaxed);
    auto& s = detail::store();
    if (lang <= EN || lang >= kMost || !s.loaded) return nullptr;
    const std::string* own = detail::exact(s.table[lang], row + " | " + text);
    if (own) s.done[lang].try_emplace(*own);  // it is drawn as it is: not a text without a translation
    return own;
}
inline const char* tr(const char* english) {
    static thread_local std::string in;
    if (!english || current().load(std::memory_order_relaxed) <= EN) return english;
    in = english;
    const std::string& out = tr(in);
    return &out == &in ? english : out.c_str();
}
inline const char* screenText(const char* utf8) { return detail::asItIs() ? utf8 : tr(utf8); }
// The texts that were shown without a translation since the tables were loaded, one "text => " per line, sorted. Lines
// and shortened pieces of a translation pass the filter once more on their way to the screen: those are left out.
inline std::string missingList() {
    const auto& st = detail::store();
    std::string made;  // every translation shown so far
    for (const auto& lang : st.done)
        for (const auto& [english, shown] : lang)
            if (!shown.empty()) made += shown, made += '\n';
    std::vector<std::string> all;
    for (const auto& text : st.missing) {
        std::string piece = text;
        for (const char* tail : {"...", "\xE2\x80\xA6"})
            if (const size_t n = std::strlen(tail); piece.size() > n && piece.compare(piece.size() - n, n, tail) == 0) piece.resize(piece.size() - n);
        if (made.find(piece) == std::string::npos) all.push_back(text);
    }
    std::sort(all.begin(), all.end());
    const int lang = current().load(std::memory_order_relaxed);
    const std::string code = lang > EN && lang < kMost ? codeOf(lang) : std::string();
    std::string out = "# Texts shown in the menu without a translation. Add the translation after \"=> \" and put the lines into the\n"
                      "# file of your language in the folder lang (lang/de.txt). Numbers are written as # there.\n";
    // Whoever gets this file sent (a bug report, a translator) sees what it is a list of without asking back.
    if (!code.empty()) out += "# language: " + code + " (" + nameOf(lang) + "), " + std::to_string(all.size()) + (all.size() == 1 ? " text" : " texts") + " of this session\n";
    for (auto s : all) {
        for (size_t at = s.find('\n'); at != std::string::npos; at = s.find('\n', at)) s.replace(at, 1, "\\n");
        std::string form, numbers[8];
        int count = 0;
        out += (detail::numberForm(s, form, numbers, count, 8) ? form : s) + " => \n";
    }
    return out;
}
}  // namespace vhlang
