// Changing the keys in the setup, without the pages: the boards (menu/keyboard_shape.h), what a key may be and who is in the way
// (menu/launch_keys.h), the mods' keys read from their source, and the files (menu/launch_key_files.h) on a folder of its own.
//   launchkeystest <empty folder> <source folder>
// What it cannot see: whether a layer takes the keys. The words written are those of files a layer has loaded; the rest is a run of the game.
#include "../menu/launch_key_files.h"

#include <array>
#include <cstdio>
#include <fstream>

#include "../menu/font_widths.h"
#include "support/check.h"
#include "support/key_example.h"

using namespace vhkeyset;
using vtest::check;
using vtest::keyFunc;
namespace fs = std::filesystem;

namespace {
std::string bytesOf(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
void put(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
Func& at(Model& m, int f) { return m.all[static_cast<size_t>(f)]; }
std::string listOf(const std::vector<int>& v) {
    std::string out;
    for (const int i : v) out += std::to_string(i) + " ";
    return out;
}

void boards() {
    using namespace vhboard;
    for (int b = 0; b < kBoards; ++b) {
        const std::vector<Cap> caps = capsOf(b);
        const std::string name = boardNames[b].name;
        std::string over, out, wide;
        std::set<int> places;
        const auto boxes = [](const Cap& k) {  // the tall Enter is two of them
            std::vector<std::array<float, 4>> r;
            if (k.corner) r.push_back({k.x - kEnterLeft, k.y, k.w + kEnterLeft, 1.f}), r.push_back({k.x, k.y + 1.f, k.w, k.h - 1.f});
            else r.push_back({k.x, k.y, k.w, k.h});
            return r;
        };
        for (size_t i = 0; i < caps.size(); ++i) {
            for (const auto& a : boxes(caps[i])) {
                if (a[0] < -1e-4f || a[1] < -1e-4f || a[0] + a[2] > kWide + 1e-4f || a[1] + a[3] > kHigh + 1e-4f) out += caps[i].main + " ";
                for (size_t j = i + 1; j < caps.size(); ++j)
                    for (const auto& c : boxes(caps[j]))
                        if (a[0] < c[0] + c[2] - 1e-3f && c[0] < a[0] + a[2] - 1e-3f && a[1] < c[1] + c[3] - 1e-3f && c[1] < a[1] + a[3] - 1e-3f) over += caps[i].main + "/" + caps[j].main + " ";
            }
            places.insert(caps[i].place);
            // on the page a key is 0.0283 of the screen's width wide (launch_keys_page.h), its letters 0.0130 of the height
            if (!caps[i].main.empty() && caps[i].top.empty() && caps[i].main.size() > 1 && vhfont::width(caps[i].main, 0.0130f) * 9.f / 16.f > caps[i].w * 0.02825f - 0.0043f) wide += caps[i].main + " ";
        }
        check(name + ": no key lies on another", over.empty(), over);
        check(name + ": none lies outside", out.empty(), out);
        check(name + ": no word is wider than its key", wide.empty(), wide);
        check(name + ": every place is there once, " + std::to_string(caps.size()) + " keys", places.size() == caps.size() && caps.size() == (isIso(b) ? 105u : 104u));
        std::string gone;
        for (int code = 'A'; code <= 'Z'; ++code) if (!capOf(caps, code)) gone += static_cast<char>(code);
        for (int code = '0'; code <= '9'; ++code) if (!capOf(caps, code)) gone += static_cast<char>(code);
        for (int code = VK_NUMPAD0; code <= VK_NUMPAD9; ++code) if (!capOf(caps, code)) gone += " num" + std::to_string(code - VK_NUMPAD0);
        for (int code = VK_F1; code <= VK_F12; ++code) if (!capOf(caps, code)) gone += " F" + std::to_string(code - VK_F1 + 1);
        for (const int code : {VK_ESCAPE, VK_TAB, VK_CAPITAL, VK_SHIFT, VK_CONTROL, VK_MENU, VK_SPACE, VK_RETURN, VK_BACK, VK_INSERT, VK_DELETE, VK_HOME, VK_END, VK_PRIOR, VK_NEXT, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT})
            if (!capOf(caps, code)) gone += " " + std::to_string(code);
        check(name + ": every letter, digit, F key, number pad key and moving key is on it", gone.empty(), gone);
    }
    const auto letter = [](int board, int scan) { for (const Cap& k : capsOf(board)) if (k.place == scan) return k.main; return std::string(); };
    check("boards: the first letters are those of each country", letter(DE, 0x15) == "Z" && letter(US, 0x15) == "Y" && letter(FR, 0x10) == "A" && letter(FR, 0x1E) == "Q" && letter(ES, 0x27) == "\xC3\x91" && letter(DE, 0x27) == "\xC3\x96");
    check("boards: Windows' languages find theirs", boardFor(0x0407) == DE && boardFor(0x0807) == CH && boardFor(0x0409) == US && boardFor(0x0809) == UK && boardFor(0x040A) == ES && boardFor(0x0C0A) == ES && boardFor(0x040C) == FR);
    const std::vector<Cap> mouse = mouseParts();
    check("mouse: left, right, wheel, wheel up and down, two side buttons", mouse.size() == 7 && capOf(mouse, 1) && capOf(mouse, 2) && capOf(mouse, 4) && capOf(mouse, 5) && capOf(mouse, 6) && capOf(mouse, kWheelUp) && capOf(mouse, kWheelDown));
    int board = -1;
    const Codes now = vhkeyfiles::codesNow(nullptr, &board);
    check("Windows' layout is read", now.known && board >= 0 && board < kBoards && now.of[0x39] == 0);
}

void modsKeys(const fs::path& source) {
    const char* const text =
        "local photoKey = vh.store:get('k') or \"HOME\"\n-- page:key(\"no\", \"In a remark\", \"X\", f)\nlocal s = [[ page:key(\"no2\", \"In a text\", \"X\", f) ]]\n"
        "page:key(\"a\", \"First\", photoKey, function() x(1, 2) end)\npage:key(\"b\", \"Second\", nil, f)\npage:key('c', \"Third \\\"x\\\"\", worked(1), f)\n"
        "page:key(id .. \"d\", \"Name worked out\", \"K\", f)\nvh.hotkey(\"NUMPAD9\", f)\nvh.hotkey(\"NUMPAD9\", nil)\n";
    const std::vector<Found> k = keysIn(text);
    check("source: the rows, and nothing in remarks and texts", k.size() == 4 && k[0].id == "a" && k[0].key == "HOME" && k[1].id == "b" && k[1].key.empty() && k[1].known && k[2].name == "Third \"x\"" && !k[2].known && k[3].fixed && k[3].key == "NUMPAD9",
          std::to_string(k.size()));
    if (source.empty()) return;
    Model m = vtest::exampleKeys(source);
    const int photo = keyFunc(m, MOD, "Photo mode on / off", "photo-mode"), filter = keyFunc(m, MOD, "Next screen filter", "photo-mode"), timer = keyFunc(m, MOD, "Self-timer", "photo-mode");
    check("shipped: the photo mode has HOME and PAGEDOWN, and one without", photo >= 0 && filter >= 0 && timer >= 0 && at(m, photo).keys == std::vector<int>{VK_HOME} && at(m, filter).keys == std::vector<int>{VK_NEXT} && at(m, timer).keys.empty());
    std::map<std::string, int> count;
    int unknown = 0, locked = 0;
    std::set<std::string> ids;
    std::string twice;
    for (const Func& f : m.all)
        if (f.from == MOD) {
            ++count[f.mod], unknown += f.has(kUnknownKey) || (!f.keys.empty() && f.keys[0] == kUnknownKey), locked += f.locked != nullptr;
            if (!f.locked && !ids.insert(f.mod + "/" + f.id).second) twice += f.mod + "/" + f.id + " ";
        }
    std::string list;
    for (const auto& [mod, n] : count) list += mod + " " + std::to_string(n) + ", ";
    std::printf("shipped keys: %s%d not known, %d fixed\n", list.c_str(), unknown, locked);
    check("shipped: no row has the id of another", twice.empty(), twice);
    check("shipped: Better Life's parts have theirs, with their names", count["better-life"] > 10 && !m.parts["better-life"].empty() && std::any_of(m.all.begin(), m.all.end(), [](const Func& f) { return f.mod == "better-life" && !f.partName.empty(); }));
    // The store's names of the bundle's rows: old ones bare, later ones with the part in front. Compared with the table in its own source.
    std::set<std::string> old;
    check("shipped: the bundle's table of old rows is found", oldRowsIn(bytesOf(source / "mods-builtin/scripts/better-life/main.lua"), old) && !old.empty());
    std::string wrong;
    for (const Func& f : m.all) {
        if (f.from != MOD || f.mod != "better-life" || f.part.empty() || f.locked) continue;  // the rows without a key of their own are not in the store
        const bool bare = f.id.rfind(f.part + ".", 0) != 0;
        if (bare != (old.count(f.part + "." + f.id) != 0)) wrong += f.part + ":" + f.id + " ";
    }
    check("shipped: each row under the name its store uses", wrong.empty(), wrong);
}

const char* const kVodka =
    "# my keys\r\n[settings]\r\nmouse_sensitivity = 1.5\r\n\r\nmove_up = W\r\nMoveLeft=A ; left\r\nhorn = N\r\nhandbrake   =   Space\r\nsprint = none\r\nrt = Mouse1\r\n"
    "b = R, Backspace\r\nview = V, Hyper\r\nmenu = Esc\r\nmenu = P\r\nsomething_new = T\r\nlb = tab\r\n";

void game(const fs::path& dir) {
    Model m;
    addGame(m, kVodka, VODKA, "VODKA");
    const int horn = keyFunc(m, GAME, "Horn"), brake = keyFunc(m, GAME, "Handbrake"), reload = keyFunc(m, GAME, "Reload, cancel"), map = keyFunc(m, GAME, "Map"), pause = keyFunc(m, GAME, "Pause menu"), wheel = keyFunc(m, GAME, "Weapon wheel");
    check("VODKA: the actions we know are read, others and settings are not shown", horn >= 0 && brake >= 0 && reload >= 0 && m.all.size() == 10, std::to_string(m.all.size()));
    check("VODKA: several keys, none, and any case", at(m, reload).keys == std::vector<int>({'R', VK_BACK}) && at(m, keyFunc(m, GAME, "Sprint by itself")).keys.empty() && at(m, wheel).keys == std::vector<int>{VK_TAB});
    check("VODKA: a word nobody knows, or an action that stands twice, is only shown", at(m, map).locked && at(m, pause).locked && !at(m, horn).locked);
    check("VODKA: the factory's keys are its own, not the file's", at(m, reload).factory == std::vector<int>({'R', VK_BACK}) && at(m, brake).factory == std::vector<int>{VK_SPACE});
    check("words: only those a layer is known to take", !refusal(m, at(m, horn), 'P') && refusal(m, at(m, horn), VK_NUMPAD5) && refusal(m, at(m, horn), VK_F4) && refusal(m, at(m, horn), 0x100) && refusal(m, at(m, horn), 0xA5) && refusal(m, at(m, horn), VK_LWIN));

    put(dir / "bindings.ini", kVodka);
    vhkeyfiles::Places at_{dir / "data", dir / "scripts", dir / "bindings.ini", VODKA, "VODKA"};
    fs::create_directories(at_.data);
    Model r = vhkeyfiles::read(at_, {}, true);
    const int h = keyFunc(r, GAME, "Horn"), b = keyFunc(r, GAME, "Reload, cancel"), l = keyFunc(r, GAME, "To the left"), w = keyFunc(r, GAME, "Weapon wheel");
    check("nothing changed, nothing written", vhkeyfiles::write(at_, r).files == 0 && !fs::exists(dir / "bindings.ini.vinco-backup") && bytesOf(dir / "bindings.ini") == kVodka);
    at(r, h).keys = {'K', VK_XBUTTON1}, at(r, b).keys = {}, at(r, l).keys = {VK_LEFT}, at(r, w).keys = {VK_TAB, 'Z'};
    const vhkeyfiles::Written out = vhkeyfiles::write(at_, r);
    std::string want = kVodka;
    const auto change = [&](const std::string& a, const std::string& c) { want.replace(want.find(a), a.size(), c); };
    change("horn = N", "horn = K, Mouse4"), change("b = R, Backspace", "b = none"), change("MoveLeft=A ;", "MoveLeft=Left ;"), change("lb = tab", "lb = tab, Z");
    check("VODKA: only the keys differ: remarks, order, blanks, line ends and unknown lines stay", out.files == 1 && !out.failed && bytesOf(dir / "bindings.ini") == want, bytesOf(dir / "bindings.ini"));
    check("VODKA: the old file lies beside it", bytesOf(dir / "bindings.ini.vinco-backup") == kVodka);
    check("... and it counts as saved", changes(r) == 0 && vhkeyfiles::write(at_, r).files == 0);
    // changed by the player meanwhile: his other lines are not lost
    std::string later = want;
    later.replace(later.find("handbrake   =   Space"), 21, "handbrake = X");
    put(dir / "bindings.ini", later);
    at(r, h).keys = {'N'};
    vhkeyfiles::write(at_, r);
    check("a line the player changed meanwhile stays", bytesOf(dir / "bindings.ini").find("handbrake = X\r\n") != std::string::npos && bytesOf(dir / "bindings.ini").find("horn = N\r\n") != std::string::npos);
    // the line is gone, or held
    put(dir / "bindings.ini", "# empty now\n");
    at(r, h).keys = {'K'};
    const auto gone = vhkeyfiles::write(at_, r);
    check("the action is no longer in the file: nothing is written, and it is said", gone.failed == 1 && !gone.files && bytesOf(dir / "bindings.ini") == "# empty now\n" && at(r, h).changed());
    put(dir / "bindings.ini", kVodka);
    const HANDLE held = CreateFileW((dir / "bindings.ini").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    const auto busy = vhkeyfiles::write(at_, r);
    CloseHandle(held);
    check("another program holds it: nothing is written, and it is said", busy.failed == 1 && bytesOf(dir / "bindings.ini") == kVodka);
    // a UTF-8 mark in front, line ends of Linux
    put(dir / "bindings.ini", "\xEF\xBB\xBF" "horn = N\nview = V");
    Model u = vhkeyfiles::read(at_, {}, true);
    const int uh = keyFunc(u, GAME, "Horn"), uv = keyFunc(u, GAME, "Map");
    check("a mark in front is read", uh >= 0 && uv >= 0);
    if (uh >= 0 && uv >= 0) at(u, uv).keys = {'M'}, vhkeyfiles::write(at_, u);
    check("... and stays, and no line end is added", bytesOf(dir / "bindings.ini") == "\xEF\xBB\xBF" "horn = N\nview = M", bytesOf(dir / "bindings.ini"));

    // Larp: its own file, fewer words, no "none"
    const char* const larp = "; pad = keys\na = Shift, Space\nb = R\nhorn = H\nrs = C\n";
    put(dir / "controls.ini", larp);
    at_.game = dir / "controls.ini", at_.layer = LARP, at_.layerName = "Larp";
    Model c = vhkeyfiles::read(at_, {}, true);
    const int ch = keyFunc(c, GAME, "Horn"), ca = keyFunc(c, GAME, "Sprint, confirm");
    check("Larp: read", ch >= 0 && ca >= 0 && at(c, ca).keys == std::vector<int>({VK_SHIFT, VK_SPACE}));
    check("Larp: only words that stood in a file it has loaded", !refusal(c, at(c, ch), 'P') && !refusal(c, at(c, ch), VK_XBUTTON1) && refusal(c, at(c, ch), VK_BACK) && refusal(c, at(c, ch), VK_LBUTTON));
    check("Larp: a function keeps one key, because nobody knows a word for none", !at(c, ch).empties);
    at(c, ch).keys = {'P'};
    check("Larp: written", vhkeyfiles::write(at_, c).files == 1 && bytesOf(dir / "controls.ini") == "; pad = keys\na = Shift, Space\nb = R\nhorn = P\nrs = C\n" && bytesOf(dir / "controls.ini.vinco-backup") == larp);
    // any other layer
    put(dir / "other.ini", larp);
    at_.game = dir / "other.ini", at_.layer = OTHER, at_.layerName = "Another one";
    Model o = vhkeyfiles::read(at_, {}, true);
    check("any other layer: shown, not changed", !o.all.empty() && std::all_of(o.all.begin(), o.all.end(), [](const Func& f) { return f.from != GAME || (f.locked && refusal(Model{}, f, 'P')); }));
    put(dir / "other.ini", std::string("h\0o\0r\0n\0=\0N\0", 12));
    check("two bytes a letter: no key file", vhkeyfiles::read(at_, {}, true).layer == NO_FILE);
    at_.game.clear();
    check("no file: no functions of the game", vhkeyfiles::read(at_, {}, true).layer == NO_FILE);
}

void menuAndMods(const fs::path& dir) {
    const fs::path data = dir / "data", scripts = dir / "scripts";
    vhkeyfiles::Places at_{data, scripts, {}, OTHER, {}};
    put(scripts / "alpha" / "main.lua", "page:key(\"go\", \"Go\", \"NUMPAD7\", f)\npage:key(\"stop\", \"Stop\", nil, f)\nvh.hotkey(\"F12\", f)\n");
    put(scripts / "alpha" / "store.json", "{\"money\":12.50,\"name\":\"A \\\"b\\\"\",\"key.stop\":80,\"list\":[1,2,{\"x\":null}]}");
    put(scripts / "beta" / "main.lua", "page:key(\"up\", \"Up\", \"U\", f)\n");  // never run: no store yet
    put(scripts / "gamma" / "main.lua", "page:key(\"g\", \"G\", \"G\", f)\n"), put(scripts / "gamma" / "store.json", "broken {");
    put(data / "VINCO_Keys.ini", "# mine\nOpen / close menu=66\nfuture=7\n");
    put(data / "VINCO_RowKeys.ini", "# rows\n88\t0\t0\tPAGE\tHeal\n89\t1\t0\tPAGE\tWith Ctrl\n");
    Model m = vhkeyfiles::read(at_, {"alpha", "beta", "gamma"}, true);
    const int menu = keyFunc(m, MENU, "Open / close menu"), go = keyFunc(m, MOD, "Go"), stop = keyFunc(m, MOD, "Stop"), up = keyFunc(m, MOD, "Up"), g = keyFunc(m, MOD, "G"), fixed = keyFunc(m, MOD, "F12"), heal = keyFunc(m, ROW, "Heal");
    check("read: the menu's second key, the mods' and the player's rows", menu >= 0 && go >= 0 && stop >= 0 && up >= 0 && heal >= 0 && at(m, menu).keys == std::vector<int>{'B'} && at(m, stop).keys == std::vector<int>{80} && at(m, go).keys == std::vector<int>{VK_NUMPAD7});
    check("read: a row with Ctrl is another key", at(m, keyFunc(m, ROW, "With Ctrl")).keys == std::vector<int>{89 | WITH_CTRL});
    check("read: a store nobody can read, and a key the mod sets itself, are only shown", at(m, g).locked && at(m, fixed).locked && !at(m, up).locked);
    check("refused: the layer's F keys, Insert, F4", refusal(m, at(m, go), VK_F5) && refusal(m, at(m, go), VK_INSERT) && refusal(m, at(m, go), VK_F4) && !refusal(m, at(m, go), VK_NUMPAD9));

    // who is in the way
    at(m, go).on = at(m, up).on = true;
    Change c = changeTo(m, go, 0, 'U');
    check("taken: a key of another mod: swap, both or leave it", look(m, c) && c.others == std::vector<int>{up} && c.swap && c.share, listOf(c.others));
    check("... looking changes nothing", changes(m) == 0);
    Change d = changeTo(m, stop, 0, VK_NUMPAD7);
    check("taken: a key of the same mod cannot be kept by both", look(m, d) && !d.share && d.swap);
    apply(m, d, true);
    check("swapped", at(m, go).keys == std::vector<int>{80} && at(m, stop).keys == std::vector<int>{VK_NUMPAD7});
    undo(m);
    at(m, up).on = false;
    c = changeTo(m, go, 0, 'U');
    check("a mod that is off is in nobody's way", !look(m, c));
    at(m, up).on = true;
    c = changeTo(m, menu, 0, 'U');
    check("the key that opens the menu counts while you play", look(m, c));

    // the files
    const std::string alpha = bytesOf(scripts / "alpha" / "store.json"), keys = bytesOf(data / "VINCO_Keys.ini");
    at(m, go).keys = {}, at(m, up).keys = {'J'}, at(m, menu).keys = {VK_NUMPAD9};
    const auto late = vhkeyfiles::write(at_, m, false);
    check("the menu runs already: nothing of its own and of the mods is written", !late.files && !late.failed && changes(m) == 3 && bytesOf(scripts / "alpha" / "store.json") == alpha && bytesOf(data / "VINCO_Keys.ini") == keys);
    const auto out = vhkeyfiles::write(at_, m);
    check("written: the menu's file and two stores", out.files == 3 && !out.failed && changes(m) == 0, out.what);
    check("store: 0 for none, everything else as it stood there", bytesOf(scripts / "alpha" / "store.json") == "{\"money\":12.50,\"name\":\"A \\\"b\\\"\",\"key.stop\":80,\"list\":[1,2,{\"x\":null}],\"key.go\":0}", bytesOf(scripts / "alpha" / "store.json"));
    check("store: made for a mod that never ran", bytesOf(scripts / "beta" / "store.json") == "{\"key.up\":74}", bytesOf(scripts / "beta" / "store.json"));
    check("store: a broken one is not touched", bytesOf(scripts / "gamma" / "store.json") == "broken {");
    const std::string now = bytesOf(data / "VINCO_Keys.ini");
    check("menu: its line, the note and an unknown line", now.find("# mine\nOpen / close menu=105\nfuture=7\n") == 0, now);
    Model again = vhkeyfiles::read(at_, {"alpha", "beta", "gamma"}, true);
    check("read back as written", at(again, go).keys.empty() && at(again, up).keys == std::vector<int>{'J'} && at(again, menu).keys == std::vector<int>{VK_NUMPAD9} && changes(again) == 0);
    at(again, up).on = at(again, go).on = true;
    allBack(again);
    check("all back: the factory's", at(again, go).keys == std::vector<int>{VK_NUMPAD7} && at(again, up).keys == std::vector<int>{'U'});
    vhkeyfiles::write(at_, again);
    check("store: a factory key needs no entry", bytesOf(scripts / "beta" / "store.json") == "{}" && bytesOf(scripts / "alpha" / "store.json").find("key.") == std::string::npos, bytesOf(scripts / "alpha" / "store.json"));
    Model running = vhkeyfiles::read(at_, {"beta"}, false);
    check("the menu runs already: the mods' keys are only shown", at(running, keyFunc(running, MOD, "Up")).locked != nullptr);
}

// The rows of the menu and of the mods, and VINCO_RowKeys.ini.
void rows(const fs::path& dir, const fs::path& source) {
    const char* const lua =
        "local page, list = vh.page(\"Taxi\"), vh.page(\"My cars\")\npage:key(\"go\", \"Go\", \"K\", f)\npage:action(\"Go\", f)\npage:action(\"Start\", f)\nlist:toggle(\"Lights\", true, f)\n"
        "page:choice(\"Colour\", {\"a\", \"b\"}, 1, f)\n-- page:action(\"In a remark\", f)\npage:action(k.name, f)\npage:slider('How far', 1, 5, 1, 2, f)\npage:action(\"Start\", g)\npage:info(\"No\")\n"
        "local MORE = {\n  {id = \"b\", label = \"Later\", default = 1},\n  {id = \"c\", label = name(\"x\"), default = 1},\n}\npage:settings({{id = \"a\", label = \"At once\", help = \"label = no\"}}, f)\nlist:settings(MORE)\n";
    const std::vector<Found> k = keysIn(lua, true);
    check("mod: its switches, values and buttons with the heading of their page; no remark, no name that is worked out, none twice",
          k.size() == 10 && k[0].id == "go" && k[2].name == "Start" && k[2].heading == "Taxi" && k[3].name == "Lights" && k[3].heading == "My cars" && k[5].name == "How far" && k[5].plain && k[6].name == "At once" && k[7].name == "Back to the defaults" && k[8].name == "Later" && k[8].heading == "My cars" && k[9].heading == "My cars", std::to_string(k.size()));
    put(dir / "scripts" / "taxi" / "main.lua", lua);
    vhkeyfiles::Places at_{dir / "data", dir / "scripts", {}, OTHER, {}};
    const std::string mine = "# my own note\r\n88\t0\t2\tME / Vitals\tHeal completely\t\r\n90\t1\t0\tME / Vitals\tBody armour\tFILL\r\nsomething new\r\n84\t0\t0\tMOD taxi\tStart\tTaxi\r\n"
                             "85\t0\t0\tMOD gone\tRow\t\r\n86\t0\t0\tGO / Nowhere\tA row of long ago\t\r\n";
    put(dir / "data" / "VINCO_RowKeys.ini", mine);
    Model m = vhkeyfiles::read(at_, {"taxi"}, true);
    const int heal = keyFunc(m, ROW, "Heal completely"), start = keyFunc(m, ROW, "Start", "taxi"), lights = keyFunc(m, ROW, "Lights", "taxi"), god = keyFunc(m, ROW, "God mode"), go = keyFunc(m, MOD, "Go");
    int fill = -1, lab = 0, asks = 0, menuRows = 0;
    for (int i = 0; i < static_cast<int>(m.all.size()); ++i) {
        const Func& f = at(m, i);
        if (f.name == "Body armour" && f.sub == "FILL") fill = i;
        if (f.from == ROW && f.mod.empty()) ++menuRows, lab += f.tag == LAB, asks += f.tag == ASKS;
    }
    std::printf("rows of the menu: %d, %d Lab, %d ask first\n", menuRows, lab, asks);
    check("mod: a button that has a key row of its name is there once", keyFunc(m, ROW, "Go", "taxi") < 0 && keyFunc(m, MOD, "Go", "taxi") >= 0);
    const char* const two = "local page = vh.page(\"One\")\npage:action(\"Same\", f)\npage = vh.page(\"Two\")\npage:action(\"Same\", f)\nother:action(\"Whose?\", f)\n";
    const std::vector<Found> t = keysIn(two, true);
    check("mod: a variable that gets a second page, and a row whose page cannot be told", t.size() == 2 && t[0].heading == "One" && t[1].heading == "Two", std::to_string(t.size()));
    check("menu: its rows are there, with Lab and those that ask first", menuRows > 500 && lab > 40 && asks > 20);
    if (heal < 0 || start < 0 || lights < 0 || god < 0 || go < 0 || fill < 0) return void(check("rows: found", false));
    check("read: the keys of the rows, of a mod and with Ctrl, too", at(m, heal).keys == std::vector<int>{88} && at(m, fill).keys == std::vector<int>{90 | WITH_CTRL} && at(m, start).keys == std::vector<int>{84} && changes(m) == 0);
    check("read: a row that is not there any more is shown all the same", keyFunc(m, ROW, "A row of long ago") >= 0 && keyFunc(m, ROW, "Row", "gone") >= 0);
    check("nothing changed, nothing written", vhkeyfiles::write(at_, m).files == 0 && rowFileWith(mine, m) == mine);
    // what a row may have
    check("row: no button of the mouse, no Enter, no Ctrl alone, no F4, no Alt + Tab", refusal(m, at(m, god), VK_XBUTTON1) && refusal(m, at(m, god), VK_LBUTTON) && refusal(m, at(m, god), VK_RETURN) && refusal(m, at(m, god), VK_CONTROL) &&
          refusal(m, at(m, god), VK_F4) && refusal(m, at(m, god), VK_TAB | WITH_ALT) && !refusal(m, at(m, god), VK_TAB | WITH_CTRL) && !refusal(m, at(m, god), VK_NUMPAD9));
    check("nobody else takes Ctrl with it", refusal(m, at(m, go), 'P' | WITH_CTRL) != nullptr);
    at(m, go).on = at(m, start).on = at(m, lights).on = true;
    Change c = changeTo(m, god, 0, 88);
    check("taken: by another row: swap, never both", look(m, c) && c.others == std::vector<int>{heal} && c.swap && !c.share, listOf(c.others));
    c = changeTo(m, god, 0, 88 | WITH_SHIFT);
    check("... with Shift it is another key", !look(m, c));
    c = changeTo(m, god, 0, 'K' | WITH_CTRL);
    check("taken: a mod hears K also with Ctrl; both may have it", look(m, c) && c.others == std::vector<int>{go} && c.share, listOf(c.others));
    apply(m, c, true);
    check("... or it is taken away there", at(m, go).keys.empty() && at(m, god).keys == std::vector<int>{'K' | WITH_CTRL});
    undo(m);
    c = changeTo(m, god, 0, 'B');
    check("taken: the key that opens the menu", look(m, c) && !c.share);
    // written
    at(m, heal).keys = {'H'}, at(m, fill).keys = {}, at(m, god).keys = {'G' | WITH_CTRL | WITH_SHIFT}, at(m, lights).keys = {'L'};
    const auto out = vhkeyfiles::write(at_, m);
    const std::string want = "# my own note\r\n72\t0\t2\tME / Vitals\tHeal completely\t\r\nsomething new\r\n84\t0\t0\tMOD taxi\tStart\tTaxi\r\n85\t0\t0\tMOD gone\tRow\t\r\n86\t0\t0\tGO / Nowhere\tA row of long ago\t\r\n"
                             "71\t5\t0\tME / Vitals\tGod mode\t\n76\t0\t0\tMOD taxi\tLights\tMy cars\n";
    check("written: one line another key, one gone, two new; notes, strange lines and the rest as they were", out.files == 1 && !out.failed && bytesOf(dir / "data" / "VINCO_RowKeys.ini") == want, bytesOf(dir / "data" / "VINCO_RowKeys.ini"));
    Model again = vhkeyfiles::read(at_, {"taxi"}, true);
    check("read back as written", at(again, heal).keys == std::vector<int>{'H'} && at(again, god).keys == std::vector<int>{'G' | WITH_CTRL | WITH_SHIFT} && at(again, lights).keys == std::vector<int>{'L'} && at(again, fill).keys.empty());
    allBack(again);
    check("all back: the rows keep the player's keys", at(again, heal).keys == std::vector<int>{'H'});
    Model late = vhkeyfiles::read(at_, {"taxi"}, false);
    check("the menu runs already: rows are only shown", at(late, god).locked != nullptr);
    // as the running menu names them
    const std::vector<Func> live = {rowFunc("ME / Vitals", "God mode", ""), [] { Func f = rowFunc("MOD taxi", "Start", ""); f.mod = "taxi", f.section = "Taxi"; return f; }()};
    Model now = vhkeyfiles::read(at_, {"taxi"}, true, &live);
    check("running: only its own rows, and the file's keys on them", now.allRows && at(now, keyFunc(now, ROW, "God mode")).keys.size() == 1 && at(now, keyFunc(now, ROW, "Start", "taxi")).keys == std::vector<int>{84} && keyFunc(now, MOD, "Go") >= 0 &&
          at(now, keyFunc(now, ROW, "Lights", "taxi")).keys.size() == 1 && keyFunc(now, ROW, "No ragdoll") < 0);
    // the shipped mods
    if (source.empty()) return;
    const Model all = vtest::exampleKeys(source);
    std::map<std::string, int> count;
    int n = 0;
    std::set<std::string> ids;
    std::string twice;
    for (const Func& f : all.all)
        if (f.from == ROW) {
            if (!f.mod.empty()) ++count[f.mod], ++n;
            if (!ids.insert(f.id + "\t" + (f.mod.empty() ? f.sub : f.part + "/" + f.section)).second) twice += f.id + " ";
        }
    std::string list;
    for (const auto& [mod, some] : count) list += mod + " " + std::to_string(some) + ", ";
    std::printf("shipped rows: %d of mods: %s\n", n, list.c_str());
    check("shipped: the mods have hundreds of rows, none twice", n > 400 && twice.empty(), twice);
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("launchkeystest <empty folder> <source folder>"), 2;
    const fs::path dir = fs::path(argv[1]) / "launchkeystest";
    std::error_code e;
    fs::remove_all(dir, e);
    boards();
    modsKeys(argc > 2 ? fs::path(argv[2]) : fs::path());
    game(dir / "game");
    menuAndMods(dir / "menu");
    rows(dir / "rows", argc > 2 ? fs::path(argv[2]) : fs::path());
    fs::remove_all(dir, e);
    return vtest::finish("launchkeystest");
}
