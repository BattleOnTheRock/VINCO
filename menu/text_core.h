// Small text work, written once: the game's hash, blanks, splitting, lines of a file, numbers, escapes, UTF-8.
// No game and no Windows in here; tests/textcoretest.cpp includes this file alone.
// Texts are UTF-8. Functions that give a std::string_view point into the text they were given: do not hand them a temporary one.
#pragma once
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "file_core.h"

namespace textcore {

// ---- Hash --------------------------------------------------------------------------------------------------------------------------------

// The hash the game uses for names: Bob Jenkins' one-at-a-time, 32 bits, over the text with A to Z made small. "" gives 0.
// This is the only one in the program. The first two are its steps, for a name that is put together out of parts: begin with 0, give
// every part to `hashOn`, end with `hashDone`. The game keeps some names (its lines of speech) without the last step.
constexpr uint32_t hashOn(uint32_t begun, std::string_view part) {
    uint32_t h = begun;
    for (const char c : part) {
        h += static_cast<unsigned char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
        h += h << 10;
        h ^= h >> 6;
    }
    return h;
}
constexpr uint32_t hashDone(uint32_t begun) {
    uint32_t h = begun;
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}
constexpr uint32_t nameHash(std::string_view text) { return hashDone(hashOn(0, text)); }

// ---- Blanks, small letters, pieces ---------------------------------------------------------------------------------------------------------

constexpr std::string_view kBlanks = " \r\n";         // what `trim` takes off: a tab is a separator in our files, so it stays
constexpr std::string_view kBlanksAndTabs = " \t\r\n";  // for texts people wrote by hand

inline std::string_view trimView(std::string_view s, std::string_view blanks = kBlanks) {
    const std::size_t a = s.find_first_not_of(blanks);
    if (a == std::string_view::npos) return {};
    return s.substr(a, s.find_last_not_of(blanks) - a + 1);
}
inline std::string trim(std::string_view s, std::string_view blanks = kBlanks) { return std::string(trimView(s, blanks)); }

// A to Z only: bytes of other letters stay.
inline std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
    return out;
}

// The same for the other letters, too, as the languages of the menu and of the game write them: Latin with its accents, Cyrillic. For comparing
// what somebody typed with a name ("ärmel" is in "Ärmelhemd"), not for hashes. Every letter keeps its length; bytes that are no UTF-8 stay.
inline std::string lowerLetters(std::string_view s) {
    std::string out = lower(s);
    for (std::size_t i = 0; i + 1 < out.size(); ++i) {
        const unsigned a = static_cast<unsigned char>(out[i]), b = static_cast<unsigned char>(out[i + 1]);
        if (a < 0xC3 || a > 0xD0 || (b & 0xC0) != 0x80) continue;
        const unsigned large = (a & 0x1F) << 6 | (b & 0x3F);
        unsigned c = large;
        if (c >= 0xC0 && c <= 0xDE && c != 0xD7) c += 0x20;
        else if (c == 0x178) c = 0xFF;
        else if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) c += c & 1;  // here the large ones are odd
        else if (c >= 0x100 && c <= 0x177 && c != 0x130 && c != 0x131 && c != 0x138) c |= 1;
        else if (c >= 0x410 && c <= 0x42F) c += 0x20;
        else if (c >= 0x400 && c <= 0x40F) c += 0x50;
        if (c != large) out[i] = static_cast<char>(0xC0 | c >> 6), out[i + 1] = static_cast<char>(0x80 | (c & 0x3F));
        ++i;
    }
    return out;
}
// Small letters without their marks: "Ärmelhemd" gives "armelhemd", "algodón" "algodon", "Größe" "grosse", the Russian yo a ye. Another length than the text.
inline std::string plainLetters(std::string_view s) {
    static constexpr std::string_view kFromE0 = "aaaaaa.ceeeeiiiidnooooo.ouuuuy.y";  // the letters from à to ÿ; a point: see below
    static constexpr std::string_view kFrom100 = "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiii..jjkkkllllllllllnnnnnnnnnoooooo..rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
    static_assert(kFromE0.size() == 0x20 && kFrom100.size() == 0x80);
    const std::string low = lowerLetters(s);
    std::string out;
    out.reserve(low.size() + 4);
    for (std::size_t i = 0; i < low.size(); ++i) {
        const unsigned a = static_cast<unsigned char>(low[i]), b = i + 1 < low.size() ? static_cast<unsigned char>(low[i + 1]) : 0;
        if (a < 0xC3 || a > 0xD1 || (b & 0xC0) != 0x80) { out += low[i]; continue; }
        const unsigned c = (a & 0x1F) << 6 | (b & 0x3F);
        const char plain = c >= 0xE0 && c <= 0xFF ? kFromE0[c - 0xE0] : c >= 0x100 && c <= 0x17F ? kFrom100[c - 0x100] : '.';
        ++i;
        if (c == 0xDF) out += "ss";
        else if (c == 0xE6) out += "ae";
        else if (c == 0xFE) out += "th";
        else if (c == 0x133 || c == 0x132) out += "ij";
        else if (c == 0x153 || c == 0x152) out += "oe";
        else if (c == 0x451) out += "\xD0\xB5";
        else if (plain != '.') out += plain;
        else out.append(low, i - 1, 2);
    }
    return out;
}
// What a search looks into: the text in small letters, and once more without the marks where it has any. So "ärmel" and "armel" both find
// "Ärmelhemd": on many keyboards an accent is a key of its own that waits for the next one, and the search fields take single keys only.
// Look for `lowerLetters` of what was typed.
inline std::string searchable(std::string_view s) {
    std::string out = lowerLetters(s);
    if (std::any_of(s.begin(), s.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; }))
        if (const std::string plain = plainLetters(s); plain != out) out.append(1, '\n').append(plain);
    return out;
}

