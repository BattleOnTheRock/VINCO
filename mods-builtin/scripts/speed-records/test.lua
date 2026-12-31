-- Test of Speed records (docs/mod-tests.md): drives by the book (so many m/s more each second) and compares with the arithmetic.
-- No car is needed: the test says how fast "the car" goes and when it is in the air.
local SPEED, CAR, AIR = "ENTITY::GET_ENTITY_SPEED", "PED::GET_VEHICLE_PED_IS_USING", "ENTITY::IS_ENTITY_IN_AIR"
local STRIP, KPH100, KPH96 = 402.336, 100 / 3.6, 96.5606 / 3.6             -- a quarter mile in metres; 100 kph and 60 mph in m/s
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function best() return T.need("best") end
local function own(model) return T.need("perModel")[tostring(model)] or {} end

local seated, model, units, air, from, start, rate, top    -- in a car; which one; the drive: v = start + rate * seconds, not above top
local driver                                               -- who sits at the wheel; nil: you
local function speed()
  local v = start + rate * (vh.ticks() - from) / 1000
  return math.max(0, math.min(top or 999, v))
end
local function go(v, a, most) start, rate, top, from = v, a, most, vh.ticks() end
local function stage()
  seated, model, units, air, driver = true, 1111, "metric", false, nil
  go(0, 0)
  T.fake(CAR, function() return seated and me() or nil end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return driver end)
  T.fake(SPEED, speed)
  T.fake(AIR, function() return air end)
  T.fakeVh("model_key", function() return model end)
  T.fakeVh("model_name", function(m) return m == 1111 and "Banshee" or "Tractor", "vehicle" end)
  T.fakeVh("units", function() return units end)
  T.toggle("Tell me when I beat a record", true)
  for _, k in ipairs({"Tell me of medals", "Keep the fastest streets", "A task each game day"}) do T.toggle(k, false) end      -- each has a case of its own
  T.fake("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", function() return 72.0 end) T.set("estimates", {}) T.set("duel", nil)
  T.press("Forget all records")
  T.set("run", {}) T.set("drag", nil)
  T.wait(300)
  T.mark()
end
local function stopped() T.till(40000, function() return speed() == 0 end) T.wait(300) end
local function fly(ms) air = true T.wait(ms) air = false T.wait(250) end

T.case("a drive: sprint, quarter mile, top speed, braking distance", function()
  stage()
  T.ok("nothing yet", T.says("Top speed") == "-" and T.says("Quarter mile") == "-" and T.says("Shortest braking distance") == "-" and T.says("Longest jump") == "-", T.says("Top speed"))
  T.ok("the car I sit in", T.says("Model") == "Banshee", T.says("Model"))
  go(0, 6, 72)                                                 -- 6 m/s more each second, up to 259 kph
  T.wait(12500)
  T.near("0-100 kph", best().sprint, KPH100 / 6, .16)
  T.near("the quarter mile", best().quarter, math.sqrt(2 * STRIP / 6), .25)
  T.ok("it tells each", T.told("0-100 kph in 4.") and T.told("quarter mile in 11.") and T.told("(overall)") and T.told("Banshee"), T.notices())
  go(72, -8) stopped()
  T.near("top speed", best().top, 72 * 3.6, 3)
  T.near("braking distance from 100 kph", best().brake, KPH100 ^ 2 / 16, 3)
  T.ok("the panel", T.says("Top speed"):find("^25%d kph$") ~= nil and T.says("Sprint"):find("^0%-100 kph in 4") ~= nil and T.says("Quarter mile"):find("^11") ~= nil and T.says("Shortest braking distance"):find(" m$") ~= nil,
    T.says("Top speed") .. ", " .. T.says("Sprint") .. ", " .. T.says("Quarter mile") .. ", " .. T.says("Shortest braking distance"))
  local b = {best().top, best().sprint, best().brake}
  T.mark() go(0, 5, 30) T.wait(6300) go(30, -6) stopped()
  T.ok("a slower drive changes nothing", best().top == b[1] and best().sprint == b[2] and best().brake == b[3] and T.notices() == "", T.notices())
  T.mark() go(0, 9, 30) T.wait(3700) go(30, -10) stopped()
  T.ok("a faster start beats the record", best().sprint < b[2] and T.told("0-100 kph in 3.") and best().top == b[1], T.notices())
end)

