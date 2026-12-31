-- Test of Taxi fares (docs/mod-tests.md): asking, boarding, driving, paying, every kind of passenger, the shift and the ranks.
local ENTER, LEAVE, WANDER, STILL, FLEE = "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_LEAVE_ANY_VEHICLE", "TASK::TASK_WANDER_STANDARD", "TASK::TASK_STAND_STILL", "TASK::TASK_FLEE_PED"
local SEAT, RAISE = "PED::SET_PED_INTO_VEHICLE", "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"
local MOODS, GUESTS = T.need("MOODS"), T.need("GUESTS")
local ANYONE, HURRY, CALM = MOODS[1], MOODS[2], MOODS[3]
local TOURIST, STAR, HOT, RUNNER = GUESTS[1], GUESTS[2], GUESTS[3], GUESTS[4]

-- The stage. Passengers and the taxi are real ones, put beside you whatever place the mod asks for, and deleted after the case.
-- Where they are, what they sit in and who is dead is the test's word, so nobody has to drive; tasks and stars are only noted.
local at, sits, dead, let, taken, did, got, stars, body, speed, aim, marks, taxi
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.till(400, function() return T.get("nextTick") > 0 end) T.wait(ms or 100) end
local function ride() return T.get("ride") end
local function luck(v)                                        -- math.random answers v (0 to just below 1) of its range
  local was = math.random
  math.random = function(a, b) if not a then return v end if not b then a, b = 1, a end return a + math.floor(v * (b - a + 1)) end
  T.later(function() math.random = was end)
end
local function plain()                                        -- what came with 0.5.0 has its own cases
  for _, row in ipairs({"Fares with a reason", "Questions at the wheel", "Stars count", "Somebody leaves something"}) do T.toggle(row, false) end
  T.slide("Regulars", 0) T.slide("Two passengers", 0) T.fake("CLOCK::GET_CLOCK_HOURS", 10)
