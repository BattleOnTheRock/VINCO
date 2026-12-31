// vh.game_screens, vh.screen and what belongs to it (menu/lua/api_screens.cpp), with the real screens of the menu (menu/screens_core.h)
// behind a made-up game: tables of a mod become pages, presses find their functions, a mod that fails ends alone, and the game has its
// keys again whatever happens. Then the test functions T.screen and T.screen_close, as the test.lua of a mod uses them.
#include <windows.h>

#include <cmath>
#include <functional>
#include <map>

#include "../menu/lua/inside.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using vtest::check;
using namespace vhscreen;
namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

struct Stage : lh::Game {
    uint64_t now = 100000;
    std::vector<std::string> lines;
    std::map<std::string, int> parts;
    bool told = true;  // the game's screens can be read
    int acts = 0;
    Screens screens;
    Signs signs() {
        Signs s;
        s.now = now, s.danger = danger, s.mission = inMission;
        s.shown = [this](const std::string& p) { return parts.count(p) ? parts[p] : 0; };
        return s;
    }
    const char* danger = nullptr;
    bool inMission = false;
    int keys = 0;
    uint64_t ticks() override { return now; }
    uint64_t runNumber() override { return 7; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& t) override { lines.push_back(t); }
    void notify(const std::string&) override {}
    lh::NativeAnswer callNative(uint64_t, const uint64_t*, int) override { return {}; }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
    void playerActs(bool begin) override { acts += begin ? 1 : -1; }
    bool gameScreens(std::vector<std::string>* out) override {
        for (const auto& p : parts) if (p.second == 1) out->push_back(p.first);
        return told;
    }
    bool screenAdd(Def d) override { return screens.add(std::move(d)); }
    void screenRemove(const std::string& key) override { screens.remove(key); }
    bool screenOpen(const std::string& key, const std::string& path, bool alone, std::string* why) override { return screens.open(key, path, signs(), why, alone); }
    void screenClose(const std::string& key) override { screens.close(key); }
    void screenEnd(const std::string& key) override { screens.drop(key); }
    void screenRefresh(const std::string& key) override { screens.refresh(key); }
};
struct Rig {
    vtest::TempFolder folder{"vinco-luascreen"};
    Stage game;
    std::unique_ptr<lh::Host> host = std::make_unique<lh::Host>(game);
    void mod(const std::string& name, const std::string& code) { folder.put(fs::u8path(name) / "main.lua", "local log = vh.log local function err(f, ...) local ok, e = pcall(f, ...) return ok and 'none' or tostring(e) end " + code); }
    void load() { host->loadAll(folder.path().wstring()); }
    void tick(uint64_t ms = 20, const Input& in = {}) {
        game.now += ms;
        host->frame();
        if (game.screens.tick(static_cast<float>(ms) / 1000.f, game.signs(), in)) ++game.keys;
    }
    void run(int ms) { for (; ms > 0; ms -= 20) tick(); }
    void press(int k) {
        run(300);
        Input in;
        in.keys = {k};
        tick(20, in), tick();
    }
    bool on(size_t i) { return host->mods()[i]->on; }
    std::string said(const std::string& name) const {
        const std::string head = "Lua " + name + ": ";
        std::string all;
        for (const std::string& l : game.lines) if (l.compare(0, head.size(), head) == 0) all += (all.empty() ? "" : " ") + l.substr(head.size());
        return all;
    }
};