T.case("every model has its own records", function()
  stage()
  go(0, 9, 30) T.wait(3700) go(30, -10) stopped()
  local overall = best().sprint
  seated = false T.wait(300)
  T.ok("on foot", T.says("Model") == "Not in a vehicle" and T.says("Braking distance") == "-", T.says("Model"))
  seated, model = true, 2222 T.wait(300) T.mark()
  go(0, 5, 30) T.wait(6300) go(30, -6) stopped()
  T.near("the tractor's sprint", own(2222).sprint, KPH100 / 5, .16)
  T.ok("the best of all stays", best().sprint == overall and own(1111).sprint == overall, string.format("%.1f s", best().sprint))
  T.ok("it names the tractor and says it is not the best of all", T.told("(Tractor)") and T.told("Record: 0-100") and not T.told("(overall): 0-100"), T.notices())
  T.near("this vehicle's braking distance", own(2222).brake, KPH100 ^ 2 / 12, 3)
  T.toggle("Tell me when I beat a record", false)
  T.mark() go(0, 7, 30) T.wait(4600) go(30, -7) stopped()
  T.ok("without telling: kept, but quiet", own(2222).sprint < KPH100 / 5 - 1 and T.notices() == "", T.notices())
end)

T.case("only at the wheel", function()
  stage()
  driver = 4711 T.wait(2200) T.mark()                         -- somebody else drives: a taxi, a train
  go(0, 9, 40) T.wait(4600) go(40, -10) stopped() air = true T.wait(1300) air = false T.wait(300)
  T.ok("as a passenger nothing is a record of yours", best().top == 0 and best().sprint == 0 and best().brake == 0 and best().air == 0 and T.notices() == "", best().top .. " " .. T.notices())
  T.press("Quarter mile from the lights") T.ok("no drag run, and it says why", T.need("drag") == nil and T.told("Drag run: you are not at the wheel"), T.notices())
  driver = nil T.wait(2200) go(0, 9, 30) T.wait(3700)
  T.ok("at the wheel again: it counts", best().sprint > 0, best().sprint)
  stage() model = nil T.set("run", {}) T.wait(300) go(0, 9, 30) T.wait(3700)      -- until 2026-12-26 the mod went off at the first record
  T.ok("a vehicle the game names no model of: nothing is kept, and nothing breaks", best().sprint == 0 and next(T.need("perModel")) == nil and T.says("Class") == "-" and T.says("Top speed") == "-", best().sprint)
  model = 1111 T.set("run", {}) T.wait(300) T.ok("the mod still runs", T.says("Model") == "Banshee", T.says("Model"))
end)

T.case("what is no braking test", function()
  stage()
  go(33, 0) T.wait(400) go(33, -22) T.wait(2000)
  T.ok("a crash, harder than any brakes", best().brake == 0, best().brake)
  go(33, 0) T.wait(400) go(33, -8) T.wait(1500) go(21, 6, 25) T.wait(600) go(25, -8) stopped()
  T.ok("back on the gas in between", best().brake == 0, best().brake)
  go(25, 0) T.wait(400) go(25, -8) stopped()
  T.ok("from less than 100 kph", best().brake == 0, best().brake)
  T.press("Forget all records")
  go(0, 9, 30) T.wait(1000) seated = false T.wait(300) seated = true T.wait(500) go(30, 0) T.wait(500)
  T.ok("nor is a sprint you did not start standing", best().sprint == 0, best().sprint)
end)

