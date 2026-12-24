-- Test of Courier jobs (docs/mod-tests.md): the four kinds of parcel, handing over, every way to lose one, the row of punctual
-- deliveries, tours, and each slider.
local WANDER, STILL, RAISE = "TASK::TASK_WANDER_STANDARD", "TASK::TASK_STAND_STILL", "PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL"
local STANDARD, EXPRESS, FRAGILE, HOT = 1, 2, 3, 4

-- The stage. Customers and cars are real ones, put beside you whatever place the mod asks for, and deleted after the case.
-- Where they are, what they sit in and who is dead is the test's word, so nobody has to drive; tasks and stars are only noted.
local at, sits, dead, let, got, stars, body, marks, goal
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.wait(ms or 100) end
local function job() return T.get("job") end
local function luck(v)                                        -- math.random answers v (0 to just below 1) of its range
  local was = math.random
  math.random = function(a, b) if not a then return v end if not b then a, b = 1, a end return a + math.floor(v * (b - a + 1)) end
  T.later(function() math.random = was end)
end
local function stage(kind)
  at, sits, dead, let, got, stars, body, marks, goal = {}, {}, {}, {}, {}, 0, 1.0, 0, {x = 1000, y = 0, z = 0}
  local home, delete, add, remove = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.delete, vh.marker_add, vh.marker_remove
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
  T.fakeVh("marker_remove", function(...) marks = marks - 1 return remove(...) end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 5}, 0 end)
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return dead[id(e)] == true end)
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return sits[id(p)] end)
  T.fake("PED::IS_PED_ON_FOOT", function(p) return sits[id(p)] == nil end)
  T.fake("VEHICLE::GET_VEHICLE_BODY_HEALTH", function() return body end)                  -- 0 to 1, as the game answers
  T.fake("MAP::_GET_WAYPOINT_COORDS", function() return goal end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.fake(RAISE, function(_, n) stars = n end)
  T.fake(WANDER, nil) T.fake(STILL, nil)
  T.later(function() for _, e in ipairs(got) do delete(e) end end)
  T.later(function() T.need("clear")() T.set("tour", nil) T.set("streak", 0) end)
  T.set("streak", 0) T.purse(1000)
  for _, row in ipairs({"Fetch the goods first", "Customers with their ways"}) do T.toggle(row, false) end      -- what came with 0.5.0 has its own cases
  T.slide("Somebody comes after hot goods", 0)
  T.choose("Kind of parcel", kind or STANDARD)
end
local function take() put(me(), 0, 0) T.press("Take a parcel to my waypoint") return job() end
local function go(away) local j = job() put(me(), j.x + away, j.y) tick() end    -- to so many metres from the address
local function deliver() go(50) go(2) end
local function car() return vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) end

T.case("a parcel from the office to the door", function()
  stage()
  T.mark()
  local j = take()
  local pay = j.pay
  T.ok("the parcel is yours", T.told("standard parcel for your waypoint, 1.0 km away - $" .. pay) and marks == 1, T.notices())
  T.ok("the panel", T.says("Parcel"):find("Standard, ", 1, true) == 1 and T.says("Goes to") == "your waypoint, 1.0 km" and T.says("Pays") == "$" .. pay, T.says("Parcel") .. "; " .. T.says("Goes to") .. "; " .. T.says("Pays"))
  go(80) T.ok("80 m away: nobody there yet", not j.recipient, T.says("Goes to"))
  go(50) T.ok("50 m away: the customer steps out", j.recipient ~= nil and T.told("the customer is waiting") and T.called(STILL) == 1, T.notices())
  go(10) T.ok("10 m away: not handed over", job() ~= nil and T.purse() == 1000, T.says("Goes to"))
  sits[id(me())] = car() go(1)
  T.ok("beside them in the car: not handed over", job() ~= nil and T.purse() == 1000, T.says("Parcel"))
  sits[id(me())] = nil
  local done = T.need("done")
  T.mark() go(2)
  T.ok("on foot: delivered and paid", job() == nil and T.purse() == 1000 + pay and T.told("delivered - $" .. pay) and T.sent("courier_delivered") == 1, T.notices())
  T.ok("the customer walks off, the marker goes", T.called(WANDER) == 1 and let[id(j.recipient)] and marks == 0, T.effects())
  T.ok("counted", T.need("done") == done + 1 and T.says("In a row") == "1 (+5 % pay)" and T.says("Parcel") == "None", T.says("Delivered") .. "; " .. T.says("In a row"))
end)

T.case("four kinds: pay and time", function()
  stage()
  local pay, time = {}, {}
  for i, name in ipairs({"Standard", "Express", "Fragile", "Hot goods"}) do
    T.choose("Kind of parcel", i)
    local j = take()
    pay[i], time[i] = j.pay, (j.due - vh.ticks()) / 1000
    T.value(name, "$" .. pay[i] .. ", " .. math.floor(time[i]) .. " s")
    T.need("clear")()
  end
  T.near("Express: 1.6 times the pay", pay[EXPRESS] / pay[STANDARD], 1.6, .01)
  T.near("Express: 60 % of the time", time[EXPRESS] / time[STANDARD], .6, .02)
  T.ok("Fragile pays more too", pay[FRAGILE] > pay[STANDARD], "$" .. pay[FRAGILE] .. " instead of $" .. pay[STANDARD])
  T.near("Hot goods: double pay", pay[HOT] / pay[STANDARD], 2, .01)
end)

