-- Test of Rides (docs/mod-tests.md): what the part decides, with a cab that is only pretended, so it costs nothing, spawns nothing
-- and takes you nowhere. The real cab is the release test "A cab ride" (menu/rides_probe.inc).
local ID, BUNDLE = "rides", "@better-life/main.lua"
-- No entities of the game, and the host lets no such number near a native: so the part's own way to the natives (its local n) is
-- the test's while a case runs. What is not in the list goes on to the game.
local CAR, DRIVER = 900001, 900002
local answers, calls = {}, {}
local function fake(name, v) answers[name] = {v} end
local function count(name) return calls[name] or 0 end
local function answer(real)
  return function(name, ...)
    local a = answers[name]
    if not a then return real(name, ...) end
    calls[name] = count(name) + 1
    if type(a[1]) == "function" then return a[1](...) end
    return a[1]
  end
end
local MOVE, DRIVE, WANDER, FLEE = "ENTITY::SET_ENTITY_COORDS", "TASK::TASK_VEHICLE_DRIVE_TO_COORD", "TASK::TASK_VEHICLE_DRIVE_WANDER", "TASK::TASK_FLEE_PED"
local s                                          -- the situation
local function ride() return T.get("ride") end
local function state() return ride() and ride().state or "none" end
local function run() vh.wait(600) end            -- two looks of the part at it
local function row(text, path)
  local page = T.phone("app", path or "")
  for _, i in ipairs(page) do if type(i) == "table" and i.text == text then return i end end
end
local function begin()
  local me = vh.native("PLAYER::PLAYER_PED_ID")
  s = {me = me, my = {x = 0, y = 0, z = 0}, car = {x = 0, y = 160, z = 0}, seat = nil, wheel = DRIVER, speed = 14.0, stars = 0, way = {x = 2000, y = 0, z = 0}}
  for _, k in ipairs({"rides", "owed", "banned"}) do local was = T.need(k) T.later(function() T.set(k, was) end) end
  T.later(function() T.need("saveRides")() end)
  -- put back only while the part is the one this case began with: after a case that switched it off and on, the old way to the natives
  -- belongs to a run that is over (the frame makes one for each run), and through it T.need would find the old run's variables first
  local real = T.need("n") local mine = answer(real) T.set("n", mine) T.later(function() if T.get("n") == mine then T.set("n", real) end end)
  T.later(function() if ride() then T.need("over")() end end)      -- undone in reverse: this first
  answers, calls = {}, {}
  for k, v in pairs({open = false, owedFor = false, met = {}, rating = {stars = 5, n = 0}}) do
    local was = T.get(k) T.set(k, v or nil) T.later(function() T.set(k, was) end)
  end
  T.set("rides", {}) T.set("owed", 0) T.set("banned", 0)
  if T.get("owedBy") then local was = T.get("owedBy") T.set("owedBy", {jason = 0, lucia = 0, you = 0, any = 0}) T.later(function() T.set("owedBy", was) T.need("_ENV").vh.store.set("owed_by", was) end) end
  fake("CLOCK::GET_CLOCK_HOURS", 10) fake("MISC::GET_RAIN_LEVEL", 0.0)
  fake("ENTITY::GET_ENTITY_COORDS", function(e) if e == CAR or e == DRIVER or s.seat then return s.car end return s.my end)
  fake("ENTITY::DOES_ENTITY_EXIST", true)
  fake("ENTITY::IS_ENTITY_DEAD", function(e) return e == DRIVER and s.dead == true end)
  fake("ENTITY::GET_ENTITY_SPEED", function() return s.speed end)
  fake("ENTITY::GET_ENTITY_HEADING", 0.0)
  fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
  fake("PED::GET_VEHICLE_PED_IS_USING", function(p) if p == DRIVER then return s.wheel == DRIVER and CAR or nil end return s.seat and CAR or nil end)
  fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(_, i) if i == -1 then return s.wheel end return i == s.seat and me or nil end)
  fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(_, i) return i ~= s.seat end)
  fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return s.stars end)
  fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", function() return s.aim == true end)
  fake("HUD::IS_WAYPOINT_ACTIVE", function() return s.way ~= nil end)
  fake("MAP::_GET_WAYPOINT_COORDS", function() return s.way end)
  for _, k in ipairs({"PED::IS_PED_JACKING", "PED::IS_PED_SHOOTING", "PED::IS_PED_FLEEING"}) do fake(k, false) end
  fake("TASK::TASK_ENTER_VEHICLE", function(_, _, _, i) s.seat = i end)
  fake("TASK::TASK_LEAVE_ANY_VEHICLE", function() s.seat = nil end)
  fake("VEHICLE::BRING_VEHICLE_TO_HALT", function() s.speed = 0.0 end)
  for _, k in ipairs({MOVE, DRIVE, WANDER, FLEE, "ENTITY::SET_ENTITY_HEADING", "ENTITY::FREEZE_ENTITY_POSITION", "ENTITY::SET_ENTITY_AS_MISSION_ENTITY", "PED::SET_PED_INTO_VEHICLE",
      "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "PED::SET_DRIVER_ABILITY", "PED::SET_DRIVER_AGGRESSIVENESS", "TASK::CLEAR_PED_TASKS", "TASK::TASK_WANDER_STANDARD",
      "TASK::SET_DRIVE_TASK_CRUISE_SPEED", "TASK::SET_DRIVE_TASK_DRIVING_STYLE", "VEHICLE::SET_VEHICLE_ENGINE_ON", "VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY",
      "_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", "CLOCK::ADD_TO_CLOCK_TIME", "CLOCK::SET_CLOCK_TIME"}) do fake(k, nil) end
  T.fakeVh("mission", function() return s.mission == true end)
  T.fakeVh("find_model", function() return 1 end)
  T.fakeVh("road_near", function(p) if s.noRoad then return nil end return {x = p.x, y = p.y, z = 0}, 90 end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("spawn_vehicle", function(_, _, h) s.heading = h if s.refuse then return nil end return CAR end)
  T.fakeVh("spawn_ped", function() return DRIVER end)
  T.fakeVh("vehicle_parts", function() return {1, 2, 3, s.sign}, true end)      -- 1 is the body
  T.fakeVh("add_part", function(_, id) s.sign, s.signs = id, (s.signs or 0) + 1 return true end)
  T.fakeVh("release", function() s.released = (s.released or 0) + 1 return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "friendly") end)
  T.fakeVh("dim", function() end)
  T.fakeVh("prompt", function(o) s.prompt = o.text return 900003 end)
  T.purse(1000, 0)
  T.mark()
