-- Home and sleep, City traffic, Street life and Map markers outside the game (plain Lua 5.4 with a stand-in "vh").
-- Run: runner.exe tests/life_test.lua <the better-life folder>
local root = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
-- As in the game each answer is a new object: equal by ==, never the same table key.
local MT = {__eq = function(a, b) return a.id == b.id end, __tostring = function(a) return "entity " .. a.id end}
local function E(id) return id and setmetatable({id = id}, MT) or nil end
local function raw(v) return getmetatable(v) == MT and v.id or v end

-- "Starlet Motel" of menu/travel_goals.h, inside the first home of homes.txt. tests/travel_goals_test.py compares the numbers.
local function starlet() return {x = -5313.2, y = 3513.0, z = 65.0} end

-- 7 the player, 50 the player's car
local function game(part, opts)
  math.randomseed(opts and opts.seed or 5)
  local g = {now = 1000, minute = 22 * 60, day = 3, cash = 5000, logs = {}, sent = {}, on = {}, tasks = {}, status = {}, action = {}, key = {}, set = {}, choice = {}, toggle = {},
             pos = {[7] = {x = 0, y = 0, z = 0}}, people = {}, cars = {}, car = {}, seat = {}, speed = {}, dead = {}, rag = {}, touch = {}, aim = {}, cop = {}, heading = {},
             wanted = 0, health = 80, saved = opts and opts.saved or {}, timers = {}, threads = {}, marks = 0, siren = false, put = {}, items = {}, beams = 0, hurt = {}, native = {}}      -- native: answers of one test only
  local vh = {}
  local N = {
    ["PLAYER::PLAYER_PED_ID"] = function() return E(7) end, ["PLAYER::GET_PLAYER_INDEX"] = function() return 0 end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return g.wanted end, ["PLAYER::GET_PLAYERS_LAST_VEHICLE"] = function() return E(50) end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) local p = assert(g.pos[e], "no place for " .. tostring(e)); return {x = p.x, y = p.y, z = p.z} end,
    ["ENTITY::SET_ENTITY_COORDS"] = function(e, p) g.pos[e] = p end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return g.pos[e] ~= nil end, ["ENTITY::IS_ENTITY_DEAD"] = function(e) return g.dead[e] or false end,
    ["ENTITY::GET_ENTITY_HEALTH"] = function() return g.health end, ["ENTITY::GET_ENTITY_MAX_HEALTH"] = function() return 200 end,
    ["ENTITY::SET_ENTITY_HEALTH"] = function(_, v) g.health = v end, ["ENTITY::GET_ENTITY_SPEED"] = function(e) return g.speed[e] or 0 end,
    ["ENTITY::GET_ENTITY_HEADING"] = function(e) return g.heading[e] or 0 end,
    ["ENTITY::IS_ENTITY_TOUCHING_ENTITY"] = function(_, b) return g.touch[b] or false end, ["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = function(a, b) return g.hurt[a] or g.touch[a] or g.touch[b] or false end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function(p) return E(g.car[p]) end, ["PED::IS_PED_ON_FOOT"] = function(p) return g.car[p] == nil end,
    ["PED::IS_PED_HUMAN"] = function() return true end, ["PED::IS_PED_RAGDOLL"] = function(p) return g.rag[p] or false end,
    ["PED::IS_PED_SITTING_IN_VEHICLE"] = function(p, c) return g.car[p] == c end,
    ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(v, s) if s == -1 then return E(g.seat[v]) end end, ["VEHICLE::IS_VEHICLE_SEAT_FREE"] = function() return true end,
    ["VEHICLE::IS_VEHICLE_STOPPED"] = function(v) return (g.speed[v] or 0) < 0.1 end, ["VEHICLE::IS_VEHICLE_SIREN_ON"] = function() return g.siren end,
    ["VEHICLE::GET_VEHICLE_ENGINE_HEALTH"] = function() return g.engine or 1.0 end, ["VEHICLE::SET_VEHICLE_FULLBEAM"] = function() g.beams = g.beams + 1 end,
    ["PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY"] = function(_, p) return g.aim[p] or false end,
    ["CLOCK::GET_CLOCK_HOURS"] = function() return g.minute // 60 end, ["CLOCK::GET_CLOCK_MINUTES"] = function() return g.minute % 60 end,
    ["CLOCK::GET_CLOCK_DAY_OF_MONTH"] = function() return g.day end,
    ["CLOCK::ADD_TO_CLOCK_TIME"] = function(h, m) if opts and opts.oldclock then return end local t = g.minute + h * 60 + m; g.day, g.minute = g.day + t // 1440, t % 1440 end,
    ["CLOCK::SET_CLOCK_TIME"] = function(h, m) g.minute = h * 60 + m end,
    ["MISC::GET_RAIN_LEVEL"] = function() return g.rain or 0 end, ["INTERIOR::GET_INTERIOR_FROM_ENTITY"] = function() return g.inside or 0 end,
    ["VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME"] = function(f) g.density = f end,
    ["PED::IS_PED_IN_COMBAT"] = function(a) return g.fights and g.fights[a] or false end, ["PED::IS_PED_SHOOTING"] = function() return g.shoots or false end,
    ["PED::IS_PED_SWIMMING"] = function() return g.swims or false end, ["PLAYER::IS_PLAYER_FREE_AIMING"] = function() return g.aiming or false end, ["CAM::IS_GAMEPLAY_CAM_RENDERING"] = function() return true end,
    ["CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING"] = function() return (g.look or {0.3, 0.0})[1] end, ["CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH"] = function() return (g.look or {0.3, 0.0})[2] end,
    ["CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH"] = function(h, p) g.look = {h, p} g.sways = math.max(g.sways or 0, math.abs(h - 0.3)) end,
    ["TASK::IS_PED_SPRINTING"] = function() return g.sprint or false end,
    ["INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED"] = function() return 0 end,
    ["CAM::GET_GAMEPLAY_CAM_ROT"] = function() return {x = 0, y = 0, z = g.yaw or 0} end,
    ["HUD::IS_WAYPOINT_ACTIVE"] = function() return true end, ["MAP::_GET_WAYPOINT_COORDS"] = function() return {x = 500, y = 0, z = 0} end,
  }
  vh.native = function(name, ...)
    local a = table.pack(...)
    for i = 1, a.n do a[i] = raw(a[i]) end
    -- the third value is a kind of flight, not metres; a wrong one can end the game (ViceTweaks' notes, 2026-12-18)
    if name == "TASK::TASK_FLEE_PED" then assert(a[3] == 0 and a[4] == 0, "TASK_FLEE_PED takes 0, 0") end
    if name:find("^TASK::") or name == "VEHICLE::BRING_VEHICLE_TO_HALT" then g.tasks[#g.tasks + 1] = name:gsub("^.-::", "") .. " " .. tostring(a[1]) end
    if name == "TASK::TASK_LEAVE_VEHICLE" then local c = g.car[a[1]]; g.car[a[1]] = nil; if c then g.seat[c] = nil end end
    if name == "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL" then g.wanted = a[2] end
    if name:find("_MULTIPLIER$") then g.put[name] = a[2] end
    if g.native[name] then return g.native[name](table.unpack(a, 1, a.n)) end
    if N[name] then return N[name](table.unpack(a, 1, a.n)) end
    return false
  end
  vh.ticks = function() return g.now end
  -- vh.json as far as a part needs it here: a text that is the same for the same value (Needs compares what it saved last with it).
  local function text(v)
    if type(v) ~= "table" then return type(v) == "string" and string.format("%q", v) or tostring(v) end
    local keys, out = {}, {}
    for k in pairs(v) do keys[#keys + 1] = k end
    table.sort(keys, function(x, y) return tostring(x) < tostring(y) end)
    for _, k in ipairs(keys) do out[#out + 1] = tostring(k) .. ":" .. text(v[k]) end
    return "{" .. table.concat(out, ",") .. "}"
  end
  vh.json = {encode = text, decode = function() return nil, "not in this test" end}
  vh.joaat = function() return 1 end
  vh.outfit = function() return g.outfit end
  vh.say = function(p, what) g.spoken = (g.spoken or "") .. raw(p) .. " " .. what .. ";"; g.talks[raw(p)] = g.voices == nil or g.voices[what] or nil; return g.refuse == nil end
  g.talks = {}                                     -- who speaks now; g.voices: the lines the voices have (nil: all)
  vh.speaking = function(p) return p ~= nil and g.talks[raw(p)] == true end
  g.last, g.switch = {}, {}                        -- the last line of each; the switches of the page
  vh.last_line = function(p) local v = g.last[raw(p)]; if v then return v, "generic" end end
  vh.aimed_entity = function() return E(g.aims) end
  vh.read_file = function(name) local f = io.open((opts and opts.dir or root .. "/parts/" .. part) .. "/" .. name, "rb"); if not f then return nil end local t = f:read("a"); f:close(); return t end
  vh.mission = function() return g.mission or false end
  vh.release = function(e) g.released = raw(e); return true end
  vh.spawn_ped = function(_, at) if g.nospawn then return nil end g.pos[90] = at; g.dead[90] = nil; return E(90) end
  vh.log = function(t) g.logs[#g.logs + 1] = t end
  vh.notify = vh.log
  vh.hud = {tip = vh.log}
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, g)
  vh.meter = function() end
  vh.better = opts and opts.better
  vh.has = function(name) return not (opts and opts.without == name) end
  vh.map_places = function(key, list) if key == "finds" then g.finds = list else g.places = list end return true end  vh.translate = function(t) return t end
  vh.paused = function() return g.paused == true end
  vh.story_person = function() return false end
  vh.weapon = vh.weapon or function() return nil end
  vh.units = function() return "metric" end
  vh.dim = function() end
  -- The account book of the menu, as menu/lua/account.cpp and menu/account_book.h keep it: each booking that went through is an entry
  -- {id, day, minute, mod, pot, sum, why, who}, vh.ledger gives the newest first and the sums of all that fit, and "ledger_new" tells of
  -- each entry at the next frame. Here the money is booked at once, as in the menu's own mod test: so no entry ever has waits = true.
  g.book = {}
  local queue = {}                                 -- events on their way: delivered after the frame
  local POTS = {"cash", "bank", "tied", "unexplained"}
  local function potOf(word) for _, p in ipairs(POTS) do if p == word then return p end end end
  local function booker() local n = tostring(vh.model_name(7) or ""):lower(); return n:find("jason", 1, true) and "jason" or n:find("lucia", 1, true) and "lucia" or nil end
  local function written(pot, sum, why)
    if type(why) == "table" then why = why.why end
    local e = {id = #g.book + 1, day = g.day, minute = g.minute, mod = part, pot = pot, sum = sum, why = type(why) == "string" and why:sub(1, 80) or "", who = booker()}
    g.book[e.id] = e
    queue[#queue + 1] = {"ledger_new", {id = e.id, mod = e.mod, pot = e.pot, sum = e.sum, why = e.why}}
    return e.id
  end
  vh.ledger = function(q)
    assert(q == nil or type(q) == "table", "vh.ledger takes a table or nothing")
    q = q or {}
    assert(q.pot == nil or potOf(q.pot), "pot is cash, bank, tied or unexplained"); assert(q.who == nil or q.who == "jason" or q.who == "lucia", "who is jason or lucia")
    assert(q.from == nil or type(q.from) == "string", "from is a text")
    local since, to = q.since and math.floor(q.since * 1440) or math.mininteger, q.to and math.floor(q.to * 1440 + 1439) or math.maxinteger
    local most = math.max(0, math.min(2000, math.floor(q.max or 50)))
    local list, sums = {}, {cash = 0, bank = 0, tied = 0, unexplained = 0, count = 0, waits = 0}
    for i = #g.book, 1, -1 do
      local e = g.book[i]; local at = e.day * 1440 + e.minute
      if at >= since and at <= to and ((q.from or "") == "" or e.mod == q.from) and (not q.pot or e.pot == q.pot) and (not q.who or e.who == q.who) then
        sums[e.pot], sums.count = sums[e.pot] + e.sum, sums.count + 1
        if #list < most then list[#list + 1] = {id = e.id, day = e.day, minute = e.minute, mod = e.mod, pot = e.pot, sum = e.sum, why = e.why, who = e.who} end
      end
    end
    return list, sums
  end
  g.ledger = function(q) return vh.ledger(q) end   -- for the checks: the book as a mod sees it
  vh.ledger_note = function(pot, sum, why)          -- no money moves
    assert(pot == "tied" or pot == "unexplained", "pot is tied or unexplained"); assert(math.type(sum) == "integer", "a note of " .. tostring(sum))
    if sum == 0 then return nil end
    return written(pot, sum, why)
  end
  vh.cash = function() return g.cash end
  vh.cash_take = function(a, why)
    assert(math.type(a) == "integer" and a >= 1 and a <= 20000, "a pay-out of " .. tostring(a))
    if a > g.cash then return false, "not enough money" end
    g.cash = g.cash - a; written("cash", -a, why); return true
  end
  vh.cash_add = function(a, why)
    assert(math.type(a) == "integer" and a >= 1 and a <= 5000, "a pay-in of " .. tostring(a))
    if g.cash + a > 20000 then return false, "the wallet is full" end
    g.cash = g.cash + a; written("cash", a, why); return true
  end
  g.bank = opts and opts.bank or 0                 -- the account: booked at once here
  vh.bank = function() return g.bank end
  vh.bank_add = function(a, why) assert(math.type(a) == "integer" and a >= 1 and a <= 2000000, "a pay-in of " .. tostring(a)); g.bank = g.bank + a; written("bank", a, why); return true end
  vh.bank_take = function(a, why) assert(math.type(a) == "integer" and a >= 1 and a <= 2000000, "a pay-out of " .. tostring(a)); if a > g.bank then return false, "not enough money" end g.bank = g.bank - a; written("bank", -a, why); return true end
  vh.give_item = function(id, k) g.items[id] = (g.items[id] or 0) + k; return true end
  vh.model_key = raw
  vh.model_name = function(k) return g.cop[k] and "s_m_x_vc_policeambient_00" or g.model and g.model[k] or "a_m_y_someone" end
  local function list(ids) return function(r)
    local out = {}
    for _, id in ipairs(ids()) do local p = g.pos[id]; if p and not g.dead[id] and math.sqrt((p.x - g.pos[7].x) ^ 2 + (p.y - g.pos[7].y) ^ 2) <= (r or 60) then out[#out + 1] = id end end
    table.sort(out, function(a, b) local p, q = g.pos[a], g.pos[b]; return (p.x - g.pos[7].x) ^ 2 + (p.y - g.pos[7].y) ^ 2 < (q.x - g.pos[7].x) ^ 2 + (q.y - g.pos[7].y) ^ 2 end)
    for i, id in ipairs(out) do out[i] = E(id) end
    return out
  end end
  vh.nearby_people = list(function() return g.people end)
  vh.nearby_vehicles = list(function() return g.cars end)
  vh.doors_near, vh.door_lock = function() return {} end, function() return true, "asked" end
  vh.places_near = function() return nil end          -- no answer: homes with rooms are not offered
  vh.road_near = function(p) return {x = p.x, y = p.y, z = 0}, 0 end
  vh.street = function() return g.street, nil, "Ocean Beach", "Vice Beach" end
  local function thread(fn) local c = coroutine.create(fn); g.threads[#g.threads + 1] = {c = c, at = g.now} end
  vh.wait = function(ms) coroutine.yield(ms) end
  vh.after = function(ms, fn) g.timers[#g.timers + 1] = {at = g.now + ms, fn = fn}; return g.timers[#g.timers] end
  vh.every = function(ms, fn) g.timers[#g.timers + 1] = {at = g.now + ms, fn = fn, every = ms}; return g.timers[#g.timers] end
  vh.cancel = function(t) if t then t.fn, t.every = function() end, nil end end
  vh.on = function(name, fn) g.on[name] = g.on[name] or {}; table.insert(g.on[name], fn) end
  function g.event(name, v) for _, fn in ipairs(g.on[name] or {}) do fn(name, v) end end
  vh.emit = function(name, v) g.sent[#g.sent + 1] = {name, v}; queue[#queue + 1] = {name, v} end
  vh.on_frame = function(fn) g.frame = fn end
  vh.on_stop = function(fn) g.stop = fn end
  g.map, g.icons = {}, {}                        -- the markers on the map: id -> {at, sprite, name}; the symbols of the last frame
  vh.marker_add = function(at) if g.full then return nil end g.marks = g.marks + 1; g.map[g.marks] = {at = at}; return g.marks end
  vh.marker_remove = function(id) g.map[id] = nil; return true end
  vh.marker_sprite = function(id, s) g.map[id].sprite = s; return true end
  vh.marker_name = function(id, s) g.map[id].name = s; return true end
  vh.world_to_screen = function(x, y, z) if g.eye then return g.eye(x, y, z) end end
  vh.draw_over = function() return true end
  vh.draw_icon = function(name, x, y, size, ink, plate) g.icons[#g.icons + 1] = {name = name, x = x, y = y, size = size, ink = ink, plate = plate}; return true end
  vh.marker_add_for = vh.marker_add
  for _, f in ipairs({"marker_colour", "draw_rect", "draw_text", "draw_mark", "marker_scale"}) do vh[f] = function() end end
  vh.draw_mark = function(_, _, _, a) g.arrow = a end
  vh.ask_text = function(_, _, fn) fn(g.text or "Test") end
  vh.store = {get = function(k, d) if g.saved[k] == nil then return d end return g.saved[k] end, set = function(k, v) g.saved[k] = v end, delete = function(k) g.saved[k] = nil end}
  vh.page = function(title)
    local p = {}
    for _, f in ipairs({"section", "help", "info", "clear", "slider", "link"}) do p[f] = function() end end
    p.status = function(_, l, fn) g.status[l] = fn end
    p.toggle = function(_, l, on, fn) g.toggle[l] = {on, fn}; g.switch[l] = fn end
    p.action = function(_, l, fn) g.action[l] = fn end
    p.choice = function(_, l, o, i, fn) g.choice[l] = {o, fn, i} end
    p.key = function(_, id, _, _, fn) g.key[id] = fn end
    p.settings = function(_, l, changed)
      local c = {}
      for _, e in ipairs(l) do
        local v = opts and opts.cfg and opts.cfg[e.id]
        if v == nil then v = e.default end
        c[e.id] = v
        assert(not g.set[e.id] or title == "Map markers" or title == "Small businesses" or title == "Friends", part .. ": the setting id " .. e.id .. " is there twice")
        g.set[e.id] = function(x) c[e.id] = x; if changed then changed(e.id, x) end end
      end
      return c
    end
    return p
  end
  local f = assert(io.open(opts and opts.file or (opts and opts.dir or root .. "/parts/" .. part) .. "/main.lua", "rb")); local src = f:read("a"); f:close()
  assert(load(src, part, "t", setmetatable({vh = vh}, {__index = _G})))()
  function g.run(seconds)
    for _ = 1, math.floor(seconds * 10) do
      g.now = g.now + 100
      local due = g.timers; g.timers = {}
      for _, t in ipairs(due) do
        if t.at <= g.now then thread(t.fn); if t.every then t.at = g.now + t.every; g.timers[#g.timers + 1] = t end
        else g.timers[#g.timers + 1] = t end
      end
      for i = #g.threads, 1, -1 do
        local t = g.threads[i]
        if t.at <= g.now then
          local ok, ms = coroutine.resume(t.c); assert(ok, ms)
          if coroutine.status(t.c) == "dead" then table.remove(g.threads, i) else t.at = g.now + (ms or 0) end
        end
      end
      g.icons = {}; if g.frame then g.frame() end
      local q = queue; queue = {}
      for _, e in ipairs(q) do g.event(e[1], e[2]) end
    end
  end
  function g.said(t) for _, l in ipairs(g.logs) do if l:find(t, 1, true) then return l end end return false end
  function g.did(t) for _, l in ipairs(g.tasks) do if l == t then return true end end return false end
  function g.out(name) for i = #g.sent, 1, -1 do if g.sent[i][1] == name then return g.sent[i][2] or {} end end end
  function g.person(id, x, y) g.people[#g.people + 1] = id; g.pos[id] = {x = x, y = y or 0, z = 0} end
  function g.vehicle(v, d, x, y) g.cars[#g.cars + 1] = v; g.pos[v] = {x = x, y = y, z = 0}; g.people[#g.people + 1] = d; g.pos[d] = g.pos[v]; g.car[d], g.seat[v] = v, d end
  function g.drive(speed) g.car[7], g.seat[50], g.pos[50], g.speed[50], g.speed[7] = 50, 7, g.pos[7], speed, speed end
  function g.at(x, y) g.pos[7].x, g.pos[7].y = x, y or 0 end
  return g
end

-- ---------------------------------------------------------------------------------------------------- home and sleep
local g = game("home")
g.key.sleep(); g.run(6)
expect(g.minute == 6 * 60 and g.day == 4, "sleep: eight hours from 22:00 end at 06:00 of the next day")
expect(g.out("slept").place == "street" and math.abs(g.out("slept").hours - 4.8) < 0.01, "sleep: the street counts 60 %")
expect(g.health == 200, "sleep: health is full")
g = game("home", {oldclock = true}); g.key.sleep(); g.run(6)
expect(g.minute == 360 and g.said("was off by"), "sleep: a clock that does not follow is set directly")
g = game("home"); g.rain = 1; g.key.sleep(); g.run(6); expect(g.out("slept").place == "rain", "sleep: rain is worst")
g = game("home"); g.wanted = 1; g.key.sleep(); g.run(6); expect(not g.out("slept"), "sleep: not while wanted")
g = game("home", {cfg = {woken = 100}}); g.key.sleep(); g.run(6); expect(g.said("Somebody woke you") and g.minute ~= 360, "sleep: woken in the street")
g = game("home", {cfg = {robbed = 100, woken = 0}}); g.key.sleep(); g.run(6); expect(g.said("went through your pockets") and g.cash < 5000, "sleep: robbed in the street")
g = game("home", {cfg = {hours = 5}}); g.minute = 6 * 60 + 40; g.key.sleep(); g.run(6); expect(g.minute == 420 and g.day == 4, "sleep: until 07:00 at 06:40 is the next day")
g = game("home", {cfg = {burglars = 0}}); g.pos[7] = starlet(); g.at(-5296.0, 3524.5); g.action["Buy the home I am standing at"]()
expect(g.cash == 2500 and g.saved.owned.starlet, "home: bought for its price")
g.action["Good bed ($800)"](); g.action["Good bed ($800)"](); expect(g.cash == 1700 and g.said("has that already"), "home: furniture is bought once")
g.action["Rest at home"](); g.run(6); expect(g.out("slept").place == "bed" and g.out("slept").hours == 10, "home: a good bed counts a quarter more")
g.action["Eat at home"](); expect(g.said("has no kitchen"), "home: no meal without a kitchen")
g.action["Kitchen ($1200)"](); g.action["Eat at home"](); g.action["Eat at home"](); expect(g.out("fed").food == 0.7 and g.said("all for today"), "home: one meal a day")
g.cash = 5000; g.action["Safe ($1000)"](); g.action["Put money in"](); g.action["Put money in"](); expect(g.saved.safe == 2000 and g.cash == 2000, "home: money into the safe")
g.action["Sell this home"](); expect(g.saved.owned.starlet and g.said("empty the safe"), "home: not sold with money in the safe")
g.action["Take money out"](); g.action["Take money out"](); g.action["Take money out"](); expect(g.saved.safe == 0 and g.cash == 4000, "home: and out again, never more")
g.cash = 5000; g.action["Medicine cabinet ($900)"](); g.action["Open the medicine cabinet"](); g.run(3); expect(g.items[0xA059B91C] == 2 and g.items[0x3ADCAB33] == 1, "home: Gauze and Painkillers from the cabinet")
g.event("places_ask", {}); expect(#g.out("places").list == 11 and g.out("places").from == "Homes", "home: tells Map markers its places")
g = game("home", {cfg = {burglars = 100, rent = 0}, saved = {owned = {starlet = true}, extras = {starlet = {safe = true}}, safe = 1000, rent_day = 2}}); g.minute = 13 * 60; g.run(6)
expect(g.saved.safe < 1000 and g.saved.safe >= 700, "home: burglars open a safe without an alarm")
g = game("home", {cfg = {burglars = 100, rent = 0}, saved = {owned = {starlet = true}, extras = {starlet = {safe = true, alarm = true}}, safe = 1000, rent_day = 2}}); g.minute = 13 * 60; g.run(6)
expect(g.saved.safe == 1000, "home: an alarm keeps them away")
g = game("home", {saved = {owned = {starlet = true}, rent_day = 2}}); g.minute = 13 * 60; g.run(6); expect(g.cash == 5050, "home: rent comes in at noon")
g = game("home", {cfg = {fare = true}, saved = {owned = {yhotel = true}, doors = {yhotel = {x = 1960.78, y = 1590.8, z = 4}}}}); g.key.home(); g.run(14); expect(g.pos[7].x == 1960.78 and g.cash < 5000 and g.minute > 22 * 60, "home: a taxi home costs money and time")

-- ---------------------------------------------------------------------------------------------------- city traffic
local QUIET = {events = false, talk = false, rescue = false}
g = game("city-traffic", {cfg = QUIET}); g.drive(15); g.vehicle(60, 61, 0, 25); g.speed[60] = 12
g.key.flash(); g.run(3); local sum = 0; for _, v in ipairs(g.saved.drivers) do sum = sum + v end
expect(sum == 1 and g.beams >= 4, "traffic: a flash reaches the car ahead")
g = game("city-traffic", {cfg = QUIET}); g.drive(5); g.vehicle(60, 61, 0, -10); g.speed[60] = 5; g.run(9)
expect(g.said("you are in the way") and g.beams >= 6, "traffic: the one behind flashes when you creep")
g.run(8); expect(g.did("TASK_VEHICLE_DRIVE_TO_COORD 61") or g.did("BRING_VEHICLE_TO_HALT 60"), "traffic: and passes you or loses patience")
g = game("city-traffic", {cfg = QUIET}); g.drive(15); g.vehicle(60, 61, 0, -10); g.run(20); expect(g.beams == 0, "traffic: nobody minds at normal speed")
g = game("city-traffic", {cfg = QUIET}); g.drive(15); g.siren = true; g.vehicle(60, 61, 0, 30); g.run(3); expect(g.did("TASK_VEHICLE_DRIVE_TO_COORD 61"), "traffic: cars make way for a siren")
local function accident(cfg, was)
  local q = game("city-traffic", {cfg = cfg or QUIET}); q.drive(was or 15); q.vehicle(60, 61, 0, 4); q.run(1)
  q.touch[60] = true; q.speed[50] = 3; q.run(0.3); q.touch[60] = nil; q.speed[50], q.speed[7] = 0, 0; return q
end
g = accident(); expect(g.said("You hit a car"), "accident: noticed")
g.run(2); expect(g.car[61] == nil, "accident: the driver gets out"); g.car[7] = nil; g.at(0, 2); g.run(3)
expect(g.said("Settled") and g.cash == 4630 and g.out("deed").points == 2, "accident: settled in cash, " .. (5000 - g.cash))
local POLICY = {papers = {insured = false}, insured = {car = true}}      -- what Economy sends while you stand on the road
g = accident(); for _ = 1, 25 do g.event("economy", POLICY); g.run(0.1) end; g.car[7] = nil; g.at(0, 2); for _ = 1, 30 do g.event("economy", POLICY); g.run(0.1) end
expect(g.said("insurance pays") and g.cash == 4950, "accident: the insurance leaves $50")
g = accident(); g.run(2); g.cop[70] = true; g.person(70, 0, 180); g.at(0, 160); g.pos[50] = g.pos[7]; g.run(1)
expect(g.said("Hit and run") and g.out("points").points == 2 and g.cash < 4700, "accident: an officer sees you drive off")
g = accident(); g.cash = 5; g.run(2); g.car[7] = nil; g.at(0, 2); g.run(3); expect(g.said("can't pay"), "accident: no money, an angry driver")
g = accident({events = false, rescue = false}); g.run(2); g.car[7] = nil; g.at(0, 2); g.run(3)
expect(g.panel and g.panel.kind == "talk" and g.cash == 5000, "accident: the driver asks who pays")
g.choose("pay"); g.run(0.3); expect(g.said("Settled") and g.cash == 4630, "accident: you say you do")
g = accident(QUIET, 0); g.speed[60] = 0; expect(not g.said("You hit a car"), "accident: standing still is not your fault")
-- the game's own counters (ms since you hit a car, a person) and somebody on foot under your car
local HIT_CAR, HIT_PERSON = "PLAYER::_0x344BA8917949F47F", "PLAYER::_0xA165B007F6008060"
g = game("city-traffic", {cfg = QUIET, saved = {}}); g.native[HIT_CAR] = function() return 60000 end; g.drive(15); g.vehicle(60, 61, 0, 4); g.run(1); g.native[HIT_CAR] = function() return 100 end; g.hurt[60] = true; g.run(1)
expect(g.said("You hit a car"), "accident: the game's counter says so, nothing touches any more")
g = game("city-traffic", {cfg = QUIET}); g.native[HIT_CAR] = function() return 60000 end; g.drive(15); g.vehicle(60, 61, 0, 4); g.touch[60] = true; g.run(2)
expect(not g.said("You hit a car"), "accident: and when it says no, touching alone is none")
local function runOver(dead, more)
  local q = game("city-traffic", {cfg = QUIET}); q.drive(12); q.person(30, 0, 12); if more then more(q) end; q.run(1)
  q.native[HIT_PERSON] = function() return 50 end; q.hurt[30] = true; q.dead[30] = dead; q.pos[7].y = 10; q.run(0.3)
  q.native[HIT_PERSON] = nil; q.hurt = {}; q.speed[50], q.speed[7] = 0, 0; return q
end
g = runOver(); expect(g.said("You hit somebody. Get out and help") and g.did("TASK_STAND_STILL 30"), "person hit: noticed, they wait")
g.run(5); expect(g.cash == 5000, "person hit: sitting in the car is no help"); g.car[7] = nil; g.run(5)
expect(g.said("You helped them up: $460") and g.cash == 4540 and g.out("deed").points == 1 and g.out("made_good"), "person hit: four seconds next to them, the doctor's bill, nobody calls the police")
g.run(100); expect(g.saved.moods.hit == 1 and g.saved.moods.helped == 1, "person hit: once")
g = runOver(true); expect(g.said("they are dead"), "person hit: the scan leaves the dead out, they are found all the same"); g.car[7] = nil; g.run(5); expect(g.out("points").points == 6 and g.out("deed").points == -4, "person hit: called in, six points")
g = runOver(nil, function(q) q.cop[70] = true; q.person(70, 0, 150); q.native["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY"] = function() return true end end)
g.at(0, 110); g.run(1); expect(g.said("An officer saw it") and g.wanted == 1 and g.out("deed").points == -10, "person hit: driving off before an officer is a star")
local noted = 0; for seed = 1, 20 do g = runOver(); math.randomseed(seed); g.at(0, 110); g.run(1); if g.said("somebody noted your plate") then noted = noted + 1; expect(g.cash == 5000 - 460 - 750, "person hit: hit and run costs $750 on top") end end
expect(noted > 4 and noted < 16, "person hit: about every second time somebody noted the plate (" .. noted .. " of 20)")
g = runOver(nil, function(q) q.mission = true end); expect(not g.said("You hit somebody"), "person hit: not in missions")
g = runOver(nil, function(q) q.wanted = 1 end); expect(not g.said("You hit somebody"), "person hit: not while the police are after you")
g = runOver(); g.wanted = 1; g.run(1); g.at(0, 200); g.run(1); expect(g.cash == 5000 and not g.out("deed"), "person hit: a star for it: the police's now")
g = runOver(); g.stop(); expect(g.did("TASK_WANDER_STANDARD 30"), "person hit: switched off, they are given back")
g = game("city-traffic", {cfg = {rush = true, events = false, jams = false}}); g.minute = 8 * 60; g.run(1); expect(g.density == 1.6, "traffic: rush hour fills the streets")
local function event(part, kind, prepare, cfg)
  local q = game(part, {cfg = cfg or {events = false, traps = 0}}); prepare(q); q.action[kind](); return q
end
g = event("city-traffic", "Broken-down cars", function(q) q.vehicle(60, 61, 30, 0) end); g.at(28); g.run(6)
expect(g.said("got the car running") and g.cash > 5000 and g.out("deed").points == 4, "event: a broken-down car")
g = event("city-traffic", "Broken-down cars", function(q) q.vehicle(60, 61, 30, 0) end, {events = false, traps = 100}); g.at(26); g.run(1); g.rag[61] = true; g.run(1)
expect(g.said("It was a trap") and g.said("robber is down"), "event: a trap")
g = event("city-traffic", "Road rage", function(q) q.vehicle(60, 61, 20, 0) end); g.run(3); expect(g.line:find("Road rage"), "event: road rage starts")
g.car[61] = nil; g.run(2); expect(g.did("TASK_COMBAT_PED 61"), "event: the driver comes at you"); g.aim[61] = true; g.run(2); expect(g.said("thinks better"), "event: a gun ends it")
g = event("city-traffic", "Hitchhikers", function(q) q.drive(0); q.person(30, 40, 0) end); g.at(38); g.pos[50] = g.pos[7]; g.run(1); expect(g.did("TASK_ENTER_VEHICLE 30"), "event: the hitchhiker gets in")
g.car[30] = 50; g.run(1); g.at(500); g.pos[50] = g.pos[7]; g.run(1); expect(g.said("hitchhiker thanks you") and g.cash > 5000, "event: and pays for the ride")
g = event("city-traffic", "Hitchhikers", function(q) q.drive(0); q.person(30, 40, 0) end, {events = false, traps = 100}); g.at(38); g.run(1); g.car[30] = 50; g.run(1); g.speed[50] = 20; g.at(260); g.run(14)
expect(g.said("wants your money") and g.cash == 4850, "event: some hitchhikers rob you")
g = event("city-traffic", "Car thieves", function(q) q.vehicle(60, 61, 30, 0); q.cop[70] = true; q.person(70, 25, 0) end); g.engine = 0.1; g.car[61] = nil; g.run(1)
expect(g.said("the police take over") and g.did("TASK_ARREST_PED 70") and g.out("deed").points == 6, "event: an officer takes the car thief")
g = game("city-traffic", {cfg = {every = 0.5}}); g.vehicle(60, 61, 30, 0); g.event("event_running", {id = "street-life"}); g.run(5)
for _ = 1, 20 do g.event("event_running", {id = "street-life"}); g.run(3) end; expect(not g.said("event: "), "event: waits while another mod's event runs")
g.run(45); expect(g.said("event: "), "event: then one comes by itself")

-- ---------------------------------------------------------------------------------------------------- street life
local OFF = {events = false}
local function crowd(q) q.person(30, 10, 0); q.person(31, 20, 0); q.person(32, 45, 0) end
g = event("street-life", "Purse snatchers", crowd, OFF); g.pos[32].x = 60; g.at(59); g.run(1)
expect(g.said("You caught the purse snatcher") and g.cash > 5000 and g.saved.name.value == 55, "street: a thief is caught, the name gets better")
g = event("street-life", "Street fights", crowd, OFF); g.at(15); g.run(4); expect(g.said("talked them out"), "street: standing between them ends a fight")
g = event("street-life", "Street fights", crowd, OFF); g.aim[30] = true; g.run(1); expect(g.said("broke up the fight") and g.saved.name.value == 52, "street: a gun ends it too, and counts less")
g = event("street-life", "Muggers", crowd, OFF); g.key.yes(); g.run(0.5); g.pos[30].x = 5; g.run(1); expect(g.cash == 4940, "street: hand over $60")
g = event("street-life", "Muggers", crowd, OFF); g.pos[30].x = 1; g.run(6); expect(g.said("You were mugged") and g.cash < 5000, "street: mugged")
g = event("street-life", "Lost wallets", crowd, OFF); g.run(0.1); expect(g.lines.event.left:find("Someone lost a wallet"), "street: a wallet"); g.at(45); g.run(1); g.at(10); g.run(1); expect(g.said("owner thanks you"), "street: brought back")
g = event("street-life", "Lost wallets", crowd, OFF); g.key.yes(); g.at(45); g.run(1); g.key.yes(); g.run(1); expect(g.said("Somebody saw it") and g.saved.name.value == 42, "street: kept, and the name suffers")
g = event("street-life", "Somebody fainted", function(q) q.person(30, 20, 0) end, OFF); g.at(18); g.run(8); expect(g.said("back on their feet") and g.did("TASK_KNOCKED_OUT 30"), "street: first aid")
-- 2026-12-22: the game ended when a person far away was knocked out, so never far away, in a pause, or in a car
g = event("street-life", "Somebody fainted", function(q) q.person(30, 20, 0) end, OFF); g.at(-60); g.run(20); expect(not g.did("TASK_KNOCKED_OUT 30"), "street: nobody far away is knocked out")
g = event("street-life", "Somebody fainted", function(q) q.person(30, 20, 0); q.paused = true end, OFF); g.at(18); g.run(8); expect(not g.did("TASK_KNOCKED_OUT 30"), "street: nobody is knocked out while the game is paused")
g = event("street-life", "Lost tourists", function(q) q.person(30, 12, 0) end, OFF)
local goal = g.out("guide_to"); expect(goal and goal.from == "street-life", "street: Map markers is asked to lead the way"); g.at(goal.x, goal.y); g.pos[30] = {x = goal.x + 3, y = goal.y, z = 0}; g.run(1)
expect(g.said("tourist thanks you") and g.out("guide_off"), "street: the tourist is there")
g = event("street-life", "Hungry strangers", function(q) q.person(30, 10, 0) end, OFF); g.at(8); g.key.yes(); g.run(1); expect(g.cash == 4985 and g.saved.name.value == 57, "street: a meal for a stranger")
g = game("street-life", {cfg = OFF}); g.event("wanted_changed", {level = 2, was = 0}); g.run(1); expect(g.saved.name.value == 44, "street: stars cost reputation")
local helped = false
for seed = 1, 20 do
  local q = game("street-life", {seed = seed, cfg = OFF, saved = {name = {value = 90, streak = 0, best = 0}}}); crowd(q); q.action["Muggers"](); q.pos[30].x = 5; q.pos[31].x = 8; q.run(7)
  helped = helped or q.said("steps in")
end
expect(helped, "street: with a good name somebody steps in")
g = game("street-life", {cfg = {every = 0.5}}); crowd(g); g.wanted = 1; g.run(90); expect(not g.said("event: "), "street: nothing by itself while wanted")
local function eventAt(x, y)  -- the same crowd at another place: does something begin by chance?
  local q = game("street-life", {cfg = {every = 0.5}}); crowd(q)
  for _, at in pairs(q.pos) do at.x, at.y = at.x + x, at.y + y end
  q.run(90); return q.said("event: ")
end
expect(eventAt(500, 500), "street: something happens by itself in the streets")
expect(not eventAt(-2900, -2860) and not eventAt(-5165, 1655), "street: nothing by itself in the prison yards")
g.wanted = 0; g.run(60); expect(g.said("event: "), "street: something happens later"); g.stop(); expect(g.status["Now"]() == "Nothing going on", "street: stops cleanly")

-- ---------------------------------------------------------------------------------------------------- map markers
g = game("map-markers"); g.action["Mark this spot"](); g.text = "Hideout"; g.action["Give it a name"](); g.choice["Colour"][2](5)
expect(g.saved.spots[1].name == "Hideout" and g.saved.spots[1].colour == 5, "markers: name and colour are kept")
g.action["Mark my waypoint"](); expect(#g.saved.spots == 2 and g.saved.spots[2].x == 500, "markers: a waypoint becomes a marker")
g.action["Lead me there"](); g.run(0.5); expect(math.abs(g.arrow - 90) < 0.1, "markers: the arrow points east for a place in the east (" .. tostring(g.arrow) .. ")")
g.at(495); g.run(0.5); expect(g.said("You are there"), "markers: arrived")
g.event("places", {from = "Clinics", list = {{name = "St. Vitus", x = 100, y = 0}, {name = 5}, "x"}}); expect(g.choice["Place"] and g.choice["Place"][1][1] == "St. Vitus (Clinics)" and #g.choice["Place"][1] == 1, "markers: places of other mods are listed, broken ones left out")
g.event("guide_to", {name = "Goal", x = 0, y = 900, from = "street-life"}); g.run(0.2); expect(math.abs(g.arrow) < 40, "markers: another mod may lead"); g.event("guide_off", {from = "street-life"}); expect(g.status["Leading you to"]() == "nowhere", "markers: and stop")
g.pos[50] = {x = 9, y = 9, z = 0}; g.event("left_vehicle", {}); expect(g.saved.car.x == 9, "markers: the car's place is kept"); g.event("entered_vehicle", {}); expect(g.saved.car == false, "markers: and forgotten when you drive")
g.event("left_vehicle", {}); g.car[7], g.seat[77] = 77, 500; g.event("entered_vehicle", {}); g.pos[50] = {x = 500, y = 500, z = 0}; g.event("left_vehicle", {}); expect(g.saved.car and g.saved.car.x == 9, "markers: a cab somebody else drives is not your car"); g.car[7], g.seat[77] = nil, nil
g = game("map-markers", {saved = {spots = {{x = 1, y = 2, z = 3}}}}); expect(#g.choice["Marker"][1] == 1, "markers: spots of the old version still work")
g.run(1); expect(#g.places > 2000 and g.places[1].name and g.places[1].icon, "markers: every place goes to the world map (" .. #g.places .. ")")

-- ---------------------------------------------------------------------------------------------------- needs: weather, cold, fitness
local function pass(h, minutes)                    -- the game's clock goes on, ten minutes a step
  for _ = 1, minutes // 10 do
    h.minute = h.minute + 10
    if h.minute >= 1440 then h.minute, h.day = h.minute - 1440, h.day + 1 end
    h.run(0.4)
  end
end
g = game("needs"); g.minute = 10 * 60; g.rain = 1; g.run(1); pass(g, 90)
expect(g.status.Clothes() == "soaked" and g.status.Cold() == "no", "needs: an hour and a half of rain soaks you")
pass(g, 200); expect(g.said("You caught a cold") and g.out("body").cold > 40, "needs: hours in the rain bring a cold")
g.rain = 0; pass(g, 200); expect(g.status.Clothes() == "dry", "needs: clothes dry again")
local before = g.out("body").cold
g.event("slept", {hours = 8, place = "home"}); g.run(3); expect(g.out("body").cold <= before - 15, "needs: sleep shortens a cold")
g.event("medicine", {cold = 999}); g.run(3); expect(g.said("Your cold is gone") and g.out("body").cold == 0, "needs: medicine ends it")
local COLD, WARM = "MISC::_0x40221393C9671267", "MISC::_0x95870E1A0ED5FA36"
local function wear(warm, jacket, set) local q = game("needs", {saved = {cfg = set or {mode = 2, pace = 2}}}); q.minute = 10 * 60; q.outfit = warm and {pieces = 4, known = 4, warm = warm, jacket = jacket} or nil; return q end
local function soaked(warm, jacket, set, minutes) local q = wear(warm, jacket, set); q.rain = 1; q.run(1); pass(q, minutes); return q end
g = soaked(.42, false, nil, 30); local plain = g.out("body").wet; g = soaked(.75, true, nil, 30); expect(g.out("body").wet < plain, "clothes: a jacket keeps the rain off for longer (" .. plain .. ", " .. g.out("body").wet .. ")")
local function hoursToCold(warm, set) local q = wear(warm, false, set); q.rain = 1; q.run(1); for i = 1, 60 do pass(q, 10); if q.said("You caught a cold") then return i end end return 99 end
local bare, usual, thick, unread = hoursToCold(.05), hoursToCold(.42), hoursToCold(.9), hoursToCold(nil); expect(bare < usual and usual < thick, "clothes: light ones bring the cold sooner, warm ones later (" .. bare .. ", " .. usual .. ", " .. thick .. ")")
expect(math.abs(unread - usual) <= 1, "clothes: not readable, as before (" .. unread .. ")"); expect(math.abs(hoursToCold(.05, {mode = 2, pace = 2, clothes = false}) - unread) <= 1, "clothes: can be switched off")
local function thirst(warm) local q = wear(warm, true); q.minute = 12 * 60; q.run(1); pass(q, 120); return q.saved.who_7 and q.saved.who_7.drink end
g = wear(.05, false, {mode = 2, pace = 2, game = true}); g.native[COLD] = function() return true end; g.run(1); pass(g, 400); expect(g.said("put something warm on") and g.out("body").cold == 0, "clothes: a cold day in light ones, you freeze but don't fall ill")
g = wear(.8, true, {mode = 2, pace = 2, game = true}); g.native[COLD] = function() return true end; g.run(1); pass(g, 400); expect(not g.said("put something warm on") and g.status.Clothes() == "dry, warm clothes", "clothes: warm ones on a cold day are fine")
g = game("needs"); g.minute = 10 * 60; g.rain = 1; g.inside = 9; g.run(1); pass(g, 400); expect(g.out("body").cold == 0 and g.status.Clothes() == "dry", "needs: no cold under a roof")
g = game("needs"); g.minute = 10 * 60; g.rain = 1; g.drive(20); g.run(1); pass(g, 400); expect(g.out("body").cold == 0, "needs: no cold in a car")
g = game("needs"); g.run(1); g.event("slept", {hours = 3, place = "rain"}); g.run(3); expect(g.out("body").cold == 48, "needs: a night in the rain is a cold")
g = game("needs"); g.minute = 10 * 60; g.sprint = true; g.run(1); local fit = g.out("body").fit; pass(g, 200); expect(g.out("body").fit > fit + 5, "needs: running makes you fitter")
g.sprint = false; fit = g.out("body").fit; pass(g, 4320); expect(g.out("body").fit < fit and g.out("body").fit > fit - 8, "needs: days without lower it slowly")
g = game("needs"); g.run(1); g.event("day_ask", {}); expect(g.out("day_line").from == "Body" and g.out("day_line").text:find("food 80 %%, water 80 %%, fitness 30"), "needs: answers the morning report")

-- Needs and Status effects never set the same value against each other.
local DEP, REC = "PED::_SET_STAMINA_DEPLETION_MULTIPLIER", "PED::_SET_STAMINA_RECHARGE_MULTIPLIER"
local BODY = {fit = 100, cold = 40, chill = 0, food = .6, drink = .6, rest = .6}
g = game("needs", {saved = {who_7 = BODY}}); g.run(2)
expect(math.abs(g.put[DEP] - 0.8) < 1e-9 and math.abs(g.put[REC] - 0.7) < 1e-9, "body: alone, Needs sets fitness and the cold itself")
g = game("needs", {saved = {who_7 = BODY}, better = {running = function() return true end}}); g.run(2)
expect(g.put[DEP] == nil and g.put[REC] == nil, "body: with Status effects it leaves both to that part")
local LV = {food = .6, drink = .6, rest = .6}
g = game("effects", {better = {level = function(k) return LV[k] end}}); g.event("body", {fit = 100, cold = 40, on = true}); g.run(2)
expect(math.abs(g.put[DEP] - 0.8) < 1e-9 and math.abs(g.put[REC] - 0.7) < 1e-9, "body: Status effects sets them")
g.run(9); expect(g.put[DEP] ~= 1.0, "body: nine quiet seconds (you sleep) change nothing")
g.run(8); expect(g.put[DEP] == 1.0 and g.put[REC] == 1.0, "body: Needs gone, both are given back")
g.event("body", {fit = 100, cold = 0, on = false}); g.run(2); expect(g.put[DEP] == 1.0, "body: Display only changes nothing")

-- ---------------------------------------------------------------------------------------------------- the morning report
g = game("home", {saved = {owned = {starlet = true}, rent_total = 300, report_rent = 100}}); g.key.sleep(); g.run(4.5)
g.event("day_line", {from = "Money", text = "open bills $120"}); g.run(4)
expect(g.out("day_ask") and g.status.Money() == "open bills $120" and g.status.Homes():find("rent since last time $200", 1, true), "report: asks after you wake and keeps the answers")
expect(g.said("morning report: Money: open bills $120 | Homes:"), "report: in its order, once")
g = game("home", {cfg = {report = false}}); g.key.sleep(); g.run(9); expect(not g.out("day_ask"), "report: can be switched off")
g = game("street-life"); g.event("deed", {points = 8}); g.event("day_ask", {}); expect(g.out("day_line").text:find("58 of 100 (+8)", 1, true), "report: the street says what changed")

-- ---------------------------------------------------------------------------------------------------- nerves and looks
g = game("needs"); g.minute = 600; g.run(2); expect(g.out("body").stress == 0 and g.out("body").look == 100, "nerves: calm and clean at first")
g.shoots = true; g.run(50); g.shoots = false; expect(g.out("body").stress >= 55 and g.said("nerves are fraying"), "nerves: a long fight frays them")
g.aiming = true; g.run(3); expect((g.sways or 0) == 0, "nerves: the view stays yours while you aim")      -- since 2026-12-30: turning it froze the weapon
local s0 = g.out("body").stress; g.event("calm", {by = 0.2}); g.run(3); expect(g.out("body").stress <= s0 - 19, "nerves: company calms")
g.event("slept", {hours = 8, place = "home"}); g.run(3); expect(g.out("body").stress == 0, "nerves: a night settles them")
g = game("needs", {saved = {who_7 = {stress = 0.9, rest = 0.2, food = 0.8, drink = 0.8}}}); g.minute = 600; g.run(1); g.event("slept", {hours = 4, place = "street"}); expect(g.said("slept badly"), "nerves: frayed, you sleep badly")
g = game("needs", {saved = {cfg = {mode = 1}, who_7 = {stress = 0.9}}}); g.aiming = true; g.run(5); expect(not g.shakes, "nerves: Display only shakes nothing")
g = game("needs"); g.minute = 600; g.health = 200; g.run(2); g.health = 100; g.run(3); expect(g.out("body").blood == 75 and g.status["You look"]():find("bloody"), "looks: a wound leaves blood")
g.action["Pay for a shower ($10)"](); g.run(3); expect(g.out("body").blood == 0 and g.cash == 4990, "looks: a shower washes it off")
g = game("needs"); g.minute = 600; g.run(1); pass(g, 4320); local lk = g.out("body").look; expect(lk < 45, "looks: days without a wash show (" .. lk .. ")"); g.swims = true; pass(g, 30); expect(g.out("body").look > lk, "looks: a swim helps")
g = game("effects"); g.event("body", {fit = 0, cold = 0, stress = 70, on = true}); g.run(2); expect(g.status.Active():find("Stressed"), "nerves: shown among the effects")
g = game("home", {saved = {owned = {starlet = true}}}); g.pos[7] = starlet(); g.at(-5296.0, 3524.5); g.action["Take a shower"](); g.run(4); expect(g.out("washed"), "looks: the shower at home")

-- ---------------------------------------------------------------------------------------------------- gangs
local GANG = {[31] = "g_m_m_san4san_casual_00", [32] = "g_f_m_san4san_00", [33] = "g_m_m_fro_barbw_00"}
local function hood(o) local h = game("street-life", o or {cfg = {events = false}}); h.model = GANG; h.person(31, 8); h.person(32, 10); h.person(33, 6); h.run(3); return h end
g = hood(); expect(g.said("You met people of San4San") and g.saved.gangs.san4san.v == 50 and not g.saved.gangs.fro, "gangs: met, and shop people are no gang")
g.action["Give the gang near you $200"](); g.action["Give the gang near you $200"](); expect(g.saved.gangs.san4san.v == 60 and g.cash == 4800, "gangs: one present a day")
g.touch[31] = true; g.run(3); g.run(5); expect(g.saved.gangs.san4san.v == 48, "gangs: hurting one costs twelve, once")
g = hood({cfg = {events = false, anger = 100}, saved = {gangs = {san4san = {v = 10}}}}); expect(g.did("TASK_COMBAT_PED 31") and g.said("come for you"), "gangs: hostile ones attack")
g.run(60); expect(g.did("TASK_WANDER_STANDARD 31"), "gangs: and give up later")
g = game("street-life", {cfg = {events = false, anger = 100}, saved = {gangs = {san4san = {v = 10}}}}); g.model = GANG; g.mission = true; g.person(31, 8); g.run(5); expect(not g.did("TASK_COMBAT_PED 31"), "gangs: not in missions")
g = hood({cfg = {events = false}, saved = {gangs = {san4san = {v = 90}}}}); g.person(40, 5); g.fights = {[40] = true}; g.run(3); expect(g.did("TASK_COMBAT_PED 31") and g.said("step in for you"), "gangs: friends step in")
g.action["Ask them for a favour"](); g.action["Ask them for a favour"](); expect(g.cash == 5300 and g.saved.gangs.san4san.v == 85, "gangs: a favour once a day")
g.event("places_ask", {}); expect(g.out("places").from == "Gangs" and g.out("places").list[1].name:find("San4San"), "gangs: on the map")
g = hood(); g.action["Parcels for a gang"](); local to = g.out("guide_to"); expect(to and g.said("event: parcel"), "gangs: a parcel")
g.at(to.x, to.y); g.run(1); expect(g.cash > 5000 and g.saved.gangs.san4san.v == 58, "gangs: delivered, paid and remembered")
g = game("street-life", {cfg = {events = false}}); g.person(41, 4); g.event("body", {look = 20, blood = 80}); g.run(1); expect(g.did("TASK_FLEE_PED 41"), "looks: people get away from blood")
expect(g.status["Rewards now"]() == "75 %", "looks: and you earn a quarter less (" .. g.status["Rewards now"]() .. ")")

-- ---------------------------------------------------------------------------------------------------- businesses
g = game("business", {cfg = {robbers = 0}}); g.minute = 10 * 60; g.cash = 20000; g.action["Open it where I stand"]()
expect(#g.saved.shops == 1 and g.cash == 17500, "business: a food stand for $2,500")
g.action["Open it where I stand"](); expect(#g.saved.shops == 1 and g.said("too close"), "business: not two at one place")
g.run(2); pass(g, 300); local shop = g.saved.shops[1]; expect(shop.till > 60 and shop.till < 180 and shop.stock < 0.5, "business: five hours earn about $110 ($" .. shop.till .. ")")
local had = g.cash; local t0 = shop.till; g.action["Collect the till here"](); expect(g.cash == had + t0 and shop.till == 0, "business: the till is collected on the spot")
g.minute = 22 * 60; g.run(2); shop.till = 0; pass(g, 180); expect(shop.till == 0, "business: closed at night")
shop.stock = 0; g.action["Order goods"](); expect(shop.order == 3, "business: goods ordered"); pass(g, 200); expect(shop.stock > 0.9 and not shop.order, "business: and there three hours later")
shop.stock = 0; shop.till = 0; g.minute = 12 * 60; g.run(2); pass(g, 120); expect(shop.till == 0, "business: no goods, no income")
g.action["Hire a manager ($2500)"](); shop.till = 400; had = g.cash; g.minute = 7 * 60 + 30; g.run(2); pass(g, 60); expect(g.said("manager brings you $340"), "business: the manager brings 85 %")
g.at(500); g.action["Collect the till here"](); expect(g.said("stand at one of your"), "business: not from afar")
g = game("business", {cfg = {robbers = 2400}, saved = {shops = {{kind = "bar", name = "Bar", x = 300, y = 0, z = 0, stock = 1, till = 4000}}}}); g.minute = 12 * 60; g.run(2); pass(g, 60)
expect(g.said("Bar is being robbed"), "business: robbers"); g.at(290); g.run(2); expect(g.saved.stats.saved == 1 and g.saved.shops[1].till == 4000, "business: there in time, the till is safe")
g.at(0); pass(g, 60); g.run(200); expect(g.saved.stats.robbed == 1 and g.saved.shops[1].till < 2100, "business: too late, most of it is gone")
g.event("day_ask", {}); expect(g.out("day_line").from == "Business", "business: in the morning report")
g = game("business", {saved = {shops = {{kind = "bar", name = "Bar", x = 0, y = 0, z = 0, stock = 1, till = 100}}}}); g.action["Sell it"](); expect(#g.saved.shops == 1 and g.said("Press Sell it again"), "business: it asks before it sells"); g.action["Sell it"](); g.run(3); expect(#g.saved.shops == 0 and g.cash == 5000 and g.bank == 7100, "business: sold for more than a wallet takes at once: all of it into the account ($" .. g.bank .. ")")
do local list, sums = g.ledger{from = "business", pot = "bank", max = 1}      -- the account book of the stand-in: what the menu would have written
  expect(#list == 1 and list[1].sum == 7100 and list[1].why == "Sold: Bar" and list[1].waits == nil and sums.bank == 7100 and sums.count == 1 and sums.waits == 0, "business: the sale stands in the account book, once (" .. tostring(list[1] and list[1].why) .. ")")
  local _, all = g.ledger{max = 0}; expect(all.cash == 0 and all.bank == 7100, "business: and nothing else was booked")
end

g = game("business", {saved = {shops = {{kind = "food", name = "Food stand", x = 0, y = 0, z = 0, stock = 0, till = 0}}}}); g.minute = 12 * 60; g.cash = 5000
g.action["Fetch the goods myself, half price"](); local to = g.out("guide_to"); expect(to and math.sqrt(to.x ^ 2 + to.y ^ 2) > 200, "business: a dealer to drive to")
g.action["Order goods"](); expect(g.cash == 5000 and g.said("fetching them yourself"), "business: not ordered and fetched at once")
g.at(to.x, to.y); g.run(2); expect(g.said("come with one") and g.cash == 5000, "business: loaded only into a car")
g.drive(0); g.run(2); expect(g.cash == 5000 - 90, "business: half price at the dealer ($" .. 5000 - g.cash .. ")")
g.at(0, 0); g.car[7] = nil; g.run(2); expect(g.saved.shops[1].stock == 0, "business: the goods are in the car"); g.drive(0); g.run(2)
expect(g.saved.shops[1].stock > 0.95 and g.said("full again"), "business: brought back, the shelves are full")
g.action["Make it bigger"](); expect(g.cash == 4910 - 1500 and g.saved.shops[1].level == 1, "business: bigger for $1,500")
g.saved.shops[1].till, g.saved.shops[1].stock = 0, 1; g.run(2); pass(g, 300); expect(g.saved.shops[1].till > 100, "business: more income ($" .. g.saved.shops[1].till .. ")")
g.cash = 20000; g.action["Make it bigger"](); g.action["Make it bigger"](); expect(g.saved.shops[1].level == 2 and g.cash == 17000 and g.said("as big as it gets"), "business: twice at most")
g = game("business", {saved = {shops = {{kind = "food", name = "Food stand", x = 0, y = 0, z = 0, stock = 0, till = 0}}}}); g.event("place_found", {["for"] = "business", list = {{name = "Ammu-Nation", kind = "shop", x = 400, y = 10}}})
g.action["Fetch the goods myself, half price"](); expect(g.out("guide_to").name == "Ammu-Nation", "business: a real shop when Map markers knows one"); g.run(901); expect(g.said("dealer has gone"), "business: and 15 minutes for it")

-- ---------------------------------------------------------------------------------------------------- friends
g = game("friends", {cfg = {luck = 100, calls = 0}}); g.minute = 12 * 60; g.action["Get to know the person next to me"](); expect(g.said("stand next to somebody"), "friends: nobody there")
g.person(30, 2); g.action["Get to know the person next to me"](); expect(#g.saved.friends == 1 and g.saved.friends[1].v == 25, "friends: a number")
g.action["Get to know the person next to me"](); expect(#g.saved.friends == 1, "friends: not the same person twice")
g.action["Meet up"](); local spot = g.out("guide_to"); expect(spot and g.said("waits for you"), "friends: a place to meet")
g.at(spot.x, spot.y); g.run(10); expect(g.did("TASK_FOLLOW_TO_OFFSET_OF_ENTITY 90"), "friends: they come along on foot")
g.pos[90] = {x = spot.x + 1, y = spot.y, z = 0}; g.drive(0); g.run(12); expect(g.did("TASK_ENTER_VEHICLE 90"), "friends: and get into your car")
g.car[7] = nil; g.run(250); expect(g.saved.friends[1].v > 35 and g.saved.friends[1].times == 1 and g.released == 90 and g.out("calm"), "friends: four minutes later you are friends (" .. g.saved.friends[1].v .. ")")
g.action["Meet up"](); g.run(485); expect(g.said("waited for nothing"), "friends: stood up")
g.saved.friends[1].v = 85; g.action["Ask for money"](); g.action["Ask for money"](); expect(g.cash == 5400, "friends: $400, once a day")
local v = g.saved.friends[1].v; pass(g, 1440 * 6); expect(g.saved.friends[1].v < v and g.saved.friends[1].v > v - 7, "friends: days without them cost a little")
g.saved.friends[1].v = 1; pass(g, 1440 * 3); expect(#g.saved.friends == 0 and g.said("too long"), "friends: forgotten")
g = game("friends", {cfg = {calls = 5}, saved = {friends = {{name = "Kim", model = "0x1E", v = 50, day = 3, times = 1}}}}); g.minute = 12 * 60; g.run(302); expect(g.panel and g.panel.spec.name == "Kim", "friends: they call"); g.key.answer(); expect(g.out("guide_to").name == "Kim" and not g.panel, "friends: yes, by the key of the part")
g.nospawn = true; g.at(g.out("guide_to").x, g.out("guide_to").y); g.run(5); expect(g.said("experimental spawning ON"), "friends: without spawning it says why")
local function kim() local q = game("friends", {cfg = {calls = 5}, saved = {friends = {{name = "Kim", model = "0x1E", v = 50, day = 3, times = 1}}}}); q.minute = 12 * 60; q.run(302); return q end
g = kim(); g.choose("yes"); expect(g.out("guide_to").name == "Kim", "friends: yes, on the panel")
g = kim(); g.choose("no"); expect(g.said("Another time") and g.saved.friends[1].v == 50, "friends: no costs nothing")
g = kim(); g.choose(nil, "timeout"); expect(g.saved.friends[1].v == 49 and not g.out("guide_to"), "friends: not answering costs a little")
-- the questions of street life, on the panels (2026-12-22)
g = event("street-life", "Muggers", crowd, OFF); g.pos[30].x = 8; g.run(0.3); expect(g.panel and g.panel.kind == "call", "street: the mugger asks"); g.choose("yes"); g.run(0.2); expect(g.cash == 4940 and not g.panel, "street: yes hands over $60")
g = event("street-life", "Muggers", crowd, OFF); g.pos[30].x = 8; g.run(0.3); g.choose("no"); g.run(0.3); expect(g.cash == 5000 and not g.panel, "street: no is asked once")
g = event("street-life", "Muggers", crowd, OFF); g.pos[30].x = 8; g.run(0.3); g.action["End the event"](); expect(not g.panel, "street: the question goes with the event")
g = event("street-life", "Hungry strangers", function(q) q.person(30, 10, 0) end, OFF); g.run(1); expect(not g.panel, "street: nobody asks from afar"); g.at(8); g.run(0.3)
expect(g.panel and g.panel.kind == "talk", "street: next to them they talk"); g.choose("yes"); g.run(0.3); expect(g.cash == 4985, "street: the meal, chosen")
g = event("street-life", "Lost wallets", crowd, OFF); g.at(45); g.run(1); g.choose("yes"); g.run(1); expect(g.said("Somebody saw it"), "street: the money kept, chosen")
g = game("friends", {cfg = {calls = 0}, saved = {friends = {{name = "Kim", model = "0x1E", v = 50, day = 3, times = 1}}}}); g.action["Meet up"](); g.at(g.out("guide_to").x, g.out("guide_to").y); g.run(3); g.wanted = 2; g.run(2)
expect(g.said("nothing to do with the police") and g.saved.friends[1].v == 42, "friends: not with the police behind you")
local function kim(cfg) return game("friends", {cfg = cfg, saved = {friends = {{name = "Kim", model = "0x1E", v = 50, day = 3, times = 1}}}}) end
g = kim({calls = 0}); g.minute = 12 * 60; g.run(1); local find = g.out("place_find"); expect(find and find["for"] == "friends" and #find.kinds == 3, "friends: ask Map markers for real places")
g.event("place_found", {["for"] = "friends", list = {{name = "Ocean Grill", kind = "food", x = 300, y = 0}}}); g.action["Meet up"]()
expect(g.said("Ocean Grill, eight minutes") and g.out("guide_to").x == 300, "friends: meet at a real place")
g.at(300, 0); g.run(4); expect((g.spoken or ""):find("90 greet_friendly"), "friends: they greet you out loud"); g.run(60)
expect(g.out("fed") and g.out("fed").food == 0.45 and g.said("I'm buying"), "friends: eating together feeds you")
g = kim({calls = 0}); g.action["Talk on the phone"](); g.action["Talk on the phone"](); expect(g.saved.friends[1].v == 52 and g.said("talked today already"), "friends: a talk on the phone, once a day")

-- ---------------------------------------------------------------------------------------------------- real places
g = game("map-markers"); g.at(1900, 1150); g.event("place_find", {["for"] = "x", kinds = {"food"}, from = 0, to = 500}); local found = g.out("place_found")
expect(found and found["for"] == "x" and #found.list > 3 and #found.list <= 12 and found.list[1].kind == "food", "places: the nearest cafes for another mod")
local function kind(name) for i, k in ipairs(g.choice["What are you looking for"][1]) do if k == name then g.choice["What are you looking for"][2](i); return end end error("no kind " .. name) end
kind("Sights and nature"); expect(#g.choice["The nearest ten"][1] == 10, "places: ten sights to choose from")
g.action["Lead me to this place"](); expect(g.status["Leading you to"]() ~= "nowhere", "places: led there")
g.event("place_find", {["for"] = "x", kinds = {"help"}, from = 0, to = 1e6}); found = g.out("place_found"); local whats = {}
for _, s in ipairs(found.list) do whats[s.what] = true; assert(s.kind == "help" and s.ground, "place_found: kind and ground") end
expect(#found.list == 12 and whats.police and (whats.hospital or whats.fire), "places: the old group help still answers, with the exact kind")
g.event("place_find", {["for"] = "x", kinds = {"hospital", "bank"}, from = 0, to = 1e6}); found = g.out("place_found")
for _, s in ipairs(found.list) do assert(s.kind == s.what and (s.kind == "hospital" or s.kind == "bank"), "place_found: the kinds asked for") end; expect(#found.list == 12, "places: exact kinds can be asked for")

-- the file itself: every line is read, every kind has places, none is unknown to the part
do
  local f = assert(io.open(root .. "/parts/map-markers/places.txt", "rb")); local text = f:read("a"); f:close()
  local kinds, lines, bad = {}, 0, 0
  for line in text:gmatch("[^\n]+") do if line:sub(1, 1) ~= "#" then
    local k, x, y, z, name = line:match("^([a-z]+)|(%-?[%d%.]+)|(%-?[%d%.]+)|(%d+%.?%d*)|([^|\r]+)$"); lines = lines + 1
    if k and math.abs(tonumber(x)) < 12000 and math.abs(tonumber(y)) < 12000 and tonumber(z) < 600 and #name >= 3 then kinds[k] = (kinds[k] or 0) + 1 else bad = bad + 1 end
  end end
  expect(bad == 0 and lines > 2000, "places.txt: every line fits (" .. lines .. ")")
  local n = 0; for _ in pairs(kinds) do n = n + 1 end; g = game("map-markers"); expect(n == #g.choice["What are you looking for"][1], "places.txt: the part knows its " .. n .. " kinds, and each has places")
  expect(kinds.hospital >= 12 and kinds.police >= 15 and kinds.fire >= 10 and kinds.bank >= 20 and kinds.gas >= 20 and text:find("CC BY 4.0", 1, true), "places.txt: hospitals, police, fire, banks, fuel; the licence is in its head")
end

-- symbols in the world: a camera that sees everything east of you, 200 m across the screen
g = game("map-markers"); g.at(-1090, 912)       -- west of the hospital in Rockridge
g.eye = function(x, y, z) assert(z == z, "a height"); if x < g.pos[7].x then return nil end return 0.62 + (y - g.pos[7].y) / 1000, 0.3 end
g.run(1); local cross; for _, i in ipairs(g.icons) do if i.name == "cross" then cross = i end end
expect(cross and #g.icons <= 4 and cross.plate & 0xFFFFFF00 == 0xE5484D00 and cross.plate & 0xFF > 60, "symbols: a cross over the hospital, a handful at most (" .. #g.icons .. ")")
local ten = g.eye; g.eye = function() return 0.5, 0.5 end; g.run(1); expect(#g.icons == 0, "symbols: nothing in the middle of the view")
g.eye = ten; g.set.symbols(false); g.run(1); expect(#g.icons == 0, "symbols: off"); g.set.symbols(true)
kind("Hospitals"); g.toggle["Show their symbol when I am near"][2](false); g.run(1); cross = nil; for _, i in ipairs(g.icons) do if i.name == "cross" then cross = i end end
expect(not cross and g.saved.kinds.hospital.see == false, "symbols: a kind can be switched off, and that is kept")
g.action["Lead me to this place"](); g.run(1); expect(g.icons[1] and g.icons[1].name == "cross", "symbols: the place you are led to always has its own")
g.event("guide_off", {}); g.action["Stop leading me"](); g.event("guide_to", {name = "Goal", x = -900, y = 912, z = 3, from = "x"}); g.run(1); expect(g.icons[1].name == "flag", "symbols: another mod's goal has a flag")
g.at(3e5, 3e5); g.action["Stop leading me"](); g.run(1); expect(#g.icons == 0, "symbols: far from everything there is none")
g = game("map-markers"); g.at(0, 0); g.yaw = math.pi / 2; g.event("guide_to", {name = "West", x = -900, y = 0, from = "x"}); g.run(0.2)
expect(math.abs(g.arrow) < 0.1, "markers: looking west (the camera's turn comes in radians) the arrow to a place in the west points up")

-- whole kinds on the map
local function onMap() local n, by = 0, {}; for _, m in pairs(g.map) do if m.sprite then n = n + 1; by[m.sprite] = (by[m.sprite] or 0) + 1 end end return n, by end
g = game("map-markers", {without = "map_places"}); g.at(-1090, 912); kind("Hospitals"); g.toggle["Show them on the map"][2](true); g.run(4)
local n, by = onMap(); expect(n == 10 and by.BLIP_MISSION_AMBULANCE == 10, "map: the ten nearest hospitals"); local before = g.marks
g.run(5); g.at(-1190, 912); g.run(3); expect(g.marks == before, "map: nothing is made again while you stay around")
for _, k in ipairs({"Police", "Fuel stations", "Banks", "Bars", "Shops"}) do kind(k); g.toggle["Show them on the map"][2](true) end; g.run(12)
n = onMap(); expect(n == 40, "map: never more than forty (" .. n .. ")")
g.at(-6800, -100); g.run(12); n = onMap(); expect(n == 40, "map: the markers follow you across the country (" .. n .. ")")
g.set.icons(false); g.run(12); n = onMap(); expect(n == 0 and next(g.map), "map: plain markers without the game's icons"); g.set.icons(true); g.run(12)
g.action["Take all kinds off the map"](); g.run(2); expect(not next(g.map) and g.saved.kinds.police.map == false, "map: all off")
kind("Police"); g.full = true; g.toggle["Show them on the map"][2](true); g.run(5); expect(g.said("takes no more markers") and not next(g.map), "map: a full map is said once, not tried for ever")
g = game("map-markers", {without = "map_places", saved = {kinds = {gas = {see = false, map = true, colour = 5}, nonsense = 4}}}); g.at(-1090, 912); g.run(3); n, by = onMap(); expect(by.BLIP_STORE_GAS_STATION == 10, "map: what you chose is there after a restart")
g.stop(); expect(not next(g.map), "map: stopping takes the markers away")
g = game("home"); g.mission = true; g.key.sleep(); g.run(6); expect(not g.out("slept") and g.said("not in a mission"), "sleep: not in a mission")
g = game("street-life", {cfg = {events = false}}); local was = g.saved.name and g.saved.name.value or 50; g.event("city_job_done", {}); g.run(1); expect(g.saved.name and g.saved.name.value == was + 3, "street: a job for the city is good for your name")

-- ---------------------------------------------------------------------------------------------------- documents and stations
g = game("map-markers"); g.at(-600, 350); g.event("place_find", {["for"] = "c", kinds = {"transport"}, words = {"station"}, from = 0, to = 100000, most = 40}); found = g.out("place_found")
local all = #found.list > 12; for _, s in ipairs(found.list) do all = all and s.name:lower():find("station") ~= nil end
expect(all and #found.list <= 40, "real places: " .. #found.list .. " stations, no other word"); expect(math.abs(found.list[1].x + 626) < 5, "real places: the nearest first: " .. found.list[1].name)
g.event("place_find", {["for"] = "c", kinds = {"transport"}, words = {5, {}}, from = 0, to = 100000, most = "x"}); expect(#g.out("place_found").list <= 12, "real places: nonsense breaks nothing")
g = game("home", {cfg = {burglars = 0}}); g.event("docs_ask", {}); expect(#g.out("docs").list == 0, "deed: none without a home")
g.pos[7] = starlet(); g.at(-5296.0, 3524.5); g.action["Buy the home I am standing at"](); g.event("docs_ask", {}); local deed = g.out("docs").list[1]
expect(#g.out("docs").list == 1 and deed.name:find("Starlet") and g.out("mail").path == "d:home|" .. deed.id, "deed: with a letter that leads to it: " .. deed.name)
g.action["Good bed ($800)"](); g.event("docs_ask", {}); deed = g.out("docs").list[1]; local bed; for _, i in ipairs(deed.items) do if i.text:lower():find("bed") and i.right == "$800" then bed = true end end
expect(bed, "deed: the furniture is in it"); g.event("doc_do", {from = "home", id = deed.id, act = "way"}); expect(g.out("guide_to").name:find("Starlet"), "deed: leads the way")
g.action["Sell this home"](); g.event("docs_ask", {}); expect(#g.out("docs").list == 0 and next(g.saved.bought) == nil, "deed: gone with the home")
g = game("business", {cfg = {robbers = 0}}); g.minute = 10 * 60; g.cash = 20000; g.action["Open it where I stand"](); g.event("docs_ask", {}); local paper = g.out("docs").list[1]
expect(paper and paper.items[1].fields[5][2] == "$2500" and g.out("mail").path == "d:business|" .. paper.id, "trade licence: " .. paper.name .. ", with a letter"); g.event("doc_do", {from = "business", id = paper.id}); expect(g.out("guide_to").name == paper.id, "trade licence: leads the way")

-- ---------------------------------------------------------------------------------------------------- alcohol
local DRUNK = "PED::_SET_PED_DRUNKNESS"
local function CFG(more) local c = {mode = 3, speed = 100, pause = false, warn = true, bar = true, use = {food = true, drink = true, rest = true}}; for k, v in pairs(more) do c[k] = v end return c end
local function walks(q) q.sway = 0; q.native[DRUNK] = function(_, on, v) q.sway = on and v or 0; q.sways = (q.sways or 0) + 1 end; q.native["PED::_GET_PED_DRUNKNESS"] = function() return q.sway end; return q end
g = walks(game("needs", {saved = {cfg = CFG{}}})); g.minute = 20 * 60; g.run(2); local rested = g.out("body").stress
g.cash = 5000; for _ = 1, 4 do g.action["Buy a beer ($6)"](); g.run(4) end; g.run(3)
expect(g.cash == 5000 - 24 and g.out("body").drunk >= 46 and math.abs(g.sway - 0.45) < 0.01, "alcohol: four beers and you walk like it (" .. g.sway .. ")")
expect(g.said("You feel the alcohol") and g.said("You are drunk"), "alcohol: it says so"); local set = g.sways; g.run(5); expect(g.sways == set, "alcohol: set once, not twice a second")
pass(g, 90); expect(g.out("body").drunk < 30 and g.sway < 0.3, "alcohol: an hour and a half later less"); pass(g, 120); expect(g.out("body").drunk == 0 and g.sway == 0, "alcohol: sober again")
g = walks(game("needs", {saved = {who_7 = {food = .8, drink = .8, rest = .8, drunk = .9}}})); g.minute = 23 * 60; g.run(2); expect(g.sway > 0.75, "alcohol: kept over a load")
g.event("slept", {hours = 8, place = "home"}); g.run(3); expect(g.said("your head hurts") and g.sway == 0, "alcohol: the morning after"); g.stop()
g = walks(game("needs", {saved = {who_7 = {food = .8, drink = .8, rest = .8, drunk = .9}}})); g.run(2); g.stop(); expect(g.sway == 0, "alcohol: switched off, you walk straight")
g = walks(game("needs", {saved = {cfg = CFG{alcohol = false}, who_7 = {food = .8, drink = .8, rest = .8}}})); g.run(1); g.event("fed", {food = 0, drink = .1, alcohol = .5}); g.run(3); expect(g.sway == 0 and g.out("body").drunk == 0, "alcohol: can be switched off")
g = walks(game("needs")); g.sway = 0.8; g.run(1); g.event("fed", {alcohol = .24}); g.run(3); expect(g.sway == 0.8, "alcohol: what the game made of you is more: left alone")
g = walks(game("needs")); g.run(1); g.event("wounds", {count = 1, dizzy = true}); g.run(2); expect(g.sway == 0.35, "alcohol: a concussion goes through the same place"); g.event("wounds", {count = 0, dizzy = false}); g.run(2); expect(g.sway == 0, "alcohol: and ends")
g = game("effects"); g.event("body", {fit = 0, cold = 0, stress = 0, drunk = 50, on = true}); g.run(2); expect(g.status.Active():find("Drunk"), "alcohol: shown among the effects")
g = game("needs"); g.native["PED::_0xE9FD50E9639E69CC"] = function() return 0.5 end; g.minute = 600; g.run(2); pass(g, 10); g.run(3); expect(g.out("body").look <= 75, "looks: the dirt the game put on you counts (" .. g.out("body").look .. ")")
g = game("needs"); g.native["PED::_0xE9FD50E9639E69CC"] = function() return 1.06 end; g.minute = 600; g.run(2); pass(g, 10); g.run(3); expect(g.out("body").look >= 90, "looks: a blood pack is not dirt (" .. g.out("body").look .. ")")

-- ---------------------------------------------------------------------------------------------------- sweat
local SWEAT, SWEATS = "PED::SET_PED_SWEAT", "PED::_0x3EBFABE9D5A7677E"
local function sweats(value) local q = game("body-feel", {saved = {cfg = {sweat = true}}}); q.wetSkin = value; q.native[SWEATS] = function() return q.wetSkin end; q.native[SWEAT] = function(_, v) q.wetSkin = v; q.sweatPut = v end; q.run(2); return q end
g = sweats(0.3); g.run(5); expect(g.sweatPut == nil, "sweat: the game's own is never lowered")
g = sweats(0.05); g.sprint = true; g.speed[7] = 7; g.run(40); expect((g.sweatPut or 0) > 0.2, "sweat: running adds to it (" .. tostring(g.sweatPut) .. ")")
g.sprint = false; g.speed[7] = 0; g.run(90); expect(g.wetSkin < 0.1, "sweat: and it goes again (" .. g.wetSkin .. ")")

-- ---------------------------------------------------------------------------------------------------- traffic rules
local function rules(set, police) local q = game("traffic-law", {saved = {cfg = set}, better = {running = function() return police or false end}}); q.cop[70] = true; q.person(70, 5, 0); q.native["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY"] = function() return true end; q.drive(10); return q end
g = rules(); g.native["PED::_GET_PED_DRUNKNESS"] = function() return 0.5 end; g.run(2); expect(g.said("driving drunk") and g.cash == 4400, "rules: a drunk driver before an officer pays $600")
g = rules(); g.native["PED::_GET_PED_DRUNKNESS"] = function() return 0.3 end; g.run(5); expect(g.cash == 5000, "rules: two beers are not enough")
g = rules(nil, true); g.native[HIT_CAR] = function() return 60000 end; g.run(2); g.native[HIT_CAR] = function() return 10 end; g.run(2); expect(g.out("traffic_offence").what == "hitcar", "rules: Police Supremacy hears of a hit car too")

-- ---------------------------------------------------------------------------------------------------- the others
g = game("hardcore", {saved = {cfg = {level = 4, regen = 1, damage = 1, limp = true, breath = 1, bill = 1, belt = true}}}); local rates = 0; g.native["PED::SET_PED_MAX_MOVE_BLEND_RATIO"] = function(_, v) if v < 3 then rates = rates + 1 end end
g.health = 30; g.run(2); expect(rates == 20, "hardcore: the limp is asked for every frame"); g.event("wounds", {leg = true}); g.run(2); expect(rates == 20, "hardcore: a hurt leg is Injuries' business")
g.health = 200; g.drive(10); g.run(4); expect(g.out("belt") and g.out("belt").on == false, "hardcore: says that you wear no seatbelt"); g.key.belt(); g.run(4); expect(g.out("belt").on == true, "hardcore: and that you do")
local function shopDay(rain) local q = game("business", {cfg = {robbers = 0}, saved = {shops = {{kind = "wash", name = "Car wash", x = 900, y = 0, z = 0, stock = 1, till = 0}}}}); q.minute = 10 * 60; q.rain = rain; q.run(2); pass(q, 180); return q.saved.shops[1].till end
local dry, wet = shopDay(0), shopDay(0.8); expect(dry > 0 and wet < dry * 0.5, "business: nobody washes a car in the rain ($" .. dry .. ", $" .. wet .. ")")
g = kim({calls = 0}); g.minute = 20 * 60; g.run(1); g.event("place_found", {["for"] = "friends", list = {{name = "The Spot", kind = "fun", x = 300, y = 0}}}); g.action["Meet up"](); g.at(300, 0); g.run(70)
expect(g.out("fed") and g.out("fed").alcohol == 0.24 and g.said("Next round is on me"), "friends: an evening out means two beers")
g = event("street-life", "Somebody fainted", function(q) q.person(30, 40, 0) end, OFF); g.at(20); g.run(1); expect(g.did("TASK_KNOCKED_OUT 30"), "faint: down when you are near")
g = event("street-life", "Somebody fainted", function(q) q.person(30, 40, 0) end, OFF); g.rag[30] = true; g.at(20); g.run(3); expect(not g.did("TASK_KNOCKED_OUT 30"), "faint: somebody on the ground is not knocked out again")
g = event("street-life", "Somebody fainted", function(q) q.person(30, 40, 0) end, OFF); g.at(-200); g.run(5); expect(not g.did("TASK_KNOCKED_OUT 30") and g.said("event: "), "faint: far away nobody is knocked out (the crash of 2026-12-22)")

-- ---------------------------------------------------------------------------------------------------- people answer
local function street(set, saved) local q = game("people-talk", {cfg = set, saved = saved}); q.minute = 12 * 60; q.person(30, 3, 0); q.person(31, 5, 0); q.native["ENTITY::IS_ENTITY_A_PED"] = function() return true end; return q end
g = street(); g.aims = 30; g.run(0.6); expect(not g.spoken, "answers: a look over the sights is no threat")
g.run(1.5); expect(g.spoken == "30 beg;", "answers: somebody you aim at begs (" .. tostring(g.spoken) .. ")")
g.run(1); expect(g.out("person_said").what == "aimed" and g.out("person_said").mood == -3 and g.out("person_said").voice == "beg", "answers: and remembers it")
g.talks = {}; g.run(8); expect(g.spoken == "30 beg;30 scared_loud;", "answers: held up from close by, once (" .. g.spoken .. ")")
g = street(); g.voices = {}; g.aims = 30; g.run(3); expect(g.spoken == "30 beg;30 scared_loud;" and g.panel and g.panel.kind == "talk", "answers: no such line in the voice: it is written, after two tries")
g = street({text = false}); g.voices = {}; g.aims = 30; g.run(3); expect(not g.panel, "answers: or not, as you like")
g = street(nil, {heard = {beg = {0, 8}, scared_loud = {0, 8}}}); g.aims = 30; g.run(3); expect(g.spoken == "30 scared;", "answers: a line that was never heard is not asked for again (" .. tostring(g.spoken) .. ")")
g = street(); g.speed[7] = 3; g.touch[7] = true; g.run(1); expect(g.spoken == "30 bumped;" and g.out("person_said").mood == -1, "answers: you run into somebody (" .. tostring(g.spoken) .. ")")
g = street(); g.talks[30] = true; g.speed[7] = 3; g.touch[7] = true; g.run(1); expect(not g.spoken, "answers: not when the game has them speak already")
g = street({often = 100}); g.wanted = 2; g.run(90); local _, many = g.spoken:gsub(";", ""); expect(g.spoken:find("30 call_police;", 1, true) and many <= 3, "answers: remarks are rare (" .. many .. " in 90 s)")
g = street({often = 100}); g.wanted = 2; g.mission = true; g.aims = 30; g.run(20); expect(not g.spoken, "answers: never in a mission"); g.mission = false; g.paused = true; g.run(10); expect(not g.spoken, "answers: nor in a pause")
g.paused = false; g.event("menu_opened"); g.run(10); expect(not g.spoken, "answers: nor in the menu")
g = street({often = 100}); g.event("talked", {what = "insult", mood = -2, who = "entity 30"}); g.run(50); expect(not g.spoken, "answers: just talked to"); g.run(110); expect(g.spoken and g.spoken:find("30 insult;", 1, true) and g.did("TASK_TURN_PED_TO_FACE_ENTITY 30"), "answers: insulted in the talk menu, not forgotten (" .. tostring(g.spoken) .. ")")
g.run(4); expect(g.did("TASK_WANDER_STANDARD 30"), "answers: and they go their way again")
g = street(); g.native["PED::IS_PED_IN_COMBAT"] = function(a, b) return a == 31 and b == 30 end; g.run(3); g.dead[31] = true; g.hurt[31] = true; g.run(1); expect(g.spoken == "30 thanks;", "answers: saved from an attacker (" .. tostring(g.spoken) .. ")")
g = street({often = 100}); g.drive(0); g.native["VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED"] = function() return 70 end; g.run(12); expect(g.spoken == "30 nice_car;", "answers: a fast car standing there"); g.run(6); g.key.horn(); g.run(1); expect(not g.spoken:find("dodge"), "answers: the horn waits for the pause as well")
g = street(); g.drive(0); g.key.horn(); g.run(0.2); expect(g.spoken == "30 dodge;", "answers: your horn key")
g = street({often = 100}); local calls = 0; g.native = setmetatable({}, {__index = function() calls = calls + 1 end})      -- each call looks here once
g.run(60); expect(calls / 60 < 15, string.format("answers: about %.1f calls of the game a second in a quiet street", calls / 60))

-- ---------------------------------------------------------------------------------------------------- probe: listening
g = game("probe", {dir = root .. "/../probe"}); g.minute = 720; g.person(30, 3, 0); g.person(31, 5, 0); g.last = {[30] = 0x9C023ECA}; g.run(3); expect(#g.logs == 0, "listening: nothing before it is switched on")
g.switch["Learn what people say"](true); g.run(3); expect(g.said("voice-learn: 0x9C023ECA generic | a_m_y_someone | earlier", true), "listening: said before we came")
g.last[31] = 0x9C023ECA; g.wanted = 2; g.run(3); expect(g.said("0x9C023ECA generic | a_m_y_someone | 2 stars", true), "listening: the situation is added when it is heard fresh")
local many = #g.logs; g.last[30] = 5; g.run(2); g.last[30] = 0x9C023ECA; g.run(2); expect(#g.logs == many + 1 and g.said("0x00000005", true), "listening: each line once")
g.last[7] = 6; g.run(2); expect(g.said("0x00000006 generic | you | 2 stars", true), "listening: you too")
g.switch["Learn what people say"](false); g.last[30] = 9; g.run(3); expect(not g.said("0x00000009", true) and g.saved.lines["0x9C023ECA"].when == "2 stars", "listening: off is off, and the list is kept (" .. tostring(g.said("0x00000009", true)) .. ", " .. tostring((g.saved.lines["0x9C023ECA"] or {}).when) .. ")")

-- ---------------------------------------------------------------------------------------------------- conversations
local function chat(near) local q = game("conversations"); if near ~= false then q.person(30, 3, 0) end; return q end
local function closeText(q) q.choose(nil, "read"); q.talks = {}; q.run(0.6) end
g = chat(false); g.action["Talk to the nearest person"](); expect(g.said("nobody there") and g.out("dialogue_refused").id == "sample", "conversation: nobody there")
g = chat(); g.action["Talk to the nearest person"](); g.run(0.5); expect(g.panel and g.spoken == "30 greet_friendly;" and g.did("TASK_TURN_PED_TO_FACE_ENTITY 30"), "conversation: the sample begins with a greeting")
g.choose(nil, "read"); g.run(1); expect(not g.panel, "conversation: the next text waits for the voice"); g.talks = {}; g.run(1); expect(g.panel and #g.panel.spec.options == 3, "conversation: then the choices")
g.choose("1"); g.run(0.3); expect(g.spoken:find("7 agree;", 1, true) and g.out("dialogue_choice").choice == "help", "conversation: your answer is said and told"); g.talks = {}; g.run(1.5)
closeText(g); expect(g.panel.spec.name == "You", "conversation: you speak too"); closeText(g); closeText(g); g.run(0.5)
expect(g.out("dialogue_over").how == "done" and g.out("dialogue_over").choice == "help" and g.did("TASK_WANDER_STANDARD 30"), "conversation: the good end")
g = chat(); g.event("dialogue", {id = "a", who = "entity 30", steps = {{text = "Yes?", choices = {{text = "No"}}}}}); g.run(0.5); g.choose(nil); g.run(0.3); expect(g.out("dialogue_over").how == "closed" and g.out("dialogue_over").choice == nil and g.did("CLEAR_PED_TASKS 30"), "conversation: walking away is no answer")
for _, bad in ipairs({{}, {{go = "nowhere"}}, {{text = 5}}, {{gesture = "dance"}}, {{choices = {}}}, {{choices = {{text = "a", go = "x"}}}}, {{who = "boss"}}, {{label = "a"}, {label = "a"}}, {5}}) do
  g = chat(); g.event("dialogue", {id = "bad", steps = bad}); g.run(0.3); if not g.out("dialogue_refused") or g.panel then expect(false, "conversation: a broken one is refused") end
end
g = chat(); g.event("dialogue", {id = "loop", steps = {{label = "a", go = "a"}}}); g.run(5); g.event("dialogue", {id = "b", steps = {{text = "x"}}}); expect(g.sent[#g.sent][1] == "dialogue_refused", "conversation: a circle hangs nothing, one at a time"); g.event("dialogue_stop", {id = "loop"}); expect(g.out("dialogue_over").how == "stopped", "conversation: and can be stopped")
g = chat(); g.event("dialogue", {id = "c", steps = {{text = "x"}, {text = "y"}}}); g.run(0.5); g.dead[30] = true; closeText(g); expect(g.out("dialogue_over").how == "gone", "conversation: over when the person dies")
g = chat(); g.mission = true; g.event("dialogue", {id = "d", steps = {{text = "x"}}}); expect(g.out("dialogue_refused").why == "a mission runs", "conversation: not in a mission")
g = chat(); g.event("dialogue", {id = "e", steps = {{text = "Go!", gesture = "flee"}}}); g.run(0.5); closeText(g); g.stop(); expect(g.did("TASK_FLEE_PED 30") and not g.did("TASK_WANDER_STANDARD 30"), "conversation: whoever runs keeps running"); g.run(16); expect(g.did("TASK_WANDER_STANDARD 30"), "conversation: and is let go later")

-- the example mission: what it sends is a conversation that can be played, and it pays once
local function mission() local q = game("small-mission", {file = root .. "/../../../examples/small-mission/mod/main.lua"}); q.minute, q.cash = 720, 100; q.action["Ask the nearest person for work"](); return q end
g = mission(); local offer = g.out("dialogue"); local q = chat(); q.event("dialogue", offer); q.run(0.5); expect(q.panel and not q.out("dialogue_refused"), "example mission: its conversation is a good one"); closeText(q); q.choose("1"); q.talks = {}; q.run(1.5); closeText(q); q.run(0.5)
expect(q.out("dialogue_over").how == "done" and q.out("dialogue_over").choice == "yes", "example mission: said yes")
g.event("dialogue_over", {id = "small-mission", how = "closed"}); g.run(1); expect(g.status.Now() == "no job", "example mission: walking away is no yes")
g.event("dialogue_over", q.out("dialogue_over")); g.run(1); expect(g.status.Now() == "on the way" and g.marks == 1, "example mission: on the way")
for a = 0, 359 do local r = math.rad(a); g.pos[7] = {x = 400 * math.cos(r), y = 400 * math.sin(r), z = 0}; g.run(0.3) end
expect(g.cash == 250 and g.status.Now() == "no job", "example mission: paid once (" .. g.cash .. ")")
g = mission(); g.event("dialogue_over", {id = "small-mission", how = "done", choice = "yes"}); g.run(121); expect(g.said("Too late") and g.cash == 100, "example mission: too late")

print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("life_test failed") end