T.case("jumps", function()
  stage()
  go(30, 0) T.wait(300) T.mark()
  fly(600)
  T.ok("0.6 s is a bump", best().air == 0)
  fly(2000)
  T.near("a jump of 2 s", best().air, 2, .25)
  T.ok("it says so", T.told("in the air (Banshee)"), T.notices())
  fly(1300)
  T.ok("a shorter one changes nothing", best().air > 1.7)
  air = true T.wait(400) T.need("run").airFrom = vh.ticks() - 40000 air = false T.wait(300)
  T.ok("forty seconds are a helicopter, no jump", best().air < 3, string.format("%.1f s", best().air))
end)

T.case("miles and feet", function()
  stage()
  units = "imperial"
  go(0, 6, 40) T.wait(7000) go(40, -8) stopped()
  T.near("0-60 mph has its own record", best().sprint60, KPH96 / 6, .16)
  T.ok("0-100 kph is another one", best().sprint == 0)
  T.ok("the panel", T.says("Top speed") == "89 mph" and T.says("Sprint"):find("^0%-60 mph in 4") ~= nil and T.says("Shortest braking distance"):find(" ft$") ~= nil, T.says("Top speed") .. ", " .. T.says("Sprint") .. ", " .. T.says("Shortest braking distance"))
  T.ok("the notes", T.told("mph") and T.told("ft from 60 mph") and not T.told("kph"), T.notices())
end)

T.case("the drag run", function()
  stage()
  local shown = {}
  T.fakeVh("draw_text", function(text) shown[text] = true end)
  local ROW, KEY = "Quarter mile from the lights", "Drag run"
  seated = false T.mark() T.press(ROW)
  T.ok("not on foot", T.told("get into a vehicle") and T.need("drag") == nil, T.notices())
  seated = true go(10, 0) T.mark() T.key(KEY)
  T.ok("not while you roll", T.told("stand still") and T.need("drag") == nil, T.notices())
  go(0, 0) T.key(KEY)
  local wait = T.need("drag").go - vh.ticks()
  T.ok("three to four and a half seconds to the light", wait >= 2900 and wait <= 4600, wait .. " ms")
  T.wait(1500) T.mark() go(3, 0) T.wait(200)
  T.ok("no clock before the light", T.task("drag") == nil)
  T.ok("too early is a jump start", T.need("drag") == nil and T.told("jump start"), T.notices())
  go(0, 0) shown = {} T.key(KEY)
  local green = T.need("drag").go
  T.till(6000, function() return vh.ticks() >= green + 500 end)
  T.ok("3, 2, 1, GO!", shown["3"] and shown["2"] and shown["1"] and shown["GO!"])
  T.ok("the line at the top: standing still, 0 %", T.task("drag") ~= nil and T.task("drag"):find("^Drag run | 0%.%d s | 0 %%$") ~= nil, T.task("drag"))
  local moved                                                 -- the picture in which it is seen to roll first: with slow ones a quarter of a second later
  T.fake(SPEED, function() local v = speed() if v > 1 and not moved then moved = vh.ticks() end return v end)
  T.mark() go(0, 8, 90) from = green + 600
  T.till(8000, function() return vh.ticks() >= green + 7600 end)
  local line, v = T.task("drag")                                -- 7 s at 8 m/s more each second: 196 of 402 m
  T.ok("after 7 s of driving: about 48 %", line ~= nil and line:find("^Drag run | 7%.%d s | %d+ %%$") ~= nil and math.abs(v.progress - 196 / STRIP) < .03 and math.abs(tonumber(v.right:match("%d+")) - 48) <= 3, line)
  T.till(20000, function() return T.need("drag") == nil end)
  local want = .6 + math.sqrt(2 * STRIP / 8)
  T.near("the time from the green light", vh.store.get("drag"), want, .25)
  T.ok("it says time, speed and reaction", T.told("your best") and T.told("kph at the line") and moved - green > 720 and moved - green < 1000 and T.told(string.format("reaction %.2f", (moved - green) / 1000)), T.notices())
  T.ok("the panel", T.says("Best drag run"):find("^10") ~= nil, T.says("Best drag run"))
  T.wait(1100)
  T.ok("the line goes with the run", T.task("drag") == nil, T.task("drag"))
  T.keep(math) math.random = function(a) return a or 0 end
  go(0, 0) T.wait(300) T.key(KEY) T.mark()
  T.need("drag").go, T.need("drag").m = vh.ticks() - 30000, STRIP - 20 go(0, 8, 90) T.till(20000, function() return T.need("drag") == nil end)
  T.ok("a slower one is not the best", T.told("Drag run:") and not T.told("your best") and math.abs(vh.store.get("drag") - want) < .25, T.notices())
  go(0, 0) T.wait(300) T.key(KEY) T.mark() T.need("drag").go = vh.ticks() - 59800 T.wait(500)
  T.ok("called off after a minute", T.need("drag") == nil and T.told("called off"), T.notices())
  T.key(KEY) seated = false T.wait(200)
  T.ok("getting out ends it", T.need("drag") == nil)
  T.mark() T.press("Forget all records")
  T.ok("all forgotten", best().top == 0 and best().quarter == 0 and T.says("Best drag run") == "-" and next(T.need("perModel")) == nil and T.told("forgotten"), T.says("Best drag run"))
end)

