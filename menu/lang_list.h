// Which languages there are. English, German and Spanish are built in; every other one is a text file somebody put into the folder
// VINCO\lang: pl.txt with a line "# language: Polski" near its top is Polish from then on, without a restart. docs/TRANSLATING.md
// tells how such a file is written, tools/lang_new.py makes an empty one and tools/lang_check.py looks at a finished one.
//
// A language keeps its number for as long as the menu runs, also when its file goes and comes back. A file that cannot be used is left
// out and the reason is said once; of a file that can, single lines with a mistake (a number or a {} too many) are left out, and what
// is not in it stays English.
// No Windows, no game. The functions may be called from any thread. Tested by tests/langfilestest.cpp.
#pragma once
#include <algorithm>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "letters.h"
#include "text_core.h"

namespace vhlang {
enum { EN, DE, ES, kCount };  // the ones that are built in
constexpr int kMost = 24;     // these and the ones from files
inline const char* const kName[kCount] = {"English", "Deutsch", "Espa\xC3\xB1ol"};
inline const char* const kCode[kCount] = {"en", "de", "es"};

// One line of a table: "English => translation", "\n" in it is a line break. Nothing: a note (it begins with #; a text that does is
// written \#), a line without " => ", or one with an empty side.
inline std::optional<std::pair<std::string, std::string>> entryOf(std::string_view line) {
    if (line.empty() || line[0] == '#') return {};
    if (line.substr(0, 2) == "\\#") line.remove_prefix(1);
    constexpr std::string_view kArrow = " => ";
    const size_t arrow = line.find(kArrow);
    if (arrow == 0 || arrow == std::string_view::npos || arrow + kArrow.size() == line.size()) return {};
    const auto text = [](std::string_view written) {
        std::string out;
        out.reserve(written.size());
        for (size_t at; (at = written.find("\\n")) != std::string_view::npos; written.remove_prefix(at + 2)) (out += written.substr(0, at)) += '\n';
        return out += written;
    };
    return std::pair(text(line.substr(0, arrow)), text(line.substr(arrow + kArrow.size())));
}

namespace files {
constexpr size_t kLargest = 8u << 20;  // bytes; German has 3 MB

// Do both sides have the same places for numbers and for changing words? Else the menu would show a # or lose a name.
inline bool fits(const std::string& english, const std::string& own) {
    const auto numbers = [](const std::string& s) { return std::count(s.begin(), s.end(), '#'); };
    const auto gaps = [](const std::string& s) {
        int n = 0;
        for (size_t at = 0; (at = s.find('{', at)) != std::string::npos; ++at) n += s.compare(at, 2, "{}") == 0 || (at + 2 < s.size() && s[at + 1] >= '1' && s[at + 1] <= '9' && s[at + 2] == '}');
        return n;
    };
    return numbers(english) == numbers(own) && gaps(english) == gaps(own) && own.find_first_not_of(" \t") != std::string::npos;
}

struct Seen {
    std::string name, go;  // how it calls itself, and its word for "Continue"
    const char* fault = nullptr;
    size_t texts = 0, odd = 0;  // lines that can be used, and lines that are left out
    bool meant = false;         // it is written like a language file, so its fault is worth a message
};
// The text after "# language:", in the notes at the top.
inline std::string nameIn(std::string_view line) {
    if (line.empty() || line[0] != '#') return {};
    line = textcore::trimView(line.substr(1), textcore::kBlanksAndTabs);
    constexpr std::string_view kWord = "language:";
    if (textcore::lower(line.substr(0, kWord.size())) != kWord) return {};
    return textcore::trim(line.substr(kWord.size()), textcore::kBlanksAndTabs);
}
// EACH(english, own) gets every line that can be used.
template <class Each> Seen read(const std::string& text, Each each) {
    Seen out;
    if (text.size() > kLargest) return out.fault = "it is larger than 8 MB", out.meant = true, out;
    bool broken = text.compare(0, 2, "\xFF\xFE") == 0 || text.compare(0, 2, "\xFE\xFF") == 0 || text.find('\0') != std::string::npos;
    for (size_t i = 0; !broken && i < text.size();) (void)vhletters::next(text, i, &broken);
    if (broken) return out.fault = "it is not saved as UTF-8", out.meant = true, out;
    textcore::Lines lines = textcore::Lines::of(text);
    for (std::string_view line; lines.raw(line);) {
        if (out.name.empty() && lines.number() <= 60)
            if (std::string name = nameIn(line); !name.empty()) out.name = vhletters::first(name, 24);
        auto entry = entryOf(line);
        if (!entry) continue;
        if (!fits(entry->first, entry->second)) { ++out.odd; continue; }
        if (entry->first == "Continue") out.go = entry->second;
        ++out.texts;
        each(std::move(entry->first), std::move(entry->second));
    }
    out.meant = !out.name.empty() || out.texts > 0;
    if (out.name.empty()) out.fault = "the line with its name is missing (# language: ...)";
    else if (!out.texts) out.fault = "it has no line with a translation";
    return out;
}
// The name of a file is the short code of its language: pl.txt, pt-br.txt.
inline bool goodCode(const std::string& code) {
    const size_t dash = std::min(code.find('-'), code.size());
    const auto plain = [](std::string_view s, bool digits) { return std::all_of(s.begin(), s.end(), [digits](char c) { return (c >= 'a' && c <= 'z') || (digits && c >= '0' && c <= '9'); }); };
    const std::string_view all = code;
    return dash >= 2 && dash <= 3 && plain(all.substr(0, dash), false) && (dash == code.size() || (code.size() - dash >= 3 && code.size() - dash <= 9 && plain(all.substr(dash + 1), true)));
}
}  // namespace files

class Languages {
public:
    struct News {
        std::vector<std::string> faults;  // to be said: "pl.txt is left out: ..."
        std::vector<int> changed;         // new, written anew, gone or back
        std::vector<std::string> notes;   // for the log
    };
    int count() const { return with([](const Languages& a) { return static_cast<int>(a.all_.size()); }); }
    bool there(int i) const { return with([i](const Languages& a) { return a.has(i) && a.all_[static_cast<size_t>(i)].there; }); }
    std::string code(int i) const { return with([i](const Languages& a) { return a.all_[a.has(i) ? static_cast<size_t>(i) : 0].code; }); }
    std::string name(int i) const { return with([i](const Languages& a) { return a.all_[a.has(i) ? static_cast<size_t>(i) : 0].name; }); }
    std::string go(int i) const { return with([i](const Languages& a) { return a.all_[a.has(i) ? static_cast<size_t>(i) : 0].go; }); }
    // The languages one can choose, the built-in ones first.
    std::vector<int> choices() const {
        return with([](const Languages& a) {
            std::vector<int> out;
            for (size_t i = 0; i < a.all_.size(); ++i) if (a.all_[i].there) out.push_back(static_cast<int>(i));
            std::sort(out.begin() + kCount, out.end(), [&a](int x, int y) { return a.all_[static_cast<size_t>(x)].code < a.all_[static_cast<size_t>(y)].code; });
            return out;
        });
    }
    int find(const std::string& code) const {  // -1: there is none
        return with([&code](const Languages& a) {
            for (size_t i = 0; i < a.all_.size(); ++i) if (a.all_[i].code == code && a.all_[i].there) return static_cast<int>(i);
            return -1;
        });
    }
    // What the folder looks like from outside: another text as soon as a file came, went or was written anew. Reads no file.
    static std::string sign(const std::filesystem::path& folder) {
        std::vector<std::string> all;
        for (const File& f : filesIn(folder)) all.push_back(f.path.filename().u8string() + "|" + std::to_string(f.size) + "|" + std::to_string(f.time) + "\n");
        std::string out;
        for (const std::string& s : all) out += s;
        return out;
    }
    // Reads the files that are new or were written anew.
    News look(const std::filesystem::path& folder) {
        News news;
        std::lock_guard<std::mutex> one(looking_);  // two threads that look at once: the second finds nothing new
        std::map<std::string, bool> met;
        for (const File& f : filesIn(folder)) {
            const std::string file = f.path.filename().u8string(), code = textcore::lower(f.path.stem().u8string());
            met[file] = true;
            Known& known = files_[file];
            if (known.size == f.size && known.time == f.time) continue;
            std::string text;
            files::Seen seen;
            if (f.size > files::kLargest) seen.fault = "it is larger than 8 MB", seen.meant = true;
            else if (filecore::readWhole(f.path, text) != filecore::Read::done) continue;  // somebody writes it just now: at the next look
            else seen = files::read(text, [](std::string&&, std::string&&) {});
            known.size = f.size, known.time = f.time;
            if (seen.meant && !files::goodCode(code)) seen.fault = "its name has to be a short code, such as pl.txt";
            int index = -1;
            if (!seen.fault) {
                std::lock_guard<std::mutex> lock(lock_);
                for (size_t i = 0; i < all_.size(); ++i) if (all_[i].code == code) index = static_cast<int>(i);
                if (index < 0 && all_.size() < static_cast<size_t>(kMost)) index = static_cast<int>(all_.size()), all_.push_back({code, {}, {}, false});
                if (index >= 0) all_[static_cast<size_t>(index)] = {code, seen.name, seen.go, true};
                else seen.fault = "there are too many languages already";
            }
            if (!seen.fault) {
                news.changed.push_back(index);
                news.notes.push_back(file + ": " + seen.name + ", " + std::to_string(seen.texts) + " texts" + (seen.odd ? ", " + std::to_string(seen.odd) + " lines left out (numbers or {} differ)" : ""));
                continue;
            }
            if (seen.meant) news.faults.push_back(file + " is left out: " + seen.fault);
            gone(code, news);  // it was good before
        }
        for (auto it = files_.begin(); it != files_.end();)
            if (met.count(it->first)) ++it;
            else gone(textcore::lower(std::filesystem::u8path(it->first).stem().u8string()), news), it = files_.erase(it);
        return news;
    }

private:
    struct One { std::string code, name, go; bool there; };
    struct Known { uintmax_t size = static_cast<uintmax_t>(-1); long long time = 0; };
    struct File { std::filesystem::path path; uintmax_t size; long long time; };
    static std::vector<File> filesIn(const std::filesystem::path& folder) {
        std::vector<File> out;
        std::error_code ec;
        for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end && out.size() < 200; it.increment(ec)) {
            std::error_code one;
            const std::string stem = textcore::lower(it->path().stem().u8string());
            if (textcore::lower(it->path().extension().u8string()) != ".txt" || !it->is_regular_file(one) || std::find(std::begin(kCode), std::end(kCode), stem) != std::end(kCode)) continue;
            File f{it->path(), it->file_size(one), 0};
            const auto time = it->last_write_time(one);
            f.time = static_cast<long long>(time.time_since_epoch().count());
            if (!one) out.push_back(std::move(f));
        }
        std::sort(out.begin(), out.end(), [](const File& a, const File& b) { return a.path < b.path; });
        return out;
    }
    void gone(const std::string& code, News& news) {
        std::lock_guard<std::mutex> lock(lock_);
        for (size_t i = kCount; i < all_.size(); ++i)
            if (all_[i].code == code && all_[i].there) all_[i].there = false, news.changed.push_back(static_cast<int>(i)), news.notes.push_back(code + ".txt is gone or cannot be used any more");
    }
    bool has(int i) const { return i >= 0 && static_cast<size_t>(i) < all_.size(); }
    template <class Ask> auto with(Ask ask) const {
        std::lock_guard<std::mutex> lock(lock_);
        return ask(*this);
    }
    mutable std::mutex lock_;
    std::mutex looking_;
    std::vector<One> all_{{kCode[EN], kName[EN], "Continue in English", true}, {kCode[DE], kName[DE], "Weiter auf Deutsch", true}, {kCode[ES], kName[ES], "Continuar en espa\xC3\xB1ol", true}};
    std::map<std::string, Known> files_;
};
inline Languages& languages() {
    static Languages all;
    return all;
}
inline std::string codeOf(int lang) { return languages().code(lang); }
inline std::string nameOf(int lang) { return languages().name(lang); }
inline int fromCode(const std::string& code) { return languages().find(code); }
}  // namespace vhlang
