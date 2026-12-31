-- Test of Harbour jobs (docs/mod-tests.md): one order of each kind with a position that is set instead of sailed, the search for water,
-- the handover at the jetty, the grade, the coast guard, the ranks. The boat is a real car of which the test says that it is a boat.
local ENTER, INTO, ANCHOR = "TASK::TASK_ENTER_VEHICLE", "PED::SET_PED_INTO_VEHICLE", "VEHICLE::SET_BOAT_ANCHOR"
local w, car
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function job() return T.get("job") end
local function tick(k) for _ = 1, k or 1 do T.need("step")() end end
local function at(x, y, v) w.x, w.y, w.v = x, y, v or 0 end
local function stage(done)
  w = {x = 0, y = 0, v = 0, stars = 0, hour = 10, body = 1.0, seats = 3, seat = true, sits = {}, placed = {}, let = {}, gone = {}, cars = 0, wet = true}
  local real = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  local spawnPed, spawnCar, delete = vh.spawn_ped, vh.spawn_vehicle, vh.delete
  local was = {T.need("done"), T.need("best")} T.set("done", done or 0) T.set("best", 0) T.later(function() T.set("done", was[1]) T.set("best", was[2]) vh.store.set("done", was[1]) vh.store.set("best", was[2]) end)
  T.later(function() T.need("off")() T.set("lent", nil) T.set("lending", false) end)
  car = spawnCar(vh.find_model("sultan"), {x = real.x + 8, y = real.y + 4, z = real.z + .5}, 0)
  local mine = car T.later(function() if mine then delete(mine) end car = nil end)
  T.fakeVh("mission", function() return w.mission == true end) T.fakeVh("units", function() return "metric" end) T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("road_near", function(p) return w.land and {x = p.x, y = p.y, z = 5} or {x = p.x + 5000, y = p.y, z = 5}, 90 end)
  T.fakeVh("nearby_vehicles", function() return w.traffic or {} end)
  T.fakeVh("spawn_vehicle", function(_, p) w.cars = w.cars + 1 if w.refuse then return nil end w.boat = p return car end)
  T.fakeVh("spawn_ped", function(m, p, h) local e = spawnPed(m, {x = real.x - 6, y = real.y + 3 * (#w.placed + 1), z = real.z + .5}, h) w.placed[#w.placed + 1] = {e = e, x = p.x, y = p.y} T.later(function() if e then delete(e) end end) return e end)
  T.fakeVh("release", function(e) w.let[id(e)] = true return true end) T.fakeVh("delete", function(e) w.gone[id(e)] = (w.gone[id(e)] or 0) + 1 return true end)
  T.fakeVh("marker_add_for", function() return vh.marker_add({x = 0, y = 0, z = 0}, "objective") end)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e)
    for _, q in ipairs(w.placed) do if q.e == e and not w.sits[id(e)] then return {x = q.x, y = q.y, z = 0} end end
    if e == car and w.boat and not w.seat then return {x = w.boat.x, y = w.boat.y, z = 0} end
    if e == w.other then return w.at end
    return {x = w.x, y = w.y, z = 0}
  end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and not (w.sunk and e == car) end) T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead == id(e) end)
  T.fake("ENTITY::IS_ENTITY_IN_WATER", function() if type(w.wet) == "function" then return w.wet() end return w.wet end) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", true) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.v end)
  T.fake("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", nil)
  T.fake("VEHICLE::IS_THIS_MODEL_A_BOAT", function() return w.isCar ~= true end) T.fake("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", function() return w.seats end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return w.body end) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(_, s) return s == -1 and w.seat and me() or nil end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function() return not w.full end) T.fake(ANCHOR, nil)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) if p == me() then return w.seat and car or nil end return w.sits[id(p)] end) T.fake("PED::IS_PED_SWIMMING", function() return type(w.wet) ~= "function" and w.wet end) T.fake("PED::SET_PED_MAX_TIME_IN_WATER", nil)
  T.fake(INTO, function(p, c) if not w.stuck then w.sits[id(p)] = c end end) T.fake(ENTER, function(p, c) if not w.slow then w.sits[id(p)] = c end end) T.fake("TASK::TASK_LEAVE_ANY_VEHICLE", function(p) w.sits[id(p)] = nil end)
  for _, k in ipairs({"TASK::TASK_WANDER_STANDARD", "TASK::CLEAR_PED_TASKS"}) do T.fake(k, nil) end
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end) T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.hour end)
  T.toggle("Guests on fishing trips", false) T.toggle("Sell the catch yourself", false) T.purse(1000)
  for _, k in ipairs({"box", "book"}) do local v = vh.store.get(k) vh.store.set(k, nil) T.later(function() vh.store.set(k, v) T.need("F").fetch() end) end T.need("F").fetch()
