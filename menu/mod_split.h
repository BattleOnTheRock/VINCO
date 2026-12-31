// On 2026-12-30 five parts left Better Life and are mods of their own: Street race, Strange Leonida, Firefights, Match day and the Game probe of the test
// version. Whoever had them keeps them: at the first start after that, once, their switches, settings, keys and saved values are COPIED out of Better
// Life's store into theirs. Nothing is taken out of the old store, so an older version finds everything as it was.
//
// What says that it is done is VINCO_LuaMods.ini: a mod with a line in it has been decided about, by this or by the player, and is left
// alone from then on. That line is written last. A start that ends in the middle does it again; a store that is there already is never written
// over. A store that cannot be read (damaged) gives no values and switches nothing on. One that another program holds just now: nothing is
// done, the next start tries again.
// Such a start may still get the line written, by the setup or the menu: so a mod that has a line but no store yet, while Better Life's has values
// of it, gets them all the same. Its switch stays as the line says.
//
// The first half needs no disk: tests/modsplittest.cpp. Called before the setup reads the mods and before the mods load, whichever is first.
#pragma once
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include "file_core.h"
#include "mod_left.h"
#include "save_core.h"
#include "text_core.h"

namespace vhsplit {

inline bool begins(const std::string& text, const std::string& with) { return text.compare(0, with.size(), with) == 0; }
inline bool holdsKey(const Part& p, const std::string& row) { return !row.empty() && std::string_view(p.keys).find(" " + row + " ") != std::string_view::npos; }

// Whose entry of Better Life's store this is, and under which key it lies there from now on. Not one of these: false.
inline bool movedKey(const std::string& key, std::string& folder, std::string& as) {
    for (const Part& p : kLeft) {  // without the part's name
        const std::string dot = std::string(p.id) + ".";
        folder = p.id;
        if (begins(key, dot)) return as = key.substr(dot.size()), true;
        for (const char* const front : {"cfg.", "key.", "aside."})
            if (begins(key, front + dot)) return as = front + key.substr(std::string_view(front).size() + dot.size()), true;
        if (begins(key, "key.") && holdsKey(p, key.substr(4))) return as = key, true;
    }
    return folder.clear(), false;
}
// The stores of the new mods out of Better Life's. A text that is no store has none.
inline vhsave::Texts storesFrom(const std::string& life) {
    std::vector<vhsave::Part> all;
    vhsave::Texts out;
    if (!vhsave::partsOf(life, all)) return out;
    for (const vhsave::Part& p : all) {
        std::string folder, as;
        if (!movedKey(p.key, folder, as) || as.empty()) continue;
        std::string& text = out[folder];
        text += (text.empty() ? "{\"" : ",\"") + as + "\":" + p.value;
    }
    for (auto& [folder, text] : out) text += "}";
    return out;
}
// Which of the new mods are on: what Better Life had on, if it was on itself. They came switched off.
inline std::map<std::string, bool> switchesFrom(const std::string& life, bool lifeOn) {
    std::vector<vhsave::Part> all;
    if (!vhsave::partsOf(life, all)) all.clear();
    std::map<std::string, bool> out;
    for (const Part& p : kLeft)
        out[p.id] = lifeOn && std::any_of(all.begin(), all.end(), [&](const vhsave::Part& e) { return e.key == std::string("on.") + p.id && e.value == "true"; });
    return out;
}
// The stores of an older save of the game: what the new mods had there lay in Better Life's. Always true, so that it can stand in a condition.
inline bool intoOlder(vhsave::Texts& texts) {
    if (const auto life = texts.find(kFrom); life != texts.end())
        for (auto& [folder, text] : storesFrom(life->second)) texts.emplace(folder, std::move(text));
    return true;
}
// VINCO_ModLibrary.ini and VINCO_RowKeys.ini: a favourite, and a key you gave to a row of a part's page, name the part by its words.
inline std::string libraryWith(const std::string& text) {
    std::string out;
    for (const std::string_view line : textcore::cells(text, '\n')) {
        constexpr std::string_view mark = "favourite=better-life/";
        std::string_view name = line.substr(0, mark.size()) == mark ? line.substr(mark.size()) : std::string_view();
        while (!name.empty() && name.back() == '\r') name.remove_suffix(1);
        const std::string home = name.empty() ? std::string() : homeOf(name);
        out += (out.empty() ? "" : "\n") + (home.empty() ? std::string(line) : "favourite=" + home);
    }
    return out;
}
inline std::string rowKeysWith(const std::string& text) {  // number, modifiers, when, "MOD <folder>", row, heading of its page
    std::string out;
    bool first = true;
    for (const std::string_view line : textcore::cells(text, '\n')) {
        std::string now(line);
        const std::vector<std::string_view> f = textcore::cells(line, '\t');
        if (f.size() > 5 && f[3] == "MOD better-life") {
            std::string_view heading = f[5];
            while (!heading.empty() && heading.back() == '\r') heading.remove_suffix(1);
            if (const std::string home = homeOf(heading); !home.empty()) {
                const size_t at = static_cast<size_t>(f[3].data() - line.data());
                now = std::string(line.substr(0, at)) + "MOD " + home + std::string(line.substr(at + f[3].size()));
            }
        }
        out += (first ? "" : "\n") + now, first = false;
    }
    return out;
}

// ---- the disk ----------------------------------------------------------------------------------------------------------------------
struct Done { bool did = false; std::string say; };  // for the log
inline filecore::Read patiently(const std::filesystem::path& path, std::string& text) {
    filecore::Read end = filecore::readWhole(path, text, 32u << 20);
    for (int i = 0; end == filecore::Read::held && i < 10; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(20)), end = filecore::readWhole(path, text, 32u << 20);
    if (end != filecore::Read::done) text.clear();
    return end;
}
// DATA: where VINCO_LuaMods.ini lies. SCRIPTS: the mods. Cheap when there is nothing to do: one small file is read.
inline Done carryOver(const std::filesystem::path& data, const std::filesystem::path& scripts) {
    namespace fs = std::filesystem;
    using filecore::Read;
    static std::mutex one;  // the setup and the menu may both be at the start
    const std::lock_guard<std::mutex> alone(one);
    Done done;
    std::error_code ec;
    const fs::path ini = data / "VINCO_LuaMods.ini", life = scripts / kFrom;
    std::string choices, store;
    const Read known = patiently(ini, choices);
    if (known != Read::done && known != Read::notThere) return done;  // held: the next start
    if (choices.empty()) choices = "# VINCO Lua mods: folder=on or folder=off (MODS > Built-in and MODS > Lua scripts switch them)\n";
    std::map<std::string, bool> said;
    for (std::string_view line : textcore::cells(choices, '\n')) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        const size_t eq = line.find('=');
        if (!line.empty() && line[0] != '#' && eq != std::string_view::npos) said[std::string(line.substr(0, eq))] = line.substr(eq + 1) == "on";
    }
    std::vector<std::string> open;  // the new mods nobody has decided about, and that are there
    const auto ask = [&](const std::string& folder) { if (!said.count(folder) && fs::exists(scripts / folder / "main.lua", ec)) open.push_back(folder); };
    for (const Part& p : kLeft) ask(p.id);
    std::vector<std::string> bare;  // decided about, and without a store: the start that should have carried it over could not
    for (const Part& p : kLeft)
        if (said.count(p.id) && fs::exists(scripts / p.id / "main.lua", ec) && !fs::exists(scripts / p.id / "store.json", ec)) bare.push_back(p.id);
    if (open.empty() && bare.empty()) return done;
    if (const Read got = patiently(life / "store.json", store); got == Read::held || got == Read::tooBig) return done;
    std::vector<vhsave::Part> entries;
    const bool damaged = !vhsave::partsOf(store, entries);
    const vhsave::Texts stores = storesFrom(store);
    const std::map<std::string, bool> on = switchesFrom(store, said[kFrom]);  // no line of its own: Better Life was never on, and a player who begins now gets only what they choose
    int written = 0;
    bare.erase(std::remove_if(bare.begin(), bare.end(), [&](const std::string& folder) { return !stores.count(folder); }), bare.end());
    if (open.empty() && bare.empty()) return done;
    std::vector<std::string> all = open;
    all.insert(all.end(), bare.begin(), bare.end());
    const auto comes = [&](const char* folder) { return std::find(all.begin(), all.end(), folder) != all.end(); };
    for (const std::string& folder : all) {
        const fs::path to = scripts / folder / "store.json";
        if (const auto it = stores.find(folder); it != stores.end() && !fs::exists(to, ec)) {
            if (!filecore::writeWhole(to, it->second)) return done.say = "the store of " + folder + " could not be written, the next start tries again", done;
            ++written;
        }
    }
    // Lists the player wrote or recorded lay in the folder of the bundle: they are copied to the mod that reads them.
    const auto copy = [&](const std::string& file, const char* to) { if (fs::exists(life / file, ec) && !fs::exists(scripts / to / file, ec)) fs::copy_file(life / file, scripts / to / file, ec); };
    if (comes("street-race")) copy("race-tracks.txt", "street-race");
    if (std::string mine; comes("riddles") && patiently(life / "my-riddles.txt", mine) == Read::done) {
        copy("my-riddles.txt", "riddles");
        for (std::string_view line : textcore::cells(mine, '\n')) {
            while (!line.empty() && static_cast<unsigned char>(line.back()) <= ' ') line.remove_suffix(1);
            const std::string name(line);
            if (name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos) continue;
            for (const char* end : {".txt", ".de.txt", ".es.txt"}) copy(name + end, "riddles");
        }
    }
    const auto inFile = [&](const char* file, std::string (*with)(const std::string&)) {
        std::string was;
        if (patiently(data / file, was) != Read::done) return;
        if (const std::string now = with(was); now != was) filecore::writeWhole(data / file, now);
    };
    inFile("VINCO_ModLibrary.ini", libraryWith);
    inFile("VINCO_RowKeys.ini", rowKeysWith);
    if (open.empty()) {
        for (const std::string& folder : bare) done.say += (done.say.empty() ? "" : ", ") + folder;
        return done.did = true, done.say = "out of Better Life, left over from an earlier start: the stores of " + done.say, done;
    }
    if (choices.back() != '\n') choices += '\n';
    for (const std::string& folder : open) {
        const auto it = on.find(folder);
        const bool runs = it != on.end() && it->second;
        choices += folder + "=" + (runs ? "on" : "off") + "\n", done.say += (done.say.empty() ? "" : ", ") + folder + (runs ? " on" : " off");
    }
    done.did = filecore::writeWhole(ini, choices);
    done.say = "out of Better Life: " + done.say + "; " + std::to_string(written) + " stores" + (damaged ? "; its own store is damaged: they stay off" : "") + (done.did ? "" : ". VINCO_LuaMods.ini could not be written");
    return done;
}

}  // namespace vhsplit
