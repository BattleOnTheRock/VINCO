// Changing the keys in the setup, without a picture and without a disk: which functions there are (of the menu, of the game, of the mods that
// are on), which key each of them has, what a new key would collide with, and how the three kinds of files change by it. The pages are
// launch_keys_page.h, the files launch_key_files.h, the boards keyboard_shape.h. Tested by tests/launchkeystest.cpp.
//
// Four places keep keys, and each of them has rules of its own:
//   the menu   VINCO_Keys.ini, a second key for each menu key; the first one is built in (keys_core.h).
//   a mod      its store.json, "key.<row>": a number, 0 for none; without the entry the mod's own key counts (lua/api_pages.cpp).
//              A mod that is not loaded has no rows to ask, so they are read from its source: page:key("id", "Name", "KEY", ...).
//   a row      of the menu or of a mod, any that can be switched or pressed: VINCO_RowKeys.ini, also with Ctrl, Alt or Shift (row_keys.inc runs it).
//              Which rows there are: row_list.h, made from the menu's source, the source of the mods, and once the menu runs the menu itself.
//   the game   the key file of the layer the game runs under. Every layer has its own words. Only words are written that a layer is known
//              to understand, because VODKA takes nothing at all from a file it cannot read.
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "key_names.h"
#include "key_words.h"
#include "keys_core.h"
#include "row_list.h"
#include "row_names.h"
#include "save_core.h"
#include "text_core.h"

