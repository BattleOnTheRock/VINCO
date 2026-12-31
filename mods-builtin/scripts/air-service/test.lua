-- Test of Air service (docs/mod-tests.md): one order of each kind with a position that is set instead of flown, landings good, hard and
-- beside, the ranks, the licence, the money. The machine is a real car whose name, place and height are the test's word.
local ON_WHEELS, HEIGHT, ENTER = "VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", "ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", "TASK::TASK_ENTER_VEHICLE"
local w, car
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function job() return T.get("job") end
local function tick(k) for _ = 1, k or 1 do T.need("step")() end end
local function at(x, y, h, v) w.x, w.y, w.h, w.v = x, y, h or 0, v or 0 w.z = (w.ground or 5) + w.h end
local function stage(model, done)
  w = {x = 0, y = 0, z = 5, h = 0, v = 0, stars = 0, hour = 10, body = 1.0, roll = 0, model = model or "Maverick (maverick)", seat = true, placed = {}, let = {}}
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local spawnPed, spawnCar, delete = vh.spawn_ped, vh.spawn_vehicle, vh.delete
  local book = T.need("book") T.keep(book)
  book.done, book.minutes, book.flights, book.landings, book.soft, book.last = done or 0, 0, 0, 0, 0, {}
  T.later(function() T.need("off")() T.set("machine", nil) end)
  if not car then car = spawnCar(vh.find_model("sultan"), {x = real.x + 8, y = real.y + 4, z = real.z + .5}, 0) end
  local mine = car T.later(function() if mine then delete(mine) end car = nil end)
  T.fakeVh("model_name", function() return w.model, "vehicle" end)
  T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 5}, 90 end)
  T.fakeVh("spawn_ped", function(m, p, h) local e = spawnPed(m, {x = real.x - 6, y = real.y + 3 * (#w.placed + 1), z = real.z + .5}, h) w.placed[#w.placed + 1] = {e = e, x = p.x, y = p.y} T.later(function() if e then delete(e) end end) return e end)
  T.fakeVh("release", function(e) w.let[id(e)] = true return true end)
  local function where(e) for _, q in ipairs(w.placed) do if q.e == e then return {x = q.x, y = q.y, z = 5} end end return {x = w.x, y = w.y, z = w.z} end
  T.fake("ENTITY::GET_ENTITY_COORDS", where)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and not (w.gone and e == car) end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == id(e) end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.v end)
  T.fake("ENTITY::GET_ENTITY_ROTATION", function() return {x = 0, y = w.roll, z = 0} end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true)
  T.fake(HEIGHT, function() return w.h end)
  T.fake(ON_WHEELS, function() return w.h < 1 end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.body end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(_, s) return s == -1 and w.seat and me() or nil end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) if p == me() then return w.seat and car or nil end return w.aboard and car or nil end)
  T.fake(ENTER, nil) T.fake("TASK::TASK_LEAVE_ANY_VEHICLE", nil) T.fake("TASK::TASK_WANDER_STANDARD", nil) T.fake("TASK::CLEAR_PED_TASKS", nil)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end)
  T.fake("PED::IS_PED_USING_SCENARIO_HASH", true) T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", nil)
  T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", false)
  T.toggle("Guests on board", false) T.purse(1000)
end
local function luck(v) local was = math.random math.random = function(a, b) if not a then return v end if not b then a, b = 1, a end return a + math.floor(v * (b - a + 1)) end T.later(function() math.random = was end) end
local function begin(title) T.mark() T.press(title) local j = job() if j then vh.cancel(T.need("timer")) end return j end      -- the test looks, not the clock
local function leg() return job().legs[job().i] end
local function over(l, h) at(l.x, l.y, h or 80, 20) tick() end
local function touch(l, dx, sink)                -- in the air above it, then down
  local j = job() at(l.x + (dx or 0), l.y, 6, 5) tick() j.sinks = {0, 0, sink or 1} at(l.x + (dx or 0), l.y, 0, 0) j.z = w.z tick()
end
local function stand(l, dx) touch(l, dx) if job() then job().down = job().down and job().down - 5000 tick() end end
local function start(x, y) at(x or 0, y or 0, 0, 0) end

T.case("real places", function()
  stage() local f = T.need("FIELDS") T.ok("12 airfields, 53 landing pads, 132 sights", #f.plane == 12 and #f.heli == 53 and #f.sight == 132, #f.plane .. ", " .. #f.heli .. ", " .. #f.sight)
  T.ok("hospitals with a landing pad", #T.need("PADS") >= 3, #T.need("PADS") .. " pads")
  local craft = T.need("craft") for _, v in ipairs({{"Maverick (maverick)", "heli", 1}, {"Swift (swift)", "heli", 2}, {"Cargobob (cargobob)", "heli", 3}, {"Dodo (dodo)", "plane", 1}, {"020 (jet)", "plane", 3}, {"Sultan (sultan)"}}) do
    w.model = v[1] local k, s = craft(car) T.ok(v[1], k == v[2] and s == v[3], tostring(k) .. " " .. tostring(s))
  end
end)

T.case("freight from field to field", function()
  stage("Dodo (dodo)") luck(0) local f = T.need("FIELDS").plane[1] start(f.x + 900, f.y)
  local j = begin("Freight flight") if not T.ok("taken", j ~= nil, T.notices()) then return end
  T.ok("two real airfields, 2.5 km apart and more", #j.legs == 2 and j.legs[1].name ~= j.legs[2].name and math.sqrt((j.legs[1].x - j.legs[2].x) ^ 2 + (j.legs[1].y - j.legs[2].y) ^ 2) >= 2500, j.legs[1].name .. " to " .. j.legs[2].name)
  T.ok("it says where to load", T.told("land at " .. j.legs[1].name .. " and load"), T.notices())
  local a, b = j.legs[1], j.legs[2] over(a, 100) T.ok("over the field is not on the field", job().i == 1 and job().down == nil, "leg " .. job().i)
  touch(a) T.ok("landed: loading takes four seconds", job().i == 1 and job().down ~= nil, "leg " .. job().i)
  local _, line = T.task("air") T.ok("the line says so", line and line.left == "Loading", line and line.left)
  T.mark() job().down = job().down - 5000 tick() T.ok("loaded, on to the next", job().i == 2 and T.told("loaded"), T.notices())
  T.mark() local pay = j.pay stand(b) T.wait(100)
  T.ok("soft, in the middle, in time: five stars, the whole pay", job() == nil and T.purse() == 1000 + pay and T.told("5 of 5 stars"), T.notices())
  local n, ev = T.sent("job_over") T.ok("Work hears of it", n == 1 and ev.good and ev.stars == 5 and ev.pay == pay, ev and ev.stars) n, ev = T.sent("income") T.ok("Economy, too", n == 1 and ev.kind == "wage" and ev.sum == pay, ev and ev.sum)
  T.ok("the log counts", T.need("book").done == 1 and T.need("book").landings == 2 and T.need("book").soft == 2, T.says("Flight log")) T.ok("no line is left", T.task("air") == nil)
end)

T.case("an urgent flight to a hospital, landing beside", function()
  stage() luck(0) local pad = T.need("FIELDS").heli[5] start(pad.x + 200, pad.y)
  local j = begin("Urgent flight to a hospital") if not T.ok("taken", j ~= nil, T.notices()) then return end
  local a, b = j.legs[1], j.legs[2] local isPad = false for _, p in ipairs(T.need("PADS")) do if p.name == b.name then isPad = true end end
  T.ok("from a landing pad to a hospital with one", isPad and a.radius == 30, a.name .. " to " .. b.name) stand(a)
  T.mark() touch(b, 60) job().down = job().down - 5000 tick() T.ok("30 m beside the circle: it does not count, and it says so", job() ~= nil and job().i == 2 and T.told("30 m beside the circle"), T.notices())
  T.mark() at(b.x + 25, b.y, 6, 5) tick() at(b.x + 25, b.y, 0, 0) tick() job().down = job().down - 5000 tick() T.ok("in the circle, but not in the middle: four stars", job() == nil and T.told("4 of 5 stars - beside the middle"), T.notices())
  w.model = "Dodo (dodo)" T.mark() T.press("Urgent flight to a hospital") T.ok("not with a plane", job() == nil and T.told("needs a helicopter"), T.notices())
end)

T.case("three sights", function()
  stage() luck(0) local s = T.need("FIELDS").sight[20] start(s.x + 1200, s.y)
  local j = begin("Sightseeing flight") if not T.ok("taken", j ~= nil, T.notices()) then return end
  T.ok("three different sights, then a landing", #j.legs == 4 and j.legs[1].act == "pass" and j.legs[3].act == "pass" and j.legs[4].act == "land" and j.legs[1].name ~= j.legs[2].name and j.legs[2].name ~= j.legs[3].name, j.legs[1].name .. ", " .. j.legs[2].name .. ", " .. j.legs[3].name)
  T.mark() over(leg(), 8) T.ok("too low", job().i == 1 and T.told("a little higher"), T.notices()) leg().told = nil T.mark() over(leg(), 500) T.ok("too high", job().i == 1 and T.told("a little lower"), T.notices())
  T.mark() over(leg(), 80) T.ok("just right: the picture", job().i == 2 and T.told("the picture is taken"), T.notices()) over(leg()) over(leg()) T.ok("then home", job().i == 4, "leg " .. job().i) stand(leg()) T.ok("paid", job() == nil and T.purse() > 1000, T.notices())
end)

T.case("a search", function()
  stage() luck(.3) local s = T.need("FIELDS").sight[40] start(s.x + 3000, s.y)
  local j = begin("Search from the air") if not T.ok("taken", j ~= nil, T.notices()) then return end
  local l = leg() T.need("hide")(l, {x = l.x + 390, y = l.y}) local off_ = math.sqrt((l.spot.x - l.x) ^ 2 + (l.spot.y - l.y) ^ 2) T.ok("somewhere within the circle, the place is not told", off_ >= 100 and off_ < 450 and not T.told("spot"), string.format("%.0f m from the middle", off_))
  local function word() local _, line = T.task("air") return line and line.left end
  at(l.spot.x + 400, l.spot.y, 60, 20) tick() T.ok("far", word() == "Nothing yet", word()) at(l.spot.x + 300, l.spot.y, 60, 20) tick() T.ok("300 m", word() == "Close", word()) at(l.spot.x + 150, l.spot.y, 60, 20) tick() T.ok("150 m", T.till(3000, function() return word() == "Very close" end), word())
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  T.ok("nobody yet: the stage would take them away again", #w.placed == 0, #w.placed .. " people")
  at(l.spot.x + 100, l.spot.y, 60, 20) tick() T.wait(2500) T.ok("100 m: somebody stands there, and stays", #w.placed == 1 and job().person ~= nil and not job().person.over, #w.placed .. " people")
  at(l.spot.x + 200, l.spot.y, 60, 20) T.wait(2500) T.ok("you flew past: gone", job().person.over == true) at(l.spot.x + 100, l.spot.y, 60, 20) tick() T.wait(200) T.ok("and there again when you come back", #w.placed == 2 and job().person ~= nil and not job().person.over, #w.placed .. " people")
  at(l.spot.x + 40, l.spot.y, 60, 45) tick() T.ok("too fast to see anything", job() ~= nil and word() == "Lower and slower", word())
  T.mark() at(l.spot.x + 40, l.spot.y, 60, 20) tick() T.wait(100) T.ok("found", job() == nil and T.told("there they are") and T.purse() > 1000, T.notices())
  local n, ev = T.sent("deed") T.ok("the city hears of it", n == 1 and ev.what == "rescue" and T.sent("news") == 1, ev and ev.what) T.need("S").clear("test", "now")
end)

T.case("a search, where roads are known only near you", function()
  stage() luck(.3) local s = T.need("FIELDS").sight[40] start(s.x + 3000, s.y)
  T.fakeVh("road_near", function(p) if math.sqrt((p.x - w.x) ^ 2 + (p.y - w.y) ^ 2) > 420 then return nil end return {x = p.x, y = p.y, z = 5}, 90 end)
  local j = begin("Search from the air") if not T.ok("taken, three kilometres away", j ~= nil, T.notices()) then return end local l = leg()
  at(l.x + 1000, l.y, 60, 20) tick(3) T.ok("nobody knows yet where", l.spot == nil) at(l.x, l.y + 390, 60, 20) tick(3)
  T.ok("there you come: somewhere in the circle, not under you", l.spot ~= nil and math.sqrt((l.spot.x - l.x) ^ 2 + (l.spot.y - l.y) ^ 2) < 450 and math.sqrt((l.spot.x - w.x) ^ 2 + (l.spot.y - w.y) ^ 2) > 150)
  T.need("off")() stage() luck(.3) start(s.x + 3000, s.y) T.fakeVh("road_near", function() return nil end) begin("Search from the air") l = leg() for _ = 1, 30 do at(l.x + 300, l.y, 60, 20) if job() then tick() end end T.ok("no road out there: at the sight itself", l.spot ~= nil and l.spot.x == l.x and l.spot.y == l.y) T.need("off")()
end)
T.case("the grade", function()
  stage() local rate = T.need("rating")
  T.set("job", {calm = 100, hard = 0, beside = 0, due = 1000, legs = {}, i = 1, kind = "freight", title = "x"}) local j = job()
  for _, v in ipairs({{100, 0, 0, 0, 5}, {79, 0, 0, 0, 4}, {40, 0, 0, 0, 3}, {100, 1, 0, 0, 4}, {100, 0, 1, 0, 4}, {100, 0, 0, 2000, 4}, {10, 1, 1, 2000, 1}}) do
    j.calm, j.hard, j.beside = v[1], v[2], v[3] local r = rate(v[4]) T.ok(string.format("calm %d, hard %d, beside %d%s: %d stars", v[1], v[2], v[3], v[4] > 0 and ", late" or "", v[5]), r == v[5], r .. " stars")
  end
  T.set("job", nil) local f = T.need("FIELDS").plane[1] start(f.x, f.y) j = begin("Freight flight") if not j then return T.fail("taken", T.notices()) end
  w.roll = 60 at(0, 0, 200, 50) tick(5) T.ok("steep turns cost calm", j.calm == 90, j.calm .. " %") w.roll = 20 tick(3) T.ok("gentle ones do not", j.calm == 90, j.calm .. " %")
  T.mark() w.body = .9 tick() T.ok("a knock costs a quarter", j.calm == 65 and T.told("that was a knock"), T.says("Calm")) T.mark() touch(leg(), 0, 8) T.ok("8 m/s at the touch-down: hard", j.hard == 1 and T.told("a hard landing"), T.notices())
  j.due = 0 local pay = j.pay job().down = job().down - 5000 tick() T.mark() stand(leg()) T.ok("late: a quarter less, and for the stars", job() == nil and T.purse() - 1000 < pay * .72 and T.told("late"), "$" .. T.purse() - 1000 .. " of $" .. pay)
end)

T.case("ranks, night and size", function()
  stage() local why, pay = T.need("whyNot"), T.need("payFor") local book = T.need("book")
  for _, v in ipairs({{0, 1}, {8, 2}, {20, 3}, {40, 4}, {70, 5}}) do book.done = v[1] T.ok(v[1] .. " flights: rank " .. v[2], T.need("J").rank() == v[2], T.says("Rank")) end
  book.done = 0 w.model = "Swift (swift)" T.ok("rank 1: no medium machine", why("freight") == "A medium machine needs rank 2", tostring(why("freight"))) book.done = 8 T.ok("rank 2: yes", why("freight") == nil, tostring(why("freight")))
  w.model = "Cargobob (cargobob)" T.ok("no big one yet", why("freight") == "A big machine needs rank 4", tostring(why("freight"))) book.done = 40 T.ok("rank 4: yes", why("freight") == nil, tostring(why("freight")))
  w.hour, w.model, book.done = 23, "Maverick (maverick)", 8 T.ok("no night flights before rank 3", why("freight") == "Flights at night need rank 3", tostring(why("freight"))) book.done = 20 T.ok("rank 3: yes", why("freight") == nil, tostring(why("freight")))
  local night = pay("freight", 6000, 1) w.hour = 10 local day = pay("freight", 6000, 1) T.near("half as much again", night / day, 1.5, .02) T.near("a big machine 40 % more", pay("freight", 6000, 3) / day, 1.4, .02)
  book.done = 0 local first = pay("freight", 6000, 1) book.done = 70 T.near("rank 5: 80 % more than rank 1", pay("freight", 6000, 1) / first, 1.8, .02) T.ok("a flight of 6 km brings $238 at the start", first == 238, "$" .. first)
  luck(0) w.model = "Dodo (dodo)" local f = T.need("FIELDS").plane[1] start(f.x, f.y) local j = begin("Freight flight") T.ok("rank 5: a tour over three fields", j and #j.legs == 3 and j.legs[3].name ~= j.legs[1].name, j and #j.legs)
end)

T.case("your register: with a crime in it no order, but a flight to a hospital and a search are never refused for it", function()
  stage() luck(0) local f = T.need("FIELDS").plane[1] start(f.x, f.y) T.later(function() T.set("answers", {}, "=job") end)
  local WHY = "A conviction for robbery stands in your register. A lawyer can have it cleared"
  T.ok("without an answer everything is allowed", T.need("barred")() == nil)
  T.emit("may", {id = "air-service.order", ok = false, why = "A conviction for robbery stands in your register", help = "A lawyer can have it cleared"}) T.wait(100)
  T.mark() T.press("Freight flight") T.ok("the register says no: no freight flight, with the reason and what helps", job() == nil and T.told("Air service: " .. WHY), T.notices())
  T.ok("no sightseeing flight either", T.need("whyNot")("sights") == WHY, tostring(T.need("whyNot")("sights")))
  T.ok("a flight to a hospital and a search are not asked about", T.need("whyNot")("express") ~= WHY and T.need("whyNot")("search") ~= WHY, tostring(T.need("whyNot")("search")))
  T.toggle("Your register counts", false) T.ok("switched off: as on any day", T.need("whyNot")("freight") == nil, tostring(T.need("whyNot")("freight"))) T.toggle("Your register counts", true)
  T.emit("may", {id = "air-service.order", ok = true}) T.wait(100) T.ok("the register is clean again: an order", begin("Freight flight") ~= nil, T.notices())
  T.mark() T.need("askAll", "=job")() local k, v = T.sent("may_ask") T.ok("it asks about flying for the air service", k == 1 and v.id == "air-service.order" and v.what == "Flying for the air service" and v.need.grade == 2, vh.json.encode(v or {}))
end)
T.case("one job at a time: an order is told, and none begins beside another job", function()
  stage() luck(0) local f = T.need("FIELDS").plane[1] start(f.x, f.y) T.need("O").look()
  T.emit("job_on", {from = "courier", id = "parcel", on = true}) T.wait(100)
  T.mark() T.press("Freight flight") T.ok("a parcel of Courier jobs is on: no order, and it says so", job() == nil and T.told("First finish the job you are doing"), T.notices())
  T.emit("job_on", {from = "courier", id = "parcel", on = false}) T.wait(100)
  local j = begin("Freight flight") local k, v = T.sent("job_on") T.ok("the parcel is delivered: an order, and the others hear of it at once", j ~= nil and k == 1 and v.from == "air-service" and v.id == "order" and v.on == true, T.notices())
  T.mark() T.emit("player_spawned", {}) T.wait(1300) k, v = T.sent("job_on") T.ok("a load ends the order: nothing is said that is not so", job() == nil and (k == 0 or v.on == false), k)
  begin("Freight flight") T.wait(100) T.mark() T.press("Give the order back") T.wait(1300) k, v = T.sent("job_on") T.ok("given back: told within a second, once", job() == nil and k == 1 and v.on == false, k)
end)
T.case("a storm: nobody is sent up, and an order that runs is called off and paid for its part", function()
  stage() luck(0) local f = T.need("FIELDS").plane[1] start(f.x, f.y) T.toggle("No orders in a storm", true)
  T.later(function() T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") end)
  local function storm(state) T.emit("storm_state", {state = state, name = "storm", level = 2}) T.wait(100) end
  storm("on") T.mark() T.press("Freight flight") T.ok("no order, and it says why", job() == nil and T.told("No take-off in a storm"), T.notices())
  T.toggle("No orders in a storm", false) local j = begin("Freight flight") T.ok("switched off: the storm is your own business", j ~= nil, T.notices())
  tick(3) T.ok("and the order goes on", job() ~= nil) T.need("off")()
  T.toggle("No orders in a storm", true) storm("over") j = begin("Freight flight") T.ok("the storm is over: an order", j ~= nil, T.notices()) if not j then return end
  T.mark() storm("warning") T.wait(2200) T.ok("a storm is coming: said, and the order goes on", job() ~= nil and T.told("a storm is coming"), T.notices())
  local done, before, pay, legs = T.need("book").done, T.purse(), j.pay, #j.legs
  T.mark() storm("on") tick() T.wait(100) local k, v = T.sent("job_over")
  T.ok("the storm breaks: called off, a quarter for the first leg", job() == nil and T.told("the order is called off") and T.purse() - before == math.max(1, math.floor(pay * 0.25)), (T.purse() - before) .. " of " .. pay .. ", " .. legs .. " legs")
  T.ok("told as a job that did not go wrong, and not counted as flown", k == 1 and v.good == true and v.pay == T.purse() - before and T.need("book").done == done, k)
  T.ok("the machine is left alone", T.called("ENTITY::SET_ENTITY_HEALTH") == 0 and T.called("VEHICLE::SET_VEHICLE_ENGINE_HEALTH") == 0 and T.called("VEHICLE::SET_VEHICLE_ENGINE_ON") == 0, T.effects())
end)
T.case("without Storm season the weather of the game counts, by its name", function()
  stage() luck(0) local f = T.need("FIELDS").plane[1] start(f.x, f.y) T.toggle("No orders in a storm", true)
  local name, asked = "Thunderstorm", 0
  T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") T.set("seenAt", -1e9, "=sky") T.later(function() T.set("seen", nil, "=sky") T.set("seenAt", -1e9, "=sky") end)
  T.fakeVh("weather", function() return nil end) T.fake("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME", function() asked = asked + 1 return 7 end) T.fakeVh("weather_name", function() return name end)
  T.mark() T.press("Freight flight") T.ok("a thunderstorm: no order", job() == nil and T.told("No take-off in a storm"), T.notices())
  for _ = 1, 20 do T.need("K").storm() end T.ok("the game is asked once in five seconds, not at every look", asked == 1, asked)
  name = "Scattered clouds" T.set("seenAt", -1e9, "=sky") local j = begin("Freight flight") T.ok("clouds: an order", j ~= nil, T.notices())
  name = "Hurricane" T.set("seenAt", -1e9, "=sky") T.emit("storm_state", {state = "over", name = "storm", level = 0}) T.wait(100)
  tick() T.ok("Storm season has said that it is over: its word counts for an hour", job() ~= nil, T.notices())
  T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky")
end)
T.case("what stops an order", function()
  stage() luck(0) local f = T.need("FIELDS").plane[1] start(f.x, f.y) w.seat = false T.mark() T.press("Freight flight") T.ok("on foot", job() == nil and T.told("Get into a helicopter or a plane first"), T.notices()) w.seat = true
  w.stars = 1 T.mark() T.press("Freight flight") T.ok("with the police after you: it says so", job() == nil and T.told("Not while the police are after you"), T.notices()) w.stars = 0
  w.mission = true T.mark() T.press("Freight flight") T.ok("in a mission: it says so", job() == nil and T.told("Not during a mission"), T.notices()) w.mission = nil
  T.emit("licence", {kinds = {pilot = "none"}, points = 0}) T.wait(100) T.mark() T.press("Freight flight") T.ok("without a pilot licence", job() == nil and T.told("no licence for this"), T.notices()) T.emit("licence", {kinds = {pilot = "valid"}, points = 0}) T.wait(100)
  local j = begin("Freight flight") T.ok("with one", j ~= nil, T.notices()) w.seat = false tick() local _, line = T.task("air") T.ok("you got out: back within a minute", job() ~= nil and line.left == "Back to the machine", line and line.left)
  j.out = j.out - 61000 T.mark() tick() T.wait(100) local n, ev = T.sent("job_over") T.ok("not back: it is off", job() == nil and n == 1 and not ev.good and T.purse() == 1000, T.notices()) w.seat = true
  begin("Freight flight") w.gone = true T.mark() tick() T.ok("the machine is lost", job() == nil and T.told("the machine is gone"), T.notices()) w.gone = nil
  begin("Freight flight") w.mission = true T.mark() tick() T.ok("a mission begins", job() == nil and T.told("something else to do"), T.notices()) T.wait(100) n, ev = T.sent("job_over") T.ok("and it is not counted against you: told as nobody's fault", n == 1 and ev.why == "cut short", ev and ev.why) w.mission = nil
  begin("Freight flight") w.gone = true T.mark() tick() T.wait(100) n, ev = T.sent("job_over") T.ok("the game took the machine away: nobody's fault", n == 1 and ev.why == "cut short", ev and ev.why) w.gone = nil
  begin("Freight flight") T.mark() T.need("lost")(nil, "load") T.wait(100) T.ok("a load: nothing of the world before is told", job() == nil and T.sent("job_over") == 0, T.sent("job_over"))
  begin("Freight flight") T.mark() T.press("Give the order back") T.ok("given back: no money, no harm", job() == nil and T.need("book").done == 0, T.notices())
  begin("Freight flight") T.emit("player_spawned", {}) T.wait(100) T.ok("back in the world: no old order", job() == nil and T.task("air") == nil, T.says("Now"))
end)

T.case("guests on board, in testing", function()
  stage() luck(0) T.toggle("Guests on board", true) local s = T.need("FIELDS").sight[20] start(s.x + 1200, s.y) local plain = 0
  local j = begin("Sightseeing flight") if not T.ok("taken", j ~= nil, T.notices()) then return end tick() T.ok("two people walk to the machine", #w.placed == 2 and T.called(ENTER) == 2, #w.placed .. " people")
  local _, line = T.task("air") T.ok("you wait", line.left == "Your guests are getting in" and j.i == 1, line.left) w.aboard = true tick() _, line = T.task("air") T.ok("both sit: off you go", line.left == j.legs[1].name, line.left)
  T.mark() over(leg()) T.ok("they take pictures", T.told("your guests take pictures"), T.notices()) over(leg()) over(leg()) stand(leg()) T.ok("landed: they get out", T.called("TASK::TASK_LEAVE_ANY_VEHICLE") == 2 and job() == nil, T.effects())
  w.aboard = false start(s.x + 1200, s.y) begin("Sightseeing flight") tick() w.aboard = true tick() over(leg()) T.mark() T.press("Give the order back") T.ok("given back 80 m up: nobody jumps out", T.called("TASK::TASK_LEAVE_ANY_VEHICLE") == 0 and #T.need("guests") == 0, T.effects())
  w.aboard = false start(s.x + 1200, s.y) begin("Sightseeing flight") tick() for _, g in ipairs(T.need("guests")) do g.since = g.since - 16000 end tick() _, line = T.task("air") T.ok("nobody gets in: you fly without them", #T.need("guests") == 0 and line.left == leg().name, line.left)
end)

T.case("a machine of the company, the log and Work", function()
  stage() local f = T.need("FIELDS").heli[1] w.seat = false start(f.x + 2000, f.y + 2000) local spawned
  T.fakeVh("spawn_vehicle", function(key, p) spawned = p return car end)
  local far = T.need("J").near(T.need("FIELDS").heli, {x = w.x, y = w.y}, 0, 700)[1] == nil and T.need("J").near(T.need("FIELDS").plane, {x = w.x, y = w.y}, 0, 700)[1] == nil
  T.mark() T.press("Put a helicopter here") T.wait(100) T.ok("only at a landing pad or an airfield", not far or spawned == nil and T.told("go to a landing pad"), T.notices())
  start(f.x + 20, f.y) T.mark() T.press("Put a helicopter here") T.wait(200) T.ok("14 m in front of you", spawned ~= nil and math.abs(math.sqrt((spawned.x - w.x) ^ 2 + (spawned.y - w.y) ^ 2) - 14) < .5 and T.told("stands in front of you"), T.notices())
  T.mark() T.press("Put a helicopter here") T.wait(100) T.ok("one is enough", T.told("here already"), T.notices())
  local F, S = T.need("F"), T.need("S") local wide, asked = F.wide, {} T.later(function() F.wide = wide end)
  F.wide = function(p, m) asked[#asked + 1] = m return #asked > 1, "a vehicle" end T.set("machine", nil) spawned = nil T.mark() T.press("Put a helicopter here") T.wait(200)
  T.ok("something stands there: on your other side, and it says where", spawned ~= nil and T.told("to your right") and asked[1] == 9, T.notices())
  F.wide = function() return false, "a vehicle" end T.set("machine", nil) spawned = nil T.mark() T.press("Put a plane here") T.press("Put a helicopter here") T.wait(200) T.ok("no room at all: none is made, and what to do", spawned == nil and T.told("no room here for a machine"), T.notices()) F.wide = wide
  local where = {x = w.x, y = w.y + 14, z = w.z} local pos = S.pos T.later(function() S.pos = pos end) T.wait(60) T.fakeVh("nearby_vehicles", function() return {car} end) S.pos = function(e) if e == car then return where end return pos(e) end
  T.ok("free.lua: 8 m from a car is too near for a machine, 20 m is not", F.wide({x = w.x + 8, y = where.y, z = w.z}, 9) == false and F.wide({x = w.x + 20, y = where.y, z = w.z}, 9) == true, "") S.pos = pos T.wait(60) T.fakeVh("nearby_vehicles", function() return {} end)
  T.set("machine", {car = car, at = where}) T.emit("player_spawned", {}) T.wait(100) T.ok("after a load it is given back", T.get("machine") == nil and w.let[id(car)] == true, "") T.set("machine", {car = car, at = where}) w.seat = true luck(0)
  local g = T.need("FIELDS").plane[1] start(g.x, g.y) local a = begin("Freight flight").pay T.need("off")() T.set("machine", nil) local b = begin("Freight flight").pay T.near("it costs a fifth", a / b, .8, .01) T.need("off")()
  T.mark() T.emit("job_ask", {}) T.wait(100) local n, ev = T.sent("job_offer") T.ok("three offers", n == 3 and ev.ok and #ev.ranks == 5, n .. " offers")
  T.emit("job_take", {from = "air-service", id = "freight"}) T.wait(100) T.ok("taken there", job() ~= nil and job().kind == "freight", T.says("Now")) T.need("off")()
  local book = T.need("book") book.minutes, book.flights, book.done, book.last = 90, 1, 1, {{title = "Freight flight", stars = 5, pay = 200}} T.mark() T.emit("docs_ask", {}) T.wait(100) n, ev = T.sent("docs")
  T.ok("the flight log lies with your documents", n == 1 and ev.list[1].group == "Work" and ev.list[1].items[1].right == "1.5 h", ev and ev.list[1] and ev.list[1].sub)
end)
