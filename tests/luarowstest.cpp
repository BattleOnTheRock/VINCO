// vh.row on the rows of the menu: menu/lua/menu_rows.inc, the real file, with the real host and real mods over a small menu. The
// function of a row may build the page again while the mod still waits for its answer, and may switch that very mod off (SPEC 8.2).
// With it the switch of a mod (menu/lua/mod_switch.inc) and its first guide on the real card (menu/guide_card.inc): a mod that another
// one switches on starts when that one is through, and one whose file another program holds when that file is free. What is said and shown
// has to wait for it.
#include <windows.h>

#include "../menu/events_core.h"
#include "../menu/file_core.h"
#include "../menu/hud_scene.h"
#include "../menu/key_names.h"
#include "../menu/last_run.h"
#include "../menu/lua/inside.h"
#include "../menu/mod_index.h"
#include "../menu/mod_links_view.h"
#include "../menu/mod_foreign.h"
#include "../menu/mod_profiles.h"
#include "../menu/mod_text.h"
#include "../menu/page_rows.h"

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "support/check.h"
#include "support/fake_game.h"
#include "support/own_mods.h"
#include "support/temp_folder.h"

namespace {
// ---- The menu, as far as menu_rows.inc reaches into it ----------------------------------------------------------------------
struct RdTab { int page = -1; std::string name; };
enum { MODS_P, BUILTIN_P, VIEW_P, VIEW_TAB_P, kPages };
MenuBook g_book{std::vector<MenuSheet>(kPages)};
std::vector<RdTab> g_rdTabs = {{-1, "Built-in"}, {BUILTIN_P, "Built-in"}, {VIEW_TAB_P, "View"}};
std::set<const bool*> g_rdByMod;
bool g_labsEnabled = false;
std::vector<std::string> g_logged;
void logLine(const char* text) { g_logged.push_back(text); }
namespace vhui { std::string stripLab(const std::string& s) { return s.rfind("[Lab] ", 0) == 0 ? s.substr(6) : s; } }
template <class Fn, class Value> void callRow(Fn fn, Value value) { if (fn) fn(value); }
MenuRow* rowOf(int page, const std::string& label) {
    for (MenuRow& it : g_book.sheets[static_cast<size_t>(page)].rows)
        if (!it.read.heading && vhui::stripLab(it.caption) == label) return &it;
    return nullptr;
}
MenuRow* rdPartTarget(const RdPart& p) { return p.kind == 3 ? nullptr : rowOf(p.page, p.label); }
MenuRow* rdRefTarget(const MenuRow& it) { return it.stands.page >= 0 ? rowOf(it.stands.page, it.stands.caption) : nullptr; }

// The rows of before are gone in the menu. Here they stay, but say the wrong thing: whoever still reads them is caught.
std::deque<std::vector<MenuRow>> g_gone;
std::deque<bool> g_wrongFlags;
std::deque<int> g_wrongValues;
void replacePageItems(int page, std::vector<MenuRow> items) {
    std::vector<MenuRow>& rows = g_book.sheets[static_cast<size_t>(page)].rows;
    for (MenuRow& old : rows) {
        if (old.onOff.at) old.onOff.at = &g_wrongFlags.emplace_back(!*old.onOff.at);
        if (old.oneOf.at) old.oneOf.at = &g_wrongValues.emplace_back(*old.oneOf.at + 1);
        for (std::string& option : old.oneOf.texts) option = "GONE";
        old.caption = "GONE";
    }
    g_gone.push_back(std::move(rows));
    rows = std::move(items);
}
namespace vhsaves { bool rowMay(const MenuRow& row, std::string* why) { return row.caption != "In the save" || (*why = "protected", false); } }  // save_pages.inc
namespace vhupdate { bool g_atStart = false, g_beta = false; }
bool asksForUpdates(const MenuRow& row) { return row.onOff.at == &vhupdate::g_atStart || row.onOff.at == &vhupdate::g_beta || row.caption.rfind("Check for updates now", 0) == 0; }  // as in menu.cpp
#include "../menu/lua/menu_rows.inc"

// ---- The host over it -------------------------------------------------------------------------------------------------------
struct Game : ScriptedGame {
    bool runRow(const std::string& tab, const std::string& row, int mode, int value, int* state, std::string* why) override { return vhlua::useRow(tab, row, mode, value, state, why); }
} g_game;
lh::Host g_lua(g_game);
size_t modNumber(const std::string& folder) {
    for (size_t i = 0; i < g_lua.mods().size(); ++i) if (g_lua.mods()[i]->folder == folder) return i;
    return SIZE_MAX;
}
bool on(const std::string& folder) { return modNumber(folder) != SIZE_MAX && g_lua.mods()[modNumber(folder)]->on; }

// ---- What else the switch of a mod reaches ------------------------------------------------------------------------------------
vtest::TempFolder g_folder("vinco-luarows");
std::filesystem::path menuFile(const wchar_t* name) { return g_folder.path() / name; }
std::string vkName(int vk) { return "key " + std::to_string(vk); }
namespace vhmodlib { std::string pathNow(std::string text) { return text; } }
namespace vhlua { std::map<std::string, bool> modChoices(const std::string&) { return {}; } }  // the file of the choices: tests/luagametest.cpp
bool g_luaChoicesUnread = false;
#include "../menu/forward/L-F.choices.inc"
#include "../menu/forward/L-F.keys.inc"
#include "support/guide_card.h"
std::vector<std::string> g_said;
void notify(const std::string& words) { g_said.push_back(words); }
std::string shorten(const std::string& words, size_t most) { return words.substr(0, most); }
int g_written = 0;
void liftLuaDim() {}
void writeLuaChoices() { ++g_written; }
size_t g_luaMod = 0, g_luaPage = 0;
void rebuildLuaPage() {}
void rebuildLuaModsPage();
#include "../menu/kept_file.h"
bool g_luaReload = false;
#include "../menu/lua/mod_start.inc"
#include "../menu/lua/mod_switch.inc"
namespace vhmodlib {  // the sets of the mod library
bool g_ixDirty = false;
#include "../menu/lua/mod_set.inc"
// and what belongs together: the real mod_links_page.inc over an index made here
struct { std::vector<vhmods::Entry> entries; } g_ix;
vhmods::Library g_lib;
enum { C_LINKS = 1 };
size_t modOfFolder(const std::string& folder) { return modNumber(folder); }
std::string readSmall(const std::filesystem::path& path, size_t = 0) { std::ifstream in(path, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
void switchMod(size_t i, bool want) { switchLuaMod(i, want); }
bool mayChangeLibrary() { return true; }
int g_librarySaved = 0;
bool saveLibrary() { return ++g_librarySaved, true; }
struct LinkHit { int what, index; };
std::vector<LinkHit> g_linkHits;
void hit(const vhlinks::Rect&, int, int index) { g_linkHits.push_back({index / 256, index % 256}); }
void ensureIndex() {
    g_ix.entries.clear();
    for (const auto& m : g_lua.mods()) {
        vhmods::Entry e;
        e.key = e.folder = e.name = m->folder, e.on = m->on;
        g_ix.entries.push_back(e);
        if (m->folder != "better-life") continue;
        for (const char* name : {"First part", "Second part", "Third part"}) {
            vhmods::Entry p;
            size_t at = 0;
            const lh::Item* const it = partRowOf(*m, name, &at);
            p.folder = m->folder, p.name = name, p.part = true, p.on = it && *it->on;
            g_ix.entries.push_back(p);
        }
    }
}
#include "../menu/lua/mod_links_page.inc"
}  // namespace vhmodlib

// A switch for each mod, a choice of one, and the cards that use them: as rebuildLuaModsPage and rebuildBuiltinModsPage build them.
std::map<std::string, bool> g_luaSwitch;
int g_pick = 0, g_built = 0;
void rebuildLuaModsPage() {
    ++g_built;
    std::vector<MenuRow> rows, cards;
    const auto card = [&cards](const std::string& name, const char* text) {
        MenuRow& it = cards.emplace_back();
        it.caption = name + "  (in testing)", it.stands.parts.push_back({2, MODS_P, name, text});
    };
    std::vector<std::string> names;
    for (size_t i = 0; i < g_lua.mods().size(); ++i) {
        const auto& mod = g_lua.mods()[i];
        bool& flag = g_luaSwitch[mod->folder];
        flag = !mod->switchedOff;
        MenuRow& it = rows.emplace_back();
        it.caption = mod->name, it.onOff.at = &flag;
        it.onOff.then = [i](bool want) { switchLuaMod(i, want); };
        card(mod->name, "ON");
        names.push_back(mod->name);
    }
    MenuRow& pick = rows.emplace_back();
    pick.caption = "Mod", pick.oneOf.at = &g_pick, pick.oneOf.texts = names, pick.oneOf.then = [](int) { rebuildLuaModsPage(); };
    card("Mod", "MOD");
    MenuRow& reload = rows.emplace_back();
    reload.caption = "Again", reload.button.run = [] { rebuildLuaModsPage(); };
    card("Again", "RUN");
    MenuRow& fresh = rows.emplace_back();
    fresh.caption = "Reload this mod", fresh.button.run = [] { reloadLuaMod(static_cast<size_t>(g_pick)); };
    card("Reload this mod", "RUN");
    replacePageItems(MODS_P, std::move(rows));
    replacePageItems(BUILTIN_P, std::move(cards));
}

bool g_clock = false, g_stubborn = false;
int g_units = 0, g_less = 0;
void buildView() {
    const auto add = [](const char* label, auto fill) {
        MenuRow& it = g_book.sheets[VIEW_P].rows.emplace_back();
        it.caption = label;
        fill(it);
        MenuRow& shown = g_book.sheets[VIEW_TAB_P].rows.emplace_back();
        shown.caption = label, shown.stands.page = VIEW_P, shown.stands.caption = vhui::stripLab(label);
    };
    add("Clock", [](MenuRow& i) { i.onOff.at = &g_clock; });
    add("Stubborn", [](MenuRow& i) { i.onOff.at = &g_stubborn, i.onOff.then = [](bool) { g_stubborn = false; }; });
    add("Units", [](MenuRow& i) { i.oneOf.at = &g_units, i.oneOf.texts = {"Miles", "Kilometres", "Knots"}; });
    add("Fewer", [](MenuRow& i) {
        i.oneOf.at = &g_less, i.oneOf.texts = {"A", "B", "C"};
        i.oneOf.then = [](int) { g_less = 7, rowOf(VIEW_P, "Fewer")->oneOf.texts = {"A", "B"}; };
    });
    add("Danger", [](MenuRow& i) { i.onOff.at = &g_clock, i.held.reach = "much"; });
    add("In the save", [](MenuRow& i) { i.onOff.at = &g_clock; });
    add("Asks", [](MenuRow& i) { i.button.run = [] {}, i.held.question = "Sure?"; });
    add("Off", [](MenuRow& i) { i.button.run = [] {}, i.held.locked = true; });
    add("[Lab] Try", [](MenuRow& i) { i.onOff.at = &g_clock, i.held.lab = true, i.held.locked = true; });
    add("Nothing", [](MenuRow&) {});
}

std::string answers() {  // what the mods said with vh.log since the last call
    std::string all;
    for (const std::string& l : std::exchange(g_game.lines, {}))
        if (l.rfind("Lua ", 0) == 0 && l.rfind("Lua mod ", 0) != 0) all += (all.empty() ? "" : "; ") + l.substr(4);
    return all;
}
std::string key(int vk) { return g_lua.hotkey(vk), answers(); }
bool is(const char* what, const std::string& got, const std::string& wanted) { return check(what, got == wanted, "\"" + got + "\", not \"" + wanted + "\""); }
void nextTick() {
    g_game.clock += 20, g_lua.frame();
    if (g_lua.takeWishes().rebuild) rebuildLuaModsPage();
    tellLuaSwitches();
}
std::string lastLog() { return g_logged.empty() ? "" : g_logged.back(); }
void putMod(const std::string& folder, const std::string& code, const std::string& more = "") {
    g_folder.put(folder + "/main.lua", code), g_folder.put(folder + "/manifest.ini", "permissions = menu\nname = " + folder.substr(folder.find('/') + 1) + "\n" + more);
}
std::string said() {  // to the player since the last call
    std::string all;
    for (const std::string& one : std::exchange(g_said, {})) all += (all.empty() ? "" : "; ") + one;
    return all;
}

// ---- The first guide of a mod -------------------------------------------------------------------------------------------------
// The mods dog and cat have a key and a guide that names it; old needs a later VINCO.
int waitsForKey() { return vhguide::cardOn() ? vhguide::g_card.steps[vhguide::g_card.at].vk : -1; }  // -1: no card
std::string cardAfterAWhile() {  // the step to try, some time later and without its key
    vhguide::g_card.shownAt -= 1000, vhguide::cardTick();
    return (vhguide::g_card.doneAt ? "done: " : "waits: ") + onCard();
}
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
void newPlayer() {  // nothing is switched on, no guide was seen, no card
    vhguide::cardClose();
    for (const char* name : {"cat", "dog", "old", "eager"}) switchLuaMod(modNumber(name), false);
    nextTick();
    vhguide::g_seen.clear(), g_said.clear(), g_game.lines.clear(), g_game.told.clear(), g_logged.clear();
    check("a new player", !vhguide::cardOn() && g_luaSwitched.empty() && !on("dog") && !on("cat"));
}
void byHand(const std::string& name, bool want) {  // the player's click on the row
    MenuRow* const row = rowOf(MODS_P, name);
    *row->onOff.at = want;
    callRow(row->onOff.then, want);
}
void firstGuides() {
    const char* const dogCard = "Press|Num 5|:|the|dog|comes.|";
    const char* const catCard = "Press|Num 6|:|the|cat|comes.|";
    for (const std::string name : {"dog", "cat"}) {
        putMod("guides/" + name, "local p = vh.page('" + name + "') p:key('call', 'Call it', '" + (name == "dog" ? "NUMPAD5" : "NUMPAD6") + "', function() end)", "default = off\n");
        g_folder.put("guides/" + name + "/guide.txt", "title: Your " + name + "\ndo key call: Press {call}: the " + name + " comes.\nHave fun.\n");
    }
    putMod("guides/old", "vh.log('never')", "default = off\nmin_vinco = 99.0.0\n");
    g_folder.put("guides/old/guide.txt", "Never shown.\n");
    putMod("guides/eager", "vh.row('Built-in', 'cat', true)", "default = off\n");  // at its start
    g_folder.put("guides/eager/guide.txt", "Eager is on.\n");
    putMod("guides/boss", R"(
vh.hotkey('F1', function() vh.row('Built-in', 'dog', true) end)
vh.hotkey('F2', function() vh.row('Built-in', 'dog', true) vh.row('Built-in', 'cat', true) end)
vh.hotkey('F3', function() vh.row('Built-in', 'old', true) end)
vh.hotkey('F4', function() vh.row('Built-in', 'dog', true) vh.row('Built-in', 'dog', false) end)
vh.hotkey('F5', function() vh.row('Built-in', 'dog', false) vh.row('Built-in', 'dog', true) end)
vh.hotkey('F6', function() vh.row('Built-in', 'Reload this mod') end)
)");
    g_lua.loadAll((g_folder.path() / "guides").wstring()), g_lua.takeWishes(), rebuildLuaModsPage();
    check("five mods, one runs", g_lua.mods().size() == 5 && on("boss") && !on("dog") && !on("cat"));

    newPlayer();
    const int written = g_written;
    byHand("dog", true);
    is("by the player: said at once", said(), "Lua mod dog: on");
    check("and the guide plays at once, with the mod's key", waitsForKey() == VK_NUMPAD5 && has(onCard(), dogCard) && vhguide::g_seen.count("dog"), onCard());
    check("the choice is written", g_written == written + 1);

    newPlayer();
    g_lua.hotkey(VK_F1);
    check("by another mod: nothing is said, no guide plays and none counts as seen before the tick is over", said().empty() && !vhguide::cardOn() && vhguide::g_seen.empty() && g_luaSwitched.size() == 1);
    nextTick();
    is("when it runs the player hears of it", said(), "Lua mod dog: on");
    check("and the guide knows its key", on("dog") && waitsForKey() == VK_NUMPAD5 && has(onCard(), dogCard), onCard());
    const std::string later = cardAfterAWhile();
    check("a step to try waits for the key", has(later, "waits: ") && has(later, "Try it now"), later);
    g_keyDown = VK_NUMPAD5, vhguide::cardTick(), g_keyDown = 0;
    check("and is done with it", has(onCard(), "Done|") && vhguide::g_seen.count("dog"), onCard());
    nextTick(), nextTick();
    check("said once", said().empty() && g_luaSwitched.empty());

    newPlayer();
    g_lua.hotkey(VK_F2), nextTick();
    is("two at once: both are said", said(), "Lua mod dog: on; Lua mod cat: on");
    check("the first guide is on the card, the second one waits and does not count as seen", has(onCard(), dogCard) && !vhguide::g_seen.count("cat") && g_luaSwitched.size() == 1, onCard());
    nextTick();
    check("as long as the first one is on it", has(onCard(), dogCard) && said().empty(), onCard());
    vhguide::cardClose(), nextTick();
    check("then it comes, with its own key", waitsForKey() == VK_NUMPAD6 && has(onCard(), catCard) && vhguide::g_seen.count("cat") && g_luaSwitched.empty(), onCard());

    newPlayer();
    vhguide::g_style = 1;  // the game's hint box
    g_lua.hotkey(VK_F2), nextTick(), nextTick();
    check("hint box: the second guide waits as well", vhguide::g_queue.size() == 2 && has(vhguide::g_queue[0].title, "Your dog") && !vhguide::g_seen.count("cat"));
    vhguide::g_queue.clear(), vhguide::g_shown = 7, vhguide::g_shownUntil = GetTickCount64() + 60000, nextTick();
    check("hint box: also while its last step stands", vhguide::g_queue.empty() && !vhguide::g_seen.count("cat"));
    vhguide::stop(), nextTick();
    check("hint box: then it comes", vhguide::g_queue.size() == 2 && has(vhguide::g_queue[0].title, "Your cat"));
    vhguide::stop(), vhguide::g_style = 0;

    newPlayer();
    g_lua.hotkey(VK_F2), nextTick(), said();
    byHand("cat", false);
    vhguide::cardClose(), nextTick();
    is("switched off while its guide waits: said, and no guide", said(), "Lua mod cat: off");
    check("nothing is left of it", !vhguide::cardOn() && !vhguide::g_seen.count("cat") && g_luaSwitched.empty());

    newPlayer();
    g_lua.hotkey(VK_F3), nextTick();
    is("one that cannot start: said as it is, not as on", said(), "Lua mod old: could not start - needs VINCO 99.0.0 or newer (this is 1.0.0)");
    check("without a guide, and none counts as seen", !vhguide::cardOn() && vhguide::g_seen.empty() && g_luaSwitched.empty());

    newPlayer();
    g_lua.hotkey(VK_F4), nextTick();
    is("on and off in one go: only the last one is said", said(), "Lua mod dog: off");
    check("and no guide plays", !vhguide::cardOn() && vhguide::g_seen.empty());
    byHand("dog", true), vhguide::cardClose(), vhguide::g_seen.clear(), said();
    g_lua.hotkey(VK_F5), nextTick();
    is("off and on in one go", said(), "Lua mod dog: on");
    check("its guide, from the pages it has now", waitsForKey() == VK_NUMPAD5, onCard());

    newPlayer();
    byHand("eager", true);
    is("a mod that switches another one on at its start", said(), "Lua mod eager: on");
    check("its own guide first", has(onCard(), "Eager|is|on.|") && !vhguide::g_seen.count("cat"), onCard());
    nextTick(), nextTick();
    is("then the player hears of the other one", said(), "Lua mod cat: on");
    vhguide::cardClose(), nextTick();
    check("and its guide follows", has(onCard(), catCard), onCard());

    newPlayer();
    byHand("dog", true), vhguide::cardClose(), vhguide::g_seen.clear(), said();
    g_pick = static_cast<int>(modNumber("dog")), g_lua.hotkey(VK_F6);
    check("reload by a mod: not said before it is done", said().empty() && g_luaSwitched.size() == 1);
    nextTick();
    is("reload by a mod", said(), "Lua mod dog: reloaded");
    check("which is no first switching on", on("dog") && !vhguide::cardOn() && vhguide::g_seen.empty() && g_luaSwitched.empty());
    g_folder.put("guides/dog/manifest.ini", "name = dog\nmin_vinco = 99.0.0\n");
    g_lua.hotkey(VK_F6), nextTick();
    is("reload by a mod: it does not run any more", said(), "Lua mod dog: failed - needs VINCO 99.0.0 or newer (this is 1.0.0)");
    reloadLuaMod(modNumber("dog"));
    is("reload by the player: said at once", said(), "Lua mod dog: failed - needs VINCO 99.0.0 or newer (this is 1.0.0)");
    g_folder.put("guides/dog/manifest.ini", "name = dog\n");

    newPlayer();
    byHand("cat", true), said();
    {
        const HANDLE other = CreateFileW((g_folder.path() / "guides/cat/manifest.ini").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        byHand("cat", false);
        is("switched off while another program holds its manifest: off is off", said(), "Lua mod cat: off");
        CloseHandle(other);
    }

    newPlayer();
    g_folder.put("nothing/readme.txt", "no mod here");
    g_lua.hotkey(VK_F1), g_lua.loadAll((g_folder.path() / "nothing").wstring()), nextTick();
    check("the mod is gone before anything was said", g_lua.mods().empty() && said().empty() && g_luaSwitched.empty() && !vhguide::cardOn());
    switchLuaMod(3, true), reloadLuaMod(3);
    check("a number nobody has", said().empty());
}

// ---- Another program holds a file of the mod (SPEC 2.4) -------------------------------------------------------------------------
struct Holder {  // as a virus scanner, a backup or an editor that is writing
    HANDLE it;
    explicit Holder(const std::string& file) : it(CreateFileW((g_folder.path() / file).c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr)) {
        check("the file is held", it != INVALID_HANDLE_VALUE, file);
    }
    ~Holder() { CloseHandle(it); }
};
void tryAgain() { g_lua.inside().nextTry = 0, nextTick(); }  // the second is over
void muchLater() { for (auto& one : g_lua.inside().waiting) one.since -= 5000; tryAgain(); }
std::string hostSaid() {
    std::string all;
    for (const std::string& one : std::exchange(g_game.told, {})) all += (all.empty() ? "" : "; ") + one;
    return all;
}
bool quiet() { return said().empty() && hostSaid().empty() && !vhguide::cardOn() && vhguide::g_seen.empty(); }
void heldFiles() {
    const char* const dogCard = "Press|Num 5|:|the|dog|comes.|";
    const char* const catCard = "Press|Num 6|:|the|cat|comes.|";
    g_folder.put("guides/dog/store.json", "{\"n\":1}");
    g_lua.loadAll((g_folder.path() / "guides").wstring()), g_lua.takeWishes(), rebuildLuaModsPage();
    for (const std::string file : {"store.json", "manifest.ini", "main.lua"})
        for (const bool byMod : {false, true}) {
            const std::string how = file + (byMod ? " held, switched on by a mod: " : " held, switched on by the player: ");
            newPlayer();
            {
                const Holder other("guides/dog/" + file);
                if (byMod) g_lua.hotkey(VK_F1), nextTick();
                else byHand("dog", true);
                check((how + "nothing is said, it is not known yet whether it will run").c_str(), !on("dog") && quiet() && g_luaSwitched.size() == 1);
                tryAgain(), tryAgain();
                check((how + "nor while the host tries again").c_str(), !on("dog") && quiet() && g_luaSwitched.size() == 1);
            }
            nextTick();
            check((how + "free again, but it is not its turn").c_str(), !on("dog") && quiet());
            tryAgain();
            is((how + "when it runs the player hears of it").c_str(), said() + hostSaid(), "Lua mod dog: on");
            check((how + "and its first guide plays, with its key").c_str(), on("dog") && waitsForKey() == VK_NUMPAD5 && has(onCard(), dogCard) && vhguide::g_seen.count("dog"), onCard());
            nextTick(), tryAgain();
            check((how + "once").c_str(), said().empty() && hostSaid().empty() && g_luaSwitched.empty());
        }

    newPlayer();
    {
        const Holder other("guides/dog/store.json");
        byHand("dog", true), muchLater();
        check("held for five seconds: the host says that it waits, and nobody that it could not start", hostSaid() == "Lua mod dog waits: store.json is in use by another program" && said().empty() && !vhguide::cardOn());
        tryAgain();
        check("that is said once", quiet());
    }
    tryAgain();
    check("then the host says that it runs, and nobody says it a second time", hostSaid() == "Lua mod dog runs now" && said().empty() && on("dog"));
    check("its first guide plays all the same", waitsForKey() == VK_NUMPAD5 && vhguide::g_seen.count("dog") && g_luaSwitched.empty(), onCard());
    byHand("dog", false), byHand("dog", true);
    is("the next switch is told as usual", said(), "Lua mod dog: off; Lua mod dog: on");

    newPlayer();
    {
        const Holder other("guides/dog/main.lua");
        g_lua.hotkey(VK_F2), nextTick();
        is("two at once, one of them waits: the other one is told and shown", said(), "Lua mod cat: on");
        check("with its guide", has(onCard(), catCard) && !vhguide::g_seen.count("dog") && g_luaSwitched.size() == 1, onCard());
    }
    tryAgain();
    is("the one that waited is told when it runs", said(), "Lua mod dog: on");
    check("its guide waits for the other one", has(onCard(), catCard) && !vhguide::g_seen.count("dog"), onCard());
    vhguide::cardClose(), nextTick();
    check("and follows", has(onCard(), dogCard) && g_luaSwitched.empty(), onCard());

    newPlayer();
    {
        const Holder other("guides/dog/main.lua");
        byHand("dog", true);
        g_folder.put("guides/dog/manifest.ini", "name = dog\nmin_vinco = 99.0.0\n");
    }
    tryAgain();
    is("free, but it cannot start: now the player hears why", said(), "Lua mod dog: could not start - needs VINCO 99.0.0 or newer (this is 1.0.0)");
    check("and no guide", !vhguide::cardOn() && vhguide::g_seen.empty() && g_luaSwitched.empty());
    g_folder.put("guides/dog/manifest.ini", "name = dog\n");

    newPlayer();
    {
        const Holder other("guides/dog/manifest.ini");
        byHand("dog", true);
        check("its switch in the menu is on meanwhile", g_luaSwitch["dog"]);
        byHand("dog", false);
        is("switched off while it waits", said(), "Lua mod dog: off");
        check("its switch in the menu too, although nobody can read its manifest", !g_luaSwitch["dog"] && g_luaSwitched.empty());
        muchLater();
        check("no word about a file nobody waits for", quiet());
    }
    tryAgain();
    check("and it stays off", !on("dog") && quiet());

    newPlayer();
    byHand("dog", true), vhguide::cardClose(), vhguide::g_seen.clear(), said();
    {
        const Holder other("guides/dog/main.lua");
        reloadLuaMod(modNumber("dog"));
        check("reload: it has not failed, it waits", !on("dog") && quiet() && g_luaSwitched.size() == 1);
        reloadLuaMod(modNumber("dog"));
    }
    tryAgain();
    is("reload: told when it runs, once for two of them", said() + hostSaid(), "Lua mod dog: reloaded");
    check("reload: no first switching on", on("dog") && !vhguide::cardOn() && vhguide::g_seen.empty() && g_luaSwitched.empty());

    newPlayer();
    {
        const Holder other("guides/dog/store.json");
        byHand("dog", true), reloadLuaMod(modNumber("dog"));
        check("switched on, and loaded again before it ran: nothing is said yet", quiet());
    }
    reloadLuaMod(modNumber("dog")), nextTick();
    is("one message for both", said() + hostSaid(), "Lua mod dog: on");
    check("and the guide of the first time", waitsForKey() == VK_NUMPAD5 && g_luaSwitched.empty(), onCard());

    // Live reload: an editor holds main.lua while it saves.
    vhguide::cardClose(), vhguide::g_seen.clear();
    const std::string code = g_folder.read("guides/dog/main.lua");
    g_folder.put("guides/dog/main.lua", code + " -- 1"), reloadSavedLuaMods();
    is("live reload: told at once", said(), "Live reload: dog reloaded");
    check("live reload: runs, without a guide", on("dog") && !vhguide::cardOn() && g_luaSwitched.empty());
    reloadSavedLuaMods();
    check("live reload: nothing is new", said().empty());
    g_folder.put("guides/dog/main.lua", code + " -- 12");
    {
        const Holder editor("guides/dog/main.lua");
        reloadSavedLuaMods();
        check("live reload while the editor holds the file: it has not failed, it waits", !on("dog") && quiet() && g_luaSwitched.size() == 1);
        reloadSavedLuaMods(), tryAgain();
        check("live reload: asked again meanwhile, nothing more is said", quiet() && g_luaSwitched.size() == 1);
    }
    tryAgain();
    is("live reload: told when it runs", said() + hostSaid(), "Live reload: dog reloaded");
    check("live reload: once", on("dog") && g_luaSwitched.empty() && !vhguide::cardOn());
    g_folder.put("guides/dog/main.lua", "x = = 1"), reloadSavedLuaMods();
    check("live reload: a mod with a fault has failed", has(said(), "Live reload: dog failed - ") && !on("dog") && g_luaSwitched.empty());
    g_folder.put("guides/dog/main.lua", code + " -- 123");
    {
        const Holder editor("guides/dog/main.lua");
        reloadSavedLuaMods();
        g_lua.setOn(modNumber("dog"), false), hostSaid();  // as a set of the library does it: it has a message of its own
        nextTick();
        check("live reload: switched off by somebody else meanwhile: no word of it", said().empty() && g_luaSwitched.empty());
    }
    g_folder.put("guides/dog/main.lua", code);

    newPlayer();
    {
        const Holder other("guides/dog/store.json");
        byHand("dog", true);
        g_lua.loadAll((g_folder.path() / "guides").wstring()), nextTick();
        check("all mods loaded again while it waits: it waits on", !on("dog") && said().empty() && g_luaSwitched.size() == 1);
    }
    tryAgain();
    is("and is told when it runs", said() + hostSaid(), "Lua mod dog: on");
    check("with its guide", waitsForKey() == VK_NUMPAD5 && g_luaSwitched.empty(), onCard());

    // A set of the mod library wants it off, and it does not run just then.
    const auto useSet = [](const std::map<std::string, bool>& set) { vhmodlib::g_pendingSet = set, vhmodlib::g_pendingName = "Quiet", vhmodlib::applyPendingSet(); };
    newPlayer();
    {
        const Holder other("guides/dog/main.lua");
        byHand("dog", true);
        const int written = g_written;
        useSet({{"boss", true}, {"dog", false}, {"cat", false}, {"nobody", false}});
        is("a set switches off a mod that waits, and only that one", said(), "Set \"Quiet\": 1 mod switched");
        const auto choice = g_lua.choices().find("dog");
        check("a set: its choice is off and written", choice != g_lua.choices().end() && !choice->second && !g_luaSwitch["dog"] && g_written == written + 1 && vhmodlib::g_ixDirty);
    }
    nextTick(), tryAgain();
    check("a set: it stays off when its file is free", !on("dog") && on("boss") && !vhguide::cardOn() && g_luaSwitched.empty());
    said(), useSet({{"dog", false}});
    is("a set: used again, nothing is left to do", said(), "Set \"Quiet\": 0 mods switched");

    newPlayer();
    const std::string good = g_folder.read("guides/dog/main.lua");
    g_folder.put("guides/dog/main.lua", "error('stop')");
    byHand("dog", true), said();
    check("a mod with a fault: it does not run, its choice is on", !on("dog") && g_lua.choices().at("dog") && !g_lua.mods()[modNumber("dog")]->switchedOff);
    useSet({{"dog", false}});
    check("a set switches it off as well", said() == "Set \"Quiet\": 1 mod switched" && !g_lua.choices().at("dog") && g_lua.mods()[modNumber("dog")]->switchedOff);
    g_folder.put("guides/dog/main.lua", good);
    useSet({{"dog", true}});
    check("a set switches it on", said() == "Set \"Quiet\": 1 mod switched" && on("dog") && g_lua.choices().at("dog"));
    useSet({{"dog", true}});
    check("a set leaves one that runs alone", said() == "Set \"Quiet\": 0 mods switched" && on("dog"));
    useSet({});
    is("a set: none was chosen", said(), "Choose a set on MODS > Library > Profiles first");
}

// ---- A profile: mods, parts and settings in one step, and one step back ----------------------------------------------------------
void profiles() {
    using namespace vhmodlib;
    const auto put = [](const char* name, const std::string& code, const char* more) { g_folder.put(std::string("profiles/") + name + "/main.lua", code), g_folder.put(std::string("profiles/") + name + "/manifest.ini", more); };
    put("card", "cfg = vh.settings{{id = 'size', label = 'Size', min = 1, max = 9}, {id = 'k', label = 'Key', type = 'key', default = 'F7'}, changed = function(id, v) vh.log('card', id, v) end}", "name = Card\ndefault = off\n");
    put("row", "local p = vh.page('Row') p:toggle('Loud', false, function(v) vh.log('loud', v) end) p:toggle('On duty', false, function(v) vh.log('duty', v) end) p:no_profile()", "name = Row\n");
    put("set", "vh.bundle{{id = 'a', name = 'First part', on = true}, {id = 'b', name = 'Second part'}}", "name = Set\n");
    put("late", "vh.page('Late'):toggle('Flag', false, function(v) vh.log('flag', v) end)", "name = Late\nrequires = card\n");
    put("far", "vh.log('far')", "name = Far\n");
    for (const char* id : {"a", "b"}) g_folder.put(std::string("profiles/set/parts/") + id + "/main.lua", "vh.log(vh.part.id, 'here')");
    g_lua.setChoices({}), g_lua.loadAll((g_folder.path() / "profiles").wstring()), nextTick(), said();
    const auto on = [](const char* folder) { return g_lua.mods()[modNumber(folder)]->on; };
    check("before: what the manifests say", !on("card") && on("row") && on("set") && !on("late") && on("far"));

    vhmods::Profile p;
    p.name = "Mine", p.restOff = true;
    p.mods["card"].on = true, p.mods["card"].hasSettings = true, p.mods["card"].settings = "{\"size\":4}";
    p.mods["row"].on = true, p.mods["row"].rows = {{"Row", "Loud", "on"}, {"Row", "On duty", "on"}, {"Row", "Gone", "on"}};
    p.mods["set"].on = true, p.mods["set"].parts = {{"First part", false}, {"Second part", true}};
    p.mods["late"].on = true, p.mods["late"].rows = {{"Late", "Flag", "on"}};
    p.mods["nobody"].on = true;
    std::string why;
    vhmods::Profile read;
    check("a profile: written and read back", vhmods::parseProfile(vhmods::writeProfile(p), &read, &why) && read.mods.size() == 5 && read.mods["set"].parts["Second part"], why);
    g_game.lines.clear();
    g_pendingProfile = read, applyPendingProfile(), nextTick();
    is("a profile: said in one line", said(), "Profile \"Mine\": 2 mods switched, 4 settings changed. 2 settings are not in this version of the mods");
    check("a profile: its mods run, one it does not name does not", on("card") && on("row") && on("set") && on("late") && !on("far"));
    check("a profile: settings, rows and parts", g_lua.settings(modNumber("card")).find("\"size\":4") != std::string::npos && g_game.wasLogged("loud\ttrue") && g_game.wasLogged("b\there") && g_game.wasLogged("flag\ttrue") &&
                                                      !g_game.wasLogged("duty") && !g_game.wasLogged("a\there"));
    check("a profile: the key of the mod is its own still", g_lua.hotkey(VK_F7) || g_lua.mods()[modNumber("card")]->pages[0].rows[1].vk == VK_F7);
    int missing = 0;
    check("a profile: used again it changes nothing", vhmods::changesOf(read, profileOfNow(true), &missing).empty() && missing == 1);

    g_game.lines.clear();
    undoProfile(), nextTick();
    is("one step back: said", said(), "Your mods are as they were before \"Mine\"");
    check("one step back: everything as before", !on("card") && on("row") && on("set") && !on("late") && on("far") && g_game.wasLogged("loud\tfalse") && g_game.wasLogged("a\there"));
    g_profileBefore = {}, g_profileBeforeRead = false;  // the game was started again meanwhile
    check("one step back is known after a restart", canUndoProfile() && g_profileBefore.name == "Mine");
    undoProfile(), nextTick(), said();
    check("and forward again", on("card") && on("late") && !on("far") && g_lua.settings(modNumber("card")).find("\"size\":4") != std::string::npos);

    // A mod that cannot start at once gets the rest when it does.
    p = {}, p.name = "Late", p.mods["card"].on = false, p.mods["row"].on = false;
    g_pendingProfile = p, applyPendingProfile(), nextTick(), said();
    p.mods["row"].on = true, p.mods["row"].rows = {{"Row", "Loud", "off"}};
    byHand("Row", true), nextTick(), said();
    {
        const Holder other("profiles/row/main.lua");
        byHand("Row", false), nextTick();
        g_game.lines.clear();
        g_pendingProfile = p, applyPendingProfile(), tickProfileRest();
        check("a held mod: it waits, and its settings with it", !on("row") && g_profileRest.size() == 1);
    }
    tryAgain(), tickProfileRest();
    check("a held mod: set once it runs", on("row") && g_profileRest.empty());
    said();
    applyPendingProfile();
    is("no profile was chosen", said(), "Choose a profile on MODS > Library > Profiles first");
    // the order of loading is a part of it when it says so, and one step back brings it back as well
    {
        const auto folders = [] {
            std::string out;
            for (const auto& m : g_lua.mods()) out += m->folder + " ";
            return out;
        };
        const auto loadAgain = [&] { g_luaReload = false, orderForLoading(), g_lua.loadAll((g_folder.path() / "profiles").wstring()), nextTick(), tickProfileRest(), said(); };
        loadAgain();
        const std::string normal = folders();
        vhmods::Profile o = profileOfNow(false);
        check("the order: no file, the normal one", o.hasOrder && o.order.empty() && !g_luaReload && loadedInOrder(orderables(), vhmods::arrange(orderables(), orderNow())));
        o.name = "Ordered", o.order = {"set", "row"};
        g_pendingProfile = o, applyPendingProfile();
        check("the order: a profile brings its own, and the mods are loaded again", g_luaReload && orderNow() == o.order && said().find("The mods are loaded again in its order") != std::string::npos);
        check("the order: until then it says so", !loadedInOrder(orderables(), vhmods::arrange(orderables(), orderNow())));
        const size_t rest = g_profileRest.size();
        tickProfileRest();
        check("the order: parts and rows wait for the loading", rest > 0 && g_profileRest.size() == rest);
        loadAgain();
        check("the order: loaded like it", folders().rfind("set row ", 0) == 0 && !g_profileRest.count("set") && !g_profileRest.count("row") && loadedInOrder(orderables(), vhmods::arrange(orderables(), orderNow())), folders());
        check("the order: nothing else is another one now", vhmods::changesOf(o, profileOfNow(true)).empty());
        undoProfile();
        check("the order: one step back", g_luaReload && orderNow().empty());
        loadAgain();
        check("the order: the normal one again", folders() == normal, folders());
        g_folder.put("VINCO_ModOrder.txt", "set\r\nSET\r\n\x01\r\nnobody\r\n");  // by hand
        loadAgain();
        check("the order: what somebody writes by hand counts at the next loading", folders().rfind("set ", 0) == 0, folders());
        {
            const Holder other("VINCO_ModOrder.txt");
            check("the order: a held file is left alone", !setPlayerOrder({"row"}) && orderNow().front() == "set");
            said(), loadAgain();
            check("the order: held at a loading, the known one stays", folders().rfind("set ", 0) == 0);
        }
        g_folder.put("VINCO_ModOrder.txt", std::string(700 * 1024, 'x'));
        loadAgain();
        check("the order: a file that is no list is left alone", g_orderFile.unread && !setPlayerOrder({}));
        said();
        g_folder.put("VINCO_ModOrder.txt", "");
        loadAgain();
        check("the order: an empty file is the normal order", folders() == normal);
    }
}

// ---- What belongs together: the question before a switch, and what an answer does -------------------------------------------------------
void linked() {
    using namespace vhmodlib;
    const auto put = [](const char* name, const std::string& code, const char* more) { g_folder.put(std::string("linked/") + name + "/main.lua", code), g_folder.put(std::string("linked/") + name + "/manifest.ini", more); };
    put("better-life", "vh.bundle{\n  {id = \"a\", name = \"First part\", on = true},\n  {id = \"b\", name = \"Second part\", on = true},\n  {id = \"c\", name = \"Third part\"},\n}", "name = Better Life\n");
    for (const char* id : {"a", "b", "c"}) g_folder.put(std::string("linked/better-life/parts/") + id + "/main.lua", "vh.log(vh.part.id)");
    put("job", "vh.log('job')", "name = Job\n");
    put("far", "vh.log('far')", "name = Far\ndefault = off\n");
    g_folder.put("linked/better-life/links.txt", "b | needs | a | No second.\njob | better | a | More work.\nc | needs | far | No third.\na | better | gone | Nothing.\n");
    g_lua.setChoices({}), g_lua.loadAll((g_folder.path() / "linked").wstring()), nextTick(), said();
    const auto look = [] { ensureIndex(), readLinks(); };
    const auto state = [&look](const char* id) { look(); return linkIs(id).state; };
    check("linked: a part and a mod are found", state("a") == vhlinks::ON && state("c") == vhlinks::OFF && state("job") == vhlinks::ON && state("far") == vhlinks::OFF && state("gone") == vhlinks::MISSING);
    is("linked: one that is not here has a name all the same", linkIs("gone-away").name, "Gone away");

    const size_t life = modNumber("better-life");
    check("linked: the first part goes off: the question comes", partAsksFirst(life, "First part", false) && g_linkAsk.q.open && g_linkAsk.q.hard.size() == 1 && g_linkAsk.q.soft.size() == 1 && g_linkAsk.focus == 0);
    check("linked: until an answer nothing is switched", state("a") == vhlinks::ON && state("b") == vhlinks::ON);
    check("linked: Esc", linkBack() && !g_linkAsk.q.open && !linkBack() && state("a") == vhlinks::ON);
    partAsksFirst(life, "First part", false), linkClick(vhlinks::H_BLOCK * 256);
    check("linked: a click beside it does nothing", g_linkAsk.q.open);
    linkClick(vhlinks::H_KEEP * 256), nextTick();
    check("linked: keep it", !g_linkAsk.q.open && state("a") == vhlinks::ON);
    partAsksFirst(life, "First part", false), linkClick(vhlinks::H_ONLY * 256), nextTick();
    check("linked: only this one", state("a") == vhlinks::OFF && state("b") == vhlinks::ON);
    check("linked: the check says what runs without what it needs", linksLacking().size() == 1 && linksLacking()[0].second == "First part");
    linkCard("b"), linkClick(vhlinks::H_ALL * 256), nextTick();
    check("linked: switched on from the card", state("a") == vhlinks::ON && said() == "1 switched on" && linksLacking().empty());
    partAsksFirst(life, "First part", false), linkKeys(1, false), linkKeys(1, false), linkKeys(1, false);
    check("linked: the keys stop at the last button", g_linkAsk.focus == 2);
    linkKeys(0, true), nextTick();
    check("linked: those too", state("a") == vhlinks::OFF && state("b") == vhlinks::OFF && state("job") == vhlinks::ON);
    check("linked: without the question, no key is taken", !linkKeys(1, true));

    check("linked: the third part needs a mod that is off", partAsksFirst(life, "Third part", true) && g_linkAsk.q.on && g_linkAsk.focus == 2);
    linkKeys(0, true), nextTick();
    check("linked: both run", state("c") == vhlinks::ON && state("far") == vhlinks::ON && on("far"));
    check("linked: that mod goes off: the part would stop", asksFirst("far", false) && g_linkAsk.q.hard.size() == 1);
    linkKeys(1, false), linkKeys(1, false), linkKeys(0, true), nextTick();
    check("linked: both are off", state("c") == vhlinks::OFF && state("far") == vhlinks::OFF);

    switchLinked({{"a", true}}), nextTick();
    check("linked: only something less for the job: asked", asksFirst("a", false));
    linkClick(vhlinks::H_QUIET * 256), linkBack();
    check("linked: unless the player wants no such question", g_lib.onlyStops && g_librarySaved == 1 && !asksFirst("a", false) && vhmods::parseLibrary(vhmods::writeLibrary(g_lib)).onlyStops);

    switchMod(life, false), nextTick(), look();
    check("linked: the bundle is off, and so are its parts", state("a") == vhlinks::OFF);
    switchLinked({{"c", true}, {"far", true}}), nextTick(), tickProfileRest(), nextTick();
    check("linked: a part of a bundle that was off", state("c") == vhlinks::ON && state("far") == vhlinks::ON && state("b") == vhlinks::OFF);
    linkCard("c"), g_linkHits.clear();
    g_folder.put("linked/better-life/links.txt", "\xFF|||\n"), g_links = {}, look();
    check("linked: a broken file is no link at all", g_links.book.all.empty() && !partAsksFirst(life, "First part", false) && linkCard("a").rows().empty());
}

// ---- The start of the mods: the answers of the player, and the safe start -----------------------------------------------------------
void safeStarts() {
    g_folder.put("starts/far/main.lua", "vh.log('far', vh.allowed('cash'))"), g_folder.put("starts/far/manifest.ini", "name = Far\npermissions = cash\n");
    g_folder.put("starts/taxi/main.lua", "vh.log('own')"), g_folder.put("starts/taxi/manifest.ini", "name = Taxi\nauthor = VINC\xC3\x98\n");
    const vtest::OwnModsAsNow own((g_folder.path() / "starts").wstring(), {"taxi"});  // ours by its files, not by its name (menu/mod_grants.h)
    const auto start = [] {  // the game starts: nothing is left of the session before
        g_modSaidFile = {}, g_modSaidDue = false, g_luaReload = false;
        g_modStart.until = 0, g_modStart = ModStart{};
        g_lua.setChoices({});
        beforeModsStart(), g_lua.loadAll((g_folder.path() / "starts").wstring()), afterModsStart(true), nextTick(), tickModStart();
    };
    const auto runs = [](const char* folder) { return g_lua.mods()[modNumber(folder)]->on; };
    start(), said();
    check("the first start", runs("far") && runs("taxi") && g_folder.read("VINCO_ModStart.ini").find("failed=1") != std::string::npos);
    g_lua.decide(modNumber("far"), {"cash"}), tickModStart();
    check("an answer is written at once", g_folder.read("VINCO_ModPermissions.ini").find("|cash|1") != std::string::npos, g_folder.read("VINCO_ModPermissions.ini"));
    g_game.lines.clear(), start();
    check("after one crash the mods start, with the answers", runs("far") && g_game.wasLogged("far\tfalse") && g_folder.read("VINCO_ModStart.ini").find("failed=2") != std::string::npos);
    said(), start();
    check("after the second one mods from others stay off", !runs("far") && runs("taxi") && g_lua.mods()[modNumber("far")]->waits == lh::Mod::FOR_SAFETY && !g_lua.mods()[modNumber("far")]->switchedOff);
    is("and the player hears why", said(), "The game ended twice right after mods from others had started. They stay off this time: MODS > Library starts them");
    check("the count begins anew", g_folder.read("VINCO_ModStart.ini").find("failed=0") != std::string::npos);
    endSafeStart();
    check("the player starts them", g_luaReload);
    g_lua.loadAll((g_folder.path() / "starts").wstring()), afterModsStart(false);
    check("they run", runs("far") && g_folder.read("VINCO_ModStart.ini").find("failed=1") != std::string::npos);
    g_modStart.until = GetTickCount64(), tickModStart();
    check("a minute later the start was a good one", g_folder.read("VINCO_ModStart.ini").find("failed=0") != std::string::npos);
    g_keyDown = VK_BACK, start(), g_keyDown = 0;
    is("the key held: a safe start as well", said(), "Safe start: mods from others stay off this time. MODS > Library starts them");
    check("the key held: only for this time", !runs("far") && (start(), runs("far")));
    // one of ours with a changed file: the log names the mod and the file, and in a safe start it stays off like a mod from others
    const auto logged = [](const char* text) { return std::any_of(g_logged.begin(), g_logged.end(), [text](const std::string& line) { return line.find(text) != std::string::npos; }); };
    check("ours as it came: the log has nothing to say", !logged("is not the version that came with VINCO") && logged("1 mods came with this build, known by their files"));
    g_folder.put("starts/taxi/main.lua", "vh.log('not ours any more')"), g_logged.clear(), start();
    check("a changed file: it is a mod from outside now, and the log says which file", g_lua.mods()[modNumber("taxi")]->outside && logged("Lua mod taxi is not the version that came with VINCO (main.lua was changed): it is asked about like a mod from others"));
    g_keyDown = VK_BACK, start(), g_keyDown = 0;
    check("... and a safe start keeps it off", !runs("taxi") && g_lua.mods()[modNumber("taxi")]->waits == lh::Mod::FOR_SAFETY);
    g_folder.put("starts/taxi/main.lua", "vh.log('own')"), g_logged.clear(), g_keyDown = VK_BACK, start(), g_keyDown = 0;
    check("whole again: ours again, also in a safe start", runs("taxi") && !g_lua.mods()[modNumber("taxi")]->outside && !logged("is not the version"));
    // "Without mods this time" on the launch screen: ours stay off as well, no switch is changed, and one button brings them all
    said(), vhlastrun::g_withoutMods = true, start(), vhlastrun::g_withoutMods = false;
    const auto rests = [](const char* folder) { const lh::Mod& m = *g_lua.mods()[modNumber(folder)]; return !m.on && m.waits == lh::Mod::FOR_SAFETY && !m.switchedOff; };
    is("without mods: the player hears it", said(), "This start is without mods, as you chose. MODS > Library starts them");
    check("without mods: nobody runs, ours neither, and all stay switched on", rests("far") && rests("taxi"));
    check("without mods: such a start is none that failed", g_folder.read("VINCO_ModStart.ini").find("failed=0") != std::string::npos);
    endSafeStart(), g_lua.loadAll((g_folder.path() / "starts").wstring()), afterModsStart(false);
    check("without mods: the button starts all of them", runs("far") && runs("taxi"));
    start();
    check("without mods: only for that one start", runs("far") && runs("taxi"));
    g_lua.askForOutside({}), g_modStart.good();
}
}  // namespace

// The menu asks GitHub only when the player says so: no mod does it for them.
void updates() {
    auto& rows = g_book.sheets[VIEW_P].rows;
    auto& tab = g_book.sheets[VIEW_TAB_P].rows;  // it shows the rows of the page
    const size_t before = rows.size(), shownBefore = tab.size();
    static int asked = 0;
    MenuRow one;
    one.caption = "Check for updates at start", one.onOff.at = &vhupdate::g_atStart, rows.push_back(one);
    one.caption = "Beta channel (pre-releases)", one.onOff.at = &vhupdate::g_beta, rows.push_back(one);
    MenuRow now;
    now.caption = "Check for updates now", now.button.run = [] { ++asked; }, rows.push_back(now);
    for (size_t k = before; k < rows.size(); ++k) {
        MenuRow& shown = tab.emplace_back();
        shown.caption = rows[k].caption, shown.stands.page = VIEW_P, shown.stands.caption = rows[k].caption;
    }
    for (const char* row : {"Check for updates at start", "Beta channel (pre-releases)", "Check for updates now"}) {
        int state = 0;
        std::string why;
        const bool set = vhlua::useRow("View", row, 1, 1, &state, &why), used = vhlua::useRow("View", row, 0, 0, &state, &why);
        check(std::string("a mod may not: ") + row, !set && !used && why.find("player's own") != std::string::npos, why);
    }
    check("nothing was asked, nothing switched", !asked && !vhupdate::g_atStart && !vhupdate::g_beta);
    rows.resize(before), tab.resize(shownBefore);
}

int main() {
    const auto mod = [&](const char* name, const std::string& code, const char* more = "") { putMod(std::string("rows/") + name, code, more); };
    mod("pet", "vh.on_stop(function() vh.log('bye') end) vh.log('here')", "default = off\n");
    mod("user", R"(
local function say(...) local t = table.pack(...) for i = 1, t.n do t[i] = tostring(t[i]) end vh.log(table.concat(t, ' ')) end
vh.hotkey('F1', function() say(vh.row('Built-in', 'pet', true)) say(vh.row_state('Built-in', 'pet')) end)
vh.hotkey('F2', function() say(vh.row('Built-in', 'pet', false)) say(vh.row_state('Built-in', 'pet')) end)
vh.hotkey('F3', function() say(vh.row('Built-in', 'pet')) say(vh.row('Built-in', 'pet')) say(vh.row('Built-in', 'pet')) end)
vh.hotkey('F4', function() say(vh.row('Built-in', 'Mod', 2)) say(vh.row('Built-in', 'Mod')) say(vh.row('Built-in', 'Mod', 3)) end)
vh.hotkey('F5', function() say(vh.row('Built-in', 'Again')) say(vh.row('Built-in', 'Again  (in testing) › RUN')) end)
vh.hotkey('F6', function() say(vh.row('View', 'Stubborn', true)) say(vh.row('View', 'Fewer', 3)) end)
vh.hotkey('F7', function() say(vh.row('View', 'Clock')) say(vh.row('View', 'Units', 3)) say(vh.row('View', 'Units')) say(vh.row_state('View', 'Units')) end)
vh.hotkey('F8', function() for _, r in ipairs({'Danger', 'In the save', 'Asks', 'Off', 'Try', 'Nothing', 'Unknown'}) do say(vh.row('View', r)) end say(vh.row('Views', 'Clock')) end)
vh.hotkey('F9', function() say(vh.row('Built-in', 'user', false)) say(vh.row_state('Built-in', 'user')) end)
vh.on_stop(function() vh.log('stopped') end)
)");
    g_lua.loadAll((g_folder.path() / "rows").wstring());
    buildView(), rebuildLuaModsPage(), answers();
    check("one runs, one is off", on("user") && !on("pet") && !g_luaSwitch["pet"]);

    const int built = g_built;
    is("a mod switches another one on: the answer is on, although it starts only when this one is through", key(VK_F1), "user: true true; user: true true; pet: here");
    check("the row built its page meanwhile, and the log has it", g_built == built + 1 && lastLog() == "VINCO: lua: row Built-in > pet = ON", lastLog());
    check("the switch in the menu says so too, and that a mod did it", g_luaSwitch["pet"] && g_rdByMod.count(&g_luaSwitch["pet"]));
    nextTick();
    check("it runs, and the switch stays", on("pet") && g_luaSwitch["pet"] && answers().empty());

    is("off again", key(VK_F2), "user: true false; user: true false; pet: bye");
    nextTick();
    check("it is off, the switch and its mark as well", !on("pet") && !g_luaSwitch["pet"] && !g_rdByMod.count(&g_luaSwitch["pet"]) && g_lua.mods()[modNumber("pet")]->switchedOff);
    is("three times in one go: each answer is the state it brought", key(VK_F3), "user: true true; user: true false; user: true true; pet: here");
    nextTick();
    check("the last one counts", on("pet") && g_luaSwitch["pet"]);

    g_logged.clear();
    is("a choice whose function builds the page: its new place; past the end it begins anew; one that is not there", key(VK_F4),
       "user: true 2; user: true 1; user: nil option 3 is not there (1 to 2)");
    check("the log has the words of the choice", g_logged == std::vector<std::string>{"VINCO: lua: row Built-in > Mod = user", "VINCO: lua: row Built-in > Mod = pet"}, lastLog());
    is("a button whose function builds the page, by either name", key(VK_F5), "user: true nil; user: true nil");
    is("a row that refuses says what stands there; a list that became shorter ends at its end", key(VK_F6), "user: true false; user: true 2");
    is("rows that change nothing else", key(VK_F7), "user: true true; user: true 3; user: true 1; user: true 1");
    is("rows a mod must not use, or that are not there", key(VK_F8),
       "user: nil risky or confirmed rows can only be used in the menu; user: nil protected; user: nil risky or confirmed rows can only be used in the menu; user: nil the row is not available; "
       "user: nil a Lab row: SETTINGS > Labs > Experimental features is OFF; user: nil the row has nothing to run; user: nil no row \"Unknown\" in the tab \"View\"; "
       "user: nil no row \"Clock\" in the tab \"Views\"");

    updates();
    is("a mod switches itself off: it hears so, ends its function, and stops", key(VK_F9), "user: true false; user: true false; user: stopped");
    nextTick();
    check("now it is off", !on("user") && on("pet") && !g_luaSwitch["user"] && key(VK_F1).empty());
    firstGuides();
    heldFiles();
    profiles();
    linked();
    safeStarts();
    return vtest::finish("luarowstest");
}
