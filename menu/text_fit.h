// Where a text is cut that is too wide for its place, and where it goes on in the next line: once for the whole menu. It knows nothing of
// a font: the caller hands in how wide the characters are, so the menu, the launch screen and the studios share it (vhfont::cut in
// font_widths.h, wrapTo in hub_ui.h).
// No Windows, no game. Tested by tests/textfittest.cpp.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "text_core.h"

namespace vhfit {
constexpr const char* kMore = "\xE2\x80\xA6";  // the mark for what was left out, one character

struct Cut {
    bool whole = true;     // the text fits as it is
    std::size_t keep = 0;  // else: so many bytes of it, then the mark
};
// Is the byte before AT a blank? The no-break space (C2 A0) counts, too.
inline bool blankBefore(const char* text, const char* at) {
    if (at == text) return false;
    if (at[-1] == ' ' || at[-1] == '\t' || at[-1] == '\n') return true;
    return at - text > 1 && at[-2] == '\xC2' && at[-1] == '\xA0';
}
// step(p) moves p behind the next character (UTF-8) and returns how wide it is; MARK is the width of the mark in the same unit, and
// fits(w) says whether w has room. As many characters stay as fit together with the mark, and none of them is a blank at the end.
// When not even the first one fits, only the mark is left. ALWAYS: the text goes on, so the mark stands there in any case.
// One pass, each character is measured once, and it ends where the text no longer fits.
template <class Step, class Fits>
Cut cutAt(const char* text, float mark, Step step, Fits fits, bool always = false) {
    Cut out;
    out.whole = !always;
    float wide = 0.f;
    for (const char* p = text; *p;) {
        wide += step(p);
        if (fits(wide + mark) && !blankBefore(text, p)) out.keep = static_cast<std::size_t>(p - text);
        if (!fits(wide)) return out.whole = false, out;
    }
    return out;
}

// Words into lines that are at most WIDTH wide by the measure WIDE(text). Several blanks count as one, nothing but a blank breaks a line,
// and a word that is too wide by itself stands alone and uncut. MOST (0: no limit): so many lines at most; then the last one ends with
// " ..." and still fits.
template <class Wide> std::vector<std::string> wrapWords(const std::string& s, float width, Wide wide, size_t most = 0) {
    std::vector<std::string> lines;
    std::string line;
    bool more = false;  // words were left out
    for (size_t at = 0; !more;) {
        at = s.find_first_not_of(' ', at);
        if (at == std::string::npos) break;
        const size_t end = (std::min)(s.find(' ', at), s.size());
        const std::string word = s.substr(at, end - at);
        at = end;
        if (line.empty()) line = word;
        else if (wide(line + ' ' + word) <= width) (line += ' ') += word;
        else if (most && lines.size() + 1 >= most) more = true;
        else lines.push_back(std::move(line)), line = word;
    }
    if (more) {
        while (!line.empty() && wide(line + " ...") > width) {  // a word less, the last word letter by letter
            const size_t blank = line.rfind(' ');
            if (blank != std::string::npos) line.resize(blank);
            else textcore::dropLastLetter(line);
        }
        line += line.empty() ? "..." : " ...";
    }
    if (!line.empty()) lines.push_back(std::move(line));
    return lines;
}
// For a box that nothing may stand out of: a word wider than WIDTH (a path, a long number) gets blanks where a line is full.
template <class Wide> std::string breakWide(const std::string& s, float width, Wide wide) {
    std::string out;
    for (size_t at = 0; (at = s.find_first_not_of(' ', at)) != std::string::npos;) {
        const size_t end = (std::min)(s.find(' ', at), s.size());
        std::string piece;
        if (!out.empty()) out += ' ';
        while (at < end) {
            const std::string letter = s.substr(at, (std::min)(textcore::letterSize(s[at]), end - at));
            if (!piece.empty() && wide(piece + letter) > width) (out += piece) += ' ', piece.clear();
            piece += letter;
            at += letter.size();
        }
        out += piece;
    }
    return out;
}
template <class Wide> std::vector<std::string> wrapBox(const std::string& s, float width, Wide wide, size_t most) {
    return wrapWords(breakWide(s, width, wide), width, wide, most);
}
}  // namespace vhfit
