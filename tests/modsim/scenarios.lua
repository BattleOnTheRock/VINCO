-- Scenarios for the built-in mods, run by tests/mod_sim_test.py with a plain Lua 5.4. Each one loads a part into the
-- stand-in host of sim.lua, plays a situation (a drive, a fight, a crash) and presses every row of the part's page.
-- It finds what luac and the lint can't: a nil called at run time, a native given the wrong number or kind of
-- arguments, a choice shown out of its range. It does not say what the game does: that takes a run in the game.
local sim = dofile(arg[2] .. "/sim.lua")
local W = sim.W
local P = "mods-builtin/scripts/better-life/parts/"
local failed = 0
local function case(name, f)
  local ok, err = xpcall(f, debug.traceback)
  if ok then print("PASS " .. name) else failed = failed + 1; print("FAIL " .. name .. "\n" .. tostring(err)) end
end
local function reset()
  W.car, W.speed, W.health, W.rain, W.aiming, W.sprint, W.enemies, W.cops, W.counters, W.engine, W.shaking, W.wanted, W.running, W.levels =
    nil, 0, 200, 0, false, false, {}, {}, {}, 1.0, false, 0, {}, nil
  W.lines, W.target, W.unread = {}, nil, {}
  for _, c in ipairs({"_0x7BEA0023BBB4007C", "_0x1AD78A0216DC5A93", "_0x67F00F0822E9711A", "_0x344BA8917949F47F", "_0xA165B007F6008060", "_0x2914A92283CD0C67"}) do
    W.counters["PLAYER::" .. c] = function() return -1 end     -- never happened
  end
end
local function seen(text) for _, l in ipairs(W.lines) do if l:find(text, 1, true) then return true end end return false end
local function from(at) return function() return W.now >= at and 0 or -1 end end   -- going on from then
local function counter(at) return function() return W.now >= at and (W.now - at) or -1 end end   -- happened once, then
local CAR = {kind = "car", model = 4711}
local COP = {kind = "ped", model = 777}