// The first letter large when it is one of a to z; everything else stays: "barrier hut" gives "Barrier hut".
inline std::string largeStart(std::string_view s) {
    std::string out(s);
    if (!out.empty() && out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - ('a' - 'A'));
    return out;
}

// All pieces between the separators, empty ones too, always at least one: "" gives one empty piece, "a;" gives two.
inline std::vector<std::string_view> cells(std::string_view line, char separator = '\t') {
    std::vector<std::string_view> out;
    for (std::size_t from = 0;;) {
        const std::size_t to = line.find(separator, from);
        if (to == std::string_view::npos) {
            out.push_back(line.substr(from));
            return out;
        }
        out.push_back(line.substr(from, to - from));
        from = to + 1;
    }
}
// The same with copies.
inline std::vector<std::string> splitTabs(std::string_view line, char separator = '\t') {
    const std::vector<std::string_view> views = cells(line, separator);
    return {views.begin(), views.end()};
}
// The pieces without blanks and tabs at their ends; empty ones are left out: "a, b ,,c" gives three.
inline std::vector<std::string> splitList(std::string_view text, char separator = ',') {
    std::vector<std::string> out;
    for (const std::string_view piece : cells(text, separator))
        if (const std::string_view word = trimView(piece, kBlanksAndTabs); !word.empty()) out.emplace_back(word);
    return out;
}

// ---- Numbers -----------------------------------------------------------------------------------------------------------------------------
// False, and `out` stays, when the text is empty, when a sign is left over and when the number does not fit.

inline bool hexNumber(std::string_view s, uint64_t& out) {  // with or without 0x in front
    if (s.size() > 1 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s.remove_prefix(2);
    uint64_t v = 0;
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), v, 16);
    if (error != std::errc{} || end != s.data() + s.size()) return false;
    out = v;
    return true;
}
inline bool wholeNumber(std::string_view s, int& out) {  // decimal, + or - in front allowed
    if (s.size() > 1 && s[0] == '+' && s[1] != '-') s.remove_prefix(1);
    int v = 0;
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), v, 10);
    if (error != std::errc{} || end != s.data() + s.size()) return false;
    out = v;
    return true;
}

// ---- UTF-8 -------------------------------------------------------------------------------------------------------------------------------

constexpr uint32_t kNoLetter = 0xFFFD;  // stands for whatever is no letter

// Appends one code point, 1 to 4 bytes. Half a surrogate pair and numbers above 10FFFF become U+FFFD; joining pairs is up to the caller.
inline void appendLetter(std::string& s, uint32_t c) {
    if ((c >= 0xD800 && c <= 0xDFFF) || c > 0x10FFFF) c = kNoLetter;
    const auto put = [&s](uint32_t byte) { s += static_cast<char>(static_cast<unsigned char>(byte)); };
    const auto rest = [&](int shift) { put(0x80 | (c >> shift & 0x3F)); };
    if (c < 0x80) put(c);
    else if (c < 0x800) put(0xC0 | c >> 6), rest(0);
    else if (c < 0x10000) put(0xE0 | c >> 12), rest(6), rest(0);
    else put(0xF0 | c >> 18), rest(12), rest(6), rest(0);
}

