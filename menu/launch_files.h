// The launch screen's files, apart from the game: menu/launch_screen.inc uses them on the menu's folders (menu/folders.h),
// tests/launchtest.cpp on folders of its own.
//   VINCO_Launch.ini    key=value lines. A change touches only the keys it names: every other line of the file
//                          (keys this version does not know, comments) stays where it is.
//   VINCO_LuaMods.ini   folder=on or folder=off. Only the lines of the mods the assistant showed are set.
//   <scripts>/<folder>     a mod, in the folder of the Lua mods, which is not the one of the two files above: main.lua,
//                          and a manifest.ini with "name", "default" and, if the author gave one, "summary" (one line
//                          about the mod).
// A file is written by way of a second one, so a crash leaves the old file, and it is not written at all when
// nothing in it would change.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

#include "file_core.h"
#include "interface_now.h"
#include "launch_ui.h"

namespace vhlaunchfiles {
using Ini = std::map<std::string, std::string>;
enum Wrote { FAILED, WRITTEN, UNCHANGED };
inline std::mutex& iniLock() {  // the screen's thread and the script fiber both change the launch file
    static std::mutex lock;
    return lock;
}

using filecore::writeWhole;  // the whole text or nothing
using filecore::writeSoon;   // ... without waiting for the disk
// OK false: the file is there but cannot be read right now, also not a tenth of a second later (a virus scanner or an
// editor holds it). Whoever wants to change it must leave it alone then: written from nothing, its other lines were lost.
inline std::vector<std::string> readLines(const std::filesystem::path& path, bool* ok = nullptr) {
    std::vector<std::string> lines;
    if (ok) *ok = true;
    if (path.empty()) return lines;
    std::string text;
    filecore::Read end = filecore::readWhole(path, text);
    for (int i = 0; end == filecore::Read::held && i < 5; ++i) Sleep(20), end = filecore::readWhole(path, text);
    if (end != filecore::Read::done && end != filecore::Read::notThere && ok) *ok = false;
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;  // the mark Windows editors put in front of UTF-8 text
    while (at < text.size()) {
        const size_t stop = std::min(text.find('\n', at), text.size());
        lines.push_back(text.substr(at, stop - at));
        if (!lines.back().empty() && lines.back().back() == '\r') lines.back().pop_back();
        at = stop + 1;
    }
    return lines;
}
inline std::string joined(const std::vector<std::string>& lines) {
    std::string text;
    for (const auto& line : lines) text += line + "\n";
    return text;
}
inline std::string keyOf(const std::string& line) {  // empty: not a key=value line
    const auto eq = line.find('=');
    return line.empty() || line[0] == '#' || eq == std::string::npos || eq == 0 ? std::string() : line.substr(0, eq);
}

inline Ini readIni(const std::filesystem::path& path, bool* ok = nullptr) {  // OK as for readLines
    std::lock_guard<std::mutex> lock(iniLock());
    Ini out;
    for (const auto& line : readLines(path, ok)) {
        const std::string key = keyOf(line);
        if (!key.empty()) out[key] = line.substr(key.size() + 1);
    }
    return out;
}
// Sets the given keys and leaves every other line as it is.
inline Wrote changeIni(const std::filesystem::path& path, const Ini& changes) {
    if (path.empty()) return FAILED;
    std::lock_guard<std::mutex> lock(iniLock());
    bool readable = true;
    std::vector<std::string> lines = readLines(path, &readable);
    if (!readable) return FAILED;
    const std::vector<std::string> before = lines;
    if (lines.empty()) lines.push_back("# VINCO launch screen and language (written by the menu)");
    for (const auto& [key, value] : changes) {
        bool found = false;
        for (auto& line : lines)
            if (keyOf(line) == key) line = key + "=" + value, found = true;
        if (!found) lines.push_back(key + "=" + value);
    }
    if (lines == before) return UNCHANGED;
    return writeSoon(path, joined(lines)) ? WRITTEN : FAILED;
}

// Does the launch screen come at the start? show=0 never, 1 yes, 2 also on a layer that has a loading screen of its own (OWN).
inline bool shows(const Ini& ini, bool own) {
    const auto it = ini.find("show");
    return own ? it != ini.end() && it->second == "2" : it == ini.end() || it->second != "0";
}
inline const char* showWord(bool on, bool own) { return !on ? "0" : own ? "2" : "1"; }
// Starts in a row that showed the screen and never came as far as the game (unfinished=). After two of them it stays away: whatever
// went wrong there, the next start has to be playable.
constexpr int kUnfinishedMost = 2;
inline int unfinished(const Ini& ini) {
    const auto it = ini.find("unfinished");
    return it != ini.end() && it->second.size() == 1 && it->second[0] >= '0' && it->second[0] <= '9' ? it->second[0] - '0' : 0;
}

inline std::string trimmed(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
    return s.substr(a);
}
// A manifest's summary as one line of the assistant: its first sentence, at most 180 bytes (whole characters).
inline std::string oneLine(std::string s) {
    const auto stop = s.find(". ");
    if (stop != std::string::npos) s.resize(stop + 1);
    if (s.size() > 180) {
        size_t cut = 180;
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
        s.resize(cut);
    }
    return s;
}
// The mods: the folders in SCRIPTS that hold a main.lua, each with its manifest's name and summary; ON as the file
// SWITCHES says, else as the menu would decide (off when the manifest says "default = off"). Sorted by name, at most 96.
inline std::vector<vhlaunchui::ModInfo> findMods(const std::filesystem::path& switches, const std::filesystem::path& scripts) {
    std::vector<vhlaunchui::ModInfo> mods;
    if (scripts.empty()) return mods;
    std::map<std::string, bool> choice;
    for (const auto& line : readLines(switches)) {
        const std::string key = keyOf(line);
        if (key.empty()) continue;
        const std::string v = line.substr(key.size() + 1);
        if (v == "on" || v == "off") choice[key] = v == "on";
    }
    std::error_code ec;
    for (std::filesystem::directory_iterator it(scripts, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_directory(ec)) continue;
        const auto dir = it->path();
        if (!std::filesystem::exists(dir / "main.lua", ec)) continue;
        vhlaunchui::ModInfo m;
        const auto id = dir.filename().u8string();
        m.id.assign(id.begin(), id.end());
        m.name = m.id;
        bool offByDefault = false;
        for (const auto& line : readLines(dir / "manifest.ini")) {
            const auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));
            if (key == "name" && !value.empty()) m.name = value;
            if (key == "summary") m.summary = oneLine(value);
            if (key == "default" && value == "off") offByDefault = true;
        }
        const auto c = choice.find(m.id);
        m.on = m.was = c != choice.end() ? c->second : !offByDefault;
        if (mods.size() < 96) mods.push_back(std::move(m));
    }
    std::sort(mods.begin(), mods.end(), [](const vhlaunchui::ModInfo& a, const vhlaunchui::ModInfo& b) { return a.name < b.name; });
    return mods;
}
// Writes the switches of the mods the assistant showed; every other line of the file stays.
inline Wrote writeMods(const std::filesystem::path& path, const std::vector<vhlaunchui::ModInfo>& mods) {
    if (path.empty()) return FAILED;
    if (mods.empty()) return UNCHANGED;
    bool readable = true;
    std::vector<std::string> lines = readLines(path, &readable);
    if (!readable) return FAILED;
    const std::vector<std::string> before = lines;
    if (lines.empty()) lines.push_back("# VINCO Lua mods: folder=on or folder=off (MODS > Built-in and MODS > Lua scripts switch them)");
    for (const auto& m : mods) {
        const std::string want = m.id + "=" + (m.on ? "on" : "off");
        bool found = false;
        for (auto& line : lines)
            if (line.compare(0, m.id.size() + 1, m.id + "=") == 0) line = want, found = true;
        if (!found) lines.push_back(want);
    }
    if (lines == before) return UNCHANGED;
    return writeSoon(path, joined(lines)) ? WRITTEN : FAILED;
}
// What Better Life keeps, as text: only looked into. Empty: not there, or held by another program.
inline std::string betterLifeStore(const std::filesystem::path& scripts) {
    std::string out;
    if (scripts.empty() || filecore::readWhole(scripts / "better-life" / "store.json", out) != filecore::Read::done) out.clear();
    return out;
}
// Where the two pages about the interface begin: whoever has an interface with that one, everybody else with "Standard". S has its mods and
// what VINCO_Launch.ini says. DATA, SCRIPTS: the two folders. The answer: a file another program held for a whole second; without it the
// pages do not know what is there.
inline std::string beginInterface(vhlaunchui::State& s, const std::filesystem::path& data, const std::filesystem::path& scripts) {
    std::string unread;
    const auto text = [&](const std::filesystem::path& path) {
        std::string out;
        filecore::Read end = filecore::readWhole(path, out);
        for (int i = 0; end == filecore::Read::held && i < 20; ++i) Sleep(50), end = filecore::readWhole(path, out);
        if (end == filecore::Read::held) unread = textcore::utf8Path(path.filename()), out.clear();
        return out;
    };
    const bool life = std::any_of(s.mods.begin(), s.mods.end(), [](const vhlaunchui::ModInfo& m) { return m.id == "better-life" && m.on; });
    const std::string settings = text(data / "VINCO_Settings.ini"), widgets = text(data / "VINCO_Widgets.ini"), theme = text(data / "VINCO_Theme.ini");
    const std::string store = scripts.empty() ? std::string() : text(scripts / "better-life" / "store.json");
    s.hudNow = vhiface::present(textcore::Lines::of(settings), textcore::Lines::of(widgets), life, store, s.hud);
    if (!unread.empty()) s.hudNow.there = true, s.hudNow.is = s.hud;  // then only what is changed on the pages is written, never a proposal
    s.designNow = vhdesigns::read(textcore::Lines::of(settings), textcore::Lines::of(widgets), textcore::Lines::of(theme)), s.design = {};
    if (s.hudNow.there) s.hud = s.hudNow.is;
    else s.hud.kept = false;
    return unread;
}
}  // namespace vhlaunchfiles