namespace vhkeyset {

enum Source { MENU, GAME, MOD, ROW };         // ROW: a row of the menu, or with Func::mod one of a mod, that has no key before the player gives it one
enum Layer { NO_FILE, VODKA, LARP, OTHER };   // whose key file there is. OTHER: a format nobody looked at, so it is only shown
constexpr int kUnknownKey = -1;               // a mod works its key out by itself: which one is not known before it runs

enum Held { WITH_CTRL = 0x1000, WITH_ALT = 0x2000, WITH_SHIFT = 0x4000 };  // held down with the key of a ROW: added to its number
constexpr int plainKey(int code) { return code < 0 ? code : code & 0xFFF; }
enum Tag { PLAIN, LAB, ASKS };                // LAB: it only runs while Labs is ON; ASKS: it asks first or can change the save, so no key runs it

struct Func {
    Source from = MENU;
    std::string mod;                 // folder of the mod
    std::string id;                  // the menu's name, the word in the layer's file, the row's name in the store
    std::string name;                // in English
    std::string part, partName;      // of a bundle
    std::string tab, section, sub;   // ROW: "ME / Vitals" and the heading there (of a mod: the heading of its page); the control of a merged row
    int tag = PLAIN;
    std::vector<int> keys;           // now. The menu and the mods have one at most, the game several
    std::vector<int> was;            // as the files have it
    std::vector<int> factory;
    std::string always;              // the menu's built-in key, which nobody can take away
    const char* locked = nullptr;    // why it cannot be changed here
    bool opens = false;              // opens and closes the menu: the one menu key that counts while you play
    bool empties = true;             // may be left without a key
    bool bundled = false;            // of a bundle: its parts may share a key
    bool on = true;                  // the mod, and the part, are switched on
    bool changed() const { return keys != was; }
    bool has(int code) const { return code > 0 && std::find(keys.begin(), keys.end(), code) != keys.end(); }
};
struct Part { std::string id, name; bool on = false; };
struct Model {
    bool loaded = false;
    std::vector<Func> all;
    std::map<std::string, std::vector<Part>> parts;  // of the bundles, with the switches as their stores have them
    int layer = NO_FILE;
    std::string layerName;           // "VODKA"
    bool nearMods = true;            // the mods' keys can still be written: the menu has not loaded them
    bool running = false;            // the menu runs: the host gives a key to one row only
    bool allRows = false;            // every row is known, also those that only come into being while the menu runs
    std::map<int, std::string> spelled;  // how the player's own file writes a key
};

// ---- the menu's keys --------------------------------------------------------------------------------------------------------------
inline void addMenu(Model& m, const std::map<std::string, int>& file) {
    for (const vhmenukeys::MenuKey& k : vhmenukeys::kMenuKeys) {
        Func f;
        f.from = MENU, f.id = f.name = k.name, f.always = k.primary, f.opens = k.does == vhmenukeys::actMenu || k.does == vhmenukeys::actOpen;
        if (k.usual) f.factory = {k.usual};
        const auto it = file.find(k.name);
        const int now = it == file.end() || it->second < 0 || it->second > 255 ? k.usual : it->second;
        if (now) f.was = {now};
        f.keys = f.was;
        m.all.push_back(std::move(f));
    }
}
// "name=number" lines, comments left out.
inline std::map<std::string, int> numbersOf(std::string_view text) {
    std::map<std::string, int> out;
    if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);
    for (std::string_view line : textcore::cells(text, '\n')) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string_view::npos || eq == 0 || eq + 1 >= line.size()) continue;
        const std::string_view digits = line.substr(eq + 1);
        if (digits.size() > 4 || digits.find_first_not_of("0123456789") != std::string_view::npos) continue;
        out[std::string(line.substr(0, eq))] = std::atoi(std::string(digits).c_str());
    }
    return out;
}
// VINCO_Keys.ini with these keys; every other line stays.
inline std::string menuFileWith(const std::string& text, const Model& m) {
    std::vector<std::string> lines;
    for (const std::string_view line : textcore::cells(text, '\n')) lines.emplace_back(line);
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    if (lines.empty()) lines.push_back("# VINCO second menu keys: name=virtual key code (0 = none)");
    for (const Func& f : m.all) {
        if (f.from != MENU) continue;
        const std::string want = f.id + "=" + std::to_string(f.keys.empty() ? 0 : f.keys[0]);
        bool found = false;
        for (std::string& line : lines) {
            if (line.compare(0, f.id.size() + 1, f.id + "=") != 0) continue;
            line = want + (line.back() == '\r' ? "\r" : ""), found = true;
        }
        if (!found) lines.push_back(want);
    }
    std::string out;
    for (const std::string& line : lines) out += line + "\n";
    return out;
}
// ---- the rows of the menu and of the mods -----------------------------------------------------------------------------------------------
inline constexpr std::string_view kOfMod = "MOD ";  // in place of the tab: "MOD taxi", the folder of the mod
inline const char* const kAsksWhy = "It asks first or can change your save, so it stays in the menu.";
// What a row of the menu is called today, asked with any name it had (rdLabelToday in redesign_view.inc).
inline std::string rowToday(const std::string& label) {
    constexpr std::string_view lab = "  [Lab]";
    std::string now = newRowLabel(label);
    if (now == label) {
        const std::string marked = label + std::string(lab), other = newRowLabel(marked);
        if (other != marked) now = other;
    }
    if (now.size() > lab.size() && now.compare(now.size() - lab.size(), lab.size(), lab) == 0) now.resize(now.size() - lab.size());
    return now;
}
// A line of VINCO_RowKeys.ini: number, modifiers, when, tab, row, control; of a mod "MOD <folder>", row, heading of its page.
struct RowLine {
    int code = 0, when = 0;  // code with the Held bits
    std::string id, sub;     // id: tab, a tabulator, row
};
inline bool rowLine(std::string_view line, RowLine& out) {
    while (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty() || line[0] == '#') return false;
    const std::vector<std::string_view> f = textcore::cells(line, '\t');
    if (f.size() < 5) return false;
    const int code = std::atoi(std::string(f[0]).c_str()), held = std::atoi(std::string(f[1]).c_str()) & 7;
    if (code < 8 || code > 255) return false;
    const bool mod = f[3].substr(0, kOfMod.size()) == kOfMod;
    const std::string row(f[4]), sub = f.size() > 5 ? std::string(f[5]) : std::string();
    out.code = code | held << 12, out.when = std::clamp(std::atoi(std::string(f[2]).c_str()), 0, 2);
    out.id = std::string(f[3]) + '\t' + (mod ? row : rowToday(row)), out.sub = mod || sub.empty() ? sub : rowToday(sub);
    return true;
}
inline bool isLineOf(const RowLine& l, const Func& f) {
    if (f.from != ROW || l.id != f.id) return false;
    return f.mod.empty() ? l.sub == f.sub : l.sub.empty() || f.section.empty() || l.sub == f.section;  // the heading of a mod's page is not always known
}
inline Func rowFunc(const std::string& tab, const std::string& row, const std::string& sub) {
    Func f;
    f.from = ROW, f.tab = tab, f.name = row, f.sub = sub, f.id = tab + '\t' + row;
    return f;
}
// The rows of the menu as its source has them.
inline void addMenuRows(Model& m) {
    for (const vhrows::Row& r : vhrows::kRows) {
        Func f = rowFunc(r.tab, r.row, r.part);
        f.section = r.section, f.tag = r.asks ? ASKS : r.lab ? LAB : PLAIN;
        if (r.asks) f.locked = kAsksWhy;
        m.all.push_back(std::move(f));
    }
}
// The keys the player has given to rows. One whose row is not in the list is shown all the same: it can be changed and taken off.
inline void addRowKeys(Model& m, std::string_view text) {
    for (const std::string_view line : textcore::cells(text, '\n')) {
        RowLine l;
        if (!rowLine(line, l)) continue;
        Func* mine = nullptr;
        for (Func& f : m.all) if (!mine && isLineOf(l, f)) mine = &f;
        if (!mine) {
            const size_t cut = l.id.find('\t');
            Func f = rowFunc(l.id.substr(0, cut), l.id.substr(cut + 1), l.sub);
            if (f.tab.rfind(kOfMod, 0) == 0) f.mod = f.tab.substr(kOfMod.size()), f.section = std::exchange(f.sub, {});
            m.all.push_back(std::move(f)), mine = &m.all.back();
        }
        if (!mine->has(l.code)) mine->keys.push_back(l.code);
        mine->was = mine->keys;
    }
}
inline size_t rowKeys(const Model& m) {
    size_t n = 0;
    for (const Func& f : m.all) if (f.from == ROW) n += f.keys.size();
    return n;
}
// VINCO_RowKeys.ini with the keys that were changed. Every other line stays as it stands there, also one nobody understands; a key that takes the
// place of another one keeps when it works.
inline std::string rowFileWith(const std::string& text, const Model& m) {
    std::vector<std::string> lines;
    for (const std::string_view line : textcore::cells(text, '\n')) lines.emplace_back(line);
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    if (lines.empty()) lines.push_back("# VINCO row keys: virtual key, modifiers (1 Ctrl, 2 Alt, 4 Shift), when (0 always, 1 on foot, 2 in a vehicle), page or tab, row, control");
    for (const Func& f : m.all) {
        if (f.from != ROW || !f.changed() || f.locked) continue;
        std::vector<int> want = f.keys;
        std::vector<size_t> spare;
        const auto written = [&](int code, int when) {
            const std::string sub = f.mod.empty() ? f.sub : f.section;
            return std::to_string(plainKey(code)) + "\t" + std::to_string(code >> 12) + "\t" + std::to_string(when) + "\t" + f.id + "\t" + sub;
        };
        for (size_t i = 0; i < lines.size(); ++i) {
            RowLine l;
            if (!rowLine(lines[i], l) || !isLineOf(l, f)) continue;
            if (const auto it = std::find(want.begin(), want.end(), l.code); it != want.end()) want.erase(it);
            else spare.push_back(i);
        }
        std::vector<size_t> gone;
        for (const size_t i : spare) {
            if (want.empty()) { gone.push_back(i); continue; }
            RowLine l;
            rowLine(lines[i], l);
            const bool cr = lines[i].back() == '\r';
            lines[i] = written(want.front(), l.when) + (cr ? "\r" : ""), want.erase(want.begin());
        }
        for (size_t i = gone.size(); i-- > 0;) lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(gone[i]));
        for (const int code : want) lines.push_back(written(code, 0));
    }
    std::string out;
    for (const std::string& line : lines) out += line + "\n";
    return out;
}