case("traffic-law: speeding and the counters, own tickets", function()
  reset(); local h = sim.load("traffic-law", P .. "traffic-law/main.lua")
  W.counters["PLAYER::_0x2914A92283CD0C67"] = function() return 0 end       -- one that never moves: must not count
  W.car, W.speed, W.cops = CAR, 31, {COP}
  sim.run(h, 6, 100); sim.poke(h)
  assert(seen("Ticket: speeding"), "no speeding ticket"); assert(not seen("fired"), "a counter fired that never happened")
  W.speed = 15
  W.lane, W.counters["ENTITY::GET_ENTITY_HEADING"] = 180.0, function() return 0.0 end      -- a straight road that runs towards you
  W.counters["PLAYER::_0x1AD78A0216DC5A93"] = counter(W.now + 500)          -- a red light in half a second
  W.counters["PLAYER::_0x7BEA0023BBB4007C"] = from(W.now + 20000)           -- against the traffic, later
  sim.run(h, 70, 100); sim.poke(h)
  assert(seen("'A red light' fired"), "the red light was not seen"); assert(seen("Ticket: driving against the traffic"), "no ticket for driving against the traffic")
  assert(not seen("'Near miss (only counted)' fired"), "the stuck counter fired"); assert(seen("not used until it has been quiet once"), "no line about the stuck counter")
  W.lane, W.counters["ENTITY::GET_ENTITY_HEADING"] = nil, nil
  W.limit = -1.0; sim.run(h, 3, 100); sim.poke(h); W.limit = 22.4            -- a road without a limit
  sim.everything(h); W.car = nil; sim.run(h, 2, 100); sim.poke(h); h.stop()
end)
case("traffic-law: with Police Supremacy and Economy", function()
  reset(); local got = {}
  local ps = sim.load("police-supremacy", P .. "police-supremacy/main.lua")
  local h = sim.load("traffic-law2", P .. "traffic-law/main.lua")
  sim.bus[#sim.bus + 1] = {name = "*", f = function(n, v) got[n] = (got[n] or 0) + 1 end}
  W.running["police-supremacy"] = true; W.car, W.speed, W.cops = CAR, 20, {COP}
  W.counters["PLAYER::_0x67F00F0822E9711A"] = from(W.now + 5000)
  for i = 1, 300 do W.now = W.now + 100; h.frame(); ps.frame() end
  assert(seen("pavement"), "Police Supremacy said nothing about the pavement")
  assert(got.road_limit and got.road_limit > 5, "no road_limit events"); assert(got.traffic_offence, "no traffic_offence event")
  h.stop(); ps.stop()
end)
case("car-care: drive, run dry, fill, service, wear, tyres, indicators", function()
  reset(); sim.stores["car-care"] = {cars = {["4711"] = {fuel = 0.004, dirt = 0.2, wear = 0.93, tyres = 0.97, km = 10}}}
  local h = sim.load("car-care", P .. "car-care/main.lua")
  W.car, W.speed, W.rain = CAR, 35, 0.6
  sim.run(h, 30, 100); sim.poke(h)
  W.speed = 0; sim.run(h, 2, 100)
  sim.poke(h, {label = "Fill up, or use a can"}); sim.run(h, 6, 100)
  sim.poke(h, {label = "Roadside service ($250)"}); sim.run(h, 6, 100); sim.poke(h)
  W.speed = 30; sim.run(h, 20, 100, function(t) if t == 5000 then W.speed = 2 elseif t == 5200 then W.speed = 30 end end)   -- a crash
  sim.everything(h); sim.run(h, 12, 100)
  W.car = nil; sim.run(h, 2, 100); sim.poke(h); W.car = CAR; sim.run(h, 6, 100); h.stop()
end)
case("firefights: every profile and row with three enemies", function()
  reset(); local h = sim.load("firefights", "mods-builtin/scripts/firefights/main.lua")
  W.enemies = {{kind = "ped", model = 1}, {kind = "ped", model = 2}, {kind = "ped", model = 3}}
  for i = 1, 5 do sim.poke(h, {label = "Profile", value = i}); sim.run(h, 4, 100, function(t) if t == 2000 then W.health = W.health - 20 end end) end
  sim.everything(h); sim.run(h, 5, 100); sim.poke(h, {label = "Profile", value = 1}); sim.run(h, 3, 100); h.stop()
end)
case("body-feel: sprint, rain, hurt, wounds, aim, every row", function()
  reset(); local h = sim.load("body-feel", P .. "body-feel/main.lua")
  W.sprint, W.rain = true, 0.8; sim.run(h, 40, 50); sim.poke(h)
  W.health = 40; sim.run(h, 5, 50)
  h.vh.emit("wounds", {count = 2, open = 1, bleed = 3, leg = true, arm = 2, kind = "shot", at = W.now})
  h.vh.emit("body", {fit = 30, cold = 4, on = true, stress = 85, look = 50, blood = 10, wet = 70, dirt = 20})
  W.aiming = true; sim.run(h, 5, 50); W.aiming = false; sim.run(h, 3, 50)
  sim.everything(h); sim.run(h, 8, 50)
  h.vh.emit("wounds", {count = 0, open = 0, bleed = 0, leg = false, arm = 0, kind = "", at = 0}); sim.run(h, 3, 50); sim.poke(h); h.stop()
end)
case("probe: every row on foot and in a car, the driving test", function()
  reset(); local h = sim.load("probe", "mods-builtin/scripts/probe/main.lua")
  sim.everything(h); sim.run(h, 35, 250)
  W.car, W.speed = CAR, 20; sim.everything(h)
  sim.run(h, 320, 250)                                                      -- the test the row above started runs out
  assert(seen("driving test over, fired: against the traffic 0, ran a red light 0"), "the first test did not end clean")
  W.counters["PLAYER::_0x344BA8917949F47F"] = counter(W.now + 3000)
  W.counters["PLAYER::_0x2914A92283CD0C67"] = function() return 0 end
  W.lines = {}
  sim.poke(h, {label = "Driving test (five minutes)"}); sim.run(h, 310, 250); sim.poke(h)
  assert(seen("the game counted 'hit a vehicle'"), "the hit was not reported"); assert(not seen("the game counted 'near miss'"), "the stuck counter was reported")
  assert(seen("so not a counter we can use: near miss"), "no line about the stuck counter")
  sim.poke(h, {label = "Write two minutes to the log"}); sim.run(h, 130, 250); sim.poke(h); h.stop()
end)
case("probe: the guided round, answered, cut short and stopped", function()
  reset(); sim.stores["probe-r"] = {}
  local h = sim.load("probe-r", "mods-builtin/scripts/probe/main.lua")
  W.running["car-care"] = true
  sim.run(h, 1, 250); sim.poke(h, {label = "Start or stop the guided round"}); sim.run(h, 4, 250)
  assert(W.running["body-feel"] and W.running["traffic-law"], "the parts under test were not switched on")
  assert(seen("guided 1 of 21: drunk on"), "the first step did not start")
  sim.poke(h, {label = "probe_yes"}); sim.run(h, 1, 250); assert(seen("guided 1: drunk = yes"), "the answer was not taken")
  sim.run(h, 150, 250); assert(seen("guided 11: low-health look = no answer"), "the steps on foot did not run through")
  assert(not seen("engine at 0.3 on"), "a car step ran on foot")
  W.car, W.speed = CAR, 20; sim.run(h, 230, 250); assert(seen("guided 20: traffic rules"), "the steps in the car did not run through")
  W.car = nil; sim.run(h, 130, 250); assert(seen("the guided round is done"), "the round did not end")
  assert(not W.running["body-feel"] and W.running["car-care"], "the parts are not as they were")
  assert(not sim.stores["probe-r"].round and not sim.stores["probe-r"].round_was, "a finished round left its marks")
  sim.poke(h, {label = "Start or stop the guided round"}); sim.run(h, 20, 250)      -- the game ends in the middle of this one
  assert(sim.stores["probe-r"].round, "where it stands was not kept"); W.lines = {}
  local again = sim.load("probe-r", "mods-builtin/scripts/probe/main.lua")
  assert(seen("switched back") and not W.running["firefights"], "the parts of the cut round stayed on")
  local at = sim.stores["probe-r"].round; local label
  for _, r in ipairs(again.page().rows) do if r.kind == "action" and r.label:find("Go on after step " .. at, 1, true) then label = r.label end end
  assert(label, "no row to go on"); sim.poke(again, {label = label}); sim.run(again, 4, 250); assert(seen("guided " .. (at + 1) .. " of 21"), "it did not go on behind the step")
  again.stop(); assert(seen("switched off"), "stopping said nothing")
end)
case("needs: the game's readings and the trembling aim", function()
  reset(); sim.stores["needs"] = {cfg = {mode = 2, pace = 2, pause = true, game = true}}
  local h = sim.load("needs", P .. "needs/main.lua")
  W.rain = 0.8; sim.run(h, 30, 100); sim.poke(h)
  W.aiming = true; sim.run(h, 10, 100); W.aiming = false; sim.run(h, 5, 100); sim.poke(h); h.stop()
end)
case("injuries: runs, with and without Body feedback", function()
  reset(); local h = sim.load("injuries", P .. "injuries/main.lua")
  sim.run(h, 10, 50, function(t) if t == 2000 then W.health = 120 elseif t == 4000 then W.health = 60 end end); sim.poke(h)
  W.aiming = true; sim.run(h, 5, 50); W.running["body-feel"] = true; sim.run(h, 3, 50); W.aiming = false; sim.run(h, 3, 50); sim.poke(h); h.stop()
end)
case("hardcore: the seatbelt in a crash", function()
  reset(); sim.stores["hardcore"] = {}
  local h = sim.load("hardcore", P .. "hardcore/main.lua")
  sim.poke(h, {label = "Level", value = 3}); W.car, W.speed = CAR, 30; sim.run(h, 3, 50)
  local before = W.health; W.speed = 5; sim.run(h, 1, 50)
  assert(W.health < before, "the crash without a belt cost no health")
  sim.poke(h, {label = "belt"}); W.speed = 30; sim.run(h, 2, 50); before = W.health; W.speed = 5; sim.run(h, 1, 50)
  assert(W.health == before, "the crash with the belt on cost health")
  W.car = nil; sim.run(h, 2, 50); sim.poke(h); h.stop()
end)
-- Their second file is gone, or another program holds it: the rest of the mod works, and one line in the log says what is missing.
local HELD = "the file is in use by another program"
for _, why in ipairs({true, HELD}) do
  local how = why == HELD and "held" or "gone"
  local function said(file) local n = 0 for _, l in ipairs(W.lines) do if l:find(file, 1, true) then n = n + 1; assert(why ~= HELD or l:find(HELD, 1, true), l) end end return n end
  case("hardcore: police.lua is " .. how, function()
    reset(); sim.stores["hardcore"], W.unread["police.lua"] = {}, why
    local h = sim.load("hardcore", P .. "hardcore/main.lua")
    sim.poke(h, {label = "Level", value = 3}); W.car, W.speed, W.cops = CAR, 40, {COP}; sim.run(h, 60, 50)
    local before = W.health; W.speed = 5; sim.run(h, 1, 50)
    assert(W.health < before, "the crash without a belt cost no health"); assert(not seen("peeding"), "a fine, and nobody is police")
    sim.everything(h); sim.run(h, 5, 100); sim.poke(h); h.stop()
    assert(said("police.lua") == 1, said("police.lua") .. " lines about it")
  end)
  case("traffic-law: police.lua is " .. how, function()
    reset(); W.unread["police.lua"] = why
    local h = sim.load("traffic-law3", P .. "traffic-law/main.lua")
    W.car, W.speed, W.cops = CAR, 31, {COP}
    sim.run(h, 70, 100); sim.everything(h); sim.poke(h); h.stop()
    assert(not seen("Ticket:"), "a ticket, and nobody is police"); assert(said("police.lua") == 1, said("police.lua") .. " lines about it")
  end)
  case("partner: arrest.lua is " .. how, function()
    reset(); W.unread["arrest.lua"] = why
    local h, made = sim.load("partner", "mods-builtin/scripts/partner/main.lua"), 0
    h.vh.find_model = function(name) return h.vh.joaat(name) end
    h.vh.spawn_ped = function(key) made = made + 1; return {kind = "ped", model = key} end
    sim.poke(h, {label = "Call / dismiss partner"}); assert(made == 1, "nobody came")
    W.target = {kind = "ped", model = 5}; sim.run(h, 2, 100)
    sim.poke(h, {label = "Emergency call on my target"}); sim.run(h, 12, 100)
    assert(made == 1 and seen("nobody is free right now"), "police without arrest.lua"); sim.poke(h)
    h.vh.emit("player_spawned", {}); sim.everything(h); h.stop()
    assert(said("arrest.lua") == 1, said("arrest.lua") .. " lines about it")
  end)
end
case("city-traffic, city-rhythm: run", function()
  reset(); local a = sim.load("city-traffic", P .. "city-traffic/main.lua"); local b = sim.load("city-rhythm", P .. "city-rhythm/main.lua")
  for i = 1, 600 do W.now = W.now + 100; a.frame(); b.frame() end
  sim.poke(a); sim.poke(b); a.stop(); b.stop()
end)
-- the three job mods that read a car's health: load, drive, press every row
for _, id in ipairs({"taxi", "courier", "police-duty"}) do
  case(id .. ": runs on foot and at a wheel", function()
    reset()
    local h = sim.load(id, "mods-builtin/scripts/" .. id .. "/main.lua")
    sim.run(h, 10, 100); sim.poke(h)
    W.car, W.speed = {kind = "car", model = 4711}, 12; sim.run(h, 30, 100); sim.poke(h)
    sim.everything(h); sim.run(h, 30, 100); sim.poke(h); h.stop()
  end)
end
case("come-back: asks, yes takes you back, no stays", function()
  for _, way in ipairs({"yes", "no"}) do
    reset(); sim.stores["come-back"] = nil
    local h = sim.load("come-back", "mods-builtin/scripts/come-back/main.lua")
    sim.run(h, 60, 100); sim.poke(h, {label = "Remember this place now"})
    local kept; for k, v in pairs(sim.stores["come-back"]) do if k:find("^spot_") then kept = v end end
    assert(kept, "no place was noted"); kept.x = kept.x + 500
    for _, e in ipairs(sim.bus) do if e.name == "player_spawned" then e.f("player_spawned", {}) end end
    sim.run(h, 8, 100)
    if h.panels.panel then
      assert(h.panels.panel.kind == "call", "not a call"); h.panels.choose(way); sim.run(h, 1, 100)
      assert(not h.panels.panel, "the question stayed")
    end
    h.stop()
  end
end)
-- the companions: people the mod spawned, and what became of them
local function spawner(h)
  local made, released = {}, {}
  h.vh.spawn_ped = function(key) local e = {kind = "ped", model = key}; made[#made + 1] = e; return e end
  h.vh.find_model = function() return 99 end
  h.vh.release = function(e) released[e] = true; return true end
  h.vh.nearby_people = function() return {} end
  return made, released
end
local function status(h, label) for _, r in ipairs(h.page().rows) do if r.kind == "status" and r.label == label then return r.args[1]() end end end
case("crew: called, one falls, sent home: nobody stays behind", function()
  reset(); sim.stores["crew"] = {members = {{name = "Mika", model = 5, gun = 2, health = 1}, {name = "Rio", model = 6, gun = 1, health = 1}}}
  local h = sim.load("crew", "mods-builtin/scripts/crew/main.lua"); local made, released = spawner(h)
  sim.poke(h, {label = "Call the crew / send them home"}); sim.run(h, 5, 100); sim.poke(h)
  assert(#made == 2 and status(h, "With you"):find("2 of 2", 1, true), "the crew did not come")
  made[1].dead = true; sim.run(h, 2, 100); assert(released[made[1]] and not released[made[2]], "who fell was not let go")
  sim.poke(h, {label = "Call the crew / send them home"}); assert(released[made[2]], "who went home was not let go")
  sim.everything(h); sim.run(h, 5, 100); h.stop()
end)
case("partner: attacks, then comes back or stays", function()
  reset(); local h = sim.load("partner", "mods-builtin/scripts/partner/main.lua"); local made, released = spawner(h)
  sim.poke(h, {label = "Call / dismiss partner"}); W.target = {kind = "ped", model = 1}; sim.run(h, 2, 100)
  sim.poke(h, {label = "Attack my target"}); assert(status(h, "With you"):find("fighting", 1, true), "no attack")
  W.target.dead = true; sim.run(h, 3, 100); assert(status(h, "With you"):find("following", 1, true), "they did not come back after the fight")
  sim.poke(h, {label = "Wait here"}); W.target = {kind = "ped", model = 1}; sim.run(h, 2, 100); sim.poke(h, {label = "Attack my target"})
  W.target.dead = true; sim.run(h, 3, 100); assert(status(h, "With you"):find("waiting", 1, true), "they did not stay where they waited")
  W.target = nil; sim.everything(h); sim.run(h, 5, 100); h.stop(); assert(released[made[1]], "the partner was not let go")
end)
case("cruise-control: the pad's brake ends it", function()
  reset(); local h = sim.load("cruise-control", P .. "cruise-control/main.lua"); W.car, W.speed = CAR, 20
  sim.poke(h, {label = "Cruise control on / off"}); sim.run(h, 2, 100); assert(status(h, "Cruise control") == "ON", "it did not come on")
  h.vh.key_down = function(k) return k == 0xC9 end; sim.run(h, 1, 100); assert(status(h, "Cruise control") == "off", "the pad's left trigger did not end it")
  W.car = nil; h.stop()
end)
for _, id in ipairs({"train-driver", "speed-records", "photo-mode", "sandbox-guns"}) do
  case(id .. ": every row, on foot and at a wheel", function()
    reset(); local h = sim.load(id, "mods-builtin/scripts/" .. id .. "/main.lua")
    sim.run(h, 5, 100); sim.poke(h); sim.everything(h)
    W.car, W.speed = {kind = "car", model = 0x0D9CA116D9C1B64A}, 12; sim.run(h, 10, 100); sim.poke(h); sim.everything(h)
    W.car = nil; sim.run(h, 3, 100); sim.poke(h); h.stop()
  end)
end
for _, id in ipairs({"dashboard", "weather", "status", "wanted", "weapon", "gamehud", "route-arrows"}) do
  case(id .. ": every row, on foot and at a wheel", function()
    reset(); local h = sim.load(id, P .. id .. "/main.lua")
    sim.run(h, 5, 100); sim.poke(h); sim.everything(h)
    W.car, W.speed = CAR, 12; sim.run(h, 20, 100); sim.poke(h); sim.everything(h); W.car = nil; sim.run(h, 3, 100); sim.poke(h); h.stop()
  end)
end
case("backroom: a parcel, a car, a word at headquarters and their order", function()
  reset(); local h = sim.load("backroom", P .. "backroom/main.lua")
  h.vh.cash, h.vh.cash_add = function() return 9000 end, function() return true end
  h.vh.find_model = function(n) return h.vh.joaat(n) end
  h.vh.give_weapon = function() return true end
  h.vh.model_name = function(k) return k == 1234 and "player_story000_00" or "Banshee (banshee)" end
  h.vh.release = function() return true end
  -- a deal can be a trap by chance: not in this one, it follows the honest way (it failed now and then until 2026-12-22)
  local chance = math.random
  math.random = function(...) if select("#", ...) == 0 then return 0.99 end return chance(...) end
  local THING = {kind = "car", model = h.vh.joaat("banshee")}
  h.vh.spawn_vehicle, h.vh.spawn_object = function() return THING end, function() return THING end
  local mark
  h.vh.marker_add = function(at) mark = at; return 1 end
  -- four metres beside the place: nobody puts a car on you (free.lua)
  W.counters["ENTITY::GET_ENTITY_COORDS"] = function() return mark and {x = mark.x + 4.0, y = mark.y, z = mark.z} or {x = 10.0, y = 20.0, z = 5.0} end
  W.counters["PED::IS_PED_ON_FOOT"] = function() return W.car == nil end
  sim.run(h, 5, 100)
  local mine; for k, v in pairs(sim.stores.backroom) do if k:find("^who_") then mine = v end end
  local function buy(id)
    mark = nil
    mine.offers, mine.sold = {{id = id, seller = 1, trust = 100, price = 100}}, {}
    sim.poke(h, {label = "Buy it"}); h.panels.choose("yes"); sim.run(h, 3, 100)
  end
  buy("pistol"); assert(h.panels.use("Take the parcel"), "no parcel to take"); sim.run(h, 3, 100)
  buy("car"); W.car = THING; sim.run(h, 3, 100); assert(seen("car: handed over"), "no car"); W.car = nil
  W.wanted = 2; buy("word"); sim.run(h, 60, 200); assert(seen("word: handed over"), "no word at headquarters"); W.wanted = 0
  mark = nil; mine.order = {kind = 4, model = "banshee", seller = 1, pay = 1000}
  sim.poke(h, {label = "Bring them the car"}); W.car = THING; sim.run(h, 3, 100); W.car = nil; sim.run(h, 3, 100)
  assert(seen("order: sold"), "the car was not taken")
  sim.poke(h); W.counters["ENTITY::GET_ENTITY_COORDS"], W.counters["PED::IS_PED_ON_FOOT"] = nil, nil; h.stop(); math.random = chance
end)
case("prison: death in custody, the infirmary, and nobody sends a hospital bill", function()
  reset(); sim.stores["prison"], sim.stores["injuries"], sim.stores["hardcore"] = {}, {}, {}
  local h = sim.load("prison", P .. "prison/main.lua"); local i = sim.load("injuries", P .. "injuries/main.lua"); local x = sim.load("hardcore", P .. "hardcore/main.lua")
  local made, bills = {}, 0
  h.vh.store.delete = function(k) sim.stores["prison"][k] = nil end
  h.vh.find_model = function(name) return h.vh.joaat(name) end
  h.vh.spawn_object = function(key) local e = {kind = "object", model = key}; made[e] = true; return e end
  h.vh.spawn_ped = h.vh.spawn_object
  h.vh.delete = function(e) made[e] = nil; return true end
  for _, m in ipairs({i, x}) do m.vh.cash = function() return 9000 end; m.vh.cash_take = function() bills = bills + 1; return true end end
  local function inside(place) return status(h, "Sentence"):find(place, 1, true) ~= nil end
  W.counters["ENTITY::GET_ENTITY_COORDS"] = function()                      -- where the page says you are
    if inside("infirmary") then return {x = -2485.0, y = -3407.0, z = 10.7} elseif inside("station") then return {x = -2654.6, y = -3530.5, z = 10.4} end
    return {x = 10.0, y = 20.0, z = 5.0}
  end
  W.counters["PED::IS_PED_IN_COMBAT"] = function() return false end
  W.counters["PED::IS_PED_ON_FOOT"] = function() return true end; W.counters["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end
  sim.poke(x, {label = "Level", value = 3})
  local function all(seconds) for _ = 1, seconds * 10 do W.now = W.now + 100; h.frame(); i.frame(); x.frame() end end
  local function death() W.ped.dead = true; h.vh.emit("player_died", {}); all(3); W.ped.dead = false; h.vh.emit("player_spawned", {}); all(1) end
  all(1); death(); all(8)
  assert(bills > 0, "a death outside costs nothing: this scenario proves nothing")
  bills = 0
  sim.poke(h, {label = "Try it"}); all(5); assert(inside("station"), "not in the station: " .. status(h, "Sentence"))
  death(); all(18); assert(inside("infirmary"), "not in the infirmary: " .. status(h, "Sentence")); sim.poke(h)
  local room, n = {}, 0; for e in pairs(made) do room[e] = true; n = n + 1 end; assert(n == 5, n .. " things in the infirmary")
  local function left() for e in pairs(made) do if room[e] then return true end end return false end      -- the guard of the station is not furniture
  all(22); assert(inside("station"), "not back in the station: " .. status(h, "Sentence")); assert(not left(), "the furniture stayed")
  assert(bills == 0, "a hospital bill in custody")
  death(); all(18); assert(inside("infirmary"), "the second death"); h.stop(); assert(next(made) == nil, "switched off: the furniture stayed")
  assert(status(h, "Sentence") == "none"); h.vh.emit("player_spawned", {}); all(1); sim.poke(h)
  W.counters["ENTITY::GET_ENTITY_COORDS"], W.counters["PED::IS_PED_IN_COMBAT"], W.counters["PED::IS_PED_ON_FOOT"], W.counters["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = nil, nil, nil, nil; i.stop(); x.stop()
end)
print(failed == 0 and "ALL PASS" or (failed .. " FAILED"))
os.exit(failed == 0 and 0 or 1)
