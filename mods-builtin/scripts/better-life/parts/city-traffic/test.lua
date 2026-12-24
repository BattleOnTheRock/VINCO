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
  GET_CLOCK_YEAR = function() return 2026 end, GET_CLOCK_MONTH = function() return 4 end, GET_CLOCK_DAY_OF_MONTH = function() return W.day or 10 end, GET_CLOCK_MINUTES = function() return 0 end,
  GET_ENTITY_HEALTH = function(e) return e.who.health or 200 end, GET_ENTITY_MAX_HEALTH = function() return 200 end,
  IS_PED_CUFFED = function(e) return e.who.cuffed == true end, IS_ENTITY_ON_SCREEN = function(e) return not e.who.unseen end,
  _0x344BA8917949F47F = function() return W.sinceCar end, _0xA165B007F6008060 = function() return W.sincePerson end,
}
local TOLD = {}                                              -- what the mod may tell them, nothing else
for name in ([[SET_VEHICLE_FULLBEAM SET_DRIVE_TASK_MAX_CRUISE_SPEED SET_DRIVE_TASK_CRUISE_SPEED BRING_VEHICLE_TO_HALT TASK_VEHICLE_CHASE
  TASK_VEHICLE_DRIVE_TO_COORD TASK_VEHICLE_DRIVE_WANDER TASK_ENTER_VEHICLE TASK_LEAVE_VEHICLE TASK_LEAVE_ANY_VEHICLE TASK_COMBAT_PED TASK_FLEE_PED
  SET_VEHICLE_DOORS_LOCKED SET_ENTITY_COORDS SET_ENTITY_HEADING SET_ENTITY_AS_MISSION_ENTITY TASK_HANDS_UP TASK_ARREST_PED CUFF_PED UNCUFF_PED TASK_GO_TO_ENTITY TASK_FOLLOW_TO_OFFSET_OF_ENTITY TASK_WANDER_STANDARD TASK_STAND_STILL TASK_TURN_PED_TO_FACE_ENTITY CLEAR_PED_TASKS CLEAR_ENTITY_LAST_DAMAGE_ENTITY
  SET_BLOCKING_OF_NON_TEMPORARY_EVENTS SET_PED_KEEP_TASK SET_VEHICLE_ENGINE_HEALTH SET_VEHICLE_ENGINE_ON VI_RAISE_PLAYER_WANTED_LEVEL
  SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME]]):gmatch("%S+") do TOLD[name] = true end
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
local function clean() T.need("arrest").stop() T.need("scene").stop() T.need("parking").stop() for _, k in ipairs({"busy", "crash", "victim", "ev", "block"}) do T.set(k, nil) end end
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
  T.keep(T.need("copModel")) T.keep(T.need("count")) T.keep(T.need("moods")) T.keep(T.need("stats")) T.keep(T.need("stats").kinds)
  for k, v in pairs({reputation = 50, nextFlash = 0, flashing = false, nextCrash = 0, nextVictim = 0, nextSiren = 0, before = 0, insured = false, insuredAt = -99999, otherAt = -99999, menuOpen = false}) do
    local was = T.get(k) T.set(k, v) T.later(function() T.set(k, was) end)
  end
  for _, k in ipairs({"talk", "prompt"}) do T.fakeVh(k, function(o) o.ped, o.entity = nil, nil return vh[k](o) end) end      -- the people here are tables
  T.fakeVh("story_person", function() return false end)
  T.fakeVh("street", function() return nil, nil, W.area or "Test Town" end)
  T.toggle("Talk after an accident", false) T.toggle("Ambulance and police at an accident", false) T.toggle("Slow traffic with a reason", false)      -- the short way, unless a case wants them
  T.set("seen", {}) T.set("moved", {}) T.set("walkers", {}) T.set("nextAt", vh.ticks() + 3600000)
  T.later(function() clean() T.set("nextAt", 0) end)
  clean() T.purse(5000) mark()
end
local function soon(fn) local list = W.after W.after = {} for _, a in ipairs(list) do a[2]() end return #list, list[1] and list[1][1] end
local function manners(odds) local m = T.keep(T.need("MANNERS")[2][2]) for i = 1, 5 do m[i] = odds[i] end end
local function flash() T.set("nextFlash", 0) T.key("Flash the car ahead") T.wait(1700) end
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
  tick() mark() T.need("block").since = vh.ticks() - 7001 tick() T.wait(1100)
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
  W.mission = true none("not in a mission") W.mission = nil
  W.mine.siren = true none("not with the siren on") W.mine.siren = nil
  clean() W.cars = {} car("a police car", -4, 0).driver.cop = true W.hit, W.sinceCar = W.cars[1], 100 T.set("before", 10) tick()
  T.ok("not a police car", T.get("crash") == nil)
  clean() W.cars = {} local e = car("a parked car", -4, 0) e.driver = nil W.hit, W.sinceCar = e, 100 T.set("before", 10) tick()
  T.ok("not a parked car", T.get("crash") == nil)
  T.toggle("Accidents have to be settled", false) none("switched off")
  T.toggle("Accidents have to be settled", true)
  T.ok("switched on again", cost(10) == 260)
end)