// "empty", "time", "paper" and "question": the fields of 2026-12-26.
void nothingAndTime() {
    Rig r;
    r.mod("m", R"(
key = vh.screen{id = 'q', name = 'Desk', look = 'counter', question = true, view = function(path)
  return {title = 'Desk', time = {12, 40}, paper = true, basket = {lines = {'one'}, total = 1}, {kind = 'text', text = 'for an older menu'},
    empty = path ~= 'full' and {text = 'Closed', sub = 'Open from eight to six', icon = 'home', tone = 'warn', button = 'All right', on = function() log('pressed') vh.screen_close(key) end} or nil}
end, on_close = function(why) log('closed ' .. why) end}
vh.on('open', function(_, path) log(tostring(vh.screen_open(key, path))) end))");
    r.load(), r.host->event("open", "\"\""), r.tick(), r.tick();
    const Page& p = r.game.screens.page();
    check("it stands in place of the items", p.items.size() == 1 && p.items[0].kind == kEmpty && p.items[0].act == kEmptyAct && p.items[0].word == "All right" && p.items[0].sign == vhphone::I_HOME && !p.basket.there, r.said("m") + ", " + std::to_string(p.items.size()) + ", kind " + std::to_string(p.items.empty() ? -1 : p.items[0].kind) + ", act " + std::to_string(p.items.empty() ? -1 : p.items[0].act) + ", sign " + std::to_string(p.items.empty() ? -1 : p.items[0].sign) + p.items[0].word);
    check("the time, the paper, the question", p.left == 12.f && p.all == 40.f && p.paper && r.game.screens.current()->question);
    r.press(K_ENTER), r.tick();
    check("its button is found", has(r.said("m"), "pressed closed closed") && !r.game.screens.up(), r.said("m"));
    r.host->event("open", "\"full\""), r.tick(), r.tick();
    check("without it the page is as before", r.game.screens.page().items.size() == 1 && r.game.screens.page().items[0].kind == Item::TEXT && r.game.screens.page().basket.there, r.said("m"));
}

void theGamesOwn() {
    Rig r;
    r.mod("m", "vh.on('game_screen', function(_, v) log(v.name, v.open) end) vh.on('ask', function() local s = vh.game_screens() log(s and #s .. ':' .. table.concat(s, ',') or 'nil') end)");
    r.load();
    const auto ask = [&] { r.host->event("ask", "{}"), r.tick(); };
    ask();
    check("nothing is open", r.said("m") == "0:", r.said("m"));
    r.game.parts = {{"0x04802F75", 1}, {"map", 0}, {"shop_menu", 1}}, ask();
    check("the open ones by name", has(r.said("m"), "2:0x04802F75,shop_menu"), r.said("m"));
    r.game.told = false, ask();
    check("it cannot tell: nil", has(r.said("m"), "shop_menu nil"), r.said("m"));
    r.host->event("game_screen", "{\"name\":\"atm\",\"open\":true}"), r.tick();
    check("the event", has(r.said("m"), "atm\ttrue"), r.said("m"));
}

const char* const kShop = R"(
basket = {} paid = 0
key = vh.screen{id = 'shop', name = 'Corner shop', look = 'shelf', place = 'Ocean Drive', over = 'shop_menu', icon = 'bag', colour = 0x3E7F5B,
  on_close = function(why) log('closed ' .. why) end,
  view = function(path)
    if path == 'odd' then return 5 end
    if path == 'bad' then error('broken') end
    local p = {title = 'Corner shop ' .. path, right = 'Wallet $9', person = {name = 'Rosa', says = 'Hello'},
      groups = {{id = 'food', text = 'Food', right = 2}, {name = 'Drinks', on = function() log('drinks') end}, {text = 'Offers', open = 'offers', on = false}, 'Rest'},
      {text = 'Apple', price = 1234, old_price = 2.5, picture = 0x3ADCAB33, count = basket.apple or 0, most = 5, on_count = function(n) basket.apple = n log('apple ' .. n) end, tag = 'New', group = 'food'},
      {text = 'Pear', price = '3 dollars', picture = 0x1E4C5B339626C217, lock = 'Sold out', bars = {{'Speed', 0.7, 0.4}, {'Room', 2}, 5}},
      'only words',
      {kind = 'button', text = 'No', on = function(d) log('no ' .. d) return false, 'Not today' end},
      {text = 'Yes', on = function() log('yes') return true, 'nothing of this' end}}
    if basket.apple then p.basket = {lines = {{text = 'Apple', right = 1234, count = basket.apple, sub = '2 x $4'}, 'words'}, total = 1234 * basket.apple, confirm = 'Buy?', pay = function() paid = paid + 1 basket = {} log('paid') end} end
    if paid > 0 then p.receipt = {title = 'Thanks', total = 1234, lines = {{text = 'Apple', right = '$1,234'}}, on = function() paid = 0 log('put away') end} end
    return p
  end}
