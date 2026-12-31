-- Test of Hospital (docs/mod-tests.md). First everything it decides, with an ambulance, a doctor and people that are only pretended: nothing is
-- spawned, you are not moved, and only the test's money is paid. In the game two things more, at the end: one real ambulance that takes you to a
-- hospital, and a round of all twelve hospitals that measures the entrances and goes into the two that have rooms.
local CAR, DRIVER, ONE, TWO, DOC, PAT, OWN = 900001, 900002, 900003, 900004, 900005, 900006, 900007
local DRIVE, OUT, WALK, GO, ENTER = "TASK::TASK_VEHICLE_DRIVE_TO_COORD", "TASK::TASK_LEAVE_ANY_VEHICLE", "TASK::TASK_GO_TO_ENTITY", "TASK::TASK_GO_TO_COORD_ANY_MEANS", "TASK::TASK_ENTER_VEHICLE"
local real = vh.native("PLAYER::PLAYER_PED_ID")
local me = "you"                                -- in the pretended world: each part gets objects of its own for the same person
local function N(...) return T.need("n")(...) end
local cfg = T.need("cfg")
local w                                          -- the pretended world: who is where, in which vehicle, how healthy
local ON = {line = false, way = false, after = false, real = true, others = false, offer = false, people = false, marks = false, inside = false, wake = false}
local function reset()                           -- nothing of the case before is left, as long as its world still answers
  local c = T.get("case") if c then c.items = {} T.need("finish")(c, nil, {now = true, silent = true}) end
  T.need("crews").stop() T.need("clearOutside")() T.need("hall").spawned()
  for key in pairs(T.need("found")) do T.need("dropFound")(key) end
  for key in pairs(T.need("aided")) do T.need("aided")[key] = nil end
