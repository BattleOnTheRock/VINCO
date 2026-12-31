-- Test of Car care (docs/mod-tests.md): fuel, dirt, engine, tyres and indicators go through their steps, and each step must reach
-- the car. The car is a stand-in (you are its "vehicle"), so nothing here happens to a real one; the last but one case asks the
-- real game with a car of its own.
local TANK, MISFIRE, GRIP = "_UNNAMED::_0x27AF2B2CB362AC7B", "VEHICLE::_0xBC58A442E1F84703", "VEHICLE::_0x119635536CC86D8E"
local DIRT_READ, DIRT, HEALTH = "VEHICLE::_0x08DEC77710F86AAA", "VEHICLE::SET_VEHICLE_DIRT_LEVEL", "VEHICLE::SET_VEHICLE_ENGINE_HEALTH"
local STUCK, ENGINE, TOP, LIGHT, FLAG = "VEHICLE::SET_VEHICLE_UNDRIVEABLE", "VEHICLE::SET_VEHICLE_ENGINE_ON", "VEHICLE::MODIFY_VEHICLE_TOP_SPEED", "VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", "PED::SET_PED_CONFIG_FLAG"
local car, bar = {}, nil                                     -- what the stand-in says; the fuel gauge the mod shows
local cfg = T.need("cfg")
-- T.last knows no native whose name is only a number (it takes them for questions): these three are written down here
local did = {}
local function last(native) return did[native] and did[native].v end
local function stands(what, native, want, rest) local v = last(native) if v == nil then v = rest end T.ok(what, v == want, "it stands on " .. tostring(v) .. ", wanted " .. tostring(want)) end

local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function rec() return T.need("cur").rec end
local function look() T.set("nextTick", 0) T.wait(100) end     -- the mod looks twice a second: at once
local function now() T.set("nextApply", 0) look() end         -- and tells the game every five seconds: at once
local function drive(ms)                                     -- you sit at the wheel at that speed, in a car as good as new
  local ped = me()
  car = {ms = ms or 0, there = true, seat = true, at = {x = 100.0, y = 200.0, z = 10.0}, heading = 0.0, rain = 0.0, dirt = 0.0, health = 1.0, off = 0}
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return car.there and ped or nil end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return car.seat and ped or nil end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return car.braking and car.braking() or car.ms end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return car.at end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return math.rad(car.heading) end)     -- the game answers in radians
  T.fake("ENTITY::DOES_ENTITY_EXIST", true)
  T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("MISC::GET_RAIN_LEVEL", function() return car.rain end)
  T.fake(DIRT_READ, function() return car.dirt end)
  T.fake(DIRT, function(_, v) car.dirt = v end)
  T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return car.health end)
  T.fake(HEALTH, function(_, v) car.health = v end)
  T.fake("VEHICLE::GET_VEHICLE_PLATE_TYPE", function() return car.plate or 0 end)
  did = {}
  for _, f in ipairs({TANK, MISFIRE, GRIP}) do T.fake(f, function(_, v) did[f] = {v = v, n = (did[f] and did[f].n or 0) + 1} end) end
  for _, f in ipairs({STUCK, ENGINE, TOP, LIGHT, "VEHICLE::SET_VEHICLE_TYRE_FIXED"}) do T.fake(f, nil) end
  T.fakeVh("road_near", function(p) return {x = p.x + car.off, y = p.y, z = p.z}, 0 end)
  T.fakeVh("units", function() return "metric" end)
  local meter = T.need("_ENV").vh.meter
  T.fakeVh("meter", function(id, label, value, ...) if id == "fuel" then bar = label and value or nil end return meter(id, label, value, ...) end)
  T.fakeVh("shown", function(v) return car.dial == true and v == "fuel" end)
  T.keep(cfg)
  T.later(function() car.there = false T.set("nextTick", 0) T.till(1500, function() return T.get("cur") == nil end) T.wait(100) T.set("stations", {}) end)      -- you get out while the stand-ins still answer
  T.set("nextTick", 0) T.till(1500, function() return T.get("cur") ~= nil end)
  local r = rec()
  r.fuel, r.dirt, r.wear, r.tyres, r.km = .6, 0, 0, 0, 0
  r.brakes, r.oil, r.battery, r.crashes, r.services, r.starts, r.seen, r.rain = 0, 0, 0, 0, 0, 0, {}, nil
  T.purse(1000, 0)
  T.set("economyAt", -99999)
  now()
end

-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
panelCase("fuel by time and speed", function()
  drive(40)
  local function used(minutes, ms)                           -- share of the tank in a minute
    T.slide("A full tank lasts", minutes)
    car.ms = ms T.wait(600)
    local from, t = rec().fuel, T.need("lastTick")
    T.wait(2600)
    return (from - rec().fuel) / (T.need("lastTick") - t) * 60000
  end
  local fast = used(15, 40)
  T.near("a tank of 15 minutes: driving fast takes a fifteenth a minute", fast * 15, 1, .03)
  T.near("a tank of 120 minutes", used(120, 40) * 120, 1, .03)
  local idle, slow = used(15, 0), used(15, 14)
  T.ok("standing and slow driving use less", idle > 0 and idle < slow and slow < fast, string.format("a minute: standing %.4f, 50 kph %.4f, fast %.4f", idle, slow, fast))
  rec().fuel = .5
  car.seat = false T.wait(1500)
  T.ok("as a passenger nothing counts", T.need("cur") == nil and T.says("Fuel") == "you are not at a wheel", T.says("Fuel"))
end)

T.case("a mode of its own: the car waits", function()
  drive(30) T.keep(T.need("cfg")) T.need("cfg").fuel = true
  T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  T.wait(2500) local cur = T.get("cur") if not cur then return T.fail("at the wheel") end
  local rec, had = cur.rec, cur.rec.fuel
  T.emit("mode_on", {from = "test", on = true}) T.wait(1500) had = rec.fuel T.wait(4000)
  T.ok("nothing is used up while it runs", T.get("cur") == nil and rec.fuel == had, rec.fuel)
  T.emit("mode_on", {from = "test", on = false}) T.wait(4000)
  T.ok("afterwards it counts again", T.get("cur") ~= nil and T.get("cur").rec.fuel < had, T.get("cur") and T.get("cur").rec.fuel)
end)

panelCase("a mission never waits for a car: fuel", function()
  drive(40)
  local mission = true
  T.fakeVh("mission", function() return mission end)
  T.wait(600) rec().fuel = .0002 T.mark() T.wait(1500)
  T.ok("nothing is counted in it", rec().fuel == .0002 and T.called(STUCK) == 0 and T.called(ENGINE) == 0, T.effects())
  mission = false T.wait(1200)
  T.ok("before the next one it runs empty", rec().fuel == 0 and T.last(STUCK, 2) == 1, T.effects())
  mission = true T.mark() T.wait(1200)
  T.ok("a mission begins: it drives", T.last(STUCK, 2) == 0 and T.last(ENGINE, 4) == 0 and last(TANK) == 1, T.effects())
  mission = false T.mark() T.wait(1200)
  T.ok("after it the tank is empty as before", T.called(ENGINE) >= 1 and last(TANK) == 0, T.effects())
  car.ms = 0 T.wait(700) T.purse(1000) T.press("Fill up, or use a can") T.wait(200)
  T.ok("and a can helps", math.abs(rec().fuel - .5) < .01 and last(TANK) == .5, T.says("Fuel"))
end)
panelCase("two cars that ran empty: each drives again when it is filled", function()
  drive(40) T.wait(600)
  rec().fuel = .0002 T.wait(1200)
  T.ok("the first is empty", rec().fuel == 0 and T.last(STUCK, 2) == 1)
  local other = vh.spawn_vehicle(vh.find_model("sultan"), {x = 1.0, y = 1.0, z = 1.0}, 0.0) T.later(function() vh.delete(other) end)
  T.set("stuck", other)                           -- the second one took its place
  car.ms = 0 T.wait(700) T.purse(1000) T.mark() T.press("Fill up, or use a can") T.wait(200)
  T.ok("the first is let go although the second came after it", T.called(STUCK) == 2, T.called(STUCK) .. " let go")
end)
panelCase("fuel step by step: low, empty, a can", function()
  drive(40)
  T.slide("A full tank lasts", 15)
  now()
  T.near("the game's own tank follows", last(TANK), .6, .03)
  T.ok("the gauge too", bar ~= nil and math.abs(bar - rec().fuel) < .03 and T.says("Fuel") == "60 %", "gauge " .. tostring(bar) .. ", page " .. T.says("Fuel"))
  T.mark() rec().fuel = .1502 T.wait(1200)
  T.ok("below 15 %: it says so", T.told("fuel is low"), T.notices())
  now()
  T.ok("still driving", T.called(STUCK) == 0 and T.called(ENGINE) == 0, T.effects())
  T.mark() rec().fuel = .0002 T.wait(1200)
  T.ok("empty: it says so", T.told("out of fuel") and T.says("Fuel") == "0 %", T.notices())
  T.switch("empty: the car does not drive", STUCK, 1, 0)
  T.ok("empty: the engine is kept off", T.called(ENGINE) >= 2 and T.last(ENGINE, 2) == 0, T.called(ENGINE) .. " times")
  stands("empty: the game's own tank", TANK, 0, 1)
  T.ok("empty: the gauge", bar ~= nil and T.need("cur").rec.fuel == 0, tostring(bar))
  T.mark()
  T.press("Fill up, or use a can") T.wait(200)
  T.ok("not while it rolls", T.told("stop the car first") and T.purse() == 1000, T.notices())
  car.ms = 0 T.wait(700) T.mark()
  T.press("Fill up, or use a can") T.wait(200)
  T.ok("a can: half a tank for $60", math.abs(rec().fuel - .5) < .01 and T.purse() == 940, T.says("Fuel") .. ", paid $" .. 1000 - T.purse())
  T.switch("the car drives again", STUCK, 0, 0)
  T.near("and its own tank has half", last(TANK), .5, .02)
  T.mark() T.wait(1200)
  T.ok("the engine is left alone", T.called(ENGINE) == 0, T.called(ENGINE) .. " times")
  T.purse(10) T.mark()
  T.press("Fill up, or use a can") T.wait(200)
  T.ok("no money, no can", rec().fuel < .51 and T.purse() == 10 and T.told("not paid"), T.notices())
  rec().fuel = .99 T.mark()
  T.press("Fill up, or use a can") T.wait(200)
  T.ok("a full tank costs nothing", T.purse() == 10 and T.told("the tank is full"), T.notices())
end)

