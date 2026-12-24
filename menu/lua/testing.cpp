// The automatic tests of the Lua mods, host side (SPEC 5.14). The menu's side is menu/release_mods.inc, outside the game tests/modtest.cpp.
//
// A mod (or a part of Better Life) keeps its test beside its main.lua: test.lua. It runs inside the mod's own Lua state as a function
// that may vh.wait, with a table T: T finds the mod's local variables by name, so a test can put hunger on 14 % and see what the mod
// does; the tap (Tap in luahost.h) writes down every native that changes something, every event, notice and bar the mod sends
// meanwhile. Money and the bag are a purse of the test while it runs: nothing reaches the player's save. docs/mod-tests.md explains T.
#include "inside.h"

#include <cmath>
#include <cstring>
#include <unordered_set>

namespace lh {

void Tap::begin(const std::string& mod) {
    Tap fresh;
    fresh.rehearsal = rehearsal, fresh.now = now, fresh.frames = fresh.costFrames = frames;
    fresh.on = fresh.busy = true, fresh.folder = mod, fresh.wallet = 5000, fresh.bank = 50000;
    *this = std::move(fresh);
}
bool Tap::move(int64_t& from, int64_t by, const char* what, std::string* why) {
    if (from + by < 0) return *why = "not enough money", line("money", std::string(what) + " " + std::to_string(by) + ": not enough"), false;
    from += by;
    line("money", std::string(what) + (by < 0 ? " " : " +") + std::to_string(by) + ", now " + std::to_string(from));
    return true;
}

namespace {

// ---- what the mod does ----------------------------------------------------------------------------------------------
bool tapReads(const char* name) {  // natives that only answer: not worth a line
    const char* s = strstr(name, "::");
    s = s ? s + 2 : name;
    while (*s == '_') ++s;
    static const char* const kAsk[] = {"GET_", "IS_", "HAS_", "DOES_", "ARE_", "CAN_", "WAS_", "HAVE_", "PLAYER_PED_ID", "NETWORK_IS", "START_EXPENSIVE", "INVENTORY_GET", "TO_", "ABSF", "VDIST",
                                       "0x", "NETWORK_GET", "INVENTORY_IS", "TIMER", "REQUEST_", "START_SHAPE", "WOULD_", "HASH", "DATAFILE", "ITEMDATABASE"};
    for (const char* k : kAsk) if (!strncmp(s, k, strlen(k))) return true;
    return false;
}
std::string tapText(lua_State* L, int i, double* num) {
    char b[48];
    switch (lua_type(L, i)) {
    case LUA_TBOOLEAN: *num = lua_toboolean(L, i); return lua_toboolean(L, i) ? "true" : "false";
    case LUA_TNUMBER:
        *num = lua_tonumber(L, i);
        if (lua_isinteger(L, i) && std::fabs(*num) > 1e6) snprintf(b, sizeof(b), "0x%llX", static_cast<unsigned long long>(lua_tointeger(L, i)));
        else snprintf(b, sizeof(b), "%.4g", *num);
        return b;
    case LUA_TNIL: case LUA_TNONE: *num = 0; return "nil";
    case LUA_TTABLE: *num = 0; return "{...}";
    default: *num = 0; return "it";
    }
}

}  // namespace

void tapNative(lua_State* L, Tap& t, const char* name, int args) {
    if (tapReads(name)) return;
    Tap::Call c;
    for (int i = 0; i < args; ++i) {
        double v = 0;
        c.args += (i ? ", " : "") + tapText(L, i + 2, &v);
        c.nums.push_back(v);
    }
    Tap::Call& now = t.calls[name];
    const int n = now.n + 1;
    const bool same = now.n && now.args == c.args;
    c.n = n;
    now = t.last[name] = c;
    if (!same) t.line("switch", std::string(name) + "(" + c.args + ")");
}

// A value, or a function of the native's arguments. The call is noted like any other.
bool tapFake(lua_State* L, Tap& t, const char* name, int args) {
    const auto f = t.fakes.find(name);
    if (f == t.fakes.end()) return false;
    const Kept answer = f->second;  // the function may take itself back
    tapNative(L, t, name, args);
    luaL_checkstack(L, args + 4, "fake");
    answer.push(L);
    if (!lua_isfunction(L, -1)) return true;
    for (int i = 0; i < args; ++i) lua_pushvalue(L, i + 2);
    lua_call(L, args, 1);
    return true;
}

namespace {

Tap& tapOf(lua_State* L) { return stateOf(L).host.tap; }

int testFake(lua_State* L) {  // fake(native, value or function)     fake(native): the game answers again
    const char* name = textArg(L, 1);
    if (!nativeNamed(name)) refuse(L, "no native %s", name);
    auto& fakes = tapOf(L).fakes;
    if (lua_gettop(L) < 2) return fakes.erase(name), 0;
    lua_settop(L, 2);
    fakes[name] = Kept::take(L);  // nil: an empty one, which answers nil
    return 0;
}

// ---- the mod's own variables ----------------------------------------------------------------------------------------
struct Finder {
    lua_State* L;
    std::string source, name;
    bool put = false;  // the new value is at `value`
    int value = 0, seen = 0;
    std::unordered_set<const void*> was;
};
// The value on top of the stack is looked through and taken off. True: found (get: the variable is on top instead).
bool findLocal(Finder& f, int depth) {
    lua_State* L = f.L;
    const int kind = lua_type(L, -1);
    if ((kind != LUA_TFUNCTION && kind != LUA_TTABLE) || depth > 60 || ++f.seen > 60000 || !f.was.insert(lua_topointer(L, -1)).second || !lua_checkstack(L, 12)) return lua_pop(L, 1), false;
    const int at = lua_gettop(L);
    if (kind == LUA_TFUNCTION) {
        lua_Debug d{};
        lua_pushvalue(L, at);
        lua_getinfo(L, ">S", &d);
        const bool mine = !lua_iscfunction(L, at) && f.source == d.source;
        if (mine)
            for (int i = 1; const char* n = lua_getupvalue(L, at, i); ++i) {
                if (f.name == n) {
                    if (f.put) { lua_pop(L, 1), lua_pushvalue(L, f.value), lua_setupvalue(L, at, i), lua_settop(L, at - 1); return true; }
                    lua_replace(L, at), lua_settop(L, at);
                    return true;
                }
                lua_pop(L, 1);
            }
        for (int i = 1; lua_getupvalue(L, at, i); ++i)
            if (findLocal(f, depth + 1)) { if (!f.put) lua_replace(L, at), lua_settop(L, at); else lua_settop(L, at - 1); return true; }
    } else {
        lua_rawgeti(L, LUA_REGISTRYINDEX, LUA_RIDX_GLOBALS);
        const bool globals = lua_rawequal(L, -1, at) != 0;
        lua_pop(L, 1);
        if (!globals) {
            lua_pushnil(L);
            while (lua_next(L, at))
                if (findLocal(f, depth + 1)) {
                    if (f.put) lua_settop(L, at - 1);
                    else lua_replace(L, at), lua_settop(L, at);
                    return true;
                }
        }
    }
    lua_settop(L, at - 1);
    return false;
}
// Where the search begins. The order counts: another one finds another variable of the same name.
std::vector<Kept> tapRoots(const ModState& m) {
    std::vector<Kept> r = m.onFrame;
    r.insert(r.end(), m.onStop.begin(), m.onStop.end());
    for (const Timer& t : m.timers) r.push_back(t.fn);
    for (const Listener& l : m.listeners) r.push_back(l.fn);
    for (const Hotkey& k : m.mod.keys) r.push_back(k.run);
    for (const OpenPanel& p : m.panels) r.push_back(p.fn);
    for (const PhoneAppOfMod& p : m.phone) r.push_back(p.view), r.push_back(p.page);
    for (const ModPage& p : m.mod.pages) for (const Item& it : p.rows) r.push_back(it.fn), r.push_back(it.press);
    return r;
}
int testFind(lua_State* L) {  // find(source, name) -> found, value      find(source, name, value) -> found (and set)
    Finder f{L, textArg(L, 1), textArg(L, 2), false, 0, 0, {}};
    f.put = lua_gettop(L) >= 3, f.value = 3;
    for (const Kept& root : tapRoots(stateOf(L))) {
        if (!root) continue;
        root.push(L);
        if (!findLocal(f, 0)) continue;
        lua_pushboolean(L, 1);
        if (f.put) return 1;
        lua_insert(L, -2);
        return 2;
    }
    return lua_pushboolean(L, 0), 1;
}

// ---- the mod's pages ------------------------------------------------------------------------------------------------
int testPages(lua_State* L) {  // pages() -> {title, ...}
    return giveList(L, modIn(L).pages, [](lua_State* to, const ModPage& p) { giveValue(to, p.heading); });
}
ModPage* testPageAt(lua_State* L) {  // a page value or its number from 1; null: there is none
    if (lua_isuserdata(L, 1)) return &pageArg(L, 1);
    auto& pages = modIn(L).pages;
    const lua_Integer number = intArg(L, 1);
    return number >= 1 && number <= static_cast<lua_Integer>(pages.size()) ? &pages[static_cast<size_t>(number - 1)] : nullptr;
}
void testRow(lua_State* L, const Item& it) {
    static const char* const kKind[] = {"action", "toggle", "choice", "link", "info", "section", "slider", "status", "key"};
    lua_createtable(L, 0, 9);
    giveField(L, "kind", kKind[it.kind]), giveField(L, "label", it.label), giveField(L, "help", !it.help.empty());
    if (it.on) giveField(L, "on", *it.on);
    if (it.value) giveField(L, "value", *it.value + 1);
    if (!it.options.empty()) giveTexts(L, it.options), lua_setfield(L, -2, "options");
    if (it.kind == Item::SLIDER) giveField(L, "low", it.low), giveField(L, "step", it.step);
    if (const Kept& fn = it.kind == Item::KEY ? it.press : it.fn) fn.push(L), lua_setfield(L, -2, "fn");
}
int testRows(lua_State* L) {  // rows(page) -> {{kind =, label =, on =, value =, options =, low =, step =, fn =}, ...}
    const ModPage* page = testPageAt(L);
    return giveList(L, page ? page->rows : std::vector<Item>(), testRow);
}
int testShow(lua_State* L) {  // show(page, row, value): the value the menu shows for it, as a click changes it. -> bool, the number of a slider
    ModPage* page = testPageAt(L);
    const lua_Integer row = intArg(L, 2);
    if (!page || row < 1 || row > static_cast<lua_Integer>(page->rows.size())) return lua_pushboolean(L, 0), 1;
    Item& it = page->rows[static_cast<size_t>(row - 1)];
    if (it.on) *it.on = lua_toboolean(L, 3) != 0;
    else if (it.value) *it.value = static_cast<int>(std::clamp<lua_Integer>(intArg(L, 3), 1, std::max<lua_Integer>(1, static_cast<lua_Integer>(it.options.size()))) - 1);
    rebuild(L);
    lua_pushboolean(L, 1);
    if (it.kind != Item::SLIDER) return 1;
    return giveNumber(L, it.number()), 2;
}

// ---- what a test says -----------------------------------------------------------------------------------------------
int testSay(lua_State* L) {  // say(verdict 0 pass 1 fail 2 look 3 skip, name, detail)
    const int verdict = static_cast<int>(intArg(L, 1, 0, 3));
    std::string name = textArg(L, 2), detail;
    if (!lua_isnoneornil(L, 3)) detail = luaL_tolstring(L, 3, nullptr);  // what a native or a pcall gave back: no text, no reason to end the test
    return tapOf(L).said.push_back({verdict, std::move(name), std::move(detail)}), 0;
}
int testLine(lua_State* L) { return tapOf(L).line(textArg(L, 1), textArg(L, 2)), 0; }  // line(kind, text): the value log
int testMark(lua_State* L) {  // mark(): "since now" for calls, events and notices
    Tap& t = tapOf(L);
    t.calls.clear(), t.sent.clear(), t.told.clear(), t.lines = 0;
    return 0;
}
int testCall(lua_State* L) {  // call(native, ever) -> times called, {arguments as numbers}, as text
    Tap& t = tapOf(L);
    const char* name = textArg(L, 1);
    if (!nativeNamed(name)) refuse(L, "no native %s", name);
    const auto& from = lua_toboolean(L, 2) ? t.last : t.calls;
    const auto c = from.find(name);
    if (c == from.end()) return lua_pushinteger(L, 0), 1;
    giveValue(L, c->second.n);
    giveList(L, c->second.nums, [](lua_State* to, double v) { giveValue(to, v); });
    giveValue(L, c->second.args);
    return 3;
}
int testSent(lua_State* L) {  // sent(event) -> times, its last payload
    int n = 0;
    std::string json;
    const std::string event = textArg(L, 1);
    for (const auto& e : tapOf(L).sent) if (e.first == event) ++n, json = e.second;
    lua_pushinteger(L, n);
    if (!n) return 1;
    if (!jsonRead(L, json, nullptr)) lua_pushnil(L);
    return 2;
}
int testTold(lua_State* L) {  // told() -> every notice since the mark, one string
    std::string all;
    for (const std::string& s : tapOf(L).told) all += (all.empty() ? "" : " | ") + s;
    return giveValue(L, all), 1;
}
int testEffects(lua_State* L) {  // effects() -> what the mod did since the mark, in short, and how many things
    const Tap& t = tapOf(L);
    std::string s;
    int n = 0;
    const auto put = [&](const std::string& x) { if (++n <= 8) s += (s.empty() ? "" : "; ") + x; };
    for (const auto& c : t.calls) put(c.first.substr(c.first.find("::") == std::string::npos ? 0 : c.first.find("::") + 2) + "(" + c.second.args.substr(0, 60) + ")");
    std::map<std::string, int> events;
    for (const auto& e : t.sent) ++events[e.first];
    for (const auto& e : events) put("event " + e.first);
    for (const std::string& x : t.told) put("\"" + cutText(x, 70) + "\"");
    if (n > 8) s += "; and " + std::to_string(n - 8) + " more";
    return giveValue(L, s), giveValue(L, n), 2;
}
int testPurse(lua_State* L) {  // purse([wallet, bank]) -> wallet, bank
    Tap& t = tapOf(L);
    if (lua_gettop(L) >= 1) t.wallet = intArg(L, 1);
    if (lua_gettop(L) >= 2) t.bank = intArg(L, 2);
    return giveValue(L, t.wallet), giveValue(L, t.bank), 2;
}
int testBag(lua_State* L) {  // bag(item) -> how many the mod gave (or took: below 0) during the test
    const auto& b = tapOf(L).bag;
    const auto i = b.find(static_cast<uint32_t>(intArg(L, 1)));
    return lua_pushinteger(L, i == b.end() ? 0 : i->second), 1;
}
int testShot(lua_State* L) { return tapOf(L).shot = textArg(L, 1), 0; }  // the runner clears it once the picture is taken
int testShooting(lua_State* L) { return lua_pushboolean(L, !tapOf(L).shot.empty()), 1; }
int testBase(lua_State* L) { return lua_pushboolean(L, tapOf(L).rehearsal), 1; }
void testOption(lua_State* L, const vhnote::Option& o) {
    lua_createtable(L, 0, 4);
    giveField(L, "id", o.id), giveField(L, "text", o.text), giveField(L, "right", o.right), giveField(L, "why", o.why);
}
// panel() -> the newest open panel {kind, name, text, options = {{id, text, right, why}}} or nil, and how many are open
int testPanel(lua_State* L) {
    const auto& list = tapOf(L).panels;
    if (list.empty()) return giveNil(L);
    const Tap::Panel& p = list.back();
    lua_createtable(L, 0, 4);
    giveField(L, "kind", p.kind), giveField(L, "name", p.name), giveField(L, "text", p.text);
    giveList(L, p.options, testOption), lua_setfield(L, -2, "options");
    return giveValue(L, list.size()), 2;
}
int testAnswer(lua_State* L) {  // answer(id or nil, why): the newest panel; a prompt stays until the mod closes it
    Tap& t = tapOf(L);
    if (t.panels.empty()) refuse(L, "no question is open");
    const std::string id = textOr(L, 1, ""), why = textOr(L, 2, "");
    const uint32_t token = t.panels.back().token;
    if (t.panels.back().kind != "prompt") t.panels.pop_back();
    return stateOf(L).host.panelDone(token, id, why), 0;
}
bool endsWith(const std::string& text, const std::string& end) {  // with something in front: a part of Better Life puts its own name there
    return text.size() > end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}
int testTask(lua_State* L) {  // task([name]) -> left, mid, right, progress, warn of a line at the top, nil when there is none
    const Tap& t = tapOf(L);
    const std::string want = textOr(L, 1, "");
    const Tap::Task* best = nullptr;
    for (const auto& k : t.tasks)
        if (t.now - k.second.at < 1000 && (want.empty() || k.first == want || endsWith(k.first, want)) && (!best || k.second.at > best->at)) best = &k.second;
    if (!best) return giveNil(L);
    return giveValue(L, best->left), giveValue(L, best->mid), giveValue(L, best->right), giveValue(L, best->progress), giveValue(L, best->warn), 5;
}
int testPhone(lua_State* L) {  // phone(app, path) -> the page its view function gives
    const ModState& m = stateOf(L);
    const std::string want = textArg(L, 1), path = textOr(L, 2, "");
    for (const PhoneAppOfMod& app : m.phone) {
        if (app.key != m.mod.folder + ":" + want && !endsWith(app.key, want)) continue;
        const Kept view = app.view;
        view.push(L), giveValue(L, path);
        return lua_call(L, 1, 1), 1;
    }
    return refuse(L, "no app \"%s\" on the phone", want.c_str());
}
int testTalk(lua_State* L) {  // talk(ped): the short right click on them, at the next frame      talk() -> 2 not yet, 1 a mod took them, 0 nobody did
    Tap& t = tapOf(L);
    if (lua_gettop(L) >= 1) t.click = entityArg(L, 1), t.clicked = 2;
    return lua_pushinteger(L, t.clicked), 1;
}
int testDone(lua_State* L) {  // done(error or nil)
    Tap& t = tapOf(L);
    t.error = textOr(L, 1, "");
    return t.busy = false, 0;
}
int testCost(lua_State* L) {  // cost() -> ms per frame this mod took since the last call, natives per frame
    const Costs& c = stateOf(L).costs;
    Tap& t = tapOf(L);
    const double frames = static_cast<double>(std::max<uint64_t>(1, t.frames - t.costFrames));
    giveValue(L, static_cast<double>(c.testNs - t.costNs) / frames / 1e6), giveValue(L, static_cast<double>(c.natives - t.costNatives) / frames);
    t.costNs = c.testNs, t.costNatives = c.natives, t.costFrames = t.frames;
    return 2;
}

// T, in Lua. The chunk returns a function(api, source, label, test) that runs the whole test and never throws.
const char kTestLua[] = R"LUA(
local A, source, label, test, partPages = ...
local T = {source = source, label = label, rehearsal = A.rehearsal()}
local function num(v) return type(v) == "number" and (math.type(v) == "integer" and tostring(v) or string.format("%.4g", v)) or tostring(v) end
local function name(what) return label .. ": " .. what end

-- verdicts
function T.pass(what, detail) A.say(0, name(what), detail or "") return true end
function T.fail(what, detail) A.say(1, name(what), detail or "") return false end
function T.look(what, detail) A.say(2, name(what), detail or "") end
function T.skip(what, why) A.say(3, name(what), why or "") end
function T.ok(what, cond, detail) if cond then return T.pass(what, detail) end return T.fail(what, detail) end
function T.near(what, got, want, off)
  off = off or 0.02
  local good = type(got) == "number" and math.abs(got - want) <= off
  return T.ok(what, good, num(got) .. ", wanted " .. num(want))
end
-- in: only the game can answer it. In the rehearsal outside the game it is no failure.
function T.game(what, cond, detail)
  if not cond and T.rehearsal then return T.skip(what, "only in the game: " .. tostring(detail or "")) end
  return T.ok(what, cond, detail)
end
function T.log(kind, text) A.line(kind, text) end
function T.value(what, v) A.line("value", what .. " = " .. num(v)) end

-- time
-- At least so many ms, and in the game two frames: at 15 frames a second 60 ms are less than one, and the mod had not run yet.
function T.wait(ms)
  local to, frames, need = vh.ticks() + ms, 0, T.rehearsal and 1 or 2
  vh.wait(ms) frames = 1
  while frames < need or vh.ticks() < to do vh.wait(1) frames = frames + 1 end
end
function T.till(ms, cond)                              -- waits until cond() is true, at most ms -> what it said last
  local to = vh.ticks() + ms
  while true do
    local v = cond()
    if v or vh.ticks() >= to then return v end
    vh.wait(100)
  end
end

-- the mod's own local variables
function T.has(n, from) return (A.find(from or source, n)) end
function T.get(n, from) local ok, v = A.find(from or source, n) if ok then return v end end
function T.need(n, from)
  local ok, v = A.find(from or source, n)
  if not ok then error("the mod has no variable " .. n .. " (it was stopped after errors, or test.lua is out of date)", 2) end
  return v
end
function T.set(n, v, from)
  if not A.find(from or source, n, v) then error("the mod has no variable " .. n .. " (it was stopped after errors, or test.lua is out of date)", 2) end
  A.line("set", n .. " = " .. num(v))
end
-- keeps the fields of a table of the mod as they are now; put back at the end of the test, also after an error
local undo = {}
function T.later(fn) undo[#undo + 1] = fn end
local function copy(t) local o = {} for k, v in pairs(t) do o[k] = type(v) == "table" and copy(v) or v end return o end
function T.keep(t)
  local was = copy(t)
  T.later(function() for k in pairs(t) do if was[k] == nil then t[k] = nil end end for k, v in pairs(was) do t[k] = v end end)
  return t
end

-- the test answers in the game's place, for the mod under test only: a value, or a function of the native's arguments
function T.fake(native, v) A.line("fake", native .. " = " .. tostring(v)) A.fake(native, v) T.later(function() A.fake(native) end) end
function T.real(native) A.fake(native) end
-- the same for a function of vh (nearby_people, mission, row, ...): fn takes its place until the case is over
function T.fakeVh(name, fn)
  local v = T.need("_ENV").vh
  local was = rawget(v, name)
  A.line("fake", "vh." .. name)
  v[name] = fn
  T.later(function() v[name] = was end)
end
-- the panels: a question or a prompt of the mod is not shown during its test, the test answers it
function T.panel() return A.panel() end                              -- the newest open one {kind, name, text, options}, and how many
function T.answer(id, why)                                           -- an option's id; nil and "timeout", "closed", "gone": no choice
  local p = A.panel()
  if not p then error("no question is open", 2) end
  if id ~= nil then
    local there
    for _, o in ipairs(p.options) do there = there or o.id == id and o end
    if not there then error("the question \"" .. p.text .. "\" has no answer \"" .. tostring(id) .. "\"", 2) end
    if there.why ~= "" then error("the answer \"" .. id .. "\" is grey: " .. there.why, 2) end
  end
  A.line("answer", (p.name ~= "" and p.name .. ": " or "") .. tostring(id or why or "closed"))
  A.answer(id, id == nil and (why or "closed") or nil)
  T.wait(60)                                                          -- two frames at least: after one long frame the mod has not looked yet
end
function T.talk(ped)                                                 -- the short right click on somebody (vh.on_talk) -> did the mod take them
  A.line("press", "right click on somebody")
  A.talk(ped)
  repeat vh.wait(1) until A.talk() ~= 2
  return A.talk() == 1
end
-- the line at the top of the screen: "left | mid | right" and {left, mid, right, progress, warn}; nil when none stands there
function T.task(id)
  local l, m, r, p, w = A.task(id)
  if not l then return nil end
  return l .. " | " .. m .. " | " .. r, {left = l, mid = m, right = r, progress = p >= 0 and p or nil, warn = w}
end
-- a page of one of the mod's phone apps -> the page, all its words in one line. A button: page[i].on()
function T.phone(app, path)
  local page = A.phone(app, path or "")
  if type(page) ~= "table" then return nil, "" end
  local words = {page.title}
  for _, it in ipairs(page) do
    if type(it) == "string" then words[#words + 1] = it
    else for _, k in ipairs({"text", "sub", "right", "value"}) do if it[k] ~= nil then words[#words + 1] = tostring(it[k]) end end end
  end
  A.line("phone", app .. " /" .. (path or "") .. ": " .. table.concat(words, "; "):sub(1, 300))
  return page, table.concat(words, "; ")
end
-- another part of Better Life beside the one under test; off again after the case
function T.part(id, on)
  local ok, switch = A.find("@better-life/main.lua", "switchPart")
  if not ok then error("no Better Life here", 2) end
  A.line("press", "part " .. id .. (on == false and " off" or " on"))
  switch(id, on ~= false)
  vh.wait(600)
  if on ~= false then T.later(function() switch(id, false) vh.wait(400) end) end
end

-- what the mod did since T.mark()
function T.mark() A.mark() end
function T.called(native) return A.call(native, false) end          -- times, {arguments}, text
function T.last(native, arg)                                        -- the number it was last switched to (its last argument, or arg)
  local n, args = A.call(native, true)
  if n == 0 then return nil end
  return args[arg or #args]
end
function T.sent(event) return A.sent(event) end                     -- times, last payload
function T.told(text) return A.told():lower():find(text:lower(), 1, true) ~= nil end
function T.notices() return A.told() end
function T.effects() return A.effects() end
-- the switch a native stands on: what the mod last gave it, or `rest` when it never touched it
function T.switch(what, native, want, rest, off, arg)
  local v = T.last(native, arg)
  if v == nil then v = rest end
  return T.ok(what, type(v) == "number" and math.abs(v - want) <= (off or 0.02), native:match("::(.*)") .. " stands on " .. num(v) .. ", wanted " .. num(want))
end
function T.emit(event, payload) A.line("sent in", event) vh.emit(event, payload) end
function T.purse(w, b) if w then return A.purse(w, b or select(2, A.purse())) end return A.purse() end
function T.bag(item) return A.bag(item) end
function T.cost() return A.cost() end
function T.shot(what)                                               -- a picture; comes back when it is taken
  A.shot(label .. "-" .. what)
  T.till(8000, function() return not A.shooting() end)
end

-- the mod's page rows, used as a click uses them
local function pageList()
  if partPages then
    local out = {}
    for _, s in ipairs(partPages()) do out[#out + 1] = {page = s.page, title = s.title or label} end
    return out
  end
  local out = {}
  for i, t in ipairs(A.pages()) do out[i] = {page = i, title = t} end
  return out
end
T.pages = pageList
local function row(text, kind)                                      -- its whole label, else a label that begins with it
  for whole = 1, 2 do
    for _, p in ipairs(pageList()) do
      for i, r in ipairs(A.rows(p.page)) do
        if (r.label == text or whole == 2 and r.label:sub(1, #text) == text) and r.kind ~= "info" and (not kind or r.kind == kind) then
          r.at, r.page, r.title = i, p.page, p.title
          return r
        end
      end
    end
  end
end
T.row = row
local function use(r, v)
  local shown, number
  if v ~= nil then shown, number = A.show(r.page, r.at, v) end
  if r.kind == "slider" then v = number or r.low + (v - 1) * r.step end                -- as a change by the player gives it
  if r.fn then r.fn(v) end
end
local function want(text, kind)
  local r = row(text, kind)
  if not r then error("no " .. (kind or "row") .. " \"" .. text .. "\" on its pages (it was stopped after errors, or test.lua is out of date)", 3) end
  return r
end
-- always pressed, also when the page shows it already: the mod's own value may be another. Put back at the end of the case.
local function turn(r, kind, v, was, text)
  A.line("press", r.label .. " = " .. text)
  use(r, v)
  T.later(function() local again = row(r.label, kind) if again and (kind == "toggle" and {again.on} or {again.value})[1] ~= was then use(again, was) end end)
end
function T.press(text) local r = want(text, "action") A.line("press", text) use(r) end
function T.key(text) local r = want(text, "key") A.line("key", text) use(r) end
function T.toggle(text, on) local r = want(text, "toggle") turn(r, "toggle", on, r.on, on and "ON" or "OFF") end
function T.choose(text, i)
  local r = want(text, "choice")
  if type(i) == "string" then for k, o in ipairs(r.options) do if o == i then i = k end end end
  if math.type(i) ~= "integer" or not r.options[i] then error("the row \"" .. text .. "\" has no choice " .. tostring(i), 2) end
  turn(r, "choice", i, r.value, r.options[i])
end
function T.slide(text, v)
  local r = want(text, "slider")
  local i = math.max(1, math.min(#r.options, math.floor((v - r.low) / r.step + 1.5)))
  turn(r, "slider", i, r.value, r.options[i])
end
function T.says(text) local r = want(text, "status") return tostring(r.fn()) end

-- Every switch, choice and slider of the mod's pages, each way and back; status rows are read. Buttons are for test.lua.
-- skip: a list of labels that are left alone.
function T.sweep(skip)
  local leave = {}
  for _, s in ipairs(skip or {}) do leave[s] = true end
  for _, p in ipairs(pageList()) do
    local n, bad, buttons, quiet = {toggle = 0, choice = 0, slider = 0, status = 0}, {}, 0, 0
    local function try(r, v, text)
      A.mark()
      local good, err = pcall(use, r, v)
      if not good then bad[#bad + 1] = r.label .. " = " .. text .. ": " .. tostring(err) return end
      vh.wait(150)
      local did, count = A.effects()
      if count == 0 then quiet = quiet + 1 end
      A.line("sweep", p.title .. " > " .. r.label .. " = " .. text .. (count > 0 and " -> " .. did or ""))
    end
    local function find(want, at)                                   -- a press may build the page anew
      local rows = A.rows(p.page)
      if rows[at] and rows[at].label == want.label and rows[at].kind == want.kind then local r = rows[at] r.at, r.page = at, p.page return r end
      for i, r in ipairs(rows) do if r.label == want.label and r.kind == want.kind then r.at, r.page = i, p.page return r end end
    end
    for at, first in ipairs(A.rows(p.page)) do
      if first.kind == "action" or first.kind == "key" then buttons = buttons + 1
      elseif leave[first.label] then A.line("sweep", p.title .. " > " .. first.label .. ": left alone")
      elseif first.kind == "status" then
        n.status = n.status + 1
        local good, text = pcall(first.fn)
        if good then A.line("status", p.title .. " > " .. first.label .. " = " .. tostring(text)) else bad[#bad + 1] = first.label .. ": " .. tostring(text) end
      elseif first.kind == "toggle" then
        n.toggle = n.toggle + 1
        for _, on in ipairs({not first.on, first.on}) do local r = find(first, at) if r then try(r, on, on and "ON" or "OFF") end end
        local r = find(first, at)
        if r and r.on ~= first.on then bad[#bad + 1] = first.label .. " did not go back" end
      elseif (first.kind == "choice" or first.kind == "slider") and #first.options > 1 then
        n[first.kind] = n[first.kind] + 1
        local tries = {}
        if first.kind == "choice" and #first.options <= 6 then for i = 1, #first.options do tries[i] = i end else tries = {1, #first.options} end
        tries[#tries + 1] = first.value
        for _, v in ipairs(tries) do local r = find(first, at) if r and r.options[v] then try(r, v, r.options[v]) end end
        local r = find(first, at)
        if r and r.value ~= first.value then bad[#bad + 1] = first.label .. " did not go back" end
      end
    end
    local all = n.toggle + n.choice + n.slider + n.status
    local text = string.format("%d switches, %d choices, %d sliders turned each way and back, %d status rows read, %d buttons not pressed here", n.toggle, n.choice, n.slider, n.status, buttons)
    if #bad > 0 then T.fail("page " .. p.title, table.concat(bad, "; "):sub(1, 400))
    elseif all > 0 then T.pass("page " .. p.title, text) end
  end
end

-- the run
local cases = {}
function T.case(what, fn) cases[#cases + 1] = {what, fn} end
local ok, err = true, nil
if test then
  local chunk
  chunk, err = load(test, "=" .. label .. "/test.lua", "t", setmetatable({T = T}, {__index = _G}))
  if chunk then ok, err = pcall(chunk) else ok = false end
  if not ok then T.fail("test.lua", tostring(err)) end
end
if not T.noSweep then
  local good, why = pcall(T.sweep, T.leave)
  if not good then T.fail("its pages", tostring(why)) end
end
for _, c in ipairs(cases) do
  A.line("case", c[1])
  A.mark()
  local good, why = pcall(c[2])
  if not good then T.fail(c[1], "the test broke off: " .. tostring(why)) end
  for i = #undo, 1, -1 do pcall(undo[i]) end
  undo = {}
end
A.done(nil)
)LUA";

int testBody(lua_State* L) {  // upvalues: the compiled kTestLua, api, source, label, test, partPages. What it calls may vh.wait
    for (int i = 1; i <= 6; ++i) lua_pushvalue(L, lua_upvalueindex(i));
    lua_callk(L, 5, 0, 0, [](lua_State*, int, lua_KContext) { return 0; });
    return 0;
}
void loadHere(lua_State* L, const char* code, size_t length) {
    if (luaL_loadbufferx(L, code, length, "=test", "t") != LUA_OK) lua_error(L);
}
struct Prepared { const std::string &source, &label, &test, &part; Kept body; };
void prepare(lua_State* L, void* with) {
    static const luaL_Reg api[] = {{"find", testFind}, {"pages", testPages}, {"rows", testRows}, {"show", testShow}, {"say", testSay}, {"line", testLine}, {"mark", testMark}, {"call", testCall},
                                   {"sent", testSent}, {"told", testTold}, {"effects", testEffects}, {"purse", testPurse}, {"bag", testBag}, {"shot", testShot}, {"shooting", testShooting},
                                   {"rehearsal", testBase}, {"panel", testPanel}, {"answer", testAnswer}, {"task", testTask}, {"phone", testPhone}, {"talk", testTalk}, {"done", testDone}, {"cost", testCost},
                                   {"fake", testFake}, {nullptr, nullptr}};
    // Better Life keeps the pages of its parts in a local table: a function that gives those of this part
    static const char kPart[] = "local find, id = ... return function() local ok, pages = find('@better-life/main.lua', 'pages') return ok and pages[id] or {} end";
    Prepared& p = *static_cast<Prepared*>(with);
    loadHere(L, kTestLua, sizeof kTestLua - 1);
    luaL_newlib(L, api);
    giveValue(L, p.source), giveValue(L, p.label);
    if (p.test.empty()) lua_pushnil(L);
    else giveValue(L, p.test);
    if (p.part.empty()) {
        lua_pushnil(L);
    } else {
        loadHere(L, kPart, sizeof kPart - 1);
        lua_pushcfunction(L, testFind), giveValue(L, p.part);
        lua_call(L, 2, 1);
    }
    lua_pushcclosure(L, testBody, 6);
    p.body = Kept::take(L);
}

}  // namespace

// Runs the test of a mod: `source` is the chunk name of the code under test ("=needs", "@pet/main.lua"), `label` its name in
// the results, `test` the text of test.lua ("" none: only its pages), `part` the id of a part of Better Life or "".
bool Host::testStart(size_t number, const std::string& source, const std::string& label, const std::string& test, const std::string& part, std::string* why) {
    bool good = false;
    *why = "the mod does not run";
    hosted(*this, [&] {
        if (number >= in_->mods.size() || !runs(*in_->mods[number])) return;
        ModState& m = *in_->mods[number]->state;
        const size_t mark = test.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;  // some editors begin a file with it; main.lua may have it, too
        Prepared p{source, label, test.substr(mark), part, {}};
        if (!guarded(m, prepare, &p, why)) return;
        good = true, why->clear();
        tap.begin(m.mod.folder);
        tap.costNs = m.costs.testNs, tap.costNatives = m.costs.natives;
        startTimed(m, p.body);
    });
    return good;
}

}  // namespace lh