log(tostring(key))
vh.on('game_screen', function(_, v) if v.open then log(tostring(vh.screen_open(key, ''))) end end)
vh.on('open', function(_, path) log('open', vh.screen_open(key, path)) end)
vh.on('again', function() vh.screen_close(key) vh.screen_open(key, 'more') log('again') end)
vh.on('close', function() vh.screen_close(key) log('closing') end)
)";
void aShop() {
    Rig r;
    r.mod("m", kShop);
    r.load(), r.tick();
    check("vh.screen gives its id", r.said("m") == "shop" && r.game.screens.count() == 1, r.said("m"));
    r.host->event("open", "\"\""), r.tick();
    check("without the game's shop it says why not", has(r.said("m"), "open\tfalse\tthe game's own screen is not open"), r.said("m"));
    r.game.parts["shop_menu"] = 1, r.host->event("game_screen", "{\"name\":\"shop_menu\",\"open\":true}"), r.tick();
    if (!check("with it, it opens", has(r.said("m"), "true") && r.game.screens.phase() == Screens::UP && r.game.screens.blocks(), r.said("m"))) return;
    const Page& p = r.game.screens.page();
    check("title, right, person", p.title == "Corner shop " && p.right == "Wallet $9" && p.person.name == "Rosa" && p.person.says == "Hello");
    check("groups: a table, a function, a page, a text", p.groups.size() == 4 && p.groups[0].id == "food" && p.groups[0].right == "2" && p.groups[1].text == "Drinks" && p.groups[1].act == 2 && !p.groups[2].chosen && p.groups[2].open == "offers" && p.groups[3].id == "Rest");
    check("a number is money, a text stays", p.items[0].price == "$1,234" && p.items[0].oldPrice == "$2.50" && p.items[1].price == "3 dollars", p.items[0].price + " " + p.items[0].oldPrice);
    check("a picture by hash and by key", p.items[0].picture == "0x3ADCAB33" && p.items[1].picture == "0x1E4C5B339626C217", p.items[0].picture + " " + p.items[1].picture);
    check("bars, and against what you have", p.items[1].bars.size() == 2 && p.items[1].bars[0].was > 0.39f && p.items[1].bars[1].value == 1.f && p.items[1].bars[1].was < 0.f);
    check("a plain text is an item", p.items[2].kind == vhphone::Item::TEXT && p.items[2].text == "only words" && !p.basket.there && !p.receipt.there);
    r.press(K_PLUS), r.press(K_PLUS);
    check("the stepper tells the new count", has(r.said("m"), "apple 1 apple 2") && r.game.screens.page().items[0].count == 2, r.said("m"));
    const Basket& b = r.game.screens.page().basket;
    check("the basket", b.there && b.pays && b.lines.size() == 2 && b.lines[0].count == 2 && b.lines[0].right == "$1,234" && b.lines[0].sub == "2 x $4" && b.lines[1].text == "words" && b.total == "$2,468", b.total);
    r.press(K_PLUS), r.press(K_PLUS), r.press(K_PLUS), r.press(K_PLUS);
    check("never more than most", r.game.screens.page().items[0].count == 5);
    while (r.game.screens.focus() && r.game.screens.focus()->what != S_PAY) r.press(K_NEXT);
    r.press(K_ENTER);
    check("paying asks first", r.game.screens.asks() == "Buy?");
    r.press(K_ENTER);
    check("paid once, with a receipt", has(r.said("m"), "paid") && r.game.screens.receipt() && r.game.screens.page().receipt.total == "$1,234", r.said("m"));
    r.press(K_ENTER);
    check("putting it away is told", has(r.said("m"), "put away") && !r.game.screens.receipt());
    r.press(K_GROUP_AFTER);
    check("a group with a function", has(r.said("m"), "drinks"), r.said("m"));
    r.press(K_LAST);
    r.press(K_ENTER);
    check("true and a text: nothing is told", has(r.said("m"), "yes") && r.game.screens.said().empty(), r.said("m") + " / " + r.game.screens.said());
    r.press(K_UP), r.press(K_ENTER);
    check("false and a text: the player is told", has(r.said("m"), "no 0") && r.game.screens.said() == "Not today" && r.game.acts == 0, r.said("m") + " / " + r.game.screens.said());
    r.host->event("open", "\"odd\""), r.run(100);
    check("a page that is no table is an empty one, no error", r.on(0) && r.game.screens.path() == "odd" && r.game.screens.page().items.size() == 1, r.game.screens.path());
    r.host->event("close", "{}"), r.run(100);
    check("vh.screen_close: the game's own is told to go, once", r.game.keys == 1 && !r.game.screens.blocks());
    r.game.parts["shop_menu"] = 0, r.run(100);
    check("on_close at the end", has(r.said("m"), "closed closed") && !r.game.screens.up(), r.said("m"));
    r.game.parts["shop_menu"] = 1, r.host->event("open", "\"\""), r.run(100);
    r.game.danger = "you are wanted", r.tick();
    check("danger: gone at once, the reason is told", has(r.said("m"), "closed danger") && !r.game.screens.blocks() && r.game.keys == 1, r.said("m"));
    r.game.danger = nullptr, r.host->event("open", "\"\""), r.run(100), r.game.inMission = true, r.tick();
    check("a mission: the same", has(r.said("m"), "closed mission") && !r.game.screens.up());
}

