// The pages of a mod in the menu, its keys, and what it asks of the menu (SPEC 1.5, 1.6, 1.9).
#include "inside.h"

#include "../key_names.h"

#include <cfloat>
#include <cmath>
#include <cstring>

namespace lh {
namespace {

const char kPageKind = 0;  // its address is the key of the metatable

ModState& running(lua_State* L) {  // the pages of a mod that is off are gone
    gameFor(L);
    return stateOf(L);
}

// The page a value of Lua stands for: it only holds the number. SIZE_MAX: it is no page.
size_t pageNumber(lua_State* L, int i) {
    const void* cell = lua_type(L, i) == LUA_TUSERDATA ? lua_touserdata(L, i) : nullptr;
    if (!cell || !lua_getmetatable(L, i)) return SIZE_MAX;
    lua_rawgetp(L, LUA_REGISTRYINDEX, &kPageKind);
    const bool ours = lua_rawequal(L, -1, -2) != 0;
    lua_pop(L, 2);
    return ours ? *static_cast<const size_t*>(cell) : SIZE_MAX;
}

// ---- rows -------------------------------------------------------------------------------------------------------------------
// The label is argument 2, but for page:key.
Item newRow(lua_State* L, Item::Kind kind, Kept fn = {}, int labelAt = 2) {
    Item it;
    it.kind = kind, it.label = textArg(L, labelAt), it.fn = std::move(fn);
    return it;
}
// What a row counts in the memory of its mod; one that asks for its text has room for the longest.
size_t weigh(const Item& it) {
    size_t bytes = sizeof(Item) + it.label.size() + it.help.size() + it.id.size() + (it.kind == Item::STATUS ? kStatusMost : 0);
    for (const std::string& text : it.options) bytes += sizeof(std::string) + text.size();
    return bytes;
}
// The page at 1, with room for so many bytes more in the memory of the mod. What is no page is refused before anything is counted.
ModPage& pageWithRoom(lua_State* L, size_t bytes) {
    ModPage& page = pageArg(L, 1);
    return holdOutside(L, bytes) ? pageArg(L, 1) : page;
}
// Whoever adds a row has read all its arguments before: a refused row leaves nothing behind (10-11). Rows are numbered from 1 on their
// page: that is what page:toggle and the others return, for page:set.
int addRow(lua_State* L, Item it) {
    const size_t weight = weigh(it);
    ModPage& p = pageWithRoom(L, weight);
    if (p.rows.size() >= kRowsMost) letGoOutside(stateOf(L), weight), refuse(L, "at most %d rows on a page", static_cast<int>(kRowsMost));
    p.rows.push_back(std::move(it));
    rebuild(L);
    return lua_pushinteger(L, static_cast<lua_Integer>(p.rows.size())), 1;
}
Kept functionOr(lua_State* L, int i) { return lua_isnoneornil(L, i) ? Kept() : functionArg(L, i); }

int pageAction(lua_State* L) { return addRow(L, newRow(L, Item::ACTION, functionArg(L, 3))); }
int pageToggle(lua_State* L) {
    Item it = newRow(L, Item::TOGGLE, functionOr(L, 4));
    it.on = std::make_shared<bool>(lua_toboolean(L, 3) != 0);
    return addRow(L, std::move(it));
}
int pageChoice(lua_State* L) {
    if (!lua_istable(L, 3)) badArg(L, 3, "a list of texts");
    std::vector<std::string> options;
    size_t bytes = 0;  // a list may have an __index that never says nil: it has an end
    for (lua_Integer i = 1; lua_geti(L, 3, i) != LUA_TNIL; ++i) {
        if (options.size() >= kOptionsMost) refuse(L, "a choice has at most %d options", static_cast<int>(kOptionsMost));
        size_t length = 0;
        const char* text = luaL_tolstring(L, -1, &length);
        if ((bytes += length) > kOptionTextMost) refuse(L, "the options of a choice are at most 1 MB together");
        options.emplace_back(text, length);
        lua_pop(L, 2);
    }
    if (options.empty()) refuse(L, "the list of options is empty, so there is nothing to choose from");
    const lua_Integer at = std::clamp<lua_Integer>(intOr(L, 4, 1), 1, static_cast<lua_Integer>(options.size()));
    Item it = newRow(L, Item::CHOICE, functionOr(L, 5));
    it.options = std::move(options), it.value = std::make_shared<int>(static_cast<int>(at - 1));
    return addRow(L, std::move(it));
}
// page:slider(label, min, max, step, value, fn [, unit]): a value in steps; Left and Right move it, fn(value) after each change.
int pageSlider(lua_State* L) {
    const double lo = numArg(L, 3), hi = numArg(L, 4), step = numArg(L, 5);
    const std::string fault = sliderFault(lo, hi, step);
    if (!fault.empty()) refuse(L, "%s", fault.c_str());
    const double last = std::floor((hi - lo) / step + 1e-9), at = numOr(L, 6, lo);
    Kept fn = functionOr(L, 7);
    const std::string unit = textOr(L, 8, "");
    if (unit.size() > kOptionTextMost / kSliderStepsMost) refuse(L, "the unit is too long");
    Item it = newRow(L, Item::SLIDER, std::move(fn));
    it.low = lo, it.step = step;
    const char* const form = std::floor(lo) == lo && std::floor(step) == step ? "%.0f" : step >= 0.1 ? "%.1f" : "%.2f";
    for (int i = 0; i <= static_cast<int>(last); i++) {
        char buf[400];  // the largest number has 309 digits
        std::snprintf(buf, sizeof buf, form, sliderNumber(lo, step, i));
        const std::string shown = buf[0] == '-' && !std::strpbrk(buf, "123456789") ? buf + 1 : buf;  // never "-0.0"
        it.options.push_back(unit.empty() ? shown : unit == "$" ? "$" + shown : shown + " " + unit);
    }
    const double place = std::round((at - lo) / step);  // a value that is no number stands at the start
    it.value = std::make_shared<int>(place > 0 ? static_cast<int>(std::min(place, last)) : 0);
    return addRow(L, std::move(it));
}
// page:section(title): a heading that groups the items below it (2026-12-20, mod pages with sections).
int pageSection(lua_State* L) { return addRow(L, newRow(L, Item::SECTION)), 0; }
int pageInfo(lua_State* L) { return addRow(L, newRow(L, Item::INFO)), 0; }
// page:status(label, fn): a row that shows what fn returns, asked about twice a second while the page is on screen.
int pageStatus(lua_State* L) {
    Item it = newRow(L, Item::STATUS, functionArg(L, 3));
    it.text = std::make_shared<std::string>("-");
    return addRow(L, std::move(it));
}
int pageLink(lua_State* L) {
    const size_t to = pageNumber(L, 3);
    if (to == SIZE_MAX) badArg(L, 3, "a page of this mod");
    Item it = newRow(L, Item::LINK);
    it.page = static_cast<int>(to);
    return addRow(L, std::move(it)), 0;
}
// page:help(text): the text beside the row added last (mod panels, 2026-12-21).
int pageHelp(lua_State* L) {
    std::string text = textArg(L, 2);
    ModPage& p = pageWithRoom(L, text.size());
    if (p.rows.empty()) letGoOutside(stateOf(L), text.size()), refuse(L, "help belongs to a row: add the row first");
    text.swap(p.rows.back().help);
    letGoOutside(stateOf(L), text.size());  // the one before
    return rebuild(L), 0;
}
// page:no_profile(): the row added last starts something or is nobody else's business: a profile neither keeps nor uses it.
int pageNoProfile(lua_State* L) {
    ModPage& p = pageArg(L, 1);
    if (p.rows.empty()) refuse(L, "it belongs to a row: add the row first");
    return p.rows.back().noProfile = true, 0;
}
// page:set(row, value): the shown value of a switch, choice (1-based) or slider; its function is not called.
int pageSet(lua_State* L) {
    ModPage& p = pageArg(L, 1);
    const lua_Integer i = intArg(L, 2);
    if (i < 1 || i > static_cast<lua_Integer>(p.rows.size())) refuse(L, "no row %I on this page", static_cast<LUAI_UACINT>(i));
    Item& it = p.rows[static_cast<size_t>(i - 1)];
    const double last = static_cast<double>(it.options.size()) - 1.0;
    const auto within = [last](double at) { return at > 0 ? static_cast<int>(std::min(last, at)) : 0; };
    if (it.kind == Item::TOGGLE) *it.on = lua_toboolean(L, 3) != 0;
    else if (it.kind == Item::CHOICE) *it.value = within(static_cast<double>(intArg(L, 3)) - 1.0);
    else if (it.kind == Item::SLIDER) *it.value = within(std::round((numArg(L, 3) - it.low) / it.step));
    else refuse(L, "row %d has no value", static_cast<int>(i));
    return rebuild(L), 0;
}
int pageClear(lua_State* L) {
    ModPage& p = pageArg(L, 1);
    auto& keys = modIn(L).keys;
    for (const Item& it : p.rows)  // a key belongs to its row, unless vh.hotkey has given it to another function since
        if (it.kind == Item::KEY) keys.erase(std::remove_if(keys.begin(), keys.end(), [&it](const Hotkey& k) { return k.run == it.press; }), keys.end());
    for (const Item& it : p.rows) letGoOutside(stateOf(L), weigh(it));
    p.rows.clear();
    return rebuild(L), 0;
}
int pageTitle(lua_State* L) {
    std::string title = textArg(L, 2);
    title.swap(pageWithRoom(L, title.size()).heading);
    letGoOutside(stateOf(L), title.size());  // the one before
    return rebuild(L), 0;
}
int pageOpen(lua_State* L) {
    pageArg(L, 1);
    ModState& m = stateOf(L);
    Host::Inside& in = m.host.inside();
    const auto me = std::find_if(in.mods.begin(), in.mods.end(), [&m](const std::unique_ptr<Mod>& one) { return one.get() == &m.mod; });
    if (me == in.mods.end()) return 0;
    in.wishes.openMod = static_cast<int>(me - in.mods.begin()), in.wishes.openPage = static_cast<int>(pageNumber(L, 1));
    return 0;
}

// ---- keys -------------------------------------------------------------------------------------------------------------------
// One function for each key of a mod: the last one counts, an empty one takes the key off.
void setKey(Mod& mod, int code, const Kept& run) {
    mod.keys.erase(std::remove_if(mod.keys.begin(), mod.keys.end(), [code](const Hotkey& k) { return k.first == code; }), mod.keys.end());
    if (run) mod.keys.push_back({code, run});
}
// The player took another key: (code). Upvalues: vh.store.set, the name in the store.
int keyChosen(lua_State* L) {
    lua_settop(L, 1);
    lua_pushvalue(L, lua_upvalueindex(1)), lua_pushvalue(L, lua_upvalueindex(2)), lua_pushvalue(L, 1);
    return lua_call(L, 2, 0), 0;
}
// page:key(id, label, key or nil, fn): a hotkey the player can change on the page. What he chose is stored as "key.<id>" and wins.
// Upvalues behind the entry: vh.store.get and vh.store.set, as they were when the mod was loaded. Row and key share the function.
int pageKey(lua_State* L) {
    pageArg(L, 1);
    const std::string id = textArg(L, 2);
    if (id.size() > kStoreKeyMost - 4) badArg(L, 2, "a text of at most 252 bytes");
    textArg(L, 3);
    const std::string first = lua_toboolean(L, 4) ? textArg(L, 4) : "";
    const Kept press = functionArg(L, 5);
    const std::string stored = "key." + id;
    lua_pushvalue(L, lua_upvalueindex(2)), giveValue(L, stored);
    lua_call(L, 1, 1);
    const lua_Integer chosen = lua_isinteger(L, -1) ? lua_tointeger(L, -1) : -1;
    int code = static_cast<int>(chosen);
    if (chosen < 0 || chosen > 255) {
        code = lua_toboolean(L, 4) ? vhkeyname::codeOf(first) : 0;
        if (!code && lua_toboolean(L, 4)) refuse(L, "no key is called \"%s\"", first.c_str());
    }
    lua_pushvalue(L, lua_upvalueindex(3)), giveValue(L, stored);
    lua_pushcclosure(L, keyChosen, 2);
    return addKeyRow(L, id, 3, code, press, Kept::take(L));
}
int vhHotkey(lua_State* L) {
    ModState& m = running(L);
    const std::string name = textArg(L, 1);
    const int code = vhkeyname::codeOf(name);
    if (!code) refuse(L, "no key is called \"%s\"", name.c_str());
    return setKey(m.mod, code, functionOr(L, 2)), 0;
}
int vhKeyCode(lua_State* L) {  // vh.key_code("NUMPAD5") -> 101 or nil
    const int vk = vhkeyname::codeOf(textArg(L, 1));
    if (vk) lua_pushinteger(L, vk);
    else lua_pushnil(L);
    return 1;
}
int vhKeyDown(lua_State* L) {
    Game& game = gameFor(L);
    int code = 0;
    if (lua_type(L, 1) == LUA_TNUMBER) {
        const lua_Integer number = intArg(L, 1);
        code = number >= 1 && number <= 255 ? static_cast<int>(number) : 0;
    } else {
        const std::string name = textArg(L, 1);
        code = vhkeyname::codeOf(name);
        if (!code) refuse(L, "no key is called \"%s\"", name.c_str());
    }
    return lua_pushboolean(L, code && game.keyHeld(code)), 1;
}

// ---- pages and the menu -----------------------------------------------------------------------------------------------------
int vhPage(lua_State* L) {
    ModState& m = running(L);
    std::string title = textArg(L, 1);
    size_t* const number = static_cast<size_t*>(lua_newuserdatauv(L, sizeof(size_t), 0));
    const size_t weight = sizeof(ModPage) + title.size();
    holdOutside(L, weight);
    // Only now, for a new value may run clean-up functions of the mod, and they may make pages too.
    if (m.mod.pages.size() >= kPagesMost)
        letGoOutside(m, weight), refuse(L, "at most %d pages for one mod: a page is made once and filled again with page:clear", static_cast<int>(kPagesMost));
    *number = m.mod.pages.size();
    lua_rawgetp(L, LUA_REGISTRYINDEX, &kPageKind);
    lua_setmetatable(L, -2);
    m.mod.pages.push_back({std::move(title), {}});
    return rebuild(L), 1;
}
int vhBack(lua_State* L) { return running(L).host.inside().wishes.back = true, 0; }
int vhOpenPage(lua_State* L) {  // vh.open_page([title]) -> bool (2026-12-21): opens the menu on a page of this mod
    Game& game = gameFor(L);
    const Mod& m = modIn(L);
    const char* want = textOr(L, 1, "");
    for (size_t i = 0; i < m.pages.size(); i++)
        if (!*want || m.pages[i].heading == want) return lua_pushboolean(L, game.openPage(m.folder, i)), 1;
    return refuse(L, "this mod has no page \"%s\"", want);
}
int vhOpenWardrobe(lua_State* L) {  // vh.open_wardrobe() -> bool: the player changes clothes where they are
    Game& game = gameFor(L);
    if (Tap* tap = pretended(L)) return tap->line("wear", "wardrobe"), lua_pushboolean(L, 1), 1;
    return lua_pushboolean(L, game.openWardrobe()), 1;
}
int vhAskText(lua_State* L) {
    ModState& m = running(L);
    const std::string title = textArg(L, 1), start = textOr(L, 2, "");
    Kept fn = functionArg(L, 3);
    Host::Inside& in = m.host.inside();
    in.question.folder = m.mod.folder, in.question.fn = std::move(fn);  // one at a time: an open one is never answered
    in.wishes.ask = true, in.wishes.askTitle = title, in.wishes.askStart = start;
    return 0;
}

// vh.row(tab, row [, value]) -> ok, state or nil, why (2026-12-20; needs "permissions = menu"). value: true/false for a
// switch, a number from 1 for a choice; without it a switch flips, a button runs, a choice moves on. vh.row_state reads.
int rowCall(lua_State* L, bool readOnly) {
    const std::string tab = textArg(L, 1), row = textArg(L, 2);
    int mode = readOnly ? 2 : 0, value = 0;
    if (!readOnly && !lua_isnoneornil(L, 3)) {
        mode = 1;
        if (lua_isboolean(L, 3)) value = lua_toboolean(L, 3) ? 1 : 0;
        else value = static_cast<int>(intArg(L, 3, 1, 0x7FFFFFFF)) - 1;
    }
    int state = -1;
    std::string why;
    if (!gameFor(L).runRow(tab, row, mode, value, &state, &why)) return lua_pushnil(L), lua_pushstring(L, why.c_str()), 2;
    lua_pushboolean(L, 1);
    if (state < 0) lua_pushnil(L);
    else if (state <= 1 && why == "switch") lua_pushboolean(L, state == 1);
    else lua_pushinteger(L, state + 1);
    return 2;
}
int vhRow(lua_State* L) { return rowCall(L, false); }
int vhRowState(lua_State* L) { return rowCall(L, true); }

// What a look is made of. Mods count the designs from 1, the menu from 0; whoever adds a design to the menu raises the 7 here.
struct LookPart {
    const char* name;
    int least, most, ahead;  // the limits as a mod knows them, and how far its count is ahead of the menu's
};
constexpr LookPart kLook[] = {{"size", 60, 160, 0}, {"opacity", 20, 100, 0}, {"design", 1, 7, 1}};

// The wish for one part, in the menu's count, out of the table at 2; -1: it stays as it is.
int wishFor(lua_State* L, const LookPart& part) {
    int wish = -1;
    if (lua_getfield(L, 2, part.name) != LUA_TNIL) {
        int isNumber = 0;
        const double value = std::round(lua_tonumberx(L, -1, &isNumber));
        if (!isNumber || !(value >= part.least && value <= part.most))  // written so that 0/0 is refused as well
            badArg(L, -2, lua_pushfstring(L, "%s is a number from %d to %d", part.name, part.least, part.most));  // the value lies below this text
        wish = static_cast<int>(value) - part.ahead;
    }
    lua_pop(L, 1);
    return wish;
}
// vh.widget_look(name [, {size =, opacity =, design =}]) -> {size, opacity, design} or nil (2026-12-21; "permissions = menu").
int vhWidgetLook(lua_State* L) {
    const std::string widget = textArg(L, 1);
    int look[std::size(kLook)] = {-1, -1, -1};
    if (!lua_isnoneornil(L, 2)) {
        if (!lua_istable(L, 2)) badArg(L, 2, "a table with size, opacity or design");
        std::transform(std::begin(kLook), std::end(kLook), look, [L](const LookPart& part) { return wishFor(L, part); });
    }
    if (!gameFor(L).widgetLook(widget, &look[0], &look[1], &look[2])) return giveNil(L);
    lua_createtable(L, 0, static_cast<int>(std::size(kLook)));
    for (size_t i = 0; i < std::size(kLook); ++i) giveField(L, kLook[i].name, look[i] + kLook[i].ahead);
    return 1;
}

// vh.shown(value [, tell]) -> true and where it stands {x, y, w, h}; false; or nil for a value the menu does not know (2026-12-24).
int vhShown(lua_State* L) {
    const std::string value = textArg(L, 1);
    Game::Place at;
    const int is = gameFor(L).shown(value, lua_isnoneornil(L, 2) ? -1 : lua_toboolean(L, 2), &at);
    if (is < 0) return giveNil(L);
    lua_pushboolean(L, is);
    if (!is) return 1;
    lua_createtable(L, 0, 4);
    giveField(L, "x", at.x), giveField(L, "y", at.y), giveField(L, "w", at.w), giveField(L, "h", at.h);
    return 2;
}

// ---- the piece in Lua -------------------------------------------------------------------------------------------------------
// What page:settings asks of the host. The first upvalue of each is its entry, so refusals name page:settings.
int settingsCheck(lua_State* L) {  // (page, list, changed)
    pageArg(L, 1);
    if (!lua_istable(L, 2)) badArg(L, 2, "a list of settings");
    return functionOr(L, 3), 0;
}
int settingsFault(lua_State* L) {  // (page, text): an error with this text; (page, what is wanted, value): and what stands there instead
    const char* text = textArg(L, 2);
    return lua_gettop(L) > 2 ? badArg(L, -1, text) : refuse(L, "%s", text);
}
int settingsShape(lua_State* L) {  // (min, max, step) -> what is wrong with them, or nil
    const std::string fault = sliderFault(numArg(L, 1), numArg(L, 2), numArg(L, 3));
    return giveValue(L, fault.empty() ? nullptr : fault.c_str()), 1;
}
// (min, max, step, value) -> the value within the limits. It stays off the steps when it is, but a step it means it hits exactly:
// 0.1 * 3 is the 0.3 of the list, and so is what an older version stored.
int settingsNearest(lua_State* L) {
    const double lo = numArg(L, 1), step = numArg(L, 3), value = std::clamp(numArg(L, 4), lo, numArg(L, 2));
    const double onStep = sliderNumber(lo, step, static_cast<int>(std::round((value - lo) / step)));
    return giveNumber(L, std::fabs(onStep - value) <= 1e-9 * step ? onStep : value), 1;
}
// page:settings (mod panels, 2026-12-21), on top of the rows above and vh.store.
const char kPanels[] = R"(
local P, check, fault, shape, nearest = ...
local get, put = vh.store.get, vh.store.set           -- as they are now: a bundle wraps vh.store for its parts
local function isText(v) return type(v) == 'string' or type(v) == 'number' end
-- One entry of the list, looked at before the page gets its first row. now: what the row starts with; back: what it goes back to,
-- always a value the row can show; nil: a slider that only has a stored value.
local function read(page, n, d)
  if type(d) ~= 'table' then fault(page, 'entry ' .. n .. ' is a table', d) end
  if not isText(d.id) or #tostring(d.id) > 252 then fault(page, 'id of entry ' .. n .. ' is a text of at most 252 bytes', d.id) end
  local function need(good, field, wanted) if not good then fault(page, field .. ' of "' .. d.id .. '" is ' .. wanted, d[field]) end end
  need(isText(d.label), 'label', 'a text')
  for _, field in ipairs({'section', 'help', 'unit'}) do need(not d[field] or isText(d[field]), field, 'a text') end
  local e = {id = d.id, label = d.label, section = d.section, help = d.help}
  local v = get('cfg.' .. d.id)
  if v == nil then v = d.was end
  if d.options then
    need(type(d.options) == 'table' and d.options[1] ~= nil, 'options', 'a list with at least one text')
    e.options = d.options
    e.back = math.max(1, math.min(#d.options, math.tointeger(d.default or 1) or 1))
    if math.type(v) ~= 'integer' or v < 1 or v > #d.options then v = e.back end
  elseif d.min then
    local lo, hi, step = tonumber(d.min), tonumber(d.max), tonumber(d.step or 1)
    need(lo, 'min', 'a number') need(hi, 'max', 'a number') need(step, 'step', 'a number')
    local why = shape(lo, hi, step)
    if why then fault(page, 'min, max and step of "' .. d.id .. '": ' .. why) end
    e.lo, e.hi, e.step, e.unit = lo, hi, step, d.unit or nil
    local back = tonumber(d.default)
    if back and back == back then e.back = nearest(lo, hi, step, back) end
    if type(v) == 'number' and v == v then v = nearest(lo, hi, step, v) else v = e.back end
    need(v, 'default', 'a number')
  else
    e.back = d.default == true
    if type(v) ~= 'boolean' then v = e.back end
  end
  e.now = v
  return e
end
-- page:settings(list, changed) -> values. Each entry: id, label, default, help, section, was (the value an older version saved)
-- and min, max, step, unit (a slider) or options (a choice; the value is its number) or neither (a switch).
function P:settings(list, changed)
  check(self, list, changed)
  local cfg, all = {}, {}
  for n, d in ipairs(list) do all[n] = read(self, n, d) end
  for _, e in ipairs(all) do
    cfg[e.id] = e.now
    local function set(x)
      cfg[e.id] = x
      put('cfg.' .. e.id, x)
      if changed then changed(e.id, x) end
    end
    if e.section then self:section(e.section) end
    if e.options then e.row = self:choice(e.label, e.options, e.now, set)
    elseif e.lo then e.row = self:slider(e.label, e.lo, e.hi, e.step, e.now, set, e.unit)
    else e.row = self:toggle(e.label, e.now, set) end
    if e.help then self:help(e.help) end
  end
  self:action('Back to the defaults', function()
    local other = {}
    for _, e in ipairs(all) do if e.back ~= nil and cfg[e.id] ~= e.back then other[#other + 1] = e end end
    -- Every row and value first, then the calls: changed may clear the page, and a page built again reads what is stored.
    for _, e in ipairs(other) do
      self:set(e.row, e.back)
      cfg[e.id] = e.back
      put('cfg.' .. e.id, e.back)
    end
    if changed then for _, e in ipairs(other) do changed(e.id, e.back) end end
    vh.notify(vh.mod.name .. ': settings back to the defaults')
  end)
  self:help('Puts the settings of this page back. Your keys, records and money stay.')
  return cfg
end
)";
const ApiEntry entries[] = {
    {"page", vhPage, nullptr, "title", "page"},
    {"page:action", pageAction, nullptr, "label, fn", "row number"},
    {"page:toggle", pageToggle, nullptr, "label, on, [fn]", "row number"},
    {"page:choice", pageChoice, nullptr, "label, options, [at = 1], [fn]", "row number"},
    {"page:slider", pageSlider, nullptr, "label, low, high, step, [value = low], [fn], [unit]", "row number"},
    {"page:section", pageSection, nullptr, "title", "nothing"},
    {"page:info", pageInfo, nullptr, "text", "nothing"},
    {"page:status", pageStatus, nullptr, "label, fn", "row number"},
    {"page:link", pageLink, nullptr, "label, page", "nothing"},
    {"page:help", pageHelp, nullptr, "text", "nothing"},
    {"page:no_profile", pageNoProfile, nullptr, "", "nothing"},
    {"page:set", pageSet, nullptr, "row, value", "nothing"},
    {"page:key", nullptr, nullptr, "id, label, key or nil, fn", "row number"},
    {"page:settings", nullptr, nullptr, "list, [changed]", "table id -> value"},
    {"page:clear", pageClear, nullptr, "", "nothing"},
    {"page:title", pageTitle, nullptr, "text", "nothing"},
    {"page:open", pageOpen, nullptr, "", "nothing"},
    {"back", vhBack, nullptr, "", "nothing"},
    {"open_page", vhOpenPage, nullptr, "[title]", "bool"},
    {"open_wardrobe", vhOpenWardrobe, nullptr, "", "bool"},
    {"ask_text", vhAskText, nullptr, "title, [start], fn", "nothing"},
    {"row", vhRow, "menu", "tab, row, [value]", "true, state; or nil, why"},
    {"row_state", vhRowState, nullptr, "tab, row", "true, state; or nil, why"},
    {"widget_look", vhWidgetLook, "menu", "name, [{size, opacity, design}]", "{size, opacity, design} or nil"},
    {"shown", vhShown, nullptr, "value, [tell]", "true, {x, y, w, h}; false; or nil"},
    {"hotkey", vhHotkey, nullptr, "key name, fn or nil", "nothing"},
    {"key_code", vhKeyCode, nullptr, "key name", "integer or nil"},
    {"key_down", vhKeyDown, nullptr, "key name or code", "bool"},
};
// page:key and page:settings have no function in the table above: they keep more than their entry.
void pushEntry(lua_State* L, const char* name) {
    const auto it = std::find_if(std::begin(entries), std::end(entries), [name](const ApiEntry& e) { return !strcmp(e.name, name); });
    lua_pushlightuserdata(L, const_cast<ApiEntry*>(it));
}

}  // namespace

ApiChapter pagesApi() { return {"Pages of the menu, keys", entries, std::size(entries)}; }

// Decimal steps are not exact in binary: -0.9 + 3 * 0.3 is -0.0000000000000001. A sum that misses a number of about twelve digits by
// no more than such a rounding is that number; every other one stays as it is.
double sliderNumber(double low, double step, int at) {
    const double sum = low + at * step, size = std::max(std::fabs(low), std::fabs(at * step));
    if (!(size > 0)) return 0;
    double tenths = 1;  // a power of ten, exact up to the 22nd
    for (int i = std::min(22, 12 - static_cast<int>(std::ceil(std::log10(size)))); i > 0; --i) tenths *= 10;
    const double plain = std::round(sum * tenths) / tenths;
    return (std::fabs(plain - sum) <= 4 * DBL_EPSILON * size ? plain : sum) + 0.0;  // + 0.0: no minus in front of a zero
}
// What is wrong with the numbers of a slider, or nothing. At most 201 steps, so a slider never builds a huge list.
std::string sliderFault(double lo, double hi, double step) {
    if (!(step > 0) || !(hi >= lo) || !std::isfinite(lo) || !std::isfinite(hi) || !std::isfinite(step)) return "a slider goes from its lowest to its highest number in steps above 0";
    if (std::floor((hi - lo) / step + 1e-9) + 1 > static_cast<double>(kSliderStepsMost)) return "a slider has at most " + std::to_string(kSliderStepsMost) + " steps";
    return {};
}

double Item::number() const { return value ? sliderNumber(low, step, *value) : low; }

void rebuild(lua_State* L) { stateOf(L).host.inside().wishes.rebuild = true; }

int addKeyRow(lua_State* L, const std::string& id, int labelAt, int code, const Kept& press, const Kept& chosen) {
    Item it = newRow(L, Item::KEY, chosen, labelAt);
    it.id = id, it.vk = code, it.press = press;
    addRow(L, std::move(it));
    if (code) setKey(modIn(L), code, press);  // the page was built again: the key once, with the new function
    return 1;
}

ModPage& pageArg(lua_State* L, int i) {
    ModState& m = running(L);
    const size_t number = pageNumber(L, i);
    if (number >= m.mod.pages.size()) badArg(L, i, "a page");
    return m.mod.pages[number];
}

void bindPages(lua_State* L) {
    lua_createtable(L, 0, 2);
    lua_pushvalue(L, 2), lua_setfield(L, -2, "__index");
    lua_pushliteral(L, "vh.page"), lua_setfield(L, -2, "__name");  // tostring(page) begins with it
    lua_rawsetp(L, LUA_REGISTRYINDEX, &kPageKind);
    if (luaL_loadbufferx(L, kPanels, sizeof kPanels - 1, "=vh", "t") != LUA_OK) lua_error(L);
    lua_pushvalue(L, 2);
    for (const lua_CFunction part : {settingsCheck, settingsFault, settingsShape, settingsNearest}) pushEntry(L, "page:settings"), lua_pushcclosure(L, part, 1);
    lua_call(L, 5, 0);
    pushEntry(L, "page:key");
    lua_getfield(L, 1, "store");
    lua_getfield(L, -1, "get"), lua_getfield(L, -2, "set"), lua_remove(L, -3);
    lua_pushcclosure(L, pageKey, 3), lua_setfield(L, 2, "key");
}

}  // namespace lh