T.case("no parcel for you", function()
  stage()
  goal = {x = 0, y = 0, z = 0} T.mark() take()
  T.ok("no waypoint", job() == nil and T.told("set a waypoint"), T.notices())
  goal = {x = 150, y = 0, z = 0} T.mark() take()
  T.ok("150 m: too close", job() == nil and T.told("at least 200 m"), T.notices())
  goal = {x = 205, y = 0, z = 0} take()
  T.ok("205 m: that will do", job() ~= nil, T.says("Goes to"))
  for _, b in ipairs({"Take a parcel to my waypoint", "Let the office choose the address", "Drive a tour"}) do
    local j = job() T.mark() T.press(b)
    T.ok(b .. ": one parcel at a time", job() == j and not T.get("tour") and T.told("already have a parcel"), T.notices())
  end
  T.press("Give the parcel back") T.mark() T.press("Give the parcel back")
  T.ok("nothing to give back", T.told("no parcel"), T.notices())
end)

T.case("a row of punctual deliveries", function()
  stage()
  local first
  for _, s in ipairs({0, 1, 5, 10, 15}) do
    T.set("streak", s)
    local pay = take().pay
    first = first or pay
    T.near(s .. " in a row: " .. 5 * math.min(10, s) .. " % more", pay / first, 1 + .05 * math.min(10, s), .01)
    T.need("clear")()
  end
  T.ok("the panel stops at 50 %", T.says("In a row") == "15 (+50 % pay)", T.says("In a row"))
  local function lose(what, text, how)
    T.set("streak", 4) T.purse(1000) take() T.mark() how() tick()
    T.ok(what .. ": no pay, the row starts again", job() == nil and T.purse() == 1000 and T.told(text) and T.says("In a row") == "0 (+0 % pay)" and marks == 0, T.notices())
  end
  lose("too late", "too late", function() job().due = vh.ticks() - 1 end)
  lose("given back", "given back", function() T.press("Give the parcel back") end)
  lose("the customer is dead", "can't take it any more", function() go(50) dead[id(job().recipient)] = true end)
  lose("you are down", "you are down", function() dead[id(me())] = true end)
  dead = {}
end)

T.case("fragile: every bump counts", function()
  stage(FRAGILE)
  local j = take()
  sits[id(me())] = car() tick()
  local text, line = T.task("parcel")
  T.ok("a parcel in one piece", j.state == 100 and line ~= nil and line.right == "$" .. j.pay .. "   100 %", text)
  for _, b in ipairs({{.99, 98}, {.90, 80}, {.75, 50}}) do    -- the parcel loses twice what the vehicle loses
    body = b[1] T.mark() tick()
    T.ok(string.format("vehicle at %.0f %%: parcel at %d %%", b[1] * 100, b[2]), math.abs(j.state - b[2]) <= 1 and T.told("the parcel is at " .. j.state), T.notices())
  end
  text, line = T.task("parcel") T.ok("the line at the top says so", line ~= nil and line.right == "$" .. j.pay .. "   " .. j.state .. " %", text)
  body = 1.0 tick()
  T.ok("a repair does not mend it", j.state < 52, j.state .. " %")
  sits[id(me())] = car() body = .4 tick()
  T.ok("another car, dented already: nothing lost", j.state > 48, j.state .. " %")
  local pay = math.floor(j.pay * j.state / 100)
  T.ok("the panel shows what it is still worth", T.says("Pays") == "$" .. pay, T.says("Pays"))
  sits = {} deliver()
  T.ok("half a parcel, half the pay", T.purse() == 1000 + pay and T.told("parcel at " .. j.state .. " %"), T.notices())
  body = 1.0 T.purse(1000) take() sits[id(me())] = car() tick()
  body = .45 T.mark() tick()
  T.ok("broken: no pay", job() == nil and T.purse() == 1000 and T.told("the parcel is broken"), T.notices())
  T.choose("Kind of parcel", STANDARD)
  body = 1.0 local k = take() tick() body = .3 tick()
  T.ok("a standard parcel does not mind", job() == k and k.state == 100, T.says("Pays"))
end)

T.case("hot goods and the police", function()
  stage(HOT)
  T.slide("Police tip-off with hot goods", 0) luck(0)
  T.ok("0 %: nobody calls the police", not take().tipAt, "") T.need("clear")()
  T.slide("Police tip-off with hot goods", 100) luck(.999)
  local j = take()
  T.ok("100 %: somebody will", j.tipAt ~= nil and j.tipAt - vh.ticks() >= 14000 and j.tipAt - vh.ticks() <= 60000, j.tipAt and math.floor((j.tipAt - vh.ticks()) / 1000) .. " s from now")
  j.tipAt = 0 T.mark() tick()
  T.ok("the tip: one star", stars == 1 and T.told("tipped off the police"), T.notices())
  go(50) T.mark() go(2) go(2)
  T.ok("no police at the door", job() == j and T.purse() == 1000 and T.told("not with the police behind you"), T.notices())
  T.ok("said once", T.notices():lower():find("not with the police.*not with the police") == nil, T.notices())
  stars = 0 tick()
  T.ok("lost them: double pay", job() == nil and T.purse() == 1000 + j.pay, T.notices())
  stars = 3 j = take() j.tipAt = 0 T.mark() tick()
  T.ok("wanted already: the tip changes nothing", stars == 3 and T.called(RAISE) == 0, stars .. " stars")
  T.choose("Kind of parcel", STANDARD) T.need("clear")() T.purse(1000) take() deliver()
  T.ok("a standard parcel is taken with stars too", T.purse() > 1000, T.notices())
end)

