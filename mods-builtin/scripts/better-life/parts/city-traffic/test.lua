-- Test of City traffic (docs/mod-tests.md): what drivers do about you, accidents, people you hit, rush hour and the four events.
-- The road exists only here: your car, the others and the people are names in a table, and this test answers what the mod asks
-- about them and writes down what it tells them to do. Nobody in the real street notices, and nothing is left to luck.
local ID, BUNDLE = "city-traffic", "@better-life/main.lua"
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end

local W                                                      -- the road of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return "entity " .. a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end        -- a new object each time, as in the game
local ASK = {
  PLAYER_PED_ID = function() return as(W.me) end, GET_PLAYER_INDEX = function() return 0 end,
  GET_PLAYER_WANTED_LEVEL = function() return W.stars end, GET_CLOCK_HOURS = function() return W.hour end,
  GET_ENTITY_COORDS = function(e) local at = e.who.car or e.who return {x = at.x, y = at.y, z = 0} end,
  GET_ENTITY_HEADING = function(e) return e.who.h end,       -- radians, 0 is north, growing to the left
  GET_ENTITY_SPEED = function(e) return (e.who.car or e.who).speed or 0.0 end,
  DOES_ENTITY_EXIST = function(e) return not e.who.gone end, IS_ENTITY_DEAD = function(e) return e.who.dead == true end,
  IS_PED_ON_FOOT = function(e) return e.who.car == nil end, GET_VEHICLE_PED_IS_USING = function(e) return as(e.who.car) end,
  GET_PED_IN_VEHICLE_SEAT = function(e, seat) return seat == -1 and as(e.who.driver) or nil end,
  IS_PED_SITTING_IN_VEHICLE = function(e, car) return e.who.car == car.who end,
  IS_PED_A_PLAYER = function(e) return e.who == W.me end, IS_PED_HUMAN = function(e) return not e.who.animal end,
  IS_PED_IN_COMBAT = function(e) return e.who.fights == true end, IS_PED_RAGDOLL = function(e) return e.who.down == true end,
  IS_ENTITY_A_MISSION_ENTITY = function(e) return e.who.story == true end, IS_PLAYER_FREE_AIMING_AT_ENTITY = function(_, e) return W.aim == e.who end,
  IS_VEHICLE_SIREN_ON = function(e) return e.who.siren == true end, IS_VEHICLE_STOPPED = function(e) return (e.who.speed or 0) < .1 end,
  IS_VEHICLE_SEAT_FREE = function() return not W.full end, GET_VEHICLE_ENGINE_HEALTH = function(e) return e.who.engine or 1.0 end,
  IS_ENTITY_TOUCHING_ENTITY = function(a, b) return W.hit == b.who end,
  HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY = function(a) return W.hit == a.who end, HAS_ENTITY_CLEAR_LOS_TO_ENTITY = function(e) return not e.who.blind end,
  IS_CONTROL_PRESSED = function() return W.horn == true end, IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS = function() return W.red == true end,
  GET_CLOCK_YEAR = function() return 2026 end, GET_CLOCK_MONTH = function() return 4 end, GET_CLOCK_DAY_OF_MONTH = function() return W.day or 10 end, GET_CLOCK_MINUTES = function() return 0 end,
  GET_ENTITY_HEALTH = function(e) return e.who.health or 200 end, GET_ENTITY_MAX_HEALTH = function() return 200 end,
  IS_PED_CUFFED = function(e) return e.who.cuffed == true end, IS_ENTITY_ON_SCREEN = function(e) return not e.who.unseen end,
  IS_PED_USING_SCENARIO_HASH = function(e, h) return e.who.pose == h end, IS_PED_USING_ANY_SCENARIO = function(e) return e.who.pose ~= nil end,
  TASK_START_SCENARIO_IN_PLACE_HASH = function(e, h) e.who.pose = h end,
  _0x344BA8917949F47F = function() return W.sinceCar end, _0xA165B007F6008060 = function() return W.sincePerson end,
}
local TOLD = {}                                              -- what the mod may tell them, nothing else
for name in ([[SET_VEHICLE_FULLBEAM SET_DRIVE_TASK_MAX_CRUISE_SPEED SET_DRIVE_TASK_CRUISE_SPEED BRING_VEHICLE_TO_HALT TASK_VEHICLE_CHASE
  TASK_VEHICLE_DRIVE_TO_COORD TASK_VEHICLE_DRIVE_WANDER TASK_ENTER_VEHICLE TASK_LEAVE_VEHICLE TASK_LEAVE_ANY_VEHICLE TASK_COMBAT_PED TASK_FLEE_PED
  SET_VEHICLE_DOORS_LOCKED SET_ENTITY_COORDS SET_ENTITY_HEADING SET_ENTITY_AS_MISSION_ENTITY TASK_HANDS_UP TASK_ARREST_PED CUFF_PED UNCUFF_PED TASK_GO_TO_ENTITY TASK_FOLLOW_TO_OFFSET_OF_ENTITY TASK_WANDER_STANDARD TASK_STAND_STILL TASK_TURN_PED_TO_FACE_ENTITY CLEAR_PED_TASKS CLEAR_ENTITY_LAST_DAMAGE_ENTITY
  SET_BLOCKING_OF_NON_TEMPORARY_EVENTS SET_PED_KEEP_TASK SET_VEHICLE_ENGINE_HEALTH SET_VEHICLE_BODY_HEALTH SET_VEHICLE_ENGINE_ON SET_ENTITY_HEALTH START_SCRIPT_FIRE STOP_FIRE_IN_RANGE VI_RAISE_PLAYER_WANTED_LEVEL
  SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME SET_DRIVER_AGGRESSIVENESS SET_HORN_ENABLED _0x45EDAF98C943DDED]]):gmatch("%S+") do TOLD[name] = true end
local done = {}
local function did(name, who)                                -- times, and the last one's arguments
  local n, last = 0, nil
  for _, d in ipairs(done) do if d[1] == name and (not who or d[2][1].who == who) then n, last = n + 1, d[2] end end
  return n, last or {}
