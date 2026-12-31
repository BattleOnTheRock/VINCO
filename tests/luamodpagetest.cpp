// The page of a Lua mod: menu/lua_page.inc, the real file, over stand-ins for the menu's page and the host. The rows are the host's own
// (menu/luahost.h). What a row does inside the host: tests/luatest.cpp and tests/luapagestest.cpp.
// With it what the mods want of the menu at the end of a tick (menu/forward/L-F.wishes.inc): build again, open, back, ask for a line.
#include "../menu/file_once.h"
#include "../menu/luahost.h"
#include "../menu/page_rows.h"
#include "../menu/text_core.h"

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "support/check.h"
#include "support/temp_folder.h"

namespace lh {  // nothing of the host itself is needed: a mod here has no Lua
struct ModState {};
Mod::Mod() = default;
Mod::~Mod() = default;
}  // namespace lh

namespace {
// ---- The menu ---------------------------------------------------------------------------------------------------------
enum { LUA_P = 1 };
MenuBook g_book{std::vector<MenuSheet>(3), {0}, std::vector<int>(3)};
std::vector<std::string> g_said, g_done;
std::function<void()> g_replacing;  // looks while the old rows still stand there
void notify(const std::string& words) { g_said.push_back(words); }
std::string keyLabel(int vk) { return "KEY " + std::to_string(vk); }
void replacePageItems(int page, std::vector<MenuRow> items) {
    if (g_replacing) g_replacing();
    g_book.sheets[static_cast<size_t>(page)].rows = std::move(items);
    g_done.push_back("rows");
}
bool g_open = true;
void selectMenuPage(int page) { g_done.push_back("page " + std::to_string(page)), g_book.way = {0, page}; }
void rebuildLuaModsPage() { g_done.push_back("list"); }
namespace vhui { std::string stripLab(const std::string& s) { return s.rfind("[Lab] ", 0) == 0 ? s.substr(6) : s; } }
// Typing into a row, as platform_pages.inc does it: what is typed is written into row number g_textEditRow of its page, every tick.
constexpr size_t kMaxTypedName = 40;
void popUtf8(std::string& text) {
    while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
    if (!text.empty()) text.pop_back();
}
std::string cleanTypedName(std::string s) { return textcore::cleanTypedName(s, kMaxTypedName); }
namespace vhphoneui {  // the phone: with an app open it takes the question of a mod, and nothing of the menu moves
struct {
    bool app = false;
    vhphone::Writing got;
    struct { std::string title = "Market"; } on;
    const auto& page() const { return on; }
    bool write(vhphone::Writing words) { return app && (got = std::move(words), true); }
} g_phone;
}  // namespace vhphoneui
std::mutex g_textEditLock;
std::string g_textEditBuf, g_textEditLabel;
std::atomic<bool> g_textEdit{false}, g_textEditCancel{false};
int g_textEditPage = -1, g_textEditRow = -1;
std::function<void(std::string)> g_then;
std::function<void()> g_left;
void startTextEdit(int page, const std::string& label, std::function<void(std::string)> then, std::function<void()> left) {
    const std::vector<MenuRow>& items = g_book.sheets[static_cast<size_t>(page)].rows;
    for (size_t i = 0; i < items.size(); ++i)
        if (vhui::stripLab(items[i].caption) == label) {
            g_textEditBuf.clear(), g_textEditPage = page, g_textEditRow = static_cast<int>(i), g_textEditLabel = label, g_textEdit = true, g_then = std::move(then), g_left = std::move(left);
            return g_done.push_back("typing");
        }
}
void tickTextEdit() {
    if (g_textEditPage < 0) return;
    std::vector<MenuRow>& items = g_book.sheets[static_cast<size_t>(g_textEditPage)].rows;
    if (g_textEdit) {
        if (static_cast<size_t>(g_textEditRow) < items.size()) items[static_cast<size_t>(g_textEditRow)].caption = "Name: " + g_textEditBuf + "_";
        return;
    }
    g_textEditPage = g_textEditRow = -1;
    if (g_textEditCancel.exchange(false)) return g_done.push_back("left"), g_left();
    g_then(g_textEditBuf);
}
// ---- The host and what platform_pages.inc has around the page ----------------------------------------------------------
struct {
    std::vector<std::unique_ptr<lh::Mod>> all;
    uint32_t load = 3;
    std::string heard;
    std::vector<std::unique_ptr<lh::Mod>>& mods() { return all; }
    uint32_t generation() const { return load; }
    void select(uint32_t gen, size_t mod, size_t page, size_t row) { heard = std::to_string(gen) + "/" + std::to_string(mod) + "/" + std::to_string(page) + "/" + std::to_string(row); }
    lh::Host::Wishes next;
    lh::Host::Wishes takeWishes() { return std::exchange(next, {}); }
    void answer(const std::string& typed) { g_done.push_back("answer " + typed); }
    void cancelAsk() { g_done.push_back("no answer"); }
} g_lua;
size_t g_luaMod = 0, g_luaPage = 0;
std::atomic<bool> g_luaKeyAsk{false};
std::atomic<int> g_luaKeyGot{0};
std::vector<std::shared_ptr<void>> g_luaHeld;
std::string g_luaOffAsk;
struct LuaRowRef {
    uint32_t gen = 0;
    size_t mod = 0, page = 0, item = 0;
    bool operator==(const LuaRowRef& o) const { return gen == o.gen && mod == o.mod && page == o.page && item == o.item; }
};
LuaRowRef g_luaKeyRow;
namespace vhguide {
std::vector<std::string> g_guide = {"One step", "do car: Get in"};
std::string g_played;
int g_reads = 0;
bool readFile(const std::wstring&, const std::string&, std::string*, std::vector<std::string>* lines) { return ++g_reads, *lines = g_guide, !g_guide.empty(); }
std::string plainStep(const std::string& line, const lh::Mod& m) { return m.name + ": " + line; }
bool playMod(const lh::Mod& m) { return g_played = m.folder, true; }
}  // namespace vhguide
#include "../menu/lua_page.inc"
std::vector<size_t> g_switchesTold;  // each time: how much had been done before in this tick
void tellLuaSwitches() { g_switchesTold.push_back(g_done.size()); }  // menu/lua/mod_switch.inc: tests/luarowstest.cpp
void endOfTick() {
    tickTextEdit();
#include "../menu/forward/L-F.wishes.inc"
}

const std::vector<MenuRow>& rows() { return g_book.sheets[LUA_P].rows; }
const MenuRow& row(const std::string& label) {
    static const MenuRow none;
    const auto at = std::find_if(rows().begin(), rows().end(), [&](const MenuRow& i) { return i.caption == label; });
    return at == rows().end() ? none : *at;
}
std::string labels() {
    std::string text;
    for (const MenuRow& i : rows()) text += (i.read.heading ? "#" : "") + i.caption + "|";
    return text;
}
lh::Item made(lh::Item::Kind kind, const std::string& label, const std::string& help = {}) {
    lh::Item i;
    return i.kind = kind, i.label = label, i.help = help, i;
}
constexpr const char* kKept = "Changed at once and kept by the mod.";
constexpr const char* kEnd = "#This mod|Guide in the game|Switch this mod off|Version|#How it works|Zebra: One step|Zebra: do car: Get in|";

bool did(const char* what, const std::string& wanted) {
    std::string got;
    for (const std::string& one : std::exchange(g_done, {})) got += (got.empty() ? "" : ", ") + one;
    return check(what, got == wanted, got);
}
void wishes() {
    g_lua.all.clear(), g_said.clear(), g_done.clear(), vhguide::g_guide.clear();
    for (const char* name : {"Ask", "Shop"}) {
        lh::Mod& mod = *g_lua.all.emplace_back(std::make_unique<lh::Mod>());
        mod.name = name, mod.folder = name, mod.on = true;
        mod.pages.resize(2);
        mod.pages[0].heading = name, mod.pages[0].rows = {made(lh::Item::ACTION, std::string(name) + " first"), made(lh::Item::LINK, "Further")};
        mod.pages[1].heading = "Second", mod.pages[1].rows = {made(lh::Item::ACTION, "Sell the car"), made(lh::Item::ACTION, "Row D")};
        mod.pages[0].rows[1].page = 1;
    }
    const std::string second = "< Shop|Sell the car|Row D|", ask = "Ask first|Further  >|#This mod|Switch this mod off|Version|";
    g_luaMod = g_luaPage = 0;
    g_switchesTold.clear();
    endOfTick();
    did("wishes: none", "");
    g_lua.next.rebuild = true;
    endOfTick();
    check("wishes: every tick the player hears of the switches of the mods, when the pages stand", g_switchesTold == std::vector<size_t>{0, 2});
    did("wishes: build again", "list, rows");

    g_lua.next.openMod = 1, g_lua.next.openPage = 1, g_lua.next.rebuild = true;
    endOfTick();
    did("wishes: open", "list, rows, rows, page 1");
    check("wishes: the page that is shown", g_luaMod == 1 && g_luaPage == 1 && g_said.empty() && labels() == second, labels());
    g_open = false, g_lua.next.openMod = 0, g_lua.next.openPage = 0;
    endOfTick();
    check("wishes: a closed menu says so", g_said == std::vector<std::string>{"A Lua mod opened its page - press F4"} && labels() == ask, labels());
    g_open = true, g_lua.next.openMod = 2, g_done.clear();
    endOfTick();
    did("wishes: a mod that is not there", "");

    g_book.way = {0, LUA_P}, g_lua.next.back = true;
    endOfTick();
    check("wishes: back", g_book.way == std::vector<int>{0});
    g_book.way = {LUA_P}, g_lua.next.back = true;
    endOfTick();
    check("wishes: never the last page", g_book.way.size() == 1);
    g_book.way = {0, 2}, g_lua.next.back = true;
    endOfTick();
    check("wishes: never another page", g_book.way.size() == 2);

    g_book.chosen[LUA_P] = 2;
    g_lua.next.ask = true, g_lua.next.askTitle = "[Lab] Name?", g_lua.next.askStart = std::string(39, 'a') + "\xC3\xBC!";
    endOfTick();
    did("ask: the page, then typing", "page 1, typing");
    check("ask: the first row has the question", labels() == "[Lab] Name?|" + ask && !g_book.chosen[LUA_P], labels());
    check("ask: the text to start with is cut between characters", g_textEditBuf == std::string(39, 'a'), g_textEditBuf);
    g_textEditBuf = "Bo", endOfTick();
    check("ask: what is typed stands there", labels() == "Name: Bo_|" + ask, labels());

    // While somebody types, each way to another page keeps the row of the question: else the typed text would stand on a row of the mod.
    const auto typed = [&](const std::string& rest) { return endOfTick(), labels() == "Name: Bo_|" + rest && !g_book.chosen[LUA_P]; };
    g_lua.next.rebuild = true;
    endOfTick();
    check("typing: the page is built again", labels() == "Name?|" + ask && typed(ask), labels());
    g_lua.next.openMod = 1, g_lua.next.openPage = 1;
    endOfTick();
    check("typing: a mod opens another page", labels() == "Name?|" + second && typed(second), labels());
    row("Sell the car").button.run();
    const bool sold = std::exchange(g_lua.heard, "") == "3/1/1/0";
    rows()[0].button.run();
    check("typing: the mod's rows are its own, the question runs nothing", sold && g_lua.heard.empty());
    if (auto link = row("< Shop").button.run) link();
    const std::string shop = "Shop first|Further  >|#This mod|Switch this mod off|Version|";
    check("typing: a link leads to another page", typed(shop), labels());
    g_luaMod = 0, g_luaPage = 0, rebuildLuaPage(), selectMenuPage(LUA_P);  // as vh.open_page and the row of a mod do
    check("typing: the menu opens another mod", typed(ask), labels());
    g_lua.next.openMod = 1, g_lua.next.openPage = 0, g_lua.next.rebuild = true;
    endOfTick();
    check("typing: both at once: one row for the question", labels() == "Name?|" + shop, labels());

    g_luaMod = 0, rebuildLuaPage(), g_done.clear();
    g_lua.next.ask = true, g_lua.next.askTitle = "Other?", g_lua.next.askStart = "b";
    endOfTick();
    did("ask: a second question takes the place", "rows, page 1, typing");
    check("ask: with one row only", labels() == "Other?|" + ask && g_textEditBuf == "b", labels());
    g_textEditBuf = "Bob", g_textEdit = false, endOfTick();
    did("ask: answered", "answer Bob, rows");
    check("ask: the row goes", labels() == ask, labels());

    g_book.sheets[2].rows = {buttonFor("Rename", [] {})};
    startTextEdit(2, "Rename", [](std::string) {}, [] { g_done.push_back("not renamed"); });
    g_done.clear();
    rebuildLuaPage();
    check("typing in another page: no row here", labels() == ask, labels());
    g_done.clear(), g_lua.next.ask = true, g_lua.next.askTitle = "Third?";
    endOfTick();
    did("ask: a name in another page is left first", "left, not renamed, page 1, typing");
    g_textEdit = false, g_textEditCancel = true;
    endOfTick();
    did("ask: left with Esc", "left, no answer, rows");
    check("ask: and the row goes as well", labels() == ask, labels());
}
}  // namespace

