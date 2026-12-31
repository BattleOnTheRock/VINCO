-- A stand-in for the mod host, for tests/mod_sim_test.py: natives answer by their signature in menu/luanatives.h (and
-- refuse a wrong number or kind of arguments, as the host does), a small world (a player, a car, a clock, people in
-- a fight), timers, events between parts and pages whose rows can be pressed. Names of vh functions are not checked
-- here: tests/mod_lint_test.py does that.
local ROOT = arg[1]
local SIG = dofile(arg[3])
local W = {now = 100000, ped = {kind = "ped", id = "player"}, car = nil, speed = 0, health = 200, maxHealth = 200, rain = 0, aiming = false,
           sprint = false, enemies = {}, cops = {}, counters = {}, limit = 22.4, engine = 1.0, shaking = false, wanted = 0, running = {}, logs = 0, errors = 0, lines = {}, unread = {}}
local unknown = {}
local function typed(sig)
  local r = sig:sub(1, 1)
  if r == "v" then return nil elseif r == "b" then return false elseif r == "i" or r == "h" then return 0 elseif r == "f" then return 0.0
  elseif r == "V" then return {x = 0.0, y = 0.0, z = 0.0} else return nil end
end
local OVER = {
  ["PLAYER::PLAYER_PED_ID"] = function() return W.ped end,
  ["PLAYER::GET_PLAYER_INDEX"] = function() return 0 end,
  ["PED::GET_VEHICLE_PED_IS_USING"] = function() return W.car end,
  ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function() return W.ped end,
  ["ENTITY::GET_ENTITY_SPEED"] = function() return W.speed end,
  ["ENTITY::GET_ENTITY_HEALTH"] = function(e) return e == W.ped and W.health or 150 end,
  ["ENTITY::GET_ENTITY_MAX_HEALTH"] = function(e) return e == W.ped and W.maxHealth or 200 end,
  ["ENTITY::SET_ENTITY_HEALTH"] = function(e, v) if e == W.ped then W.health = v end end,
  ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return not (type(e) == "table" and e.gone) end,
  ["ENTITY::IS_ENTITY_DEAD"] = function(e) return type(e) == "table" and e.dead == true end,
  ["PED::GET_CURRENT_TARGET_FOR_PED"] = function() return W.target end,
  ["ENTITY::GET_ENTITY_COORDS"] = function() return {x = 10.0, y = 20.0, z = 5.0} end,
  ["ENTITY::GET_ENTITY_HEADING"] = function() return math.rad((W.now / 100) % 360) end,
  ["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY"] = function() return true end,
  ["MISC::GET_RAIN_LEVEL"] = function() return W.rain end,
  ["CLOCK::GET_CLOCK_HOURS"] = function() return 13 end,
  ["CLOCK::GET_CLOCK_YEAR"] = function() return 2026 end,        -- a real date: mods count in days since a fixed one
  ["CLOCK::GET_CLOCK_MONTH"] = function() return 5 end,
  ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return 12 end,
  ["PLAYER::IS_PLAYER_FREE_AIMING"] = function() return W.aiming end,
  ["TASK::IS_PED_SPRINTING"] = function() return W.sprint end,
  ["PED::IS_PED_IN_COMBAT"] = function() return true end,
  ["PED::GET_PED_ACCURACY"] = function() return 40 end,
  ["PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D"] = function() return 1.0 end,
  ["PED::_0x28911C5889C05756"] = function() return 1.0 end,
  ["PED::_GET_ACCURACY_AGAINST_LOCAL_PLAYER_MODIFIER"] = function() return 1.0 end,
  ["_UNNAMED::_0xF5F81D30CBD8EC18"] = function() return 1.0 end,
  ["_UNNAMED::_0x0E2EAF351DD42328"] = function() return W.limit end,
  ["VEHICLE::GET_VEHICLE_ENGINE_HEALTH"] = function() return W.engine end,
  ["VEHICLE::SET_VEHICLE_ENGINE_HEALTH"] = function(_, v) W.engine = v end,
  ["VEHICLE::GET_VEHICLE_BODY_HEALTH"] = function() return 0.97 end,
  ["CAM::IS_GAMEPLAY_CAM_SHAKING"] = function() return W.shaking end,
  ["CAM::SHAKE_GAMEPLAY_CAM"] = function() W.shaking = true end,
  ["CAM::STOP_GAMEPLAY_CAM_SHAKING"] = function() W.shaking = false end,
  ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return W.wanted end,
  ["PED::_0x4C68AA237855126A"] = function() return 0.1 end,
  ["PED::_0xE9FD50E9639E69CC"] = function() return 0.6 end,
  ["MISC::_0x40221393C9671267"] = function() return true end,
}
local function native(name, ...)
  local sig = SIG[name]
  if not sig then unknown[name] = true; error("native not in the table: " .. tostring(name), 2) end
  local want = #sig - 1
  if select("#", ...) ~= want then error(string.format("native %s takes %d arguments (%s), got %d", name, want, sig, select("#", ...)), 2) end
  for i = 1, want do                                  -- the kinds the real host checks
    local k, a = sig:sub(i + 1, i + 1), (select(i, ...))
    if k == "f" and type(a) ~= "number" then error(string.format("native %s: argument %d must be a number, got %s", name, i, type(a)), 2) end
    if (k == "i" or k == "h") and math.type(a) ~= "integer" then error(string.format("native %s: argument %d must be an integer, got %s (%s)", name, i, math.type(a) or type(a), tostring(a)), 2) end
    if k == "b" and type(a) ~= "boolean" and math.type(a) ~= "integer" then error(string.format("native %s: argument %d must be a boolean, got %s", name, i, type(a)), 2) end
    if k == "E" and a ~= nil and type(a) ~= "table" then error(string.format("native %s: argument %d must be an entity, got %s", name, i, type(a)), 2) end
  end
  if W.counters[name] then return W.counters[name]() end
  if OVER[name] then return OVER[name](...) end
  return typed(sig)