T.case("medals, measured against the car", function()
  stage() T.toggle("Tell me of medals", true) T.set("newsAt", 0)
  local of = T.need("medalOf")
  T.ok("top speed: 95, 82 and 68 % of what the game expects", of("top", 247, 72) == "gold" and of("top", 213, 72) == "silver" and of("top", 177, 72) == "bronze" and of("top", 170, 72) == nil)
  T.ok("a van gets gold for less", of("top", 120, 35) == "gold")
  T.ok("the sprint and the quarter mile", of("sprint", 3.5, 72) == "gold" and of("sprint", 4.0, 72) == "silver" and of("sprint", 6, 72) == nil and of("quarter", 11.5, 72) == "gold")
  go(0, 6, 72) T.wait(12500) go(72, -8) stopped()
  T.ok("one drive: gold for the top speed and the quarter mile, bronze for the sprint", T.told("Gold medal: top speed (Banshee)") and T.told("Gold medal: quarter mile") and T.told("Bronze medal: sprint"), T.notices())
  do local c, v = T.sent("news") T.ok("two golds in one drive: one line for the paper, sport", c == 1 and v.kind == "sport" and v.from == "speed-records" and v.text == "Somebody got everything out of a Banshee on the open road", tostring(c) .. " " .. tostring(v and v.text)) end
  T.ok("counted", T.says("Medals") == "2 gold, 0 silver, 1 bronze" and T.says("Medals of this vehicle") == "top speed: gold  ·  sprint: bronze  ·  quarter mile: gold", T.says("Medals") .. "; " .. T.says("Medals of this vehicle"))
  T.mark() go(0, 7.5, 30) T.wait(4300) go(30, -8) stopped()
  T.ok("a better one takes the place of the old one", T.told("Silver medal: sprint") and T.says("Medals") == "2 gold, 1 silver, 0 bronze", T.says("Medals"))
  T.shot("medals")
end)
T.case("the best of each class", function()
  stage()
  T.ok("72 m/s expected: class S", T.says("Class") == "S", T.says("Class"))
  go(0, 9, 30) T.wait(3700) go(30, -10) stopped()
  T.choose("Look at class", "S") T.ok("its sprint stands in the list with its name", T.says("Quickest sprint"):find("^3%.%d s, Banshee$") ~= nil, T.says("Quickest sprint"))
  T.fake("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", function() return 40.0 end) seated = false T.wait(300) seated, model = true, 2222 T.wait(300)
  T.ok("a tractor is in C", T.says("Class") == "C", T.says("Class"))
  go(0, 5, 30) T.wait(6300) go(30, -6) stopped()
  T.choose("Look at class", "C") T.ok("with a list of its own", T.says("Quickest sprint"):find("Tractor") ~= nil and T.says("Stops soonest"):find("Tractor") ~= nil, T.says("Quickest sprint"))
  T.choose("Look at class", "B") T.ok("nobody in B yet", T.says("Quickest sprint") == "-") T.choose("Look at class", "S")
end)
T.case("the fastest streets", function()
  stage() T.toggle("Keep the fastest streets", true)
  local road = "Ocean Drive" T.fakeVh("street", function() return road end) T.set("here", {})
  go(30, 0) T.wait(1300) road = "First Street" T.wait(1300) go(40, 0) T.wait(1300) go(40, -10) stopped() T.wait(300)
  T.ok("the fastest first", T.says("1.") == "First Street: 144 kph, Banshee" and T.says("2.") == "Ocean Drive: 108 kph, Banshee", T.says("1.") .. "; " .. T.says("2."))
  road = "Ocean Drive" T.wait(1200) T.mark() go(50, 0) T.wait(1300) go(50, -12) stopped() T.wait(300)
  T.ok("faster than before: it says so, and it moves up", T.told("Fastest on Ocean Drive: 180 kph") and T.says("1."):find("^Ocean Drive") ~= nil and T.says("3.") == "-", T.notices())
  road = "Alley" T.wait(1200) go(15, 0) T.wait(1300) go(15, -10) stopped() T.wait(300) T.ok("54 kph are no record", T.says("3.") == "-", T.says("3."))
end)
T.case("the task of the day", function()
  stage() T.toggle("A task each game day", true) T.keep(T.need("daily")) T.later(function() vh.store.set("daily", T.need("daily")) end)
  local day = 1 T.fake("CLOCK::GET_CLOCK_YEAR", 2026) T.fake("CLOCK::GET_CLOCK_MONTH", 4) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day end)
  local d = T.need("daily") d.day, d.done, d.row = 0, 0, 0
  local texts, seen = {}, 0 for i = 1, 5 do day = i local t = T.says("Today") if not texts[t] then texts[t] = i seen = seen + 1 end T.value("task " .. i, t) end
  T.ok("five days, five tasks", seen == 5)
  local function dayOf(kind) for i = 1, 5 do day = i if T.need("taskOf")(T.need("dayNumber")()).kind == kind then return i end end end
  day = dayOf("air") T.mark() go(30, 0) T.wait(300) fly(1300) T.ok("a jump of 1.3 s is too short", d.done == 0)
  fly(2300) T.ok("2.3 s do", d.done == 1 and T.told("Task of the day done: Stay 1.8 s in the air. 1 in a row") and T.says("Today"):find("(done)", 1, true) ~= nil, T.notices())
  fly(2600) T.ok("once a day", d.done == 1)
  d.day, d.row = d.day - 1, 1 T.mark() fly(2300) T.ok("the day after: two in a row", d.row == 2 and T.says("Tasks done") == "2, 2 in a row", T.says("Tasks done"))
  d.day = d.day - 3 fly(2300) T.ok("a day left out: from one again", d.row == 1)
  T.toggle("A task each game day", false) T.ok("switched off", T.says("Today") == "off")