end
local function stage()
  plain()
  at, sits, dead, let, taken, did, got, stars, body, speed, aim, marks = {}, {}, {}, {}, {}, {}, {}, 0, 1.0, 0, nil, 0
  local home, delete, add, addFor, remove = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.delete, vh.marker_add, vh.marker_add_for, vh.marker_remove
  for name, side in pairs({spawn_ped = 4, spawn_vehicle = -9}) do
    local real = vh[name]
    T.fakeVh(name, function(model, where, h)
      local e = real(model, {x = home.x + side, y = home.y + 2 + 3 * #got, z = home.z + .5}, h)
      if e then got[#got + 1] = e put(e, where.x, where.y, where.z) end
      return e
    end)
  end
  T.fakeVh("release", function(e) let[id(e)] = true return true end)
  T.fakeVh("marker_add", function(...) marks = marks + 1 return add(...) end)
  T.fakeVh("marker_add_for", function(...) marks = marks + 1 return addFor(...) end)
  T.fakeVh("marker_remove", function(...) marks = marks - 1 return remove(...) end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("road_near", function(p) did.road = p return {x = p.x, y = p.y, z = 5}, 90 end)  -- a road that runs west; degrees, as the host answers
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return dead[id(e)] == true end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return sits[id(p)] end)
  T.fake("PED::IS_PED_ON_FOOT", function(p) return sits[id(p)] == nil end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return body end)                  -- 0 to 1, as the game answers
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(_, s) return not taken[s] end)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", function(_, e) return aim ~= nil and aim == e end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.fake(RAISE, function(_, n) stars = n end)
  T.fake(SEAT, function(p, car, s) did[SEAT] = {p, car, s} sits[id(p)] = car end)
  T.fake(LEAVE, function(p) sits[id(p)] = nil end)
  for _, t in ipairs({ENTER, WANDER, STILL, FLEE}) do T.fake(t, function(...) did[t] = {...} end) end
  T.later(function() for _, e in ipairs(got) do delete(e) end end)
  T.later(function() T.need("clear")() T.set("shift", false) T.set("fares", 0) end)
  taxi = vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0)
  sits[id(me())] = taxi
  T.set("fares", 0) T.purse(1000)
end
local function ask(mood)                                      -- somebody of this kind who wants to go 2,000 m
  put(me(), 0, 0) T.press("Ask for a fare")
  local r = ride()
  r.mood = mood or ANYONE
  local p = at[id(r.passenger)]
  r.place = {"the test", p.x + 2000, p.y, 5}
  return r
end
local function board(mood)                                    -- and got in
  local r = ask(mood)
  local p = at[id(r.passenger)]
  put(me(), p.x, p.y) tick()
  sits[id(r.passenger)] = taxi tick()
  return r
end
local function drive(r, away) put(me(), (r.goal or {}).x + away, r.goal.y) tick() end      -- to so many metres from the goal
local function got_() return T.purse() - 1000 end

T.case("an ordinary fare from door to door", function()
  stage()
  T.mark()
  local r = ask()
  T.ok("somebody waits close by", r.state == "pickup" and marks == 1 and T.told("a passenger is waiting") and T.says("Now") == "Pick up the passenger", T.notices())
  local p = at[id(r.passenger)]
  local d = math.sqrt(p.x ^ 2 + p.y ^ 2)
  T.ok("about 45 m away", d > 35 and d < 55, string.format("%.0f m", d))
  T.ok("at the kerb, 5 m beside the road", math.abs(p.x - did.road.x) < .1 and math.abs(p.y - did.road.y - 5) < .1, string.format("%.1f, %.1f from its middle", p.x - did.road.x, p.y - did.road.y))
  put(me(), p.x + 30, p.y) tick() T.ok("30 m away: they wait", r.state == "pickup", T.says("Now"))
  put(me(), p.x + 5, p.y) speed = 8 tick() T.ok("driving past: they wait", r.state == "pickup", T.says("Now"))
  speed = 0 T.mark() tick()
  T.ok("stopped next to them: they get in at the back", r.state == "boarding" and T.called(ENTER) == 1 and did[ENTER][4] == 2, "seat " .. tostring(did[ENTER] and did[ENTER][4]))
  put(me(), p.x, p.y) sits[id(r.passenger)] = taxi T.mark() tick()
  T.ok("off you go: the place, the way, the fare", T.sent("taxi_boarded") == 1 and T.told("take me to the test") and T.told("$" .. r.fare) and marks == 1 and T.says("Now") == "On the way", T.notices())
  T.ok("$50, $1 for every 20 m, 10 % for a car without dents", math.abs(r.fare - 165) <= 1 and T.says("Fare") == "$" .. r.fare .. ", destination: the test", T.says("Fare"))
  drive(r, 40) T.ok("40 m from the goal: not there yet", ride() == r, T.says("Now"))
  speed = 5 drive(r, 20) T.ok("not while driving", ride() == r, T.says("Now"))
  speed = 0 T.mark() drive(r, 25)
  local tip = math.floor(r.fare * .25)
  T.ok("stopped within 30 m: the fare and a tip", ride() == nil and got_() == r.fare + tip and T.told("(with a $" .. tip .. " tip) - 5 of 5 stars"), T.notices())
  T.ok("they get out, the marker goes", T.called(LEAVE) == 1 and let[id(r.passenger)] and marks == 0 and T.says("Now") == "Free", T.effects())
  T.ok("the panel counts it", T.says("Rank") == "Learner (1 fares)" and T.says("Rating"):find("of 5 stars", 1, true) ~= nil, T.says("Rank") .. "; " .. T.says("Rating") .. "; " .. T.says("Earned"))
end)

T.case("nobody gets in", function()
  stage()
  sits = {} T.mark() T.press("Ask for a fare")
  T.ok("without a car", ride() == nil and T.told("get into a car first"), T.notices())
  sits[id(me())], stars = taxi, 1 T.mark() T.press("Ask for a fare")
  T.ok("with the police after you", ride() == nil and T.told("while the police are after you"), T.notices())
  stars = 0
  local r = ask() T.mark() T.key("Ask for a fare")
  T.ok("with a fare already", ride() == r and T.told("have a fare already"), T.notices())
  T.mark() T.press("Cancel the fare")
  T.ok("cancelled: they walk away", ride() == nil and T.told("fare cancelled") and T.called(WANDER) == 1 and got_() == 0, T.notices())
  T.mark() T.press("Cancel the fare") T.ok("nothing to cancel", T.told("no fare"), T.notices())
  T.set("shift", true) T.fakeVh("spawn_ped", function() end) T.mark() T.press("Ask for a fare")
  T.ok("nobody can be spawned: it says which switch, the shift ends", ride() == nil and T.need("shift") == false and T.told("experimental spawning"), T.notices())
end)

T.case("getting in", function()
  stage()
  local r = ask()
  local p = at[id(r.passenger)]
  put(me(), p.x, p.y) taken = {[0] = true, [1] = true, [2] = true}
  T.mark() tick() tick()
  T.ok("no free seat: said once", r.state == "pickup" and T.notices() == "Taxi: no free seat in this car", T.notices())
  taken = {[1] = true, [2] = true} tick()
  T.ok("only the front seat free: they take it", r.state == "boarding" and did[ENTER][4] == 0, "seat " .. tostring(did[ENTER] and did[ENTER][4]))
  sits[id(me())] = nil T.mark() tick()
  T.ok("you get out: they wait again", r.state == "pickup" and T.called(STILL) == 1, T.says("Now"))
  sits[id(me())] = taxi tick()
  r.since = vh.ticks() - 14000 T.mark() tick()
  T.ok("a locked door: after 13 s they are in", T.called(SEAT) == 1 and did[SEAT][1] == r.passenger and did[SEAT][3] == 0, T.effects())
  T.need("clear")() r = ask()
  r.started = vh.ticks() - 181000 T.mark() tick()
  T.ok("after three minutes they take another cab", ride() == nil and T.told("took another cab"), T.notices())
end)

T.case("what a fare is worth", function()
  stage()
  local function fare(mood) local r = board(mood) local f, t = r.fare, r.time T.need("clear")() return f, t end
  local base, time = fare()
  body = .90
  T.near("dents: no 10 % more", base / fare(), 1.1, .01)
  body = 1.0
  for i, name in ipairs({"Learner", "Driver", "Night owl", "Pro", "Legend of the rank"}) do
    T.set("fares", (i - 1) * 10)
    T.near(name .. ": 5 % more for each rank", fare() / 150, 1.1 + .05 * (i - 1), .01)
    T.ok("the panel says " .. name, T.says("Rank"):find(name, 1, true) == 1, T.says("Rank"))
  end
  T.set("fares", 0)
  for _, p in ipairs({25, 300}) do T.slide("Pay", p) T.near("Pay " .. p .. " %", fare() / base, p / 100, .01) end
  T.slide("Pay", 100)
  for _, p in ipairs({50, 200}) do T.slide("Time they give you", p) local _, t = fare() T.near("Time " .. p .. " %", t / time, p / 100, .02) end
  T.slide("Time they give you", 100)
  local _, short = fare(HURRY)
  T.ok("in a hurry: less time", short < time * .8, short .. " s instead of " .. time .. " s")
  for _, g in ipairs({{STAR, "a star"}, {HOT, "somebody on the run"}, {TOURIST, "a tourist"}}) do
    T.ok(g[2] .. " pays more", fare(g[1]) > base * 1.1, "$" .. base .. " is the usual") stars = 0
  end
end)

T.case("tips and stars", function()
  stage()
  local function arrive(mood, comfort, late)
    T.purse(1000)
    local r = board(mood)
    r.comfort = comfort or 100
    if late then r.due = vh.ticks() - 1 end
    T.mark() drive(r, 5)
    return got_() - r.fare, tonumber(T.notices():match("(%d) of 5 stars")), r.fare
  end
  local tip, s, f = arrive(HURRY)
  T.ok("in a hurry and in time: a big tip", tip == math.floor(f * .6) and s == 5, "$" .. tip .. " on $" .. f)
  tip, s = arrive(HURRY, 100, true)
  T.ok("too late: the fare without a tip, a star less", tip == 0 and s == 4, "tip $" .. tip .. ", " .. s .. " stars")
  local was = 6
  for _, c in ipairs({100, 65, 35, 0}) do
    tip, s = arrive(ANYONE, c)
    T.ok("comfort " .. c .. " %: fewer stars, a tip from four on", s < was and (tip > 0) == (s >= 4), s .. " stars, tip $" .. tip)
    was = s
  end
  local _, usual = arrive(ANYONE, 80)
  local _, fussy = arrive(CALM, 80)
  T.ok("who wants a calm ride is stricter", fussy < usual, fussy .. " instead of " .. usual .. " stars")
  _, s = arrive(CALM, 0, true)
  T.ok("one star at least", s == 1, s .. " star")
end)

T.case("comfort", function()
  stage()
  local r = board()
  body = .98 tick() T.ok("a bump costs comfort", r.comfort < 100 and r.comfort >= 90, r.comfort .. " %")
  local was = r.comfort
  body = .70 tick() T.ok("a crash costs much more", r.comfort < was - 20, r.comfort .. " %")
  was = r.comfort body = 1.0 speed = 45 tick() tick()
  T.ok("fast driving does not bother them", r.comfort == was, r.comfort .. " %")
  T.need("clear")() speed = 0
  r = board(CALM) speed = 45 tick() tick()
  T.ok("but those who want a calm ride", r.comfort < 100, r.comfort .. " %")
  speed = 20 was = r.comfort tick() T.ok("20 m/s is calm enough", r.comfort == was, r.comfort .. " %")
end)

T.case("a tourist sees the city first", function()
  stage()
  T.mark()
  local r = board(TOURIST)
  local sight = r.stop
  T.ok("a sight on the way", sight ~= nil and r.goal.x == sight[2] and T.told("first past " .. sight[1]), T.notices())
  T.mark() drive(r, 5)
  T.ok("there: beautiful, and on", ride() == r and r.goal.x == r.place[2] and got_() == 0 and T.told("now the test, please"), T.notices())
  drive(r, 5) T.ok("then the goal: paid", ride() == nil and got_() >= r.fare, "$" .. got_())
end)

T.case("the police behind them", function()
  stage()
  local r = board(HOT)
  T.ok("one star when they get in", stars == 1 and T.called(RAISE) == 1, stars .. " star")
  T.mark() drive(r, 5) drive(r, 5)
  T.ok("not with the cops around, said once", ride() == r and got_() == 0 and select(2, T.notices():gsub("Not here", "")) == 1, T.notices())
  stars = 0 drive(r, 5)
  T.ok("lost them: paid", ride() == nil and got_() >= r.fare, "$" .. got_())
end)

T.case("one who runs without paying", function()
  stage()
  luck(0)
  local function run()
    T.purse(1000) sits[id(me())], aim = taxi, nil
    local r = board(RUNNER)
    put(r.passenger, r.goal.x + 5, r.goal.y) T.mark() drive(r, 5)
    return r
  end
  local r = run()
  T.ok("they run", ride() == r and r.state == "running" and T.told("they run without paying") and T.says("Now") == "Catch them!" and marks == 1 and got_() == 0, T.notices())
  tick() T.ok("away from you", T.called(FLEE) == 1 and did[FLEE][2] == me() and did[FLEE][3] == 0 and did[FLEE][4] == 0, T.effects())
  T.wait(1200) T.ok("the meter stops", r.state == "running" and T.task("fare") == nil, T.task("fare") or "nothing")
  r.since = vh.ticks() - 3000
  put(r.passenger, at[id(me())].x + 2, at[id(me())].y) T.mark() tick()
  T.ok("beside them in the car: not caught", ride() == r, T.says("Now"))
  sits[id(me())] = nil tick()
  T.ok("caught on foot: half as much again", ride() == nil and got_() == math.floor(r.fare * 1.5) and T.told("all right, all right"), T.notices())
  r = run() r.since = vh.ticks() - 3000 tick()
  put(r.passenger, at[id(me())].x + 40, at[id(me())].y) aim = r.passenger tick()
  T.ok("aimed at from 40 m: too far", ride() == r, T.says("Now"))
  put(r.passenger, at[id(me())].x + 15, at[id(me())].y) tick()
  T.ok("aimed at from 15 m: they pay", ride() == nil and got_() == math.floor(r.fare * 1.5), "$" .. got_())
  r = run() put(r.passenger, at[id(me())].x + 130, at[id(me())].y) T.mark() tick()
  T.ok("130 m away: gone", ride() == nil and got_() == 0 and T.told("got away without paying"), T.notices())
  r = run() r.since = vh.ticks() - 61000 T.mark() tick()
  T.ok("after a minute: gone", ride() == nil and got_() == 0 and T.told("got away without paying"), T.notices())
  luck(.9) r = run()
  T.ok("now and then one pays after all", ride() == nil and got_() == r.fare, T.notices())
end)

T.case("your register: with a crime in it nobody gets in, and it says what helps", function()
  stage() T.later(function() T.set("answers", {}, "=job") end) put(me(), 0, 0)
  local k, v = T.sent("may_ask") T.need("barred")() T.ok("without an answer everything is allowed", T.need("barred")() == nil)
  T.emit("may", {id = "taxi.fare", ok = false, why = "A conviction for robbery stands in your register", help = "A lawyer can have it cleared"}) T.wait(100)
  T.mark() T.press("Ask for a fare") T.ok("the register says no: no fare, with the reason and what helps", ride() == nil and T.told("Taxi: A conviction for robbery stands in your register. A lawyer can have it cleared"), T.notices())
  T.mark() T.need("request")(true) T.ok("a shift waits quietly", ride() == nil and T.notices() == "", T.notices())
  T.toggle("Your register counts", false) T.ok("switched off: a fare as on any day", ask() ~= nil, T.notices()) T.need("clear")() T.toggle("Your register counts", true)
  T.emit("may", {id = "courier.parcel", ok = true}) T.emit("may", {id = "taxi.other", ok = true}) T.wait(100) T.ok("an answer for somebody else changes nothing", T.need("barred")() ~= nil)
  T.emit("may", {id = "taxi.fare", ok = true}) T.wait(100) T.ok("the register is clean again: a fare", ask() ~= nil, T.notices())
  T.mark() T.need("askAll", "=job")() k, v = T.sent("may_ask") T.ok("it asks about driving a taxi, and puts up with all but a crime", k == 1 and v.id == "taxi.fare" and v.from == "taxi" and v.what == "Driving a taxi" and v.need.grade == 2, vh.json.encode(v or {}))
end)
T.case("the regulars give their word, and after a match the next one waits half as long", function()
  stage() local known = T.get("known") T.later(function() T.set("known", known) T.set("crowd", nil) T.set("recent", {}) end)
  T.set("known", {rosa = {rides = 5}, marcus = {rides = 9}, lin = {rides = 4}}) T.mark() T.emit("vouch_ask", {id = "court.7", n = 2}) T.wait(100)
  local k, v = T.sent("vouch") T.ok("who rode five times with you gives their word, with the id of the question", k == 1 and v.id == "court.7" and #v.list == 2 and v.list[1].name == "Rosa" and v.list[1].from == "taxi" and v.list[1].trust == 75 and v.list[2].trust == 85, vh.json.encode(v or {}))
  T.set("recent", {1, 2, 2, 1, 2}) T.mark() T.emit("vouch_ask", {id = "court.8"}) T.wait(100) T.ok("a driver nobody wants to ride with gets no word", T.sent("vouch") == 0, T.sent("vouch")) T.set("recent", {})
  T.set("known", {}) T.mark() T.emit("vouch_ask", {id = "court.9"}) T.wait(100) T.ok("nobody knows you yet: no answer", T.sent("vouch") == 0)
  put(me(), 0, 0) T.ok("no match: nothing is crowded", T.need("crowded")() == false)
  T.emit("match_over", {name = "Vice Dome", x = 900, y = 0, text = "2:1"}) T.wait(100) T.ok("a result that is only said again changes nothing", T.need("crowded")() == false)
  T.emit("match_over", {name = "Vice Dome", x = 900, y = 0, text = "2:1", just = true}) T.wait(100) T.ok("the match has just ended 900 m away: the stadium empties", T.need("crowded")() == true)
  luck(0.5) T.slide("Break between two fares", 100) T.later(function() T.slide("Break between two fares", 15) end) T.set("shift", true) ask() T.mark() T.need("clear")() local short = T.get("nextFare") - vh.ticks()
  T.ok("it is said once", T.told("Taxi: the match at Vice Dome is over"), T.notices())
  T.toggle("More fares after a match", false) ask() T.mark() T.need("clear")() local long = T.get("nextFare") - vh.ticks() T.toggle("More fares after a match", true)
  T.ok("near it the next one waits less on a shift than with the switch off", math.abs(short - 50000) < 1500 and math.abs(long - 100000) < 1500 and not T.told("the match at"), short .. " " .. long)
  put(me(), 5000, 0) T.ok("far from the stadium nothing changes", T.need("crowded")() == false)
  put(me(), 0, 0) T.fake("CLOCK::GET_CLOCK_HOURS", 13) T.ok("three hours later it is over", T.need("crowded")() == false and T.get("crowd") == nil)
  T.set("shift", false)
end)
T.case("one job at a time: a fare is told, and none begins beside another job", function()
  stage() T.need("O").look() T.emit("job_on", {from = "city-jobs", id = "shift", on = true}) T.wait(100)
  put(me(), 0, 0) T.mark() T.press("Ask for a fare") T.ok("a shift of City jobs runs: no fare, and it says so", ride() == nil and T.told("Taxi: first finish the job you are doing"), T.notices())
  T.mark() T.need("request")(true) T.ok("a shift of your own waits quietly", ride() == nil and T.notices() == "", T.notices())
  T.emit("hospital_state", {who = "player", state = "bed"}) T.wait(100) T.mark() T.press("Ask for a fare") T.ok("a hospital bed a moment ago does not hide that job (the stage alone answers \"hospital\" then)", ride() == nil and T.told("first finish the job you are doing") and T.need("S").engaged() == "hospital", tostring(T.need("S").engaged()))
  T.emit("hospital_state", {who = "player", state = "over"}) T.wait(100)
  T.emit("job_on", {from = "city-jobs", id = "shift", on = false}) T.wait(100) T.ok("that shift is over: nothing is in the way", T.need("O").why() == nil)
  T.emit("job_on", {from = "police-duty", id = "duty", on = true}) T.wait(100) T.ok("on duty as an officer: the same no", T.need("O").why() == "first finish the job you are doing")
  T.emit("player_spawned", {}) T.wait(100) T.ok("after a load every job of the others is forgotten, as the stage does", T.need("O").why() == nil and T.need("S").engaged() ~= "work")
  T.mark() local r = ask() local k, v = T.sent("job_on") T.ok("that shift is over: a fare, and the others hear of it at once", r ~= nil and k == 1 and v.from == "taxi" and v.id == "fare" and v.on == true, k)
  T.mark() T.emit("player_spawned", {}) T.wait(1300) k, v = T.sent("job_on") T.ok("a load ends the fare: nothing is said that is not so", ride() == nil and (k == 0 or v.on == false), k)
  ask() T.wait(100) T.mark() T.need("clear")() T.wait(1300) k, v = T.sent("job_on") T.ok("the fare is over: told within a second, once", k == 1 and v.on == false and v.id == "fare", k)
  T.wait(1200) T.ok("and not again", T.sent("job_on") == 1, T.sent("job_on"))
end)
T.case("how a fare ends early", function()
  stage()
  local r = board() sits[id(r.passenger)] = nil T.mark() tick()
  T.ok("the passenger gets out: no fare", ride() == nil and got_() == 0 and T.told("got out - no fare"), T.notices())
  r = board() dead[id(r.passenger)] = true T.mark() tick()
  T.ok("the passenger dies: no fare", ride() == nil and got_() == 0 and T.told("the fare is off"), T.notices())
  for _, who in ipairs({"somebody else", "you"}) do
    T.fake("PED::GET_PED_SOURCE_OF_DEATH", function() return who == "you" and me() or 0 end) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
    r = board() dead[id(r.passenger)] = true T.mark() tick() T.wait(60) local n, v = T.sent("job_over")
    T.ok("killed by " .. who .. (who == "you" and ": it is held against you" or ": nobody blames you"), n == 1 and v.good == false and v.why == (who ~= "you" and "cut short" or nil), v and tostring(v.why))
  end
  local rosa, was = T.need("WHO").REGULARS[1], T.need("known") T.set("known", {[rosa.id] = {rides = 2, day = 0}}) r = board() r.regular = rosa dead[id(r.passenger)] = true tick()
  T.ok("a regular who died never rides again", T.need("known")[rosa.id].dead == true and (function() for _ = 1, 300 do local g = T.need("pickRegular")() if g and g.id == rosa.id then return false end end return true end)(), "Rosa") T.set("known", was) vh.store.set("known", was)
  r = board() T.set("shift", true) dead[id(me())] = true T.mark() tick()
  T.ok("you die: no fare and no shift", ride() == nil and T.need("shift") == false and T.told("the shift is over"), T.notices())
  dead = {}
  local mission = false T.fakeVh("mission", function() return mission end)
  r = board() local who = r.passenger mission = true T.mark() tick() local n, v = T.sent("job_over")
  T.ok("a mission begins: the fare is off, nobody of ours stays, and it says why", ride() == nil and let[id(who)] == true and got_() == 0 and T.told("a mission has begun") and n == 1 and v.good == false, T.notices())
  T.mark() T.press("Ask for a fare") T.ok("and nobody is asked for in a mission, with the reason", ride() == nil and T.told("not during a mission"), T.notices())
  T.set("shift", true) T.set("nextFare", 0) tick() T.ok("nor on shift", ride() == nil) T.set("shift", false) mission = false
  r = board() who = r.passenger sits[id(me())] = nil put(me(), at[id(who)].x + 100, at[id(who)].y) T.mark() tick() T.wait(1000) tick()
  T.ok("you get out and stand 100 m away: they wait", ride() == r, T.notices())
  put(me(), at[id(who)].x + 400, at[id(who)].y) tick() T.ok("400 m away, for a moment: still", ride() == r and r.alone ~= nil, T.notices())
  r.alone = vh.ticks() - 21000 T.mark() tick() n, v = T.sent("job_over")
  T.ok("left behind for 20 seconds: the fare is off, one star", ride() == nil and let[id(who)] == true and T.told("left your passenger behind") and n == 1 and v.stars == 1, T.notices())
  sits[id(me())] = taxi
  T.fakeVh("cash_add", function() return false, "the wallet is full" end) T.fakeVh("bank_add", function() return false, "the bank does not answer" end)
  local earned = T.need("earned")
  r = board() T.mark() drive(r, 5)
  T.ok("neither the wallet nor the account takes it: it says so and counts no money", T.told("not paid yet - the bank does not answer") and T.need("earned") == earned, T.notices())
end)

T.case("a shift", function()
  stage()
  T.mark() T.press("Start / end my shift") tick()
  T.ok("the first passenger comes by itself", ride() ~= nil and T.told("on shift"), T.notices())
  local r = ride() r.mood, r.place = ANYONE, {"the test", 3000, 0, 5}
  put(me(), at[id(r.passenger)].x, at[id(r.passenger)].y) tick() sits[id(r.passenger)] = taxi tick() drive(r, 5)
  local sum = got_()
  T.ok("paid, and this shift counts", sum > 0 and T.says("Earned"):find("this shift $" .. sum, 1, true) ~= nil and T.says("Now") == "On shift, waiting for a passenger", T.says("Earned"))
  tick() T.ok("a break first", ride() == nil, T.says("Now"))
  for _, s in ipairs({5, 120}) do
    T.slide("Break between two fares", s)
    local least, most = 1e9, 0
    for i = 0, 9 do luck(i / 10) ask() T.need("clear")() local b = (T.need("nextFare") - vh.ticks()) / 1000 least, most = math.min(least, b), math.max(most, b) end
    T.ok("a break of about " .. s .. " s", least >= s * .5 - 1 and most <= s * 1.5 and most > least, string.format("%.0f to %.0f s", least, most))
  end
  T.set("nextFare", 0) tick() T.ok("then the next one", ride() ~= nil, T.says("Now"))
  T.mark() T.key("Start / end my shift")
  T.ok("the end: what it brought, and the last fare still counts", T.need("shift") == false and T.told("$" .. sum .. " today (this fare still counts)") and ride() ~= nil, T.notices())
  T.press("Cancel the fare") T.set("nextFare", 0) tick()
  T.ok("off shift nobody comes by itself", ride() == nil and T.says("Now") == "Free", T.says("Now"))
  T.press("Start / end my shift") T.ok("a new shift begins at $0", T.says("Earned"):find("this shift $0", 1, true) ~= nil, T.says("Earned"))
  sits[id(me())] = nil T.mark() tick()
  T.ok("on foot it waits without a word", ride() == nil and T.notices() == "", T.notices())
end)

T.case("a promotion", function()
  stage()
  T.set("fares", 9)
  local r = board() T.mark() drive(r, 5)
  T.ok("ten fares: Driver", T.told("you are now \"driver\"") and T.says("Rank") == "Driver (10 fares)", T.notices())
end)

T.case("how far, and who", function()
  stage()
  local far = {}
  for i = 1, 3 do
    T.choose("How far", i)
    far[i] = 0
    for k = 0, 9 do
      luck(k / 10) T.press("Ask for a fare")
      local p = ride().place
      far[i] = math.max(far[i], math.sqrt(p[2] ^ 2 + p[3] ^ 2))
      T.need("clear")()
    end
  end
  T.ok("each choice goes further", far[1] < 2000 and far[1] < far[2] and far[2] < far[3], string.format("up to %.0f, %.0f and %.0f m", far[1], far[2], far[3]))
  local function special(share, v)
    T.slide("Special passengers", share) luck(v) T.press("Ask for a fare")
    local m, yes = ride().mood, false
    for _, g in ipairs(GUESTS) do yes = yes or g == m end
    T.need("clear")()
    return yes
  end
  T.ok("0 %: nobody special", not special(0, 0), "")
  T.ok("100 %: always somebody special", special(100, .999), "")
end)

T.case("the named goals", function()
  stage()
  local places = T.need("PLACES")
  T.ok("goals.txt gives fourteen, each with a name and a place", #places == 14 and places[2][1] == "the Y Hotel" and places[2][2] == 1958.1 and places[14][4] == 2, #places .. " goals")
  T.later(function() T.set("PLACES", places) end)
  local road, asked = nil, 0
  T.fakeVh("road_near", function() asked = asked + 1 return road, 90 end)
  local r = ask()
  road = {x = r.place[2] + 50, y = r.place[3], z = 5}
  local p = at[id(r.passenger)]
  put(me(), p.x, p.y) tick() sits[id(r.passenger)] = taxi tick()
  T.ok("the goal is the road at the place", math.abs(r.goal.x - road.x) < .01 and math.abs(r.goal.y - road.y) < .01, string.format("%.1f m beside", r.goal.x - r.place[2]))
  asked, road = 0, {x = r.place[2] + 20, y = r.place[3], z = 5}
  drive(r, 310) T.ok("310 m away: nothing is asked", asked == 0, asked .. " times")
  drive(r, 290) T.ok("near it: asked once more, the marker moves", asked == 1 and math.abs(r.goal.x - road.x) < .01 and marks == 1, asked .. " times")
  drive(r, 200) T.ok("not again", asked == 1, asked .. " times")
  T.need("clear")() road = nil T.set("PLACES", {}) T.mark() put(me(), 0, 0) T.press("Ask for a fare")
  T.ok("an empty list and no road: nobody comes, and it says so", ride() == nil and T.told("no address in reach"), T.notices())
  T.mark() T.set("shift", true) T.set("nextFare", 0) tick()
  T.ok("on shift it tries again without a word", ride() == nil and T.need("shift") == true and T.notices() == "", T.notices())
  T.set("shift", false) road = {x = 700, y = 0, z = 5} T.press("Ask for a fare")
  T.ok("an empty list: a street", ride() ~= nil and ride().place[1] == "a street I will show you" and ride().place[2] == 700, T.notices())
end)

T.case("out in the country, where roads are known only near you", function()
  stage() local places, off = T.need("PLACES"), false T.later(function() T.set("PLACES", places) end) T.slide("Special passengers", 0)
  T.fakeVh("road_near", function(p) if off or math.sqrt(p.x ^ 2 + p.y ^ 2) > 420 then return nil end return {x = p.x, y = p.y, z = 5}, 90 end)
  T.set("PLACES", {{"far off", 0, 30000, 5}, {"the next town", 0, 7000, 5}, {"further", 0, 12000, 5}}) T.choose("How far", 1)
  local function to() put(me(), 0, 0) T.press("Ask for a fare") local p = ride().place T.need("clear")() return p end
  for i = 0, 9 do luck(i / 10) local p = to() local d = math.sqrt(p[2] ^ 2 + p[3] ^ 2) T.ok("in the neighbourhood, " .. i, d > 200 and d < 1600, p[1] .. string.format(", %.0f m", d)) end
  off = true for i = 0, 9 do luck(i / 10) local p = to() T.ok("no road at all: the nearest address, " .. i, p[1] == "the next town", p[1]) end
end)

T.case("the meter", function()
  stage()
  local r = ask() T.wait(1200)                               -- a line stands for a second after its last word
  T.ok("nobody in the car: no meter", T.task("fare") == nil, T.task("fare") or "nothing")
  T.need("clear")() r = board() T.wait(50)
  local text, line = T.task("fare")
  T.ok("fare, time and comfort", line ~= nil and line.left == "Taxi  $" .. r.fare and line.mid:find("^%d+:%d%d$") ~= nil and line.right == "Comfort 100 %" and not line.warn, text)
  r.due = vh.ticks() + 20000 tick() text, line = T.task("fare") T.ok("20 seconds left: no warning yet", line ~= nil and not line.warn, text)
  r.due = vh.ticks() + 10000 tick() text, line = T.task("fare") T.ok("the last seconds warn", line ~= nil and line.warn and line.mid:find("^0:%d%d$") ~= nil, text)
  r.due = vh.ticks() - 65000 tick() text, line = T.task("fare") T.ok("too late: it counts on", line ~= nil and line.warn and line.mid:find("^%-1:0%d$") ~= nil, text)
  r.due = vh.ticks() + 100000 r.comfort = 50 tick() text, line = T.task("fare") T.ok("half the comfort: no warning yet", line ~= nil and not line.warn and line.right == "Comfort 50 %", text)
  r.comfort = 49.5 tick() text, line = T.task("fare") T.ok("less than half warns", line ~= nil and line.warn and line.right == "Comfort 49 %", text)
  T.toggle("Show the taxi meter while driving", false) T.wait(1200)
  T.ok("switched off: no meter", ride() == r and T.task("fare") == nil, T.task("fare") or "nothing")
  T.toggle("Show the taxi meter while driving", true) tick() T.ok("switched on again: there it is", T.task("fare") ~= nil, T.task("fare"))
  T.press("Cancel the fare") T.wait(1200) T.ok("no fare, no meter", T.task("fare") == nil, T.task("fare") or "nothing")
end)

-- ------------------------------------------------------------------ since 0.5.0
local function set(name, v) local was = T.need(name) T.later(function() T.set(name, was) end) T.set(name, v) end
local function finds(name) for _, r in ipairs(T.need("WHO").REASONS) do if r.id == name then return r end end end

T.case("fares with a reason", function()
  stage() T.toggle("Fares with a reason", true) luck(0)
  local stops = T.need("STOPS") local n = 0 for _, l in pairs(stops) do n = n + #l end
  T.ok("real airports, hotels, hospitals, clubs and bars", n == 228 and #stops.plane == 12 and #stops.hospital == 12, n .. " places")
  local pick, reach = T.need("pickReason"), {"", 400, 20000}
  for _, h in ipairs({{12, "flight hotel clinic"}, {23, "flight hotel clinic club bar"}, {18, "flight hotel clinic bar"}, {5, "flight hotel clinic"}}) do
    T.fake("CLOCK::GET_CLOCK_HOURS", h[1]) local seen = {}
    for i = 0, 19 do luck(i / 20) local r = pick({x = 0, y = 0, z = 5}, reach) if r then seen[r.id] = true end end
    local list = {} for _, r in ipairs(T.need("WHO").REASONS) do if seen[r.id] then list[#list + 1] = r.id end end
    T.ok("at " .. h[1] .. " o'clock", table.concat(list, " ") == h[2], table.concat(list, " "))
  end
  luck(0) T.fake("CLOCK::GET_CLOCK_HOURS", 10)
  T.toggle("Fares with a reason", false) local time = board().time T.need("clear")() T.toggle("Fares with a reason", true)
  local r = ask() r.reason = finds("flight") put(me(), at[id(r.passenger)].x, at[id(r.passenger)].y) tick() sits[id(r.passenger)] = taxi tick()
  T.near("the flight: 85 % of the time", r.time / time, .85, .02)
  r.wish, r.wished, r.sayAt = nil, nil, 0 T.mark() tick() T.ok("they say why", T.told("My flight does not wait"), T.notices())
  T.purse(1000) drive(r, 5) T.ok("in time: a bigger tip", math.abs(got_() - r.fare * 1.6) <= 1, "$" .. got_() .. " for a fare of $" .. r.fare)
end)

T.case("a certain car", function()
  stage()
  local met = T.need("wishMet") body = 1.0 T.ok("no dents", met("clean", taxi)) body = .8 T.ok("with dents", not met("clean", taxi)) body = 1.0
  T.fake("VEHICLE::IS_VEHICLE_A_CONVERTIBLE", true) T.ok("an open car", met("open", taxi)) T.fake("VEHICLE::IS_VEHICLE_A_CONVERTIBLE", false) T.ok("a closed one", not met("open", taxi))
  local model = "Burrito (burrito)" T.fakeVh("model_name", function() return model, "vehicle" end) T.ok("a van", met("vans", taxi)) model = "Sultan (sultan)" T.ok("no van", not met("vans", taxi))
  local r = ask() r.wish = T.need("WHO").WISHES[3] put(me(), at[id(r.passenger)].x, at[id(r.passenger)].y) tick() sits[id(r.passenger)] = taxi tick()
  r.sayAt = 0 T.mark() tick() T.ok("they are happy with it", r.wished and T.told("just the car I wanted"), T.notices())
  T.purse(1000) drive(r, 5) T.ok("20 % more tip", math.abs(got_() - r.fare * 1.45) <= 1, "$" .. got_())
end)

T.case("two passengers, two destinations", function()
  stage() T.set("fares", 10) T.slide("Two passengers", 100) T.slide("Special passengers", 0) luck(0)
  put(me(), 0, 0) T.mark() T.press("Ask for a fare") local r = ride()
  T.ok("two are waiting", r.second ~= nil and T.told("two passengers are waiting") and r.second.place ~= r.place, T.notices())
  if not r.second then return end
  local p = at[id(r.passenger)] r.place = {"the last stop", p.x + 2000, p.y, 5} r.second.place = {"the first stop", p.x + 1000, p.y, 5} r.mood = ANYONE
  put(me(), p.x, p.y) tick() sits[id(r.passenger)] = taxi T.mark() tick()
  T.ok("the second one gets in after the first", r.state == "boarding" and did[ENTER][1] == r.second.ped and did[ENTER][4] ~= r.seat, "seat " .. tostring(did[ENTER][4]))
  sits[id(r.second.ped)] = taxi tick()
  T.ok("both in: first the one place, then the other", r.state == "driving" and r.goalName == "the first stop" and T.told("first past the first stop"), T.notices())
  T.near("30 % more", r.fare, (50 + 2000 / 20) * 1.15 * 1.3, 2)
  local second = r.second.ped T.mark() drive(r, 5)
  T.ok("one gets out", r.second == nil and let[id(second)] and r.goalName == "the last stop" and T.told("goes on to the last stop") and got_() == 0, T.notices())
  T.purse(1000) drive(r, 5) T.ok("then the fare is paid", ride() == nil and got_() >= r.fare, "$" .. got_())
  T.set("fares", 9) T.press("Ask for a fare") T.ok("rank 1: one at a time", ride().second == nil, T.says("Rank")) T.need("clear")() T.wait(60)
  T.set("fares", 10) T.press("Ask for a fare") r = ride() taken = {[0] = true, [1] = true} p = at[id(r.passenger)] put(me(), p.x, p.y) tick() sits[id(r.passenger)] = taxi T.mark() tick()
  T.till(3000, function() if T.told("the other one walks") then return true end tick() end)
  T.ok("only one seat free: the other one walks", r.second == nil and T.told("the other one walks"), T.notices()) tick() T.ok("and you drive", r.state == "driving", r.state)
end)

T.case("a regular, five rides and a case", function()
  stage() local known = {} set("known", known) T.slide("Regulars", 100)
  local who = T.need("WHO") T.ok("eight people, five parts each", #who.REGULARS == 8 and (function() for _, r in ipairs(who.REGULARS) do if #r.story ~= 5 then return false end end return true end)(), #who.REGULARS .. " people")
  local dana for _, r in ipairs(who.REGULARS) do if r.case then dana = r end end
  set("pickRegular", function() return dana end)
  local looks = {} T.fakeVh("model_key", function() return 0x1234ABCD end)
  local asked = {} local S = T.need("S") local real = S.model S.model = function(m) asked[#asked + 1] = m return real("a_f_x_aa_wealthymansion_casual_mixed_mid_00") end T.later(function() S.model = real end)
  for ride_ = 1, 5 do
    T.mark() local r = ask() T.ok("ride " .. ride_ .. ": Dana waits", r.regular == dana and T.told("Taxi: Dana is waiting"), T.notices())
    put(me(), at[id(r.passenger)].x, at[id(r.passenger)].y) tick() sits[id(r.passenger)] = taxi tick()
    r.sayAt = 0 T.mark() tick() T.ok("she tells part " .. ride_, T.told(dana.story[ride_]:sub(1, 30)), T.notices())
    T.mark() drive(r, 5) T.wait(100)
  end
  T.ok("her look is kept from the first ride", asked[1] == dana.models and asked[2] == "0x1234ABCD" and known.dana.look == "0x1234ABCD", tostring(asked[2]))
  local n, ev = T.sent("case_open") T.ok("the fifth ride opens a case", n == 1 and ev.id == "taxi-dana" and ev.title == dana.case and T.told("a note on the seat"), T.notices())
  T.ok("the panel counts", T.says("Regulars") == "Dana 5/5", T.says("Regulars"))
  local r = ask() put(me(), at[id(r.passenger)].x, at[id(r.passenger)].y) tick() sits[id(r.passenger)] = taxi tick() r.sayAt = 0 T.mark() tick()
  T.ok("later she just rides", T.told("Good to see you again"), T.notices())
end)
T.case("the regulars come once a day", function()
  stage() local day = T.need("S").day() local known = {} for _, r in ipairs(T.need("WHO").REGULARS) do known[r.id] = {rides = 1, day = day} end set("known", known)
  T.ok("all of them rode today: nobody", T.need("pickRegular")() == nil, "nobody") known.walt.day = day - 1 T.ok("one did not", T.need("pickRegular")().id == "walt", "Walt")
end)

T.case("questions at the wheel", function()
  stage() T.toggle("Questions at the wheel", true) luck(0)
  local function talk(answer, why) local r = board() r.sayAt = nil r.askAt = 0 T.mark() tick() local p = T.panel() if answer or why then T.answer(answer, why) end T.purse(1000) drive(r, 5) return p, r, got_() end
  local p, r, sum = talk("yes") T.ok("one short question, yes or no", p ~= nil and p.kind == "call" and #p.text < 60, p and p.text)
  T.ok("a good answer: 15 % more tip", math.abs(sum - r.fare * 1.4) <= 1, "$" .. sum .. " for $" .. r.fare)
  luck(.15) p, r, sum = talk("no") T.ok("a bad one: 15 % less", math.abs(sum - r.fare * 1.1) <= 1, "$" .. sum .. " for $" .. r.fare)
  p, r, sum = talk(nil, "timeout") T.ok("no answer: nothing changes", math.abs(sum - r.fare * 1.25) <= 1, "$" .. sum .. " for $" .. r.fare)
  r = board() r.askAt = 0 tick() T.press("Cancel the fare") T.ok("the question goes with the fare", T.panel() == nil, "nothing")
  T.toggle("Questions at the wheel", false) r = board() T.ok("switched off: none is planned", r.askAt == nil, "none")
end)

T.case("stars that count", function()
  stage() T.toggle("Stars count", true) set("recent", {})
  local base = board().fare T.need("clear")()
  T.set("recent", {5, 5, 5, 5}) T.ok("four ratings say nothing yet", T.says("The last ten") == "too few to say", T.says("The last ten"))
  T.set("recent", {5, 5, 5, 4, 4}) T.near("4.6: 15 % more", board().fare / base, 1.15, .01) T.ok("the panel says so", T.says("The last ten"):find("^4.6 stars: 15 %% more") ~= nil, T.says("The last ten")) T.need("clear")()
  T.slide("Break between two fares", 10) luck(.5) T.set("recent", {3, 3, 3, 3, 3}) board() T.need("clear")() local usual = T.need("nextFare") - vh.ticks()
  T.set("recent", {2, 2, 2, 2, 2}) board() T.need("clear")() local poor = T.need("nextFare") - vh.ticks()
  T.near("below 3 it takes 20 s longer", (poor - usual) / 1000, 20, .5) T.set("recent", {})
  local r = board() T.mark() T.emit("traffic_offence", {what = "redlight"}) T.wait(100) tick()
  T.ok("a red light", r.faults == 1 and r.comfort == 90 and T.told("That was red"), T.notices())
  T.mark() drive(r, 5) T.ok("four stars", T.told("4 of 5 stars"), T.notices())
  r = board() T.mark() T.emit("traffic_offence", {what = "fast"}) T.wait(100) tick() T.ok("too fast", r.faults == 1 and T.told("Not so fast"), T.notices()) T.need("clear")()
end)

T.case("night, firm, licence and the part Work", function()
  stage() T.set("fares", 20) local day = board().fare T.need("clear")() T.fake("CLOCK::GET_CLOCK_HOURS", 23) T.near("rank 3 at night: half as much again", board().fare / day, 1.5, .01) T.need("clear")()
  T.set("fares", 10) T.near("rank 2: not yet", board().fare / day, 1.15 / 1.2, .01) T.need("clear")() T.fake("CLOCK::GET_CLOCK_HOURS", 10)
  local firm = T.need("firm") T.keep(firm.my) firm.my.open, firm.my.drivers, firm.my.till = false, 0, 0 T.purse(15000)
  T.set("fares", 29) T.press("Open the firm") T.ok("rank 4 first", not firm.my.open, T.says("Your firm")) T.set("fares", 30) T.press("Open the firm") T.press("Hire a driver") T.press("Hire a driver") T.press("Hire a driver")
  T.ok("open, two drivers", firm.my.open and firm.my.drivers == 2 and T.purse() == 15000 - 5000 - 1600, T.says("Your firm")) T.set("fares", 40) T.press("Hire a driver") T.ok("rank 5: a third", firm.my.drivers == 3, T.says("Your firm"))
  T.mark() T.emit("taxi_firm_ask", {}) T.wait(200) local n, ev = T.sent("taxi_firm") T.ok("Rides hears of it", n >= 1 and ev.open and ev.drivers == 3, ev and ev.drivers .. " drivers")
  luck(.5) firm.my.day = T.need("S").day() - 1 firm.settle() T.near("a day's takings", firm.my.till, 3 * 600, 60)
  T.emit("licence", {kinds = {car = "valid"}, points = 7}) T.mark() T.emit("job_ask", {}) T.wait(100) n, ev = T.sent("job_offer") T.ok("seven points: no offer", n == 2 and ev.ok == false and ev.why == "Too many points on your licence", ev.why)
  T.emit("licence", {kinds = {car = "suspended"}, points = 0}) T.mark() T.wait(100) T.press("Ask for a fare") T.ok("suspended: nobody gets in", ride() == nil and T.told("suspended"), T.notices())
  T.emit("licence", {kinds = {car = "valid"}, points = 2}) T.wait(100) T.mark() T.emit("job_ask", {}) T.wait(100) n, ev = T.sent("job_offer") T.ok("two points: fine", n == 2 and ev.ok == true and #ev.ranks == 5 and ev.rank == 5, ev.title)
  T.set("fares", 0) T.emit("job_take", {from = "taxi", id = "fare"}) T.wait(100) T.ok("taken there: a passenger", ride() ~= nil, T.says("Now")) T.mark() T.press("Cancel the fare") T.wait(100)
  n, ev = T.sent("job_over") T.ok("cancelled: told", n == 1 and not ev.good and ev.stars == 0, ev and ev.title)
  T.emit("economy", {pay = 1.5, cost = 1}) T.wait(100) local r = board() T.mark() T.purse(1000) drive(r, 5) T.wait(100) n, ev = T.sent("income")
  T.ok("Economy weighs the wage", n == 1 and got_() == math.floor(math.floor(r.fare * 1.25) * 1.5 + .5) and ev.sum == got_(), "$" .. got_()) n, ev = T.sent("job_over") T.ok("and the ride is told once", n == 1 and ev.good and ev.stars == 5, ev and ev.stars .. " stars")
  T.emit("economy", {pay = 1, cost = 1}) board() T.emit("player_spawned", {}) T.wait(100) T.ok("back in the world: no old passenger", ride() == nil and marks == 0, T.says("Now"))
end)

T.case("a real passenger", function()
  local delete, here, spawn = vh.delete, vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.spawn_vehicle
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  local car = spawn(vh.find_model("sultan"), {x = here.x - 9, y = here.y + 4, z = here.z + .5}, 0)
  T.later(function() if car then delete(car) end end)
  T.later(function() T.need("clear")() end)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) if p == me() then return car end end)
  T.fake("ENTITY::GET_ENTITY_SPEED", 9.0)                     -- driving, so that nobody gets in
  plain()
  T.press("Ask for a fare")
  local who = ride() and ride().passenger
  T.ok("somebody waits", who ~= nil and vh.native("ENTITY::DOES_ENTITY_EXIST", who), T.notices())
  T.wait(1500)
  local p = vh.native("ENTITY::GET_ENTITY_COORDS", who, true)
  local d = math.sqrt((p.x - here.x) ^ 2 + (p.y - here.y) ^ 2)
  T.game("within reach and on the ground", d > 10 and d < 120 and math.abs(p.z - here.z) < 12, string.format("%.0f m away, %.1f m higher than you", d, p.z - here.z))
end)

-- ---------------------------------------------------------------- what happens on the way (way.lua)
local staged
local function on_the_way(mood)                               -- somebody sits in your car, half the way is done
  if staged then T.need("clear")() body, speed, stars = 1.0, 0, 0 T.set("shift", false) T.set("recent", {}) T.purse(1000) else stage() staged = true end
  T.need("cfg").way = true
  T.later(function() T.set("storm", nil, "=way") T.set("stop", nil, "=way") T.set("hurt", nil, "=way") staged = nil T.set("tankAt", -1e9, "=way") T.set("licAt", -1e9, "=job") end)
  local r = board(mood) put(me(), r.goal.x - r.long / 2, r.goal.y) tick() T.mark() return r
end
local function stopped(state, result, fled) T.emit("stop_state", {id = "s1", state = state, result = result, fled = fled}) T.wait(60) end
local function panel(kind) local p = T.panel() return p and p.kind == kind and p or nil end

T.case("the police stop you with a passenger", function()
  local r = on_the_way() local due = r.due
  local p = T.need("S").pos(me()) T.emit("road_closed", {id = "r", on = true, at = {x = p.x + 80, y = p.y, z = 0}}) T.wait(60) T.ok("a closed road: they wait a minute longer, once", r.due - due == 60000 and T.told("closed the road"), (r.due - due) .. " ms") T.emit("road_closed", {id = "q", on = true, at = p}) T.wait(60) T.ok("not twice", r.due - due == 60000) due = r.due T.mark()
  stopped("coming") T.ok("they only follow you: nothing yet", T.notices() == "", T.notices()) stopped("talk") for _ = 1, 10 do tick(300) end
  T.ok("while the officer talks your time stands still, and they say one thing", r.due - due >= 2400 and T.notices() ~= "" and r.cops == true, (r.due - due) .. " ms, " .. T.notices())
  T.mark() stopped("talk") T.ok("once", T.notices() == "", T.notices()) stopped("over", "ticket") T.ok("a ticket costs comfort", r.comfort == 88 and T.told("comes off your tip"), r.comfort .. " %") due = r.due tick(300) tick(300) T.ok("then the clock runs again", r.due == due, "")
  stopped("talk") stopped("over", "warning") T.ok("a warning does not", r.comfort == 88 and ride() == r, "") stopped("talk") stopped("over", "ticket", true) T.ok("running away with them does", r.comfort == 48 and T.told("Are you mad"), r.comfort .. " %")
  T.set("shift", true) luck(.1) stopped("talk") T.mark() stopped("over", "arrest") local n, v = T.sent("job_over")
  T.ok("an arrest: they get out and pay for half the way", ride() == nil and T.need("shift") == false and T.called(LEAVE) == 1 and math.abs(got_() - r.fare / 2) <= 2 and n == 1 and v.good == false and v.stars == 2, "$" .. got_() .. " of $" .. r.fare)
  r = on_the_way() luck(.9) stopped("over", "arrest") T.ok("or nothing", ride() == nil and got_() == 0 and T.told("You do not expect money"), T.notices())
  r = on_the_way(HOT) luck(.1) stopped("talk") T.ok("somebody on the run", T.told("you have never seen me"), T.notices()) T.emit("custody", {on = true, place = "x"}) T.wait(60) T.ok("a cell: out, and no money", ride() == nil and got_() == 0, "$" .. got_())
  T.set("shift", true) T.mark() T.emit("own_arrest", {}) T.wait(60) T.ok("arrested on shift with nobody in the car: the shift is over, and it is said", T.need("shift") == false and T.told("the shift is over"), T.notices())
  r = on_the_way() T.toggle("Police, crashes", false) due = r.due stopped("talk") for _ = 1, 4 do tick(300) end T.ok("switched off: as before", r.due == due and T.notices() == "", T.notices())
end)

T.case("a heavy crash, and a very heavy one", function()
  local function crash(to, mood) local r = on_the_way(mood) body = to speed = 15 tick() return r end
  local r = crash(.95) T.ok("a scratch: nobody shouts", r.scare == nil and r.comfort < 100, "") body = 1.0
  r = crash(.80) T.ok("a heavy hit: they want you to stop", r.scare ~= nil and not panel("talk") and T.notices() ~= "", T.notices()) local due = r.due
  speed = 0 tick() T.ok("you stand: they talk to you", panel("talk") ~= nil and #T.panel().options == 3, "") for _ = 1, 4 do tick(300) end T.ok("and your time waits", r.due > due + 900, r.due - due) local was = r.comfort T.answer("calm") T.ok("calmed: they stay", ride() == r and r.scare == nil and r.comfort == math.min(100, was + 10), r.comfort .. " %")
  body = .65 speed = 9 tick() T.ok("not a second time within a minute", r.scare == nil and ride() == r, "")
  r = crash(.80) speed = 0 tick() T.answer("pay") T.ok("fifty dollars for the fright", ride() == r and T.purse() == 950 and T.sent("expense") == 1 and r.comfort == 100, "$" .. T.purse())
  r = crash(.80) T.purse(20) speed = 0 tick() T.mark() T.answer("pay") T.ok("not enough in the wallet: the reason is said", ride() == nil and T.told("you could not pay them"), T.notices()) T.purse(1000)
  r = crash(.80) speed = 0 tick() T.answer("out") T.ok("let out: no money, and nobody is angry", ride() == nil and got_() == 0 and T.sent("job_over") == 0 and T.need("recent")[#T.need("recent")] == 3, T.notices())
  r = crash(.80) r.comfort = 30 speed = 0 tick() T.answer("calm") T.ok("too much before: words do not help", ride() == nil and select(2, T.sent("job_over")).good == false, T.notices())
  r = crash(.80) r.scare.till = vh.ticks() - 1 was = r.comfort tick() T.ok("you drive on: they do not forget it", ride() == r and r.comfort == was - 20 and T.told("You just drive on"), r.comfort .. " %")
  r = crash(.80) speed = 0 tick() T.press("Cancel the fare") T.ok("cancelled: the question goes, too", ride() == nil and not panel("talk"), "")
  local p r = on_the_way() p = r.passenger body = .5 tick() T.ok("a very heavy one: hurt, one star, no fare", ride() == nil and T.need("recent")[#T.need("recent")] == 1 and got_() == 0 and not let[id(p)] and T.told("I cannot move my arm"), T.notices())
  T.wait(3200) local n, v = T.sent("hospital_ask") T.ok("the hospital is asked for them", n == 1 and v.who == "person" and v.ped == id(p) and v.ours == true and v.hurt >= 30, tostring(v and v.hurt)) T.emit("hospital_state", {id = v.id, state = "coming"}) T.wait(1800) T.ok("they wait", not let[id(p)], "") T.emit("hospital_state", {id = v.id, state = "driving"}) T.wait(60) T.ok("and are the ambulance's", let[id(p)] == true, "")
  r = on_the_way() p = r.passenger body = .5 tick() T.wait(3200) n, v = T.sent("hospital_ask") T.emit("hospital_state", {id = v.id, state = "coming"}) T.wait(1800) T.set("WAITS", 2000, "=way") body = 1.0
  r = on_the_way() local q = r.passenger body = .5 tick() T.wait(3200) T.ok("the next one is hurt: the first is let go", let[id(p)] == true, "") n, v = T.sent("hospital_ask") T.emit("hospital_state", {id = v.id, state = "coming"}) T.wait(2500)
  T.ok("an ambulance that never comes: after a while they walk away", let[id(q)] == true and T.need("hurt", "=way") == nil, "") T.set("WAITS", 300000, "=way") body = 1.0
  r = on_the_way() p = r.passenger body = .5 tick() T.mark() T.wait(5000) T.ok("no hospital: they walk away", let[id(p)] == true and T.called(WANDER) >= 1 and T.told("to find a doctor"), T.notices())
end)

T.case("the car gives up, the licence goes", function()
  local drives = true
  local r = on_the_way() T.fake("VEHICLE::IS_VEHICLE_DRIVEABLE", function() return drives end)
  drives = false tick() T.ok("the engine is dead: they wait a little", ride() == r and r.stuck ~= nil, "") drives = true tick() T.ok("it runs again", r.stuck == nil, "") drives = false tick() r.stuck = vh.ticks() - 31000 tick()
  T.ok("after half a minute they pay their part and go", ride() == nil and math.abs(got_() - r.fare / 2) <= 2 and T.sent("job_over") == 0 and T.told("This car goes nowhere"), "$" .. got_() .. " of $" .. r.fare)
  drives = true r = on_the_way() T.emit("car_state", {from = "car-care", wheel = true, fuels = true, fuel = 0}) T.wait(60) tick() T.ok("an empty tank", r.stuck ~= nil, "") r.stuck = vh.ticks() - 31000 tick() T.ok("the same", ride() == nil and T.told("No petrol"), T.notices())
  r = on_the_way() T.emit("car_state", {from = "car-care", wheel = true, fuels = false, fuel = 0}) T.wait(60) tick() T.ok("fuel is switched off: an empty tank is none", r.stuck == nil, "")
  T.set("shift", true) T.mark() T.emit("licence", {kinds = {car = "suspended"}}) T.till(3000, function() return ride() == nil end) T.wait(60)
  T.ok("the licence is gone: the office rings, they pay their part", ride() == nil and T.need("shift") == false and panel("call") and T.panel().text:find("Come back when you have your licence", 1, true) ~= nil and got_() > 0 and T.sent("job_over") == 0, T.notices()) T.answer("yes") T.wait(2500) T.ok("once", T.panel() == nil, "")
  T.set("shift", true) T.till(3000, function() return T.panel() ~= nil end) T.ok("on shift without a passenger, too", T.need("shift") == false and panel("call") ~= nil, "") T.answer("no") T.emit("licence", {kinds = {car = "valid"}}) T.wait(60)
end)

T.case("a storm, and who rides along", function()
  local r = on_the_way() local usual = r.fare T.emit("with_ask", {}) T.wait(60) local n, v = T.sent("with") T.ok("the others hear that somebody rides along", v.kind == "fare" and v.n == 1 and v.seats == 1, tostring(v.n)) T.need("clear")() T.wait(60) n, v = T.sent("with") T.ok("and that they got out", v.n == 0, tostring(v.n))
  T.set("shift", true) T.emit("storm_state", {state = "on", name = "storm", level = 1}) T.wait(60) T.ok("on shift you hear of the rush", T.told("the phones do not stop"), T.notices()) T.set("shift", false)
  T.slide("Break between two fares", 100) luck(.5) T.need("clear")() r = board() T.near("four tenths more", r.fare / usual, 1.4, .02) r.sayAt = 1 tick() T.ok("drive slowly, please", T.told("Drive slowly, please"), T.notices()) speed = 30 local was = r.comfort tick() T.ok("fast in a storm: they mind", r.comfort < was, "") speed = 0
  T.need("clear")() T.near("half the break", T.need("nextFare") - vh.ticks(), 50000, 1500) T.emit("storm_state", {state = "over", name = "storm", level = 1}) T.wait(60) r = board() T.ok("over: as before", r.fare == usual, "$" .. r.fare) T.need("clear")() T.near("the break, too", T.need("nextFare") - vh.ticks(), 100000, 2500)
end)

-- ---------------------------------------------------------------- something on the back seat (lost.lua)
T.case("something left on the back seat", function()
  stage() local S = T.need("S") local day, quiet = 100, false T.keep(S) S.day = function() return day end S.mayCall = function() return not quiet end S.seen = function() return false end S.hour = function() return 10 end
  T.keep(T.need("cfg")) T.need("cfg").lost = true
  local function gone() for _, k in ipairs({"got", "q", "coming", "talking", "askedNear", "toldOn"}) do T.set(k, nil, "=lost") end for _, k in ipairs({"lost", "lost_day", "lost_friend"}) do vh.store.delete(k) end end gone() T.later(gone)
  local L = T.need("L") local function look(ms) T.wait(ms or 1100) end
  local function left(v) luck(v or 0) local r = board() drive(r, 0) return L.has() end
  local g = left() T.ok("after an ordinary fare something stays on the seat", g ~= nil and g.state == "seat" and g.x > 1000 and vh.store.get("lost").thing == g.thing, T.notices())
  T.mark() look() T.ok("the same day nobody rings", T.panel() == nil, "") day = 101 quiet = true look() T.ok("nor when it is no time for it", T.panel() == nil, "") quiet = false look()
  T.ok("the next day they ring", T.panel() ~= nil and T.panel().kind == "call" and T.panel().text:find("the taxi from yesterday", 1, true) ~= nil, T.panel() and T.panel().text) T.mark() T.answer("yes") T.wait(60) local n, v = T.sent("guide_to") T.ok("yes: the way there", g.state == "bring" and n == 1 and v.x == g.x, T.notices())
  sits[id(me())] = nil put(me(), g.x + 60, g.y) T.till(5000, function() return T.get("q", "=lost") ~= nil end) local q = T.get("q", "=lost") if not q then return T.game("they wait there", false, T.notices()) end T.ok("they wait there and look the same", S.keep(q.ped) == g.look, tostring(g.look))
  put(me(), g.x + 2, g.y) local rated = T.need("rated") T.purse(1000) T.mark() T.answer("use") T.wait(60) T.ok("they talk", T.panel() and T.panel().kind == "talk" and T.panel().text:find("You really came", 1, true) ~= nil, "") T.answer("gladly") T.wait(60)
  n, v = T.sent("deed") T.ok("given back: something for you, five stars, people talk", got_() >= 60 and T.need("rated") == rated + 1 and n == 1 and v.points == 1 and L.has() == nil and vh.store.get("lost") == nil and T.sent("guide_off") == 1, "$" .. got_())
  day = 102 sits[id(me())] = taxi T.ok("not again within three days", left() == nil, "") day = 104 T.ok("not every time", left(.9) == nil, "") g = left() T.ok("but then", g ~= nil, "") day = 105 look() T.answer("no") T.wait(60) T.ok("no: the lost property office", L.has() == nil and T.panel() == nil, "")
  day = 110 g = left() day = 111 look() T.answer("yes") T.wait(60) day = 113 T.mark() look() T.ok("too late", L.has() == nil and T.told("too late"), T.notices()) day = 120 g = left() day = 121 look() T.answer("yes") T.fakeVh("spawn_ped", function() return nil end) sits[id(me())] = nil put(me(), g.x + 5, g.y) look(2300)
  T.ok("nobody can stand there: it goes without them", T.panel() and T.panel().kind == "talk", "") T.mark() T.answer("nothing") T.wait(60) n, v = T.sent("deed") T.ok("for nothing: a good name, and somebody who tells others", v.points == 2 and L.friend() == true and L.has() == nil, T.notices())
end)

T.case("somebody told others about you", function()
  stage() local S = T.need("S") T.keep(S) S.day = function() return 200 end T.keep(T.need("cfg")) T.need("cfg").lost = true vh.store.set("lost_friend", 199) T.set("toldOn", nil, "=lost") T.later(function() vh.store.delete("lost_friend") vh.store.delete("lost_day") vh.store.delete("lost") T.set("got", nil, "=lost") end)
  luck(.9) T.mark() local r = board() T.ok("the next passenger says so", T.told("The one that brings things back"), T.notices()) drive(r, 0) T.mark() board() T.ok("once a day", not T.told("brings things back"), T.notices())
  S.day = function() return 206 end T.set("toldOn", nil, "=lost") T.need("clear")() T.ok("for a week", T.need("L").friend() == false, "") T.need("cfg").lost = false vh.store.set("lost_friend", 206) T.ok("switched off: nothing of it", T.need("L").friend() == false, "")
end)
