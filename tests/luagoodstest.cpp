// vh.goods, vh.weather_name and the event "goods_changed": the host in front, the live list behind it, and made-up memory (sample_goods.h)
// in place of the game's.
#include <windows.h>

#include "../menu/features/weather_names.h"
#include "../menu/game/goods_for_mods.h"
#include "../menu/host.h"
#include "../sdk/vinco/calls.h"
#include "sample_goods.h"
#include "support/check.h"
#include "support/fake_game.h"
#include "support/hook_table.h"
#include "support/temp_folder.h"

namespace {
bool g_playing = true;
}
namespace host {  // what the list asks the menu for
void logLine(const std::string&) {}
void notify(const std::string&) {}
Away away() { return g_playing ? Away::no : Away::loading; }
}  // namespace host

namespace {
namespace goods = vinco::goods;
using goods::joaat;
using vinco::sample::Item;

struct Shop : vtest::ScriptedGame {  // the menu's two answers
    bool goods(const std::string& group, std::vector<Good>* out, std::string* why) override { return ::goods::forMods(group, out, why); }
    std::string weatherName(uint32_t hash) override { return vinco::weather::wordsOf(hash); }
    Weather sky;
    bool weather(Weather* out) override { return *out = sky, sky.now != 0; }
};
bool is(const std::string& what, const std::string& got, const std::string& wanted) { return check(what, got == wanted, "\"" + got + "\", not \"" + wanted + "\""); }

uint64_t g_ms = 0;
void run(int ticks) {
    for (int n = 0; n < ticks; ++n) goods::tick(g_ms += 100);
}
bool until(bool (*there)()) {
    for (int n = 0; n < 2000 && !there(); ++n) run(1);
    return there();
}
bool ready() { return goods::list() != nullptr; }
bool off() { return goods::state() == goods::State::off; }

std::string shown(const std::string& group) {  // "name|kind, ..." or "no: why"
    std::vector<lh::Game::Good> list{{1, "left from before", ""}};
    std::string why = "left from before", text;
    if (!goods::forMods(group, &list, &why)) return list.empty() ? "no: " + why : "not emptied";
    for (const auto& g : list) text += (text.empty() ? "" : ", ") + g.name + (g.kind.empty() ? "" : "|" + g.kind);
    return why.empty() ? text : "why: " + why;
}

void answers() {
    vinco::sample::Game game;
    game.use(), goods::startAnew();
    goods::News news;
    is("no list yet", shown("cards"), "no: reading");
    check("and nothing to tell", !news.come());
    g_playing = false, run(100);
    is("nobody plays: it waits", shown("cards"), "no: reading");
    g_playing = true;
    if (!check("the list comes", until(ready))) return;
    check("told once", news.come() && !news.come());
    is("cards by subject, then by name", shown("cards"), "Card 9|Birds, Card 10|Birds, Card 11|Boats");
    is("without a name: left out", shown("food"), "Apple, \xC3\x89" "clair, Water");
    is("hunting with its animal", shown("hunting"), "Gull, good|Gull");
    is("money is no thing to sell", shown("loot"), "Car radio");
    is("films", shown("films"), "The long day");
    is("a group nobody has", shown("weapons"), "no: no such group");
    size_t all = 0, named = 0;
    for (const auto& g : goods::kGroups) {
        std::vector<lh::Game::Good> list;
        std::string why;
        check(std::string("group ") + g.key, goods::forMods(g.key, &list, &why) && !list.empty(), why);
        all += list.size();
        for (const auto& one : list) named += goods::find(one.hash) != nullptr;
    }
    check("every one is a good of the game", all == named && all == goods::inGroup(-1).size() - 1, std::to_string(all) + " of " + std::to_string(goods::inGroup(-1).size()));

    // another language: told when the new words are together, and until then no half list that looks like a whole one
    for (auto& w : game.words) w.second = "x" + w.second, game.late.insert(w.first);
    ++game.language;
    is("another language: at once no answer", shown("cards"), "no: reading");
    run(5);
    check("the list itself stays", goods::state() == goods::State::ready && goods::list() && !news.come());
    is("still none while the words are missing", shown("cards"), "no: reading");
    game.late.clear();
    int ticks = 0;
    while (!news.come() && ++ticks < 2000) {
        const std::string now = shown("cards");
        if (now != "no: reading") is("on the way", now, "no: reading"), ticks = 2000;
        run(1);
    }
    is("told with the new words", ticks < 2000 ? shown("cards") : "never", "xCard 9|xBirds, xCard 10|xBirds, xCard 11|xBoats");
    run(1000);
    check("and once", !news.come());

    // and once more while the new order is being made: the list in between is of neither language
    for (auto& w : game.words) game.late.insert(w.first);
    ++game.language, run(3);
    for (auto& w : game.words) w.second = "y" + w.second.substr(1);
    ++game.language, game.late.clear();
    std::string first;
    for (ticks = 0; ticks < 2000 && (first = shown("cards")) == "no: reading"; ++ticks) run(1);
    is("two changes at once: the first answer is of the last", first, "yCard 9|yBirds, yCard 10|yBirds, yCard 11|yBoats");
}
// The language changes at any moment while the list is read or put in order, one step in each tick. An order made of the words before the
// change is not given out with the words after it: the first answer has the new words in their own order.
void changedOnTheWay() {
    const std::string english = "Apple, \xC3\x89" "clair, Water", spanish = "Agua, \xC3\x89" "clair, Manzana";  // the other way round
    vinco::sample::Game game;
    game.tickMicros = 2000;  // more than a tick may use
    game.use();
    uint32_t apple = 0, water = 0;
    for (const auto& w : game.words) {
        if (w.second == "Apple") apple = w.first;
        if (w.second == "Water") water = w.first;
    }
    const auto speak = [&](bool other) { game.words[apple] = other ? "Manzana" : "Apple", game.words[water] = other ? "Agua" : "Water", ++game.language; };
    const auto firstAnswer = [] {
        std::string now;
        for (int n = 0; n < 2000 && (now = shown("food")) == "no: reading"; ++n) run(1);
        return now;
    };
    std::string wrong;
    const auto expect = [&](int ticks, const std::string& wanted) {
        const std::string got = firstAnswer();
        if (got != wanted && wrong.empty()) wrong = "after " + std::to_string(ticks) + " ticks: \"" + got + "\"";
    };

    int ticks = 0;
    for (;; ++ticks) {  // while it is read for the first time
        speak(false), goods::startAnew(), run(ticks);
        if (ready() || ticks == 2000) break;
        speak(true), expect(ticks, spanish);
    }
    check("another language during the first reading: the first answer is in its order", ready() && ticks > 20 && wrong.empty(), wrong);

    wrong.clear();
    for (ticks = 0; ticks < 2000; ++ticks) {  // while it is put in order for another language
        speak(true), run(ticks);
        if (shown("food") != "no: reading") break;
        speak(false), expect(ticks, english);
    }
    check("and during a new order", ticks > 5 && ticks < 2000 && wrong.empty(), wrong.empty() ? std::to_string(ticks) + " ticks" : wrong);
}
void moreNames() {  // the file with the words of one good comes late
    vinco::sample::Game game;
    game.use();
    uint32_t text = 0;
    for (const auto& w : game.words)
        if (w.second == "Water") text = w.first;
    game.words.erase(text);
    goods::startAnew();
    goods::News news;
    if (!check("a list with a gap", until(ready))) return;
    news.come();
    is("the name is missing", shown("food"), "Apple, \xC3\x89" "clair");
    game.words[text] = "Water";
    int ticks = 0;
    while (!news.come() && ++ticks < 5000) run(1);
    is("told when it is there", ticks < 5000 ? shown("food") : "never", "Apple, \xC3\x89" "clair, Water");
}
// The names never come: the list is given without them after the ten seconds, and the answer does not stay "reading".
void lostWords() {
    vinco::sample::Game game;
    game.tickMicros = 1000;
    game.use(), goods::startAnew();
    if (!check("a list", until(ready))) return;
    for (const auto& w : game.words)
        if (w.second == "Water") game.late.insert(w.first);
    ++game.language;
    is("another language", shown("food"), "no: reading");
    int ticks = 0;
    while (shown("food") == "no: reading" && ++ticks < 20000) run(1);
    is("the others are given", shown("food"), "Apple, \xC3\x89" "clair");
}
void noList() {
    vinco::sample::Game game;
    game.build = false;
    game.use(), goods::startAnew();
    check("another version of the game", until(off));
    const std::string why = shown("cards");
    check("the reason is a sentence", why.size() > 12 && why != "no: reading", why);
}

// A mod asks: what stands in its own test comes back as one line of its log.
void asMod() {
    vinco::sample::Game game;
    game.use(), goods::startAnew();
    const vtest::TempFolder folder{"vinco-luagoodstest"};
    folder.put("m/main.lua", R"(
local function say(group)
  local list, why = vh.goods(group)
  if not list then return "nil " .. tostring(why) end
  local t = {}
  for i, g in ipairs(list) do t[i] = string.format("%08X %s %s", g.hash, g.name, g.kind) end
  return #list .. ": " .. table.concat(t, "; ")
end
vh.log("a", say("cards"))
vh.on("goods_changed", function(name) vh.log("b", name, say("finds"), say("food")) end)
vh.log("c", tostring(vh.weather_name(vh.joaat("am_scattered_clouds_su"))), tostring(vh.weather_name(3)), select("#", vh.weather_name(3)))
vh.on("look", function() local w = vh.weather() vh.log("w", w and table.concat({w.hash, tostring(w.name), tostring(w.next), tostring(w.next_name), tostring(w.part)}, " ") or "nil") end)
vh.log("d", select(2, pcall(vh.goods, "guns")))
)");
    folder.put("m/manifest.ini", "permissions = none\n");
    Shop shop;
    lh::Host mods(shop);
    mods.loadAll(folder.path().wstring());
    const auto sky = [&](uint32_t now, uint32_t coming, float part, const std::string& want) {
        shop.sky = {now, coming, part}, mods.event("look", "{}"), mods.frame();
        return shop.wasLogged("w\t" + want);
    };
    const uint32_t clouds = joaat("am_scattered_clouds_su");
    check("no weather to be read", sky(0, 0, 0.f, "nil"));
    check("a weather that stays", sky(clouds, 0, 0.f, std::to_string(clouds) + " Scattered clouds nil nil nil"));
    check("one that turns into a kind nobody knows", sky(clouds, 3, 0.25f, std::to_string(clouds) + " Scattered clouds 3 nil 0.25"));
    check("asked before the list is there", shop.wasLogged("a\tnil reading"));
    if (!check("the list comes", until(ready))) return;
    mods.event("goods_changed", "{}"), mods.frame();
    char coin[16];
    snprintf(coin, sizeof coin, "%08X", joaat("sample_doubloon"));
    check("told and asked again", shop.wasLogged(std::string("b\tgoods_changed\t1: ") + coin + " Old coin \t3: "), shop.lines.empty() ? "" : shop.lines.back());
    check("the weather", shop.wasLogged("c\tScattered clouds\tnil\t1"));
    check("no such group", shop.wasLogged("vh.goods, argument 1: food, health, tools,") && shop.wasLogged("vouchers or other, not"));

    vtest::ScriptedGame bare;  // a menu that has neither
    lh::Host poor(bare);
    poor.loadAll(folder.path().wstring());
    check("not possible: nil and why", bare.wasLogged("a\tnil not available") && bare.wasLogged("c\tnil\tnil\t1"));
}

}  // namespace

int main() {
    VincoHook table = vtest::makeHook();
    vinco::hook = &table;
    answers(), changedOnTheWay(), moreNames(), lostWords(), noList(), asMod();
    return vtest::finish("luagoodstest");
}
