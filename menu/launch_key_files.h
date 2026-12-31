// The files behind the key pages of the setup: read before the first page shows them, written once when the setup is finished. What stands in
// them is decided in launch_keys.h; here are only the folders and the disk. tests/launchkeystest.cpp runs it on a folder of its own.
//
// A file of the game's layer is not ours. It is only touched when one of its keys was changed, and then:
//   - it is read anew, so nothing the player did in it meanwhile is lost,
//   - as it was it is laid beside it, <name>.vinco-backup, before anything else,
//   - only the changed keys' lines differ, and it is read once more before it is written: it has to say what was meant,
//   - it takes the place of the old one in one step.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include "file_core.h"
#include "keyboard_shape.h"
#include "launch_keys.h"

namespace vhkeyfiles {
namespace fs = std::filesystem;

struct Places {
    fs::path data;       // VINCO_Keys.ini, VINCO_RowKeys.ini
    fs::path scripts;    // the mods
    fs::path game;       // the key file of the layer, may be empty
    int layer = vhkeyset::OTHER;
    std::string layerName;
};
// The text of a file. False: it is there, but another program holds it.
inline bool textOf(const fs::path& path, std::string& out, size_t most = 8u << 20) {
    filecore::Read end = filecore::readWhole(path, out, most);
    for (int i = 0; end == filecore::Read::held && i < 10; ++i) Sleep(20), end = filecore::readWhole(path, out, most);
    if (end == filecore::Read::notThere) out.clear();
    return end == filecore::Read::done || end == filecore::Read::notThere;
}
inline std::string utf8(const fs::path& p) {
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

// All functions there are, with their keys. MODS: the folders of all mods, those that are off too, so that switching one on needs no second look.
// NEAR: the menu has not read its files yet, or it is the menu that asks. LIVE: its rows and those of its mods as they are now; without them the
// ones that can be read from the sources.
inline vhkeyset::Model read(const Places& at, const std::vector<std::string>& mods, bool nearMods, const std::vector<vhkeyset::Func>* live = nullptr) {
    using namespace vhkeyset;
    Model m;
    m.loaded = true, m.nearMods = nearMods;
    std::string text;
    if (!at.data.empty()) {
        const bool known = textOf(at.data / "VINCO_Keys.ini", text);
        addMenu(m, numbersOf(text));
        if (!known) for (Func& f : m.all) f.locked = "Its file is in use by another program just now.";
    }
    if (live) m.all.insert(m.all.end(), live->begin(), live->end()), m.allRows = true;
    else addMenuRows(m);
    if (!at.game.empty() && textOf(at.game, text, 1u << 20)) addGame(m, text, at.layer, at.layerName);
    for (const std::string& folder : mods) {
        const fs::path dir = at.scripts / fs::u8path(folder);
        ModSource s;
        s.folder = folder;
        if (!textOf(dir / "main.lua", s.main)) continue;
        if (!textOf(dir / "store.json", s.store)) s.store = "?";  // held: shown, not changed
        for (const Part& p : partsIn(s.main)) {
            std::string part;
            if (textOf(dir / "parts" / fs::u8path(p.id) / "main.lua", part) && !part.empty()) s.parts.emplace_back(p.id, std::move(part));
        }
        const size_t before = m.all.size();
        addMod(m, s, !live);
        if (!nearMods)
            for (size_t i = before; i < m.all.size(); ++i)
                if (!m.all[i].locked) m.all[i].locked = "The menu is already running: change it there, under MODS.";
    }
    // A bundle that runs has a page for each part, and its rows do not say more than that.
    if (live)
        for (Func& f : m.all) {
            const auto parts = f.from == ROW && !f.mod.empty() && !f.section.empty() ? m.parts.find(f.mod) : m.parts.end();
            if (parts == m.parts.end()) continue;
            f.part = f.partName = f.section;
            for (const Part& p : parts->second) if (p.name == f.section) f.part = p.id;
        }
    // A button that has a key row of the same name beside it ("Faster" of the cruise control) is there once: with the key the mod brings.
    std::set<std::string> withKey;
    for (const Func& f : m.all) if (f.from == MOD) withKey.insert(f.mod + '\t' + f.part + '\t' + f.name);
    m.all.erase(std::remove_if(m.all.begin(), m.all.end(), [&](const Func& f) { return f.from == ROW && !f.mod.empty() && withKey.count(f.mod + '\t' + f.part + '\t' + f.name); }), m.all.end());
    const bool known = at.data.empty() || textOf(at.data / "VINCO_RowKeys.ini", text);
    if (known && !at.data.empty()) addRowKeys(m, text);
    if (!known || !nearMods)
        for (Func& f : m.all)
            if (f.from == ROW && !f.locked) f.locked = known ? "The menu is already running: change it there, under SETTINGS > Menu > Keys." : "Its file is in use by another program just now.";
    return m;
}

struct Written {
    int files = 0, failed = 0;
    std::string what;  // for the log: file names, no folders
};
// Writes what was changed and nothing else. What could be written counts as the state of the files from then on. EARLY: the menu has not read
// its files yet. Once it runs it has its own keys and the mods' in its memory and would write over ours, so then only the game's are written.
inline Written write(const Places& at, vhkeyset::Model& m, bool early = true) {
    using namespace vhkeyset;
    Written out;
    const auto settle = [&](const std::string& name, bool good, auto&& mine) {
        (good ? out.files : out.failed)++;
        out.what += (out.what.empty() ? "" : ", ") + name + (good ? "" : " NOT written");
        if (good) for (Func& f : m.all) if (mine(f)) f.was = f.keys;
    };
    const auto changed = [&](auto&& mine) { return std::any_of(m.all.begin(), m.all.end(), [&](const Func& f) { return mine(f) && f.changed() && !f.locked; }); };
    const auto menu = [](const Func& f) { return f.from == MENU; };
    std::string text;
    if (early && changed(menu)) {
        const fs::path file = at.data / "VINCO_Keys.ini";
        settle("VINCO_Keys.ini", textOf(file, text) && filecore::writeWhole(file, menuFileWith(text, m)), menu);
    }
    const auto row = [](const Func& f) { return f.from == ROW; };
    if (early && changed(row)) {
        const fs::path file = at.data / "VINCO_RowKeys.ini";
        settle("VINCO_RowKeys.ini", textOf(file, text) && filecore::writeWhole(file, rowFileWith(text, m)), row);
    }
    std::set<std::string> mods;
    for (const Func& f : m.all) if (early && f.from == MOD && f.changed() && !f.locked) mods.insert(f.mod);
    for (const std::string& folder : mods) {
        const fs::path file = at.scripts / fs::u8path(folder) / "store.json";
        settle(folder + "/store.json", textOf(file, text) && storeWith(text, m, folder) && filecore::writeWhole(file, text), [&](const Func& f) { return f.from == MOD && f.mod == folder; });
    }
    const auto game = [](const Func& f) { return f.from == GAME; };
    if (changed(game)) {
        bool good = textOf(at.game, text, 1u << 20) && !text.empty();
        const std::string before = text;
        for (const Func& f : m.all) if (good && game(f) && f.changed() && !f.locked) good = gameFileWith(text, m, f);
        const std::vector<Bound> now = boundIn(text);
        for (const Func& f : m.all)
            if (good && game(f) && f.changed() && !f.locked)
                good = std::any_of(now.begin(), now.end(), [&](const Bound& b) { return b.word == f.id && b.clear && !b.twice && b.codes == f.keys; });
        fs::path backup = at.game;
        backup += ".vinco-backup";
        good = good && filecore::writeWhole(backup, before) && filecore::writeWhole(at.game, text);
        settle(utf8(at.game.filename()), good, game);
    }
    return out;
}

// What Windows means by each place of the keyboard now, and the board that fits it. LAYOUT: null, that of the window in front.
inline vhboard::Codes codesNow(HKL layout, int* board = nullptr) {
    vhboard::Codes c;
    if (!layout) layout = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr));
    if (!layout) layout = GetKeyboardLayout(0);
    // The layout's own number stands in the high word; the low one is only the language that is written with it (a German with a US keyboard).
    // Special layouts have a number with 0xF in front: for those the language is the better answer.
    const auto both = static_cast<unsigned>(reinterpret_cast<uintptr_t>(layout) & 0xFFFFFFFFu);
    const unsigned device = both >> 16, language = both & 0xFFFF;
    if (board) *board = vhboard::boardFor((device & 0xF000) == 0xF000 || !device ? language : device);
    for (int scan = 1; scan < 0x80; ++scan) c.of[static_cast<size_t>(scan)] = static_cast<uint8_t>(MapVirtualKeyExW(static_cast<UINT>(scan), MAPVK_VSC_TO_VK, layout) & 0xFF);
    // Only the letters, the digits and the signs depend on the layout; the other places keep the board's own numbers.
    for (size_t place = 0; place < c.of.size(); ++place) {
        const bool sign = std::any_of(std::begin(vhboard::detail::places), std::end(vhboard::detail::places), [&](int p) { return static_cast<size_t>(p) == place; });
        if (!sign) c.of[place] = 0;
    }
    c.known = c.of[0x1E] != 0;
    return c;
}

}  // namespace vhkeyfiles