end
-- The cases below are about a house without a known door, whose entrance is the edge of the road: the doors of doors.txt are away meanwhile.
-- doorCase puts them back.
local shut = {}
local function doorless() for _, h in ipairs(T.need("HOSPITALS")) do if h.door then local d = h.door shut[h.id], h.door = d, nil T.later(function() h.door = d end) end end end
local function world(o)
  doorless()
  if w then
    reset()
    if T.rehearsal then                          -- the first case waits for all of it
      T.fakeVh("wait", function(ms) return vh.wait(math.min(ms, 50)) end)
      T.fakeVh("after", function(ms, fn) return vh.after(ms <= 2500 and math.min(ms, 100) or ms, fn) end)      -- longer ones are limits, they stay
    end
  end
  local was = {}
  for k, v in pairs(ON) do was[k] = cfg[k] cfg[k] = v end
  for k, v in pairs(o or {}) do cfg[k] = v end
  T.later(function() for k, v in pairs(was) do cfg[k] = v end end)
  w = {at = {[me] = {x = -1046.0, y = -600.0, z = 5.0}, [CAR] = {x = 0.0, y = 0.0, z = 5.0}, [PAT] = {x = -1043.0, y = -600.0, z = 5.0}, [OWN] = {x = -1046.0, y = -590.0, z = 5.0}}, inside = {}, life = {[me] = 80, [PAT] = 80},
       clock = 600, stars = 0, pins = {}, seats = 3, peds = {DRIVER, ONE, TWO, DOC}, calls = {}, released = {}, speed = {}, dark = 0, down = {}}
  local mine, seats = {}, {}
  w.sits = seats
  local function own(name, fn) mine[name] = fn end
  local function quiet(...) for _, name in ipairs({...}) do own(name, function() end) end end
  own("ENTITY::GET_ENTITY_COORDS", function(e) return w.at[w.inside[e] or e] or w.at[me] end)
  own("ENTITY::DOES_ENTITY_EXIST", function(e) return not (e == CAR and w.lost or w.vanished ~= nil and e == w.vanished) end)
  own("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function() return false end)
  own("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == e end)
  own("ENTITY::GET_ENTITY_SPEED", function(e) return w.speed[e] or 0.0 end)
  own("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end)
  own("ENTITY::GET_ENTITY_HEALTH", function(e) return w.life[e] or 200 end)
  own("ENTITY::GET_ENTITY_MAX_HEALTH", function() return 200 end)
  own("ENTITY::SET_ENTITY_HEALTH", function(e, v) w.life[e] = v end)
  own("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) w[e == me and "held" or "fixed"] = on end)
  own("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) w.at[e] = {x = p.x, y = p.y, z = p.z} w.inside[e] = nil if e == me then w.moves = (w.moves or 0) + 1 if w.onMove then w.onMove(w.moves) end end end)
  own("ENTITY::SET_ENTITY_COORDS", function(e, p) w.at[e] = {x = p.x, y = p.y, z = p.z} w.put = e == CAR and {x = p.x, y = p.y} or w.put end)
  own("ENTITY::ATTACH_ENTITY_TO_ENTITY", function(e, p) w.pushed = {e, p} end)
  quiet("ENTITY::DETACH_ENTITY", "OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", "ENTITY::SET_ENTITY_HEADING", "ENTITY::SET_ENTITY_NO_COLLISION_ENTITY")
  own("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", function() return true end)
  own("ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION", function() return not w.bare end)
  own("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", function() return true end)
  own("ENTITY::IS_ENTITY_ON_SCREEN", function() return false end)
  own("ENTITY::IS_ENTITY_IN_WATER", function() return w.wet == true end)
  own("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", function(e, p) local c = w.at[e] return {x = p.x - c.x, y = p.y - c.y, z = p.z - c.z} end)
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
  own(GO, function(e, to) w.at[e] = {x = to.x, y = to.y, z = to.z} end) own(GO .. "_EXTRA_PARAMS", function(e, to) w.at[e] = {x = to.x, y = to.y, z = to.z} end)
  own("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", function(e, to, d) local c = w.at[to] w.at[e] = {x = c.x + d.x, y = c.y + d.y, z = c.z + d.z} end)
  own("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(e) w.kneels = e end)
  own("TASK::CUFF_PED", function() w.cuffs = true end) own("TASK::UNCUFF_PED", function() w.cuffs = false end) own("TASK::IS_PED_CUFFED", function() return w.cuffs == true end)
  own("PED::IS_PED_USING_SCENARIO_HASH", function() return true end)
  own("PED::IS_PED_USING_ANY_SCENARIO", function() return false end)
  own("TASK::IS_PED_SPRINTING", function() return w.runs == true end)
  own("PED::IS_PED_RAGDOLL", function(e) return w.down[e] == true end)
  own("PED::WAS_PED_KNOCKED_OUT", function(e) return w.down[e] == true end)
  own("PED::IS_PED_HUMAN", function() return true end)
  for _, name in ipairs({"PED::IS_PED_IN_COMBAT", "TASK::IS_PED_IN_WRITHE", "STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS", "CAM::IS_SCREEN_FADED_OUT"}) do own(name, function() return false end) end
  own("CLOCK::GET_CLOCK_HOURS", function() return w.clock // 60 end)
  own("CLOCK::GET_CLOCK_MINUTES", function() return w.clock % 60 end)
  own("CLOCK::ADD_TO_CLOCK_TIME", function(h, m) w.clock = (w.clock + h * 60 + m) % 1440 end)
  own("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", function(_, on) w.muted = on end)
  own("VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", function(_, on) w.siren = on end)
  own("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", function() return 77 end)
  own("INTERIOR::GET_INTERIOR_FROM_ENTITY", function(e) local p = w.at[e] return p and w.rooms and w.rooms(p, e) and 77 or 0 end)      -- w.rooms: is there a floor in a room at this place?
  own("INTERIOR::GET_INTERIOR_AT_COORDS", function() return 77 end)
  own("INTERIOR::PIN_INTERIOR_IN_MEMORY", function(id) w.pins[id] = true end)
  own("INTERIOR::UNPIN_INTERIOR", function(id) w.pins[id] = nil end)
  own("INTERIOR::IS_INTERIOR_READY", function() return true end)
  own("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return w.blind ~= true end)
  own("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", function() return w.blind ~= true end)
  own("PED::IS_PED_ON_FOOT", function(e) return w.inside[e] == nil end)
  own("PED::IS_PED_SHOOTING", function() return w.shoots == true end)
  own("PED::IS_PED_IN_MELEE_COMBAT", function() return false end)
  own("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() w.stars, w.cleared = 0, true end)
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
  for _, from in ipairs({"", "=crew", "=hall", "=inside", "=stage", "=line", "=way", "=after", "=guards"}) do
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
  T.fakeVh("spawn_ped", function(_, p) if w.nobody then return nil end local e = table.remove(w.peds, 1) if e then w.at[e] = {x = p.x, y = p.y, z = p.z} end return e end)
  T.fakeVh("doors_near", function() return w.doors or {} end)
  T.fakeVh("release", function(e) w.released[e] = true return true end)
  T.fakeVh("adopt", function() return true end)
  T.fakeVh("delete", function(e) w.released[e] = true return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  local prompt, talk = vh.prompt, vh.talk          -- a pretended person has no place for a prompt
  T.fakeVh("prompt", function(o) if math.type(o.entity) == "integer" then local c = {} for k, v in pairs(o) do c[k] = v end c.entity, c.at = nil, {x = 0, y = 0, z = 0} o = c end return prompt(o) end)
  T.fakeVh("talk", function(o) if math.type(o.ped) == "integer" then o.ped = nil end return talk(o) end)
  T.fakeVh("dim", function(v, _, text) w.dark = v if text then w.caption = text end end)
  for _, k in ipairs({"helped", "count", "started", "report", "checkup"}) do
    local old = T.get(k)
    T.later(function() T.set(k, old) vh.store.set(k, old) end)
  end
  local places = T.get("spots") T.later(function() T.set("spots", places) T.need("_ENV").vh.store.set("spots_5", places) end)
  T.set("helped", {}) T.set("count", 0) T.set("started", nil) T.set("report", nil) T.set("checkup", nil) T.set("spots", {})
  T.set("runs", function(part) return w[part] == true end)
  local real = T.need("CARE_TIME") T.set("CARE_TIME", 1.5) T.later(function() T.set("CARE_TIME", real) end)
  T.emit("economy", {owe = 0, pay = 1, cost = 1}) T.wait(50)      -- the level of prices of the case before is forgotten
  T.set("economyAt", -99999) T.set("woundsAt", -99999) T.set("billAt", nil) T.set("custodyAt", nil)
  local realRuns = T.need("runs")
  T.later(function() T.set("runs", realRuns) end)
  T.later(reset)                                 -- first of all, while the world still answers
  T.purse(2000, 0)
  T.wait(60)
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
local function hops(count) for _ = 1, count or 3 do T.wait(20) end end      -- an event is told in the next frame, the answer to it in the one after: frames count here, not time
local function states()                          -- every "hospital_state" of an id, in their order, and where you stood in that moment
  local list = {}
  local id = vh.on("hospital_state", function(_, v) v.stood = w.at[me] list[#list + 1] = v end)
  T.later(function() vh.off(id) end)
  return list, function() local t = {} for i, v in ipairs(list) do t[i] = v.state end return table.concat(t, " ") end
end
local function soon(ms, fn) return T.till(ms, function() T.set("nextLook", 0) return fn() end) end      -- what happens once a second, four times a second
local function toChoice()
  T.press("Call an ambulance")
  local there = T.till(9000, function() return T.panel() ~= nil and option("stay") ~= nil end)
  if not there then                              -- once in 60 runs on 2026-12-25, and nothing told why
    local c, u = case(), unit()
    T.ok("the medics ask you", false, "case " .. tostring(c and c.state) .. ", ambulance " .. tostring(u and u.state) .. ", refused: " .. tostring(T.need("whyNot")({who = "player"})) .. ", panel: " .. tostring((T.panel() or {}).title))
  end
  return there
end
local function home() return math.abs(w.at[me].x + 1046) < 5 and math.abs(w.at[me].y + 600) < 5 end
local CITY = {x = -1046.4, y = 908.8}
local function atHospital() return T.need("S").far(w.at[me], CITY) < 40 end

-- Nothing of these needs the game, and together they last four minutes: in the game the time goes to what only the game can answer.
-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
local function long(name, fn) panelCase(name, function() if T.rehearsal then fn() else T.skip(name, "checked without the game") end end) end

panelCase("the list of hospitals", function()
  local list, names = T.need("HOSPITALS"), {}
  for _, h in ipairs(list) do names[#names + 1] = h.name end
  T.ok("twelve, each with a place and a doctor", #list == 12 and list[1].x == -1046.4 and list[12].doctor:find("^Dr%. ") ~= nil, table.concat(names, ", "))
  local H, count = T.need("hall"), 0
  for id, house in pairs(H.houses) do count = count + 1 T.ok("rooms we stood in: " .. id, T.need("BY")[id] ~= nil and #H.I.houses[house].spots >= 4) end
  T.ok("two of the twelve have some, one is open", count == 2 and H.I.houses[H.houses.city].open == true and not H.I.houses[H.houses.vitus].open, count)
  world()
  local s = T.need("kerb")(list[1])
  T.ok("the entrance lies between road and building, clear of the clinic's marker", math.abs(s.x - (CITY.x + 6)) < .1 and math.abs(s.y - (CITY.y - 8)) < .1, string.format("%.1f %.1f", s.x - CITY.x, s.y - CITY.y))
  T.ok("the nearest is found", T.says("Nearest hospital"):find("Vice City Hospital", 1, true) ~= nil, T.says("Nearest hospital"))
  local edge = 0 T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return CITY.x + 40 - p.x < edge end)
  w.roads = function() return {x = CITY.x + 40, y = CITY.y, z = 4}, 0 end      -- the building is 40 m beside the middle of the road
  local function beside(e) edge = e T.set("spots", {}) return CITY.x + 40 - T.need("kerb")(list[1]).x end
  T.ok("a wide road: beside it, not on its lanes", math.abs(beside(11) - 12.5) <= 0.5, string.format("%.1f m", beside(11)))
  T.ok("a narrow one: at its edge, not in the hedge", math.abs(beside(3) - 4.5) <= 0.5, string.format("%.1f m", beside(3)))
  T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) local o = CITY.x + 40 - p.x return o < 0.6 or o > 3.2 and o < 8.2 end)
  T.ok("a strip in the middle of the road: beyond the lanes behind it", math.abs(beside(0) - 9.5) <= 0.5, string.format("%.1f m", beside(0)))
  T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) local o = CITY.x + 40 - p.x return o < 9.4 or o > 14.6 and o < 25.2 end)
  T.ok("and a wide half behind the strip, as in Belville: to its far edge", math.abs(beside(0) - 27) <= 0.5, string.format("%.1f m", beside(0)))
  T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) local o = CITY.x + 40 - p.x return o < 5.2 or o > 15 end)
  T.ok("another road further on is another road", math.abs(beside(0) - 7) <= 0.5, string.format("%.1f m", beside(0)))
  T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return CITY.x + 40 - p.x < edge end)
  T.ok("nothing known of its edge: 7 m, as before", math.abs(beside(0) - 7) < .1 and math.abs(beside(99) - 7) < .1, string.format("%.1f m", beside(99)))
  local function kept() return T.need("_ENV").vh.store.get("spots_5", {}) end
  T.need("_ENV").vh.store.set("spots_5", {})   local best = 130 w.roads = function() return {x = CITY.x + best, y = CITY.y, z = 4}, 0 end edge = 0 T.set("spots", {})
  T.ok("only a road far away so far: taken for now, not kept", T.need("kerb")(list[1]).far ~= nil and kept().city == nil, "")
  best = 40 T.wait(1100) local s2 = T.need("kerb")(list[1])
  T.ok("the near one is loaded: that one, for good", not s2.far and CITY.x + 40 - s2.x < 8 and kept().city ~= nil, string.format("%.1f m", CITY.x + 40 - s2.x))
  T.set("spots", {}) edge = 3 local spot = T.need("kerb")(list[1]) T.fakeVh("nearby_vehicles", function() return {me} end) T.set("spots", {}) w.at[me] = {x = spot.x, y = spot.y, z = 4}
  T.ok("a car stands there: three metres on", math.abs(T.need("kerb")(list[1]).y - spot.y) == 3, "")
  T.fakeVh("nearby_vehicles", function() return {} end) w.roads = nil
  w.noRoad = true T.set("spots", {})
  T.ok("no road known: no place yet", T.need("kerb")(list[1]) == nil)
end)

panelCase("the doors", function()
  world()
  local list, S, entrance, missing, odd, near = T.need("HOSPITALS"), T.need("S"), T.need("entrance"), {}, {}, {}
  for _, h in ipairs(list) do
    local d = shut[h.id]
    h.door = d
    if not d then missing[#missing + 1] = h.id
    else
      local m = S.far(d, {x = d.dx, y = d.dy})
      if m < 1.4 or m > 2.6 or S.far(d, h) > 75 or math.abs(d.z - h.z) > 4 then odd[#odd + 1] = string.format("%s %.1f m, %.0f m from the house, height %.1f", h.id, m, S.far(d, h), d.z - h.z) end
      if T.need("nearest")(d) ~= h then near[#near + 1] = h.id end
    end
  end
  T.ok("every house has one", #missing == 0, table.concat(missing, ", "))
  T.ok("two metres before the door, close to the house, on its ground", #odd == 0, table.concat(odd, "; "))
  T.ok("and at the door that house is the nearest one", #near == 0, table.concat(near, ", "))
  local h = list[1] local d = h.door
  if not d then return end
  local s = entrance(h)
  T.ok("the entrance is the door", s == d, "")
  local out = {x = s.x - math.sin(s.h) * 2, y = s.y + math.cos(s.h) * 2}
  T.ok("the way they look leads away from it", S.far(out, {x = d.dx, y = d.dy}) > S.far(s, {x = d.dx, y = d.dy}) + 1.9, "")
  local f = T.need("before")(s, 2.4)
  T.ok("you stand a little further out, under the roof and not on it", S.far(f, s) < 1.5 and f.z - s.z < 1.3, string.format("%.1f m, %.2f up", S.far(f, s), f.z - s.z))
  T.set("spots", {})
  local k = T.need("kerb")(h)
  T.ok("the ambulance keeps to the road", k and k ~= s and S.far(k, s) > 3, k and string.format("%.0f m from the door", S.far(k, s)) or "no road")
  local place = T.need("place")
  T.ok("the map shows the door, the way for a car leads to the road", place(h) == d and place(h, true) == k, "")
  T.ok("no road known yet: the door for a car too", place(list[2], true) == list[2].door, "")
  T.mark() T.need("lead")(h) local n, to = T.sent("guide_to")
  T.ok("the arrow leads to the door", n == 1 and to.x == d.x and to.y == d.y and to.z == d.z, to and to.x)
  w.peds = {DOC, ONE} local got
  local foot = {h = h}
  T.set("case", foot) T.need("doctor")(foot, function(q) got = q or false end) T.till(3000, function() return got ~= nil end)
  T.ok("on foot the doctor waits at the door", got and S.far(w.at[got.ped], d) < 1, got and string.format("%.1f m", S.far(w.at[got.ped], d)) or "nobody")
  local by, car = {h = h, kerb = true}, nil
  T.set("case", by) T.need("doctor")(by, function(q) car = q or false end) T.till(3000, function() return car ~= nil end)
  T.ok("with the ambulance they come out to the road", car and S.far(w.at[car.ped], k) < 1, car and string.format("%.1f m", S.far(w.at[car.ped], k)) or "nobody")
  local again T.need("doctor")(by, function(q) again = q end)
  T.ok("asked again it is the same one", again and again == car, "")
  T.set("case", nil) if got then S.leave(got, "over", "now") end if car then S.leave(car, "over", "now") end
end)

long("an ambulance, the ride and the doctor", function()
  world()
  local list, said = states()
  T.press("Call an ambulance") local now = state() hops()
  T.ok("it answers in the same moment", now == "coming" and list[1] and list[1].state == "coming", now .. ", " .. said())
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
  T.ok("the line at the top says where to", (T.task("hospital") or ""):find("Ambulance", 1, true) ~= nil and (T.task("hospital") or ""):find("%d k?mi?") ~= nil, tostring(T.task("hospital")))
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
  T.till(2000, function() return T.task("hospital") == nil end)
  T.ok("nothing is left of it", case() == nil and (T.panel() == nil or T.panel().text == "Talk to the doctor") and T.task("hospital") == nil, tostring(T.panel() and T.panel().text))      -- you still stand at the entrance
  T.mark() T.emit("docs_ask") hops()
  local _, d = T.sent("docs")
  T.ok("the letter lies in your documents", d and d.list[1].items[1].right == "$790", tostring(d and d.list[1].items[1].right))
end)

panelCase("your people wait, your car stays, and the way back", function()
  world({real = false})
  T.fakeVh("prompt", function() end)              -- you stand at the entrance: the key to go in would come between the question and its answer
  local list = {} local env = T.need("_ENV") T.fakeVh("emit", function(name, v) if name == "apart" or name == "ride_ask" or name == "guide_to" or name == "way_back" then list[#list + 1] = {name, v} end return vh.emit(name, v) end)
  local function sent(name) for i = #list, 1, -1 do if list[i][1] == name then return list[i][2] end end end
  T.set("apart", false) T.set("apartAt", 0) T.set("leaving", nil) T.set("arrestAt", -1e9) T.set("back", nil) T.set("parked", nil)
  T.later(function() T.set("back", nil) T.set("parked", nil) T.set("case", nil) end)      -- also when it breaks off: in the game the mod stopped over the car of this test
  local h = T.need("HOSPITALS")[1] local c = {state = "dark", who = "player", h = h, from = {x = h.x + 900, y = h.y, z = 5}, items = {}, start = vh.ticks()}
  T.set("case", c) T.need("tellApart")(vh.ticks()) T.ok("in the dark on the way: your company hears that it cannot come along", sent("apart") and sent("apart").on == true and sent("apart").why == "hospital")
  w.at[OWN] = {x = h.x + 910, y = h.y, z = 5} w.fixed = nil
  local asked, yes = 0, false T.fakeVh("adopt", function(e) if e == OWN then asked = asked + 1 end if yes then return true end return false, "taken" end)
  T.need("leaveCar")(c) T.need("freeCar")("a test") T.ok("a car another mod holds: frozen meanwhile, but not ours to give away", asked == 1 and w.fixed == false and w.released[OWN] == nil, asked .. " times asked")
  yes, w.fixed = true, nil T.need("leaveCar")(c) T.ok("nobody else's: the menu is asked to keep it on the street", asked == 2 and T.need("parked").ours == true, asked .. " times asked")
  T.ok("the car you leave is held where it stands", T.get("parked") ~= nil and T.get("parked").e == OWN and w.fixed == true)
  T.set("case", nil) T.need("tellApart")(vh.ticks()) T.ok("back again: they come to you", sent("apart").on == false)
  local s = T.need("spots")[h.id] or h w.at[me] = {x = s.x, y = s.y, z = 5} T.set("runs", function(part) return part == "rides" or part == "map-markers" end)
  T.set("S", setmetatable({free = function() return true end}, {__index = T.need("S")})) T.later(function() T.set("S", getmetatable(T.get("S")).__index) end)
  local function offer() T.set("back", {x = h.x + 900, y = h.y, z = 5, h = h, at = vh.ticks(), tries = 0, out = vh.ticks() - 5000}) T.need("offerBack")(w.at[me], vh.ticks()) return T.till(2000, T.panel) end
  T.ok("outside again: how do you get on?", offer() ~= nil and #T.panel().options == 2 and T.panel().text:find("Your car stands", 1, true) ~= nil, T.panel() and T.panel().text)
  T.shot("way-back") T.answer("cab") T.wait(60) T.ok("a cab to your car", sent("ride_ask") and sent("ride_ask").name == "Your car" and sent("ride_ask").x == h.x + 900)
  offer() T.answer("way") T.wait(60) T.ok("or the way on the map", sent("guide_to") and sent("guide_to").from == "Hospital")
  w.at[me] = {x = h.x + 905, y = h.y, z = 5} T.need("offerBack")(w.at[me], vh.ticks()) T.ok("you are there: the car is yours again", T.get("parked") == nil and w.fixed == false and w.released[OWN] == true)
  w.at[me] = {x = s.x, y = s.y, z = 5} T.set("back", {x = h.x + 900, y = h.y, z = 5, h = h, at = vh.ticks(), tries = 0}) T.emit("own_arrest_state", {state = "coming"}) T.wait(60) T.need("offerBack")(w.at[me], vh.ticks())
  T.ok("the police have you: City services hears where you want to, and asks later", T.get("back") == nil and sent("way_back") and sent("way_back").x == h.x + 900)
  T.ok("no ambulance while you are under arrest", tostring(T.need("whyNot")({who = "player"})):find("under arrest", 1, true) ~= nil, tostring(T.need("whyNot")({who = "player"})))
  T.emit("own_arrest_state", {state = "over", how = "done"}) T.wait(60) T.ok("free again: it comes", T.need("whyNot")({who = "player"}) == nil, tostring(T.need("whyNot")({who = "player"}) or "nothing"))
end)

long("somebody stays on the line until it comes", function()
  local L = T.need("more").line
  local function wait(hour, hurt, lying) w.clock = hour * 60 return L.wait{hurt = hurt or 20, lying = lying} end
  world({line = true}) L.forget()
  local day, no = wait(12)
  local rush, why = wait(17)
  local night = wait(2)
  T.ok("by day soon, in the rush hour and at night later, with the reason", day < night and night < rush and no == nil and why:find("full", 1, true) ~= nil, day .. " " .. night .. " " .. rush)
  T.emit("storm_state", {state = "on", name = "Ada", level = 2}) T.wait(30)
  local storm, held = wait(12)
  T.ok("a storm holds them up", storm > day and held:find("storm", 1, true) ~= nil, storm)
  local first, _, bad = wait(12, 80)
  T.ok("badly hurt: before the others", first < storm and bad == true, first)
  T.emit("storm_state", {state = "over"}) T.emit("incident_state", {id = "x", state = "open", hurt = 2}) T.wait(30)
  local busy, other = wait(12)
  T.ok("somebody else needs one too", busy > day and other:find("somewhere else", 1, true) ~= nil, busy)
  T.emit("incident_state", {id = "x", state = "over", hurt = 0}) T.wait(30)
  T.ok("that is over", wait(12) == day)

  w.clock = 720
  T.emit("wounds", {count = 2, open = 2, bleed = 1.2, leg = true, arm = 0, kind = "shot"}) T.wait(30) T.mark()
  T.press("Call an ambulance")
  T.ok("it is said how long it takes", T.told("an ambulance comes in less than a minute"), T.notices())
  local c = case() local q = c.line
  T.ok("nothing is on the road yet", c.unit == nil and state() == "coming" and #q.list == 4, #q.list)
  q.next = 0
  T.ok("first the time, then what stops the blood", T.till(2000, function() return T.panel() ~= nil end) and T.panel().text:find("Press your hand on it", 1, true) ~= nil and T.panel().text:find("You go before the others", 1, true) ~= nil, T.panel() and T.panel().text)
  T.answer("yes") T.ok("press on it, and keep still", T.till(1500, function() return (T.task("hospital") or ""):find("Press on it", 1, true) ~= nil end), tostring(T.task("hospital")))
  w.speed[me] = 2.0 T.wait(600) T.ok("walking about does not count", q.hold.left == 8, q.hold.left)
  w.speed[me] = nil q.hold.left = 0.3
  T.ok("done: Injuries hears of it", T.till(1500, function() return T.sent("aid_line") == 1 end) and select(2, T.sent("aid_line")).what == "press")
  q.next = 0 T.till(1500, function() return T.panel() ~= nil end)
  T.ok("then the leg, and a word for the first", T.panel().text:find("Good. Do not let go of it.", 1, true) ~= nil and T.panel().text:find("on that leg", 1, true) ~= nil, T.panel().text)
  T.answer("no") T.ok("you cannot: the next one, no harm", q.hold == nil and #q.did == 1 and #q.list == 2, #q.list)
  q.next = 0 T.till(1500, function() return T.panel() ~= nil end) T.answer("yes")
  T.ok("keeping warm counts at once", #q.did == 2, #q.did)
  q.next = 0 T.till(1500, function() return T.panel() ~= nil end) T.answer("no")
  T.ok("and so does any answer of yours", #q.did == 3 and T.sent("aid_line") == 3, #q.did)
  q.start = 0
  T.ok("then it sets off, and the medics find you better", T.till(9000, function() return option("stay") ~= nil end) and w.life[me] == 150, w.life[me])
  T.need("finish")(c, nil, {silent = true})

  L.forget() T.press("Call an ambulance") c = case() q = c.line
  q.silent = 1 q.next = 0 T.till(1500, function() return T.panel() ~= nil end) T.answer(nil, "timeout")
  T.ok("twice no answer: it only stays with you", T.till(500, function() return #q.list == 0 end) and case() == c)
  q.due = 0 T.mark() T.ok("held up: it says so", T.till(1500, function() return T.told("held up on the way") end), T.notices())
  T.press("Break it off") T.ok("broken off: nothing starts any more", case() == nil and q.over and q.go == nil and T.need("crews").busy() == false)
  T.press("Call an ambulance") c = case() c.line.next = 0 T.till(1500, function() return T.panel() ~= nil end) w.mission = true
  T.ok("a mission begins: the voice is gone", T.till(1500, function() return case() == nil and T.panel() == nil end)) w.mission = nil
  w.inside[me] = OWN w.speed[me] = 9.0 T.press("Call an ambulance") c = case() c.line.next = 0 T.wait(600)
  T.ok("nothing is asked while you drive", T.panel() == nil)
  w.inside[me] = nil w.speed[me] = nil
end)
long("there at once, with Economy, asked by Injuries", function()
  world() w.injuries = true
  local list, said = states()
  T.emit("economy", {owe = 0, pay = 1, cost = 2}) T.wait(50)
  T.emit("hospital_ask", {id = "injuries-7", who = "player", ped = tostring(real), hurt = 65, at = w.at[me]}) hops()
  T.ok("the answer comes at once", list[1] and list[1].state == "coming" and list[1].id == "injuries-7", said())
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

long("called by yourself, then you go down: the same ambulance, and none once you were treated elsewhere", function()
  world()
  local list = states()
  T.get("a", "@better-life/main.lua")
  T.press("Call an ambulance") T.wait(200)
  local first = list[1]
  T.ok("one is on its way", first and first.state == "coming", first and first.state)
  T.emit("hospital_ask", {id = "bleeding-1", who = "player", ped = tostring(real), hurt = 95, lying = true, at = w.at[me]}) T.wait(200)
  local last = list[#list]
  T.ok("whoever asks for you gets the same one, no refusal", last.id == "bleeding-1" and last.state == "coming", last.state)
  T.emit("clinic_done", {ok = true, name = "a clinic", price = 0}) T.wait(300)
  last = list[#list]
  T.ok("treated elsewhere: it is over, nobody goes on looking", last.id == "bleeding-1" and last.state == "over", last.state)
  T.ok("and no bill for it", T.sent("bill") == 0)
end)

long("there at once, and the medics are quicker than the dark", function()
  world()
  local list, said = states()
  T.emit("hospital_ask", {id = "quick", who = "player", ped = tostring(real), hurt = 65, at = w.at[me]})
  T.till(9000, function() return option("now") ~= nil end)
  local u, moves = case().unit, w.moves
  T.answer("now")
  T.till(3000, function() return u.state == "back" end)
  T.need("crews").over(u)                        -- as when they are back in their seats already: it is done while the screen still gets dark
  T.ok("the ambulance is gone first", u.state == "gone" and w.moves == moves and state() == "dark", u.state .. ", " .. state())
  T.ok("you get to the doctor all the same", panel("Let me see what it is", 12000), said())
  T.ok("coming, loading, arrived", said() == "coming loading arrived", said())
end)

-- The doctor's questions: from the examination on, with a wound that Injuries names.
local function examined(kind)
  world({real = false}) w.life[me] = 70 w.at[me] = {x = CITY.x + 6, y = CITY.y - 8, z = 5}
  T.emit("wounds", {count = 1, kind = kind or "shot"}) T.wait(60)
  T.need("entrance")(T.need("HOSPITALS")[1])
  T.need("visit")(T.need("visitHere")(T.need("HOSPITALS")[1], {exam = "look"})) panel("without an X-ray")
end
local function tells(how, faint, drink)
  T.answer("tell") panel("how it happened") T.answer(how) panel("out for a moment") T.answer(faint) panel("drink anything") T.answer(drink)
  return T.till(3000, function() return option("full") ~= nil end)
end
long("the doctor asks how it happened", function()
  local asks = T.need("questions")
  T.later(function() T.set("drankAt", nil, "=doctor") end)
  T.set("drankAt", nil, "=doctor") examined()
  T.ok("the row is there, and free", option("tell") ~= nil and option("tell").right == "free")
  tells("shot", "no", "no")
  T.ok("true answers: it knows where to look", (T.panel().text or ""):find("told me where to look", 1, true) ~= nil, T.panel().text)
  T.ok("asked once", option("tell") == nil)
  T.answer("full") panel("anything else")
  T.ok("95 % without an X-ray", w.life[me] == 190, w.life[me])
  T.answer("go") T.wait(300) T.mark() T.emit("docs_ask") T.wait(50)
  local _, d = T.sent("docs")
  T.ok("the letter names the cause", d and d.list[1].items[1].fields[3] and d.list[1].items[1].fields[3][2] == "a shot")
  examined() tells("fall", "yes", "no")
  T.ok("the wound says something else: it says so", (T.panel().text or ""):find("do not tell me everything", 1, true) ~= nil, T.panel().text)
  T.ok("out for a moment: it would keep you", (T.panel().text or ""):find("keep you here", 1, true) ~= nil)
  T.answer(nil, "closed") T.wait(300)
  examined() T.emit("fed", {alcohol = .3}) T.wait(60) T.mark() tells("shot", "no", "no") T.wait(60)
  local k, v = T.sent("calm")
  T.ok("a lie about the drink: it notices, and you feel sick", k == 1 and v.by < 0 and (T.panel().text or ""):find("smell the drink", 1, true) ~= nil, T.panel().text)
  T.answer(nil, "closed") T.wait(300)
  examined() T.mark() tells("shot", "no", "yes") T.wait(60)
  T.ok("the truth about it costs nothing", T.sent("calm") == 0 and (T.panel().text or ""):find("No strong painkillers", 1, true) ~= nil and case().v.told.clear == true, T.panel().text)
  T.answer(nil, "closed") T.wait(300)
  examined() T.answer("tell") panel("how it happened") T.answer(nil, "closed")
  T.ok("closed in the middle: back to the treatment", T.till(3000, function() return option("full") ~= nil end))
  T.ok("and it may be asked again", option("tell") ~= nil)
  T.answer(nil, "closed") T.wait(300)
  examined() T.answer("tell") panel("how it happened") w.at[me] = {x = w.at[me].x + 90, y = w.at[me].y, z = 5} soon(2000, function() return case() == nil and T.panel() == nil end)
  T.ok("you walk away: the question goes", case() == nil and T.panel() == nil, state())
end)
long("the check-up, two lives and an older save", function()
  world() local S = T.need("S") local h = T.need("HOSPITALS")[1] w.at[me] = {x = h.x, y = h.y, z = 5}
  T.set("checkup", {id = h.id, day = S.day(), hour = 0}) w.life[me] = 120 T.set("S", setmetatable({minute = function() return S.day() * 1440 + 600 end}, {__index = S})) T.later(function() T.set("S", S) end)
  T.till(4000, function() return T.panel() ~= nil end) T.answer("use") hops()      -- the prompt at the entrance: later it would lie on top of the question
  T.ok("your check-up is offered", option("check") ~= nil) T.answer("check") panel("How do you feel")
  T.mark() T.answer("head") T.wait(150)
  T.ok("you say how you sleep: full health, and it calms", w.life[me] == 200 and T.sent("calm") == 1 and T.get("checkup") == nil, w.life[me])
  T.set("checkup", {id = h.id, day = S.day() + 9, hour = 10}) T.set("started", {day = S.day() + 4, exam = "xray", hurt = 50})
  T.ok("an examination from the future does not count", not T.need("halfDone")())
  T.need("anOlderSave")() T.ok("an older save: neither the date nor the examination is left", T.get("checkup") == nil and T.get("started") == nil)
  local whose = T.need("whose") local who = whose.now()
  T.later(function() whose.set("report", nil, "jason") whose.set("report", nil, "lucia") T.set("who", who, "=whose") T.need("mine")() end)
  T.set("who", "jason", "=whose") T.need("keep")("report", {place = "A", sum = 1}) T.set("who", "lucia", "=whose") whose.set("report", {place = "B", sum = 2}, "lucia") T.need("mine")()
  local other = T.get("report").place T.set("who", "jason", "=whose") T.need("mine")()
  T.ok("Jason's letter is not Lucia's", other == "B" and T.get("report").place == "A", other)
end)

long("the part ends in the middle because another save was loaded: no bill", function()
  world() T.ok("asked", toChoice(), state()) T.mark() T.need("ended")("load") T.wait(100)
  T.ok("another save: no bill, no receipt", case() == nil and vh.cash() == 2000 and not T.notices():find("$90", 1, true), "$" .. vh.cash() .. " " .. T.notices())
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
  T.purse(40, 3000)                               -- the switch of the page, asked of the part's own bills: no second ambulance is needed for it
  local how, part = T.need("bills").charge("Vice City Hospital", "first aid", 90)
  T.ok("the account holds it, but its switch is off (as it is at first): the account is left alone", cfg.account == false and how == "part" and part == 40 and vh.cash() == 0 and vh.bank() == 3000, tostring(how) .. ", $" .. vh.cash() .. " and $" .. tostring(vh.bank()))
  cfg.account = true T.later(function() cfg.account = nil end)
  world() T.purse(40, 3000)
  toChoice() T.mark() T.answer("stay") T.wait(400)
  T.till(4000, function() return vh.bank() == 2910 end) T.wait(700)
  T.ok("the wallet does not hold it, the account does: paid from there, once", vh.cash() == 40 and vh.bank() == 2910 and T.told("Paid from your account") and not T.told("written off"), "$" .. vh.cash() .. " and $" .. tostring(vh.bank()))
  local refuse, B = true, T.need("bills")
  T.later(function() local l = B.list() for i = #l, 1, -1 do l[i] = nil end vh.store.set("hospital.bills", nil) end)
  T.fakeVh("cash_take", function(...) if refuse then return false, "the save is protected" end return vh.cash_take(...) end)
  world() T.purse(2000, 0)
  toChoice() T.mark() T.answer("stay") T.wait(400)
  T.ok("the game refuses the payment: nothing is written off, the bill waits", vh.cash() == 2000 and B.open() == 1 and T.told("The bill waits: the save is protected"), T.notices())
  T.ok("the page shows it", T.says("Bills that wait (in testing)"):find("^1, %$%d+: the save is protected$") ~= nil, T.says("Bills that wait (in testing)"))
  -- the wallet has a part of it, and the game refuses that part: nothing was taken, so nothing is written off
  T.purse(40, 0) local how = B.charge("Vice City Hospital", "a part", 90) local l = B.list()
  T.ok("the part the wallet has is refused: all of it waits", how == "waits" and vh.cash() == 40 and #l == 2 and l[2].sum == 90, tostring(how) .. ", $" .. vh.cash()) l[2] = nil T.purse(2000, 0)
  refuse = false T.mark() B.tick(vh.ticks() + 200000) T.wait(100)
  T.ok("later it goes through, once, and a receipt says so", vh.cash() == 1910 and B.open() == 0 and T.told("The bill that waited is paid"), "$" .. vh.cash() .. ", " .. T.notices())
end)

long("the other one is played in the middle of it", function()
  local whose, name = T.need("whose"), "player_jason"
  local who = whose.now()
  T.later(function() T.set("who", who, "=whose") T.need("mine")() end)
  world()
  T.fakeVh("model_name", function() return name, "ped" end) whose.check()
  T.ok("asked", toChoice(), state())
  T.need("add")(case(), "first aid", 90) T.wait(300) T.mark()
  name = "player_lucia" T.wait(400)
  T.ok("the medics leave", case() == nil and T.panel() == nil and T.till(9000, function() return w.released[CAR] end), state())
  T.ok("she pays nothing for him", vh.cash() == 2000 and T.sent("bill") == 0 and not T.told("written off"), vh.cash())
end)

long("whoever is hurt is gone while the ambulance is made", function()
  world() local asked, why = 0, nil
  T.need("crews").send{name = "Ambulance", cars = T.need("CARS"), people = T.need("MEDICS"), place = function() end, work = function() end, aboard = function() end,
    goal = function() asked = asked + 1 if asked == 1 then return w.at[me] end end, ended = function(w_) why = w_ end}
  T.ok("called off, and everybody handed back", T.till(9000, function() return why ~= nil end) and why == "called off" and w.released[CAR] ~= nil and not T.need("crews").busy(), tostring(why))
end)

long("shots while they kneel there: back to the ambulance, and once more when it is safe", function()
  local scene = T.need("more").scene
  world() scene.forget() T.later(scene.forget)
  w.life[PAT], w.people, w.down[PAT] = 130, {PAT}, true
  local function tellScene(on) T.emit("incident_state", {id = "city:2", kind = "violence", at = w.at[PAT], state = on and "open" or "safe", hurt = 1, danger = on}) T.wait(30) end
  tellScene(false)
  T.emit("hospital_ask", {id = "city:c", from = "city-services", who = "person", ped = tostring(PAT), ours = true, hurt = 60, at = w.at[PAT], incident = "city:2"})
  T.ok("they kneel beside them", T.till(12000, function() return state() == "care" and unit().state == "working" end), state())
  local crew = unit()
  tellScene(true)
  T.ok("shots: they go back to their ambulance and wait", T.till(3000, function() return crew.state == "holding" and state() == "coming" end) and math.abs(w.at[crew.crew[1]].x - w.at[CAR].x) < 4, crew.state .. ", " .. state())
  T.wait(300) T.ok("nobody goes there as long as it lasts", crew.state == "holding", crew.state)
  tellScene(false)
  T.ok("safe: the same crew sees to them", T.till(12000, function() return w.life[PAT] >= 160 end) and unit() == crew, state() .. ", " .. tostring(w.life[PAT]))
end)
long("stars while they see to somebody else: they stay with them", function()
  world() w.people, w.down[PAT] = {PAT}, true
  T.emit("hospital_ask", {id = "x-9", who = "person", ped = tostring(PAT), hurt = 70, at = w.at[PAT]})
  T.till(12000, function() return state() == "care" end)
  w.stars = 2
  T.ok("they do not leave, and you hear it", soon(3000, function() return T.told("The medics stay with whoever is hurt") end) and case() ~= nil, state())
  T.ok("the hurt one is taken along without you, and nobody asks you", T.till(20000, function() return case() == nil end) and w.life[PAT] >= 160 and w.inside[me] == nil and T.panel() == nil, state() .. ", " .. tostring(w.life[PAT]))
  w.stars = 0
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
  world() toChoice() w.stars = 2 soon(2000, function() return case() == nil and T.panel() == nil end)
  T.ok("stars: the medics leave, first aid is paid", case() == nil and vh.cash() == 1910 and T.panel() == nil, vh.cash())
  world() toChoice() w.stuck = true T.answer("ride") till("riding", 25000)
  w.speed[CAR] = 12.0 T.wait(280)
  w.inside[me], w.speed[CAR] = nil, 0.0 T.till(6000, function() return w.inside[me] == CAR end) T.wait(350)
  T.ok("fallen out of the moving one: back on a seat, and on it goes", w.inside[me] == CAR and state() == "riding" and case().fell == 1, state())
  T.mark() w.inside[me] = nil T.till(4000, function() return case() == nil end) T.wait(60)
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

long("far from a road", function()
  -- 150 m: the medics walk over from the road, and you are brought to the vehicle in the dark
  world() w.roads = function(p) return {x = -900.0, y = p.y, z = 4}, 0 end
  T.press("Call an ambulance")
  T.ok("150 m from a road: it comes", T.till(20000, function() return option("ride") ~= nil end) and unit() ~= nil, state())
  w.stuck = true T.answer("ride")
  T.ok("you do not walk that far: it goes dark, and you sit in it", T.till(25000, function() return state() == "riding" end) and w.inside[me] == CAR and case().seat.lift == true, state())
  T.press("Break it off") T.wait(300)
  -- 250 m: nobody can come, and nothing is made for it
  world() w.placed = nil w.roads = function(p) return {x = -796.0, y = p.y, z = 4}, 0 end T.mark()
  T.press("Call an ambulance")
  T.ok("250 m: you are asked for the short way", panel("Shall somebody else bring you", 9000), state())
  T.ok("no vehicle was made, and nobody said one is on its way", w.placed == nil and not T.told("is on its way") and not T.told("an ambulance comes"), T.notices())
  T.answer("stay") T.wait(200)
  T.ok("no: nothing to pay", case() == nil and vh.cash() == 2000)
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
  T.answer("go") T.till(15000, function() return case() == nil end) T.wait(60)
  T.ok("no road there: back where you were, free", home() and vh.cash() == 2000 and w.dark == 0 and w.held == false, w.at[me].x)
end)

long("lying on the ground: Bleeding out asks", function()
  world({}) w.inside[me], w.sits[me] = OWN, 0
  local list, said = states()
  T.emit("hospital_ask", {id = "bleeding-out:1", who = "player", hurt = 95, lying = true}) hops()
  T.ok("it answers in the same moment", list[1] and list[1].state == "coming", said())
  T.ok("the medics look after you in the seat you hang in", T.till(9000, function() return said() == "coming loading" end), said())
  T.wait(300)
  T.ok("and wait until you are out of it", w.life[me] == 80 and state() == "care", w.life[me])
  w.inside[me], w.sits[me] = nil, nil w.at[me] = {x = -1046.0, y = -600.0, z = 5.0}      -- Bleeding out lays you on the ground
  w.stuck = true                                 -- the ride must not be over before it is called off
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
  T.ok("then you get out, and it is handed back", T.till(9000, function() return w.inside[me] == nil and w.released[CAR] ~= nil end))
  local function boxed() return T.need("boxed")(me, CAR) end
  T.ok("and you stand beside it", not boxed(), w.at[me].x - w.at[CAR].x)
  w.at[me] = {x = w.at[CAR].x + 0.3, y = w.at[CAR].y - 1.5, z = w.at[CAR].z + 0.6}      -- as the game did it on 2026-12-25: in no vehicle, but in the box
  T.ok("up from the seat is not out", boxed())
  T.need("outAtOnce")({car = CAR, state = "driving"}) T.ok("set down beside it, not locked in the back", not boxed() and math.abs(w.at[me].x - w.at[CAR].x) > 2, w.at[me].x - w.at[CAR].x)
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
  w.at[me] = {x = CITY.x + 6, y = CITY.y - 90, z = 5} soon(3000, function() return case() == nil and T.panel() == nil end)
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
  T.ok("they get their life back", T.till(3000, function() return w.inside[PAT] == nil and said() == "coming loading driving arrived treated over" end), said())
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
  T.emit("hospital_ask", {id = "x-3", who = "person", ped = tostring(PAT), hurt = 70}) hops(5)
  T.ok("nobody of the story", no() == "none" and case() == nil, no())
  T.emit("hospital_ask", {id = "x-4", from = "police-duty", who = "person", ped = tostring(PAT), ours = true, hurt = 70}) hops(5)
  T.ok("somebody another mod made and reports: the ambulance comes", case() ~= nil, no())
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
  T.wait(1000)
  T.ok("Injuries offers a bandage first: no second prompt", T.panel() == nil)
  T.emit("aid", {from = "injuries", who = tostring(PAT)}) T.till(5000, function() return T.panel() ~= nil end)
  T.ok("bandaged: now a hospital", T.panel() and T.panel().text == "Get them to a hospital")
  world({offer = true}) w.life[me] = 30 T.set("offeredAt", -1e9)
  T.fakeVh("nearby_people", function() return {} end)
  T.need("S").mayCall = (function(real) T.later(function() T.need("S").mayCall = real end) return function() return true end end)(T.need("S").mayCall)
  w.hardcore = true T.wait(1000)
  T.ok("Hardcore asks by itself: not twice", T.panel() == nil)
  w.hardcore = nil
  T.ok("badly hurt and nobody else asks: a question", T.till(3000, function() return T.panel() ~= nil end) and T.panel().text:find("Shall an ambulance come", 1, true) ~= nil and T.sent("uninvited") == 1, tostring(T.panel() and T.panel().text))
  T.answer("no") T.wait(1000)
  T.ok("not again at once", T.panel() == nil and case() == nil)
  world({marks = true}) T.set("tries", 0)
  soon(20000, function() local k = 0 for _ in pairs(T.need("marks")) do k = k + 1 end return k == 12 end)
  local k = 0 for _ in pairs(T.need("marks")) do k = k + 1 end
  T.ok("twelve markers", k == 12, k)
  T.mark() T.emit("places_ask") T.wait(50)
  local _, p = T.sent("places") T.ok("and a list for Map markers", p and #p.list == 12, p and #p.list)
  w.injuries = true soon(3000, function() return next(T.need("marks")) == nil end)
  T.ok("with Injuries on, its clinics are enough", next(T.need("marks")) == nil)
  T.mark() T.emit("contacts_ask") T.emit("web_ask") T.wait(50)
  local _, c = T.sent("contacts") local _, s = T.sent("web_site")
  T.ok("on the phone: an ambulance, the nearest hospital, prices", c and c.list[1].acts[1].right == "$220" and s and #s.items >= 14, s and #s.items)
  T.mark() T.emit("web_do", {from = "hospital", act = "way:vitus"}) T.wait(50)
  local _, g = T.sent("guide_to") T.ok("the arrow leads there", g and g.name == "St. Vitus Medical Center" and g.kind == "hospital", g and g.name)
end)

long("a room that breaks in the middle: nobody stays in the dark", function()
  world() w.at[me] = {x = CITY.x + 6, y = CITY.y - 8, z = 5} T.set("spots", {})
  T.till(4000, function() return T.panel() ~= nil end) T.answer("use") T.wait(100) T.answer("doctor") panel("Let me see")
  local c = case()
  if not T.ok("you are with the doctor", c ~= nil and c.state == "visit", tostring(c and c.state)) then return end
  local list = states()
  T.need("closePanels")(c) c.dark, c.frozen = true, me w.dark, w.held = 1, true      -- as room() leaves it when its step fails
  c.darkTicks = 175                                          -- 45 seconds of the game are 180 looks: the first 175 are not waited for here
  T.wait(500) T.ok("still within its time: it may be at work", case() == c and w.dark == 1, tostring(w.dark))
  T.mark() T.wait(1600)
  T.ok("45 seconds: over, bright, and you can move", case() == nil and w.dark == 0 and w.held == false and T.told("broke off in the middle"), tostring(w.dark) .. ", " .. T.notices())
  local last = list[#list]
  T.ok("and whoever asked hears the end", last and last.state == "over", last and last.state)
end)

long("the doctor and a patient outside", function()
  world({people = true}) w.peds, w.clock = {DOC, PAT}, 600
  w.at[me] = {x = CITY.x + 60, y = CITY.y, z = 5}
  T.ok("both come while you are 60 m away", T.till(9000, function() local o = T.get("outside") return o and o.doctor and o.patient end) ~= nil)
  w.at[me] = {x = CITY.x + 6, y = CITY.y - 6, z = 5} soon(3000, function() return (w.calls["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] or 0) >= 2 end)
  T.ok("they stand there with a posture", w.calls["TASK::TASK_START_SCENARIO_IN_PLACE_HASH"] >= 2)
  w.at[me] = {x = CITY.x, y = CITY.y - 400, z = 5} soon(3000, function() return T.get("outside") == nil and w.released[DOC] and w.released[PAT] end)
  T.ok("gone when you are gone", T.get("outside") == nil and w.released[DOC] and w.released[PAT])
end)

-- The hall: the rooms are there wherever we stood in the game, and not at the road.
local HALL, VITUS = {x = -1098.6, y = 938.1, z = 6.5}, {x = 1027.0, y = 2080.6, z = 3.1}
local function hallWorld(o, at)
  world(setmetatable({inside = true}, {__index = o})) for k, v in pairs(o or {}) do cfg[k] = v end
  local S = T.need("S")
  w.rooms = function(p) return S.far(p, HALL) < 25 or S.far(p, VITUS) < 25 and p.y < 2090 end
  w.peds, w.clock = {DOC, PAT, ONE, TWO}, 600
  if at then w.at[me] = at end
  return T.need("hall"), S
end
local function entranceOf(id) local h = T.need("BY")[id] return {x = h.x + 6, y = h.y - 8, z = 5} end
local function inHall(ms)                                      -- the door speaks first: later its prompt would lie on top of a question
  local H = T.need("hall")
  local there = T.till(ms or 20000, function() return H.within ~= nil and not H.going() end)
  if there then T.till(3000, function() return not H.within or H.within.prompt ~= nil end) end
  return there
end
local function outAgain(id) local e = entranceOf(id) return T.till(9000, function() return not T.need("hall").going() and w.dark == 0 and T.need("S").far(w.at[me], e) < 6 end) end
long("into the hall and out again", function()
  local H, S = hallWorld(nil, entranceOf("vitus"))
  T.till(4000, function() return T.panel() ~= nil end)
  T.ok("offered at the entrance", T.panel() and T.panel().text == "Go into the hospital", H.why(T.need("BY").vitus))
  T.answer("use")
  T.ok("you are in, bright, and can move", inHall() and T.till(3000, function() return w.dark == 0 end) and w.held == false and S.far(w.at[me], VITUS) < 25, w.at[me].x)
  local d = H.doctor()
  local gap = d and S.far(w.at[d.ped], w.at[me]) or -1
  T.ok("our doctor stands in front of you, on a measured floor", d and gap > 1.5 and gap < 8 and math.abs(w.at[d.ped].z - 3.1) < 0.6, string.format("%.1f m", gap))
  T.ok("the room is kept while you are in there", w.pins[77] == true and T.says("Right now") == "you are inside", T.says("Right now"))
  T.till(4000, function() return w.dark == 0 and H.within.prompt ~= nil end)
  T.ok("the door is locked: a prompt to leave", H.within.prompt ~= nil)
  T.need("offer")(real, vh.ticks())
  H.out()
  T.ok("out: at the entrance, bright, free to move", outAgain("vitus") and w.held == false and H.within == nil, w.at[me].x)
  T.ok("the doctor is gone, the room given back", w.released[DOC] and next(w.pins) == nil and H.staff == nil)
end)
long("St. Vitus by its own doors: open while you are near, shut when you are gone", function()
  local shut, calls = {[1] = true, [2] = true}, 0
  local function door(id) return {id = id, x = 1026.3, y = 2078.75, z = 3.0, locked = shut[id], lockable = true, fixed = false} end
  local H, S = hallWorld(nil, {x = 1026.6, y = 2030, z = 3.1})
  T.fakeVh("doors_near", function() return {door(1), door(2)} end)
  T.fakeVh("door_lock", function(id, on) shut[id], calls = on, calls + 1 return true end)
  T.wait(1050) T.ok("far away: locked", shut[1] and shut[2] and calls == 0, calls)
  w.at[me] = {x = 1026.6, y = 2068, z = 3.1} T.wait(1050)
  T.ok("near on foot: unlocked, once", not shut[1] and not shut[2] and calls == 2, calls)
  T.ok("no key for the dark way, you just walk", not (T.panel() and T.panel().text == "Go into the hospital"), T.panel() and T.panel().text)
  w.at[me] = {x = 1026.6, y = 2084, z = 3.1} soon(4000, function() return H.within ~= nil end) T.wait(1050)
  T.ok("inside: walked, not moved, no prompt to leave, nothing dark", H.within ~= nil and H.within.moved == false and H.within.prompt == nil and w.dark == 0)
  T.ok("our doctor is there", T.till(9000, function() return H.doctor() ~= nil end))
  T.ok("nobody is locked in", not shut[1] and calls == 2, calls)
  local before = w.moves
  w.rooms = nil w.at[me] = {x = 1026.6, y = 2066, z = 3.1} T.till(7000, function() return H.within == nil end)
  T.ok("out again on your own feet", H.within == nil and w.moves == before)
  w.at[me] = {x = 1026.6, y = 2020, z = 3.1} T.wait(1050)
  T.ok("gone: locked as before", shut[1] and shut[2] and calls == 4, calls)
  w.at[me] = {x = 1026.6, y = 2068, z = 3.1} T.wait(1050) w.mission = true T.wait(1050) w.mission = nil
  T.ok("a mission: locked", shut[1] and shut[2])
  T.wait(1050) T.ok("open once more", not shut[1]) H.stop() T.ok("the part stops: locked", shut[1] and shut[2])
  T.fakeVh("doors_near", function() return {} end) H = hallWorld(nil, entranceOf("vitus"))
  T.ok("the game knows no door there: the key as before", T.till(4000, function() return T.panel() ~= nil and T.panel().text == "Go into the hospital" end))
end)
long("St. Vitus by its own doors, when the game refuses: leaves of ours, and its own always come back", function()
  local H = hallWorld(nil, {x = 1026.6, y = 2030, z = 3.1})
  w.rooms = function(p) return p.y > 2079 and p.y < 2090 end
  local W, hidden, made, makes, make = H.swap, 0, {}, true, vh.spawn_object
  T.fakeVh("doors_near", function() return {{id = 1, x = 1026.3, y = 2078.75, z = 3.0, locked = true, lockable = true, fixed = false}} end)
  T.fakeVh("door_lock", function() return false end)
  T.fakeVh("find_model", function() return 77 end)
  T.fakeVh("spawn_object", function(_, at) if not makes then return nil end local e = make(77, at) made[#made + 1] = e return e end)
  T.fake("ENTITY::CREATE_MODEL_HIDE_EXCLUDING_SCRIPT_OBJECTS", function() hidden = hidden + 1 end)
  T.fake("ENTITY::REMOVE_MODEL_HIDE", function() hidden = hidden - 1 end)
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) if w.at[e] or e == me then w.at[e] = p end end)
  T.fake("ENTITY::SET_ENTITY_COLLISION", nil)
  local function near() w.at[me] = {x = 1026.6, y = 2068, z = 3.1} return T.till(6000, function() return W.live() ~= nil end) end
  local function given(why) T.ok(why .. ": given back, nothing hidden", W.live() == nil and hidden == 0, hidden) end
  T.ok("three refusals, then ours: two leaves, two hidden, shut", near() and #made == 2 and hidden == 2 and W.part() == 0 and H.byDoor(T.need("BY").vitus), #made .. ", " .. hidden)
  w.at[me] = {x = 1026.6, y = 2077, z = 3.1} T.ok("before it: it opens", T.till(4000, function() return W.part() == 1 end), W.part())
  w.at[me] = {x = 1026.6, y = 2068, z = 3.1} T.ok("away from it: it shuts", T.till(5000, function() return W.part() == 0 end), W.part())
  w.at[me] = {x = 1026.6, y = 2020, z = 3.1} T.till(3000, function() return W.live() == nil end) given("you are gone")
  near() w.mission = true T.till(3000, function() return W.live() == nil end) given("a mission") w.mission = nil
  near() H.spawned() given("a load")
  near() H.stop() given("the part stops")
  near() w.at[me] = {x = 1026.6, y = 2084, z = 3.1} H.stop() given("it stops while you are inside")
  T.ok("and you stand outside, not behind a locked door", w.at[me].y < 2078, w.at[me].y)
  makes = false w.at[me] = {x = 1026.6, y = 2068, z = 3.1} T.wait(5000)
  T.ok("no leaf can be made: never a hole", W.live() == nil and hidden == 0, hidden)
end)
panelCase("St. Vitus by its own doors, for real", function()
  if T.rehearsal then return T.skip("the doors of St. Vitus", "only in the game") end
  if N("PED::IS_PED_ON_FOOT", real) ~= true then return T.skip("the doors of St. Vitus", "you are not on foot") end
  local H, S = T.need("hall"), T.need("S")
  local home, was = N("ENTITY::GET_ENTITY_COORDS", real, true), cfg.inside
  local function on(ms) T.wait(ms) return true end
  local function place(p, h) N("ENTITY::FREEZE_ENTITY_POSITION", real, true) H.I.put(real, p, h) H.I.load(p, on) H.I.ground(real, on) N("ENTITY::FREEZE_ENTITY_POSITION", real, false) H.I.face(real, h) end
  T.later(function() cfg.inside = was place({x = home.x, y = home.y, z = home.z - 1.0}, 0) N("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", real) end)
  local function locks() local out = {} for _, d in ipairs(vh.doors_near(1026.3, 2078.75, 2.0, 2.6) or {}) do out[#out + 1] = d.locked and "locked" or "open" end return table.concat(out, ", ") end
  local function walk(y) N("TASK::TASK_GO_TO_COORD_ANY_MEANS", real, {x = 1026.45, y = y, z = 3.0}, 1.0, nil, false, 0, -1.0) T.till(15000, function() return math.abs(S.pos(real).y - y) < 0.8 end) N("TASK::CLEAR_PED_TASKS", real, true, false) end
  cfg.inside = false place({x = 1026.6, y = 2067.0, z = 2.0}, 0) T.wait(2500)
  local before = locks()
  cfg.inside = true T.till(6000, function() return H.byDoor(T.need("BY").vitus) end)
  T.value("doors, before and near", before .. " / " .. locks()) T.shot("vitus-door-1-before")
  walk(2082.0) T.wait(1500)
  T.value("inside", string.format("%.1f m behind the door, room %s, stars %s", S.pos(real).y - 2078.75, tostring(H.I.room(real)), tostring(N("PLAYER::GET_PLAYER_WANTED_LEVEL", real))))
  T.game("in by the door, seen as a visitor who walked in", H.within ~= nil and H.within.moved == false) T.shot("vitus-door-2-inside")
  T.value("the doctor", T.till(25000, function() return H.doctor() ~= nil end) and "is there" or "did not come") T.shot("vitus-door-3-doctor")
  walk(2070.0) T.wait(6000)
  T.game("out again on your own feet", H.within == nil and S.pos(real).y < 2077) T.shot("vitus-door-4-outside")
  place({x = 1026.6, y = 2030.0, z = 2.0}, 0) T.wait(2500)
  T.game("locked again when you are gone", locks() == before, before .. " / " .. locks())
  T.look("the doors of St. Vitus", "pictures vitus-door-...: nothing dark, the sliding doors make way, the doctor stands free in the hall")
end)
-- For the list of questions, which is asked with the doors of St. Vitus:
--   T.case("a hospital without rooms")
long("a hospital without rooms: the hall of St. Vitus, and out where you went in", function()
  local BY = T.need("BY")
  local count, store = 0, T.need("_ENV").vh.store
  local function kept() local g = store.get("hall_of") return g and g.id or nil end
  local function parked(id) w.at[OWN] = {x = BY[id].x + 20, y = BY[id].y - 10, z = 5.0} end
  T.later(function() store.set("hall_of", false) end)
  local H, S = hallWorld(nil, entranceOf("capri"))
  for _, h in ipairs(T.need("HOSPITALS")) do if H.ready(h) and H.why(h) == nil then count = count + 1 end end
  T.ok("all twelve see you inside", count == 12, count)
  parked("capri") local asked = 0 T.fakeVh("adopt", function(e) if e == OWN then asked = asked + 1 end return true end)
  T.till(4000, function() return T.panel() ~= nil end)
  T.ok("one key at the entrance takes you in", T.panel() and T.panel().text == "Go into the hospital", T.panel() and T.panel().text)
  T.ok("and no doctor stands outside", T.get("outside") and T.get("outside").doctor == nil)
  T.answer("use")
  T.ok("you are in the hall, the doctor is that of your hospital", inHall() and S.far(w.at[me], VITUS) < 25 and H.within.h.id == "capri" and H.doctor() ~= nil and H.doctor().name == BY.capri.doctor, H.doctor() and H.doctor().name)
  T.ok("your car is held meanwhile, and the menu keeps it on the street", w.fixed == true and asked == 1, asked .. " times asked")
  T.till(3000, function() return w.dark == 0 end)
  w.life[me] = 60 T.need("door")(BY.capri) T.wait(100) T.answer("doctor")
  T.ok("and treats you", panel("Good that you are here") or panel("You go first") or panel("before you"), T.panel() and T.panel().text)
  T.answer(nil, "closed") T.wait(300)
  H.out()
  T.ok("out: at your own hospital, bright, free", outAgain("capri") and w.held == false and H.within == nil, string.format("%.0f %.0f", w.at[me].x, w.at[me].y))
  T.ok("the car is let go and nothing is remembered", w.fixed == false and w.released[OWN] ~= nil and kept() == nil and next(w.pins) == nil)
  H, S = hallWorld(nil, entranceOf("lento")) parked("lento") T.need("goIn")(BY.lento) inHall()
  T.ok("a save in there knows whose guest you are", kept() == "lento", tostring(kept()))
  T.emit("player_spawned") T.wait(100) soon(4000, function() return H.within ~= nil end)
  T.ok("after a load: still that hospital", H.within ~= nil and H.within.h.id == "lento" and H.within.moved == true, H.within and H.within.h.id)
  T.need("spots").lento = nil T.fakeVh("road_near", function() end) H.out()
  T.ok("and out there, also when no road is known", outAgain("lento"), string.format("%.0f %.0f", w.at[me].x, w.at[me].y))
  H, S = hallWorld(nil, entranceOf("lento")) parked("lento") T.need("goIn")(BY.lento) inHall()
  T.need("spots").vitus = {x = VITUS.x + 30, y = VITUS.y + 30, z = 3.0, h = 0.0} H.stop()
  T.ok("the part goes off: at once out of the door of the hall, where the ground is loaded", S.far(w.at[me], {x = VITUS.x + 30, y = VITUS.y + 30}) < 5 and w.held == false and w.fixed == false and kept() == nil, string.format("%.0f %.0f", w.at[me].x, w.at[me].y))
  H, S = hallWorld(nil, entranceOf("dalton")) parked("dalton") T.need("goIn")(BY.dalton) inHall()
  T.ok("held before it", w.fixed == true) w.mission = true T.wait(700) w.at[me] = {x = 0.0, y = 0.0, z = 5.0} w.mission = nil soon(4000, function() return w.fixed == false end)
  T.ok("a mission takes you away: the car is not held for good", w.fixed == false and kept() == nil)
  H, S = hallWorld({people = true}, entranceOf("adams")) w.rooms = nil parked("adams") T.need("goIn")(BY.adams) T.till(9000, function() return H.going() end) T.till(60000, function() return not H.going() and w.dark == 0 end)
  T.ok("no floor in there: back at your hospital, free, the car as well", S.far(w.at[me], entranceOf("adams")) < 3 and w.held == false and w.fixed == false and kept() == nil and T.told("no way in was found"), T.notices())
  T.ok("then the doctor comes outside", T.till(20000, function() local o = T.get("outside") return o and o.doctor and o.way == "talk" end) ~= nil)
end)
long("in the hall: wait your turn, or pay to be seen at once", function()
  local H = hallWorld(nil, entranceOf("city")) w.life[me] = 120
  T.need("goIn")(T.need("BY").city) inHall()
  T.need("door")(T.need("BY").city) T.wait(100)
  T.ok("the doctor offers no way in when you are in", option("doctor") ~= nil and option("inside") == nil)
  T.answer("doctor")
  T.ok("somebody is before you", panel("One person is here before you"), T.panel() and T.panel().text)
  T.ok("free, or $80", option("wait") and option("wait").right == "free" and option("now") and option("now").right == "$80")
  T.answer("wait")
  T.ok("you waited: 20 minutes, free", panel("Let me see what it is", 9000) and w.clock == 620 and vh.cash() == 2000, w.clock)
  T.answer("look") panel("without an X-ray") T.answer("dress") panel("anything else") T.answer("go") T.wait(300)
  T.ok("treated: only the treatment is paid", case() == nil and vh.cash() == 2000 - 180, vh.cash())
  T.ok("and you are still in the hall", H.within ~= nil and H.doctor() ~= nil)
  w.life[me], w.people = 120, {OWN, TWO, ONE} for _, e in ipairs(w.people) do w.at[e] = {x = HALL.x + 4, y = HALL.y - 6, z = 7.5} end
  T.need("visit")(T.need("visitHere")(T.need("BY").city))
  T.ok("whoever is there counts", panel("3 people are here before you") and option("wait").text:find("60 minutes", 1, true) ~= nil, T.panel() and T.panel().text)
  T.mark() T.answer("now") panel("Let me see what it is") T.answer(nil, "closed") T.wait(300)
  T.ok("seen at once: $80, on the bill", case() == nil and vh.cash() == 2000 - 180 - 80, vh.cash())
  w.life[me] = 60 T.need("visit")(T.need("visitHere")(T.need("BY").city))
  T.ok("badly hurt: you go first, free", panel("You go first"), T.panel() and T.panel().text)
  T.answer(nil, "closed") T.wait(300)
  w.people, w.clock, w.life[me] = {}, 60, 120 T.need("visit")(T.need("visitHere")(T.need("BY").city))
  T.ok("at night with nobody there: no waiting", panel("Good that you are here"), T.panel() and T.panel().text)
  T.wait(200) w.at[me] = {x = HALL.x + 24, y = HALL.y, z = 7.5} soon(3000, function() return case() == nil end) T.wait(60)
  T.ok("you walk away from the question: it closes", case() == nil and T.panel() == nil or T.panel().kind == "prompt", state())
end)
-- The long way through the hospital (way.lua). dice: what the next rolls are; the last one stays.
local function dice(...) local list = {...} T.set("roll", function() return #list > 1 and table.remove(list, 1) or list[1] end, "=way") end
local function wayWorld(life, ...)
  world({way = true}) w.life[me], w.at[me] = life, {x = CITY.x + 6, y = CITY.y - 8, z = 5} dice(...)
  local W = T.need("more").way
  T.need("whose").set("relapse", nil) T.set("who", nil, "=way") T.set("television", nil, "=way") T.set("woundKind", nil) T.set("drankAt", nil, "=doctor")
  T.later(function() T.need("whose").set("relapse", nil) end)
  T.need("visit")(T.need("visitHere")(T.need("BY").city)) panel("Let me see")
  return W, case()
end
long("the long way: what the examination finds, and an operation", function()
  local real = T.need("roll", "=way") T.later(function() T.set("roll", real, "=way") end)
  local W, c = wayWorld(120, 0.9)
  T.answer("xray") T.ok("nothing hidden: as before", panel("The X-ray shows nothing else") and c.v.hidden == false and option("full") ~= nil and option("op") == nil, T.panel() and T.panel().text)
  T.answer(nil, "closed") T.wait(300)

  world() W, c = wayWorld(120, 0.0, 0.9, 0.0) T.set("woundKind", "shot") c.v.hidden = "piece"
  T.answer("look") T.ok("a look, and something does not fit: a picture is offered", panel("I would like a picture") and option("picture") ~= nil and option("picture").right == "$190", T.panel() and T.panel().text)
  T.answer("picture") T.ok("the picture finds it: only an operation helps", panel("still a splinter") and option("op") ~= nil and option("full") == nil and option("night") == nil and option("picture") == nil, T.panel() and T.panel().text)
  T.answer("op") T.ok("the risk is said before your yes", panel("One in ten has a fever"), T.panel() and T.panel().text)
  T.answer("no") T.ok("time to think: nothing done, nothing on the bill for it", panel("still a splinter") and #c.items == 2, #c.items)
  T.answer("tell") panel("how it happened") T.answer("shot") panel("out for a moment") T.answer("no") panel("Did you drink") T.answer("no") panel("still a splinter")
  T.answer("op") T.ok("the truth makes it safer", panel("One in twenty-five"), T.panel() and T.panel().text)
  T.mark() dice(0.5) T.answer("yes")
  T.ok("afterwards a night on the ward, and something happens there", T.till(9000, function() local p = T.panel() return p and p.name ~= nil and c.v.ward ~= nil end) and c.v.op == true and w.life[me] == 180, T.panel() and T.panel().name)
  T.answer("no") T.ok("a second thing", T.till(9000, function() return c.v.ward and #c.v.ward.list == 0 and T.panel() ~= nil end))
  T.answer("yes") T.ok("then the morning", panel("anything else", 9000) and w.life[me] == 200 and T.sent("slept") == 1 and c.v.care == "night", w.life[me])
  local list = states() T.answer("go") T.wait(300)
  T.ok("$60, $190 and $900: no more than a night costs", vh.cash() == 2000 - 60 - 190 - 900, vh.cash())
  T.ok("Injuries hears that everything is done", list[1] and list[1].state == "treated" and list[1].care == "night")
  T.ok("and nothing comes back", T.need("whose").get("relapse") == nil)
end)
long("the long way: against advice, and what comes of it", function()
  local real = T.need("roll", "=way") T.later(function() T.set("roll", real, "=way") end)
  local W, c = wayWorld(120, 0.0) c.v.hidden = "inside"
  T.answer("xray") panel("bleeding inside") T.answer("dress")
  T.ok("only a dressing: the doctor advises against it", panel("I advise against it") and option("sign") ~= nil, T.panel() and T.panel().text)
  T.answer("stay") T.ok("you stay: the question again", panel("bleeding inside"))
  T.answer("dress") panel("I advise against it") T.answer("sign") panel("anything else") T.mark() T.answer("go") T.wait(300)
  T.ok("you leave against advice, and it is said", T.told("against the doctor's advice"), T.notices())
  local r = T.need("whose").get("relapse")
  T.ok("hours later it comes back", r and r.why == "inside" and r.at - T.need("S").minute() >= 470, r and r.at)
  local S = T.need("S") local minute = S.minute T.later(function() S.minute = minute end) w.life[me], w.mission = 160, true S.minute = function() return r.at + 5 end T.mark() W.tick(me) T.ok("not in a mission", w.life[me] == 160, w.life[me]) w.mission = nil
  W.tick(me) T.ok("it is said, and begins slowly", T.told("It bleeds inside") and w.life[me] == 158, w.life[me])
  for _ = 1, 60 do W.tick(me) end
  T.ok("a quarter of your health, then it stops", w.life[me] == 110 and T.need("whose").get("relapse").done == true, w.life[me])
  local desk = W.desk({hurt = 10}, 2, 0)
  T.ok("the desk takes you sooner", desk.minutes == 30 and not desk.late, desk.minutes)
  T.need("visit")(T.need("visitHere")(T.need("BY").city)) panel("Let me see") T.answer("look")
  T.ok("the doctor remembers", panel("There you are again") and option("op") ~= nil, T.panel() and T.panel().text)
  T.answer(nil, "closed") T.wait(200)
  S.minute = function() return r.at - 3000 end W.tick(me) T.ok("an older save: it never happened", T.need("whose").get("relapse") == nil)
end)
long("the long way: the desk, the night, who comes to see you", function()
  local real = T.need("roll", "=way") T.later(function() T.set("roll", real, "=way") end)
  local W, c = wayWorld(170, 0.9)
  T.ok("badly hurt: at once", W.desk({hurt = 70}, 3, 0).first and W.desk({hurt = 10}, 3, 2).first)
  T.ok("the middle: fifteen minutes for each before you", W.desk({hurt = 40}, 2, 0).minutes == 30 and W.desk({hurt = 40}, 2, 0).text:find("should not wait long", 1, true) ~= nil)
  T.ok("little: thirty", W.desk({hurt = 10}, 2, 0).minutes == 60 and W.desk({hurt = 10}, 9, 0).minutes == 120)
  T.need("closePanels")(c) c.v.turn, c.v.late = "wait", true dice(0.1) T.mark() T.need("visit")(c)
  T.ok("somebody worse comes in: may they go first?", panel("May they go first?"), T.panel() and T.panel().text)
  local clock = w.clock T.answer("yes") T.ok("they may: 25 minutes more, and it is remembered", panel("Let me see what it is") and w.clock == clock + 25 and T.sent("deed") == 1, w.clock - clock)
  T.set("helped", {{key = 1, name = "Robin", id = "city", day = T.need("S").day() - 6}})
  c.v.hidden = false T.answer("look") panel("without an X-ray") dice(0.0, 0.9) T.mark() T.answer("night")
  T.ok("somebody you once brought sits by your bed", T.till(9000, function() return T.panel() ~= nil and T.panel().name == "Robin" end), T.panel() and T.panel().text)
  T.answer(nil, "timeout") T.ok("no answer is fine too", T.till(9000, function() return c.v.ward and #c.v.ward.list == 0 and T.panel() ~= nil and T.panel().name ~= "Robin" end), T.panel() and T.panel().name)
  T.need("closePanels")(c) dice(0.0) T.need("visit")(c, "leave") T.wait(200)
  local r = T.need("whose").get("relapse")
  T.ok("you leave in the middle of the night: treated, but it has a price", case() == nil and w.life[me] >= 170 and r ~= nil and r.why == "wound", r and r.why)
  T.need("whose").set("relapse", nil)
  T.emit("news", {text = "The bridge is closed until Friday"}) T.wait(40)
  local ev = T.need("EVENTS", "=way") T.ok("the television says what the paper says", ev.news().text == "The bridge is closed until Friday")
end)
long("what comes after: a note, tablets, the check-up", function()
  world({after = true}) w.life[me], w.at[me] = 120, {x = CITY.x + 6, y = CITY.y - 8, z = 5}
  local A, S, whose = T.need("more").after, T.need("S"), T.need("whose")
  whose.set("after", nil) T.set("who", nil, "=after") T.set("drankAt", nil, "=doctor")
  T.later(function() whose.set("after", nil) T.set("who", nil, "=after") end)
  local real, now = S.minute, S.minute() T.later(function() S.minute = real end) S.minute = function() return now end
  T.need("visit")(T.need("visitHere")(T.need("BY").city)) panel("Let me see") local c = case()
  c.v.exam, c.v.care = "look", "full" T.need("closePanels")(c) T.mark() T.need("visit")(c)
  T.ok("a sick note is there, and free", panel("anything else") and option("note") ~= nil and option("note").right == "free")
  T.answer("note") T.wait(60) local k, v = T.sent("sick_note")
  T.ok("two days after a full treatment, Work hears of it", k == 1 and v.till - v.day == 1 and T.told("2 days, today included"), T.notices())
  T.ok("and you may ask for more", panel("anything else") and option("note") == nil and option("medicine") ~= nil)
  T.answer("medicine") panel("anything else") T.answer("check") T.wait(300)
  T.ok("nothing left to ask for: goodbye", case() == nil and T.get("checkup") ~= nil and vh.cash() == 2000 - 35, state() .. " $" .. vh.cash())
  local d = A.now().plan
  T.ok("four tablets", d and d.left == 4 and d.next == now + 720)
  T.mark() T.emit("docs_ask") T.wait(50) local _, papers = T.sent("docs")
  T.ok("both are in the documents, behind the letter", #papers.list == 3 and papers.list[1].id == "letter" and papers.list[2].id == "note", #papers.list)
  now = d.next w.mission = true A.tick(me) T.ok("not in a mission", T.get("panel", "=after") == nil) w.mission = nil
  A.tick(me) T.ok("the first one is due", T.panel() and T.panel().text:find("number 1 of 4", 1, true) ~= nil, T.panel() and T.panel().text)
  w.life[me] = 100 T.answer("yes") T.ok("taken: it helps a little", d.taken == 1 and d.left == 3 and w.life[me] == 110, w.life[me])
  now = d.next A.tick(me) T.answer("no") now = now + 180 A.tick(me) T.ok("later: once more", T.panel() ~= nil and d.late == true) T.answer("no")
  T.ok("and then it counts as missed", d.missed == 1 and d.left == 2)
  now = d.next + 1441 A.tick(me) T.ok("a day gone: missed as well", d.missed == 2 and d.left == 1, d.missed) A.stop()
  T.mark() T.need("lookAfter")(T.need("BY").city)
  T.ok("the check-up asks for them", panel("did you take the tablets"), T.panel() and T.panel().text)
  T.answer("yes") T.ok("a lie: the blood says something else, and a new box", T.told("your blood says something else") and A.now().plan.left == 4 and w.life[me] == 170, w.life[me])
  A.now().plan.taken, A.now().plan.left = 4, 0 T.mark() T.need("lookAfter")(T.need("BY").city) panel("did you take the tablets") T.answer("yes")
  T.ok("kept to it: full health, and Injuries may know", w.life[me] == 200 and A.now().plan == nil and select(2, T.sent("medicine_plan")).done == true)
end)
long("what comes after: the cast, and your blood", function()
  world({after = true}) w.life[me], w.at[me] = 200, {x = CITY.x + 6, y = CITY.y - 8, z = 5}
  local A, S, whose = T.need("more").after, T.need("S"), T.need("whose")
  whose.set("after", nil) T.set("who", nil, "=after") T.set("drankAt", nil, "=doctor") T.set("ranFor", 0, "=after")
  T.later(function() whose.set("after", nil) T.set("who", nil, "=after") end)
  local real, today = S.day, S.day() T.later(function() S.day = real end) S.day = function() return today end
  local city = T.need("BY").city
  local function row(id) local list = {} A.door(city, list) for _, o in ipairs(list) do if o.id == id then return o end end end
  A.cast("Vice City Hospital") T.ok("three days, and no blood from you meanwhile", A.now().cast.till == today + 3 and row("cast") == nil and row("blood").why == "Not while you are being treated", row("blood").why)
  w.runs = true T.mark()
  for _ = 1, 6 do A.tick(me) end T.ok("running on it is noticed", A.now().cast.strain == 1 and T.told("do not run on that cast"), T.notices())
  w.runs = nil A.now().cast.strain = 3 today = today + 3
  T.ok("then it can come off", row("cast") ~= nil) A.chose(city, "cast")
  T.ok("you ran too much: two days more", A.now().cast and A.now().cast.till == today + 2)
  today = today + 2 w.life[me] = 150 A.chose(city, "cast") T.ok("off: full health", A.now().cast == nil and w.life[me] == 200, w.life[me])
  T.ok("healthy and sober: you may give blood", row("blood") and row("blood").why == nil, row("blood") and row("blood").why)
  T.emit("fed", {alcohol = 0.2}) T.wait(40) T.ok("not after a drink", row("blood").why == "Not after a drink") T.set("drankAt", nil, "=doctor")
  T.mark() local clock = w.clock A.chose(city, "blood") panel("Have you eaten today") T.answer("yes")
  T.ok("forty minutes, a tenth of your health", T.till(5000, function() return A.now().blood ~= nil end) and w.life[me] == 180 and w.clock == clock + 40 and T.sent("deed") == 1, w.life[me])
  T.ok("the others hear that this was no hit", T.sent("health_taken") == 1 and select(2, T.sent("health_taken")).by == 20, T.sent("health_taken"))
  T.ok("not again for five days", row("blood").why == "Not before 5 more days", row("blood").why)
  T.mark() today, w.clock = today + 2, 660 A.tick(me) A.tick(me) T.wait(40) T.ok("a letter: it was used", T.sent("mail") == 1 and select(2, T.sent("mail")).text:find("was used", 1, true) ~= nil)
  today = today - 9 T.ok("an older save: none of it happened", A.now().blood == nil)
end)
long("at a scene of the city: they wait until it is safe, and see to the next one", function()
  local scene = T.need("more").scene
  world() scene.forget() T.later(scene.forget)
  local TWO_HURT = 900011
  w.at[TWO_HURT], w.life[TWO_HURT], w.life[PAT] = {x = -1041.0, y = -604.0, z = 5.0}, 140, 130 w.people = {PAT, TWO_HURT} w.down[PAT] = true
  local list, said = states()
  local function tellScene(state, hurt) T.emit("incident_state", {id = "city:1", kind = "violence", at = w.at[PAT], state = state, hurt = hurt, danger = state == "open"}) T.wait(30) end
  tellScene("open", 2) T.emit("aid", {from = "injuries", who = tostring(PAT)})
  T.emit("hospital_ask", {id = "city:a", from = "city-services", who = "person", ped = tostring(PAT), ours = true, hurt = 60, at = w.at[PAT], incident = "city:1"})
  T.ok("not safe: out, and waiting beside the ambulance", T.till(9000, function() return unit() and unit().state == "holding" end) and T.till(1500, function() return said():find("waiting", 1, true) ~= nil end), said())
  local kneels = w.kneels T.wait(700) T.ok("nobody goes there, and the line says why", w.kneels == kneels and state() == "coming" and (T.task("hospital") or ""):find("until it is safe", 1, true) ~= nil, tostring(T.task("hospital")))
  local crew = unit() T.mark() tellScene("safe", 2)
  T.ok("safe: now they go", T.till(6000, function() return state() == "care" and said():find("loading", 1, true) ~= nil end) and said() == "coming waiting coming loading", said())
  T.ok("you had bandaged them before: they say so, and it is less bad", T.told("Medic: ") and case().hurt == 35, case() and case().hurt)
  T.ok("dressed where they are, no ride", T.till(6000, function() return case() == nil and said():find("treated over", 1, true) ~= nil end) and said():find("treated over", 1, true) ~= nil and w.life[PAT] == 200, said())
  T.ok("the medics stay for the next one", crew.state == "working" and w.released[CAR] == nil, crew.state)
  T.emit("hospital_ask", {id = "city:b", from = "city-services", who = "person", ped = tostring(TWO_HURT), ours = true, hurt = 30, at = w.at[TWO_HURT], incident = "city:1"}) T.wait(60)
  T.ok("the same crew", unit() == crew and T.need("crews").busy(), state())
  tellScene("clear", 0)
  T.ok("looked after as well, then they leave", T.till(9000, function() return case() == nil and crew.state ~= "working" and crew.state ~= "walking" end) and w.life[TWO_HURT] == 200, crew.state)
end)
long("the ambulance and the short way end in the hall", function()
  local H = hallWorld({real = false}) local list, said = states()
  T.press("Call an ambulance") panel("Shall somebody else bring you", 9000) T.answer("go")
  T.ok("the short way: in the hall, and the doctor asks", panel("You go first", 30000) and H.within and H.within.h.id == "city" and H.doctor() ~= nil, state())
  T.ok("bright, free, and nobody stands outside as well", soon(3000, function() return w.dark == 0 and T.get("outside") == nil end) and w.held == false)
  T.ok("arrived is told once", said() == "coming arrived", said())
  T.answer(nil, "closed") T.wait(800)
  T.ok("the way is paid once, and there is a prompt to leave", vh.cash() == 1870 and H.within.prompt ~= nil, vh.cash())
  H = hallWorld() w.peds = {DRIVER, ONE, TWO, DOC} toChoice() T.answer("ride")
  T.ok("by ambulance: in the hall, too", panel("Let me see what it is", 45000) or panel("before you", 1000), state())
  T.ok("with the doctor, out of the ambulance", H.within ~= nil and H.doctor() ~= nil and H.doctor().ped == DOC and w.inside[me] == nil and w.released[CAR] ~= nil)
  H = hallWorld({real = false}) w.rooms = nil
  T.press("Call an ambulance") panel("Shall somebody else bring you", 9000) T.answer("go")
  T.ok("no floor in there: the doctor outside, as ever", panel("Let me see what it is", 60000) and H.within == nil and atHospital(), state())
  T.ok("bright, free, no room kept, and not tried again", T.till(3000, function() return w.dark == 0 end) and w.held == false and next(w.pins) == nil and H.why(T.need("BY").city) ~= nil)
  H = hallWorld({real = false}) w.rooms = function(p, e) return e == me and T.need("S").far(p, HALL) < 25 end
  T.press("Call an ambulance") panel("Shall somebody else bring you", 9000) T.answer("go")
  T.ok("nobody of ours holds in there: the doctor outside", panel("Let me see what it is", 60000) and H.within == nil and atHospital() and next(w.pins) == nil, state())
  H = hallWorld({real = false}) list, said = states()
  T.emit("hospital_ask", {id = "bleeding-out:9", from = "bleeding-out", who = "player", hurt = 95, lying = true})
  T.till(9000, function() return said():find("dark", 1, true) ~= nil end) T.emit("hospital_stop", {id = "bleeding-out:9"})
  T.ok("lying on the ground: into the hall without a question, and nobody can call it off half way", panel("You go first", 30000) and H.within ~= nil and said() == "coming dark arrived", said())
end)
long("whoever you bring comes into the hall with you", function()
  local function bring(accident)
    local H = hallWorld() w.people, w.life[PAT] = {PAT}, 60 w.peds = {DOC}
    T.press("Help somebody hurt near me") T.wait(100) T.answer("car") till("car") T.wait(300)
    case().accident = accident
    w.inside[me], w.at[OWN], w.speed[OWN] = OWN, {x = CITY.x + 12, y = CITY.y - 8, z = 5}, 0.0
    w.at[me], w.at[PAT] = {x = CITY.x + 12, y = CITY.y - 8, z = 5}, {x = CITY.x + 13, y = CITY.y - 8, z = 5}
    T.till(6000, function() return state() ~= "car" end) w.inside[me] = nil
    return H, T.till(30000, function() return T.panel() ~= nil and T.panel().text:find("We take it from here", 1, true) ~= nil end)
  end
  local H, asked = bring()
  T.ok("you, the doctor and they are in the hall", asked and H.within ~= nil and T.need("S").far(w.at[PAT], w.at[me]) < 16 and T.need("S").far(w.at[PAT], HALL) < 25, state() .. ", " .. string.format("%.0f", w.at[PAT].x)) T.shot("handover")
  T.answer("found") T.wait(200)
  T.ok("in good hands, and it is over", case() == nil and T.told("in good hands") and w.dark == 0 and #T.get("helped") == 1, T.notices())
  T.ok("they stay there as long as you do", next(T.need("handed")) ~= nil)
  H.out() T.ok("and get their own life back when you are gone", T.till(15000, function() return next(T.need("handed")) == nil end))
  H, asked = bring(true) T.ok("it was your accident: you can say so", asked and option("mine") ~= nil) T.mark() T.answer("mine") T.wait(100) T.ok("that takes a weight off you", select(2, T.sent("calm")).by == 0.15 and case() == nil)
end)
long("somebody who could not be saved", function()
  world() w.people, w.life[PAT] = {PAT}, 60
  local B, S = T.need("beyond"), T.need("S") B.list = {}
  local host, hour, day = {S.day, S.hour}, 15, 100 S.day, S.hour = function() return day end, function() return hour end T.later(function() S.day, S.hour = host[1], host[2] B.list = {} vh.store.set("lost", {}) end)
  T.press("Help somebody hurt near me") T.wait(100) T.answer("call") till("coming") w.life[PAT], w.dead = 0, w.dead T.need("beyond").note(case()) T.wait(100)
  T.ok("you hear it, and the city does", case() == nil and T.told("beyond help") and #B.list == 1 and T.sent("news") == 1, T.notices())
  T.mark() B.write() day, hour = 101, 8 B.write() T.wait(50) T.ok("no letter in the night", T.sent("mail") == 0)
  hour = 11 B.write() B.write() T.wait(50) local k, m = T.sent("mail")
  T.ok("the next day one letter, with two answers", k == 1 and m.id == "lost:1" and #m.replies == 2 and m.text:find("They were not alone", 1, true) ~= nil and m.sender == B.list[1].place, m and m.text)
  T.purse(1000) T.mark() T.emit("mail_reply", {from = "hospital", id = "lost:1", reply = "flowers"}) T.emit("mail_reply", {from = "hospital", id = "lost:1", reply = "flowers"}) T.wait(50)
  T.ok("flowers cost their price, once", vh.cash() == 920 and select(2, T.sent("calm")).by == 0.15 and T.sent("deed") == 1, vh.cash())
end)
long("somebody hurt is not there any more", function()
  world() w.people, w.life[PAT] = {PAT}, 60 local B = T.need("beyond") B.list = {}
  T.press("Help somebody hurt near me") T.wait(100) T.answer("call") till("coming") T.mark() w.vanished, w.people = PAT, {}
  T.ok("the ambulance turns back, nobody is mourned", T.till(3000, function() return case() == nil end) and #B.list == 0 and T.sent("news") == 0 and not T.told("beyond help"), T.notices()) w.vanished = nil
end)
long("never in a doorway, never on top of somebody", function()
  local H, S = hallWorld(nil, entranceOf("city")) local spots = H.I.houses.hospital.spots
  w.doors = {} for i, s in ipairs(spots) do w.doors[i] = {x = s.x + (i % 2 == 0 and 1.0 or 1.6), y = s.y, z = s.z, far = 1} end
  w.people, w.at[PAT] = {PAT}, {x = spots[2].x, y = spots[2].y, z = 7.5} w.peds = {DOC}
  T.need("goIn")(T.need("BY").city) inHall()
  local p, gap, door = H.doctor() and w.at[DOC], 99, 99
  for _, d in ipairs(w.doors) do door = math.min(door, S.far(d, p or d)) end
  gap = p and math.min(S.far(p, w.at[PAT]), S.far(p, w.at[me])) or 0
  T.ok("the doctor keeps clear of the doors", door >= 1.5, string.format("%.2f m", door))
  T.ok("and of everybody there", gap >= 1.3, string.format("%.2f m", gap))
  H, S = hallWorld(nil, entranceOf("city")) w.people, w.at[PAT] = {PAT}, {x = HALL.x, y = HALL.y, z = 7.5} w.peds = {DOC}
  T.need("goIn")(T.need("BY").city) inHall()
  T.ok("somebody stands where you would: another place for you", S.far(w.at[me], w.at[PAT]) >= 0.9, string.format("%.2f m", S.far(w.at[me], w.at[PAT])))
end)
long("stars: ours go, yours stay", function()
  local function go(set) local H = hallWorld(nil, entranceOf("city")) set(H) T.need("goIn")(T.need("BY").city) T.till(20000, function() return H.within ~= nil and not H.going() end) return H end
  go(function() w.onMove = function(k) if k == 2 then w.stars = 2 end end end)
  T.ok("stars that came with the move go again", w.cleared == true and w.stars == 0, w.stars)
  go(function() w.onMove = function(k) if k == 2 then w.stars = 2 T.need("hall") T.set("troubleAt", vh.ticks() + 1, "=hall") end end end)
  T.ok("a crime was reported on the way: they stay", w.cleared == nil and w.stars == 2, w.stars)
  hallWorld(nil, entranceOf("city")) w.shoots = true T.wait(400) w.shoots = false T.wait(300) T.need("goIn")(T.need("BY").city) T.wait(300)
  T.ok("a shot a moment ago: you are not moved, and hear why", not T.need("hall").going() and T.told("somebody may be after you"), T.notices())
  hallWorld(nil, entranceOf("city")) T.emit("offence", {what = "speeding", grade = 1}) T.wait(60)
  T.ok("a ticket does not count", T.need("hall").why(T.need("BY").city) == nil, T.need("hall").why(T.need("BY").city))
  T.emit("offence", {what = "robbery", grade = 3}) T.wait(60)
  T.ok("a robbery does", T.need("hall").why(T.need("BY").city) ~= nil)
end)
long("simply walking in", function()
  local H = hallWorld(nil, {x = HALL.x + 32, y = HALL.y, z = 7.5}) w.peds = {DOC, PAT}
  local moves = w.moves
  T.ok("the doctor is there before you come in", T.till(9000, function() return H.doctor() ~= nil end) and H.within == nil)
  w.at[me] = {x = HALL.x + 5, y = HALL.y, z = 7.5} soon(3000, function() return H.within ~= nil end) T.wait(300)
  T.ok("you are in: nobody moved you, no dark picture", H.within ~= nil and w.moves == moves and w.dark == 0 and H.within.moved ~= true)
  T.ok("no prompt to leave: the doors are open", H.within.prompt == nil)
  T.mark() T.need("door")(T.need("BY").city) T.wait(100) T.answer("doctor")
  T.ok("the doctor inside treats you", panel("Let me see"), state())
  T.answer(nil, "closed") T.wait(200)
  w.at[me] = {x = HALL.x + 70, y = HALL.y, z = 5.0} soon(2000, function() return H.within.lostAt ~= nil end) T.wait(1300)
  T.ok("a moment without a room is not the way out", H.within ~= nil) H.within.lostAt = H.within.lostAt - 3000      -- most of the four seconds made short
  soon(9000, function() return H.within == nil and H.staff == nil end)
  T.ok("out by yourself: the doctor goes, the room is given back", H.within == nil and H.staff == nil and next(w.pins) == nil and w.moves == moves)
  H = hallWorld() T.fakeVh("world_to_screen", function() return .5, .5 end) w.at[me] = {x = HALL.x + 2, y = HALL.y - 3, z = 7.5} T.wait(1000)
  T.ok("nobody comes out of nothing before your eyes", H.staff == nil and w.at[DOC] == nil)
  w.blind = true
  T.ok("behind a wall they may", T.till(9000, function() return H.doctor() ~= nil end)) T.fakeVh("world_to_screen", function() return nil end)
  H = hallWorld(nil, {x = VITUS.x + 5, y = VITUS.y, z = 4.1}) soon(3000, function() return H.within ~= nil end)
  T.ok("found in the locked hall, after a load: a way out", H.within ~= nil and H.within.moved == true and T.till(3000, function() return H.within.prompt ~= nil end))
end)
long("visits in the hall", function()
  local BY, S = T.need("BY"), T.need("S")
  T.keep(T.need("crewSeen"))
  local H = hallWorld(nil, entranceOf("city"))
  T.set("helped", {{key = "0x1", name = "Robin", id = "city", day = S.day(), accident = true}}) w.peds = {DOC, PAT}
  T.need("goIn")(BY.city) inHall()
  T.ok("somebody hurt through you waits in the hall", H.patient() ~= nil and H.patient().name == "Robin" and T.need("S").far(w.at[PAT], w.at[DOC]) >= 1.3)
  T.mark() T.need("seeVisitor")(BY.city, T.get("helped")[1]) T.wait(100)
  T.ok("they know who you are", T.panel() and T.panel().text:find("the accident", 1, true) ~= nil and option("pay").right == "$150", T.panel() and T.panel().text)
  T.answer("pay") T.wait(100)
  local k, d = T.sent("deed")
  T.ok("you pay for their stay: once, and it is noticed", k == 1 and d.what == "made good" and d.points == 3 and vh.cash() == 1850 and T.get("helped")[1].seen == true, vh.cash())
  T.need("seeVisitor")(BY.city, T.get("helped")[1]) T.wait(100)
  T.ok("not twice", T.told("need their rest") and vh.cash() == 1850)
  H = hallWorld(nil, entranceOf("vitus")) w.peds = {DOC, PAT} T.set("crewSeen", {})
  T.emit("crew_list", {members = {{name = "Milo", model = "77", away = true}, {name = "Ada", model = "78", away = false}}}) T.wait(60)
  T.need("goIn")(BY.vitus) inHall()
  T.ok("somebody of your crew lies here", H.patient() ~= nil and H.patient().name == "Milo", H.patient() and H.patient().name)
  T.till(3000, function() return H.within.prompt ~= nil end)
  T.need("door")(BY.vitus) T.wait(100) T.ok("the doctor lets you in to them, too", option("visit") and option("visit").text == "Visit Milo") T.mark() T.answer("visit") T.till(2000, function() return option("place") ~= nil end) T.answer("place") T.wait(100)
  T.ok("a visit among friends: it calms, no deed", T.sent("calm") == 1 and T.sent("deed") == 0 and T.need("visitor")(BY.vitus, true) == nil)
  T.ok("the entrance outside does not know of the crew", T.need("visitor")(BY.vitus) == nil)
  T.emit("crew_list", {members = {}}) T.wait(60)
  world() w.people = {PAT} T.emit("service_ask", {id = "ct", from = "City traffic", kind = "ambulance", at = w.at[PAT]}) T.wait(60)
  T.ok("an accident, handed on by City services", T.need("byAccident")({who = "person", from = "city-services", ped = PAT}) == true and T.need("byAccident")({who = "person", from = "street-life", ped = PAT}) == nil)
end)
long("the hall: a load, a death, a mission, the part goes off", function()
  local H = hallWorld(nil, entranceOf("vitus"))
  T.need("goIn")(T.need("BY").vitus) T.till(9000, function() return H.going() end) T.wait(120)
  w.at[me] = {x = -1046.0, y = -600.0, z = 5.0} local p = w.moves T.emit("player_spawned") T.wait(700)
  T.ok("a load on the way: nobody is moved any more, nobody held", w.moves == p and w.held == false and not H.going() and next(w.pins) == nil and T.till(3000, function() return w.dark == 0 end), string.format("%d of %d, held %s, room %s", w.moves, p, tostring(w.held), tostring(next(w.pins))))
  H = hallWorld(nil, entranceOf("vitus")) T.need("goIn")(T.need("BY").vitus) T.till(9000, function() return H.going() end) T.wait(120) H.stop()
  T.ok("the part goes off on the way: back at the entrance, not held", T.need("S").far(w.at[me], entranceOf("vitus")) < 3 and w.held == false and next(w.pins) == nil, w.at[me].x)
  H = hallWorld(nil, entranceOf("vitus")) T.need("goIn")(T.need("BY").vitus) inHall() H.stop()
  T.ok("the part goes off while you are in: you stand outside", T.need("S").far(w.at[me], entranceOf("vitus")) < 6 and H.within == nil and w.released[DOC] and next(w.pins) == nil, w.at[me].x)
  H = hallWorld(nil, entranceOf("vitus")) T.need("goIn")(T.need("BY").vitus) inHall() p = w.moves T.need("ended")("load")
  T.ok("it goes off because another save was loaded: nobody moves you", w.moves == p and H.within == nil and w.held == false and next(w.pins) == nil, w.moves - p)
  H = hallWorld(nil, entranceOf("vitus")) T.need("goIn")(T.need("BY").vitus) inHall() p = w.moves T.emit("player_died") T.wait(100)
  T.ok("you die in there: nobody moves you, the room is given back", w.moves == p and H.within == nil and next(w.pins) == nil) T.set("died", nil)
  H = hallWorld(nil, entranceOf("vitus")) T.need("goIn")(T.need("BY").vitus) inHall() p = w.moves w.mission = true T.wait(1300)
  T.ok("a mission: hands off", w.moves == p and H.within == nil and H.staff == nil)
end)

long("after dying", function()
  local spawned, died = T.need("wakeUp"), {x = -1046, y = -500}
  local function wake(set, ms) world({wake = true}) set() vh.after(0, function() spawned(died, "hospital-wake") end) return panel("brought in unconscious", ms or 14000) end
  T.ok("the doctor tells you", wake(function() end), state())
  local k, b = T.sent("hospital_bill")
  T.ok("Hardcore hears of the bill, and you are at the hospital", k == 1 and b.amount == 300 and atHospital(), k)
  T.answer("rest") T.till(9000, function() return case() == nil end) T.wait(300)
  T.ok("$300, and $60 for two hours of rest", vh.cash() == 1640 and w.life[me] == 200, vh.cash())
  T.ok("somebody else sent the bill already: only the check", wake(function() T.emit("hospital_bill", {amount = 0}) end) and T.sent("hospital_bill") == 1, T.sent("hospital_bill"))
  T.answer("up") T.wait(300)
  T.ok("nothing to pay", case() == nil and vh.cash() == 2000, vh.cash())
  T.ok("with Injuries on: brought here by us, and no bill of ours", wake(function() w.injuries = true end) and atHospital() and T.sent("hospital_bill") == 0 and #case().items == 0, T.sent("hospital_bill"))
  T.answer("up") T.wait(300)
  local list, said = states()
  T.ok("not in a mission", not wake(function() w.mission = true end, 3000) and home())
  T.ok("and Injuries hears that it is over", said():find("over", 1, true) ~= nil, said())
  world({wake = true}) list, said = states() T.set("died", {x = -1046, y = -500, session = T.need("session")()}) T.emit("player_spawned") hops()
  T.ok("announced at once, before anybody moves you", list[1] and list[1].state == "waking" and math.abs(list[1].stood.x + 1046) < 5 and math.abs(list[1].stood.y + 600) < 5, said())
  panel("brought in unconscious", 14000) T.answer("up") T.wait(300)
  T.ok("waking, treated, over: all with one id", said() == "waking treated over" and list[1].id == list[3].id, said())
end)

long("you die and load a save instead: nobody takes you to hospital", function()
  for _, order in ipairs({"the load is told first", "the load is told afterwards"}) do
    world({wake = true}) local list, said = states()
    T.emit("player_died") T.wait(200) T.mark()
    if order == "the load is told first" then T.emit("save_loaded") T.wait(60) T.emit("player_spawned") else T.emit("player_spawned") T.emit("save_loaded") end
    T.wait(600)
    T.ok(order .. ": no doctor, no bill, and you are where the save has you", case() == nil and T.panel() == nil and vh.cash() == 2000 and home() and T.sent("hospital_bill") == 0, state() .. ", " .. said())
    T.ok(order .. ": whoever heard that you are brought hears that it is over", said() == "" or said() == "waking over", said())
  end
  -- since 2026-12-26 the menu says why there is a new body: then nobody is told that you are brought at all
  for _, why in ipairs({"load", "switch"}) do
    world({wake = true}) local _, said = states()
    T.emit("player_died") T.wait(200) T.mark() T.emit("player_spawned", {why = why}) T.wait(200)
    T.ok("the menu says it was a " .. why .. ": nobody brings you, and nobody hears of it", case() == nil and T.panel() == nil and vh.cash() == 2000 and home() and T.sent("hospital_bill") == 0 and said() == "", state() .. ", " .. said())
  end
  world({wake = true}) local _, said = states()
  T.emit("player_died") T.wait(200) T.emit("player_spawned", {why = "death"}) T.wait(200)
  T.ok("it says a death: you are brought", said():find("waking", 1, true) == 1, said())
  T.emit("save_loaded") T.wait(100) T.emit("player_died") T.wait(100)
  T.ok("a death after the load counts as always", T.get("died") ~= nil and T.get("died").at > T.get("loadedAt"), tostring(T.get("died") ~= nil))
  world({wake = true}) _, said = states() T.later(function() T.set("modeWas", -99999) end)
  T.emit("mode_on", {from = "test", on = false}) T.wait(60) T.emit("player_died") T.wait(60) T.mark() T.emit("player_spawned", {why = "death"}) T.wait(200)
  T.ok("a death in a mode with rules of its own: nobody brings you, no bill", case() == nil and vh.cash() == 2000 and T.sent("hospital_bill") == 0 and said() == "", state() .. ", " .. said())
  T.set("modeWas", -99999)
  T.set("died", nil)
end)
long("hunted, down and brought in: two officers behind you", function()
  local G = T.need("more").guards
  local wanted = G.wanted G.wanted = function() return w.wants == true end T.later(function() G.wanted = wanted G.stop("the test is over") end)
  local said = {}
  T.fakeVh("emit", function(name, v) if name == "hospital_guard" then said[#said + 1] = v.state if v.state == "out" then w.officer = v.officer T.emit("own_arrest_state", {state = "cuffed"}) end end return vh.emit(name, v) end)
  local H, S = hallWorld({wake = true}) w.wants, w.peds = true, {DOC, ONE, TWO, PAT, DRIVER}
  T.fakeVh("talk", function() return 900009 end)
  T.fakeVh("spawn_ped", function(_, p) local e = table.remove(w.peds, 1) if e then w.at[e] = {x = p.x, y = p.y, z = p.z + 1.0} end return e end)      -- the middle of a standing person is a metre over the floor
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", true)
  local spawned = T.need("wakeUp")
  vh.after(0, function() spawned({x = -1046, y = -500}, "hospital-wake") end)
  T.ok("they stand there when you can see again", T.till(30000, function() return G.state ~= nil end) and #G.men == 2 and S.far(w.at[G.men[1].ped], w.at[me]) < 3, tostring(G.state) .. ", " .. #G.men)
  T.ok("no talk with the doctor: they cuff you", T.till(9000, function() return w.cuffs == true end) and case() == nil, state())
  T.ok("out of the house, one of them beside you, and the arrest is asked for", T.till(30000, function() return w.officer ~= nil end) and H.within == nil and S.far(w.at[me], VITUS) > 25, table.concat(said, " "))
  T.ok("bright again, the cuffs are City services' now", T.till(9000, function() return w.dark == 0 and G.outAt ~= nil end) and w.cuffs == true and G.cuffs == nil)
  T.emit("own_arrest_state", {state = "led"}) T.ok("handed over: he goes", T.till(2000, function() return G.state == nil end) and #G.men == 0)
  T.emit("own_arrest_state", {state = "over"})
  T.set("died", nil)
end)
long("shot down with stars: the ambulance comes all the same", function()
  world() w.stars = 3 w.stuck = true
  T.emit("hospital_ask", {id = "bleeding-out:7", from = "bleeding-out", who = "player", hurt = 95, lying = true}) T.wait(200)
  T.ok("taken on, stars or not", case() ~= nil and case().id == "bleeding-out:7", tostring(case()))
  T.wait(1100) T.ok("and it does not leave because of them", case() ~= nil and state() == "coming", state())
  T.emit("hospital_stop", {id = "bleeding-out:7"}) T.wait(100) w.stars = 0
  local H = T.need("hall") T.set("troubleAt", vh.ticks(), "=hall")
  local inside = T.need("cfg").inside T.need("cfg").inside = true
  T.ok("after a shooting you do not walk in, but you are carried in", H.why(T.need("BY").vitus) == "trouble a moment ago" and H.why(T.need("BY").vitus, true) == nil, tostring((H.why(T.need("BY").vitus, true))))
  T.need("cfg").inside = inside
  T.set("troubleAt", -99999, "=hall")
end)
long("one of the parts brings you, never two", function()
  local H = hallWorld({wake = true}) w.injuries = true
  T.part("injuries")
  local wake, moved, bills = T.need("wakeUp", "=injuries"), 0, 0
  T.set("wakeUp", function() moved = moved + 1 end, "=injuries") T.later(function() T.set("wakeUp", wake, "=injuries") end)
  local id = vh.on("hospital_bill", function() bills = bills + 1 end) T.later(function() vh.off(id) end)
  T.emit("player_died") T.wait(200) T.emit("player_spawned")
  T.ok("both are on: the hospital brings you, into the hall", panel("brought in unconscious", 30000) and H.within ~= nil and moved == 0, moved .. " moves by Injuries")
  T.ok("one bill, that of Injuries", bills == 1 and #case().items == 0, bills)
  T.ok("Injuries knows that somebody looks after you", T.need("cared", "=injuries")() == true)
  T.mark() T.emit("clinic_take", {from = "Ambulance", fee = 100}) T.wait(200)
  local k, d = T.sent("clinic_done")
  T.ok("nobody is taken on from here", moved == 0 and (k == 0 or d.ok == false), k)
  T.answer("up") T.wait(300) T.ok("over: free for everybody", T.need("cared", "=injuries")() == false and case() == nil)
  T.set("died", nil)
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
  T.wait(500)
  T.ok("a moment is not enough for that", state() == "riding", state())
  case().since = case().since - 19000            -- most of the twenty seconds made short
  T.ok("after 20 s you are brought there in the dark", panel("Let me see what it is", 40000) and atHospital(), state())
end)

-- ---------------------------------------------------------------- only the game can answer the rest (without it the same steps run in the pretended world)
local function look(what, detail) if T.rehearsal then T.value(what, detail) else T.look(what, detail) end end      -- pictures there are only in the game
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
local function there() return N("ENTITY::GET_ENTITY_COORDS", real, true) end
local function on(ms) T.wait(T.rehearsal and 50 or ms) return not N("ENTITY::IS_ENTITY_DEAD", real) end
local function ready(name)                       -- where you stood; you are back there when the case is over, whatever happens
  if T.rehearsal then world() end
  if vh.mission() == true or N("PED::GET_VEHICLE_PED_IS_USING", real, false) and N("PED::GET_VEHICLE_PED_IS_USING", real, false) ~= 0 or (N("PLAYER::GET_PLAYER_WANTED_LEVEL", real) or 0) > 0 then
    T.skip(name, "not in a mission, a vehicle or with stars") return
  end
  local start, way, was = there(), N("ENTITY::GET_ENTITY_HEADING", real) or 0, {}
  for k, v in pairs(ON) do was[k] = cfg[k] cfg[k] = v end
  T.later(function()
    for k, v in pairs(was) do cfg[k] = v end
    N("ENTITY::FREEZE_ENTITY_POSITION", real, true)
    T.need("put")(real, {x = start.x, y = start.y, z = start.z}, way) T.need("ground")(real, on)
    N("ENTITY::FREEZE_ENTITY_POSITION", real, false)
    local p = there()
    T.game(name .. ": back where you were", flat(p, start) < 3 and math.abs(p.z - start.z) < 3, string.format("%.1f m away, %.1f m lower", flat(p, start), start.z - p.z))
  end)
  T.later(reset)
  return start
end

-- One story over several parts. What the others keep (friends, diary, paper) is borrowed for it and put back.
local function key(text) for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text and i.on then i.on() T.wait(50) return true end end end
windowCase("the doctor as a window", function()
  if not T.rehearsal then return T.skip("the doctor as a window", "checked without the game") end
  world() T.purse(5000) w.life[me] = 120
  T.need("visit")(T.need("visitHere")(T.need("BY").city)) T.wait(100)
  local page, words = T.screen(T.screen(), "") T.shot("doctor window")
  T.ok("the window comes", page ~= nil and page.person.says:find("Let me see what it is", 1, true) ~= nil and page[1].kind == "bar", words)
  T.ok("what an examination costs", words:find("A quick look, 15 minutes; $" .. T.need("price")("look"), 1, true) ~= nil, words)
  T.ok("nothing on the bill yet", not words:find("The bill so far", 1, true), words)
  key("A quick look, 15 minutes") T.till(6000, function() return T.screen() ~= nil end) page, words = T.screen(T.screen(), "") T.shot("treatment window")
  T.ok("examined, and what it cost", words:find("Examined; a quick look", 1, true) and words:find("The bill so far; examination; $" .. T.need("price")("look"), 1, true), words)
  T.ok("the treatments", words:find("Full treatment, 90 minutes; $" .. T.need("price")("full"), 1, true) ~= nil, words)
  T.screen_close("scene") T.ok("a scene: the window goes, the question stays", T.screen() == nil and T.panel() ~= nil, T.panel() and T.panel().text) T.answer("dress") T.till(6000, function() return T.screen() ~= nil end)
  page, words = T.screen(T.screen(), "") T.ok("and it goes on where it was", words:find("That will heal", 1, true) ~= nil, words)
  key("Leave") T.till(2000, function() return T.screen() ~= nil end) page, words = T.screen(T.screen(), "") T.shot("bill window")
  T.ok("the bill on paper, line by line", page and page.paper and words:find("Examination; $" .. T.need("price")("look"), 1, true) and words:find("Total; $" .. T.need("price")("look") + T.need("price")("dress"), 1, true) and words:find("Paid from your wallet", 1, true), words)
  T.ok("put away", key("Take it with you") and T.screen() == nil)
  T.ok("done: the bill is paid once", T.get("case") == nil and T.purse() == 5000 - T.need("price")("look") - T.need("price")("dress"), "$" .. T.purse())
end)
panelCase("story: a night out, hurt, the ambulance, the bill, who has heard of it, and the next morning", function()
  world()
  for _, id in ipairs({"night-out", "friends", "planner", "news"}) do T.part(id) local v = T.need("_ENV", "=" .. id).vh local was = rawget(v, "mission") v.mission = function() return false end T.later(function() v.mission = was end) end T.wait(60)
  local function borrow(name, from, v) local was = T.get(name, from) T.set(name, v, from) T.later(function() T.set(name, was, from) end) return v end
  local f = {name = "Benny", model = "0x1234", v = 60, since = 1, log = {}}
  borrow("friends", "=friends", {f}) borrow("news", "=friends-talks", nil) T.keep(T.need("st", "=news")) T.need("st", "=news").items = {}
  local PS, hour = T.need("S", "=planner"), 23 local day = PS.day() local was = {day = PS.day, hour = PS.hour, minute = PS.minute}
  PS.day, PS.hour, PS.minute = function() return day end, function() return hour end, function() return day * 1440 + hour * 60 end T.later(function() for k, v in pairs(was) do PS[k] = v end end)
  local diary, dates = T.need("diary", "=planner"), T.need("dates", "=planner") local rec = borrow("rec", "=diary", nil) T.later(function() T.emit("date_drop", {from = "work", id = "story"}) end)
  T.emit("date_add", {from = "work", id = "story", title = "Shift at the harbour", day = day + 1, hour = 6, at = {x = 5000.0, y = 0.0, z = 5.0}}) T.wait(60)
  borrow("night", "=night-out", {state = "way", at = 2, stops = 2, spent = 60, drinks = 2, mood = 70, with = {f}, used = {}, stop = {id = "bar", name = "A bar"}, place = {name = "Bar", x = 9000, y = 9000, z = 5}, from = {x = 0, y = 0, z = 0}, till = vh.ticks() + 900000})
  local list, said = states() T.mark()
  T.emit("hospital_ask", {id = "story", who = "player", ped = tostring(real), hurt = 65, at = w.at[me]}) T.till(9000, function() return option("now") ~= nil end) T.answer("now") T.ok("the doctor sees you", panel("Let me see what it is", 12000), said())
  T.ok("the evening is over, and it says where", T.get("night", "=night-out") == nil)
  T.answer("look") panel("without an X-ray") T.answer("night") panel("anything else") T.answer("go") T.wait(120)
  local bill for _, v in ipairs(list) do if v.state == "treated" then bill = v.cost end end T.ok("a bill, and a night that counts as sleep", (bill or 0) > 0 and T.sent("slept") == 1, "$" .. tostring(bill))
  T.ok("Benny has heard of it", T.get("news", "=friends-talks") == "hospital", tostring(T.get("news", "=friends-talks")))
  w.at[me] = {x = -1046.0, y = -600.0, z = 5.0} T.wait(1100) T.need("K", "=friends").phone(f) T.wait(200) T.ok("and asks at the next call", T.panel() ~= nil and T.panel().text:find("you were in hospital", 1, true) ~= nil, T.panel() and T.panel().text) T.need("K", "=friends").stop()
  local paper = "" for _, it in ipairs(T.need("st", "=news").items) do paper = paper .. " " .. tostring(it.key) end T.ok("the paper has the ambulance", paper:find("ambulance", 1, true) ~= nil, paper)
  day, hour = day + 1, 9 local days = T.keep(T.need("days", "=diary")) local words = ""
  T.till(2600, function() for _, r in ipairs(days) do if r.day == day - 1 then words = table.concat(r.lines, " | ") return true end end end)
  T.ok("the next morning: the shift is missed, and nothing was taken for it", words:find("Missed a date: Shift at the harbour", 1, true) ~= nil, words)
end)
panelCase("a real ambulance", function()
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
  if not T.rehearsal then T.value("the ambulance: metres from you to the road", string.format("%.0f", (function() local r = vh.road_near(there(), 180) return r and flat(r, there()) or -1 end)())) end
  T.till(135000, function()                      -- its own 100 s, and the care
    if not careAt and state() == "care" then careAt = vh.ticks() T.shot("medics") end
    return option("ride") ~= nil or case() == nil or option("go") ~= nil
  end)
  local u = unit()
  if not option("ride") or not u then return T.skip(name, "none got here: " .. T.says("Right now") .. ", " .. T.notices()) end
  T.value("the ambulance: seconds until the medics are with you", ((careAt or vh.ticks()) - t0) / 1000)
  T.value("the ambulance: its model, passenger seats, medics", tostring(u.model) .. ", " .. tostring(u.seats) .. ", " .. #u.crew)
  T.value("the ambulance: metres away it began, its lane led to you (1: straight), times put closer", string.format("%.0f, %.2f, %d", u.last and u.last.away or -1, u.last and u.last.leads or 0, u.moved or 0))
  T.game("a driver, a medic and a seat for you", #u.crew >= 1 and (option("ride").why or "") == "", option("ride").why)
  if T.rehearsal then w.stuck = true end
  local way = (option("ride").why or "") == "" and "ride" or "now"
  T.answer(way)
  if way == "ride" then
    local inAt = vh.ticks()
    local riding = T.till(80000, function() return state() == "riding" or case() == nil end) and state() == "riding"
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

-- The same, but nobody cuts the ride short: does it get to the hospital by itself. Asked where one is about 350 m away.
panelCase("the whole ride to the hospital", function()
  local name = "the whole ride to the hospital"
  if not ready(name) then return end
  if not T.rehearsal then
    T.fake("ENTITY::GET_ENTITY_HEALTH", function(e) return math.floor(vh.native("ENTITY::GET_ENTITY_MAX_HEALTH", e, false) * 0.5) end)
    T.fake("ENTITY::SET_ENTITY_HEALTH", nil)
  end
  T.purse(2000, 0)
  local t0 = vh.ticks()
  T.press("Call an ambulance")
  T.till(120000, function() return option("ride") ~= nil or case() == nil or option("go") ~= nil end)
  if not option("ride") or not unit() then return T.skip(name, "none got here: " .. T.says("Right now") .. ", " .. T.notices()) end
  if (option("ride").why or "") ~= "" then return T.skip(name, "no seat for you: " .. option("ride").why) end
  T.answer("ride")
  -- To the back door, in, and then the medics: 40 s were a blink too few on 2026-12-27 (you sat after 27.5 s, the medics twelve later)
  T.till(80000, function() return state() == "riding" or case() == nil end)
  local c, from, started = case(), there(), vh.ticks()
  if not T.game("you sit in the back and it sets off", c ~= nil and c.state == "riding", T.says("Right now")) or not c then return end
  T.value("the ride: metres to go, seconds since the call", string.format("%.0f, %.0f", c.len, (started - t0) / 1000))
  -- c.state is "there" only when the ambulance came to its kerb by itself: brought there in the dark, it is not
  local most, shot = math.max(60000, 240000 - (started - t0)), false
  local came = T.till(most, function()
    if not shot and vh.ticks() - started > 12000 then shot = true T.shot("on-the-way") end
    return c.state == "there" or c.state == "dark" or case() ~= c
  end) and c.state == "there"
  local took, left = (vh.ticks() - started) / 1000, c.to and flat(there(), c.to) or -1
  T.game("it drives you to the hospital by itself", came, string.format("%.0f s, %.0f m driven, %.0f m to go, %s", took, c.driven or -1, left, tostring(c.state)))
  T.value("the ride: seconds, metres driven, metres as the crow flies", string.format("%.0f, %.0f, %.0f", took, c.driven or -1, flat(from, there())))
  if came then
    T.shot("arrived")
    T.value("arrived: metres from the hospital's place on the map", flat(there(), c.h))
    T.game("you get out, and the doctor asks", panel("Let me see what it is", 25000), T.says("Right now"))
    T.game("on your feet, not in the ambulance any more", (N("PED::GET_VEHICLE_PED_IS_USING", real, false) or 0) == 0 or T.rehearsal ~= nil)
    T.shot("doctor-after-the-ride")
    if T.panel() then T.answer(nil, "closed") T.wait(500) end
  else T.press("Break it off") T.wait(500) end
  T.ok("nothing is left of it", case() == nil and T.task("hospital") == nil, state())
end)

-- Every hospital from close by: is there ground at the entrance we worked out, which doors are near, who stands there; and at the two whose rooms
-- have rooms: do we stand inside, and does the doctor. About two minutes.
panelCase("the bed and the drip", function()
  local S = T.need("S")
  for _, m in ipairs({"prop_am_gurney_01a", "prop_am_stand_iv_01a", "prop_am_wheelchair_folded_01a"}) do T.ok(m .. " is a model of the game", T.rehearsal or S.model(m) ~= nil) end
end)
-- Somebody has forty metres to go and an empty car stands beside them. With which order do they walk? Three people, one after the other.
panelCase("on foot, past an empty car, for real", function()
  if T.rehearsal then return T.skip("on foot, past an empty car", "only in the game") end
  local n, here = vh.native, there()
  local key, look = vh.find_model("sultan"), vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00")
  local way = n("ENTITY::GET_ENTITY_HEADING", real) or 0
  local function ahead(x, y, z) return n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", real, {x = x, y = y, z = z}) end
  local car = key and vh.spawn_vehicle(key, ahead(3.5, 6.0, 0.6), way)
  if not car or not look then return T.skip("on foot, past an empty car", "no car or nobody could be placed") end
  T.later(function() if n("ENTITY::DOES_ENTITY_EXIST", car) then vh.delete(car) end end)
  local goal = ahead(0.0, 42.0, 0.0) goal.z = here.z
  for _, w in ipairs({
    {"any means", function(p) n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, goal, 1.0, nil, false, 0, -1.0) end},
    {"any means, a car only from 9999 m", function(p) n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, goal, 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end},
    {"to a place beside the car", function(p) n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", p, car, {x = -1.6, y = -1.9, z = 0.0}, 1.0, -1, 0.8, true, false, false, false, false) end, true},
  }) do
    local p = vh.spawn_ped(look, ahead(1.0, w[3] and -8.0 or 4.0, 0.5), way)
    if p then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true) T.wait(900)
      local from = n("ENTITY::GET_ENTITY_COORDS", p, true)
      w[2](p)
      local sat = T.till(14000, function() local c = n("PED::GET_VEHICLE_PED_IS_USING", p, false) return c ~= nil and c ~= 0 end)
      local to = n("ENTITY::GET_ENTITY_COORDS", p, true)
      T.value(w[1], string.format("%s, %.1f m in 14 s", sat and "TOOK THE CAR" or "walked", flat(from, to)))
      if w[3] then T.game("to a place beside a car they walk, and take none", not sat and flat(from, to) > 6, string.format("%.1f m", flat(from, to))) end
      vh.delete(p) T.wait(300)
    end
  end
end)
-- Where the camera for the picture of a door stands: nine metres before it and a little to the side, nearer or on the other side when something
-- is in the way. It went 2.4 m up over a vehicle before, and on 2026-12-27, 15:20, stood in the roof over the door (Capri, Dalton Island).
local function camAt(s, ray)
  local a, from = {x = -math.sin(s.h), y = math.cos(s.h)}, {x = s.x, y = s.y, z = s.z + 1.7}
  local first
  for no, w in ipairs({{9, 3.5}, {9, -3.5}, {7.5, 3}, {7.5, -3}, {6, 2.5}, {6, -2.5}, {4.5, 2}, {4.5, -2}}) do
    local at = {x = s.dx + a.x * w[1] - a.y * w[2], y = s.dy + a.y * w[1] + a.x * w[2], z = s.z + 2.3}
    first = first or at
    local on = {x = at.x + (at.x - from.x) * .1, y = at.y + (at.y - from.y) * .1, z = at.z + .1}      -- a little behind it too: not with its back in a wall
    if not ray(from, on) then return at, no end
  end
  return first, 0
end
T.case("the ambulance does not roll", function()
  world() w.stuck = true
  local said, ended = {}, nil
  local log = T.need("log", "=crew") T.set("log", function(f, ...) said[#said + 1] = string.format(f, ...) end, "=crew") T.later(function() T.set("log", log, "=crew") end)
  local function has(text) return table.concat(said, "|"):find(text, 1, true) ~= nil end
  local NEW, made = 900021, 0
  T.fakeVh("spawn_vehicle", function(_, p) made = made + 1 local e = made == 1 and CAR or NEW + made w.at[e] = {x = p.x, y = p.y, z = p.z} return e end)
  local u = T.need("crews").send{name = "Ambulance", cars = {{"ambulance"}}, people = {"s_m_m_paramedic_01"}, goal = function() return w.at[me] end, place = function() return w.at[me] end, work = function() end, ended = function(why) ended = why end}
  T.ok("it stands for five seconds: woken, and told to drive once more", T.till(12000, function() return has("has not moved: woken") end) and (w.drives or 0) == 2 and made == 1, table.concat(said, " | "))
  u.rolls.since = u.rolls.since - 9000            -- the steps after the waking are timed in City services
  T.ok("still nothing: another one, with the same medics in it", T.till(14000, function() return has("does not roll: another") end) and made == 2 and u.car == NEW + 2 and w.released[CAR] == true and w.inside[DRIVER] == u.car and w.inside[ONE] == u.car and ended == nil, table.concat(said, " | "))
  T.need("crews").stop()
end)
T.case("the camera before a door keeps its height", function()
  local s, blocked = {x = 0, y = 2, z = 5, dx = 0, dy = 0, h = 0}, 0
  local function ray() blocked = blocked - 1 return blocked >= 0 and {far = 3} or nil end
  local at, no = camAt(s, ray) T.ok("free: nine metres before the door", no == 1 and at.y == 9 and math.abs(at.x) == 3.5, at.y)
  blocked = 1 local b, two = camAt(s, ray) T.ok("a vehicle there: the other side, no higher", two == 2 and b.x == -at.x and b.z == at.z, b.z)
  blocked = 6 local c = camAt(s, ray) T.ok("both sides full: nearer, no higher", c.y == 4.5 and c.z == at.z, c.y)
  blocked = 99 local d, none = camAt(s, ray) T.ok("no free line at all: the first place", none == 0 and d.y == 9 and d.z == at.z, none)
end)
panelCase("all hospitals from close by", function()
  local name = "all hospitals from close by"
  if not ready(name) then return end
  local put, ground, S, entrance, H = T.need("put"), T.need("ground"), T.need("S"), T.need("entrance"), T.need("hall")
  -- Door and house in one picture.
  local cam
  local function noCam() if cam then N("CAM::RENDER_SCRIPT_CAMS", false, false, 0, true, false, 0) N("CAM::DESTROY_CAM", cam, false) cam = nil end end
  T.later(noCam)
  local function view(s, name)
    if T.rehearsal or not s.dx then return T.shot(name) end
    cam = N("CAM::CREATE_CAMERA", vh.joaat("DEFAULT_SCRIPTED_CAMERA"), false)
    N("CAM::SET_CAM_ACTIVE", cam, true) N("CAM::SET_CAM_FOV", cam, 60.0) N("CAM::RENDER_SCRIPT_CAMS", true, false, 0, true, false, 0)
    local at, no = camAt(s, function(p, q) return vh.ray(p, q, {ignore = real}) end)
    T.value(name .. ": place of the camera", no == 0 and "none with a free line, the first" or no)
    N("CAM::SET_CAM_COORD", cam, at, false)
    N("CAM::POINT_CAM_AT_COORD", cam, {x = s.dx, y = s.dy, z = s.z + 1.7})
    T.wait(600) T.shot(name) noCam()
  end
  if T.rehearsal then w.rooms = function(p) return S.far(p, HALL) < 25 or S.far(p, VITUS) < 25 and p.y < 2090 end w.peds = {DOC, PAT, ONE, TWO} end
  local good, tried = 0, 0
  local function hold(yes) N("ENTITY::FREEZE_ENTITY_POSITION", real, yes) end
  local function doors(p, r)
    local list = vh.has("doors_near") and vh.doors_near(p.x, p.y, p.z, r) or {}
    local text = {}
    for i = 1, math.min(4, #list) do local d = list[i] text[i] = string.format("%.1f %.1f %.1f, %.0f m, %s", d.x, d.y, d.z, d.far or 0, d.locked and "locked" or d.open and "open" or "shut") end
    return #list .. " doors" .. (#text > 0 and ": " .. table.concat(text, "; ") or "")
  end
  -- The car you leave behind: is it still there when you have been kilometres away for two minutes?
  local start, mine, stood = there(), nil, nil
  local key = not T.rehearsal and vh.find_model("sultan")
  if key then
    local x = N("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", real, {x = 3.0, y = 7.0, z = 0.6})
    mine = vh.spawn_vehicle(key, x, N("ENTITY::GET_ENTITY_HEADING", real) or 0)
    if mine then
      T.later(function() T.set("parked", nil) if N("ENTITY::DOES_ENTITY_EXIST", mine) then vh.delete(mine) end end)
      T.wait(2500) stood = N("ENTITY::GET_ENTITY_COORDS", mine, true)
      T.set("parked", nil) T.fake("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return mine end)
      T.need("leaveCar")({from = start, h = T.need("HOSPITALS")[1]})
      T.value("your car is held", T.get("parked") ~= nil)
    end
  end
  for i, h in ipairs(T.need("HOSPITALS")) do
    if T.rehearsal and i > 4 then break end
    tried = tried + 1
    hold(true)
    put(real, {x = h.x, y = h.y, z = h.z + 1.0})
    ground(real, on, 30)
    local s
    local began = vh.ticks()
    for _ = 1, 30 do s = entrance(h, h.z) if s and not s.far then break end T.wait(400) end
    T.value(h.name .. ": the road is known after", s and (vh.ticks() - began) .. " ms" or "never")
    if not s then T.value(h.name, "no road is known within 150 m") look(h.name .. ": no entrance", "no road")
    else
      put(real, {x = s.x, y = s.y, z = s.z + (s.dx and 1.15 or 2.4)}, s.h + math.pi)      -- looking at the building
      ground(real, on, 30)
      hold(false) T.wait(T.rehearsal and 50 or 700)
      if not T.rehearsal and there().z - s.z - 1.0 > 1.0 then      -- on 2026-12-25 he came down on the roof of a passing car
        T.wait(4000) put(real, {x = s.x, y = s.y, z = s.z + 1.2}, s.h + math.pi) T.wait(900)
      end
      local p = there()
      local drop, wet, id = s.z + 1.0 - p.z, N("ENTITY::IS_ENTITY_IN_WATER", real) == true, N("INTERIOR::GET_INTERIOR_FROM_ENTITY", real) or 0
      local stands = drop > -1.5 and drop < 2.5 and not wet
      if stands then good = good + 1 end
      T.value(h.name .. ": entrance", string.format("%.1f %.1f %.1f, %.1f m lower than thought, %s, interior %s, %d people within 40 m", p.x, p.y, p.z, drop, wet and "in the water" or "dry", tostring(id), #vh.nearby_people(40, 48)))
      local k = T.need("kerb")(h, h.z)
      T.value(h.name .. ": the road, for the ambulance", k and string.format("%.1f %.1f %.1f, %.0f m from the entrance", k.x, k.y, k.z, flat(k, s)) or "none known")
      if k then                                  -- the lanes across the road, a metre a sign, from there to the road and on
        local line, d = "", {x = -math.sin(k.h), y = math.cos(k.h)}
        for o = -8, 22 do line = line .. (N("PATHFIND::IS_POINT_ON_ROAD", {x = k.x + d.x * o, y = k.y + d.y * o, z = k.z}, nil) == true and "#" or ".") end
        T.value(h.name .. ": lanes from 8 m behind that place to 22 m before it", line)
      end
      T.value(h.name .. ": doors within 80 m", doors(p, 80))
      if s.dx then T.value(h.name .. ": the game's doors within 4 m of ours", doors({x = s.dx, y = s.dy, z = s.z + 1.0}, 4)) end
      T.game(h.name .. ": you stand at the entrance", stands, string.format("%.1f m lower, %s", drop, wet and "in the water" or "dry"))
      view(s, "entrance-" .. h.id)
      look(h.name .. ": the entrance", "a door in the picture, you stand in front of it, the house belongs to a hospital")
    end
    if H.houses[h.id] or h.id == "capri" or T.rehearsal and h.id == "brooks" then      -- Capri borrows the hall, from nine kilometres away
      local was = cfg.inside cfg.inside = true T.later(function() cfg.inside = was end)
      local done, at, why
      vh.after(0, function() at, why = H.bring(h, real, function(ms) vh.wait(ms) return not N("ENTITY::IS_ENTITY_DEAD", real) end) done = true end)
      T.till(60000, function() return done end)
      local d, p = H.doctor(), there()
      T.value(h.name .. ": the hall", at and string.format("%.1f %.1f %.1f, the doctor %.1f m away, %d people of the game, stars %d", p.x, p.y, p.z, d and flat(p, S.pos(d.ped)) or -1, H.others(), N("PLAYER::GET_PLAYER_WANTED_LEVEL", real) or 0) or tostring(why))
      T.game(h.name .. ": you stand inside, and the doctor in front of you", at ~= nil and d ~= nil and H.I.room(real) ~= 0 and H.I.room(d.ped) ~= 0, tostring(why))
      if at then
        T.wait(T.rehearsal and 200 or 2500) T.shot("inside-" .. h.id)
        look(h.name .. ": the doctor in the hall", "on the floor, not in a doorway, not in somebody")
        T.value(h.name .. ": doors around", doors(p, 40))
        H.out() T.till(20000, function() return not H.going() end)
        T.game(h.name .. ": out again, nobody of ours is left", H.staff == nil and H.within == nil)
        if s then T.game(h.name .. ": out where you went in", flat(there(), s) < 8, string.format("%.0f m", flat(there(), s))) end
      end
    end
  end
  T.ok("every hospital was looked at", tried == (T.rehearsal and 4 or #T.need("HOSPITALS")), tried)
  T.value("entrances with firm ground", good .. " of " .. tried)
  if mine and T.get("parked") then
    hold(true) put(real, {x = start.x, y = start.y, z = start.z}) ground(real, on, 30) hold(false) T.wait(1500)
    local left = N("ENTITY::DOES_ENTITY_EXIST", mine) == true
    local now = left and N("ENTITY::GET_ENTITY_COORDS", mine, true)
    T.game("back again: your car still stands where you left it", left and S.far(now, stood) < 2, left and string.format("moved %.1f m, %.1f m lower", flat(now, stood), stood.z - now.z) or "gone")
    T.shot("your-car")
  end
end)