void phone() {  // an app of the phone asks: written there
    auto& ph = vhphoneui::g_phone;
    ph.app = true, g_open = false, g_done.clear(), g_said.clear();
    g_lua.next.ask = true, g_lua.next.askTitle = "[Lab] Price?", g_lua.next.askStart = std::string(50, 'a');
    endOfTick();
    check("a question of an app is written on the phone", ph.got.title == "Market" && ph.got.text == "Price?" && ph.got.typed.size() == kMaxTypedName && ph.got.then);
    check("and the menu stays shut", g_done.empty() && g_said.empty() && !g_textEdit);
    ph.got.then(true, " 40|0 ");
    did("what was written goes to the mod, cleaned", "answer " + cleanTypedName(" 40|0 "));
    ph.got.then(true, "  ");
    did("nothing written is no answer", "no answer");
    ph.got.then(false, "40");
    did("put away is no answer", "no answer");
    ph.app = false, g_open = true;
}
int main() {
    using lh::Item;
    rebuildLuaPage();
    check("no mod: one row that says so", g_book.sheets[LUA_P].heading == "Lua Mod" && labels() == "No mod page open|" && !rows()[0].help.empty());

    g_lua.all.push_back(std::make_unique<lh::Mod>());
    lh::Mod& mod = *g_lua.all[0];
    mod.name = "Zebra", mod.folder = "zebra", mod.on = true;
    // The page reads guide.txt once and again only when it is another file (menu/file_once.h): the mod has a folder with that file.
    const vtest::TempFolder modFolder("vinco-luamodpage");
    mod.dir = modFolder.path().wstring();
    modFolder.put("guide.txt", "One step\ndo car: Get in\n");
    mod.pages.reserve(3);  // the names below point into it
    auto& first = mod.pages.emplace_back();
    first.heading = "Zebra";
    first.rows = {made(Item::ACTION, "Paint", "Paints it."), made(Item::TOGGLE, "Switch without a value", "WRONG"), made(Item::CHOICE, "Choice without a value", "WRONG"),
                  made(Item::ACTION, "Clean"), made(Item::TOGGLE, "Lights"), made(Item::CHOICE, "Colour"), made(Item::SLIDER, "Width", "In metres."), made(Item::KEY, "Horn", "Sounds it."),
                  made(Item::KEY, "Free key"), made(Item::SECTION, "More", "never shown"), made(Item::LINK, "Second page"), made(Item::STATUS, "State"), made(Item::INFO, "A note", "h")};
    auto lights = first.rows[4].on = std::make_shared<bool>(true);
    const auto colour = first.rows[5].value = std::make_shared<int>(99);
    const auto width = first.rows[6].value = std::make_shared<int>(-5);
    first.rows[5].options = {"red", "blue"}, first.rows[6].options = {"1", "2", "3"};
    first.rows[7].vk = 72, first.rows[10].page = 1;
    first.rows[11].text = std::make_shared<std::string>("ready");
    auto& second = mod.pages.emplace_back();
    second.heading = "Second";
    auto& third = mod.pages.emplace_back();
    third.rows = {made(Item::SLIDER, "Slider without a value", "WRONG")};

    // ---- The first page ----
    rebuildLuaPage();
    const std::string whole = std::string("Paint|Clean|Lights|Colour|Width|Horn|Free key|#More|Second page  >|State|A note|") + kEnd;
    check("each row in its place, those without a value left out", g_book.sheets[LUA_P].heading == "Zebra" && labels() == whole, labels());
    check("the help of a row that is left out goes nowhere", row("Paint").help == "Paints it." && std::none_of(rows().begin(), rows().end(), [](const MenuRow& i) { return i.help == "WRONG"; }),
          row("Paint").help);
    check("without words of the mod: a sentence for its kind", row("Clean").help == "Runs at once. The mod's answer comes as a message." && row("Lights").help == kKept && row("Colour").help == kKept &&
                                                                   row("State").help == "Shown live while this page is open." && row("Width").help == "In metres.");
    check("a heading has no words, a note its own", row("More").read.heading && row("More").help.empty() && row("A note").read.lines && row("A note").help == "A note");
    check("switch and choices point at the mod's own values", row("Lights").onOff.at == lights.get() && row("Colour").oneOf.at == colour.get() && row("Width").oneOf.at == width.get());
    check("a number outside its list comes back into it", *colour == 1 && *width == 0);
    check("a live row shows the mod's own text", row("State").read.live == first.rows[11].text);
    check("keys", row("Horn").button.word == "KEY 72" && row("Free key").button.word == "NO KEY" && row("Horn").help.rfind("Sounds it. Works while", 0) == 0 && row("Free key").help.rfind("Works while", 0) == 0);

    // ---- Using them ----
    const auto heard = [](const std::string& what) { return std::exchange(g_lua.heard, "") == what; };
    row("Paint").button.run();
    check("a button: the mod hears its own number of the row", heard("3/0/0/0"));
    row("Clean").button.run();
    check("also behind rows that are left out", heard("3/0/0/3"));
    row("Lights").onOff.then(false);
    const bool toggled = heard("3/0/0/4");
    row("Colour").oneOf.then(0);
    const bool chosen = heard("3/0/0/5");
    row("Width").oneOf.then(2);
    check("switch, choice and slider", toggled && chosen && heard("3/0/0/6"));
    g_luaKeyGot = 65;
    auto press = row("Horn").button.run;  // it builds the page again
    press();
    check("a key row asks for its key, and only this one", g_luaKeyAsk && !g_luaKeyGot && g_luaKeyRow == LuaRowRef{3, 0, 0, 7} && g_said.size() == 1 && row("Horn").button.word == "PRESS A KEY" && row("Free key").button.word == "NO KEY");
    g_luaKeyAsk = false;

    // ---- The other pages ----
    auto open = row("Second page  >").button.run;
    open();
    check("a page without rows says so, with the way back", g_luaPage == 1 && g_book.sheets[LUA_P].heading == "Zebra: Second" && labels() == "< Zebra|(empty page)|" && !rows()[1].help.empty(), labels());
    auto back = row("< Zebra").button.run;
    back();
    check("back on the first one", g_luaPage == 0 && labels() == whole);
    openLuaPage(2, 1);
    check("a row of an older load leads nowhere", g_luaPage == 0);
    openLuaPage(3, 2);
    check("a page whose only row has no value", labels() == "< Zebra|", labels());
    openLuaPage(3, -1);
    check("below 0: the first one", g_luaPage == 0 && labels() == whole);

    // ---- The end of the first page ----
    check("the version, or that it is not known", row("Version").read.live && *row("Version").read.live == "?  (in testing)" && (mod.version = "1.2", rebuildLuaPage(), *row("Version").read.live == "1.2  (in testing)"));
    row("Guide in the game").button.run();
    check("its guide", vhguide::g_played == "zebra" && row("Guide in the game").button.word == "START" && g_said.back().find("close the menu") != std::string::npos);
    row("Switch this mod off").button.run();
    check("its switch only asks for it", g_luaOffAsk == "zebra" && mod.on && row("Switch this mod off").button.word == "OFF");
    const int reads = vhguide::g_reads;
    rebuildLuaPage(), rebuildLuaPage();
    check("the guide's file is the same one: built anew twice, not read again", vhguide::g_reads == reads && reads >= 1, std::to_string(vhguide::g_reads - reads));
    std::filesystem::remove(modFolder.path() / "guide.txt");
    vhguide::g_guide.clear(), rebuildLuaPage();
    check("the file is gone: read again", vhguide::g_reads == reads + 1);
    check("no guide: no button and no steps", labels().find("Guide") == std::string::npos && labels().find("How it works") == std::string::npos && !row("Version").caption.empty());

    // ---- Values of rows that are shown stay alive until the new page stands there ----
    const std::weak_ptr<bool> old = lights;
    lights.reset();
    first.rows.clear();  // the mod has thrown its rows away
    check("the shown switch still has its value", !old.expired());
    bool alive = false;
    g_replacing = [&] { alive = !old.expired(); };
    rebuildLuaPage();
    g_replacing = nullptr;
    check("it goes after the page, not before it", alive && old.expired());
    check("the page is empty now", labels().rfind("(empty page)|#This mod|", 0) == 0, labels());
    mod.on = false, rebuildLuaPage();
    const bool off = labels() == "No mod page open|" && g_book.sheets[LUA_P].heading == "Lua Mod";
    mod.on = true, g_luaPage = 9, rebuildLuaPage();
    check("a mod that is off, a page that is not there", off && labels() == "No mod page open|");
    wishes();
    phone();
    return vtest::finish("luamodpagetest");
}
