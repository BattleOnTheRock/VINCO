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
  stage() local f = T.need("FIELDS") T.ok("12 airfields, 58 landing pads, 132 sights", #f.plane == 12 and #f.heli == 58 and #f.sight == 132, #f.plane .. ", " .. #f.heli .. ", " .. #f.sight)
  T.ok("hospitals with a landing pad", #T.need("PADS") >= 4, #T.need("PADS") .. " pads")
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
  local l = leg() local off_ = math.sqrt((l.spot.x - l.x) ^ 2 + (l.spot.y - l.y) ^ 2) T.ok("somewhere within the circle, the place is not told", off_ >= 100 and off_ < 450 and not T.told("spot"), string.format("%.0f m from the middle", off_))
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

T.case("what stops an order", function()
  stage() luck(0) local f = T.need("FIELDS").plane[1] start(f.x, f.y) w.seat = false T.mark() T.press("Freight flight") T.ok("on foot", job() == nil and T.told("Get into a helicopter or a plane first"), T.notices()) w.seat = true
  w.stars = 1 T.mark() T.press("Freight flight") T.ok("with the police after you", job() == nil and T.told("Not now"), T.notices()) w.stars = 0
  T.emit("licence", {kinds = {pilot = "none"}, points = 0}) T.wait(100) T.mark() T.press("Freight flight") T.ok("without a pilot licence", job() == nil and T.told("no licence for this"), T.notices()) T.emit("licence", {kinds = {pilot = "valid"}, points = 0}) T.wait(100)
  local j = begin("Freight flight") T.ok("with one", j ~= nil, T.notices()) w.seat = false tick() local _, line = T.task("air") T.ok("you got out: back within a minute", job() ~= nil and line.left == "Back to the machine", line and line.left)
  j.out = j.out - 61000 T.mark() tick() T.wait(100) local n, ev = T.sent("job_over") T.ok("not back: it is off", job() == nil and n == 1 and not ev.good and T.purse() == 1000, T.notices()) w.seat = true
  begin("Freight flight") w.gone = true T.mark() tick() T.ok("the machine is lost", job() == nil and T.told("the machine is gone"), T.notices()) w.gone = nil
  begin("Freight flight") w.mission = true T.mark() tick() T.ok("a mission begins", job() == nil and T.told("something else to do"), T.notices()) w.mission = nil
  begin("Freight flight") T.mark() T.press("Give the order back") T.ok("given back: no money, no harm", job() == nil and T.need("book").done == 0, T.notices())
  begin("Freight flight") T.emit("player_spawned", {}) T.wait(100) T.ok("back in the world: no old order", job() == nil and T.task("air") == nil, T.says("Now"))
end)

T.case("guests on board, in testing", function()
  stage() luck(0) T.toggle("Guests on board", true) local s = T.need("FIELDS").sight[20] start(s.x + 1200, s.y) local plain = 0
  local j = begin("Sightseeing flight") if not T.ok("taken", j ~= nil, T.notices()) then return end tick() T.ok("two people walk to the machine", #w.placed == 2 and T.called(ENTER) == 2, #w.placed .. " people")
  local _, line = T.task("air") T.ok("you wait", line.left == "Your guests are getting in" and j.i == 1, line.left) w.aboard = true tick() _, line = T.task("air") T.ok("both sit: off you go", line.left == j.legs[1].name, line.left)
  T.mark() over(leg()) T.ok("they take pictures", T.told("your guests take pictures"), T.notices()) over(leg()) over(leg()) stand(leg()) T.ok("landed: they get out", T.called("TASK::TASK_LEAVE_ANY_VEHICLE") == 2 and job() == nil, T.effects())
  w.aboard = false start(s.x + 1200, s.y) begin("Sightseeing flight") tick() for _, g in ipairs(T.need("guests")) do g.since = g.since - 16000 end tick() _, line = T.task("air") T.ok("nobody gets in: you fly without them", #T.need("guests") == 0 and line.left == leg().name, line.left)
end)

T.case("a machine of the company, the log and Work", function()
  stage() local f = T.need("FIELDS").heli[1] w.seat = false start(f.x + 2000, f.y + 2000) local spawned
  T.fakeVh("spawn_vehicle", function(key, p) spawned = p return car end)
  local far = T.need("J").near(T.need("FIELDS").heli, {x = w.x, y = w.y}, 0, 700)[1] == nil and T.need("J").near(T.need("FIELDS").plane, {x = w.x, y = w.y}, 0, 700)[1] == nil
  T.mark() T.press("Put a helicopter here") T.wait(100) T.ok("only at a landing pad or an airfield", not far or spawned == nil and T.told("go to a landing pad"), T.notices())
  start(f.x + 20, f.y) T.mark() T.press("Put a helicopter here") T.wait(200) T.ok("14 m in front of you", spawned ~= nil and math.abs(math.sqrt((spawned.x - w.x) ^ 2 + (spawned.y - w.y) ^ 2) - 14) < .5 and T.told("stands in front of you"), T.notices())
  T.mark() T.press("Put a helicopter here") T.wait(100) T.ok("one is enough", T.told("here already"), T.notices()) w.seat = true luck(0)
  local g = T.need("FIELDS").plane[1] start(g.x, g.y) local a = begin("Freight flight").pay T.need("off")() T.set("machine", nil) local b = begin("Freight flight").pay T.near("it costs a fifth", a / b, .8, .01) T.need("off")()
  T.mark() T.emit("job_ask", {}) T.wait(100) local n, ev = T.sent("job_offer") T.ok("three offers", n == 3 and ev.ok and #ev.ranks == 5, n .. " offers")
  T.emit("job_take", {from = "air-service", id = "freight"}) T.wait(100) T.ok("taken there", job() ~= nil and job().kind == "freight", T.says("Now")) T.need("off")()
  local book = T.need("book") book.minutes, book.flights, book.done, book.last = 90, 1, 1, {{title = "Freight flight", stars = 5, pay = 200}} T.mark() T.emit("docs_ask", {}) T.wait(100) n, ev = T.sent("docs")
  T.ok("the flight log lies with your documents", n == 1 and ev.list[1].group == "Work" and ev.list[1].items[1].right == "1.5 h", ev and ev.list[1] and ev.list[1].sub)
end)