T.case("a tour of three", function()
  stage()
  T.fakeVh("road_near", function() return {x = at[id(me())].x + 1000, y = at[id(me())].y, z = 5}, 0 end)
  local places = T.need("PLACES")
  luck(.4) T.set("PLACES", {{"far away", 90000, 90000, 5}})   -- every stop 1000 m on, so that only the bonus differs
  T.later(function() T.set("PLACES", places) end)
  T.slide("Stops on a tour", 3) T.set("bestTour", 0)
  T.mark() T.press("Drive a tour")
  T.ok("the first of three", T.get("tour") ~= nil and T.told("stop 1 of 3"), T.notices())
  T.wait(100)
  local base, sum = nil, 0
  for i = 1, 3 do
    local pay = job().pay
    base = base or pay
    T.near("stop " .. i .. ": 10 % more for the tour, 5 % for the row", pay / base, 1 + .15 * (i - 1), .01)
    local text, line = T.task("parcel")
    T.ok("the clock counts the stops: " .. i, line ~= nil and line.left == "Parcel " .. i .. " of 3" and line.right == "$" .. pay, text)
    sum = sum + pay
    T.mark() deliver()
    if i < 3 then
      T.ok("the next address is on its way", job() == nil and T.says("Parcel") == "Next address coming", T.says("Parcel"))
      T.ok("and comes", T.till(4000, function() return job() ~= nil end), T.notices())
      T.wait(100)
    end
  end
  T.ok("the tour is over", T.get("tour") == nil and T.told("the tour brought $" .. sum) and T.purse() == 1000 + sum and T.says("Best tour") == "$" .. sum, T.notices())
  T.wait(2700) T.ok("no fourth stop", job() == nil, T.says("Parcel"))
end)

T.case("a tour that fails", function()
  stage()
  for _, s in ipairs({2, 6}) do
    T.slide("Stops on a tour", s) T.key("Drive a tour")
    T.ok(s .. " stops", T.need("tour").left == s - 1, T.says("Goes to"))
    T.need("clear")() T.set("tour", nil)
  end
  T.slide("Stops on a tour", 3) T.set("bestTour", 0)
  T.press("Drive a tour") local first = job().pay deliver()
  T.till(4000, function() return job() ~= nil end)
  job().due = vh.ticks() - 1 T.mark() tick()
  T.ok("one failed stop ends the tour", T.get("tour") == nil and T.told("the tour brought $" .. first), T.notices())
  T.ok("what it brought still counts as the best", T.says("Best tour") == "$" .. first, T.says("Best tour"))
  T.press("Drive a tour") deliver()
  T.mark() T.press("Drive a tour")                            -- between two stops: neither a new tour nor a parcel to give back
  T.ok("between two stops: no second tour", T.need("tour").sum > 0, T.notices())
  T.mark() T.press("Give the parcel back") T.wait(2700)
  T.ok("between two stops: giving back ends the tour", T.get("tour") == nil and job() == nil, T.says("Parcel"))
end)

T.case("where the office sends you", function()
  stage()
  T.mark() T.key("Let the office choose")
  T.ok("the key brings a parcel", job() ~= nil and T.told("Courier: standard parcel for"), T.notices())
  T.need("clear")()
  for _, km in ipairs({1, 5, 10}) do
    T.slide("Longest way", km)
    local least, most, names = 1e9, 0, {}
    for i = 0, 9 do
      luck(i / 10) T.press("Let the office choose the address")
      local d = math.sqrt(job().x ^ 2 + job().y ^ 2)
      least, most, names[job().name] = math.min(least, d), math.max(most, d), true
      T.need("clear")()
    end
    local n = 0 for _ in pairs(names) do n = n + 1 end
    T.ok("at most " .. km .. " km", least > 200 and most <= km * 1000, string.format("%.0f to %.0f m, %d different addresses", least, most, n))
    T.ok("and not always the same", n >= 2, n .. " different addresses")
  end
end)