panelCase("a pump and a wash of another part", function()
  drive(0)
  local state
  local function ask() T.mark() T.emit("car_ask", {from = "tests"}) T.wait(100) state = select(2, T.sent("car_state")) return state end
  ask()
  T.ok("it tells how the car stands", state.wheel == true and state.still == true and math.abs(state.fuel - .6) < .01 and state.fuels == true and state.key ~= nil, string.format("fuel %.2f", state.fuel))
  T.emit("car_fill", {key = state.key, share = .2, from = "tests"}) T.emit("car_fill", {key = state.key, share = .1, from = "tests", last = true}) T.wait(100)
  T.near("filled by somebody else, nothing is paid here", rec().fuel, .9, .01)
  T.ok("the game's own tank as well, the wallet not", math.abs(last(TANK) - .9) < .02 and T.purse() == 1000, "$" .. T.purse())
  T.emit("car_fill", {key = "another car", share = .1, from = "tests"}) T.wait(100) T.near("another car: not this one", rec().fuel, .9, .01)
  rec().fuel = .00005 T.wait(1200) T.switch("empty", STUCK, 1, 0)
  T.emit("car_fill", {key = state.key, share = .3, from = "tests", last = true}) T.wait(100) T.switch("with the first drop it drives again", STUCK, 0, 0)
  rec().dirt = .7 T.emit("car_clean", {key = state.key, to = 0, wax = 60, from = "tests"}) T.wait(100)
  T.ok("washed and waxed", rec().dirt == 0 and rec().wax == 60 and last(DIRT) == nil and car.dirt == 0, tostring(car.dirt))
  local function dirty(wax) rec().dirt, rec().wax = 0, wax car.ms = 60 T.wait(600) local from, t = rec().dirt, T.need("lastTick") T.wait(2600) local d = (rec().dirt - from) / (T.need("lastTick") - t) car.ms = 0 return d end
  local plain, waxed = dirty(nil), dirty(60)
  T.near("wax: dirt sticks half as fast", waxed / plain, .5, .05)
  rec().fuel = .5
  T.set("stations", {{name = "Test Fuel", x = 100, y = 205}}) T.set("nextFind", vh.ticks() + 1e6) T.wait(700)
  T.ok("our own prompt at the pump", T.panel() ~= nil)
  T.emit("pump_here", {on = true, from = "tests"}) T.wait(700) T.ok("somebody else serves it: ours goes", T.panel() == nil)
  T.emit("pump_here", {on = false, from = "tests"}) T.wait(700) T.ok("and comes back", T.panel() ~= nil)
  car.there = false T.wait(700) ask()
  T.ok("you got out: it still knows the car", state.wheel == false and state.key ~= nil, tostring(state.key))
  T.emit("car_fill", {key = state.key, share = .1, from = "tests", last = true}) T.wait(100) ask()
  T.near("and it goes on charging", state.fuel, .6, .02)
  T.toggle("Fuel", false) T.emit("car_fill", {key = state.key, share = .1}) T.wait(100) ask()
  T.ok("Fuel off: it says so and takes nothing", state.fuels == false and math.abs(state.fuel - .6) < .02)
end)

panelCase("fuel switched off", function()
  drive(40)
  T.mark() rec().fuel = .0002 T.wait(1200)
  T.switch("empty: the car does not drive", STUCK, 1, 0)
  T.toggle("Fuel", false) T.wait(700)
  T.switch("Fuel off: it drives again", STUCK, 0, 0)
  T.ok("Fuel off: the game's own tank is not left empty", (last(TANK) or 1) > 0, "tank " .. tostring(last(TANK)))
  T.ok("Fuel off: no gauge, nothing counted", bar == nil and T.says("Fuel") == "not counted", T.says("Fuel"))
  T.mark() T.wait(1200)
  T.ok("Fuel off: the engine is left alone", T.called(ENGINE) == 0, T.called(ENGINE) .. " times")
  T.toggle("Fuel", true) rec().fuel = .7
  T.toggle("Fuel gauge in the Mod meters widget", false) T.wait(200)
  T.ok("the gauge alone can go", bar == nil and T.says("Fuel") == "70 %", T.says("Fuel"))
  T.toggle("Fuel gauge in the Mod meters widget", true)
  car.dial = true T.set("nextApply", 0) T.wait(700) T.ok("the speedometer shows the tank, and it is the same: no second gauge", bar == nil, tostring(bar))
  T.toggle("Fill the game's own tank the same", false) T.set("nextApply", 0) T.wait(700) T.ok("the game's tank is another one: both", bar ~= nil, tostring(bar))
  T.toggle("Fill the game's own tank the same", true) car.dial = nil T.set("nextApply", 0) T.wait(700) T.ok("without the speedometer the gauge is there", bar ~= nil, tostring(bar))
  T.toggle("Fill the game's own tank the same", false)
  did = {} rec().fuel = .3 now()
  T.ok("the game's own tank can be left alone", last(TANK) == nil, "tank " .. tostring(last(TANK)))
  T.toggle("Fill the game's own tank the same", true) rec().fuel = .25 now()
  T.near("and follow again", last(TANK), .25, .02)
  T.toggle("Say what happens", false)
  T.mark() rec().fuel = .15001 T.wait(1200)
  T.ok("Say what happens off: no word about low fuel", rec().fuel < .15 and not T.told("fuel is low"), T.notices())
end)

panelCase("at a fuel station", function()
  drive(0)
  T.fakeVh("better", {running = function(id) return id == "map-markers" end})
  T.set("nextFind", 0) T.mark() look()
  local asked, what = T.sent("place_find")
  T.ok("it asks Map markers for fuel stations", asked == 1 and what["for"] == "car-care" and what.kinds[1] == "gas", asked .. " times")
  T.ok("none known yet", T.says("Fuel station") == "none found yet", T.says("Fuel station"))
  T.mark() T.press("Lead me to the nearest fuel station")
  T.ok("and nowhere to lead you", T.told("no fuel station known") and T.sent("guide_to") == 0, T.notices())
  rec().fuel = .5
  T.emit("place_found", {["for"] = "somebody", list = {{name = "Not mine", x = 100, y = 200}}}) T.wait(200)
  T.ok("an answer for another mod does not count", T.says("Fuel station") == "none found yet", T.says("Fuel station"))
  T.emit("place_found", {["for"] = "car-care", list = {{name = "Far fuel", x = 5100, y = 200}, {name = "Test fuel", x = 1100, y = 200}}}) look()
  T.ok("the nearest one and the way there", T.says("Fuel station") == "Test fuel, 1.0 km", T.says("Fuel station"))
  T.mark() T.press("Lead me to the nearest fuel station") T.wait(200)
  local n, to = T.sent("guide_to")
  T.ok("it leads you there", n == 1 and to.name == "Test fuel" and to.x == 1100, n .. " times")
  T.mark() car.at = {x = 1085.0, y = 200.0, z = 10.0} T.wait(1200)
  local function pump() local p, many = T.panel() return p and p.kind == "prompt" and p.text .. " " .. p.options[1].right or "none", many or 0 end
  T.ok("you arrive: one key, with the price", pump() == "Fill up $45", pump())
  T.wait(1500)
  T.ok("only one of them", select(2, pump()) == 1 and T.purse() == 1000, select(2, pump()) .. " prompts")
  T.answer("use") T.wait(200)
  T.ok("half a tank costs half of $90", rec().fuel > .99 and T.purse() == 955, T.says("Fuel") .. ", paid $" .. 1000 - T.purse())
  look() T.ok("full: the key is gone", pump() == "none", pump())
  rec().fuel = .3 look() T.ok("the price is the one of now", pump() == "Fill up $63" and select(2, pump()) == 1, pump())
  T.purse(10, 0) T.mark() T.answer("use") look() T.ok("no money: nothing, and the key stays", rec().fuel < .31 and T.purse() == 10 and T.told("not paid") and pump() == "Fill up $63", T.notices())
  T.purse(1000, 0) car.ms = 10 look() T.ok("you drive by: no key", pump() == "none", pump())
  car.ms = 0 look() car.at = {x = 1000.0, y = 200.0, z = 10.0} look() T.ok("nor 100 m away", pump() == "none", pump())
  car.at = {x = 1085.0, y = 200.0, z = 10.0} look() T.toggle("Fuel", false) look() T.ok("fuel is not counted: nobody sells you any", pump() == "none", pump())
  T.toggle("Fuel", true) look() car.there = false look() T.ok("you get out: no key", pump() == "none", pump())
end)

panelCase("on the phone", function()
  drive(0)
  local function ask() T.mark() T.emit("contacts_ask", {}) T.wait(200) local n, c = T.sent("contacts") return n == 1 and c.list[1].acts or {} end
  local function call(act) T.mark() T.emit("contact_call", {from = "car-care", id = "service", act = act}) T.wait(200) end
  local a = ask() T.ok("the roadside service: it asks first, no station known", a[1].confirm == "Call the roadside service for $250?" and a[1].why == nil and a[2].why ~= nil, tostring(a[1].confirm))
  rec().fuel, rec().wear = .1, .8 call("service") T.ok("somebody comes: $250", T.purse() == 750 and rec().fuel > .99 and rec().wear < .01 and T.told("roadside service"), string.format("paid $%d, fuel %.3f, wear %.3f", 1000 - T.purse(), rec().fuel, rec().wear))
  rec().wear, rec().tyres = .7, .8 T.emit("car_mended", {from = "city-services", key = "no such car"}) T.wait(60) T.ok("another car was mended", rec().wear == .7) T.emit("car_mended", {from = "city-services", key = T.get("cur").key, car = tostring(T.get("cur").car)}) T.wait(60) T.ok("a garage had it: engine and tyres are new", rec().wear < .01 and rec().tyres == 0, tostring(rec().wear)) T.purse(750)
  T.mark() T.emit("contact_call", {from = "home", act = "service"}) T.wait(200) T.ok("another number is not ours", T.purse() == 750 and T.notices() == "", T.notices())
  T.emit("place_found", {["for"] = "car-care", list = {{name = "Test fuel", x = 1100, y = 200}}}) look()
  T.ok("now it knows a station", ask()[2].why == nil, "") call("station") local n, to = T.sent("guide_to")
  T.ok("the way there", n == 1 and to.name == "Test fuel" and T.told("Test fuel, 1.0 km"), T.notices())
  car.ms = 20 look() T.ok("not while you drive", ask()[1].why == "Stop the car first", tostring(ask()[1].why)) call("service") T.ok("and a call changes nothing", T.purse() == 750, "$" .. T.purse())
  car.there = false look() T.ok("on foot", ask()[1].why == "Sit at the wheel first", tostring(ask()[1].why)) call("service") T.ok("nothing is paid", T.purse() == 750, "$" .. T.purse())
end)

