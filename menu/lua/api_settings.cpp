// vh.settings and vh.bundle: the settings of a mod, kept apart from its store, and several small mods in one (docs/lua-api.md, "Settings",
// "Bundles"). Both are written in Lua on top of the other functions; what they ask of the host stands first.
#include "inside.h"

#include "../key_names.h"

#include <cmath>
#include <cstring>
#include <windows.h>

namespace lh {
namespace {

extern const ApiEntry entries[2];

ModState& running(lua_State* L) {
    gameFor(L);
    return stateOf(L);
}

// ---- settings.json ----------------------------------------------------------------------------------------------------------
std::wstring fileOf(const ModState& m) { return m.mod.dir + L"\\settings.json"; }

int settingsText(lua_State* L) {  // the file as it is, "" for none
    ModState& m = running(L);
    Settings& s = m.settings;
    if (!s.read) {
        s.read = true;
        const Reading got = readWhole(fileOf(m), &s.text);
        if (got == Reading::held || got == Reading::tooBig) {  // rather a session without it than a file that is written over
            s.closed = true, s.text.clear();
            const std::string text = "Lua " + m.mod.folder + ": settings.json " + (got == Reading::held ? "is in use by another program" : "is over 4 MB") + ": the settings start as the mod has them, and nothing is written in this run";
            remember(m.mod, text), m.host.inside().game.log(text);
        }
        if (s.text.compare(0, 3, "\xEF\xBB\xBF") == 0) s.text.erase(0, 3);
    }
    return giveValue(L, s.text), 1;
}
int settingsAside(lua_State* L) {  // (why): the file holds no settings. It is kept beside, and they start anew
    ModState& m = running(L);
    const std::string why = textArg(L, 1);
    m.settings.closed = !writeWhole(fileOf(m) + L".bad", m.settings.text);
    const std::string text = "Lua " + m.mod.folder + ": settings.json cannot be read (" + why + ")" + (m.settings.closed ? ": nothing is written in this run" : ". It is kept as settings.json.bad");
    remember(m.mod, text), m.host.inside().game.log(text);
    return 0;
}
int settingsKeep(lua_State* L) {  // (json)
    ModState& m = running(L);
    size_t length = 0;
    const char* text = textArg(L, 1, &length);
    if (length > kStoredValueMost) refuse(L, "all settings of a mod are at most 2 MB together");
    Settings& s = m.settings;
    s.text.assign(text, length), s.changed = true;
    const uint64_t now = m.host.inside().game.ticks();
    if (s.due) return 0;
    if (!s.written || now - s.written >= kStoreGathers) settingsWrite(m);
    else s.due = s.written + kStoreGathers;
    return 0;
}

// ---- rows -------------------------------------------------------------------------------------------------------------------
int settingsFault(lua_State* L) {  // (text): an error with this text; (what is wanted, value): and what stands there instead
    const char* text = textArg(L, 1);
    return lua_gettop(L) > 1 ? badArg(L, -1, text) : refuse(L, "%s", text);
}
int settingsShape(lua_State* L) {  // (min, max, step) -> what is wrong with them, or nil
    const std::string fault = sliderFault(numArg(L, 1), numArg(L, 2), numArg(L, 3));
    return giveValue(L, fault.empty() ? nullptr : fault.c_str()), 1;
}
int settingsNearest(lua_State* L) {  // (min, max, step, value) -> the step that is meant
    const double lo = numArg(L, 1), hi = numArg(L, 2), step = numArg(L, 3), value = std::clamp(numArg(L, 4), lo, hi);
    return giveNumber(L, sliderNumber(lo, step, static_cast<int>(std::min(std::floor((hi - lo) / step + 1e-9), std::round((value - lo) / step))))), 1;
}
Item& rowArg(lua_State* L) {  // (page, row)
    ModPage& p = pageArg(L, 1);
    const lua_Integer row = intArg(L, 2, 1, static_cast<lua_Integer>(p.rows.size()));
    return p.rows[static_cast<size_t>(row - 1)];
}
// (page, row, [what stands on its button], [list of colours]): a row of vh.settings. A profile keeps what it holds by its id, not by the row
int settingsMark(lua_State* L) {
    Item& it = rowArg(L);
    it.apart = true;
    if (!lua_isnoneornil(L, 3)) it.says = cutText(textArg(L, 3), kStatusMost);
    if (lua_istable(L, 4)) {
        std::vector<uint32_t> colours;
        for (lua_Integer i = 1; i <= 64 && lua_rawgeti(L, 4, i) != LUA_TNIL; ++i) colours.push_back(static_cast<uint32_t>(lua_tointeger(L, -1))), lua_pop(L, 1);
        rowArg(L).colours = std::move(colours);
    }
    return rebuild(L), 0;
}
int settingsKey(lua_State* L) {  // (page, id, label, code, press, chosen): a key row that keeps nothing by itself
    pageArg(L, 1);
    const Kept press = functionArg(L, 5), chosen = functionArg(L, 6);
    return addKeyRow(L, textArg(L, 2), 3, static_cast<int>(intArg(L, 4, 0, 255)), press, chosen);
}
int settingsPress(lua_State* L) { return 0 * lua_gettop(L); }  // a key row without a function: the mod asks vh.key_down itself
int settingsApply(lua_State* L) { return running(L).settings.apply = functionArg(L, 1), 0; }  // (function of a json text): a profile
int settingsCode(lua_State* L) { return giveValue(L, vhkeyname::codeOf(textArg(L, 1))), 1; }

const char kSettings[] = R"(
local vh, H = ...
local encode, decode = vh.json.encode, vh.json.decode
local stored                                -- what the player chose, name -> value; what stands as the mod has it is not in here
local sheets = {}                           -- every vh.settings of this mod that is alive
local function isText(v) return type(v) == 'string' or type(v) == 'number' end

local function load()
  if stored then return end
  stored = {}
  local text = H.text()
  if not text:find('%S') then return end
  local all, why = decode(text)
  if type(all) ~= 'table' then return H.aside(why or 'no table') end
  for k, v in pairs(all) do if type(k) == 'string' and type(v) ~= 'table' then stored[k] = v end end
end
local function save() H.keep(next(stored) == nil and '{}' or encode(stored)) end

local COLOURS = {{'White', '#FFFFFF'}, {'Mint', '#4FD1B5'}, {'Green', '#5BC46B'}, {'Yellow', '#F2C94C'}, {'Amber', '#F2994A'}, {'Red', '#EB5757'},
                 {'Pink', '#F178B6'}, {'Violet', '#9B7BEA'}, {'Blue', '#4C9BEA'}, {'Light blue', '#7FD3F7'}, {'Grey', '#9AA5B1'}, {'Black', '#101418'}}
local function colour(v)                    -- '#rrggbb' in capitals, or nothing
  if math.type(v) == 'integer' and v >= 0 and v <= 0xFFFFFFFF then return string.format('#%06X', v >> 8) end
  return type(v) == 'string' and v:match('^#%x%x%x%x%x%x$') and v:upper() or nil
end
local function number(hex) return tonumber(hex:sub(2), 16) << 8 | 0xFF end

-- KIND[type](e, d, need): fills e.back, the value as the mod has it, and e.fit(v), the value a row can show or nothing
local KIND = {}
function KIND.switch(e, d, need)
  need(d.default == nil or type(d.default) == 'boolean', 'default', 'true or false')
  e.back = d.default == true
  function e.fit(v) if type(v) == 'boolean' then return v end end
end
function KIND.number(e, d, need)
  local lo, hi, step = tonumber(d.min), tonumber(d.max), tonumber(d.step or 1)
  need(lo, 'min', 'a number') need(hi, 'max', 'a number') need(step, 'step', 'a number')
  local why = H.shape(lo, hi, step)
  if why then H.fault('min, max and step of "' .. e.id .. '": ' .. why) end
  e.lo, e.hi, e.step, e.unit = lo, hi, step, d.unit
  function e.fit(v) if type(v) == 'number' and v == v then return H.nearest(lo, hi, step, v) end end
  e.back = e.fit(d.default == nil and lo or d.default)
  need(e.back, 'default', 'a number')
end
function KIND.choice(e, d, need)            -- an option is a text, or {value, text}: what is kept is the value, whatever the row shows
  need(type(d.options) == 'table' and d.options[1] ~= nil, 'options', 'a list with at least one text')
  e.values, e.texts = {}, {}
  for i, o in ipairs(d.options) do
    local value, text = o, o
    if type(o) == 'table' then value, text = o[1], o[2] or o[1] end
    if not isText(value) or not isText(text) then H.fault('option ' .. i .. ' of "' .. e.id .. '" is a text or {value, text}', o) end
    e.values[i], e.texts[i] = value, tostring(text)
  end
  function e.at(v) for i, o in ipairs(e.values) do if o == v then return i end end end
  function e.fit(v) if e.at(v) then return v end end
  e.back = d.default == nil and e.values[1] or d.default
  need(e.at(e.back), 'default', 'one of its options')
end
function KIND.text(e, d, need)
  e.most = d.most or 60
  need(math.type(e.most) == 'integer' and e.most >= 1 and e.most <= 1000, 'most', 'a whole number from 1 to 1000')
  function e.fit(v)
    if not isText(v) then return end
    v = tostring(v):gsub('%c', ' ')
    if #v > e.most then  -- one cut, then back to the start of a character: letter by letter a long text was copied for each one
      local cut = e.most
      while cut > e.most - 4 and cut > 0 and v:byte(cut + 1) & 0xC0 == 0x80 do cut = cut - 1 end
      if v:byte(cut + 1) & 0xC0 == 0x80 then cut = e.most end  -- bytes that are no text: cut where the limit is
      v = v:sub(1, cut)
    end
    return v
  end
  e.back = e.fit(d.default == nil and '' or d.default)
  need(e.back, 'default', 'a text')
end
function KIND.key(e, d, need)
  need(d.press == nil or type(d.press) == 'function', 'press', 'a function')
  need(not d.default or type(d.default) == 'string' and H.code(d.default) ~= 0, 'default', 'the name of a key')
  e.press = d.press
  function e.fit(v) if math.type(v) == 'integer' and v >= 0 and v <= 255 then return v end end
  e.back = d.default and H.code(d.default) or 0
end
function KIND.colour(e, d, need)
  e.fit = colour
  e.back = colour(d.default == nil and '#FFFFFF' or d.default)
  need(e.back, 'default', 'a colour like "#4FD1B5"')
  function e.give(v) return number(v) end
  function e.list()                         -- ours, and in front whatever else it may be
    local out = {}
    for _, own in ipairs({e.back, e.now}) do
      local known = false
      for _, c in ipairs(COLOURS) do known = known or c[2] == own end
      for _, c in ipairs(out) do known = known or c[2] == own end
      if not known then out[#out + 1] = {own, own} end
    end
    for _, c in ipairs(COLOURS) do out[#out + 1] = c end
    return out
  end
end
KIND.section = false

local function read(n, d, pre)
  if type(d) ~= 'table' then H.fault('entry ' .. n .. ' is a table', d) end
  local kind = d.type or (d.options and 'choice') or (d.min and 'number') or (d.id == nil and 'section') or 'switch'
  if KIND[kind] == nil then H.fault('type of entry ' .. n .. ' is switch, number, choice, text, key, colour or section', d.type) end
  local e = {id = d.id, type = kind, label = d.label, help = d.help, when = d.when}
  if not isText(d.label) then H.fault('label of entry ' .. n .. ' is a text', d.label) end
  if d.help ~= nil and not isText(d.help) then H.fault('help of entry ' .. n .. ' is a text', d.help) end
  if kind ~= 'section' then
    if not isText(d.id) or #tostring(d.id) > 100 then H.fault('id of entry ' .. n .. ' is a text of at most 100 bytes', d.id) end
    KIND[kind](e, d, function(good, field, wanted) if not good then H.fault(field .. ' of "' .. e.id .. '" is ' .. wanted, d[field]) end end)
    e.name = (kind == 'key' and 'key:' or '') .. pre .. e.id
    e.now = e.fit(stored[e.name])
    if e.now == nil then e.now = e.back end
  end
  return e
end
local function given(e) if e.give then return e.give(e.now) end return e.now end
local function put(e, v)
  e.now = v
  if v == e.back then stored[e.name] = nil else stored[e.name] = v end
end

-- env: what a bundle puts in place of the plain functions for one of its parts: page, ask_text, guard, pre
local function settings(env, spec)
  if type(spec) ~= 'table' then H.fault('a table with the settings', spec) end
  load()
  local s = {title = spec.title or 'Settings', list = {}, by = {}, cfg = {}}
  if spec.changed ~= nil and type(spec.changed) ~= 'function' then H.fault('changed is a function', spec.changed) end
  if spec.rows ~= nil and type(spec.rows) ~= 'function' then H.fault('rows is a function', spec.rows) end
  for n, d in ipairs(spec) do
    local e = read(n, d, env.pre)
    if e.id ~= nil and s.by[e.id] then H.fault('two entries have the id "' .. e.id .. '"') end
    s.list[n] = e
    if e.id ~= nil then s.by[e.id] = e end
  end
  for _, e in ipairs(s.list) do             -- when: 'id', {'id', value} or a function of the settings
    local w = e.when
    if type(w) == 'table' or isText(w) then
      local id, value = w, true
      if type(w) == 'table' then id, value = w[1], w[2] end
      if not s.by[id] then H.fault('when of "' .. tostring(e.id or e.label) .. '" names no other setting', id) end
      e.shown = function() return given(s.by[id]) == value end
    elseif type(w) == 'function' then e.shown = function() return w(s.cfg) and true or false end
    elseif w ~= nil then H.fault('when of "' .. tostring(e.id or e.label) .. '" is an id, {id, value} or a function', w) end
  end
  local page = env.page(s.title)
  local draw, tell
  local function seen()
    local out = {}
    for i, e in ipairs(s.list) do out[i] = (not e.shown or e.shown()) and '1' or '0' end
    return table.concat(out)
  end
  local function chosen(e, v)               -- the player used the row
    put(e, v)
    save()
    if seen() ~= s.drawn then draw() end
    if spec.changed then env.guard(spec.changed)(e.id, given(e), s.cfg) end
  end
  local ADD = {
    section = function(e) page:section(e.label) end,
    switch = function(e) return page:toggle(e.label, e.now, function(v) chosen(e, v) end) end,
    number = function(e) return page:slider(e.label, e.lo, e.hi, e.step, e.now, function(v) chosen(e, v) end, e.unit) end,
    choice = function(e) return page:choice(e.label, e.texts, e.at(e.now), function(i) chosen(e, e.values[i]) end) end,
    text = function(e)
      return page:action(e.label, function()
        env.ask_text(e.label, e.now, function(typed)
          chosen(e, e.fit(typed))
          if e.row and s.alive then H.mark(page, e.row, e.now == '' and '...' or e.now) end
        end)
      end), e.now == '' and '...' or e.now
    end,
    key = function(e) return H.key(page, tostring(e.id), e.label, e.now, e.press and env.guard(e.press) or H.press, function(code) chosen(e, code) end) end,
    colour = function(e)
      local list, names, codes, at = e.list(), {}, {}, 1
      for i, c in ipairs(list) do names[i], codes[i] = vh.translate(c[1]), number(c[2]) if c[2] == e.now then at = i end end
      return page:choice(e.label, names, at, function(i) chosen(e, list[i][2]) end), nil, codes
    end,
  }
  function draw()
    page:clear()
    s.drawn = seen()
    for i, e in ipairs(s.list) do
      e.row = nil
      if s.drawn:sub(i, i) == '1' then
        local says, codes
        e.row, says, codes = ADD[e.type](e)
        if e.help then page:help(e.help) end
        if e.row then H.mark(page, e.row, says, codes) end
      end
    end
    if spec.rows then env.guard(spec.rows)(page, s.cfg) end
    page:action('Back to the defaults', function() s.reset() vh.notify(vh.mod.name .. ': settings back to the defaults') end)
    page:help('Puts the settings of this page back. Your keys, records and money stay.')
  end
  -- several at once, from the player's defaults, a profile or the mod: first every value, then the rows, then the calls
  function tell(list)
    if #list == 0 then return end
    draw()
    if spec.changed then for _, e in ipairs(list) do env.guard(spec.changed)(e.id, given(e), s.cfg) end end
  end
  function s.reset()
    local list = {}
    for _, e in ipairs(s.list) do if e.id ~= nil and e.type ~= 'key' and e.now ~= e.back then put(e, e.back) list[#list + 1] = e end end
    if #list > 0 then save() end
    tell(list)
  end
  function s.take(new)                      -- a profile. Keys belong to the hands of the player: they stay
    local list = {}
    for _, e in ipairs(s.list) do
      if e.id ~= nil and e.type ~= 'key' then
        local v = e.fit(new[e.name])
        if v == nil then v = e.back end
        if v ~= e.now then e.now = v list[#list + 1] = e end
      end
    end
    tell(list)
  end
  local function set(id, v)
    local e = s.by[id]
    if not e then H.fault('no setting is called "' .. tostring(id) .. '"') end
    local good = e.fit(v)
    if good == nil then H.fault('not a value of the setting "' .. tostring(id) .. '"', v) end
    if good == e.now then return end
    put(e, good)
    save()
    draw()
  end
  setmetatable(s.cfg, {__index = function(_, id) local e = s.by[id] if e then return given(e) end end, __newindex = function(_, id, v) set(id, v) end,
                       __pairs = function() local t = {} for id, e in pairs(s.by) do t[id] = given(e) end return next, t, nil end})
  s.alive = true
  sheets[s] = true
  draw()
  return s.cfg, page, function() s.alive = false sheets[s] = nil end
end

H.apply(function(text)                      -- the settings of a profile, as settings.json has them
  local new = decode(text)
  if type(new) ~= 'table' then return end
  load()
  for k in pairs(stored) do if k:sub(1, 4) ~= 'key:' then stored[k] = nil end end
  for k, v in pairs(new) do if type(k) == 'string' and k:sub(1, 4) ~= 'key:' and type(v) ~= 'table' then stored[k] = v end end
  save()
  local all = {}
  for s in pairs(sheets) do all[#all + 1] = s end
  for _, s in ipairs(all) do if s.alive then s.take(stored) end end
  if H.parts then H.parts(stored) end
end)

local plain = {pre = '', page = vh.page, ask_text = vh.ask_text, guard = function(fn) return fn end}
function vh.settings(spec)
  local cfg, page = settings(plain, spec)
  return cfg, page
end
H.settings = settings
function H.stored(name, value, change)      -- one value of the host's own pieces in the same file: the switches of a bundle
  load()
  if change then stored[name] = value save() end
  return stored[name]
end
)";

int partFile(lua_State* L) {  // ("parts/one/main.lua") -> its text or nil. The mod's own code: no permission is needed for it
    const std::wstring path = readPathIn(L, 1);
    std::string text;
    if (readWhole(path, &text) != Reading::done) return giveNil(L);
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    return giveValue(L, text), 1;
}
int partRow(lua_State* L) { return rowArg(L).part = textArg(L, 3), 0; }  // (page, row, id): the switch of a part, for the mod library

int partCalls(lua_State* L) {  // (name) -> does this function of vh take functions, or tables that may hold some
    const char* const name = textArg(L, 1);
    for (const ApiChapter& chapter : apiChapters())
        for (size_t i = 0; i < chapter.count; ++i)
            if (!strcmp(chapter.first[i].name, name)) return giveValue(L, strstr(chapter.first[i].takes, "fn") || strchr(chapter.first[i].takes, '{')), 1;
    return giveValue(L, false), 1;
}

const char kBundle[] = R"(
local vh, H = ...
local real = vh
local one                                   -- a mod has one bundle

-- Everything a part hands over does nothing once the part is off, and an error in it stays with the part.
local function guarded(run, fn)
  return function(...)
    if run.alive then return run.call(fn, ...) end
  end
end
local function guardIn(run, v, deep)
  if type(v) == 'function' then return guarded(run, v) end
  if type(v) ~= 'table' or deep == 0 or getmetatable(v) ~= nil then return v end
  local out = {}
  for k, x in pairs(v) do out[k] = guardIn(run, x, deep - 1) end
  return out
end

function vh.bundle(spec)
  if type(spec) ~= 'table' then H.wrong('a table with the parts', spec) end
  if one then H.wrong('a mod has one bundle') end
  local PARTS, byId, area = {}, {}, nil
  for n, p in ipairs(spec) do
    if type(p) ~= 'table' then H.wrong('entry ' .. n .. ' is a table', p) end
    if p.id == nil then
      if type(p.area) ~= 'string' then H.wrong('entry ' .. n .. ' has an id, or it is a heading {area = "..."}', p.area) end
      area = p.area
    else
      if type(p.id) ~= 'string' or not p.id:find('^[%w_%-]+$') or #p.id > 60 then H.wrong('id of entry ' .. n .. ' is the name of a folder in parts', p.id) end
      if byId[p.id] then H.wrong('two parts have the id "' .. p.id .. '"') end
      if type(p.name) ~= 'string' then H.wrong('name of "' .. p.id .. '" is a text', p.name) end
      local part = {id = p.id, name = p.name, about = p.about, on = p.on == true, area = area or 'Parts'}
      if H.file('parts/' .. p.id .. '/main.lua') then PARTS[#PARTS + 1] = part byId[p.id] = part
      else real.log('parts/' .. p.id .. '/main.lua is not there: the part is left out') end
    end
  end
  one = true
  local title = spec.title or real.mod.name
  local main = real.page(title)
  local running, partPages = {}, {}             -- id -> its run; id -> {{page, title}}, kept over a restart
  -- Two parts may want the same key or call a meter the same: neither takes it from the other (2026-12-26). A key calls every part that
  -- has it; a meter id that another part shows gets a number behind it for the host, which keeps one meter for an id.
  local keyFns, keyNames, meterOf = {}, {}, {}  -- key code -> {part id -> function}; -> its name; meter id as the host has it -> the part that shows it
  local function keyGone(code, id)
    local list = keyFns[code]
    if not list then return end
    list[id] = nil
    if next(list) == nil then keyFns[code] = nil pcall(real.hotkey, keyNames[code], nil) end
  end
  local start, stop, rebuild, switchPart
  if spec.changed ~= nil and type(spec.changed) ~= 'function' then H.wrong('changed is a function', spec.changed) end

  local function trouble(run, err)          -- three within a minute stop the part, an endless loop or an error behind a wait does at once
    local text, now = tostring(err), real.ticks()
    if text:find('the player has not allowed', 1, true) then
      if not run.told[text] then run.told[text] = true real.log(run.part.id .. ': ' .. text) end
      return
    end
    local list = run.errors
    list[#list + 1] = now
    while now - list[1] > 60000 do table.remove(list, 1) end
    run.failed = run.failed + 1
    if run.failed <= 10 then real.log(run.part.id .. ': error: ' .. text) end
    local endless = text:find('too much work in one go', 1, true) ~= nil
    if #list < 3 and not endless and not run.waited[coroutine.running()] or not run.alive then return end
    stop(run.part, 'errors', 'error')
    real.notify(title .. ': ' .. run.part.name .. ' stopped after errors, the other parts go on. Details in the log')
    rebuild()
  end

  local function vhFor(part, run)
    local pre, own = part.id .. '.', {}
    local function mine(list, id) if id ~= nil then list[id] = true end return id end
    local function timer(name) return function(ms, fn) return mine(run.timers, real[name](ms, type(fn) == 'function' and guarded(run, fn) or fn)) end end
    own.every = timer('every')
    function own.after(ms, fn)                 -- one that has fired is forgotten: the list of a part that goes on for hours only grew
      if type(fn) ~= 'function' then return real.after(ms, fn) end
      local id
      id = real.after(ms, guarded(run, function(...) run.timers[id] = nil return fn(...) end))
      return mine(run.timers, id)
    end
    function own.cancel(id) if id ~= nil then run.timers[id] = nil end return real.cancel(id) end
    function own.cancel_all() local n = 0 for id in pairs(run.timers) do if real.cancel(id) then n = n + 1 end end run.timers = {} return n end
    function own.wait(ms) real.wait(ms) run.waited[coroutine.running()] = true end
    function own.on(name, fn) return mine(run.events, real.on(name, type(fn) == 'function' and guarded(run, fn) or fn)) end
    function own.hotkey(key, fn)
      local code = type(key) == 'string' and real.key_code(key)
      if not code or (fn ~= nil and type(fn) ~= 'function') then return real.hotkey(key, fn) end   -- the host says what is wrong with it
      if fn == nil then run.hotkeys[code] = nil return keyGone(code, part.id) end
      local list = keyFns[code]
      if not list then
        list = {}
        keyFns[code], keyNames[code] = list, key
        real.hotkey(key, function(...)
          local now = {}
          for _, f in pairs(list) do now[#now + 1] = f end
          for _, f in ipairs(now) do f(...) end
        end)
      end
      list[part.id], run.hotkeys[code] = guarded(run, fn), true
    end
    function own.on_frame(fn) if type(fn) ~= 'function' then return real.on_frame(fn) end run.frames[#run.frames + 1] = fn end
    function own.on_stop(fn) if type(fn) ~= 'function' then return real.on_stop(fn) end run.stops[#run.stops + 1] = fn end
    function own.on_talk(fn) run.talker = guardIn(run, fn) end
    function own.dim(amount, ...) run.dark = (tonumber(amount) or 0) > 0 return real.dim(amount, ...) end
    function own.meter(id, ...)
      if type(id) ~= 'string' then return real.meter(id, ...) end
      local at = run.meterIds[id]
      if not at then
        at = id
        local n = 1
        while meterOf[at] and meterOf[at] ~= part.id do n = n + 1 at = id:sub(1, 22 - #tostring(n)) .. '~' .. n end
      end
      local ok = real.meter(at, ...)
      if (...) == nil then
        run.meterIds[id], run.meters[at] = nil, nil
        if meterOf[at] == part.id then meterOf[at] = nil end
      elseif ok then run.meterIds[id], run.meters[at], meterOf[at] = at, true, part.id end
      return ok
    end
    function own.marker_add(...) return mine(run.marks, real.marker_add(...)) end
    function own.marker_add_for(...) return mine(run.marks, real.marker_add_for(...)) end
    function own.marker_remove(id) if id ~= nil then run.marks[id] = nil end return real.marker_remove(id) end
    function own.map_places(key, list) run.places[key] = true return real.map_places(pre .. tostring(key), list) end
    function own.task_line(id, line) run.tasks[id] = line ~= nil or nil return real.task_line(pre .. tostring(id), line) end
    for _, name in ipairs({'talk', 'call', 'decide', 'prompt', 'phone_call'}) do
      own[name] = function(q) return mine(run.panels, real[name](guardIn(run, q, 3))) end
    end
    function own.note_close(id) if id ~= nil then run.panels[id] = nil end return real.note_close(id) end
    function own.phone_app(app)
      if type(app) ~= 'table' or type(app.view) ~= 'function' then return real.phone_app(app) end
      local a, view = {}, app.view
      for k, v in pairs(app) do a[k] = v end
      a.id, a.view = pre .. tostring(app.id), guarded(run, function(path) return guardIn(run, view(path), 3) end)
      run.phone[a.id] = true
      return real.phone_app(a)
    end
    function own.phone_remove(id) run.phone[pre .. id] = nil return real.phone_remove(pre .. id) end
    function own.phone_badge(id, n) return real.phone_badge(pre .. id, n) end
    function own.phone_open(id, path) return real.phone_open(pre .. id, path) end
    function own.read_file(name) return real.read_file('parts/' .. part.id .. '/' .. tostring(name)) end
    local store = {}
    function store.get(key, default) return real.store.get(pre .. tostring(key), default) end
    function store.set(key, ...) return real.store.set(pre .. tostring(key), ...) end
    function store.delete(key) return real.store.delete(pre .. tostring(key)) end
    function store.keys()
      local out = {}
      for _, k in ipairs(real.store.keys()) do if k:sub(1, #pre) == pre then out[#out + 1] = k:sub(#pre + 1) end end
      return out
    end
    function store.clear() for _, k in ipairs(store.keys()) do store.delete(k) end end
    own.store = store
    -- What the parts of a bundle know of each other. A single mod has no vh.part, and so sees that it stands alone.
    own.part = {id = part.id, bundle = real.mod.folder, running = function(id) return running[id] ~= nil end, switch = switchPart}
    local used = 0
    local function newPage(text)
      used = used + 1
      local slot = partPages[part.id][used]
      if slot then slot.page:clear() slot.page:title(text) slot.title = text
      else slot = {page = real.page(text), title = text} partPages[part.id][used] = slot end
      return slot
    end
    function own.page(text)
      local slot = newPage(text)
      local rp = slot.page
      local proxy = {}
      slot.proxy = proxy
      return setmetatable(proxy, {__index = function(_, name)
        local fn = rp[name]
        if type(fn) ~= 'function' then return fn end
        return function(_, ...)
          local t = table.pack(...)
          if name == 'key' or name == 'settings' then       -- both keep by their id: the part's name goes in front
            if name == 'key' then t[1] = pre .. tostring(t[1]) t[4] = guardIn(run, t[4]) return rp:key(table.unpack(t, 1, t.n)) end
            local list, changed = {}, t[2]
            for i, d in ipairs(type(t[1]) == 'table' and t[1] or {}) do
              list[i] = guardIn(run, d, 1)
              if type(d) == 'table' and d.id ~= nil then list[i].id = pre .. d.id end
            end
            local values = rp:settings(list, changed and guarded(run, function(id, v) return changed(id:sub(#pre + 1), v) end))
            return setmetatable({}, {__index = function(_, id) return values[pre .. id] end, __newindex = function(_, id, v) values[pre .. id] = v end,
                                     __pairs = function() local o = {} for id, v in pairs(values) do o[id:sub(#pre + 1)] = v end return next, o, nil end})
          end
          for i = 1, t.n do
            for _, other in ipairs(partPages[part.id]) do if t[i] == other.proxy then t[i] = other.page end end
            t[i] = guardIn(run, t[i], 2)
          end
          if name == 'title' then slot.title = t[1] end
          return fn(rp, table.unpack(t, 1, t.n))
        end
      end})
    end
    function own.settings(q)
      local cfg, page, over = H.settings({pre = pre, page = function(text) return newPage(text).page end, guard = function(fn) return guarded(run, fn) end,
                                          ask_text = function(a, b, fn) return real.ask_text(a, b, guarded(run, fn)) end}, q)
      run.stops[#run.stops + 1] = over
      return cfg, page
    end
    -- All others, those of later versions too: what is a function in their arguments is guarded.
    setmetatable(own, {__index = function(_, name)
      local fn = real[name]
      if type(fn) ~= 'function' or not H.calls(name) then return fn end
      return function(...)
        local t = table.pack(...)
        for i = 1, t.n do t[i] = guardIn(run, t[i], 3) end
        return fn(table.unpack(t, 1, t.n))
      end
    end})
    return own
  end

  function start(part)
    if running[part.id] then return true end
    local run = {part = part, alive = true, timers = {}, events = {}, hotkeys = {}, frames = {}, stops = {}, meters = {}, meterIds = {}, marks = {}, places = {}, tasks = {}, panels = {}, phone = {}, errors = {}, told = {},
                 failed = 0, waited = setmetatable({}, {__mode = 'k'})}
    local function done(ok, ...) if ok then return ... end trouble(run, (...)) end
    function run.call(fn, ...) return done(pcall(fn, ...)) end
    partPages[part.id] = partPages[part.id] or {}
    local own = vhFor(part, run)
    local chunk, err = load(H.file('parts/' .. part.id .. '/main.lua') or 'error("its main.lua is not there", 0)', '=' .. part.id, 't', setmetatable({vh = own, vinco = own}, {__index = _G}))
    running[part.id] = run
    local ok = chunk ~= nil
    if ok then ok, err = pcall(chunk) end
    if not ok then
      real.log(part.id .. ' did not start: ' .. tostring(err))
      stop(part, 'an error at the start', 'error')
      return false, tostring(err)
    end
    real.log(part.id .. ' on')
    return true
  end
  function stop(part, why, word)             -- word: what its vh.on_stop is told; "off" when the part alone is switched off
    local run = running[part.id]
    if not run then return end
    for _, fn in ipairs(run.stops) do
      local ok, err = pcall(fn, word or 'off')
      if not ok then real.log(part.id .. ': its vh.on_stop failed: ' .. tostring(err)) end
    end
    run.alive = false
    if run.dark then real.dim(0, 300) end
    for id in pairs(run.timers) do real.cancel(id) end
    for id in pairs(run.events) do real.off(id) end
    for code in pairs(run.hotkeys) do keyGone(code, part.id) end
    for at in pairs(run.meters) do
      real.meter(at)
      if meterOf[at] == part.id then meterOf[at] = nil end
    end
    for id in pairs(run.marks) do pcall(real.marker_remove, id) end
    for key in pairs(run.places) do real.map_places(part.id .. '.' .. tostring(key), nil) end
    for id in pairs(run.tasks) do real.task_line(part.id .. '.' .. tostring(id), nil) end
    for id in pairs(run.panels) do pcall(real.note_close, id) end
    for id in pairs(run.phone) do real.phone_remove(id) end
    for _, slot in ipairs(partPages[part.id]) do slot.page:clear() slot.page:info(vh.translate('This part is switched off.')) end
    running[part.id] = nil
    real.log(part.id .. ' off' .. (why and ' (' .. why .. ')' or ''))
  end

  local function name(part) return 'on:' .. part.id end
  local function wanted(part) local on = H.stored(name(part)) if on == nil then return part.on end return on == true end
  local function choose(part, on)           -- the player's choice, or that of another part; false when it did not start
    local good, why = true, nil
    if on then good, why = start(part) else stop(part) end
    H.stored(name(part), on and good, true)
    if not good then real.notify(title .. ': ' .. part.name .. ' did not start (' .. why:sub(1, 120) .. ')') end
    if spec.changed then spec.changed(part.id, on and good) end
    return good
  end
  function switchPart(id, on)               -- a moment later: the page is built anew, and not under the feet of whoever asks
    local part = byId[id]
    if not part then return false end
    on = on ~= false
    real.after(100, function() if (running[id] ~= nil) ~= on then choose(part, on) rebuild() end end)
    return true
  end
  function rebuild()
    main:clear()
    if spec.top then spec.top(main) end
    local at
    for _, part in ipairs(PARTS) do
      if part.area ~= at then at = part.area main:section(at) end
      H.part(main, main:toggle(part.name, running[part.id] ~= nil, function(on) choose(part, on) rebuild() end), part.id)
      if part.about then main:help(part.about) end
      if running[part.id] then for _, slot in ipairs(partPages[part.id]) do main:link('Settings: ' .. slot.title, slot.page) end end
    end
  end
  function H.parts()                        -- a profile was put in place
    for _, part in ipairs(PARTS) do if wanted(part) then start(part) else stop(part, 'profile') end end
    rebuild()
  end

  real.on_frame(function()
    for _, part in ipairs(PARTS) do
      local run = running[part.id]
      for i = 1, run and #run.frames or 0 do if run.alive then run.call(run.frames[i]) end end
    end
  end)
  real.on_talk(function(ped)
    for _, part in ipairs(PARTS) do
      local run = running[part.id]
      if run and run.talker and run.talker(ped) then return true end
    end
  end)
  real.on_stop(function(word) for _, part in ipairs(PARTS) do stop(part, nil, word) end end)   -- the whole mod ends: the host's reason
  for _, part in ipairs(PARTS) do if wanted(part) then start(part) end end
  rebuild()
  return {running = function(id) return running[id] ~= nil end, switch = switchPart, page = main}
end
)";

const ApiEntry entries[2] = {
    {"settings", nullptr, nullptr, "{settings, [title], [changed]}", "table id -> value, page"},
    {"bundle", nullptr, nullptr, "{parts, [title], [top], [changed]}", "{running, switch, page}"},
};

}  // namespace

ApiChapter settingsApi() { return {"Settings and bundles", entries, std::size(entries)}; }

void bindSettings(lua_State* L) {
    lua_newtable(L);
    const int helpers = lua_gettop(L);
    const auto give = [L, helpers](const ApiEntry& entry, std::initializer_list<luaL_Reg> list) {
        for (const luaL_Reg& one : list) lua_pushlightuserdata(L, const_cast<ApiEntry*>(&entry)), lua_pushcclosure(L, one.func, 1), lua_setfield(L, helpers, one.name);
    };
    const auto run = [L, helpers](const char* text, size_t length) {  // "=vh": an error names the line of the mod, not one in here (values.cpp)
        if (luaL_loadbufferx(L, text, length, "=vh", "t") != LUA_OK) lua_error(L);
        lua_pushvalue(L, 1), lua_pushvalue(L, helpers);
        lua_call(L, 2, 0);
    };
    give(entries[0], {{"text", settingsText}, {"aside", settingsAside}, {"keep", settingsKeep}, {"fault", settingsFault}, {"shape", settingsShape}, {"nearest", settingsNearest},
                      {"mark", settingsMark}, {"key", settingsKey}, {"press", settingsPress}, {"apply", settingsApply}, {"code", settingsCode}});
    run(kSettings, sizeof kSettings - 1);
    give(entries[1], {{"wrong", settingsFault}, {"file", partFile}, {"part", partRow}, {"calls", partCalls}});
    run(kBundle, sizeof kBundle - 1);
    lua_settop(L, helpers - 1);
}

bool settingsWrite(ModState& m, bool last) {
    Settings& s = m.settings;
    s.due = 0;
    if (!s.changed || s.closed) return true;
    Host::Inside& in = m.host.inside();
    bool good = writeWhole(fileOf(m), s.text);
    for (int again = 0; last && !good && again < 3; ++again) Sleep(10), good = writeWhole(fileOf(m), s.text);
    const uint64_t now = in.goodbye ? s.written : in.game.ticks();
    s.written = now;
    if (good) return s.fails = 0, s.changed = false, true;
    if (!in.goodbye && (last || !s.fails)) {
        const std::string text = "Lua " + m.mod.folder + ": settings.json could not be written" + (last ? ", the last changes are lost" : ", it is tried again");
        remember(m.mod, text), in.game.log(text);
    }
    s.failed(now);
    return false;
}

}  // namespace lh