T.case("the named goals", function()
  stage()
  local places = T.need("PLACES")
  T.ok("goals.txt gives fourteen, each with a name and a place", #places == 14 and places[2][1] == "the Y Hotel" and places[2][2] == 1958.1 and places[14][4] == 2, #places .. " goals")
  T.later(function() T.set("PLACES", places) end)
  local here = {{"the north gate", 0, 2000, 5}}
  T.set("PLACES", here) T.set("last", nil) T.slide("Longest way", 5)
  local road, asked = {x = 40, y = 2000, z = 6}, 0
  T.fakeVh("road_near", function() asked = asked + 1 return road, 90 end)          -- a road that runs west
  T.press("Let the office choose the address")
  local j = job()
  T.ok("the goal is 5 m beside the road", j.name == "the north gate" and math.abs(j.x - 40) < .01 and math.abs(j.y - 2005) < .01 and j.z == 6, string.format("%.1f, %.1f", j.x, j.y))
  asked = 0 put(me(), 0, 1690) tick() T.ok("310 m away: nothing is asked", asked == 0 and marks == 1, asked .. " times")
  road = {x = 46, y = 2000, z = 6} put(me(), 40, 1720) tick() tick()
  T.ok("near: asked once, 6 m off is no reason to move it", asked == 1 and math.abs(j.x - 40) < .01, asked .. " times, x " .. j.x)
  T.need("clear")() T.set("last", nil) road = nil put(me(), 0, 0)
  T.press("Let the office choose the address") j = job()
  T.ok("no road known: the place itself", j.x == 0 and j.y == 2000, string.format("%.1f, %.1f", j.x, j.y))
  local before = marks
  road = {x = 60, y = 2000, z = 6} put(me(), 0, 1720) tick()
  T.ok("near it the road is known: the marker moves there", j == job() and math.abs(j.x - 60) < .01 and math.abs(j.y - 2005) < .01 and marks == before, string.format("%.1f, %.1f", j.x, j.y))
  T.need("clear")() T.set("last", nil) road = {x = 81, y = 2000, z = 6} put(me(), 0, 0)
  T.press("Let the office choose the address")
  T.ok("a road 81 m off is not its road", job().x == 0, tostring(job().x))
  T.need("clear")() road = nil T.mark()
  T.press("Let the office choose the address")
  T.ok("never the same one twice in a row, and no address: it says so", job() == nil and T.told("no address in reach"), T.notices())
  T.set("PLACES", {}) T.mark() T.press("Drive a tour")
  T.ok("an empty list and no road: no tour is left hanging", job() == nil and T.get("tour") == nil and T.told("no address in reach"), T.notices())
  road = {x = 0, y = 900, z = 5} T.press("Let the office choose the address")
  T.ok("an empty list: a street corner", job() ~= nil and job().name == "someone in the street" and math.abs(job().y - 905) < .01, T.notices())
end)

T.case("time, pay and the clock", function()
  stage()
  local j = take()
  local pay, time = j.pay, j.due - vh.ticks()
  T.need("clear")()
  for _, p in ipairs({25, 300}) do
    T.slide("Pay", p) T.near("Pay " .. p .. " %", take().pay / pay, p / 100, .01) T.need("clear")()
  end
  T.slide("Pay", 100)
  for _, p in ipairs({50, 200}) do
    T.slide("Time they give you", p) T.near("Time " .. p .. " %", (take().due - vh.ticks()) / time, p / 100, .02) T.need("clear")()
  end
  j = take() T.wait(100)
  local text, line = T.task("parcel")
  local min, sec = (line and line.mid or ""):match("^(%d+):(%d%d)$")
  T.ok("the clock runs", min and math.abs(min * 60 + sec - (j.due - vh.ticks()) // 1000) <= 1 and line.left == "Parcel" and line.right == "$" .. j.pay and not line.warn, text)
  j.due = vh.ticks() + 25000 T.wait(100) text, line = T.task("parcel") T.ok("25 seconds left: no warning yet", line ~= nil and not line.warn, text)
  j.due = vh.ticks() + 15000 T.wait(100) text, line = T.task("parcel") T.ok("the last 20 seconds warn", line ~= nil and line.warn and line.mid:find("^0:1%d$") ~= nil, text)
  T.toggle("Show the clock while I deliver", false) T.wait(1200)
  T.ok("switched off: no clock", job() == j and T.task("parcel") == nil, T.task("parcel") or "nothing")
  T.toggle("Show the clock while I deliver", true) T.wait(100) T.ok("switched on again: there it is", T.task("parcel") ~= nil, T.task("parcel"))
  T.press("Give the parcel back") T.wait(1200) T.ok("no parcel, no clock", T.task("parcel") == nil, T.task("parcel") or "nothing")
  T.set("streak", 0) take()
  T.fakeVh("units", function() return "imperial" end)
  T.ok("miles for who drives in miles", T.says("Goes to") == "your waypoint, 0.6 mi", T.says("Goes to"))
end)

T.case("nobody steps out, or nobody pays", function()
  stage()
  T.fakeVh("spawn_ped", function() end)
  local pay = take().pay
  go(50) T.ok("no customer can be spawned", job() ~= nil and not job().recipient, T.says("Goes to"))
  go(10) T.ok("10 m from the spot: not yet", job() ~= nil, T.says("Goes to"))
  go(4) T.ok("reaching the spot on foot is enough", job() == nil and T.purse() == 1000 + pay, T.notices())
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  local earned = T.need("earned")
  take() go(50) T.mark() go(4)
  T.ok("a full wallet: it says so and counts nothing", T.told("not paid - the wallet is full") and T.need("earned") == earned, T.notices())
end)

-- ------------------------------------------------------------------ since 0.5.0
local function rankOf(n) local was = T.need("done") T.later(function() T.set("done", was) end) T.set("done", n) end
local function fetching(goods, size, staged)                  -- a shop of the test, 300 m off
  if not staged then stage() end T.toggle("Fetch the goods first", true)
  local real = T.need("SHOPS")
  local x = {name = "Test shop", x = 0, y = 300, z = 5}
  T.set("SHOPS", {food = {x}, shop = {x}, electronics = {x}, pharmacy = {x}}) T.later(function() T.set("SHOPS", real) end)
  T.choose("Goods", goods or 1) T.choose("Size of the goods", size or 1)
end
local function load(there)                                    -- stand at the shop until it is loaded
  local j = job() put(me(), j.from.x + (there or 2), j.from.y) tick() T.wait(2100) tick() return j
end
local FOOD, SHOP, ELECTRONICS, MEDICINE = 2, 3, 4, 5

T.case("fetch it first", function()
  stage() local plain = take().pay T.need("clear")()
  fetching(SHOP, 2, true)
  local n = 0 for _, l in pairs(T.need("SHOPS")) do n = n + #l end
  T.mark() local j = take()
  T.ok("first the shop", j.from ~= nil and j.from.name == "Test shop" and marks == 1 and T.says("Fetch at"):find("^Test shop, ") ~= nil and T.says("Goods") == "Shop goods, small: nothing special", T.says("Fetch at") .. "; " .. T.says("Goods"))
  T.near("the way there is paid", j.pay, plain + 30, 2)
  T.wait(1700) T.ok("it says where and what", T.told("fetch it at Test shop, 30"), T.notices())
  local _, line = T.task("parcel") T.ok("the line at the top, too", line ~= nil and line.left == "Fetch: Test shop", line and line.left)
  put(me(), j.from.x + 20, j.from.y) tick() T.wait(2200) tick() T.ok("20 m off: nothing is loaded", j.from ~= nil, T.says("Fetch at"))
  T.mark() load() T.ok("two seconds there: loaded, on to the customer", j.from == nil and T.told("loaded - now to your waypoint") and marks == 1, T.notices())
  T.purse(1000) deliver() T.ok("delivered and paid", job() == nil and T.purse() == 1000 + j.pay, T.notices())
  T.need("clear")() T.set("SHOPS", {food = {}, shop = {}, electronics = {}, pharmacy = {}}) j = take()
  T.ok("no shop near: you have it at once", j.from == nil and j.pay == math.floor(plain * 1.05), "$" .. j.pay)
end)

T.case("goods with a nature", function()
  fetching(SHOP, 2) local j = take() local pay, time = j.pay, j.due - vh.ticks() T.need("clear")()
  T.choose("Goods", MEDICINE) j = take()
  T.ok("medicine: more pay, less time", j.pay > pay * 1.35 and j.due - vh.ticks() < time * .85, "$" .. j.pay .. ", " .. (j.due - vh.ticks()) // 1000 .. " s instead of " .. time // 1000)
  T.need("clear")() T.choose("Goods", FOOD) j = take() load()
  T.ok("food is fresh at first", j.freshTill ~= nil and j.freshTill - vh.ticks() > 140000 and j.state == 100, j.state .. " %")
  j.freshTill = 0 tick() T.ok("then it gets cold", j.state == 99, j.state .. " %")
  j.state = 91 j.freshTill = 0 T.mark() tick() T.ok("at 90 % it says so", T.told("the food gets cold"), T.notices())
  j.state = 50 j.freshTill = 0 tick() T.ok("never below half", j.state == 50, j.state .. " %")
  T.need("clear")() T.choose("Goods", ELECTRONICS) j = take() load() sits[id(me())] = car() tick() body = .9 T.mark() tick()
  T.ok("electronics feel every knock", math.abs(j.state - 80) <= 1 and T.told("careful"), j.state .. " %")
end)

T.case("size and vehicle", function()
  fetching(SHOP, 4)
  local model = "Sultan (sultan)" T.fakeVh("model_name", function() return model, "vehicle" end)
  rankOf(0) T.ok("rank 1: small things only", take().size.label == "Small", T.says("Goods")) T.need("clear")()
  rankOf(8) T.ok("rank 2: large ones", take().size.label == "Large", T.says("Goods")) T.need("clear")()
  rankOf(20) local j = take() T.ok("rank 3: a pallet", j.size.label == "A pallet", T.says("Goods"))
  T.set("lastCar", car()) T.mark() load() T.ok("a pallet does not fit into a car", j.from ~= nil and T.told("does not fit"), T.notices())
  local pay = j.pay model = "Burrito (burrito)" tick() T.wait(2100) tick() T.ok("a van will do", j.from == nil and j.pay == pay and not j.rightCar, "$" .. j.pay)
  for i, m in ipairs({"Manchez (manchez)", "Burrito (burrito)", "Benson (benson)"}) do
    T.need("clear")() T.choose("Size of the goods", i + 1) model = m j = take() pay = j.pay load()
    T.ok(m .. ": the right one, 40 % more", j.rightCar and j.pay == math.floor(pay * 1.4), "$" .. pay .. ", then $" .. j.pay)
  end
  T.set("lastCar", nil)
end)

T.case("customers with their ways", function()
  stage() luck(.99) T.toggle("Customers with their ways", true)
  local function door(way) local j = take() j.way = way T.purse(1000) go(50) T.mark() go(2) return j end
  local j = door("look")
  T.ok("one wants to look first", job() == j and T.panel() ~= nil and T.panel().name == "Customer", T.panel() and T.panel().text)
  T.shot("customer") T.answer("yes") tick()
  T.ok("all in order: five stars", job() == nil and T.told("All in order") and T.told("5 of 5 stars"), T.notices())
  j = door("look") j.state = 80 T.answer("yes") tick() T.ok("a dent: 10 % less", j.state == 70 and T.told("a little less"), T.notices())
  j = door("look") T.answer("no") tick() T.ok("no time for them: a star less", job() == nil and T.told("4 of 5 stars"), T.notices())
  j = door("look") T.answer(nil, "timeout") tick() T.ok("no answer: a star less", job() == nil and T.told("4 of 5 stars"), T.notices())
  j = door("neighbour") T.ok("not at home: the neighbour, 20 m on", job() == j and T.told("the neighbour takes it") and math.abs(math.sqrt((j.x - 1000) ^ 2 + j.y ^ 2) - 20) < 1 and marks == 1, T.notices())
  go(18) go(2) T.ok("and takes it", job() == nil and T.told("delivered"), T.notices())
  local pay j = take() j.way, pay = "wrong", j.pay local due = j.due go(50) T.mark() go(2)
  T.ok("the wrong house: further on, more pay and time", job() == j and T.told("further on") and j.pay == math.floor(pay * 1.15) and j.due == due + 45000, T.notices())
  go(50) go(2) T.ok("then it is right", job() == nil and T.told("delivered"), T.notices())
end)

T.case("stars and tips", function()
  stage() luck(.99) T.toggle("Customers with their ways", true)
  local rate, j = T.need("rating"), take() j.way = "here"
  local function r(state, left, faults, rude) j.state, j.faults, j.rude = state, faults, rude return rate(j.due - left * 1000) end
  for _, v in ipairs({{100, 60, 0, false, 5}, {79, 60, 0, false, 4}, {49, 60, 0, false, 3}, {100, 10, 0, false, 4}, {100, 60, 1, false, 4}, {100, 60, 7, false, 3}, {100, 60, 0, true, 4}, {20, 5, 3, true, 1}}) do
    T.ok(string.format("%d %%, %d s left, %d faults%s: %d stars", v[1], v[2], v[3], v[4] and ", rude" or "", v[5]), r(v[1], v[2], v[3], v[4]) == v[5], r(v[1], v[2], v[3], v[4]) .. " stars")
  end
  j.state, j.faults, j.rude = 100, 0, false
  T.mark() T.emit("traffic_offence", {what = "redlight"}) T.wait(100) tick() T.ok("a red light", j.faults == 1 and T.told("against the law"), T.notices())
  T.emit("traffic_offence", {what = "redlight"}) T.wait(100) tick() T.ok("the same one is not counted twice", j.faults == 1, j.faults .. " faults")
  T.purse(1000) deliver() T.ok("four stars, no tip", T.told("4 of 5 stars") and T.purse() == 1000 + j.pay, T.notices())
  j = take() j.way = "here" T.purse(1000) T.mark() deliver()
  T.ok("five stars, a tip", T.told("5 of 5 stars and a $") and T.purse() == 1000 + j.pay + math.floor(j.pay * .3), T.notices())
  T.ok("the panel shows the average", T.says("Rating"):find("of 5 stars") ~= nil, T.says("Rating"))
  local since = 9000 T.fake("PLAYER::_0x1AD78A0216DC5A93", function() return since end) T.fake("_UNNAMED::_0x0E2EAF351DD42328", function() return -1.0 end)
  j = take() j.way = "here" sits[id(me())] = car() tick() T.wait(15100) since = 300 tick()
  T.ok("without Traffic rules the game itself is asked", j.faults == 1, j.faults .. " faults")
  sits = {}
end)

T.case("somebody comes after hot goods", function()
  stage(HOT) luck(.3) T.fake("ENTITY::IS_ENTITY_ON_SCREEN", false)
  T.fake("TASK::TASK_VEHICLE_CHASE", nil) T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) sits[id(p)] = c end) T.fake("TASK::TASK_VEHICLE_DRIVE_WANDER", nil)
  T.fakeVh("world_to_screen", function() end) T.fakeVh("mission", function() return false end)
  T.slide("Somebody comes after hot goods", 100) local j = take() T.ok("it is planned", j.chaseAt ~= nil and j.chaseAt - vh.ticks() >= 29000, "in " .. (j.chaseAt - vh.ticks()) // 1000 .. " s")
  T.slide("Somebody comes after hot goods", 0) T.need("clear")() T.ok("0 %: never", take().chaseAt == nil, "nobody")
  j = job() T.mark() T.emit("uninvited", {from = "crew"}) T.wait(100) T.need("chase")() T.ok("somebody else came just now: nobody", T.get("chaser") == nil, "nobody")
  local S = T.need("S") local may = S.mayCall S.mayCall = function() return S.free() end T.later(function() S.mayCall = may end)
  stars = 1 T.need("chase")() T.ok("nor with the police after you", T.get("chaser") == nil, "nobody") stars = 0
  T.need("chase")() local c = T.get("chaser")
  T.ok("one car, about 110 m off", c ~= nil and T.called("TASK::TASK_VEHICLE_CHASE") == 1 and T.told("after your parcel"), T.notices())
  if not c then return end
  local away = math.sqrt(at[id(c.car)].x ^ 2 + at[id(c.car)].y ^ 2) T.near("its distance", away, 110, 5)
  local pay = j.pay put(c.q.ped, 40, 0) tick() T.wait(2500) T.ok("from 120 m on the stage would take them away: this one stays", T.get("chaser") == c and not let[id(c.q.ped)], "still there")
  put(c.q.ped, 300, 0) T.wait(2500) T.ok("300 m behind you, too", T.get("chaser") == c and not let[id(c.q.ped)], "still there")
  tick() c.far = vh.ticks() - 7000 T.mark() tick()
  T.ok("shaken off: 20 % more", T.get("chaser") == nil and j.pay == math.floor(pay * 1.2) and T.told("shaken off") and let[id(c.car)], T.notices())
  T.need("chase")() c = T.get("chaser") put(c.q.ped, 3, 0) tick() c.near = vh.ticks() - 3000 tick()
  T.ok("caught: they want it", T.panel() ~= nil and T.panel().name == "Thief", T.panel() and T.panel().text)
  T.answer("no") T.ok("never: you keep it", job() == j and T.get("chaser") == c, "still yours")
  c.asked = nil tick() T.set("streak", 0) T.mark() T.answer("yes") T.ok("handed over: gone, and they leave", job() == nil and T.get("chaser") == nil and T.told("in one piece") and stars == 0, T.notices())
  take() T.need("chase")() c = T.get("chaser") c.since = vh.ticks() - 181000 T.mark() tick() T.ok("after three minutes they give up", T.get("chaser") == nil and T.told("they gave up"), T.notices())
  T.need("chase")() T.need("clear")() T.ok("no parcel, nobody after you", T.get("chaser") == nil, "nobody")
end)

T.case("a road in two halves: the car after the parcel begins where its lane leads to you", function()
  stage(HOT) luck(.3)
  T.fake("TASK::TASK_VEHICLE_CHASE", nil) T.fake("PED::SET_PED_INTO_VEHICLE", function(p, c) sits[id(p)] = c end) T.fake("TASK::TASK_VEHICLE_DRIVE_WANDER", nil)
  T.fakeVh("world_to_screen", function() end) T.fakeVh("mission", function() return false end)
  local S = T.need("S") local may = S.mayCall S.mayCall = function() return S.free() end T.later(function() S.mayCall = may end)
  -- along y, 20 m apart: the right half leads north (0), the left one south (180). You stand at the right one.
  T.fakeVh("road_near", function(p) if p.x >= 0 then return {x = 10, y = p.y, z = 0}, 0 end return {x = -10, y = p.y, z = 0}, 180 end)
  local turned, log = nil, {}
  T.fake("ENTITY::SET_ENTITY_COORDS", function(e, p) put(e, p.x, p.y, p.z) end) T.fake("ENTITY::SET_ENTITY_HEADING", function(_, h) turned = h end)
  T.fake("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", true)
  T.fakeVh("log", function(text) log[#log + 1] = text end)
  local function begin()
    if T.get("chaser") then T.need("endChase")("over") end
    put(me(), 12, 0) T.need("chase")() return T.get("chaser")
  end
  local function off(c, x, y) put(c.q.ped, x, y) tick() c.far = vh.ticks() - 7000 tick() T.wait(100) end
  local j = take()
  for look = 0, 3 do
    T.fake("CAM::GET_GAMEPLAY_CAM_ROT", {x = 0, y = 0, z = look * math.pi / 2})
    local as = ", camera " .. look * 90
    local c = begin() if not T.ok("somebody comes" .. as, c ~= nil, T.notices()) then return end
    local a = at[id(c.car)] T.ok("first try: on your half, and the lane leads to you" .. as, a.x == 10 and a.y < -30 and a.y > -210, string.format("%.0f, %.0f", a.x, a.y))
    T.ok("distance and heading are in the log" .. as, log[#log]:find("comes after the parcel, %d+ m away, road 0%.00 rad") ~= nil, log[#log])
    local pay = j.pay T.mark() off(c, 10, -400)      -- it drives off all the same
    a = at[id(c.car)] T.ok("second try: the other half, from its own side" .. as, T.get("chaser") == c and a.x == -10 and a.y > 30 and a.y < 210, string.format("%.0f, %.0f", a.x, a.y))
    T.near("the other heading" .. as, math.cos(turned or 0), -1, 0.001)
    T.ok("after you again, and no bonus for that" .. as, T.called("TASK::TASK_VEHICLE_CHASE") == 1 and j.pay == pay and not T.told("shaken off"), T.notices())
    T.ok("that is in the log, too" .. as, log[#log]:find("put nearer, now %d+ m away, road 3%.14 rad") ~= nil, log[#log])
    off(c, -10, 500) T.ok("lost twice: they give up, no bonus" .. as, T.get("chaser") == nil and j.pay == pay and T.told("they gave up") and let[id(c.car)], T.notices())
  end
  local c, pay = begin(), j.pay put(me(), 12, 900) off(c, 10, 20)
  T.ok("it came to where you were: that is shaken off", T.get("chaser") == nil and j.pay == math.floor(pay * 1.2) and T.told("shaken off"), T.notices())
  c = begin() put(me(), 12, 3000) off(c, 10, -400) local a = at[id(c.car)]
  T.ok("put nearer somewhere else: your half again", T.get("chaser") == c and a.x == 10 and a.y < 3000 and a.y > 2790, string.format("%.0f, %.0f", a.x, a.y))
  T.need("endChase")("over") T.fakeVh("world_to_screen", function() return .5, .5 end) T.ok("only roads before your eyes: nobody", begin() == nil, "nobody")
end)

T.case("ranks and the firm", function()
  stage() local firm = T.need("firm") local my = firm.my T.keep(my)
  for _, r in ipairs({{0, 1}, {8, 2}, {20, 3}, {40, 4}, {70, 5}}) do rankOf(r[1]) T.ok(r[1] .. " parcels: rank " .. r[2], T.says("Rank"):find("^" .. r[2] .. " of 5") ~= nil, T.says("Rank")) end
  rankOf(7) T.mark() take() deliver() T.ok("a new rank says what it opens", T.told("New rank: Courier. Large goods"), T.notices())
  rankOf(39) my.open, my.drivers, my.till = false, 0, 0 T.purse(10000) T.mark() T.press("Open the firm") T.ok("rank 4 first", not my.open and T.told("rank 4"), T.notices())
  rankOf(40) T.press("Open the firm") T.ok("$4,000 and it is yours", my.open and T.purse() == 6000 and T.says("Your firm"):find("^0 of 1 drivers") ~= nil, T.says("Your firm"))
  T.ok("three regular customers, or as many as are near", #T.need("regulars") <= 3, #T.need("regulars") .. " customers")
  T.press("Hire a driver") T.ok("one driver, $600", my.drivers == 1 and T.purse() == 5400, "$" .. T.purse())
  T.mark() T.press("Hire a driver") T.ok("a second one only with rank 5", my.drivers == 1 and T.told("no room"), T.notices())
  rankOf(70) T.press("Hire a driver") T.ok("rank 5: two", my.drivers == 2, T.says("Your firm"))
  local day = T.need("S").day() luck(.5) my.day = day - 1 firm.settle()
  T.near("a day of two drivers", my.till, 2 * (900 - 350), 40)
  my.day, my.till, my.lived = day - 9, 0, 3 firm.settle() T.near("nine days away count as three", my.till, 6 * (900 - 350), 100)
  luck(0) my.day, my.till, my.lived = day - 1, 2000, 1 firm.settle() T.ok("a breakdown costs", my.till == 2000 - 2 * (350 + 250) and my.broken == 2, "$" .. my.till)
  T.purse(1000) T.mark() T.press("Fetch the takings") T.wait(100) local _, ev = T.sent("income")
  T.ok("the takings", T.purse() == 1800 and my.till == 0 and ev.kind == "shop", "$" .. T.purse())
  T.mark() T.emit("contacts_ask", {}) T.wait(100) _, ev = T.sent("contacts") T.ok("the firm is in your contacts", ev ~= nil and ev.list[1].name == "Your courier firm" and #ev.list[1].acts == 3, ev and ev.list[1].sub)
  T.emit("contact_call", {from = "courier", id = "firm", act = "fire"}) T.wait(100) T.ok("and does what you tap", my.drivers == 1, T.says("Your firm"))
end)

T.case("the firm and the money balance; days slept away", function()
  stage() local firm = T.need("firm") local my = firm.my T.keep(my) rankOf(70)
  local function econ(on) T.emit("economy", on and {pays = {courier = .5}, pay = .5, cost = 1.5, shops = 6} or {pay = 1, cost = 1, shops = 1}) T.wait(60) end
  T.later(function() econ(false) end)
  my.open, my.drivers, my.till, my.by = false, 0, 0, nil T.purse(20000) econ(true)
  T.ok("the page says what it costs now", T.says("What it costs"):find("$12000 to open, $1800 for each driver", 1, true) ~= nil, T.says("What it costs"))
  T.mark() T.press("Open the firm") T.press("Hire a driver") T.wait(60) local n, ev = T.sent("expense")
  T.ok("and that is what you pay, and it is told", T.purse() == 20000 - 12000 - 1800 and n == 2 and ev.sum == 1800 and ev.kind == "invest", "$" .. T.purse())
  local day = T.need("S").day() luck(.5) my.day, my.till, my.lived = day - 1, 0, 1 firm.settle() T.near("a day brings twice as much", my.till, 1100, 60)
  T.near("a firm pays for itself in 9 to 15 days", (12000 + 1800) / (my.till * .92), 13, 2.5)
  my.till = 1000 T.purse(0) T.press("Fetch the takings") T.wait(60) T.ok("what lies there is what you get", T.purse() == 1000 and my.till == 0, "$" .. T.purse())
  my.day, my.till, my.lived = day - 1, 0, 0 firm.settle() T.ok("a day slept away: nothing", my.till == 0, "$" .. my.till)
  firm.lived(1200) my.day = day - 1 firm.settle() T.near("twenty minutes of play: half a day", my.till, 550, 30)
  my.day, my.till, my.by, my.lived = day - 1, 0, nil, 1 firm.settle() T.near("a firm from before stays as it was", my.till, 550, 30)
end)

T.case("a regular customer, and the part Work", function()
  stage() local my = T.need("firm").my T.keep(my) my.open = true
  T.set("regulars", {{name = "Test shop", x = 800, y = 0, z = 5, hour = 13, last = 0}}) T.later(function() T.set("regulars", {}) end)
  local hour = 10 T.fake("CLOCK::GET_CLOCK_HOURS", function() return hour end)
  T.mark() T.press("Drive to a regular customer") T.ok("not at this hour", job() == nil and T.told("no regular customer"), T.notices())
  hour = 13 T.mark() T.emit("job_ask", {}) T.wait(100) local n, ev = T.sent("job_offer")
  T.ok("three offers, one of them the customer", n == 3 and ev.id == "regular" and ev.place == "Test shop" and ev.at.x == 800 and ev.ok == true, n .. " offers")
  T.emit("job_take", {from = "courier", id = "regular"}) T.wait(100)
  local j = job() T.ok("taken: on the way to them", j ~= nil and j.name == "Test shop" and j.regular ~= nil, T.says("Goes to"))
  T.mark() T.purse(1000) deliver() T.wait(100) n, ev = T.sent("job_over")
  T.ok("half as much again, told once", n == 1 and ev.good and ev.pay == j.pay and T.purse() == 1000 + j.pay and j.pay >= 270, "$" .. j.pay)
  T.ok("once a day", T.need("dueNow")() == nil, "done for today")
  take() T.mark() T.press("Give the parcel back") T.wait(100) n, ev = T.sent("job_over") T.ok("given back: told", n == 1 and ev.good == false and ev.stars == 0, ev and ev.title)
  T.emit("economy", {pay = 1.5, cost = 1}) T.wait(100) j = take() T.mark() T.purse(1000) deliver() T.wait(100) n, ev = T.sent("income")
  T.ok("Economy weighs the wage", T.purse() == 1000 + math.floor(j.pay * 1.5 + .5) and n == 1 and ev.kind == "wage", "$" .. T.purse()) T.emit("economy", {pay = 1, cost = 1}) T.wait(100)
  take() T.emit("player_spawned", {}) T.wait(100) T.ok("back in the world: no old parcel", job() == nil and marks == 0, T.says("Parcel"))
  T.fake("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", true) T.fake("PED::IS_PED_USING_SCENARIO_HASH", true) T.toggle("Pick up and put down the box", true)
  T.mark() take() deliver() T.ok("the box goes down", T.called("TASK::TASK_START_SCENARIO_IN_PLACE_HASH") == 1, T.effects()) T.wait(3700)
end)

T.case("a real customer", function()
  local delete, here = vh.delete, vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  T.later(function() T.need("clear")() T.set("streak", 0) end)
  T.fake("PED::IS_PED_ON_FOOT", false)                        -- so that nothing is handed over meanwhile
  T.toggle("Fetch the goods first", false) T.toggle("Customers with their ways", false)
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 2.0, y = 8.0, z = 0.0})      -- in front of you, so that the picture shows them
  T.need("start")({x = ahead.x, y = ahead.y, z = 0}, "the test")                          -- a waypoint has no height
  T.till(2000, function() return job() == nil or job().recipient ~= nil end)
  local who = job() and job().recipient
  T.ok("a customer steps out", who and vh.native("ENTITY::DOES_ENTITY_EXIST", who), T.notices())
  T.wait(1500)
  local p = vh.native("ENTITY::GET_ENTITY_COORDS", who, true)
  T.game("they stand on the ground near the address", math.abs(p.z - here.z) < 8 and math.abs(p.x - ahead.x) < 6 and math.abs(p.y - ahead.y) < 6, string.format("%.1f m beside, %.1f m higher than you", p.x - here.x, p.z - here.z))
  T.shot("customer")
end)