void aHall() {
    Rig r;
    r.mod("m", R"(
vh.after(20, function() vh.screen_open('h') end)
vh.screen{id = 'h', name = 'Hall', look = 'hall', view = function() return {rail = {title = 'House', sign = 'crown', lines = {{text = 'Visits', right = '3'}}},
  scene = {clock = 7,
    {'box', x = 10, y = 20, w = 30, h = 40, r = 5, colour = 0x102030, to = 0x405060, at = 100, ms = 200, ease = 'bounce', from = {x = -10, scale = 0.5}, ['until'] = 900},
    {'text', text = 'Won', x = 1, y = 2, align = 'right', value = 50, from = {value = 10}},
    {'card', rank = 12, suit = 3, down = true, flip = 40}, {'reel', count = 3, parts = {'seven', {text = 'bar', colour = 0x010203}}, value = 5, from = {reel = 2}},
    {'reel', parts = {'seven'}, value = 5}, {'wheel', ball = 90, from = {ball = 700, turn = 5}},
    {'box', x = 0/0, y = 1e30, r = -1/0, value = 0/0, turn = 0/0, alpha = 0/0, at = 0/0, ms = 1e30, flip = 0/0, from = {x = 0/0, value = 0/0, ball = 0/0}, ball = 0/0}},
  {text = 'Desk', rail = true, open = 'desk'}, {text = 'Field', bare = true, spot = {x = 100, y = 50, w = 60, h = 70}, on = function() log('field') end}, {text = 'Spin', main = true, on = function() log('spin') end}} end}
vh.screen{id = 'w', name = 'W', look = 'hall', view = function() return {scene = {{'cloud', x = 1}}} end}
vh.on('wrong', function() vh.screen_open('w') end)
)");
    r.load(), r.run(200);
    if (!check("a hall is open", r.game.screens.phase() == Screens::UP, r.host->mods()[0]->error)) return;
    const Page& p = r.game.screens.page();
    const auto& t = p.scene.things;
    if (!check("its stage has all its things", p.scene.there && p.scene.clock == 7 && t.size() == 7, std::to_string(t.size()))) return;
    check("a box, its colours and its way", t[0].kind == vhhall::BOX && t[0].x == 10.f && t[0].h == 40.f && t[0].colour == 0x102030FFu && t[0].to == 0x405060FFu && t[0].at == 100.f && t[0].ms == 200.f &&
        t[0].ease == vhhall::BOUNCE && t[0].until == 900.f && t[0].has[0] && t[0].fx == -10.f && !t[0].has[1] && t[0].has[3] && t[0].fscale == 0.5f);
    check("a number that counts up", t[1].rolls && t[1].fvalue == 10 && t[1].value == 50 && t[1].align == 2);
    check("a card", t[2].rank == 12 && t[2].suit == 3 && t[2].down && t[2].flip == 40.f);
    check("a reel: from a stop, or standing", t[3].parts.size() == 2 && t[3].parts[1].colour == 0x010203FFu && t[3].fvalue == 2 && t[3].value == 5 && t[4].fvalue == 5);
    check("a wheel with its ball", t[5].ball == 90.f && t[5].fball == 700.f && t[5].fturn == 5.f);
    const vhhall::Thing& odd = t[6];
    bool sound = odd.fvalue > -10000001 && odd.value > -10000001;
    for (const float f : {odd.x, odd.y, odd.r, odd.turn, odd.alpha, odd.at, odd.ms, odd.flip, odd.fx, odd.ball, odd.fball}) sound = sound && std::isfinite(f) && std::fabs(f) <= 60000.f;
    check("what is no number does no harm", sound);
    check("the strip at the left", p.rail.there && p.rail.title == "House" && p.rail.sign == "crown" && p.rail.lines.size() == 1 && p.items[0].rail);
    check("a field on the stage, and the large button", p.items[1].bare && p.items[1].spot.x == 100.f && p.items[1].spot.h == 70.f && p.items[2].main);
    r.press(K_ENTER);
    check("Enter plays", has(r.said("m"), "spin"), r.said("m"));
    r.host->event("wrong", "{}"), r.run(100);
    check("a thing nobody knows is an error that says which", !r.on(0) && has(r.host->mods()[0]->error, "thing 1 of the scene"), r.host->mods()[0]->error);
}

