// The pages of a Lua mod, its keys, and what it asks of the menu (SPEC lua-host 1.5, 1.6, 1.9), looked at from both sides: what the
// mod gets back, and what stands in the rows or reaches the game. Life and limits of a mod are the subject of luabasetest.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <functional>

#include "../menu/lua/inside.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace {
using lh::Item;

struct Shown { int size, opacity, design; };

// A game that only knows widgets, rows, pages and keys, and writes down what it is asked.
struct Menu : lh::Game {
    uint64_t now = 1000;
    std::vector<std::string> lines, notices, asked;
    std::map<std::string, Shown> widgets;
    std::vector<Shown> wishes;
    int held = 0, state = -1;
    bool takesRow = true, opens = true;
    std::string why;
    uint64_t ticks() override { return now; }
    uint64_t runNumber() override { return 1; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& t) override { lines.push_back(t); }
    void notify(const std::string& t) override { notices.push_back(t); }
    lh::NativeAnswer callNative(uint64_t, const uint64_t*, int) override { return {}; }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
    bool keyHeld(int code) override { return asked.push_back("key " + std::to_string(code)), code == held; }
    bool openWardrobe() override { return asked.push_back("wardrobe"), opens; }
    bool openPage(const std::string& folder, size_t page) override { return asked.push_back("open " + folder + " " + std::to_string(page)), opens; }
    bool runRow(const std::string& tab, const std::string& row, int mode, int value, int* out, std::string* reason) override {
        asked.push_back(tab + ">" + row + " " + std::to_string(mode) + " " + std::to_string(value));
        return *out = state, *reason = why, takesRow;
    }
    int shown(const std::string& value, int tell, Place* at) override {
        asked.push_back(value + " " + std::to_string(tell));
        if (value == "speed") return *at = {0.75f, 0.5f, 0.25f, 0.125f}, 1;
        return value == "fuel" ? 0 : -1;
    }
    bool widgetLook(const std::string& name, int* size, int* opacity, int* design) override {
        wishes.push_back({*size, *opacity, *design});
        const auto it = widgets.find(name);
        if (it == widgets.end()) return false;
        Shown& l = it->second;
        if (*size >= 0) l.size = (*size + 5) / 10 * 10;  // the menu keeps sizes in steps of ten
        if (*opacity >= 0) l.opacity = *opacity;
        if (*design >= 0) l.design = *design;
        return *size = l.size, *opacity = l.opacity, *design = l.design, true;
    }
};

const char kAll[] = "permissions = natives, spawn, cash, files, menu\n";
const char kTools[] = R"(
local function show(v)
  if type(v) ~= 'table' then return tostring(v) end
  local keys = {} for k in pairs(v) do keys[#keys + 1] = k end table.sort(keys)
  for i, k in ipairs(keys) do keys[i] = k .. '=' .. tostring(v[k]) end
  return '{' .. table.concat(keys, ',') .. '}'
end
local function say(...) local t = table.pack(...) for i = 1, t.n do t[i] = show(t[i]) end vh.log(table.concat(t, ' ') .. ';') end
local function no(f, ...) local ok, why = pcall(f, ...) say(ok and 'TAKEN' or (tostring(why):gsub('^[^ ]+:%d+: ', ''))) end
)";

struct Rig {
    vtest::TempFolder folder{"vinco-luapages"};
    Menu game;
    lh::Host host{game};
    // Runs one mod and gives what it said. An error that ended it stands behind.
    std::string run(const std::string& code, const std::string& manifest = kAll) {
        folder.put("m/main.lua", kTools + code);
        folder.put("m/manifest.ini", manifest);
        game.lines.clear();
        host.loadAll(folder.path().wstring());
        return said() + (mod().on ? "" : "ENDED " + mod().error);
    }
    lh::Mod& mod() { return *host.mods().at(0); }
    std::vector<Item>& rows(size_t page = 0) { return mod().pages.at(page).rows; }
    void press(size_t row, size_t page = 0) { host.select(host.generation(), 0, page, row); }
    std::string said() {
        std::string all;
        for (const std::string& l : game.lines)
            if (l.rfind("Lua m: ", 0) == 0) all += l.substr(7);
        return game.lines.clear(), all;
    }
};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
void is(const char* what, const std::string& got, const std::string& wanted) { check(what, got == wanted, "\"" + got + "\", not \"" + wanted + "\""); }
void holds(const char* what, const std::string& got, const std::string& part) { check(what, has(got, part), "\"" + got + "\" without \"" + part + "\""); }

