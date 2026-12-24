-- Test of the Speedometer and trip computer (docs/mod-tests.md): the menu's rows go on and back, the simple display draws what
-- you drive, and the trip counts metres, time and top speed. The car is a stand-in: its speed is a number here.
local SPEED, USING = "ENTITY::GET_ENTITY_SPEED", "PED::GET_VEHICLE_PED_IS_USING"
local GAUGE, TRIP = "Speedometer", "Trip computer (NUM 3)"
local cfg = T.need("cfg")
local car, menu, pressed, drawn = {}, {}, {}, {}

local function start(ms)                                     -- you sit in a car that drives at that speed
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  car = {ms = ms, there = true}
  menu, pressed = {[GAUGE] = false, [TRIP] = false}, {}
  T.keep(cfg)
  T.fake(USING, function() return car.there and ped or nil end)
  T.fake(SPEED, function() return car.ms end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() if not car.rides then return ped end end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("row_state", function(_, row) return true, menu[row] end)
  T.fakeVh("row", function(tab, row, v) pressed[#pressed + 1] = tab .. " > " .. row .. "=" .. tostring(v) menu[row] = v return true, v end)
  local draw = T.need("_ENV").vh.draw_text                    -- noted, and drawn as always
  T.fakeVh("draw_text", function(text, x, y, ...) drawn[#drawn + 1] = {text = text, x = x, y = y} return draw(text, x, y, ...) end)
  T.fakeVh("shown", function(v) return car.theirs == true and v == "speed" end)
  local before = T.need("before")                            -- the menu's real rows, as the part found them
  T.set("before", {})
  T.later(function() T.set("before", before) end)
  T.press("Set the trip to zero")
  T.later(function() T.set("trip", {m = 0, ms = 0, top = 0}) end)
end
local function screen()                                      -- what stands on the screen now, as one text
  T.wait(400) drawn = {} T.wait(120)
  local seen, out = {}, {}
  for _, d in ipairs(drawn) do if not seen[d.text] then seen[d.text] = true out[#out + 1] = d.text end end
  return table.concat(out, " | "), drawn[1]
end

T.case("the menu's speedometer and trip computer", function()
  start(20)
  T.choose("Look", "Simple")
  menu, pressed = {[GAUGE] = false, [TRIP] = false}, {}
  T.set("before", {})
  T.choose("Look", "The menu's speedometer")
  T.ok("both rows of the menu go on", menu[GAUGE] == true and menu[TRIP] == true, table.concat(pressed, ", "))
  T.ok("nothing is drawn beside it", screen() == "", (screen()))
  T.toggle("Trip computer", false)
  T.ok("Trip computer off: only that row goes off", menu[GAUGE] == true and menu[TRIP] == false, table.concat(pressed, ", "))
  T.toggle("Trip computer", true)
  T.ok("and on again", menu[TRIP] == true, table.concat(pressed, ", "))
  T.choose("Look", "Simple")
  T.ok("Simple: the menu's rows are as they were before", menu[GAUGE] == false and menu[TRIP] == false, table.concat(pressed, ", "))
  menu = {[GAUGE] = true, [TRIP] = false}
  T.choose("Look", "The menu's speedometer")
  T.choose("Look", "Simple")
  T.ok("a speedometer that was on before stays on", menu[GAUGE] == true and menu[TRIP] == false, table.concat(pressed, ", "))
end)

T.case("the simple display", function()
  start(20)
  T.choose("Look", "Simple")
  T.toggle("Trip computer", true)
  T.toggle("Also on foot (Simple)", false)
  local text = screen()
  T.ok("20 m/s are 72 kph", text:find("72 | kph", 1, true) == 1, text)
  T.ok("with the trip below", text:find(" km   0:00:", 1, true) ~= nil and text:find("avg 72 kph   top 72 kph", 1, true) ~= nil, text)
  T.shot("simple")
  car.theirs = true T.ok("the menu's speedometer is on: never two", screen() == "", (screen())) car.theirs = nil
  car.rides = true
  T.wait(600)
  local metres = T.need("trip").m
  T.ok("somebody else drives: nothing is drawn", screen() == "", (screen()))
  T.ok("and the trip stands still", T.need("trip").m == metres, string.format("%.0f m, %.0f m before", T.need("trip").m, metres))
  car.rides = nil
  T.toggle("Trip computer", false)
  text = screen()
  T.ok("without the trip: only the speed", text == "72 | kph", text)
  local places = {}
  for i = 1, 3 do
    T.choose("Place (Simple)", i)
    local _, first = screen()
    places[i] = first and {x = first.x, y = first.y} or {x = -1, y = -1}
  end
  T.ok("three places: bottom right, top right, bottom centre", places[1].x > .9 and places[1].y > .7 and places[2].x > .9 and places[2].y < .3 and math.abs(places[3].x - .5) < .01 and places[3].y > .7,
    string.format("%.2f %.2f, %.2f %.2f, %.2f %.2f", places[1].x, places[1].y, places[2].x, places[2].y, places[3].x, places[3].y))
  T.fakeVh("units", function() return "imperial" end)
  text = screen()
  T.ok("in miles: 45 mph", text == "45 | mph", text)
  T.fakeVh("units", function() return "metric" end)
  car.there, car.ms = false, 2
  T.ok("on foot the screen is empty", screen() == "", (screen()))
  T.toggle("Trip computer", true)
  T.toggle("Also on foot (Simple)", true)
  text = screen()
  T.ok("also on foot: 7 kph, no trip", text == "7 | kph", text)
end)

T.case("the trip counts", function()
  start(0)
  T.wait(1500)
  T.ok("standing still counts nothing", T.says("Distance") == "0.0 km" and T.says("Driving time") == "0:00:00" and T.says("Top speed") == "0 kph", T.says("Distance") .. ", " .. T.says("Driving time"))
  local from = vh.ticks()
  car.ms = 20 T.wait(4000)
  car.ms = 40 T.wait(4000)
  car.ms = 0 T.wait(600)
  local trip = T.need("trip")
  local seconds = (vh.ticks() - from) / 1000 - .6
  T.ok("four seconds at 20 and four at 40 m/s", trip.m > 4 * 20 + 4 * 40 - 15 and trip.m < seconds * 30 + 15, string.format("%.0f m in %.1f s", trip.m, seconds))
  T.near("the driving time in seconds", trip.ms / 1000, 8, .6)
  T.ok("the fastest stays", T.says("Top speed") == "144 kph", T.says("Top speed"))
  T.wait(1000)
  T.ok("a stop does not count as driving time", T.need("trip").ms / 1000 < 8.7, string.format("%.1f s", T.need("trip").ms / 1000))
  trip.m, trip.ms = 12340, 3723000
  T.ok("12.3 km in an hour, two minutes and three seconds", T.says("Distance") == "12.3 km" and T.says("Driving time") == "1:02:03", T.says("Distance") .. ", " .. T.says("Driving time"))
  T.fakeVh("units", function() return "imperial" end)
  T.ok("in miles", T.says("Distance") == "7.7 mi" and T.says("Top speed") == "89 mph", T.says("Distance") .. ", " .. T.says("Top speed"))
  car.there, car.ms = false, 5
  local m = trip.m
  T.wait(1000)
  T.ok("walking is no trip", T.need("trip").m == m, T.need("trip").m .. " m")
  T.mark()
  T.press("Set the trip to zero")
  T.ok("reset: all at zero", T.need("trip").m == 0 and T.need("trip").top == 0 and T.told("The trip starts at zero") and vh.store.get("dashboard.trip").m == 0, T.says("Distance") .. "; " .. T.notices())
end)

T.case("the logbook", function()
  start(0)
  local B = "=logbook"
  T.set("book", {}, B) T.set("cars", {}, B) T.set("cur", nil, B) T.set("working", nil, B)
  T.later(function() vh.store.set("book", {}) vh.store.set("cars", {}) T.set("book", {}, B) T.set("cars", {}, B) T.set("cur", nil, B) T.set("working", nil, B) end)
  local street, town = "First Street", "Test Town"
  T.fakeVh("street", function() return street, nil, town end)
  T.toggle("Write my drives down", true)
  local function out(ms) car.ms, car.there = 0, false T.wait(600) local c = T.get("cur", B) if c then c.out = c.out - (ms or 60000) end T.wait(600) end
  local function to(where, ms, time) car.there = true T.wait(600) car.ms = ms T.wait(time) street = where end
  T.wait(600) T.mark() to("Second Street", 30, 10000)
  local running = T.says("This drive") T.ok("the drive that runs", running:find("from First Street, Test Town", 1, true) ~= nil, running)
  out(20000) T.ok("twenty seconds out of the car: not over yet", T.sent("trip") == 0)
  car.there = true T.wait(600) out()
  local k, v = T.sent("trip")
  T.ok("after a minute it is written down", k == 1 and v.from == "First Street, Test Town" and v.to == "Second Street, Test Town" and v.work == false, v and v.from .. " to " .. v.to or "nothing")
  T.near("metres", v and v.metres or 0, 300, 25) T.near("seconds at the wheel", v and v.seconds or 0, 10, 1.1)
  T.ok("on the page", T.says("The last drive"):find("First Street, Test Town to Second Street, Test Town", 1, true) == 1 and T.says("The last drive"):find("private", 1, true) ~= nil, T.says("The last drive"))
  T.mark() T.emit("job_take", {from = "courier", id = "round"}) to("Harbour Road", 20, 15000) out() T.emit("job_over", {from = "courier", minutes = 3}) T.wait(100)
  k, v = T.sent("trip") T.ok("a drive during a job is work", k == 1 and v.work == true and v.total >= 560, v and tostring(v.total) or "nothing")
  T.ok("today: both, and the share of work", T.says("Today"):find("0.3 km of it for work", 1, true) ~= nil, T.says("Today"))
  T.mark() to("Third Street", 30, 10000) T.emit("job_over", {from = "taxi", minutes = 2, title = "A fare"}) T.wait(100) out()
  T.ok("a job that ends on the way counts as well", select(2, T.sent("trip")).work == true)
  T.mark() to("Next Door", 10, 5000) out() T.ok("50 metres are no drive", T.sent("trip") == 0 and #T.need("book", B) == 3, #T.need("book", B) .. " entries")
  T.mark() T.press("The last drive: private or work") T.ok("you can say it yourself", T.told("Written down as private") and T.need("book", B)[1].work == false, T.notices())
  T.mark() T.emit("docs_ask", {}) T.wait(100)
  k, v = T.sent("docs") local items = k == 1 and v.list[1].items or {}
  T.ok("in the phone's Documents", v and v.list[1].group == "Vehicles" and #items == 5 and items[3].act == "flip:1", #items .. " rows")
  T.emit("doc_do", {from = "dashboard", id = "book", act = "flip:1"}) T.emit("doc_do", {from = "home", act = "flip:2"}) T.wait(100) T.ok("and there you can change it", T.need("book", B)[1].work == true and T.need("book", B)[2].work == true)
  T.mark() to("Nowhere", 30, 10000) T.emit("player_spawned", {}) T.wait(100) car.there = false T.wait(700) T.ok("a load: that drive did not happen", T.sent("trip") == 0 and T.says("This drive") == "-", T.says("This drive"))
  T.toggle("Write my drives down", false) T.mark() to("Nowhere", 30, 9000) out() T.emit("docs_ask", {}) T.wait(100)
  T.ok("switched off: nothing", T.sent("trip") == 0 and T.sent("docs") == 0)
  T.toggle("Write my drives down", true)
end)

T.case("the menu's real rows", function()
  T.choose("Look", "The menu's speedometer") T.toggle("Trip computer", true)
  T.wait(300)
  local ok, on = vh.row_state("View", GAUGE)
  T.game("the menu's speedometer is on", ok == true and on == true, tostring(ok) .. ", " .. tostring(on))
  ok, on = vh.row_state("Handling", TRIP)
  T.game("the menu's trip computer is on", ok == true and on == true, tostring(ok) .. ", " .. tostring(on))
end)

-- the last one: the part goes off in the middle of a drive and comes back
T.case("switched off and on again", function()
  local real = {}
  for _, b in pairs(T.need("before")) do real[#real + 1] = b end
  T.later(function() for _, b in ipairs(real) do vh.row(b.tab, b.row, b.was) end end)
  start(20)
  T.choose("Look", "Simple")
  menu, pressed = {[GAUGE] = false, [TRIP] = true}, {}
  T.set("before", {})
  T.choose("Look", "The menu's speedometer")
  T.need("trip").m, T.need("trip").top = 5000, 30
  T.part("dashboard", false)
  T.ok("the menu's rows are as they were before", menu[GAUGE] == false and menu[TRIP] == true, table.concat(pressed, ", "))
  drawn = {} T.wait(400)
  T.ok("nothing is drawn any more", #drawn == 0, #drawn .. " texts")
  T.part("dashboard", true)
  T.ok("the trip is still there", T.need("trip").m >= 5000 and T.need("trip").top == 30, T.says("Distance") .. ", " .. T.says("Top speed"))
end)
