-- Test of Hospital (docs/mod-tests.md). First everything it decides, with an ambulance, a doctor and people that are only pretended: nothing is
-- spawned, you are not moved, and only the test's money is paid. In the game two things more, at the end: one real ambulance that takes you to a
-- hospital, and a round of all thirteen hospitals that measures the entrances and looks for the rooms of the two that have some.
local CAR, DRIVER, ONE, TWO, DOC, PAT, OWN = 900001, 900002, 900003, 900004, 900005, 900006, 900007
local DRIVE, OUT, WALK, GO, ENTER = "TASK::TASK_VEHICLE_DRIVE_TO_COORD", "TASK::TASK_LEAVE_ANY_VEHICLE", "TASK::TASK_GO_TO_ENTITY", "TASK::TASK_GO_TO_COORD_ANY_MEANS", "TASK::TASK_ENTER_VEHICLE"
local real = vh.native("PLAYER::PLAYER_PED_ID")
local me = "you"                                -- in the pretended world: each part gets objects of its own for the same person
local cfg = T.need("cfg")
local w                                          -- the pretended world: who is where, in which vehicle, how healthy
local ON = {real = true, others = false, offer = false, people = false, marks = false, inside = false, wake = false}
local function reset()                           -- nothing of the case before is left, as long as its world still answers
  local c = T.get("case") if c then c.items = {} T.need("finish")(c, nil, {now = true, silent = true}) end
  T.need("crews").stop() T.need("clearOutside")() T.set("within", nil)
  for key in pairs(T.need("found")) do T.need("dropFound")(key) end
  for key in pairs(T.need("aided")) do T.need("aided")[key] = nil end
