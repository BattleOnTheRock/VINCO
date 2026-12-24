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
  for _, row in ipairs({"Three questions at the patient", "Drive patients to a hospital", "Bus lines with names", "Ask me before each call"}) do T.toggle(row, false) end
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
  T.mark() T.press("Start work") T.ok("once is enough", T.told("you are at work"), T.notices())
  stars = 1 T.set("nextCall", 0) tick() T.ok("no call while the police are after you", call() == nil, T.says("Now"))
  stars = 0 tick() T.ok("then the first call", call() ~= nil and marks == 1 and T.says("Now") == "A patient to help", T.says("Now"))
  T.mark() T.press("Skip this call")
  T.ok("skipped, the next in a moment", call() == nil and marks == 0 and T.told("handed on") and T.need("nextCall") - vh.ticks() <= 4000, T.notices())
  T.set("nextCall", 0) tick()
  T.mark() T.press("End of shift") T.ok("the end takes the call away too", call() == nil and T.told("off duty") and T.says("Now") == "Off duty", T.notices())
  T.set("nextCall", 0) tick() T.ok("off duty nobody calls", call() == nil, T.says("Now"))
  T.key("Start work / end of shift") T.ok("the key: on duty", T.need("working") == true, T.says("Now"))
  T.key("Start work / end of shift") T.ok("the key again: off duty", T.need("working") == false, T.says("Now"))
  work(FIRE) T.choose("Job", PATIENT)
  T.ok("another job: the old call goes, a new one comes", call() == nil and T.need("working") and T.need("nextCall") > vh.ticks(), T.says("Now"))
  T.set("nextCall", 0) tick() T.ok("of the new job", call() ~= nil and call().kind == PATIENT, T.says("Now"))
  dead[id(me())] = true tick() T.ok("you die: the shift is over", call() == nil and T.need("working") == false, T.says("Now"))
  dead = {} work(PATIENT) T.emit("player_spawned", {}) T.wait(100)
  T.ok("back in the world: no old call", call() == nil and marks == 0, T.says("Now"))
end)

T.case("where the calls are", function()
  stage()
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
  c = work(PATIENT) dead[id(c.people[1])] = true T.mark() off(100)
  T.ok("the patient dies: no pay", call() == nil and paid() == 0 and T.told("did not make it"), T.notices())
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
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  local done = T.says("Calls done") T.mark() worth()
  T.ok("a full wallet: it says so and counts nothing", T.told("not paid: the wallet is full") and T.says("Calls done") == done, T.notices())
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
  T.answer("water") hold(24, 3)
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
  c = there(2) T.mark() T.purse(1000) T.answer("tow") T.wait(2200)
  T.ok("without City services one fetches it later", call() == nil and paid() > 0 and T.told("fetches it later"), T.notices())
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

T.case("the shift and its sheet", function()
  stage() T.slide("Length of a shift", 4) T.press("End of shift")
  local hour = 8 T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end) T.fake("CLOCK::GET_CLOCK_MINUTES", 0)
  T.need("cfg") local c = work(FIRE) off(40) c.litAt = vh.ticks() - 20000 fires = 0 off(40) fires = 1
  T.ok("it counts", T.says("This shift"):find("^1 calls, 1 done well") ~= nil, T.says("This shift"))
  hour = 11 T.set("nextCall", 0) tick() T.ok("three hours: it goes on", T.need("working") and call() ~= nil, T.says("Now"))
  hour = 12 tick() T.ok("four hours, but a call runs: that first", T.need("working") and call() ~= nil, T.says("Now"))
  T.press("Skip this call") T.set("nextCall", 0) T.mark() tick()
  T.ok("then the shift is over", T.need("working") == false and T.told("your shift is over") and T.told("Sheet of your shift"), T.notices())
  T.mark() T.emit("docs_ask", {}) T.wait(100) local times, ev = T.sent("docs")
  T.ok("the sheet lies in the Documents", times == 1 and ev.list[1].items[1].text:find("^2 calls, 1 done well") ~= nil, ev and ev.list[1].items[1].text)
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
  T.fakeVh("nearby_people", function() return {who} end)
  T.emit("hospital_ask", {id = "h1", from = "city-traffic", who = "person", ped = id(who), at = {x = 100, y = 50, z = 5}}) T.wait(100)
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