// ---- the game's keys --------------------------------------------------------------------------------------------------------------
struct Action {
    const char* word;     // as the files have it, small and without blanks and lines
    const char* name;     // what it does
    const char* vodka;    // VODKA's own keys, as the file has them that it makes itself
};
// What each button of the pad does is VODKA's own description of it, in other words; which key it has there stands in its first file.
inline constexpr Action gameActions[] = {
    {"moveup", "Forwards, accelerate", "W"}, {"movedown", "Backwards, brake", "S"}, {"moveleft", "To the left", "A"}, {"moveright", "To the right", "D"},
    {"a", "Sprint, confirm", "Shift, Enter"}, {"b", "Reload, cancel", "R, Backspace"}, {"x", "Jump, climb, strike", "Space, X"}, {"y", "Get in and out", "F"},
    {"rt", "Shoot", "Mouse1"}, {"lt", "Aim", "Mouse2"}, {"ls", "Crouch", "Ctrl"}, {"rs", "Look behind you", "C, Mouse3"},
    {"lb", "Weapon wheel", "Tab"}, {"rb", "Take cover", "Q, Mouse5"}, {"focus", "Focus", "CapsLock, Mouse4"}, {"sprint", "Sprint by itself", "none"},
    {"switchshoulder", "Change the shoulder", "X"}, {"dive", "Throw yourself down", "Ctrl"}, {"quickthrow", "Throw, set off", "G"},
    {"menu", "Pause menu", "Esc"}, {"view", "Map", "V"}, {"dpadup", "Phone", "Up"}, {"dpaddown", "Quick choice", "Down"},
    {"dpadleft", "Radio, vehicle menu", "Left"}, {"dpadright", "Interact, partner", "E, Right"},
    {"horn", "Horn", "N"}, {"handbrake", "Handbrake", "Space"}, {"headlights", "Headlights", "H"}, {"vehicleaim", "Aim from the car", "Mouse2"},
    {"carnitro", "Nitro in the car", ""},
    {"aircraftyawleft", "Aircraft: turn left", "Q"}, {"aircraftyawright", "Aircraft: turn right", "E"}, {"aircraftpitchforward", "Aircraft: nose down", "Shift"},
    {"aircraftpitchback", "Aircraft: nose up", "Ctrl"}, {"aircraftgear", "Aircraft: landing gear", "G"},
    {"rightstickmouse", "Mouse as the right stick", "Alt"}, {"lookup", "Right stick up", "I"}, {"lookdown", "Right stick down", "K"}, {"lookleft", "Right stick left", "J"},
    {"lookright", "Right stick right", "L"},
};
inline const Action* actionOf(std::string_view word) {
    std::string plain;
    for (const char c : vhkeywords::plain(word)) if (c != '_') plain += c;
    for (const Action& a : gameActions)
        if (plain == a.word) return &a;
    return nullptr;
}
// The words for keys the layers take. LARP: only those that stood in a file Larp has really loaded; VODKA: those of its own first file and of a file
// it has loaded. The letters and the digits count for both.
struct KeyWord { int code; const char* word; bool larp; };
inline constexpr KeyWord writtenWords[] = {
    {0x20, "Space", true}, {0x0D, "Enter", true}, {0x11, "Ctrl", true}, {0x10, "Shift", true}, {0x09, "Tab", true}, {0x12, "Alt", true}, {0x14, "CapsLock", true}, {0x26, "Up", true},
    {0x05, "Mouse4", true}, {0x06, "Mouse5", true}, {0x1B, "Esc", false}, {0x08, "Backspace", false}, {0x28, "Down", false}, {0x25, "Left", false}, {0x27, "Right", false},
    {0x01, "Mouse1", false}, {0x02, "Mouse2", false}, {0x04, "Mouse3", false}};