end
local function order() begin() T.press("A cab to my waypoint") T.till(3000, function() return state() == "coming" end) return state() == "coming" end
local function waiting() order() s.car = {x = 4, y = 0, z = 0} return T.till(4000, function() return state() == "waiting" end) end
local function riding() waiting() T.press("Get in") return T.till(4000, function() return state() == "riding" end) end
local function gone(what, told)
  T.till(4000, function() return ride() == nil end)
  T.ok(what, ride() == nil and (not told or T.told(told)), T.notices())
  T.ok(what .. ": cab and driver let go, no line left", s.released == 2 and T.task("ride") == nil, tostring(s.released) .. " released")
end

T.case("a ride from the order to the rating", function()
  if not T.ok("ordered", order(), state() .. " " .. T.notices()) then return end
  T.near("the road's 90 degrees became radians", s.heading, math.pi / 2, 0.001)
  T.ok("the line at the top", (T.task("ride") or ""):find("Your cab is coming", 1, true) ~= nil, tostring(T.task("ride")))
  T.ok("it drives to you", count(DRIVE) >= 1, count(DRIVE) .. " tasks")
  s.car = {x = 4, y = 0, z = 0}
  T.ok("it stops and waits", T.till(4000, function() return state() == "waiting" end), state())
  T.near("nothing paid yet", vh.cash(), 1000, 0)
  T.ok("the key to get in is offered", s.prompt == "Get in", tostring(s.prompt))
  T.press("Get in")
  T.ok("you are on your way", T.till(4000, function() return state() == "riding" end), state())
  T.near("$36 for 2 km of straight line", 1000 - vh.cash(), 36, 1)
  s.speed, s.car = 14.0, {x = 1990, y = 0, z = 0}
  gone("arrived", "Here we are")
  T.ok("the driver drives on", count(WANDER) == 1, count(WANDER) .. " tasks")
  T.ok("the phone asks for a rating", row("Rate your driver") ~= nil)
  row("Send", "rate").on()
  T.ok("five stars kept", T.need("rides")[1].stars == 5, tostring(T.need("rides")[1].stars))
end)
T.case("one road only, in the country", function()
  begin() T.fakeVh("road_near", function() return {x = 78, y = 0, z = 0}, 90 end)      -- not where the ring looks first
  T.press("A cab to my waypoint")
  T.ok("the cab comes from there", T.till(3000, function() return state() == "coming" end), state() .. ", " .. T.notices())
end)
T.case("a taxi sign on a whole car", function()
  order()
  T.ok("one sign, and no look of the game that takes the body off", s.signs == 1 and count("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH") == 0, tostring(s.signs))
  local kit = T.need("CLASSES")[1].kit
  T.ok("the numbers of the signs, as the game has them", #kit.stanierg2 == 5 and #kit.minivan == 5 and kit.stanierg2[1] == 0xF1522115 and kit.stanierg2[5] == 0xBDD43A1A
    and kit.minivan[1] == 0xA4892DB4 and kit.minivan[5] == 0x7C23DCE6, string.format("%X", kit.stanierg2[1]))
end)
T.case("a cab that drives off the wrong way", function()
  if not T.ok("it comes", order(), state()) then return end
  s.car = {x = 170, y = 0, z = 0} T.wait(600)
  local moved = count(MOVE)
  s.car = {x = 560, y = 0, z = 0} T.wait(900)
  T.ok("it is put nearer once", count(MOVE) == moved + 1 and state() == "coming", (count(MOVE) - moved) .. " times, " .. state())
  s.car = {x = 4, y = 0, z = 0}
  T.ok("and then it is there", T.till(4000, function() return state() == "waiting" end), state())
end)
-- Two halves of one road along y, 20 m apart: the right one leads north (0), the left one south (180). You stand at the right one.
local function halves(p) if p.x >= 0 then return {x = 10, y = p.y, z = 0}, 0 end return {x = -10, y = p.y, z = 0}, 180 end
T.case("a road in two halves: the cab begins where its lane leads to you", function()
  for look = 0, 3 do                             -- wherever the camera looks
    begin()
    local put, to, turned, log = nil, nil, nil, {}
    s.my, s.car = {x = 12, y = 0, z = 0}, {x = 10, y = -160, z = 0}
    T.fake("CAM::GET_GAMEPLAY_CAM_ROT", {x = 0, y = 0, z = look * math.pi / 2})
    T.fakeVh("road_near", halves)
    T.fakeVh("spawn_vehicle", function(_, at, h) put, turned = at, h return CAR end)
    T.fakeVh("log", function(text) log[#log + 1] = text end)
    fake(MOVE, function(_, at) put = at end) fake("ENTITY::SET_ENTITY_HEADING", function(_, h) turned = h end)
    fake(DRIVE, function(_, _, at) to = at end)
    T.press("A cab to my waypoint")
    T.till(3000, function() return state() == "coming" end)
    local as = ", camera " .. look * 90
    if not T.ok("first try: on your half, and the lane leads to you" .. as, put ~= nil and put.x == 10 and put.y < -80 and put.y > -330, put and string.format("%.0f, %.0f", put.x, put.y) or T.notices()) then return end
    T.near("its heading in radians" .. as, turned, 0, 0.001)
    T.ok("it drives to your side" .. as, to ~= nil and to.x == 10, to and to.x)
    T.ok("distance and heading are in the log" .. as, table.concat(log, "\n"):find("placed %d+ m away %(.-%), road 0%.00 rad") ~= nil, log[#log])
    run() s.car = {x = 10, y = -560, z = 0} log = {}      -- it drives off all the same
    T.till(3000, function() return ride() and ride().nearer end)
    T.ok("second try: the other half, from its own side" .. as, put.x == -10 and put.y > 15 and put.y < 150, string.format("%.0f, %.0f", put.x, put.y))
    T.near("the other heading" .. as, math.cos(turned), -1, 0.001)
    T.ok("it stops on that side, not a turn further on" .. as, to.x == -10 and math.abs(to.y) < 45, string.format("%.0f, %.0f", to.x, to.y))
    T.ok("that is in the log, too" .. as, table.concat(log, "\n"):find("put nearer, now %d+ m away, road 3%.14 rad") ~= nil, log[#log])
    s.car = {x = -10, y = 8, z = 0}
    T.ok("and there it waits" .. as, T.till(4000, function() return state() == "waiting" end), state())
    T.need("over")()
  end
end)
T.case("put nearer somewhere else: your half again", function()
  begin() s.my, s.car = {x = 12, y = 0, z = 0}, {x = 10, y = -160, z = 0}
  local put fake(MOVE, function(_, at) put = at end)
  T.fakeVh("road_near", halves)
  T.press("A cab to my waypoint") T.till(3000, function() return state() == "coming" end) run()
  s.my = {x = 12, y = 3000, z = 0}
  T.till(3000, function() return ride() and ride().nearer end)
  T.ok("what failed 3 km away does not count here", put ~= nil and put.x == 10 and put.y < 3000 and put.y > 2850, put and string.format("%.0f, %.0f", put.x, put.y))
end)
T.case("without the shared file: the ring round you", function()
  begin() local S = T.need("S") T.set("S", nil) T.later(function() T.set("S", S) end)
  local put T.fakeVh("spawn_vehicle", function(_, at) put = at return CAR end)
  T.press("A cab to my waypoint") T.till(3000, function() return state() == "coming" end)
  local d = put and math.sqrt(put.x ^ 2 + put.y ^ 2) or 0
  T.ok("it comes all the same", state() == "coming" and d > 119 and d < 201, string.format("%.0f m", d))
end)
T.case("stuck with you in it: on to where the lane leads to the goal", function()
  if not riding() then return T.fail("on the way", state()) end
  s.car = {x = 0, y = 1000, z = 0}
  local put fake(MOVE, function(_, at) put = at end)
  fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil)
  local r, on = ride(), T.need("onwards")
  r.drop = {x = 0, y = 2000, z = 0}
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 0}, p.y < 1080 and 180 or 0 end)      -- the first 80 m lead back
  T.ok("it goes on", on(r) == true)
  T.till(6000, function() return put ~= nil end)
  T.near("not 60 m on, where the lane leads back, but 100 m", put and put.y or 0, 1100, 1)
end)
T.case("a cab on the other side of a divided road", function()
  if not T.ok("it comes", order(), state()) then return end
  s.car = {x = 40, y = 21, z = 0} T.wait(600)
  s.car = {x = 0, y = 21, z = 0} T.wait(600)
  T.ok("as long as it gets nearer it drives", state() == "coming", state())
  s.car = {x = -14, y = 21, z = 0}
  T.ok("it does not drive past you", T.till(4000, function() return state() == "waiting" end), state())
end)
local function blocked()                                      -- it was put nearer once already, and is stuck again 90 m away
  order() s.car, s.speed = {x = 0, y = 90, z = 0}, 0.0
  T.fakeVh("road_near", function() return nil end)             -- and there is no better place
  local r = ride() r.nearer, r.first = nil, 90 r.since = vh.ticks() - 160000
  return T.till(3000, function() return state() == "kerb" end)
end
T.case("no way through: it waits, and you walk", function()
  T.ok("it stops and asks", blocked() and T.till(2000, T.panel) ~= nil and T.panel().text:find("no way through", 1, true) ~= nil, state())
  T.ok("the page has a way out, too", row("I walk to it") ~= nil and row("Send another cab") ~= nil and row("Call off the cab") ~= nil)
  T.answer("yes") run()
  T.ok("you walk: a fifth cheaper, and three minutes", state() == "waiting" and ride().price == 28 and T.told("$28"), state() .. " $" .. tostring(ride() and ride().price))
  T.wait(1200) T.ok("90 m away is not walking away", state() == "waiting" and ride().away == nil, state())
  s.my = {x = 0, y = 86, z = 0} T.press("Get in") T.till(4000, function() return state() == "riding" end)
  T.ok("and off you go for $28", state() == "riding" and vh.cash() == 972, "$" .. vh.cash())
  T.need("over")()
  blocked() T.till(2000, T.panel) T.answer("no") run() T.ok("no: called off, nothing paid", state() == "none" and T.told("No cab gets through to you") and vh.cash() == 1000, T.notices())
  blocked() ride().since = vh.ticks() - 26000 run() T.ok("no answer: the same", state() == "none" and T.told("You paid nothing"), T.notices())
  blocked() local how = {from = {x = 0, y = 0, z = 0}, way = 0, leads = 1, at = {x = 0, y = 0, z = 0}} ride().how = how
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 0}, 90 end) row("Send another cab").on() T.till(3000, function() return state() == "coming" end)
  T.ok("another cab, and it looks for another way", state() == "coming" and ride().how ~= nil and s.released >= 2, state())
end)
T.case("a goal on the other side of a divided road", function()
  if not riding() then return T.fail("on the way", state()) end
  s.car = {x = 1960, y = 28, z = 0} T.wait(600)
  s.car = {x = 2000, y = 28, z = 0} T.wait(600)
  T.ok("as long as it gets nearer it drives", state() == "riding", state())
  s.car = {x = 2020, y = 28, z = 0}
  T.ok("you are let out there, not a kilometre further on", T.till(4000, function() return state() == "out" or ride() == nil end), state())
end)
T.case("getting out half way", function()
  if not riding() then return T.fail("on the way", state()) end
  s.car = {x = 1000, y = 0, z = 0}
  T.press("Call off the cab, or get out here")
  gone("out early", "You got out early")
  T.till(3000, function() return vh.cash() > 970 end)
  T.near("half of the way comes back, the base does not", vh.cash(), 977, 2)
end)
T.case("the fare is never lost", function()
  local S = T.need("S") local clock = 5000 T.keep(S) S.minute = function() return clock end
  local function half() riding() s.car = {x = 1000, y = 0, z = 0} run() end
  local function back() T.set("quietSince", vh.ticks() - 6000) T.need("settle")() T.wait(60) end
  half() T.ok("written down while you ride", T.get("open") ~= nil and T.get("open").sum == 36 and T.get("open").at == 5000, tostring(T.get("open") and T.get("open").sum))
  T.emit("player_died", {}) T.wait(60) T.ok("you die: nothing yet", state() == "none" and vh.cash() == 964 and T.get("open").sum == 13, T.get("open") and T.get("open").sum)
  back() T.ok("back on your feet: the way not driven is paid back", vh.cash() == 977 and T.get("open") == nil and T.told("cut short"), "$" .. vh.cash())
  T.ok("no income", select(2, T.sent("untaxed")).amount == 13)
  half() T.emit("player_spawned", {}) T.wait(60) clock = 4000 back() T.ok("an older save: it was never paid", vh.cash() == 964 and T.get("open") == nil and not T.told("cut short"), "$" .. vh.cash()) clock = 5000
  half() T.emit("player_spawned", {}) T.wait(60) T.get("open").who = "lucia" back() T.ok("Lucia's fare waits for Lucia", vh.cash() == 964 and T.get("open") ~= nil, "$" .. vh.cash())
  half() s.stars = 1 gone("the police: out", "no trouble with the police") T.ok("and the rest comes back", vh.cash() == 977 and T.get("open") == nil, "$" .. vh.cash())
  half() s.car = {x = 1990, y = 0, z = 0} gone("arrived") T.ok("over: nothing is open", T.get("open") == nil and vh.cash() == 964, "$" .. vh.cash())
  T.set("owed", 40) T.set("owedFor", "lucia") T.need("payBack")() T.ok("money owed to Lucia is not given to you", vh.cash() == 964 and T.need("owed") == 40, "$" .. vh.cash()) T.set("owedFor", nil)
end)
T.case("another goal, another pace, a wrong turn", function()
  riding() s.car = {x = 1000, y = 0, z = 0} run()
  T.ok("on the way to the waypoint there is nothing to change", row("To my new waypoint") == nil)
  s.way = {x = 3000, y = 0, z = 0} local b = row("To my new waypoint") T.ok("a new one, a kilometre further: $13", b and b.right == "+ $13" and b.why == nil, b and b.right)
  b.on() run() T.ok("paid, and the cab turns to it", vh.cash() == 951 and ride().paid == 49 and ride().drop.x == 3000 and T.get("open").sum == 49 and T.told("$13 more"), "$" .. vh.cash())
  s.way = {x = 1500, y = 0, z = 0} row("To my new waypoint").on() run() T.ok("nearer: the difference comes back", vh.cash() == 970 and ride().paid == 30 and ride().drop.x == 1500, "$" .. vh.cash())
  s.way = {x = 9000, y = 0, z = 0} T.purse(5, 0) T.ok("not without the money", row("To my new waypoint").why == "Not enough in your wallet", tostring(row("To my new waypoint").why)) T.purse(970, 0)
  row("A bit faster, please").on() T.ok("faster, and it says so", ride().pace == 1.25 and T.told("hold on"), T.notices())
  row("Take your time").on() T.ok("and slower again", ride().pace == 1)
  T.need("over")() riding() s.car = {x = 1000, y = 0, z = 0} run() s.car = {x = 1000, y = 1200, z = 0} T.wait(900)
  T.ok("more than 400 m further away than before: sorry, 15 % off", T.told("the wrong turn") and vh.cash() == 969 and ride().paid == 31, "$" .. vh.cash())
  T.wait(900) T.ok("once", vh.cash() == 969, "$" .. vh.cash())
end)
T.case("the driver remembers you, and rates you", function()
  T.set("regular", false) riding() local name = ride().who s.car = {x = 1990, y = 0, z = 0} gone("arrived", "Here we are")
  local m = T.need("met")[name] T.ok("kept: the goal", m and m.n == 1 and m.goal == "your waypoint", m and tostring(m.goal))
  T.ok("five stars for you", T.need("rating").stars == 5 and T.need("rating").n == 1 and T.told("gives you 5 of 5 stars"), T.notices())
  m.goal = "The Spot" T.ok("the next time: where you went", T.need("hello")(name) == "You again! Last time it was The Spot, am I right?", tostring(T.need("hello")(name)))
  m.tip = 20 T.ok("a tip", T.need("hello")(name):find("remember the tip", 1, true) ~= nil) T.need("met")[name] = "rubbish" T.ok("rubbish is a stranger", T.need("hello")(name) == nil)
  waiting() ride().waits = vh.ticks() - 80000 T.press("Get in") T.till(4000, function() return state() == "riding" end) s.car = {x = 1990, y = 0, z = 0} gone("kept waiting", "Here we are")
  T.ok("four stars", T.told("gives you 4 of 5 stars"), T.notices())
  T.set("regular", name) riding() name = ride().who s.aim = true gone("scared", "You scared your driver")
  T.ok("one star, and your own driver is gone", T.need("rating").stars == 1 and T.need("regular") == false and T.need("met")[name].bad == true and T.told("does not drive you any more"), T.need("rating").stars)
  T.ok("they do not forget it", T.need("hello")(name):find("No trouble today", 1, true) ~= nil) s.aim = nil
  begin() T.set("rating", {stars = 3.0, n = 5}) T.ok("under 3.2: 10 % more", T.need("priceOf")(T.need("CLASSES")[1], {x = 0, y = 0}, {x = 2000, y = 0}) == 39, T.need("priceOf")(T.need("CLASSES")[1], {x = 0, y = 0}, {x = 2000, y = 0}))
  T.ok("and the app says why", row("What the drivers think of you").right == "3.0 of 5" and row("What the drivers think of you").sub ~= nil)
end)
T.case("why nobody comes", function()
  for what, set in pairs({["Not while the police are after you"] = function() s.stars = 1 end, ["Not in a mission"] = function() s.mission = true end,
      ["Not enough in your wallet"] = function() T.purse(5, 0) end, ["You are nearly there"] = function() s.way = {x = 50, y = 0, z = 0} end,
      ["No road near you"] = function() s.noRoad = true end}) do
    begin() set() T.press("A cab to my waypoint")
    T.ok(what, T.told(what) and ride() == nil, T.notices())
  end
  begin() s.refuse = true T.press("A cab to my waypoint") T.till(3000, function() return ride() == nil end)
  T.ok("spawning is off: it says where the switch is", T.told("experimental spawning") and ride() == nil, T.notices())
end)
T.case("the cab fails or you scare it", function()
  order() s.stars = 2 gone("stars while it comes", "saw the police")
  waiting() s.aim = true gone("a gun at the driver", "You scared your driver")
  T.till(4000, function() return count(FLEE) > 0 end)
  waiting() s.wheel = s.me gone("the cab stolen", "You took the cab")
  T.ok("nobody comes for ten minutes", T.need("banned") > vh.ticks() + 590000, tostring(T.need("banned") - vh.ticks()))
  riding() s.dead = true gone("the driver is dead", "Your driver is dead")
  T.till(3000, function() return vh.cash() == 1000 end)
  T.near("the whole fare is back", vh.cash(), 1000, 0)
end)
T.case("the test ride: skipped, or driven all the way", function()
  begin() T.emit("ride_test", {})
  T.till(3000, function() return state() == "coming" end)
  T.ok("it has its goal in its name", T.says("Your cab"):find("the test goal %(%-?%d+, %-?%d+%)") ~= nil, T.says("Your cab"))
  s.car = {x = 4, y = 0, z = 0}
  T.ok("you get in by yourself", T.till(9000, function() return state() == "riding" end), state())
  local moves = count(MOVE)
  T.ok("after 12 s the rest is skipped", T.till(16000, function() return count(MOVE) > moves end), count(MOVE) .. " moves")
  T.till(9000, function() return ride() == nil end)
  begin() T.emit("ride_test", {way = "whole"})
  T.till(3000, function() return state() == "coming" end)
  s.car = {x = 4, y = 0, z = 0}
  T.till(9000, function() return state() == "riding" end)
  moves = count(MOVE)
  T.wait(20000)
  T.ok("whole: nothing is skipped", state() == "riding" and count(MOVE) == moves, state() .. ", " .. count(MOVE) - moves .. " moves")
  local goal = ride().drop
  s.car = {x = goal.x, y = goal.y, z = 0}
  gone("whole: driven there", "Here we are")
end)
T.case("a door that never opens: the cab does not wait for ever", function()
  waiting()
  fake("TASK::TASK_ENTER_VEHICLE", nil)
  fake("PED::SET_PED_INTO_VEHICLE", nil)
  local tries = 0
  ride().waits = ride().waits - 80000                -- 80 of the 120 seconds are over
  T.till(150000, function() if state() == "waiting" and ride() then T.press("Get in") tries = tries + 1 end return ride() == nil end)
  T.ok("it leaves after two minutes in all", ride() == nil and T.told("The cab left without you"), state() .. ", " .. tries .. " tries, " .. T.notices())
end)
T.case("the skip waits for the ground, and never leaves you in the dark", function()
  if not riding() then return T.fail("on the way", state()) end
  local loaded, frozen = false, nil
  fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", function() return loaded end)
  fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil)
  fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) frozen = on end)
  T.press("Skip the ride")
  T.wait(5000)
  T.ok("no ground yet: held in place", frozen == true and state() == "riding", tostring(frozen) .. ", " .. state())
  loaded = true
  T.till(4000, function() return frozen == false end)
  T.ok("ground: let go", frozen == false, tostring(frozen))
  gone("arrived", "the rest is on foot")
  if not riding() then return T.fail("on the way again", state()) end
  local dark = nil
  T.fakeVh("dim", function(a) dark = a end)
  T.press("Skip the ride") T.wait(1200)
  fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= CAR end)      -- the game took the cab away meanwhile
  T.till(6000, function() return ride() == nil end)
  T.ok("the cab gone in the dark: it ends", ride() == nil and T.told("Your cab is gone"), state() .. " " .. T.notices())
  T.ok("and it is light again", dark == 0, tostring(dark))
