-- Police Supremacy outside the game (plain Lua 5.4 with a stand-in "vh").
-- Run: runner.exe tests/police_test.lua <folder of the mod>
local folder = arg[1]
local failed, checks = 0, 0
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
math.randomseed(3)
-- 7 the player, 20 an officer on foot, 30 a citizen, 50 the player's car
-- As in the game each answer is a new object: equal by ==, never the same table key.
local MT = {__eq = function(a, b) return a.id == b.id end, __tostring = function(a) return "entity " .. a.id end}
local function E(id) return setmetatable({id = id}, MT) end
local function raw(v) return getmetatable(v) == MT and v.id or v end
local GIVES = {["PLAYER::PLAYER_PED_ID"] = true, ["PED::GET_VEHICLE_PED_IS_USING"] = true, ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = true, ["PED::GET_CURRENT_TARGET_FOR_PED"] = true}
local function game(set)
  local g = {now = 1000, pos = {[7] = 0, [20] = 15, [30] = 20, [50] = 0}, speed = {}, car = {[7] = 50}, dead = {}, flag = {}, wanted = 0, tasks = {}, events = {}, logs = {},
             law = {}, target = {}, used = {}, toggle = {}, on = {}, action = {}, status = {}, cash = 1000, los = true, weapon = 1, saved = {}, gone = {}, mission = false}
  g.key, g.native = {}, {}
  local vh = {marker_add_for = function() return 1 end, marker_remove = function() end, marker_colour = function() end}
  local N = {
    ["PLAYER::PLAYER_PED_ID"] = function() return 7 end,
    ["ENTITY::DOES_ENTITY_EXIST"] = function(e) return not g.gone[e] end, ["ENTITY::IS_ENTITY_DEAD"] = function(e) return g.dead[e] or false end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(e) return {x = g.pos[e], y = 0, z = 0} end, ["ENTITY::GET_ENTITY_HEADING"] = function() return 0 end,
    ["ENTITY::GET_ENTITY_SPEED"] = function(e) return g.speed[e] or 0 end, ["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY"] = function() return g.los end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function(p) return g.car[p] or 0 end, ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(v) for p, c in pairs(g.car) do if c == v then return p end end return 0 end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return g.wanted end,
    ["PED::IS_PED_HUMAN"] = function() return true end, ["PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY"] = function(_, p) return g.aim == p end,
    ["PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"] = function(_, l) g.wanted = l end, ["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = function() g.wanted = 0 end,
  }
  for _, k in ipairs({"PED::IS_PED_SHOOTING", "PED::IS_PED_IN_MELEE_COMBAT", "PED::IS_PED_JACKING", "PED::IS_PED_IN_COMBAT", "VEHICLE::IS_VEHICLE_STOLEN", "ENTITY::IS_ENTITY_A_MISSION_ENTITY"}) do
    N[k] = function(e) return g.flag[k .. e] or false end
  end
  vh.native = function(name, ...)
    local a = table.pack(...)
    for i = 1, a.n do a[i] = raw(a[i]) end
    g.used[name] = (g.used[name] or 0) + 1
    if name:find("^TASK::") and not name:find("::IS_") then g.tasks[#g.tasks + 1] = name:sub(7) .. " " .. tostring(a[1]) end
    if name == "TASK::TASK_FLEE_PED" then assert(a[3] == 0 and a[4] == 0, "TASK_FLEE_PED takes 0, 0") end
    if g.missing == name then error("no handler") end
    local out = false
    if g.native[name] then return g.native[name](table.unpack(a, 1, a.n)) end
    if N[name] then out = N[name](table.unpack(a, 1, a.n)) end
    if GIVES[name] then return out and out ~= 0 and E(out) or nil end
    return out
  end
  local LAW = {score = "LAW::GET_WANTED_SCORE", incident = "_UNNAMED::_0xC6083B9EAAA46238", evasion = "MISC::_0x336FF3B161B9577A", pursuers = "MISC::_0x6CD3654A4EA32D06", threat = "_UNNAMED::_0xD12B57E626BBC4B2"}
  for k, name in pairs(LAW) do N[name] = function(e) return g.law[k .. e] or (k == "incident" and -1 or 0) end end
  N["PED::GET_CURRENT_TARGET_FOR_PED"] = function(e) return g.target[e] end
  N["PED::GET_PED_RELATIONSHIP_GROUP_HASH"] = function(e) return (raw(e) == 20) and 0xA49E591C or 0 end
  N["TASK::IS_PED_BEING_ARRESTED"] = function(e) return g.flag["held" .. e] and 1 or 0 end
  N["TASK::IS_PED_CUFFED"] = function(e) return g.flag["cuffed" .. e] or false end
  N["_UNNAMED::_0xA0567FFC02A30D36"] = function() return g.phone or -1 end
  vh.say = function() return true end
  vh.joaat = function() return 1 end
  vh.ticks = function() return g.now end
  vh.log = function(t) g.logs[#g.logs + 1] = t end
  vh.notify = vh.log
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, g)
  vh.has = function() return true end
  g.timers = {}                                    -- the arrest helper (arrest.lua) runs on a clock of its own
  local function timer(ms, fn, again) g.timers[#g.timers + 1] = {ms = ms, fn = fn, at = g.now + ms, again = again}; return g.timers[#g.timers] end
  vh.every = function(ms, fn) return timer(ms, fn, true) end
  vh.after = function(ms, fn) return timer(ms, fn, false) end
  vh.paused = function() return false end
  vh.translate = function(t) return t end
  vh.release = function() return true end
  vh.cancel = function(t) if t then t.dead = true end end
  vh.read_file = function(name) local r = io.open(folder .. "/" .. name, "rb"); if not r then return nil end local t = r:read("a"); r:close(); return t end
  vh.mission = function() return g.mission end
  vh.draw_rect, vh.draw_text = function() end, function() end
  vh.weapon = function() return g.weapon end
  vh.wears = function() return g.clothes end
  vh.outfit = function() return g.outfit end
  vh.find_model = function() return nil end       -- no camera of the game in this street
  vh.model_key = raw
  vh.model_size = function() return {x = -0.9, y = -2.2, z = -0.6}, {x = 0.9, y = 2.2, z = 0.9} end
  vh.model_name = function(k) return ({[20] = "s_m_x_vc_policeambient_00", [60] = "ambulance", [61] = "sultan"})[k] or "a_m_y_someone", "ped" end
  vh.nearby_people = function() return {E(20), E(30)} end
  vh.nearby_vehicles = function() return {E(60), E(61)} end
  vh.cash = function() return g.cash end
  vh.cash_take = function(a) assert(math.type(a) == "integer" and a >= 1 and a <= g.cash); g.cash = g.cash - a return true end
  vh.emit = function(e, v) g.events[#g.events + 1] = {e, v} end
  vh.on = function(e, fn) g.on[e] = fn end
  vh.on_stop = function(fn) local before = g.stop g.stop = function() if before then before() end fn() end end      -- several may ask for it, as in the menu
  vh.on_frame = function(fn) g.frame = fn end
  vh.store = {get = function(k, d) if g.saved[k] == nil then return d end return g.saved[k] end, set = function(k, v) g.saved[k] = v end}
  vh.page = function()
    local p = {}
    for _, f in ipairs({"section", "help", "info"}) do p[f] = function() end end
    p.status = function(_, l, fn) g.status[l] = fn end
    p.key = function(_, id, _, _, fn) g.key[id] = fn end
    p.toggle = function(_, l, _, fn) g.toggle[l] = fn end
    p.action = function(_, l, fn) g.action[l] = fn end
    p.settings = function(_, list) local c = {}; for _, d in ipairs(list) do c[d.id] = d.default end; for k, v in pairs(set or {}) do c[k] = v end; return c end
    return p
  end
  local f = assert(io.open(folder .. "/main.lua", "rb")); local src = f:read("a"); f:close()
  assert(load(src, "police", "t", setmetatable({vh = vh}, {__index = _G})))()
  function g.clock()
    for i = 1, #g.timers do
      local t = g.timers[i]
      if not t.dead and g.now >= t.at then t.at, t.dead = g.now + t.ms, not t.again; t.fn() end
    end
  end
  function g.run(s) for _ = 1, s * 2 do g.now = g.now + 500; g.frame(); g.clock(); for _, fn in pairs(g.status) do fn() end end end
  function g.said(t) for _, l in ipairs(g.logs) do if l:find(t, 1, true) then return true end end return false end
  function g.did(t) for _, l in ipairs(g.tasks) do if l == t then return true end end return false end
  function g.sent(e) for i = #g.events, 1, -1 do if g.events[i][1] == e then return g.events[i][2] end end end
  return g
end
local QUIET = {checks = 0, warn = 0, search = 0, arrival = false}      -- the way the patrol needs has its own checks, in call_test.lua and below
local function with(t) local o = {}; for k, v in pairs(QUIET) do o[k] = v end; for k, v in pairs(t) do o[k] = v end return o end

-- a traffic stop
local g = game(QUIET); g.speed[50] = 36; g.run(2); expect(g.said("speeding. Pull over"), "speeding in sight of an officer: pulled over")
g.speed[50] = 0; g.run(4); expect(g.said("an officer is coming") and g.did("TASK_GO_TO_ENTITY 20"), "you stop, the officer walks to you")
g.pos[20] = 3; g.run(2); expect(g.said("licence, registration"), "the papers are asked for")
g.run(8); expect(g.cash == 850 and g.wanted == 0, "a fine of $150, no star"); expect(g.sent("points").points == 3, "three points")
g.speed[50] = 36; g.run(5); expect(g.saved.count.stops == 1, "not pulled over again at once")
g = game(QUIET); g.los = false; g.speed[50] = 45; g.run(5); expect(not g.saved.count, "nobody saw it: nothing happens")
g = game(QUIET); g.speed[50] = 30; g.run(5); expect(not g.saved.count, "within the limit")
g = game(QUIET); g.speed[50] = 20; g.run(1); g.speed[50] = 5; g.run(1); expect(g.said("reckless driving"), "a crash before the police")
g = game(QUIET); g.speed[50] = 36; g.run(40); expect(g.wanted == 1 and g.saved.count.fled == 1, "driving on: one star")
g = game(QUIET); g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.run(4); g.speed[50] = 15; g.run(1); expect(g.wanted == 1, "leaving before it is over: one star")
g = game({checks = 0, warn = 100, search = 0}); g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.pos[20] = 3; g.run(15); expect(g.cash == 1000 and g.said("a warning this time"), "only a warning")
g = game(with({checks = 100})); g.speed[50] = 10; g.run(2); g.speed[50] = 0; g.pos[20] = 3; g.run(15); expect(g.said("everything is in order") and g.cash == 1000, "a routine check with nothing to find")
g = game(QUIET); g.flag["VEHICLE::IS_VEHICLE_STOLEN50"] = true; g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.pos[20] = 3; g.run(15); expect(g.cash == 100, "a stolen car: $750 more")
g = game(QUIET); g.on.economy("economy", {owe = 0, papers = {licence = false, registered = true, insured = false}}); g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.pos[20] = 3
for _ = 1, 25 do g.on.economy("economy", {owe = 0, papers = {licence = false, registered = true, insured = false}}); g.run(1) end
expect(g.sent("bill") and g.sent("bill").amount == 600 and g.cash == 1000, "with Economy: $600 on a bill for speeding, licence and insurance")
expect(g.said("a look at the car"), "without a licence the car is searched")
g = game(QUIET); g.action["Test: pull me over now"](); g.gone[20] = true; g.run(40); expect(g.cash == 850, "the officer is gone: it still comes to an end")
g = game(QUIET); g.speed[50] = 36; g.run(2); g.mission = true; g.run(2); expect(g.wanted == 0 and g.status["Traffic stop"]() == "none", "a mission starts: called off")

-- criminals
local function crime(what, set) local c = game(with(set or {})); c.car[7] = nil; c.flag["PED::" .. what .. "30"] = true; c.run(2); return c end
g = crime("IS_PED_IN_MELEE_COMBAT"); expect(g.did("TASK_ARREST_PED 20") and not g.did("TASK_COMBAT_PED 20"), "a fight: arrest, no shots")
g.flag = {}; g.pos[20] = 19; g.run(3); expect(g.did("CUFF_PED 30") and g.saved.count.arrests == 1, "cuffed"); g.run(10); expect(g.did("TASK_WANDER_STANDARD 20"), "the officer goes back to work")
g.flag["PED::IS_PED_IN_MELEE_COMBAT30"] = true; g.run(5); expect(g.saved.count.arrests == 1, "the same person is not taken twice")
g = crime("IS_PED_SHOOTING"); expect(g.did("TASK_COMBAT_PED 20") and not g.did("TASK_ARREST_PED 20"), "somebody shoots: they shoot back")
g.dead[30] = true; g.run(1); expect(g.saved.count.killed == 1, "counted")
g = crime("IS_PED_SHOOTING"); g.flag = {}; g.run(20); expect(g.did("TASK_ARREST_PED 20"), "the shooter stops shooting: arrest")
g = game(QUIET); g.flag["PED::IS_PED_SHOOTING30"], g.flag["ENTITY::IS_ENTITY_A_MISSION_ENTITY30"] = true, true; g.run(5); expect(not g.did("TASK_COMBAT_PED 20"), "mission people, crew and bodyguards are left alone")
g = crime("IS_PED_JACKING", {crime = false}); expect(#g.tasks == 0, "switched off: nothing")
g = crime("IS_PED_JACKING"); g.dead[20] = true; g.run(2); expect(g.status["Criminal"]() == "none", "the officer dies: the case ends")

-- giving up
local function chased(set) local c = game(with(set or {})); c.car[7] = nil; c.wanted = 1; return c end
g = chased(); g.run(12); expect(g.wanted == 0 and g.cash == 750, "one star, unarmed, still: $250 and it is over")
g = chased(); g.wanted = 2; g.run(12); expect(g.wanted == 0 and g.cash == 250, "two stars: $750")
g = chased(); g.wanted = 3; g.run(20); expect(g.wanted == 3, "three stars: too late to give up")
g = chased(); g.weapon = 5; g.run(20); expect(g.wanted == 1, "with a gun in hand: no")
g = chased(); g.speed[7] = 3; g.run(20); expect(g.wanted == 1, "walking away: no")
g = chased(); g.pos[20] = 60; g.run(20); expect(g.wanted == 1, "nobody near: no")
g = chased({surrender = false, measured = true}); g.flag["PED::IS_PED_IN_COMBAT20"] = true; g.run(14); expect(g.did("TASK_ARREST_PED 20"), "measured: arrest instead of shots")
expect(#g.tasks <= 2, "asked every 8 s, not twice a second: " .. #g.tasks)
expect(g.sent("police_supremacy") ~= nil, "the others know who writes the fines")
g.stop()

-- measuring: it reads, it never acts
local M = "Measure (the mod only watches)"
g = game(QUIET); g.toggle[M](true); g.car[7] = nil; g.flag["PED::IS_PED_SHOOTING30"] = true; g.speed[50] = 60; g.run(3)
expect(#g.tasks == 0 and g.wanted == 0 and g.cash == 1000, "a shooter beside an officer: the mod gives no order")
for name in pairs(g.used) do
  assert(name:find("GET_") or name:find("IS_") or name:find("DOES_") or name:find("HAS_") or name:find("ARE_") or name:find("PLAYER_PED_ID") or
    name:find("C6083B9EAAA46238") or name:find("336FF3B161B9577A") or name:find("6CD3654A4EA32D06") or name:find("D12B57E626BBC4B2"), "not a read: " .. name)
end
expect(g.said("npc 1: shoots") and g.status["Do officers step in"]() == "officers went after 0 of 1", "it notes the shooter and that nobody cares")
expect(not g.used["MISC::_0x336FF3B161B9577A"], "no incident: its state is not asked for")
g.target[20] = 30; g.law.score30, g.law.incident30, g.law.evasion30 = 400, 12, 3; g.run(2)
expect(g.said("score 400, incident 12, evasion 3") and g.status["Do officers step in"]() == "officers went after 1 of 1", "the officer takes the shooter as a target")
local before = #g.logs; g.run(8); expect(#g.logs - before <= 3, "nothing new: hardly a line (" .. #g.logs - before .. ")")
g.dead[30] = true; g.run(2); expect(g.said("npc 1: dead, the police had been after them"), "the end is noted")
expect(g.said("person s_m_x_vc_policeambient_00, group 0xA49E591C") and g.said("vehicle ambulance") and not g.said("vehicle sultan") and not g.said("a_m_y"), "people on duty and service vehicles, once each")
g.wanted = 2; g.flag["PED::IS_PED_IN_COMBAT20"] = true; g.run(5); g.flag.held7 = true; g.run(2)
g.toggle[M](false); expect(g.said("RESULT after") and g.said("1 people committed a crime, 1 near an officer, 1 with a score, 1 with an incident, 1 with officers after them, 0 cuffed, 1 shot"), "the result")
expect(g.said("RESULT you at 2 unarmed: 7 s, officers fighting you 7 s, arresting you 2 s"), "shoot or arrest, by stars and gun")
g = game(QUIET); g.toggle[M](true); g.missing = "MISC::_0x6CD3654A4EA32D06"; g.run(5); expect(g.said("pursuers can't be read") and g.said("pursuers -1"), "a read the game doesn't know is left out")
g.mission = true; before = g.used["LAW::GET_WANTED_SCORE"]; g.run(3); expect(g.used["LAW::GET_WANTED_SCORE"] > before, "it watches in missions too")
g.action["Test: one arrest order"](); g.run(25); expect(g.did("TASK_ARREST_PED 20") and #g.tasks == 1 and g.said("order: over"), "one order, given once, and watched")
g.stop(); expect(g.said("RESULT after"), "switched off: the result is still written")
g = game(QUIET); g.action["Test: one arrest order"](); expect(#g.tasks == 0, "no order without measuring")

-- witnesses and blood
local function deed(set, setup) local c = game(with(set or {})); c.car[7] = nil; c.gone[20] = true; if setup then setup(c) end; c.run(2); c.wanted = 1; c.run(1); return c end
g = deed({}, function(c) c.los = false end); expect(g.wanted == 0 and g.said("nobody saw it"), "witness: nobody saw it, no star")
g = deed(); expect(g.wanted == 0 and g.said("Somebody saw you"), "witness: somebody calls, the star waits"); g.run(14); expect(g.wanted == 1 and g.said("the call went through"), "witness: then it comes")
g.run(20); expect(g.wanted == 1, "witness: and stays")
g = deed({arrival = true}); g.run(14); expect(g.wanted == 0 and g.said("the call went through"), "witness: the police need their time"); g.run(100); expect(g.wanted == 1, "witness: then they are here, with the star")
g = deed(); g.aim = 30; g.pos[30] = 10; g.run(1); expect(g.did("TASK_FLEE_PED 30"), "witness: aimed at, they run"); g.run(20); expect(g.wanted == 0, "witness: and call nobody")
g = deed(); g.key.hush(); expect(g.cash == 1000 and g.said("walk up to the witness"), "witness: not paid from afar"); g.pos[30] = 3; g.key.hush(); g.run(20); expect(g.cash == 900 and g.wanted == 0, "witness: $100 and they saw nothing")
g = deed({}, function(c) c.gone[20] = nil end); expect(g.wanted == 1, "witness: an officer saw it, the star stays")
g = deed({}, function(c) c.mission = true end); expect(g.wanted == 1, "witness: missions are left alone")
g = deed({}, function(c) c.mission = nil end); expect(g.wanted == 1, "witness: also when it can't be told")
g = deed({witness = false}); expect(g.wanted == 1, "witness: can be switched off")
g = game(with({})); g.car[7] = nil; g.gone[20] = true; g.run(2); g.wanted = 3; g.run(1); expect(g.wanted == 3, "witness: three stars are left alone")
g = deed(); for _ = 1, 8 do g.wanted = 1; g.run(1) end; expect(g.wanted == 1 and g.said("insists"), "witness: when the game insists, it gets its way")
g = deed(); g.stop(); expect(g.wanted == 1, "witness: switched off during a call, the star comes back")
-- the game makes three stars of one when an officer looks on (measured on 2026-12-22): the most possible is held for a moment
local function eager(c) c.most = 5; c.native["PLAYER::GET_MAX_WANTED_LEVEL"] = function() return c.most end; c.native["PLAYER::SET_MAX_WANTED_LEVEL"] = function(l) c.most = l end
  c.native["PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"] = function(_, l) c.wanted = math.min(c.most, 3) end end
g = deed({}, eager); g.run(12); expect(g.wanted == 1 and g.most == 1, "one star: the call brings one, not three (" .. g.wanted .. ", most " .. g.most .. ")"); g.run(4); expect(g.most == 5 and g.wanted == 1, "one star: then the game may give more again")
g = deed({}, eager); g.stop(); expect(g.wanted == 1 and g.most == 5, "one star: switched off, nothing stays held")
g = game(QUIET); g.car[7] = nil; g.pos[20] = 8; g.on.body("body", {blood = 80}); for _ = 1, 12 do g.on.body("body", {blood = 80}); g.run(1) end; expect(g.wanted == 1 and g.said("stares at the blood"), "blood: an officer comes after you")
g = game(QUIET); g.car[7] = nil; g.pos[20] = 8; for i = 1, 12 do if i > 4 then g.pos[20] = 90 end; g.on.body("body", {blood = 80}); g.run(1) end; expect(g.wanted == 0 and g.said("lost interest"), "blood: out of sight, out of mind")

g = game(QUIET); g.car[7] = nil; g.gone[20] = true; g.run(2); g.wanted = 1; g.run(2); local calls = 0; for _, l in ipairs(g.logs) do if l:find("Somebody saw you", 1, true) then calls = calls + 1 end end
expect(calls == 1 and g.line and g.line:find("A witness calls"), "witness: said once, then the line counts"); g.on.made_good("made_good", {}); g.run(20); expect(g.wanted == 0, "witness: you stayed and helped, nobody calls")

-- drunk at the wheel, the breath test, the seatbelt
local DRUNK = "PED::_GET_PED_DRUNKNESS"
local function glass(v, set) local c = game(set or QUIET); c.native[DRUNK] = function() return v end; return c end
g = glass(0.5); g.speed[50] = 12; g.run(2); expect(g.said("driving drunk. Pull over"), "drunk: an officer notices"); g.speed[50] = 0; g.pos[20] = 3; g.run(15); expect(g.cash == 400 and g.sent("points").points == 6 and g.used["VEHICLE::SET_VEHICLE_ENGINE_ON"] and g.said("sober up"), "drunk: $600, six points, the car stays")
g = glass(0.3); g.speed[50] = 12; g.run(5); expect(not g.saved.count, "drunk: not seen from outside after two beers"); g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.pos[20] = 3; g.run(15); expect(g.cash == 250, "drunk: but the breath test finds it (" .. g.cash .. ")")
g = glass(0.5, with({drunk = false})); g.speed[50] = 12; g.run(5); expect(not g.saved.count, "drunk: can be switched off")
g = game(QUIET); g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.pos[20] = 3; for _ = 1, 15 do g.on.belt("belt", {on = false}); g.run(1) end; expect(g.cash == 750, "belt: $100 on top")
g = game(QUIET); g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.pos[20] = 3; for _ = 1, 15 do g.on.belt("belt", {on = true}); g.run(1) end; expect(g.cash == 850, "belt: worn, nothing")
g = game(QUIET); g.speed[50] = 10; g.on.traffic_offence("traffic_offence", {what = "hitcar"}); g.run(2); expect(g.said("hitting another vehicle"), "an offence Traffic rules reports: another car hit")

-- other clothes
local function hiding(set, seen) local c = game(with(set)); c.car[7] = nil; c.weapon = 5; c.wanted = 2; c.clothes = {1, 2, 3}; c.pos[20] = seen or 90; c.run(4); return c end
g = hiding({clothes = true}); g.run(20); expect(g.wanted == 2, "clothes: the same ones, they still know you"); g.clothes = {1, 5, 6}; g.run(4); expect(g.wanted == 0 and g.said("other clothes: 2 new pieces of 3"), "clothes: two new pieces out of sight, the stars go")
g = hiding({clothes = true}); g.clothes = {1, 2, 6}; g.run(20); expect(g.wanted == 2, "clothes: a new hat alone does nothing")
g = hiding({clothes = true}, 40); g.clothes = {4, 5, 6}; g.run(20); expect(g.wanted == 2, "clothes: changed before an officer's eyes"); g.pos[20] = 90; g.run(20); expect(g.wanted == 2, "clothes: then they look for the new ones")
g = hiding({}); g.clothes = {4, 5, 6}; g.run(20); expect(g.wanted == 2, "clothes: off until you switch it on")
g = hiding({clothes = true}); g.clothes = nil; g.run(20); expect(g.wanted == 2, "clothes: can't be read, nothing happens")

-- a police uniform
local COP = {pieces = 4, known = 4, warm = .4, uniform = "police"}
local function dressed(set, at) if set.known == nil then set.known = false end local c = game(with(set));      -- known: whether they remember your face is another matter, below
  c.car[7] = nil; c.outfit = COP; c.pos[20] = at; c.run(1); return c end
g = dressed({uniform = true}, 3); expect(g.said("from afar you look like one of them"), "uniform: noticed"); g.run(5); expect(g.wanted == 0 and g.said("looks at your badge"), "uniform: a warning first")
g.run(3); expect(g.wanted == 1 and g.said("they saw through the uniform"), "uniform: too close for too long, a star"); g.wanted = 0; g.run(30); expect(g.wanted == 0 and g.status["Your uniform"]() == "they saw through it", "uniform: once, not again and again")
g.outfit = {pieces = 3, known = 3, warm = .4}; g.run(2); g.outfit = COP; g.run(2); expect(g.status["Your uniform"]() == "fools them from afar", "uniform: changed and put on again")
g = dressed({uniform = true, known = true}, 3); g.run(8); expect(g.wanted > 0 and g.said("they saw through the uniform"), "uniform, and they remember you: seen through"); g.wanted = 0; g.run(30); expect(g.said("They know "), "uniform, and they remember you: whoever saw through it knows you again")
g = dressed({uniform = true}, 12); g.run(30); expect(g.wanted == 0, "uniform: at a distance nobody asks"); for _ = 1, 15 do g.on.body("body", {blood = 80}); g.run(1) end; expect(g.wanted == 0, "uniform: nor about blood")
g = dressed({}, 3); g.run(20); expect(g.wanted == 0 and g.status["Your uniform"]() == "not used", "uniform: off until you switch it on")
g = dressed({uniform = true}, 3); g.outfit = nil; g.run(20); expect(g.wanted == 0, "uniform: can't be read, nothing happens")
g = game(with({uniform = true})); g.outfit = COP; g.run(2); g.speed[50] = 36; g.run(3); expect(not g.said("Pull over"), "uniform: no stop for speeding")
g = game(with({uniform = true})); g.run(2); g.speed[50] = 36; g.run(3); expect(g.said("Pull over"), "uniform: without one there is")

-- the phone at the wheel
g = game(QUIET); g.phone = 0; g.speed[50] = 15; g.run(1); expect(not g.said("phone at the wheel"), "phone: a glance is nothing"); g.run(3); expect(g.said("phone at the wheel. Pull over"), "phone: two seconds before an officer")
g.speed[50] = 0; g.pos[20] = 3; g.run(15); expect(g.cash == 800 and g.sent("points").points == 1, "phone: $200 and a point")
g = game(QUIET); g.phone = -1; g.speed[50] = 15; g.run(6); expect(not g.saved.count, "phone: put away"); g = game(QUIET); g.phone = 0; g.run(6); expect(not g.saved.count, "phone: standing still is fine")
g = game(with({phone = false})); g.phone = 0; g.speed[50] = 15; g.run(6); expect(not g.saved.count, "phone: can be switched off")

-- forged papers
local function checked(papers, set)                 -- a stop for speeding with these papers
  local c = game(set or QUIET); c.on.economy("economy", {owe = 0, papers = papers}); c.speed[50] = 36; c.run(2); c.speed[50] = 0; c.run(4); c.pos[20] = 3
  c.native["WEAPON::GET_BEST_PED_WEAPON"] = function() return 0x5875B5DC end
  for _ = 1, 8 do c.on.economy("economy", {owe = 0, papers = papers}); c.run(3) end; return c
end
local function good(t) local p = {licence = true, registered = true, insured = true, gun = true}; for k, v in pairs(t) do p[k] = v end return p end
local found, both, bill = 0, 0, nil
for _ = 1, 200 do g = checked(good({forged = true})); if g.sent("forged_found") then found = found + 1; bill = g.sent("bill"); if g.sent("forged_found").what ~= "car" or not g.said("forged papers") then both = both + 1 end end end
expect(found > 30 and found < 72 and both == 0, "forged licence: found in " .. found .. " of 200 checks, and named")
expect(bill and bill.amount == 650, "forged licence: $500 on top of the speeding: " .. tostring(bill and bill.amount))
local wrong = 0; for _ = 1, 40 do if checked(good({})).sent("forged_found") then wrong = wrong + 1 end end; expect(wrong == 0, "real papers are never forged")
found = 0; for _ = 1, 100 do g = checked(good({forged_gun = true}), {checks = 0, warn = 0, search = 100}); local v = g.sent("forged_found"); if v then found = found + 1; assert(v.what == "gun") end end
expect(found > 10 and found < 42, "forged gun permit: found in " .. found .. " of 100 searches")
found = 0; for _ = 1, 60 do if checked(good({forged_gun = true})).sent("forged_found") then found = found + 1 end end; expect(found == 0, "forged gun permit: without a search nobody sees it")
g = game(QUIET); g.on.police_called("police_called", {}); g.run(1); g.wanted = 1; g.pos[20] = 400; g.run(10); expect(g.wanted == 1, "a star the police send themselves needs no witness")
-- the record, a paper on the phone
g = game(QUIET); g.on.docs_ask("docs_ask", {}); local d = g.sent("docs").list[1]; expect(d.id == "record" and d.tone == "good" and #d.items == 2, "record: nothing against you")
g.speed[50] = 36; g.run(2); g.speed[50] = 0; g.pos[20] = 3; g.run(15); g.on.docs_ask("docs_ask", {}); d = g.sent("docs").list[1]
expect(d.sub == "$150 in fines" and d.items[4].right == "$150" and d.items[4].text:find("^Speeding"), "record: speeding, $150"); expect(d.items[1].fields[5][2] == "3", "record: three points in all")

print((failed == 0 and "PASS: " or "FAIL: ") .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("police_test failed") end