end)
T.case("before and after a rebuild", function()
  stage() T.mark() T.press("Remember it as it is now") T.ok("nothing to compare yet", T.told("drive it first"), T.notices())
  go(0, 6, 40) T.wait(7200) go(40, -8) stopped()
  T.press("Remember it as it is now") T.ok("remembered", T.says("Since then") == "drive it again now", T.says("Since then"))
  go(0, 9, 50) T.wait(6000) go(50, -10) stopped()
  T.ok("faster by 36 kph and a second and a half", T.says("Since then"):find("top speed: %+3%d  ·  sprint: %-1%.%d s") ~= nil, T.says("Since then"))
  model = 2222 T.set("run", {}) T.wait(300) T.ok("another car: nothing remembered", T.says("Since then") == "nothing remembered", T.says("Since then"))
end)

local THEM, MAN = 900001, 900002                             -- the car beside you and who drives it
T.case("the duel at the lights", function()
  stage()
  local w = {x = 3.5, y = 0, h = 0.0, ok = true, told = {}}
  local real = T.need("n") T.later(function() T.set("n", real) end)
  T.set("n", function(name, ...)
    local e = ...
    local short = name:match("::(.*)")
    if short == "GET_ENTITY_HEADING" then return e == THEM and w.h or 0.0 end
    if short == "GET_ENTITY_COORDS" then return e == THEM and {x = w.x, y = w.y, z = 5} or {x = 0, y = 0, z = 5} end
    if short == "GET_PED_IN_VEHICLE_SEAT" then return e == THEM and MAN or w.driver or 0 end
    if short == "IS_ENTITY_A_MISSION_ENTITY" then return e == w.claimed end
    if e == THEM or e == MAN then
      if short == "GET_ENTITY_SPEED" then return w.v or 0.0 elseif short == "DOES_ENTITY_EXIST" then return not w.gone elseif short == "IS_ENTITY_DEAD" then return w.dead == true
      elseif short == "GET_VEHICLE_PED_IS_USING" then return THEM elseif short == "GET_VEHICLE_ESTIMATED_MAX_SPEED" then return 60.0 end
      w.told[short] = {...} return
    end
    return real(name, ...)
  end)
  T.fakeVh("nearby_vehicles", function() return w.ok and {THEM} or {} end) T.fakeVh("story_person", function() return w.story == true end) T.fakeVh("mission", function() return w.mission == true end)
  T.fakeVh("model_key", function(e) return e == THEM and 2222 or 1111 end) T.fakeVh("road_near", function() return nil end) T.fakeVh("draw_text", function() end)
  -- What the mod holds with vh.adopt. As the menu answers it: a car with somebody at the wheel whom a mod holds already is one of the story.
  local held, no_ = {}, {}
  T.fakeVh("adopt", function(e)
    if no_[e] then return false, no_[e] end
    if e == THEM and held[MAN] then return false, "story" end
    held[e] = true return true
  end)
  T.fakeVh("release", function(e) if not held[e] then return false, "not yours" end held[e] = nil return true end)
  local function free(how) T.ok("given back: " .. how, next(held) == nil, tostring(next(held))) end
  T.keep(math) math.random = function(a) return a and a or 0.1 end
  T.keep(T.need("duels")) local list = T.need("duels") list.won, list.lost = 0, 0 T.set("owed", 0) T.later(function() vh.store.set("duels", T.need("duels")) vh.store.set("owed", 0) end)
  local ROW = "Challenge the car beside you"
  local function no(what, text) T.mark() T.press(ROW) T.ok(what, T.told(text) and not T.get("duel"), T.notices()) end
  w.ok = false no("nobody there", "nobody stands beside you") w.ok = true w.h = math.pi no("oncoming traffic", "nobody stands beside you") w.h = 0.0 w.x = 12 no("two lanes away", "nobody stands beside you") w.x = 3.5
  w.y = 9 no("the one in front", "nobody stands beside you") w.y = 0 w.v = 8.0 no("somebody driving", "nobody stands beside you") w.v = 0.0 w.story = true no("somebody of the story", "nobody stands beside you") w.story = false
  w.claimed = THEM no("a car of a mission or of another mod", "nobody stands beside you") w.claimed = MAN no("a driver of a mission or of another mod", "nobody stands beside you") w.claimed = nil
  w.driver = MAN no("not as a passenger", "you are not at the wheel") w.driver = nil
  go(10, 0) no("not while you drive", "stand still") go(0, 0) seated = false no("not on foot", "get into a car") seated = true
  math.random = function(a) return a and a or .99 end no("not everybody dares", "shakes the head") math.random = function(a) return a and a or .1 end
  local asked
  local function begin(stake)
    w.y, w.told = 0, {} go(0, 0) T.choose("Stake of a duel", stake) T.mark() T.press(ROW) asked = vh.ticks() T.answer("yes") T.wait(150)
    return T.get("duel")
  end
  T.purse(1000)
  T.press(ROW) T.answer("no") T.wait(100) T.ok("not today", T.get("duel") == nil) free("you said no")
  for _, x in ipairs({{THEM, "story", "the story needs them"}, {MAN, "story", "the story needs them"}, {THEM, "mission", "something else to do"}, {MAN, "taken", "something else to do"}, {MAN, "gone", "has driven off"}, {THEM, "full", "nobody more can be held now"}}) do
    no_ = {[x[1]] = x[2]} w.told = {} T.choose("Stake of a duel", "$500") T.mark() T.press(ROW) T.answer("yes") T.wait(200)
    T.ok("the menu does not give us the " .. (x[1] == THEM and "car" or "driver") .. " (" .. x[2] .. "): no duel, no stake, nothing is done to them, and it says why", T.get("duel") == nil and vh.cash() == 1000 and next(w.told) == nil and T.told(x[3]), T.notices() .. ", $" .. vh.cash())
    free("the menu said no (" .. x[2] .. ")")
  end
  no_ = {}
  local d = begin("$500")
  T.ok("the stake is taken, three seconds", d and d.state == "count" and vh.cash() == 500 and d.go - asked >= 3000 and d.go - vh.ticks() <= 3000, "$" .. vh.cash())
  if not d then return end
  T.ok("the game clears neither of the two away meanwhile", held[THEM] == true and held[MAN] == true)
  d.go = vh.ticks() T.wait(60)
  local a = w.told.TASK_VEHICLE_DRIVE_TO_COORD
  T.ok("they drive off along the road, 90 % of what their car can do", a and a[3].y == 360 and math.abs(a[4] - 54) < .1, a and a[3].y .. " m, " .. a[4] .. " m/s")
  go(60, 0) w.y = 100 T.wait(1000) T.ok("the line says how it stands", (T.task("duel") or ""):find("^Duel | 1%.%d s | %-%d+ m$") ~= nil, T.task("duel"))
  T.shot("duel")
  d.m = 299 T.wait(200) T.ok("won: the stake twice", T.get("duel") == nil and T.told("Duel: you win $500") and T.till(1000, function() return vh.cash() == 1500 end), "$" .. vh.cash())
  local k, v = T.sent("income") T.ok("half of it is an income", k == 1 and v.sum == 500 and v.kind == "prize")
  T.ok("they drive on as they like", w.told.TASK_VEHICLE_DRIVE_WANDER ~= nil and w.told.SET_BLOCKING_OF_NON_TEMPORARY_EVENTS[2] == false) free("won")
  d = begin("$500") d.go = vh.ticks() T.wait(60) w.y = 301 T.wait(100) T.ok("lost: it is gone", T.told("they were faster. Your $500 are gone") and vh.cash() == 1000 and T.says("Duels") == "1 won, 1 lost", T.says("Duels")) free("lost")
  d = begin("$500") go(3, 0) T.wait(100) T.ok("too early: called off, the stake comes back", T.told("too early") and T.till(1000, function() return vh.cash() == 1000 end), "$" .. vh.cash()) free("too early")
  d = begin("$500") d.go = vh.ticks() T.wait(60) w.dead = true T.wait(100) T.ok("something happens to them: called off as well", T.told("called off") and T.till(1000, function() return vh.cash() == 1000 end)) w.dead = false free("the driver is dead")
  w.told = {} d = begin("$500") d.go = vh.ticks() T.wait(60) w.mission = true T.wait(700)
  T.ok("a mission begins: called off, the stake comes back, they drive on as they like", T.get("duel") == nil and T.told("called off") and T.till(1000, function() return vh.cash() == 1000 end) and w.told.TASK_VEHICLE_DRIVE_WANDER ~= nil and w.told.SET_BLOCKING_OF_NON_TEMPORARY_EVENTS[2] == false, "$" .. vh.cash()) w.mission = false free("a mission")
  d = begin("$500") d.go = vh.ticks() T.wait(60) seated = false T.wait(100) T.ok("you get out: lost", T.told("they were faster") and vh.cash() == 500) seated = true free("you got out")
  T.purse(100) T.mark() T.press(ROW) T.answer("yes") T.wait(200) T.ok("a wallet too thin: no race", T.get("duel") == nil and T.told("no stake, no race") and vh.cash() == 100, T.notices()) free("no stake")
  T.purse(1000) d = begin("$500") local away, k = T.need("away"), T.need("who")() T.later(function() vh.store.set("away", {}) end)
  T.ok("the store knows what is out", away[k] and away[k].sum == 500 and away[k].cash == 500)
  d.me = nil T.wait(100) T.ok("another body: nothing is decided yet", T.get("duel") == nil and vh.cash() == 500 and away[k] ~= nil, "$" .. vh.cash()) free("another body")
  T.wait(3500) T.ok("the same wallet: the stake comes back, once", vh.cash() == 1000 and away[k] == nil, "$" .. vh.cash())
  d = begin("$500") d.me = nil T.wait(100) T.purse(1000) T.wait(3500) T.ok("an older save has it already", vh.cash() == 1000 and away[k] == nil, "$" .. vh.cash())
  T.purse(1000) w.told = {} d = begin("$500") d.go = vh.ticks() T.wait(60) T.need("off")()
  T.ok("the mod is switched off in the middle: the stake is kept for you, nothing is out, they drive on as they like", T.get("owed") == 500 and away[k] == nil and vh.cash() == 500 and w.told.TASK_VEHICLE_DRIVE_WANDER ~= nil and w.told.SET_BLOCKING_OF_NON_TEMPORARY_EVENTS[2] == false, "$" .. tostring(T.get("owed")) .. " kept") free("switched off")
  T.set("duel", nil) T.mark() T.press("Collect what is kept") T.ok("and it is paid on the next start", T.till(1000, function() return vh.cash() == 1000 end) and T.get("owed") == 0, "$" .. vh.cash())
  d = begin("$500") w.gone = true T.wait(100) T.ok("they are gone: called off", T.get("duel") == nil and T.told("called off")) w.gone = false free("they are no longer there") T.wait(300)
  for _, why in ipairs({"load", "undo", "fresh"}) do                 -- the wallet is the one of the other state, and so is the store
    T.purse(1000) T.set("owed", 0) w.told = {} d = begin("$500") d.go = vh.ticks() T.wait(60) local book = vh.json.encode(vh.store.get("away", {})) T.need("off")(why)
    T.ok("the mod ends because of another save (" .. why .. "): nothing is booked, they drive on", T.get("owed") == 0 and vh.cash() == 500 and vh.json.encode(vh.store.get("away", {})) == book and vh.store.get("owed", 0) == 0 and w.told.TASK_VEHICLE_DRIVE_WANDER ~= nil, "$" .. tostring(T.get("owed")) .. " kept")
    free("another save (" .. why .. ")") T.set("duel", nil) T.need("out")(k, nil)
  end
  T.purse(100)
  d = begin("Honour") T.ok("for honour: nothing is taken", d and d.stake == 0 and vh.cash() == 100) T.need("duelOver")("void") free("for honour")
  T.purse(1000) local day = 10 T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day end) T.keep(T.need("won")) T.set("won", {day = 10, count = 3})
  d = begin("$500") T.ok("three stakes won today: for honour", d and d.stake == 0 and vh.cash() == 1000 and T.told("nobody bets against you"), T.notices()) T.set("duel", nil)
  day = 11 T.set("lived", 0) T.ok("a day slept away is no new one", T.need("wonToday")() == 3, "") T.set("lived", 4500) T.ok("a day of play is", T.need("wonToday")() == 0, "")
end)