end)
T.case("ordered by another part", function()
  begin()
  T.emit("ride_ask", {name = "the test", x = 1500, y = 0, z = 0}) run()
  T.ok("you are asked first", T.told("Order a cab for") and ride() == nil, T.notices())
  T.answer("no") run()
  local _, e = T.sent("ride")
  T.ok("no is no", ride() == nil and e and e.state == "off", e and e.state)
end)

-- ------------------------------------------------------------------ since 0.2.0
local function fresh()                           -- nobody known, no firm, no driver of your own
  begin()
  T.later(function() T.need("saveDrivers")() end)      -- undone in reverse: after the values are back
  for k, v in pairs({good = {}, regular = false, shared = false, firm = {}, others = {}, company = {}, known = {}, sent = {}}) do
    local was = T.need(k) T.later(function() T.set(k, was) end) T.set(k, v)
  end
end
local function price() local w = row("Cab", "way") return w and tonumber(w.right:match("%d+")) or 0 end
local function text(path, part) for _, i in ipairs(T.phone("app", path)) do if type(i) == "table" and i.text:find(part, 1, true) then return i end end end

T.case("rain and the rush hour", function()
  fresh()
  T.near("a dry morning at ten: $36", price(), 36, 0)
  for _, v in ipairs({{10, .8, 45, "It rains: 25 %"}, {17, 0.0, 43, "rush hour: 20 %"}, {8, .8, 54, "50 % more"}, {19, 0.0, 36}, {9, .2, 36}}) do
    fake("CLOCK::GET_CLOCK_HOURS", v[1]) fake("MISC::GET_RAIN_LEVEL", v[2])
    T.near(string.format("%d o'clock, rain %.1f", v[1], v[2]), price(), v[3], 1)
    if v[4] then T.ok("the page says why", text("way", v[4]) ~= nil, v[4])
    else T.ok("and the page says nothing about a surcharge", text("way", "25 %") == nil and text("way", "20 %") == nil and text("way", "50 % more") == nil, "nothing to say") end
  end
  fake("CLOCK::GET_CLOCK_HOURS", 17) T.toggle("Dearer in the rain and in the rush hour", false) T.near("switched off", price(), 36, 0)
end)

