// The check of our own files, the part without Windows: what a file is, what is found, when the question comes, and what the page shows.
// The reading and comparing is in files_check.h, the page in launch_files_check.h, the thread and the answers in files_check.inc.
//
// What the check can say: the files on the disk are, or are not, the ones of the list that came with this version, and whether that list is
// signed with our key. What it cannot say: that this menu is genuine. Whoever changes VINCO.asi can change this check with it. So no text
// here promises that, and the page shows the SHA-256 of the two program files, to be compared outside of the game with the release page.
// Plain C++17: tests/filechecktest.cpp and tests/launchtest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace vhfilecheck {

// In the order in which they are named: what matters most comes first.
enum Kind { PROGRAM, EXTRA, DATA, MOD, MISSING, UNREAD, kKinds };
struct Found {
    Kind kind;
    std::string path;  // from the mods folder on, with '/', UTF-8
};
enum Proof { SIGNED, UNSIGNED, NOT_OURS, UNREADABLE };  // of the list: our signature fits; it has none, or this program has no key; it has one that does not fit; it is no list
enum End { WHOLE, STOPPED, TOO_LONG, NOTHING, FAULT };  // looked at everything; the player stopped it; the time was over; the list was of no use; something went wrong
struct Result {
    End end = FAULT;
    Proof proof = UNREADABLE;
    std::string version, mods;           // of the list, and of the mods when a newer list counted for them
    int at = 0, of = 0;                  // files looked at, files there are
    int count[kKinds] = {};              // all that were found, also the ones that are not kept
    std::vector<Found> found;            // sorted by kind, at most kKept
    std::string hookSum, menuSum;        // SHA-256 of VINCOHook.dll and VINCO.asi as they lie there
    std::string why;                     // in English, for the log
    uint64_t bytes = 0, ms = 0;
};
inline constexpr size_t kKept = 200;
inline int all(const Result& r) {
    int n = 0;
    for (const int c : r.count) n += c;
    return n;
}
inline bool good(const Result& r) { return r.end == WHOLE && (r.proof == SIGNED || r.proof == UNSIGNED) && all(r) == 0; }
// The program itself or the list differs: the one case in which the page advises to close the game.
inline bool serious(const Result& r) { return r.proof == NOT_OURS || r.count[PROGRAM] > 0 || (r.end == NOTHING && r.proof == UNREADABLE); }

inline std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return out;
}
inline bool starts(std::string_view text, std::string_view with) { return text.substr(0, with.size()) == with; }
inline bool ends(std::string_view text, std::string_view with) { return text.size() >= with.size() && text.substr(text.size() - with.size()) == with; }
inline std::string_view nameIn(std::string_view path) { return path.substr(path.find_last_of('/') + 1); }  // npos + 1 is 0
inline bool endsWithOne(std::string_view text, std::initializer_list<std::string_view> list) {
    return std::any_of(list.begin(), list.end(), [&](std::string_view e) { return ends(text, e); });
}

// ---- what a path is. All of these take it in small letters.
inline bool programFile(std::string_view path) { return endsWithOne(path, {".dll", ".asi", ".exe"}); }
inline bool runs(std::string_view path) { return programFile(path) || endsWithOne(path, {".lua", ".luau", ".bat", ".cmd", ".ps1"}) || nameIn(path) == "manifest.ini"; }
inline Kind kindOf(std::string_view path) { return programFile(path) ? PROGRAM : starts(path, "scripts/") ? MOD : DATA; }
inline std::string modOf(std::string_view path) {  // "scripts/taxi/main.lua": "taxi"; "" for a file that is of no mod
    if (!starts(path, "scripts/")) return {};
    const size_t end = path.find('/', 8);
    return end == std::string_view::npos ? std::string() : std::string(path.substr(8, end - 8));
}
// A test of a mod: in the packs for testers only. The rule of tools/own_mods.py (is_test).
inline bool testOf(std::string_view path) { return starts(path, "scripts/") && (nameIn(path) == "test.lua" || ends(path, "_test.lua") || starts(path, "scripts/probe/")); }
// The folders in VINCO that belong to the player: nothing in them is ours, whatever it is. The first group of PLAYERS in
// tools/make_release.py, held against it by tests/file_list_test.py.
inline constexpr const char* kPlayersFolders[] = {"logs", "foreign", "plugins", "props", "content", "vinco_backups", "sent-reports", "reports-to-send", "reports-preview", "save-states", "save-templates",
                                                  "car-pictures", "id-pictures", "keep-round", "radio", "radio-test", "vinco_modprofiles", "vinco_releasetestkept"};
inline bool playersFolder(std::string_view path) {  // the folder itself or something in it
    if (!starts(path, "vinco/")) return false;
    const std::string_view first = path.substr(6, path.find('/', 6) == std::string_view::npos ? std::string_view::npos : path.find('/', 6) - 6);
    return std::any_of(std::begin(kPlayersFolders), std::end(kPlayersFolders), [&](const char* f) { return first == f; });
}
// A file that nobody listed, in a folder of ours: worth a word only when something could run it. What a mod or the player writes (a language
// of one's own, a store, a text of a riddle) is no finding. The Lua mods of other people lie in folders of their own, which are not looked into.
inline bool strange(std::string_view path) { return runs(path) && !playersFolder(path) && !testOf(path); }

inline void add(Result& r, Kind kind, std::string path) {
    ++r.count[kind];
    // Of each kind enough is kept for the page, whatever came before: a thousand changed pictures do not hide the one program file.
    if (std::count_if(r.found.begin(), r.found.end(), [&](const Found& f) { return f.kind == kind; }) < static_cast<std::ptrdiff_t>(kKept / kKinds)) r.found.push_back({kind, std::move(path)});
}
inline void sort(Result& r) {
    std::sort(r.found.begin(), r.found.end(), [](const Found& a, const Found& b) { return a.kind != b.kind ? a.kind < b.kind : a.path < b.path; });
}

// ---- when the question comes. VINCO_Launch.ini:  files=<version> <mark> <answer>
// The mark stands for the content of the two lists (files_check.h). ANSWER: yes, no, skipped, or started for a check that never came to an
// end (the game was closed, or worse): that one is not begun again by itself either.
struct Answered { std::string version, mark, answer; };
inline Answered answered(const std::string& line) {
    const size_t a = line.find(' '), b = a == std::string::npos ? a : line.find(' ', a + 1);
    if (b == std::string::npos) return {};
    return {line.substr(0, a), line.substr(a + 1, b - a - 1), line.substr(b + 1)};
}
inline std::string answerLine(const std::string& version, const std::string& mark, const char* answer) { return version + " " + mark + " " + answer; }
// LISTVERSION: what the list says of itself, "" when it cannot be read. A list of another version belongs to other program files: a build of
// one's own over a release, for example. Then nothing is asked.
inline bool due(const std::string& line, const std::string& version, const std::string& mark, const std::string& listVersion) {
    if (mark.empty() || (!listVersion.empty() && listVersion != version)) return false;
    const Answered was = answered(line);
    if (was.version != version) return true;
    return was.answer != "no" && was.mark != mark;  // a No holds for the version, also when newer mods come
}

// ---- what the page shows (launch_files_check.h); whoever runs the check fills it in before each picture
struct View {
    enum Phase { ASK, RUN, DONE };
    bool asks = false;      // the page comes before the main page
    int phase = ASK;
    float part = 0.f;       // of the whole way, 0 to 1
    int at = 0, of = 0;
    std::string file;       // the one that is being read
    float doneAt = -1.f;    // the page's clock when the result came
    Result result;
};
}  // namespace vhfilecheck
