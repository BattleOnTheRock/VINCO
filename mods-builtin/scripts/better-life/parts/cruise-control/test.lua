-- Test of Cruise control (docs/mod-tests.md): it holds the speed, changes it, lets go at the brake, and never touches the menu's
-- own switches for good. The car is a stand-in: you are its "vehicle", its speed is a number here, nothing reaches the game.
local SPEED, USING, WHEELS, TOP, PUSH = "ENTITY::GET_ENTITY_SPEED", "PED::GET_VEHICLE_PED_IS_USING", "VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", "VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", "VEHICLE::SET_VEHICLE_FORWARD_SPEED"
local PLACE, AHEAD, ENGINE = "ENTITY::GET_ENTITY_COORDS", "ENTITY::GET_ENTITY_FORWARD_VECTOR", "_UNNAMED::_0xD33613CFE552CF8A"
local KEYS_ROW, ONOFF_ROW = "Cruise control keys", "Cruise control on / off"
local ON_OFF = "Cruise control on / off"
local car = {}                                               -- ms, wheels, top (m/s), held (a key), there, back (it rolls backwards), runs (the engine), asked (how often)
local rows = {}                                              -- the menu's rows the mod pressed
local gaugeOn = false                                        -- the menu's own switch, as the mod sees it

local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function world(kph)
  local ped = me()
  car = {ms = kph / 3.6, wheels = true, top = 60, held = nil, there = true, runs = true}
  rows, gaugeOn = {}, false
  T.fake(USING, function() return car.there and ped or nil end)
  T.fake(SPEED, function() return car.ms end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() if not car.rides then return ped end end)
  T.fake(WHEELS, function() return car.wheels end)
  T.fake("VEHICLE::IS_THIS_MODEL_A_BOAT", function() return car.boat or false end)
  T.fake("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", function() return car.high or 0.5 end)
  T.fake(TOP, function() return car.top end)
  T.fake(PUSH, function(_, v) car.ms = v car.most = math.max(car.most or 0, v) end)
  local x, at = 0, vh.ticks()                                -- it moves by its speed: the mod reads the direction from the way
  T.fake(PLACE, function()
    local now = vh.ticks()
    x, at = x + (car.back and -1 or 1) * car.ms * (now - at) / 1000, now
    return {x = x, y = 0, z = 10}
  end)
  T.fake(AHEAD, {x = 1, y = 0, z = 0})
  T.fake(ENGINE, function() car.asked = (car.asked or 0) + 1 return car.runs end)
  T.fakeVh("key_down", function(k) return car.held == k end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("row", function(tab, row, v) rows[#rows + 1] = row .. "=" .. tostring(v) if row == KEYS_ROW then gaugeOn = v end return true, v end)
  T.fakeVh("row_state", function() return true, gaugeOn end)
  T.fakeVh("speedometer_cruise", function() return gaugeOn end)
  T.fakeVh("clock", function() return vh.ticks() end)        -- the mod measures its steps with it: here the clock of the test
end
local function own(kph)                                      -- its own cruise control, switched off when the case is over
  world(kph)
  T.keep(T.need("cfg"))
  T.choose("Cruise control", "On its own")
  local set = T.need("target")
  T.later(function() T.need("stop")() T.set("target", set) end)
  T.wait(200)
end
local function kph() return car.ms * 3.6 end
local function isOn() return T.says("Cruise control") == "ON" end

T.case("on foot it does nothing", function()
  own(0)
  car.there = false
  T.mark()
  T.press(ON_OFF) T.wait(300)
  T.ok("it asks for a vehicle", T.told("get in a vehicle first") and not isOn(), T.notices())
  T.ok("the panel knows it", T.says("You drive") == "Not in a vehicle", T.says("You drive"))
  T.ok("nothing is pushed", T.called(PUSH) == 0, T.called(PUSH) .. " times")
  car.there, car.rides, car.ms = true, true, 60 / 3.6
  T.press(ON_OFF) T.wait(300)
  T.ok("nor in a car somebody else drives", T.called(PUSH) == 0 and not isOn(), T.called(PUSH) .. " times")
  car.rides, car.wheels, car.boat = false, false, true T.mark() T.press(ON_OFF) T.wait(300)
  T.ok("in a boat it says no, and does not pretend", not isOn() and T.told("on the road only"), T.notices())
  car.boat, car.high = false, 40 T.mark() T.press(ON_OFF) T.wait(300)
  T.ok("nor in the air", not isOn() and T.told("on the road only"), T.notices())
  car.high = 0.5 T.press(ON_OFF) T.wait(300)
  T.ok("one wheel on the kerb is still the road", isOn(), T.notices())
  T.press(ON_OFF) T.wait(300)
end)

T.case("it holds the speed you drive at", function()
  own(60)
  T.mark()
  T.key(ON_OFF) T.wait(300)
  T.ok("the key switches it on at 60 kph", isOn() and T.says("Set speed") == "60 kph" and T.told("on: 60 kph"), T.says("Set speed") .. "; " .. T.notices())
  car.ms = 50 / 3.6 T.wait(1500)
  T.near("uphill: back to 60", kph(), 60, .5)
  car.ms = 66 / 3.6 T.wait(1500)
  T.near("downhill: back to 60", kph(), 60, .5)
  T.ok("and it is still on", isOn(), T.says("Cruise control"))
  T.mark()
  T.key(ON_OFF) T.wait(300)
  T.ok("the same key switches it off", not isOn() and T.told("control off"), T.notices())
  T.mark() car.ms = 40 / 3.6 T.wait(600)
  T.ok("off: the car is yours", T.called(PUSH) == 0 and math.abs(kph() - 40) < .01, string.format("%.0f kph", kph()))
end)

T.case("faster and slower, 20 to 290 kph", function()
  own(60)
  T.press(ON_OFF) T.wait(200)
  T.slide("One step", 10)
  T.press("Faster") T.ok("one step faster", T.says("Set speed") == "70 kph", T.says("Set speed"))
  T.wait(2500) T.near("the car follows", kph(), 70, .5)
  T.key("Slower") T.key("Slower") T.ok("two steps slower with the key", T.says("Set speed") == "50 kph", T.says("Set speed"))
  T.wait(4500) T.near("the car follows down", kph(), 50, .5)
  T.slide("One step", 30)
  T.key("Faster") T.ok("a step of 30", T.says("Set speed") == "80 kph", T.says("Set speed"))
  for _ = 1, 9 do T.press("Faster") end
  T.ok("not above 290", T.says("Set speed") == "290 kph", T.says("Set speed"))
  for _ = 1, 12 do T.press("Slower") end
  T.ok("not below 20", T.says("Set speed") == "20 kph", T.says("Set speed"))
  T.press("Back to the defaults")
  T.ok("back to the defaults: a step is 10 again", T.need("cfg").step == 10 and T.need("cfg").pull == 2 and not T.need("cfg").limiter, "step " .. T.need("cfg").step)
end)

T.case("how it speeds up", function()
  own(40)
  local got = {}
  for i, want in ipairs({3.0, 5.0, 9.0}) do                  -- a car of 60 m/s: a twelfth of that a second, x0.6, x1, x1.8
    T.choose("How it speeds up", i)
    T.need("stop")() car.ms = 40 / 3.6
    T.press(ON_OFF) T.set("target", 250) T.wait(300)
    local from = car.ms
    T.wait(2000)
    got[i] = (car.ms - from) / 2
    T.near(({"Gentle", "Normal", "Sporty"})[i] .. ": metres a second, each second", got[i], want, want * .15)
  end
  T.ok("three different ways", got[1] < got[2] and got[2] < got[3], string.format("%.1f, %.1f, %.1f", got[1], got[2], got[3]))
  car.top, car.ms, car.most = 30, 28, 0
  T.wait(1500)
  T.ok("never more than the car can do", car.most <= 30.01 and car.ms > 29.5, string.format("asked for %.1f m/s at most, the car does 30", car.most))
  local air, up = true, 1
  T.fake("ENTITY::IS_ENTITY_IN_AIR", function() return air end) T.fake("ENTITY::GET_ENTITY_UPRIGHT_VALUE", function() return up end)
  car.wheels, car.ms = false, 25
  T.mark() T.wait(400)
  T.ok("no push in the air", T.called(PUSH) == 0, T.called(PUSH) .. " times")
  air, up = false, 0.1 T.mark() T.wait(400)
  T.ok("none for a car on its side", T.called(PUSH) == 0, T.called(PUSH) .. " times")
  up = 0.8 T.mark() T.wait(400)
  T.ok("a motorbike in a bend is held, though the game never says all wheels of it", T.called(PUSH) > 0, T.called(PUSH) .. " times")
end)

T.case("what switches it off", function()
  own(80)
  for _, w in ipairs({{"S", "brake", function() car.held = "S" end}, {"Space", "brake", function() car.held = "SPACE" end}, {"the pad's left trigger", "brake", function() car.held = 0xC9 end},
                      {"leaving the car", "you left the vehicle", function() car.there = false end}, {"a crash", "crash", function() car.ms = car.ms - 40 / 3.6 end}}) do
    car.held, car.there, car.ms = nil, true, 80 / 3.6
    T.press(ON_OFF) T.wait(300)
    local was = isOn()
    T.mark()
    w[3]() T.wait(300)
    T.ok(w[1] .. " switches it off", was and not isOn() and T.told("off: " .. w[2]), T.notices())
    T.mark() T.wait(300)
    T.ok(w[1] .. ": no push any more", T.called(PUSH) == 0, T.called(PUSH) .. " times")
  end
  car.held, car.there, car.ms = nil, true, 80 / 3.6
  T.press(ON_OFF) T.wait(300)
  car.ms = car.ms - 15 / 3.6 T.wait(200)
  T.ok("a bump of 15 kph does not", isOn(), T.says("Cruise control"))
end)

T.case("the arithmetic", function()
  local hold, limit, sink = T.need("hold"), T.need("limit"), T.need("sink")
  local function same(a, b) return a == nil and b == nil or a ~= nil and b ~= nil and math.abs(a - b) < .0051 end
  for i, c in ipairs({{10, 20, 60, 1.0, .1, 10.5}, {10, 20, 60, .6, .1, 10.3}, {10, 20, 60, 1.8, .1, 10.9}, {10, 20, 24, 1.0, .1, 10.25}, {10, 20, 90, 1.0, .1, 10.6},
                      {10, 20, nil, 1.0, .1, 10.4167}, {10, 20, 0, 1.0, .1, 10.4167}, {10, 20, 0 / 0, 1.0, .1, 10.4167}, {28, 40, 30, 1.0, .1, 28.25}, {29.5, 40, 30, 1.0, .1, 30},
                      {25, 20, 60, 1.0, .1, 24.7}, {20.6, 20, 60, 1.0, .016, 20}, {18.9, 20, 60, 1.8, 1, 20}, {21.5, 20, 60, 1.0, 1, 20}}) do
    local got = hold(c[1], c[2], c[3], c[4], c[5])
    if not same(got, c[6]) then T.fail("hold, row " .. i, tostring(got)) end
  end
  for i, c in ipairs({{27.78, 22.22, .1, 26.98}, {22.9, 22.22, .016, 22.22}, {20, 22.22, .1, nil}, {22.22, 22.22, .1, nil}, {24, 22.22, 1, 22.22}}) do
    local got = limit(c[1], c[2], c[3])
    if not same(got, c[4]) then T.fail("limit, row " .. i, tostring(got)) end
  end
  T.pass("the table of the speeds")
  local function drive(from, to, time, rate)                 -- -> a crash was seen while the speed went from one to the other
    local peak, crash, seen
    for i = -rate, math.floor(rate * (time + .5)) do
      local at = math.max(0, math.min(1, i / rate / time))
      peak, crash = sink(peak, from + (to - from) * at, 1 / rate)
      seen = seen or crash
    end
    return seen
  end
  for _, rate in ipairs({4, 8, 30, 60, 144}) do
    T.ok("80 to 40 kph in a tenth of a second at " .. rate .. " frames: a crash", drive(80 / 3.6, 40 / 3.6, .1, rate))
    T.ok("the hardest brake at " .. rate .. " frames: none", not drive(60, 0, 5, rate) and not drive(60, 30, 1.25, rate))
  end
end)

T.case("the gas, backwards, the engine", function()
  own(80)
  T.press(ON_OFF) T.wait(300)
  for _, k in ipairs({"W", 0xCA}) do
    car.held, car.ms = k, 100 / 3.6
    T.mark() T.wait(600)
    T.ok("gas above the set speed (" .. tostring(k) .. "): the car is yours", T.called(PUSH) == 0 and isOn() and math.abs(kph() - 100) < .01, string.format("%.0f kph", kph()))
    car.held = nil T.wait(3000)
    T.near("let go: back to 80", kph(), 80, .5)
  end
  car.held, car.ms = "W", 70 / 3.6 T.wait(1500)
  T.near("gas below it: up to 80", kph(), 80, .5)
  T.press(ON_OFF) car.held, car.ms = nil, 25 / 3.6 T.press(ON_OFF) T.wait(300)
  car.back = true
  T.mark() T.wait(300)
  T.ok("rolling backwards: off, without a push or a reason", not isOn() and T.called(PUSH) == 0 and T.told("Cruise control off") and not T.told("off:"), T.notices())
  car.back, car.ms = false, 19 / 3.6 T.mark()
  T.press(ON_OFF) T.wait(300)
  T.ok("below 20 kph: it says from which speed it works", not isOn() and T.told("Cruise control works from 20 kph on") and T.called(PUSH) == 0, T.notices())
  car.ms = 80 / 3.6 T.press(ON_OFF) T.wait(700)
  T.mark() car.runs = false T.wait(700)
  T.ok("the engine stops: off", not isOn() and T.told("off: the engine stopped"), T.notices())
  T.emit("left_vehicle", {}) T.wait(100) T.press(ON_OFF) T.wait(1500)
  T.ok("a game that always says no does not switch it off", isOn(), T.notices())
end)

T.case("the engine has stopped before you switch it on", function()
  own(80)
  T.emit("entered_vehicle", {}) T.wait(2500)                 -- it runs while you drive, and nothing holds yet
  car.runs = false T.wait(300)
  T.mark() T.press(ON_OFF) T.wait(700)
  T.ok("it stays off and says why", not isOn() and T.told("Cruise control: the engine stopped"), T.notices())
  T.ok("no push", T.called(PUSH) == 0, T.called(PUSH) .. " times")
  car.runs = true T.press(ON_OFF) T.wait(300)
  T.ok("it runs again: on", isOn(), T.notices())
  T.press(ON_OFF)
  T.emit("left_vehicle", {}) T.emit("entered_vehicle", {}) car.runs = false
  car.asked = 0 T.wait(26000)
  T.ok("a game that always says no is asked ten times at most", car.asked == 10, car.asked .. " times")
  T.press(ON_OFF) T.wait(1500)
  T.ok("and does not take it away", isOn(), T.notices())
  T.press(ON_OFF) T.emit("left_vehicle", {}) T.emit("entered_vehicle", {}) T.emit("left_vehicle", {})
  T.wait(300) car.asked = 0 T.wait(5000)
  T.ok("nobody asks once you have got out", car.asked == 0, car.asked .. " times")
end)

T.case("what is kept", function()
  local key = "cruise-control."
  local was = {vh.store.get(key .. "set_speed"), vh.store.get(key .. "target_kmh")}
  local function again() T.part("cruise-control", false) T.part("cruise-control") T.wait(200) end
  T.later(function() vh.store.set(key .. "set_speed", was[1]) vh.store.set(key .. "target_kmh", was[2]) again() end)
  for _, c in ipairs({{nil, 120, 120}, {90, 120, 90}, {nil, nil, 80}, {5000, nil, 290}, {"x", nil, 80}}) do
    vh.store.set(key .. "set_speed", c[1]) vh.store.set(key .. "target_kmh", c[2])
    again()
    T.ok("kept " .. tostring(c[1]) .. " and " .. tostring(c[2]) .. ": " .. c[3] .. " kph", T.need("target") == c[3], tostring(T.need("target")))
  end
end)

T.case("the speed limiter", function()
  own(100)
  T.toggle("Speed limiter", true)
  T.set("target", 80)
  T.wait(1500)
  T.near("100 kph with a limit of 80", kph(), 80, .5)
  T.ok("cruise control itself stays off", not isOn(), T.says("Cruise control"))
  T.mark() car.ms = 60 / 3.6 T.wait(600)
  T.ok("below the limit it leaves you alone", T.called(PUSH) == 0 and math.abs(kph() - 60) < .01, string.format("%.0f kph", kph()))
  car.back, car.ms = true, 100 / 3.6
  T.mark() T.wait(600)
  T.ok("backwards it does nothing", T.called(PUSH) == 0, T.called(PUSH) .. " times")
  car.back, car.held, car.ms = false, "W", 100 / 3.6 T.wait(1500)
  T.near("the gas changes nothing", kph(), 80, .5)
  car.held = nil
  T.fakeVh("mission", function() return true end) T.mark() car.ms = 100 / 3.6 T.wait(600) T.ok("it rests during a mission", T.called(PUSH) == 0, T.called(PUSH) .. " times")
  T.fakeVh("mission", function() return false end) T.wait(1500) T.near("and is there again after it", kph(), 80, .5)
  T.toggle("Speed limiter", false)
  T.mark() car.ms = 100 / 3.6 T.wait(600)
  T.ok("off: as fast as you like", T.called(PUSH) == 0 and math.abs(kph() - 100) < .01, string.format("%.0f kph", kph()))
end)

T.case("miles", function()
  own(96.56)                                                 -- 60 mph
  T.fakeVh("units", function() return "imperial" end)
  T.slide("One step", 10)
  T.mark() T.press(ON_OFF) T.wait(300)
  T.ok("60 mph", T.says("Set speed") == "60 mph" and T.says("You drive") == "60 mph" and T.told("60 mph"), T.says("Set speed"))
  T.press("Faster")
  car.ms = 5 T.press(ON_OFF) T.mark() T.press(ON_OFF)
  T.ok("below 20 kph in miles", T.told("works from 13 mph on"), T.notices())
  T.ok("a step is 10 mph", T.says("Set speed") == "70 mph", T.says("Set speed"))
end)

local LIMIT = "_UNNAMED::_0x0E2EAF351DD42328"
T.case("the limit of the road", function()
  own(100)
  car.road = -1.0 T.fake(LIMIT, function() return car.road end)
  T.set("toldAt", -9e9) T.set("ownAt", -9e9)
  T.toggle("Keep to the limit of the road", true)
  T.press(ON_OFF) T.wait(1200)
  T.ok("no limit known: the set speed", math.abs(kph() - 100) < .5 and T.says("Limit of this road") == "not known here" and T.says("What sets the speed") == "the set speed", T.says("Limit of this road"))
  car.road = 50 / 3.6 T.wait(7000)
  T.near("a road of 50: it slows down by itself", kph(), 50, .5)
  T.ok("and says why", T.says("What sets the speed") == "the limit of the road" and T.says("Limit of this road") == "50 kph" and T.says("Set speed") == "100 kph", T.says("What sets the speed"))
  T.slide("Over the limit by", 10) T.wait(2500) T.near("ten over it", kph(), 60, .5)
  T.slide("Over the limit by", -10) T.wait(4500) T.near("ten under it", kph(), 40, .5)
  T.slide("Over the limit by", 0)
  for _ = 1, 12 do T.emit("road_limit", {limit = 88 / 3.6, road = 80 / 3.6}) T.wait(500) end
  T.near("Traffic rules tells it: that counts", kph(), 80, .5)
  T.emit("road_limit", {limit = "x"}) T.wait(200) T.ok("nonsense is no limit", isOn())
  car.road = 130 / 3.6 T.set("toldAt", -9e9) T.wait(5000) T.near("a fast road: never above the set speed", kph(), 100, .5)
  T.mark() car.held = "S" T.wait(100) T.ok("the brake ends it at once", not isOn() and T.told("off: brake"), T.notices())
  car.held = nil T.toggle("Keep to the limit of the road", false)
end)
T.case("a slow car ahead", function()
  own(100)
  local o, x = {ms = 50 / 3.6, side = 0, dir = 1}, nil       -- the other car: a table, 60 m ahead at first
  local gap = 60
  local at = vh.ticks()
  local mine = 0
  local real = T.need("n") T.later(function() T.set("n", real) end)
  T.set("n", function(name, ...)
    local e = ...
    if e ~= o then return real(name, ...) end
    return name == PLACE and {x = mine + gap, y = o.side, z = 10} or name == AHEAD and {x = o.dir, y = 0, z = 0} or name == SPEED and o.ms or nil
  end)
  T.fake(PLACE, function(e)
    local now = vh.ticks() local dt = (now - at) / 1000 at = now
    mine, gap = mine + car.ms * dt, gap + (o.ms * o.dir - car.ms) * dt
    return {x = mine, y = 0, z = 10}
  end)
  T.fakeVh("nearby_vehicles", function() return o.gone and {} or {o} end)
  T.press(ON_OFF) T.wait(300) T.ok("switched off, nobody looks ahead", T.says("What sets the speed") == "the set speed") T.press(ON_OFF)
  gap, car.ms = 60, 100 / 3.6
  T.toggle("Keep a distance to the car ahead", true)
  T.press(ON_OFF)
  local least = 1e9
  for _ = 1, 40 do T.wait(500) least = math.min(least, gap) end
  T.value("metres between the two at the least", least)
  T.ok("it slows down and stays behind", math.abs(kph() - 50) < 2 and least > 9 and T.says("What sets the speed") == "the car ahead", string.format("%.0f kph, %.0f m, at least %.0f m", kph(), gap, least))
  T.near("a second and a half behind", (gap - 4.5 - 5) / car.ms, 1.5, .25)
  T.choose("How much distance", "Far") T.wait(9000) T.near("or more", (gap - 4.5 - 5) / car.ms, 2.2, .3)
  o.ms = 0 least = 1e9 for _ = 1, 30 do T.wait(500) least = math.min(least, gap) end
  T.ok("it stops behind them", car.ms < .5 and least > 4 and isOn(), string.format("%.1f m/s, %.1f m, %s", car.ms, least, T.says("Cruise control")))
  o.ms = 70 / 3.6 T.wait(15000) T.ok("they drive on: so does it", math.abs(kph() - 70) < 6, string.format("%.0f kph", kph()))
  o.gone = true T.wait(9000) T.near("the way is free: the set speed again", kph(), 100, .5)
  o.gone, o.side, o.ms, gap = false, 4, 0, 60 T.wait(1500) T.near("a car beside the lane does not count", kph(), 100, .5)
  o.side, o.dir, o.ms, gap = 0.5, -1, 20, 100 T.wait(500) T.near("nor one that comes towards you", kph(), 100, .5)
  o.dir, o.ms, gap = 1, 10, 20 T.wait(300) T.mark() car.held = "SPACE" T.wait(100) T.ok("the brake ends it at once", not isOn() and T.told("off: brake"), T.notices())
  T.mark() T.wait(500) T.ok("no push any more", T.called(PUSH) == 0)
  T.toggle("Keep a distance to the car ahead", false)
end)
T.case("resume", function()
  own(90)
  T.set("last", nil)
  T.mark() T.key("Resume") T.ok("nothing to go back to", T.told("nothing to go back to") and not isOn(), T.notices())
  T.press(ON_OFF) T.wait(300) car.held = "S" T.wait(100) car.held, car.ms = nil, 40 / 3.6
  T.key("Resume") T.wait(200) T.ok("on again at 90", isOn() and T.says("Set speed") == "90 kph", T.says("Set speed"))
  T.wait(5000) T.near("it drives there", kph(), 90, .5)
  T.press("Resume") T.ok("it runs: the button changes nothing", isOn())
  car.held = "S" T.wait(100) car.held, car.ms = nil, 10 / 3.6 T.mark() T.key("Resume") T.ok("too slow: it says so", not isOn() and T.told("works from 20 kph on"), T.notices())
end)

-- L6-20: you died at the wheel and the car drove on at the set speed; after a load it said "you left the vehicle"; an arrest, a cell and
-- the first scene of a mission did not end it.
T.case("ends nobody pressed a key for", function()
  own(80)
  local story = false
  T.fakeVh("mission", function() return story end)
  local function ends(what, how, word)
    car.held, car.there, car.ms, story = nil, true, 80 / 3.6, false
    T.press(ON_OFF) T.wait(300)
    local was = isOn()
    T.mark() how() T.wait(700)
    local said = T.notices()
    T.mark() T.wait(300)
    T.ok(what .. ": it lets go of the car", was and not isOn() and T.called(PUSH) == 0 and (word and said:find(word, 1, true) ~= nil or not word and said == ""), T.called(PUSH) .. " pushes; " .. said)
  end
  ends("you die at the wheel", function() T.emit("player_died", {}) end)
  ends("a load", function() T.emit("player_spawned", {}) end)
  ends("an arrest", function() T.emit("own_arrest", {}) end)
  ends("a cell", function() T.emit("custody", {on = true, place = "prison"}) end)
  ends("a mission begins", function() story = true end, "off: a mission begins")
  T.emit("custody", "rubbish") T.emit("custody", {on = false}) story = true car.ms = 80 / 3.6
  T.press(ON_OFF) T.wait(900)
  T.ok("switched on during a mission, and a cell you leave: it holds", isOn(), T.says("Cruise control"))
  T.press(ON_OFF) story = false
end)

-- L6-21: where it runs, in the speedometer or on its own, went back to what it was in the save you loaded.
T.case("where it runs is a setting", function()
  local key = "cruise-control."
  local was = {vh.store.get(key .. "how"), vh.store.get(key .. "cfg.how")}
  local function again() T.part("cruise-control", false) T.part("cruise-control") T.wait(200) end
  T.later(function() vh.store.set(key .. "how", was[1]) vh.store.set(key .. "cfg.how", was[2]) again() end)
  vh.store.set(key .. "how", 2) vh.store.set(key .. "cfg.how", nil) again()
  T.ok("what 1.0.0 kept is still read", T.need("how") == 2, tostring(T.need("how")))
  world(80) T.choose("Cruise control", "In the speedometer") T.choose("Cruise control", "On its own")
  T.ok("kept where a load leaves it alone", vh.store.get(key .. "cfg.how") == 2, tostring(vh.store.get(key .. "cfg.how")))
  vh.store.set(key .. "how", 1) again()
  T.ok("and the old place no longer decides", T.need("how") == 2, tostring(T.need("how")))
end)

T.case("in the speedometer: this part stands aside", function()
  own(80)
  T.press(ON_OFF) T.wait(200)
  T.choose("Cruise control", "In the speedometer") T.wait(300)
  T.ok("the menu's switch goes on", gaugeOn == true and rows[#rows] == KEYS_ROW .. "=true", table.concat(rows, ", "))
  T.ok("the panel says who has it", T.says("Cruise control") == "The speedometer has it", T.says("Cruise control"))
  T.mark() rows = {}
  T.key(ON_OFF) T.key("Faster") T.wait(300)
  T.ok("its own keys and pushes rest", T.called(PUSH) == 0 and T.notices() == "" and #rows == 0, T.effects())
  T.press(ON_OFF)
  T.ok("the button presses the speedometer's", rows[1] ~= nil and rows[1]:find(ONOFF_ROW, 1, true) == 1, table.concat(rows, ", "))
  T.choose("Cruise control", "On its own") T.wait(200)
  T.ok("on its own again: the menu's switch goes off", gaugeOn == false, table.concat(rows, ", "))
end)

T.case("the menu's real switch", function()
  local ok, state = vh.row_state("Handling", KEYS_ROW)
  T.game("the row is there and on", ok == true and state == true, tostring(ok) .. ", " .. tostring(state))
  T.game("the speedometer has the keys", vh.speedometer_cruise() == true, tostring(vh.speedometer_cruise()))
end)

-- the last one: the part itself goes off in the middle of a drive
T.case("switched off while it holds the speed", function()
  own(80)
  local real = T.need("before")                              -- the menu's switch as it was before the part came
  T.press(ON_OFF) T.wait(300)
  T.set("before", true) gaugeOn, rows = false, {}
  T.later(function() if real ~= nil then vh.row("Handling", KEYS_ROW, real) end end)
  T.mark()
  T.part("cruise-control", false)
  T.ok("the menu's switch is as it was before", gaugeOn == true and #rows == 1, table.concat(rows, ", "))
  T.mark() car.ms = 40 / 3.6 T.wait(500)
  T.ok("nothing holds the car any more", T.called(PUSH) == 0 and math.abs(kph() - 40) < .01, string.format("%.0f kph", kph()))
end)
