// What a reader of one of the player's small files does not take. Such a file is written whole, so a line the menu does not understand
// (damaged by hand, from another version, of a place this version does not have) would be gone with the next save. Here it is kept as it
// is and written back, until something that was saved takes its place. No Windows, no game. Tested by tests/keywordstest.cpp.
#pragma once
#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace keptlines {

// The lines a reader refused, in their order. Not more than kMost of them, and none longer than kLongest: a file of rubbish is not carried along.
class Refused {
public:
    static constexpr std::size_t kMost = 64, kLongest = 4096;
    void note(std::string_view line) {
        if (lines_.size() < kMost && line.size() <= kLongest) lines_.emplace_back(line);
    }
    // Each line with its end behind TEXT, but for those REPLACED says yes to: what was saved since stands in their place.
    template <class Replaced> void addTo(std::string& text, Replaced&& replaced) const {
        for (const std::string& line : lines_)
            if (!replaced(std::string_view(line))) text += line, text += '\n';
    }
    void addTo(std::string& text) const {
        addTo(text, [](std::string_view) { return false; });
    }
    std::size_t size() const { return lines_.size(); }
    bool empty() const { return lines_.empty(); }
    void clear() { lines_.clear(); }

private:
    std::vector<std::string> lines_;
};

// A line of a file with parts in brackets, as VINCO_Looks.ini: "[3]" begins part 3, "key=value" belongs to the part before it.
struct IniLine {
    enum Kind { head, foreign, pair, other } kind = other;  // foreign: a head that is none of ours ("[7]" of six, "[x]")
    int number = 0;                                          // head: from 1
    std::string_view key, value;                             // pair
};
// MOST: the last part there is. Blanks at the end of the line do not count.
inline IniLine iniLine(std::string_view line, int most) {
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) line.remove_suffix(1);
    IniLine out;
    if (!line.empty() && line.front() == '[') {
        out.kind = IniLine::foreign;
        if (line.back() != ']') return out;
        const std::string_view inside = line.substr(1, line.size() - 2);
        int n = 0;
        const auto r = std::from_chars(inside.data(), inside.data() + inside.size(), n);
        if (!inside.empty() && r.ec == std::errc() && r.ptr == inside.data() + inside.size() && n >= 1 && n <= most) out.kind = IniLine::head, out.number = n;
        return out;
    }
    if (const std::size_t eq = line.find('='); eq != std::string_view::npos) out.kind = IniLine::pair, out.key = line.substr(0, eq), out.value = line.substr(eq + 1);
    return out;
}

}  // namespace keptlines