void wrongOnes() {
    Rig r;
    r.mod("m", R"(
local v = function() return {} end
for _, t in ipairs{{}, {id = 'a'}, {id = 'a', view = 5}, {id = 'a', view = v, look = 'round'}, {id = 'a', view = v, window = 'round'}, {id = 'a', view = v, over = 'map'}, {id = 'a', view = v, over = 'nothing'}, {id = 'a', view = v, over = 'laptop'}} do log(err(vh.screen, t)) end
log(err(vh.screen, 5)) log(err(vh.screen_open)) log(vh.screen_open('nobody')) vh.screen_close('nobody') vh.screen_refresh('nobody')
log(tostring(vh.screen{id = 'x', view = v, over = '0x04802F75'})) for i = 2, 96 do vh.screen{id = 'x' .. i, view = v} end log(err(vh.screen, {id = 'more', view = v})) log(tostring(vh.screen{id = 'x2', view = v}))
)");
    r.load();
    const std::string s = r.said("m");
    check("every wrong table is refused in words", has(s, "it needs an id") && has(s, "view has to be a function") && has(s, "look is") && has(s, "window is \"card\", \"strip\" or \"full\", not \"round\"") && has(s, "not \"map\"") && has(s, "not \"nothing\"") && has(s, "not \"laptop\"") && has(s, "argument 1: a table"), s);
    check("a screen that is not there", has(s, "false\tthere is no such screen"), s);
    check("96 for one mod, the same again is no new one", has(s, "at most 96 for one mod") && r.game.screens.count() == 96 && r.on(0), s);
    r.host->setOn(0, false);
    check("they go with the mod", r.game.screens.count() == 0);
}

