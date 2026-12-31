// The words for keys and the lines of a layer's key file (menu/key_words.h), a saved set (menu/gear_sets.h)
// a file of texts (loadFile in menu/lang.h), and the player's small files that are read once (menu/kept_file.h), with the lines of them
// that their reader does not take (menu/kept_lines.h) and a saved build of the weapon workshop (menu/weapon_builds.h).
//   keywordstest <empty folder> <source folder>
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../menu/esc_logic.h"
#include "../menu/game_bridge_core.h"
#include "../menu/gear_sets.h"
#include "../menu/kept_file.h"
#include "../menu/kept_lines.h"
#include "../menu/key_words.h"
#include "../menu/lang.h"
#include "../menu/weapon_builds.h"
#include "../menu/word_search.h"
#include "support/check.h"

namespace {
void words() {
    using namespace vhkeywords;
    const std::pair<const char*, int> known[] = {
        {"a", 'A'}, {"M", 'M'}, {"z", 'Z'}, {"0", '0'}, {"9", '9'}, {"Esc", VK_ESCAPE}, {"ESCAPE", VK_ESCAPE}, {"Tab", VK_TAB}, {"Enter", VK_RETURN}, {"return", VK_RETURN},
        {"Space", VK_SPACE}, {"Backspace", VK_BACK}, {"Pause", VK_PAUSE}, {"Up", VK_UP}, {"Down", VK_DOWN}, {"Left", VK_LEFT}, {"Right", VK_RIGHT}, {"Home", VK_HOME}, {"End", VK_END},
        {"PageUp", VK_PRIOR}, {" Page Up ", VK_PRIOR}, {"PgUp", VK_PRIOR}, {"page down", VK_NEXT}, {"PGDN", VK_NEXT}, {"Insert", VK_INSERT}, {"Ins", VK_INSERT}, {"Delete", VK_DELETE},
        {"del", VK_DELETE}, {"F1", VK_F1}, {"f10", VK_F10}, {"F13", VK_F13}, {"F24", VK_F24}, {"Num0", VK_NUMPAD0}, {"Num 9", VK_NUMPAD9}, {"Numpad5", VK_NUMPAD5}, {"NUMPAD 0", VK_NUMPAD0},
        {"multiply", VK_MULTIPLY}, {"add", VK_ADD}, {"subtract", VK_SUBTRACT}, {"decimal", VK_DECIMAL}, {"divide", VK_DIVIDE}, {"Mouse3", VK_MBUTTON}, {"mouse4", VK_XBUTTON1}, {"Mouse 5", VK_XBUTTON2}};
    std::string wrong;
    for (const auto& [name, code] : known)
        if (codeOf(name) != code) wrong += std::string(name) + " ";
    check("words: every kind of key, in any case and with blanks", wrong.empty(), wrong);
    wrong.clear();
    for (int c = 'A'; c <= 'Z'; ++c) if (codeOf(std::string(1, static_cast<char>(c))) != c || codeOf(std::string(1, static_cast<char>(c + 32))) != c) wrong += static_cast<char>(c);
    for (int i = 0; i < 10; ++i) if (codeOf(std::to_string(i)) != '0' + i || codeOf("num" + std::to_string(i)) != VK_NUMPAD0 + i || codeOf("numpad" + std::to_string(i)) != VK_NUMPAD0 + i) wrong += std::to_string(i) + " ";
    for (int i = 1; i <= 24; ++i) if (codeOf("F" + std::to_string(i)) != VK_F1 + i - 1) wrong += "F" + std::to_string(i) + " ";
    check("words: all letters, digits, function keys and the number pad twice", wrong.empty(), wrong);
    for (const char* name : {"", "   ", "none", "F0", "F25", "F1x", "numpad10", "num", "\xC3\xB6", "AB", "mouse1", "mouse2", "lmb", "Up Up", "0x41"}) check(std::string("words: \"") + name + "\" is none", codeOf(name) == 0);
    check("words: a caller without the mouse", codeOf("mouse4", KEYS_ONLY) == 0 && codeOf("mbutton", KEYS_ONLY) == 0 && codeOf("Backspace", KEYS_ONLY) == VK_BACK && codeOf("tab", KEYS_ONLY) == VK_TAB);
    bool range = true;
    for (const Word& w : layerWords) range = range && w.code > VK_CANCEL && w.code < 0xFF && plain(w.name) == w.name && !vhkeyname::codeOf(std::string(w.name));
    check("words: none is written twice, all of them plain", range);
}

void lines() {
    using namespace vhkeywords;
    Line line;
    check("line: action and keys", lineOf("Dpad Up = Up , 1", line) && line.action == "dpadup" && line.keys == " Up , 1");
    auto keys = keysOf(line.keys);
    check("keys: in their order, the names without blanks", keys.size() == 2 && keys[0].code == VK_UP && keys[0].name == "Up" && keys[1].code == '1' && keys[1].name == "1");
    check("line: a remark does not count", lineOf("Menu = P , Escape ; the pause = X\r", line) && line.keys == " P , Escape " && keysOf(line.keys).size() == 2);
    check("line: a line that is only a remark", !lineOf("#Menu = P", line) && !lineOf("; Menu = P", line));
    check("line: no line of this kind", !lineOf("", line) && !lineOf("[keys]", line) && !lineOf("nonsense", line));
    check("line: nothing behind the sign", lineOf("menu =", line) && line.action == "menu" && keysOf(line.keys).empty());
    check("line: the end of a Windows line", lineOf("menu = Tab\r", line) && keysOf(line.keys).size() == 1 && keysOf(line.keys)[0].code == VK_TAB);
    const std::string mark = "\xEF\xBB\xBF";  // some editors put it in front of a file
    check("line: the mark for UTF-8 in front of the first line", lineOf(mark + "DpadUp = Up", line) && line.action == "dpadup" && !lineOf(mark + "# Menu = P", line) && !lineOf(mark, line));
    std::istringstream pause(mark + "Menu = F1\r\nStart = P\r\n"), view(mark + "View = M\nBack = Tab\n");
    const auto bound = vhesclogic::pauseKeys(pause);
    check("line: the pause key in the first line of such a file", bound.from == "menu" && bound.keys == std::vector<int>{VK_F1}, bound.from);
    check("line: the map key in the first line of such a file", vhbridge::keyFor(view, {"view", "back"}) == 'M');
    keys = keysOf("Ctrl, C, R, Backspace, c,, nobody knows this");
    check("keys: unknown ones are left out, each key once", keys.size() == 3 && keys[0].code == 'C' && keys[1].code == 'R' && keys[2].code == VK_BACK);
    check("keys: none", keysOf("").empty() && keysOf("none").empty() && keysOf(" , ").empty() && keysOf("mouse5", KEYS_ONLY).empty() && keysOf("mouse5").size() == 1);
}

void actions() {  // as keyOf in menu.cpp puts it together
    using namespace vhkeywords;
    enum Does { NONE, OPEN, UP, SELECT, BACK, PAGE, ALT, COUNT };
    constexpr Pair<Does> built[] = {{VK_F4, OPEN}, {VK_NUMPAD8, UP}, {VK_NUMPAD0, BACK}}, numLockOff[] = {{VK_CLEAR, SELECT}, {VK_HOME, PAGE}, {VK_INSERT, BACK}, {VK_DELETE, ALT}};
    int second[COUNT] = {};
    const auto keyOf = [&](int vk) {
        if (const Does d = actionOf(built, vk, NONE)) return d;
        const Does own = secondOf(second, vk, NONE);
        return own != NONE ? own : actionOf(numLockOff, vk, NONE);
    };
    check("action: a built-in key", keyOf(VK_F4) == OPEN && keyOf(VK_NUMPAD8) == UP);
    check("action: the number pad without NumLock", keyOf(VK_CLEAR) == SELECT && keyOf(VK_HOME) == PAGE && keyOf(VK_INSERT) == BACK && keyOf(VK_DELETE) == ALT);
    check("action: code 0 meets no place that is not set", keyOf(0) == NONE);
    check("action: a key nobody has", keyOf('K') == NONE);
    second[UP] = VK_HOME, second[OPEN] = 'K', second[ALT] = VK_F4;
    check("action: a second key goes before the number pad's other codes", keyOf(VK_HOME) == UP && keyOf('K') == OPEN);
    check("action: and behind the built-in one", keyOf(VK_F4) == OPEN);
}

void sets() {
    vhgear::Set s;
    check("set: a whole line", vhgear::readSet("2|0123456789ABCDEF|0000000A:0000000B:0000000C 00000001:00000002:00000003 |B34B51F9 9ACF60DC \r", 5, s) && s.number == 2 &&
                                   s.model == 0x0123456789ABCDEFull && s.clothes.size() == 2 && s.clothes[0].item == 10 && s.clothes[0].pack == 11 && s.clothes[0].category == 12 &&
                                   s.clothes[1].category == 3 && s.weapons == std::vector<uint32_t>{0xB34B51F9u, 0x9ACF60DCu});
    check("set: without clothes or without weapons", vhgear::readSet("1|1||00000005", 5, s) && s.clothes.empty() && s.weapons.size() == 1 && vhgear::readSet("5|1|1:2:3|", 5, s) && s.weapons.empty());
    s.number = 77;
    for (const char* line : {"", "# 1|1||", "0|1||", "6|1||", "-1|1||", "99999999999|1||", "x|1||", "1|0||", "1|||", "1|xyz||", "1|11112222333344445||", "1|1|1:2|", "1|1|1:2:3:4|", "1|1|1:2:123456789|",
                             "1|1||123456789", "1|1||weapon", "1|1|", "1", "\r", "1 |1||"})
        check(std::string("set: \"") + line + "\" does not count", !vhgear::readSet(line, 5, s) && s.number == 77);

    // Whose look a piece was seen on: a part of its own, so sets of older versions stay readable, and none is lost for a fault in it.
    vhgear::Set out;
    out.number = 3, out.model = 0xABCDEF0123456789ull, out.clothes = {{10, 0, 12, 0x2E713F3A837DDE71ull}, {0xB34B51F9u, 7, 3, 0}}, out.weapons = {5, 6};
    const std::string line = vhgear::writeSet(out);
    check("set: as it is written", line == "3|ABCDEF0123456789|0000000A:00000000:0000000C B34B51F9:00000007:00000003 |00000005 00000006 |0000000A:2E713F3A837DDE71 ", line);
    check("set: and read again", vhgear::readSet(line, 5, s) && s.number == 3 && s.model == out.model && s.weapons == out.weapons && s.clothes.size() == 2 && s.clothes[0].from == out.clothes[0].from &&
                                     s.clothes[1].item == 0xB34B51F9u && s.clothes[1].pack == 7 && s.clothes[1].category == 3 && !s.clothes[1].from);
    check("set: one of an older version", vhgear::readSet("2|1|0000000A:0000000B:0000000C |", 5, s) && s.clothes.size() == 1 && !s.clothes[0].from);
    // Hair and tattoos stand behind everything else, and a set without them is written as before.
    out.looks = {{0x20, 1, 0x864B03AE, 0}};
    const std::string withHair = vhgear::writeSet(out);
    check("set: with hair", withHair == line + "|00000020:00000001:864B03AE " && vhgear::readSet(withHair, 5, s) && s.looks.size() == 1 && s.looks[0].item == 0x20 && s.looks[0].pack == 1 &&
                                s.looks[0].category == 0x864B03AE && s.clothes.size() == 2, withHair);
    check("set: a fault in the hair costs only that", vhgear::readSet("2|1|A:B:C |||D:E x:1:2 1:2:3:4 5:6:7 ", 5, s) && s.clothes.size() == 1 && s.looks.size() == 1 && s.looks[0].item == 5);
    check("set: a fault in the last part costs only that", vhgear::readSet("2|1|A:B:C D:E:F ||D:77 A A:xyz A:1:2 :5 99:5", 5, s) && s.clothes.size() == 2 && !s.clothes[0].from && s.clothes[1].from == 0x77);
}

// Lines a reader refuses stay in the file; a build of the weapon workshop; the parts of the looks file.
void keptLines(const std::string& source) {
    keptlines::Refused refused;
    std::string text = "head\n";
    refused.addTo(text);
    check("refused: nothing noted, nothing added", text == "head\n" && refused.empty());
    refused.note("3|not a model|x|"), refused.note("9|2|||"), refused.note(std::string(keptlines::Refused::kLongest + 1, 'x'));
    refused.addTo(text);
    check("refused: as they were, in their order, each with its end; a line without end is not carried along", text == "head\n3|not a model|x|\n9|2|||\n" && refused.size() == 2, text);
    text.clear();
    refused.addTo(text, [](std::string_view line) { return line.substr(0, 2) == "3|"; });
    check("refused: what was saved since takes a line's place", text == "9|2|||\n", text);
    for (std::size_t i = 0; i < 200; ++i) refused.note("more");
    check("refused: not more than a file of rubbish", refused.size() == keptlines::Refused::kMost);
    refused.clear();
    check("refused: cleared", refused.empty());

    using keptlines::IniLine;
    const auto kind = [](std::string_view line) { return keptlines::iniLine(line, 6).kind; };
    IniLine in = keptlines::iniLine("[3] \t", 6);
    check("ini: the head of a part", in.kind == IniLine::head && in.number == 3);
    check("ini: a head that is none of ours", kind("[7]") == IniLine::foreign && kind("[0]") == IniLine::foreign && kind("[x]") == IniLine::foreign && kind("[]") == IniLine::foreign &&
                                                  kind("[3") == IniLine::foreign && kind("[-1]") == IniLine::foreign && kind("[3]x") == IniLine::foreign && kind("[99999999999]") == IniLine::foreign);
    in = keptlines::iniLine("piece=1:2:a=b  ", 6);
    check("ini: a key and its value, to the first sign", in.kind == IniLine::pair && in.key == "piece" && in.value == "1:2:a=b");
    in = keptlines::iniLine("who=", 6);
    check("ini: an empty value is one", in.kind == IniLine::pair && in.key == "who" && in.value.empty());
    check("ini: neither", kind("no sign") == IniLine::other && kind("") == IniLine::other && kind("  ") == IniLine::other);

    // A build as 1.0.0 wrote it, and what is no build.
    wpbuilds::Build b;
    check("build: a whole line", wpbuilds::readBuild("0x1B06D571|2|Quiet|0x0000000A:0x000000BB,0x0000000C:0x00000000", b) && b.weapon == 0x1B06D571u && b.place == 2 && b.name == "Quiet" &&
                                     b.parts == std::vector<std::pair<uint32_t, uint32_t>>{{10, 0xBB}, {12, 0}});
    const std::string line = wpbuilds::writeBuild(b);
    check("build: as it is written", line == "0x1B06D571|2|Quiet|0x0000000A:0x000000BB,0x0000000C:0x00000000", line);
    wpbuilds::Build again;
    check("build: and read again", wpbuilds::readBuild(line, again) && again.weapon == b.weapon && again.place == b.place && again.name == b.name && again.parts == b.parts);
    check("build: a long name is cut, a slot 0 is none", wpbuilds::readBuild("1B06D571|1|" + std::string(60, 'n') + "|0:5,A:5", again) && again.name.size() == wpbuilds::kLongestName && again.parts.size() == 1);
    b.place = 77;
    for (const char* no : {"", "0x1B06D571", "0x1B06D571|2|Quiet", "0|2|Quiet|A:B", "0x1B06D571|0|Quiet|A:B", "0x1B06D571|4|Quiet|A:B", "0x1B06D571|2|Quiet|", "0x1B06D571|2|Quiet|nothing",
                           "0x1B06D571|2|a name | with a bar|A:B", "xyz|2|Quiet|A:B"})
        check(std::string("build: \"") + no + "\" is none", !wpbuilds::readBuild(no, b) && b.place == 77);
    uint32_t weapon = 0;
    int place = 0;
    check("build: whose line it is, also when it is no build", wpbuilds::readPlace("0x1B06D571|2|a name | with a bar|A:B", weapon, place) && weapon == 0x1B06D571u && place == 2 &&
                                                                 !wpbuilds::readPlace("0x1B06D571|9|x|A:B", weapon, place) && !wpbuilds::readPlace("no bars", weapon, place));

    // Who uses it: the weapon workshop and the character editor write back what they did not take, and a look names nobody unless its file does.
    const auto code = [&source](const char* name) {
        std::ifstream in(source + "/menu/" + name, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const std::string guns = code("weapon_studio.inc"), looks = code("character_studio.inc"), sets = code("saved_sets.h");
    const auto has = [](const std::string& where, const char* what) { return where.find(what) != std::string::npos; };
    check("kept lines: the weapon builds", has(guns, "if (wpbuilds::readBuild(kept, x) && g_builds.size() < 600) g_builds.push_back(std::move(x));\n        else g_buildsRefused.note(kept);") &&
                                               has(guns, "text += wpbuilds::writeBuild(b) + \"\\n\";\n    g_buildsRefused.addTo(text, ") && has(guns, "wpbuilds::readPlace(line, weapon, place) && std::any_of("));
    check("kept lines: the looks, those of no look before the first one", has(looks, "if (!l) g_looksOther.note(line);") && has(looks, "!readLookLine(*l, in.key, in.value)) l->other.note(line);") &&
                                                                              has(looks, "l.other.addTo(text);") && looks.find("g_looksOther.addTo(text);") < looks.find("for (int i = 0; i < kLooks; ++i) {\n        const Look& l = g_looks[i];\n        if (!l.used) continue;"));
    check("kept lines: a look without a name of its owner gets none", has(looks, "(l.who.empty() ? \"\" : \"who=\" + l.who + \"\\n\")") && !has(looks, "l->who = value == \"Jason\" ? \"Jason\" : \"Lucia\""));
    check("kept lines: the sets", has(sets, "return refused_.note(line);") && has(sets, "refused_.addTo(text, "));
}

// The search of the libraries and the inspector: every word, in any order, in any of a thing's texts.
void wordSearch(const std::string& source) {
    using wordsearch::finds;
    using wordsearch::wordsOf;
    check("search: the words, small", wordsOf("  Red  TRUCK ") == std::vector<std::string>{"red", "truck"} && wordsOf("   ").empty() && wordsOf("").empty());
    check("search: nothing typed finds everything", finds(wordsOf(""), {"Banshee"}) && finds(wordsOf(" "), {}));
    check("search: one word, a part of one, capitals do not count", finds(wordsOf("bansh"), {"Banshee", "", "sports"}) && finds(wordsOf("SPORT"), {"Banshee", "", "sports"}));
    check("search: two words in any order", finds(wordsOf("red truck"), {"Truck, red"}) && finds(wordsOf("truck red"), {"Truck, red"}));
    check("search: the words may stand in different texts of the thing", finds(wordsOf("police 4 seats"), {"Cruiser", "", "Emergency: police", "seats 4", "0x00AB"}));
    check("search: what was found as one piece before is found now", finds(wordsOf("e c"), {"police car"}) && finds(wordsOf("0x00ab"), {"Cruiser", "0x00AB"}));
    check("search: one word that is nowhere", !finds(wordsOf("police boat"), {"Cruiser", "Emergency: police", "seats 4"}) && !finds(wordsOf("x"), {}));
    check("search: with and without the marks of a letter", finds(wordsOf("\xC3\xA4rmel"), {"\xC3\x84rmelhemd"}) && finds(wordsOf("armel hemd"), {"\xC3\x84rmelhemd"}) &&
                                                               finds(wordsOf("\xC3\x84RMEL"), {"\xC3\xA4rmelhemd"}));
    const auto code = [&source](const char* name) {
        std::ifstream in(source + "/menu/" + name, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    const std::string library = code("catalogue_view.inc"), inspector = code("inspect_studio.inc");
    check("search: the library pages", library.find("wordsearch::finds(typed, {record.model_name, record.user_name, record.model_class, record.traits, record.model_hash})") != std::string::npos &&
                                           library.find("containsInsensitive(") == std::string::npos);
    check("search: the inspector looks into the class and the facts, too", inspector.find("+ c.sub + \" \" + r.model_class + \" \" + r.traits));") != std::string::npos);
}

void texts(const std::filesystem::path& folder) {
    const auto put = [&](const char* name, const std::string& text) {
        std::ofstream(folder / name, std::ios::binary) << text;
        return (folder / name).string();
    };
    std::map<std::string, std::string> t;
    const std::string body = "# a note => no entry\nBack => Zur\xC3\xBC""ck\r\n\n\\# seats => # Sitze\nno arrow\n => no text\nno translation => \na\\nb => c\\n\\nd\ntwice => 1\ntwice => 2\na => b => c\n  [Lab] => [Labor]\nlast => zuletzt";
    check("texts: how many were read", vhlang::loadFile(put("own.txt", "\xEF\xBB\xBF" + body), t) == 8, std::to_string(t.size()) + " in the table");
    check("texts: both kinds of line ends", t["Back"] == "Zur\xC3\xBC""ck");
    check("texts: a text that begins with #", t["# seats"] == "# Sitze" && !t.count("a note") && !t.count("# a note"));
    check("texts: line breaks on both sides", t["a\nb"] == "c\n\nd");
    check("texts: a later line wins, the first arrow parts", t["twice"] == "2" && t["a"] == "b => c");
    check("texts: blanks stay, the last line needs no end", t["  [Lab]"] == "[Labor]" && t["last"] == "zuletzt");
    check("texts: an empty side is no entry", t.size() == 7 && !t.count("no translation") && !t.count(""));
    std::map<std::string, std::string> plain;
    check("texts: without the mark in front, a first line that is an entry", vhlang::loadFile(put("two.txt", "On => An\r\n"), plain) == 1 && plain["On"] == "An");
    check("texts: with the mark in front", (plain.clear(), vhlang::loadFile(put("three.txt", "\xEF\xBB\xBFOn => An\r\n"), plain) == 1 && plain["On"] == "An"));
    check("texts: a file that is empty, one that is not there", vhlang::loadFile(put("none.txt", ""), plain) == 0 && vhlang::loadFile((folder / "nobody.txt").string(), plain) == 0);
}

void kept(const std::filesystem::path& folder, const std::string& source) {
    const std::filesystem::path path = folder / "kept.ini";
    const std::string before = "# a note\r\none\r\n\r\ntwo";
    std::ofstream(path, std::ios::binary) << before;
    const auto text = [&path] {
        std::ifstream in(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    std::vector<std::string> lines;
    const auto take = [&lines](std::string_view line) { lines.emplace_back(line); };
    KeptFile file;
    const HANDLE held = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("kept: another program holds the file, so nobody knows what is in it", held != INVALID_HANDLE_VALUE && !file.read(path, take) && !file.known() && lines.empty());
    CloseHandle(held);
    check("kept: it is not written then, not even when it is free again", !file.write(path, "x") && text() == before);
    check("kept: the next look finds the lines", file.read(path, take) && file.known() && lines == std::vector<std::string>{"one", "two"});
    check("kept: each line comes once", file.read(path, take) && lines.size() == 2);
    check("kept: now it can be written", file.write(path, "one\n") && text() == "one\n");
    const HANDLE again = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    check("kept: held while it is written: the caller hears of it, the file stays", !file.write(path, "two\n") && text() == "one\n");
    CloseHandle(again);
    KeptFile fresh;
    check("kept: a file that is not there yet", fresh.read(folder / "not there.ini", take) && lines.size() == 2 && fresh.known());

    // Lists whose lines begin with a name the player typed: a name with # in front is no note.
    const std::filesystem::path list = folder / "people.txt";
    const std::vector<std::string> names = {"#1 dealer", "Anna", "\\o/", "\\#", "\\\\x", "#", "# with a blank", "##", "\\"};
    std::string listed = "# VINCO saved people: name|0xMODEL (64-bit model key)\n";
    for (const std::string& name : names) listed += textcore::nameToStart(name) + "|0x0000000000000001\n";
    std::vector<std::string> back;
    const auto named = [&back](std::string_view line) { back.push_back(textcore::nameAtStart(line.substr(0, line.rfind('|')))); };
    KeptFile people, again2;
    check("named: every name comes back as it was", people.write(list, listed) && people.readNamed(list, named) && back == names, std::to_string(back.size()));
    back.clear();
    std::ofstream(list, std::ios::binary) << "# VINCO saved people: name|0xMODEL (64-bit model key)\n#1 dealer|0x0000000000000001\nAnna|0x0000000000000002\n\n# a note|0x1\n";
    check("named: also from a file of an older version, and notes stay notes", again2.readNamed(list, named) && back == std::vector<std::string>{"#1 dealer", "Anna"}, std::to_string(back.size()));
    check("named: a name without # is written as before", textcore::nameToStart("Anna #2") == "Anna #2" && textcore::nameAtStart("a\\#b") == "a\\#b" && textcore::nameToStart("").empty() && textcore::nameAtStart("").empty());
    for (const auto& [name, own, first] : {std::tuple("menu.cpp", "VINCO_People.txt", "p.name"), std::tuple("platform_pages.inc", "VINCO_Cars.txt", "c.name")}) {
        std::ifstream in(source + "/menu/" + name, std::ios::binary);
        const std::string code(std::istreambuf_iterator<char>(in), {});
        const size_t read = code.find(std::string(".readNamed(menuFile(L\"") + own + "\")"), taken = code.find("textcore::nameAtStart(", read);
        check(std::string("named: ") + own, read != std::string::npos && taken != std::string::npos && taken - read < 600 && code.find(std::string("text += textcore::nameToStart(") + first + ") + \"|\"") != std::string::npos);
    }

    // Who uses it: the row keys and the sets have no way of their own to their file, and say "saved" only when it was written.
    for (const char* name : {"row_keys.inc", "extra_rows.inc"}) {
        std::ifstream in(source + "/menu/" + name, std::ios::binary);
        const std::string code(std::istreambuf_iterator<char>(in), {});
        const auto has = [&code](const char* what) { return code.find(what) != std::string::npos; };
        const bool own = name[0] == 'e' ? has("vhgear::SavedSets g_sets(") && has("g_sets.write(menuFile(") : has("KeptFile ") && has("ile.write(menuFile(");
        check(std::string("kept: ") + name, own && !has("ifstream") && !has("textcore::Lines") && !has("writeFileAtomic("));
        if (name[0] == 'e') {
            check("kept: a set that went on is written again when its origins are known better", has("if (g_sets.learned(std::exchange(g_setGoesOn, -1)) && !setsKeep()) logLine("));
            const size_t written = code.find("if (!setsWrite()) return;"), said = code.find("notify(\"Saved - \"");
            check("kept: a set that was not written is not called saved", written < said && said != std::string::npos && code.find("notify(\"Saved - \"", said + 1) == std::string::npos);
        } else {
            check("kept: no row key is asked for while the others are not known", has("if (!read()) return notify("));
            check("kept: a row key that was not written is not called kept", has("if (kept) notify(keyText(") && has("if (kept) notify(\"Row keys: taken off\")"));
        }
    }
}

// Which actions of a layer's key file sit on a key: asked when the player gives that key to a row of the menu.
void onAKey() {
    using vhkeywords::actionsOn;
    const std::string file = "\xEF\xBB\xBF" "DpadUp = Up, 1 ; the phone\r\n# B = 1\r\n[keys]\r\nSprint=Space\r\n  Dpad Up  = 1\r\nB = Backspace, 1, Mouse2\r\nnothing here\r\nA = \r\n= 1\r\nX = 1";
    const auto one = actionsOn(file, '1');
    check("on a key: every action that has it, as the file writes it, in its order", one == std::vector<std::string>({"DpadUp", "Dpad Up", "B", "X"}), std::to_string(one.size()));
    check("on a key: a note, a heading and a line without a name are none", actionsOn(file, VK_SPACE) == std::vector<std::string>({"Sprint"}) && actionsOn("; B = 1\n", '1').empty());
    check("on a key: a key nobody has, no key, an empty file", actionsOn(file, 'Q').empty() && actionsOn(file, 0).empty() && actionsOn("", '1').empty());
    check("on a key: the same action twice is said once", actionsOn("B = 1\nB = 1, 2\n", '1').size() == 1);
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return std::printf("usage: keywordstest <empty folder> <source folder>\n"), 2;
    words(), lines(), actions(), sets(), keptLines(argv[2]), wordSearch(argv[2]), onAKey(), texts(argv[1]), kept(argv[1], argv[2]);
    return vtest::finish("keywordstest");
}