// What the mod said, and behind it what the menu was asked: in "a + b()" the second may run first.
template <typename Tail> std::string then(const std::string& said, Tail&& tail) { return said + tail(); }

void looks() {
    Rig r;
    r.game.widgets = {{"all", {100, 100, 0}}, {"speedometer", {80, 55, 5}}};
    const auto last = [&r] {
        const Shown w = r.game.wishes.empty() ? Shown{-9, -9, -9} : r.game.wishes.back();
        return std::to_string(w.size) + " " + std::to_string(w.opacity) + " " + std::to_string(w.design);
    };
    is("a look is read, the design counts from 1", r.run("say(vh.widget_look('speedometer')) say(math.type(vh.widget_look('all').design))"), "{design=6,opacity=55,size=80};integer;");
    is("reading wishes nothing", last(), "-1 -1 -1");
    is("nil is as good as nothing", r.run("say(vh.widget_look('all', nil))"), "{design=1,opacity=100,size=100};");
    is("an empty table wishes nothing", then(r.run("say(vh.widget_look('all', {}))"), last), "{design=1,opacity=100,size=100};-1 -1 -1");
    is("one field, the others stay", then(r.run("say(vh.widget_look('all', {opacity = 45}))"), last), "{design=1,opacity=45,size=100};-1 45 -1");
    is("what holds now comes back, not the wish", then(r.run("say(vh.widget_look('all', {size = 133, design = 6}))"), last), "{design=6,opacity=45,size=130};133 -1 5");
    is("the lowest of each", then(r.run("say(vh.widget_look('all', {size = 60, opacity = 20, design = 1}))"), last), "{design=1,opacity=20,size=60};60 20 0");
    is("the highest of each", then(r.run("say(vh.widget_look('all', {size = 160, opacity = 100, design = 7}))"), last), "{design=7,opacity=100,size=160};160 100 6");
    is("rounded, a text that reads as a number", then(r.run("say(vh.widget_look('all', {size = 99.6, opacity = '30.4', design = 1.5}))"), last), "{design=2,opacity=30,size=100};100 30 1");
    is("a field nobody knows is ignored", then(r.run("say(vh.widget_look('all', {colour = 5}))"), last), "{design=2,opacity=30,size=100};-1 -1 -1");
    is("no such widget: nil, once", r.run("say(vh.widget_look('nothing', {size = 100}), select('#', vh.widget_look('nothing')))"), "nil 1;");

    r.game.wishes.clear();
    const std::string refused = r.run(R"(
for _, t in ipairs({{size = 59}, {size = 161}, {opacity = 19}, {opacity = 101}, {design = 0}, {design = 8}, {size = 0/0}, {size = 1/0}, {design = -1/0}, {size = 1e300}, {size = false}, {opacity = 'much'}, {size = 100, design = 9}, 5, true}) do no(vh.widget_look, 'all', t) end
no(vh.widget_look) no(vh.widget_look, {}))");
    check("wrong looks never reach the menu", r.game.wishes.empty() && !has(refused, "TAKEN") && !has(refused, "ENDED"), refused);
    for (const char* part : {"vh.widget_look: size is a number from 60 to 160, not 59;", "size is a number from 60 to 160, not 161;", "opacity is a number from 20 to 100, not 19;", "from 20 to 100, not 101;",
                             "design is a number from 1 to 7, not 0;", "from 1 to 7, not 8;", "not false;", "not \"much\";", "from 1 to 7, not 9;", "vh.widget_look, argument 2: a table with size, opacity or design, not 5;",
                             "not true;", "vh.widget_look, argument 1: a text, not nothing;", "a text, not a table;"})
        holds("the refusal says what and why", refused, part);
    holds("without the permission", r.run("no(vh.widget_look, 'all', {size = 100})", "permissions = natives\n"), "permissions = menu");
    check("and nothing was asked", r.game.wishes.empty());
    holds("a wrong look outside a pcall ends the mod", r.run("vh.widget_look('all', {size = 5})"), "size is a number from 60 to 160, not 5");
    r.run("vh.on_stop(function() say(vh.widget_look('all').size) end)");
    r.host.setOn(0, false);
    is("a mod may still ask while it says good-bye", r.said(), "100;");
}