panelCase("a real station of Map markers", function()
  local x, y
  for line in (vh.read_file("parts/map-markers/places.txt") or ""):gmatch("[^\r\n]+") do
    if line:sub(1, 3) == "gas" then local v = {} for f in line:gmatch("[^|\t]+") do v[#v + 1] = tonumber(f) end x, y = v[1], v[2] break end
  end
  if not x then return T.skip("a real station", "no gas station in places.txt") end
  drive(0)
  car.at = {x = x + 200.0, y = y + 0.0, z = 10.0}
  T.part("map-markers")
  T.set("nextFind", 0)
  T.till(6000, function() return #T.need("stations") > 0 end)
  T.ok("Map markers answers with a station near you", T.says("Fuel station"):find(", 0.%d km") ~= nil, T.says("Fuel station"))
end)

panelCase("dirt", function()
  drive(20)
  local function gain(rain, off)                             -- how fast it gets dirty, in units of distance alone
    car.rain, car.off = rain, off
    T.set("nextRoad", 0) T.wait(700)
    local d, km = rec().dirt, rec().km
    T.wait(1200)
    return (rec().dirt - d) / (rec().km - km)
  end
  local dry = gain(0, 0)
  T.ok("driving makes it dirty", dry > 0, string.format("%.3f a kilometre", dry))
  T.near("rain: three times as fast", gain(.5, 0) / dry, 3, .05)
  T.near("off the road: four times as fast", gain(0, 40) / dry, 4, .05)
  T.ok("the page says so", T.says("Dirt"):find("off the road", 1, true) ~= nil, T.says("Dirt"))
  car.off, car.ms = 0, 0
  for _, v in ipairs({.25, .5, 1}) do rec().dirt = v now() T.switch("dirt " .. v, DIRT, v, 0) end
  T.mark()
  T.press("Wash the car ($25)") T.wait(200)
  T.ok("a wash for $25", rec().dirt == 0 and T.purse() == 975 and T.last(DIRT) == 0, T.says("Dirt") .. ", paid $" .. 1000 - T.purse())
  car.dirt = .8 now()
  T.near("mud the game put on the car counts", rec().dirt, .8, .01)
  T.toggle("Dirt", false) T.mark()
  rec().dirt = .3 now()
  T.ok("Dirt off: the car's look is left alone", T.called(DIRT) == 0 and T.says("Dirt") == "not counted", T.says("Dirt"))
  T.toggle("Dirt", true)
  car.ms = 20
  T.wait(600) T.mark() T.press("Wash the car ($25)")
  T.ok("no wash while you drive", T.told("stop the car first") and T.purse() == 975, T.notices())
end)

panelCase("engine wear by distance", function()
  drive(30)
  T.toggle("Tyres wear too", true)
  local function gain(ms)
    car.ms = ms T.wait(1100)
    local w, t, km = rec().wear, rec().tyres, rec().km
    T.wait(1200)
    return (rec().wear - w) / (rec().km - km), (rec().tyres - t) / (rec().km - km)
  end
  T.slide("An engine lasts", 50) T.slide("A set of tyres lasts", 40)
  local w, t = gain(30)
  T.near("an engine of 50 km", w * 50, 1, .03)
  T.near("tyres of 40 km", t * 40, 1, .03)
  T.near("flat out: the engine wears twice as fast", gain(45) * 50, 2, .05)
  T.slide("An engine lasts", 500)
  T.near("an engine of 500 km", gain(30) * 500, 1, .03)
  local before = rec().wear
  car.ms = 5 T.wait(700)
  T.near("a crash costs three per cent", rec().wear - before, .03, .002)
  car.ms = 25 T.wait(700)
  local km before, km = rec().tyres, rec().km
  car.ms = 18 T.wait(700)
  T.near("hard braking wears the tyres", rec().tyres - before - (rec().km - km) / 40, .0015, .0005)      -- without the way driven meanwhile
end)

panelCase("a worn engine step by step", function()
  drive(0)
  for _, s in ipairs({{.40, false, 0, 1, nil}, {.50, false, 0, 1, "a service is due"}, {.75, true, -10, 1, "misfires"}, {.90, true, -25, 1, "about to fail"}}) do
    T.mark()
    rec().wear = s[1] now()
    local at = "wear " .. math.floor(s[1] * 100) .. " %"
    stands(at .. ": misfiring", MISFIRE, s[2], false)
    T.switch(at .. ": top speed in per cent", TOP, s[3], 0)
    T.near(at .. ": engine health", car.health, s[4], .01)
    if s[5] then T.ok(at .. ": it says so", T.told(s[5]), T.notices()) else T.ok(at .. ": no word", T.notices() == "", T.notices()) end
  end
  T.toggle("Wear", false) T.wait(700)
  stands("Wear off: no misfiring any more", MISFIRE, false, false)
  T.switch("Wear off: the full speed is back", TOP, 0, 0)
  T.ok("Wear off: not counted", T.says("Engine wear") == "not counted" and T.says("Tyre wear") == "not counted", T.says("Engine wear"))
  T.toggle("Wear", true) now()
  stands("Wear on again: misfiring again", MISFIRE, true, false)
  T.mark()
  T.press("Roadside service ($250)") T.wait(200)
  T.ok("the service costs $250", T.purse() == 750 and T.told("roadside service"), "paid $" .. 1000 - T.purse())
  T.ok("full tank, new engine, new tyres", rec().fuel > .99 and rec().wear < .01 and rec().tyres < .01 and car.health == 1, T.says("Fuel") .. ", " .. T.says("Engine wear") .. ", " .. T.says("Tyre wear"))
  T.ok("and the garage of Market apps hears of the tyres", T.sent("car_fixed") >= 1 and select(2, T.sent("car_fixed")).faults[1] == "tyres", "")
  stands("no misfiring", MISFIRE, false, false)
  T.switch("full speed", TOP, 0, 0)
  T.ok("six wheels get a new tyre", T.called("VEHICLE::SET_VEHICLE_TYRE_FIXED") == 6, T.called("VEHICLE::SET_VEHICLE_TYRE_FIXED") .. " times")
  -- a key that bounces: the same car is not serviced or washed twice in five seconds (keep.lua took $750 for one service on 2026-12-26)
  T.purse(1000) rec().wear, rec().dirt = .6, .5 T.wait(5200) T.mark()
  T.press("Roadside service ($250)") T.press("Roadside service ($250)") T.wait(400) T.press("Roadside service ($250)") T.wait(200)
  T.ok("the service pressed three times: paid once, and the others say why", T.purse() == 750 and T.told("the roadside service has just been here"), "paid $" .. 1000 - T.purse())
  T.press("Wash the car ($25)") T.press("Wash the car ($25)") T.wait(400) T.press("Wash the car ($25)") T.wait(200)
  T.ok("the wash pressed three times: paid once", T.purse() == 725 and T.told("it has just been washed"), "paid $" .. 1000 - T.purse())
  T.wait(5200)
  T.purse(249) rec().wear = .6 T.mark()
  T.key("Roadside service") T.wait(200)
  T.ok("no money, no service", T.purse() == 249 and rec().wear == .6 and T.told("not paid"), T.notices())
end)

panelCase("the prices are a setting: at 100 % as ever, and everything this part sells follows", function()
  drive(0)
  local U = T.need("upright")
  T.ok("from the start: the rows of ever", T.row("Wash the car ($25)", "action") ~= nil and T.row("Roadside service ($250)", "action") ~= nil and T.need("cfg").prices == 100, tostring(T.need("cfg").prices))
  T.later(function() T.slide("Prices", 100) T.wait(100) end)
  T.slide("Prices", 200) T.wait(100)
  T.ok("at 200 %: the rows say the new prices", T.row("Wash the car ($50)", "action") ~= nil and T.row("Roadside service ($500)", "action") ~= nil)
  T.purse(2000) rec().dirt, rec().fuel = .5, .1 T.mark()
  T.press("Wash the car ($50)") T.wait(200)
  T.ok("a wash costs $50", T.purse() == 1950 and T.told("washed ($50)"), "paid $" .. 2000 - T.purse())
  local onfoot = T.need("cfg").onfoot T.later(function() T.need("cfg").onfoot = onfoot end)
  T.need("cfg").onfoot = false T.press("Fill up, or use a can") T.wait(200)
  T.ok("a can costs $120", T.purse() == 1830, "paid $" .. 1950 - T.purse())
  T.press("Roadside service ($500)") T.wait(200)
  T.ok("the roadside service costs $500", T.purse() == 1330 and T.told("new tyres ($500)"), "paid $" .. 1830 - T.purse())
  T.ok("the tow truck and a workshop follow", U.price("light") == 200 and U.price("heavy") == 500, U.price("light") .. ", " .. U.price("heavy"))
  T.slide("Prices", 25) T.wait(100)
  T.ok("at 25 %: a quarter, in whole dollars", T.row("Wash the car ($6)", "action") ~= nil and T.row("Roadside service ($63)", "action") ~= nil and U.price("light") == 25)
  T.slide("Prices", 100) T.wait(100)
  T.ok("and back: as ever", T.row("Wash the car ($25)", "action") ~= nil and U.price("light") == 100 and U.price("heavy") == 250)
end)

panelCase("worn tyres, dry and wet", function()
  drive(0)
  for _, s in ipairs({{.5, .8, false}, {.8, 0, false}, {.8, .5, true}, {.8, 0, false}, {.95, 0, true}, {.3, 0, false}}) do
    rec().tyres, car.rain = s[1], s[2]
    T.mark() now()
    stands(string.format("tyres %d %% worn, %s road: less grip", math.floor(s[1] * 100), s[2] > 0 and "wet" or "dry"), GRIP, s[3], false)
    if s[3] then T.ok("and it says so", T.told("tyres"), T.notices()) end
  end
  rec().tyres = 1 now()
  stands("tyres worn out", GRIP, true, false)
  T.toggle("Tyres wear too", false) now()
  stands("Tyres off: full grip again", GRIP, false, false)
end)

panelCase("paid through Economy", function()
  drive(0)
  rec().dirt = .5
  T.emit("economy", {owe = 0}) T.wait(200) T.mark()
  T.press("Wash the car ($25)") T.wait(200)
  local n, b = T.sent("bill")
  T.ok("Economy gets a bill, the wallet stays", n == 1 and b.amount == 25 and b.kind == "car" and T.purse() == 1000 and rec().dirt == 0, n .. " bills, $" .. tostring(b and b.amount))
end)

panelCase("indicators", function()
  drive(10)
  local function side() return T.last(LIGHT, 2) end
  T.mark()
  T.key("Indicator left") T.wait(200)
  T.ok("left is side 1", T.last(LIGHT) == 1 and side() == 1, "side " .. tostring(side()) .. ", on " .. tostring(T.last(LIGHT)))
  car.heading = 20 T.wait(700) car.heading = 0 T.wait(2200)
  T.ok("a bend of 20 degrees leaves it on", T.last(LIGHT) == 1, "on " .. tostring(T.last(LIGHT)))
  for d = 30, 90, 20 do car.heading = d T.wait(550) end
  T.ok("on in the turn", T.last(LIGHT) == 1, "on " .. tostring(T.last(LIGHT)))
  T.wait(2600)
  T.ok("off after a turn of 90 degrees", T.last(LIGHT) == 0 and side() == 1, "on " .. tostring(T.last(LIGHT)))
  car.heading = 30 T.wait(600)
  T.key("Indicator right") T.wait(200)
  T.ok("right is side 0", T.last(LIGHT) == 1 and side() == 0, "side " .. tostring(side()))
  for d = 30, 90, 20 do car.heading = (30 - d) % 360 T.wait(550) end
  T.wait(2600)
  T.ok("off after a turn to the right, past north", T.last(LIGHT) == 0 and side() == 0, "on " .. tostring(T.last(LIGHT)))
  car.heading = 200 T.wait(600)
  T.key("Indicator left") T.wait(2600)
  T.ok("straight on to the south it stays on", T.last(LIGHT) == 1, "on " .. tostring(T.last(LIGHT)))
  T.key("Indicator left")
  T.key("Indicator left") T.mark() T.key("Indicator right") T.wait(200)
  T.ok("the other key: one side at a time", T.called(LIGHT) == 2 and T.last(LIGHT) == 1 and side() == 0, T.effects())
  T.key("Indicator right") T.wait(200)
  T.ok("the same key again: off", T.last(LIGHT) == 0, "on " .. tostring(T.last(LIGHT)))
  T.key("Indicator left") T.need("blink").at = vh.ticks() - 29000 T.wait(500)
  local before = T.last(LIGHT)
  T.wait(1500)
  T.ok("off by itself after 30 seconds", before == 1 and T.last(LIGHT) == 0, "on " .. tostring(T.last(LIGHT)))
  T.key("Indicator left") T.wait(200)
  T.toggle("Indicators", false) T.wait(700)
  T.ok("Indicators off: the light goes off too", T.last(LIGHT) == 0, "on " .. tostring(T.last(LIGHT)))
  T.mark() T.key("Indicator left") T.wait(200)
  T.ok("Indicators off: the keys rest", T.called(LIGHT) == 0, T.called(LIGHT) .. " times")
  T.toggle("Indicators", true)
  T.key("Indicator right") T.wait(200)
  car.there = false T.wait(700)
  T.ok("you get out: it does not blink for ever", T.last(LIGHT) == 0 and side() == 0, "on " .. tostring(T.last(LIGHT)))
end)

panelCase("getting out of a worn car", function()
  drive(0)
  rec().wear, rec().tyres = .95, 1 now()
  T.ok("it is worn", last(MISFIRE) == true and T.last(TOP) == -25 and last(GRIP) == true, T.says("Engine wear"))
  car.there = false T.mark() T.wait(700)
  T.ok("the car is as the game made it", last(MISFIRE) == false and T.last(TOP) == 0 and last(GRIP) == false, "misfiring " .. tostring(last(MISFIRE)) .. ", less grip " .. tostring(last(GRIP)) .. ", " .. T.effects())
  T.ok("the gauge goes", bar == nil and T.says("Fuel") == "you are not at a wheel", T.says("Fuel"))
  T.mark()
  for _, b in ipairs({"Fill up, or use a can", "Wash the car ($25)", "Roadside service ($250)"}) do T.press(b) end
  T.ok("on foot there is nothing to pay", T.purse() == 1000 and T.told("sit at the wheel first"), T.notices())
  car.there = true now()
  T.ok("back in the same car: just as worn", rec().wear == .95 and last(MISFIRE) == true, T.says("Engine wear"))
end)

panelCase("leaving the engine running", function()
  drive(0)
  T.toggle("Leave the engine running when you get out", true) T.wait(700)
  T.ok("the game's flag 72 is on", T.last(FLAG) == 1 and T.last(FLAG, 2) == 72, "flag " .. tostring(T.last(FLAG, 2)) .. " = " .. tostring(T.last(FLAG)))
  T.toggle("Leave the engine running when you get out", false) T.wait(700)
  T.ok("and off again", T.last(FLAG) == 0, "flag " .. tostring(T.last(FLAG, 2)) .. " = " .. tostring(T.last(FLAG)))
end)

panelCase("what a real car makes of it", function()
  local ped = me()
  local model = vh.find_model("banshee")
  local car = model and vh.spawn_vehicle(model, vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", ped, {x = 2.5, y = 6.0, z = 0.5}), math.rad(90))
  if not car then return T.skip("a real car", "spawning is off (SETTINGS > Labs) or was refused") end
  T.later(function() vh.delete(car) end)
  local heading = vh.native("ENTITY::GET_ENTITY_HEADING", car)
  T.game("the game's headings are radians", type(heading) == "number" and math.abs(heading - math.rad(90)) < .3, "put down at 90 degrees, it says " .. tostring(heading))
  T.keep(cfg)
  T.real(HEALTH) T.real("VEHICLE::GET_VEHICLE_ENGINE_HEALTH")
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return car end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return ped end)
  T.fake("ENTITY::GET_ENTITY_SPEED", 0.0)
  T.later(function() T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.set("nextTick", 0) T.wait(700) end)
  T.wait(700)
  rec().fuel, rec().wear, rec().tyres, rec().dirt = .6, .95, 0, .9
  now() T.wait(500)
  local dirt, health = vh.native(DIRT_READ, car), vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car)
  T.game("the car is dirty", type(dirt) == "number" and math.abs(dirt - .9) < .06, "dirt " .. tostring(dirt))
  T.game("the worn engine is not a dead one", type(health) == "number" and health > .85, "engine health " .. tostring(health))
  for _, v in ipairs({.9, .7, .5, .35, .2}) do                                -- what the game makes of each value
    vh.native(HEALTH, car, 1.0) vh.native(HEALTH, car, v)
    T.value(string.format("engine health set to %.2f, at once", v), vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car))
    T.wait(250)
    T.value(string.format("engine health set to %.2f, later", v), vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car))
  end
  T.key("Indicator left") T.wait(900)
  T.shot("dirty-car-indicator-left")
  T.look("the car beside you", "in the picture: dirty, and the left indicator blinks")
  T.key("Indicator left")
  T.purse(1000)
  T.press("Roadside service ($250)") T.press("Wash the car ($25)") T.wait(500)
  dirt, health = vh.native(DIRT_READ, car), vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car)
  T.game("washed", type(dirt) == "number" and dirt < .05, "dirt " .. tostring(dirt))
  T.game("the engine is new", type(health) == "number" and health > .95, "engine health " .. tostring(health))
