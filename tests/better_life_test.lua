-- Better Life outside the game: the loader and its parts against a stand-in "vh" (plain Lua 5.4).
-- Run: runner.exe tests/better_life_test.lua <folder of the mod>
local folder = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end

local function newHost(opts)
  local h = {store = {}, timers = {}, nextId = 0, frames = {}, pages = {}, hotkeys = {}, meters = {}, rows = {}, rowCalls = {},
             stops = {}, logs = {}, drawn = 0, events = {}}
  for k, v in pairs(opts.rows or {}) do h.rows[k] = v end
  local vh = {}
  h.vh = vh
  vh.log = function(...) h.logs[#h.logs + 1] = table.concat({...}, " ") end
  vh.notify = function(t) h.logs[#h.logs + 1] = "notify: " .. t end
  vh.ticks = function() return h.now or 1000 end
  -- vh.json as far as a part needs it here: a text that is the same for the same value (Match day keys its table with it).
  local function text(v)
    if type(v) ~= "table" then return type(v) == "string" and string.format("%q", v) or tostring(v) end
    local keys, out = {}, {}
    for k in pairs(v) do keys[#keys + 1] = k end
    table.sort(keys, function(a, b) return tostring(a) < tostring(b) end)
    for _, k in ipairs(keys) do out[#out + 1] = tostring(k) .. ":" .. text(v[k]) end
    return "{" .. table.concat(out, ",") .. "}"
  end
  vh.json = {encode = text, decode = function() return nil, "not in this test" end}
  vh.game_time = vh.ticks
  vh.joaat = dofile(arg[0]:match("^.*[/\\]") .. "modsim/name_hash.lua")
  vh.read_file = function(name)
    local f = io.open(folder .. "/" .. name, "rb")
    if not f then return nil end
    local t = f:read("a"); f:close(); return t
  end
  vh.store = {
    get = function(k, d) local v = h.store[k]; if v == nil then return d end return v end,
    set = function(k, v) h.store[k] = v end,
    delete = function(k) h.store[k] = nil end,
    keys = function() local o = {}; for k in pairs(h.store) do o[#o + 1] = k end; return o end,
    clear = function() h.store = {} end,
  }
  local function timer(ms, fn, every) h.nextId = h.nextId + 1; h.timers[h.nextId] = {fn = fn, every = every}; return h.nextId end
  vh.every = function(ms, fn) return timer(ms, fn, true) end
  vh.after = function(ms, fn) return timer(ms, fn, false) end
  vh.cancel = function(id) local was = h.timers[id] ~= nil; h.timers[id] = nil; return was end
  vh.wait = function() end
  vh.on = function(name, fn) h.nextId = h.nextId + 1; h.events[h.nextId] = fn; return h.nextId end
  vh.off = function(id) h.events[id] = nil end
  vh.emit = function() return true end
  vh.on_frame = function(fn) h.frames[#h.frames + 1] = fn end
  vh.on_stop = function(fn) h.stops[#h.stops + 1] = fn end
  vh.hotkey = function(key, fn) h.hotkeys[key] = fn end
  local codes, codeN = {}, 0
  vh.key_code = function(k) if not codes[k] then codeN = codeN + 1; codes[k] = codeN end return codes[k] end
  vh.key_down = function() return false end
  vh.native = function(name) if name == "PLAYER::PLAYER_PED_ID" then return 7 end if name == "ENTITY::GET_ENTITY_COORDS" then return {x = 0, y = 0, z = 0} end if name:find("IS_") then return false end return 0 end
  vh.model_name = function() return "car" end
  vh.model_key = function() return 0x1234 end
  vh.units = function() return "metric" end
  vh.gps_route = function() return nil end
  vh.world_to_screen = function() return nil end
  vh.cash = function() return 1000 end
  vh.cash_take = function() return true end
  vh.cash_add = function() return true end
  vh.session = function() return 1 end
  vh.weapon = function() return 0 end
  vh.nearby_people = function() return {} end
  vh.nearby_vehicles = function() return {} end
  vh.mod = {folder = folder, name = "Better Life", version = "0.1.0", author = "test"}
  vh.version = function() return "0.12.0" end
  vh.hud = {hint = function() end, tip = function() end, toast = function() end, clear = function() end}
  vh.guide = function() end
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, h)
  if opts.draw then
    vh.draw_text = function() h.drawn = h.drawn + 1 end
    vh.draw_rect = function() h.drawn = h.drawn + 1 end
    vh.draw_arrow = function() h.drawn = h.drawn + 1 end
  end
  if opts.meter then vh.meter = function(id, label) h.meters[id] = label end end
  if opts.hosted then
    vh.row_state = function(tab, row) local v = h.rows[tab .. "|" .. row]; if v == nil then return nil, "no such row" end return true, v end
    vh.row = function(tab, row, value)
      local k = tab .. "|" .. row
      if h.rows[k] == nil then return nil, "no such row" end
      h.rows[k] = value; h.rowCalls[#h.rowCalls + 1] = k; return true, value
    end
    h.look = {size = 100, opacity = 100, design = 1}
    vh.widget_look = function(_, t)
      for k, v in pairs(t or {}) do h.look[k] = v end
      return {size = h.look.size, opacity = h.look.opacity, design = h.look.design}
    end
  end
  vh.has = function(path)
    local t = vh
    for part in path:gmatch("[^.]+") do t = type(t) == "table" and rawget(t, part) or nil end
    return t ~= nil
  end
  -- Anything else a part calls (model_key, find_model, spawn ...) answers with nothing; vh.has does not see these.
  setmetatable(vh, {__index = function(_, name) if name == "better" then return nil end return function() return nil end end})
  vh.page = function(title)
    local p = {title_ = title, items = {}}
    local function add(kind) return function(self, label, a, b, c) self.items[#self.items + 1] = {kind = kind, label = label, a = a, b = b, c = c}; return #self.items end end
    p.action, p.info, p.section, p.help, p.link = add("action"), add("info"), add("section"), add("help"), add("link")
    p.toggle = function(self, label, on, fn) self.items[#self.items + 1] = {kind = "toggle", label = label, on = on, fn = fn}; return #self.items end
    p.choice = function(self, label, options, index, fn) self.items[#self.items + 1] = {kind = "choice", label = label, options = options, index = index, fn = fn}; return #self.items end
    p.slider = function(self, label, min, max, step, value, fn) self.items[#self.items + 1] = {kind = "slider", label = label, value = value, fn = fn}; return #self.items end
    p.status = function(self, label, fn) self.items[#self.items + 1] = {kind = "status", label = label, fn = fn} end
    p.key = function(self, id, label, key, fn) self.items[#self.items + 1] = {kind = "key", label = label, fn = fn, id = id, key = key} end
    p.set = function() end
    p.clear = function(self) self.items = {} end
    p.title = function(self, t) self.title_ = t end
    p.open = function() end
    if opts.settings then
      p.settings = function(self, list, changed)
        local values = {}
        for _, e in ipairs(list) do
          local v = h.store["cfg." .. e.id]
          if v == nil then v = e.default end
          values[e.id] = v
          self.items[#self.items + 1] = {kind = "setting", label = e.label, id = e.id}
        end
        h.settingIds = h.settingIds or {}
        for _, e in ipairs(list) do h.settingIds[#h.settingIds + 1] = e.id end
        return values
      end
    end
    h.pages[#h.pages + 1] = p
    return p
  end
  function h.run()
    local env = setmetatable({vh = vh}, {__index = _G})
    local f = assert(io.open(folder .. "/main.lua", "rb")); local text = f:read("a"); f:close()
    local chunk = assert(load(text, "=main.lua", "t", env))
    chunk()
  end
  function h.tick(times)
    for _ = 1, times or 1 do
      h.now = (h.now or 1000) + 250
      local ids = {}
      for id in pairs(h.timers) do ids[#ids + 1] = id end
      for _, id in ipairs(ids) do
        local t = h.timers[id]
        if t then if not t.every then h.timers[id] = nil end; t.fn() end
      end
      for _, fn in ipairs(h.frames) do fn() end
    end
  end
  function h.count(t) local n = 0; for _ in pairs(t) do n = n + 1 end; return n end
  function h.find(page, kind, label) for _, it in ipairs(page.items) do if it.kind == kind and it.label == label then return it end end end
  function h.errors() local o = {}; for _, l in ipairs(h.logs) do if l:find("failed") or l:find("did not start") then o[#o + 1] = l end end; return o end
  return h
end

-- 1. In VINCO's menu: rows of the menu are used and put back.
local h = newHost({hosted = true, draw = true, meter = true, settings = true,
                   rows = {["View|Status widget"] = false, ["View|Status widget layout"] = 1, ["View|Speedometer"] = false, ["Handling|Trip computer (NUM 3)"] = false, ["Handling|Cruise control keys"] = false, ["View|Weather widget"] = 1, ["View|Wanted widget"] = 1, ["View|Weapon widget"] = 1, ["View|Crosshair"] = 2, ["View|Crosshair look"] = 2, ["View|Crosshair size"] = 2}})
h.vh.speedometer_cruise = function() return h.rows["Handling|Cruise control keys"] end
local ok, err = pcall(h.run)
expect(ok, "the mod loads" .. (ok and "" or (": " .. tostring(err))))
local main = h.pages[1]
expect(main and main.title_ == "Better Life", "the first page is the mod's panel")
expect(h.find(main, "toggle", "Speedometer and trip computer").on == true and h.find(main, "toggle", "Needs").on == false, "eleven parts on, the others off at first")
expect(h.rows["View|Speedometer"] == true and h.rows["View|Weather widget"] == 2 and h.rows["View|Status widget"] == true, "hosted: the menu's speedometer, weather card and status widget are switched on")
expect(h.rows["View|Weapon widget"] == 2, "hosted: the Weapon widget shows with a gun in hand")
expect(h.rows["View|Wanted widget"] == 2, "hosted: the Wanted widget shows while wanted")
expect(h.rows["Handling|Cruise control keys"] == true, "hosted: cruise control sits in the speedometer")
expect(#h.errors() == 0, "no part failed" .. (#h.errors() > 0 and (": " .. h.errors()[1]) or ""))
local timersTwo = h.count(h.timers)
ok, err = pcall(h.tick, 8)
expect(ok, "timers and frames run" .. (ok and "" or (": " .. tostring(err))))
expect(h.drawn == 0, "hosted look: the parts draw nothing themselves")
for _, name in ipairs({"Route arrows", "Needs", "Hardcore"}) do
  local t = h.find(main, "toggle", name)
  ok, err = pcall(t.fn, true)
  main = h.pages[1]
  expect(ok and h.find(main, "toggle", name).on == true, name .. " starts when switched on" .. (ok and "" or (": " .. tostring(err))) .. (#h.errors() > 0 and (" / " .. h.errors()[#h.errors()]) or ""))
end
ok, err = pcall(h.tick, 12)
expect(ok, "all five parts run together" .. (ok and "" or (": " .. tostring(err))))
expect(#h.errors() == 0, "no part failed while running" .. (#h.errors() > 0 and (": " .. h.errors()[1]) or ""))
local own = true
for k in pairs(h.store) do if not (k:find("^on%.") or k:find("^dashboard%.") or k:find("^weather%.") or k:find("^wanted%.") or k:find("^status%.") or k:find("^effects%.") or k:find("^gamehud%.") or k:find("^route%-arrows%.") or k:find("^needs%.") or k:find("^hardcore%.") or k:find("^cfg%.")) then own = false; print("      store key " .. k) end end
expect(own, "every saved value carries its part's name")
if h.settingIds then
  local pre = true
  for _, id in ipairs(h.settingIds) do if not id:find("%.") then pre = false end end
  expect(pre, "page:settings ids carry the part's name")
end
local links = 0
for _, it in ipairs(h.pages[1].items) do if it.kind == "link" then links = links + 1 end end
expect(links >= 8, "each running part's page is linked from the panel (" .. links .. " links)")
-- Switch the dashboard off: its menu rows go back, its timers end, the others stay.
local before = h.count(h.timers)
h.find(h.pages[1], "toggle", "Speedometer and trip computer").fn(false)
expect(h.rows["View|Speedometer"] == false and h.rows["Handling|Trip computer (NUM 3)"] == false, "dashboard off: the menu's rows are back as they were")
expect(h.rows["View|Weather widget"] == 2, "the weather part is untouched")
expect(h.count(h.timers) == before - 2, "dashboard off: its two timers are gone (" .. before .. " -> " .. h.count(h.timers) .. ")")
expect(h.store["on.dashboard"] == false, "the choice is saved")
ok, err = pcall(h.tick, 4)
expect(ok, "the rest keeps running")
for _, name in ipairs({"Phone apps", "Weather display", "Status display", "Wanted display", "Weapon display and crosshair", "Enemy health bars", "Threat arrows", "Status effects", "Bleeding out", "Game HUD automatic", "Cruise control", "Route arrows", "Needs", "Hardcore"}) do h.find(h.pages[1], "toggle", name).fn(false) end
expect(h.rows["View|Weapon widget"] == 1, "weapon display off: the menu's choice is back")
expect(h.rows["View|Wanted widget"] == 1, "wanted display off: the menu's choice is back")
expect(h.rows["Handling|Cruise control keys"] == false, "cruise control off: the menu's switch is back")
expect(h.count(h.timers) == 1, "all parts off: no timer left but the one that says which parts run (" .. h.count(h.timers) .. ")")
expect(h.rows["View|Weather widget"] == 1 and h.rows["View|Status widget"] == false, "weather and status off: the menu's widgets are back to off")
h.tick(4)
expect(#h.errors() == 0, "nothing runs after everything is off")
-- Switch one on again: it reuses its page.
local pagesBefore = #h.pages
h.find(h.pages[1], "toggle", "Weather display").fn(true)
expect(#h.pages == pagesBefore, "a part switched on again reuses its page")
for _, fn in ipairs(h.stops) do fn() end
expect(h.count(h.timers) <= 1 and h.rows["View|Weather widget"] == 1, "the mod's stop puts everything back")

-- 1b. The single mod Needs is on: the part does not start.
local t = newHost({hosted = true, draw = true, meter = true, rows = {["Built-in|Needs"] = true, ["View|Status widget"] = false, ["View|Status widget layout"] = 1,
                   ["View|Speedometer"] = false, ["Handling|Trip computer (NUM 3)"] = false, ["View|Weather widget"] = 1}})
t.run()
local timersT = t.count(t.timers)
pcall(t.find(t.pages[1], "toggle", "Needs").fn, true)
expect(t.count(t.timers) == timersT and t.count(t.meters) == 0, "the Needs part stays off while the single mod Needs is on")
pcall(t.find(t.pages[1], "toggle", "Hardcore").fn, true)
expect(t.count(t.timers) > timersT, "Hardcore starts: its single mod is not on")

-- 1c. A single mod that goes on later (or loads later after a restart) ends the part.
t.rows["Built-in|Hardcore"] = true
pcall(t.tick, 3)
expect(t.store["on.hardcore"] == false, "Hardcore goes off when its single mod goes on")

-- 1c. Status effects and the game HUD automatic.
local e = newHost({hosted = true, draw = true, meter = true, rows = {["View|Status widget"] = false, ["View|Status widget layout"] = 1,
                   ["View|Speedometer"] = false, ["Handling|Trip computer (NUM 3)"] = false, ["View|Weather widget"] = 1,
                   ["View|Hide the game's HUD"] = false, ["View|Hide the game's minimap"] = false}})
local calls = {}
e.vh.native = function(name, ped, value)
  if name == "PLAYER::PLAYER_PED_ID" then return 7 end
  if name == "ENTITY::GET_ENTITY_MAX_HEALTH" then return e.max or 200 end
  if name == "ENTITY::GET_ENTITY_HEALTH" then return e.health or 180 end
  if name == "ENTITY::SET_ENTITY_MAX_HEALTH" then e.max = value end
  if name == "ENTITY::SET_ENTITY_HEALTH" then e.health = value end
  if name:find("_MULTIPLIER") and name:find("_SET_") then calls[name] = value end
  if name == "PED::GET_VEHICLE_PED_IS_USING" then return e.car or 0 end
  if name:find("IS_") then return false end
  return 0
end
e.run()
e.tick(8)
expect(e.rows["View|Hide the game's HUD"] == true, "game HUD automatic: the game's HUD is hidden while the Status display is on")
expect(e.rows["View|Hide the game's minimap"] == false, "game HUD automatic: the minimap stays by default")
local function page(host, title) for _, p in ipairs(host.pages) do if p.title_ == title then return p end end end
local fx = page(e, "Status effects")
expect(fx ~= nil and next(calls) == nil, "status effects: nothing is set without bars")
e.find(fx, "choice", "Test").fn(2)
e.tick(4)
expect(calls["PED::_SET_HEALTH_RECHARGE_MULTIPLIER"] == 1.25 and calls["PED::_SET_STAMINA_DEPLETION_MULTIPLIER"] == 0.85 and calls["PED::_SET_STAMINA_RECHARGE_MULTIPLIER"] == 1.2,
       "status effects: full bars set faster healing, longer and faster stamina")
e.find(fx, "choice", "Test").fn(4)
e.tick(4)
expect(e.max == 180, "status effects: hunger test lowers the maximum health by 10 % (" .. tostring(e.max) .. ")")
expect(calls["PED::_SET_STAMINA_DEPLETION_MULTIPLIER"] == 1.0, "status effects: an ended good effect gives its value back")
e.find(fx, "choice", "Test").fn(1)
e.tick(4)
expect(e.max == 200, "status effects: the maximum health is back after the test (" .. tostring(e.max) .. ")")
e.find(e.pages[1], "toggle", "Status display").fn(false)
e.tick(8)
expect(e.rows["View|Hide the game's HUD"] == false, "game HUD automatic: the game's HUD is back when the Status display goes off")
e.find(page(e, "Game HUD automatic"), "choice", "The game's minimap").fn(3)
expect(e.rows["View|Hide the game's minimap"] == true, "game HUD automatic: the minimap can be hidden always")
for _, fn in ipairs(e.stops) do fn() end
expect(e.rows["View|Hide the game's minimap"] == false and e.rows["View|Hide the game's HUD"] == false, "the mod's stop puts the game's HUD and minimap back")

-- 1e. Moving, size and opacity of all widgets in one place, on the mod's own panel.
local m = newHost({hosted = true, meter = true, settings = true, draw = true, rows = {["View|Arrange widgets on the screen"] = false}})
pcall(m.run)
m.find(m.pages[1], "slider", "Size of all widgets").fn(130)
m.find(m.pages[1], "slider", "Opacity of all widgets").fn(60)
expect(m.look.size == 130 and m.look.opacity == 60, "panel: size and opacity set all widgets")
m.look.size = 80  -- changed in the arrange screen
m.tick(4)
expect(m.find(m.pages[1], "slider", "Size of all widgets").value == 80, "panel: the slider follows the arrange screen")
local arrange = m.find(m.pages[1], "action", "Move widgets with the mouse")
arrange.a()
expect(m.rowCalls[#m.rowCalls] == "View|Arrange widgets on the screen", "panel: the arrange screen opens from the mod")

-- 2. Without VINCO's menu rows and without meters or page:settings: the simple looks draw.
local s = newHost({draw = true})
ok, err = pcall(s.run)
expect(ok, "standalone: the mod loads" .. (ok and "" or (": " .. tostring(err))))
expect(#s.errors() == 0, "standalone: the twelve default parts start" .. (#s.errors() > 0 and (": " .. s.errors()[1]) or ""))
s.vh.native = function(name) if name == "PLAYER::PLAYER_PED_ID" then return 7 end if name == "PED::GET_VEHICLE_PED_IS_USING" then return 9 end if name == "ENTITY::GET_ENTITY_SPEED" then return 20 end if name == "MISC::GET_PREV_WEATHER_TYPE_HASH_NAME" then return s.vh.joaat("am_scattered_clouds_su") end return 0 end
ok, err = pcall(s.tick, 12)
expect(ok, "standalone: runs" .. (ok and "" or (": " .. tostring(err))))
expect(s.drawn > 0, "standalone: speed and weather are drawn by the parts (" .. s.drawn .. " shapes)")
local trip = s.store["dashboard.trip"]
local wpage
for _, p in ipairs(s.pages) do if p.title_ == "Weather display" then wpage = p end end
expect(wpage ~= nil, "standalone: the weather part has its page")
-- 2b. Better Life is only the bundle: every part runs alone as a single mod, and the bundle runs without any one of them.
local bundle = folder
local IDS = {"dashboard", "weather", "status", "wanted", "weapon", "enemy-bars", "threat-arrows", "effects", "gamehud", "cruise-control", "route-arrows", "needs", "hardcore", "injuries", "economy", "home", "neighbours", "court-office", "city-traffic", "street-life", "police-supremacy", "crime-scene", "prison", "map-markers", "business", "friends", "body-feel", "traffic-law", "city-rhythm", "car-care", "car-dealer", "phone", "backroom", "rides", "people-talk", "conversations", "city-services", "planner", "work", "night-out", "outdoors", "camper", "court", "news", "storm", "car-trade", "hospital", "traffic-stop", "licence", "market", "bleeding-out", "gun-law", "shops", "first-week", "two-lives", "casino", "channel", "passport", "inventory"}
for _, id in ipairs(IDS) do
  folder = bundle .. "/parts/" .. id
  local one = newHost({draw = true, meter = true, settings = true})
  local ok1, e1 = pcall(function() one.run(); one.tick(8); for _, fn in ipairs(one.stops) do fn() end end)
  expect(ok1 and #one.pages > 0, "alone as a single mod: " .. id .. (ok1 and "" or (": " .. tostring(e1))))
  folder = bundle
  local rest = newHost({draw = true, meter = true, settings = true})
  local read = rest.vh.read_file
  rest.vh.read_file = function(name) if name:find("^parts/" .. id:gsub("%-", "%%-") .. "/") then return nil end return read(name) end
  local ok2, e2 = pcall(function() rest.run(); rest.tick(4) end)
  local toggles = 0
  for _, it in ipairs(rest.pages[1].items) do if it.kind == "toggle" then toggles = toggles + 1 end end
  expect(ok2 and toggles == #IDS - 1 and #rest.errors() == 0, "taken out of the bundle: " .. id .. (ok2 and "" or (": " .. tostring(e2))))
end
-- 2b2. An error stays with its part (2026-12-22): one is survived, the third within a minute stops that part alone.
do
  local z = newHost({draw = true, meter = true, settings = true})
  local clock = 0
  z.vh.clock = function() clock = clock + 0.5; return clock, 0 end
  local read = z.vh.read_file
  z.vh.read_file = function(name)
    if name == "parts/weather/main.lua" then return 'vh.page("Weather display")\nvh.every(250, function() local p = nil; return p.x end)\nvh.on("ping", function() error("ping") end)' end
    return read(name)
  end
  local okZ, eZ = pcall(z.run)
  local function said(text) for _, l in ipairs(z.logs) do if l:find(text, 1, true) then return l end end end
  local okT, eT = pcall(z.tick, 1)
  expect(okZ and okT, "an error in a part's timer does not reach the bundle" .. (okT and "" or (": " .. tostring(eT))) .. (okZ and "" or tostring(eZ)))
  expect(said("weather: error 1: weather:2:"), "the first error is logged with the part and its line")
  expect(z.find(z.pages[1], "toggle", "Weather display").on == true, "one error: the part goes on")
  pcall(z.tick, 3)
  expect(z.find(z.pages[1], "toggle", "Weather display").on == false and said("notify: Better Life: Weather display stopped after errors"), "the third error stops the part and says so")
  expect(z.find(z.pages[1], "toggle", "Status display").on == true and z.store["on.weather"] ~= false, "the other parts go on, the choice is kept for the next start")
  local n = 0
  for _, l in ipairs(z.logs) do if l:find("weather: error", 1, true) then n = n + 1 end end
  pcall(z.tick, 8)
  expect(n == 3, "a stopped part makes no more errors (" .. n .. ")")
  z.now = z.now + 61000
  z.tick(1)
  local line = said("cost of the parts (ms per tick / longest tick / natives per tick): ")
  expect(line and line:find("status %d"), "once a minute the log says what each part costs (" .. tostring(line) .. ")")
end
-- 2b3. An error half way through something (after vh.wait) stops the part at once: its on_stop puts back what it had begun, and
-- the screen does not stay dark. An endless loop is not tried a second time either.
do
  local function broken(body)
    local z = newHost({draw = true, meter = true, settings = true})
    local read = z.vh.read_file
    z.vh.read_file = function(name) if name == "parts/weather/main.lua" then return body end return read(name) end
    z.dark, z.fired = 0, {}
    z.vh.dim = function(v) z.dark = v end
    z.vh.wait = function(ms) coroutine.yield(ms) end
    z.vh.after = function(_, fn) z.fired[#z.fired + 1] = fn; return 9000 + #z.fired end
    z.run()
    local threads = {}
    for _, fn in ipairs(z.fired) do threads[#threads + 1] = coroutine.create(fn) end
    for _ = 1, 4 do for _, c in ipairs(threads) do if coroutine.status(c) ~= "dead" then assert(coroutine.resume(c)) end end end
    function z.said(text) for _, l in ipairs(z.logs) do if l:find(text, 1, true) then return l end end end
    function z.on(label) return z.find(z.pages[1], "toggle", label).on end
    return z
  end
  local z = broken('vh.page("Weather display")\nvh.on_stop(function() vh.log("put back") end)\nvh.after(10, function() vh.dim(1, 300); vh.wait(500); local p; return p.x end)')
  expect(z.on("Weather display") == false and z.said("put back"), "an error after a wait stops the part at once and lets it put things back")
  expect(z.dark == 0, "and the screen is not left dark (" .. tostring(z.dark) .. ")")
  expect(z.on("Status display") == true and z.said("an error half way through something"), "the others go on, the log says why")
  z = broken('vh.page("Weather display")\nvh.after(10, function() local p; return p.x end)')
  expect(z.on("Weather display") == true, "an error before any wait is one of three")
  z = broken('vh.page("Weather display")\nvh.after(10, function() error("stopped: too much work in one go (a loop that never ends?)") end)')
  expect(z.on("Weather display") == false and z.said("an endless loop"), "an endless loop stops the part the first time")
end
-- 2b4. A part finds what it wrote: vh.write_file writes into the folder of the bundle. Its own files come first, and code never comes from there.
do
  local z = newHost({draw = true, meter = true, settings = true})
  local read, written = z.vh.read_file, {["mine.txt"] = "from the bundle", ["tool.lua"] = "return 1"}
  z.vh.write_file = function(name, text) written[name] = text end
  z.vh.read_file = function(name)
    if name == "parts/weather/main.lua" then
      return 'vh.write_file("tracks.txt", "two"); for _, f in ipairs({"tracks.txt", "mine.txt", "tool.lua", "guide.txt", "none.txt"}) do vh.log(f .. "=" .. tostring(vh.read_file(f)):sub(1, 9)) end'
    end
    if name == "parts/weather/mine.txt" then return "from the part" end
    return written[name] or read(name)
  end
  z.run()
  local all = table.concat(z.logs, "\n")
  expect(all:find("tracks.txt=two", 1, true) and all:find("none.txt=nil", 1, true), "a part reads the list it wrote")
  expect(all:find("mine.txt=from the", 1, true) and all:find("tool.lua=nil", 1, true), "its own files come first, and no code comes from the bundle's folder")
end
-- 2c. Everything on: key ids are there once (page:key keeps them without the part's name), no two parts share a key by default.
do
  local a = newHost({draw = true, meter = true, settings = true})
  for _, id in ipairs(IDS) do a.store["on." .. id] = true end
  local okA, eA = pcall(function() a.run(); a.tick(4) end)
  expect(okA and #a.errors() == 0, "everything on: all parts run together" .. (okA and (a.errors()[1] or "") or (": " .. tostring(eA))))
  local ids, twice = {}, nil
  for _, p in ipairs(a.pages) do for _, it in ipairs(p.items) do if it.kind == "key" then if ids[it.id] then twice = it.id end; ids[it.id] = it.key or "" end end end
  expect(ids.press and not twice, "everything on: every key id is there once" .. (twice and (", not " .. twice) or ""))
  local function info(t) for _, it in ipairs(a.pages[1].items) do if it.kind == "info" and it.label:find(t, 1, true) then return true end end return false end
  expect(not info("The same key twice"), "everything on: no two parts share a key")
  a.store["key.yes"] = a.vh.key_code("PAGEUP"); a.tick(80)
  expect(info("The same key twice"), "a key chosen twice is told on the panel")
  local function press(label) for _, it in ipairs(a.pages[1].items) do if it.kind == "action" and it.label == label then return it.a() end end error("no action " .. label) end
  local function is(id) return a.store["on." .. id] == true end
  press("Only the displays"); expect(is("status") and not is("needs") and not is("economy") and is("hardcore"), "quick start: only the displays, hardcore stays")
  press("Everyday life"); expect(is("needs") and is("home") and is("street-life") and not is("injuries"), "quick start: everyday life")
  press("Full role play"); expect(is("injuries") and is("economy") and is("police-supremacy") and #a.errors() == 0, "quick start: full role play")
  press("Creator's Choice"); expect(is("prison") and is("market") and is("route-arrows") and #a.errors() == 0, "quick start: Creator's Choice")
end
-- 2d. Injuries reads the key you chose for "press on the wound" where page:key keeps it.
do
  local a = newHost({draw = true, meter = true, settings = true})
  a.store["on.injuries"], a.store["key.press"] = true, 77
  local asked = {}
  a.vh.key_down = function(k) asked[k] = true; return false end
  local base = a.vh.native
  a.vh.native = function(name, ...) if name == "ENTITY::GET_ENTITY_HEALTH" then return 150 end if name == "ENTITY::GET_ENTITY_MAX_HEALTH" then return 200 end return base(name, ...) end
  local part = nil
  a.run()
  local own = a.pages
  expect(a.store["injuries.key.press"] == nil, "keys: nothing is kept under the part's name")
  a.askKey = asked
  a.vh.store.get = (function(get) return function(k, d) if k == "injuries.key.press" then part = true end return get(k, d) end end)(a.vh.store.get)
  a.tick(6)
  expect(not part, "keys: a part asks for its key where it is kept")
end
-- 3. No drawing at all (a bare host): still loads.
local b = newHost({})
ok, err = pcall(b.run)
expect(ok and #b.errors() == 0, "bare host: loads without drawing, rows or meters" .. (ok and "" or (": " .. tostring(err))) .. (#b.errors() > 0 and (": " .. b.errors()[1]) or ""))
ok, err = pcall(b.tick, 4)
expect(ok, "bare host: runs")

-- A fight: one person in sight (the bar follows the lost health), one behind (a red dart).
do
  local f = newHost({hosted = true, draw = true, meter = true, settings = true, rows = {}})
  local hp, rects, marks = {[21] = 200, [22] = 200}, {}, {}
  f.vh.nearby_people = function() return {21, 22} end
  f.vh.draw_rect = function(x, y, w, h, c) rects[#rects + 1] = {w = w, y = y, c = c} end
  f.vh.draw_mark = function(x, y, size, angle, c) marks[#marks + 1] = {x = x, y = y, size = size, c = c} end
  f.vh.world_to_screen = function(x, y, z) return 0.5, 0.5 - z * 0.1 end
  local base = f.vh.native
  f.vh.native = function(name, p, ...)
    if name == "PED::IS_PED_IN_COMBAT" then return true end
    if name == "ENTITY::DOES_ENTITY_EXIST" then return true end
    if name == "ENTITY::IS_ENTITY_ON_SCREEN" then return p == 21 end
    if name == "ENTITY::GET_ENTITY_HEALTH" then return hp[p] or 100 end
    if name == "ENTITY::GET_ENTITY_MAX_HEALTH" then return 200 end
    if name == "PED::GET_PED_BONE_COORDS" then return {x = 1, y = 5, z = 1.7} end
    if name == "ENTITY::GET_ENTITY_COORDS" then return p == 22 and {x = 0, y = -20, z = 1} or p == 21 and {x = 1, y = 5, z = 1} or {x = 0, y = 0, z = 1} end
    if name == "CAM::GET_GAMEPLAY_CAM_ROT" then return {x = 0, y = 0, z = 0} end
    return base(name, p, ...)
  end
  expect(pcall(f.run), "fight: the mod loads")
  local function red() for i = #rects, 1, -1 do if rects[i].c == 0xE33434F0 then return rects[i] end end end
  f.tick(4)
  local full = red()
  expect(full ~= nil and math.abs(full.y - (0.5 - 1.97 * 0.1)) < 1e-6, "fight: the bar hangs over the head bone")
  hp[21] = 50; rects = {}; f.tick(6)
  local quarter = red()
  expect(full and quarter and math.abs(quarter.w / full.w - 0.25) < 0.01, "fight: a quarter of the health left is a quarter of the bar")
  hp[21] = 8; f.tick(2); rects = {}; f.tick(8)
  expect(red() == nil, "fight: no red left at the end")
  local m = marks[#marks]
  expect(m and m.y > 0.7 and math.abs(m.x - 0.5) < 0.01 and m.size < 0.06, "fight: a small dart points down to the one behind")
  expect(#f.errors() == 0, "fight: no part failed" .. (f.errors()[1] and (": " .. f.errors()[1]) or ""))
end
do                                                -- the overview, everything off, and "Check the game"
  local o = newHost({hosted = true, draw = true, meter = true, settings = true, rows = {}})
  o.vh.nearby_people = function() return {} end
  local sent
  o.vh.emit = function(name, v) if name == "day_ask" then sent = v end return true end
  expect(pcall(o.run), "overview: the mod loads")
  local panel = o.pages[1]
  expect(not o.find(panel, "status", "Body"), "overview: nothing to tell while those parts are off")
  o.find(panel, "toggle", "Needs").fn(true)
  local body = o.find(panel, "status", "Body")
  expect(body and body.fn() == "nothing yet" and sent and sent.peek == true, "overview: the row asks when it is looked at")
  for _, fn in pairs(o.events) do pcall(fn, "day_line", {from = "Body", text = "food 80 %"}) end
  expect(body.fn() == "food 80 %", "overview: and shows the answer")
  local check
  for _, p in ipairs(o.pages) do if p.title_ == "Check the game" then check = p end end
  expect(check and o.find(panel, "link", "Check the game"), "check: a page of its own")
  local fine, why = pcall(o.find(check, "action", "Check now").a)
  local count = 0
  for _, l in ipairs(o.logs) do if l:find("life%-check: ok") or l:find("life%-check: LOOK") then count = count + 1 end end
  expect(fine and count == 11, "check: eleven answers in the log (" .. count .. ")" .. (fine and "" or ": " .. tostring(why)))
  o.find(check, "action", "Start or stop the watch").a(); o.tick(500)
  local over = false
  for _, l in ipairs(o.logs) do over = over or l:find("watch over", 1, true) ~= nil end
  expect(over, "check: the watch ends by itself")
  o.find(panel, "action", "Everything off").a()
  local on = 0
  for _, it in ipairs(panel.items) do if it.kind == "toggle" and it.on then on = on + 1 end end
  expect(on == 0 and o.store["on.needs"] == false, "everything off: no part is left on")
end
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("better_life_test failed") end
