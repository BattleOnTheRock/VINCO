// What a mod from outside may do: the groups of permissions, what the player said to each mod, and the file that remembers it. Pure logic:
// no game, no files, no Lua. The host asks it (menu/lua/host.cpp), the mod library shows it, tests/modloadertest.cpp runs every line.
// For authors: docs/lua-api.md, "Permissions". The rules, in short:
//
//   one of VINCO's own mods          as its manifest says, nobody is asked. Ours is a mod whose files are the ones of this build, or of a
//                                    list signed by us that came with newer mods (ownModAsBuilt)
//   a permissions line               the groups in it, at once; the library shows them once and the player can take each one away
//   no permissions line              the mod waits until the player has answered; the groups are the ones its files name
//   an update that wants more        what was allowed stays, what is new waits for an answer
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "mod_text.h"

namespace vhmods {

// ---- natives by what they do ----------------------------------------------------------------------------------------------------
// "natives" is every function of the game. Three smaller groups hold a part of them each, for a mod that needs no more. LOOK: the name says
// that it only asks; PLAYER_PED_ID asks, too, and nearly every other question begins with it.
enum class NativeSort { other, look, police, world };
inline NativeSort nativeSort(std::string_view name) {
    const size_t colons = name.find("::");
    if (colons == std::string_view::npos) return NativeSort::other;
    const std::string_view space = name.substr(0, colons);
    std::string_view word = name.substr(colons + 2);
    while (!word.empty() && word.front() == '_') word.remove_prefix(1);
    if (word.rfind("VI_", 0) == 0) word.remove_prefix(3);
    for (const std::string_view asks : {"GET_", "IS_", "HAS_", "DOES_", "ARE_", "CAN_", "COUNT_"})
        if (word.rfind(asks, 0) == 0) return NativeSort::look;
    if (word == "PLAYER_PED_ID") return NativeSort::look;
    const auto has = [word](std::string_view part) { return word.find(part) != std::string_view::npos; };
    if (has("WANTED_LEVEL") || has("POLICE") || has("RANDOM_COPS") || has("PLAYER_ARREST")) return NativeSort::police;
    if (space == "CLOCK" || (space == "MISC" && (has("WEATHER") || has("WIND_") || has("SET_RAIN")))) return NativeSort::world;
    return NativeSort::other;
}

// ---- what a mod's files name ------------------------------------------------------------------------------------------------------
// Does the text use .name or :name as a whole word, or "name" between quotes? Only a hint for the player: a mod may build the name of a
// function out of pieces. The host refuses what was not allowed whatever stands here.
inline bool usesName(const std::string& code, const std::string& name) {
    for (size_t at = code.find(name); at != std::string::npos; at = code.find(name, at + 1)) {
        const char before = at ? code[at - 1] : '\0', after = at + name.size() < code.size() ? code[at + name.size()] : '\0';
        const bool ends = !((after >= 'a' && after <= 'z') || (after >= 'A' && after <= 'Z') || (after >= '0' && after <= '9') || after == '_');
        const bool other = at >= 6 && code.compare(at - 6, 6, "store.") == 0;  // vh.store.delete is not vh.delete
        if (ends && !other && (before == '.' || ((before == '"' || before == '\'') && after == before))) return true;
    }
    return false;
}

// permission_reasons = natives: reads how fast you drive | cash: pays you for a ride
inline std::map<std::string, std::string> parseReasons(const std::string& text) {
    std::map<std::string, std::string> out;
    for (const std::string& one : splitList(text, '|')) {
        const size_t colon = one.find(':');
        if (colon == std::string::npos) continue;
        const std::string group = lower(trim(one.substr(0, colon))), why = trim(one.substr(colon + 1));
        if (!group.empty() && !why.empty()) out[group] = textcore::cleanText(why, 200, "");
    }
    return out;
}

// ---- what the player said ---------------------------------------------------------------------------------------------------------
using Groups = std::vector<std::string>;  // names of groups, in the order of lh::permissions()
inline bool holds(const Groups& list, const std::string& group) { return std::find(list.begin(), list.end(), group) != list.end(); }
inline std::string joined(const Groups& list, const char* between = ",") {
    std::string out;
    for (const std::string& one : list) out += (out.empty() ? "" : between) + one;
    return out;
}
struct Said {
    uint64_t content = 0;     // of the files the answer was for: the same mod in another folder is known by it
    Groups asked, denied;     // asked: all groups the player was shown; what is not in denied was allowed
    bool seen = false;        // the player has looked at it, or answered
};
using SaidByFolder = std::map<std::string, Said>;

struct Verdict {
    Groups allowed;           // of those the mod wants
    Groups open;              // wanted, and nobody was asked yet
    bool waits = false;       // the mod does not start before there is an answer
    bool fresh = false;       // something the player has not seen: the library marks the mod
};
inline Verdict verdictFor(bool declared, const Groups& wants, const Said* said) {
    Verdict v;
    for (const std::string& group : wants) {
        const bool known = said && holds(said->asked, group);
        if (known ? !holds(said->denied, group) : declared && !said) v.allowed.push_back(group);
        else if (!known) v.open.push_back(group);
    }
    v.waits = !declared && !said && !wants.empty();
    v.fresh = !v.open.empty() || (!said && !wants.empty()) || (said && !said->seen);
    return v;
}
// What is known of a mod: by its folder, else by its content, for a folder that was given another name.
inline const Said* saidOf(const SaidByFolder& all, const std::string& folder, uint64_t content) {
    if (const auto it = all.find(folder); it != all.end()) return &it->second;
    if (content)
        for (const auto& [other, said] : all)
            if (said.content == content) return &said;
    return nullptr;
}

// VINCO_ModPermissions.ini: a line for each mod, folder|content|asked|denied|seen
inline std::string writeSaid(const SaidByFolder& all) {
    std::string out = "# VINCO: what you allowed the mods from outside (MODS > Library, the mod's page): folder|content|asked|denied|seen\n";
    for (const auto& [folder, said] : all) {
        char content[24];
        std::snprintf(content, sizeof content, "%016llx", static_cast<unsigned long long>(said.content));
        out += folder + "|" + content + "|" + joined(said.asked) + "|" + joined(said.denied) + "|" + (said.seen ? "1" : "0") + "\n";
    }
    return out;
}
inline SaidByFolder parseSaid(const std::string& text) {
    SaidByFolder out;
    for (const std::string& raw : lines(text)) {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> field(1);
        for (const char c : line) {
            if (c == '|') field.emplace_back();
            else field.back() += c;
        }
        if (field.size() != 5 || field[0].empty()) continue;  // a line that was cut off counts as no answer: rather asked twice
        Said said;
        said.content = std::strtoull(field[1].c_str(), nullptr, 16);
        said.asked = splitList(field[2]), said.denied = splitList(field[3]), said.seen = field[4] == "1";
        out[field[0]] = std::move(said);
    }
    return out;
}

// A sum of the files of a mod (FNV-1a). Not against somebody who means it: it only tells one content from another.
inline uint64_t contentSum(std::string_view text, uint64_t sum = 0xCBF29CE484222325ull) {
    for (const char c : text) sum = (sum ^ static_cast<unsigned char>(c)) * 0x100000001B3ull;
    return sum;
}

// ---- the safe start ----------------------------------------------------------------------------------------------------------------
// How many starts in a row ended before the mods had run for a minute (VINCO_ModStart.ini). After so many, mods from outside stay off once.
constexpr int kFailedStartsMost = 2;
inline int parseFailedStarts(const std::string& text) {
    for (const std::string& raw : lines(text))
        if (const std::string line = trim(raw); line.rfind("failed=", 0) == 0) return line.size() == 8 && line[7] >= '0' && line[7] <= '9' ? line[7] - '0' : 0;
    return 0;
}
inline std::string writeFailedStarts(int failed) {
    return "# VINCO: how often in a row the game ended within a minute after mods from others had started. From 2 on they stay off for one start.\nfailed=" + std::to_string(std::clamp(failed, 0, 9)) + "\n";
}

// ---- what a mod never writes ------------------------------------------------------------------------------------------------------------
// vh.write_file writes text and data into the mod's own folder. It never writes a file that Windows runs or loads when somebody opens it
// (programs, scripts, installers, libraries, what our loaders take for a plugin), nor one that the shell acts on when the folder is only shown
// (shortcuts and the like can name a picture on a server, and Windows then signs in there), nor the mod's own manifest.ini. Everything else is
// written as before: .txt, .json, .csv, .ini, .lua and whatever a mod invents. The last ending decides, in any capitals.
// One text with | between the endings, as the other lists for the code are written (tools/lang_coverage.py takes single words of a table
// for texts a player reads; these are none).
inline constexpr std::string_view kNeverWritten =
    "exe|com|scr|pif|bat|cmd|ps1|psm1|psd1|ps1xml|psc1|vbs|vbe|vb|js|jse|ws|wsf|wsh|wsc|sct|hta|msi|msp|mst|msc|cpl|jar|py|pyw|reg|inf|lnk|url|scf|shb|shs|"
    "website|appref-ms|application|appx|appxbundle|msix|msixbundle|appinstaller|library-ms|search-ms|searchconnector-ms|settingcontent-ms|gadget|diagcab|"
    "chm|hlp|xll|iso|img|vhd|vhdx|asi|dll|ocx|sys|drv";
inline bool neverWritten(std::string_view name) {
    std::string small(name);
    for (char& c : small) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    if (small == "desktop.ini" || small == "manifest.ini") return true;
    const size_t dot = small.rfind('.');
    if (dot == std::string::npos || dot + 1 == small.size()) return false;
    const std::string_view ending = std::string_view(small).substr(dot + 1);
    for (size_t at = 0; at < kNeverWritten.size();) {  // each ending between two |
        const size_t end = std::min(kNeverWritten.find('|', at), kNeverWritten.size());
        if (kNeverWritten.substr(at, end - at) == ending) return true;
        at = end + 1;
    }
    return false;
}

// ---- VINCO's own mods -------------------------------------------------------------------------------------------------------------
// Folder and author have to fit: a mod of somebody else that only calls itself VINCO is asked for like any other. Whoever adds a folder to
// mods-builtin/scripts adds it here; tests/modloadertest.cpp compares the two. It keeps mistakes apart, not a mod that lies about both.
inline const char* const kOwnMods[] = {
    "air-service", "arena", "better-life", "big-jobs", "bounty", "cases", "chaos", "city-careers", "city-hack", "city-jobs", "collector", "come-back",
    "courier", "crew", "doors", "film", "firefights", "harbour", "hit-reactions", "match-day", "my-boat", "my-plane", "outbreak", "partner", "pet", "photo-mode", "police-duty", "probe", "riddles", "sandbox-guns", "speed-records", "street-race", "taxi",
    "train-driver",
};
inline bool ownMod(const std::string& folder, const std::string& author) {
    return author.rfind("VINC", 0) == 0 && std::any_of(std::begin(kOwnMods), std::end(kOwnMods), [&folder](const char* own) { return folder == own; });
}

// ---- ... known by what is in them ----------------------------------------------------------------------------------------------------
// The name of a folder and a line "author" prove nothing: a download can carry both. A mod is VINCO's own when its files are the ones this
// very program was built with. The build writes their sums into the program (cmake/own_mods_list.cmake -> own_mods_list.h); no file of the
// mods folder or the package can add to that list or switch the comparison off. Defined in menu/lua/own_mods.cpp, tests/ownmodstest.cpp.
//   as built   every file of the list is there with its content (a line end counts as LF), and no other .lua, .luau or manifest.ini lies in
//              the folder. What a player or the mod writes while playing counts for nothing: store.json, settings.json, their own text files.
//   its tests  test.lua, *_test.lua and all of the mod Game probe (testFile) come with the test version and with the pack of the mod tests,
//              not with the normal version. That one says testsMayLack: a test that is missing, or left from another version, makes no mod a
//              changed one. In return such a file of ours is only ever read when it is the one of this very build (readOwnTest).
//   else       the mod is asked for like one of somebody else, and stays off in a safe start. It is looked at again at every start of the
//              mod, and nothing is remembered: with its files whole again it is VINCO's own again.
struct OwnList {
    struct File { const char* path; const char* sum; };                          // the SHA-256 of its bytes, with every line end as LF
    struct Mod { const char* folder; const char* sum; unsigned first, count; };  // the SHA-256 of the lines "<path>\n<sum>\n" of its files
    const Mod* mods = nullptr;
    size_t count = 0;
    const File* files = nullptr;  // of all mods, one after the other
};
bool ownModAsBuilt(const std::wstring& dir, const std::string& folder, const std::string& author, std::string* why = nullptr);
// A mod that says it is ours (folder and author fit) and is not as built: its page says so.
bool changedOwnMod(const std::wstring& dir, const std::string& folder, const std::string& author, std::string* why = nullptr);
// The files of a mod that count, as they lie in dir, with their sums and in the order of the list; the sum of the mod out of them.
struct OwnFile { std::string path, sum; };
std::vector<OwnFile> filesOfMod(const std::wstring& dir, std::string* why = nullptr);
std::string sumOfMod(const std::vector<OwnFile>& files);
// For tests only: the list in place of the one of the build. null: the build's again. Nothing in the program calls it (tests/own_mods_test.py).
void ownListForTests(const OwnList* list);
const OwnList& ownList();
// "VINCO-OWN-MODS:<SHA-256 over the build's list>", for the log; and whether that list was made from the source's own mods (a release) or from
// another folder (a package for tests with mods of its own).
const char* ownListMark();
bool ownListOfTheSource();
// "VINCO-OWN-PLAY:<SHA-256>": the same over the mods without their tests, as the normal package holds them (tests/own_mods_test.py --bin).
const char* ownPlayMark();

// ---- ... and the mods that came later than the program
// An archive of mods brings a list signed by us (menu/mod_signed.h, VINCO\VINCO-MODS.txt beside the folder scripts). A mod is ours as well when
// its files are the ones of that list. The key is in menu/mods_key.h; without one no such list counts, and everything is as before.
std::string signedListState();    // for the player's pages: "none", "mods 1.1.0.2", "not taken: <why>", "this version takes none"
std::string signedModsVersion();  // the version that list names; "" when none counts
// For tests only: the public key (64 bytes, X then Y) in the place of the program's. null: the program's again.
void modsKeyForTests(const unsigned char* key);

// ---- ... and their tests
bool testFile(const std::string& folder, const std::string& path);  // path in the mod's folder, with '/'
void testsMayLack(bool yes);                                        // said once at the start by the normal version; at first: no
bool testsLack();
bool cameWithUs(const std::string& folder);                         // a mod of this name is in the build's list
enum class TestFile { missing, other, same };                       // other: not the one of this build, or it cannot be read now
// The text is given only with "same": what was compared is what is run. Every line end in it is LF.
TestFile readOwnTest(const std::wstring& dir, const std::string& folder, const std::string& path, std::string* text);

}  // namespace vhmods