void aModThatFails() {
    static const char* const ways[] = {"view", "press", "table", "item", "loop"};
    for (const char* way : ways) {
        Rig r;
        const std::string w = way;
        r.mod("bad", "local n = 0 vh.screen{id = 's', name = 'S', look = 'counter', on_close = function() log('told') end, view = function(path) n = n + 1 " +
            std::string(w == "view" ? "if n > 1 then error('broken') end" : w == "loop" ? "if n > 1 then while true do end end" : w == "item" ? "if n > 1 then return {print} end" : "") +
            (w == "table" ? " if n > 1 then return setmetatable({}, {__index = function() error('from the table') end}) end" : "") +
            " return {{text = 'Go', on = function() " + (w == "press" ? "error('broken')" : "") + " end}} end} vh.after(20, function() vh.screen_open('s') end)");
        r.mod("good", "vh.on('ask', function() log('here') end)");
        r.load(), r.run(200);
        if (!check(w + ": it is open", r.game.screens.phase() == Screens::UP)) continue;
        r.press(K_ENTER), r.run(1500);
        check(w + ": that mod is off", !r.on(0) && !r.host->mods()[0]->error.empty(), r.host->mods()[0]->error);
        check(w + ": its screen is gone and the game has its keys", !r.game.screens.up() && !r.game.screens.blocks() && r.game.screens.count() == 0 && r.game.acts == 0);
        check(w + ": nothing of it is called any more", !has(r.said("bad"), "told"));
        r.host->event("ask", "{}"), r.tick();
        check(w + ": the others go on", r.on(1) && r.said("good") == "here");
    }
}

void underTest() {
    Rig r;
    r.mod("m", kShop);
    r.load(), r.tick();
    const auto play = [&](const std::string& test) {
        std::string why;
        if (!r.host->testStart(0, "@m/main.lua", "m", test, "", &why)) return "not started: " + why;
        for (int i = 0; i < 400 && r.host->tap.busy; ++i) r.tick(), r.host->tap.shot.clear();  // the menu has taken the picture
        std::string all = r.host->tap.error;
        for (const auto& s : r.host->tap.said) all += (s.verdict == 0 ? " +" : " FAIL ") + s.name + (s.verdict ? " " + s.detail : "");
        r.host->tap.on = false;
        return all;
    };
    const std::string out = play(R"(
T.noSweep = true
T.case('screens', function()
  T.emit('open', '') T.wait(300)
  local id, path = T.screen()
  T.ok('opened without the shop of the game', id == 'shop' and path == '', tostring(id))
  local p, words = T.screen('shop', '')
  T.ok('the page and its words', p.title == 'Corner shop ' and words:find('Apple', 1, true) and words:find('Rosa', 1, true) and words:find('Food', 1, true), words)
  p[1].on_count(2) p = T.screen('shop')
  T.ok('its basket', p.basket and p.basket.total == 2468)
  T.screen_close('danger')
  T.ok('closed', T.screen() == nil)
  T.emit('open', 'x') T.wait(300) T.emit('close', {}) T.wait(300)
  T.ok('closed by the mod', T.screen() == nil)
  T.emit('open', '') T.wait(300) T.mark() T.emit('again', {}) T.wait(300)
  T.ok('closed and opened in the same moment: it stays', T.screen() == 'shop' and select(2, T.screen()) == 'more', tostring(T.screen()))
  T.screen('shop', '') T.shot('page')
  T.ok('the picture shows the page looked at last', select(2, T.screen()) == '', tostring(select(2, T.screen())))
  T.screen_close('danger') T.wait(100)
  T.ok('an unknown one is an error', not pcall(T.screen, 'nobody'))
end)
)");
    check("T.screen and T.screen_close", has(out, ": opened without") && has(out, ": closed by the mod") && !has(out, "FAIL") && r.host->tap.error.empty(), out);
    const std::string s = r.said("m");
    check("on_close: once for each way", has(s, "closed danger") && has(s, "closing closed closed") && !has(s, "again closed closed") && has(s, "again closed danger"), s);
    check("nothing is left open", !r.game.screens.up() && r.game.keys == 0 && r.on(0), r.host->mods()[0]->error);
}
}  // namespace