end
local function mark() done = {} T.mark() end
local function native(name, ...)
  local short = name:match("::(.*)")
  if ASK[short] then return ASK[short](...) end
  if TOLD[short] then done[#done + 1] = {short, table.pack(...)} else T.fail("the mod uses something this test does not know", name) end
end

local WEST = math.pi / 2
local function car(name, x, y, more)                         -- a car heading west with somebody at the wheel
  local c = {name = name, x = x, y = y, h = WEST, speed = 12.0}
  c.driver = {name = name .. "'s driver", car = c}
  for k, v in pairs(more or {}) do c[k] = v end
  W.cars[#W.cars + 1] = c
  return c, c.driver
end
local function walker(name, x, y, more)
  local p = {name = name, x = x, y = y, h = 0.0}
  for k, v in pairs(more or {}) do p[k] = v end
  W.people[#W.people + 1] = p
  return p
end
local function near(list, reach)
  local out, here = {}, W.me.car or W.me
  for _, e in ipairs(list) do if not e.gone and not (e.car and list == W.people) and (e.x - here.x) ^ 2 + (e.y - here.y) ^ 2 <= reach ^ 2 then out[#out + 1] = as(e) end end
  return out
end
local function tick(times) for _ = 1, times or 1 do T.set("nextTick", 0) T.wait(60) end end
local function clean() T.need("arrest").stop() T.need("scene").stop() T.need("parking").stop() T.need("caution").forget() T.need("queue").forget() for _, k in ipairs({"busy", "crash", "dent", "victim", "ev", "block"}) do T.set(k, nil) end end
local function begin(driving)
  W = {cars = {}, people = {}, stars = 0, hour = 12, sinceCar = 60000, sincePerson = 60000, roll = .5, after = {}, marks = 0}
  W.mine = {name = "my car", x = 0, y = 0, h = WEST, speed = 12.0}
  W.me = {name = "me", x = 0, y = 0, h = WEST, car = driving and W.mine or nil}
  W.mine.driver = driving and W.me or nil
  local n, env = T.need("n"), T.need("_ENV")
  local luck = env.math
  local stage = T.need("n", "=stage")
  T.later(function() T.set("n", n) T.set("n", stage, "=stage") env.math = luck end)
  T.set("n", native) T.set("n", native, "=stage")
  env.math = setmetatable({random = function(a, b)           -- luck: W.roll from 0 to 1
    if not a then return W.roll end
    if not b then a, b = 1, a end
    return math.min(b, a + math.floor(W.roll * (b - a + 1)))
  end}, {__index = math})
  T.fakeVh("nearby_vehicles", function(reach) return near(W.cars, reach) end) T.fakeVh("nearby_people", function(reach) return near(W.people, reach) end)
  T.fakeVh("mission", function() return W.mission == true end)
  T.fakeVh("model_key", function(e) return e.who.cop and -901 or -902 end) T.fakeVh("model_name", function(k) return k == -901 and "S_M_Y_Police_01" or "a_m_y_test" end)
  T.fakeVh("marker_add_for", function() W.marks = W.marks + 1 return 9000 + W.marks end) T.fakeVh("marker_colour", function() end)
  T.fakeVh("marker_remove", function() W.marks = W.marks - 1 end)
  T.fakeVh("after", function(ms, fn) if ms < 1000 then return vh.after(ms, fn) end W.after[#W.after + 1] = {ms, fn} end)
  T.keep(T.need("count")) T.keep(T.need("moods")) T.keep(T.need("stats")) T.keep(T.need("stats").kinds)
  for k, v in pairs({reputation = 50, nextFlash = 0, flashing = false, nextCrash = 0, nextVictim = 0, nextSiren = 0, before = 0, insuredAt = -99999, otherAt = -99999, menuOpen = false}) do
    local was = T.get(k) T.set(k, v) T.later(function() T.set(k, was) end)
  end
  for _, k in ipairs({"talk", "prompt"}) do T.fakeVh(k, function(o) o.ped, o.entity = nil, nil return vh[k](o) end) end      -- the people here are tables
  T.fakeVh("story_person", function() return false end)
  T.fakeVh("street", function() return nil, nil, W.area or "Test Town" end)
  T.toggle("Every driver has a nature", false) T.toggle("Slowly past an accident", false) T.toggle("Patience at a light", false) T.toggle("Cars wait behind me", false)      -- cases of their own
  T.toggle("Talk after an accident", false) T.toggle("Ambulance and police at an accident", false) T.toggle("Slow traffic with a reason", false)      -- the short way, unless a case wants them
  T.set("asked", {}, "=stage") T.set("ev", nil) T.need("roles", "=wreck").police = nil
  T.set("policy", nil) T.set("storm", {}) T.set("asked", nil) T.set("mineOf", {})
  T.need("after").clear()
  T.set("seen", {}) T.set("moved", {}) T.set("walkers", {}) T.set("nextAt", vh.ticks() + 3600000)
  pcall(T.set, "inMission", false)
  if T.has("stepEvery") then local was = T.get("stepEvery") T.set("stepEvery", 0) T.set("nextStep", 0) T.later(function() T.set("stepEvery", was) end) end      -- here an event is looked at in every frame; its real rhythm has a case of its own
  local function free() for _, k in ipairs({"ours", "theirs"}) do T.set(k, {}, "=stage") end end      -- the invented people are not known to the game
  free() T.later(function() clean() T.set("nextAt", 0) free() end)
  clean() T.purse(5000) mark()
end
local function soon(fn) local list = W.after W.after = {} for _, a in ipairs(list) do a[2]() end return #list, list[1] and list[1][1] end
local function manners(odds) local m = T.keep(T.need("MANNERS")[2][2]) for i = 1, 5 do m[i] = odds[i] end end
local function flash()                                       -- the lights go on and off as fast as the frames allow; then the driver has 0.35 to 0.9 s to answer
  T.set("nextFlash", 0) T.key("Flash the car ahead")
  T.till(6000, function() return not T.get("flashing") end) T.wait(1000)
end
-- What Economy sends: "papers" is about the car you sit in, so on foot nothing is insured there; "insured" is the policy with its cars.
local function economy(yes, cars)
  local key = string.format("%X", -902)                      -- every car and person here has this model
  T.emit("economy", {owe = 0, papers = {licence = true, registered = W.me.car ~= nil, insured = yes and W.me.car ~= nil}, insured = {health = false, car = yes, cars = cars or yes and {[key] = true} or {}}}) T.wait(150)
end
local function deed(points) local n, v = T.sent("deed") return points and n == 1 and v.points == points or not points and n == 0, n == 1 and "deed " .. v.points or n .. " deeds" end
local function paid(before) return before - T.purse() end

T.case("whom your lights reach", function()
  begin(true)
  manners({100, 0, 0, 0, 0})
  T.choose("Manners in this city", 2)
  local c = car("the one ahead", -30, 0)
  local function reached(what, yes)
    mark() flash()
    local n = T.sent("flash_answer")
    T.ok(what, n == (yes and 1 or 0), n .. " drivers noticed")
  end
  reached("30 m ahead, heading west as you do", true)
  T.ok("the high beams: twice on and off", did("SET_VEHICLE_FULLBEAM", W.mine) == 4 and select(2, did("SET_VEHICLE_FULLBEAM"))[2] == false, did("SET_VEHICLE_FULLBEAM") .. " times")
  T.ok("the page: did not care", T.says("Did not care") == tostring(T.need("count")[1]) and T.says("Right now") == "All calm", T.says("Did not care"))
  c.h = WEST + math.rad(30) reached("in a bend of 30 degrees", true)
  c.h = WEST + math.pi reached("coming towards you: not", false)
  c.h = 0.0 reached("crossing: not", false)
  c.h = WEST c.y = 8 reached("two lanes over: not", false)
  c.y = 0 c.x = 30 reached("behind you: not", false)
  c.x = 0 c.y = 30 reached("beside the road, north of you: not", false)
  c.y = 0 c.x = -60 reached("60 m, the lights reach 55: not", false)
  T.slide("How far my lights reach", 65) reached("they reach 65", true)
  c.x = -30 c.driver.cop = true reached("a police officer: not", false)
  c.driver.cop = nil c.driver.gone = true reached("an empty car: not", false)
  c.driver.gone = nil
  W.mine.h, W.cars[1].h, c.x, c.y = 0.0, 0.0, 0, 30 reached("both heading north", true)
  for _, k in ipairs({1, 5}) do
    T.slide("Flashes", k) mark() flash() T.wait(k * 200)
    T.ok("flashes: " .. k, did("SET_VEHICLE_FULLBEAM", W.mine) == k * 2, did("SET_VEHICLE_FULLBEAM") .. " times")
  end
  W.me.car = nil mark() flash()
  T.ok("on foot: nothing", did("SET_VEHICLE_FULLBEAM") == 0)
end)

T.case("what the driver ahead does", function()
  begin(true)
  local c, d = car("the one ahead", -30, 0)
  local function answer(i) local odds = {0, 0, 0, 0, 0} odds[i] = 100 manners(odds) T.set("busy", nil) T.set("seen", {}) mark() flash() end
  local count = T.need("count")
  local was = count[2]
  answer(2)
  local _, speed = did("SET_DRIVE_TASK_CRUISE_SPEED", d)
  T.ok("hurries up", speed[2] and speed[2] > 12 and T.says("Right now") == "One hurries up" and count[2] == was + 1, tostring(speed[2]) .. " m/s, before 12")
  T.need("busy").till = vh.ticks() - 1 mark() tick()
  T.ok("and is back to normal", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1 and T.says("Right now") == "All calm")
  answer(3)
  local _, to = did("TASK_VEHICLE_DRIVE_TO_COORD", d)
  T.ok("moves over: 45 m on, to its right (north), slower", to[3] and math.abs(to[3].x + 75) < .1 and math.abs(to[3].y - 3.2) < .1 and to[4] < 12, to[3] and string.format("to %.1f, %.1f with %.1f m/s", to[3].x, to[3].y, to[4]) or "nothing")
  answer(4)
  T.ok("brakes in front of you", did("BRING_VEHICLE_TO_HALT", c) == 1 and T.says("Right now") == "One brakes in front of you")
  answer(5)
  T.ok("gets angry on the move: comes after you", did("TASK_VEHICLE_CHASE", d) == 1 and T.told("took it personally") and T.says("Right now") == "One is angry with you", T.notices())
  c.speed, W.mine.speed, c.x = 0.0, 0.0, -10
  mark() tick()
  T.ok("both stand: gets out", did("TASK_LEAVE_VEHICLE", d) == 1)
  d.car, d.x, d.y = nil, -8, 0 mark() tick(2)
  T.ok("and goes for you, told once", did("TASK_COMBAT_PED", d) == 1, did("TASK_COMBAT_PED", d) .. " times")
  d.x = -40 mark() tick()
  T.ok("you drive off: back to the car", T.get("busy") == nil and did("CLEAR_PED_TASKS", d) == 1 and did("TASK_ENTER_VEHICLE", d) == 1)
  d.car, c.x, c.speed = c, -30, 5.0
  answer(5)
  T.ok("angry in slow traffic: stops and gets out", did("BRING_VEHICLE_TO_HALT", c) >= 1 and did("TASK_VEHICLE_CHASE") == 0 and T.told("getting out"), T.notices())
  c.x = -150 mark() tick()
  T.ok("140 m away it is over", T.get("busy") == nil)
  c.x = -30
  T.toggle("Drivers can get angry", false)
  answer(5)
  T.ok("nobody gets angry any more", T.get("busy") == nil and T.sent("flash_answer") == 1)
end)

T.case("patience and manners", function()
  begin(true)
  local c = car("the one ahead", -30, 0)
  local function mood() T.set("busy", nil) mark() flash() T.till(2500, function() return T.get("busy") end) local b = T.get("busy") return b and b.what or "none" end
  T.choose("Manners in this city", "Polite")
  W.roll = .97
  local list = {mood(), mood(), mood()}
  T.ok("the same driver again and again: angrier every time", list[1] == "brake" and list[3] == "angry", table.concat(list, ", "))
  for _, s in ipairs(T.need("seen")) do s.at = vh.ticks() - 60001 end
  T.ok("a minute later it is forgotten", mood() == "brake")
  W.roll = .9 T.set("seen", {})
  local polite = mood()
  T.choose("Manners in this city", "Rude") T.set("seen", {})
  local rude = mood()
  T.ok("the same luck in a rude city", polite == "over" and rude == "angry", polite .. ", " .. rude)
end)

T.case("in somebody's way", function()
  begin(true)
  local c, d = car("the one behind", 10, 0)
  W.mine.speed = 5.0
  tick()
  T.ok("the one behind you waits", T.get("block") ~= nil)
  for _, v in ipairs({1.5, 9.5}) do W.mine.speed = v tick() T.ok(v .. " m/s: nobody minds", T.get("block") == nil) end
  W.mine.speed = 5.0
  c.h = WEST + math.pi tick() T.ok("somebody going the other way does not", T.get("block") == nil) c.h = WEST
  local was = T.need("moods").blocked T.need("moods").blocked = 0
  tick() mark() T.need("block").since = vh.ticks() - 7001 tick() T.till(4000, function() return did("SET_VEHICLE_FULLBEAM", c) >= 6 end) T.wait(300)
  T.ok("seven seconds: flashes three times", did("SET_VEHICLE_FULLBEAM", c) == 6 and T.told("you are in the way") and T.says("You were in the way") == "1", did("SET_VEHICLE_FULLBEAM", c) .. " times, " .. T.notices())
  tick(3)
  T.ok("once", T.says("You were in the way") == "1")
  W.roll = .99 mark() T.need("block").since = vh.ticks() - 14001 tick()
  local _, to = did("TASK_VEHICLE_DRIVE_TO_COORD", d)
  T.ok("fourteen: passes you on the left (south), faster", to[3] and to[3].x < -50 and math.abs(to[3].y + 3.6) < .1 and to[4] >= 16, to[3] and string.format("to %.1f, %.1f with %.1f m/s", to[3].x, to[3].y, to[4]) or "nothing")
  T.set("busy", nil) W.roll = 0 tick() T.need("block").since, T.need("block").asked = vh.ticks() - 14001, true mark() tick()
  T.ok("or loses their temper", T.get("busy") and T.get("busy").what == "angry", T.notices())
  T.set("busy", nil) T.toggle("Drivers can get angry", false) tick() T.need("block").since, T.need("block").asked = vh.ticks() - 14001, true tick()
  T.ok("not with angry drivers off", T.get("busy") and T.get("busy").what == "pass")
  T.set("busy", nil) T.toggle("Drivers mind when I am in the way", false) tick()
  T.ok("switched off: nobody waits", T.get("block") == nil)
  T.need("moods").blocked = was
end)

T.case("what kind of driver", function()
  begin(true) local C = T.need("caution")
  for _, k in ipairs({{0, "calm"}, {44, "calm"}, {45, "normal"}, {84, "normal"}, {85, "hot"}, {99, "hot"}}) do T.ok(k[1] .. " is " .. k[2], C.kind(k[1]) == k[2]) end
  local sorts = {calm = 0, normal = 0, hot = 0} for i = 1, 1000 do local k = C.kind(C.number("entity " .. i * 257)) sorts[k] = sorts[k] + 1 end
  T.ok("a thousand drivers: about 45, 40 and 15 of 100", math.abs(sorts.calm - 450) < 60 and math.abs(sorts.normal - 400) < 60 and math.abs(sorts.hot - 150) < 50, sorts.calm .. ", " .. sorts.normal .. ", " .. sorts.hot)
  local number = C.number T.later(function() C.number = number end)
  local c, d = car("the one behind", 10, 0) W.mine.speed = 5.0
  T.ok("the same driver, the same number", number(as(d)) == number(as(d)))
  for _, k in ipairs({{0, 11000, 22000, 0.1}, {50, 7000, 14000, 0.4}, {90, 4000, 8000, 0.9}}) do
    C.forget() C.number = function() return k[1] end T.toggle("Every driver has a nature", true) T.set("busy", nil) T.set("block", nil) W.roll = .99 mark() tick()
    local times, last = did("SET_DRIVER_AGGRESSIVENESS", d) T.ok(k[1] .. ": told to the game once", times == 1 and last[2] == k[4], last[2])
    T.need("block").since = vh.ticks() - k[2] + 1000 tick() T.ok("a second before " .. k[2] / 1000 .. " s: no flash", T.need("block").asked == nil)
    T.need("block").since = vh.ticks() - k[2] - 1 tick() T.ok("then they flash", T.need("block").asked == true)
    T.need("block").since = vh.ticks() - k[3] + 1500 tick() T.ok("not past you yet", T.get("busy") == nil) T.need("block").since = vh.ticks() - k[3] - 1 tick() T.ok("then they pass", T.get("busy") ~= nil and T.get("busy").what == "pass")
    T.set("busy", nil) T.set("block", nil)
  end
  -- the same throw of the dice, three drivers
  c.x, W.mine.speed = -30, 12.0 manners({50, 0, 0, 0, 50})
  local function answer(number_) C.forget() C.number = function() return number_ end T.set("busy", nil) T.set("seen", {}) W.roll = .6 mark() T.need("react")(as(c), as(d)) local b = T.get("busy") return b and b.what or "none" end
  T.ok("calm: 50 to 15, does not care", answer(0) == "none") T.ok("as always: 50 to 50, angry", answer(50) == "angry") T.ok("hot-headed: 50 to 100, angry", answer(90) == "angry")
  T.set("busy", nil) mark() C.tick(vh.ticks() + 31000) local times, last = did("SET_DRIVER_AGGRESSIVENESS", d) T.ok("half a minute later they are as before", times == 1 and last[2] == 0.5 and select(3, C.state()) == 0)
  T.toggle("Every driver has a nature", false) C.number = function() return 90 end T.ok("switched off everybody is as always", C.nature(as(d)) == "normal" and C.flash(as(d)) == 7000)
end)

T.case("slowly past an accident", function()
  begin(true) local C = T.need("caution")
  local function place(x, state) T.emit("incident_state", {id = "t", kind = "crash", state = state or "open", at = {x = x, y = 0, z = 0}, hurt = 0, police = "none", medic = "none", fire_crew = "none"}) T.wait(60) end
  local function look() C.tick(vh.ticks()) end
  local c, d = car("a car", -10, 0)
  T.toggle("Slowly past an accident", true) mark() place(-54) look()
  local times, last = did("SET_DRIVE_TASK_CRUISE_SPEED", d) T.ok("44 m before it: 5 m/s", times == 1 and last[2] == 5.0, last[2]) look() T.ok("told once", did("SET_DRIVE_TASK_CRUISE_SPEED", d) == 1)
  mark() c.x = -53 look() T.ok("not there yet", did("TASK_VEHICLE_DRIVE_WANDER", d) == 0) c.x = -55 look() T.ok("behind it they drive on", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1 and C.state() == 0)
  local function none(what, set, back) C.forget() c.x = -10 set() place(-54) mark() look() T.ok(what, did("SET_DRIVE_TASK_CRUISE_SPEED") == 0) back() end
  none("46 m before it", function() c.x = -8 end, function() end) none("6 m/s is slow enough", function() c.speed = 6.0 end, function() c.speed = 12.0 end)
  none("away from it", function() c.h = WEST + math.pi end, function() c.h = WEST end) none("a siren", function() c.siren = true end, function() c.siren = nil end)
  none("the police", function() d.cop = true end, function() d.cop = nil end) none("a car of a mission", function() c.story = true end, function() c.story = nil end)
  none("nobody at the wheel", function() d.gone = true end, function() d.gone = nil end) none("in a mission", function() W.mission = true T.set("inMission", true) end, function() W.mission = false T.set("inMission", false) end)
  none("switched off", function() T.toggle("Slowly past an accident", false) end, function() T.toggle("Slowly past an accident", true) end)
  C.forget() c.x = -10 place(-54) mark() look() place(-54, "over") look() T.ok("it is over: they drive on", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1)
  T.emit("crime_scene", {id = "k", state = "closed", at = {x = -54, y = 0, z = 0}}) T.wait(60) mark() look() T.ok("a closed off place as well", did("SET_DRIVE_TASK_CRUISE_SPEED", d) == 1)
  mark() C.tick(vh.ticks() + 11000) T.ok("nobody spoke of it for ten seconds: over", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1)
  C.forget() for i = 1, 8 do car("car " .. i, -10 - i * 2, 4) end place(-54) mark() look() T.ok("six at a time", did("SET_DRIVE_TASK_CRUISE_SPEED") == 6 and C.state() == 6, did("SET_DRIVE_TASK_CRUISE_SPEED"))
  mark() T.toggle("Slowly past an accident", false) look() T.ok("switched off: all drive on", did("TASK_VEHICLE_DRIVE_WANDER") == 6 and C.state() == 0)
end)

T.case("patience at a light", function()
  begin(true) local C = T.need("caution") local number, clock = C.number, vh.ticks() T.later(function() C.number = number end) C.number = function() return 0 end
  local c, d = car("the one behind", 8, 0, {speed = 1.0}) W.mine.speed = 0.0
  T.set("nextTick", vh.ticks() + 1e9 // 1) T.later(function() T.set("nextTick", 0) end)
  local function look(ms) clock = clock + (ms or 0) C.tick(clock) end
  T.toggle("Patience at a light", true) mark() look() T.ok("you just stand there: nobody waits", did("BRING_VEHICLE_TO_HALT") == 0)
  W.red = true look() T.ok("at a red light they do", did("BRING_VEHICLE_TO_HALT", c) == 1) look(1000) T.ok("a second later: still told", did("BRING_VEHICLE_TO_HALT", c) == 1) look(1000) T.ok("again every two seconds", did("BRING_VEHICLE_TO_HALT", c) == 2)
  W.mine.speed = 1.0 mark() look(1000) T.ok("you drive: so do they", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1 and not select(2, C.state()))
  W.mine.speed, W.red = 0.0, false local q = car("the queue", -8, 0, {speed = 0.0}) mark() look(1000) T.ok("in a queue as well", did("BRING_VEHICLE_TO_HALT", c) == 1) q.speed = 5.0 look(2000) T.ok("the queue goes on", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1)
  W.red = true C.forget() look() mark() for _ = 1, 39 do look(1000) end T.ok("39 s of patience", did("TASK_VEHICLE_DRIVE_WANDER", d) == 0) look(2000) T.ok("40 s are the end of it", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1) mark() look(2000) T.ok("and the same one does not start again", did("BRING_VEHICLE_TO_HALT") == 0)
  local function none(what, set, back) C.forget() set() mark() look(3000) T.ok(what, did("BRING_VEHICLE_TO_HALT") == 0) back() end
  T.toggle("Every driver has a nature", true) none("a hot-headed one does not wait", function() C.number = function() return 85 end end, function() C.number = function() return 84 end end) C.forget() mark() look(3000) T.ok("everybody else does", did("BRING_VEHICLE_TO_HALT", c) == 1)
  none("12 m behind you", function() c.x = 12.5 end, function() c.x = 8 end) none("the police", function() d.cop = true end, function() d.cop = nil end) none("a mission", function() T.set("inMission", true) end, function() T.set("inMission", false) end) none("switched off", function() T.toggle("Patience at a light", false) end, function() T.toggle("Patience at a light", true) end)
  C.forget() look() mark() C.stop() T.ok("the part goes off: they drive on", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1)
end)

T.case("cars wait behind you", function()
  begin(true) local C, Q = T.need("caution"), T.need("queue") local clock = vh.ticks()
  local FORCE, HORN = "_0x45EDAF98C943DDED", "SET_HORN_ENABLED"
  T.set("nextTick", vh.ticks() + 1e9 // 1) T.later(function() T.set("nextTick", 0) end)
  T.fakeVh("road_near", function() if W.noRoad then return nil end return {x = 0.0, y = W.off or 2.0, z = 0.0}, W.along or 90.0 end)
  local a, da = car("the first", 8, 0, {speed = 0.0}) local b = car("the second", 15, 1, {speed = 2.0}) local c = car("the third", 22, 0, {speed = 3.0}) local d = car("the fourth", 24, 2, {speed = 3.0})
  local function look(ms, times) for _ = 1, times or 1 do clock = clock + (ms or 1000) Q.tick(clock) C.tick(clock) end end
  local function drive() W.mine.speed = 12.0 look() W.mine.speed = 0.0 end
  local function given() local n1, l1 = did(FORCE, W.mine) local all = true for _, o in ipairs({a, b, c}) do local _, l = did(HORN, o) all = all and l[2] == true end return n1 >= 1 and l1[2] == false and all end
  W.red = true drive() mark() look() T.ok("off: nothing is touched", did(FORCE) == 0 and did(HORN) == 0 and did("BRING_VEHICLE_TO_HALT") == 0)
  T.toggle("Cars wait behind me", true) drive() mark() look()
  local times, last = did(FORCE, W.mine) T.ok("at a red light: your car says so to the game, once", times == 1 and last[2] == true, times)
  T.ok("three horns are off, not the fourth", did(HORN, a) == 1 and did(HORN, b) == 1 and did(HORN, c) == 1 and did(HORN, d) == 0, did(HORN))
  T.ok("the nearest is told to stand", did("BRING_VEHICLE_TO_HALT", a) == 1 and did("BRING_VEHICLE_TO_HALT") == 1)
  look(1000, 5) T.ok("nothing is said twice, only the halt", did(FORCE) == 1 and did(HORN) == 3 and did("BRING_VEHICLE_TO_HALT", a) == 3, did("BRING_VEHICLE_TO_HALT", a))
  b.gone = true look() T.ok("one drives away: the next one comes in", did(HORN, d) == 1 and select(3, Q.state()) == 3) b.gone = nil d.gone = true look() d.gone = nil
  mark() W.mine.speed = 1.0 look() T.ok("you drive: all is given back at once", given() and did("TASK_VEHICLE_DRIVE_WANDER", da) == 1 and Q.why() == nil and select(2, Q.state()) == false, tostring(Q.why()))
  local function ends(what, make, undo) drive() look() local on = Q.why() ~= nil mark() make() look() T.ok(what, on and given() and Q.why() == nil and select(3, Q.state()) == 0, tostring(Q.why())) undo() end
  ends("you get out", function() W.me.car, W.mine.driver = nil, nil end, function() W.me.car, W.mine.driver = W.mine, W.me end)
  ends("switched off", function() T.toggle("Cars wait behind me", false) end, function() T.toggle("Cars wait behind me", true) end)
  ends("a mission", function() T.set("inMission", true) end, function() T.set("inMission", false) end)
  ends("the police are after you", function() W.stars = 1 end, function() W.stars = 0 end)
  ends("the part goes off", function() Q.stop() Q.why = Q.why W.mine.speed = 5.0 end, function() W.mine.speed = 0.0 end)
  drive() look() mark() look(1000, 39) T.ok("39 s at a light: still", did(FORCE) == 0 and Q.why() == "light", tostring(Q.why())) look(2000) T.ok("40 s are the end of it, no jam stays", given() and Q.why() == nil) mark() look(1000, 5) T.ok("and it does not begin again where you stand", did(FORCE) == 0 and did(HORN) == 0)
  W.red = false local q = car("the queue", -8, 0, {speed = 0.0}) drive() look() T.ok("behind a car that stands", Q.why() == "queue", tostring(Q.why())) q.gone = true
  drive() look() T.ok("a sign or a barrier: the game does not say which", Q.why() == "sign", tostring(Q.why())) mark() look(1000, 21) T.ok("20 s for those", given() and Q.why() == nil)
  local function none(what, set, undo) drive() set() mark() look() T.ok(what, Q.why() == nil and did(FORCE) == 0 and did(HORN) == 0, tostring(Q.why())) undo() end
  none("no road there", function() W.noRoad = true end, function() W.noRoad = nil end) none("beside the road", function() W.off = 9.0 end, function() W.off = nil end) none("across the road", function() W.along = 0.0 end, function() W.along = nil end)
  Q.forget() mark() look() T.ok("you have stood there all along: nobody waits for a parked car", Q.why() == nil and did(FORCE) == 0)
  a.siren, b.story, c.driver.cop = true, true, true drive() mark() look() T.ok("a siren, a car of a mission and the police are left alone", did(HORN, a) == 0 and did(HORN, b) == 0 and did(HORN, c) == 0 and did("BRING_VEHICLE_TO_HALT") == 0, did(HORN))
  a.siren, b.story, c.driver.cop = nil, nil, nil
  drive() look() mark() Q.forget() look() T.ok("a load: the old cars are not touched", did(HORN, a) <= 1 and (select(2, did(HORN, a))[2] ~= true), "")
end)

-- Only in the game: the real street, and nothing invented.
local function real(name, ...) return vh.native(name, ...) end
local function traffic(at, reach)                            -- cars with somebody at the wheel near a spot, and how fast they are
  local out, driver = {}, T.need("driverOf")
  for _, v in ipairs(vh.nearby_vehicles(120, 32)) do
    local p = real("ENTITY::GET_ENTITY_COORDS", v, true)
    if (p.x - at.x) ^ 2 + (p.y - at.y) ^ 2 < reach ^ 2 and driver(v) then out[#out + 1] = {v, driver(v), real("ENTITY::GET_ENTITY_SPEED", v)} end
  end
  return out
end
T.case("in the game: calm and hot-headed drivers", function()
  if T.rehearsal then return end
  local C, me = T.need("caution"), real("PLAYER::PLAYER_PED_ID")
  T.toggle("Every driver has a nature", true)
  local at, sorts, told = real("ENTITY::GET_ENTITY_COORDS", me, true), {calm = 0, normal = 0, hot = 0}, {}
  T.till(20000, function() return #traffic(at, 100) >= 3 end)
  for _, c in ipairs(traffic(at, 100)) do local k = C.nature(c[2]) sorts[k] = sorts[k] + 1 if #told < 3 then C.touch(c[2], vh.ticks()) told[#told + 1] = {c[1], k, c[3]} end end
  if #told == 0 then return T.skip("three drivers", "a street with traffic") end
  T.log("nature", string.format("nature: %d calm, %d normal, %d hot", sorts.calm, sorts.normal, sorts.hot))
  for i = 1, 4 do T.wait(4000) T.shot("traffic-" .. i) end
  local line = {}
  for _, c in ipairs(told) do if real("ENTITY::DOES_ENTITY_EXIST", c[1]) then line[#line + 1] = string.format("%s %.1f to %.1f m/s", c[2], c[3], real("ENTITY::GET_ENTITY_SPEED", c[1])) end end
  T.game("the drivers are told and go on driving", #line > 0, table.concat(line, "; "))
end)
T.case("in the game: slowly past an accident", function()
  if T.rehearsal then return end
  local C, me = T.need("caution"), real("PLAYER::PLAYER_PED_ID")
  local here = real("ENTITY::GET_ENTITY_COORDS", me, true)
  local at = vh.road_near(here)
  if not at then return T.skip("slowly past an accident", "a street near") end
  -- Only those that were told count: in a slow street everybody drives 5 m/s anyway, and the mean of all cars says nothing (2026-12-27: 5.3 and 5.2).
  T.toggle("Slowly past an accident", true)
  T.later(function() T.need("places", "=caution").test = nil C.stop() end)
  local known, list = {}, {}
  for i = 1, 50 do
    T.need("places", "=caution").test = {x = at.x, y = at.y, z = at.z, at = vh.ticks()}
    T.wait(1000)
    for _, one in ipairs(T.need("slowed", "=caution")) do
      local k = tostring(one.car)
      if not known[k] then known[k] = {before = one.speed, since = vh.ticks(), sum = 0, times = 0} list[#list + 1] = known[k] end
      if vh.ticks() - known[k].since > 2500 and real("ENTITY::DOES_ENTITY_EXIST", one.car) then known[k].sum, known[k].times = known[k].sum + real("ENTITY::GET_ENTITY_SPEED", one.car), known[k].times + 1 end
    end
    if i == 12 or i == 30 then T.shot("caution-" .. i) end
  end
  local before, after, cars = 0, 0, 0
  for _, k in ipairs(list) do if k.times > 0 then before, after, cars = before + k.before, after + k.sum / k.times, cars + 1 end end
  T.value("cars that were told", string.format("%d, %d of them looked at later", #list, cars))
  if cars < 2 then return T.skip("slowly past an accident", "a street with cars that drive faster than 6 m/s") end
  T.game("the cars are slower past it", after / cars < 6 and after < before * 0.85, string.format("%d cars: %.1f m/s before, %.1f past it", cars, before / cars, after / cars))
  T.need("places", "=caution").test = nil T.wait(8000) T.shot("caution-after")
  T.game("and nobody is held any more", C.state() == 0, C.state())
end)
T.case("in the game: patience at a light", function()
  if T.rehearsal then return end
  local C, car = T.need("caution"), T.need("atWheel")()
  if not car or real("ENTITY::GET_ENTITY_SPEED", car) > 0.5 then return T.skip("patience", "at the wheel, standing in a lane with traffic behind you, best at a red light") end
  T.log("patience", "the game says you stand at a light: " .. tostring(real("VEHICLE::IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS", car)))
  T.toggle("Patience at a light", true) T.later(function() C.stop() end)
  local waited = T.till(45000, function() return select(2, C.state()) end)
  T.shot("patience-1") if not waited then return T.skip("patience", "a car behind you and a red light") end
  T.wait(6000) T.shot("patience-2")
  T.game("the one behind you stands", select(2, C.state()) == true, tostring(select(2, C.state())))
end)

-- A car of the test in a lane, with you at its wheel, three times the same: nothing, the game's own switch alone, all of it. What a camera sees
-- is counted: who pulls out past you, who stands behind you and how close. Horns no program can hear: somebody has to listen.
T.case("in the game: cars wait behind you", function()
  if T.rehearsal then return end
  local Q, me = T.need("queue"), real("PLAYER::PLAYER_PED_ID")
  local here = real("ENTITY::GET_ENTITY_COORDS", me, true)
  local at, degrees                                 -- the game loads the roads of a place some seconds after you came there
  T.till(25000, function() at, degrees = vh.road_near(real("ENTITY::GET_ENTITY_COORDS", me, true), 150) return at end)
  if not at then return T.skip("cars wait behind you", "a road near, in 25 s") end
  local model, car = vh.find_model("sultan"), nil
  local h = math.rad(degrees)                       -- the point lies on the line between the lanes: there the oncoming ones stop, and nobody comes up behind
  local lane = {x = at.x + math.cos(h) * 1.9, y = at.y + math.sin(h) * 1.9, z = at.z + 0.5}
  vh.after(0, function() car = model and vh.spawn_vehicle(model, lane, h) or false end)
  T.till(8000, function() return car ~= nil end)
  if not car then return T.skip("cars wait behind you", "a car of the test") end
  T.later(function() Q.stop() Q.ways = {force = true, horn = true, halt = true} real("TASK::CLEAR_PED_TASKS_IMMEDIATELY", me) vh.delete(car) real("ENTITY::SET_ENTITY_COORDS", me, here, false, false, false, false, -1.0) end)
  real("PED::SET_PED_INTO_VEHICLE", me, car, -1) T.wait(1500)
  if T.need("atWheel")() ~= car then return T.fail("you sit at the wheel", "SET_PED_INTO_VEHICLE") end
  T.toggle("Patience at a light", false)
  local function phase(name, on, ways)
    Q.stop() Q.ways = ways or {} T.toggle("Cars wait behind me", on) T.wait(1500)
    T.set("rolled", vh.ticks(), "=queue") T.set("stand", nil, "=queue")
    local side, past, stood, near, waited, reasons = {}, 0, 0, 99, {}, {}
    for i = 1, 36 do
      if on and Q.why() == nil then T.set("rolled", vh.ticks(), "=queue") T.set("stand", nil, "=queue") end      -- the 20 s begin anew: the measurement is longer
      T.wait(1000)
      local p, f = real("ENTITY::GET_ENTITY_COORDS", car, true), real("ENTITY::GET_ENTITY_FORWARD_VECTOR", car)
      for _, v in ipairs(traffic(p, 60)) do
        if v[1] ~= car then
          local q, g = real("ENTITY::GET_ENTITY_COORDS", v[1], true), real("ENTITY::GET_ENTITY_FORWARD_VECTOR", v[1])
          local along, wide, k = (q.x - p.x) * f.x + (q.y - p.y) * f.y, math.abs((q.x - p.x) * f.y - (q.y - p.y) * f.x), tostring(v[1])
          if f.x * g.x + f.y * g.y > 0.7 and wide < 9 then
            if along < -4 then side[k] = true if wide < 2.5 and along > -30 and v[3] < 0.5 then stood = stood + 1 waited[k] = true near = math.min(near, -along) end
            elseif along > 6 and side[k] then past, side[k] = past + 1, nil end
          end
        end
      end
      reasons[tostring(Q.why())] = (reasons[tostring(Q.why())] or 0) + 1
      if i == 12 or i == 30 then T.shot("queue-" .. name .. "-" .. i) end
    end
    local cars, whys = 0, {} for _ in pairs(waited) do cars = cars + 1 end for k, c in pairs(reasons) do whys[#whys + 1] = k .. " " .. c end
    T.value("queue " .. name, string.format("%d pulled out past you, %d stood behind you, %d s in all, nearest %.1f m; why: %s", past, cars, stood, near, table.concat(whys, ", ")))
    return past, cars
  end
  local p0, c0 = phase("nothing", false)
  local p1, c1 = phase("switch-alone", true, {force = true})
  local p2, c2 = phase("everything", true, {force = true, horn = true, halt = true})
  if p0 + c0 + p1 + c1 + p2 + c2 == 0 then return T.skip("cars wait behind you", "a street with cars that come up behind you") end
  T.game("with everything they wait behind you, and fewer pull out than with nothing", c2 > 0 and (p2 < p0 or p2 == 0), string.format("past you: %d with nothing, %d with the switch alone, %d with everything; behind you: %d, %d, %d", p0, p1, p2, c0, c1, c2))
  T.look("listen for horns", "first part: nothing, second: the game's switch, third: everything. In which do they honk?")
end)

T.case("your siren", function()
  begin(true)
  local c, d = car("the one ahead", -40, 0)
  local function look() T.set("nextSiren", 0) mark() tick() return did("TASK_VEHICLE_DRIVE_TO_COORD", d) end
  T.ok("off: nothing", look() == 0)
  W.mine.siren = true
  local n = look()
  local _, to = did("TASK_VEHICLE_DRIVE_TO_COORD", d)
  T.ok("on: the car ahead moves to its right", n == 1 and to[3].x < -80 and to[3].y > 3, n == 1 and string.format("to %.1f, %.1f", to[3].x, to[3].y) or "nothing")
  T.ok("told once", look() == 0)
  mark() local k, ms = soon()
  T.ok("eight seconds later it drives on", k == 1 and ms == 8000 and did("TASK_VEHICLE_DRIVE_WANDER", d) == 1)
  T.toggle("Cars make way for my siren", false)
  T.ok("switched off: nothing", look() == 0)
end)

local function bump(more)                                    -- you hit a car with 10 m/s
  local c, d = car("the other car", -4, 0, {speed = 0.0})
  for k, v in pairs(more or {}) do c[k] = v end
  W.hit, W.sinceCar = c, 100
  T.set("before", 10) W.mine.speed = 0.0
  T.set("nextCrash", 0) mark() tick()
  W.sinceCar = 60000
  return c, d
end
local function talk(d)                                       -- both out, side by side for two seconds
  d.car, d.x, d.y, W.me.car, W.me.x, W.me.y = nil, -4, 2, nil, -4, 3
  tick() T.need("crash").since = vh.ticks() - 2001 mark() tick()
end
T.case("an accident, settled on the spot", function()
  begin(true)
  local c, d = bump()
  T.ok("you hit a car: it stops, and it costs something", T.get("crash") and did("BRING_VEHICLE_TO_HALT", c) >= 1 and T.told("You hit a car: $260") and W.marks == 1, T.notices())
  T.ok("the page", T.says("Right now") == "You hit a car: $260", T.says("Right now"))
  T.need("crash").nextStep = 0 mark() tick()
  T.ok("the driver gets out", did("TASK_LEAVE_VEHICLE", d) == 1)
  d.car, d.x, d.y, W.me.car, W.me.x, W.me.y = nil, -4, 2, nil, -4, 5.5
  mark() tick(2)
  T.ok("turns to you; 3.5 m are too far to talk", did("TASK_TURN_PED_TO_FACE_ENTITY", d) == 1 and T.need("crash").since == nil)
  W.me.y = 3 tick()
  T.need("crash").since = vh.ticks() - 1500 tick()
  T.ok("one and a half seconds are not enough", T.get("crash") ~= nil)
  local was = T.purse() talk(d)
  local good, what = deed(2)
  T.ok("two seconds: settled for $260", not T.get("crash") and paid(was) == 260 and T.told("Settled: $260") and good and W.marks == 0, T.notices() .. "; paid $" .. paid(was) .. ", " .. what)
  T.ok("the driver goes back to the car", did("TASK_ENTER_VEHICLE", d) == 1)
end)

T.case("harder hits cost more, and who does not count", function()
  begin(true)
  local function cost(speed) clean() W.cars = {} T.set("nextCrash", 0) local c = car("x", -4, 0, {speed = 0.0}) W.hit, W.sinceCar = c, 100 T.set("before", speed) W.mine.speed = 0.0 mark() tick() local k = T.get("crash") return k and k.cost end
  local a, b, z = cost(5), cost(20), cost(60)
  T.ok("5, 20 and 60 m/s", a == 150 and b == 480 and z == 900, "$" .. tostring(a) .. ", $" .. tostring(b) .. ", $" .. tostring(z))
  T.ok("a touch at walking pace is nothing", cost(2) == nil)
  local function none(what) local k = cost(10) T.ok(what, k == nil, tostring(k)) end
  W.stars = 1 none("never while you are wanted") W.stars = 0
  W.mission = true pcall(T.set, "inMission", true) none("not in a mission") W.mission = nil pcall(T.set, "inMission", false)      -- the mod looks once a second
  W.mine.siren = true none("not with the siren on") W.mine.siren = nil
  clean() W.cars = {} car("a police car", -4, 0).driver.cop = true W.hit, W.sinceCar = W.cars[1], 100 T.set("before", 10) tick()
  T.ok("not a police car", T.get("crash") == nil)
  clean() W.cars = {} local e = car("a parked car", -4, 0) e.driver = nil W.hit, W.sinceCar = e, 100 T.set("before", 10) tick()
  T.ok("a parked car has no driver to settle it with", T.get("crash") == nil and T.get("dent") ~= nil)
  local function seen(ms)                                    -- hit 550 ms ago, and the last look was so long ago
    clean() W.cars = {} W.hit, W.sinceCar = car("x", -4, 0, {speed = 0.0}), 550 T.set("nextCrash", 0) T.set("before", 10) W.mine.speed = 0.0
    T.set("looked", vh.ticks() - ms) tick() return T.get("crash") ~= nil
  end
  T.ok("slow frames: a hit since the last look counts, an older one does not", seen(600) and not seen(100))
  T.toggle("Accidents have to be settled", false) none("switched off")
  T.toggle("Accidents have to be settled", true)
  T.ok("switched on again", cost(10) == 260)
end)

T.case("an accident with the Economy mod, and without money", function()
  begin(true)
  local _, d = bump()
  T.set("crash", nil) economy(true) W.marks = 0 _, d = bump()
  W.me.car = nil economy(true)                               -- you got out, and Economy goes on telling
  local was = T.purse() talk(d)
  T.ok("insured, and paid on foot: $50 are yours", paid(was) == 50 and T.told("your insurance pays, $50"), T.notices() .. "; paid $" .. paid(was))
  local _, v = T.sent("car_claim") T.ok("the insurer hears what it paid, for which car, and that it was no slow bump", v and v.fault == "own" and v.sum == 210 and type(v.car) == "string" and v.slow == nil and T.sent("made_good") == 1, v and v.sum)
  W.me.car = W.mine economy(true, {ABC = true}) _, d = bump() W.me.car = nil was = T.purse() talk(d)
  T.ok("a car that is not in your name is not covered", paid(was) == 260 and T.sent("car_claim") == 0, "$" .. paid(was))
  W.me.car = W.mine economy(false) _, d = bump() economy(true) was = T.purse() talk(d)
  T.ok("a policy taken out after the crash comes too late", paid(was) == 260, "$" .. paid(was))
  W.me.car = W.mine economy(false) _, d = bump()
  T.purse(10) talk(d)
  local n, bill = T.sent("bill")
  T.ok("no insurance, no cash: a bill", n == 1 and bill.amount == 260 and T.told("sends you a bill over $260") and T.purse() == 10 and not T.get("crash"), T.notices())
  T.set("insuredAt", -99999)
  W.me.car = W.mine _, d = bump()
  T.purse(10) talk(d)
  local good, what = deed(-1)
  T.ok("without Economy: the driver does not like it", T.told("can't pay") and T.get("busy") and T.get("busy").what == "angry" and T.purse() == 10 and good, T.notices() .. "; " .. what)
  T.set("busy", nil) T.toggle("Drivers can get angry", false)
  W.me.car = W.mine _, d = bump() T.purse(10) talk(d)
  T.ok("but stays calm with angry drivers off", T.told("can't pay") and T.get("busy") == nil)
end)

T.case("they hit you", function()
  begin(true)
  local c = car("the other car", -4, 0, {speed = 10.0})
  W.hit, W.sinceCar = c, 100
  W.mine.speed = 0.0 mark() tick()
  T.ok("while you stand: it is for you", T.get("crash") and not T.get("crash").mine and T.told("$260 for you") and T.says("Right now") == "The other driver owes you $260", T.notices())
  local was = T.purse() talk(c.driver)
  local good, what = deed(1)
  T.ok("they pay you", T.purse() - was == 260 and T.told("The driver pays you $260") and good, T.notices() .. "; " .. what)
end)
T.case("help and damages, with a full wallet", function()
  begin(true) mark() local bank = vh.bank() T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.set("ev", {marks = {}, people = {}, kind = "breakdown"}) T.need("finish")("Helped", 100, 1) T.till(5000, function() return vh.bank() > bank end) T.ok("the thanks go into the account", vh.bank() > bank and not T.told("not paid"), T.notices())
  W.hit, W.sinceCar = car("the other car", -4, 0, {speed = 10.0}), 100 W.mine.speed = 0.0 mark() tick() bank = vh.bank() if not T.get("crash") then return T.ok("a crash", false) end
  T.need("settle")(T.get("crash")) T.ok("what they owe you, too", vh.bank() == bank + 260 and not T.told("no money on them"), T.notices())
end)

T.case("driving off after an accident", function()
  local function off(roll, officer)
    begin(true)
    bump() W.roll = roll
    if officer then walker("officer", -150, 0, {cop = true}) end
    W.mine.x = -100
    local was = T.purse() mark() tick()
    return paid(was)
  end
  local sum = off(.6)
  local good, what = deed(-4)
  T.ok("nobody saw it", sum == 0 and T.told("Nobody saw your plate") and good and T.sent("points") == 0, T.notices() .. "; " .. what)
  T.set("nextCrash", 0)
  sum = off(.4) good, what = deed(-6)
  T.ok("somebody noted your plate: $250 more", sum == 510 and T.told("Hit and run: somebody noted your plate. $510") and good, T.notices() .. "; paid $" .. sum .. ", " .. what)
  T.ok("and two points", T.sent("points") == 1 and select(2, T.sent("points")).points == 2)
  sum = off(.99, true)
  T.ok("an officer near sees it for certain", sum == 510 and T.sent("points") == 1, "paid $" .. sum)
  begin(true) economy(true) bump() W.roll = .4 W.mine.x = -100 local was = T.purse() mark() tick()
  local n, bill = T.sent("bill")
  T.ok("with Economy: a fine, no insurance", n == 1 and bill.amount == 510 and bill.kind == "fine" and paid(was) == 0)
  T.ok("the page: accidents / settled / drove off", T.says("Accidents / settled / drove off"):find("^%d+ / %d+ / %d+$") ~= nil, T.says("Accidents / settled / drove off"))
end)

T.case("an accident nobody settles", function()
  begin(true) local _, d = bump()
  T.need("crash").at = vh.ticks() - 90001 mark() tick()
  T.ok("a minute and a half: the driver gives up", not T.get("crash") and T.told("gave up waiting") and deed(), T.notices())
  begin(true) _, d = bump() T.need("crash").step = 14 T.need("crash").nextStep = 0 mark() tick()
  T.ok("a driver who does not get out drives on", not T.get("crash") and T.told("just drives on"), T.notices())
  begin(true) _, d = bump() d.dead = true mark() tick()
  T.ok("the driver dies", not T.get("crash") and T.told("Nobody left") and deed(-4), T.notices())
  begin(true) bump() clean() T.set("nextCrash", vh.ticks() + 5000) T.set("before", 10) W.sinceCar = 100 tick()
  T.ok("not the next one within seconds", T.get("crash") == nil)
end)

local function knock(more)                                   -- somebody on foot under your car, 10 m/s
  W.people = {}
  local q = walker("somebody", -5, 0, more)
  W.mine.speed, W.sincePerson, W.hit = 10.0, 60000, nil
  T.set("nextVictim", 0) T.set("nextWalkers", 0) T.set("walkers", {}) tick()      -- it remembers who is near
  W.hit, W.sincePerson = q, 100 mark() tick()
  W.sincePerson, W.mine.speed = 60000, 0.0
  return q
end
local function help(q) W.me.car, W.me.x, W.me.y = nil, q.x + 1, q.y tick() T.need("victim").since = vh.ticks() - 4001 mark() tick() end
T.case("you hit somebody, and help", function()
  begin(true)
  local q = knock()
  T.ok("it says what to do", T.get("victim") and T.told("Get out and help them") and W.marks == 1, T.notices())
  tick()
  T.ok("they wait", did("TASK_STAND_STILL", q) == 1)
  W.me.car, W.me.x = nil, -1.5 tick()
  T.ok("three and a half metres are too far", T.need("victim").since == nil)
  W.me.x = -4 tick() T.need("victim").since = vh.ticks() - 3000 tick()
  T.ok("three seconds are not enough", T.get("victim") ~= nil)
  local was, helped = T.purse(), T.need("moods").helped or 0
  help(q)
  T.ok("four: the doctor costs $400", paid(was) == 400 and T.told("$400 for the doctor") and not T.get("victim") and W.marks == 0, T.notices() .. "; paid $" .. paid(was))
  T.ok("a good deed, and the police stay away", deed(1) and T.sent("made_good") == 1)
  T.ok("they go on", did("TASK_WANDER_STANDARD", q) == 1 and T.need("moods").helped == helped + 1, T.says("People hit / helped"))
  W.me.car = W.mine economy(true) q = knock() W.me.car = nil economy(true)
  was = T.purse() help(q)
  local n, bill = T.sent("bill") local _, v = T.sent("car_claim")
  T.ok("the insurer pays the rest", v and v.sum == 350 and v.fault == "own", v and v.sum)
  T.ok("insured: a bill of $50", n == 1 and bill.amount == 50 and T.told("your insurance pays the rest") and paid(was) == 0, T.notices())
end)

T.case("you hit somebody, and they are dead", function()
  begin(true)
  local q = knock({dead = true})
  T.ok("it says so", T.get("victim") and T.told("they are dead"), T.notices())
  help(q)
  T.ok("called in: six points, and nobody thanks you", T.told("called it in and waited. $400") and select(2, T.sent("points")).points == 6 and deed(-4), T.notices())
  T.ok("nobody tells the dead what to do", did("TASK_WANDER_STANDARD") == 0 and did("CLEAR_PED_TASKS") == 0)
end)

T.case("you hit somebody, and drive off", function()
  begin(true) local q = knock()
  W.mine.x, W.roll = -100, .6 local was = T.purse() mark() tick()
  T.ok("nobody saw it", T.told("Nobody saw your plate") and paid(was) == 0 and deed(-8) and not T.get("victim"), T.notices())
  begin(true) knock() W.mine.x, W.roll = -100, .4 was = T.purse() mark() tick()
  local _, o = T.sent("offence") T.ok("and it is on your record", o and o.grade == 2 and o.seen == "witness" and o.due == 0 and o.paid == 1150, o and tostring(o.paid))
  T.ok("noted: $750 more and six points", T.told("noted your plate. $1150") and paid(was) == 1150 and select(2, T.sent("points")).points == 6 and deed(-10), T.notices() .. "; paid $" .. paid(was))
  begin(true) knock() walker("officer", -120, 0, {cop = true}) W.mine.x, W.roll = -100, .6 was = T.purse() mark() tick()
  T.ok("an officer who sees it comes after you", did("VI_RAISE_PLAYER_WANTED_LEVEL") == 1 and T.told("An officer saw it") and paid(was) == 0, T.notices())
  begin(true) knock() walker("officer", -120, 0, {cop = true, blind = true}) W.mine.x, W.roll = -100, .6 mark() tick()
  T.ok("one who does not see you does not", did("VI_RAISE_PLAYER_WANTED_LEVEL") == 0)
end)

T.case("when hitting somebody does not count", function()
  begin(true)
  local function none(what, more) T.set("victim", nil) knock(more) T.ok(what, T.get("victim") == nil) end
  W.stars = 1 none("while you are wanted") W.stars = 0
  W.mission = true pcall(T.set, "inMission", true) none("in a mission") W.mission = nil pcall(T.set, "inMission", false)
  none("a dog", {animal = true}) none("an officer", {cop = true}) none("somebody of the story", {story = true})
  T.set("victim", nil) knock() W.stars = 1 mark() tick()
  T.ok("the police come: it is theirs now", T.get("victim") == nil and deed() and T.notices() == "", T.notices()) W.stars = 0
  T.toggle("Hitting somebody has consequences", false) none("switched off")
end)

T.case("rush hour by the clock", function()
  begin()
  T.toggle("Rush hour", true)
  local CARS, PARKED = "SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", "SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME"
  for _, h in ipairs({{7, 1.6}, {9, 1.6}, {10}, {15}, {16, 1.6}, {18, 1.6}, {19}, {21}, {22, .7}, {0, .35}, {4, .35}, {5, .7}, {6, .7}}) do
    W.hour = h[1] T.set("nextHour", 0) T.wait(60) mark() T.wait(60)
    local n, a = did(CARS)
    local m, b = did(PARKED)
    T.ok(h[1] .. ":00", h[2] and n > 0 and m > 0 and a[1] == h[2] and b[1] == h[2] or not h[2] and n + m == 0, n > 0 and "x " .. a[1] or "as the game has it")
  end
  W.hour = 8 T.set("nextHour", 0) T.toggle("Rush hour", false) T.wait(60) mark() T.wait(60)
  T.ok("switched off: as the game has it", did(CARS) == 0)
end)

local function start(name) mark() T.press(name) return T.get("ev") end
local function top() return (T.task("event")) or "nothing at the top" end
local function over(points, reward)                          -- the event is over, with this deed and this reward
  local good, what = deed(points)
  local n, done_ = T.sent("world_event_done")
  return not T.get("ev") and good and T.purse() - 5000 == (reward or 0) and n == ((points or 0) > 0 and 1 or 0) and W.marks == 0, T.notices() .. "; $" .. T.purse() - 5000 .. ", " .. what .. (n == 1 and ", " .. done_.kind or "")
end
T.case("event: a broken-down car", function()
  begin() W.roll = .5
  T.slide("Chance that it is a trap", 0)
  local c, d = car("the car", -30, 0)
  local e = start("Broken-down cars")
  T.ok("it stops, the driver gets out", e and e.kind == "breakdown" and did("SET_VEHICLE_ENGINE_HEALTH", c) == 1 and did("TASK_LEAVE_VEHICLE", d) == 1 and W.marks == 1 and T.says("Now"):find("broke down", 1, true) ~= nil, T.says("Now"))
  d.car, d.x, d.y = nil, -30, 3
  W.me.x = -26.5 tick(2) T.need("ev").nearSince = vh.ticks() - 4000 tick()
  T.ok("four seconds are not enough", T.get("ev") ~= nil)
  local finished, helped, got = T.need("stats").done, T.need("stats").kinds.breakdown or 0, T.need("stats").earned
  T.need("ev").nearSince = vh.ticks() - 5001 mark() T.wait(60)
  T.ok("five: it runs again, $175", over(4, 175))
  T.ok("the engine, too", select(2, did("SET_VEHICLE_ENGINE_HEALTH", c))[2] == 1.0 and select(2, did("SET_VEHICLE_ENGINE_ON", c))[2] == true and did("TASK_ENTER_VEHICLE", d) == 1)
  local s = T.need("stats")
  T.ok("the page counts", s.done == finished + 1 and s.kinds.breakdown == helped + 1 and s.earned == got + 175 and T.says("Helped / missed"):find("^" .. s.done .. " /") ~= nil, T.says("Helped / missed") .. ", " .. T.says("Earned"))
  for _, p in ipairs({{100, 100, 227}, {0, 100, 122}, {50, 200, 350}, {50, 25, 43}}) do
    T.slide("Reward", p[2]) T.emit("reputation", {value = p[1]}) T.wait(150) T.purse(5000)
    d.car, W.me.x = c, 0 start("Broken-down cars") W.me.x = -27 T.wait(60) T.need("ev").nearSince = vh.ticks() - 5001 T.wait(60)
    T.near("reputation " .. p[1] .. ", reward " .. p[2] .. " %", T.purse() - 5000, p[3], 1)
  end
  local S = T.need("S") local was = S.wage S.wage = function(v) return v // 2 end T.later(function() S.wage = was end)
  T.slide("Reward", 100) T.emit("reputation", {value = 50}) T.wait(150) T.purse(5000) d.car, W.me.x = c, 0 start("Broken-down cars") W.me.x = -27 T.wait(60) T.need("ev").nearSince = vh.ticks() - 5001 T.wait(60) S.wage = was
  T.near("half of it while the money is balanced", T.purse() - 5000, 87, 1)
end)

T.case("event: a broken-down car that is a trap", function()
  begin()
  T.slide("Chance that it is a trap", 50) W.roll = .1
  local c, d = car("the car", -30, 0)
  local function trap() T.purse(5000) c.x, W.me.x, d.car, d.dead, d.fights = -30, 0, c, nil, nil start("Broken-down cars") d.car, d.x, d.y = nil, -30, 0 mark() T.wait(60) end
  trap()
  T.ok("from afar it looks like any other", did("TASK_COMBAT_PED") == 0 and T.says("Now"):find("broke down", 1, true) ~= nil)
  W.me.x = -23 T.wait(60)
  T.ok("near: the driver wants your money", did("TASK_COMBAT_PED", d) == 1 and T.told("It was a trap"), T.notices())
  mark() d.dead = true T.wait(60)
  T.ok("the robber is down", over(1, 100))
  trap() W.me.x = -23 T.wait(60) mark() W.me.x = 60 T.wait(60)
  T.ok("you get away", over(nil, 0))
  -- by chance: at most one of all mods who means harm in 45 minutes
  for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, "=stage") end
  local function chance() T.set("ev", nil) c.x, W.me.x, d.car, d.dead, d.fights = -30, 0, c, nil, nil T.mark() T.need("startEvent")(false, "breakdown") return T.get("ev") and T.get("ev").trap end
  T.ok("by chance: a trap, and the others hear that somebody means harm", chance() == true and T.sent("uninvited") == 1 and select(2, T.sent("uninvited")).harm == true)
  T.set("calledAt", -1e9, "=stage") T.ok("no second one after it: a real breakdown", chance() == false and T.sent("uninvited") == 0) T.set("ev", nil) T.set("harmAt", -1e9, "=stage")
end)

T.case("event: road rage", function()
  begin()
  local c, d = car("the car", -20, 0)
  local function rage() c.driver, d.car, d.dead, d.down, W.me.x, W.aim = d, c, nil, nil, 0, nil T.purse(5000) return start("Road rage") end
  rage() T.wait(60)
  T.ok("the car is stopped", did("BRING_VEHICLE_TO_HALT", c) >= 1 and top():find("^Road rage") ~= nil, top())
  for _ = 1, 2 do T.need("ev").nextStep = 0 T.wait(60) end
  T.ok("the driver is told to get out", did("TASK_LEAVE_ANY_VEHICLE", d) == 1)
  d.car, d.x, d.y = nil, -15, 0 mark() T.need("ev").nextStep = 0 T.wait(60)
  T.ok("and comes at you", did("TASK_COMBAT_PED", d) == 1)
  W.aim = d mark() T.need("ev").nextStep = 0 T.wait(60)
  T.ok("you point a gun: they think better of it", T.told("thinks better of it") and over(-1, 0))
  rage() d.car, d.x, d.y, d.down = nil, -5, 0, true mark() T.wait(60)
  T.ok("down: had enough", T.told("had enough") and over(nil, 0))
  rage() T.need("ev").tries, T.need("ev").nextStep = 14, 0 mark() T.wait(60)
  T.ok("does not get out: calmed down", T.told("calmed down") and over(nil, 0))
  rage() c.x = -130 mark() T.wait(60)
  T.ok("120 m away: gone", over(nil, 0))
end)

T.case("event: a hitchhiker", function()
  begin(true) W.mine.speed = 0.0
  T.slide("Chance that it is a trap", 0)
  local h = walker("the hitchhiker", -40, 5)
  local function pick() h.car, h.x, W.mine.x, W.mine.speed = nil, -40, 0, 0.0 T.purse(5000) start("Hitchhikers") W.mine.x = -38 T.wait(60) h.car = W.mine T.wait(60) mark() end
  W.full = true start("Hitchhikers")
  T.ok("no free seat: nobody", not T.get("ev") and T.told("Nobody suitable"), T.notices()) W.full = nil
  W.me.car = nil start("Hitchhikers")
  T.ok("without a car: nobody", not T.get("ev")) W.me.car = W.mine
  local e = start("Hitchhikers") T.wait(60)
  T.ok("somebody at the road", e and did("TASK_ENTER_VEHICLE") == 0 and top():find("needs a ride", 1, true) ~= nil, top())
  W.mine.x, W.mine.speed = -38, 5.0 T.wait(60)
  T.ok("driving past: they stay", did("TASK_ENTER_VEHICLE") == 0)
  W.mine.speed = 0.0 T.wait(60)
  T.ok("you stop next to them: they get in", did("TASK_ENTER_VEHICLE", h) == 1)
  h.car = W.mine T.wait(60)
  T.ok("the ride", T.says("Now"):find("at least 400 m", 1, true) ~= nil, T.says("Now"))
  W.mine.x = -430 T.wait(60)
  T.ok("392 m are not enough", T.get("ev") ~= nil)
  W.mine.x, W.mine.speed = -448, 12.0 T.wait(60)
  T.ok("nor without stopping", T.get("ev") ~= nil)
  W.mine.speed = 0.0 mark() T.wait(60)
  T.ok("410 m and a stop: $101", did("TASK_LEAVE_VEHICLE", h) == 1 and over(3, 101))
  pick() W.me.car, W.me.x = nil, -40 T.wait(60)
  T.ok("you get out: left behind", T.told("left the hitchhiker behind") and over(-1, 0)) W.me.car = W.mine
  pick() h.dead = true T.wait(60)
  T.ok("they die", over(-3, 0)) h.dead = nil
  T.slide("Chance that it is a trap", 50) W.roll = .1
  pick() W.mine.x, W.mine.speed = -240, 12.0 T.wait(60)
  T.ok("a robber asks for your money after 200 m", T.told("wants your money") and T.get("ev"), T.notices())
  mark() T.need("ev").asks = vh.ticks() - 12001 T.wait(60)
  T.ok("twelve seconds: $150 gone", T.told("takes your cash") and over(nil, -150))
  pick() W.mine.x, W.mine.speed = -240, 12.0 T.wait(60) mark() W.mine.speed = 0.0 T.wait(60)
  T.ok("you stop: thrown out", T.told("threw the robber out") and over(1, 0))
  pick() W.mine.x, W.mine.speed = -240, 12.0 T.wait(60) T.purse(40) mark() T.need("ev").asks = vh.ticks() - 12001 T.wait(60)
  T.ok("with $40 they take $40", T.purse() == 0, "$" .. T.purse())
end)

T.case("event: a car thief, and Police duty takes over", function()
  begin() W.roll = .5
  local c, d = car("the car", -30, 0) c.x, d.car, W.people = -30, c, {} T.purse(5000) T.mark() T.set("nextTell", 0)
  T.ok("it begins", start("Car thieves")) T.set("nextTell", 0) T.wait(80) local n, v = T.sent("event_running") T.ok("the others hear what, where, who and which car", n >= 1 and v.kind == "thief" and v.who == tostring(as(d)) and v.car == tostring(as(c)) and v.at and v.at.x == c.x, v and tostring(v.who))
  T.emit("event_take", {id = ID, kind = "rage", from = "police-duty"}) T.wait(60) T.ok("another event is meant: nothing", T.sent("event_given") == 0 and T.get("ev") ~= nil)
  local before = did("TASK_VEHICLE_DRIVE_WANDER", d) T.emit("event_take", {id = ID, kind = "thief", from = "police-duty"}) T.wait(60) n, v = T.sent("event_given")
  T.ok("handed over with the car: no order, no price", n == 1 and v.who == tostring(as(d)) and v.car == tostring(as(c)) and T.get("ev") == nil and did("TASK_VEHICLE_DRIVE_WANDER", d) == before and T.purse() == 5000, n)
end)
T.case("event: a car thief", function()
  begin() W.roll = .5
  local c, d = car("the car", -30, 0)
  local function thief() c.x, c.engine, d.car, d.dead, W.people = -30, nil, c, nil, {} T.purse(5000) local e = start("Car thieves") return e end
  local e = thief()
  local told, wheel = did("TASK_VEHICLE_DRIVE_WANDER", d)
  T.wait(60)
  T.ok("races off", e and told == 1 and wheel[3] >= 25 and top():find("stop the car", 1, true) ~= nil, top())
  c.engine = .5 T.wait(60)
  T.ok("half an engine still drives", T.get("ev") ~= nil)
  mark() c.engine = .2 T.wait(60)
  T.ok("the car is done: $300", T.told("You stopped the car thief") and did("TASK_FLEE_PED", d) == 1 and over(4, 300))
  local _, f = did("TASK_FLEE_PED", d)
  T.ok("runs, with the only two last values the game takes", f[3] == 0 and f[4] == 0)
  mark() local n, ms = soon()
  T.ok("and is let go later", n == 1 and ms == 15000 and did("SET_PED_KEEP_TASK", d) == 1)
  thief() local o = walker("officer", -40, 0, {cop = true}) d.car, d.x, d.y = nil, -32, 0 mark() T.wait(60)
  T.ok("an officer near: arrested, $150 more", did("TASK_ARREST_PED", o) == 1 and did("TASK_HANDS_UP", d) == 1 and did("TASK_FLEE_PED") == 0 and over(6, 450))
  local n, v = T.sent("suspect_ready")
  T.ok("the patrol car is asked for him", n == 1 and v.from == ID and v.mine == false and T.need("arrest").has(as(d)), T.says("Last arrest"))
  T.emit("suspect_state", {who = v.who, state = "refused", text = "no road near you"}) T.wait(1000)
  T.ok("it cannot come: the officer leads him off on foot", did("TASK_FOLLOW_TO_OFFSET_OF_ENTITY", d) >= 1 and T.says("Last arrest") == "led away on foot: no road near you", T.says("Last arrest"))
  d.unseen, d.x = true, -100 T.wait(900)
  T.ok("out of sight both are let go", did("SET_PED_KEEP_TASK", d) >= 1 and did("TASK_WANDER_STANDARD", o) >= 1 and not T.need("arrest").has(as(d)), T.says("Last arrest"))
  thief() c.engine = .2 walker("officer", c.x, 5, {cop = true}) mark() T.wait(60)
  _, v = T.sent("suspect_ready") T.ok("caught at the wheel: first out of the car, then the car is asked", v == nil and T.need("arrest").state(as(d)) == "out", T.says("Last arrest"))
  T.wait(500) d.car = nil T.wait(600) T.ok("asked now", (T.sent("suspect_ready")) == 1 and did("TASK_LEAVE_ANY_VEHICLE", d) >= 1, T.says("Last arrest"))
  thief() d.dead = true mark() T.wait(60)
  T.ok("the thief is dead: $150", over(1, 150))
  thief() c.x = -260 mark() T.wait(60)
  T.ok("250 m: got away", T.told("got away") and over(nil, 0))
end)

-- An accident of others: the scene of City services is played here, the test says what it answers.
local function scene(v) local _, o = T.sent("incident_open") if o then v.id, v.kind, v.at = o.id, o.kind, o.at T.emit("incident_state", v) T.wait(60) end return o end
local function wreck(roll)
  begin() W.roll = roll
  local c, d = car("the car", -60, 0)
  local e = start("Accidents of others")
  if e and not e.sealed then d.car, d.x, d.y = nil, -60, 2 end
  if e then e.started = vh.ticks() - 4000 end
  T.wait(100)
  return c, d, e
end
local function look() W.me.x, W.me.y = -60, 3 mark() T.wait(120) end
T.case("event: an accident of others, and nobody needs a doctor", function()
  local c, d, e = wreck(.1)
  T.ok("the car stands, the driver gets out", e and e.how == "shaken" and did("BRING_VEHICLE_TO_HALT", c) == 1 and did("TASK_LEAVE_VEHICLE", d) == 1 and W.marks == 1 and top():find("An accident ahead", 1, true) ~= nil, top())
  look()
  T.ok("they are only frightened", T.panel() ~= nil and T.panel().options[1].id == "sit" and T.sent("incident_open") == 0)
  T.answer("sit") T.wait(100)
  T.ok("a few words are enough, no ambulance", T.sent("incident_open") == 0 and over(3, 60), T.notices())
  soon() T.wait(60) local _, q = T.sent("service_ask")
  T.ok("and a tow truck is asked for their car", q ~= nil and q.kind == "tow" and q.car == tostring(e.car) and q.to == "away", q and tostring(q.car))
end)
T.case("event: an accident of others, somebody is hurt", function()
  local c, d, e = wreck(.4)
  look()
  T.answer("call") T.wait(100)
  local o = scene{state = "safe", police = "coming", fire_crew = "none", medic = "coming", hurt = 1, trapped = 0, fire = false, text = "An ambulance is on its way"}
  T.ok("you call: one scene for all of them", o and o.kind == "crash" and o.hurt == 1 and o.trapped == 0 and o.mine == true and o.who[1] == tostring(as(d)), o and tostring(o.who[1]))
  T.ok("the line says who comes", top():find("ambulance", 1, true) ~= nil, top())
  T.need("ev").nextTalk = 0 T.wait(100)
  T.ok("they ask you to stay", T.panel() ~= nil and T.panel().options[1].id == "stay") T.answer("stay") T.wait(100)
  mark()
  T.emit("incident_state", {id = o.id, state = "clear", police = "here", fire_crew = "none", medic = "done", hurt = 0, trapped = 0, fire = false, text = "The police clear the road"}) T.wait(100)
  T.ok("in good hands: $80, and you stayed", over(5, 80), T.notices())
  c, d, e = wreck(.4) look() T.answer("call") T.wait(100) scene{state = "refused", why = "switched off"} T.wait(100)
  T.ok("no services: a passer-by helps", T.get("ev") == nil and T.told("passer-by takes them") and T.sent("world_event_done") == 1, T.notices())
  c, d, e = wreck(.4) look() T.answer("call") T.wait(1800)
  T.ok("nobody answers at all: the same", T.get("ev") == nil and T.told("passer-by takes them"), T.notices())
end)
T.case("event: an accident of others, somebody is stuck", function()
  local c, d, e = wreck(.7)
  T.ok("the driver cannot get out", e and e.how == "stuck" and did("TASK_LEAVE_VEHICLE", d) == 0)
  c.speed = 2.0 mark() T.wait(1100) T.ok("the car is held where it stands", did("BRING_VEHICLE_TO_HALT", c) >= 1) c.speed = 0.0
  look() T.answer("pull") T.wait(100)
  T.ok("pulled out: worse than before", did("TASK_LEAVE_ANY_VEHICLE", d) == 1 and T.need("ev").worse == true and T.told("the leg is worse"), T.notices())
  d.car, d.x, d.y = nil, -60, 2 T.need("ev").nextTalk = 0 T.wait(100) T.answer("call") T.wait(100) mark()
  local v = {state = "clear", police = "none", fire_crew = "none", medic = "done", hurt = 0, trapped = 0, fire = false}
  v.id = T.need("ev").id T.emit("incident_state", v) T.wait(100)
  T.ok("and that costs you", over(1, 80), T.notices())
  c, d, e = wreck(.9)
  look() T.ok("it smells of fuel", T.panel() ~= nil and T.told("smells of fuel"), T.notices())
  T.answer("key") T.wait(100) T.need("ev").nearAt = vh.ticks() - 60000 T.wait(100)
  T.ok("the key is out: it does not burn", did("START_SCRIPT_FIRE") == 0 and T.told("nothing sparks"), T.notices())
  c, d, e = wreck(.9) look() T.answer("call") T.wait(100) scene{state = "safe", police = "coming", fire_crew = "coming", medic = "waiting", hurt = 1, trapped = 1, fire = false}
  mark() T.need("ev").nearAt = vh.ticks() - 60000 T.wait(100)
  local count, f = T.sent("incident_open")
  T.ok("left alone it burns, and the fire is told", did("START_SCRIPT_FIRE") == 1 and count == 1 and f.kind == "fire" and f.trapped == 1 and T.told("somebody is in it"), T.notices())
  T.need("ev").nextTalk = 0 T.wait(100) T.answer("pull") T.wait(100)
  T.ok("now pulling them out is right", T.need("ev").right == true and T.need("ev").worse == nil, T.notices())
  mark() T.press("End the event") T.wait(100)
  T.ok("ended by hand: the fire is out, the scene is called off", did("STOP_FIRE_IN_RANGE") == 1 and T.sent("incident_over") == 1 and T.get("ev") == nil)
end)
T.case("event: an accident of others, and you drive on", function()
  local c, d, e = wreck(.4)
  T.need("ev").started = vh.ticks() - 46000 mark() T.wait(100)
  local o = scene{state = "safe", police = "coming", medic = "coming", fire_crew = "none", hurt = 1, trapped = 0, fire = false}
  T.ok("never looked: somebody else calls, nothing is said against you", o and o.mine == false and T.sent("deed") == 0, T.notices())
  W.me.x = 200 T.wait(100) T.ok("out of sight: over", over(nil, 0), T.notices())
  c, d, e = wreck(.4) look() T.answer("go") T.wait(100) W.me.x = 40 mark() T.wait(100)
  T.ok("looked and left: the street has seen it", T.sent("incident_open") == 1 and select(2, T.sent("deed")).points == -3, T.notices())
  c, d, e = wreck(.4) look() d.dead = true mark() T.wait(100)
  T.ok("they die while you stand there", T.get("ev") == nil and T.told("did not make it"), T.notices())
  c, d, e = wreck(.4) mark()
  T.emit("duty_role", {from = "police-duty", role = "police", on = true}) T.wait(100)
  o = scene{state = "open", police = "you", medic = "waiting", fire_crew = "none", hurt = 1, trapped = 0, fire = false, text = "Secure the place"}
  T.ok("on duty it comes over the radio", o and o.mine == false and top():find("Secure the place", 1, true) ~= nil, top())
  look() T.ok("no small talk then: the work is your role's", T.need("ev").panel == nil and T.need("ev").met == nil)
  T.emit("duty_role", {from = "police-duty", role = "police", on = false})
end)

T.case("when events begin and end", function()
  begin()
  T.press("Start an event now")
  T.ok("an empty street", T.told("Nobody suitable") and not T.get("ev"), T.notices())
  local c, d = car("the car", -30, 0)
  T.slide("Chance that it is a trap", 0) T.slide("Time you have", 60)
  start("Broken-down cars") mark() T.press("Road rage")
  T.ok("one at a time", T.told("One is running") and T.need("ev").kind == "breakdown", T.notices())
  for _, s in ipairs({{0, "60 s", false}, {44.5, "16 s", false}, {45.5, "15 s", true}, {59.2, "1 s", true}}) do
    T.need("ev").started = vh.ticks() - s[1] * 1000 // 1 T.wait(40)
    local _, line = T.task("event")
    T.ok("the line at the top, " .. s[2] .. " left", line and line.left:find("broke down", 1, true) and line.right == s[2] and line.warn == s[3], line and line.right .. (line.warn and ", amber" or ""))
  end
  T.need("ev").started = vh.ticks() - 60001 mark() T.wait(60)
  T.ok("the time you have", T.told("Too late") and over(nil, 0))
  T.wait(1000)
  T.ok("the line is gone", T.task("event") == nil, top())
  d.car = c start("Broken-down cars") mark() T.press("End the event")
  T.ok("by hand", T.told("Event ended") and over(nil, 0))
  start("Broken-down cars") mark() T.emit("wanted_changed", {level = 1}) T.wait(150)
  T.ok("the police", T.told("The police came") and over(nil, 0))
  start("Broken-down cars") mark() W.me.dead = true T.wait(60)
  T.ok("you die", not T.get("ev")) W.me.dead = nil
  local function itself(what, yes)
    T.set("ev", nil) T.set("nextAt", vh.ticks()) mark() T.wait(60)
    T.ok(what, (T.get("ev") ~= nil) == yes, T.notices())
    T.set("ev", nil) W.marks = 0
  end
  local function long_ago() for _, k in ipairs({"calledAt", "harmAt", "restAt", "sceneAt"}) do T.set(k, -1e9, "=stage") end T.set("turns", {}, "=stage") end      -- as if nobody had come for long, and no trouble
  long_ago()
  itself("by itself when the time has come", true)
  T.emit("uninvited", {from = "friends"}) T.wait(60) itself("not while somebody who came to you is there", false)
  T.set("calledAt", vh.ticks() - 239000, "=stage") itself("nor within four minutes", false) T.set("calledAt", vh.ticks() - 241000, "=stage") itself("then again", true) long_ago()
  T.emit("job_on", {from = "city-jobs", id = "bus", on = true}) T.wait(60) itself("not at work", false) T.emit("job_on", {from = "city-jobs", id = "bus", on = false})
  T.emit("job_on", {from = "police-duty", id = "duty", on = true}) T.wait(60) itself("on police duty it is the work", true) T.emit("job_on", {from = "police-duty", id = "duty", on = false}) T.wait(60)
  T.emit("player_spawned", {why = "load"}) T.wait(60) itself("not right after a load", false) long_ago()
  W.stars = 1 itself("not while you are wanted", false) W.stars = 0
  W.mission = true itself("not in a mission", false) W.mission = nil
  for _, z in ipairs({{"Hamlet", -2830, -2880}, {"the other prison", -5070, 1710}}) do
    W.me.x, W.me.y, c.x, c.y = z[2] + 220, z[3], z[2] + 190, z[3] itself("not by chance in " .. z[1], false)
    start("Broken-down cars") T.ok("by hand in " .. z[1], T.get("ev") ~= nil) T.set("ev", nil)
    W.me.x, c.x = z[2] + 240, z[2] + 210 itself("outside its walls again", true)
  end
  W.me.x, W.me.y, c.x, c.y = 0, 0, -30, 0
  T.emit("event_running", {id = "another mod"}) T.wait(150) itself("not beside another mod's event", false) T.set("otherAt", -99999) long_ago()
  T.emit("menu_opened") T.wait(150) itself("not with the menu open", false) T.emit("menu_closed") T.wait(150)
  T.toggle("Events happen by themselves", false) itself("switched off", false) T.toggle("Events happen by themselves", true)
  for _, k in ipairs({"Broken-down cars", "Hitchhikers", "Car thieves", "Accidents of others"}) do T.toggle(k, false) end
  itself("only road rage left: nobody gets out for somebody on foot", false)
  W.me.car, W.mine.driver = W.mine, W.me itself("but for you at the wheel", true) T.ok("the others hear that he means harm", T.sent("uninvited") == 1 and select(2, T.sent("uninvited")).harm == true) long_ago()
  T.emit("uninvited", {from = "bounty", harm = true}) T.wait(60) T.set("calledAt", -1e9, "=stage") itself("not soon after another who meant harm", false) long_ago() W.me.car, W.mine.driver = nil, nil
  T.set("ev", nil) T.toggle("Road rage", false) itself("none left", false)
  for _, m in ipairs({.5, 15}) do
    T.slide("One about every", m)
    T.near("every " .. m .. " minutes, give or take", (T.need("nextAt") - vh.ticks()) / 60000, m, m * .31)
  end
end)

T.case("what the game answers", function()
  for name, k in pairs({["since you hit a car"] = "HIT_CAR", ["since you hit a person"] = "HIT_PERSON"}) do
    local ms = T.need("msSince")(T.need(k))
    T.game("the counter " .. name, ms ~= nil, tostring(ms))
  end
  -- a car on the move goes where its heading says: only true in radians
  local best
  T.till(20000, function()
    local list = {}
    for _, v in ipairs(vh.nearby_vehicles(120, 24)) do if vh.native("ENTITY::GET_ENTITY_SPEED", v) > 4 then list[#list + 1] = {v, vh.native("ENTITY::GET_ENTITY_COORDS", v, true)} end end
    T.wait(400)
    for _, e in ipairs(list) do
      if vh.native("ENTITY::DOES_ENTITY_EXIST", e[1]) then
        local to, h = vh.native("ENTITY::GET_ENTITY_COORDS", e[1], true), vh.native("ENTITY::GET_ENTITY_HEADING", e[1])
        local x, y = to.x - e[2].x, to.y - e[2].y
        local far = math.sqrt(x * x + y * y)
        if far > 1.5 then best = math.max(best or -1, (-math.sin(h) * x + math.cos(h) * y) / far) end
      end
    end
    return best and best > .9
  end)
  T.game("a moving car goes where its heading in radians says", best and best > .9, best and string.format("%.2f of 1", best) or "no car on the move")
end)

-- ---------------------------------------------------------------- what you can say at an accident, and who comes
local function beside(d)                                     -- both out, side by side
  d.car, d.x, d.y, W.me.car, W.me.x, W.me.y = nil, -4, 2, nil, -4, 3
  tick(2)
end
local function question(mine, ways)                          -- an accident with the question on the screen
  begin(true)
  T.toggle("Talk after an accident", true)
  local c, d = car("the other car", -4, 0, {speed = 0.0})
  W.hit, W.sinceCar = c, 100
  T.set("before", mine and 10 or 0) W.mine.speed = 0.0
  if not mine then c.speed = 10.0 end
  T.set("nextCrash", 0) mark() tick()
  W.sinceCar, c.speed = 60000, 0.0
  if ways then ways(d) end
  if T.get("crash") then beside(d) end
  return c, d, T.panel()
end
T.case("four ways to settle an accident", function()
  local _, d, p = question(true)
  T.ok("the driver asks who pays", p and p.options and #p.options == 4 and T.told("Who pays for that"), T.notices())
  T.ok("without an insurance and a witness both are grey", p and p.options and p.options[2].why ~= nil and p.options[4].why ~= nil)
  local before = T.purse() T.answer("pay") T.wait(100)
  local ok, how = deed(2) T.ok("you pay: $260", paid(before) == 260 and T.get("crash") == nil and ok, "$" .. paid(before) .. ", " .. how)

  economy(true) question(true, function() local c = T.get("crash") if c then c.insured = true end economy(true) end)
  T.ok("the choice: all of it now, or your share", T.panel() and T.panel().options[1].right == "$260" and T.panel().options[2].right == "$50")
  T.answer("pay") T.wait(100) T.ok("paid by yourself, the insurer never hears of it", T.sent("car_claim") == 0 and T.told("Settled: $260"), T.notices())
  question(true, function() T.get("crash").insured = true economy(true) end)
  before = T.purse() T.answer("insurance") T.wait(100)
  local _, b = T.sent("bill")
  T.ok("and the insurer counts it", T.sent("car_claim") == 1 and select(2, T.sent("car_claim")).sum == 210)
  ok, how = deed(1) T.ok("reported: your share comes as a bill", b and b.amount == 50 and paid(before) == 0 and ok, b and tostring(b.amount) .. ", " .. how or "no bill")

  question(true, function() W.roll = .9 end)
  before = T.purse() T.answer("argue") T.wait(100)
  ok, how = deed(2) T.ok("you argue, and the driver takes half of it", paid(before) == 130 and ok, "$" .. paid(before) .. ", " .. how)
  _, d = question(true, function() W.roll = 0 end)
  T.answer("argue") T.wait(100)
  ok, how = deed(-1) T.ok("or loses their temper", T.get("busy") and T.get("busy").what == "angry" and ok, how)

  question(true, function() walker("the witness", -10, 6) W.roll = .1 end)
  before = T.purse() T.answer("witness") T.wait(100)
  T.ok("the witness turns to you", did("TASK_TURN_PED_TO_FACE_ENTITY", W.people[1]) == 1)
  soon() T.wait(100)
  ok, how = deed(2) T.ok("and saw that it was you", T.told("you drove into the car") and paid(before) == 260 and ok, T.notices())
  question(false, function() walker("the witness", -10, 6) W.roll = .1 end)
  local cost = T.get("crash") and T.get("crash").cost or 0
  before = T.purse() T.answer("witness") T.wait(100) soon() T.wait(100)
  T.ok("hit by somebody, with a witness: a quarter more for you", cost > 0 and T.purse() - before == cost + cost // 4, "$" .. T.purse() - before .. " of $" .. cost)
end)
local function answerService(state) local _, v = T.sent("service_ask") if v then T.emit("service_state", {id = v.id, state = state, ped = "somebody"}) T.wait(60) end return v end
T.case("the police write it down", function()
  question(true, function() W.roll = .4 end)
  local before = T.purse() T.answer("argue") T.wait(100)
  local v = answerService("coming")
  T.ok("the driver calls the police, and a patrol car comes", v and v.kind == "patrol" and T.says("At the scene"):find("patrol car", 1, true) ~= nil, T.says("At the scene"))
  T.wait(1100) T.ok("the line at the top", (T.task("rescue") or ""):find("patrol car", 1, true) ~= nil, tostring(T.task("rescue")))
  answerService("working") soon() T.wait(100)
  T.ok("your fault: the damage and a fine", T.get("crash") == nil and paid(before) == 340 and T.sent("offence") == 1 and T.sent("service_done") == 1, "$" .. paid(before))
  question(true, function() W.roll = .4 end)
  before = T.purse() T.answer("argue") T.wait(100) soon() T.wait(100)
  T.ok("nobody comes: you settle it", T.get("crash") == nil and paid(before) == 260, "$" .. paid(before))
end)
T.case("somebody is badly hurt: one scene for police and medics", function()
  local function hard()
    begin(true) T.toggle("Ambulance and police at an accident", true)
    T.fakeVh("better", {running = function(id) return id == "city-services" end, level = function() end})
    local c, d = car("the other car", -4, 0, {speed = 0.0})
    W.hit, W.sinceCar, W.roll = c, 100, .1
    T.set("before", 20) W.mine.speed = 0.0 T.set("nextCrash", 0) mark() tick()
    W.sinceCar = 60000 beside(d) T.answer("help") T.wait(100)
    return d
  end
  local d = hard()
  local o = scene{state = "safe", police = "coming", medic = "coming", fire_crew = "none", hurt = 1, trapped = 0, fire = false, text = "Police and an ambulance are on their way"}
  T.ok("the scene is asked, no single ambulance", o and o.mine == true and o.who[1] == tostring(as(d)) and T.sent("service_ask") == 0, T.sent("service_ask"))
  T.ok("the page says it", T.says("At the scene"):find("Police and an ambulance", 1, true) ~= nil, T.says("At the scene"))
  T.wait(500) soon() T.wait(100) T.ok("no second patrol car either", T.sent("service_ask") == 0, T.sent("service_ask"))
  local before = T.purse()
  T.emit("incident_state", {id = o.id, state = "clear", police = "here", medic = "done", fire_crew = "none", hurt = 0, trapped = 0, fire = false}) T.wait(100)
  T.ok("looked after: it is settled", T.get("crash") == nil and paid(before) == 480, "$" .. paid(before))
  hard() scene{state = "refused", why = "somebody else needs them"}
  T.ok("the scene is taken: a single ambulance, as before", T.sent("service_ask") >= 1, T.sent("service_ask"))
  hard() T.wait(500)
  T.ok("nobody knows of scenes: the same", T.sent("service_ask") >= 1 and T.sent("incident_over") == 1, T.sent("service_ask"))
end)
T.case("somebody is badly hurt", function()
  local function hard()
    begin(true)
    T.toggle("Ambulance and police at an accident", true)
    T.fakeVh("better", {running = function(id) return id == "city-services" end, level = function() end})
    local c, d = car("the other car", -4, 0, {speed = 0.0})
    W.hit, W.sinceCar, W.roll = c, 100, .1
    T.set("before", 20) W.mine.speed = 0.0
    T.set("nextCrash", 0) mark() tick()
    W.sinceCar = 60000 beside(d)
    return c, d
  end
  hard()
  T.ok("the driver needs a doctor", T.told("I need a doctor"), T.notices())
  T.answer("help") T.wait(500)
  local v = answerService("coming")
  T.ok("an ambulance is on its way", v and v.kind == "ambulance" and T.says("At the scene"):find("ambulance", 1, true) ~= nil, T.says("At the scene"))
  answerService("working")
  local before = T.purse()
  T.ok("the paramedics look after them", T.says("At the scene"):find("look after", 1, true) ~= nil, T.says("At the scene"))
  W.after = {W.after[#W.after]} soon() T.wait(100)
  T.ok("then it is settled, and they are sent home", T.get("crash") == nil and paid(before) == 480 and T.sent("service_done") >= 1, "$" .. paid(before))
  hard() T.answer("help") T.wait(500)
  answerService("none")
  local _, h = T.sent("hospital_ask")
  T.ok("no ambulance of the city: the hospital is asked", h and h.who == "person", h and h.who or "nobody")
  if h then T.emit("hospital_state", {id = h.id, state = "none"}) T.wait(60) end
  T.ok("nobody at all: a passer-by helps", T.told("passer-by takes the driver") and T.get("crash") == nil, T.notices())
  hard() T.answer("help") T.wait(500) answerService("coming") W.me.x = 200 T.wait(1200) tick()
  T.ok("you leave: that is driving off", T.get("crash") == nil and T.sent("service_done") == 1, T.notices())
  local _, o = T.sent("offence") local _, m = T.sent("news")
  T.ok("noted: four points, a heavy entry, the news", select(2, T.sent("points")).points == 4 and o and o.grade == 2 and o.what:find("driver hurt", 1, true) ~= nil and m and m.text:find("left hurt", 1, true) ~= nil and deed(-10), T.notices())
  local l = T.need("after").get() T.ok("and the driver writes the next day", #l == 1 and l[1].way == "claim", #l)
  hard() T.answer("no") T.wait(100) W.roll = .9 W.me.x = 200 mark() tick()
  T.ok("nobody saw it: it stays with you", T.get("crash") == nil and T.sent("offence") == 0 and T.sent("points") == 0 and T.sent("news") == 1 and deed(-8), T.notices())
  hard() T.answer("no") T.wait(100) economy(false) W.me.x = 200 mark() tick() local _, b = T.sent("bill") _, o = T.sent("offence")
  T.ok("with Economy the fine is a bill of that entry", b and o and b.offence == o.id and b.amount == o.due and b.amount == 980, b and b.amount)
  hard() T.fakeVh("better", {running = function(id) return id == "economy" end, level = function() end}) T.need("crash").charged = true economy(false) W.me.x = 200 mark() tick() _, b = T.sent("bill")
  T.ok("an officer had written it down: only the damage is left to pay", T.sent("offence") == 0 and T.sent("points") == 0 and b and b.kind == "damage" and b.amount == 480, b and b.amount)
end)
T.case("an officer stops you for the crash: nothing twice", function()
  begin(true) bump() T.emit("stop_ask", {id = "s1", key = "hitcar", what = "hitting another vehicle", fine = 250}) T.emit("stop_state", {id = "s1", state = "coming"}) T.wait(60)
  W.mine.x = -100 mark() tick() T.ok("while they stop you nobody runs away", T.get("crash") ~= nil and T.sent("points") == 0, T.notices())
  T.emit("stop_state", {id = "s1", state = "over", result = "ticket"}) T.wait(60) tick()
  T.ok("their ticket is the only one", T.get("crash") == nil and T.sent("points") == 0 and T.sent("offence") == 0 and T.told("police have written the accident down"), T.notices())
  T.set("nextCrash", 0) W.mine.x, W.cars, W.roll = 0, {}, .4 bump() T.emit("stop_ask", {id = "s2", key = "hitcar"}) T.emit("stop_state", {id = "s2", state = "over", result = "ticket", fled = true}) T.wait(60)
  W.mine.x = -100 mark() tick() T.ok("who drives off from the officer as well is not done with it", T.sent("points") == 1, T.notices())
  T.set("nextCrash", 0) W.mine.x, W.cars = 0, {} bump() T.emit("stop_ask", {id = "s3", key = "speed", what = "speeding"}) T.emit("stop_state", {id = "s3", state = "over", result = "ticket"}) T.wait(60)
  W.mine.x = -100 mark() tick() T.ok("a stop for something else settles nothing", T.sent("points") == 1, T.notices())
  T.set("nextCrash", 0) W.mine.x, W.cars = 0, {} bump() T.emit("offence", {id = "p", from = "police-supremacy", what = "reckless driving", seen = "officer", grade = 2}) T.wait(60)
  W.mine.x = -100 mark() tick() T.ok("the same when Police Supremacy wrote it", T.sent("points") == 0 and T.told("written the accident down"), T.notices())
end)
local function park(more)                                    -- you hit a parked car with 10 m/s
  local c = car("a parked car", -4, 0, {speed = 0.0}) c.driver = nil for k, v in pairs(more or {}) do c[k] = v end
  W.hit, W.sinceCar = c, 100 T.set("before", 10) W.mine.speed = 0.0 T.set("nextCrash", 0) mark() tick() W.sinceCar = 60000
  return c
end
T.case("a parked car", function()
  begin(true) park() local d = T.get("dent")
  T.ok("it says what you can do", d and d.cost == 260 and T.told("leave a note") and W.marks == 1 and T.panel() ~= nil and T.says("Right now"):find("parked car", 1, true) ~= nil, T.notices())
  W.me.car, W.me.x = nil, -3 local was = T.purse() T.answer("use") T.wait(60)
  T.ok("a note: you pay for it, a good deed", T.get("dent") == nil and paid(was) == 260 and deed(2) and W.marks == 0 and T.sent("made_good") == 1, T.notices())
  W.me.car, W.me.x, W.cars = W.mine, 0, {} economy(true) park() economy(true) mark() T.answer("use") T.wait(60) local _, b = T.sent("bill")
  T.ok("insured: $50 as a bill, and the insurer counts it", b and b.amount == 50 and T.sent("car_claim") == 1, b and b.amount)
  T.set("insuredAt", -99999)
  local function off(roll) W.roll = roll W.mine.x = -100 mark() tick() W.mine.x, W.cars = 0, {} end
  W.cars = {} park() off(.1) T.ok("nobody near: only you know", T.get("dent") == nil and deed(-2) and #T.need("after").get() == 0, T.notices())
  walker("somebody", -10, 10) park() off(.9) T.ok("somebody near who did not look", deed(-2) and #T.need("after").get() == 0)
  W.area = "Test Town" park() off(.1) local l = T.need("after").get() T.ok("somebody near who did: noted, and nobody tells you", deed(-4) and #l == 1 and l[1].car == "Test Town" and T.sent("offence") == 0 and T.notices() == "", T.notices())
  was = T.purse() W.day = 11 mark() T.need("after").look() T.wait(60) local _, o = T.sent("offence")
  T.ok("the next day: the owner writes, and the police have it", o and o.grade == 1 and o.seen == "witness" and o.fine == 150 and paid(was) == 150 and T.told("My parked car") or T.told("drove into my car"), T.notices())
  T.mark() T.emit("contacts_ask", {}) T.wait(60) local _, c = T.sent("contacts") T.ok("in Contacts you can pay", c and c.list[1].sub == "You hit their parked car" and c.list[1].acts[1].act == "claim", c and c.list[1].sub)
  was = T.purse() T.emit("contact_call", {from = ID, id = l[1].id, act = "claim"}) T.wait(60) T.ok("paid: that is the end of it", paid(was) == 260 and #T.need("after").get() == 0, "$" .. paid(was))
  W.people = {} park({story = true}) T.ok("not a car of a mission or of another mod", T.get("dent") == nil)
  W.cars = {} T.need("mineOf")[tostring(as({name = "my old one"}))] = 1 park({name = "my old one"}) T.ok("not a car you drove yourself", T.get("dent") == nil)
  W.cars = {} W.stars = 1 park() T.ok("not while you are wanted", T.get("dent") == nil) W.stars = 0
  W.cars = {} park() T.emit("stop_ask", {id = "s9", key = "hitcar"}) T.emit("stop_state", {id = "s9", state = "over", result = "ticket"}) T.wait(60) W.people = {} walker("x", -10, 5) was = T.purse() off(.1)
  T.ok("the police wrote it down: the damage, no second fine", paid(was) == 260 and #T.need("after").get() == 0 and T.told("written the parked car down"), T.notices())
  park() W.mission = true T.wait(1200) T.ok("a mission: forgotten", T.get("dent") == nil) W.mission = nil
  T.toggle("Parked cars I hit", false) W.cars = {} park() T.ok("switched off", T.get("dent") == nil)
end)
T.case("a storm: nobody quarrels over a scratch", function()
  begin(true) T.emit("storm_state", {state = "on", name = "storm", level = 2}) T.wait(60)
  local c, d = car("x", -4, 0, {speed = 0.0}) W.hit, W.sinceCar = c, 100 T.set("before", 5) W.mine.speed = 0.0 T.set("nextCrash", 0) mark() tick()
  T.ok("a word about the weather, and both drive on", T.get("crash") == nil and T.told("The other driver") and did("TASK_VEHICLE_DRIVE_WANDER", d) == 1, T.notices())
  W.cars = {} bump() T.ok("a real crash is one all the same", T.get("crash") ~= nil) clean()
  W.cars, W.hit, W.mine.speed = {}, nil, 12.0 manners({0, 0, 0, 0, 100}) car("the one ahead", -30, 0) flash() T.ok("nobody loses their temper", T.get("busy") == nil)
  T.emit("storm_state", {state = "over"}) T.wait(60) flash() T.till(2500, function() return T.get("busy") end) T.ok("afterwards they do again", T.get("busy") and T.get("busy").what == "angry")
  T.emit("storm_state", {state = "on", level = 2}) T.wait(60) T.ok("a storm", T.need("blows")() == true) T.emit("storm_state", {state = "warning", level = 2}) T.wait(60) T.ok("a warning in between changes nothing", T.need("blows")() == true)
  T.emit("storm_state", {state = "calm", level = 0}) T.wait(60) T.ok("the end was missed and Storm season says calm: no storm", T.need("blows")() == false)
end)
T.case("letters and tickets belong to Jason or to Lucia", function()
  begin() local A, P = T.need("after"), T.need("parking") local who = "player_jason" T.fakeVh("model_name", function() return who end)
  local store = T.need("_ENV").vh.store local names = {"after", "after_jason", "after_lucia", "tickets", "tickets_jason", "tickets_lucia"}
  local before = {} for _, k in ipairs(names) do before[k] = store.get(k, nil) store.set(k, nil) end local had = T.get("whose")
  T.later(function() for _, k in ipairs(names) do store.set(k, before[k]) end T.set("whose", had) A.turn({}) P.turn({}, true) end)
  store.set("after", {{id = "old", name = "Pat", day = 1, way = "claim", sum = 200, did = {}}}) store.set("tickets", {5, 6})      -- as versions before 0.9 kept them
  T.set("whose", nil) T.need("whoTurn")()
  T.ok("an old save goes to the one who is played first", #A.get() == 1 and A.get()[1].id == "old" and store.get("after", nil) == nil and #store.get("tickets_jason", {}) == 2, #A.get())
  who = "player_lucia" T.need("whoTurn")() T.ok("Lucia gets no letters of his", #A.get() == 0 and #T.get("tickets", "=parking") == 0, #A.get())
  A.parked(300, "Test Town") who = "player_jason" T.need("whoTurn")() T.ok("and he none of hers", #A.get() == 1 and A.get()[1].id == "old" and #store.get("after_lucia", {}) == 1, #A.get())
end)
T.case("somebody on foot is looked after by a real ambulance", function()
  begin(true)
  T.toggle("Ambulance and police at an accident", true)
    T.fakeVh("better", {running = function(id) return id == "city-services" end, level = function() end})
  local p = walker("somebody", -3, 0)
  W.hit, W.sincePerson, W.mine.speed = p, 100, 8.0
  T.set("before", 8) mark() tick()
  W.sincePerson, W.mine.speed = 60000, 0.0
  if not T.ok("you hit somebody", T.get("victim") ~= nil, T.notices()) then return end
  W.me.car, W.me.x, W.me.y = nil, -3, 1
  tick() T.need("victim").since = vh.ticks() - 4001 tick() T.wait(500)
  T.ok("you stay, and the ambulance is called", answerService("coming") ~= nil and T.told("until somebody comes") and T.get("victim") ~= nil, T.notices())
  answerService("gone") tick() T.wait(60)
  local ok, how = deed(1) T.ok("in good hands", T.get("victim") == nil and T.told("in good hands") and ok, T.notices() .. ", " .. how)
end)
T.case("a car left in the road", function()
  begin(true)
  local parking = "=parking"
  T.set("tickets", {}, parking) T.set("told", 0, parking) T.set("parks", {}, parking)
  T.later(function() T.need("put")("tickets", {}) vh.store.set("parking.told", 0) T.set("tickets", {}, parking) T.set("told", 0, parking) end)
  T.fakeVh("road_near", function(p) return {x = W.beside and p.x + 6 or p.x + 1, y = p.y, z = p.z}, 90 end)
  local function getOut() W.me.car = W.mine T.wait(1100) W.me.car, W.me.x, W.me.y = nil, 60, 0 W.mine.driver = nil W.mine.speed = 0.0 T.wait(1100) local l = T.get("left", parking) if l then l.since = l.since - 5000 end T.wait(1100) W.mine.driver = W.me return l end
  local function rest(l, minutes) if l then l.since = l.since - minutes * 60000 end T.wait(1100) end
  local l = getOut()
  T.ok("it says so", l and l.bad == true and T.told("In 10 min there is a ticket") and T.says("Your parked car"):find("ticket in", 1, true) ~= nil, T.says("Your parked car"))
  local before = T.purse() rest(l, 9)
  T.ok("nine minutes: nothing yet", paid(before) == 0)
  rest(l, 1)
  T.ok("ten minutes: $60", paid(before) == 60 and T.told("Parking ticket"), "$" .. paid(before))
  rest(l, 15) T.ok("one ticket, not two, and no tow truck", paid(before) == 60 and T.sent("service_ask") == 0)
  W.me.car = W.mine T.wait(1100) T.ok("you see it when you get in", T.told("behind the wiper"), T.notices())
  W.beside = true l = getOut() T.ok("beside the road it is safe", l and l.bad == false and T.says("Your parked car") == "stands well", T.says("Your parked car")) W.beside = false
  T.set("parks", {{name = "Deco Parking", x = 10, y = 0, ground = 0}}, parking)
  l = getOut() T.ok("so it is in a car park", l and l.bad == false)
  T.fakeVh("better", {running = function(id) return id == "police-supremacy" end, level = function() end})
  T.set("parks", {}, parking) l = getOut() before = T.purse() rest(l, 10)
  local _, o = T.sent("offence")
  T.ok("with Police Supremacy it is an offence", o and o.what == "parking" and o.grade == 1 and o.fine == 60 and paid(before) == 0, o and o.what or "none")
  T.toggle("Being towed", true)
  T.set("parks", {{name = "Deco Parking", x = 400, y = 0, ground = 0}}, parking)
  rest(l, 10) T.ok("twice the time: a tow truck", T.sent("service_ask") >= 1)
  do local _, q = T.sent("service_ask") T.ok("it shall take this car and hand it back to us", q and q.car ~= nil and q.to == "asker", q and tostring(q.to))
    if l and q then T.emit("service_state", {id = q.id, state = "here", hook = true}) T.wait(60) T.ok("they are at it: hands off", l.towAt > vh.ticks() + 200000)
      T.emit("service_state", {id = "another", state = "none"}) T.wait(60) T.ok("another one's truck changes nothing", l.towAt > vh.ticks() + 200000)
      T.emit("service_state", {id = q.id, state = "none"}) T.wait(60) T.ok("nobody comes after all: as before", l.towAt < vh.ticks() + 2100) end end
  T.fakeVh("world_to_screen", function() return nil end)
  do local far = true T.fakeVh("road_near", function(p) if far then return nil end return {x = W.beside and p.x + 6 or p.x + 1, y = p.y, z = p.z}, 90 end) if l then l.towAt = vh.ticks() - 1 end T.wait(1100)
    T.ok("the car park is too far for its road to be known: later", did("SET_ENTITY_COORDS", W.mine) == 0 and l and l.towAt ~= nil and T.sent("service_done") == 1, l and tostring(l.towAt)) far = nil end
  local asked, given = 0, 0
  T.fakeVh("adopt", function(e) if e.who == W.mine then asked = asked + 1 end return true end) T.fakeVh("release", function(e) if e.who == W.mine then given = given + 1 end return true end)
  if l then l.towAt = vh.ticks() - 1 end T.wait(1100)
  local n, args = did("SET_ENTITY_COORDS", W.mine)
  T.ok("the menu keeps it on the street while it is locked", asked == 1 and given == 0, asked .. " times asked, " .. given .. " given back")
  T.ok("it stands at the car park, locked", n == 1 and args[2].x > 390 and did("SET_VEHICLE_DOORS_LOCKED", W.mine) == 1 and T.told("was towed"), T.notices())
  local _, t = T.sent("car_towed") T.ok("whoever keeps your cars hears of it", t and t.fee == 120 and t.key == "-902" and not t.paid and t.at.x > 390, t and t.fee)
  before = T.purse() T.answer("use") T.wait(100)
  T.ok("$120 and it is yours", paid(before) == 120 and select(2, did("SET_VEHICLE_DOORS_LOCKED", W.mine))[2] == 1, "$" .. paid(before))
  local _, u = T.sent("car_towed") T.ok("and that it is paid", u and u.paid == true)
  T.ok("and it is the game's again, once", given == 1, given .. " times")
end)
T.case("slow traffic for a reason", function()
  begin(false)
  T.set("jamDone", "") T.set("jam", nil) T.later(function() T.set("jamDone", "") T.set("jam", nil) end)
  T.toggle("Rush hour", true) T.toggle("Slow traffic with a reason", true)
  W.hour = 8 T.set("nextHour", 0) T.wait(200)
  local _, v = T.sent("news")
  T.ok("the news say where and why", v and v.kind == "traffic" and v.area == "Test Town" and T.says("Slow traffic"):find("Test Town", 1, true) ~= nil, T.says("Slow traffic"))
  local _, f = did("SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME") T.ok("a third more cars there", math.abs((f[1] or 0) - 2.08) < .01, tostring(f[1]))
  W.area = "Elsewhere" T.set("nextHour", 0) T.wait(200)
  _, f = did("SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME") T.ok("elsewhere the ordinary rush hour", math.abs((f[1] or 0) - 1.6) < .01 and T.sent("news") == 1, tostring(f[1]))
  W.hour = 12 T.set("nextHour", 0) T.wait(200) T.ok("noon: over", T.says("Slow traffic") == "nowhere")
end)

-- the last one: an old copy of the part stays reachable afterwards, and a case behind it might look into that
-- ---------------------------------------------------------------------------------------------------- the horn, a mission, the days after
T.case("your own horn", function()
  begin(true) manners({0, 100, 0, 0, 0}) W.mine.speed = 6.0 car("slow", -15, 0, {speed = 5.0}) T.wait(300)
  T.ok("nobody minds a horn that is not heard", did("SET_DRIVE_TASK_CRUISE_SPEED") == 0) W.horn = true T.wait(1400)
  T.ok("the car ahead hurries up", did("SET_DRIVE_TASK_CRUISE_SPEED", W.cars[1].driver) == 1, did("SET_DRIVE_TASK_CRUISE_SPEED"))
  T.wait(1500) T.ok("held down it counts once", did("SET_DRIVE_TASK_CRUISE_SPEED") == 1, did("SET_DRIVE_TASK_CRUISE_SPEED"))
end)
T.case("a mission begins in the middle", function()
  begin() local p = walker("Pat", 3, 0) T.set("victim", {ped = as(p), at = vh.ticks(), nextStep = 0, cost = 200}) W.mission = true T.wait(1200)
  T.ok("nobody runs after you for it", T.get("victim") == nil and T.sent("deed") == 0 and T.sent("bill") == 0 and T.sent("points") == 0, T.notices()) W.mission = false
  T.set("victim", {ped = as(p), at = vh.ticks(), nextStep = 0, cost = 200}) T.emit("player_spawned", {}) T.wait(60) T.ok("nor after a load", T.get("victim") == nil and T.sent("deed") == 0, T.notices())
end)
T.case("whoever you hit writes a day later", function()
  begin() local A = T.need("after") local env = T.need("_ENV") local was = env.vh.better T.later(function() env.vh.better = was end) env.vh.better = {running = function(id) return id == "phone" end}
  local p = walker("Pat", 3, 0) W.day = 10 A.keep(as(p), "helped", 400) A.look() T.ok("not on the same day", T.sent("mail") == 0 and #A.get() == 1, #A.get())
  W.day = 11 A.look() T.wait(60) local c, m = T.sent("mail") T.ok("a letter from the hospital", c == 1 and m.subject == "From my hospital bed", m and m.subject)
  T.mark() T.emit("contacts_ask", {}) T.wait(60) local _, l = T.sent("contacts") T.ok("in Contacts you can make it good", l and l.from == ID and #l.list[1].acts == 3, l and #l.list)
  local e = A.get()[1] local before = T.purse() T.mark() T.emit("contact_call", {from = ID, id = e.id, act = "flowers"}) T.wait(60)
  T.ok("flowers: $30, and you know them", paid(before) == 30 and T.sent("known_add") == 1 and deed(2), "$" .. paid(before))
  before = T.purse() T.emit("contact_call", {from = ID, id = e.id, act = "flowers"}) T.wait(60) T.ok("once", paid(before) == 0, "$" .. paid(before))
  W.day = 15 A.look() T.ok("after four days it is closed", #A.get() == 0 and T.sent("bill") == 0, #A.get())
  A.keep(as(p), "claim", 900) W.day = 16 T.mark() A.look() T.wait(60) _, m = T.sent("mail") T.ok("you drove off: a lawyer", m and m.text:find("$450", 1, true) ~= nil, m and m.text)
  e = A.get()[1] T.emit("contact_call", {from = ID, id = e.id, act = "sorry"}) T.wait(60) T.ok("sorry takes a quarter off", e.sum == 337, e.sum)
  before = T.purse() T.mark() T.emit("contact_call", {from = ID, id = e.id, act = "claim"}) T.wait(60) T.ok("paid, and forgotten", paid(before) == 337 and #A.get() == 0 and T.sent("made_good") == 1, "$" .. paid(before))
  A.keep(as(p), "claim", 400) W.day = 17 A.look() W.day = 21 before = T.purse() A.look() T.ok("not paid: a quarter more", paid(before) == 250 and #A.get() == 0, "$" .. paid(before))
  T.toggle("They write to me afterwards", false) A.keep(as(p), "helped", 400) T.ok("switched off nobody writes", #A.get() == 0) T.toggle("They write to me afterwards", true)
end)

T.case("what a second costs: an event is looked at five times a second, a mission once, the horn key is one question", function()
  begin(true)
  local count = {}
  local function counting(name) local was = ASK[name] ASK[name] = function(...) count[name] = (count[name] or 0) + 1 return was(...) end T.later(function() ASK[name] = was end) end
  counting("GET_VEHICLE_ENGINE_HEALTH") counting("PLAYER_PED_ID") counting("IS_CONTROL_PRESSED")
  local asked = 0 T.fakeVh("mission", function() asked = asked + 1 return false end)
  for i = 1, 6 do car("car " .. i, -20 - i * 6, 0) end
  -- by the clock: forty waits are two seconds here and four in the game, where a picture of the mods takes up to a tenth of a second
  local function spell() local from = vh.ticks() for _ = 1, 40 do T.wait(50) end return (vh.ticks() - from) / 1000 end
  count, asked = {}, 0 local took = spell()
  T.ok("two seconds at the wheel: whether a mission runs is asked once a second, not at every look", asked <= took + 2, string.format("%d in %.1f s", asked, took))
  T.ok("the horn key is asked ten times a second, and only a pressed key asks who sits at the wheel", (count.IS_CONTROL_PRESSED or 0) >= took * 6 and (count.IS_CONTROL_PRESSED or 0) <= took * 11 + 2 and (count.PLAYER_PED_ID or 0) <= took * 10, string.format("%d / %d in %.1f s", count.IS_CONTROL_PRESSED or 0, count.PLAYER_PED_ID or 0, took))
  pcall(T.set, "stepEvery", 200) T.ok("a thief", T.need("startEvent")(true, "thief"))
  count = {} took = spell() local looks = count.GET_VEHICLE_ENGINE_HEALTH or 0
  T.ok("an event for two seconds, forty frames: looked at five times a second", T.get("ev") ~= nil and looks >= took * 3.4 and looks <= took * 5 + 2, string.format("%d in %.1f s", looks, took))
  local _, line = T.task("event") T.ok("and the line at the top stays", line ~= nil and line.left == "A car thief races off: stop the car", line and line.left)
end)
T.case("who sets how many cars drive: said to the others, not in a mission, not in a storm", function()
  begin()
  local CARS = "SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME"
  T.toggle("Rush hour", false) W.hour = 8 T.set("nextHour", 0) mark() T.wait(80) local n, v = T.sent("rush_hour")
  T.ok("the rush hour is off: the others hear that the cars are theirs", n >= 1 and v.on == false and v.from == ID and did(CARS) == 0, n)
  T.toggle("Rush hour", true) T.set("nextHour", 0) mark() T.wait(80) n, v = T.sent("rush_hour") local _, f = did(CARS)
  T.ok("on: said, and more cars at eight", n >= 1 and v.on == true and f[1] == 1.6, tostring(f[1]))
  T.emit("storm_state", {state = "on", level = 3}) T.wait(60) mark() T.wait(80) _, f = did(CARS) T.ok("in a storm there is no rush hour", f[1] == 0.4, tostring(f[1]))
  T.emit("storm_state", {state = "over"}) T.wait(60) mark() T.wait(80) _, f = did(CARS) T.ok("afterwards there is again", f[1] == 1.6, tostring(f[1]))
  W.mission = true T.wait(1100) mark() T.wait(80) T.ok("a mission has the game's own number of cars", did(CARS) == 0, did(CARS)) W.mission = false T.wait(1100) mark() T.wait(80)
  T.ok("after it the rush hour is back", did(CARS) > 0)
  T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  T.emit("mode_on", {from = "test", on = true}) T.wait(1100) mark() T.wait(80) T.ok("a mode of its own sets how many cars there are", did(CARS) == 0, did(CARS))
  T.emit("mode_on", {from = "test", on = false}) T.wait(1100) mark() T.wait(80) T.ok("and gives them back", did(CARS) > 0)
  T.toggle("Rush hour", false) mark() T.emit("player_spawned", {}) T.wait(60) T.ok("after a load Storm season is asked what the sky does", T.sent("storm_ask") == 1, T.sent("storm_ask"))
end)
T.case("money that is refused waits, and what is taken is told", function()
  begin(true) local env = T.need("_ENV") local store = env.vh.store local had = store.get("owed", nil) local list = T.need("owed") for i = #list, 1, -1 do list[i] = nil end
  T.later(function() local l = T.need("owed") for i = #l, 1, -1 do l[i] = nil end store.set("owed", had) end)
  local add, bank = vh.cash_add, vh.bank_add T.fakeVh("cash_add", function() return false, "full" end) T.fakeVh("bank_add", function() return false, "not now" end)
  T.set("ev", {marks = {}, people = {}, kind = "breakdown"}) mark() T.need("finish")("Helped", 100, 1)
  T.ok("neither the wallet nor the account takes the thanks: they wait, and that is said", #T.need("owed") == 1 and T.need("owed")[1].sum == 100 and T.told("they wait until your wallet takes them") and T.sent("income") == 0, T.notices())
  W.hit, W.sinceCar = car("the other car", -4, 0, {speed = 10.0}), 100 W.mine.speed = 0.0 mark() tick() if not T.get("crash") then return T.ok("a crash", false) end
  T.need("settle")(T.get("crash")) T.ok("what a driver owes you waits as well: it was not their wallet that was empty", #T.need("owed") == 2 and T.need("owed")[2].sum == 260 and not T.told("no money on them") and T.told("It waits until your wallet takes it"), T.notices())
  T.ok("both are in the store", type(store.get("owed", nil)) == "table" and #store.get("owed", nil) == 2)
  T.fakeVh("cash_add", add) T.fakeVh("bank_add", bank) local was = T.purse() mark() T.wait(20500) T.ok("the first comes when the wallet takes it", T.purse() == was + 100 and #T.need("owed") == 1 and T.sent("income") == 1 and T.told("that waited are yours now"), T.notices())
  T.wait(20500) T.ok("then the second, and none twice", T.purse() == was + 360 and #T.need("owed") == 0, "$" .. T.purse() - was) T.wait(20500) T.ok("nothing more", T.purse() == was + 360)
  begin(true) T.purse(100) bump() W.roll = .4 W.mine.x = -100 mark() tick() local n, e = T.sent("expense")
  T.ok("a fine without Economy: the account book hears what was really taken", T.purse() == 0 and n == 1 and e.sum == 100 and e.kind == "fine", n == 1 and e.sum or n)
  begin(true) T.purse(0) T.set("nextCrash", 0) bump() W.roll = .4 W.mine.x = -100 mark() tick() T.ok("an empty wallet: nothing is taken, nothing is told", T.sent("expense") == 0 and T.purse() == 0)
end)
T.case("a mission and an event you started yourself", function()
  begin() local c, d = car("the car", -30, 0) T.slide("Chance that it is a trap", 0)
  W.mission = true mark() T.press("Broken-down cars") T.ok("not started in a mission, and the reason is said", T.get("ev") == nil and T.told("Not during a mission"), T.notices()) W.mission = false T.wait(1100)
  T.press("Broken-down cars") T.ok("outside one it starts", T.get("ev") ~= nil and T.get("ev").wished == true) mark() W.mission = true T.wait(1200)
  T.ok("a mission begins: it ends without a word, and the driver is let go", T.get("ev") == nil and W.marks == 0 and T.sent("deed") == 0 and did("SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", d) >= 1, T.notices()) W.mission = false
  local w, wd = car("the wreck", -80, 0) W.cars = {w} W.roll = .5 T.press("Accidents of others") local e = T.get("ev") if not e then return T.ok("an accident of others", false) end
  mark() T.emit("player_spawned", {}) T.wait(60) local n, a = did("SET_ENTITY_HEALTH", wd) T.ok("a load in the middle: whoever was hurt for it is not left hurt", T.get("ev") == nil and n == 1 and a[2] == 200, n == 1 and a[2] or n)
end)
T.case("the part goes off in the middle", function()
  T.later(function() if not runs() then turn(true) end end)
  begin(true)
  local c, d = bump()
  local a, b = car("another one", -30, 0)
  T.set("busy", {ped = as(b), car = as(a), speed = 12.0, step = 0, what = "brake", till = vh.ticks() + 9000})
  T.ok("an accident and a driver who brakes", T.get("crash") and W.marks == 1)
  T.toggle("Rush hour", true) T.wait(100)
  mark() turn(false)
  do local n, v = T.sent("rush_hour") T.ok("the rush hour ends with the part: the cars are the others' again", n >= 1 and v.on == false and v.from == ID, n) end
  T.ok("both drive on, the marker is gone", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1 and did("TASK_VEHICLE_DRIVE_WANDER", b) == 1 and W.marks == 0, did("TASK_VEHICLE_DRIVE_WANDER") .. " told, " .. W.marks .. " markers")
  turn(true)
  T.ok("on again: all calm", T.says("Right now") == "All calm" and T.get("crash") == nil)
end)
-- Stories over several parts: the others are switched on for them, and what they keep is borrowed and put back.
local function borrow(name, from, v) local was = T.get(name, from) T.set(name, v, from) T.later(function() T.set(name, was, from) end) return v end
local function with(...) for _, id in ipairs({...}) do T.part(id) local v = T.need("_ENV", "=" .. id).vh local was = rawget(v, "mission") v.mission = function() return false end T.later(function() v.mission = was end) end T.wait(100) end
local function lines() local r = T.get("rec", "=diary") return r and table.concat(r.lines, " | ") or "" end      -- the diary of today
T.case("story: an accident, a letter from the hospital, flowers, and a name you know", function()
  begin() with("phone", "conversations", "planner") local A = T.need("after") borrow("rec", "=diary", nil)
  local mails = T.keep(T.need("mails", "=phone")) local p = walker("Pat", 3, 0) W.day = 10 A.keep(as(p), "helped", 400) W.day = 11 A.look() T.wait(100)
  T.ok("the letter lies in Mail", mails[1] ~= nil and mails[1].subject == "From my hospital bed", mails[1] and mails[1].subject)
  local e = A.get()[1] T.mark() T.emit("contact_call", {from = ID, id = e.id, act = "flowers"}) T.wait(150) local _, k = T.sent("known_add")
  local found for _, r in ipairs(T.need("list", "=known")) do if k and r.name == k.name then found = r end end T.ok("Conversations knows them now", found ~= nil, k and k.name)
  T.later(function() local l = T.need("list", "=known") for i = #l, 1, -1 do if l[i] == found then table.remove(l, i) end end end)
  local rec = T.get("rec", "=diary") T.ok("and the diary has it", rec ~= nil and #rec.deeds >= 1, rec and #rec.deeds)
end)

-- ---- the second look at how people react, 2026-12-31: the deed stays where it was, and nobody stays in your car
T.case("you drive off: it is told where it happened, not where you are by now", function()
  begin(true) bump() W.roll = .6 W.mine.x = -100 mark() tick()
  local _, v = T.sent("deed") T.ok("the accident", v and v.at and v.at.x == -4, v and v.at and v.at.x)
  begin(true) park() W.roll = .1 W.mine.x = -100 mark() tick() _, v = T.sent("deed")
  T.ok("a parked car, nobody near: nobody saw it", v and v.at.x == -4 and v.seen == "nobody", v and v.seen)
  begin(true) walker("somebody", -10, 10) park() W.roll = .1 W.mine.x = -100 mark() tick() _, v = T.sent("deed")
  T.ok("somebody near saw it", v and v.seen == "witness", v and v.seen)
end)
T.case("the other driver is in a scene of ours", function()
  begin(true) local c, d = bump() T.wait(60) local _, v = T.sent("person_held") T.ok("no other mod takes them", v and v.on == true and v.who == tostring(as(d)), v and v.who)
  talk(d) T.wait(60) _, v = T.sent("person_held") T.ok("and afterwards they are free", v and v.on == false, v and tostring(v.on))
  begin(true) W.mine.speed = 0.0 T.slide("Chance that it is a trap", 0) local h = walker("the hitchhiker", -40, 5) T.emit("person_held", {who = tostring(as(h)), from = "conversations", on = true}) T.wait(60)
  start("Hitchhikers") T.ok("whom another mod has does not wait for a ride", not T.get("ev"), T.notices()) T.emit("person_held", {who = tostring(as(h)), from = "conversations", on = false}) T.wait(60)
end)
T.case("a hitchhiker, and the ride ends in the middle", function()
  begin(true) W.mine.speed = 0.0 T.slide("Chance that it is a trap", 0)
  local h = walker("the hitchhiker", -40, 5) start("Hitchhikers") W.mine.x = -38 T.wait(60) h.car = W.mine T.wait(60) T.ok("they sit beside you", T.need("ev").inside == true)
  mark() T.need("finish")("The police came, the event is over") T.ok("they get out, and do not stay in your car for ever", did("TASK_LEAVE_VEHICLE", h) == 1, did("TASK_LEAVE_VEHICLE", h))
end)
T.case("a gun on the road", function()
  begin(true) local c, d = bump() d.car, d.x, d.y, W.me.car, W.me.x, W.me.y = nil, -4, 2, nil, -4, 6
  W.aim = d mark() tick() T.ok("a look over the sights is no threat", T.get("crash") ~= nil) T.wait(600) tick()
  T.ok("the driver runs", not T.get("crash") and did("TASK_FLEE_PED", d) == 1 and T.told("runs from your gun") and deed(-5), T.notices())
  T.ok("and remembers your plate", #T.need("after").get() == 1 and T.need("after").get()[1].way == "claim", #T.need("after").get())
  begin(true) W.mine.speed = 0.0 T.slide("Chance that it is a trap", 0) local h = walker("the hitchhiker", -20, 5) W.me.car, W.me.x = W.mine, 0 start("Hitchhikers") W.aim = h T.wait(700)
  T.ok("nor does anybody want a ride with a gun", not T.get("ev") and did("TASK_FLEE_PED", h) == 1, T.notices()) W.aim = nil
end)