end)

-- ---------------------------------------------------------------------------------------------------- the life of a car
panelCase("single parts wear", function()
  drive(30)
  T.wait(1100)
  local r = rec() local b, o, km = r.brakes, r.oil, r.km
  T.wait(1200)
  T.near("brake pads of 160 km", (r.brakes - b) / (r.km - km) * 160, 1, .03)
  T.near("oil for 110 km", (r.oil - o) / (r.km - km) * 110, 1, .03)
  b, km = r.brakes, r.km car.ms = 23 T.wait(600) T.near("hard braking wears the pads", r.brakes - b - (r.km - km) / 160, .002, .0005)
  T.slide("An engine lasts", 50) r.oil = .9 car.ms = 30 T.wait(1100)
  local w = r.wear km = r.km T.wait(1200)
  T.near("old oil: the engine wears half as fast again", (r.wear - w) / (r.km - km) * 50, 1.5, .03)
  T.ok("and it says so, once", T.told("the oil is old"), T.notices())
  T.ok("on the page", T.says("Oil"):find("used up", 1, true) ~= nil and T.says("Brakes"):find("worn", 1, true) ~= nil, T.says("Oil"))
  T.toggle("Brakes, oil and battery wear too", false) b = r.brakes T.wait(1100)
  T.ok("switched off: not counted", r.brakes == b and T.says("Brakes") == "not counted", T.says("Brakes"))
end)
panelCase("a flat battery", function()
  drive(0)
  local r = rec() r.battery = 1
  car.there = false T.wait(700) T.mark() car.there = true T.wait(700)
  T.ok("the engine is held off", T.last(ENGINE, 2) == 0 and T.told("battery is nearly flat"), T.effects())
  T.wait(2600) T.ok("and runs after two seconds", T.last(ENGINE, 2) == 1, T.effects())
  T.mark() T.wait(1200) T.ok("then it is left alone", T.called(ENGINE) == 0)
  T.near("every start costs it a little", r.starts, 1, 0)
end)
panelCase("what the car went through is what it is worth", function()
  drive(30)
  T.wait(700)
  local r = rec()
  local function worth() return tonumber(T.says("What it is worth"):match("%d+")) end
  T.value("worth of a car as good as new", worth())
  local new = worth() T.ok("as good as new", new >= 99, T.says("What it is worth"))
  T.mark() car.ms = 5 T.wait(700)
  local k, v = T.sent("car_life")
  T.ok("a crash: the others hear about it", k == 1 and v.crashes == 1 and v.key == T.need("cur").key and v.worth < .96, v and string.format("%.3f", v.worth) or "nothing")
  T.ok("it costs about five per cent", new - worth() >= 4 and new - worth() <= 7, new .. " to " .. worth())
  r.km, r.wear, r.tyres = 800, .6, .6 local old = worth()
  T.ok("800 km and worn: much less", old < 65 and old > 40, tostring(old))
  T.ok("the page counts", T.says("Crashes and services") == "1 and 0" and T.says("The last things") == "crash", T.says("Crashes and services"))
  car.ms = 0 T.wait(700) T.press("Roadside service ($250)") T.wait(200)
  T.ok("a service makes up for a part of it", worth() > old + 8 and T.says("The last things") == "roadside service, crash", worth() .. ", " .. T.says("The last things"))
  T.mark() T.emit("car_life_ask", {key = T.need("cur").key}) T.wait(100)
  T.ok("who asks gets it", T.sent("car_life") == 1)
  T.emit("car_life_ask", {key = "nobody"}) T.emit("car_life_ask", 5) T.wait(100) T.ok("a car nobody knows: no answer", T.sent("car_life") == 1)
  T.mark() car.there = false T.wait(700) T.ok("and when you get out", T.sent("car_life") == 1)
end)
local function shops() T.emit("place_found", {["for"] = "car-care.shop", list = {{name = "Pay 'n' Spray - Test", x = 1100, y = 200, ground = 3}, {name = "Far shop", x = 5100, y = 200}}}) look() end
panelCase("at a workshop", function()
  drive(0)
  T.set("shops", {}, "=life") T.later(function() T.set("shops", {}, "=life") end)
  T.fakeVh("better", {running = function(id) return id == "map-markers" end})
  T.ok("none known yet", T.says("Workshop") == "none found yet", T.says("Workshop"))
  T.mark() T.press("Lead me to the nearest workshop") T.ok("nowhere to lead you", T.told("no workshop known") and T.sent("guide_to") == 0)
  T.set("shopsAt", 0, "=life") T.set("nextFind", vh.ticks() + 20000) look()
  local k, q = T.sent("place_find") T.ok("it asks for workshops", k == 1 and q["for"] == "car-care.shop" and q.kinds[1] == "repair", k .. " times")
  shops()
  T.ok("the nearest one, and how good it is", T.says("Workshop") == "Pay 'n' Spray - Test, cheap, 1.0 km", T.says("Workshop"))
  T.mark() T.press("Lead me to the nearest workshop") T.wait(100) T.ok("the way there", select(2, T.sent("guide_to")).x == 1100)
  car.at = {x = 1090.0, y = 200.0, z = 10.0} rec().oil, rec().tyres, rec().fuel = .8, .9, 1 T.wait(700)
  local p = T.panel() T.ok("you stop there: one key", p and p.text == "Have something done here", p and p.text or "none")
  T.answer("use") T.wait(100) p = T.panel()
  T.ok("six things to choose from, at a cheap price", p and #p.options == 6 and p.options[1].right == "$45" and p.options[1].text == "Oil change, 80 % worn", p and p.options[1].text .. " " .. p.options[1].right or "none")
  T.ok("the brakes are fine: grey", p and p.options[2].why ~= nil)
  T.answer("oil") T.wait(100)
  T.ok("$45, and a little wear is left", T.purse() == 955 and math.abs(rec().oil - .15) < .001 and rec().services == 1, "$" .. 1000 - T.purse() .. ", oil " .. rec().oil)
  T.need("ask", "=life")(T.need("shops", "=life")[1]) T.answer("rain") T.wait(100)
  T.ok("rain tyres: $165", T.purse() == 790 and rec().rain == true, "$" .. 1000 - T.purse())
  rec().tyres, car.rain = .85, .8 now() T.ok("worn, on a wet road: they hold", last(GRIP) ~= true, tostring(last(GRIP)))
  rec().rain = nil now() T.ok("ordinary ones do not", last(GRIP) == true)
  T.purse(10) T.need("ask", "=life")(T.need("shops", "=life")[1]) T.answer("all") T.wait(100)
  T.ok("no money: nothing is done", rec().tyres > .8 and T.purse() == 10 and T.told("not paid"), T.notices())
  T.need("ask", "=life")(T.need("shops", "=life")[1]) T.answer(nil, "closed") T.ok("or you want nothing", T.purse() == 10)
  car.at = {x = 100.0, y = 200.0, z = 10.0} T.wait(700) p = T.panel() T.ok("you drive on: the key goes", not p, p and p.text)
  local kinds = {} for _, s in ipairs({"Andre's Auto Repairs", "Capri Classic", "Whisler Motorsport", "Simon's Tires", "Vice Vinyl", "Coastal Auto Care", "Dirt Merchants"}) do kinds[T.need("life").quality(s).name] = true end
  T.ok("cheap, ordinary and first-class ones", kinds.cheap and kinds.ordinary and kinds["first-class"])
end)
panelCase("the mechanic in person", function()
  drive(0)
  T.keep(T.need("told"))
  T.fakeVh("better", {running = function(id) return id == "city-services" end})
  local there = {x = 100.0, y = 203.0, z = 10.0}
  T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function() return there end)
  local function call() T.mark() T.press("Roadside service ($250)") T.wait(100) return select(2, T.sent("service_ask")) end
  local function say(id, state) T.emit("service_state", {id = id, state = state, ped = "1"}) T.wait(100) end
  rec().wear = .6
  local v = call()
  T.ok("City services is asked for one", v and v.kind == "mechanic" and v.at.y == 203 and T.purse() == 1000 and T.says("The mechanic") == "on the way", v and v.kind)
  say(v.id, "coming") T.wait(600) T.ok("a line at the top", (T.task("car-care") or ""):find("on the way", 1, true) ~= nil, tostring(T.task("car-care")))
  T.press("Roadside service ($250)") T.ok("one is enough", T.sent("service_ask") == 1 and T.told("on the way already"))
  say("another", "working") say(v.id, "near") say(v.id, "here") T.ok("here, not paid yet", T.says("The mechanic") == "is here" and T.purse() == 1000)
  say(v.id, "working") T.wait(600) T.ok("they look into the engine bay", (T.task("car-care") or ""):find("engine bay", 1, true) ~= nil, tostring(T.task("car-care")))
  T.need("help", "=life").at = vh.ticks() - 9000 T.wait(700)
  T.ok("done, paid, sent home", T.purse() == 750 and rec().wear < .01 and T.sent("service_done") == 1 and T.says("The mechanic") == "nobody", "$" .. 1000 - T.purse())
  T.wait(5200) v = call() say(v.id, "none") T.ok("nobody is free: done at once", T.purse() == 500, "$" .. 1000 - T.purse())
  T.wait(5200) v = call() T.wait(1700) T.ok("nobody answers: the same", T.purse() == 250, "$" .. 1000 - T.purse())
  T.wait(5200) v = call() say(v.id, "coming") car.ms = 20 T.wait(700) T.ok("you drive off: nothing is done, nothing paid", T.purse() == 250 and T.says("The mechanic") == "nobody" and T.sent("service_done") == 1, T.notices())
  car.ms = 0 T.wait(700) T.toggle("The roadside service comes in person", false) T.mark() T.press("Roadside service ($250)") T.wait(200)
  T.ok("switched off: as ever", T.sent("service_ask") == 0 and T.purse() == 0, "$" .. T.purse())
end)
panelCase("two cars of one model", function()
  drive(0)
  T.later(function() T.need("cars")[tostring(vh.model_key(me())) .. "/77"] = nil end)
  local r = rec() r.km = 12
  T.toggle("Tell cars of one model apart by the kind of plate", true) car.plate = 77 T.wait(800)
  T.ok("another plate: another car, which starts as this one", rec() ~= r and rec().km >= 12, tostring(T.need("cur").key))
  rec().fuel = .1 car.plate = 0 T.set("cur", nil) T.wait(800)
  T.ok("without a plate it is the model again", rec() == r and r.fuel > .5, tostring(T.need("cur").key))
  T.toggle("Tell cars of one model apart by the kind of plate", false)
end)