T.case("the driver talks", function()
  fresh() T.toggle("The driver talks", true) if not riding() then return T.fail("on the way", state()) end
  local r = ride() T.ok("a driver with a name", r.person ~= nil and r.who == r.person.name, r.who)
  s.speed = 14.0 r.since = vh.ticks() - 6100 T.mark() run() T.ok("first something about themselves", T.told(r.person.say:sub(1, 25)), T.notices())
  r.since = vh.ticks() - 20100 run() local p = T.panel()
  T.ok("then a short question, yes or no", p ~= nil and p.kind == "call" and p.text == r.person.talks[1].ask, p and p.text)
  T.shot("driver") T.answer(r.person.talks[1].fit or "yes") run() T.ok("the answer they like", r.liked == 1 and T.panel() == nil, tostring(r.liked))
  r.since = vh.ticks() - 45100 run() T.ok("a second one", T.panel() ~= nil and T.panel().text == r.person.talks[2].ask, T.panel() and T.panel().text)
  T.answer(nil, "timeout") run() T.ok("no answer changes nothing", r.liked == 1 and state() == "riding", state())
  r.since = vh.ticks() - 90000 run() T.ok("two are enough", T.panel() == nil, "quiet")
  T.need("over")() T.toggle("The driver talks", false) riding() r = ride() r.since = vh.ticks() - 30000 T.mark() run()
  T.ok("switched off: not a word", T.panel() == nil and not r.said, "quiet")
end)

