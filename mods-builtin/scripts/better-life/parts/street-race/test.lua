-- Test of Street race (docs/mod-tests.md): recording, the race from the start to the prize, laps, rivals, tasks, made tracks.
-- The cars exist only here: this test answers what the mod asks about them and writes down what it tells the rivals. Nobody
-- has to drive, nothing is spawned but one car in the last case, and it is deleted.
local ID, BUNDLE = "street-race", "@better-life/main.lua"
local function runs() return T.need("running", BUNDLE)[ID] ~= nil end
local function turn(on) T.need("switchPart", BUNDLE)(ID, on) T.till(2000, function() return runs() == on end) T.wait(200) end

local W                                                      -- the cars of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return "entity " .. a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end        -- a new object each time, as in the game
local ASK = {
  PLAYER_PED_ID = function() return as(W.me) end, GET_VEHICLE_PED_IS_USING = function(e) return as(e.who.car) end,
  GET_ENTITY_COORDS = function(e) return {x = e.who.x, y = e.who.y, z = .5} end, GET_ENTITY_HEIGHT_ABOVE_GROUND = function() return .5 end,
  GET_ENTITY_HEADING = function(e) return e.who.h end,       -- radians, 0 is north, growing to the left
  GET_ENTITY_SPEED = function(e) return e.who.speed or 0.0 end, IS_VEHICLE_STOPPED = function(e) return (e.who.speed or 0) < .1 end,
  DOES_ENTITY_EXIST = function(e) return not e.who.gone end, GET_PLAYER_WANTED_LEVEL = function() return W.stars or 0 end, IS_ENTITY_DEAD = function(e) return e.who.dead == true end,
}
local TOLD = {}
for name in ([[SET_ENTITY_AS_MISSION_ENTITY SET_PED_INTO_VEHICLE SET_BLOCKING_OF_NON_TEMPORARY_EVENTS SET_DRIVER_ABILITY SET_DRIVER_AGGRESSIVENESS
  SET_VEHICLE_ENGINE_ON SET_VEHICLE_ON_GROUND_PROPERLY TASK_VEHICLE_DRIVE_TO_COORD TASK_VEHICLE_DRIVE_WANDER
  TASK_LEAVE_ANY_VEHICLE TASK_WANDER_STANDARD SET_VEHICLE_DOORS_LOCKED VI_RAISE_PLAYER_WANTED_LEVEL]]):gmatch("%S+") do TOLD[name] = true end
local done = {}
local function did(name, who)
  local n, last = 0, nil
  for _, d in ipairs(done) do if d[1] == name and (not who or d[2][1].who == who) then n, last = n + 1, d[2] end end
  return n, last or {}
