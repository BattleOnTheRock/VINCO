// Mods from outside in the real Lua host: the order of loading and what they want of each other, what the player allowed, vh.settings,
// vh.bundle, and what a profile keeps and puts back. The rules alone: tests/modloadertest.cpp.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <fstream>
#include <iterator>

#include "../menu/lua/inside.h"
#include "../menu/mod_meters.h"
#include "support/check.h"
#include "support/fake_game.h"
#include "support/own_mods.h"
#include "support/temp_folder.h"

using vtest::ScriptedGame;
using vtest::TempFolder;
#define CHECK(...) check(#__VA_ARGS__, (__VA_ARGS__))

namespace {

struct World : ScriptedGame {
    int64_t purse = 100;
    int64_t cash() override { return purse; }
    bool cashAdd(int64_t a, std::string*) override { return purse += a, true; }
    bool itemMove(uint32_t, int, std::string*) override { return true; }
};
struct Mods {  // a folder with mods, a game, a host
    TempFolder folder{"vinco-modhost"};
    World game;
    std::unique_ptr<lh::Host> host = std::make_unique<lh::Host>(game);
    void put(const std::string& mod, const std::string& manifest, const std::string& code) { folder.put(mod + "\\manifest.ini", manifest), folder.put(mod + "\\main.lua", code); }
    void load() { host->loadAll(folder.path().wstring()); }
    void anew() { host = std::make_unique<lh::Host>(game); }
    size_t at(const std::string& name) const {
        for (size_t i = 0; i < host->mods().size(); ++i)
            if (host->mods()[i]->folder == name) return i;
        return SIZE_MAX;
    }
    lh::Mod& mod(const std::string& name) const { return *host->mods().at(at(name)); }
    bool on(const std::string& name) const { return at(name) != SIZE_MAX && mod(name).on; }
    std::string order() const {
        std::string out;
        for (const auto& one : host->mods()) out += (out.empty() ? "" : " ") + one->folder;
        return out;
    }
    void tick(int times = 1, uint64_t ms = 50) { while (times--) game.clock += ms, host->frame(); }
    void tell(const std::string& event) { host->event(event, "null"), tick(); }
    std::string file(const std::string& name) const {
        std::ifstream in(folder.path() / name, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }
    lh::Item* row(const std::string& name, const std::string& label, size_t* page = nullptr, size_t* number = nullptr) const {
        for (size_t p = 0; p < mod(name).pages.size(); ++p)
            for (size_t i = 0; i < mod(name).pages[p].rows.size(); ++i)
                if (mod(name).pages[p].rows[i].label == label) return page ? *page = p : 0, number ? *number = i : 0, &mod(name).pages[p].rows[i];
        return nullptr;
    }
    bool use(const std::string& name, const std::string& label, int value = 0) {  // as a click does
        size_t page = 0, number = 0;
        lh::Item* it = row(name, label, &page, &number);
        if (!it) return false;
        if (it->kind == lh::Item::TOGGLE) *it->on = value != 0;
        if (it->kind == lh::Item::CHOICE || it->kind == lh::Item::SLIDER) *it->value = value;
        host->select(host->generation(), at(name), page, number);
        return true;
    }
};
const char kNothing[] = "vh.log('here')";

void loading() {
    Mods m;
    m.put("a", "name = A\nrequires = crew >= 1.2.0", "vh.emit('a_here')");
    m.put("b", "name = B\nconflicts = crew", kNothing);
    m.put("crew", "name = Crew\nversion = 1.2.0", kNothing);
    m.put("z", "", kNothing);
    m.load();
    CHECK(m.order() == "b crew a z");
    CHECK(m.on("b") && !m.on("crew") && !m.on("a") && m.on("z"));  // b came first, so crew has to stay off, and with it a
    CHECK(m.mod("crew").waits == lh::Mod::FOR_MOD && m.mod("crew").error == "does not get along with B, which is on: switch one of the two off");
    CHECK(m.mod("a").error == "waits for Crew, which does not run" && m.game.wasTold("Lua mod A waits for Crew, which does not run"));
    m.game.told.clear();
    m.host->setOn(m.at("b"), false);
    CHECK(m.on("crew") && m.on("a") && m.game.wasTold("Lua mod A runs now"));  // both come by themselves, at once
    m.host->setOn(m.at("crew"), false);
    CHECK(!m.on("a") && m.mod("a").error == "waits for Crew: switch that mod on as well" && !m.mod("a").switchedOff && m.game.wasTold("Lua mod A waits for Crew: switch that mod on as well"));
    m.host->setOn(m.at("crew"), true);
    CHECK(m.on("a") && m.mod("a").error.empty() && m.mod("a").waits == lh::Mod::FOR_NOTHING);
    // an error in the one that is needed, in the middle of a tick
    m.folder.put("crew\\main.lua", "vh.on('break', function() error('broken') end)");
    m.host->setOn(m.at("crew"), true);
    CHECK(m.on("a"));
    m.tell("break");
    CHECK(!m.on("crew"));
    m.tick();
    CHECK(!m.on("a") && m.mod("a").waits == lh::Mod::FOR_MOD && m.mod("a").pages.empty());
    // the same folders, the same order
    m.load();
    CHECK(m.order() == "b crew a z");
}

void refusedManifests() {
    Mods m;
    m.put("one", "id = same", kNothing), m.put("two", "id = same", kNothing);
    m.put("ring-a", "requires = ring-b", kNothing), m.put("ring-b", "requires = ring-a", kNothing);
    m.put("bad", "requires = crew > 1", kNothing), m.put("future", "api = 1.99", kNothing), m.put("now", "api = " + vhmods::apiText(), "vh.log('api', vh.api())");
    m.put("gone", "requires = nobody", kNothing);
    m.load();
    CHECK(m.on("one") && !m.on("two") && m.mod("two").error.find("Remove one of the two folders") != std::string::npos);
    CHECK(!m.on("ring-a") && !m.on("ring-b") && m.mod("ring-a").error.find("neither can start") != std::string::npos);
    CHECK(!m.on("bad") && m.mod("bad").waits == lh::Mod::FOR_NOTHING && m.mod("bad").error.find("requires in its manifest.ini cannot be read") == 0);
    CHECK(!m.on("future") && m.mod("future").error.find("update VINCO") != std::string::npos);
    CHECK(m.on("now") && m.game.wasLogged("Lua now: api\t1.1"));
    CHECK(!m.on("gone") && m.mod("gone").error.find("which is not there") != std::string::npos);
    m.tick(5);
    CHECK(vtest::ScriptedGame::countIn(m.game.told, "Lua mod") <= 3);  // the player does not drown in it
}

const char kAsks[] = R"(
local page = vh.page("Tax")
vh.log("money", vh.allowed("cash"), "natives", vh.allowed("natives"))
vh.on("pay", function() vh.cash_add(10); vh.log("paid") end)
vh.on("try", function() local ok, why = pcall(vh.cash_add, 10); vh.log("tried", ok, why) end)
vh.on("look", function() vh.native("ENTITY::DOES_ENTITY_EXIST", nil); vh.log("looked") end)
vh.on("stars", function() vh.native("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", 0); vh.log("cleared") end)
vh.on("wrong", function() vh.allowed("everything") end)
vh.every(1000, function() vh.log("alive") end)
)";
void asking() {
    Mods m;
    m.put("tax", "name = Tax", kAsks);  // no permissions line
    m.host->askForOutside({});
    m.load();
    CHECK(!m.on("tax") && m.mod("tax").waits == lh::Mod::FOR_ANSWER && m.mod("tax").wants == vhmods::Groups({"natives", "cash"}) && m.game.wasTold("waits for your answer"));
    CHECK(!m.host->takeSaidNews());
    m.host->decide(m.at("tax"), {"cash"});
    CHECK(m.on("tax") && m.host->takeSaidNews() && !m.host->takeSaidNews() && m.game.wasLogged("money\tfalse\tnatives\ttrue"));
    // an error of this kind that nobody catches ends the call and not the mod
    m.game.told.clear();
    m.tell("pay"), m.tell("pay"), m.tell("try");
    CHECK(m.on("tax") && !m.game.wasLogged("paid") && m.game.wasLogged("tried\tfalse\tvh.cash_add: the player has not allowed this mod \"cash\""));
    CHECK(vtest::ScriptedGame::countIn(m.game.told, "wants something you have not allowed") == 1);
    m.host->decide(m.at("tax"), {});
    const uint32_t before = m.host->generation();
    m.tell("pay");
    CHECK(m.game.wasLogged("paid") && m.game.purse == 110 && m.host->generation() == before);  // at once, without a reload
    CHECK(m.mod("tax").used == lh::permissionBit("cash") && m.mod("tax").usedNatives.empty());
    m.tell("look");
    CHECK(m.mod("tax").used == (lh::permissionBit("cash") | lh::permissionBit("natives")) && m.mod("tax").usedNatives.count("ENTITY::DOES_ENTITY_EXIST"));
    // the next session knows the answer; the same files under another folder as well
    const vhmods::SaidByFolder said = vhmods::parseSaid(vhmods::writeSaid(m.host->said()));
    m.host->decide(m.at("tax"), {"cash"});
    const auto denied = m.host->said();
    m.anew(), m.host->askForOutside(said), m.load();
    CHECK(m.on("tax") && !m.mod("tax").fresh && m.mod("tax").allowed == (lh::permissionBits({"natives", "cash"})));
    // an update that wants more: the new group waits, the rest goes on
    m.folder.put("tax\\main.lua", std::string(kAsks) + "\nvh.on('car', function() vh.spawn_vehicle(1, {x=0,y=0,z=0}) end)");
    m.load();
    CHECK(m.on("tax") && m.mod("tax").open == vhmods::Groups({"spawn"}) && m.mod("tax").fresh && m.mod("tax").allowed == lh::permissionBits({"natives", "cash"}));
    m.tell("car");
    CHECK(m.on("tax") && m.game.made.empty());
    // a mistake of the author still ends the mod
    m.tell("wrong");
    CHECK(!m.on("tax") && m.mod("tax").error.find("there is no permission \"everything\"") != std::string::npos);
}
void askingToBorrow() {  // giving back asks for nothing that taking over did not: the player is not asked about "spawn"
    Mods m;
    m.put("borrow", "name = Borrow", "vh.on('go', function() local p = vh.nearby_people()[1] if vh.adopt(p) then vh.release(p) end end)");
    m.put("maker", "name = Maker", "vh.on('go', function() vh.release(vh.spawn_object(1, {x = 0, y = 0, z = 0})) end)");
    m.host->askForOutside({});
    m.load();
    CHECK(m.mod("borrow").wants == vhmods::Groups({"natives"}));
    CHECK(m.mod("maker").wants == vhmods::Groups({"spawn"}));
}
void askingMore() {
    Mods m;
    m.put("line", "permissions = cash, look\npermission_reasons = cash: pays you | look: sees your car", kAsks);
    m.put("small", "", "vh.page('Small')");                      // needs nothing: nobody is asked
    m.put("hidden", "", "local f = vh['cash' .. '_add']; vh.on('pay', function() f(1) end)");
    m.put("main", "permissions = natives", "vh.native('ENTITY::DOES_ENTITY_EXIST', nil)");
    m.host->askForOutside({});
    m.load();
    CHECK(m.on("line") && m.mod("line").fresh && m.mod("line").reasons.at("cash") == "pays you");  // with the line: as before, but marked
    CHECK(m.on("small") && !m.mod("small").fresh && m.on("hidden"));
    m.tell("look");
    CHECK(m.game.wasLogged("Lua line: looked"));                // a native that only asks is part of "look"
    m.game.told.clear();
    m.tell("pay");
    CHECK(m.on("hidden") && m.mod("hidden").fresh && m.mod("hidden").open == vhmods::Groups({"cash"}));  // found out when it tried
    m.tell("stars");
    CHECK(!m.on("line") && m.mod("line").error.find("needs \"permissions = natives\" in this mod's manifest.ini") != std::string::npos);  // never asked for
    // main.lua itself needs what was denied: it cannot start, says why, and starts with the next answer
    m.host->decide(m.at("main"), {"natives"});
    CHECK(m.on("main"));  // it ran already; the answer counts from now on
    m.host->setOn(m.at("main"), true);
    CHECK(!m.on("main") && m.mod("main").error.find("the player has not allowed") != std::string::npos);
    m.host->decide(m.at("main"), {});
    CHECK(m.on("main"));
    // a mod that does nothing but run into it ends after all
    Mods n;
    n.put("wild", "", "vh.on_frame(function() vh.cash_add(1) end)");
    n.host->askForOutside({});
    n.load(), n.host->decide(0, {"cash"});
    n.tick(100);
    CHECK(n.on("wild"));
    n.tick(300);
    CHECK(!n.on("wild"));
}
// The search for the mod that makes the game crash: who is held back stays off, and neither the choices nor a store is changed by it.
void heldBack() {
    Mods m;
    m.put("taxi", "", "vh.log('taxi runs')");
    m.put("tour", "requires = taxi", "vh.log('tour runs')");
    m.put("life", "", "vh.store.set('seen', 1) for _, id in ipairs({'needs', 'pet'}) do vh.log(id .. ' ' .. tostring(vh.store.get('on.' .. id, true))) end");
    m.folder.put("life\\store.json", "{\"on.needs\":true,\"on.pet\":false}");
    m.load();
    CHECK(m.on("taxi") && m.on("tour") && m.on("life") && m.game.wasLogged("needs true") && m.game.wasLogged("pet false") && m.game.entered.empty());
    const auto choices = m.host->choices();
    m.host->holdBack({"taxi", "life/needs"}), m.load();
    CHECK(!m.on("taxi") && !m.mod("taxi").switchedOff && m.mod("taxi").waits == lh::Mod::FOR_SEARCH && m.mod("taxi").error.find("search") != std::string::npos);
    CHECK(!m.on("tour") && m.mod("tour").waits == lh::Mod::FOR_MOD);
    CHECK(m.on("life") && m.game.wasLogged("needs false") && m.game.entered == "life");
    m.host->setOn(m.at("taxi"), true);
    CHECK(!m.on("taxi"));  // a press of its switch does not get around it
    m.host->holdBack({}), m.host->setChoices(choices), m.host->flushStores(true);
    CHECK(m.file("life\\store.json").find("\"on.needs\":true") != std::string::npos);
    m.load();
    CHECK(m.on("taxi") && m.on("tour") && m.host->choices() == choices);
}
void ownAndSafe() {
    Mods m;
    m.put("taxi", "author = VINC\xC3\x98", "vh.cash_add(1) vh.log('own')");
    m.put("other", "author = VINC\xC3\x98", "vh.cash_add(1)");
    m.host->askForOutside({});
    {  // the folder is called like one of ours and names our author: the files are not the ones of this build, so it is asked for like any other
        m.load();
        CHECK(!m.on("taxi") && m.mod("taxi").outside && m.mod("taxi").waits == lh::Mod::FOR_ANSWER && m.game.wasLogged("own") == false);
        m.host->safeStart(true), m.load();
        CHECK(!m.on("taxi") && m.mod("taxi").waits == lh::Mod::FOR_SAFETY);
        m.host->safeStart(false);
    }
    const vtest::OwnModsAsNow own(m.folder.path().wstring(), {"taxi"});  // from here on: taxi, as it lies there, came with this build
    m.load();
    CHECK(m.on("taxi") && !m.mod("taxi").outside && !m.on("other") && m.mod("other").waits == lh::Mod::FOR_ANSWER);  // the name alone is not enough
    m.host->decide(m.at("other"), {});
    m.host->safeStart(true), m.load();
    CHECK(m.on("taxi") && !m.on("other") && m.mod("other").waits == lh::Mod::FOR_SAFETY && !m.mod("other").switchedOff);
    m.host->safeStart(false), m.load();
    CHECK(m.on("other"));
    m.host->safeStart(true, true), m.load();  // without any mod: ours as well
    CHECK(!m.on("taxi") && !m.on("other") && m.mod("taxi").waits == lh::Mod::FOR_SAFETY && !m.mod("taxi").switchedOff);
    m.host->safeStart(false, true), m.load();  // no safe start is none, whatever else is said
    CHECK(m.on("taxi") && m.on("other"));
    // What the player sets and the mod keeps changes nothing ...
    m.folder.put("taxi\\settings.json", "{\"fare\":2}"), m.folder.put("taxi\\store.json", "{}"), m.folder.put("taxi\\my-rides.txt", "a ride");
    m.load();
    CHECK(m.on("taxi") && !m.mod("taxi").outside);
    // ... one changed line does: it is asked for, and stays off in a safe start ...
    m.folder.put("taxi\\main.lua", "vh.cash_add(9) vh.log('own')");
    m.load();
    CHECK(!m.on("taxi") && m.mod("taxi").outside && m.mod("taxi").waits == lh::Mod::FOR_ANSWER);
    m.host->safeStart(true), m.load();
    CHECK(!m.on("taxi") && m.mod("taxi").waits == lh::Mod::FOR_SAFETY);
    m.host->safeStart(false), m.load();
    m.host->decide(m.at("taxi"), {}), m.load();  // the player answers: it runs, as a mod from outside
    CHECK(m.on("taxi") && m.mod("taxi").outside);
    // ... and with its files whole again it is ours again: nothing was kept against it.
    m.folder.put("taxi\\main.lua", "vh.cash_add(1) vh.log('own')");
    m.load();
    CHECK(m.on("taxi") && !m.mod("taxi").outside);
}

const char kSettings[] = R"(
cfg, page = vh.settings{
  title = "Set",
  {type = "section", label = "Look"},
  {id = "show", label = "Show", default = true, help = "Shows it."},
  {id = "size", label = "Size", min = 50, max = 150, step = 10, unit = "%", default = 100, when = "show"},
  {id = "side", label = "Side", options = {{"l", "Left"}, {"r", "Right"}}, default = "r"},
  {id = "name", label = "Name", type = "text", default = "Rex", most = 5},
  {id = "call", label = "Call", type = "key", default = "F7", press = function() vh.log("pressed") end},
  {id = "tint", label = "Tint", type = "colour", default = "#4FD1B5", when = {"side", "l"}},
  changed = function(id, v) vh.log("changed", id, v) end,
}
vh.on("say", function() vh.log("now", cfg.show, cfg.size, cfg.side, cfg.name, cfg.call, string.format("%08X", cfg.tint)) end)
vh.on("code", function() cfg.size = 71 end)
vh.on("bad", function() for _, f in ipairs{function() cfg.nothing = 1 end, function() cfg.side = "x" end, function() cfg.show = 1 end} do vh.log("bad", select(2, pcall(f))) end end)
vh.on("store", function() vh.store.set("money", 5) end)
vh.on("cut", function()
  cfg.name = "abcd\xC3\xA4z" vh.log("cut", cfg.name, #cfg.name)
  cfg.name = "abc\xC3\xA4z" vh.log("cut", cfg.name, #cfg.name)
  cfg.name = ("\x80"):rep(9) vh.log("cut", "raw", #cfg.name)
  cfg.name = ("x"):rep(3000000) vh.log("cut", "many", #cfg.name)
  cfg.name = "Rex"
end)
)";
void settings() {
    Mods m;
    m.put("s", "name = S", kSettings);
    m.load();
    CHECK(m.on("s") && m.mod("s").pages.size() == 1 && m.mod("s").pages[0].heading == "Set");
    m.tell("say");
    CHECK(m.game.wasLogged("now\ttrue\t100\tr\tRex\t118\t4FD1B5FF"));
    CHECK(m.row("s", "Size") && !m.row("s", "Tint") && m.row("s", "Side")->options == std::vector<std::string>({"Left", "Right"}) && m.row("s", "Name")->says == "Rex");
    CHECK(m.host->hotkey(0x76) && m.game.wasLogged("pressed"));
    CHECK(m.use("s", "Side", 0) && m.game.wasLogged("changed\tside\tl") && m.row("s", "Tint") && m.row("s", "Tint")->colours.size() == m.row("s", "Tint")->options.size());
    CHECK(m.use("s", "Tint", 5) && m.use("s", "Show", 0) && !m.row("s", "Size"));
    CHECK(m.use("s", "Name"));
    const lh::Host::Wishes wish = m.host->takeWishes();
    CHECK(wish.ask && wish.askTitle == "Name" && wish.askStart == "Rex");
    m.host->answer("Bello\nX");
    CHECK(m.row("s", "Name")->says == "Bello");
    m.tell("code"), m.tell("say"), m.tell("bad"), m.tell("store");
    CHECK(m.game.wasLogged("now\tfalse\t70\tl\tBello\t118\tEB5757FF"));
    CHECK(m.game.wasLogged("vh.settings: no setting is called \"nothing\"") && m.game.wasLogged("not a value of the setting \"side\"") && m.game.wasLogged("not a value of the setting \"show\""));
    CHECK(vtest::ScriptedGame::countIn(m.game.lines, "changed\tsize") == 0);  // what the mod sets itself it knows
    m.tick(1, 1100);
    const std::string kept = m.file("s\\settings.json");
    CHECK(kept.find("\"side\":\"l\"") != std::string::npos && kept.find("\"size\":70") != std::string::npos && kept.find("call") == std::string::npos);
    CHECK(m.file("s\\store.json") == "{\"money\":5}");  // apart from the store: a save state that turns the store back leaves them
    size_t page = 0, number = 0;
    m.row("s", "Call", &page, &number);
    CHECK(m.host->bindKey(m.host->generation(), m.at("s"), page, number, 'K').empty() && m.host->hotkey('K') && !m.host->hotkey(0x76));
    m.host->setOn(0, false);
    CHECK(m.file("s\\settings.json").find("\"key:call\":75") != std::string::npos);
    m.host->setOn(0, true), m.game.lines.clear(), m.tell("say");
    CHECK(m.game.wasLogged("now\tfalse\t70\tl\tBello\t75\tEB5757FF") && m.host->hotkey('K'));
    // a profile: all values at once, keys stay, changed hears of each
    CHECK(m.host->setSettings(0, "{\"size\":120,\"side\":\"gone\",\"key:call\":65,\"other\":1}"));
    m.tell("say");
    CHECK(m.game.wasLogged("now\ttrue\t120\tr\tRex\t75\t4FD1B5FF") && m.game.wasLogged("changed\tshow\ttrue") && m.game.wasLogged("changed\tname\tRex"));
    CHECK(m.use("s", "Back to the defaults"));
    m.tell("say");
    CHECK(m.game.wasLogged("now\ttrue\t100\tr\tRex\t75\t4FD1B5FF"));
    m.tick(1, 1100);
    CHECK(m.host->rowValues(0).empty());  // its rows are kept by their ids, not a second time by their labels
    m.host->setOn(0, false);
    CHECK(m.host->setSettings(0, "{\"size\":90}") && m.host->settings(0) == "{\"size\":90}");  // of a mod that is off
    m.host->setOn(0, true), m.tell("say");
    CHECK(m.game.wasLogged("now\ttrue\t90\tr"));
    // a file that holds no settings is kept beside, and a wrong value counts as none
    m.host->setOn(0, false), m.folder.put("s\\settings.json", "{broken"), m.host->setOn(0, true);
    CHECK(m.on("s") && m.file("s\\settings.json.bad") == "{broken" && m.game.wasLogged("It is kept as settings.json.bad"));
    m.host->setOn(0, false), m.folder.put("s\\settings.json", "{\"size\":\"big\",\"side\":3,\"show\":{},\"tint\":\"red\"}"), m.game.lines.clear(), m.host->setOn(0, true), m.tell("say");
    CHECK(m.game.wasLogged("now\ttrue\t100\tr\tRex\t118\t4FD1B5FF"));
    // a text that is too long is cut once, never inside of a character (letter by letter, 3 MB took the step limit of the mod)
    m.tell("cut");
    CHECK(m.game.wasLogged("cut\tabcd\t4") && m.game.wasLogged("cut\tabc\xC3\xA4\t5") && m.game.wasLogged("cut\traw\t5") && m.game.wasLogged("cut\tmany\t5"));
    CHECK(m.on("s"));
}
void wrongSettings() {
    const std::pair<const char*, const char*> wrong[] = {
        {"vh.settings()", "a table with the settings"}, {"vh.settings{5}", "entry 1 is a table"}, {"vh.settings{{id='a'}}", "label of entry 1"}, {"vh.settings{{id='a',label='A',type='x'}}", "type of entry 1"},
        {"vh.settings{{id='a',label='A',default=1}}", "default of \"a\" is true or false"}, {"vh.settings{{id='a',label='A',min=1}}", "max of \"a\""}, {"vh.settings{{id='a',label='A',min=1,max=9000}}", "at most 201 steps"},
        {"vh.settings{{id='a',label='A',options={}}}", "options of \"a\""}, {"vh.settings{{id='a',label='A',options={'x'},default='y'}}", "one of its options"},
        {"vh.settings{{id='a',label='A'},{id='a',label='B'}}", "two entries have the id"}, {"vh.settings{{id='a',label='A',when='b'}}", "names no other setting"},
        {"vh.settings{{id='a',label='A',type='colour',default='red'}}", "a colour like"}, {"vh.settings{{id='a',label='A',type='key',default='nokey'}}", "the name of a key"}, {"vh.settings{changed=1}", "changed is a function"}};
    for (const auto& [code, why] : wrong) {
        Mods m;
        m.put("w", "", code);
        m.load();
        check(code, !m.on("w") && m.mod("w").error.find(why) != std::string::npos && m.mod("w").error.find("vh.settings") != std::string::npos, m.mod("w").error);
    }
}

const char kPart[] = R"(
local count = vh.store.get("count", 0) + 1
vh.store.set("count", count)
vh.log(vh.part.id, "starts", count, vh.part.running("two"))
local page = vh.page(vh.part.id .. " page")
local cfg = vh.settings{{id = "size", label = "Size " .. vh.part.id, min = 1, max = 9, default = 5}, changed = function(_, v) vh.log(vh.part.id, "size", v) end}
page:toggle("Loud " .. vh.part.id, false, function(v) vh.log(vh.part.id, "loud", v) end)
page:key("go", "Go " .. vh.part.id, nil, function() end)
vh.every(1000, function() vh.log(vh.part.id, "alive", cfg.size) end)
vh.on("break-" .. vh.part.id, function() error("broken") end)
vh.on("wait-" .. vh.part.id, function() vh.after(1, function() vh.dim(1, 0); vh.wait(10); error("half way") end) end)
vh.on("pay", function() vh.cash_add(1) end)
vh.marker_add({x = 1, y = 2, z = 3})
vh.task_line("job", {left = vh.part.id})
vh.on_frame(function() vh.meter(vh.part.id, "M", 0.5) end)
vh.on_stop(function() vh.log(vh.part.id, "stops") end)
)";
void bundles() {
    Mods m;
    m.put("b", "name = Bundle", R"(
local b = vh.bundle{title = "All", {area = "First"}, {id = "one", name = "One", on = true, about = "The first."}, {id = "two", name = "Two"}, {id = "gone", name = "Gone"},
  changed = function(id, on) vh.log("part", id, on) end, top = function(page) page:info("Hello") end}
vh.on("both", function() b.switch("two") end)
vh.on("ask", function() vh.log("running", b.running("one"), b.running("two")) end))");
    for (const char* id : {"one", "two"}) m.folder.put(std::string("b\\parts\\") + id + "\\main.lua", kPart);
    m.load();
    CHECK(m.on("b") && m.game.wasLogged("parts/gone/main.lua is not there") && m.game.wasLogged("one\tstarts\t1\tfalse") && !m.game.wasLogged("two\tstarts"));
    const auto& first = m.mod("b").pages[0];
    CHECK(first.heading == "All" && first.rows[0].label == "Hello" && first.rows[1].kind == lh::Item::SECTION && first.rows[2].part == "one" && *first.rows[2].on && first.rows[3].label == "Settings: one page" && first.rows[5].part == "two");
    CHECK(m.use("b", "Two", 1) && m.game.wasLogged("two\tstarts\t1") && m.game.wasLogged("part\ttwo\ttrue"));
    m.game.lines.clear(), m.tick(1, 1000);
    CHECK(m.game.wasLogged("one\talive\t5") && m.game.wasLogged("two\talive\t5"));
    CHECK(m.use("b", "Size one", 8) && m.game.wasLogged("one\tsize\t9") && !m.game.wasLogged("two\tsize"));  // the same ids, kept apart
    CHECK(m.use("b", "Loud two", 1) && m.game.wasLogged("two\tloud\ttrue"));
    // an error stays with its part: the third within a minute stops it, one behind a wait does at once
    m.tell("break-one"), m.tell("break-one"), m.tell("ask");
    CHECK(m.game.wasLogged("running\ttrue\ttrue"));
    m.tell("break-one"), m.tell("ask");
    CHECK(m.on("b") && m.game.wasLogged("running\tfalse\ttrue") && m.game.wasLogged("one\tstops") && m.game.wasTold("One stopped after errors"));
    m.game.lines.clear(), m.tick(1, 1000);
    CHECK(!m.game.wasLogged("one\talive") && m.game.wasLogged("two\talive"));
    m.tell("wait-two"), m.tick(3), m.tell("ask");
    CHECK(m.on("b") && m.game.wasLogged("running\tfalse\tfalse"));
    // both choices are in settings.json, the stores of the parts in the store
    m.tell("both"), m.tick(4);
    m.host->setOn(0, false);
    CHECK(m.file("b\\settings.json").find("\"on:two\":true") != std::string::npos && m.file("b\\settings.json").find("\"one.size\":9") != std::string::npos);
    CHECK(m.file("b\\store.json").find("\"two.count\":2") != std::string::npos);
    m.host->setOn(0, true), m.game.lines.clear(), m.tell("ask");
    CHECK(m.game.wasLogged("running\ttrue\ttrue"));  // an error stops a part for now, the player's choice stays
    // a profile puts the switches of the parts back as well
    CHECK(m.host->setSettings(0, "{\"on:one\":false,\"two.size\":3}"));
    m.game.lines.clear(), m.tell("ask"), m.tick(1, 1000);
    CHECK(m.game.wasLogged("running\tfalse\tfalse"));
    const std::pair<const char*, const char*> wrong[] = {{"vh.bundle()", "a table with the parts"}, {"vh.bundle{{}}", "entry 1 has an id"}, {"vh.bundle{{id='a/b',name='x'}}", "the name of a folder"},
                                                         {"vh.bundle{{id='a'}}", "name of \"a\""}, {"vh.bundle{} vh.bundle{}", "one bundle"}, {"vh.bundle{{id='a',name='A'},{id='a',name='A'}}", "two parts have the id"}};
    for (const auto& [code, why] : wrong) {
        Mods w;
        w.put("w", "", code), w.folder.put("w\\parts\\a\\main.lua", "");
        w.load();
        check(code, !w.on("w") && w.mod("w").error.find(why) != std::string::npos && w.mod("w").error.find("vh.bundle") != std::string::npos, w.mod("w").error);
    }
    Mods d;  // what the player has not allowed does not stop a part, however often
    d.put("d", "permissions = natives, cash", "vh.bundle{{id = 'one', name = 'One', on = true}, {id = 'two', name = 'Two', on = true}}");
    for (const char* id : {"one", "two"}) d.folder.put(std::string("d\\parts\\") + id + "\\main.lua", kPart);
    d.host->askForOutside({}), d.load(), d.host->decide(0, {"cash"});
    for (int i = 0; i < 8; ++i) d.tell("pay");
    d.game.lines.clear(), d.tick(1, 1000);
    CHECK(d.on("d") && d.game.wasLogged("one\talive") && d.game.purse == 100);
}

// Two parts of a bundle want the same key and call a meter the same: neither takes it from the other (code review B18).
const char kSharing[] = R"(
vh.hotkey("F7", function() vh.log(vh.part.id, "key") end)
vh.on("meter", function() vh.log(vh.part.id, "meter", vh.meter("a-meter-of-23-bytes-len", vh.part.id, 0.5)) end)
vh.on("unmeter-" .. vh.part.id, function() vh.meter("a-meter-of-23-bytes-len") end)
vh.on("free-" .. vh.part.id, function() vh.hotkey("f7", nil) end)
vh.on("timers", function()
  local late = vh.after(100000, function() vh.log(vh.part.id, "late") end)
  vh.after(1, function() vh.log(vh.part.id, "fired") end)
  vh.log(vh.part.id, "cancelled", vh.cancel(late), vh.cancel(late))
end)
)";
// vh.on_stop(function(why) ... end): each way a mod ends says which one it is (menu/lua/gate.cpp, endMod).
void stopReasons() {
    Mods m;
    const char* const code = "vh.on_stop(function(why, more) vh.log(vh.mod.folder, 'stopped', why, more) end)\nvh.on('boom-' .. vh.mod.folder, function() error('boom') end)";
    m.put("base", "name = Base", code);
    m.put("user", "name = User\nrequires = base", code);
    m.put("solo", "name = Solo", code);
    m.put("old", "name = Old", "vh.on_stop(function() vh.log('old', 'stopped', 'without a word') end)");  // a mod of before: it takes no argument
    m.put("bund", "name = Bund", "vh.bundle{{id = 'one', name = 'One', on = true}, {id = 'two', name = 'Two', on = true}}");
    for (const char* id : {"one", "two"}) m.folder.put(std::string("bund\\parts\\") + id + "\\main.lua", "vh.on_stop(function(why, more) vh.log(vh.part.id, 'part stopped', why, more) end)\nvh.on('boom-' .. vh.part.id, function() error('boom') end)");
    m.load(), m.tick(2);
    const auto heard = [&m](const char* who, const char* why) {
        const std::string line = std::string(who) + "\tstopped\t" + why + "\tnil";
        const bool once = m.game.wasLogged(line);
        m.game.lines.clear();
        return once;
    };
    const std::wstring dir = m.folder.path().wstring();
    CHECK(m.on("solo") && m.on("user") && m.on("old") && !m.game.wasLogged("stopped"));
    m.host->setOn(m.at("solo"), false);
    CHECK(heard("solo", "off"));                                                  // the player switched it off
    m.host->setOn(m.at("solo"), true), m.host->setOn(m.at("solo"), true);
    CHECK(m.on("solo") && heard("solo", "reload"));                               // switched on while it ran: loaded again
    m.host->setOn(m.at("old"), false);
    CHECK(m.game.wasLogged("old\tstopped\twithout a word"));                      // a function without an argument runs as ever
    m.host->putStores(dir, {{"solo", "{}"}}), m.tick();
    CHECK(m.on("solo") && heard("solo", "load"));                                 // a save was loaded
    m.host->putStores(dir, {{"solo", "{}"}}, "undo"), m.tick();
    CHECK(heard("solo", "undo"));                                                 // the load was taken back
    m.host->putStores(dir, {{"solo", "{}"}}, "fresh"), m.tick();
    CHECK(heard("solo", "fresh"));                                                // a new game
    m.tell("boom-solo");
    CHECK(!m.on("solo") && heard("solo", "error"));                               // stopped by an error
    m.host->setOn(m.at("base"), false), m.tick(2);
    CHECK(!m.on("user") && m.game.wasLogged("base\tstopped\toff\tnil") && heard("user", "needs"));  // the mod it needs is gone
    m.host->setOn(m.at("base"), true), m.tick(2), m.game.lines.clear();
    // the parts of a bundle: "off" when a part alone goes, "error" after its errors, else what the whole mod was told
    CHECK(m.use("bund", "Two", 0) && m.game.wasLogged("two\tpart stopped\toff\tnil") && !m.game.wasLogged("one\tpart stopped"));
    m.game.lines.clear(), m.host->putStores(dir, {{"bund", "{}"}}, "undo"), m.tick();
    CHECK(m.game.wasLogged("one\tpart stopped\tundo\tnil") && !m.game.wasLogged("two\tpart stopped"));
    m.game.lines.clear();
    for (int i = 0; i < 12 && !m.game.wasLogged("part stopped"); ++i) m.tell("boom-one");
    CHECK(m.game.wasLogged("one\tpart stopped\terror\tnil"));
    m.game.lines.clear(), m.load();
    CHECK(m.game.wasLogged("base\tstopped\treload\tnil") && m.game.wasLogged("user\tstopped\treload\tnil"));  // all mods are loaded again
}
void partsApart() {
    Mods m;
    m.put("b", "name = Bundle", "vh.bundle{{id = 'one', name = 'One', on = true}, {id = 'two', name = 'Two', on = true}}");
    for (const char* id : {"one", "two"}) m.folder.put(std::string("b\\parts\\") + id + "\\main.lua", kSharing);
    m.load();
    const auto meters = [] {
        std::string out;
        for (const auto& e : vhmeter::all()) out += std::string(out.empty() ? "" : " ") + e.id + "=" + e.label;
        return out;
    };
    vhmeter::all().clear();
    CHECK(m.on("b") && m.host->hotkey(VK_F7) && m.game.wasLogged("one\tkey") && m.game.wasLogged("two\tkey"));  // one press, both parts
    m.tell("meter");
    CHECK(meters() == "a-meter-of-23-bytes-len=one a-meter-of-23-bytes-l~2=two" || meters() == "a-meter-of-23-bytes-len=two a-meter-of-23-bytes-l~2=one");  // two meters, and 23 bytes at most
    CHECK(m.game.wasLogged("one\tmeter\ttrue") && m.game.wasLogged("two\tmeter\ttrue"));
    const std::string firstHas = vhmeter::all().at(0).label;  // the part that came first has the plain id
    m.tell("unmeter-" + firstHas);
    CHECK(vhmeter::all().size() == 1 && vhmeter::all()[0].label != firstHas);  // the other one's stays
    m.tell("meter");
    CHECK(vhmeter::all().size() == 2);  // and it keeps its own id, the first one comes back beside it
    m.tell("free-one"), m.game.lines.clear();
    CHECK(m.host->hotkey(VK_F7) && !m.game.wasLogged("one\tkey") && m.game.wasLogged("two\tkey"));  // one gave the key up: the other still has it
    CHECK(m.use("b", "Two", 0) && !m.host->bound(VK_F7));  // the last one is off: the key is free
    CHECK(vhmeter::all().size() == 1 && vhmeter::all()[0].label == std::string("one"));  // its meter went with it, the other's stays
    m.game.lines.clear(), m.tell("timers"), m.tick(2);
    CHECK(m.game.wasLogged("one\tcancelled\ttrue\tfalse") && m.game.wasLogged("one\tfired") && !m.game.wasLogged("one\tlate"));  // vh.cancel of a part
    vhmeter::all().clear();
}

void profiles() {
    Mods m;
    m.put("p", "", R"(
local page, more = vh.page("Main"), nil
page:toggle("Part", false, function(on) vh.log("part", on); more = more or vh.page("More"); more:clear(); if on then more:choice("Mode", {"Slow", "Fast"}, 1, function(i) vh.log("mode", i) end) end end)
page:slider("Speed", 0, 1, 0.1, 0.3, function(v) vh.log("speed", v) end)
page:toggle("Same", false, function(v) vh.log("first", v) end)
page:toggle("Same", false, function(v) vh.log("second", v) end)
page:toggle("Start it", false, function(v) vh.log("started", v) end)
page:no_profile()
page:action("Run", function() vh.log("ran") end)
page:key("k", "Key", "K", function() end))");
    m.load();
    const auto now = m.host->rowValues(0);
    CHECK(now.size() == 4 && now[0].label == "Part" && now[0].value == "off" && now[1].value == "0.3" && now[2].label == "Same" && now[3].label == "Same (2)");
    m.game.lines.clear();
    // the page "More" only comes with the switch, and it stands in front of it in the list
    CHECK(m.host->setRows(0, {{"More", "Mode", "Fast"}, {"Main", "Part", "on"}, {"Main", "Speed", "0.3"}, {"Main", "Same (2)", "on"}, {"Main", "Start it", "on"}, {"Main", "Gone", "on"}}) == 2);
    CHECK(m.game.wasLogged("part\ttrue") && m.game.wasLogged("mode\t2") && m.game.wasLogged("second\ttrue") && !m.game.wasLogged("first") && !m.game.wasLogged("speed") && !m.game.wasLogged("started") && !m.game.wasLogged("ran"));
    CHECK(m.host->rowValues(0).size() == 5 && m.host->rowValues(0)[4].value == "Fast");
    CHECK(m.host->setRows(0, {{"Main", "Speed", "7"}, {"Main", "Speed", "x"}, {"Main", "Part", "maybe"}}) == 0 && m.host->rowValues(0)[1].value == "0.3");  // no value of the row: left alone
    // Two pages of the same name, as two parts of a bundle may make them
    Mods t;
    t.put("t", "", R"(
for i = 1, 3 do
    local page = vh.page(i < 3 and "Car" or "Boat")
    page:toggle("Lights", false, function(on) vh.log(i .. " lights", on) end)
    if i == 2 then page:toggle("Horn", false, function(on) vh.log(i .. " horn", on) end) end
end)");
    t.load();
    const auto rows = [&t] {
        std::string all;
        for (const lh::RowValue& r : t.host->rowValues(0)) all += r.page + "/" + r.label + "=" + r.value + " ";
        return all;
    };
    CHECK(rows() == "Car/Lights=off Car (2)/Lights=off Car/Horn=off Boat/Lights=off ");
    CHECK(t.host->setRows(0, {{"Car (2)", "Lights", "on"}, {"Car", "Horn", "on"}}) == 0 && rows() == "Car/Lights=off Car (2)/Lights=on Car/Horn=on Boat/Lights=off ");
    // a profile from before: both pages under the same name, in the order of the pages
    CHECK(t.host->setRows(0, {{"Car", "Lights", "on"}, {"Car", "Lights", "off"}, {"Car", "Horn", "off"}, {"Car", "Lights", "off"}}) == 0 && rows() == "Car/Lights=on Car (2)/Lights=off Car/Horn=off Boat/Lights=off ");
}

}  // namespace

void playersOrder() {  // host.setOrder: loading, ticks, events and people follow it; a manifest wins; a bad list does no harm
    Mods m;
    for (const char* id : {"a", "b", "c"})
        m.put(id, std::string("name = ") + id, "vh.log('loaded', '" + std::string(id) + "') vh.on_frame(function() vh.log('tick', '" + id + "') end) vh.on('ping', function() vh.log('heard', '" + id + "') end)");
    m.put("d", "name = d\nrequires = b", kNothing);
    const auto lines = [&m](const std::string& word) {
        std::string out;
        for (const std::string& line : m.game.lines)
            if (const size_t at = line.find(word + "\t"); at != std::string::npos) out += line.substr(at + word.size() + 1);
        m.game.lines.clear();
        return out;
    };
    m.load();
    CHECK(m.order() == "a b c d" && lines("loaded") == "abc");
    m.host->setOrder({"c", "D", "gone", "a"}), m.load();
    CHECK(m.order() == "c a b d" && lines("loaded") == "cab" && m.on("d"));  // d needs b, which is not named and so comes last
    m.tick();
    CHECK(lines("tick") == "cab");
    m.tell("ping");
    CHECK(lines("heard") == "cab");
    m.host->setOn(m.at("a"), false), m.host->setOn(m.at("a"), true);
    CHECK(m.order() == "c a b d");
    m.host->setOrder({"c", "c", "", "..", "a"}), m.load();
    CHECK(m.order() == "c a b d");
    m.host->setOrder({}), m.load();
    CHECK(m.order() == "a b c d");
    // of two that exclude each other the first one stays: the order decides which
    m.put("a", "name = a\nconflicts = b", kNothing), m.put("d", "name = d", kNothing);
    m.load();
    CHECK(m.on("a") && !m.on("b"));
    m.host->setOrder({"b", "a"}), m.load();
    CHECK(!m.on("a") && m.on("b"));
}

int main() {
    const std::pair<const char*, void (*)()> groups[] = {{"loading", loading}, {"playersOrder", playersOrder}, {"refusedManifests", refusedManifests}, {"asking", asking}, {"askingToBorrow", askingToBorrow}, {"askingMore", askingMore}, {"heldBack", heldBack}, {"ownAndSafe", ownAndSafe},
                                                         {"settings", settings}, {"wrongSettings", wrongSettings}, {"bundles", bundles}, {"partsApart", partsApart}, {"stopReasons", stopReasons}, {"profiles", profiles}};
    for (const auto& [name, run] : groups) {
        try { run(); } catch (const std::exception& e) { check(std::string(name) + ": to its end", false, e.what()); }
    }
    return vtest::finish("modhosttest");
}