T.case("a driver of your own after three good rides", function()
  fresh() local well = T.need("wentWell")
  well("Marta") well("Otis") well("Marta") T.ok("two are not enough", T.need("regular") == false, tostring(T.need("good").Marta))
  local before, times = price(), 0 local who = T.need("whoComes") for _ = 1, 200 do if who().name == "Marta" then times = times + 1 end end
  T.ok("who you got on with comes more often", times > 60, times .. " of 200")
  T.set("rides", {{name = "x", x = 9, y = 9, z = 0, class = "cab", price = 30, who = "Marta", fresh = true}}) T.set("stars", 5) T.set("tip", 1)
  T.mark() row("Send", "rate").on() T.ok("the third with five stars: Marta drives you", T.need("regular") == "Marta" and T.told("Marta drives you from now on"), T.notices())
  T.near("10 % less", price(), before * .9, 1) T.ok("it says so", T.says("Your own driver") == "Marta" and text("way", "10 % less") ~= nil, T.says("Your own driver"))
  order() T.ok("and Marta comes", ride() ~= nil and ride().who == "Marta", ride() and ride().who)
end)

T.case("a cab for somebody else", function()
  fresh() T.toggle("The driver talks", false)
  T.ok("nobody known: it says so", text("for", "You know nobody") ~= nil)
  T.emit("contacts", {from = "friends", list = {{id = "a", name = "Benny", acts = {}}}}) T.emit("contacts", {from = "home", list = {{id = "b", name = "Landlord", acts = {}}}})
  T.emit("known", {list = {{id = "1", name = "Rosa"}, {id = "2", name = "Benny"}, {id = "3"}}}) T.wait(100)
  local n = 0 for _, i in ipairs(T.phone("app", "for")) do if i.kind == "button" then n = n + 1 end end
  T.ok("friends and people you know, each once", n == 2 and row("Benny", "for") ~= nil and row("Rosa", "for") ~= nil, n .. " people")
  local sum = T.need("forPrice")() T.near("as much as 3 km", sum, 49, 0)
  local call = nil T.fakeVh("after", function(ms, fn) call = {ms, fn} return 900010 end)
  T.mark() row("Rosa", "for").on() T.ok("paid now, no car near you", vh.cash() == 1000 - sum and T.told("A cab for Rosa") and ride() == nil, T.notices()) do local k, e = T.sent("expense") T.ok("and Economy hears of it", k > 0 and e.sum == sum, k .. " times, " .. tostring(e and (e.sum or e.amount))) end
  T.ok("one at a time for each", row("Rosa", "for").why == "On the way" and row("Benny", "for").why == nil, tostring(row("Rosa", "for").why))
  T.ok("one and a half to two and a half minutes", call ~= nil and call[1] >= 90000 and call[1] <= 150000, call and call[1])
  call[2]() T.wait(100) local k, e = T.sent("ride_for") T.ok("home, and thankful", T.told("Rosa is home and says thank you") and k == 1 and e.name == "Rosa" and e.home == true, T.notices())
  T.mark() T.emit("ride_ask", {who = "Kim", name = "the beach", x = 1500, y = 0, z = 0}) run() T.ok("another part may ask for one", T.panel() ~= nil and T.panel().text == "A cab for Kim, $49? To: the beach", T.panel() and T.panel().text)
  T.answer("yes") call[2]() T.wait(100) k, e = T.sent("ride_for") T.ok("and hears where they are", k == 1 and e.name == "Kim" and e.place == "the beach", T.notices())
  T.purse(5, 0) T.ok("too little money: it says so", row("Benny", "for").why == "Not enough in your wallet", tostring(row("Benny", "for").why))
end)

