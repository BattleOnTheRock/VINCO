-- Test of City jobs (docs/mod-tests.md): a fire, a patient and a bus line from the call to the pay, the right vehicle, every way
-- a call fails, the shift and each slider. Then what came with 0.3.0: questions, hospital, lines, breakdowns, big call-outs, ranks.
local LIGHT, OUT, FIRES = "FIRE::START_SCRIPT_FIRE", "FIRE::STOP_FIRE_IN_RANGE", "FIRE::GET_NUMBER_OF_FIRES_IN_RANGE"
local DOWN, REVIVE, ENTER, LEAVE, WANDER, STILL = "TASK::TASK_KNOCKED_OUT", "PED::REVIVE_INJURED_PED", "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_LEAVE_ANY_VEHICLE", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_STAND_STILL"
local FIRE, PATIENT, BUS = 1, 2, 3

-- The stage. People and cars are real ones, put beside you whatever place the mod asks for, and deleted after the case. Where
-- they are, what they sit in and who is dead is the test's word, so nobody has to drive; tasks and fires are only noted.
local at, sits, dead, let, did, got, taken, stars, speed, seats, fires, model, marks
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.wait(ms or 100) end
local function call() return T.get("call") end
local function luck(v)                                        -- math.random answers v (0 to just below 1) of its range
  local was = math.random
  math.random = function(a, b) if not a then return v end if not b then a, b = 1, a end return a + math.floor(v * (b - a + 1)) end
  T.later(function() math.random = was end)
end
local function plain()                                        -- the four jobs as they were: what came later is switched on by its own case
  for _, row in ipairs({"Real cases at the patient", "Three questions at the patient", "Drive patients to a hospital", "Bus lines with names", "Ask me before each call", "A fire that lives", "Clothes of the fire service"}) do T.toggle(row, false) end
  T.slide("Big call-outs", 0) T.fake("CLOCK::GET_CLOCK_HOURS", 10)
