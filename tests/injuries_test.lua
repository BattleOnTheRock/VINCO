-- Injuries outside the game: hits, bleeding, what helps, death (plain Lua 5.4 with a stand-in "vh").
-- Run: runner.exe tests/injuries_test.lua <folder of the mod>
local folder = arg[1]
local failed, checks = 0, 0
local function readFile(name) local f = io.open(folder .. "/" .. name, "rb"); if not f then return nil end local t = f:read("a"); f:close(); return t end
local CLINIC = {}                                  -- id -> where clinics.txt has it
for id, x, y in (readFile("clinics.txt") or ""):gmatch("(%l+)|[^|\n]+|(%-?[%d.]+)|(%-?[%d.]+)") do CLINIC[id] = {x = tonumber(x), y = tonumber(y)} end
local DOORS = {}                                   -- id -> from doors.txt: x, y, z of the marker before the door, wake: where you wake up
for line in (readFile("doors.txt") or ""):gmatch("[^\r\n]+") do
  local v = {}
  for part in line:gmatch("[^|]+") do v[#v + 1] = tonumber(part) or part end
  if #v == 9 then DOORS[v[1]] = {x = v[7], y = v[8], z = v[9], wake = {x = v[4], y = v[5], z = v[6]}} end
end
local DOOR = DOORS.city
local function expect(ok, what)
  checks = checks + 1
  if not ok then failed = failed + 1 end
  print((ok and "ok    " or "FAIL  ") .. what)
end
local joaat = dofile(arg[0]:match("^.*[/\\]") .. "modsim/name_hash.lua")
math.random = function() return 0.999 end           -- what chance adds to a hit has its cases in the part's own test.lua
local function game(level, clinics)                -- clinics: what is in clinics.txt instead, false: there is no such file, 0: none of the mod's files is there
  local g = {now = 1000, hp = 200, max = 200, bone = nil, by = {}, weapon = {}, speed = 0, car = 0, carSpeed = 0, falling = false, wanted = 0,
             bag = {[0x3ADCAB33] = 1, [0x11B52F05] = 1, [0xD2801C3F] = 1}, cash = 500, keys = {}, logs = {}, calls = {}, timers = {}, status = {}, action = {},
             on = {}, meter = nil, aiming = false, dark = false, saved = {}, pos = {x = 0, y = 0, z = 5}, moves = 0, marks = {}, mission = false, events = {}, drawn = 0}
  local vh = {}
  local N = {
    ["PLAYER::PLAYER_PED_ID"] = function() return g.me or 7 end, ["PLAYER::GET_PLAYER_INDEX"] = function() return 0 end,
    ["ENTITY::IS_ENTITY_DEAD"] = function() return g.hp <= 0 end,
    ["ENTITY::GET_ENTITY_HEALTH"] = function() return g.hp end, ["ENTITY::GET_ENTITY_MAX_HEALTH"] = function() return g.max end,
    ["ENTITY::SET_ENTITY_HEALTH"] = function(_, v) assert(math.type(v) == "integer", "health is a whole number"); g.hp = v end,
    ["ENTITY::GET_ENTITY_COORDS"] = function(p) return p == 7 and {x = g.pos.x, y = g.pos.y, z = g.pos.z} or {x = g.pos.x + p, y = g.pos.y, z = g.pos.z} end,
    ["ENTITY::SET_ENTITY_COORDS"] = function(_, v) g.pos = {x = v.x, y = v.y, z = v.z}; g.moves = g.moves + 1 end,
    ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = function() return true end,
    ["ENTITY::GET_ENTITY_HEADING"] = function() return math.rad(90) end,
    ["ENTITY::GET_ENTITY_SPEED"] = function(e) return e == 7 and g.speed or g.carSpeed end,
    ["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = function(_, p) return g.by[p] or false end,
    ["PED::IS_PED_IN_COMBAT"] = function() return true end, ["PED::IS_PED_HUMAN"] = function() return true end, ["PED::IS_PED_FALLING"] = function() return g.falling end,
    ["PED::IS_PED_ON_FOOT"] = function() return g.car == 0 end, ["PED::GET_VEHICLE_PED_IS_USING"] = function() return g.car end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function() return g.wanted end, ["PLAYER::IS_PLAYER_FREE_AIMING"] = function() return g.aiming end,
    ["CAM::IS_SCREEN_FADED_OUT"] = function() return g.dark end, ["INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED"] = function() return 1 end,
    ["INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID"] = function(_, id) return g.bag[id] or 0 end,
  }
  vh.native = function(name, ...) g.calls[name] = {n = (g.calls[name] and g.calls[name].n or 0) + 1, ...}; if N[name] then return N[name](...) end return false end
  vh.joaat, vh.ticks = joaat, function() return g.now end
  vh.log = function(t) g.logs[#g.logs + 1] = t end
  vh.notify = vh.log
  dofile((arg[0]:match("^(.*[/\\])") or "") .. "panels_stub.lua")(vh, g)
  vh.has = function() return true end
  g.read = {}                                      -- which of the part's own files were handed out: the real ones, as they lie beside main.lua
  vh.read_file = function(name)
    if clinics == 0 then return nil end
    if clinics == nil or name ~= "clinics.txt" then local t = readFile(name); g.read[name] = t ~= nil or nil; return t end
    return clinics or nil
  end
  vh.model_key = function(e) return e * 11 end
  vh.hit_bone = function() return g.bone and joaat(g.bone) end
  vh.weapon = function(p) return g.weapon[p] end
  vh.nearby_people = function() local t = {}; for p in pairs(g.weapon) do t[#t + 1] = p end return t end
  vh.key_code, vh.key_down = function() return 96 end, function(k) return g.keys[k] or false end
  vh.dim = function(a) g.dimmed = a end
  vh.meter = function(_, label, v) g.meter = label and v or nil end
  local later
  function later(ms, co) g.timers[#g.timers + 1] = {g.now + ms, function()
    local ok, wait = coroutine.resume(co); assert(ok, wait)
    if coroutine.status(co) ~= "dead" then later(wait, co) end
  end} end
  vh.after = function(ms, fn) later(ms, coroutine.create(fn)) end
  vh.wait = function(ms) coroutine.yield(ms) end
  vh.give_item = function(id, c) if g.noBag then return false end g.bag[id] = (g.bag[id] or 0) + c return true end
  vh.take_item = function(id, c) assert(g.bag[id] >= c); g.bag[id] = g.bag[id] - c return true end
  vh.mission = function() return g.mission end
  vh.session = function() return 1 end
  vh.cash = function() return g.cash end
  vh.road_near = function(v) return {x = v.x + 40, y = v.y, z = 3}, 0 end        -- the road runs north, 40 m east of the building
  vh.marker_add = function(v) g.marks[#g.marks + 1] = v; return #g.marks end
  vh.marker_remove, vh.marker_name, vh.marker_colour = function(i) g.marks[i] = false end, function() end, function() end
  vh.open_page = function(t) g.opened = t; return true end
  vh.emit = function(e, v) g.events[#g.events + 1] = {e, v}; if g.on[e] then g.on[e](e, v) end end
  vh.world_to_screen = function() return .5, .5 end
  vh.draw_rect = function() g.drawn = g.drawn + 1 end
  vh.draw_text = function() end
  vh.on = function(e, fn) g.on[e] = fn end
  vh.on_stop = function(fn) g.stop = fn end
  vh.on_frame = function(fn) g.frame = fn end
  vh.cash_take = function(a) if g.cash < a then return false, "not enough" end g.cash = g.cash - a return true end
  vh.store = {get = function(k, d) if g.saved[k] == nil then return d end return g.saved[k] end, set = function(k, v) g.saved[k] = v end}
  vh.page = function()
    local p = {}
    for _, f in ipairs({"section", "help", "info"}) do p[f] = function() end end
    p.status = function(_, l, fn) g.status[l] = fn end
    p.action = function(_, l, fn) g.action[l] = fn end
    p.key = function() end
    p.settings = function(_, list) g.cfg = {}; for _, d in ipairs(list) do g.cfg[d.id] = d.default end; g.cfg.level = level or 2; return g.cfg end
    return p
  end
  local env = setmetatable({vh = vh}, {__index = _G})
  local f = assert(io.open(folder .. "/main.lua", "rb"))
  local src = f:read("a"); f:close()
  assert(load(src, "injuries", "t", env))()
  function g.run(seconds)
    for _ = 1, math.floor(seconds * 20 + .5) do
      g.now = g.now + 50
      g.frame()
      for i = #g.timers, 1, -1 do local t = g.timers[i]; if g.now >= t[1] then table.remove(g.timers, i); t[2]() end end
    end
  end
  function g.hit(loss, bone, by, weapon) g.bone = bone; if by then g.by[by], g.weapon[by] = true, weapon end; g.hp = g.hp - loss; g.run(0.3) end
  function g.wounds() return g.status.Wounds() end
  g.run(1)
  return g
end
local GUN, KNIFE, BAT = 0x1234, 0x4969611C, 0xA856495A
do                                                 -- the money files beside the part are the real ones: bills.lua and, read by it, purse.lua
  local a = game()
  expect(a.read["bills.lua"] and a.read["purse.lua"] and a.status["Bills that wait (in testing)"]() == "none", "bills.lua and purse.lua beside the part are read, and nothing waits")
end

local g = game()
expect(g.wounds() == "none" and g.meter == nil, "unhurt: nothing shown")
g.speed = 3
g.hit(24, "skel_l_calf", 20, GUN)
expect(g.wounds():find("Gunshot wound, left lower leg", 1, true), "a bullet in the calf: " .. g.wounds())
expect(g.calls["PED::SET_PED_MAX_MOVE_BLEND_RATIO"] and g.calls["PED::SET_PED_MAX_MOVE_BLEND_RATIO"][2] < 3, "leg: you are slower")
local before = g.hp; g.run(20)
local lost = before - g.hp
expect(lost >= 18 and lost <= 26, "it bleeds: " .. lost .. " of 200 in 20 s")
expect(#g.wounds():gsub("[^,]", "") == 1, "the bleeding itself is no new hit: " .. g.wounds())
g.action["Put on a bandage"](); g.run(4.5); before = g.hp; g.run(20)
expect(before - g.hp >= 9 and before - g.hp <= 13, "one bandage halves it: " .. before - g.hp)
g.action["Put on a bandage"](); g.run(4.5); before = g.hp; g.run(20)
expect(before == g.hp and g.status.Bleeding() == "no", "the second closes it")
g.action["Put on a bandage"](); g.run(5)
expect(g.saved.stock.bandage == 0, "a bandage is not wasted on a closed wound")
g.action["Buy a bandage ($15)"]()
expect(g.cash == 500, "bandages are sold at clinics only")
g.action["Test: open the clinic menu"]()
expect(g.opened == "Clinic", "the clinic menu opens")
g.run(301)
expect(g.wounds() == "none", "closed for five minutes: healed")
expect(g.calls["PED::SET_PED_MAX_MOVE_BLEND_RATIO"][2] == 3.0, "you walk as before")

g = game(); g.speed = 0
g.hit(10, "skel_r_forearm", 20, GUN)
expect(g.wounds():find("Graze"), "a small hit is a graze"); g.run(6)
expect(g.status.Bleeding() == "no", "five seconds still: a graze clots")

g = game(); g.hit(20, "skel_spine2", 2, KNIFE)
expect(g.wounds():find("Stab wound, chest", 1, true), "a knife close by stabs: " .. g.wounds())
g = game(); g.hit(20, "skel_head", 2, BAT)
expect(g.wounds():find("Concussion"), "a bat on the head"); g.run(1)
expect(g.calls["PED::_SET_PED_DRUNKNESS"] and g.calls["PED::_SET_PED_DRUNKNESS"][2] == true, "you sway")
g.bag[0x3ADCAB33] = 0; g.run(1)
expect(g.calls["PED::_SET_PED_DRUNKNESS"][2] == false, "painkillers: no swaying")
g.run(300); expect(g.wounds() == "none", "a concussion passes")
g = game(); g.hit(20, "skel_head", 40, BAT)
expect(g.wounds() == "none", "a bat 40 m away did not do it")

g = game(); g.falling = true; g.run(1); g.falling = false; g.hit(60, "skel_l_foot")
expect(g.wounds():find("Broken left foot"), "a deep fall breaks the leg")
g.run(1000); expect(g.wounds():find("Broken left foot"), "without a splint it does not heal")
g.pos = {x = DOOR.x + 40, y = DOOR.y, z = DOOR.z}; g.run(1)
g.pos = {x = DOOR.x, y = DOOR.y, z = DOOR.z}; g.run(1)      -- the marker stands before the door since 2026-12-26, not at the edge of the road
expect(not g.panel, "nothing opens by itself at the marker"); g.use("Talk to the nurse")      -- since 2026-12-30: only when you ask
expect(g.panel and g.panel.spec.title == "Vice City Hospital" and g.status["You are at"]() == "Vice City Hospital", "talking to the nurse asks what you need")
expect(g.panel.ids.all and g.panel.spec.text:find("Broken left foot"), "it names the wounds and offers the whole treatment"); g.opened = nil; g.choose("page"); expect(g.opened == "Clinic", "everything else is on the clinic's page")
g.action["Buy a splint ($40)"](); expect(g.cash == 460, "a splint costs $40"); g.action["Put on a splint"](); g.run(601)
expect(g.wounds() == "none", "with a splint it does")
g = game(); g.car, g.carSpeed = 9, 30; g.run(1); g.carSpeed = 2; g.run(0.2); g.hit(30, "skel_spine3")
expect(g.wounds():find("Concussion"), "a crash without anybody near: " .. g.wounds())

g = game(); g.speed = 3; g.hit(24, "skel_l_thigh", 20, GUN)
local t = 0; while g.hp > 0 and t < 600 do g.run(1); t = t + 1 end
expect(g.hp <= 0 and t > 120 and t < 200, "Realistic, untreated: dead after " .. t .. " s")
expect(g.dimmed ~= nil, "near the end the picture goes dark")
g.on.player_died(); g.hp = 200; g.on.player_spawned(); g.run(2)
expect(g.wounds() == "none" and g.hp == 200, "a new life has no wounds")
g = game(1); g.speed = 3; g.hit(24, "skel_l_thigh", 20, GUN); g.run(600)
expect(g.hp == 30, "Light: bleeding stops at 15 % (" .. g.hp .. ")")
g = game(3); g.speed = 3; g.hit(24, "skel_l_thigh", 20, GUN)
t = 0; while g.hp > 0 and t < 600 do g.run(1); t = t + 1 end
expect(t < 120, "Hard: dead after " .. t .. " s")

g = game(); g.speed = 3; g.hit(40, "skel_pelvis", 20, GUN)
expect(g.wounds():find("Inner bleeding"), "a heavy hit in the belly bleeds inside")
g.action["Put on a bandage"](); g.run(5); expect(g.saved.stock == nil, "a bandage does not help there")
g.bag[0xD2801C3F] = 0; g.run(1); before = g.hp; g.run(20)
expect(before - g.hp >= 3 and before - g.hp <= 6, "a first aid kit slows it down: " .. before - g.hp)
-- a clinic: marker between the road and the building, a menu once, not again until you were away
local spot = DOORS.vitus
g.pos = {x = spot.x + 26, y = spot.y, z = 3}; g.run(1)
expect(g.saved.spots_2 == nil, "its place is known: nothing is reckoned from the road"); expect(g.drawn > 0, "its sign can be seen")
g.wanted = 2; g.pos = {x = spot.x, y = spot.y, z = 3}; g.run(1); expect(g.opened == nil, "closed for you while the police are after you")
g.wanted = 0; g.pos = {x = spot.x + 20, y = spot.y, z = 3}; g.run(1); g.pos = {x = spot.x + 1, y = spot.y, z = 4}; g.run(1)
expect(not g.panel, "walk in: nothing opens by itself"); g.use("Talk to the nurse")
expect(g.panel and g.panel.kind == "decide", "talk to the nurse: the clinic asks"); g.choose(nil, "closed"); g.opened = nil
before = g.hp; g.run(30); expect(before == g.hp, "you do not bleed at the clinic")
expect(g.opened == nil and not g.panel, "it does not ask again by itself")
expect(g.status["All of it would cost"]() == "$550", "surgery and a drip: " .. g.status["All of it would cost"]())
g.action["Set a broken bone ($250)"](); expect(g.cash == 500, "nothing broken: nothing to pay")
g.action["Surgery: bullets, stabs, lung, inner bleeding ($450)"]()
expect(g.cash == 50 and g.wounds() == "none", "surgery: healed, $450")
g.action["Drip and rest: full health ($100)"](); expect(g.hp == 200 and g.cash == 0, "without Economy: the last $50, the rest is written off")
g.hit(20, "skel_l_calf", 20, GUN); g.on.economy("economy", {owe = 0}); g.action["Full treatment"]()
local e = g.events[#g.events]
expect(e[1] == "bill" and e[2].amount == 550 and e[2].kind == "medical" and e[2].from == "St. Vitus Medical Center" and g.wounds() == "none", "with Economy: a bill")
-- one whose door nobody has written down: between the road and the building
do
  local r = game(nil, "elsewhere|Elsewhere Clinic|3000|3000|5"); r.pos = {x = 3100, y = 3000, z = 3}; r.run(1)
  local s = r.saved.spots_2 and r.saved.spots_2.elsewhere
  expect(s and s.x < 3040 and s.x > 3020 and s.z == 3, "without a known door the marker stands beside the road: " .. (s and s.x or "nowhere"))
end
-- dying: a bill, and you wake up beside the nearest marker without opening its menu
g = game(); g.speed = 3; g.pos = {x = 900, y = 2000, z = 9}; g.hit(30, "skel_l_calf", 20, GUN); g.on.economy("economy", {owe = 0})
g.hp = 0; g.on.player_died(); g.dark = true; g.run(1); g.hp = 200; g.pos = {x = 5000, y = 5000, z = 1}; g.on.player_spawned(); g.run(3)
expect(g.moves == 0, "waits for the game's own way back"); g.dark = false; g.on.economy("economy", {owe = 0}); g.run(4)
spot = DOORS.vitus.wake
expect(g.moves >= 1 and math.sqrt((g.pos.x - spot.x) ^ 2 + (g.pos.y - spot.y) ^ 2) < .1, "you wake up before the door of the nearest clinic")
expect(g.opened == nil, "the clinic menu stays closed")
local billed; for _, ev in ipairs(g.events) do if ev[1] == "bill" then billed = ev[2].amount end end
expect(billed == 600, "hospital bill: $500 and $100 for the wound")
g = game(); g.mission = true; g.hp = 0; g.on.player_died(); g.hp = 200; g.on.player_spawned(); g.run(8)
expect(g.moves == 0 and g.cash == 0, "in a mission you are not moved, the bill comes all the same")
g = game(); g.speed = 3
for i = 1, 6 do g.hit(24, ({"skel_l_calf", "skel_r_hand", "skel_spine2"})[i % 3 + 1], 20 + i, GUN) end
expect(select(2, g.wounds():gsub("Gunshot", "")) == 2, "at most two heavy wounds: " .. g.wounds())
g.bag[0xD2801C3F] = 0; g.run(1); expect(g.status.Bleeding() == "no", "a first aid kit closes them")
g = game(); g.speed = 3; g.hit(24, "skel_l_calf", 20, GUN); g.dark = true; before = g.hp; g.run(30)
expect(before == g.hp, "a dark screen: nothing bleeds"); g.dark = false
g.on.slept(nil, {hours = 8}); expect(g.wounds() == "none", "a night's sleep")
g = game(); g.hp = 199; g.run(1); g.hp = 198; g.run(1); expect(g.wounds() == "none", "hunger is no wound")
g = game(); g.cfg.measure = true; g.hit(40, "skel_l_calf", 20, GUN)
expect(g.wounds() == "none" and g.logs[#g.logs]:find("bone 0x"), "only measure: " .. g.logs[#g.logs])
for l, fn in pairs(g.action) do if l:find("^Test") then local ok, e = pcall(fn); expect(ok, l .. (e and " " .. tostring(e) or "")) end end
g.stop(); expect(g.meter == nil or g.meter == 1, "switched off")
-- the bandage is the game's Gauze
do
  local GAUZE = 0xA059B91C
  local b = game()
  b.bag[GAUZE] = 1
  b.run(3)
  expect(b.status["In your pockets"]():find("^3 bandages") ~= nil, "Gauze in the bag counts as a bandage: " .. b.status["In your pockets"]())
  b.action["Put on a bandage"](); b.run(5)
  expect(b.bag[GAUZE] == 1, "nothing to bandage: the Gauze stays")
  local row = "Test: gunshot wound, leg"
  if row then
    b.action[row](); b.run(2); b.action["Put on a bandage"](); b.run(6)
    expect(b.bag[GAUZE] == 0 and b.saved.stock == nil, "the Gauze is used before the mod's own bandages")
  else expect(false, "no test row for a wound") end
end
do                                                -- two leads, each with wounds of their own
  local c = game(); c.action["Test: gunshot wound, leg"](); c.run(1); local hurt = c.wounds(); expect(hurt ~= "none", "one lead is hurt: " .. hurt)
  c.me = 8; c.run(1); expect(c.wounds() == "none", "the other lead is not"); c.me = 7; c.run(1); expect(c.wounds() ~= "none", "back again: still hurt, a switch heals nothing")
  c.on.player_spawned("player_spawned"); c.run(1); expect(c.wounds() == "none", "a new start: none")
end
do                                                -- an ambulance of City services, and the papers of the phone
  local a = game(); a.speed = 3; a.hit(24, "skel_l_calf", 20, GUN); a.run(30);
  for l, fn in pairs(a.action) do if l:find("^Test") and l:lower():find("br[oe][ka]") then fn() end end
  a.hp = 40; a.run(0.3)
  local function sent(e) for i = #a.events, 1, -1 do if a.events[i][1] == e then return a.events[i][2] end end end
  local function report() a.on.docs_ask("docs_ask", {}); return sent("docs").list end
  local d = report(); expect(d[1].items[1].right:find("wound") and d[1].tone == "bad" and d[1].items[1].fields[2][2] == "yes", "medical report: " .. d[1].sub .. ", bleeding")
  local cash = a.cash; a.on.ambulance("ambulance", {}); expect(a.hp == 120 and sent("ambulance_done") and a.cash == cash, "ambulance: 60 % health, the bill is the caller's")
  expect(a.status.Bleeding() == "no", "ambulance: nothing bleeds any more"); a.run(20); expect(a.hp >= 120, "ambulance: and it stays so")
  d = report(); expect(d[1].tone == "warn" and #d[1].items > 2, "medical report: the wounds are still there, for a clinic")
  a.hp = 180; a.on.ambulance("ambulance", {}); expect(a.hp == 180, "ambulance: never less than you had")
  a.hp = 0; local n = #a.events; a.on.ambulance("ambulance", {}); expect(#a.events == n and a.hp == 0, "ambulance: too late")
  local e = game(); e.on.docs_ask("docs_ask", {}); expect(#e.events[#e.events][2].list == 1 and e.events[#e.events][2].list[1].sub == "No wounds", "documents: healthy, no invoices")
  e.hit(24, "skel_l_calf", 20, GUN); e.hp = 0; e.run(1); e.on.player_died("player_died"); e.run(5); e.hp = 200; e.dark = false; e.on.player_spawned("player_spawned"); e.run(20)
  e.on.docs_ask("docs_ask", {}); local list = e.events[#e.events][2].list
  expect(list[2] and list[2].items[1].right == "$" .. list[2].items[2].right:sub(2) and #e.saved.invoices == 1, "documents: the bill of the hospital is among the invoices: " .. (list[2] and list[2].sub or "none"))
end
-- clinics.txt gone, or nothing in it that can be read: no clinic, and everything else goes on
for what, text in pairs({["no clinics.txt"] = false, ["main.lua alone"] = 0, ["only notes in it"] = "# Clinics\n# id|name|x|y|z\n", ["broken lines"] = "city|Vice City Hospital|-1046\ncity|Hospital|1.2.3|909|5\n"}) do
  local fine, why = pcall(function()
    local a = game(2, text)
    a.speed = 3; a.run(2); a.hit(30, "skel_l_calf", 20, GUN)
    assert(text == 0 and a.wounds() == "none" or text ~= 0 and a.wounds():find("Gunshot"), "no wound")      -- alone: harm.lua is gone, and with it what a hit means
    a.on.clinic_take("clinic_take", {fee = 120}); a.run(1)
    local e = a.events[#a.events]; assert(e[1] == "clinic_done" and e[2].ok == false, "clinic_take has no answer")
    a.hp = 0; a.run(1); a.on.player_died("player_died"); a.run(5); a.hp = 200; a.on.player_spawned("player_spawned"); a.run(8)
    assert(a.moves == 0 and a.dimmed ~= 1, "you were moved")
    assert(a.cash == 0 and #a.saved.invoices == 1 and a.saved.invoices[1].from == "Clinic", "no bill")
    for _, l in ipairs({"docs_ask", "contacts_ask", "web_ask", "places_ask"}) do a.on[l](l, {}) end
    a.action["Test: open the clinic menu"](); a.action["Move the nearest clinic's marker here"](); a.run(1)
    assert(a.status["Bills that wait (in testing)"]() == "none", "the row of the bills")
    assert((text == 0) == (a.read["bills.lua"] == nil), "bills.lua: " .. tostring(a.read["bills.lua"]))      -- alone: the wallet as it always was; else the real file
  end)
  expect(fine, what .. ": it runs on" .. (fine and "" or ": " .. tostring(why)))
end
print((failed == 0 and "PASS" or "FAIL") .. ": " .. checks .. " checks, " .. failed .. " failed")
if failed > 0 then error("injuries_test failed") end