T.case("a shared ride", function()
  fresh() T.toggle("The driver talks", false) local full = price()
  row("Shared ride").on() T.near("30 % less", price(), full * .7, 1) T.ok("the row says on", row("Shared ride").right == "on", row("Shared ride").right)
  T.emit("with", {from = "partner", kind = "partner", n = 1, seats = 1}) T.wait(100) T.near("not with company: they need the seats", price(), full, 0) T.ok("the row says why", row("Shared ride").why == "Somebody is with you", tostring(row("Shared ride").why))
  T.emit("with", {from = "partner", kind = "partner", n = 0, seats = 0}) T.wait(100)
  local SECOND, made, left = 900004, 0, 0
  local function go()
    T.set("shared", true) made, left = 0, 0
    T.fakeVh("spawn_ped", function() made = made + 1 return made == 1 and DRIVER or SECOND end)
    local using = answers["PED::GET_VEHICLE_PED_IS_USING"][1] fake("PED::GET_VEHICLE_PED_IS_USING", function(p) if p == SECOND then return left == 0 and CAR or nil end return using(p) end)
    fake("TASK::TASK_LEAVE_ANY_VEHICLE", function(p) if p == SECOND then left = left + 1 else s.seat = nil end end)
    T.press("A cab to my waypoint") T.till(3000, function() return state() == "coming" end)
  end
  go() T.ok("somebody sits in front already", made == 2 and ride().second == SECOND, made .. " people")
  s.car = {x = 4, y = 0, z = 0} T.till(4000, function() return state() == "waiting" end) T.press("Get in") T.till(4000, function() return state() == "riding" end)
  s.speed, s.car = 14.0, {x = 900, y = 0, z = 0} run() T.ok("before half way it drives on", left == 0 and state() == "riding", left)
  s.car = {x = 1100, y = 0, z = 0} T.mark() local drives = count(DRIVE) run() run()
  T.ok("half way they get out", left == 1 and T.told("Somebody gets out here"), T.notices())
  T.till(6000, function() return count(DRIVE) > drives end) T.ok("and on it goes", count(DRIVE) == drives + 1 and ride().second == nil and s.released == 1 and state() == "riding", state())
  T.need("over")()
  s.released = 0 T.set("others", {crew = {n = 2, at = vh.ticks()}}) s.seat = nil go() T.ok("the stage is full: you drive alone", made == 1 and ride().second == nil, made .. " people")
  T.need("over")() T.set("others", {}) s.released = 0 go() T.press("Call off the cab, or get out here") T.ok("called off: all three let go", s.released == 3 and ride() == nil, tostring(s.released))
end)