end
local function world(o)
  if w then reset() end
  local was = {}
  for k, v in pairs(ON) do was[k] = cfg[k] cfg[k] = v end
  for k, v in pairs(o or {}) do cfg[k] = v end
  T.later(function() for k, v in pairs(was) do cfg[k] = v end end)
  w = {at = {[me] = {x = -1046.0, y = -600.0, z = 5.0}, [CAR] = {x = 0.0, y = 0.0, z = 5.0}, [PAT] = {x = -1043.0, y = -600.0, z = 5.0}, [OWN] = {x = -1046.0, y = -590.0, z = 5.0}}, inside = {}, life = {[me] = 80, [PAT] = 80},
       clock = 600, stars = 0, seats = 3, peds = {DRIVER, ONE, TWO, DOC}, calls = {}, released = {}, speed = {}, dark = 0, down = {}}
  local mine, seats = {}, {}
  w.sits = seats
  local function own(name, fn) mine[name] = fn end
  local function quiet(...) for _, name in ipairs({...}) do own(name, function() end) end end
  own("ENTITY::GET_ENTITY_COORDS", function(e) return w.at[w.inside[e] or e] or w.at[me] end)
  own("ENTITY::DOES_ENTITY_EXIST", function(e) return not (e == CAR and w.lost) end)
  own("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == e end)
  own("ENTITY::GET_ENTITY_SPEED", function(e) return w.speed[e] or 0.0 end)
  own("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end)
  own("ENTITY::GET_ENTITY_HEALTH", function(e) return w.life[e] or 200 end)
  own("ENTITY::GET_ENTITY_MAX_HEALTH", function() return 200 end)
  own("ENTITY::SET_ENTITY_HEALTH", function(e, v) w.life[e] = v end)
  own("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) w[e == me and "held" or "fixed"] = on end)
  own("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) w.at[e] = {x = p.x, y = p.y, z = p.z} w.inside[e] = nil end)
  own("ENTITY::SET_ENTITY_COORDS", function(e, p) w.at[e] = {x = p.x, y = p.y, z = p.z} w.put = e == CAR and {x = p.x, y = p.y} or w.put end)
  own("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", function() return true end)
  own("ENTITY::IS_ENTITY_ON_SCREEN", function() return false end)
  own("ENTITY::IS_ENTITY_IN_WATER", function() return w.wet == true end)
  own("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function(e, d) local c = w.at[e] return {x = c.x + d.x, y = c.y + d.y, z = c.z + d.z} end)
  own("PED::GET_VEHICLE_PED_IS_USING", function(e) return w.inside[e] end)
  own("PED::SET_PED_INTO_VEHICLE", function(e, car, seat) if w.refuses then return end w.inside[e], seats[e], w.putIn = car, seat, (w.putIn or 0) + 1 end)
  local function leave(e) if w.inside[e] then w.at[e] = {x = w.at[w.inside[e]].x + 2, y = w.at[w.inside[e]].y, z = 5} end w.inside[e], seats[e] = nil, nil end
  own("PED::_WARP_PED_OUT_OF_VEHICLE", leave)
  own(OUT, function(e) leave(e) end)
  own(ENTER, function(e, car, _, seat) if w.refuses or w.slow then return end w.inside[e], seats[e] = car, seat end)
  own("VEHICLE::IS_VEHICLE_SEAT_FREE", function(car, seat) for e, s in pairs(seats) do if s == seat and w.inside[e] == car then return false end end return true end)
  own("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", function(car) return car == OWN and (w.ownSeats or 3) or w.seats end)
  own("VEHICLE::IS_VEHICLE_DRIVEABLE", function() return not w.wreck end)
  own("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return w.noCar and 0 or OWN end)
  own("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end)
  own(DRIVE, function(_, _, to) w.drives = (w.drives or 0) + 1 if not w.stuck then w.at[CAR] = {x = to.x, y = to.y + 8, z = to.z} end end)
  own(WALK, function(e, to) local p = w.at[w.inside[to] or to] w.at[e] = {x = p.x + 1, y = p.y, z = 5} end)
  own(GO, function(e, to) w.at[e] = {x = to.x, y = to.y, z = to.z} end)
  own("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(e) w.kneels = e end)
  own("PED::IS_PED_USING_SCENARIO_HASH", function() return true end)
  own("PED::IS_PED_USING_ANY_SCENARIO", function() return false end)
  own("PED::IS_PED_RAGDOLL", function(e) return w.down[e] == true end)
  own("PED::WAS_PED_KNOCKED_OUT", function(e) return w.down[e] == true end)
  own("PED::IS_PED_HUMAN", function() return true end)
  for _, name in ipairs({"PED::IS_PED_IN_COMBAT", "TASK::IS_PED_IN_WRITHE", "STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS", "CAM::IS_SCREEN_FADED_OUT"}) do own(name, function() return false end) end
  own("CLOCK::GET_CLOCK_HOURS", function() return w.clock // 60 end)
  own("CLOCK::GET_CLOCK_MINUTES", function() return w.clock % 60 end)
  own("CLOCK::ADD_TO_CLOCK_TIME", function(h, m) w.clock = (w.clock + h * 60 + m) % 1440 end)
  own("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", function(_, on) w.muted = on end)
  own("VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", function(_, on) w.siren = on end)
  own("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() local p, r = w.at[me], w.room return r and math.abs(p.x - r.x) < 3 and math.abs(p.y - r.y) < 3 and 77 or 0 end)
  own("INTERIOR::GET_INTERIOR_AT_COORDS", function(p) local r = w.room return r and math.abs(p.x - r.x) < 3 and math.abs(p.y - r.y) < 3 and 77 or 0 end)
  own("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", function() return 5 end)
  own("ENTITY::SET_ENTITY_HEADING", function(e, way) if e == CAR then w.turned = way end end)
  own("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0, y = 0, z = w.camera or 0} end)
  quiet("STREAMING::REQUEST_COLLISION_AT_COORD", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "PED::SET_PED_KEEP_TASK", "PED::SET_DRIVER_ABILITY",
    "PED::SET_DRIVER_AGGRESSIVENESS", "PED::SET_PED_MAX_MOVE_BLEND_RATIO", "TASK::CLEAR_PED_TASKS", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_VEHICLE_DRIVE_WANDER", "TASK::SET_DRIVE_TASK_CRUISE_SPEED",
    "TASK::SET_DRIVE_TASK_DRIVING_STYLE", "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "VEHICLE::BRING_VEHICLE_TO_HALT", "VEHICLE::SET_VEHICLE_ENGINE_ON", "VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", "VEHICLE::SET_VEHICLE_DOORS_SHUT",
    "VEHICLE::_0xBF8DB1700AE93DC1", "VEHICLE::_0x1B9107B9A2DDFF65", "AUDIO::SET_SIREN_WITH_NO_DRIVER", "_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", "CLOCK::SET_CLOCK_TIME")
  local function answer(real)
    return function(name, ...)
      local f = mine[name]
      if not f then return real(name, ...) end
      w.calls[name] = (w.calls[name] or 0) + 1
      local args = table.pack(...)
      for i = 1, args.n do if type(args[i]) == "userdata" then args[i] = me end end
      return f(table.unpack(args, 1, args.n))
    end
  end
  for _, from in ipairs({"", "=crew", "=rooms", "=stage"}) do
    local part = from ~= "" and from or nil
    local real = T.need("n", part)
    T.set("n", answer(real), part)
    T.later(function() T.set("n", real, part) end)
  end
  T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("find_model", function() return 1 end)
  T.fakeVh("model_key", function() return 0xABC end)
  T.fakeVh("story_person", function(p) return w.story == p end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("nearby_people", function() return w.people or {} end)
  T.fakeVh("road_near", function(p) if w.noRoad then return nil end if w.roads then return w.roads(p) end return {x = p.x + 12, y = p.y, z = 4}, 0 end)
  T.fakeVh("spawn_vehicle", function(_, p, way) if w.none then return nil end w.at[CAR], w.placed = {x = p.x, y = p.y, z = p.z}, {x = p.x, y = p.y, way = way} return CAR end)
  T.fakeVh("spawn_ped", function() if w.nobody then return nil end return table.remove(w.peds, 1) end)
  T.fakeVh("release", function(e) w.released[e] = true return true end)
  T.fakeVh("delete", function(e) w.released[e] = true return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  local prompt, talk = vh.prompt, vh.talk          -- a pretended person has no place for a prompt
  T.fakeVh("prompt", function(o) if math.type(o.entity) == "integer" then local c = {} for k, v in pairs(o) do c[k] = v end c.entity, c.at = nil, {x = 0, y = 0, z = 0} o = c end return prompt(o) end)
  T.fakeVh("talk", function(o) if math.type(o.ped) == "integer" then o.ped = nil end return talk(o) end)
  T.fakeVh("dim", function(v, _, text) w.dark = v if text then w.caption = text end end)
  for _, k in ipairs({"helped", "count", "started", "report", "checkup", "spots"}) do
    local old = T.get(k)
    T.later(function() T.set(k, old) vh.store.set(k, old) end)
  end
  T.set("helped", {}) T.set("count", 0) T.set("started", nil) T.set("report", nil) T.set("checkup", nil) T.set("spots", {})
  T.set("runs", function(part) return w[part] == true end)
  local real = T.need("CARE_TIME") T.set("CARE_TIME", 2) T.later(function() T.set("CARE_TIME", real) end)
  T.emit("economy", {owe = 0, pay = 1, cost = 1}) T.wait(50)      -- the level of prices of the case before is forgotten
  T.set("economyAt", -99999) T.set("woundsAt", -99999) T.set("billAt", nil) T.set("custodyAt", nil)
  local realRuns = T.need("runs")
  T.later(function() T.set("runs", realRuns) end)
  T.later(reset)                                 -- first of all, while the world still answers
  T.purse(2000, 0)
  T.wait(300)
  T.mark()
end
-- "runs" is replaced above before its real one is kept: so the real one is taken here, once.
local runsReal = T.need("runs")
T.later(function() T.set("runs", runsReal) end)

local function case() return T.get("case") end
local function state() return case() and case().state or "none" end
local function unit() return case() and case().unit end
local function till(what, ms) return T.till(ms or 9000, function() return state() == what end) end
local function panel(words, ms) return T.till(ms or 6000, function() local p = T.panel() return p ~= nil and (p.text or ""):find(words, 1, true) ~= nil end) end
local function option(id) for _, o in ipairs((T.panel() or {options = {}}).options or {}) do if o.id == id then return o end end end
local function states()                          -- every "hospital_state" of an id, in their order
  local list = {}
  local id = vh.on("hospital_state", function(_, v) list[#list + 1] = v end)
  T.later(function() vh.off(id) end)
  return list, function() local t = {} for i, v in ipairs(list) do t[i] = v.state end return table.concat(t, " ") end
end
local function toChoice() T.press("Call an ambulance") return T.till(9000, function() return T.panel() ~= nil and option("stay") ~= nil end) end
local function home() return math.abs(w.at[me].x + 1046) < 5 and math.abs(w.at[me].y + 600) < 5 end
local CITY = {x = -1046.4, y = 908.8}
local function atHospital() return T.need("S").far(w.at[me], CITY) < 40 end

-- Nothing of these needs the game, and together they last four minutes: in the game the time goes to what only the game can answer.
local function long(name, fn) T.case(name, function() if T.rehearsal then fn() else T.skip(name, "checked without the game") end end) end

T.case("the list of hospitals", function()
  local list, names = T.need("HOSPITALS"), {}
  for _, h in ipairs(list) do names[#names + 1] = h.name end
  T.ok("thirteen, each with a place and a doctor", #list == 13 and list[1].x == -1046.4 and list[13].doctor:find("^Dr%. ") ~= nil, table.concat(names, ", "))
  T.ok("rooms only where the game's data has some", T.need("rooms").rooms.city ~= nil and T.need("rooms").rooms.vitus ~= nil and next(T.need("rooms").rooms, next(T.need("rooms").rooms, next(T.need("rooms").rooms))) == nil)
  world()
  local s = T.need("entrance")(list[1])
  T.ok("the entrance lies between road and building, clear of the clinic's marker", math.abs(s.x - (CITY.x + 6)) < .1 and math.abs(s.y - (CITY.y - 8)) < .1, string.format("%.1f %.1f", s.x - CITY.x, s.y - CITY.y))
  T.ok("the nearest is found", T.says("Nearest hospital"):find("Vice City Hospital", 1, true) ~= nil, T.says("Nearest hospital"))
  w.noRoad = true T.set("spots", {})
  T.ok("no road known: no entrance yet", T.need("entrance")(list[1]) == nil)
end)

long("an ambulance, the ride and the doctor", function()
  world()
  local list, said = states()
  T.press("Call an ambulance") T.wait(50)
  T.ok("it answers in the same moment", said() == "coming" and state() == "coming", said())
  if not T.ok("medics look after you, then you choose", T.till(9000, function() return option("stay") ~= nil end), state()) then return end
  T.ok("a driver and two medics", unit().driver == DRIVER and #unit().crew == 2, #unit().crew .. " medics")
  T.ok("the siren is silent at the place", w.muted == true)
  T.ok("60 % of your health, and somebody knelt", w.life[me] == 120 and w.kneels ~= nil, w.life[me])
  T.ok("Injuries was asked to dress the wounds", T.sent("ambulance") == 1)
  T.ok("three ways, the ride has a free seat", (option("ride").why or "") == "" and option("now") ~= nil, tostring(option("ride") and option("ride").why))
  w.stuck = true                                 -- it does not move from its place: time to look at the ride
  T.answer("ride")
  T.ok("you sit behind the medics", till("riding", 25000) and w.sits[me] == 2, state() .. ", seat " .. tostring(w.sits[me]))
  T.wait(300)
  T.ok("the line at the top says where to", (T.task("hospital") or ""):find("Ambulance", 1, true) ~= nil and (T.task("hospital") or ""):find("km", 1, true) ~= nil, tostring(T.task("hospital")))
  w.stuck, w.at[CAR] = nil, {x = CITY.x + 12, y = CITY.y, z = 5}
  T.ok("the doctor asks", panel("Let me see what it is", 12000), state() .. ", " .. tostring(T.panel() and T.panel().text))
  T.ok("you stand at the hospital, on your feet", atHospital() and w.inside[me] == nil and w.held ~= true)
  T.ok("the ambulance and its people are handed back", w.released[CAR] and w.released[DRIVER] and w.released[ONE] and w.released[TWO])
  T.ok("nothing paid yet", vh.cash() == 2000, vh.cash())
  T.answer("xray")
  T.ok("the findings", panel("The X-ray shows nothing else"), tostring(T.panel() and T.panel().text))
  T.near("45 minutes on the clock", w.clock, 645, 0)
  T.answer("full")
  T.ok("what else?", panel("anything else"), tostring(T.panel() and T.panel().text))
  T.ok("full health, 90 minutes more", w.life[me] == 200 and w.clock == 735, w.life[me] .. " at " .. w.clock)
  T.ok("bright again, and you can move", w.dark == 0 and w.held == false, tostring(w.dark))
  T.answer("check") T.wait(300)
  local sum = 90 + 130 + 190 + 380
  T.ok("$790 from the wallet, once", vh.cash() == 2000 - sum, 2000 - vh.cash())
  T.ok("coming, loading, driving, arrived, treated, over", said() == "coming loading driving arrived treated over", said())
  T.ok("\"treated\" says that the bill is ours", list[5].cost == sum and list[5].billed == true and list[5].who == "player")
  T.ok("and that it was the full treatment", list[5].care == "full", tostring(list[5].care))
  T.ok("a check-up in two days", T.says("Check-up"):find("in 2 days", 1, true) ~= nil and T.sent("date_add") == 1, T.says("Check-up"))
  T.ok("nothing is left of it", case() == nil and T.panel() == nil and T.task("hospital") == nil)
  T.mark() T.emit("docs_ask") T.wait(50)
  local _, d = T.sent("docs")
  T.ok("the letter lies in your documents", d and d.list[1].items[1].right == "$790", tostring(d and d.list[1].items[1].right))
end)

long("there at once, with Economy, asked by Injuries", function()
  world() w.injuries = true
  local list, said = states()
  T.emit("economy", {owe = 0, pay = 1, cost = 2}) T.wait(50)
  T.emit("hospital_ask", {id = "injuries-7", who = "player", ped = tostring(real), hurt = 65, at = w.at[me]}) T.wait(200)
  T.ok("the answer comes at once", said() == "coming" and list[1].id == "injuries-7", said())
  T.till(9000, function() return option("now") ~= nil end)
  T.ok("Economy's level of prices counts", option("stay") and option("stay").right == "$180", option("stay") and option("stay").right)
  T.answer("now")
  T.ok("in the dark to the doctor", panel("Let me see what it is", 12000), state())
  T.ok("the clock moved on by the way", w.clock > 600 and w.clock <= 660, w.clock)
  T.emit("economy", {owe = 0, pay = 1, cost = 2}) T.wait(50)
  T.answer("look") panel("without an X-ray")
  T.answer("night") panel("anything else")
  T.ok("until eight in the morning", w.clock == 480, w.clock)
  T.ok("the night counts as sleep", T.sent("slept") == 1)
  T.ok("no check-up of ours beside the one of Injuries", option("check") == nil)
  T.emit("economy", {owe = 0, pay = 1, cost = 2}) T.wait(50)
  T.mark() T.answer("go") T.wait(300)
  local t = list[4]
  T.ok("treated, with the cost", t and t.state == "treated" and t.cost == 2 * (90 + 130 + 60 + 900) and not t.billed, tostring(t and t.cost))
  T.ok("and the night: Injuries heals everything", t and t.care == "night", tostring(t and t.care))
  T.ok("no bill of ours: Injuries sends it", T.sent("bill") == 0 and vh.cash() == 2000, T.sent("bill"))
  T.ok("over", said() == "coming loading arrived treated over", said())
end)

long("a bill to Economy, and an empty wallet", function()
  world()
  T.ok("asked", toChoice(), state())
  T.emit("economy", {owe = 0, pay = 1, cost = 1}) T.wait(50)
  T.mark() T.answer("stay") T.wait(400)
  local k, b = T.sent("bill")
  T.ok("$90 for first aid, a medical bill", k == 1 and b.amount == 90 and b.kind == "medical" and vh.cash() == 2000, b and b.amount)
  T.ok("the medics leave", case() == nil and T.till(9000, function() return w.released[CAR] end))
  world() T.purse(40, 0)
  toChoice() T.mark() T.answer("stay") T.wait(400)
  T.ok("without Economy: what you have, the rest is written off", vh.cash() == 0 and T.told("written off"), T.notices())
end)

long("why none comes, and breaking off", function()
  local function no(set, words)
    world() set() T.wait(50) T.press("Call an ambulance") T.wait(100)
    T.ok("refused: " .. words, case() == nil and T.told(words), T.notices())
  end
  no(function() w.life[me] = 200 end, "You are not hurt")
  no(function() w.stars = 1 end, "police are after you")
  no(function() w.mission = true end, "Not in a mission")
  no(function() w.wet = true end, "out of the water")
  no(function() T.emit("custody", {on = true}) end, "Not in prison")
  world() w.mission = true
  local list, said = states()
  T.emit("hospital_ask", {id = "x-1", who = "player", hurt = 50}) T.emit("hospital_ask", {id = "x-2", who = "person", ped = "nobody", hurt = 50}) T.wait(200)
  T.ok("others hear \"none\" at once", said() == "none none" and list[2].id == "x-2", said())
  world() w.stuck = true T.press("Call an ambulance") T.till(3000, function() return unit() and unit().state == "driving" end)
  T.press("Break it off") T.wait(300)
  T.ok("called off on the way: free, and everybody handed back", case() == nil and vh.cash() == 2000 and w.released[CAR] and T.told("turns back"), T.notices())
  world() toChoice() w.stars = 2 T.wait(600)
  T.ok("stars: the medics leave, first aid is paid", case() == nil and vh.cash() == 1910 and T.panel() == nil, vh.cash())
  world() toChoice() w.stuck = true T.answer("ride") till("riding", 25000)
  w.speed[CAR] = 12.0 T.wait(280)
  w.inside[me], w.speed[CAR] = nil, 0.0 T.till(6000, function() return w.inside[me] == CAR end) T.wait(350)
  T.ok("fallen out of the moving one: back on a seat, and on it goes", w.inside[me] == CAR and state() == "riding" and case().fell == 1, state())
  T.mark() w.inside[me] = nil T.wait(1700)
  T.ok("you got out on the way: only first aid", case() == nil and vh.cash() == 1910 and T.told("got out early"), vh.cash())
end)

-- One road along y, 26 m between its halves: the one beside you leads north (0), the other south (180). Driving off on the wrong lane is what a
-- cab and a patrol car did in the game on 2026-12-24.
long("a road in two halves", function()
  local S, tries = T.need("S"), {}
  local approach = S.approach
  S.approach = function(goal, near, far, last)
    local at, way, seen, got = approach(goal, near, far, last)
    tries[#tries + 1] = {near = near, far = far, last = last, got = got}
    return at, way, seen, got
  end
  T.later(function() S.approach = approach end)
  local function leads(p, way) return -math.sin(way) * (w.at[me].x - p.x) + math.cos(way) * (w.at[me].y - p.y) > 0 end
  for turn = 0, 3 do                             -- wherever the camera looks
    world() tries, w.stuck, w.camera = {}, true, turn * math.pi / 2
    w.roads = function(p) if p.x >= -1053 then return {x = -1040, y = p.y, z = 5}, 0 end return {x = -1066, y = p.y, z = 5}, 180 end
    T.press("Call an ambulance") T.till(4000, function() return unit() and unit().state == "driving" end)
    local from = w.placed or {x = 0, y = 0, way = 0}
    T.ok("camera " .. turn .. ", first try: on your half, and its lane leads to you", from.x == -1040 and from.y < -750 and math.abs(from.way) < .01 and leads(from, from.way), string.format("%.0f %.0f, heading %.2f", from.x, from.y, from.way))
    T.till(9000, function()                      -- its nine seconds without getting nearer, twice, made short
      local u = unit()
      if u and u.bestAt and not w.put then u.bestAt = u.bestAt - 5000 end
      return w.put ~= nil
    end)
    local to = w.put or {x = 0, y = 0}
    T.ok("camera " .. turn .. ", second try: it knows the first, and comes by the other half", #tries >= 2 and tries[1].last == nil and tries[2].last == tries[1].got and to.x == -1066 and to.y > -600 and leads(to, w.turned or 0),
      string.format("%.0f %.0f, heading %.2f, %d tries", to.x, to.y, w.turned or 0, #tries))
  end
end)

long("no ambulance gets through", function()
  world() w.none = true
  T.press("Call an ambulance")
  T.ok("you are asked for the short way", panel("Shall somebody else bring you", 9000), state())
  T.answer("stay") T.wait(200)
  T.ok("no: nothing to pay", case() == nil and vh.cash() == 2000 and home())
  world({real = false}) T.press("Call an ambulance") panel("Shall somebody else bring you", 9000)
  T.answer("go")
  T.ok("yes: you are there", panel("Let me see what it is", 12000) and atHospital(), state())
  T.mark() T.answer(nil, "closed") T.wait(300)
  T.ok("left without an examination: the way is paid", case() == nil and vh.cash() == 2000 - 130 and T.told("without being examined"), vh.cash())
  world({real = false}) T.press("Call an ambulance") panel("Shall somebody else bring you", 9000) w.noRoad = true
  T.answer("go") T.till(15000, function() return case() == nil end) T.wait(300)
  T.ok("no road there: back where you were, free", home() and vh.cash() == 2000 and w.dark == 0 and w.held == false, w.at[me].x)
end)

long("lying on the ground: Bleeding out asks", function()
  world({}) w.inside[me], w.sits[me] = OWN, 0
  local list, said = states()
  T.emit("hospital_ask", {id = "bleeding-out:1", who = "player", hurt = 95, lying = true}) T.wait(90)
  T.ok("it answers in the same moment", said() == "coming", said())
  T.ok("the medics look after you in the seat you hang in", T.till(9000, function() return said() == "coming loading" end), said())
  T.wait(300)
  T.ok("and wait until you are out of it", w.life[me] == 80 and state() == "care", w.life[me])
  w.inside[me], w.sits[me] = nil, nil w.at[me] = {x = -1046.0, y = -600.0, z = 5.0}      -- Bleeding out lays you on the ground
  T.ok("nobody asks you anything: they lift you in", T.till(9000, function() return said():find("lifting", 1, true) ~= nil end) and T.panel() == nil, said())
  T.ok("on a seat of the ambulance, and off", T.till(9000, function() return said():find("driving", 1, true) ~= nil end) and w.inside[me] == CAR, said())
  T.emit("hospital_stop", {id = "somebody else"}) T.wait(60)
  T.ok("called off by somebody else: it goes on", state() ~= "none", state())
  w.speed[CAR] = 12.0 T.emit("hospital_stop", {id = "bleeding-out:1"}) T.wait(400)
  T.ok("called off by the one who asked: over", state() == "none" and said():find("over", 1, true) ~= nil, said())
  T.ok("but you stay in it until it stands", w.inside[me] == CAR and not w.released[CAR])
  T.need("outAtOnce")(T.get("leaving"))            -- the part goes off in this moment
  T.ok("the part goes off meanwhile: you are out at once", w.inside[me] == nil, tostring(w.inside[me]))
  w.inside[me], w.sits[me] = CAR, 2
  w.speed[CAR] = 0.0
  T.ok("then you get out, and it is handed back", T.till(4000, function() return w.inside[me] == nil and w.released[CAR] ~= nil end))
  world({real = false})
  list, said = states()
  T.emit("hospital_ask", {id = "bleeding-out:2", who = "player", hurt = 95, lying = true})
  T.ok("no real ambulance: the dark way without a question", T.till(9000, function() return said():find("dark", 1, true) ~= nil end) and T.panel() == nil, said())
end)

long("a treatment in two goes", function()
  world() w.at[me] = {x = CITY.x + 6, y = CITY.y - 8, z = 5} T.set("spots", {})
  T.till(4000, function() return T.panel() ~= nil end)
  T.ok("a place to talk at the entrance", T.panel() and T.panel().kind == "prompt" and T.panel().text == "Talk to the doctor", tostring(T.panel() and T.panel().text))
  T.answer("use") T.wait(100)
  T.ok("no X-ray, no rooms, no visitor: doctor and medicine", option("doctor") and option("medicine") and not option("inside") and not option("visit"))
  T.answer("doctor") panel("Let me see") T.answer("xray") panel("X-ray shows")
  T.mark() T.answer(nil, "closed") T.wait(300)
  T.ok("left after the examination: $190, and it counts", case() == nil and vh.cash() == 1810 and T.told("two more days"), vh.cash())
  T.till(4000, function() return T.panel() ~= nil end) T.answer("use") T.wait(100)
  T.ok("it goes on", option("doctor") and option("doctor").text == "Go on with your treatment", option("doctor") and option("doctor").text)
  T.answer("doctor")
  T.ok("no second examination", panel("X-ray shows"), tostring(T.panel() and T.panel().text))
  local list = states()
  T.answer("dress") panel("anything else")
  T.ok("dressings: 75 % with an X-ray", w.life[me] == 150, w.life[me])
  T.answer("medicine") T.wait(300)
  T.ok("$120 and $35 more", vh.cash() == 1810 - 155 and T.sent("medicine") >= 1, vh.cash())
  T.ok("the examination is used up", T.get("started") == nil)
  local t for _, v in ipairs(list) do if v.state == "treated" then t = v end end
  T.ok("only dressed: \"treated\" says so", t and t.care == "dress" and t.billed == true and t.cost == 155, t and tostring(t.care) .. ", $" .. tostring(t.cost))
  world() w.at[me] = {x = CITY.x + 6, y = CITY.y - 8, z = 5}
  T.till(4000, function() return T.panel() ~= nil end) T.answer("use") T.wait(100) T.answer("doctor") panel("Let me see")
  w.at[me] = {x = CITY.x + 6, y = CITY.y - 90, z = 5} T.wait(1200)
  T.ok("you walk away from the question: it closes, free", case() == nil and T.panel() == nil and vh.cash() == 2000, state())
end)

long("somebody hurt, by ambulance", function()
  world({others = true}) w.people, w.down[PAT] = {PAT}, true
  T.ok("a prompt beside them", T.till(5000, function() return T.panel() ~= nil end) and T.panel().text == "Get them to a hospital", tostring(T.panel() and T.panel().text))
  T.answer("use") T.wait(100)
  T.ok("ambulance or your car", option("call") and option("car") and (option("car").why or "") == "", tostring(option("car") and option("car").why))
  local list, said = states()
  T.answer("call")
  T.ok("the medics lift them in", T.till(20000, function() return option("alone") ~= nil end) and w.sits[PAT] == 2, state() .. ", seat " .. tostring(w.sits[PAT]))
  T.ok("80 % of their health", w.life[PAT] == 160, w.life[PAT])
  T.ok("no seat is left for you: it says so", (option("ride").why or "") ~= "" and w.dark == 0, tostring(option("ride").why))
  T.answer("alone")
  T.ok("the case is over for you", T.till(9000, function() return case() == nil end) and T.told("You can visit them there"), T.notices())
  local k, d = T.sent("deed")
  T.ok("the city hears of it, once, and it costs nothing", k == 1 and d.what == "rescue" and d.points == 4 and vh.cash() == 2000, k)
  T.ok("one more on the page", T.says("People you got there") == "1", T.says("People you got there"))
  T.ok("the ambulance drives on and is handed back far away", T.till(9000, function() return w.released[CAR] end) and not T.need("crews").busy())
  T.ok("they get their life back", w.inside[PAT] == nil and said() == "coming loading driving arrived treated over", said())
end)
long("somebody hurt, and you ride along", function()
  world() w.seats, w.people = 5, {PAT}
  local list, said = states()
  T.emit("hospital_ask", {id = "city-jobs:1", who = "person", ped = tostring(PAT), hurt = 70, at = w.at[PAT]})
  T.ok("they walk to it and sit in the back", T.till(20000, function() return option("ride") ~= nil end) and w.sits[PAT] == 2, state())
  T.ok("a seat for you, too", (option("ride").why or "") == "", tostring(option("ride").why))
  T.answer("ride")
  T.ok("to the hospital together", T.till(40000, function() return case() == nil end) and atHospital(), state())
  T.wait(200)
  T.ok("in good hands", T.told("is in good hands") and w.inside[PAT] == nil and w.inside[me] == nil, T.notices())
  T.ok("every step was told, and it is free", said() == "coming loading driving arrived treated over" and list[5].cost == 0 and vh.cash() == 2000, said())
  world() w.people, w.story = {PAT}, PAT
  local _, no = states()
  T.emit("hospital_ask", {id = "x-3", who = "person", ped = tostring(PAT), hurt = 70}) T.wait(200)
  T.ok("nobody of the story", no() == "none" and case() == nil, no())
end)

long("somebody hurt, in your own car", function()
  world() w.people, w.life[PAT] = {PAT}, 60
  T.press("Help somebody hurt near me") T.wait(100)
  T.answer("car")
  T.ok("they sit in your car", till("car") and w.inside[PAT] == OWN and w.sits[PAT] == 0 and w.dark == 0, state())
  T.wait(300)
  T.ok("the way is shown", T.sent("guide_to") == 1 and (T.task("hospital") or ""):find("Somebody hurt in your car", 1, true) ~= nil, tostring(T.task("hospital")))
  w.inside[me], w.at[OWN] = OWN, {x = CITY.x + 12, y = CITY.y - 8, z = 5} w.speed[OWN] = 9.0
  T.wait(800) T.ok("driving past does not count", state() == "car", state())
  w.speed[OWN] = 0.0
  T.ok("stop there: the doctor takes them", T.till(15000, function() return case() == nil end) and T.told("in good hands"), T.notices())
  T.ok("you can visit them", #T.get("helped") == 1 and T.get("helped")[1].id == "city", #T.get("helped"))
  w.inside[me], w.at[me] = nil, {x = CITY.x + 6, y = CITY.y - 8, z = 5}
  T.till(4000, function() return T.panel() ~= nil end) T.answer("use") T.wait(100)
  T.ok("the doctor lets you in to them", option("visit") ~= nil, tostring(option("visit") and option("visit").text))
  T.mark() T.answer("visit") T.wait(100) T.answer("glad") T.wait(100)
  local k, d = T.sent("deed")
  T.ok("they are glad, once", k == 1 and d.what == "visit" and T.get("helped")[1].seen == true)
  for _, v in ipairs({{"noCar", "no car"}, {"wreck", "does not drive"}, {"ownSeats", "no free seat"}}) do
    world() w.people, w.life[PAT] = {PAT}, 60 w[v[1]] = v[1] == "ownSeats" and 0 or true
    T.press("Help somebody hurt near me") T.wait(100)
    T.ok("your car: " .. v[2], option("car") and (option("car").why or ""):find(v[2], 1, true) ~= nil, tostring(option("car") and option("car").why))
    T.answer(nil, "closed")
  end
end)

long("beside the other mods", function()
  world({others = true, offer = true}) w.injuries, w.people, w.down[PAT] = true, {PAT}, true
  T.wait(3500)
  T.ok("Injuries offers a bandage first: no second prompt", T.panel() == nil)
  T.emit("aid", {from = "injuries", who = tostring(PAT)}) T.till(5000, function() return T.panel() ~= nil end)
  T.ok("bandaged: now a hospital", T.panel() and T.panel().text == "Get them to a hospital")
  world({offer = true}) w.life[me] = 30 T.set("offeredAt", -1e9)
  T.fakeVh("nearby_people", function() return {} end)
  T.need("S").mayCall = (function(real) T.later(function() T.need("S").mayCall = real end) return function() return true end end)(T.need("S").mayCall)
  w.hardcore = true T.wait(1500)
  T.ok("Hardcore asks by itself: not twice", T.panel() == nil)
  w.hardcore = nil
  T.ok("badly hurt and nobody else asks: a question", T.till(3000, function() return T.panel() ~= nil end) and T.panel().text:find("Shall an ambulance come", 1, true) ~= nil and T.sent("uninvited") == 1, tostring(T.panel() and T.panel().text))
  T.answer("no") T.wait(1500)
  T.ok("not again at once", T.panel() == nil and case() == nil)
  world({marks = true}) T.set("tries", 0)
  T.till(20000, function() local k = 0 for _ in pairs(T.need("marks")) do k = k + 1 end return k == 13 end)
  local k = 0 for _ in pairs(T.need("marks")) do k = k + 1 end
  T.ok("thirteen markers", k == 13, k)
  T.mark() T.emit("places_ask") T.wait(50)
  local _, p = T.sent("places") T.ok("and a list for Map markers", p and #p.list == 13, p and #p.list)
  w.injuries = true T.wait(1500)
  T.ok("with Injuries on, its clinics are enough", next(T.need("marks")) == nil)
  T.mark() T.emit("contacts_ask") T.emit("web_ask") T.wait(50)
  local _, c = T.sent("contacts") local _, s = T.sent("web_site")
  T.ok("on the phone: an ambulance, the nearest hospital, prices", c and c.list[1].acts[1].right == "$220" and s and #s.items >= 14, s and #s.items)
  T.mark() T.emit("web_do", {from = "hospital", act = "way:vitus"}) T.wait(50)
  local _, g = T.sent("guide_to") T.ok("the arrow leads there", g and g.name == "St. Vitus Medical Center" and g.kind == "hospital", g and g.name)
end)

long("the doctor and a patient outside", function()
  world({people = true}) w.peds, w.clock = {DOC, PAT}, 600
  w.at[me] = {x = CITY.x + 60, y = CITY.y, z = 5}
  T.ok("both come while you are 60 m away", T.till(9000, function() local o = T.get("outside") return o and o.doctor and o.patient end) ~= nil)
  w.at[me] = {x = CITY.x + 6, y = CITY.y - 6, z = 5} T.wait(1500)
  T.ok("they stand there with a posture", w.calls["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] >= 2)
  w.at[me] = {x = CITY.x, y = CITY.y - 400, z = 5} T.wait(1500)
  T.ok("gone when you are gone", T.get("outside") == nil and w.released[DOC] and w.released[PAT])
end)

long("going inside", function()
  world({inside = true}) w.at[me] = {x = CITY.x + 6, y = CITY.y - 8, z = 5}
  local piece = T.need("rooms").rooms.city[1]
  w.room, w.peds = {x = piece.x, y = piece.y}, {DOC}
  T.till(4000, function() return T.panel() ~= nil end) T.answer("use") T.wait(100)
  T.ok("offered here", option("inside") ~= nil)
  T.answer("inside")
  T.ok("a floor and a room: you are in", T.till(15000, function() return T.get("within") and T.get("within").prompt end) and math.abs(w.at[me].x - piece.x) < 1 and w.dark == 0 and w.held == false, w.at[me].x)
  T.need("goOut")() T.till(6000, function() return math.abs(w.at[me].x - CITY.x) < 20 and w.dark == 0 and w.held == false end)
  T.ok("and out again", math.abs(w.at[me].x - CITY.x - 6) < 1, w.at[me].x)
  w.room = nil T.mark() T.need("goIn")(T.need("BY").city)
  T.ok("no room there: back at the entrance, and it says so", T.till(40000, function() return T.get("within") == nil and w.dark == 0 and T.told("no way in") end) and math.abs(w.at[me].x - CITY.x - 6) < 1, w.at[me].x)
  T.wait(1500)
  T.ok("you can move", w.held == false)
end)

long("after dying", function()
  local spawned, died = T.need("wakeUp"), {x = -1046, y = -500}
  local function wake(set, ms) world({wake = true}) set() vh.after(0, function() spawned(died) end) return panel("brought in unconscious", ms or 14000) end
  T.ok("the doctor tells you", wake(function() end), state())
  local k, b = T.sent("hospital_bill")
  T.ok("Hardcore hears of the bill, and you are at the hospital", k == 1 and b.amount == 300 and atHospital(), k)
  T.answer("rest") T.till(9000, function() return case() == nil end) T.wait(300)
  T.ok("$300, and $60 for two hours of rest", vh.cash() == 1640 and w.life[me] == 200, vh.cash())
  T.ok("somebody else sent the bill already: only the check", wake(function() T.emit("hospital_bill", {amount = 0}) end) and T.sent("hospital_bill") == 1, T.sent("hospital_bill"))
  T.answer("up") T.wait(300)
  T.ok("nothing to pay", case() == nil and vh.cash() == 2000, vh.cash())
  T.ok("Injuries left you far from a hospital: nobody moves you", not wake(function() w.injuries = true end, 12000) and home() and case() == nil)
  T.ok("not in a mission", not wake(function() w.mission = true end, 3000) and home())
end)

long("a load and a death in the middle", function()
  world() toChoice()
  local u = unit()
  T.emit("player_spawned") T.wait(200)
  T.ok("a load: nothing is paid, everything handed back", case() == nil and vh.cash() == 2000 and u.state == "gone" and w.released[CAR] and T.panel() == nil, vh.cash())
  world() toChoice() T.emit("player_died") T.wait(200)
  T.ok("you die: no bill of ours", case() == nil and vh.cash() == 2000 and T.panel() == nil, vh.cash())
  T.set("died", nil)
end)
long("the ride is stuck", function()
  world() toChoice() w.stuck = true T.answer("ride") till("riding", 25000)
  T.wait(2000)
  T.ok("two seconds are not enough for that", state() == "riding", state())
  case().since = case().since - 16000            -- most of the twenty seconds made short
  T.ok("after 20 s you are brought there in the dark", panel("Let me see what it is", 40000) and atHospital(), state())
end)

-- ---------------------------------------------------------------- only the game can answer the rest (without it the same steps run in the pretended world)
local function look(what, detail) if T.rehearsal then T.value(what, detail) else T.look(what, detail) end end      -- pictures there are only in the game
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function N(...) return T.need("n")(...) end
local function there() return N("ENTITY::GET_ENTITY_COORDS", real, true) end
local function on(ms) T.wait(ms) return not N("ENTITY::IS_ENTITY_DEAD", real) end
local function ready(name)                       -- where you stood; you are back there when the case is over, whatever happens
  if T.rehearsal then world() end
  if vh.mission() == true or N("PED::GET_VEHICLE_PED_IS_USING", real, false) and N("PED::GET_VEHICLE_PED_IS_USING", real, false) ~= 0 or (N("PLAYER::GET_PLAYER_WANTED_LEVEL", real) or 0) > 0 then
    T.skip(name, "not in a mission, a vehicle or with stars") return
  end
  local start, way, was = there(), N("ENTITY::GET_ENTITY_HEADING", real) or 0, {}
  for k, v in pairs(ON) do was[k] = cfg[k] cfg[k] = v end
  T.later(function()
    for k, v in pairs(was) do cfg[k] = v end
    local R = T.need("rooms")
    N("ENTITY::FREEZE_ENTITY_POSITION", real, true)
    R.put(real, {x = start.x, y = start.y, z = start.z}, way) R.ground(real, on)
    N("ENTITY::FREEZE_ENTITY_POSITION", real, false)
    local p = there()
    T.game(name .. ": back where you were", flat(p, start) < 3 and math.abs(p.z - start.z) < 3, string.format("%.1f m away, %.1f m lower", flat(p, start), start.z - p.z))
  end)
  T.later(reset)
  return start
end

T.case("a real ambulance", function()
  local name = "a real ambulance"
  if not ready(name) then return end
  if not T.rehearsal then                        -- hurt in the eyes of this mod only
    T.fake("ENTITY::GET_ENTITY_HEALTH", function(e) return math.floor(vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", e, false) * 0.5) end)
    T.fake("ENTITY::SET_ENTITY_HEALTH", nil)
  end
  T.purse(2000, 0)
  local t0 = vh.ticks()
  T.press("Call an ambulance")
  local careAt
  T.till(75000, function()
    if not careAt and state() == "care" then careAt = vh.ticks() T.shot("medics") end
    return option("stay") ~= nil or case() == nil or option("go") ~= nil
  end)
  local u = unit()
  if not option("stay") or not u then return T.skip(name, "none got here: " .. T.says("Right now") .. ", " .. T.notices()) end
  T.value("the ambulance: seconds until the medics are with you", ((careAt or vh.ticks()) - t0) / 1000)
  T.value("the ambulance: its model, passenger seats, medics", tostring(u.model) .. ", " .. tostring(u.seats) .. ", " .. #u.crew)
  T.value("the ambulance: metres away it began, its lane led to you (1: straight), times put closer", string.format("%.0f, %.2f, %d", u.last and u.last.away or -1, u.last and u.last.leads or 0, u.moved or 0))
  T.game("a driver, a medic and a seat for you", #u.crew >= 1 and (option("ride").why or "") == "", option("ride").why)
  if T.rehearsal then w.stuck = true end
  local way = (option("ride").why or "") == "" and "ride" or "now"
  T.answer(way)
  if way == "ride" then
    local inAt = vh.ticks()
    local riding = T.till(50000, function() return state() == "riding" or case() == nil end) and state() == "riding"
    T.value("the ambulance: seconds until it drives with you", (vh.ticks() - inAt) / 1000)
    if T.game("you sit in the back and it drives", riding, T.says("Right now")) or riding then
      local c, from = case(), there()
      T.value("your seat, put there or got in", tostring(c.seat and c.seat.seat) .. ", " .. tostring(c.seat and c.seat.helped or false))
      T.wait(T.rehearsal and 300 or 7000)
      T.shot("in-the-ambulance")
      T.value("metres driven in seven seconds", flat(from, there()))
      T.game("it drives", flat(from, there()) > 20 or T.rehearsal ~= nil, string.format("%.0f m", flat(from, there())))
      if state() == "riding" and T.panel() then T.answer("use") T.wait(200) if T.panel() then T.answer("yes") end end
    end
  end
  local asked = panel("Let me see what it is", 45000)
  local c, p = case(), there()
  if T.game("the doctor asks at the hospital", asked, T.says("Right now")) or asked then
    T.value("at the hospital: metres from its place on the map", c and flat(p, c.h) or -1)
    local o = T.get("outside")
    T.value("the doctor stands there", tostring(o and o.doctor ~= nil and T.need("S").alive(o.doctor.ped)))
    T.wait(T.rehearsal and 200 or 1500) T.shot("the-doctor")
    look("medics, ambulance and doctor", "in the three pictures")
    T.answer(nil, "closed") T.wait(500)
  end
  T.ok("nothing is left of it", case() == nil and T.task("hospital") == nil, state())
end)

-- Every hospital from close by: is there ground at the entrance we worked out, which doors are near, who stands there; and at the two whose rooms
-- the game's data knows: is there a floor inside. About two minutes. The log and the values are what the switch "Go inside" waits for.
T.case("all hospitals from close by", function()
  local name = "all hospitals from close by"
  if not ready(name) then return end
  local R, S, entrance = T.need("rooms"), T.need("S"), T.need("entrance")
  if T.rehearsal then w.room = {x = R.rooms.city[1].x, y = R.rooms.city[1].y} end
  local good, tried = 0, 0
  local function hold(yes) N("ENTITY::FREEZE_ENTITY_POSITION", real, yes) end
  local function doors(p, r)
    local list = vh.has("doors_near") and vh.doors_near(p.x, p.y, p.z, r) or {}
    local text = {}
    for i = 1, math.min(4, #list) do local d = list[i] text[i] = string.format("%.1f %.1f %.1f, %.0f m, %s", d.x, d.y, d.z, d.far or 0, d.locked and "locked" or d.open and "open" or "shut") end
    return #list .. " doors" .. (#text > 0 and ": " .. table.concat(text, "; ") or "")
  end
  for i, h in ipairs(T.need("HOSPITALS")) do
    if T.rehearsal and i > 4 then break end
    tried = tried + 1
    hold(true)
    R.put(real, {x = h.x, y = h.y, z = h.z + 1.0})
    R.ground(real, on, 30)
    local s
    for _ = 1, 6 do s = entrance(h, h.z) if s then break end T.wait(400) end
    if not s then T.value(h.name, "no road is known within 150 m") look(h.name .. ": no entrance", "no road")
    else
      R.put(real, {x = s.x, y = s.y, z = s.z + 1.0}, s.h + math.pi)      -- looking at the building
      R.ground(real, on, 30)
      hold(false) T.wait(700)
      local p = there()
      local drop, wet, id = s.z + 1.0 - p.z, N("ENTITY::IS_ENTITY_IN_WATER", real) == true, N("INTERIOR::GET_INTERIOR_FROM_ENTITY", real) or 0
      local stands = drop > -1.5 and drop < 2.5 and not wet
      if stands then good = good + 1 end
      T.value(h.name .. ": entrance", string.format("%.1f %.1f %.1f, %.1f m lower than thought, %s, interior %s, %d people within 40 m", p.x, p.y, p.z, drop, wet and "in the water" or "dry", tostring(id), #vh.nearby_people(40, 48)))
      T.value(h.name .. ": doors within 80 m", doors(p, 80))
      T.game(h.name .. ": you stand at the entrance", stands, string.format("%.1f m lower, %s", drop, wet and "in the water" or "dry"))
      T.shot("entrance-" .. h.id)
    end
    if R.rooms[h.id] then
      hold(true)
      local count, inside = 0, 0
      local at, piece = R.find(real, h.id, on, T.rehearsal and 12000 or 18000, function(piece, q, r)
        count = count + 1
        if r.id ~= 0 or r.at ~= 0 then inside = inside + 1 end
        T.value(h.name .. ", " .. piece.name .. string.format(": %.1f %.1f %.1f", q.x, q.y, q.z), string.format("interior %s, by its place %s, room %s, %s", tostring(r.id), tostring(r.at), tostring(r.room), r.drop and string.format("%.1f m lower", r.drop) or "not let go"))
      end)
      T.value(h.name .. ": rooms", string.format("%d places tried, %d inside a room, %s", count, inside, at and string.format("a floor at %.1f %.1f %.1f, %s", at.x, at.y, at.z, piece.name) or "no floor found"))
      if at then
        hold(false) T.wait(1500)
        local p = there()
        T.value(h.name .. ": inside", string.format("%.1f %.1f %.1f, %d people within 25 m, %s", p.x, p.y, p.z, #vh.nearby_people(25, 48), doors(p, 40)))
        T.shot("inside-" .. h.id)
        look(h.name .. ": you stand inside", "in the picture")
      else look(h.name .. ": no way in was found", count .. " places tried") end
    end
  end
  T.ok("every hospital was looked at", tried == (T.rehearsal and 4 or #T.need("HOSPITALS")), tried)
  T.value("entrances with firm ground", good .. " of " .. tried)
end)