inline bool insideLetter(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }  // any byte of a letter but its first
inline std::size_t letterSize(char first) {  // bytes the letter has, told by its first one; 1 for a byte that begins none
    const auto c = static_cast<unsigned char>(first);
    return c >= 0xF0 && c < 0xF8 ? 4 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xC0 && c < 0xE0 ? 2 : 1;
}

// The letter at `at`, which moves on to the next one. Broken bytes give U+FFFD one at a time; at the end: 0, and `at` stays.
inline uint32_t nextLetter(std::string_view s, std::size_t& at) {
    if (at >= s.size()) return 0;
    const std::size_t n = letterSize(s[at]);
    const auto first = static_cast<unsigned char>(s[at]);
    if (n == 1) {
        ++at;
        return first < 0x80 ? first : kNoLetter;
    }
    uint32_t c = first & (0x7Fu >> n);
    for (std::size_t i = 1; i < n; ++i) {
        if (at + i >= s.size() || !insideLetter(s[at + i])) {
            ++at;
            return kNoLetter;
        }
        c = c << 6 | (static_cast<unsigned char>(s[at + i]) & 0x3Fu);
    }
    constexpr uint32_t kLeast[] = {0, 0, 0x80, 0x800, 0x10000};  // less than that: written longer than allowed
    if (c < kLeast[n] || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) {
        ++at;
        return kNoLetter;
    }
    at += n;
    return c;
}

// Takes the last letter off, with all its bytes (the backspace key).
inline void dropLastLetter(std::string& s) {
    std::size_t n = s.size();
    for (int i = 0; i < 3 && n > 1 && insideLetter(s[n - 1]); ++i) --n;
    if (n < s.size() && letterSize(s[n - 1]) < s.size() - n + 1) n = s.size();  // broken: that byte does not belong to these
    if (n) s.resize(n - 1);
}

// As much of the front as fits into `most` bytes and ends with a whole letter. A text that fits stays whole, whatever letter it ends in;
// only when its own end is half a letter does that half go.
inline std::string_view cutLetters(std::string_view s, std::size_t most) {
    std::size_t n = s.size() < most ? s.size() : most;
    std::size_t start = n;  // where the last letter begins
    for (int i = 0; i < 3 && start > 0 && insideLetter(s[start - 1]); ++i) --start;
    if (start > 0 && start - 1 + letterSize(s[start - 1]) > n) n = start - 1;
    return s.substr(0, n);
}

// A text as one tidy line: control characters, 7F, blanks and the signs of `also` in a row become one blank, none stays at either end.
// Longer than `most` bytes: cut between two letters, and no blank at the end then either.
inline std::string cleanText(std::string_view text, std::size_t most, std::string_view also = {}) {
    std::string out;
    bool gap = false;
    for (const char c : text) {
        if (static_cast<unsigned char>(c) <= 0x20 || c == 0x7F || also.find(c) != std::string_view::npos) {
            gap = true;
            continue;
        }
        if (gap && !out.empty()) out += ' ';
        gap = false;
        out += c;
    }
    out.resize(cutLetters(out, most).size());
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}
// A name that a person typed, fit for our files with tabs and | between the cells.
inline std::string cleanTypedName(std::string_view name, std::size_t most) { return cleanText(name, most, "|"); }
// A name that is the first thing in its line: "#1 dealer" is written as "\#1 dealer", because a line that begins with # is a note (Lines
// below). A backslash in front gets one more, so nameAtStart gives every name back as it was.
inline std::string nameToStart(std::string_view name) {
    std::string out(name);
    if (!name.empty() && (name[0] == '#' || name[0] == '\\')) out.insert(out.begin(), '\\');
    return out;
}
inline std::string nameAtStart(std::string_view written) {
    if (written.size() > 1 && written[0] == '\\' && (written[1] == '#' || written[1] == '\\')) written.remove_prefix(1);
    return std::string(written);
}