// The word that is written for a key; empty: nobody knows whether the layer takes it.
inline std::string wordFor(const Model& m, int code) {
    if (m.layer != VODKA && m.layer != LARP) return {};
    if (const auto it = m.spelled.find(code); it != m.spelled.end()) return it->second;
    if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) return std::string(1, static_cast<char>(code));
    for (const KeyWord& w : writtenWords)
        if (w.code == code && (w.larp || m.layer == VODKA)) return w.word;
    return {};
}
// The key a word of such a file means; 0: not known.
inline int codeOfWord(std::string_view word) {
    const std::string plain = vhkeywords::plain(word);
    for (const KeyWord& w : writtenWords)
        if (plain == vhkeywords::plain(w.word)) return w.code;
    return vhkeywords::codeOf(plain);
}
struct Bound {
    std::string word;                 // the action as the file writes it
    const Action* action = nullptr;
    std::vector<int> codes;
    std::vector<std::string> words;
    bool clear = true;                // every word of it is known
    bool twice = false;               // the file has the action on more than one line
};
// The lines of a key file whose action is one we know; all others (settings, remarks, functions of a layer we never saw) are not touched and not
// shown. Empty for a text that is no such file.
inline std::vector<Bound> boundIn(std::string_view text) {
    std::vector<Bound> out;
    if (text.find('\0') != std::string_view::npos) return out;  // two bytes a letter: no layer we know writes that
    for (const std::string_view line : textcore::cells(text, '\n')) {
        vhkeywords::Line l;
        if (!vhkeywords::lineOf(line, l)) continue;
        Bound b;
        b.action = actionOf(l.action);
        if (!b.action) continue;
        b.word = l.action;
        for (const std::string_view cell : textcore::cells(l.keys, ',')) {
            std::string_view word = cell;
            while (!word.empty() && static_cast<unsigned char>(word.front()) <= ' ') word.remove_prefix(1);
            while (!word.empty() && static_cast<unsigned char>(word.back()) <= ' ') word.remove_suffix(1);
            if (word.empty() || vhkeywords::plain(word) == "none") continue;
            const int code = codeOfWord(word);
            if (!code) { b.clear = false; continue; }
            if (std::find(b.codes.begin(), b.codes.end(), code) != b.codes.end()) continue;
            b.codes.push_back(code), b.words.emplace_back(word);
        }
        bool again = false;
        for (Bound& o : out)
            if (o.action == b.action) o.twice = again = true;
        if (!again) out.push_back(std::move(b));
    }
    return out;
}
inline void addGame(Model& m, std::string_view text, int layer, const std::string& layerName) {
    m.layer = layer, m.layerName = layerName;
    std::vector<Bound> lines = boundIn(text);
    if (lines.empty()) return void(m.layer = NO_FILE);
    if (layer != OTHER)
        for (const Bound& b : lines)
            for (size_t i = 0; b.clear && i < b.codes.size(); ++i) m.spelled.emplace(b.codes[i], b.words[i]);
    for (const Action& a : gameActions)  // in the order a player looks for them, not in that of the file
        for (const Bound& b : lines) {
            if (b.action != &a) continue;
            Func f;
            f.from = GAME, f.id = b.word, f.name = a.name, f.keys = f.was = f.factory = b.codes;
            if (layer == VODKA) {
                f.factory.clear();
                for (const std::string_view w : textcore::cells(std::string_view(a.vodka), ','))
                    if (const int code = codeOfWord(w)) f.factory.push_back(code);
            }
            f.empties = layer == VODKA;  // "none" is a word of VODKA's; whether Larp takes it is not known
            f.locked = layer == OTHER ? "Only shown: how this layer writes its keys has not been looked at yet." : b.twice ? "It stands twice in the layer's file, so it is only shown." :
                       !b.clear       ? "Its line in the layer's file has a word we do not know, so it is only shown." : nullptr;
            m.all.push_back(std::move(f));
        }
}
// The file with other keys for one action: only what stands between the "=" and a remark changes. False: nothing was done.
inline bool gameFileWith(std::string& text, const Model& m, const Func& f) {
    std::string list;
    for (const int code : f.keys) {
        const std::string word = wordFor(m, code);
        if (word.empty()) return false;
        list += (list.empty() ? "" : ", ") + word;
    }
    if (list.empty()) {
        if (!f.empties) return false;
        list = "none";
    }
    const std::vector<Bound> now = boundIn(text);
    const auto it = std::find_if(now.begin(), now.end(), [&](const Bound& b) { return b.word == f.id; });
    if (it == now.end() || it->twice || !it->clear) return false;
    for (size_t from = 0; from < text.size();) {
        const size_t end = std::min(text.find('\n', from), text.size());
        vhkeywords::Line l;
        const std::string_view line = std::string_view(text).substr(from, end - from);
        if (vhkeywords::lineOf(line, l) && l.action == f.id) {
            size_t a = text.find('=', from) + 1, b = std::min(text.find_first_of(";#", from), end);
            while (a < b && (text[a] == ' ' || text[a] == '\t')) ++a;
            while (b > a && static_cast<unsigned char>(text[b - 1]) <= ' ') --b;
            text.replace(a, b - a, list);
            return true;
        }
        from = end + 1;
    }
    return false;
}