end
local function mark() done = {} T.mark() end
local function native(name, ...)
  local short = name:match("::(.*)")
  if ASK[short] then return ASK[short](...) end
  if not TOLD[short] then return T.fail("the mod uses something this test does not know", name) end
  done[#done + 1] = {short, table.pack(...)}
  if short == "SET_PED_INTO_VEHICLE" then local p, c = ... p.who.car = c.who end
end
local function marks() local n = 0 for _ in pairs(W.marks) do n = n + 1 end return n end
local function begin(list)
  W = {marks = {}, last = 0, spawned = {}, after = {}, arrows = {}, words = {}}
  W.mine = {name = "my car", x = 0, y = 0, h = 0.0, speed = 0.0}
  W.me = {name = "me", x = 0, y = 0, h = 0.0, car = W.mine}
  local n = T.need("n")
  T.later(function() T.set("n", n) end)
  T.set("n", native)
  local function spawn(model, at, h)
    if W.refuse then return nil end
    local e = {name = "spawned " .. #W.spawned + 1, model = model, x = at.x, y = at.y, h = h}
    W.spawned[#W.spawned + 1] = e
    return as(e)
  end
  T.fakeVh("spawn_vehicle", spawn) T.fakeVh("spawn_ped", spawn) T.fakeVh("delete", function(e) e.who.gone = true return true end) T.fakeVh("release", function(e) e.who.released = true return true end)
  local function add(at) W.last = W.last + 1 W.marks[W.last] = at return W.last end
  T.fakeVh("marker_add", add) T.fakeVh("marker_add_for", add)
  T.fakeVh("marker_move", function(id, at) W.marks[id] = at end) T.fakeVh("marker_remove", function(id) W.marks[id] = nil end)
  T.fakeVh("marker_name", function() end) T.fakeVh("marker_colour", function() end)
  T.fakeVh("model_key", function() return 555 end)
  T.fakeVh("after", function(ms, fn) if ms < 30000 then return vh.after(ms, fn) end W.after[#W.after + 1] = {ms, fn} end)
  T.fakeVh("draw_arrow3d", function(x, y, _, h, o) W.arrows[#W.arrows + 1] = {x = x, y = y, h = h, big = o.turn, size = o.size} end)
  T.fakeVh("draw_text", function(text) W.words[#W.words + 1] = text end) T.fakeVh("draw_rect", function() end)
  T.fakeVh("units", function() return "metric" end)
  for k, v in pairs({tracks = list or {}, stats = {races = 0, wins = 0, earned = 0}, owed = 0, pick = 1, making = false, paying = false}) do
    local was = T.get(k) T.set(k, v) T.later(function() T.set(k, was) end)
  end
  local c = T.need("cfg") T.keep(c)                          -- a plain race, prizes without a limit: the cases about the rest switch it on
  c.kind, c.two, c.stake, c.night, c.ghost = 1, false, 1, false, true
  local fresh = {mem = {}, league = {season = 1, race = 1, points = {}, titles = 0}, prizeDay = {day = -1, count = 0}}
  for k, v in pairs(fresh) do local was = T.get(k, "=modes") T.set(k, v, "=modes") T.later(function() T.set(k, was, "=modes") vh.store.set(ID .. "." .. k, was) end) end
  local made = T.get("made") T.set("made", nil)
  local function plain() T.set("race", nil) T.set("rec", nil) end
  plain()
  T.later(function() plain() T.set("made", made) T.later(function() T.need("save")() T.need("rebuild")() end) end)
  T.need("rebuild")() T.purse(0) mark()
end
local function show(ms)                                       -- the lines at the top and what else is written on the screen
  W.arrows, W.words = {}, {} T.wait(ms or 60)
  W.words[#W.words + 1] = T.task("race") W.words[#W.words + 1] = T.task("tasks")
  return table.concat(W.words, " / ")
end
local function at(x, y, h) W.mine.x, W.mine.y = x, y if h then W.mine.h = math.rad(h) end T.wait(60) end
local function line(metres, points, name)                    -- a straight track to the north
  local cps = {}
  for i = 1, points do cps[i] = {x = 0, y = (i - 1) * metres / (points - 1), z = 0, h = 0} end
  return {name = name or "North", cps = cps}
end
local function square()                                       -- 400 m a side, a loop
  return {name = "Block", cps = {{x = 0, y = 0, z = 0, h = 0}, {x = 0, y = 400, z = 0, h = 270}, {x = 400, y = 400, z = 0, h = 180}, {x = 400, y = 0, z = 0, h = 90}, {x = 0, y = 0, z = 0, h = 0}}}
end
local function race() return T.get("race") end
local function go(track)                                     -- to the line, three seconds, and off
  T.press("Race this track")
  local c = T.need("tracks")[T.need("pick")].cps[1]
  W.mine.speed = 0.0 at(c.x, c.y) T.till(1000, function() return race().state == "count" end)
  race().go = vh.ticks() - 1
  T.wait(60)
  return race()
end
local function drive(from, to)                               -- from checkpoint to checkpoint
  local t = race().t
  for i = from, to do at(t.cps[i].x, t.cps[i].y) end
end
local function refused(what, press, words) mark() press() T.ok(what, T.told(words), T.notices()) end

T.case("recording a track", function()
  begin()
  W.me.car = nil refused("not on foot", function() T.press("Record a new track") end, "get into a vehicle") W.me.car = W.mine
  refused("nothing to finish", function() T.press("Finish the track here") end, "not recording")
  T.press("Record a new track") T.wait(200)
  T.ok("it records", T.need("rec") and T.sent("race_recording") == 1 and T.says("Now") == "Recording, 1 checkpoints", T.says("Now"))
  local function count(what, n) T.ok(what, #T.need("rec").cps == n, T.says("Now")) end
  at(0, 119) count("119 m straight on: not yet", 1)
  at(0, 121) count("120 m: a checkpoint", 2)
  at(0, 160, 36) count("a bend of 36 degrees after 39 m: not yet", 2)
  at(0, 162) count("after 40 m", 3)
  at(0, 204, 36 + 34) count("a bend of 34 degrees: no", 3)
  at(0, 206, 36 - 36 - 360) count("a bend to the other side, over north", 4)
  T.ok("the screen", show():find("RECORDING  4 checkpoints", 1, true) ~= nil, show())
  refused("no race meanwhile", function() T.press("Race this track") end, "no track yet")
  at(0, 260, 90) T.key("Start / finish recording")
  local t = T.need("tracks")[1]
  T.ok("the key finishes it: Track 1", t and t.name == "Track 1" and #t.cps == (T.told("saved, 6") and 6 or 5) and T.told("Track 1 saved"), T.notices())
  T.near("the arrows point on", t.cps[1].h, 0, .1)
  T.near("the last one as the car stood (west, 90 degrees)", t.cps[#t.cps].h, 90, .1)
  T.ok("saved", #vh.store.get(ID .. ".tracks", {}) == 1)
  T.key("Start / finish recording") at(0, 300) mark() T.press("Finish the track here")
  T.ok("two checkpoints are no track", #T.need("tracks") == 1 and not T.get("rec") and T.told("at least 3"), T.notices())
  T.press("Record a new track")
  for _, p in ipairs({{0, 430}, {130, 430}, {130, 300}, {20, 300}}) do at(p[1], p[2]) end
  mark() T.press("Finish the track here")
  T.ok("one that comes back is a loop", T.told("a loop: laps work") and T.says("Length"):find("a loop", 1, true) ~= nil, T.notices() .. "; " .. T.says("Length"))
  local list = {} for i = 1, 20 do list[i] = line(2000, 5, "Track " .. i) end
  T.set("tracks", list)
  refused("twenty are the limit", function() T.press("Record a new track") end, "20 tracks is the limit")
end)

T.case("directions are degrees in the mod, radians in the game", function()
  begin()
  for _, h in ipairs({0, 90, 180, 270}) do
    W.mine.h = math.rad(h)
    T.near("heading " .. h, T.need("ground")(as(W.mine)).h, h, .01)
  end
end)

T.case("a race from the start to the prize", function()
  begin({line(2000, 5)})
  T.toggle("Small tasks", false)
  W.mine.x, W.mine.y, W.mine.speed = 300, 0, 12.0
  T.press("Race this track") T.wait(400)
  T.ok("the start is on the map", marks() == 1 and T.told("drive to the start of North") and T.says("Now") == "Drive to the start", T.notices())
  refused("one race at a time", function() T.press("Race this track") end, "a race is on")
  refused("no recording now", function() T.press("Record a new track") end, "finish or give up")
  at(0, 5)
  T.ok("rolling over the line starts nothing", race().state == "to_start")
  W.mine.speed = 0.0 at(0, 15)
  T.ok("nor stopping 15 m away", race().state == "to_start")
  at(0, 5)
  T.ok("you stop at the start: three seconds", race().state == "count" and math.abs(race().go - vh.ticks() - 3000) < 200 and T.says("Now") == "Get ready", T.says("Now"))
  T.ok("the 3 on the screen", show():find("3", 1, true) ~= nil and W.arrows[1] and W.arrows[1].y == 500, table.concat(W.words))
  mark() at(0, 29)
  T.ok("off too early: false start", race().state == "to_start" and T.told("false start"), T.notices())
  at(0, 0) mark() T.wait(3200)
  T.ok("GO!", race().state == "run" and T.told("GO!") and T.says("Now") == "Racing", T.notices())
  T.ok("the marker goes ahead", marks() == 1 and select(2, next(W.marks)).y == 500)
  T.near("time for 2 km at 18 m/s and 8 % more, and 10 s", race().limit / 1000, 2000 * 1.08 / 18 + 10, .1)
  local text = show()
  T.ok("the screen", text:find("CP 1/4", 1, true) and text:find("Limit: ", 1, true) ~= nil, text)
  T.ok("the next arrow big, the one after it small", #W.arrows >= 2 and W.arrows[1].y == 500 and W.arrows[2].y == 1000 and W.arrows[1].size > W.arrows[2].size)
  W.mine.speed = 20.0 at(0, 1000)
  local _, all = T.task("tasks")
  T.ok("no line for small tasks when they are off", all == nil)
  T.ok("a checkpoint cannot be left out", race().i == 2)
  at(15, 500) T.ok("15 m beside it does not count", race().i == 2)
  at(13, 500) T.ok("13 m do", race().i == 3 and select(2, next(W.marks)).y == 1000)
  drive(3, 4)
  race().start = vh.ticks() - 100000
  mark() drive(5, 5) T.wait(300)
  local t = T.need("tracks")[1]
  T.ok("finished in 1:40: a new best", not race() and T.told("North in 1:40.") and T.told("New best time!") and T.says("Best time here"):sub(1, 5) == "1:40.", T.notices())
  T.ok("$1,000 for the time", T.told("You win $1000 (time $1000)") and T.purse() == 1000 and marks() == 0, "$" .. T.purse())
  T.ok("the page", T.says("Won so far") == "$1000, 1 races, 0 first", T.says("Won so far"))
  T.wait(1000)
  T.ok("the line at the top is gone", T.task("race") == nil, tostring(T.task("race")))
  -- once more, slower: against your own time
  T.purse(0) go() race().start = vh.ticks() - (t.splits[2] + 2500) drive(2, 2)
  text = show()
  local _, top = T.task("race")
  T.ok("the split: behind your best, beside the limit", top and top.left:find("^%+2%.%d%d s to your best$") ~= nil and top.right:find("^Limit: .+ left$") ~= nil, text)
  drive(3, 4) race().start = vh.ticks() - 131000 text = show()
  T.ok("over the limit, it says so", text:find("Over the time limit", 1, true) ~= nil, text)
  mark() drive(5, 5) T.wait(300)
  T.ok("no prize, the best stays", T.told("No prize this time") and T.told("Your best time: 1:40.") and T.purse() == 0, T.notices())
end)

T.case("limits, and what pays", function()
  begin({line(2000, 5), line(1400, 5, "Short")})
  T.toggle("Small tasks", false)
  for _, l in ipairs({{"Easy", 14}, {"Normal", 18}, {"Hard", 23}}) do
    T.choose("Time limit", l[1]) T.press("Race this track")
    T.near(l[1] .. ": so many seconds", race().limit / 1000, 2000 * 1.08 / l[2] + 10, .1)
    T.press("Give up the race")
    T.ok(l[1] .. ": given up", not race() and marks() == 0 and T.told("given up"))
  end
  T.choose("Track", 2)
  go() mark() drive(2, 5) T.wait(300)
  T.ok("1.4 km: no prize", T.told("Short in") and not T.told("prize") and T.purse() == 0, T.notices())
  T.choose("Track", 1) T.toggle("Prize money", false)
  go() mark() drive(2, 5) T.wait(300)
  T.ok("prize money off", T.told("North in") and not T.told("prize") and T.purse() == 0, T.notices())
end)

T.case("how a race breaks off", function()
  begin({line(2000, 5)})
  go() mark() W.me.car = nil T.wait(100)
  T.ok("you leave the car", not race() and T.told("you left the vehicle") and marks() == 0, T.notices()) W.me.car = W.mine
  go() mark() T.emit("player_died", {}) T.wait(200)
  T.ok("you die", not race() and T.told("race over") and marks() == 0, T.notices())
  go() T.press("Delete the track") T.wait(60)
  T.ok("its track is deleted", not race() and #T.need("tracks") == 0 and marks() == 0)
  T.ok("no time was kept", T.says("Won so far") == "$0, 0 races, 0 first", T.says("Won so far"))
end)

T.case("laps", function()
  begin({square(), line(2000, 5)})
  T.toggle("Small tasks", false) T.choose("Laps (on a loop)", "3")
  go()
  T.ok("three laps of a loop", race().laps == 3 and math.abs(race().limit / 1000 - (4800 * 1.08 / 18 + 10)) < .1, race().limit / 1000 .. " s")
  drive(2, 5)
  T.ok("the second lap", race() and race().lap == 2 and race().i == 2 and show():find("LAP 2/3", 1, true) ~= nil, table.concat(W.words, " / "))
  drive(2, 5) T.ok("the third", race() and race().lap == 3)
  mark() drive(2, 5) T.wait(200)
  T.ok("the finish", not race() and T.told("Block in"), T.notices())
  local t = T.need("tracks")[1]
  T.ok("its time stands with the three laps, not with the one", not t.best and t.more.l3.best ~= nil and #t.more.l3.splits == 15, T.says("Best time here"))
  t.best, t.splits = 1, {0, 1}                               -- one lap: a time three laps could never beat
  t.more.l3.best = 10 ^ 7 go() drive(2, 5) drive(2, 5) mark() drive(2, 5) T.wait(200)
  T.ok("three laps again: a new best against three laps", T.told("New best time!") and t.best == 1 and t.more.l3.best < 10 ^ 7, T.notices())
  T.choose("Track", 2) T.press("Race this track")
  T.ok("no laps from A to B", race().laps == 1)
end)

local function west() return {name = "West", cps = {{x = 0, y = 0, z = 0, h = 90}, {x = -700, y = 0, z = 0, h = 90}, {x = -1400, y = 0, z = 0, h = 90}, {x = -2100, y = 0, z = 0, h = 90}}} end
T.case("rivals line up", function()
  begin({west()})
  T.choose("How many", "5") T.toggle("Small tasks", false)
  W.mine.h = math.pi / 2
  T.press("Race this track") at(0, 0) T.wait(500)
  local cars, drivers = {}, {}
  for _, e in ipairs(W.spawned) do local l = e.model == 555 and cars or drivers l[#l + 1] = e end
  T.ok("five cars like yours, five drivers", #cars == 5 and #drivers == 5 and #race().rivals == 5 and marks() == 6, #cars .. " cars, " .. #drivers .. " drivers, " .. marks() .. " markers")
  local facing, behind, apart = true, true, 99
  for i, c in ipairs(cars) do
    facing = facing and math.abs(c.h - math.pi / 2) < .001 and math.abs(drivers[i].h - math.pi / 2) < .001
    behind = behind and c.x >= 7 and c.x < 40 and math.abs(c.y) < 4
    for j = 1, i - 1 do apart = math.min(apart, math.sqrt((c.x - cars[j].x) ^ 2 + (c.y - cars[j].y) ^ 2)) end
  end
  T.ok("they face the first checkpoint (west, in radians)", facing, "heading " .. tostring(cars[1] and cars[1].h))
  T.ok("behind the line, not in each other", behind and apart > 4, string.format("%.1f m apart", apart))
  T.ok("a driver in each, for the race only", did("SET_PED_INTO_VEHICLE") == 5 and did("SET_ENTITY_AS_MISSION_ENTITY") == 10 and did("TASK_VEHICLE_DRIVE_TO_COORD") == 0)
  mark() race().go = vh.ticks() - 1 T.wait(60)
  local _, to = did("TASK_VEHICLE_DRIVE_TO_COORD")
  T.ok("GO: all drive to the next checkpoint", did("TASK_VEHICLE_DRIVE_TO_COORD") == 5 and to[3].x == -700, did("TASK_VEHICLE_DRIVE_TO_COORD") .. " told")
  T.press("Give up the race")
  T.ok("given up: they drive off", did("TASK_VEHICLE_DRIVE_WANDER") == 5 and marks() == 0)
  T.ok("and are gone 45 s later", #W.after == 5 and W.after[1][1] == 45000)
  for _, a in ipairs(W.after) do a[2]() end
  local left = 0 for _, e in ipairs(W.spawned) do if not e.gone then left = left + 1 end end
  T.ok("all of them", left == 0, left .. " left")
  T.choose("How many", "1")
  for _, s in ipairs({{"Relaxed", 24}, {"Fast", 34}, {"Professional", 46}}) do
    T.choose("How good", s[1]) go() mark() race().rivals[1].at = vh.ticks() - 9001 T.set("nextRivals", 0) T.wait(60)
    local n, a = did("TASK_VEHICLE_DRIVE_TO_COORD")
    T.ok(s[1] .. ": stuck, told again and put on its wheels", n >= 1 and did("SET_VEHICLE_ON_GROUND_PROPERLY") >= 1)
    T.near(s[1] .. ": so many m/s", a[4] or 0, s[2], s[2] * .061)
    T.press("Give up the race")
  end
  T.choose("Their cars", "A mix") T.fakeVh("find_model", function(name) return "model " .. name end) W.spawned = {} go()
  T.ok("a mix", W.spawned[1].model ~= 555, tostring(W.spawned[1].model))
  T.press("Give up the race")
  W.refuse = true mark() T.press("Race this track") at(0, 0) T.wait(500)
  T.ok("no spawning: it says where to switch it on", #race().rivals == 0 and T.told("experimental spawning"), T.notices())
end)

T.case("racing against rivals", function()
  begin({west()})
  T.choose("How many", "2") T.toggle("Small tasks", false)
  local r = go().rivals
  local function look() T.set("nextRivals", 0) T.wait(60) end
  local a, b = r[1], r[2]
  look()
  T.ok("you are first", race().place == 1 and T.says("Now") == "Racing, place 1", T.says("Now"))
  a.car.who.x, a.car.who.y = -690, 0 mark() look()
  T.ok("one reaches the checkpoint: on to the next", a.i == 3 and select(2, did("TASK_VEHICLE_DRIVE_TO_COORD", a.ped.who))[3].x == -1400)
  T.ok("you are second", race().place == 2 and show():find("P2/3", 1, true) ~= nil, table.concat(W.words, " / "))
  b.ped.who.dead = true look()
  T.ok("one is out", b.out == true)
  drive(2, 3) look()
  T.ok("first again", race().place == 1)
  mark() race().start = vh.ticks() - 60000 drive(4, 4) T.wait(300)
  T.ok("first of three: $1,000 and $1,500 for each rival", T.told("place 1 of 3") and T.told("You win $4000") and T.purse() == 4000 and T.says("Won so far"):find("1 first", 1, true) ~= nil, T.notices())
  T.purse(0) r = go().rivals a = r[1]
  for _, x in ipairs({-700, -1400, -2100}) do mark() a.car.who.x, a.car.who.y = x, 0 look() end
  T.ok("a rival is through first", a.done and T.told(a.name .. " is through the finish"), T.notices())
  mark() race().start = vh.ticks() - 60000 drive(2, 4) T.wait(300)
  T.ok("second: only the time pays", T.told("place 2 of 3") and T.told("You win $1000") and T.purse() == 1000, T.notices())
end)

T.case("your crew drives too", function()
  begin({west()})
  T.choose("How many", "2")
  local function crewed()
    W.spawned = {}
    T.press("Race this track")                               -- you stand at the start already, as with a track made for you
    T.till(1000, function() return T.sent("crew_ask") > 0 end)
    local asked = T.sent("crew_ask")
    T.emit("crew_list", {members = {{name = "Member", model = "77"}}})      -- the Crew mod answers at once: a frame later
    T.wait(600)
    return asked
  end
  local asked = crewed()
  local n, v = T.sent("crew_race")
  T.ok("asked, and one of two is a member", asked == 1 and race().rivals[1].name == "Member" and W.spawned[2].model == 77 and race().rivals[2].name ~= "Member" and n == 1 and v.on == true, race().rivals[1].name .. ", " .. race().rivals[2].name)
  mark() T.press("Give up the race") T.wait(150)
  n, v = T.sent("crew_race")
  T.ok("the crew is free again", n == 1 and v.on == false)
  T.toggle("My crew drives too", false) mark() crewed()
  T.ok("switched off: strangers", race().rivals[1].name ~= "Member" and T.sent("crew_race") == 0)
end)

T.case("small tasks", function()
  begin({line(2000, 5)})
  local LIST = T.need("TASKS")
  go()
  T.ok("two different ones", #race().tasks == 2 and race().tasks[1].def ~= race().tasks[2].def)
  local longest = ""                                         -- as wordy as they get: the line at the top takes 90 letters
  for _, a in ipairs(LIST) do for _, b in ipairs(LIST) do
    if a ~= b then
      race().tasks = {{def = a, failed = true, n = 10}, {def = b, failed = true, n = 10}} T.wait(40)
      local _, l = T.task("tasks")
      local words = T.need("taskText")(race().tasks[1]) .. "  ·  " .. T.need("taskText")(race().tasks[2])
      if not l or l.left ~= words then longest = (l and l.left or "nothing") .. " instead of " .. words end
    end
  end end
  T.ok("both stand at the top, not cut", longest == "", longest)
  local y, k = 20, nil
  local function task(i) k = {def = LIST[i]} race().tasks = {k} race().sample = nil W.mine.h = 0.0 end
  local function on(speed, seconds, slide)                   -- north at that speed, the nose turned aside by so many degrees
    W.mine.speed, W.mine.h = speed, math.rad(slide or 0)
    for _ = 1, seconds * 1000 // 300 do y = y + 5 W.mine.y = y T.wait(300) end
  end
  local text = T.need("taskText")
  task(1) on(35.5, .6)
  T.ok("reach a speed: 128 kph are not 130", text(k) == "Reach 130 kph", text(k))
  on(36.1, .6) T.ok("130 are", text(k) == "Reach 130 kph (done)", text(k))
  T.fakeVh("units", function() return "imperial" end)
  T.ok("in miles", text(k) == "Reach 81 mph (done)", text(k))
  T.fakeVh("units", function() return "metric" end)
  task(2) on(23, 6)
  T.ok("ten seconds above 79 kph: five are not enough", not k.done and k.n > 3, text(k))
  on(20, .6) T.ok("slower: from the beginning", k.n == 0, text(k))
  k.n = 9.5 on(23, .9) T.ok("ten", k.done, text(k))
  task(3) on(15, .9, 10) T.ok("ten degrees are no drift", (k.n or 0) == 0, text(k))
  on(7, .9, 40) T.ok("nor at walking pace", (k.n or 0) == 0, text(k))
  on(15, 1.5, 40) T.ok("forty are", (k.n or 0) > .8 and not k.done, text(k))
  k.n = 2.9 on(15, .6, -40) T.ok("three seconds, also to the other side", k.done, text(k))
  task(4) on(30, .6) on(24, .6) T.ok("braking is no crash", not k.failed, text(k))
  on(12, .6) T.ok("30 kph gone at once is", k.failed and text(k) == "No crash (missed)", text(k))
  local other = {ped = as({name = "a rival"}), car = as({name = "a rival's car"})}
  race().rivals = {other}
  task(5) other.out, race().i = true, 2 on(20, .6) T.ok("lead at half way: too early to say", not k.done and not k.failed)
  race().i = 3 on(20, .6) T.ok("half way, first", k.done, text(k))
  task(5) other.done = true on(20, .6) T.ok("half way, second", k.failed, text(k))
end)

T.case("the most a race pays, and a full wallet", function()
  begin({west()})
  T.choose("How many", "5")
  local function win()
    go()
    local list = T.need("TASKS")
    race().tasks = {{def = list[1], done = true}, {def = list[4]}}
    race().start = vh.ticks() - 60000
    W.mine.speed = 20.0 mark() drive(2, 4)
  end
  win() T.wait(100)
  T.ok("$9,000: five rivals, the time and two tasks", T.told("You win $9000") and T.told("no crash $250"), T.notices())
  T.ok("$5,000 at a time", T.purse() == 5000 and T.says("Kept for you") == "$4000", "$" .. T.purse() .. ", " .. T.says("Kept for you"))
  T.wait(2700)
  T.ok("then the rest", T.purse() == 9000 and T.says("Kept for you") == "$0", "$" .. T.purse())
  refused("nothing more to collect", function() T.press("Collect prize money") end, "nothing to collect")
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  win() T.wait(200)
  T.ok("no room: kept for you", T.told("$9000 of your prize is kept") and T.says("Kept for you") == "$9000" and T.purse() == 9000, T.notices())
  T.fakeVh("cash_add", function(sum) return vh.cash_add(sum) end)
  T.purse(0) T.press("Collect prize money") T.wait(2900)
  T.ok("collected later", T.purse() == 9000 and T.says("Kept for you") == "$0", "$" .. T.purse())
end)

local function streets(p)                                    -- a town: blocks of 130 by 90 m, a road point every 10 m
  local function ten(v) return math.floor(v / 10 + .5) * 10 end
  local gx, gy = math.floor(p.x / 130 + .5) * 130, math.floor(p.y / 90 + .5) * 90
  if math.abs(p.x - gx) < math.abs(p.y - gy) then return {x = gx, y = ten(p.y), z = 0}, 0 end
  return {x = ten(p.x), y = gy, z = 0}, 90
end
T.case("a track made for you", function()
  begin()
  T.fakeVh("road_near", streets)
  local function made(heading)
    T.press("Give up the race") T.set("made", nil)
    W.mine.x, W.mine.y, W.mine.h, W.mine.speed = 0, 0, math.rad(heading or 0), 10.0
    mark() T.press("New track: go") T.till(20000, function() return not T.need("making") end) T.wait(60)
    local t = T.get("made")
    return t, t and T.need("trackLength")(t) or 0
  end
  W.me.car = nil refused("not on foot", function() T.press("New track: go") end, "get into a vehicle") W.me.car = W.mine
  T.choose("Shape", "From A to B")
  for i, km in ipairs({2, 4, 7}) do
    T.choose("Length of new tracks", i)
    local t, metres = made()
    T.ok("from A to B, " .. km .. " km", t and metres >= km * 900 and metres < km * 1300 and race() and race().t == t, string.format("%.0f m, %d checkpoints", metres, t and #t.cps or 0))
  end
  T.choose("Length of new tracks", 1)
  for _, h in ipairs({0, 90, 180, 270}) do
    local t = made(h)
    local x, y = t and t.cps[2].x - t.cps[1].x or 0, t and t.cps[2].y - t.cps[1].y or 0
    local on = -math.sin(math.rad(h)) * x + math.cos(math.rad(h)) * y
    T.ok("it begins the way you look: " .. h .. " degrees", t and on > 40, string.format("%.0f m on, checkpoint 2 at %.0f, %.0f", on, x, y))
  end
  T.choose("Shape", "A loop")
  local t, metres, a, b
  for _ = 1, 6 do                                            -- now and then the streets do not lead back: a different way each time
    t, metres = made() a, b = t and t.cps[1], t and t.cps[#t.cps]
    if t and a.x == b.x and a.y == b.y then break end
  end
  T.ok("a loop comes back", t and a.x == b.x and a.y == b.y and metres > 1200 and metres < 4000, string.format("%.0f m", metres))
  local smooth = true
  for i = 1, t and #t.cps - 1 or 0 do smooth = smooth and math.abs((t.cps[i].h - T.need("headingTo")(t.cps[i], t.cps[i + 1]) + 540) % 360 - 180) < .1 end
  T.ok("every arrow points to the next checkpoint", smooth)
  T.press("Give up the race") mark() T.press("Race the new track again")
  T.ok("again", race() and race().t == t)
  T.press("Give up the race") T.press("Keep the new track")
  T.ok("kept", #T.need("tracks") == 1 and T.need("tracks")[1] == t and t.name == "Track 1" and T.told("saved as Track 1"), T.notices())
  refused("once", function() T.press("Keep the new track") end, "saved already")
  T.fakeVh("road_near", function() return nil end)
  T.ok("no road here: it says so", not made() and not race() and T.told("no track from here"), T.notices())
  refused("nothing to keep", function() T.press("Keep the new track") end, "no new track")
end)

T.case("your list of tracks", function()
  begin({line(2000, 5), square()})
  local list = T.need("tracks")
  T.ok("the length", T.says("Length") == "2.0 km", T.says("Length"))
  T.fakeVh("units", function() return "imperial" end) T.ok("in miles", T.says("Length") == "1.2 mi", T.says("Length")) T.fakeVh("units", function() return "metric" end)
  T.choose("Track", 2) T.ok("a loop", T.says("Length") == "1.6 km, a loop", T.says("Length"))
  T.choose("Track", 1)
  list[1].best, list[1].splits = 90000, {0, 1000}
  T.ok("its best time", T.says("Best time here") == "1:30.00", T.says("Best time here"))
  list[2].best, list[2].splits, list[2].more = 40000, {0, 1000}, {l3 = {best = 130000, splits = {0, 1000}}}
  T.choose("Track", 2) T.choose("Laps (on a loop)", 1) T.ok("a loop, one lap", T.says("Best time here") == "0:40.00", T.says("Best time here"))
  T.choose("Laps (on a loop)", 3) T.ok("three laps have a best time of their own", T.says("Best time here") == "2:10.00", T.says("Best time here"))
  T.press("Forget the best time") T.ok("only that one is forgotten", T.says("Best time here") == "-" and list[2].best == 40000, T.says("Best time here"))
  T.choose("Track", 1) T.ok("not a loop: always the one", T.says("Best time here") == "1:30.00", T.says("Best time here")) T.choose("Laps (on a loop)", 1)
  T.press("Turn the track round")
  local back = list[3]
  T.ok("turned round: a track of its own", back and back.name == "North (back)" and back.cps[1].y == 2000 and back.cps[5].y == 0 and not back.best and math.abs(back.cps[1].h - 180) < .1 and back.cps[5].h == 180, T.says("Best time here"))
  T.set("pick", 1) T.need("rebuild")()
  T.press("Forget the best time")
  T.ok("forgotten", not list[1].best and not list[1].splits and T.says("Best time here") == "-")
  T.fakeVh("ask_text", function(_, was, fn) W.was = was fn("Harbour") end) T.press("Rename the track")
  T.ok("renamed", W.was == "North" and list[1].name == "Harbour" and T.row("Track", "choice") ~= nil, list[1].name)
  T.fakeVh("ask_text", function(_, _, fn) fn("") end) T.press("Rename the track")
  T.ok("not to nothing", list[1].name == "Harbour")
  mark() T.emit("places_ask", {}) T.wait(300)
  local n, v = T.sent("places")
  T.ok("Map markers gets the starts", n == 1 and v.from == "Races" and #v.list == 3 and v.list[1].name == "Harbour" and v.list[3].y == 2000, n == 1 and #v.list .. " places" or "nothing")
  mark() T.press("Delete the track")
  T.ok("deleted", #list == 2 and list[1].name == "Block" and T.told("track deleted"), T.notices())
  for i = 3, 20 do list[i] = line(2000, 5, "Track " .. i) end
  refused("no turning round with twenty", function() T.press("Turn the track round") end, "20 tracks is the limit")
  T.set("tracks", {}) T.need("rebuild")()
  refused("no track", function() T.press("Race this track") end, "no track yet")
end)

local function follow() T.set("nextRivals", 0) T.wait(60) end
local function finish(seconds)                               -- the whole track in so many seconds
  race().start = vh.ticks() - seconds * 1000
  drive(2, #race().t.cps) T.wait(200)
end
T.case("two prize races a day, then a stake", function()
  begin({west()})
  T.choose("How many", "1") T.toggle("Small tasks", false) T.toggle("Two prize races each game day", true)
  local day = 14
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return day end)
  T.ok("two are left", T.says("Prize races left today") == "2", T.says("Prize races left today"))
  go() finish(60) T.wait(100)
  T.ok("the first pays", T.purse() == 2500 and T.says("Prize races left today") == "1", "$" .. T.purse())
  local k, v = T.sent("income") T.ok("and is an income", k == 1 and v.sum == 2500 and v.kind == "prize" and v.from == ID, tostring(v and v.sum))
  go() finish(60) T.wait(100) T.ok("the second too", T.purse() == 5000 and T.says("Prize races left today") == "0", "$" .. T.purse())
  mark() go() T.ok("the third says that it is for honour", T.told("two prize races today") and not race().pays and #race().tasks == 0, T.notices())
  finish(60) T.wait(100) T.ok("and pays nothing", T.purse() == 5000 and T.told("place 1 of 2"), "$" .. T.purse())
  T.choose("Without prize money you race for", "$500") T.wait(60)
  mark() go() T.wait(200) T.ok("a stake of $500 is taken at the start", T.purse() == 4500 and race().stake == 500 and T.told("your stake: $500"), "$" .. T.purse() .. ", " .. T.notices())
  finish(60) T.wait(200) k, v = T.sent("income")
  T.ok("won: it comes back twice, half of it is an income", T.purse() == 5500 and T.told("you win the stake: $500") and k == 1 and v.sum == 500, "$" .. T.purse() .. ", " .. tostring(v and v.sum))
  local r = go().rivals[1] T.wait(200)
  for _, x in ipairs({-700, -1400, -2100}) do r.car.who.x = x follow() end
  mark() finish(60) T.wait(100) T.ok("lost: it is gone", T.purse() == 5000 and T.told("your stake of $500 is gone"), "$" .. T.purse())
  go() T.wait(200) mark() T.press("Give up the race") T.wait(100) T.ok("given up: gone as well", T.purse() == 4500 and T.told("is gone"), "$" .. T.purse())
  T.purse(100) mark() go() T.wait(200) T.ok("a wallet too thin: for honour", T.purse() == 100 and not race().stake and T.told("for honour"), T.notices()) T.press("Give up the race")
  T.purse(1000) go() T.wait(200) T.need("M").stop(race()) T.ok("the part goes off meanwhile: it is kept for you", T.says("Kept for you") == "$500", T.says("Kept for you")) T.press("Give up the race")
  mark() T.press("Collect prize money") T.wait(100) T.ok("your own money is no income", T.purse() == 1000 and T.sent("income") == 0, "$" .. T.purse())
  T.choose("Without prize money you race for", "$100") T.need("prizeDay", "=modes").stakes = 2 T.purse(1000) go() T.wait(200) T.ok("the third stake of the day", race().stake == 100, "") finish(60) T.wait(200)
  mark() go() T.wait(200) T.ok("won three times: nobody bets against you any more", race().stake == nil and T.told("three stakes today"), T.notices()) T.press("Give up the race")
  T.set("lived", 0, "=modes") day = 15 T.ok("a day slept away is no new one", T.says("Prize races left today") == "0", T.says("Prize races left today"))
  T.set("lived", 4500, "=modes") T.ok("the next day two again", T.says("Prize races left today") == "2", T.says("Prize races left today"))
  T.toggle("Two prize races each game day", false) T.ok("switched off: no limit", T.says("Prize races left today") == "no limit")
end)
T.case("time trial: your best time drives along", function()
  begin({line(2000, 5)})
  T.choose("How many", "3") T.choose("What you drive", "Time trial")
  local t = T.need("tracks")[1] t.best, t.splits = 100000, {0, 20000, 50000, 70000, 100000}
  local r = go()
  T.ok("alone, and without prize money", #W.spawned == 0 and not r.pays)
  local function ghost(ms) race().start = vh.ticks() - ms W.arrows = {} T.wait(40) for _, a in ipairs(W.arrows) do if a.x == 0 and a.y % 500 ~= 0 then return a.y end end end
  T.near("10 s: half way to the second", ghost(10000) or 0, 250, 6) T.near("35 s: half way to the third", ghost(35000) or 0, 750, 6) T.near("90 s", ghost(90000) or 0, 1500 + 500 * 2 / 3, 6)
  T.shot("your-best-time")
  T.ok("it is through the finish", ghost(100500) == nil)
  T.press("Give up the race") T.toggle("Your best time drives along", false) go() T.ok("switched off", ghost(10000) == nil) T.press("Give up the race")
  T.choose("Without prize money you race for", "$100") T.purse(1000) go() T.wait(200) mark() finish(90) T.wait(200)
  T.ok("a new best time wins the stake", T.purse() == 1100 and T.told("New best time!"), "$" .. T.purse() .. ", " .. T.notices())
  go() T.wait(200) finish(95) T.wait(200) T.ok("a slower one loses it", T.purse() == 1000, "$" .. T.purse())
  T.press("Forget the best time") mark() go() T.wait(200) T.ok("nothing to beat: for honour", T.purse() == 1000 and T.told("no best time to beat"), T.notices())
end)
T.case("elimination", function()
  begin({line(3000, 7)})
  T.choose("How many", "3") T.choose("What you drive", "Elimination") T.toggle("Small tasks", false)
  local r = go() local list = {table.unpack(r.rivals)}
  T.ok("three rivals, two cuts before the finish", #list == 3 and #r.cuts == 2 and r.cuts[1] == 2 and r.cuts[2] == 4, vh.json.encode(r.cuts))
  local _, top = T.task("race") T.ok("the line says when", top and top.left == "Next cut in 2 CP", top and top.left or "nothing")
  local function to(x, i, y) x.i = i x.car.who.x, x.car.who.y = 0, y end
  to(list[1], 3, 900) to(list[2], 3, 800) to(list[3], 2, 300)
  mark() drive(2, 3) T.wait(300)
  T.ok("the last one is out at the first cut", list[3].out and #race().rivals == 2 and T.told(list[3].name .. " is out, 3 of you left") and did("TASK_VEHICLE_DRIVE_WANDER") == 1, T.notices())
  to(list[1], 5, 1900) to(list[2], 5, 1800) mark() drive(4, 5) T.wait(300)
  T.ok("the second", list[2].out and #race().rivals == 1, T.notices())
  _, top = T.task("race") T.ok("the last cut is the finish", top and top.left == "The last cut is the finish", top and top.left or "nothing")
  race().start = vh.ticks() - 60000 mark() drive(6, 7) T.wait(300)
  T.ok("won: first of four, the prize as ever", T.told("place 1 of 4") and T.told("You win $5500"), T.notices())
  r = go() list = {table.unpack(r.rivals)} for _, x in ipairs(list) do to(x, 4, 1400) end
  mark() T.wait(400) T.ok("you are last: out", not race() and T.told("you were last. Out at place 4 of 4"), T.notices())
  T.choose("How many", "None") T.ok("never fewer than two", #go().rivals == 2)
end)
T.case("drift", function()
  begin({line(2000, 5)})
  T.choose("How many", "3") T.choose("What you drive", "Drift")
  local r = go() T.ok("alone, and points at the top", #W.spawned == 0 and select(2, T.task("race")).left == "Drift 0", select(2, T.task("race")).left)
  local M, d = T.need("M"), race().drift
  local function s(slip, speed, seconds, before) for _ = 1, math.floor(seconds * 4 + .5) do M.sample(race(), {slip = slip, speed = speed, before = before or speed, seconds = .25}) end end
  s(10, 20, 2) T.ok("ten degrees are none", d.run == 0)
  s(40, 5, 2) T.ok("nor at walking pace", d.run == 0)
  s(40, 20, 1) local one_ = d.run T.ok("40 degrees at 20 m/s for a second", one_ > 80 and one_ < 130 and d.points == 0, string.format("%.0f", one_))
  s(40, 20, 1) T.ok("the second second counts more", d.run > one_ * 2.2, string.format("%.0f", d.run))
  T.ok("it says so", M.left(race()):find("^Drift 0  %+%d+ x2%.0$") ~= nil, M.left(race()))
  local run = d.run s(0, 20, 1) T.near("driven out clean: it counts", d.points, run, .5) T.ok("and the next begins at one", d.run == 0 and d.time == 0)
  s(40, 20, 1) M.sample(race(), {slip = 40, speed = 10, before = 20, seconds = .25}) T.ok("a crash costs the drift you are in, not the others", d.run == 0 and math.abs(d.points - run) < .5)
  d.points = 850 mark() finish(200)
  T.ok("silver", T.told("850 drift points, silver. Your best here") and T.says("Most drift points here") == "850", T.notices())
  T.ok("no best time, no prize", not T.need("tracks")[1].best and T.purse() == 0)
  go() race().drift.points = 100 mark() finish(200) T.ok("no medal, the best stays", T.told("100 drift points. Your best: 850") and T.says("Most drift points here") == "850", T.notices())
end)
T.case("the league", function()
  begin({west()})
  T.choose("How many", "2") T.toggle("Prize money", false) T.toggle("Small tasks", false)
  local function sum() local all = 0 for i = 1, 9 do all = all + tonumber(T.says(i .. "."):match(", (%d+) points")) end return all end
  T.ok("a table of nine", sum() == 0 and T.says("Season of the league") == "1, race 1 of 8", T.says("Season of the league"))
  for i = 1, 3 do
    mark() T.press("Next race of the season") at(0, 0) T.till(1000, function() return race().state == "count" end) race().go = vh.ticks() - 1 T.wait(60)
    if i == 1 then T.ok("two of the eight, each in a car of their own", #race().rivals == 2 and T.need("M").DRIVERS[race().rivals[1].name] ~= nil and race().season == true, race().rivals[1].name) end
    finish(40) T.ok("race " .. i, T.told("season race " .. i .. " of 8: place"), T.notices())
  end
  T.ok("three races: 39 points each time", sum() == 117 and T.says("Season of the league") == "1, race 4 of 8", sum() .. ", " .. T.says("Season of the league"))
  local before = 1e9 local falling = true for i = 1, 9 do local p = tonumber(T.says(i .. "."):match(", (%d+) points")) falling = falling and p <= before before = p end
  T.ok("best first", falling) for i = 1, 9 do T.value("table " .. i, T.says(i .. ".")) end
  T.shot("street-league")
  local k, v = T.sent("news") T.ok("the news hear of each race", k >= 1 and v.kind == "sport", v and v.text or "")
  T.get("league", "=modes").race = 8 T.get("league", "=modes").points = {You = 70}
  mark() T.press("Next race of the season") at(0, 0) T.till(1000, function() return race().state == "count" end) race().go = vh.ticks() - 1 T.wait(60) finish(40)
  T.ok("the eighth: you win the season, a new one begins", T.told("You win the street league") and T.says("Season of the league") == "2, race 1 of 8, 1 won" and sum() == 0, T.says("Season of the league"))
  T.need("M").look = 6 T.ok("Knox pushes", T.says("Car and way to drive") == "dominator7  ·  pushes", T.says("Car and way to drive"))
end)
T.case("they remember", function()
  begin({west()})
  T.choose("How many", "1") T.toggle("Prize money", false)
  mark() local name = go().rivals[1].name T.ok("strangers have nothing to say", not T.told(name .. ":"), T.notices())
  finish(60)
  local m = T.need("mem", "=modes")[name] T.ok("you won once", m and m.met == 1 and m.won == 1 and m.last == "won", vh.json.encode(m or {}))
  for k in pairs(T.need("M").DRIVERS) do if k ~= name then T.need("mem", "=modes")[k] = {met = 2, won = 0, lost = 2, last = "lost"} end end
  mark() local other = go().rivals[1].name T.ok("now they have a word for you", T.told(other .. ":"), T.notices()) T.press("Give up the race")
  T.ok("saved", vh.store.get(ID .. ".mem", {})[name] ~= nil)
end)
T.case("racing for the car", function()
  begin({west()})
  T.choose("How many", "3") T.toggle("Prize money", false) T.choose("Without prize money you race for", "The car")
  mark() local r = go().rivals[1]
  T.ok("one rival", race().field == 1 and T.told("for the car"), T.notices())
  mark() finish(60)
  T.ok("won: the driver gets out, the car stays", did("TASK_LEAVE_ANY_VEHICLE", r.ped.who) == 1 and not r.car.who.gone and T.told("leaves you the car") and marks() == 1, T.notices())
  W.me.car = r.car.who T.wait(1200) T.ok("you get in: the marker goes", marks() == 0)
  W.me.car, W.me.x = W.mine, r.car.who.x + 200 T.wait(1200) W.me.x = 0 T.ok("left behind: the menu may take it away", r.car.who.released == true)
  W.mine.x = 0 r = go().rivals[1] for _, x in ipairs({-700, -1400, -2100}) do r.car.who.x = x follow() end
  T.purse(3000) mark() finish(60) T.ok("lost: they ask for yours", T.told("That car is mine now"), T.notices())
  T.answer("yes") T.wait(200) T.ok("bought back for $2,000", T.purse() == 1000 and T.told("you keep the car"), "$" .. T.purse())
  W.mine.x = 0 r = go().rivals[1] for _, x in ipairs({-700, -1400, -2100}) do r.car.who.x = x follow() end finish(60)
  mark() T.answer("no") T.wait(1200) T.ok("handed over: not while you sit in it", did("SET_VEHICLE_DOORS_LOCKED") == 0)
  W.me.car = nil T.wait(1300) T.ok("then its doors are locked", did("SET_VEHICLE_DOORS_LOCKED") == 1) W.me.car = W.mine
  W.mine.x = 0 r = go().rivals[1] for _, x in ipairs({-700, -1400, -2100}) do r.car.who.x = x follow() end finish(60)
  T.answer(nil, "timeout") T.ok("no answer: you keep it, and they will not forget", T.need("mem", "=modes")[r.name].grudge == true, T.notices())
end)
T.case("a night race", function()
  begin({west()})
  local h = 23 T.fake("CLOCK::GET_CLOCK_HOURS", function() return h end)
  T.choose("How many", "1") T.toggle("Prize money", false) T.choose("Without prize money you race for", "$1,000")
  T.purse(2000) go() T.ok("switched off: a race like any other", not race().policeAt) T.press("Give up the race")
  T.toggle("Night races bring the police", true) h = 12 T.purse(2000) go() T.ok("not by day", not race().policeAt) T.press("Give up the race")
  h = 23 T.purse(2000) mark() go() T.wait(200) T.ok("at night somebody will call", race().policeAt >= .3 and race().policeAt <= .7) race().policeAt = .3
  T.ok("not at the start", did("VI_RAISE_PLAYER_WANTED_LEVEL") == 0) race().start = vh.ticks() - 60000 drive(2, 2) T.wait(100)
  local k, v = T.sent("offence") local n, a = did("VI_RAISE_PLAYER_WANTED_LEVEL") T.ok("one star, one offence", n == 1 and a[2] == 1 and k == 1 and v.what == "Street race at night" and v.grade == 2 and T.told("called the police"), T.notices())
  drive(3, 4) T.wait(200) T.ok("won at night: two and a half times the stake", T.purse() == 3500, "$" .. T.purse())
  W.stars = 2 T.purse(2000) go() race().policeAt = .3 mark() drive(2, 2) T.wait(100) T.ok("stars you have already stay as they are", did("VI_RAISE_PLAYER_WANTED_LEVEL") == 0)
end)
T.case("tracks as text", function()
  begin({line(2000, 5), square()})
  local file T.fakeVh("write_file", function(name, text) file = {name, text} return true end) T.fakeVh("read_file", function(name) return file and name == file[1] and file[2] or nil end)
  mark() T.press("Read tracks from the text file") T.ok("no file: it says so", T.told("there is no race-tracks.txt"), T.notices())
  mark() T.press("Write all tracks to a text file") T.ok("written", file and file[1] == "race-tracks.txt" and T.told("2 tracks written") and file[2]:find("VINCO-TRACK;1;North;0.0,0.0,0.0;0.0,500.0,0.0", 1, true), T.notices())
  mark() T.press("Read tracks from the text file") T.ok("what you have is not taken twice", #T.need("tracks") == 2 and T.told("no new track"), T.notices())
  local list = T.need("tracks") list[2] = nil list[1] = nil T.press("Read tracks from the text file")
  T.ok("read again: the same two", #list == 2 and list[1].name == "North" and #list[2].cps == 5 and list[2].cps[2].y == 400 and math.abs(list[2].cps[2].h - 270) < .1, #list .. " tracks")
  local typed T.fakeVh("ask_text", function(_, _, fn) fn(typed) end)
  local function try(what, text) typed = text mark() T.press("Type or paste one track") T.ok(what, #list == 2 and T.told("that is no track"), T.notices()) end
  try("nothing", "") try("two points are none", "VINCO-TRACK;1;A;0,0,0;0,100,0") try("no numbers", "VINCO-TRACK;1;A;0,0,0;x,y,z;0,200,0") try("outside the map", "VINCO-TRACK;1;A;0,0,0;0,99999,0;0,200,0")
  try("points far apart", "VINCO-TRACK;1;A;0,0,0;0,5000,0;0,5100,0") try("something else", "return os.exit()") try("a hundred and one points", "VINCO-TRACK;1;A" .. (function() local t = "" for i = 1, 101 do t = t .. ";0," .. i * 50 .. ",0" end return t end)())
  typed = "VINCO-TRACK;1;Pier;0,0,0;0,150.5,0;80,300,2" T.press("Type or paste one track") T.ok("a good one", #list == 3 and list[3].name == "Pier" and list[3].cps[2].y == 150.5, #list .. " tracks")
end)

local function taken() local left = 0 for _, e in ipairs(W.spawned) do if not e.gone then left = left + 1 end end return #W.spawned > 0 and left == 0, left .. " of " .. #W.spawned .. " left" end
T.case("the part goes off in the middle of a race", function()
  T.later(function() if not runs() then turn(true) end end)
  begin({west()})
  T.choose("How many", "2") go()
  turn(false)
  T.ok("the rivals are taken away", taken())
end)

T.case("the part goes off after a race", function()
  T.later(function() if not runs() then turn(true) end end)
  begin({west()})
  T.choose("How many", "2") go() T.press("Give up the race")
  T.ok("they drive off", did("TASK_VEHICLE_DRIVE_WANDER") == 2 and not taken())
  turn(false)
  T.ok("the rivals on their way home are taken away, too", taken())
end)

T.case("in the real streets", function()
  local ped = vh.native("PLAYER::PLAYER_PED_ID")
  local here, h = vh.native("ENTITY::GET_ENTITY_COORDS", ped, true), vh.native("ENTITY::GET_ENTITY_HEADING", ped)
  begin()
  T.choose("Length of new tracks", 1)
  W.mine.x, W.mine.y, W.mine.h = here.x, here.y, h
  ASK.GET_ENTITY_COORDS = function(e) return {x = e.who.x, y = e.who.y, z = here.z} end
  T.later(function() ASK.GET_ENTITY_COORDS = function(e) return {x = e.who.x, y = e.who.y, z = .5} end end)
  T.press("New track: go") T.till(20000, function() return not T.need("making") end)
  local t = T.get("made")
  T.game("a track along the roads around you", t and #t.cps >= 5, t and string.format("%d checkpoints, %.0f m", #t.cps, T.need("trackLength")(t)) or T.notices())
  T.press("Give up the race")
  -- the start arrow ten metres ahead of you: it has to point away from you
  T.fakeVh("draw_arrow3d", function(...) return vh.draw_arrow3d(...) end)
  local deg = math.deg(h)
  T.set("tracks", {{name = "Ahead", cps = {{x = here.x - math.sin(h) * 10, y = here.y + math.cos(h) * 10, z = here.z - 1, h = deg}, {x = 0, y = 0, z = 0, h = deg}, {x = 1, y = 0, z = 0, h = deg}}}})
  W.mine.speed = 5.0 T.press("Race this track") T.wait(500)
  T.shot("arrow-points-away-from-you")
  T.press("Give up the race")
  -- a car is put down with the heading in radians
  local at_ = {x = here.x - math.sin(h) * 12, y = here.y + math.cos(h) * 12, z = here.z + .5}
  local model = vh.find_model("sultan")
  local car = model and vh.spawn_vehicle(model, at_, 2.0)
  if not car then return T.skip("a car's heading in radians", "the game made none: experimental spawning is off") end
  T.later(function() vh.delete(car) end)
  T.wait(500)
  local now = vh.native("ENTITY::GET_ENTITY_HEADING", car)
  T.game("a car put down with 2.0 radians stands that way", math.abs((now - 2.0 + math.pi) % (2 * math.pi) - math.pi) < .35, string.format("%.2f", now))
end)