-- Somebody is with you: MATE is in the seat s.mate, or in none.
local MATE = 900005
local function mated()
  fresh() T.toggle("The driver talks", false)
  fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(_, i) if i == -1 then return s.wheel end if i == s.seat then return s.me end return i == s.mate and MATE or nil end)
  fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(_, i) return i ~= s.seat and i ~= s.mate and i <= (s.last or 2) end)
  T.set("crowd", {}) T.later(function() T.set("crowd", {}) end)
end
local function rosa(kind) T.emit("with", {from = "friends", kind = kind or "friend", n = 1, seats = 1, names = {"Rosa"}}) T.wait(60) end
local function aboardNow() T.press("A cab to my waypoint") T.till(3000, function() return state() == "coming" end) s.car = {x = 4, y = 0, z = 0} T.till(4000, function() return state() == "waiting" end) rosa(s.kind) T.mark() T.press("Get in") run() end

T.case("the cab waits for who is with you", function()
  mated() aboardNow()
  T.ok("you sit, Rosa does not: it stands and says so", state() == "boarding" and (T.task("ride") or ""):find("Waiting for Rosa", 1, true) ~= nil and T.told("somebody else coming"), tostring(T.task("ride")))
  T.near("nothing paid yet", vh.cash(), 1000, 0)
  s.mate = 0 T.ok("she sits: off", T.till(2000, function() return state() == "riding" end), state()) T.near("paid now", 1000 - vh.cash(), 36, 1)
  s.speed, s.car = 14.0, {x = 1990, y = 0, z = 0} T.till(3000, function() return state() == "out" and s.seat == nil end) run()
  T.ok("there: it does not drive off with her", ride() ~= nil and (T.task("ride") or ""):find("still getting out", 1, true) ~= nil and count(WANDER) == 0, tostring(T.task("ride")))
  s.mate = nil gone("she is out: it goes")
  mated() aboardNow() local from = vh.ticks() T.till(16000, function() return state() == "riding" end)
  T.ok("she does not come: after 12 s it goes without her", state() == "riding" and vh.ticks() - from > 9000 and vh.ticks() - from < 13500 and T.told("the next one"), vh.ticks() - from .. " ms, " .. T.notices())
  T.need("over")()
  mated() aboardNow() s.seat = nil run() T.ok("you get out again meanwhile: it waits as before, nothing paid", state() == "waiting" and vh.cash() == 1000, state()) T.need("over")()
  mated() s.last = 0 s.seat = nil aboardNow() T.till(3000, function() return state() == "riding" end) T.ok("one seat only: it says so and does not wait", state() == "riding" and T.told("no seat left for Rosa"), T.notices()) T.need("over")()
  for _, k in ipairs({"pet", "fare"}) do mated() s.kind = k aboardNow() T.till(2000, function() return state() == "riding" end) T.ok("not for a " .. k, state() == "riding" and not T.told("somebody else"), state()) T.need("over")() end
  mated() T.toggle("The cab waits for who is with you", false) aboardNow() T.till(2000, function() return state() == "riding" end) T.ok("switched off: as before", state() == "riding", state()) T.need("over")()
end)

T.case("a cab in a storm", function()
  fresh() T.toggle("The driver talks", false) T.set("storm", nil) T.later(function() T.set("storm", nil) end)
  local function blow(state_, level) T.emit("storm_state", {state = state_, name = "storm", level = level}) T.wait(60) end
  blow("warning", 2) T.near("a warning changes nothing", price(), 36, 0)
  blow("on", 2) T.near("75 % more", price(), 63, 1) T.ok("the page says why", text("way", "75 % more") ~= nil)
  T.press("A cab to my waypoint") T.wait(3000) T.ok("and it takes longer", state() == "making" and (T.task("ride") or ""):find("Slow going", 1, true) ~= nil, tostring(T.task("ride")))
  T.ok("but it comes", T.till(50000, function() return state() == "coming" end), state()) T.need("over")()
  blow("on", 3) T.mark() T.press("A cab to my waypoint") run() T.ok("nobody drives in a hurricane", ride() == nil and T.told("hurricane"), T.notices())
  T.emit("contacts", {from = "friends", list = {{id = "a", name = "Benny", acts = {}}}}) T.wait(60) T.ok("nor for somebody else", tostring((row("Benny", "for") or {}).why):find("hurricane", 1, true) ~= nil)
  T.toggle("Storms slow the cabs down", false) T.near("switched off: as ever", price(), 36, 0) T.toggle("Storms slow the cabs down", true)
  blow("over", 3) T.near("over: as before", price(), 36, 0) T.press("A cab to my waypoint") T.ok("and at once", T.till(3000, function() return state() == "coming" end), state())
end)

T.case("a car of your own firm, and the moving van", function()
  fresh() local full = price()
  T.emit("taxi_firm", {open = true, drivers = 1}) T.wait(100) T.near("your own firm: half the price", price(), full / 2, 1) T.ok("the page says so", text("way", "your own firm") ~= nil)
  T.emit("taxi_firm", {open = true, drivers = 0}) T.wait(100) T.near("without a driver: the full price", price(), full, 0)
  T.emit("taxi_firm", {open = true, drivers = 1}) T.wait(100) T.need("firm").at = vh.ticks() - 31000 T.near("not heard of for half a minute: the full price", price(), full, 0)
  T.ok("no van to a waypoint", row("Moving van", "way") == nil)
  T.set("places", {Homes = {{name = "My flat", x = 2000, y = 0, z = 0}}}) T.later(function() T.set("places", {}) end)
  local home = row("My flat", "places") local van = row("Moving van", home.open)
  T.near("to a home there is one: $40 and $3 for 100 m", tonumber(van.right:match("%d+")), 118, 1)
  van.on() T.ok("and it comes", T.till(3000, function() return state() == "coming" end) and ride().class.id == "moving", state())
end)