T.case("an accident with the Economy mod, and without money", function()
  begin(true)
  local _, d = bump()
  T.emit("economy", {papers = {insured = true}}) T.wait(150)
  local was = T.purse() talk(d)
  T.ok("insured: $50 are yours", paid(was) == 50 and T.told("your insurance pays, $50"), T.notices() .. "; paid $" .. paid(was))
  W.me.car = W.mine _, d = bump()
  T.emit("economy", {papers = {insured = false}}) T.wait(150)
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
  begin(true) bump() W.roll = .4 T.emit("economy", {papers = {insured = true}}) T.wait(150) W.mine.x = -100 local was = T.purse() mark() tick()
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
  W.me.car = W.mine q = knock()
  T.emit("economy", {papers = {insured = true}}) T.wait(150)
  was = T.purse() help(q)
  local n, bill = T.sent("bill")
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
  W.mission = true none("in a mission") W.mission = nil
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
  itself("by itself when the time has come", true)
  W.stars = 1 itself("not while you are wanted", false) W.stars = 0
  W.mission = true itself("not in a mission", false) W.mission = nil
  for _, z in ipairs({{"Hamlet", -2830, -2880}, {"the other prison", -5070, 1710}}) do
    W.me.x, W.me.y, c.x, c.y = z[2] + 220, z[3], z[2] + 190, z[3] itself("not by chance in " .. z[1], false)
    start("Broken-down cars") T.ok("by hand in " .. z[1], T.get("ev") ~= nil) T.set("ev", nil)
    W.me.x, c.x = z[2] + 240, z[2] + 210 itself("outside its walls again", true)
  end
  W.me.x, W.me.y, c.x, c.y = 0, 0, -30, 0
  T.emit("event_running", {id = "another mod"}) T.wait(150) itself("not beside another mod's event", false) T.set("otherAt", -99999)
  T.emit("menu_opened") T.wait(150) itself("not with the menu open", false) T.emit("menu_closed") T.wait(150)
  T.toggle("Events happen by themselves", false) itself("switched off", false) T.toggle("Events happen by themselves", true)
  for _, k in ipairs({"Broken-down cars", "Hitchhikers", "Car thieves"}) do T.toggle(k, false) end
  T.set("nextAt", vh.ticks()) T.wait(60)
  T.ok("only road rage left", T.get("ev") and T.get("ev").kind == "rage")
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

  question(true, function() T.set("insured", true) T.set("insuredAt", vh.ticks()) end)
  before = T.purse() T.answer("insurance") T.wait(100)
  local _, b = T.sent("bill")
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
  T.answer("help") T.wait(100)
  local v = answerService("coming")
  T.ok("an ambulance is on its way", v and v.kind == "ambulance" and T.says("At the scene"):find("ambulance", 1, true) ~= nil, T.says("At the scene"))
  answerService("working")
  local before = T.purse()
  T.ok("the paramedics look after them", T.says("At the scene"):find("look after", 1, true) ~= nil, T.says("At the scene"))
  W.after = {W.after[#W.after]} soon() T.wait(100)
  T.ok("then it is settled, and they are sent home", T.get("crash") == nil and paid(before) == 480 and T.sent("service_done") >= 1, "$" .. paid(before))
  hard() T.answer("help") T.wait(100)
  answerService("none")
  local _, h = T.sent("hospital_ask")
  T.ok("no ambulance of the city: the hospital is asked", h and h.who == "person", h and h.who or "nobody")
  if h then T.emit("hospital_state", {id = h.id, state = "none"}) T.wait(60) end
  T.ok("nobody at all: a passer-by helps", T.told("passer-by takes the driver") and T.get("crash") == nil, T.notices())
  hard() T.answer("help") T.wait(100) answerService("coming") W.me.x = 200 T.wait(1200) tick()
  T.ok("you leave: that is driving off", T.get("crash") == nil and T.sent("service_done") == 1, T.notices())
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
  tick() T.need("victim").since = vh.ticks() - 4001 tick()
  T.ok("you stay, and the ambulance is called", answerService("coming") ~= nil and T.told("until somebody comes") and T.get("victim") ~= nil, T.notices())
  answerService("gone") tick() T.wait(60)
  local ok, how = deed(1) T.ok("in good hands", T.get("victim") == nil and T.told("in good hands") and ok, T.notices() .. ", " .. how)
end)
T.case("a car left in the road", function()
  begin(true)
  local parking = "=parking"
  T.set("tickets", {}, parking) T.set("told", 0, parking) T.set("parks", {}, parking)
  T.later(function() vh.store.set("tickets", {}) vh.store.set("parking.told", 0) T.set("tickets", {}, parking) T.set("told", 0, parking) end)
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
  T.fakeVh("world_to_screen", function() return nil end)
  if l then l.towAt = vh.ticks() - 1 end T.wait(1100)
  local n, args = did("SET_ENTITY_COORDS", W.mine)
  T.ok("it stands at the car park, locked", n == 1 and args[2].x > 390 and did("SET_VEHICLE_DOORS_LOCKED", W.mine) == 1 and T.told("was towed"), T.notices())
  before = T.purse() T.answer("use") T.wait(100)
  T.ok("$120 and it is yours", paid(before) == 120 and select(2, did("SET_VEHICLE_DOORS_LOCKED", W.mine))[2] == 1, "$" .. paid(before))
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
T.case("the part goes off in the middle", function()
  T.later(function() if not runs() then turn(true) end end)
  begin(true)
  local c, d = bump()
  local a, b = car("another one", -30, 0)
  T.set("busy", {ped = as(b), car = as(a), speed = 12.0, step = 0, what = "brake", till = vh.ticks() + 9000})
  T.ok("an accident and a driver who brakes", T.get("crash") and W.marks == 1)
  mark() turn(false)
  T.ok("both drive on, the marker is gone", did("TASK_VEHICLE_DRIVE_WANDER", d) == 1 and did("TASK_VEHICLE_DRIVE_WANDER", b) == 1 and W.marks == 0, did("TASK_VEHICLE_DRIVE_WANDER") .. " told, " .. W.marks .. " markers")
  turn(true)
  T.ok("on again: all calm", T.says("Right now") == "All calm" and T.get("crash") == nil)
end)
