// What the player has said about each plugin made for another loader (VINCO_Foreign.txt), what the last start of the game says about them (the
// engine's mark), and the words for each file in the list. Pure logic: tests/foreignhosttest.cpp.
//
// A plugin for another loader is off until the player switches that file on. The yes is for the file as it was: its SHA-256 stands beside it.
// old names on purpose, whole file: it names the loaders those mods were made for
#pragma once
#include <map>
#include <string>
#include <vector>

#include "foreign_files.h"
#include "foreign_mods.h"
#include "foreign_served.h"

namespace vhforeign {

struct Choice {
    bool on = false;
    std::string sum;      // of the file the yes was for
    std::string stopped;  // why it was switched off by us
};
using Book = std::map<std::string, Choice>;  // by id; one that is in it was told to the player

inline std::vector<std::string> cells(const std::string& line) {
    std::vector<std::string> out(1);
    for (const char c : line) {
        if (c == '\t') out.emplace_back();
        else if (c != '\r') out.back() += c;
    }
    return out;
}
template <class Take> void eachLine(const std::string& text, Take take) {
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        take(text.substr(at, end - at));
        at = end + 1;
    }
}
inline bool goodSum(const std::string& sum) {
    return sum.size() == 64 && std::all_of(sum.begin(), sum.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}
inline Book parseBook(const std::string& text) {
    Book book;
    eachLine(text, [&](const std::string& line) {
        const std::vector<std::string> c = cells(line);
        if (c.size() != 3 || c[2].empty() || book.size() >= 1000) return;
        if (c[0] == "on" && goodSum(c[1])) book[c[2]] = {true, c[1], {}};  // a line that cannot be read is no yes
        else if (c[0] == "on" || c[0] == "off") book[c[2]] = {false, {}, c[0] == "off" ? c[1].substr(0, 300) : std::string()};
    });
    return book;
}
inline std::string writeBook(const Book& book) {
    std::string text = "# Mods made for other loaders: what you have said about them. A line: on or off, the sum of the file or why it was switched off, the file.\n";
    for (const auto& [id, c] : book) text += (c.on ? "on\t" + c.sum : "off\t" + c.stopped) + "\t" + id + "\n";
    return text;
}

// The engine writes the names of plugins that have just been started into a file and takes them out after 20 seconds. Those that are still in it at
// the next start were there when the game ended. The one that was being loaded is the one; without such a one it is each of them.
inline std::vector<std::string> suspects(const std::string& mark) {
    std::vector<std::string> loading, running;
    eachLine(mark, [&](const std::string& line) {
        if (!line.compare(0, 8, "loading ")) loading.push_back(cells(line.substr(8))[0]);
        else if (!line.compare(0, 8, "running ")) running.push_back(cells(line.substr(8))[0]);
    });
    return loading.empty() ? running : loading;
}
constexpr char kEndedWithIt[] = "The game ended shortly after it had been started.";
inline bool applyMark(Book& book, const std::string& mark) {  // true: something was switched off
    bool any = false;
    for (const std::string& id : suspects(mark)) {
        const auto at = book.find(id);
        if (at == book.end() || !at->second.on) continue;
        at->second = {false, {}, kEndedWithIt}, any = true;
    }
    return any;
}

// ---- words --------------------------------------------------------------------------------------------------------------------------------
enum class Live { none, starting, runs, ending, asleep, failed };  // as the engine says
inline std::string namesOf(const std::vector<std::string>& names, size_t most = 6) {
    std::string out;
    for (size_t i = 0; i < names.size() && i < most; ++i) out += (i ? ", " : "") + names[i];
    return names.size() > most ? out + " ... (" + std::to_string(names.size()) + ")" : out;
}
struct Words { std::string why, todo; };
inline Words wordsWhy(const Found& f) {  // of a file that cannot be switched on
    if (f.offByName) return {"Its name ends with .off or .disabled, so it is meant to stay off.", "Take that ending away and look again."};
    switch (f.maker) {
    case Maker::vinco: return {"It was made for VINC\xC3\x98, but it does not lie where VINC\xC3\x98 starts plugins.", "Put it into mods\\VINCO\\plugins and press Insert."};
    case Maker::vicehook:
    case Maker::vise:
    case Maker::scripthook: {
        if (f.missing.empty()) return {};
        const bool purpose = std::any_of(f.missing.begin(), f.missing.end(), [](const std::string& n) { return leftOutOnPurpose(n.c_str()); });
        return {"It needs functions that VINC\xC3\x98 does not have: " + namesOf(f.missing) + ".",
                purpose ? "One of them would change the code of the game. VINC\xC3\x98 leaves that out on purpose. Look for a version made for VINC\xC3\x98."
                        : "Look for a version made for VINC\xC3\x98. The other hook beside VINC\xC3\x98 is no way out: only one of them can run."};
    }
    case Maker::addon: return {"It is an addon of another menu and needs that menu.", "Use it with its own menu, without VINC\xC3\x98."};
    case Maker::viseScript: return {"VINC\xC3\x98 can try this script, but not from this folder.", "Put it into mods\\scripts and choose Reload all mods."};
    case Maker::luaScript:
        if (f.note == "a single Lua file that uses vh") return {"VINC\xC3\x98 can try this script, but not from this folder.", "Put it into mods\\scripts and choose Reload all mods."};
        return {"It is a Lua script, but nothing in it is made for VINC\xC3\x98, VISE or ViceHook.", "Its author may have a version for one of them."};
    case Maker::gameFiles: return {"These files replace parts of the game. VINC\xC3\x98 changes no files of the game and does not load them.", "Do what their author says, and keep a copy of the game's own files."};
    case Maker::gta5: return {"It was made for GTA V. GTA VI is another game inside: it cannot run here.", "Take it out of the mods folder."};
    case Maker::otherLoader: return {"It is a loader, a hook or a menu of its own. Beside VINC\xC3\x98 the two can disturb each other.", "Use either this one or VINC\xC3\x98: take one of them out of the mods folder."};
    case Maker::otherSystem: return {"It is a program of another kind: 32 bit, .NET or for another processor. The game cannot load it.", "Look for a 64-bit version for GTA VI."};
    case Maker::packed: return {"It is still packed.", "Unpack it. A script belongs into mods\\scripts, a plugin into mods\\plugins. Then look again."};
    case Maker::broken: return {"The file is damaged, or its download did not come to its end.", "Download it again."};
    default: return {"Nothing in it says for which loader it was made.", "Its author's page may say what it needs."};
    }
}
inline Row rowOf(const Found& f, const Choice* choice, Live live, const std::string& liveWhy, bool changed, bool safe) {
    Row r;
    r.id = f.id, r.name = f.name, r.kind = wordFor(f.maker), r.path = f.id;
    const Words words = wordsWhy(f);
    r.can = f.native() && f.missing.empty() && !f.offByName;
    r.why = words.why, r.todo = words.todo;
    if (!r.can) return r.state = "Cannot run", r;
    r.on = choice && choice->on;
    const std::string said = choice ? choice->stopped : std::string();
    switch (live) {
    case Live::starting: r.state = "Starting"; break;
    case Live::ending: r.state = "Ending"; break;
    case Live::runs:
        r.state = "On";
        if (!liveWhy.empty()) r.why = "One of its functions stopped with an error.", r.todo = "It goes on without it. After three errors it is switched off.";
        break;
    case Live::asleep: r.state = "Asleep", r.why = "It is off and does nothing, but it stays in the memory until the game ends.", r.todo = "What it changed in the game stays as well. A restart of the game clears both."; break;
    default:
        r.state = said.empty() && live != Live::failed ? "Off" : "Stopped";
        if (r.on && changed) r.state = "Asks again", r.why = "The file has changed since you switched it on.", r.todo = "Switch it on again if you know where the new file comes from.";
        else if (r.on && safe) r.state = "Waits", r.why = "Safe start: mods from others stay off this time.", r.todo = "Choose Start them now, here or in Check and tools.";
        else if (!said.empty()) r.why = said, r.todo = "You can try it again. When it happens again, leave it off and tell its author.";
        else if (live == Live::failed) r.why = liveWhy;
    }
    return r;
}
// What the engine says about a plugin that did not start or was stopped, for the player.
inline std::string stoppedWords(const std::string& why) {
    const auto has = [&](const char* part) { return why.find(part) != std::string::npos; };
    if (has("crashed in its start")) return "It crashed in its start.";
    if (has("three errors")) return "It was switched off after three errors.";
    if (has("start failed") || has("did not want to start")) return "It did not start: it stopped by itself or found something missing.";
    if (has("does not find a DLL")) return "Windows does not find a DLL it needs.";
    if (has("still in memory")) return "The old one is still in the memory. It can start again after a restart of the game.";
    if (has("has changed")) return "The file has changed since you switched it on.";
    return "Windows could not load it.";
}

}  // namespace vhforeign