panelCase("hazard lights: the two sides in turn", function()
  drive(0) local R = T.need("road") T.later(function() R.stop() end)
  T.fakeVh("hazard_lights", function() return false, "no" end)   -- a car without a light of its own for them
  local sides = {} T.fake(LIGHT, function(_, side, on) if on then sides[#sides + 1] = side and "left" or "right" end end)
  T.press("Hazard lights on or off") T.wait(4200) T.ok("left, right, left, right", #sides >= 4 and sides[1] ~= sides[2] and sides[1] == sides[3] and sides[2] == sides[4], table.concat(sides, " "))
  T.ok("the page says so", T.says("On the road") == "hazard lights on", T.says("On the road")) T.key("Indicator left") T.wait(100) T.ok("an indicator ends them", not R.blinking() and sides[#sides] == "left", sides[#sides]) T.key("Indicator left")
  T.key("Hazard lights") T.wait(100) T.ok("by key", R.blinking()) T.key("Hazard lights") T.ok("and off", not R.blinking())
end)
panelCase("hazard lights: the car's own light", function()
  drive(0) local R = T.need("road") T.later(function() R.stop() end)
  local asked, sides = {}, {} T.fakeVh("hazard_lights", function(_, on) asked[#asked + 1] = on return true, "light" end)
  T.fake(LIGHT, function(_, side, on) if on then sides[#sides + 1] = side and "left" or "right" end end)
  T.key("Hazard lights") T.wait(1500) T.ok("asked for once, and no indicator is touched", R.blinking() and #asked == 1 and asked[1] == true and #sides == 0, #asked .. " " .. table.concat(sides, " "))
  T.key("Indicator left") T.wait(100) T.ok("an indicator puts them out first", not R.blinking() and asked[#asked] == false and sides[1] == "left", table.concat(sides, " "))
  T.wait(1000) T.ok("and is lit once more, since the game puts both out for a moment", #sides == 2 and sides[2] == "left", table.concat(sides, " "))
  T.key("Indicator left") T.wait(100)
end)
panelCase("worn brakes take longer", function()
  drive(30) local R, c = T.need("road"), T.need("cur") T.later(function() R.stop() end)
  local function brake(from, less)                 -- less: m/s in a second, by the time that really passed, so a long frame brakes no weaker
    car.ms = from T.wait(300) did[GRIP] = nil
    local low, since = false, vh.ticks() car.braking = function() return math.max(0, from - less * (vh.ticks() - since) / 1000) end
    T.till(660, function() low = low or last(GRIP) == true end) car.ms, car.braking = car.braking(), nil
    return low
  end
  rec().brakes = .95 T.ok("switched off: as ever", not brake(30, 7.3)) T.toggle("Worn brakes brake worse", true)
  T.ok("95 % worn: less grip while braking", brake(30, 7.3)) T.till(3000, function() return last(GRIP) == false end) T.ok("given back", last(GRIP) == false, tostring(last(GRIP))) T.ok("letting it roll: nothing", not brake(30, .45))
  rec().brakes = .75 T.ok("75 % at 30 m/s: yes", brake(30, 7.3)) T.wait(400) T.ok("at 15 m/s: no", not brake(15, 7.3)) rec().brakes = .3 T.ok("good ones: no", not brake(30, 7.3))
end)
panelCase("a breakdown at the roadside", function()
  drive(20) local R = T.need("road") T.keep(R) T.later(function() R.stop() end) T.fakeVh("mission", function() return car.mission == true end) T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return car.stars or 0 end) T.fake("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", true)
  T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", nil) T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function() return car.at end)
  T.set("nextDown", 0, "=road") T.toggle("Breakdowns at the roadside", true) R.luck = function() return true end
  rec().wear = .5 T.wait(700) T.ok("a good engine runs", not R.down()) rec().wear = .92 car.stars = 2 T.wait(700) T.ok("not with the police after you", not R.down()) car.stars = 0 car.mission = true T.wait(700) T.ok("not in a mission", not R.down()) car.mission = false
  T.mark() T.wait(700) T.ok("worn out: it gives up", R.down() and car.health == 0.0 and T.told("The engine gives up"), T.notices()) T.ok("the hazard lights are on", R.blinking() and T.says("On the road"):find("broken down") ~= nil, T.says("On the road"))
  T.wait(300) T.ok("the engine stays off", T.last(ENGINE, 2) == 0, tostring(T.last(ENGINE, 2)))
  car.ms, car.there = 0, false T.wait(800) local p = T.panel() T.ok("on foot at the bonnet", p and p.kind == "prompt" and p.text == "Look under the bonnet", p and p.text)
  R.luck = function() return false end T.answer("use") T.till(12000, function() return T.told("Try once more") end) T.ok("the first try does nothing", R.down() and T.told("Try once more"), T.notices()) R.luck = function() return true end T.wait(400) T.answer("use") T.till(12000, function() return not R.down() end) T.wait(100)
  T.ok("the second one does", not R.down() and car.health == 1.0 and T.told("it runs again") and not R.blinking(), T.notices()) car.there = true T.wait(700) T.wait(700) T.ok("not twice in fifteen minutes", not R.down())
  T.set("nextDown", 0, "=road") rec().wear, car.ms = .92, 20 T.wait(700) T.ok("again later", R.down()) car.mission = true T.wait(500) T.ok("a mission begins: it runs", not R.down() and car.health == 1.0) car.mission = false
  -- a motorbike: the game never says "on all wheels" of one
  local air, up = true, 1.0 T.fake("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", false) T.fake("ENTITY::IS_ENTITY_IN_AIR", function() return air end) T.fake("ENTITY::GET_ENTITY_UPRIGHT_VALUE", function() return up end)
  T.set("nextDown", 0, "=road") rec().wear, car.ms = .92, 20 T.wait(700) T.ok("a motorbike in a jump: not now", not R.down()) air, up = false, .1 T.wait(700) T.ok("nor lying on its side", not R.down())
  up = .95 T.wait(700) T.ok("on the road it can break down as well", R.down()) car.mission = true T.wait(500) car.mission = false
end)
panelCase("a cold start", function()
  drive(0) local R = T.need("road") T.later(function() R.stop() end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return car.hour or 12 end)
  T.toggle("Cold starts with a weak battery", true) local function start(b) rec().battery = b T.set("cur", nil) T.mark() look() return R.cranking() end
  T.ok("a good battery: at once", not start(.3)) T.ok("a weak one turns over", start(.85) and T.called(ENGINE) >= 1, T.called(ENGINE)) T.till(6000, function() return not R.cranking() end) T.ok("and starts", not R.cranking() and T.last(ENGINE, 2) == 1) car.hour = 3 T.ok("at three at night", start(.9)) T.wait(3000) T.ok("longer", R.cranking()) T.till(5000, function() return not R.cranking() end) T.ok("then it runs", not R.cranking())
end)
panelCase("an old car in the game", function()                  -- a real one: what a dead engine looks like, both lights, and what the engine says
  local p = me() local at = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", p, {x = 1.0, y = 7.0, z = 0.3}) local v = vh.spawn_vehicle(vh.find_model("sultan"), at, vh.native("ENTITY::GET_ENTITY_HEADING", p) + 2.4) if not v then return T.game("a car", false) end T.later(function() vh.delete(v) end)
  T.wait(800) vh.native(ENGINE, v, true, true, false) T.wait(600) T.value("engine health, new", vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", v)) vh.native(HEALTH, v, 0.0) vh.native(ENGINE, v, false, true, true) T.wait(2500)
  T.value("engine health, broken down", vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", v)) T.value("on fire", tostring(vh.native("FIRE::IS_ENTITY_ON_FIRE", v))) T.shot("car-care-breakdown")
  for _, side in ipairs({true, false}) do vh.native(LIGHT, v, not side, false) vh.native(LIGHT, v, side, true) T.wait(450) T.shot("car-care-hazard-" .. (side and "left" or "right")) T.wait(550) end
  vh.native(HEALTH, v, 1.0) vh.native("VEHICLE::SET_VEHICLE_UNDRIVEABLE", v, false) T.wait(500) T.value("engine health, mended", vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", v)) T.game("mended again", (vh.native("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", v) or 0) > 0.95)
end)

-- A car that lies there: a stand-in with a roll of its own (0: on its wheels). SET_ENTITY_ANGULAR_VELOCITY turns it, unless w.dead; a wall stops it at w.wall
local function wreck(roll, side)
  local p = me()
  local v = vh.spawn_vehicle(vh.find_model("sultan"), vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", p, {x = 0.0, y = 40.0, z = 0.0}), 0.0)
  local w = {car = v, roll = roll, at = {x = 100.0, y = 200.0, z = 10.0}, me = {x = side or 98.0, y = 200.0, z = 10.0}, spin = 0, name = "Sultan (sultan)", seats = 4, cars = {}, people = {}, on = {}}
  T.later(function() vh.delete(v) end)
  local mine = tostring(v)
  local function ours(e) return tostring(e) == mine end
  local function turn()
    local t = vh.ticks()
    if w.spin ~= 0 and w.t then
      local to = w.roll + w.spin * (t - w.t) / 1000
      if math.abs(to - w.roll) > 0 and not (w.wall and math.cos(to) > w.wall) then w.roll = to end
      if math.cos(w.roll) > 0.7 then w.roll, w.spin = 0, 0 end
    end
    w.t = t
  end
  T.fake("PED::GET_VEHICLE_PED_IS_USING", nil) T.fake("PED::IS_PED_ON_FOOT", true)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return not (ours(e) and w.gone) end) T.fake("ENTITY::IS_ENTITY_DEAD", false)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return ours(e) and w.at or w.on[tostring(e)] or w.me end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function(e) return ours(e) and (w.speed or 0) or 0 end)
  T.fake("ENTITY::GET_ENTITY_UPRIGHT_VALUE", function() turn() return math.cos(w.roll) end)
  T.fake("ENTITY::GET_ENTITY_ROTATION", function() return {x = 0.0, y = w.roll, z = 0.0} end)
  T.fake("ENTITY::SET_ENTITY_ROTATION", function(_, r)          -- fastest: radians a second between two pictures, however long one takes
    local t = vh.ticks()
    if w.turnedAt and t > w.turnedAt then w.fastest = math.max(w.fastest or 0, math.abs(r.y - w.roll) * 1000 / (t - w.turnedAt)) end
    w.roll, w.turned, w.turnedAt, w.spin = r.y, (w.turned or 0) + 1, t, 0      -- held fast and set: no swing is left in it
  end)
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(_, q) w.at, w.high = q, math.max(w.high or 0, q.z) end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) w.frozen = on end)
  T.fake("ENTITY::SET_ENTITY_ANGULAR_VELOCITY", function(_, a) if not w.dead then turn() w.spin = a.y end end)
  T.fake("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", function(_, o) local c, s = math.cos(w.roll), math.sin(w.roll) return {x = w.at.x + o.x * c, y = w.at.y + o.y, z = w.at.z - o.x * s} end)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", function(_, q) if q.z < w.at.z - 1 then return false end if q.z > w.at.z + 1 then return true end return not w.beside end)
  T.fake("ENTITY::IS_ENTITY_IN_WATER", function() return w.wet == true end) T.fake("FIRE::IS_ENTITY_ON_FIRE", false) T.fake("ENTITY::IS_ENTITY_IN_AIR", true)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return w.sits and me() or nil end) T.fake("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", function() return w.seats end)
  T.fake("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", function() w.roll = 0 end) T.fake("TASK::TASK_TURN_PED_TO_FACE_ENTITY", nil) T.fake("PHYSICS::ACTIVATE_PHYSICS", nil)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars or 0 end) T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("model_name", function() return w.name, "vehicle" end) T.fakeVh("nearby_vehicles", function() return w.cars end) T.fakeVh("nearby_people", function() return w.people end)
  T.fakeVh("road_near", function() return {x = 130.0, y = 200.0, z = 10.0}, 90 end) T.fakeVh("dim", function() end)
  T.purse(1000, 0) T.set("economyAt", -99999) T.keep(cfg) T.set("cur", nil)
  local U = T.need("upright")
  T.set("parked", {car = v, key = "test", model = "Sultan"}) T.later(function() U.stop() T.set("parked", nil) end)
  function w.somebody(x, y, as) local e = vh.spawn_vehicle(vh.find_model("sultan"), {x = 1.0, y = 1.0, z = 1.0}, 0.0) T.later(function() vh.delete(e) end) w.on[tostring(e)] = {x = x, y = y, z = 10.0} w[as][1] = e end
  function w.key() T.set("nextTick", 0) T.wait(60) if T.get("since", "=upright") then T.set("since", 1, "=upright") end T.set("nextTick", 0) T.wait(60) local q = T.panel() return q and q.kind == "prompt" and q.text == "Get the car back on its wheels" and q or nil end
  function w.ask() if not w.key() then return nil end T.answer("use") T.wait(100) local q = T.panel() return q and q.options and q or nil end
  T.mark()
  return w, U
end
panelCase("a car on its roof: pushed over", function()
  local w = wreck(math.pi)
  local q = w.ask()
  T.ok("the key, and two ways", q and T.told("Your car lies on its roof") and (q.options[1].why or "") == "" and q.options[1].right == "6 s" and q.options[2].right == "$100", q and table.concat({q.text, tostring(q.options[1].why), tostring(q.options[1].right), tostring(q.options[2].right)}, "|") or "no key")
  T.answer("push") T.wait(1000)
  T.ok("a line says how far you are", (T.task("car-care-upright") or ""):find("You push", 1, true) ~= nil, tostring(T.task("car-care-upright")))
  T.till(9500, function() return T.told("stands on its wheels") end)
  T.ok("it stands on its wheels, and costs nothing", w.roll == 0 and T.told("it stands on its wheels again") and T.purse() == 1000, T.notices())
  T.ok("turned by the physics, not set", w.turned == nil and w.frozen ~= true, tostring(w.turned))
  T.ok("nothing is offered any more", not w.key() and not T.task("car-care-upright"))
end)
panelCase("a car on its side: which way it goes", function()
  local w, U = wreck(math.rad(90))                           -- its right side is down, its roof looks to the right (x)
  T.ok("you stand at its wheels: it would come down on you", w.ask() and T.panel().options[1].why == "It would come down on you. Go round to its roof", T.panel() and tostring(T.panel().options and T.panel().options[1].why))
  T.answer(nil, "closed") w.me = {x = 102.0, y = 200.0, z = 10.0}
  local g, why = U.plan(w.car, "side") T.ok("at its roof: it goes away from you", why == nil and g.dx < -0.9, tostring(why) .. ", " .. tostring(g.dx))
  T.ok("the roof goes up: against its roll", g.s == -1, tostring(g.s))
  w.me = {x = 100.2, y = 203.0, z = 10.0} T.ok("not at its nose", select(2, U.plan(w.car, "side")) == "Stand at its long side to push")
  w.me, w.roll = {x = 98.0, y = 200.0, z = 10.0}, math.rad(-90) g, why = U.plan(w.car, "side") T.ok("the other side the other way round", why == nil and g.s == 1 and g.dx > 0.9, tostring(why))
  local q = w.ask() T.ok("four seconds", q and q.options[1].right == "4 s" and (q.options[1].why or "") == "", q and tostring(q.options[1].why)) T.answer("push") T.till(8500, function() return T.told("stands on its wheels") end)
  T.ok("it stands", w.roll == 0 and T.told("stands on its wheels again"), T.notices())
end)
panelCase("a car that lies there: no room, too heavy, nothing to push", function()
  local w, U = wreck(math.pi)
  local function why() local q = w.ask() local s = q and (q.options[1].why or "") or "no question" T.answer(nil, "closed") return s end
  w.somebody(103.5, 200.0, "cars") T.ok("another car there", why() == "Another car stands where it would come down")
  w.cars = {} w.somebody(102.0, 201.0, "people") T.ok("somebody there", why() == "Somebody stands where it would come down")
  w.on[tostring(w.people[1])] = {x = 95.0, y = 200.0, z = 10.0} T.ok("behind you they may stand", why() == "") w.people = {}
  w.beside = true T.ok("a wall there", why() == "There is no room beside it") w.beside = false
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", false) T.ok("the game sees nothing at all: its word does not count", why() == "")
  w.name = "Firetruck (firetruk)" T.ok("a fire engine", U.weight(w.car) == "heavy" and why() == "Too heavy for one person")
  w.name, w.seats = "Unknown", 9 T.ok("many seats and no name: heavy", U.weight(w.car) == "heavy") w.name = "Sultan (sultan)" T.ok("many seats, but we know it: light", U.weight(w.car) == "light") w.seats = 4
  for _, name in ipairs({"Sanchez (sanchez)", "Squalo (squalo)", "Maverick (maverick)", "Trailer (trailers)", "BMX (bmx)"}) do w.name = name T.ok("not for: " .. name, U.weight(w.car) == nil and not U.down()) end
  w.name = "Sultan (sultan)"
end)
panelCase("a car that lies there: when nothing is offered", function()
  local w = wreck(math.pi)
  T.ok("a question that is open goes when a mission begins", w.ask() ~= nil) w.mission = true T.set("nextTick", 0) T.wait(60) T.ok("it is gone", T.panel() == nil) w.mission = false
  T.ok("offered", w.key() ~= nil)
  for _, no in ipairs({{"mission", true}, {"stars", 2}, {"wet", true}, {"sits", true}, {"speed", 2}, {"gone", true}, {"roll", 0}}) do
    local was = w[no[1]] w[no[1]] = no[2] T.set("nextTick", 0) T.wait(60) T.ok("not when: " .. no[1], T.panel() == nil, T.panel() and T.panel().text) w[no[1]] = was
  end
  w.me = {x = 90.0, y = 200.0, z = 10.0} T.set("nextTick", 0) T.wait(60) T.ok("not from afar", T.panel() == nil) w.me = {x = 98.0, y = 200.0, z = 10.0}
  T.ok("and again", w.key() ~= nil) T.toggle("Help with a car on its roof or side", false) T.wait(700) T.ok("switched off: nothing", T.panel() == nil)
end)
panelCase("a car that lies there: you let go, a wall, a dead function", function()
  local w, U = wreck(math.pi) T.keep(U) U.effort = function() return 2 end
  w.ask() T.answer("push") T.wait(400) w.me = {x = 95.0, y = 200.0, z = 10.0} T.wait(300)
  T.ok("you walk away: it ends", T.told("you let go") and not T.task("car-care-upright"), T.notices()) w.me, w.roll, w.spin = {x = 98.0, y = 200.0, z = 10.0}, math.pi, 0
  T.mark() w.ask() T.answer("push") T.wait(400) w.mission = true T.wait(300) T.ok("a mission begins: it ends", T.told("you let go")) w.mission, w.roll, w.spin = false, math.pi, 0
  T.mark() w.ask() T.answer("push") T.wait(400) w.somebody(102.0, 200.0, "people") T.wait(500) T.ok("somebody walks there: it ends", T.told("something is in the way"), T.notices()) w.people, w.roll, w.spin = {}, math.pi, 0
  T.mark() w.wall = -0.17 w.ask() T.answer("push") T.till(12000, function() return T.told("stands on its wheels") or T.told("something holds") end)
  T.ok("it stays on its side with nothing beside it: the rest in steps", T.told("stands on its wheels again") and (w.turned or 0) > 6 and w.frozen == false and math.abs(math.cos(w.roll) - 1) < .001, T.notices()) w.wall, w.turned, w.roll, w.spin = nil, nil, math.pi, 0
  local los = function(_, q) if q.z < w.at.z - 1 then return false end if q.z > w.at.z + 1 then return true end return not w.beside end T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", false)      -- a wall the game does not tell of
  T.mark() w.wall = 0.2 w.ask() T.answer("push") T.till(11000, function() return T.told("something holds") end) T.ok("a wall holds it", T.told("something holds it") and w.turned == nil, T.notices()) T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD", los) w.wall, w.roll, w.spin = nil, math.pi, 0
  T.mark() w.dead = true w.ask() T.answer("push") T.till(12000, function() return T.told("stands on its wheels") end)
  T.ok("the function does nothing: turned in steps", math.abs(math.cos(w.roll) - 1) < .001 and (w.turned or 0) > 6 and w.fastest < 2.5 and w.frozen == false and T.told("stands on its wheels again"), string.format("%s, %.2f a second at most, %s", w.turned, w.fastest or 0, T.notices()))      -- half a turn in two seconds, without a jump
  T.ok("its middle rises on the way, and not far", w.high > 10.2 and w.high < 11.0, tostring(w.high))
end)
panelCase("a car that lies there: the roadside service", function()
  local w = wreck(math.rad(-90))
  T.ok("asked for", w.ask() ~= nil) T.mark() T.answer("service") T.till(6000, function() return T.told("stands on its wheels again ($") end)
  T.ok("nobody of City services: done at once, $100", w.roll % (2 * math.pi) < .01 and T.purse() == 900 and w.frozen == false and T.told("stands on its wheels again ($100)"), T.notices())
  w.name, w.roll, w.me = "Mule (mule)", math.pi, {x = 96.5, y = 200.0, z = 10.0} T.mark() w.ask() T.answer("service") T.till(6000, function() return T.told("stands on its wheels again ($") end) T.ok("a lorry: $250", T.purse() == 650, "$" .. 1000 - T.purse())
  w.name, w.roll = "Sultan (sultan)", math.pi T.purse(20) T.mark() w.ask() T.answer("service") T.wait(500) T.ok("no money: it stays", w.roll == math.pi and T.told("not paid"), T.notices()) T.purse(1000)
  T.mark() w.somebody(102.0, 200.0, "cars") w.ask() T.answer("service") T.till(6000, function() return T.told("stands on its wheels again ($") end)
  T.ok("a car right beside it: set down at the road", w.at.x > 125 and math.cos(w.roll) > .99 and T.purse() == 900, string.format("%.1f", w.at.x)) w.cars, w.at = {}, {x = 100.0, y = 200.0, z = 10.0}
  w.beside = true T.mark() w.roll = math.pi T.purse(1000) w.ask() T.answer("service") T.till(6000, function() return T.told("again ($") end)
  T.ok("a wall right beside it: at the road as well", w.at.x > 125 and T.purse() == 900, string.format("%.1f", w.at.x)) w.beside, w.at = false, {x = 100.0, y = 200.0, z = 10.0}
  T.mark() w.roll, w.me = math.pi, {x = 98.6, y = 200.0, z = 10.0} w.ask() T.answer("service") T.wait(500) T.ok("you stand too near: they wait", math.cos(w.roll) < -.9 and T.told("step back a little") and T.purse() == 900, T.notices())
  w.me = {x = 96.0, y = 200.0, z = 10.0} T.till(6000, function() return T.told("again ($") end) T.ok("a step back: done", math.cos(w.roll) > .99 and T.purse() == 800, T.notices())
  T.fakeVh("better", {running = function(id) return id == "city-services" end}) w.roll, w.me = math.pi, {x = 97.0, y = 200.0, z = 10.0} T.mark() w.ask() T.answer("service") T.wait(200)
  local k, v = T.sent("service_ask") T.ok("City services sends a tow truck", k == 1 and v.kind == "tow" and T.purse() == 800, v and v.kind)
  T.emit("service_state", {id = v.id, state = "coming"}) T.wait(700) T.ok("the line says so", (T.task("car-care") or ""):find("A tow truck is on its way", 1, true) ~= nil and (T.task("car-care") or ""):find("$100", 1, true) ~= nil, tostring(T.task("car-care")))
  T.ok("no second key meanwhile", not w.key()) T.emit("service_state", {id = v.id, state = "working"}) T.wait(300) T.need("help", "=life").at = vh.ticks() - 9000 T.till(6500, function() return T.told("again ($") end)
  T.ok("they work, then it stands", math.cos(w.roll) > .99 and T.purse() == 700, "$" .. T.purse())
end)
panelCase("the others hear of the indicators", function()
  drive(10) T.key("Indicator left") T.wait(200) local c, v = T.sent("indicators") T.ok("set", v and v.side == "left" and v.from == "car-care", v and tostring(v.side))
  T.mark() T.key("Indicator left") T.wait(200) c, v = T.sent("indicators") T.ok("off", c == 1 and v.side == nil, c)
  T.key("Indicator right") T.wait(200) T.mark() car.there = false T.wait(700) c, v = T.sent("indicators") T.ok("off when you get out", c >= 1 and v.side == nil, c)
  car.there = true T.mark() T.toggle("Indicators", false) T.wait(200) c, v = T.sent("indicators") T.ok("switched off: said, too", v and v.off == true) T.toggle("Indicators", true)
end)
panelCase("a car of yours is as Market apps says", function()
  drive(0) local key = T.need("cur").key rec().km, rec().crashes = 50, 3
  local function says(v) v.key, v.from = key, "market" T.emit("car_owned", v) T.wait(100) end
  says{state = 50, miles = 60000, faults = {"tyres", "gears"}, fuel = .4, why = "bought"} local r = rec()
  T.ok("worn as it was sold", math.abs(r.fuel - .4) < .01 and math.abs(r.wear - .35) < .01 and r.tyres == .9 and r.brakes == .8 and math.abs(r.dirt - .4) < .02, T.says("Fuel") .. ", " .. T.says("Engine wear"))
  T.ok("its life with you begins now", r.crashes == 0 and r.services == 0 and r.km < .1, r.crashes)
  now() T.near("the game's own tank follows", last(TANK), .4, .03)
  r.wear, r.crashes = .1, 1 says{state = 100, faults = {}, why = "fixed"} T.ok("put right: better, never worse, and the past stays", r.wear == 0 and r.tyres == 0 and r.crashes == 1 and math.abs(r.fuel - .4) < .02, r.wear)
  r.wear = .5 says{state = 70, faults = {}, fuel = .05, why = "found"} T.ok("found by the police: an empty tank and a dirtier car", r.wear == .5 and math.abs(r.fuel - .05) < .01 and r.dirt >= .23, r.fuel)
  T.emit("car_owned", {state = 5}) T.emit("car_owned", 7) T.emit("car_owned", {key = key}) T.wait(100) T.ok("rubbish does nothing", r.wear == .5)
  T.toggle("A car you buy is as it was sold", false) says{state = 0, faults = {}, why = "bought"} T.ok("switched off", r.wear == .5)
end)
panelCase("a storm", function()
  drive(0) local O = T.need("owned") T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function() return car.room or 0 end) T.later(function() vh.store.set("storm", nil) O.stop() end)
  local was = O.dice T.later(function() O.dice = was end) O.dice = function() return 0 end
  local key, hex = T.need("cur").key, string.format("%X", math.tointeger(tonumber(T.need("cur").key)) or 0)
  local function blow(level) car.there = true T.wait(700) rec().dirt, rec().wear, rec().crashes = 0, 0, 0 car.there = false T.wait(700) T.mark() T.emit("storm_state", {state = "on", name = "x", level = level}) T.wait(100) T.ok("dirt comes twice as fast", O.dirt() == 2) T.emit("storm_state", {state = "over", name = "x", level = level}) T.wait(200) end
  local cars = T.need("cars") blow(2) T.ok("an ordinary one: dirt, no letter", cars[key].dirt >= .15 and T.sent("mail") == 0 and O.dirt() == 1, cars[key].dirt)
  blow(3) local _, m = T.sent("mail") T.ok("a hurricane, not insured: a letter with a choice", m and #m.replies == 2 and m.text:find("not insured", 1, true) ~= nil and cars[key].crashes == 1 and math.abs(cars[key].wear - .08) < .001, m and m.text)
  local cash = T.purse() T.emit("mail_reply", {from = "car-care", id = m.id, reply = "mend"}) T.wait(100) T.ok("mended for $200", cash - T.purse() == 200 and cars[key].crashes == 0 and cars[key].wear < .001 and O.damage() == nil, "$" .. cash - T.purse())
  blow(3) _, m = T.sent("mail") T.purse(10, 0) T.emit("mail_reply", {from = "car-care", id = m.id, reply = "mend"}) T.wait(100) T.ok("no money: it stays open", O.damage() ~= nil and T.says("Storm damage") == "$200 to mend", T.says("Storm damage"))
  T.purse(1000, 0) T.press("Have the storm damage mended") T.wait(100) T.ok("and is mended later", T.purse() == 800 and O.damage() == nil, T.purse())
  blow(3) _, m = T.sent("mail") T.emit("mail_reply", {from = "car-care", id = m.id, reply = "leave"}) T.wait(100) T.ok("left as it is", O.damage() == nil and cars[key].crashes == 1 and T.purse() == 800)
  T.emit("economy", {insured = {car = true, cars = {[hex] = true}}}) T.wait(60) blow(3) local _, b = T.sent("bill") local _, c = T.sent("car_claim") _, m = T.sent("mail")
  T.ok("insured: $50 are yours, and it is nobody's fault", b and b.amount == 50 and c and c.fault == "other" and c.sum == 150 and m.replies == nil and cars[key].crashes == 0, m and m.text)
  car.room = 7 blow(3) T.ok("in a garage nothing happens", T.sent("mail") == 0 and cars[key].dirt == 0, cars[key].dirt) car.room = nil
  O.dice = function() return .9 end blow(3) T.ok("mostly it goes well", T.sent("mail") == 0) O.dice = function() return 0 end
  T.toggle("Storms leave their mark", false) T.emit("storm_state", {state = "on", level = 4}) T.wait(60) T.ok("switched off", O.dirt() == 1) T.emit("storm_state", {state = "over"}) T.wait(100) T.ok("and no letter", T.sent("mail") == 0)
end)
panelCase("an empty tank, and no can falls from the sky", function()
  drive(0) local F = T.need("fetch") T.toggle("Fetch fuel on foot", true)
  local prompts = {} T.fakeVh("prompt", function(o) prompts[#prompts + 1] = o return #prompts end) T.fakeVh("note_close", function(id) if prompts[id] then prompts[id] = false end end)
  local function key(text) for i = #prompts, 1, -1 do local p = prompts[i] if p and p.text:find(text, 1, true) then return p end end end
  local panel T.fakeVh("decide", function(o) panel = o return 1 end) local talk T.fakeVh("talk", function(o) talk = o return 2 end)
  local at = {x = 100.0, y = 200.0, z = 10.0} local you = me() local ped = 900700
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return e == ped and {x = at.x + 3, y = at.y, z = 10.0} or car.there and car.at or at end)
  local walks T.fakeVh("nearby_people", function() return walks and {ped} or {} end)
  local env = T.need("n") local function native(name, ...) local e = ... if e == ped then return name == "ENTITY::GET_ENTITY_COORDS" and {x = at.x + 3, y = at.y, z = 10.0} or name ~= "ENTITY::IS_ENTITY_DEAD" end if name == "PED::IS_PED_ON_FOOT" then return not car.there end if e == 900701 and name == "ENTITY::DOES_ENTITY_EXIST" then return true end if name == "ENTITY::GET_ENTITY_COORDS" and e ~= you then return car.at end return env(name, ...) end
  T.set("n", native) T.set("n", native, "=fetch") T.later(function() F.stop() T.set("n", env) T.set("n", env, "=fetch") end)
  local function job() return T.get("job", "=fetch") end
  local function out()                                -- you and the car are one and the same number for the stand-ins, so the car gets its own here
    car.there = false T.wait(700) if job() then job().car = 900701 end end
  T.press("Fill up, or use a can") T.wait(100) T.ok("no station known: the can of before", panel == nil and T.purse() == 940, T.purse())
  T.set("stations", {{name = "Globe Oil", x = 400.0, y = 200.0}}) T.purse(1000, 0) rec().fuel = 0 T.wait(1200)
  T.ok("empty and standing: a key asks what now", key("what now") ~= nil) key("what now").on_use() T.ok("its hint goes", key("what now") == nil) T.wait(60)
  T.ok("three ways", panel and #panel.options == 3 and panel.options[1].right == "300 m" and panel.options[2].right == "$250", panel and panel.options[1].right)
  panel.on_answer(nil) T.wait(60) T.ok("not now: nothing", job() == nil and T.purse() == 1000)
  T.press("Fill up, or use a can") T.wait(60) T.mark() panel.on_answer("walk") T.wait(60) local _, g = T.sent("guide_to") T.ok("the way to the station", g and g.x == 400.0 and job() ~= nil, g and g.name)
  local key1 = T.need("cur").key out() T.set("nextTick", 0) T.wait(700) T.ok("nothing to buy here", key("Buy a can") == nil)
  at.x = 390.0 T.wait(700) T.ok("at the station: a can", key("Buy a can") ~= nil and key("Buy a can").price == "$60") key("Buy a can").on_use() T.ok("paid", T.purse() == 940 and job().carry == .5, T.purse())
  T.wait(700) T.ok("not from here", key("Pour it in") == nil) at.x = 102.0 T.wait(700) T.ok("back at the car", key("Pour it in") ~= nil) key("Pour it in").on_use() T.wait(60)
  T.ok("half a tank", math.abs(T.need("cars")[key1].fuel - .5) < .01 and job() == nil and T.last(STUCK, 2) ~= 1, T.need("cars")[key1].fuel)
  local function again(way) car.there = true T.wait(700) rec().fuel = 0 T.press("Fill up, or use a can") T.wait(60) panel.on_answer(way) T.wait(60) out() T.wait(600) end
  again("ask") T.ok("nobody about", key("Ask about") == nil) walks = true
  local human = false T.fakeVh("story_person", function() return false end) T.set("n", function(name, e, ...) if e == ped then if name == "PED::IS_PED_HUMAN" then return human elseif name == "PED::IS_PED_FLEEING" or name == "PED::IS_PED_IN_COMBAT" then return false end end return native(name, e, ...) end, "=fetch")
  T.wait(700) T.ok("a dog is not asked", key("Ask about") == nil) human = true
  F.luck = function() return false end T.wait(700) T.ok("somebody on the pavement", key("Ask about") ~= nil) key("Ask about").on_use() T.wait(60)
  T.ok("they know the way", talk and talk.options[1].id == "way" and talk.text:find("not far", 1, true) ~= nil, talk and talk.text) talk.on_answer("way") T.wait(60) T.ok("and you go", job().mode == "walk")
  T.press("Fill up, or use a can") T.wait(60) T.ok("once more: never mind", job() == nil and T.told("never mind"), T.notices())
  again("ask") F.luck = function() return true end T.wait(700) key("Ask about").on_use() T.wait(60) local had = T.purse() T.ok("this one sells a little", talk.options[1].id == "buy") talk.on_answer("buy") T.wait(700) T.ok("in your hand", had - T.purse() == 30 and job().carry == .15, had - T.purse())
  at.x = 6000.0 T.wait(700) T.ok("too far away: it ends", job() == nil and T.told("too far from the car"), T.notices()) at.x = 100.0 walks = nil
  again("walk") T.toggle("Fetch fuel on foot", false) T.wait(60) T.ok("switched off: it ends", job() == nil) car.there = true T.wait(700) rec().fuel, panel = 0, nil T.press("Fill up, or use a can") T.wait(100) T.ok("and the can is at hand again", panel == nil and rec().fuel > .4, rec().fuel)
  -- L6-45: the setting, the part or your life ends with a paid can in your hand
  T.toggle("Fetch fuel on foot", true) T.purse(1000, 0) at.x = 100.0 again("walk") at.x = 390.0 T.wait(700) key("Buy a can").on_use() T.wait(60)
  local key2 = job() and job().key
  T.ok("a can is paid and in your hand", key2 ~= nil and job().carry == .5 and T.purse() == 940 and T.need("cars")[key2].fuel == 0, T.purse())
  T.toggle("Fetch fuel on foot", false) T.wait(60)
  T.ok("it ends there: what you paid for is in the tank", job() == nil and math.abs(T.need("cars")[key2].fuel - .5) < .01 and T.purse() == 940, "tank " .. T.need("cars")[key2].fuel)
end)
panelCase("a car that lies there: by phone, and the end", function()
  local w, U = wreck(math.pi)
  local function act() T.mark() T.emit("contacts_ask", {}) T.wait(200) return select(2, T.sent("contacts")).list[1].acts[4] end
  T.ok("Contacts knows it", act().act == "upright" and act().why == nil, tostring(act().why)) T.emit("contact_call", {from = "car-care", act = "upright"}) T.till(6000, function() return T.told("again ($") end) T.ok("and it is done", math.cos(w.roll) > .99 and T.purse() == 900)
  T.ok("nothing lies there: grey", act().why ~= nil)
  w.roll = math.pi U.service(T.need("parked")) T.wait(1200) T.ok("in the middle of it", w.frozen == true) U.stop() T.wait(200) T.ok("the end lets go of it", w.frozen == false) T.ok("it was paid, so it stands", math.cos(w.roll) > .99, string.format("%.2f", w.roll))
end)
panelCase("a car on its roof in the game", function()            -- a real one: does the function turn it, and do the steps?
  local p = me() local U = T.need("upright") local at = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", p, {x = 0.0, y = 6.0, z = 0.5}) local v = vh.spawn_vehicle(vh.find_model("sultan"), at, 0.0)
  if not v then return T.game("a car", false) end T.later(function() U.stop() T.set("parked", nil) vh.delete(v) end)
  T.wait(1500) local r = vh.native("ENTITY::GET_ENTITY_ROTATION", v, 2) local function up() return tonumber(vh.native("ENTITY::GET_ENTITY_UPRIGHT_VALUE", v)) or 0 end T.value("upright value, on its wheels", up()) T.value("passengers by the game's word, a saloon", vh.native("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", v)) T.value("its name", vh.model_name(vh.model_key(v)))
  vh.native("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", v, {x = at.x, y = at.y, z = at.z + 1.2}, false, false, false, 0.0) vh.native("ENTITY::SET_ENTITY_ROTATION", v, {x = 0.0, y = math.pi, z = r and r.z or 0.0}, 2, true) T.wait(3000)
  T.value("upright value, on its roof", up()) T.value("in the air by the game's word", tostring(vh.native("ENTITY::IS_ENTITY_IN_AIR", v))) T.shot("car-care-roof")
  local lies = up() < 0 T.game("it lies on its roof", lies) if not lies then return end
  local f = vh.native("ENTITY::GET_ENTITY_FORWARD_VECTOR", v) or {x = 0, y = 1} local from = vh.ticks()
  while up() < 0.7 and vh.ticks() - from < 4000 do vh.native("ENTITY::SET_ENTITY_ANGULAR_VELOCITY", v, {x = f.x * 1.6, y = f.y * 1.6, z = 0.0}) T.wait(20) end
  T.value("turned by SET_ENTITY_ANGULAR_VELOCITY alone to", up()) T.wait(1000)
  if up() > 0.7 then return T.game("it stands on its wheels", true) end
  T.mark() U.push(v) T.till(15000, function() return up() > 0.9 or T.told("wheels again") or T.told("Car care: ") end) T.wait(800)      -- as you do it with the key
  T.value("pushed by hand, the upright value", up()) T.value("it said", T.notices()) T.game("it stands on its wheels", up() > 0.85) T.shot("car-care-upright")
end)

-- the last one: the part goes off while the car is empty, worn and blinking, and comes back
local function key(text) for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text and i.on then i.on() T.wait(100) return true end end end
windowCase("the workshop as a window", function()
  drive(0) shops() T.later(function() T.set("shops", {}, "=life") end)
  local r = rec() r.oil, r.tyres, r.brakes, r.battery, r.wear, r.seen = .8, .9, .04, .04, .3, {{12, "crash"}} T.purse(1000)
  local ask, shop = T.need("ask", "=life"), T.need("shops", "=life")[1]
  ask(shop) local page, words = T.screen(T.screen(), "") T.shot("workshop window")
  T.ok("whose workshop, and what they are like", page.title == "Pay 'n' Spray - Test" and page.person.says:find("Quick and cheap", 1, true), words)
  local bars = {} for _, i in ipairs(page) do if i.kind == "bar" then bars[i.text] = i end end
  T.ok("the parts as they are", math.abs(bars.Oil.value - .2) < .001 and bars.Tyres.tone == "bad" and bars.Oil.tone == "warn" and bars.Brakes.tone == nil, bars.Oil.value)
  T.ok("worth and what was last", words:find("Worth of a new one; " .. math.floor(T.need("life").worth(r) * 100 + .5) .. " %", 1, true) and words:find("Last done; crash", 1, true), words)
  T.ok("price and wear at the work itself", words:find("Oil change; 80 % worn; $45", 1, true) ~= nil, words)
  T.ok("nothing to do: grey, with the reason", words:find("New brake pads; 4 % worn; $105; As good as this workshop makes it", 1, true) ~= nil, words)
  T.ok("the oil is changed for the same money", key("Oil change") and T.purse() == 955 and math.abs(r.oil - .15) < .001 and T.screen() == nil, "$" .. T.purse())
  ask(shop) key("Not now") T.ok("not now: nothing", T.purse() == 955 and T.screen() == nil)
  ask(shop) T.screen_close("danger") T.ok("danger: the window goes, the small question stays", T.screen() == nil and T.panel() ~= nil and T.panel().kind == "decide" and T.purse() == 955) T.answer(nil, "closed")
end)
panelCase("switched off and on again", function()
  drive(20)
  T.toggle("Leave the engine running when you get out", true)
  rec().wear, rec().tyres = .95, 1 now()
  rec().fuel = .0001
  T.key("Indicator left") T.wait(1200)
  T.ok("empty, worn and blinking", T.last(STUCK) == 1 and last(MISFIRE) == true and T.last(LIGHT) == 1 and T.last(FLAG) == 1, T.says("Fuel"))
  T.part("car-care", false)
  T.switch("the car drives", STUCK, 0, 0)
  T.ok("the game's own tank is not left empty", (last(TANK) or 1) > 0, "tank " .. tostring(last(TANK)))
  stands("no misfiring", MISFIRE, false, false)
  T.switch("full speed", TOP, 0, 0)
  stands("full grip", GRIP, false, false)
  T.switch("no blinking", LIGHT, 0, 0)
  T.switch("the flag is off", FLAG, 0, 0)
  T.mark() T.wait(1200)
  T.ok("nothing is touched any more", T.effects() == "", T.effects())
  T.part("car-care", true) T.wait(800)
  T.ok("the car is remembered", rec().wear > .94 and rec().fuel == 0, T.says("Fuel") .. ", worn " .. T.says("Engine wear"))
end)
