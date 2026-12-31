// Release test: the player's files beside the menu, for the one end a run cannot put anything back at: the game closes or crashes in
// the middle. No game in here; tests/releaseclosetest.cpp tries it in a folder of its own.
//
// Most rows the test switches are written by nobody while it runs. But some rows write a file of their own at once (the language, the
// look of the menu, which mods run, the radio), and the rows save things under the test's name (a position, a car, a person, a set of
// clothes, a settings profile). So at START these files are copied to VINCO_ReleaseTestKept beside the menu (a folder of the player:
// the packer and the installer leave it alone), each copy read again and compared, and "whole.txt" written last. When the run ends by
// itself, in whatever way, the folder goes ("ended" first). When the next start of the game finds it whole, the game closed in the
// run: every file of the list is as it stood at START again before anything reads it, a file that was not there is gone, and what the
// test itself leaves (its language, its tones, its prop set) is gone too. The copies stay until all of it is in its place.
// Only names of the lists below are ever written or removed: "whole.txt" is a file, and a line of it that led elsewhere is not followed.
// As menu/keep_round.h does it for its round (vhround::Aside), with another list.
#pragma once
#include <algorithm>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include "file_core.h"

namespace vhclose {
namespace fs = std::filesystem;
constexpr const char* kFolder = "VINCO_ReleaseTestKept";
constexpr std::size_t kMostBytes = 4u << 20;  // a file of the list that is bigger is not one of these files any more: it is left alone

enum class Kind {
    values,  // key=value: a key that is gone or stands otherwise after a run is the test's fault; a new key is not (a row writes its default)
    list,    // a line an entry: every line that is gone and every new one counts
    kept     // put back after a closed game, not judged after a run: it changes by itself, or the test's own way back comes later
};
struct File { const char* name; Kind kind; };
// The files the release test's rows and parts write while it runs. One that is missing here is not protected, and nothing else is
// touched: so a new file of the menu comes here when a row of the test writes it.
constexpr File kFiles[] = {
    {"VINCO_Settings.ini", Kind::list},   {"VINCO_Launch.ini", Kind::values},  {"VINCO_Theme.ini", Kind::values},      {"VINCO_LuaMods.ini", Kind::values},
    {"VINCO_ModOrder.txt", Kind::list},   {"VINCO_Radio.ini", Kind::values},   {"VINCO_Positions.ini", Kind::list},    {"VINCO_Sets.ini", Kind::list},    {"VINCO_Driving.ini", Kind::list},
    {"VINCO_People.txt", Kind::list},     {"VINCO_MyVehicles.tsv", Kind::list}, {"VINCO_Cars.txt", Kind::list},        {"VINCO_ModProfileBefore.json", Kind::kept},
    {"VINCO_ModLibrary.ini", Kind::kept}, {"VINCO_RadioFile.txt", Kind::kept}, {"VINCO_RadioVolume.txt", Kind::kept},  {"VINCO_MapKinds.txt", Kind::list}, {"VINCO_Looks.ini", Kind::kept},
    {"VINCO_WeaponBuilds.ini", Kind::kept}, {"VINCO_Keys.ini", Kind::kept},    {"VINCO_RowKeys.ini", Kind::kept},      {"VINCO_Pins.ini", Kind::kept},
    {"VINCO_Profile_1.ini", Kind::list},  {"VINCO_Profile_2.ini", Kind::list}, {"VINCO_Profile_3.ini", Kind::list}};
// What the test itself makes and takes away again: gone at the next start when it was not there at START. The last one is a folder.
constexpr const char* kOwn[] = {"lang/qaa.txt", "props/VINCO release test.txt", "VINCO_RadioFile-test.txt", "radio-test"};
// The menu's own snapshots of the settings (VINCO_Backups/Settings_<time>_<why>.ini): one the test's rows made is set aside as the
// menu itself sets an undone one aside (".undone"), so that "Undo the last settings change" does not bring back a switch of the test.
constexpr const char* kSnapshots = "VINCO_Backups";

inline std::string plain(std::string line) {  // without the line end and blanks at the end
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
    return line;
}
inline std::vector<std::string> lines(const std::string& text) {  // without empty lines and comments
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string l; std::getline(in, l);)
        if (l = plain(l); !l.empty() && l[0] != '#' && l[0] != ';') out.push_back(l);
    return out;
}
inline std::string keyOf(const std::string& line) { return line.substr(0, line.find('=')); }
// What of a file's text at START does not stand after the run. NEWER: lines that were not there (counted for a list, only told for values).
inline std::vector<std::string> differs(Kind kind, const std::string& before, const std::string& after, int* newer) {
    std::vector<std::string> out;
    if (kind == Kind::kept) return out;
    const std::vector<std::string> was = lines(before), is = lines(after);
    const std::multiset<std::string> isSet(is.begin(), is.end()), wasSet(was.begin(), was.end());
    for (const std::string& l : was) {
        if (isSet.count(l) >= wasSet.count(l)) continue;
        std::string now;
        if (kind == Kind::values)
            for (const std::string& o : is) if (keyOf(o) == keyOf(l)) now = o;
        out.push_back(now.empty() ? "\"" + l + "\" is gone" : "\"" + l + "\" is now \"" + now + "\"");
    }
    for (const std::string& l : is) {
        if (wasSet.count(l) >= isSet.count(l)) continue;
        if (kind == Kind::values) {
            const bool known = std::any_of(was.begin(), was.end(), [&](const std::string& o) { return keyOf(o) == keyOf(l); });
            if (!known && newer) ++*newer;  // a changed key was said above
        } else out.push_back("\"" + l + "\" is new");
    }
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

struct Kept {
    fs::path home;  // the menu's folder
    fs::path to() const { return home / kFolder; }
    static bool known(const std::string& name) {
        return std::any_of(std::begin(kFiles), std::end(kFiles), [&](const File& f) { return name == f.name; });
    }
    static bool own(const std::string& name) {
        return std::any_of(std::begin(kOwn), std::end(kOwn), [&](const char* f) { return name == f; });
    }
    static std::set<std::string> snapshotsIn(const fs::path& home) {
        std::set<std::string> all;
        std::error_code e;
        for (fs::directory_iterator it(home / kSnapshots, e), end; !e && it != end; it.increment(e)) {
            const std::string n = it->path().filename().u8string();
            if (n.rfind("Settings_", 0) == 0 && it->path().extension() == ".ini") all.insert(n);
        }
        return all;
    }
    bool there() const {  // a run began and did not end by itself
        std::error_code e;
        return !home.empty() && fs::exists(to() / "whole.txt", e) && !fs::exists(to() / "ended", e);
    }
    // At START. False with WHY: nothing is kept, and an older whole copy (of a run the game closed in, not all of it back yet) stays.
    bool take(std::string* why) const {
        std::error_code e;
        if (home.empty()) return *why = "the menu's folder is not known", false;
        filecore::settle();  // what the menu still has on its way to the disk belongs to the files as they stand
        if (there()) return *why = "the copy of a run that the game closed in is still there", false;
        fs::remove_all(to(), e), fs::create_directories(to() / "files", e);
        std::string list;
        for (const File& f : kFiles) {
            std::string was, is;
            const filecore::Read how = filecore::readWhole(home / fs::u8path(f.name), was, kMostBytes);
            if (how == filecore::Read::notThere) { list += std::string("file\t") + f.name + "\t0\n"; continue; }
            if (how == filecore::Read::tooBig) continue;  // left alone, also afterwards
            const fs::path copy = to() / "files" / fs::u8path(f.name);
            if (how != filecore::Read::done || !filecore::writeWhole(copy, was) || filecore::readWhole(copy, is) != filecore::Read::done || is != was)
                return fs::remove_all(to(), e), *why = std::string(f.name) + " could not be copied", false;
            list += std::string("file\t") + f.name + "\t1\n";
        }
        for (const char* name : kOwn) list += std::string("own\t") + name + (fs::exists(home / fs::u8path(name), e) ? "\t1\n" : "\t0\n");
        for (const std::string& name : snapshotsIn(home)) list += "snapshot\t" + name + "\n";
        if (!filecore::writeWhole(to() / "whole.txt", list)) return fs::remove_all(to(), e), *why = "the list of the copies could not be written", false;
        return true;
    }
    struct Line { std::string what, name; bool was = false; };
    std::vector<Line> list() const {
        std::vector<Line> out;
        std::string text;
        if (filecore::readWhole(to() / "whole.txt", text, 1u << 20) != filecore::Read::done) return out;
        std::istringstream in(text);
        for (std::string l; std::getline(in, l);) {
            const std::size_t a = l.find('\t'), b = a == std::string::npos ? a : l.find('\t', a + 1);
            if (a == std::string::npos) continue;
            Line one{l.substr(0, a), plain(l.substr(a + 1, b == std::string::npos ? b : b - a - 1)), b != std::string::npos && plain(l.substr(b + 1)) == "1"};
            const bool good = one.what == "file" ? known(one.name) : one.what == "own" ? own(one.name) : one.what == "snapshot" && filecore::oneStep(one.name);
            if (good) out.push_back(one);
        }
        return out;
    }
    // The run ended by itself: the copies go. "ended" first, so that a folder that cannot be removed at once is never taken for a closed game.
    void ended() const {
        std::error_code e;
        if (home.empty() || !fs::exists(to(), e)) return;
        filecore::writeWhole(to() / "ended", "the run ended by itself\n");
        fs::remove(to() / "whole.txt", e);
        fs::remove_all(to(), e);
    }
    // After a run, before ended(): what does not stand as at START. NEWER: new keys in files of values, told but not judged.
    std::vector<std::string> changed(int* files, int* newer) const {
        std::vector<std::string> out;
        std::error_code e;
        filecore::settle();
        for (const Line& l : list()) {
            if (l.what == "own") {
                if (!l.was && fs::exists(home / fs::u8path(l.name), e)) out.push_back(l.name + " is still there");
                continue;
            }
            if (l.what != "file") continue;
            const File* f = std::find_if(std::begin(kFiles), std::end(kFiles), [&](const File& x) { return l.name == x.name; });
            if (f->kind == Kind::kept) continue;
            std::string was, is;
            if (l.was && filecore::readWhole(to() / "files" / fs::u8path(l.name), was, kMostBytes) != filecore::Read::done) continue;
            const filecore::Read how = filecore::readWhole(home / fs::u8path(l.name), is, kMostBytes);
            if (how != filecore::Read::done && how != filecore::Read::notThere) continue;
            if (files) ++*files;
            for (const std::string& d : differs(f->kind, was, is, newer)) out.push_back(l.name + ": " + d);
        }
        return out;
    }
    // At the next start of the game, before anything reads a file. True: all of it is in its place and the copies are gone. May be done
    // again when it broke off. SAID: what was done, in words for the log.
    bool back(std::string* said) const {
        std::error_code e;
        if (!there()) {
            if (!home.empty() && fs::exists(to(), e)) fs::remove_all(to(), e);  // "ended", or half a copy without its list: rubbish
            return true;
        }
        int put = 0, gone = 0, aside = 0;
        std::string bad;
        std::set<std::string> snapshots;
        for (const Line& l : list()) {
            const fs::path file = home / fs::u8path(l.name);
            if (l.what == "snapshot") { snapshots.insert(l.name); continue; }
            if (l.what == "own" || !l.was) {  // not there at START: gone (the test's own things only when they were not the player's before)
                if (l.was || !fs::exists(file, e)) continue;
                if (l.what == "own") fs::remove_all(file, e);
                else fs::remove(file, e);
                if (fs::exists(file, e)) bad += " " + l.name;
                else ++gone;
                continue;
            }
            std::string was, is;
            if (filecore::readWhole(to() / "files" / fs::u8path(l.name), was, kMostBytes) != filecore::Read::done) { bad += " " + l.name; continue; }
            if (filecore::readWhole(file, is, kMostBytes) == filecore::Read::done && is == was) continue;
            if (filecore::writeWhole(file, was)) ++put;
            else bad += " " + l.name;
        }
        for (const std::string& name : snapshotsIn(home))
            if (!snapshots.count(name)) {
                fs::path undone = home / kSnapshots / fs::u8path(name);
                undone += ".undone";
                fs::rename(home / kSnapshots / fs::u8path(name), undone, e);
                if (e) bad += " " + name;
                else ++aside;
            }
        *said = std::to_string(put) + " files put back, " + std::to_string(gone) + " removed, " + std::to_string(aside) + " settings snapshots set aside";
        if (!bad.empty()) return *said += "; NOT in their place:" + bad, false;
        fs::remove(to() / "whole.txt", e), fs::remove_all(to(), e);
        return true;
    }
};
}  // namespace vhclose