end
local bus, stores = {}, {}
local function newVh(id)
  local frames, timers, stops, pages = {}, {}, {}, {}
  local store = stores[id] or {}
  stores[id] = store
  local function mkpage(title)
    local p = {title = title, rows = {}}
    local function add(kind) return function(self, label, ...) self.rows[#self.rows + 1] = {kind = kind, label = label, args = {...}} end end
    p.clear = function(self) self.rows = {} end
    p.set = function() end
    p.no_profile = function() end
    p.settings = function(self, list, changed)       -- the values by id, as the host returns them
      local t = {}
      for _, e in ipairs(list) do if e.id then t[e.id] = e.default end end
      return t
    end
    p.section, p.help, p.info = add("section"), add("help"), add("info")
    p.status, p.choice, p.toggle, p.slider, p.action, p.key = add("status"), add("choice"), add("toggle"), add("slider"), add("action"), add("key")
    return setmetatable(p, {__index = function(t, k) local f = add(k); rawset(t, k, f); return f end})   -- settings, widget, ...: kept as rows
  end
  local vh = {}
  vh.page = function(title) pages[#pages + 1] = mkpage(title); return pages[#pages] end
  vh.native = native
  vh.store = {get = function(k, d) local v = store[k]; if v == nil then return d end; return v end, set = function(k, v) store[k] = v end, delete = function(k) store[k] = nil end}
  vh.ticks = function() return W.now end
  vh.on_frame = function(f) frames[#frames + 1] = f end
  vh.every = function(ms, f) local t = {ms = ms, f = f, at = W.now + ms, rep = true}; timers[#timers + 1] = t; return t end
  local waits = {}                                     -- what a timer started and vh.wait holds back, each with its hour
  local function go(c)
    local ok, ms = coroutine.resume(c)
    if not ok then error(debug.traceback(c, tostring(ms)), 0) end
    if coroutine.status(c) ~= "dead" then waits[#waits + 1] = {c = c, at = W.now + (tonumber(ms) or 0)} end
  end
  vh.wait = function(ms) if coroutine.isyieldable() then coroutine.yield(ms) else W.now = W.now + (ms or 0) end end
  vh.after = function(ms, f) local t = {ms = ms, f = f, at = W.now + ms}; timers[#timers + 1] = t; return t end
  vh.cancel = function(t) if t then t.dead = true end end
  vh.on = function(name, f) bus[#bus + 1] = {name = name, f = f}; return #bus end
  vh.off = function() end
  local function life() local on = {} for k, v in pairs(W.running) do on[k] = v end for _, h in ipairs(bus) do if h.name == "better_state" then h.f("better_state", {from = "better-life", on = on}) end end end
  local toldAt                                         -- Better Life says every few seconds what runs, and takes a wish for a part
  vh.emit = function(name, v) if name == "better_switch" then W.running[v.id] = v.on or nil life() return true end for _, h in ipairs(bus) do if h.name == name or h.name == "*" then h.f(name, v) end end; return true end
  vh.on_stop = function(f) stops[#stops + 1] = f end
  vh.log = function(t) assert(type(t) == "string", "vh.log wants text"); W.logs = W.logs + 1; W.lines[#W.lines + 1] = t; if os.getenv("SIM_LOG") then print("    log  " .. t) end end
  vh.notify = function(t) assert(type(t) == "string", "vh.notify wants text"); W.lines[#W.lines + 1] = "note " .. t; if os.getenv("SIM_LOG") then print("    note " .. t) end end
  vh.has = function(n) return n ~= "hud.tip" end
  local panels = {}
  dofile(arg[2] .. "/../panels_stub.lua")(vh, panels)
  vh.draw_rect = function(x, y, w, h, c) assert(math.type(c) == "integer", "colour must be an integer") end
  vh.draw_text = function(t, x, y, s, c, a) assert(type(t) == "string" and math.type(c) == "integer") end
  vh.meter = function() end
  vh.units = function() return "metric" end
  vh.joaat = dofile(arg[2] .. "/name_hash.lua")
  vh.nearby_people = function() local r = {}; for _, e in ipairs(W.enemies) do r[#r + 1] = e end; for _, e in ipairs(W.cops) do r[#r + 1] = e end; return r end
  vh.nearby_vehicles = function() return {} end
  vh.model_key = function(e) return e and e.model or 1234 end
  vh.model_name = function(k) return k == 777 and "s_m_y_police_01" or "banshee" end
  vh.road_near = function(p) if W.lane then return {x = p.x, y = p.y, z = p.z}, W.lane end return {x = p.x + 30, y = p.y, z = p.z} end
  vh.street = function(p) assert(p.x and p.y and p.z, "vh.street wants a position"); return "Shore Dr", nil, "Ocean Beach", "Vice Beach" end
  vh.cash_take = function(n) return true end
  vh.dim = function() end
  vh.hud = {tip = function() end}
  vh.mission = function() return false end
  vh.better = {running = function(i) return W.running[i] == true end, level = function(i) return W.levels and W.levels[i] or nil end,
               switch = function(i, on) W.running[i] = on or nil end}
  vh.paused = function() return W.paused == true end
  vh.translate = function(t) return t end
  vh.json = {encode = function(v) return tostring(v) end, decode = function() return nil end}
  setmetatable(vh, {__index = function(t, k) local f = function() return nil end; rawset(t, k, f); return f end})   -- the names are checked by mod_lint
  local self = {vh = vh, id = id, panels = panels}
  function self.frame()
    if not toldAt or W.now >= toldAt or W.now < toldAt - 5000 then toldAt = W.now + 5000 life() end
    for _, f in ipairs(frames) do f() end
    for _, t in ipairs(timers) do
      if not t.dead and W.now >= t.at then
        if t.rep then t.at = W.now + t.ms else t.dead = true end
        go(coroutine.create(t.f))
      end
    end
    local held = waits
    waits = {}
    for _, w in ipairs(held) do if W.now >= w.at then go(w.c) else waits[#waits + 1] = w end end
  end
  function self.page()                                 -- all pages of the mod as one: its first page's title, the rows of every page
    if not pages[1] then return nil end
    local all = {title = pages[1].title, rows = {}}
    for _, p in ipairs(pages) do for _, r in ipairs(p.rows) do all.rows[#all.rows + 1] = r end end
    return all
  end
  function self.stop() waits = {} for _, f in ipairs(stops) do f() end end
  return self
end
local function load_part(id, path)
  local h = newVh(id)
  local f = assert(io.open(ROOT .. "/" .. path, "rb")); local src = f:read("a"); f:close()
  h.vh.read_file = function(name)                     -- a second script of its own folder (arrest.lua)
    if W.unread[name] then return nil, W.unread[name] ~= true and W.unread[name] or nil end    -- true: not there; a text: why not
    local r = io.open(ROOT .. "/" .. path:gsub("[^/]+$", "") .. name, "rb")
    if not r then return nil end
    local text = r:read("a"); r:close(); return text
  end
  local env = setmetatable({vh = h.vh}, {__index = _G})
  local chunk = assert(load(src, "@" .. path, "t", env))
  chunk()
  return h
end
local function run(h, seconds, step, each)
  for i = 1, math.floor(seconds * 1000 / step) do
    W.now = W.now + step
    if each then each(i * step) end
    h.frame()
  end
end
local function poke(h, what)                           -- read every status, and press, flip or pick what the scenario names
  local p = h.page()
  for _, r in ipairs(p.rows) do
    if r.kind == "status" then local v = r.args[1](); assert(type(v) == "string" or type(v) == "number", "status '" .. r.label .. "' gave " .. type(v)) end
    if r.kind == "choice" then assert(math.type(r.args[2]) == "integer" and r.args[2] >= 1 and r.args[2] <= #r.args[1], "shown choice out of range: " .. r.label) end
    if r.kind ~= "section" and r.kind ~= "key" then assert(type(r.label) == "string", r.kind .. " without a label") end
  end
  if not what then return end
  local done = false
  for _, r in ipairs(p.rows) do
    if r.label == what.label and r.kind ~= "status" and r.kind ~= "section" and r.kind ~= "help" and r.kind ~= "info" then
      done = true
      if r.kind == "action" then r.args[1]()
      elseif r.kind == "toggle" then r.args[2](what.value)
      elseif r.kind == "choice" then r.args[3](what.value)
      elseif r.kind == "slider" then r.args[5](what.value)
      elseif r.kind == "key" then r.args[3]() end
      break
    end
  end
  assert(done, "no row '" .. what.label .. "' on page " .. p.title)
end
local function everything(h)                           -- every action, key and choice value, every toggle both ways
  local labels = {}
  for _, r in ipairs(h.page().rows) do
    if r.kind == "action" or r.kind == "toggle" or r.kind == "choice" or r.kind == "key" or r.kind == "slider" then
      labels[#labels + 1] = {r.label, r.kind, r.kind == "choice" and #r.args[1] or 0, r.kind == "slider" and {r.args[1], r.args[2]} or nil}
    end
  end
  local function there(label) for _, r in ipairs(h.page().rows) do if r.label == label and r.kind ~= "help" and r.kind ~= "info" then return true end end end
  for _, l in ipairs(labels) do
    if not there(l[1]) then                             -- a row before it built the page anew, without this one
    elseif l[2] == "toggle" then poke(h, {label = l[1], value = true}); run(h, 1, 100); poke(h, {label = l[1], value = false}); run(h, 1, 100); poke(h, {label = l[1], value = true})
    elseif l[2] == "choice" then for v = 1, l[3] do if there(l[1]) then poke(h, {label = l[1], value = v}); run(h, 0.5, 100) end end
    elseif l[2] == "slider" then poke(h, {label = l[1], value = l[4][1]}); poke(h, {label = l[1], value = l[4][2]})
    else poke(h, {label = l[1]}); run(h, 0.5, 100) end
  end
end
return {W = W, load = load_part, run = run, poke = poke, everything = everything, stores = stores, bus = bus}