-- ---- the audit of 2026-12: a cell, a mission, and a part that goes off while a paid cab is on its way
T.case("not out of a cell, and no question about a friend's cab in a mission", function()
  begin() T.later(function() T.emit("custody", {on = false}) T.wait(60) end)
  T.emit("custody", {on = true, place = "x"}) T.wait(60) T.mark() T.press("A cab to my waypoint")
  T.ok("held by the police: nobody comes, and it says why", T.told("Not while the police hold you") and ride() == nil, T.notices())
  T.emit("custody", {on = false}) T.wait(60) s.mission = true T.mark() T.emit("ride_ask", {who = "Kim", name = "the beach", x = 1500, y = 0, z = 0}) run()
  local k, e = T.sent("ride") T.ok("a mission: nobody asks you, whoever asked hears no", T.panel() == nil and k >= 1 and e.state == "off" and T.told("Not in a mission"), T.notices())
end)
T.case("the part goes off while a friend's cab is on its way", function()
  fresh() T.toggle("The driver talks", false)
  T.emit("known", {list = {{id = "1", name = "Rosa"}}}) T.wait(100)
  row("Rosa", "for").on() T.wait(60) T.ok("paid", vh.cash() < 1000 and row("Rosa", "for").why == "On the way", vh.cash())
  T.mark() T.need("switchPart", BUNDLE)(ID, false) T.till(2000, function() return T.need("running", BUNDLE)[ID] == nil end) T.wait(200)
  local k, e = T.sent("ride_for") T.ok("the cab was paid: Rosa arrives all the same", k == 1 and e.name == "Rosa" and e.home == true, k)
  T.need("switchPart", BUNDLE)(ID, true) T.till(2000, function() return T.need("running", BUNDLE)[ID] ~= nil end) T.wait(200)
end)

T.case("two full wallets: what Jason is owed never reaches Lucia", function()
  begin() local who = "player_jason" T.fakeVh("model_name", function() return who, "ped" end)
  local turn, give, pay = T.need("turn"), T.need("giveBack"), T.need("payBack")
  T.later(function() who = nil T.fakeVh("model_name", nil) turn() end)
  turn() T.fakeVh("cash_add", function() return false, "your wallet is full" end)
  give(30) who = "player_lucia" turn() give(50)                        -- both rides cut short, both wallets full
  T.fakeVh("cash_add", nil) T.purse(1000, 0) pay() pay() T.ok("Lucia gets her 50, not 80", vh.cash() == 1050, "$" .. vh.cash())
  who = "player_jason" turn() T.purse(1000, 0) pay() pay() T.ok("and Jason his 30", vh.cash() == 1030, "$" .. vh.cash())
  pay() T.ok("nothing twice", vh.cash() == 1030, "$" .. vh.cash())
end)
T.case("each of the two has rides and drivers of their own, kept the way Street life keeps its lists", function()
  begin() local who = "player_jason" T.fakeVh("model_name", function() return who, "ped" end)
  local turn, store = T.need("turn"), T.need("_ENV").vh.store
  local keys = {"rides_jason", "rides_lucia", "regular_jason", "regular_lucia"} local was = {} for _, k in ipairs(keys) do was[k] = store.get(k, nil) end
  T.later(function() for _, k in ipairs(keys) do store.set(k, was[k]) end who = nil T.fakeVh("model_name", nil) turn() end)
  store.set("rides_jason", {{name = "The pier", x = 10, y = 20, who = "Otis"}}) store.set("regular_jason", "Otis") store.set("rides_lucia", nil) store.set("regular_lucia", nil)
  T.set("who", nil, "=whose") turn() T.ok("Jason's", #T.get("rides") == 1 and T.get("rides")[1].name == "The pier" and T.get("regular") == "Otis", #T.get("rides"))
  who = "player_lucia" turn() T.ok("Lucia has none of it", #T.get("rides") == 0 and T.get("regular") == false, #T.get("rides"))
  who = "a_c_dog_01" turn() T.ok("an animal or a costume is no third person", #T.get("rides") == 0 and T.need("who")() == "lucia", tostring(T.need("who")()))
  who = "player_jason" T.emit("player_spawned", {}) T.wait(60) T.ok("at a change, as the menu tells it: at once", #T.get("rides") == 1, #T.get("rides"))
end)
T.case("your own driver offers their number", function()
  begin() local went, met, good = T.need("wentWell"), T.need("met"), T.need("good") local regular = T.get("regular")
  T.later(function() T.set("regular", regular) good.Otis = nil met.Otis = nil T.need("saveDrivers")() end)
  local friends = true T.fakeVh("better", {running = function(id) return id == "friends" and friends end})
  T.set("regular", false) good.Otis = 2 met.Otis = {n = 3, model = 0x1234} T.mark() went("Otis") T.wait(2800)
  T.ok("the third good ride: your own driver, and a question", T.get("regular") == "Otis" and T.panel() ~= nil and T.panel().name == "Otis" and T.panel().text:find("my number", 1, true) ~= nil, T.panel() and T.panel().text)
  T.answer("yes") T.wait(100) local k, e = T.sent("friend_add")
  T.ok("yes: Friends hears it, with what they look like", k == 1 and e.name == "Otis" and e.model == "0x1234" and e.who == "rides:Otis", k)
  T.mark() T.emit("friend_added", {who = "rides:Otis", ok = false}) T.wait(60) T.ok("six friends already: it says so", T.told("six friends already"), T.notices())
  T.set("regular", false) good.Otis = 2 T.mark() went("Otis") T.wait(2800) T.ok("asked once", T.panel() == nil)
  T.set("regular", false) good.Ines = 2 met.Ines = {n = 3, model = 0x1235} friends = false went("Ines") T.wait(2800) T.ok("without the part Friends: nothing", T.panel() == nil) good.Ines = nil met.Ines = nil
  friends = true T.toggle("Your own driver may become a friend", false) T.set("regular", false) good.Dee = 2 met.Dee = {n = 3, model = 0x1236} went("Dee") T.wait(2800) T.ok("switched off: nothing", T.panel() == nil)
  good.Dee = nil met.Dee = nil T.toggle("Your own driver may become a friend", true)
end)