end
local function stage()
  at, sits, dead, let, did, got, taken, stars, speed, seats, fires, model, marks = {}, {}, {}, {}, {}, {}, {}, 0, 0, 8, 1, "Sultan (sultan)", 0
  local home, delete, add, remove = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.delete, vh.marker_add, vh.marker_remove
  for name, side in pairs({spawn_ped = 4, spawn_vehicle = -9}) do
    local real = vh[name]
    T.fakeVh(name, function(m, where, h)
      local e = real(m, {x = home.x + side, y = home.y + 2 + 3 * #got, z = home.z + .5}, h)
      if e then got[#got + 1] = e put(e, where.x, where.y, where.z) did[name] = h end
      return e
    end)
  end
  for _, name in ipairs({"release", "delete"}) do T.fakeVh(name, function(e) let[id(e)] = name return true end) end
  T.fakeVh("marker_add", function(...) marks = marks + 1 return add(...) end)
  T.fakeVh("marker_remove", function(...) marks = marks - 1 return remove(...) end)
  T.fakeVh("model_name", function() return model, "vehicle" end)
  T.fakeVh("road_near", function(p) did.road = p return {x = p.x, y = p.y, z = 5}, 90 end)  -- a road that runs west; degrees, as the host answers
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return dead[id(e)] == true end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return sits[id(p)] end)
  T.fake("PED::IS_PED_ON_FOOT", function(p) return sits[id(p)] == nil end)
  T.fake("PED::IS_PED_RAGDOLL", function(p) return did.lies == id(p) end)
  T.fake("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", function() return seats end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(_, s) return not taken[s] end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.fake(FIRES, function() return fires end)
  T.fake(DOWN, function(p) did[DOWN] = p did.lies = id(p) end)
  T.fake(LEAVE, function(p) sits[id(p)] = nil end)
  for _, t in ipairs({LIGHT, OUT, REVIVE, ENTER, WANDER, STILL}) do T.fake(t, function(...) did[t] = {...} end) end
  T.later(function() for _, e in ipairs(got) do delete(e) end end)
  T.later(function() T.need("clear")() T.set("working", false) T.set("lastCar", nil) end)
  T.set("lastCar", nil) T.purse(1000)
  T.fakeVh("nearby_vehicles", function() return did.cars or {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", function(p) return did.taken ~= nil and did.taken(p) end)
  T.set("toldFull", -1e9)
  plain()
end
local function paid() return T.purse() - 1000 end
local function work(job)                                      -- on duty in this job, and the first call is in
  put(me(), 0, 0) T.purse(1000)
  T.choose("Job", job)
  if not T.need("working") then T.press("Start work") end
  T.set("nextCall", 0) tick()
  return call()
end
local function off(m) put(me(), call().at.x + m, call().at.y) tick() end                    -- you stand so many metres from the call
local function car() local c = vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) did.spawn_vehicle = nil return c end
local function away(p) return math.sqrt(p.x ^ 2 + p.y ^ 2) end
local function secs(clock) local m, s = clock:match("^(%d+):(%d%d)$") return m and m * 60 + s or -99 end                     -- "1:05" is 65

T.case("the shift", function()
  stage()
  T.ok("off duty at first", T.says("Now") == "Off duty" and T.says("Distance") == "-", T.says("Now"))
  T.choose("Job", PATIENT)
  T.mark() T.press("Start work")
  T.ok("on duty", T.told("paramedic: on duty") and T.says("Now") == "Waiting for a call", T.notices())
  do T.wait(60) local n, v = T.sent("job_on") T.ok("the others hear that you work", n == 1 and v.on == true and v.id == "shift", n) end
  T.mark() T.press("Start work") T.ok("once is enough", T.told("you are at work"), T.notices())
  T.press("End of shift") T.emit("job_on", {from = "police-duty", id = "duty", on = true}) T.wait(60) T.mark() T.press("Start work")
  T.ok("a job of another mod runs: no shift beside it, and it says why", T.need("working") == false and T.told("first finish the job you are doing"), T.notices())
  T.emit("hospital_state", {who = "player", state = "bed"}) T.wait(60) T.mark() T.press("Start work") T.ok("also straight out of a hospital bed", T.need("working") == false and T.told("first finish the job you are doing"), T.notices())
  T.emit("hospital_state", {who = "player", state = "over"})
  T.emit("body", {on = true, drunk = 60}) T.emit("job_on", {from = "police-duty", id = "duty", on = false}) T.wait(60) T.mark() T.press("Start work")
  T.ok("that job is over, but you are drunk (Needs says so): no shift, and it says why", T.need("working") == false and T.told("you have been drinking"), T.notices())
  T.emit("body", {on = true, drunk = 10}) T.wait(60) T.press("Start work") T.ok("a glass is no reason: on duty", T.need("working") == true, T.notices()) T.mark()
  stars = 1 T.set("nextCall", 0) tick() T.ok("no call while the police are after you", call() == nil, T.says("Now"))
  stars = 0 tick() T.ok("then the first call", call() ~= nil and marks == 1 and T.says("Now") == "A patient to help", T.says("Now"))
  T.mark() T.press("Skip this call")
  T.ok("skipped, the next in a moment", call() == nil and marks == 0 and T.told("handed on") and T.need("nextCall") - vh.ticks() <= 4000, T.notices())
  T.set("nextCall", 0) tick()
  T.mark() T.press("End of shift") T.ok("the end takes the call away too", call() == nil and T.told("off duty") and T.says("Now") == "Off duty", T.notices())
  do T.wait(60) local n, v = T.sent("job_on") T.ok("and that it is over", n == 1 and v.on == false, n) end
  T.set("nextCall", 0) tick() T.ok("off duty nobody calls", call() == nil, T.says("Now"))
  T.key("Start work / end of shift") T.ok("the key: on duty", T.need("working") == true, T.says("Now"))
  T.key("Start work / end of shift") T.ok("the key again: off duty", T.need("working") == false, T.says("Now"))
  work(FIRE) T.choose("Job", PATIENT)
  T.ok("another job: the old call goes, a new one comes", call() == nil and T.need("working") and T.need("nextCall") > vh.ticks(), T.says("Now"))
  T.set("nextCall", 0) tick() T.ok("of the new job", call() ~= nil and call().kind == PATIENT, T.says("Now"))
  T.mark() dead[id(me())] = true tick() T.ok("you die: the shift is over, and you hear it", call() == nil and T.need("working") == false and T.told("you were hurt, so your shift is over"), T.notices())
  dead = {} work(PATIENT) T.emit("player_spawned", {}) T.wait(100)
  T.ok("back in the world: no old call", call() == nil and marks == 0, T.says("Now"))
end)

T.case("where the calls are", function()
  stage()
  local wreck = car() T.fakeVh("spawn_vehicle", function() return wreck end)      -- thirty calls: one wreck will do for all of them
  for _, p in ipairs({50, 100, 250}) do
    T.slide("Distance of the calls", p)
    local least, most = 1e9, 0
    for i = 0, 9 do luck(i / 10) work(FIRE) local d = away(did.road) least, most = math.min(least, d), math.max(most, d) T.need("clear")() end
    T.ok("250 to 700 m, at " .. p .. " %", least >= 245 * p / 100 and most <= 705 * p / 100, string.format("%.0f to %.0f m", least, most))
  end
  T.fakeVh("road_near", function() end) T.mark()
  T.ok("no road around: no call, and it tries again", work(FIRE) == nil and T.need("working") and T.need("nextCall") > vh.ticks(), T.says("Now"))
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 5}, 90 end)
  T.fakeVh("spawn_ped", function() end) T.fakeVh("spawn_vehicle", function() end)
  for _, j in ipairs({FIRE, PATIENT}) do
    T.mark() work(j)
    T.ok("nobody can be spawned: it says which switch, job " .. j, call() == nil and T.need("working") == false and T.told("experimental spawning"), T.notices())
    T.wait(60) local n, v = T.sent("job_on")
    T.ok("and the shift is over for everybody else too, job " .. j, n >= 1 and v.on == false and T.get("sheet") == nil, n .. " " .. tostring(v and v.on))
  end
end)

T.case("a fire", function()
  stage()
  T.mark()
  local c = work(FIRE)
  T.ok("a car is burning", c ~= nil and c.wreck ~= nil and marks == 1 and T.told("a car is burning") and T.says("Now") == "A fire to put out", T.notices())
  T.ok("beside the road, along it", math.abs(c.at.x - did.road.x) < .1 and math.abs(c.at.y - did.road.y - 3.5) < .1 and math.abs(did.spawn_vehicle - math.pi / 2) < .01, string.format("%.1f, %.1f from its middle, turned by %.2f", c.at.x - did.road.x, c.at.y - did.road.y, did.spawn_vehicle))
  T.ok("it can't blow up", T.called("VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE") == 1, T.effects())
  off(200) T.ok("not lit while you are far away", T.called(LIGHT) == 0, T.says("Distance"))
  off(120) T.ok("lit when you come near", T.called(LIGHT) == 1 and math.abs(did[LIGHT][1].x - c.at.x) < .1, T.says("Distance"))
  c.litAt = vh.ticks() - 10000
  off(10) T.ok("10 m away: nothing happens", c.held == 0, T.says("Distance"))
  sits[id(me())] = car() off(5) T.ok("nor from the car", c.held == 0, T.says("Vehicle"))
  sits = {} T.mark() local from = vh.ticks() off(5)
  T.ok("within 7 m on foot: you are at it", c.held == 1 and T.told("stay close"), T.notices())
  T.till(9000, function() return call() == nil end)
  T.near("six seconds and it is out", (vh.ticks() - from) / 1000, 6, 1.2)
  T.ok("paid, put out, taken away", paid() == math.floor(c.pay) and T.told("the fire is out - $" .. paid()) and T.called(OUT) >= 1 and let[id(c.wreck)] == "delete" and marks == 0 and T.sent("city_job_done") == 1, T.notices())
end)

T.case("other cars in the way", function()
  stage()
  local first did.taken = function(p) first = first or p return math.abs(p.x - first.x) < 6 and math.abs(p.y - first.y) < 6 end
  local c = work(FIRE)
  T.ok("a car stands there: a little further along the same road", c ~= nil and away({x = c.at.x - first.x, y = c.at.y - first.y}) >= 6 and away({x = c.at.x - first.x, y = c.at.y - first.y}) <= 41, c and string.format("%.1f m", away({x = c.at.x - first.x, y = c.at.y - first.y})) or T.notices())
  for _, j in ipairs({FIRE, 4}) do
    T.need("clear")() did.taken, did.spawn_vehicle = function() return true end, nil T.set("toldFull", -1e9) T.mark() work(j)
    T.ok("every road is full: no car is made, it says so and tries again, job " .. j, call() == nil and did.spawn_vehicle == nil and T.need("working") and T.told("no room for a call") and T.need("nextCall") - vh.ticks() > 25000, T.notices())
  end
  T.mark() T.set("nextCall", 0) tick() T.ok("it does not say so again at once", not T.told("no room for a call"), T.notices())
  did.taken = nil c = work(FIRE) local was, other = c.at, car() put(other, c.at.x + 1, c.at.y) did.cars = {other, c.wreck}
  off(100) T.ok("near it, it turns out to stand in another one: it moves", c.looked and away({x = c.at.x - was.x, y = c.at.y - was.y}) >= 5 and T.called("ENTITY::SET_ENTITY_COORDS") == 1, string.format("%.1f m", away({x = c.at.x - was.x, y = c.at.y - was.y})))
  T.need("clear")() did.cars = nil c = work(FIRE) was = c.at off(100) T.ok("alone it stays", c.looked and c.at == was, "")
end)

T.case("a mission or a cell in the middle", function()
  stage()
  local on T.fakeVh("mission", function() return on == true end)
  work(PATIENT) on = true T.mark() tick() local _, o = T.sent("job_over")
  T.ok("a mission: the call goes to somebody else, you stay on duty", call() == nil and marks == 0 and T.need("working") and T.told("something else to do") and o and o.good == false and o.why == "cut short", T.notices())
  T.set("nextCall", 0) tick() T.ok("none comes while it runs", call() == nil, T.says("Now")) on = nil
  work(PATIENT) T.mark() T.emit("custody", {on = false}) T.emit("custody", "x") T.wait(50) T.ok("out of a cell: nothing", call() ~= nil, T.says("Now"))
  T.emit("custody", {on = true, place = "prison"}) T.wait(50) T.ok("into one: the shift is over", call() == nil and not T.need("working") and T.told("they have you"), T.notices())
end)

T.case("water, and fires that end otherwise", function()
  stage()
  local c = work(FIRE) off(40) c.litAt = vh.ticks() - 20000 off(40)
  T.ok("40 m away it burns on", call() == c, T.says("Distance"))
  fires = 0 T.mark() off(40) T.ok("put out with water: paid", call() == nil and paid() > 0 and T.told("the fire is out - $"), T.notices())
  fires = 1 c = work(FIRE) off(100) c.litAt = vh.ticks() - 20000 fires = 0 T.mark() off(100)
  T.ok("out before you came: no pay", call() == nil and paid() == 0, T.notices())
  c = work(FIRE) off(40) c.litAt = vh.ticks() - 6000 T.mark() off(40) off(40)
  T.ok("it did not catch: lit once more", call() == c and c.again and T.called(LIGHT) == 1, T.effects())
  fires = 1 c.litAt = vh.ticks() - 181000 T.mark() off(40)
  T.ok("after three minutes another crew did it", call() == nil and paid() == 0 and T.told("another crew"), T.notices())
  c = work(FIRE) c.till = vh.ticks() - 1 T.mark() off(300)
  T.ok("too late: burnt out", call() == nil and paid() == 0 and T.told("too late"), T.notices())
end)

T.case("a patient", function()
  stage()
  T.mark()
  local c = work(PATIENT)
  local who = c.people[1]
  T.ok("somebody collapsed", who ~= nil and marks == 1 and T.told("someone collapsed"), T.notices())
  T.ok("beside the road, 5 m", math.abs(c.at.x - did.road.x) < .1 and math.abs(c.at.y - did.road.y - 5) < .1, string.format("%.1f, %.1f from its middle", c.at.x - did.road.x, c.at.y - did.road.y))
  T.ok("they face somewhere, in radians", did.spawn_ped >= 0 and did.spawn_ped <= 2 * math.pi, string.format("%.2f", did.spawn_ped))
  off(60) c.nextDown = 0 off(60) T.ok("60 m away: nobody is put on the ground", T.called(DOWN) == 0, T.says("Distance"))
  c.nextDown = 0 off(40) T.ok("they lie down as you come near", T.called(DOWN) == 1 and did[DOWN] == who, T.says("Distance"))
  c.nextDown = 0 off(20) T.ok("once they lie it is not asked again", T.called(DOWN) == 1, T.called(DOWN) .. " times")
  sits[id(me())] = car() off(2) T.ok("no help from the car", c.held == 0, T.says("Vehicle"))
  sits = {} off(5) T.ok("nor from 5 m", c.held == 0, T.says("Distance"))
  for _ = 1, 6 do off(2) end local had = c.held off(5)
  T.ok("walk away and it takes longer", had == 6 and c.held < had, had .. ", then " .. c.held)
  c.held = 0 T.mark() local from, left = vh.ticks(), nil
  off(2) T.till(8000, function() if call() then left = (c.till - vh.ticks()) / 1000 end return call() == nil end)
  T.near("five seconds beside them", (vh.ticks() - from) / 1000, 5, 1.2)
  T.ok("back on their feet and paid, more the faster you are", T.called(REVIVE) == 1 and math.abs(paid() - c.pay - left * 2) < 3 and T.told("back on their feet - $"), T.notices())
  T.ok("they walk off", T.called(WANDER) == 1 and let[id(who)] == "release" and marks == 0, T.effects())
  c = work(PATIENT) c.till = vh.ticks() - 1 T.mark() off(100)
  T.ok("too late: another ambulance", call() == nil and paid() == 0 and T.told("too late"), T.notices())
  c = work(PATIENT) who = c.people[1] dead[id(who)] = true T.mark() off(100)
  T.ok("the patient dies: no pay", call() == nil and paid() == 0 and T.told("did not make it") and select(2, T.sent("job_over")).why == "cut short", T.notices())
  T.ok("and the game gets them back: nobody stays in the world for the rest of the session", let[id(who)] == "release" and T.called(WANDER) == 0, tostring(let[id(who)]))
end)

T.case("a bus line", function()
  stage()
  T.slide("Stops of a bus line", 3)
  T.mark() work(BUS)
  T.ok("on foot: get into a bus first", call() == nil and T.told("get into a bus") and T.need("nextCall") - vh.ticks() > 10000, T.notices())
  local bus = car() sits[id(me())], seats = bus, 2 T.mark() work(BUS)
  T.ok("two seats are too few", call() == nil and T.told("at least three free seats"), T.notices())
  seats = 8 luck(.99) T.mark()
  local c = work(BUS)
  T.ok("three stops, the first on the map", c ~= nil and c.stops == 3 and marks == 1 and T.told("3 stops") and T.says("Now") == "Stop 1 of 3", T.notices())
  T.ok("people wait beside the road", #c.waiting == 3 and math.abs(at[id(c.waiting[1])].y - c.at.y - 4.5) < .1, #c.waiting .. " people")
  off(20) T.ok("20 m from the marker: too far", c.state == "drive", T.says("Distance"))
  speed = 5 off(15) T.ok("driving past", c.state == "drive", T.says("Distance"))
  speed = 0 T.mark() off(15)
  T.ok("stopped within 16 m: they get in", c.state == "stop" and T.called(ENTER) == 3 and #c.riders == 3 and T.told("stop 1 of 3"), T.notices())
  local first = c.pay
  c.since = vh.ticks() - 4000 tick() T.ok("wait for the doors", c.stop == 1, T.says("Now"))
  local late = c.riders[3]
  sits[id(c.riders[1])], sits[id(c.riders[2])] = bus, bus
  c.since = vh.ticks() - 14000 T.mark() tick()
  T.ok("who did not make it stays behind", c.stop == 2 and #c.riders == 2 and let[id(late)] == "release" and T.told("2 on board"), T.notices())
  taken = {[0] = true, [1] = true, [2] = true, [3] = true, [4] = true, [5] = true, [6] = true}   -- one seat left
  luck(0) T.mark() off(5)                                     -- nobody gets off
  T.ok("one seat left: one gets in, the others go", T.called(ENTER) == 1 and did[ENTER][4] == 7 and #c.riders == 3, #c.riders .. " on board")
  T.ok("riders pay", c.pay > first + 25, "$" .. math.floor(c.pay))
  for _, r in ipairs(c.riders) do sits[id(r)] = bus end
  c.since = vh.ticks() - 4000 tick()
  T.ok("all in: on to the last stop, where nobody waits", c.stop == 3 and #c.waiting == 0 and T.says("Now") == "Stop 3 of 3", T.says("Now"))
  T.mark() off(5) T.ok("everybody out", #c.riders == 0 and T.called(LEAVE) == 3, T.effects())
  c.since = vh.ticks() - 4000 T.mark() tick()
  T.ok("the end of the line: paid", call() == nil and paid() == math.floor(c.pay) and T.told("end of the line - $" .. paid()), T.notices())
  taken = {} c = work(BUS) c.till = vh.ticks() - 1 T.mark() tick()
  T.ok("too late for the first stop: nothing", call() == nil and paid() == 0 and T.told("too late"), T.notices())
  c = work(BUS) off(5) c.till = vh.ticks() - 1 T.mark() tick()
  T.ok("later it pays what the line has earned", call() == nil and paid() == math.floor(c.pay) and paid() > 0, T.notices())
end)

T.case("who gets off the bus goes their way", function()
  stage()
  T.slide("Stops of a bus line", 4)
  local bus = car() sits[id(me())], seats = bus, 8
  luck(.99) local c = work(BUS)                               -- three wait at each stop, and everybody gets off at the next
  off(5) for _, r in ipairs(c.riders) do sits[id(r)] = bus end
  local first = {c.riders[1], c.riders[2], c.riders[3]}
  c.since = vh.ticks() - 4000 tick() T.ok("three on board, on to stop 2", c.stop == 2 and #c.riders == 3 and #c.people == 6, #c.people .. " people")
  off(5) T.ok("at stop 2 they get off", T.called(LEAVE) == 3 and c.state == "stop", T.effects())
  tick() local gone = 0 for _, r in ipairs(first) do if let[id(r)] == "release" then gone = gone + 1 end end
  T.ok("and are let go there and then, not at the end of the line", gone == 3 and call() == c, gone .. " of 3 let go")
  T.ok("the call counts only who is still part of it", #c.people == 3, #c.people .. " people")
  local stuck = c.riders[1] for _, r in ipairs(c.riders) do sits[id(r)] = bus end
  c.since = vh.ticks() - 4000 tick() T.fake(LEAVE, function() end)       -- a door that does not open
  off(5) tick() T.ok("somebody who cannot get out is waited for", let[id(stuck)] == nil and c.left and #c.left == 3, tostring(let[id(stuck)]))
  for _, l in ipairs(c.left) do l.at = vh.ticks() - 9000 end tick()
  T.ok("but not for ever", let[id(stuck)] == "release" and #c.left == 0, tostring(let[id(stuck)]))
end)

T.case("after a load the others hear again that you work", function()
  stage()
  work(PATIENT) T.wait(60) T.mark()
  T.emit("player_spawned", {}) T.wait(1200)
  local n, v = T.sent("job_on")
  T.ok("the shift goes on, and it is said again", T.need("working") == true and n == 1 and v.on == true and v.id == "shift", n)
  T.press("End of shift") T.wait(60) T.mark() T.emit("player_spawned", {}) T.wait(1200)
  T.ok("off duty nothing is said", T.sent("job_on") == 0, T.sent("job_on"))
end)

T.case("the right vehicle: half as much again", function()
  stage()
  local function reward(job, name)
    model = name T.set("lastCar", nil)
    work(job)
    sits[id(me())] = car() tick() sits = {} tick()            -- came in it, stands beside it
    call().pay = 400
    local text = T.says("Vehicle")
    T.mark() T.need("finish")("test", call().pay)
    return paid(), text
  end
  for _, v in ipairs({{FIRE, "Pumper (firetruk2)"}, {PATIENT, "Ambulance (ambulance)"}, {BUS, "Bus (bus2)"}}) do
    if v[1] == BUS then sits[id(me())] = car() end
    local sum, text = reward(v[1], v[2])
    T.ok(v[2] .. ": $600 instead of $400", sum == 600 and text:find("The right one", 1, true) == 1 and T.told("with the right vehicle"), "$" .. sum .. ", " .. text)
    if v[1] == BUS then sits[id(me())] = car() end
    sum, text = reward(v[1], "Sultan (sultan)")
    T.ok("any other car: $400", sum == 400 and text == "Not the job's own", "$" .. sum .. ", " .. text)
  end
  sits[id(me())] = car()
  T.ok("a jet called Nimbus is no bus", (reward(BUS, "Nimbus (nimbus)")) == 400, T.says("Vehicle"))
  T.ok("an ambulance is no fire engine", (reward(FIRE, "Ambulance (ambulance)")) == 400, T.says("Vehicle"))
end)

T.case("pay, time, breaks and the clock", function()
  stage() luck(.5)
  local function worth() work(PATIENT) T.need("finish")("test", 400) return paid() end
  for _, p in ipairs({25, 100, 250}) do T.slide("Pay", p) T.near("Pay " .. p .. " %", worth(), 4 * p, 1) end
  T.slide("Pay", 100)
  local time = work(PATIENT).till - vh.ticks() T.need("clear")()
  for _, p in ipairs({50, 250}) do T.slide("Time you have", p) T.near("Time " .. p .. " %", (work(PATIENT).till - vh.ticks()) / time, p / 100, .03) T.need("clear")() end
  T.slide("Time you have", 100)
  for _, s in ipairs({5, 120}) do
    T.slide("Break between two calls", s)
    local least, most = 1e9, 0
    for i = 0, 9 do luck(i / 10) worth() local b = (T.need("nextCall") - vh.ticks()) / 1000 least, most = math.min(least, b), math.max(most, b) end
    T.ok("a break of about " .. s .. " s", least >= s * .5 - 1 and most <= s * 1.5, string.format("%.0f to %.0f s", least, most))
  end
  local c = work(PATIENT) T.wait(100)
  local text, line = T.task("call")
  T.ok("the clock at the top", line ~= nil and line.left == "Patient" and math.abs(secs(line.mid) - (c.till - vh.ticks()) // 1000) <= 1 and not line.warn, text)
  c.till = vh.ticks() + 25000 T.wait(100) text, line = T.task("call") T.ok("25 seconds left: no warning yet", line ~= nil and not line.warn, text)
  c.till = vh.ticks() + 15000 T.wait(100) text, line = T.task("call") T.ok("the last 20 seconds warn", line ~= nil and line.warn and line.mid:find("^0:1%d$") ~= nil, text)
  T.toggle("Show the clock", false) T.wait(1200)
  T.ok("switched off: no clock", call() == c and T.task("call") == nil, T.task("call") or "nothing")
  T.toggle("Show the clock", true) T.wait(100) T.ok("switched on again: there it is", T.task("call") ~= nil, T.task("call"))
  T.need("clear")() T.wait(1200) T.ok("no call, no clock", T.task("call") == nil, T.task("call") or "nothing")
  T.choose("Job", FIRE) work(FIRE) T.wait(100) text, line = T.task("call")
  T.ok("a fire has a clock until it burns", line ~= nil and line.left == "Fire", text)
  off(120) T.wait(1200) T.ok("then there is no hurry", call().fire and T.task("call") == nil, T.task("call") or "nothing")
  sits[id(me())] = car() T.slide("Stops of a bus line", 3) work(BUS) T.wait(100) text, line = T.task("call")
  T.ok("a bus line counts its stops", line ~= nil and line.left == "Bus stop 1 of 3", text)
  call().stop = 2 T.wait(100) text, line = T.task("call") T.ok("the second one", line ~= nil and line.left == "Bus stop 2 of 3", text)
  local owed = T.need("owed", "=job") T.later(function() vh.store.set("job_owed", owed) end) T.keep(owed)      -- else the wage comes in the next case, 2026-12-27
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.fakeVh("bank_add", function() return false, "the bank does not answer" end)
  local done = T.says("Calls done") T.mark() worth()
  T.ok("neither the wallet nor the account takes it: it says so, and the call is done all the same", T.told("not paid yet: the bank does not answer") and T.says("Calls done") ~= done, T.notices())
end)

-- ------------------------------------------------------------------ since 0.3.0
local BREAKDOWN, BIG = 4, 5
local function rankOf(done) local s = T.need("stats") T.keep(s) s.done = done end
local function stands(e, x, y) put(e, x, y) end
local function ask(name) local p = T.panel() return p and p.name == name and p or nil end
local function hold(ticks, m) for _ = 1, ticks do if call() then off(m or 2) end end end

T.case("three questions at the patient", function()
  stage() T.toggle("Three questions at the patient", true)
  local right = {{"press", "on"}, {"massage", "sit", "on"}, {"side", "talk"}}
  local c = work(PATIENT)
  off(2)
  T.ok("beside them the first question comes", ask("Patient") ~= nil and T.panel().text:find("^Blood: ") ~= nil, T.panel() and T.panel().text)
  local held, till = c.held, c.till
  for _ = 1, 8 do off(2) end
  T.ok("the clock waits while you look", c.held == held and c.till > till, string.format("held %.0f, %+.0f ms", c.held, c.till - till))
  T.shot("questions")
  local was = c.condition
  for i = 1, 3 do T.answer(right[i][c.finds[i]]) end
  T.ok("three right answers: half the time", c.need == 10 and c.condition == was and T.panel() == nil and T.told("well done"), c.need .. " looks instead of 20")
  local from = vh.ticks() T.till(6000, function() if call() then put(me(), c.at.x + 2, c.at.y) end return call() == nil end)
  T.near("two and a half seconds", (vh.ticks() - from) / 1000, 2.5, 0.8)
  T.ok("paid", paid() > 0 and T.told("back on their feet"), "$" .. paid())
  c = work(PATIENT) off(2) was = c.condition
  T.answer("water") T.answer(c.finds[2] == 1 and "on" or "massage") T.answer("up")
  T.ok("three wrong ones: 45 off their condition", math.abs(c.condition - math.max(5, was - 45)) < .1 and c.need == 20 and T.told("that was not right"), string.format("%d, then %d", was, c.condition))
  T.need("clear")()
  c = work(PATIENT) off(2) was = c.condition
  for _ = 1, 3 do T.answer(nil, "timeout") end
  T.ok("no answers: neither", c.need == 20 and c.condition == was and T.panel() == nil, c.need .. " looks")
  T.need("clear")()
  for i = 1, 12 do c = work(PATIENT) off(2) if c.finds[2] == 1 and c.finds[3] ~= 1 then T.fail("no breath, but an answer") end T.need("clear")() end
  T.ok("the clear takes the question away", T.panel() == nil, T.panel() and T.panel().text or "nothing")
end)

T.case("the ride to the hospital", function()
  stage() T.toggle("Drive patients to a hospital", true) luck(.45)
  local function treat(condition, withCar)
    sits, speed = {}, 0
    local c = work(PATIENT) c.condition = condition
    local a = car() T.set("lastCar", withCar and a or nil) stands(a, c.at.x + 8, c.at.y)
    off(3) c.held = 19 off(2)
    return c, a
  end
  local c = treat(80, true)
  T.ok("somebody who is well enough walks off", call() == nil and T.told("back on their feet"), T.notices())
  local a
  T.mark() c, a = treat(60, true)
  T.ok("60 %: they get in with you", c.state == "load" and T.called(ENTER) == 1 and did[ENTER][2] == a, c.state)
  sits[id(c.people[1])] = a sits[id(me())] = a tick()
  T.ok("the nearest of the twelve hospitals", c.state == "ride" and c.goal.name == "Vice City Hospital" and #T.need("HOSPITALS") == 12, c.goal and c.goal.name)
  T.near("its distance", c.way, away({x = c.goal.x - at[id(c.people[1])].x, y = c.goal.y - at[id(c.people[1])].y}), 10)
  speed = 15 tick()
  local was = c.condition for _ = 1, 20 do tick() end
  local calm = was - c.condition
  c.condition = 90 was = 90 for i = 1, 20 do speed = i % 2 == 0 and 25 or 15 tick() end
  local wild = was - c.condition
  T.ok("calm driving costs little, hard braking much", calm < 1 and wild > calm * 10, string.format("5 s calm %.2f, 5 s wild %.2f", calm, wild))
  T.wait(100) local text, line = T.task("call")
  T.ok("the condition stands at the top", line ~= nil and line.left == "Vice City Hospital" and line.mid:find("^Condition %d+ %%$") ~= nil, text)
  speed = 0 tick() c.condition = 50 T.mark() T.purse(1000) off(20)
  T.ok("handed over and paid by condition", call() == nil and math.abs(paid() - math.floor(c.pay + c.way / 8 + 49 * 3)) <= 3 and T.told("handed over at Vice City Hospital, condition 49 %"), T.notices())
  c, a = treat(60, true) sits[id(c.people[1])] = a tick() c.condition = 0 T.mark() T.purse(1000) tick()
  T.ok("too rough: they do not make it", call() == nil and paid() == 0 and T.told("did not make it"), T.notices())
  c, a = treat(60, true) T.mark() T.purse(1000) dead[id(a)] = true tick() tick()
  T.ok("your vehicle is wrecked while they get in: nobody waits for ever", call() == nil and paid() > 0 and T.told("another crew takes them"), c.state .. " " .. T.notices())
  T.mark() c = treat(60, false)
  local times, ev = T.sent("hospital_ask")
  T.ok("no car: the part Hospital is asked", c.state == "handed" and times == 1 and ev.who == "person" and ev.hurt == 40 and ev.ped == id(c.people[1]), c.state)
  T.wait(2200) T.ok("nobody answers: they stand up again, paid", call() == nil and paid() > 0 and T.told("back on their feet"), T.notices())
  T.mark() c = treat(60, false) T.emit("hospital_state", {id = c.ride, state = "coming"}) T.wait(2500)
  T.ok("it comes: you wait for them", call() == c and c.taken == "coming", c.taken)
  T.emit("hospital_state", {id = c.ride, state = "driving"}) T.wait(400)
  T.ok("they take over", call() == nil and T.told("another crew takes them"), T.notices())
  speed = 0
end)

T.case("a bus line with a name", function()
  stage() T.toggle("Bus lines with names", true) T.slide("Stops of a bus line", 6) luck(0)
  local lines = T.need("LINES")
  local stops = 0 for _, l in ipairs(lines) do stops = stops + #l.stops end
  T.ok("fifteen lines of real stops", #lines == 15 and stops == 123, #lines .. " lines, " .. stops .. " stops")
  local bus = car() sits[id(me())] = bus
  local first = lines[1].stops[2]
  T.need("clear")() T.choose("Job", BUS) T.press("Start work") put(me(), first.x + 60, first.y) T.set("nextCall", 0) T.mark() tick()
  local c = call()
  T.ok("the nearest line, by its name", c ~= nil and c.line == lines[1] and #c.route == 6 and c.route[1] == first and T.told("line 1, Atlantic Ave - 6 stops"), T.notices())
  T.ok("one stop after the other", c.route[2] == lines[1].stops[3] and c.route[6] == lines[1].stops[7], c.route[2].name .. " ... " .. c.route[6].name)
  local function stop(late, leaveEarly)
    c.plan = vh.ticks() + (late and -30000 or 4000)
    off(10) c.since = vh.ticks() - 14000 T.mark()
    if not late and not leaveEarly and c.stop < c.stops then off(10) T.ok("stop " .. c.stop .. ": wait for the clock", c.state == "stop" and T.told("you are early"), T.notices()) c.plan = vh.ticks() - 1 end
    off(leaveEarly and 40 or 10)
  end
  stop() T.ok("on time: counted", c.stop == 2 and c.punctual == 1, c.punctual .. " on time")
  stop(false, true) T.ok("gone too early: a mistake", c.stop == 3 and c.punctual == 1 and T.told("too early"), T.notices())
  stop(true) T.ok("late: a mistake, too", c.stop == 4 and c.punctual == 1, c.punctual .. " on time")
  stop() stop()
  T.purse(1000) local pay = c.pay stop()
  T.ok("six stops, four on time", call() == nil and T.told("4 of 6 stops on time"), T.notices())
  T.near("punctual pays more", paid(), (c.pay) * (1 + .4 * 4 / 6), 2)
  put(me(), 30000, 30000) T.set("nextCall", 0) T.mark() tick()
  T.ok("no line near: stops anywhere on the road", call() ~= nil and call().line == nil and T.told("the first one is on your map"), T.notices())
end)

-- As unkind as the game: a road is known only about 400 m around you, and who is put down further away stands on nothing.
T.case("where roads are known only near you", function()
  stage() local far = 0
  T.fakeVh("road_near", function(p) local m = at[id(me())] if math.sqrt((p.x - m.x) ^ 2 + (p.y - m.y) ^ 2) > 420 then return nil end return {x = p.x, y = p.y + 12, z = 5}, 90 end)
  local put_ = vh.spawn_ped T.fakeVh("spawn_ped", function(k, p, h) local m = at[id(me())] far = math.max(far, math.sqrt((p.x - m.x) ^ 2 + (p.y - m.y) ^ 2)) return put_(k, p, h) end)
  for _, p in ipairs({50, 100, 250}) do
    T.slide("Distance of the calls", p) local c = work(FIRE)
    T.ok("a call at " .. p .. " %", c ~= nil and away(c.at) > 100, T.says("Now")) T.need("clear")()
  end
  T.slide("Distance of the calls", 100) T.toggle("Bus lines with names", true) T.slide("Stops of a bus line", 6) far = 0
  local bus = car() sits[id(me())] = bus T.need("clear")() T.choose("Job", BUS) if not T.need("working") then T.press("Start work") end
  put(me(), 3400, 1700) T.set("nextCall", 0) tick() local c = call() local first = c.route[1]
  T.ok("nobody is put down further away", c ~= nil and #c.waiting == 0 and far < 420, string.format("%.0f m", far))
  put(me(), first.x - 300, first.y) tick() T.ok("near it they stand at the road", #c.waiting > 0 and far < 420 and c.at.y == first.y + 12, #c.waiting .. " wait, " .. far)
  local many = #c.waiting tick() T.ok("once", #c.waiting == many, #c.waiting) T.ok("the line rides", c.state == "drive" and c.stop == 1, c.state)
  -- the hospital: the map has it in the middle of the building
  T.need("clear")() T.toggle("Drive patients to a hospital", true) luck(.45) sits, speed = {}, 0 c = work(PATIENT) c.condition = 60 local a = car() T.set("lastCar", a) put(a, c.at.x + 8, c.at.y) off(3) c.held = 19 off(2)
  sits[id(c.people[1])] = a sits[id(me())] = a tick() T.ok("the ride begins", c.state == "ride" and c.at.y == c.goal.y, c.state)
  speed = 10 put(me(), c.goal.x + 200, c.goal.y) tick() T.ok("near it: the road before the hospital", c.at.y == c.goal.y + 12 and call() == c, tostring(c.at.y - c.goal.y))
end)

T.case("a breakdown", function()
  stage()
  local RIGHT = {"battery", "wheel", "water"}
  local function there(cause) luck((cause - 1) / 3 + .01) local c = work(BREAKDOWN) off(3) return c end
  for cause = 1, 3 do
    T.mark() local c = there(cause)
    T.ok("cause " .. cause .. ": what you see", c.cause == cause and ask("Driver") ~= nil and #T.panel().options == 4, T.panel() and T.panel().text)
    T.ok("the car shows it", cause == 1 or T.called(cause == 2 and "VEHICLE::SET_VEHICLE_TYRE_BURST" or "VEHICLE::SET_VEHICLE_DOOR_OPEN") == 1, T.effects())
    T.answer(RIGHT[cause]) hold(24, 3)
    T.ok("six seconds of work and it runs", c.state == "leave" and T.called("VEHICLE::SET_VEHICLE_FIXED") == 1 and T.told("it runs again"), c.state)
    sits[id(c.people[1])] = c.wreck T.purse(1000) tick()
    T.ok("they drive off, you are paid", call() == nil and math.abs(paid() - math.floor(c.pay)) <= 1 and T.called("TASK::TASK_VEHICLE_DRIVE_WANDER") == 1 and T.told("on the road again"), T.notices())
    T.ok("the car is theirs", let[id(c.car2)] == "release", let[id(c.car2)])
  end
  local c = there(1) local pay = c.pay
  c.till = vh.ticks() + 100 T.answer("water") hold(24, 3)
  T.ok("time for the other look", c.till - vh.ticks() > 50000, c.till - vh.ticks())
  T.ok("the wrong thing: 30 % less, and another look", c.state == "drive" and c.tries == 1 and math.abs(c.pay - pay * .7) < 1 and T.told("that was not it"), T.notices())
  off(3) T.answer("wheel") hold(24, 3) off(3)
  T.ok("two wrong: only towing is left", c.tries == 2 and T.panel() ~= nil and T.panel().options[1].why ~= "" and T.panel().options[4].why == "", T.panel() and T.panel().text)
  T.mark() T.purse(1000) T.answer("tow") tick()
  local times, ev = T.sent("service_ask")
  T.ok("City services is asked for a tow truck", times == 1 and ev.kind == "tow" and ev.from == "city-jobs", ev and ev.kind)
  T.emit("service_state", {id = c.service, state = "coming"}) T.wait(2500)
  T.ok("it comes: you wait", call() == c and c.truck == "coming", c.truck)
  T.emit("service_state", {id = c.service, state = "working"}) T.wait(200) c.since = vh.ticks() - 7000 tick()
  T.ok("it takes the car, 60 %", call() == nil and math.abs(paid() - math.floor(c.pay * .6)) <= 1 and T.told("the tow truck takes it") and T.sent("service_done") == 1, T.notices())
  c = there(3) T.mark() T.purse(1000) T.answer("tow") tick() do local _, q = T.sent("service_ask") local car = c.wreck T.ok("the car is lent to the tow service", q and q.car == tostring(car) and q.lent == true and q.to == "asker")
    T.emit("service_state", {id = c.service, state = "working", hook = true}) T.wait(100) c.since = vh.ticks() - 7000 tick() T.ok("they hook it up: you wait", call() == c) T.emit("service_state", {id = c.service, state = "towing", hook = true}) T.wait(100) tick()
    T.ok("it hangs: you are paid, the car goes with them and nobody calls them off", call() == nil and T.sent("service_done") == 0 and let[id(car)] == "release", T.notices()) end
  c = there(2) T.mark() T.purse(1000) T.answer("tow") T.wait(2200)
  T.ok("without City services one fetches it later", call() == nil and paid() > 0 and T.told("fetches it later"), T.notices())
  c = there(1) c.till = vh.ticks() + 100 T.answer("battery") T.ok("begun late: a minute to finish it", c.state == "fix" and c.till >= vh.ticks() + 59000, c.till - vh.ticks())
  off(300) tick() T.ok("you drive off: they wait a while", call() == c, c.state) c.till = vh.ticks() - 1 T.mark() tick() T.ok("and then somebody else helps", call() == nil and T.told("somebody else helped"), T.notices())
end)

T.case("a big call-out", function()
  stage()
  local function big() put(me(), 0, 0) T.purse(1000) T.need("clear")() T.need("START")[5]() return call() end
  T.mark() local c = big()
  T.ok("a car and two injured", c.kind == BIG and #c.people == 2 and c.wreck ~= nil and T.told("two injured"), T.notices())
  local a, b = c.hurt[1], c.hurt[2]
  local da, db = math.abs(at[id(a.ped)].x - c.at.x) + math.abs(at[id(a.ped)].y - c.at.y), math.abs(at[id(b.ped)].x - c.at.x) + math.abs(at[id(b.ped)].y - c.at.y)
  T.ok("one close to the fire, one further off", da < 10 and db > 14, string.format("%.0f and %.0f m", da, db))
  T.set("working", true)
  off(100) T.ok("lit as you come", c.fire == true, T.says("Distance"))
  local ca, cb = a.condition, b.condition for _ = 1, 20 do off(100) end
  T.ok("the one beside the fire gets worse faster", ca - a.condition > 2 * (cb - b.condition) and cb > b.condition, string.format("%.1f and %.1f in 5 s", ca - a.condition, cb - b.condition))
  T.wait(100) T.ok("both stand at the top", T.task("call") ~= nil and T.task("call"):find("Injured: ") ~= nil, T.task("call"))
  local function at2(q) local w = at[id(q.ped)] put(me(), w.x + 1, w.y) tick() end
  for _ = 1, 13 do at2(a) end
  T.ok("three seconds beside them", a.done == "saved" and T.told("one of them is safe"), a.done)
  c.litAt = vh.ticks() - 6000 for _ = 1, 25 do off(3) end
  T.ok("then the fire", c.out == true and T.called(OUT) >= 1, tostring(c.out))
  for _ = 1, 13 do if call() then at2(b) end end
  T.ok("both saved and paid", call() == nil and T.told("over, 2 of 2 saved") and paid() > c.pay + 300, T.notices())
  c = big() off(100) c.hurt[1].condition = .1 c.hurt[2].condition = .1 off(100) c.litAt = vh.ticks() - 6000 fires = 0 off(100)
  T.ok("nobody saved: little pay", call() == nil and T.told("over, 0 of 2 saved") and paid() < c.pay * .5, "$" .. paid())
  rankOf(15) T.slide("Big call-outs", 100) c = work(FIRE)
  T.ok("rank 3: they come by themselves", c.kind == BIG, T.says("Now"))
  T.need("clear")() rankOf(14) c = work(FIRE) T.ok("not before", c.kind == FIRE, T.says("Rank"))
end)

T.case("ranks", function()
  stage()
  for _, r in ipairs({{0, 1}, {5, 1}, {6, 2}, {15, 3}, {30, 4}, {50, 5}, {900, 5}}) do rankOf(r[1]) T.ok(r[1] .. " calls: rank " .. r[2], T.says("Rank"):find("^" .. r[2] .. " of 5") ~= nil, T.says("Rank")) end
  local function one() local c = work(FIRE) off(40) c.litAt = vh.ticks() - 20000 fires = 0 off(40) fires = 1 return paid(), c.pay end
  T.fake("CLOCK::GET_CLOCK_HOURS", 23) rankOf(0) local got, pay = one() T.near("rank 1 at night: as by day", got, math.floor(pay), 1)
  rankOf(5) T.mark() one() T.ok("the sixth call: a new rank says what it opens", T.told("New rank: On the rota") and T.told("at night"), T.notices())
  rankOf(6) T.mark() got, pay = one() T.near("rank 2 at night: half as much again", got, pay * 1.5, 2) T.ok("and says so", T.told("(night rate)"), T.notices())
  T.fake("CLOCK::GET_CLOCK_HOURS", 10) got, pay = one() T.near("by day as before", got, math.floor(pay), 1)
  rankOf(30) T.toggle("Ask me before each call", true)
  T.need("clear")() put(me(), 0, 0) T.set("nextCall", 0) tick()
  T.ok("rank 4: you are asked first", call() == nil and ask("Control room") ~= nil and T.panel().text:find("Fire call, ") ~= nil, T.panel() and T.panel().text)
  T.answer("no") T.ok("another one", call() == nil and T.need("nextCall") - vh.ticks() < 5000, "in a moment")
  T.set("nextCall", 0) tick() T.answer("yes") T.wait(100) T.ok("taken: it is yours", call() ~= nil and call().kind == FIRE, T.says("Now"))
end)

T.case("the control room", function()
  stage() rankOf(50) T.toggle("Work in the control room", true) luck(0)
  T.press("Start work") T.set("nextCall", 0) T.mark() tick()
  T.ok("rank 5: a question, no call for you", call() == nil and ask("Control room") ~= nil and T.panel().text:find("Send the ambulance") ~= nil, T.panel() and T.panel().text)
  T.answer("yes") T.wait(100)
  local times, ev = T.sent("service_ask")
  T.ok("the crew of City services", times == 1 and ev.kind == "ambulance", ev and ev.kind)
  local c = T.need("control")
  T.emit("service_state", {id = c.id, state = "coming"}) T.emit("service_state", {id = c.id, state = "working"}) T.wait(300)
  c.at0 = vh.ticks() - 9000 T.purse(1000) tick()
  T.ok("done: 40 % for you", T.get("control") == nil and paid() == c.pay and c.pay >= 180 and T.told("the ambulance did its work"), "$" .. paid())
  T.set("nextCall", 0) tick() T.answer("yes") T.wait(100) c = T.need("control") c.since = vh.ticks() - 46000 T.purse(1000) tick()
  T.ok("without City services other crews do it", T.get("control") == nil and paid() == c.pay, "$" .. paid())
  T.set("nextCall", 0) tick() T.answer("no") T.ok("not now: nothing happens", T.get("control") == nil, "nothing")
  T.set("nextCall", 0) tick() T.press("End of shift") T.ok("the end takes the question away", T.panel() == nil and T.get("control") == nil, "nothing")
end)

T.case("the fire station", function()
  stage() T.press("End of shift") T.choose("Job", FIRE) T.toggle("Somebody at the fire station", true) rankOf(0)
  local R = T.need("R") T.later(function() R.stop() T.set("sheet", nil) T.set("working", false) end)
  local hour, room, sees = 8, 0, false
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return room end) T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 9) T.fake("INTERIOR::UNPIN_INTERIOR", nil) T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", nil) T.fake("INTERIOR::IS_INTERIOR_READY", true)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", true) T.fake("ENTITY::SET_ENTITY_VISIBLE", nil)
  T.fakeVh("doors_near", function() return {{x = 563.2, y = -582.4, z = 5.0}} end) T.fakeVh("world_to_screen", function() if sees then return 1, 1 end end) T.fakeVh("nearby_people", function() return {} end)
  T.ok("the nearest one", T.says("Fire station") ~= "-", T.says("Fire station"))
  put(me(), 563.2, -552.4, 6) T.wait(2500)
  local p = T.panel() T.ok("at station 35: a key, and somebody in front", p and p.text == "Talk to the station officer" and #got == 1, p and p.text or "none")
  T.answer("use") T.wait(100) p = T.panel() T.ok("the officer asks", p and p.name == "Station officer" and p.text:find("on the rota", 1, true) ~= nil, p and p.text)
  T.answer("start") T.wait(200) T.ok("the shift begins there", T.need("working") and T.need("sheet").station == true)
  T.set("nextCall", vh.ticks() + 600000)
  T.need("sheet").calls, T.need("sheet").good, T.need("sheet").pay = 3, 3, 900
  room = 9 put(me(), 563.2, -578.4, 6) T.wait(1200) put(got[2], 563.2, -574.9, 6) T.wait(2500)
  T.ok("you go in: they stand inside", #got == 2 and let[id(got[1])] ~= nil, #got .. " people")
  hour = 12 T.set("nextCall", 0) T.mark() tick()
  T.ok("the hours are over: bring the sheet back, no more calls", T.need("working") and call() == nil and T.told("Bring the sheet back") and marks == 1, T.notices())
  p = T.panel() T.ok("the key beside them", p and p.text == "Talk to the station officer", p and p.text) T.answer("use") T.wait(100) p = T.panel() T.ok("three calls on the sheet", p and p.text:find("3 calls on your sheet", 1, true) ~= nil, p and p.text)
  T.purse(1000) T.mark() local earned = T.need("stats").earned T.answer("stop") T.wait(200)
  T.ok("and the page's Earned counts it as the sheet does", T.need("stats").earned == earned + 90 and T.says("Earned") == "$" .. (earned + 90), T.says("Earned"))
  T.ok("signed off: a tenth on top, and the sheet", not T.need("working") and T.purse() == 1090 and T.told("signed off, $90") and T.told("Sheet of your shift") and marks == 0, "$" .. T.purse() .. ", " .. T.notices())
  put(me(), 563.2, -400, 6) room = 0 T.wait(1200) T.ok("you go: nobody stays, no key", T.panel() == nil and let[id(got[2])] ~= nil, T.panel() and T.panel().text)
  T.choose("Job", PATIENT) put(me(), 563.2, -552.4, 6) T.wait(1500) T.ok("another job: nobody waits there", #got == 2 and T.panel() == nil)
  T.choose("Job", FIRE) T.toggle("Somebody at the fire station", false) T.wait(1500) T.ok("switched off: the same", #got == 2 and T.panel() == nil)
end)
T.case("the fire station: a tenth on top, with a full wallet", function()
  stage() local R = T.need("R") T.set("sheet", {from = 0, calls = 3, good = 3, pay = 900, late = 0, station = true}) T.later(function() T.set("sheet", nil) end) T.purse(20000, 100) T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  T.ok("into the account", T.need("sign", "=station")() == 90 and vh.bank() == 190, vh.bank())
end)
T.case("the fire station: ten minutes to come back", function()
  stage() T.press("End of shift") T.choose("Job", FIRE) T.toggle("Somebody at the fire station", true)
  local hour = 8 T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0) T.later(function() T.need("R").stop() end)
  put(me(), 563.2, -500, 6) T.press("Start work") T.need("sheet").station = true hour = 12 T.set("nextCall", 0) tick()
  T.ok("on the way back", T.says("Now"):find("Back to the station", 1, true) ~= nil and marks == 1, T.says("Now"))
  T.need("sheet").back = vh.ticks() - 600001 T.set("nextCall", 0) T.mark() tick() T.ok("too late: it just ends", not T.need("working") and T.told("your shift is over") and marks == 0, T.notices())
end)
T.case("the shift and its sheet", function()
  stage() T.slide("Length of a shift", 4) T.press("End of shift")
  local hour = 8 T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.need("cfg") local c = work(FIRE) off(40) c.litAt = vh.ticks() - 20000 fires = 0 off(40) fires = 1
  T.ok("it counts", T.says("This shift"):find("^Calls: 1, done well: 1") ~= nil, T.says("This shift"))
  hour = 11 T.set("nextCall", 0) tick() T.ok("three hours: it goes on", T.need("working") and call() ~= nil, T.says("Now"))
  hour = 12 tick() T.ok("four hours, but a call runs: that first", T.need("working") and call() ~= nil, T.says("Now"))
  T.press("Skip this call") T.set("nextCall", 0) T.mark() tick()
  T.ok("then the shift is over", T.need("working") == false and T.told("your shift is over") and T.told("Sheet of your shift"), T.notices())
  T.mark() T.emit("docs_ask", {}) T.wait(100) local times, ev = T.sent("docs")
  T.ok("the sheet lies in the Documents", times == 1 and ev.list[1].items[1].text:find("^Calls: 2, done well: 1") ~= nil, ev and ev.list[1].items[1].text)
end)

T.case("the part Work, a court, and Economy", function()
  stage() rankOf(0) T.choose("Job", FIRE) T.mark() T.emit("job_ask", {}) T.wait(100)
  local times, ev = T.sent("job_offer")
  T.ok("three offers", times == 3 and ev.from == "city-jobs" and ev.rank == 1 and #ev.ranks == 5 and ev.pay > 0 and ev.ok == true, times .. ", the last: " .. tostring(ev and ev.title))
  T.emit("licence", {kinds = {car = "suspended"}}) T.mark() T.emit("job_ask", {}) T.wait(100) times, ev = T.sent("job_offer")
  T.ok("no licence: no bus", ev.id == "3" and ev.ok == false and ev.why == "Your licence is suspended", ev.why)
  T.emit("licence", {kinds = {car = "valid"}})
  T.emit("job_take", {from = "city-jobs", id = "2"}) T.wait(100) T.set("nextCall", 0) tick()
  T.ok("taken there: the paramedic starts", T.need("working") and call() ~= nil and call().kind == PATIENT, T.says("Now"))
  T.mark() T.press("Skip this call") T.wait(100) times, ev = T.sent("job_over") T.ok("broken off: told", times == 1 and ev.good == false and ev.title == "Ambulance call", ev and ev.title)
  T.press("End of shift")
  T.emit("economy", {pay = 1.5, cost = 1}) T.wait(100)
  local c = work(FIRE) off(40) c.litAt = vh.ticks() - 20000 fires = 0 T.mark() off(40) fires = 1 T.wait(100)
  local want = math.floor(math.floor(c.pay) * 1.5 + .5)
  times, ev = T.sent("income") T.ok("Economy weighs the wage and hears of it", paid() == want and times == 1 and ev.sum == want and ev.kind == "wage", "$" .. paid() .. " for $" .. math.floor(c.pay))
  times, ev = T.sent("job_over") T.ok("the job is told once", times == 1 and ev.good and ev.pay == want and ev.stars == 5, ev and "$" .. ev.pay)
  T.emit("economy", {pay = 1, cost = 1})
  local com = T.need("community") T.keep(com) T.emit("verdict", {id = "v1", result = "community", days = 2}) T.wait(100)
  T.ok("community service", com.left == 2 and T.says("Community service"):find("^2 calls") ~= nil, T.says("Community service"))
  for i = 1, 2 do c = work(FIRE) off(40) c.litAt = vh.ticks() - 20000 fires = 0 T.mark() off(40) fires = 1 T.ok("call " .. i .. " without pay", paid() == 0 and com.left == 2 - i, T.notices()) end
  T.wait(100) T.ok("served: the court hears it", T.sent("community_done") == 1 and T.told("is done"), T.notices())
end)

T.case("somebody another mod reports, siren and kneeling", function()
  stage()
  local who = vh.spawn_ped(vh.find_model("a_m_y_aa_tourist_casual_mixed_mid_00"), {x = 100, y = 50, z = 5}, 0)
  T.fakeVh("nearby_people", function() return {who} end) T.fakeVh("story_person", function(p) return p == who end)      -- made by a script: one of the story's for the game
  T.emit("hospital_ask", {id = "h1", from = "city-traffic", who = "person", ped = id(who), ours = true, at = {x = 100, y = 50, z = 5}}) T.wait(100)
  local c = work(PATIENT)
  T.ok("they are the next patient", c.people[1] == who and c.at.x == 100, T.says("Distance"))
  T.need("clear")()
  local LAMP, KNEE = "VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", "TASK::TASK_START_SCENARIO_IN_PLACE_HASH"
  T.fake(LAMP, true) T.fake(KNEE, true) T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  model = "Ambulance (ambulance)" T.toggle("Siren on the way", true) T.toggle("Kneel beside the patient", true)
  sits[id(me())] = car() T.mark() c = work(PATIENT) off(200)
  T.ok("on the way the siren is on", c.siren == true and T.last(LAMP) == 1, tostring(T.last(LAMP)))
  off(20) T.ok("there it is off", c.siren == false and T.last(LAMP) == 0, tostring(T.last(LAMP)))
  sits = {} T.mark() off(2) T.ok("you kneel", c.kneel == true and T.called(KNEE) == 1, T.called(KNEE) .. " times")
  T.need("clear")() T.ok("and stand up at the end", T.called("TASK::CLEAR_PED_TASKS") >= 1, T.effects())
  model = "Sultan (sultan)"
end)

T.case("a real road, a real patient, a real fire", function()
  local delete, here, spawn = vh.delete, vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.spawn_ped
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  for part, name in pairs({firetruk = "firetruk2", ambulance = "ambulance", bus = "bus2"}) do
    local text = vh.model_name(vh.find_model(name) or 0)
    T.game("the game's " .. name .. " is the right vehicle", tostring(text):lower():find(part, 1, true) ~= nil, tostring(text))
  end
  local road, _, d = T.need("roadSpot")(250, 600)
  T.game("a road for a call", road ~= nil and d > 170 and d < 850, d and string.format("%.0f m away", d) or "none found")
  T.later(function() T.need("clear")() T.set("working", false) end)
  plain()
  T.choose("Job", PATIENT)
  local was = T.need("roadSpot")
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 1.5, y = 6.0, z = 0.0})      -- in front of you, so that the picture shows them
  T.set("roadSpot", function() return ahead, 0, 300 end)
  T.later(function() T.set("roadSpot", was) end)
  T.fake("PED::IS_PED_ON_FOOT", function(p) return p ~= me() end)                          -- you only look on
  T.press("Start work") T.set("nextCall", 0) T.wait(400)
  local who = call() and call().people[1]
  T.ok("a patient is there", who ~= nil and vh.native("ENTITY::DOES_ENTITY_EXIST", who), T.notices())
  T.game("they lie on the ground", T.till(6000, function() return vh.native("PED::IS_PED_RAGDOLL", who) end), "ragdoll " .. tostring(vh.native("PED::IS_PED_RAGDOLL", who)))
  T.shot("patient")
  T.press("End of shift")
  local spot = {x = here.x, y = here.y + 30, z = here.z}
  T.later(function() vh.native(OUT, spot, 12.0) end)
  vh.native(LIGHT, spot, 25.0, 0, 1.0, 0)
  T.game("a fire burns and is counted", T.till(4000, function() return vh.native(FIRES, spot, 9.0) > 0 end), vh.native(FIRES, spot, 9.0) .. " fires")
  vh.native(OUT, spot, 12.0) T.wait(1000)
  T.game("and can be put out", vh.native(FIRES, spot, 9.0) == 0, vh.native(FIRES, spot, 9.0) .. " fires")
end)

-- Every kind of call against every end that is not its own: you die, the game is loaded, the shift is ended, a cell, a mission, the mod is
-- switched off. Nothing of the call may be left in the world, on the map or in the count of the other mods, and they hear whether you work.
T.case("every call ends cleanly, however it ends", function()
  stage()
  local on T.fakeVh("mission", function() return on == true end)
  local bus = car()
  local function begin(kind)
    dead, sits = {}, {}
    if kind == BUS then sits[id(me())] = bus end
    if kind == BIG then work(FIRE) T.need("clear")() T.need("START")[5]() else work(kind) end
    return call()
  end
  local ENDS = {
    {"you die", function() dead[id(me())] = true tick() end, shift = false, told = "you were hurt"},
    {"a load", function() T.emit("player_spawned", {}) T.wait(60) end, shift = true},
    {"the end of the shift", function() T.press("End of shift") T.wait(60) end, shift = false, over = true},
    {"a cell", function() T.emit("custody", {on = true, place = "x"}) T.wait(60) end, shift = false, over = true, told = "they have you", why = "arrested"},
    {"a mission", function() on = true tick() on = nil end, shift = true, over = true, why = "cut short"},
    {"another job in the settings", function() T.choose("Job", call().kind == BUS and FIRE or BUS) T.wait(60) end, shift = true, over = true, told = "call handed on"},
    {"the mod is switched off", function() T.need("stopped")() T.wait(60) end, off = true},
  }
  for _, kind in ipairs({FIRE, PATIENT, BUS, BREAKDOWN, BIG}) do
    for _, e in ipairs(ENDS) do
      local from = #got + 1
      local c = begin(kind)
      local name = e[1] .. ", kind " .. kind
      if not c then T.fail("a call to end: " .. name, T.notices()) else
        local people = #(c.people or {})
        T.wait(60) T.mark() e[2]()
        local left = 0 for i = from, #got do if not let[id(got[i])] then left = left + 1 end end
        local rooms, room = T.sent("stage_people") local jobs, job = T.sent("job_on") local overs, over = T.sent("job_over")
        T.ok(name .. ": no call, no marker, no question, no line at the top", call() == nil and marks == 0 and T.panel() == nil and T.task("call") == nil, marks .. " markers, " .. tostring(T.task("call")))
        T.ok(name .. ": everybody and everything is given back", left == 0, left .. " of " .. (#got - from + 1) .. " left, " .. people .. " people")
        T.ok(name .. ": the others count nobody of it any more", rooms >= 1 and room.n == 0, rooms)
        if e.off then T.ok(name .. ": the others hear that you work no longer", jobs >= 1 and job.on == false, jobs)
        elseif e.shift then T.ok(name .. ": you stay on duty", T.need("working") == true and (jobs == 0 or job.on == true), jobs)
        else T.ok(name .. ": the shift is over, for the others too", T.need("working") == false and jobs >= 1 and job.on == false and T.get("sheet") == nil, jobs) end
        if e.over then T.ok(name .. ": Work hears of a call that was left", overs == 1 and over.good == false and over.why == e.why, over and tostring(over.why)) end
        if e.told then T.ok(name .. ": you are told", T.told(e.told), T.notices()) end
      end
      T.set("working", false) T.set("onDuty", false) T.set("sheet", nil) T.need("clear")()
    end
  end
end)

T.case("what your register says", function()
  stage() plain()
  T.choose("Job", 2)
  local function says(id, ok, why, help) T.emit("may", {id = "city-jobs." .. id, ok = ok, why = why, help = help}) T.wait(60) end
  local n, q
  for _ = 1, 2 do                                -- it asks every 20 seconds as well: on 2026-12-27, 15:06, that fell into these 400 ms, and six were counted
    T.mark() T.emit("register_changed", {id = "x"}) T.wait(400)
    n, q = T.sent("may_ask")
    if n <= 3 then break end
  end
  T.ok("the register is asked about three jobs", n == 3 and q.need.grade == 2 and q.from == "city-jobs", n)
  for _, k in ipairs({"1", "2", "3"}) do says(k, false, "Convicted: robbery. 12 days to go", "What you can do stands in Documents, Register") end
  T.later(function() for _, k in ipairs({"1", "2", "3"}) do says(k, true) end end)
  T.mark() T.press("Start work") T.wait(60)
  T.ok("a crime: no ambulance, the reason and what helps", not T.get("working") and T.told("Convicted: robbery") and T.told("Documents, Register"), T.notices())
  T.ok("and it stands on the page", T.says("Your register"):find("Convicted", 1, true) ~= nil, T.says("Your register"))
  T.choose("Job", 1) T.mark() T.emit("job_ask", {}) T.wait(100) local _, last = T.sent("job_offer")
  T.ok("the board shows it as closed", last.ok == false and last.why:find("Convicted", 1, true) and last.need:find("Documents", 1, true), tostring(last.why))
  T.need("community").left = 2 T.press("Start work") T.wait(60) T.ok("but whom the court sends may work", T.get("working") == true) T.press("End of shift") T.need("community").left = 0
  T.choose("Job", 4) T.press("Start work") T.wait(60) T.ok("the breakdown service takes everybody", T.get("working") == true, T.notices()) T.press("End of shift")
  T.choose("Job", 1) says("1", true) T.press("Start work") T.wait(60) says("1", false, "Convicted: a robbery. 30 days to go") T.mark() T.set("nextCall", 0) tick()
  T.ok("something new during the shift: it ends at the next call", not T.get("working") and call() == nil and T.told("your shift ends here"), T.notices())
end)

-- ---------------------------------------------------------------- on duty: a licence, the police, a crash, a storm (way.lua)
local function tidy() T.later(function() for _, k in ipairs({"stop", "storm"}) do T.set(k, nil, "=way") end T.set("saidAt", -1e9, "=way") T.set("licAt", -1e9, "=job") end) end
local function hear(event, v) T.emit(event, v) T.wait(60) end
T.case("every job at the wheel asks for a licence", function()
  stage() tidy() hear("licence", {kinds = {car = "suspended"}})
  for i, name in ipairs({"firefighter", "paramedic", "bus driver", "breakdown"}) do T.choose("Job", i) T.mark() T.press("Start work") T.ok(name .. ": not without one", T.need("working") == false and T.told("Your licence is suspended"), T.notices()) end
  T.emit("job_ask", {}) T.wait(60) local n, v = T.sent("job_offer") T.ok("the board says it", n == 3 and v.ok == false and v.why == "Your licence is suspended", tostring(v.why))
  T.need("cfg").way = false T.choose("Job", 4) T.press("Start work") T.ok("switched off: only the bus asks", T.need("working") == true, "") T.press("End of shift") T.need("cfg").way = true
  hear("licence", {kinds = {car = "valid"}}) work(PATIENT) T.ok("with one you are on duty", call() ~= nil, "") T.mark() hear("licence", {kinds = {car = "expired"}}) T.till(3000, function() return not T.need("working") end) T.wait(60)
  T.ok("gone during the shift: the control room rings, no mark against you", call() == nil and T.need("working") == false and T.panel() and T.panel().kind == "call" and T.panel().text:find("Come back when you have your licence", 1, true) ~= nil and T.sent("job_over") == 0, T.notices()) T.answer("yes") T.wait(2300) T.ok("once", T.panel() == nil, "")
  hear("licence", {kinds = {car = "valid"}})
end)

T.case("the police and a crash with people in the bus", function()
  stage() tidy() local body = 1.0 T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return body end) local bus = car() sits[id(me())] = bus work(BUS) local c = call()
  body = .8 tick() T.ok("an empty bus: nobody says a word", T.need("saidAt", "=way") ~= nil and not T.told("people in here"), "") c.riders = {me()} local till = c.till
  T.mark() body = .5 tick() T.ok("a crash with riders: one remark, no more", T.notices() ~= "" and call() == c, T.notices()) T.mark() body = .3 tick() T.ok("not at every bump", T.notices() == "", T.notices())
  T.mark() hear("stop_state", {id = "s", state = "talk"}) for _ = 1, 8 do tick(300) end T.ok("while the officer talks your time stands still, and somebody says something", c.till - till >= 1800 and c.cops == true and T.notices() ~= "", (c.till - till) .. " ms")
  hear("stop_state", {id = "s", state = "over", result = "ticket"}) till = c.till tick(300) T.ok("then it runs again", c.till == till, "") c.riders = {} T.mark() hear("stop_state", {id = "s", state = "over", result = "arrest"}) T.ok("an arrest ends the shift", T.need("working") == false and call() == nil and T.told("they have you") and T.sent("job_over") == 1, T.notices())
end)

T.case("a storm on duty", function()
  stage() tidy() T.slide("Break between two calls", 100) work(FIRE) T.mark() hear("storm_state", {state = "on", name = "storm", level = 2}) T.ok("the control room says so", T.told("All hands, please"), T.notices())
  luck(.2) local W = T.need("way") T.ok("many calls are people who need help", W.kind(FIRE, function() end) == 2, "") T.ok("not when your register keeps you from it", W.kind(4, function() return "no" end) == 4, "") T.ok("a bus stays a bus, with more time", W.kind(BUS, function() end) == BUS and W.time(BUS) == 1.5, "")
  luck(.5) T.need("finish")("test", nil, nil) T.near("half the break", T.need("nextCall") - vh.ticks(), 50000, 1500) hear("storm_state", {state = "over", name = "storm", level = 2}) work(FIRE) T.need("finish")("test", nil, nil) T.near("over: the whole break", T.need("nextCall") - vh.ticks(), 100000, 2500) T.ok("and only your own calls", W.kind(FIRE, function() end) == FIRE, "")
end)

load(vh.read_file("fire_test.lua"), "=fire_test.lua")()(T, {stage = stage, work = work, luck = luck, car = car, put = put, paid = paid, call = call, tick = tick, id = id, me = me,
  world = function() return {at = at, sits = sits, dead = dead, did = did, let = let, got = got} end, set = function(o) fires, model, speed = o.fires or fires, o.model or model, o.speed or speed end})
-- The ambulance call with real cases: medic_test.lua
load(vh.read_file("medic_test.lua"), "=medic_test")()(vh, T, {stage = stage, work = work, tick = function() T.set("nextTick", 0) T.wait(1) end, off = function(m) put(me(), call().at.x + m, call().at.y) T.set("nextTick", 0) T.wait(1) end, me = me, put = put, car = car, luck = luck, sits = function(p, v) sits[id(p)] = v end, free = function() sits, speed = {}, 0 end, speed = function(v) speed = v end, kill = function(p) dead[id(p)] = true end, let = function(p) return let[id(p)] end, where = function(p) return at[id(p)] end, again = function(e, p) let[id(e)], sits[id(e)], dead[id(e)] = nil, nil, nil put(e, p.x, p.y, p.z) end})