// The look "bag": the inventory's page, what is done there, and vh.carried.
void theInventory() {
    Rig r;
    r.mod("m", R"(
place = 'pockets:2'
key = vh.screen{id = 'bag', name = 'Bag', look = 'bag', hidden = true, on_close = function(why) log('closed ' .. why) end,
  view = function() if odd then error('odd') end return {title = 'Bag', sub = 'on foot', cash = '$9', locked = nil, drop = 'Drop {n}?', places = {{id = 'pockets', name = 'Pockets', slots = 12, largest = 'small'}, {id = 'quick', name = 'Quick', slots = 6, quick = true, wants = {'side'}, names = {'Sidearm'}}},
    tabs = {{id = 'all', text = 'All'}, {id = 'keys', text = 'Keys', rows = true, empty = 'None'}},
    things = {{id = 'a', name = 'Bar', place = place, n = 3, stack = 5, main = 'Eat', keep = where, facts = {{name = 'Size', value = 'small'}}, stats = {{name = 'Condition', value = 0/0}}}},
    rows = {{id = 'car', tab = 'keys', name = 'Banshee', tone = 'warn', acts = {{id = 'lead', text = 'Lead me there'}}}, {name = 'no id'}}} end,
  act = function(verb, v)
    log(verb, v.id, v.to or '-', v.n or '-', v.act or '-')
    if verb == 'move' then place = v.to return end
    if verb == 'main' then return false, 'Not hungry' end
    if verb == 'row' then return 'On the way' end
    if verb == 'drop' then error('broken') end
  end}
log(err(vh.screen, {id = 'x', name = 'x', look = 'bag', view = print}))
local all, why = vh.carried() log(tostring(all), why)
vh.on('open', function() log(tostring(vh.screen_open(key))) end)
vh.on('bad', function() place = 'nowhere:1' vh.screen_refresh(key) end))");
    r.load();
    check("without act there is no bag", has(r.said("m"), "needs act"), r.said("m"));
    check("vh.carried without a game: nil and why", has(r.said("m"), "nil\t"), r.said("m"));
    r.host->event("open", "{}"), r.tick(), r.tick();
    const auto& w = r.game.screens.bag();
    const auto thing = [&] { return w.page().things.empty() ? nullptr : &w.page().things.front(); };
    const vhbag::Thing* t = thing();
    check("its page", r.game.screens.current() && r.game.screens.current()->hidden && t && t->n == 3 && t->place == 0 && t->index == 1 && t->facts.size() == 1 && t->stats.size() == 1 && t->stats[0].value == 0.f && w.row(vhbag::Slot{vhbag::kRows, 0}) && w.row(vhbag::Slot{vhbag::kRows, 0})->acts.size() == 1, r.said("m"));
    const auto key = [&](int vk) { r.run(300); Input in; in.raw = {{vk, false, false, false, {}}}; r.tick(20, in), r.tick(); };
    key('2');
    check("a key: the mod moves it, and it is shown there", has(r.said("m"), "move\ta\tquick:2") && thing() && thing()->place == 1 && thing()->index == 1, r.said("m"));
    key(VK_RETURN);
    check("false and why: the window says it", has(r.said("m"), "main\ta") && w.said() == "Not hungry", w.said());
    key('E'), key(VK_RETURN);
    check("a key of the ring", has(r.said("m"), "row\tcar") && has(r.said("m"), "lead") && w.said() == "On the way", r.said("m") + " / " + w.said());
    check("the player's own hand", r.game.acts == 0);
    r.host->event("bad", "{}"), r.run(2500);
    check("a place that is not there is the mod's error, and the game has its keys", !r.game.screens.up() && !r.game.screens.blocks(), r.said("m"));
    Rig s;
    s.mod("m", "key = vh.screen{id = 'bag', name = 'Bag', look = 'bag', act = function() error('broken') end, view = function() return {places = {{id = 'p', name = 'P'}}, things = {{id = 'a', name = 'Bar', place = 'p:1', main = 'Eat'}}} end} vh.on('open', function() vh.screen_open(key) end)");
    s.load(), s.host->event("open", "{}"), s.tick(), s.run(300);
    Input in;
    in.raw = {{VK_RETURN, false, false, false, {}}}, s.tick(20, in), s.run(3000);
    check("an error in act: the mod is off, nothing is left open", !s.on(0) ? !s.game.screens.blocks() : true, s.host->mods()[0]->error);
}

int main() {
    theInventory();
    theGamesOwn();
    nothingAndTime();
    aShop();
    aHall();
    wrongOnes();
    aModThatFails();
    underTest();
    return vtest::finish("luascreentest");
}