void displays() {
    Rig r;
    const auto asked = [&r] { std::string all; for (const auto& a : r.game.asked) all += a + ";"; return r.game.asked.clear(), all; };
    is("a value the menu shows, and where", then(r.run("say(vh.shown('speed'))", "permissions = none\n"), asked), "true {h=0.125,w=0.25,x=0.75,y=0.5};speed -1;");
    is("one it knows and does not show", then(r.run("say(vh.shown('fuel', true)) say(select('#', vh.shown('fuel', false)))"), asked), "false;1;fuel 1;fuel 0;");
    is("one it does not know", then(r.run("say(vh.shown('moon'), select('#', vh.shown('moon', nil)))"), asked), "nil 1;moon -1;moon -1;");
    const std::string refused = r.run("no(vh.shown) no(vh.shown, {})");
    check("no value, no answer", r.game.asked.empty() && !has(refused, "TAKEN"), refused);
}

void menuRows() {
    Rig r;
    const auto call = [&r](int state, const char* why, const std::string& code) { return r.game.asked.clear(), r.game.state = state, r.game.why = why, r.run(code); };
    const auto asked = [&r] { std::string all; for (const auto& a : r.game.asked) all += a + ";"; return all; };
    is("a switch is flipped", then(call(1, "switch", "say(vh.row('View', 'Clock'))"), asked), "true true;View>Clock 0 0;");
    is("and set", then(call(0, "switch", "say(vh.row('View', 'Clock', false)) say(vh.row('View', 'Clock', true))"), asked), "true false;true false;View>Clock 1 0;View>Clock 1 1;");
    is("a choice counts from 1", then(call(1, "choice", "say(vh.row('View', 'Units', 2))"), asked), "true 2;View>Units 1 1;");
    is("a button has no state", call(-1, "", "say(vh.row('View', 'Go'))"), "true nil;");
    is("reading changes nothing", then(call(3, "choice", "say(vh.row_state('View', 'Units'))"), asked), "true 4;View>Units 2 0;");
    r.game.takesRow = false;
    is("refused: nil and the reason", call(-1, "a risky row", "say(vh.row('View', 'Reset'))"), "nil a risky row;");
    r.game.takesRow = true;
    const std::string refused = call(0, "", "no(vh.row, 'View') no(vh.row, 'View', 'Units', 0) no(vh.row, 'View', 'Units', 1.5) no(vh.row, 'View', 'Units', 'x')");
    check("wrong values never reach the menu", r.game.asked.empty() && !has(refused, "TAKEN"), refused);
    is("reading needs no permission", r.run("say(vh.row_state('View', 'Units'))", "permissions = none\n"), "true 1;");

    r.game.asked.clear();
    is("pages of the mod, by title and the first", then(r.run("vh.page('One') vh.page('Two') say(vh.open_page('Two'), vh.open_page())"), asked), "true true;open m 1;open m 0;");
    r.game.asked.clear();
    is("the wardrobe", then(r.run("say(vh.open_wardrobe())"), asked), "true;wardrobe;");
    r.game.opens = false;
    is("the wardrobe cannot open now", r.run("say(vh.open_wardrobe())"), "false;");
    is("the menu cannot open now", r.run("vh.page('One') say(vh.open_page('One'))"), "false;");
    holds("a title nobody knows", r.run("vh.page('One') no(vh.open_page, 'Three')"), "vh.open_page: this mod has no page \"Three\";");

    r.game.asked.clear(), r.game.held = 0x41;
    is("keys that are down", r.run("say(vh.key_down('a'), vh.key_down(0x41), vh.key_down('F1'))"), "true true false;");
    r.game.asked.clear();
    is("no code: false, and nobody is asked", then(r.run("say(vh.key_down(0), vh.key_down(256), vh.key_down(-1), vh.key_down(1 << 40))"), asked), "false false false false;");
    holds("a key nobody knows", r.run("no(vh.key_down, 'WHAT')"), "no key is called \"WHAT\"");
    is("codes of keys", r.run("say(vh.key_code('f07'), vh.key_code('PageUp'), vh.key_code('0x5b'), vh.key_code('F25'), vh.key_code(' A'), vh.key_code(5), vh.key_code(''))"), "118 33 91 nil nil 53 nil;");
}