// From the texts of Windows and of the game (UTF-16). Pairs are joined, a lone half becomes U+FFFD; `allGood` tells whether there was one.
inline std::string fromWide(std::wstring_view text, bool* allGood = nullptr) {
    std::string out;
    out.reserve(text.size());
    bool good = true;
    for (std::size_t i = 0; i < text.size(); ++i) {
        auto c = static_cast<uint32_t>(text[i]);
        if (c >= 0xD800 && c <= 0xDFFF) {
            const uint32_t next = i + 1 < text.size() ? static_cast<uint32_t>(text[i + 1]) : 0;
            if (c < 0xDC00 && next >= 0xDC00 && next <= 0xDFFF) c = 0x10000 + ((c - 0xD800) << 10) + (next - 0xDC00), ++i;
            else good = false;
        }
        appendLetter(out, c);
    }
    if (allGood) *allGood = good;
    return out;
}

// The path as UTF-8; "" when it is empty or cannot be written that way.
inline std::string utf8Path(const std::filesystem::path& path) {
    bool good = true;
    std::string out = fromWide(path.native(), &good);
    return good ? out : std::string();
}

// ---- Escapes -----------------------------------------------------------------------------------------------------------------------------

// One cell of our own tables: tab, line feed, carriage return and backslash as \t \n \r \\. What goes in comes out again.
inline std::string escapeCell(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (const char c : s) switch (c) {
        case '\\': out += "\\\\"; break;
        case '\t': out += "\\t"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        default: out += c;
    }
    return out;
}
// A backslash before anything else is dropped, a single one at the end stays.
inline std::string unescapeCell(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) {
            out += s[i];
            continue;
        }
        const char c = s[++i];
        out += c == 't' ? '\t' : c == 'n' ? '\n' : c == 'r' ? '\r' : c;
    }
    return out;
}

// What stands between the quotes of a JSON text: \" \\ \b \f \n \r \t, other signs below 0x20 as \u and four small hex digits.
inline std::string escapeJson(std::string_view s) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size());
    for (const char c : s) switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) (out += "\\u00") += {kHex[c >> 4], kHex[c & 15]};
            else out += c;
    }
    return out;
}

// ---- Lines of a file ---------------------------------------------------------------------------------------------------------------------

// Reads a file whole and gives its lines one by one: for (std::string_view line; lines.next(line);) ...
// - EF BB BF in front (some editors put it there) is skipped. A line ends at LF, one CR at its end goes, the last one needs no LF.
// - `next` leaves out empty lines and those that begin with #; `raw` gives every line. Both count all of them: `number` is the line in
//   the file, from 1.
// - The views point into this object: they are good as long as it lives and is neither moved nor assigned.
class Lines {
public:
    static constexpr std::size_t kMost = std::size_t{256} << 20;  // our largest file has 2 MB; more is damaged or no text
    explicit Lines(const std::filesystem::path& path) { state_ = filecore::readWhole(path, text_, kMost); skipMark(); }
    static Lines of(std::string text) {
        Lines out;
        out.text_ = std::move(text);
        out.skipMark();
        return out;
    }

    bool next(std::string_view& line) {
        while (raw(line))
            if (!line.empty() && line[0] != '#') return true;
        return false;
    }
    // For a list whose lines begin with a name: also a line with # and no blank behind it. Until 1.0 such a name was written without
    // the backslash; our own notes have the blank ("# VINCO ..."). The caller looks whether the rest is an entry.
    bool nextNamed(std::string_view& line) {
        while (raw(line))
            if (!line.empty() && (line[0] != '#' || (line.size() > 1 && line[1] != ' ' && line[1] != '#'))) return true;
        return false;
    }
    bool raw(std::string_view& line) {
        if (at_ >= text_.size()) return false;
        const std::size_t end = (std::min)(text_.find('\n', at_), text_.size());
        line = std::string_view(text_).substr(at_, end - at_);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        at_ = end + 1;
        ++number_;
        return true;
    }
    int number() const { return number_; }
    bool opened() const { return state_ == filecore::Read::done; }
    filecore::Read state() const { return state_; }  // tells "not there" from "there, but somebody holds it"

private:
    Lines() = default;
    void skipMark() { if (text_.compare(0, 3, "\xEF\xBB\xBF") == 0) at_ = 3; }

    std::string text_;
    std::size_t at_ = 0;
    int number_ = 0;
    filecore::Read state_ = filecore::Read::done;
};

}  // namespace textcore