// ---- the mods' keys: their source, read and not run -------------------------------------------------------------------------------
struct Found {
    std::string id, name, key;  // key: "NUMPAD9", empty for none
    bool known = true;          // false: the mod works its key out in a way that cannot be read
    bool fixed = false;         // vh.hotkey: no row, so nobody can change it
    bool plain = false;         // a switch, a value or a button: a row without a key of its own
    std::string heading;        // of its page, when that can be read
};
namespace lua {
// The next place that is neither inside a text nor inside a remark: AT is moved over them.
inline bool skip(std::string_view t, size_t& at) {
    const auto longText = [&](size_t open) {  // [[ or [==[ : where it ends, 0 when it is none
        size_t level = open + 1;
        while (level < t.size() && t[level] == '=') ++level;
        if (open >= t.size() || t[open] != '[' || level >= t.size() || t[level] != '[') return size_t{0};
        const size_t end = t.find("]" + std::string(level - open - 1, '=') + "]", level + 1);
        return end == std::string_view::npos ? t.size() : end + (level - open + 1);
    };
    if (t[at] == '-' && at + 1 < t.size() && t[at + 1] == '-') {
        if (const size_t end = longText(at + 2)) return at = end, true;
        return at = std::min(t.find('\n', at), t.size()), true;
    }
    if (t[at] == '"' || t[at] == '\'') {
        const char q = t[at++];
        while (at < t.size() && t[at] != q && t[at] != '\n') at += t[at] == '\\' ? 2 : 1;
        return at = std::min(at + 1, t.size()), true;
    }
    if (t[at] == '[')
        if (const size_t end = longText(at)) return at = end, true;
    return false;
}
inline std::string_view trimmed(std::string_view s) {
    while (!s.empty() && static_cast<unsigned char>(s.front()) <= ' ') s.remove_prefix(1);
    while (!s.empty() && static_cast<unsigned char>(s.back()) <= ' ') s.remove_suffix(1);
    return s;
}
// The arguments of a call, from behind its bracket on; MOST at most. The last one may be cut: it is a function, nobody asks for it.
inline std::vector<std::string_view> arguments(std::string_view t, size_t at, size_t most) {
    std::vector<std::string_view> out;
    int depth = 0;
    for (size_t from = at; at < t.size() && out.size() < most;) {
        const char c = t[at];
        if (skip(t, at)) continue;
        if (c == '(' || c == '{' || c == '[') ++depth;
        if (c == ')' || c == '}' || c == ']') {
            if (!depth) return out.push_back(trimmed(t.substr(from, at - from))), out;
            --depth;
        }
        if (c == ',' && !depth) out.push_back(trimmed(t.substr(from, at - from))), from = at + 1;
        ++at;
    }
    return out;
}
inline bool literal(std::string_view s, std::string& out) {  // "text" alone, without anything around it
    size_t at = 0;
    if (s.size() < 2 || (s[0] != '"' && s[0] != '\'') || !skip(s, at) || at != s.size()) return false;
    out.clear();
    for (size_t i = 1; i + 1 < s.size(); ++i) out += s[i] == '\\' && i + 2 < s.size() ? s[++i] : s[i];
    return true;
}
// What a key is when nothing was chosen: a text, nil, `x or "KEY"`, or a name that was given one of these above.
inline bool keyWord(std::string_view all, std::string_view s, std::string& out, int deep = 0) {
    out.clear();
    if (s == "nil") return true;
    if (literal(s, out)) return true;
    if (const size_t tail = s.rfind(" or "); tail != std::string_view::npos && literal(trimmed(s.substr(tail + 4)), out)) return true;
    if (deep || s.empty() || s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string_view::npos) return false;
    const std::string made = "local " + std::string(s) + " = ";
    const size_t at = all.find(made);
    if (at == std::string_view::npos) return false;
    const size_t from = at + made.size();
    return keyWord(all, trimmed(all.substr(from, all.find('\n', from) - from)), out, deep + 1);
}
}  // namespace lua
inline bool isWord(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
// Which variable holds which page: `local page, list = vh.page("Inventory"), vh.page("My things")`. One that gets a second page later stands here
// twice: from there on it is that one.
struct PageAt { std::string name, heading; size_t at; };
inline std::string headingAt(const std::vector<PageAt>& pages, std::string_view name, size_t at) {  // "": it cannot be told
    const PageAt *before = nullptr, *any = nullptr;
    int of = 0;
    for (const PageAt& p : pages)
        if (p.name == name) any = &p, ++of, before = p.at < at ? &p : before;
    return before ? before->heading : of == 1 ? any->heading : std::string();
}
inline std::vector<PageAt> pagesIn(std::string_view text) {
    std::vector<PageAt> out;
    constexpr std::string_view call = "vh.page(";
    for (size_t at = text.find(call); at != std::string_view::npos; at = text.find(call, at + 1)) {
        const size_t begins = text.rfind('\n', at) + 1;  // npos + 1 is 0
        std::string_view line = text.substr(begins, at - begins);
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        size_t place = 0;
        for (size_t i = line.find(call); i != std::string_view::npos; i = line.find(call, i + 1)) ++place;
        std::string_view names = lua::trimmed(line.substr(0, eq));
        if (names.substr(0, 6) == "local ") names.remove_prefix(6);
        const std::vector<std::string_view> all = textcore::cells(names, ',');
        if (place >= all.size()) continue;
        std::string name(lua::trimmed(all[place])), heading;
        name.erase(0, name.find_last_of(" ;") + 1);
        const std::vector<std::string_view> a = lua::arguments(text, at + call.size(), 1);
        if (a.empty() || !lua::literal(a[0], heading)) heading.clear();
        out.push_back({std::move(name), std::move(heading), at});
    }
    return out;
}
// The key rows of a mod and its fixed keys; ALL: its switches, values and buttons as well, those whose name stands there as a text.
// The names in `page:settings({{id = "x", label = "Name", ...}, ...})`, the table right there or in a variable that got it. AT: behind the bracket.
inline std::vector<std::string> settingsIn(std::string_view text, size_t at) {
    std::vector<std::string> out;
    const std::vector<std::string_view> a = lua::arguments(text, at, 1);
    if (a.empty()) return out;
    size_t table = std::string_view::npos;
    if (a[0][0] == '{') table = static_cast<size_t>(a[0].data() - text.data()) + 1;
    else if (std::all_of(a[0].begin(), a[0].end(), isWord))
        for (const std::string& made : {std::string(a[0]) + " = {", std::string(a[0]) + "={"})
            for (size_t i = text.find(made); i != std::string_view::npos && table == std::string_view::npos; i = text.find(made, i + 1))
                if (!i || (!isWord(text[i - 1]) && text[i - 1] != '.')) table = i + made.size();
    if (table == std::string_view::npos) return out;
    for (const std::string_view entry : lua::arguments(text, table, 200)) {
        if (entry.empty() || entry[0] != '{') continue;
        for (const std::string_view field : lua::arguments(entry, 1, 40)) {
            const size_t eq = field.find('=');
            std::string name;
            if (eq == std::string_view::npos || lua::trimmed(field.substr(0, eq)) != "label") continue;
            if (lua::literal(lua::trimmed(field.substr(eq + 1)), name) && !name.empty() && field.find('\\') == std::string_view::npos) out.push_back(std::move(name));
        }
    }
    return out;
}
inline std::vector<Found> keysIn(std::string_view text, bool all = false) {
    std::vector<Found> out;
    const std::vector<PageAt> pages = all ? pagesIn(text) : std::vector<PageAt>();
    std::set<std::string> seen;
    for (size_t at = 0; at < text.size();) {
        if (lua::skip(text, at)) continue;
        const char c = text[at];
        const bool hot = c == 'v' && text.compare(at, 10, "vh.hotkey(") == 0, row = c == ':' && text.compare(at, 5, ":key(") == 0;
        size_t plain = 0;
        if (all && c == ':')
            for (const std::string_view word : {":action(", ":toggle(", ":choice(", ":slider("})
                if (text.compare(at, word.size(), word) == 0) plain = word.size();
        const bool sheet = all && c == ':' && text.compare(at, 10, ":settings(") == 0;
        if (!row && !hot && !plain && !sheet) { ++at; continue; }
        size_t from = at;
        while (from && isWord(text[from - 1])) --from;
        const std::string heading = headingAt(pages, text.substr(from, at - from), at);
        if ((plain || sheet) && heading.empty() && pages.size() != 1) { at += 5; continue; }  // without its page it could be the row of another one that is called the same
        at += plain ? plain : row ? 5 : 10;
        if (sheet) {
            std::vector<std::string> names = settingsIn(text, at);
            if (!names.empty()) names.push_back("Back to the defaults");  // the host puts it under them
            for (std::string& name : names) {
                Found s;
                s.id = s.name = std::move(name), s.plain = true;
                s.heading = heading;
                if (seen.insert("p" + s.id + "\t" + s.heading).second) out.push_back(std::move(s));
            }
            continue;
        }
        const std::vector<std::string_view> a = lua::arguments(text, at, 3);
        Found f;
        f.heading = heading;
        if (plain) {
            if (a.size() < 2 || !lua::literal(a[0], f.name) || f.name.empty() || a[0].find('\\') != std::string_view::npos) continue;  // a name that is worked out
            f.id = f.name, f.plain = true;
        } else if (hot) {
            if (a.size() < 2 || !lua::literal(a[0], f.key) || a[1] == "nil") continue;
            f.id = f.name = f.key, f.fixed = true;
        } else {
            if (a.size() < 3 || !lua::literal(a[0], f.id)) continue;  // a row whose name is worked out: the menu shows it, we cannot
            if (!lua::literal(a[1], f.name)) f.name = f.id;
            f.known = lua::keyWord(text, a[2], f.key);
        }
        if (seen.insert((f.plain ? "p" : f.fixed ? "h" : "k") + f.id + (f.plain ? "\t" + f.heading : std::string())).second) out.push_back(std::move(f));
    }
    return out;
}
// The parts of a bundle: {id = "needs", name = "Needs", on = false, ... in its PARTS.
inline std::vector<Part> partsIn(std::string_view text) {
    std::vector<Part> out;
    const size_t from = text.find("PARTS = {");
    if (from == std::string_view::npos) return out;
    const std::string_view list = text.substr(from, text.find("\n}", from) - from);
    const auto after = [](std::string_view s, std::string_view lead) { const size_t at = s.find(lead); return at == std::string_view::npos ? std::string_view() : s.substr(at + lead.size()); };
    for (size_t at = list.find("{id = \""); at != std::string_view::npos;) {
        const size_t next = list.find("{id = \"", at + 1);
        const std::string_view one = list.substr(at, next == std::string_view::npos ? next : next - at);
        Part p;
        const std::string_view id = after(one, "{id = \""), name = after(one, "name = \"");
        p.id = std::string(id.substr(0, id.find('"'))), p.name = std::string(name.substr(0, name.find('"')));
        p.on = after(one, " on = ").substr(0, 4) == "true";
        if (!p.id.empty()) out.push_back(std::move(p));
        at = next;
    }
    return out;
}
// Better Life keeps the rows it had first under their own name, the later ones under "<part>.<row>": its table OLD_KEYS. False: it has none.
inline bool oldRowsIn(std::string_view text, std::set<std::string>& out) {
    const size_t made = text.find("local OLD_KEYS"), from = made == std::string_view::npos ? made : text.find("pairs({", made);
    const size_t end = from == std::string_view::npos ? from : text.find("})", from);
    if (end == std::string_view::npos) return false;
    std::string part;
    for (size_t at = from + 7; at < end;) {
        const size_t eq = text.find(" = \"", at);
        if (eq >= end) break;
        std::string_view id = text.substr(at, eq - at);
        while (!id.empty() && !((id.front() | 32) >= 'a' && (id.front() | 32) <= 'z')) id.remove_prefix(1);
        while (!id.empty() && (id.back() == ']' || id.back() == '"')) id.remove_suffix(1);
        const size_t close = text.find('"', eq + 4);
        if (close >= end) return false;
        for (const std::string_view row : textcore::cells(text.substr(eq + 4, close - eq - 4), ' '))
            if (!row.empty()) out.insert(std::string(id) + "." + std::string(row));
        at = close + 1;
    }
    return !out.empty();
}
struct ModSource {  // one mod as it lies on the disk
    std::string folder, main, store;
    std::vector<std::pair<std::string, std::string>> parts;  // id, source
};
inline void addMod(Model& m, const ModSource& s, bool rows = true) {  // ROWS: also its switches, values and buttons
    std::vector<vhsave::Part> kept;
    const bool readable = vhsave::partsOf(s.store, kept);
    const auto stored = [&](const std::string& key) -> const std::string* {
        for (const vhsave::Part& p : kept) if (p.key == key) return &p.value;
        return nullptr;
    };
    std::vector<Part> parts = partsIn(s.main);
    for (Part& p : parts)
        if (const std::string* const v = stored("on." + p.id)) p.on = *v == "true" ? true : *v == "false" ? false : p.on;
    std::set<std::string> old;
    const bool rule = oldRowsIn(s.main, old);
    const auto add = [&](const std::string& text, const Part* part) {
        std::vector<Func> plain;
        for (const Found& k : keysIn(text, rows)) {
            if (k.plain) {
                if (part && k.heading.empty()) continue;  // the other parts have pages, too
                Func f = rowFunc(std::string(kOfMod) + s.folder, k.name, {});
                f.mod = s.folder, f.section = k.heading;
                if (part) f.part = part->id, f.partName = part->name;
                plain.push_back(std::move(f));
                continue;
            }
            Func f;
            f.from = MOD, f.mod = s.folder, f.name = k.name, f.bundled = !parts.empty();
            f.id = part && !old.count(part->id + "." + k.id) ? part->id + "." + k.id : k.id;
            if (part) f.part = part->id, f.partName = part->name;
            const int own = vhkeyname::codeOf(k.key);
            if (!k.known) f.factory = {kUnknownKey};
            else if (own) f.factory = {own};
            f.was = f.factory;
            if (const std::string* const v = stored("key." + f.id); v && !k.fixed && !v->empty() && v->size() <= 3 && v->find_first_not_of("0123456789") == std::string::npos && std::stoi(*v) <= 255) {
                f.was.clear();
                if (const int code = std::stoi(*v)) f.was = {code};
            }
            f.keys = f.was;
            f.locked = k.fixed ? "The mod sets this key itself." : !readable ? "The mod's own file cannot be read, so it is only shown." :
                       part && !rule ? "The bundle keeps its keys in a way we do not know, so it is only shown." : nullptr;
            m.all.push_back(std::move(f));
        }
        std::vector<std::string> sections;  // page by page, as the player sees them
        for (const Func& f : plain) if (std::find(sections.begin(), sections.end(), f.section) == sections.end()) sections.push_back(f.section);
        for (const std::string& section : sections)
            for (Func& f : plain) if (f.section == section) m.all.push_back(f);
    };
    add(s.main, nullptr);
    for (const auto& [id, text] : s.parts)
        for (const Part& p : parts)
            if (p.id == id) add(text, &p);
    if (!parts.empty()) m.parts[s.folder] = std::move(parts);
}
// The mod's store with the keys that were changed; everything else in it stays as it stands there. False: that text is no store.
inline bool storeWith(std::string& text, const Model& m, const std::string& folder) {
    std::vector<vhsave::Part> parts;
    if (!vhsave::partsOf(text, parts)) return false;
    for (const Func& f : m.all) {
        if (f.from != MOD || f.mod != folder || !f.changed() || f.locked) continue;
        const std::string key = "key." + f.id;
        const auto it = std::find_if(parts.begin(), parts.end(), [&](const vhsave::Part& p) { return p.key == key; });
        const bool own = f.keys == f.factory;  // the mod's own key: no entry at all, so a later version may bring another one
        if (own && it != parts.end()) parts.erase(it);
        if (own) continue;
        const std::string value = std::to_string(f.keys.empty() ? 0 : f.keys[0]);
        if (it != parts.end()) it->value = value;
        else parts.push_back({key, value});
    }
    text = "{";
    for (const vhsave::Part& p : parts) text += (text.size() > 1 ? ",\"" : "\"") + p.key + "\":" + p.value;
    text += "}";
    return true;
}

// ---- what a key may be ------------------------------------------------------------------------------------------------------------
// Why this function cannot have this key at all, or null. Whoever has it already is no reason: that is asked (see Clash).
inline const char* refusal(const Model& m, const Func& f, int whole) {
    using namespace vhmenukeys;
    if (f.locked) return f.locked;
    const int code = plainKey(whole);
    if (code == 0x100 || code == 0x101) return "the wheel cannot be given a function";
    if (code <= 0 || code > 254 || (code != whole && f.from != ROW)) return "it is no key";
    if (code == 0xA5) return "it counts as Ctrl and Alt at once";
    if (code == VK_LWIN || code == VK_RWIN || code == VK_SNAPSHOT) return "Windows needs it";
    if (f.from == GAME) {
        if (code == VK_F4) return "it opens the menu";
        return wordFor(m, code).empty() ? "it is not known whether the game's layer understands this key" : nullptr;
    }
    if (f.from == MENU && f.opens && code == VK_F4) return nullptr;
    if (const char* const why = keptFrom(code)) return why;
    if (f.from == MENU) {
        if (code == VK_LBUTTON || code == VK_RBUTTON || code == VK_MBUTTON) return "it is the menu's mouse";
        if (builtIn(code) != actNone) return "it is already a menu key";
    } else if (code == VK_LBUTTON || code == VK_RBUTTON || code == VK_MBUTTON || code == VK_ESCAPE || code == VK_RETURN) {
        return "the game needs it";
    }
    if (f.from == ROW) {  // the same as in the running menu (vhkeys::refusal)
        if (code == VK_XBUTTON1 || code == VK_XBUTTON2) return "a row of the menu cannot be on a button of the mouse";
        if (code == VK_SHIFT || code == VK_CONTROL || code == VK_MENU) return "it is only held down together with another key";
        if (code == VK_TAB && (whole & WITH_ALT)) return "Windows needs it";
    }
    return nullptr;
}
// Is there room for the key of one row more? Asked before the player looks for a key.
inline const char* noRoom(const Model& m, const Func& f) {
    static_assert(vhmenukeys::kMostRowKeys == 64, "the text says 64");
    return f.from == ROW && f.keys.empty() && rowKeys(m) >= vhmenukeys::kMostRowKeys ? "64 rows have a key, and that is the most: take one off first." : nullptr;
}
// Do the two get in each other's way on one key? The menu's keys only count while it is open, but the one that opens it.
inline bool clash(const Func& a, const Func& b) {
    if (a.from == MENU && b.from == MENU) return true;
    if (a.from == MENU) return a.opens;
    if (b.from == MENU) return b.opens;
    return true;
}
// A row knows Ctrl + K from K. For everybody else K was pressed both times.
inline bool sameKey(const Func& a, int ka, const Func& b, int kb) { return a.from == ROW && b.from == ROW ? ka == kb : ka > 0 && plainKey(ka) == plainKey(kb); }
inline bool onKeyOf(const Func& me, int code, const Func& o) {  // does O have the key CODE that ME has or is to get?
    return std::any_of(o.keys.begin(), o.keys.end(), [&](int k) { return k > 0 && sameKey(me, code, o, k); });
}
// May both have it? The game and a mod or a row: yes, both do their part. Two mods: the menu calls both. Two rows: only one would work.
inline bool mayShare(const Func& a, const Func& b) {
    if (a.from == MENU && b.from == MENU) return false;
    if (a.from == ROW || b.from == ROW) return a.from == GAME || b.from == GAME || a.from == MOD || b.from == MOD;
    if (a.from == MOD && b.from == MOD) return a.mod != b.mod || (a.bundled && b.bundled);
    return a.from == GAME || b.from == GAME;
}
inline std::vector<int> holders(const Model& m, int f, int code) {  // who else has the key, as numbers in Model::all
    std::vector<int> out;
    const Func& me = m.all[static_cast<size_t>(f)];
    for (int i = 0; i < static_cast<int>(m.all.size()); ++i)
        if (const Func& o = m.all[static_cast<size_t>(i)]; i != f && o.on && !o.keys.empty() && onKeyOf(me, code, o) && clash(me, o)) out.push_back(i);
    return out;
}

// ---- a change ---------------------------------------------------------------------------------------------------------------------
constexpr size_t kMostKeys = 3;  // of one function of the game
struct Change {
    int func = -1;
    std::vector<int> keys;       // what the function shall have
    int gives = 0;               // the key it lets go for it, for whoever had the new one; 0: none
    std::vector<int> others;     // who has one of them already
    bool swap = false, share = false;  // what can be offered
};
// The change that puts CODE into the function's place SLOT (behind the last one: one key more); 0 takes the key there away.
inline Change changeTo(const Model& m, int func, int slot, int code) {
    const Func& f = m.all[static_cast<size_t>(func)];
    Change c;
    c.func = func, c.keys = f.keys;
    const auto at = static_cast<size_t>(std::max(0, slot));
    const bool there = at < c.keys.size();
    if (there) c.gives = std::max(0, c.keys[at]);
    if (!code) {
        if (there) c.keys.erase(c.keys.begin() + static_cast<std::ptrdiff_t>(at));
        return c.gives = 0, c;
    }
    if (f.has(code)) return c.keys = f.keys, c;  // it has it already
    if (there) c.keys[at] = code;
    else c.keys.push_back(code);
    return c;
}
inline Change changeBack(const Model& m, int func) {  // to the factory's keys
    Change c;
    c.func = func, c.keys = m.all[static_cast<size_t>(func)].factory;
    return c;
}
// Fills in who is in the way, and what can be done about it. True: somebody is.
inline bool look(const Model& m, Change& c) {
    const Func& f = m.all[static_cast<size_t>(c.func)];
    c.others.clear(), c.swap = c.share = true;
    for (const int code : c.keys) {
        if (f.has(code)) continue;  // it had it before: nothing new
        for (const int i : holders(m, c.func, code)) {
            const Func& o = m.all[static_cast<size_t>(i)];
            if (std::find(c.others.begin(), c.others.end(), i) == c.others.end()) c.others.push_back(i);
            c.share = c.share && mayShare(f, o) && !(m.running && f.from == MOD && o.from == MOD);
            const bool takes = c.gives && !refusal(m, o, c.gives);
            c.swap = c.swap && !o.locked && (takes || o.empties || o.keys.size() > 1);
        }
    }
    return !c.others.empty();
}
inline void apply(Model& m, const Change& c, bool swap) {
    Func& f = m.all[static_cast<size_t>(c.func)];
    if (swap)
        for (const int i : c.others) {
            Func& o = m.all[static_cast<size_t>(i)];
            const bool takes = c.gives && !refusal(m, o, c.gives) && !o.has(c.gives);
            std::vector<int> left;
            bool given = false;
            for (const int k : o.keys) {
                const bool taken = std::any_of(c.keys.begin(), c.keys.end(), [&](int mine) { return !f.has(mine) && sameKey(f, mine, o, k); });
                if (!taken) left.push_back(k);
                else if (takes && !given) left.push_back(c.gives), given = true;
            }
            o.keys = std::move(left);
        }
    f.keys = c.keys;
}
inline int changes(const Model& m) {
    int n = 0;
    for (const Func& f : m.all) n += f.changed();
    return n;
}
inline void undo(Model& m) {
    for (Func& f : m.all) f.keys = f.was;
}
inline void allBack(Model& m) {  // only what can be seen: a mod that is off keeps its keys. Rows have no key of the factory: the player's stay
    for (Func& f : m.all)
        if (f.on && !f.locked && f.from != ROW) f.keys = f.factory;
}

}  // namespace vhkeyset