void rows() {
    Rig r;
    is("every row has its number, headings count as well", r.run(R"(
local p, q = vh.page('One'), vh.page('Two')
say(p:section('S'), p:action('A', print), p:info('I'), p:toggle('T', 0), p:link('L', q), p:status('St', print))
p:help('beside') p:title('New') say(tostring(p):find('vh.page: ', 1, true)))"), "nil 2 nil 4 nil 6;1 9;");
    check("they stand in the page as they were given", r.rows().size() == 6 && *r.rows()[3].on && r.rows()[4].page == 1 && *r.rows()[5].text == "-" && r.rows()[5].help == "beside" && r.mod().pages[0].heading == "New");

    is("choices through tostring, the number to the nearest end", r.run(R"(
local p = vh.page('P')
p:choice('a', {1, true, 'c'}, 9) p:choice('b', {'x', 'y'}, -5) p:choice('c', {'x', 'y'})
no(p.choice, p, 'd', {}) no(p.choice, p, 'd') no(p.choice, p, 'd', {'x'}, 'y') no(p.choice, p, 'd', {'x'}, 1, 5))"),
       "page:choice: the list of options is empty, so there is nothing to choose from;page:choice, argument 2: a list of texts, not nothing;page:choice, argument 3: a whole number, not \"y\";page:choice, argument 4: a function, not 5;");
    check("and nothing of a refused row stays", r.rows().size() == 3 && r.rows()[0].options == std::vector<std::string>{"1", "true", "c"} && *r.rows()[0].value == 2 && *r.rows()[1].value == 0 && *r.rows()[2].value == 0);

    r.run(R"(
local p = vh.page('P')
p:slider('steps', 0, 200, 1, 500) p:slider('snap', 0, 10, 4, 5.9) p:slider('money', 0, 2, 1, -3, nil, '$') p:slider('two', 0, 0.5, 0.05, 0.25, nil, 's')
p:slider('one', 0.5, 2, 0.5, 0/0) p:slider('single', 7, 7, 1) p:slider('tenths', 0, 1, 0.1, 1)
no(p.slider, p, 'x', 0, 201, 1) no(p.slider, p, 'x', 1, 0, 1) no(p.slider, p, 'x', 0, 1, 0) no(p.slider, p, 'x', 0, 1, -1) no(p.slider, p, 'x', 0, 1/0, 1) no(p.slider, p, 'x', 0/0, 1, 1) no(p.slider, p, 'x', 0, 1, 0/0) no(p.slider, p, 'x', 0, 1e300, 1e-300) no(p.slider, p, 'x', 0, 10, 1/0))");
    const auto shows = [&r](size_t i) { const Item& it = r.rows()[i]; return std::to_string(it.options.size()) + " " + it.options[static_cast<size_t>(*it.value)]; };
    check("ten wrong sliders less", r.rows().size() == 7, std::to_string(r.rows().size()));
    is("201 steps are the most", shows(0), "201 200");
    is("the nearest step", shows(1), "3 4");
    is("dollars in front", shows(2), "3 $0");
    is("two decimals, a unit behind", shows(3), "11 0.25 s");
    is("one decimal, a value that is no number", shows(4), "4 0.5");
    is("low is high", shows(5), "1 7");
    is("tenths reach their end", shows(6), "11 1.0");

    is("page:set shows, calls nobody and stays inside", r.run(R"(
local p = vh.page('P')
p:toggle('t', false, say) p:choice('c', {'x', 'y', 'z'}, 1, say) p:slider('s', 0, 10, 5, 0, say) p:info('i')
p:set(1, 1) p:set(2, 99) p:set(3, 7.6) p:set(2, 2) p:set(3, 1/0)
no(p.set, p, 4, 1) no(p.set, p, 0, 1) no(p.set, p, 1 << 40, 1) no(p.set, p, 2, 1.5) no(p.set, p, 3, 'x'))"),
       "page:set: row 4 has no value;page:set: no row 0 on this page;page:set: no row 1099511627776 on this page;page:set, argument 2: a whole number, not 1.5;page:set, argument 2: a number, not \"x\";");
    check("the values in the rows", *r.rows()[0].on && *r.rows()[1].value == 1 && *r.rows()[2].value == 2);

    is("rows on a page that is full", r.run("local p = vh.page('P') for i = 1, 2000 do p:info('x') end no(p.info, p, 'x') no(p.action, p, 'x', print) p:clear() say(p:action('x', print)) no(vh.page('Q').help, vh.page('R'), 'x')"),
       "page:info: at most 2000 rows on a page;page:action: at most 2000 rows on a page;1;page:help: help belongs to a row: add the row first;");
}

const char kSettings[] = R"(
cfg = vh.page('P'):settings({
  {id = 'sw', label = 'Switch', help = 'What it does'},
  {id = 'on', label = 'On', default = true, section = 'More'},
  {id = 'num', label = 'Number', min = 0, max = 10, step = 2, default = 4, unit = 'm'},
  {id = 'pick', label = 'Pick', options = {'a', 'b', 'c'}},
  {id = 'was', label = 'Was', options = {'a', 'b', 'c'}, default = 1, was = 3},
}, function(id, v) say(id, v, cfg[id]) end)
say(cfg)
)";
void settings() {
    Rig r;
    is("first values", r.run(kSettings), "{num=4,on=true,pick=1,sw=false,was=3};");
    auto& rows = r.rows();
    check("the rows, the heading, the row for going back", rows.size() == 7 && rows[0].help == "What it does" && rows[1].kind == Item::SECTION && rows[3].options[2] == "4 m" && rows[6].label == "Back to the defaults" && !rows[6].help.empty());
    *rows[0].on = true, r.press(0);
    *rows[3].value = 4, r.press(3);
    *rows[4].value = 2, r.press(4);
    is("a change: the table first, then the function", r.said(), "sw true true;num 8 8;pick 3 3;");
    r.game.now += 5000, r.host.frame(false);
    is("it is there after a reload, also instead of was", r.run(kSettings), "{num=8,on=true,pick=3,sw=true,was=3};");
    r.game.notices.clear();
    r.press(6);
    is("back to the defaults, only what differs", r.said(), "sw false false;num 4 4;pick 1 1;was 1 1;");
    check("the rows show it, the player hears it", !*r.rows()[0].on && *r.rows()[3].value == 2 && *r.rows()[4].value == 0 && r.game.notices.size() == 1 && r.game.notices[0].rfind("m: ", 0) == 0);

    r.game.now += 5000, r.host.frame(false);  // else the last values are written when the mod is closed
    r.folder.put("m/store.json", R"({"cfg.sw":1,"cfg.on":"no","cfg.num":99,"cfg.pick":4,"cfg.was":2.5})");
    is("stored values that do not fit", r.run(kSettings), "{num=10,on=true,pick=1,sw=false,was=1};");
    r.folder.put("m/store.json", R"({"cfg.num":"x"})");
    holds("a number that is none: the default", r.run(kSettings), "num=4,");
    const std::string without = r.run("no(vh.page('P').settings, vh.page('Q'), {{id = 'speed', label = 'Speed', min = 1, max = 5}})");
    check("a slider without a default is told by name", has(without, "settings") && has(without, "\"speed\"") && has(without, "default"), without);
    r.folder.put("m/store.json", R"({"cfg.free":3})");
    is("defaults outside the limits, and a slider that only has a stored value", r.run(R"(
local cfg = vh.page('P'):settings({
  {id = 'high', label = 'High', min = 0, max = 10, default = 20}, {id = 'far', label = 'Far', options = {'a', 'b'}, default = 7},
  {id = 'whole', label = 'Whole', options = {'a', 'b'}, default = 2.0}, {id = 'odd', label = 'Odd', default = 1}, {id = 'free', label = 'Free', min = 1, max = 5},
}, function(id, v) say(id, v) end)
say(cfg))"), "{far=2,free=3,high=10,odd=false,whole=2};");
    r.press(5);
    is("nothing differs: nobody is called, nothing ends", r.said() + r.mod().error, "");
    *r.rows()[0].value = 2, r.press(0), *r.rows()[4].value = 4, r.press(4), r.press(5);
    is("back into the limits, what has no default stays", r.said() + r.mod().error, "high 2;free 5;high 10;");
    r.game.now += 5000, r.host.frame(false);
    r.folder.put("m/store.json", "{}");
    r.run("local get, put = vh.store.get, vh.store.set\nvh.store.get = function(k, d) return get('part.' .. k, d) end vh.store.set = function(k, v) put('part.' .. k, v) end\nvh.page('P'):settings({{id = 'x', label = 'X'}})");
    *r.rows()[0].on = true, r.press(0), r.game.now += 5000, r.host.frame(false);
    check("the store as it was when the mod was loaded", has(r.folder.read("m/store.json"), "\"cfg.x\":true"), r.folder.read("m/store.json"));
}

// Steps that are not exact in binary: neither the texts nor the values of a slider may carry what is left of the sum.
void decimals() {
    Rig r;
    r.run("local p = vh.page('P') p:slider('z', -0.9, 1, 0.3, 0, say) p:slider('low', -0.04, 1, 0.2, 0) p:slider('half', 0, 1, 1/3, 1, say) p:slider('large', 0, 1e300, 1e299, 1e300)");
    std::string all;
    for (const std::string& o : r.rows()[0].options) all += o + " ";
    is("no minus in front of a zero", all, "-0.9 -0.6 -0.3 0.0 0.3 0.6 0.9 ");
    is("also when the number is a little below it", r.rows()[1].options[0], "0.0");
    is("the largest numbers have room", std::to_string(r.rows()[3].options.back().size()), "301");
    r.press(0);
    is("zero is zero, and whole", r.said(), "0;");
    *r.rows()[2].value = 1, r.run("local p = vh.page('P') p:slider('third', 0, 1, 1/3, 0, function(v) say(v == 1/3) end) p:slider('tenth', 0, 200, 1, 3, function(v) say(v, math.type(v)) end)");
    *r.rows()[0].value = 1, r.press(0), r.press(1);
    is("other numbers stay as they are", r.said(), "true;3 integer;");
    bool good = true;
    for (int i = 0; i <= 200; ++i) {
        Item it;
        it.kind = Item::SLIDER, it.low = -10, it.step = 0.1, it.value = std::make_shared<int>(i);
        good = good && it.number() == (i - 100) / 10.0 && !(it.number() == 0 && std::signbit(it.number()));
        it.low = 0, it.step = 0.05;
        good = good && it.number() == i * 5 / 100.0;
    }
    check("every position is the number one would write", good);

    const char list[] = R"(cfg = vh.page('P'):settings({{id = 'n', label = 'N', min = 0, max = 1, step = 0.1, default = 0.3}, {id = 'off', label = 'Off', min = 0, max = 10, step = 4, default = 5}}, function(id, v) say(id, v) end) say(cfg, cfg.n == 0.3))";
    is("a default beside the steps stays", r.run(list), "{n=0.3,off=5} true;");
    *r.rows()[0].value = 7, r.press(0), *r.rows()[0].value = 3, r.press(0), r.said();
    r.press(2);
    is("moved and moved back: nothing differs", r.said() + r.mod().error, "");
    r.game.now += 5000, r.host.frame(false);
    r.folder.put("m/store.json", R"({"cfg.n":0.30000000000000004})");
    is("what an older version stored", r.run(list), "{n=0.3,off=5} true;");
}

// "Back to the defaults" while `changed` takes the page away or builds it again (SPEC 1.9, page:clear).
void backAndClear() {
    const std::string list = "p:settings({{id = 'a', label = 'A'}, {id = 'b', label = 'B'}, {id = 'n', label = 'N', min = 0, max = 9, default = 2}}, function(id, v) say(id, v) ";
    const struct { const char* what; std::string code; size_t back; } cases[] = {
        {"the page is cleared", "local p = vh.page('P') " + list + "p:clear() end)", 3},
        {"cleared and built again at once", "local p = vh.page('P') local function build() p:clear() " + list + "build() end) end build()", 3},
        {"built again for the first one only", "local p = vh.page('P') local function build() p:clear() " + list + "if id == 'a' then build() end end) end build()", 3},
        {"other rows, built again later", "local p = vh.page('P') local function build() p:clear() p:info('x') " + list + "p:clear() p:info('wait') vh.after(0, build) end) end build()", 4},
    };
    for (const auto& c : cases) {
        Rig r;
        r.folder.put("m/store.json", R"({"cfg.a":true,"cfg.b":true,"cfg.n":7})");
        r.run(c.code);
        r.press(c.back);
        is(c.what, r.said() + r.mod().error, "a false;b false;n 2;");
        if (!check("the mod runs on, the player hears it", r.mod().on && r.game.notices.size() == 1)) continue;
        r.game.now += 5000, r.host.frame(false);
        bool shown = true;
        for (const Item& it : r.rows()) shown = shown && !(it.on && *it.on) && !(it.kind == Item::SLIDER && *it.value != 2);
        check("a page built again shows the defaults", shown);
        const std::string stored = r.folder.read("m/store.json");
        check("all of them are stored", has(stored, "\"cfg.a\":false") && has(stored, "\"cfg.b\":false") && has(stored, "\"cfg.n\":2"), stored);
    }
}

// Errors name the function, count as the author counts, and point at the line of the mod (SPEC 5.5).
void refusals() {
    Rig r;
    is("page:key", r.run(R"(
local p = vh.page('P')
no(p.key, p, 'a', 'A', 'F5') no(p.key, p, 'a', 'A', 'F5', 5) no(p.key, p, 'a', nil, 'F5', print) no(p.key, p, nil, 'A', 'F5', print) no(p.key, p, {}, 'A', 'F5', print) no(p.key, p, 'a', 'A', {}, print)
no(p.key, 5, 'a', 'A', 'F5', print) no(p.key, p, ('x'):rep(253), 'A', 'F5', print) say(p:key(1, 2, nil, print), p:key(('x'):rep(252), 'A', false, print)))"),
       "page:key, argument 4: a function, not nothing;page:key, argument 4: a function, not 5;page:key, argument 2: a text, not nil;page:key, argument 1: a text, not nil;page:key, argument 1: a text, not a table;"
       "page:key, argument 3: a text, not a table;page:key: what stands in front of the colon has to be a page, not 5;page:key, argument 1: a text of at most 252 bytes, not \"" + std::string(40, 'x') + "...\";1 2;");
    check("a refused key leaves nothing", r.rows().size() == 2 && r.rows()[0].id == "1" && r.rows()[0].label == "2" && r.mod().keys.empty());
    const auto lineOf = [](const std::string& code) { return "main.lua:" + std::to_string(std::count(code.begin(), code.end(), '\n') + 1) + ": "; };
    const std::string before = kTools + std::string("local p = vh.page('P')\n");
    for (const char* wrong : {"p:key('a', 'A', 'F5')", "p:key('a', 'A', 'WHAT', print)", "p:settings()", "p:settings({{id = 'x'}})", "p:settings({{id = 'x', label = 'x', min = 1, max = 500, default = 3}})"}) {
        const std::string said = r.run("local p = vh.page('P')\n" + std::string(wrong));
        check("an uncaught one: the line of the mod", !r.mod().on && has(said, "ENDED ") && has(said, lineOf(before) + "page:"), said);
    }

    const struct { const char *entry, *part; } entries[] = {
        {"{id = 'speed', label = 'Speed', min = 1, default = 2}", "page:settings: max of \"speed\" is a number, not nil;"},
        {"{id = 'speed', label = 'Speed', min = 'x', max = 3, default = 2}", "min of \"speed\" is a number, not \"x\";"},
        {"{id = 'speed', label = 'Speed', min = 1, max = 3, step = {}, default = 2}", "step of \"speed\" is a number, not a table;"},
        {"{id = 'speed', label = 'Speed', min = 1, max = 3, step = 1/0, default = 2}", "min, max and step of \"speed\": a slider goes from"},
        {"{id = 'speed', label = 'Speed', min = 3, max = 1, default = 2}", "min, max and step of \"speed\": a slider goes from"},
        {"{id = 'speed', label = 'Speed', min = 1, max = 500, default = 2}", "min, max and step of \"speed\": a slider has at most 201 steps;"},
        {"{id = 'speed', label = 'Speed', min = 1, max = 3, default = 0/0}", "default of \"speed\" is a number, not "},
        {"{id = 'speed', label = 'Speed', min = 1, max = 3, default = 2, unit = {}}", "unit of \"speed\" is a text, not a table;"},
        {"{label = 'Speed'}", "page:settings: id of entry 2 is a text of at most 252 bytes, not nil;"},
        {"{id = ('x'):rep(253), label = 'Speed'}", "id of entry 2 is a text of at most 252 bytes, not \"xxx"},
        {"{id = 'speed'}", "label of \"speed\" is a text, not nil;"},
        {"{id = 'speed', label = 'Speed', help = {}}", "help of \"speed\" is a text, not a table;"},
        {"{id = 'pick', label = 'Pick', options = 'abc'}", "options of \"pick\" is a list with at least one text, not \"abc\";"},
        {"{id = 'pick', label = 'Pick', options = {}}", "options of \"pick\" is a list with at least one text, not a table;"},
        {"5", "page:settings: entry 2 is a table, not 5;"},
    };
    for (const auto& e : entries) {
        holds(e.entry, r.run("local p = vh.page('P') no(p.settings, p, {{id = 'good', label = 'Good'}, " + std::string(e.entry) + "})"), e.part);
        check("and no row of the list is left", r.rows().empty());
    }
    is("the arguments of page:settings", r.run("local p = vh.page('P') no(p.settings, p) no(p.settings, p, {}, 5) no(p.settings, 5, {})"),
       "page:settings, argument 1: a list of settings, not nil;page:settings, argument 2: a function, not 5;page:settings: what stands in front of the colon has to be a page, not 5;");
    is("texts that read as numbers are good, as everywhere", r.run("say(vh.page('P'):settings({{id = 'speed', label = 'Speed', min = '1', max = '5', step = '2', default = '3'}}))"), "{speed=3};");
}

void limits() {
    Rig r;
    is("a choice has an end", r.run(R"(
local p = vh.page('P')
local many = {} for i = 1, 2001 do many[i] = i end
no(p.choice, p, 'a', many) many[2001] = nil say(p:choice('a', many, 2000))
no(p.choice, p, 'a', setmetatable({}, {__index = rawequal}))
local long = ('x'):rep(1 << 19) no(p.choice, p, 'a', {long, long, 'x'}) say(p:choice('a', {long, long})))"),
       "page:choice: a choice has at most 2000 options;1;page:choice: a choice has at most 2000 options;page:choice: the options of a choice are at most 1 MB together;2;");
    check("and only the good ones are there", r.rows().size() == 2 && r.rows()[0].options.size() == 2000 && *r.rows()[0].value == 1999);

    r.run(R"(
collectgarbage('generational') collectgarbage('stop')
setmetatable({}, {__gc = function() vh.page('from gc') end})
collectgarbage('restart')
local mine = vh.page('mine')
collectgarbage('incremental')
mine:info('row of mine'))");
    const auto& pages = r.mod().pages;
    check("the clean-up function ran inside vh.page", pages.size() == 2 && pages[0].heading == "from gc", std::to_string(pages.size()));
    check("a page made meanwhile has its own number", pages.size() == 2 && pages[0].rows.empty() && pages[1].rows.size() == 1);
}

void keys() {
    Rig r;
    r.run("local p = vh.page('P') p:key('a', 'A', 'F5', function() say('row') end) p:key('b', 'B', nil, function() end)\nvh.hotkey('F6', function() say('free') end)");
    check("the codes in the rows", r.rows()[0].vk == 0x74 && r.rows()[1].vk == 0 && r.rows()[0].id == "a");
    r.host.hotkey(0x74), r.host.hotkey(0x75);
    is("both kinds of keys", r.said(), "row;free;");
    r.run("local p = vh.page('P') p:key('a', 'A', 'F5', function() say('old') end) p:clear() p:key('a', 'A', 'F5', function() say('new') end)");
    r.host.hotkey(0x74);
    is("a page built again: the new function, once", r.said(), "new;");
    r.run("local p = vh.page('P') p:key('a', 'A', 'F5', function() say('row') end) vh.hotkey('F5', function() say('other') end) p:clear()");
    r.host.hotkey(0x74);
    is("vh.hotkey took the key over: clear leaves it", r.said(), "other;");
    r.run("local p = vh.page('P') p:key('a', 'A', 'F5', function() say('row') end) vh.hotkey('F5', nil) p:clear()");
    check("taken off, then cleared", !r.host.hotkey(0x74) && !r.host.bound(0x74) && r.mod().on);
    holds("a key nobody knows", r.run("no(vh.page('P').key, vh.page('Q'), 'a', 'A', 'WHAT', print)"), "page:key: no key is called \"WHAT\";");
    r.folder.put("m/store.json", R"({"key.a":0,"key.b":300,"key.c":65})");
    r.run("local p = vh.page('P') p:key('a', 'A', 'F5', print) p:key('b', 'B', 'F6', print) p:key('c', 'C', 'F7', print)");
    check("the player's choice wins, one that is no key does not", r.rows()[0].vk == 0 && r.rows()[1].vk == 0x75 && r.rows()[2].vk == 65 && !r.host.bound(0x74));
    r.run("vh.ask_text('First', 'x', function(t) say('first', t) end) vh.ask_text('Second', '', function(t) say('second', t) end)");
    const lh::Host::Wishes w = r.host.takeWishes();
    check("the last question counts", w.ask && w.askTitle == "Second" && w.askStart.empty());
    r.host.answer("yes"), r.host.answer("again");
    is("and is answered once", r.said(), "second yes;");
}

}  // namespace

int main() {
    looks(), displays(), menuRows(), rows(), settings(), decimals(), backAndClear(), refusals(), limits(), keys();
    return vtest::finish("luapagestest");
}
