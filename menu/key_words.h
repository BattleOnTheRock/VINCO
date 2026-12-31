// The key files of the compatibility layers name keys in words ("DpadUp = Up, 1", "Menu = Esc ; the pause"). One reader of
// these words and lines for everybody in the menu who looks into such a file: the phone guard and the phone's way back
// (menu.cpp, phone_look.inc), the map (map_probe.inc, game_bridge_core.h) and the pause key (esc_logic.h).
// The numbers are Windows' virtual key codes, written out: no Windows, no game. Tested by tests/keywordstest.cpp.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "key_names.h"
#include "text_core.h"

namespace vhkeywords {
inline std::string plain(std::string_view text) {  // small letters, no blanks: "Page Up" and "pageup" are one word
    std::string out;
    out.reserve(text.size());
    for (const char c : text)
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') out += c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
    return out;
}

// The names of keys are those of key_names.h; these are the other words the layers use for them, and the buttons of the mouse.
// Never shown, so there is no k in front: tools/lang_coverage.py wants translations for the texts of such tables.
struct Word {
    std::string_view name;
    int code;
};
inline constexpr Word layerWords[] = {
    {"esc", 0x1B}, {"backspace", 0x08}, {"spacebar", 0x20}, {"pause", 0x13}, {"break", 0x13}, {"ins", 0x2D}, {"del", 0x2E},
    {"pgup", 0x21}, {"pgdn", 0x22}, {"pgdown", 0x22},
    {"arrowleft", 0x25}, {"arrowup", 0x26}, {"arrowright", 0x27}, {"arrowdown", 0x28},
    {"leftarrow", 0x25}, {"uparrow", 0x26}, {"rightarrow", 0x27}, {"downarrow", 0x28},
    {"num0", 0x60}, {"num1", 0x61}, {"num2", 0x62}, {"num3", 0x63}, {"num4", 0x64}, {"num5", 0x65}, {"num6", 0x66}, {"num7", 0x67}, {"num8", 0x68}, {"num9", 0x69},
    {"mouse3", 0x04}, {"middlemouse", 0x04}, {"mousemiddle", 0x04}, {"mbutton", 0x04}, {"mmb", 0x04},
    {"mouse4", 0x05}, {"xbutton1", 0x05}, {"x1", 0x05}, {"mouse5", 0x06}, {"xbutton2", 0x06}, {"x2", 0x06}};
enum Mouse { WITH_MOUSE, KEYS_ONLY };  // KEYS_ONLY: for a caller who presses the key itself, a mouse button is none to him
// The key of one name; 0: not known, or a button of the mouse nobody wants.
inline int codeOf(std::string_view name, Mouse mouse = WITH_MOUSE) {
    const std::string word = plain(name);
    if (word.empty() || word.compare(0, 2, "0x") == 0) return 0;  // bare numbers of keys are for the mods' files only
    for (const Word& w : layerWords)
        if (word == w.name) return mouse == KEYS_ONLY && w.code <= 0x06 ? 0 : w.code;
    return vhkeyname::codeOf(word);
}

struct Named {
    int code = 0;
    std::string_view name;  // as it stands in the line, without the blanks around it
};
// The keys of "Up, 1", each once, in their order; names nobody knows are left out.
inline std::vector<Named> keysOf(std::string_view list, Mouse mouse = WITH_MOUSE) {
    std::vector<Named> out;
    for (const std::string_view name : textcore::cells(list, ',')) {
        const int code = codeOf(name, mouse);
        bool there = code == 0;
        for (const Named& k : out) there = there || k.code == code;
        if (there) continue;
        out.push_back({code, textcore::trimView(name, textcore::kBlanksAndTabs)});
    }
    return out;
}

// One line "Action = key, key ; remark". False: it is none. The action is plain, so "Dpad Up" and "dpadup" are one.
struct Line {
    std::string action;
    std::string_view keys;  // into the line that was handed in
};
inline bool lineOf(std::string_view text, Line& out) {
    if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);  // the first line of a file that an editor saved with this mark
    text = text.substr(0, text.find_first_of(";#"));
    const std::size_t equals = text.find('=');
    if (equals == std::string_view::npos) return false;
    out.action = plain(text.substr(0, equals)), out.keys = text.substr(equals + 1);
    return true;
}

// The actions of a whole key file that have this key, as the file writes them, in its order and each once. For whoever gives a key a
// second job (row_keys.inc): the layer presses its own button on that key as well.
inline std::vector<std::string> actionsOn(std::string_view file, int code) {
    std::vector<std::string> out;
    for (std::size_t from = 0; code && from < file.size();) {
        const std::size_t end = std::min(file.find('\n', from), file.size());
        std::string_view text = file.substr(from, end - from);
        from = end + 1;
        Line line;
        if (!lineOf(text, line)) continue;
        bool has = false;
        for (const Named& key : keysOf(line.keys)) has = has || key.code == code;
        if (!has) continue;
        if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);
        text = text.substr(0, text.find('='));
        while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
        if (!text.empty() && text.size() <= 40 && std::find(out.begin(), out.end(), text) == out.end()) out.emplace_back(text);
    }
    return out;
}

// ---- What a key does --------------------------------------------------------------------------------------------------------------
// A table of pairs, and the second keys of the player: one code for each action, 0 where none is set.
template <class Action> struct Pair {
    int code;
    Action action;
};
template <class Action, std::size_t N> constexpr Action actionOf(const Pair<Action> (&pairs)[N], int code, Action none) {
    for (const Pair<Action>& p : pairs)
        if (p.code == code) return p.action;
    return none;
}
template <class Action, std::size_t N> constexpr Action secondOf(const int (&codes)[N], int code, Action none) {
    for (std::size_t i = 0; code && i < N; ++i)  // code 0 is no key: it must not meet the places that are not set
        if (codes[i] == code) return static_cast<Action>(i);
    return none;
}
}  // namespace vhkeywords