end
local function luck(v) local was = math.random math.random = function(a, b) if not a then return v end if not b then a, b = 1, a end return a + math.floor(v * (b - a + 1)) end T.later(function() math.random = was end) end
local function begin(title) T.mark() T.press(title) local j = job() if j then vh.cancel(T.need("timer")) end return j end      -- the test looks, not the clock
local function leg() return job().legs[job().i] end
local function moor(l) l = l or leg() at(l.x + 40, l.y, 0) tick() if job() and job().still then job().still = job().still - 16000 tick() end end
local function text() local _, line = T.task("harbour") return line and line.left, line end
local function home() local q = T.need("SEA")[1] return q end

T.case("real quays", function()
  stage() local q = T.need("QUAYS") T.ok("26 marinas and ramps, 14 stations", #q.boat == 26 and #q.guard == 14, #q.boat .. ", " .. #q.guard)
  local high = 0 for _, s in ipairs(T.need("SEA")) do if s.z > 6 then high = high + 1 end end T.ok("the ramps at a lake up in the country are left out", high == 0 and #T.need("SEA") >= 15 and #T.need("SEA") < 31, #T.need("SEA") .. " at the sea")
end)

T.case("goods from jetty to jetty", function()
  stage() luck(0) local q = home() at(q.x + 500, q.y)
  local j = begin("Goods by boat") if not T.ok("taken", j ~= nil, T.notices()) then return end
  T.ok("two real jetties, 1 km apart and more", #j.legs == 2 and math.sqrt((j.legs[1].x - j.legs[2].x) ^ 2 + (j.legs[1].y - j.legs[2].y) ^ 2) >= 1000 and T.told("load at " .. j.legs[1].name), j.legs[1].name .. " to " .. j.legs[2].name)
  at(leg().x + 40, leg().y, 5) tick() T.ok("sailing past is not enough", job().i == 1 and job().still == nil, "leg " .. job().i) at(leg().x + 40, leg().y, 0) tick() tick() T.ok("stopped: loading takes four seconds", job().i == 1 and text() == "Loading", text())
  T.mark() job().still = job().still - 5000 tick() T.ok("loaded, on to the next", job().i == 2 and T.told("loaded"), T.notices())
  T.mark() local pay = j.pay moor() T.wait(100) T.ok("handed over: five stars, the whole pay", job() == nil and T.purse() == 1000 + pay and T.told("5 of 5 stars"), T.notices())
  local n, ev = T.sent("job_over") T.ok("Work hears of it", n == 1 and ev.good and ev.stars == 5 and ev.pay == pay, ev and ev.stars) n, ev = T.sent("income") T.ok("Economy, too", n == 1 and ev.kind == "wage" and ev.sum == pay, ev and ev.sum) T.ok("counted, no line left", T.need("done") == 1 and T.task("harbour") == nil, T.says("Rank"))
end)

T.case("a boat that has to be brought over", function()
  stage() w.seat = false luck(0) local q = home() at(q.x + 900, q.y)
  local j = begin("Bring a boat over") if not T.ok("taken, without a boat of your own", j ~= nil, T.notices()) then return end q = leg() tick() T.ok("far off nothing is put there yet", w.cars == 0 and job().boat == nil, w.cars .. " boats")
  local looks = 0 w.wet = function() looks = looks + 1 return looks > 2 end at(q.x + 150, q.y) tick() T.mark() T.till(9000, function() return job() and job().boat ~= nil end)
  T.ok("the third place is water, the first two were not", w.cars == 3 and w.gone[id(car)] == 2 and T.told("your boat lies in the water"), w.cars .. " tries") w.wet = true
  local d = math.sqrt((w.boat.x - q.x) ^ 2 + (w.boat.y - q.y) ^ 2) T.ok("near the jetty, at anchor", d <= 110 and T.called(ANCHOR) == 1, string.format("%.0f m", d))
  w.seat = true at(w.boat.x, w.boat.y) tick() T.ok("you steer it: anchor up, the time runs", job().i == 2 and job().car == car and job().due ~= nil and T.last(ANCHOR, 2) == 0, "leg " .. job().i)
  T.mark() moor() T.ok("handed over at the other jetty", job() == nil and T.purse() > 1000 and w.let[id(car)] == true, T.notices())
  w.wet, w.seat, w.gone = false, false, {} at(q.x + 20, q.y) begin("Bring a boat over") tick() T.mark() T.till(20000, function() return job() == nil end) T.ok("no water anywhere: it gives up after eight tries, and nothing stays", job() == nil and w.gone[id(car)] == 8 and T.told("no boat could be put"), tostring(w.gone[id(car)]) .. " taken away") do T.wait(100) local _, ev = T.sent("job_over") T.ok("that was not your fault", ev and ev.why == "cut short", ev and ev.why) end
  w.wet, w.refuse = true, true begin("Bring a boat over") tick() T.wait(300) T.ok("spawning is off: it says where the switch is", job() == nil and T.told("experimental spawning"), T.notices())
end)

T.case("a free place in the water", function()
  stage() local clear = T.need("clear") T.fakeVh("nearby_vehicles", function() return {car} end) w.boat, w.seat = {x = 100, y = 0}, false
  T.ok("another boat 5 m off: not there", not clear({x = 105, y = 0}, 9)) T.ok("12 m off: fine", clear({x = 112, y = 0}, 9)) local dry = T.need("dry") T.ok("a road near: no water", (function() w.land = true return dry({x = 0, y = 0, z = 0}, 14) end)()) w.land = false T.ok("no road: it may be", not dry({x = 0, y = 0, z = 0}, 14))
end)

T.case("the measured water comes first", function()
  stage() w.seat = false local WATER, SEA, find = T.need("WATER"), T.need("SEA"), T.need("findWater")
  local known, other = nil, 0
  for _, q in ipairs(SEA) do if WATER[q.name] then known = known or q other = other + 1 end end
  if not T.ok("jetties with measured water", known ~= nil and other >= 20, other) then return end
  T.fakeVh("wait", function() end)
  local boat, at = find(known, {"dinghy"}, function() return true end)
  T.ok("one boat, at the measured place", boat ~= nil and w.cars == 1 and at.x == WATER[known.name].x and at.y == WATER[known.name].y, w.cars)
  w.cars, w.wet = 0, function() return w.cars >= 2 end
  boat, at = find(known, {"dinghy"}, function() return true end)
  T.ok("dry there: it goes on round about", boat ~= nil and w.cars == 2 and at.x ~= WATER[known.name].x, w.cars)
  w.cars, w.wet = 0, true
  boat, at = find({x = 0, y = 0, name = "the open sea"}, {"dinghy"}, function() return true end)
  T.ok("a place that nobody measured: as before", boat ~= nil and w.cars == 1 and math.abs(math.sqrt(at.x ^ 2 + at.y ^ 2) - 18) < 1, at and at.x)
end)

T.case("somebody in the water", function()
  stage(8) luck(.4) at(3000, 0) local j = begin("Somebody in the water") if not T.ok("taken", j ~= nil, T.notices()) then return end tick() T.till(5000, function() return job() and job().swimmer ~= nil end)
  T.ok("somebody swims 150 to 260 m off", #w.placed == 1 and (function() local d = math.sqrt((w.placed[1].x - 3000) ^ 2 + w.placed[1].y ^ 2) return d >= 150 and d <= 260 end)() and T.told("somebody is in the water"), T.notices()) if not job() or not job().swimmer then return end
  local s, who = w.placed[1], w.placed[1].e at(s.x + 8, s.y, 9) tick() T.ok("too fast: no hand reaches them", job().prompt == nil and text() ~= "Pull them out", text()) at(s.x + 8, s.y, 1) tick() T.ok("close and slow", job().prompt ~= nil and text() == "Pull them out", text())
  T.need("pullOut")() T.wait(1400) T.ok("they sit in your boat", job().i == 2 and w.sits[id(who)] == car and not w.gone[id(who)], "leg " .. job().i)
  T.mark() moor() T.wait(100) T.ok("ashore: they get out", job() == nil and w.sits[id(who)] == nil and w.let[id(who)] == true and T.purse() > 1000, T.notices()) local n, ev = T.sent("deed") T.ok("the city hears of it", n == 1 and ev.what == "rescue" and T.sent("news") == 1, ev and ev.what)
  at(3000, 0) w.full = true begin("Somebody in the water") tick() T.till(5000, function() return job() and job().swimmer ~= nil end) who = w.placed[2].e at(w.placed[2].x, w.placed[2].y, 0) tick() T.need("pullOut")() T.wait(1400) T.ok("no seat is free: below deck, the order goes on", job() ~= nil and job().i == 2 and job().swimmer == nil and w.gone[id(who)] == 1, "leg " .. (job() and job().i or 0)) w.full = false T.need("off")()
  begin("Somebody in the water") tick() T.till(5000, function() return job() and job().swimmer ~= nil end) w.dead = id(w.placed[3].e) T.mark() tick() T.ok("too late for them", job() == nil and T.told("too late"), T.notices()) w.dead = nil
  T.set("done", 0) T.mark() T.press("Somebody in the water") T.ok("rank 2 first", job() == nil and T.told("Rescues need rank 2"), T.notices())
end)

T.case("a fishing trip", function()
  stage() luck(.5) local q = home() at(q.x + 50, q.y) local j = begin("Fishing trip") if not T.ok("taken", j ~= nil and #j.legs == 4, T.notices()) then return end tick() local left, line = text() T.ok("too near the jetty", left == "Sail on" and line.right == "250 m", left .. " " .. tostring(line.right))
  local sea = T.need("SEA") T.set("SEA", {q}) T.later(function() T.set("SEA", sea) end) local function spot(x) at(q.x + x, q.y, 0) tick() end
  spot(1000) T.ok("a good spot: hold still", text() == "Fishing", text()) at(q.x + 1000, q.y, 6) tick() T.ok("moving: no fish", text() == "Stop here to fish", text()) spot(1000) job().still = job().still - 16000 T.mark() tick() T.ok("5 + 7.5 + 10 for 1 km out: 22 kg", job().kg == 22 and T.told("22 kg"), T.notices())
  spot(1100) T.ok("the next one is 200 m further", text() == "Sail on" and job().i == 2, text()) spot(1300) job().still = job().still - 16000 tick() spot(1600) job().still = job().still - 16000 tick() T.ok("three spots, then home", job().i == 4 and job().kg > 66, job().kg .. " kg")
  local kg = job().kg T.mark() moor() T.near("$90 and $5 for each kilogram", T.purse() - 1000, 90 + kg * 5, 2) T.ok("the best catch is kept", T.says("Best catch") == kg .. " kg", T.says("Best catch"))
end)

T.case("the grade", function()
  stage() local rate = T.need("rating") T.set("job", {knocks = 0, due = 1000, legs = {}, i = 1, kind = "goods", title = "x"}) local j = job()
  for _, v in ipairs({{0, false, 0, 5}, {1, false, 0, 4}, {5, false, 0, 3}, {0, true, 0, 4}, {0, false, 2000, 4}, {5, true, 2000, 1}}) do j.knocks, j.fast = v[1], v[2] local r = rate(v[3]) T.ok(string.format("%d knocks%s%s: %d stars", v[1], v[2] and ", too fast" or "", v[3] > 0 and ", late" or "", v[4]), r == v[4], r .. " stars") end
  T.set("job", nil) luck(0) local q = home() at(q.x + 500, q.y) j = begin("Goods by boat") tick() w.body = .9 T.mark() tick() T.ok("a knock is noticed", j.knocks == 1 and T.told("that was a knock"), T.notices()) at(leg().x + 60, leg().y, 20) T.mark() tick() T.ok("20 m/s at the jetty", j.fast and T.told("slow down"), T.notices())
  moor() j.due = 0 local pay = j.pay T.mark() moor() T.ok("late, too: two stars, a quarter less and more", job() == nil and T.told("2 of 5 stars") and T.purse() - 1000 < pay * .65, "$" .. T.purse() - 1000 .. " of $" .. pay)
end)

T.case("night, the coast guard and the ranks", function()
  stage(8) luck(0) local why = T.need("whyNot") local q = home() at(q.x + 500, q.y) for _, v in ipairs({{0, 1}, {8, 2}, {20, 3}, {40, 4}, {70, 5}}) do T.set("done", v[1]) T.ok(v[1] .. " jobs: rank " .. v[2], T.need("J").rank() == v[2], T.says("Rank")) end
  T.set("done", 8) w.hour = 23 T.ok("no night deliveries before rank 3", why("goods") == "Deliveries at night need rank 3", tostring(why("goods"))) T.set("done", 20) T.ok("rank 3: yes", why("goods") == nil, tostring(why("goods"))) w.seats = 8 T.ok("no large boat before rank 4", why("goods") == "A large boat needs rank 4", tostring(why("goods"))) T.set("done", 40) T.ok("rank 4: yes", why("goods") == nil, tostring(why("goods"))) w.seats = 3
  T.set("done", 20) local j = begin("Goods by boat") T.ok("at night: no papers", j and j.night and j.title == "Night delivery" and T.told("stay 300 m away"), T.notices()) moor() local guard = T.need("QUAYS").guard[1] at(guard.x + 200, guard.y, 10) T.mark() tick() T.ok("200 m from the coast guard", j.seen and T.told("the coast guard has seen you"), T.notices())
  at(leg().x, leg().y, 0) j.due = vh.ticks() + 60000 moor() T.near("they keep half, no stars, no police", T.purse() - 1000, j.pay / 2, 2) T.ok("really no police", T.called("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL") == 0)
  local night = T.need("weight")(false, "goods") w.hour = 10 local day = T.need("weight")(false, "goods") T.near("half as much again at night", night / day, 1.5, .01) T.near("a large boat 40 % more", T.need("weight")(true, "goods") / day, 1.4, .01) T.set("done", 70) at(q.x + 500, q.y) j = begin("Goods by boat") T.ok("rank 5: three jetties", j and #j.legs == 3 and j.legs[3].name ~= j.legs[1].name, j and #j.legs)
end)

T.case("your register: with a crime in it no order, but somebody in the water is never refused for it", function()
  stage() luck(0) local q = home() at(q.x + 500, q.y) T.later(function() T.set("answers", {}, "=job") end)
  local WHY = "A conviction for robbery stands in your register. A lawyer can have it cleared"
  T.ok("without an answer everything is allowed", T.need("barred")() == nil)
  T.emit("may", {id = "harbour.order", ok = false, why = "A conviction for robbery stands in your register", help = "A lawyer can have it cleared"}) T.wait(100)
  T.mark() T.press("Goods by boat") T.ok("the register says no: no goods, with the reason and what helps", job() == nil and T.told("Harbour: " .. WHY), T.notices())
  T.ok("no fishing trip either", T.need("whyNot")("fishing") == WHY, tostring(T.need("whyNot")("fishing")))
  T.ok("somebody in the water is not asked about", T.need("whyNot")("rescue") ~= WHY, tostring(T.need("whyNot")("rescue")))
  T.toggle("Your register counts", false) T.ok("switched off: as on any day", T.need("whyNot")("goods") == nil, tostring(T.need("whyNot")("goods"))) T.toggle("Your register counts", true)
  T.emit("may", {id = "harbour.order", ok = true}) T.wait(100) T.ok("the register is clean again: an order", begin("Goods by boat") ~= nil, T.notices())
  T.mark() T.need("askAll", "=job")() local k, v = T.sent("may_ask") T.ok("it asks about working for the harbour", k == 1 and v.id == "harbour.order" and v.what == "Working for the harbour" and v.need.grade == 2, vh.json.encode(v or {}))
end)
T.case("one job at a time: an order is told, and none begins beside another job", function()
  stage() luck(0) local q = home() at(q.x + 500, q.y) T.need("O").look()
  T.emit("job_on", {from = "train-driver", id = "run", on = true}) T.wait(100)
  T.mark() T.press("Goods by boat") T.ok("a run of Train driver is on: no order, and it says so", job() == nil and T.told("First finish the job you are doing"), T.notices())
  T.emit("job_on", {from = "train-driver", id = "run", on = false}) T.wait(100)
  local j = begin("Goods by boat") local k, v = T.sent("job_on") T.ok("the run is over: an order, and the others hear of it at once", j ~= nil and k == 1 and v.from == "harbour" and v.id == "order" and v.on == true, T.notices())
  T.mark() T.need("off")() T.wait(1300) k, v = T.sent("job_on") T.ok("the order is over: told within a second, once", job() == nil and k == 1 and v.on == false, k)
end)
T.case("a storm: nobody is sent out, and an order that runs is called off and paid for its part", function()
  stage() luck(0) local q = home() at(q.x + 500, q.y) T.toggle("No orders in a storm", true)
  T.later(function() T.set("said", nil, "=sky") T.set("saidAt", -1e9, "=sky") end)
  local function storm(state) T.emit("storm_state", {state = state, name = "storm", level = 2}) T.wait(100) end
  storm("on") T.mark() T.press("Goods by boat") T.ok("no order, and it says why", job() == nil and T.told("Nobody puts to sea in a storm"), T.notices())
  w.seat = false T.mark() T.press("Put a boat into the water here") T.ok("nor a boat of the company", T.get("lent") == nil and T.told("no boat into the water in a storm"), T.notices()) w.seat = true
  T.toggle("No orders in a storm", false) local j = begin("Goods by boat") T.ok("switched off: the storm is your own business", j ~= nil, T.notices())
  tick(3) T.ok("and the order goes on", job() ~= nil) T.need("off")()
  T.toggle("No orders in a storm", true) storm("over") j = begin("Goods by boat") T.ok("the storm is over: an order", j ~= nil, T.notices()) if not j then return end
  T.mark() storm("warning") T.wait(2200) T.ok("a storm is coming: said, and the order goes on", job() ~= nil and T.told("a storm is coming"), T.notices())
  local done, before, pay = T.need("done"), T.purse(), j.pay
  T.mark() storm("on") tick() T.wait(100) local k, v = T.sent("job_over")
  T.ok("the storm breaks: called off, a quarter for the first leg", job() == nil and T.told("the order is called off") and T.purse() - before == math.max(1, math.floor(pay * 0.25)), (T.purse() - before) .. " of " .. pay)
  T.ok("told as a job that did not go wrong, and not counted as done", k == 1 and v.good == true and v.pay == T.purse() - before and T.need("done") == done, k)
  T.ok("the boat is left alone", T.called("ENTITY::SET_ENTITY_HEALTH") == 0 and T.called("VEHICLE::SET_VEHICLE_ENGINE_HEALTH") == 0 and T.called("VEHICLE::SET_BOAT_ANCHOR") == 0, T.effects())
end)
T.case("what stops an order", function()
  stage() luck(0) local q = home() at(q.x + 500, q.y) w.seat = false T.mark() T.press("Goods by boat") T.ok("on foot", job() == nil and T.told("Get to the wheel of a boat first"), T.notices()) w.seat, w.isCar = true, true T.mark() T.press("Goods by boat") T.ok("in a car", job() == nil and T.told("Get to the wheel of a boat first"), T.notices()) w.isCar = nil
  T.emit("licence", {kinds = {boat = "suspended"}, points = 0}) T.wait(100) T.mark() T.press("Goods by boat") T.ok("the boat licence is suspended", job() == nil and T.told("suspended"), T.notices()) T.emit("licence", {kinds = {boat = "valid"}, points = 0}) T.wait(100)
  w.stars = 1 T.mark() T.press("Goods by boat") T.ok("with the police after you: it says so", job() == nil and T.told("Not while the police are after you"), T.notices()) w.stars = 0
  w.mission = true T.mark() T.press("Goods by boat") T.ok("in a mission: it says so", job() == nil and T.told("Not during a mission"), T.notices())
  w.seat = false T.mark() T.press("Put a boat into the water here") T.ok("nor a boat of the company, with the reason", T.get("lent") == nil and T.told("not during a mission"), T.notices()) w.seat, w.mission = true, nil
  local j = begin("Goods by boat") w.seat = false tick() T.ok("you left the wheel: a minute and a half to come back", job() ~= nil and text() == "Back to the boat", text()) j.out = j.out - 91000 T.mark() tick() T.wait(100) local n, ev = T.sent("job_over") T.ok("not back: it is off", job() == nil and n == 1 and not ev.good and T.purse() == 1000, T.notices()) w.seat = true
  begin("Goods by boat") w.sunk = true T.mark() tick() T.ok("the boat is lost", job() == nil and T.told("the boat is gone"), T.notices()) w.sunk = nil begin("Goods by boat") w.mission = true T.mark() tick() T.ok("a mission begins", job() == nil and T.told("something else to do"), T.notices()) w.mission = nil
  begin("Goods by boat") T.emit("player_spawned", {}) T.wait(100) T.ok("back in the world: no old order", job() == nil and T.task("harbour") == nil, T.says("Now"))
  T.mark() T.emit("job_ask", {}) T.wait(100) n, ev = T.sent("job_offer") T.ok("three offers for Work", n == 3 and ev.ok and #ev.ranks == 5, n .. " offers") T.emit("job_take", {from = "harbour", id = "goods"}) T.wait(100) T.ok("taken there", job() ~= nil and job().kind == "goods", T.says("Now"))
end)

T.case("how an order ends: what is nobody's fault costs nothing", function()
  stage(8) luck(0) local q = home() at(q.x + 500, q.y)
  local function over() T.wait(100) local n, ev = T.sent("job_over") return n, ev or {} end
  begin("Goods by boat") w.sunk = true T.mark() tick() local n, ev = over() T.ok("the game took the boat away: told once, nobody's fault", job() == nil and n == 1 and ev.good == false and ev.why == "cut short", ev.why) w.sunk = nil
  begin("Goods by boat") w.dead = id(car) T.mark() tick() n, ev = over() T.ok("wrecked: that one counts", job() == nil and n == 1 and ev.why == nil and T.told("the boat is wrecked"), T.notices()) w.dead = nil
  begin("Goods by boat") w.dead = id(me()) T.mark() tick() n, ev = over() T.ok("you are down: said, and nobody's fault", job() == nil and n == 1 and ev.why == "cut short" and T.told("you are down"), T.notices()) w.dead = nil
  begin("Goods by boat") w.mission = true T.mark() tick() n, ev = over() T.ok("a mission: nobody's fault", n == 1 and ev.why == "cut short", ev.why) w.mission = nil
  begin("Goods by boat") T.mark() T.press("Give the order back") n, ev = over() T.ok("given back: yours", n == 1 and ev.why == nil and ev.good == false, ev.why)
  begin("Goods by boat") T.mark() T.need("lost")(nil, "load", true) n = over() T.ok("a load: nothing of the world before is told", job() == nil and n == 0, n)
  w.seat = false begin("Bring a boat over") job().since = job().since - 901000 T.mark() tick() n, ev = over() T.ok("the ferry you never came for does not stay open", job() == nil and n == 1 and ev.why == "never came" and T.told("you never came"), T.notices()) w.seat = true
  for _, k in ipairs({{"the sea took them", nil, "cut short"}, {"you did", true, nil}}) do
    at(3000, 0) begin("Somebody in the water") tick() T.till(5000, function() return job() and job().swimmer ~= nil end) local who = job() and job().swimmer if not T.ok("somebody swims", who ~= nil) then return end
    T.fake("PED::GET_PED_SOURCE_OF_DEATH", function() return k[2] and me() or 0 end) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
    w.dead = id(who) T.mark() tick() n, ev = over() T.ok("dead in the water: " .. k[1], job() == nil and n == 1 and ev.why == k[3], ev.why) w.dead = nil
  end
end)

T.case("a boat of the company", function()
  stage() luck(0) w.seat = false local q = home() at(q.x + 900, q.y + 900) local near = T.need("J").near(T.need("SEA"), {x = w.x, y = w.y}, 0, 200)[1] T.mark() T.press("Put a boat into the water here") T.ok("only at a marina", near ~= nil or T.told("go to a marina"), T.notices())
  at(q.x + 30, q.y) T.mark() T.press("Put a boat into the water here") T.till(4000, function() return T.get("lent") ~= nil end) T.ok("it swims near you", T.get("lent") == car and T.told("your boat lies in the water"), T.notices()) T.mark() T.press("Put a boat into the water here") T.ok("one is enough", T.told("here already"), T.notices())
  w.seat = true local a = begin("Goods by boat").pay T.need("off")() T.set("lent", nil) local b = begin("Goods by boat").pay T.near("it costs a fifth", a / b, .8, .01)
  T.need("off")() w.seat = false T.set("lent", nil) w.let = {} T.press("Put a boat into the water here") T.till(4000, function() return T.get("lent") ~= nil end)
  T.emit("player_spawned", {}) T.wait(100)         -- you died: nothing was loaded, the boat still lies there
  T.ok("back from the hospital: the company's boat is given back, not forgotten", T.get("lent") == nil and w.let[id(car)] == true, tostring(T.get("lent")))
end)

T.case("guests on a fishing trip, in testing", function()
  stage() luck(0) T.toggle("Guests on fishing trips", true) local q = home() at(q.x + 50, q.y) begin("Fishing trip") tick() T.ok("two people get in at the jetty", #w.placed == 2 and T.called(ENTER) == 2, #w.placed .. " people") tick() T.ok("both sit: off you go", text() == "Sail on" and #T.need("guests") == 2, text()) T.need("off")() T.ok("the end: they get out", T.called("TASK::TASK_LEAVE_ANY_VEHICLE") == 2, T.effects())
  w.slow, w.sits = true, {} begin("Fishing trip") tick() T.ok("you wait for them", text() == "Your guests are getting in", text()) for _, g in ipairs(T.need("guests")) do g.since = g.since - 15500 end tick() T.ok("after 15 s they are put onto their seats", T.called(INTO) == 2, T.called(INTO)) tick() T.ok("and you sail", text() == "Sail on", text()) T.need("off")()
  w.stuck, w.sits = true, {} begin("Fishing trip") tick() for _, g in ipairs(T.need("guests")) do g.since = g.since - 21000 end tick() tick() T.ok("that fails, too: you sail alone", #T.need("guests") == 0 and text() == "Sail on", text())
end)

-- ---------------------------------------------------------------- 0.4.0: what was caught, and engine trouble
T.case("species by hour and distance", function()
  stage() local F = T.need("F") local function ids(from) local s = {} for _, f in ipairs(F.bites(from)) do s[f.id] = true end return s end
  local near, far = ids(100), ids(2500) T.ok("near the jetty only the small ones", near.snapper and near.mackerel and not near.tuna and not near.wahoo) T.ok("far out by day", far.wahoo and far.tuna and not far.swordfish and not far.cobia)
  w.hour = 23 far = ids(2500) T.ok("at night others", far.swordfish and far.cobia and not far.wahoo)
  local ok, sum = true, 0 for i = 1, 200 do local kg = 5 + i % 30 local got = F.catch(kg, i * 20, "Test Bay") sum = 0 for _, x in ipairs(got) do sum = sum + x.kg end if sum ~= kg then ok = false end end T.ok("the fish weigh what was caught", ok, sum)
  T.ok("the book has them", T.says("Spanish mackerel"):find("caught, the best") ~= nil, T.says("Spanish mackerel"))
end)
T.case("ice, freshness and prices", function()
  stage() local F, minute, day = T.need("F"), 1000, 5 local S = T.need("S") T.keep(S) S.minute = function() return minute end S.day = function() return day end S.wage = function(v) return v end
  F.load({{id = "tuna", kg = 10}, {id = "snapper", kg = 2}}) T.ok("on ice", T.says("On ice") == "12 kg, freshness 100 %", T.says("On ice"))
  local a = F.worth("North") T.near("the price of the day", a, 90 * F.factor("North", "tuna") + 14 * F.factor("North", "snapper"), 1) T.ok("the same when asked again", F.worth("North") == a)
  local low, high = 9, 0 for i = 1, 300 do local f = F.factor("Place " .. i, "tuna") low, high = math.min(low, f), math.max(high, f) end T.ok("70 to 130 %", low >= .7 and high <= 1.301 and high - low > .5, low .. " " .. high)
  minute = 1170 T.near("three hours: still fresh", F.fresh(), 1, 0) minute = 1540 T.near("nine hours: 70 %", F.fresh(), .7, .001) minute = 9000 T.near("never under 40 %", F.fresh(), .4, 0) minute = 10 T.near("an older save: fresh", F.fresh(), 1, 0)
end)
T.case("a trip that ends early: the catch stays on ice", function()
  stage() T.toggle("Sell the catch yourself", true) luck(.5) local F, q = T.need("F"), home()
  local function trip()
    F.box().fish = {} w.sunk, w.mission, w.seat = nil, nil, true at(q.x + 50, q.y) local j = begin("Fishing trip") if not T.ok("taken", j ~= nil, T.notices()) then return 0 end
    tick() at(q.x + 41000, q.y, 0) tick() job().still = job().still - 16000 tick() return job().kg
  end
  local kg = trip() T.press("Give the order back") T.ok("given back: on ice, and no pay", job() == nil and kg > 0 and F.kg() == kg and T.purse() == 1000, F.kg() .. " kg")
  kg = trip() w.mission = true tick() T.ok("a mission begins: on ice", job() == nil and kg > 0 and F.kg() == kg, F.kg() .. " kg")
  kg = trip() w.sunk = true tick() T.ok("the boat sinks: the catch with it", job() == nil and kg > 0 and F.kg() == 0, F.kg() .. " kg")
  kg = trip() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: it was never caught", job() == nil and kg > 0 and F.kg() == 0, F.kg() .. " kg")
end)
T.case("the buyer at the jetty", function()
  stage() T.toggle("Sell the catch yourself", true) luck(.5) local F, q = T.need("F"), home() at(q.x + 50, q.y) local j = begin("Fishing trip") if not T.ok("taken", j ~= nil, T.notices()) then return end tick()
  for i = 1, 3 do at(q.x + 1000 * i + 40000, q.y, 0) tick() job().still = job().still - 16000 tick() end local kg = job().kg T.mark()
  local talk = vh.talk T.fakeVh("talk", function() return nil end) moor() T.wait(100)      -- before you moor: the buyer looks every two seconds
  T.ok("the trip pays the trip, the fish are on ice", job() == nil and F.kg() == kg and T.purse() == 1090, F.kg() .. " kg, $" .. T.purse())
  at(q.x + 30, q.y, 0) T.wait(2300) T.ok("no room for a talk: nothing yet", T.panel() == nil) T.fakeVh("talk", talk)
  local sea = T.need("SEA") at(q.x + 30, q.y, 0) T.wait(2300) local p = T.panel() T.ok("the buyer asks", p ~= nil and p.name == "The fish buyer" and #p.options == 2, p and p.text) T.shot("buyer")
  T.answer("keep") T.wait(2300) T.ok("kept: not asked twice at one jetty", T.panel() == nil and F.kg() == kg) at(sea[2].x + 9000, sea[2].y + 9000) T.wait(2300) at(q.x + 30, q.y, 0) local sum = F.worth(q.name) T.wait(2300) T.answer("sell") T.wait(100)
  T.ok("sold: the money, an income, the box is empty", T.purse() == 1090 + sum and T.says("On ice") == "nothing" and T.sent("income") >= 1, "$" .. T.purse())
end)
T.case("engine trouble", function()
  stage(8) luck(0) at(3000, 0) local j = begin("Engine trouble") if not T.ok("taken", j ~= nil and #j.legs == 1, T.notices()) then return end
  local l = leg() T.near("500 m off", math.sqrt((l.x - 3000) ^ 2 + l.y ^ 2), 500, 1) tick() T.ok("not there yet", j.wreck == nil)
  at(l.x + 200, l.y, 9) w.other = nil tick() T.till(6000, function() return j.wreck ~= nil end) if not T.ok("it lies there, at anchor", j.wreck == car and T.called(ANCHOR) >= 1, w.cars) then return end
  tick() T.ok("the one you steer stands for both here: alongside", j.prompt ~= nil or text() ~= nil, text()) at(l.x, l.y, 0) tick() T.ok("alongside: the prompt", j.prompt ~= nil and text() == "Look at the engine", text())
  T.need("engine")(j) local p = T.panel() T.ok("the engine says what it is", p and p.name == "The engine" and #p.options == 4, p and p.text) T.shot("engine") T.answer("battery") T.wait(50) T.ok("the wrong thing costs a star", j.wrong == 1 and T.told("that was not it") and T.need("rating")(0) == 4, T.notices())
  T.need("engine")(j) T.answer("fuel") T.wait(50) tick() T.ok("the right one: eight seconds", j.fixing ~= nil and text() == "Repairing", text()) j.fixing = j.fixing - 9000 T.mark() tick() T.wait(100) T.ok("it runs, four stars", job() == nil and T.told("it runs again") and T.told("4 of 5 stars") and T.purse() > 1000, T.notices())
  T.set("done", 0) T.mark() T.press("Engine trouble") T.ok("rank 2 first", job() == nil and T.told("Repairs need rank 2"), T.notices())
end)
