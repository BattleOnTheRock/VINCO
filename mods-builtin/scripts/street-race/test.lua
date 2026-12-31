-- Test of Street race (docs/mod-tests.md): recording, the race from the start to the prize, laps, rivals, tasks, made tracks.
-- The cars exist only here: this test answers what the mod asks about them and writes down what it tells the rivals. Nobody
-- has to drive, nothing is spawned but one car in the last case, and it is deleted.
-- What the test itself asks of vh, as it was before T.fakeVh puts something in its place: a fake that calls vh.native would call itself.
local vh = (function(all) local own = {} for name, f in pairs(all) do own[name] = f end return setmetatable(own, {__index = all}) end)(vh)
local ID = "street-race"

local W                                                      -- the cars of the running case
local BODY = {__eq = function(a, b) return a.who == b.who end, __tostring = function(a) return "entity " .. a.who.name end}
local function as(who) return who and setmetatable({who = who}, BODY) or nil end        -- a new object each time, as in the game
local ASK = {
  PLAYER_PED_ID = function() return as(W.me) end, GET_VEHICLE_PED_IS_USING = function(e) return as(e.who.car) end,
  GET_ENTITY_COORDS = function(e) return {x = e.who.x, y = e.who.y, z = .5} end, GET_ENTITY_HEIGHT_ABOVE_GROUND = function() return .5 end,
  GET_ENTITY_HEADING = function(e) return e.who.h end,       -- radians, 0 is north, growing to the left
  GET_ENTITY_SPEED = function(e) return e.who.speed or 0.0 end, IS_VEHICLE_STOPPED = function(e) return (e.who.speed or 0) < .1 end,
  DOES_ENTITY_EXIST = function(e) return not e.who.gone end, GET_PLAYER_WANTED_LEVEL = function() return W.stars or 0 end, IS_PED_BEING_ARRESTED = function() return W.arrest and 1 or 0 end, IS_ENTITY_DEAD = function(e) return e.who.dead == true end,
  GET_VEHICLE_ESTIMATED_MAX_SPEED = function() return W.most or 50.0 end,
}
local TOLD = {}
for name in ([[SET_ENTITY_AS_MISSION_ENTITY SET_PED_INTO_VEHICLE SET_BLOCKING_OF_NON_TEMPORARY_EVENTS SET_DRIVER_ABILITY SET_DRIVER_AGGRESSIVENESS
  SET_VEHICLE_ENGINE_ON SET_VEHICLE_ON_GROUND_PROPERLY TASK_VEHICLE_DRIVE_TO_COORD TASK_VEHICLE_DRIVE_WANDER
  SET_DRIVE_TASK_CRUISE_SPEED SET_ENTITY_COORDS_NO_OFFSET SET_ENTITY_HEADING TASK_LEAVE_ANY_VEHICLE TASK_WANDER_STANDARD SET_VEHICLE_DOORS_LOCKED VI_RAISE_PLAYER_WANTED_LEVEL]]):gmatch("%S+") do TOLD[name] = true end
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
  if short == "SET_ENTITY_COORDS_NO_OFFSET" then local e, to = ... e.who.x, e.who.y = to.x, to.y end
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
  T.fakeVh("model_key", function() return W.who or 555 end)
  T.fakeVh("nearby_vehicles", function() return {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", false)
  T.fakeVh("mission", function() return W.story == true end)
  T.fakeVh("after", function(ms, fn) if ms < 30000 then return vh.after(ms, fn) end W.after[#W.after + 1] = {ms, fn} end)
  T.fakeVh("draw_arrow3d", function(x, y, _, h, o) W.arrows[#W.arrows + 1] = {x = x, y = y, h = h, big = o.turn, size = o.size} end)
  T.fakeVh("draw_text", function(text) W.words[#W.words + 1] = text end) T.fakeVh("draw_rect", function() end)
  T.fakeVh("units", function() return "metric" end)
  for k, v in pairs({tracks = list or {}, stats = {races = 0, wins = 0, earned = 0}, owed = 0, pick = 1, making = false, paying = false}) do
    local was = T.get(k) T.set(k, v) T.later(function() T.set(k, was) end)
  end
  local c = T.need("cfg") T.keep(c)                          -- a plain race, prizes without a limit: the cases about the rest switch it on
  c.fair = false                                             -- the cases of its own have it on
  c.kind, c.two, c.stake, c.night, c.ghost, c.again, c.invite, c.beto = 1, false, 1, false, true, false, false, false
  T.set("again", nil, "=modes") T.set("meet", nil, "=modes")
  local fresh = {away = {}, beto = {}, mem = {}, league = {season = 1, race = 1, points = {}, titles = 0}, prizeDay = {day = -1, count = 0}}
  for k, v in pairs(fresh) do local was = T.get(k, "=modes") T.set(k, v, "=modes") T.later(function() T.set(k, was, "=modes") vh.store.set(k, was) end) end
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
  W.mine.speed = 0.0 at(c.x, c.y) T.till(4000, function() return race().state == "count" end)      -- five rivals: a frame or more for each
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
  T.ok("saved", #vh.store.get("tracks", {}) == 1)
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
  local before = vh.ticks() at(0, 5)                         -- the three seconds begin somewhere between here and now
  T.ok("you stop at the start: three seconds", race().state == "count" and race().go - 3000 >= before and race().go - 3000 <= vh.ticks() and T.says("Now") == "Get ready", T.says("Now"))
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
  go() mark() W.me.car = nil T.wait(300)
  T.ok("thrown out: ten seconds to get back in", race() ~= nil and tostring(T.task("race")):find("Back into your vehicle") ~= nil, T.task("race"))
  W.me.car = W.mine T.wait(100) T.ok("back in: it goes on", race() ~= nil and race().outAt == nil, T.notices())
  W.me.car = nil T.wait(100) race().outAt = vh.ticks() - 10500 T.wait(100)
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
  T.press("Race this track") at(0, 0) T.wait(1000)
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
    T.till(4000, function() return race().state == "count" end)      -- they all stand there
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
    local from = vh.ticks()                                  -- by the clock, not by a number of steps: a step takes longer with slow frames
    repeat
      local t = vh.ticks()
      T.wait(100) y = y + (vh.ticks() - t) / 60 W.mine.y = y
    until vh.ticks() - from >= math.max(seconds * 1000, 800)   -- two looks of the mod at least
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
  T.choose("Shape", "From A to B")
  T.fakeVh("road_near", function(p) return {x = 0, y = math.min(50, math.floor(p.y / 10 + .5) * 10), z = 0}, 0 end)
  t, metres = made(0)
  T.ok("the road ends in front of you: the other way", t and metres >= 1800 and t.cps[2].y < t.cps[1].y, string.format("%.0f m", metres))
  T.fakeVh("road_near", function(p)
    if math.abs(p.x) < 45 then return {x = 0, y = math.max(-40, math.min(40, p.y)), z = 0}, 0 end
    return {x = 90, y = math.floor(p.y / 10 + .5) * 10, z = 0}, 0
  end)
  t, metres = made(0)
  T.ok("a short side road: the big one beside it", t and metres >= 1800 and t.cps[1].x == 90, string.format("%.0f m", metres))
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
  local n = #race().t.cps
  race().start = vh.ticks() - seconds * 1000 + 5000
  drive(2, n - 1) race().start = vh.ticks() - seconds * 1000      -- set anew for the last one: how long the others took does not count
  drive(n, n) T.wait(200)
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
  T.purse(1000) go() T.wait(200) T.need("M").stop(race()) T.ok("the mod goes off meanwhile: it is kept for you", T.says("Kept for you") == "$500", T.says("Kept for you")) T.press("Give up the race")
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
    mark() T.press("Next race of the season") at(0, 0) T.till(4000, function() return race().state == "count" end) race().go = vh.ticks() - 1 T.wait(60)
    if i == 1 then T.ok("two of the eight, each in a car of their own", #race().rivals == 2 and T.need("M").DRIVERS[race().rivals[1].name] ~= nil and race().season == true, race().rivals[1].name) end
    finish(40) T.ok("race " .. i, T.told("season race " .. i .. " of 8: place"), T.notices())
  end
  T.ok("three races: 39 points each time", sum() == 117 and T.says("Season of the league") == "1, race 4 of 8", sum() .. ", " .. T.says("Season of the league"))
  local before = 1e9 local falling = true for i = 1, 9 do local p = tonumber(T.says(i .. "."):match(", (%d+) points")) falling = falling and p <= before before = p end
  T.ok("best first", falling) for i = 1, 9 do T.value("table " .. i, T.says(i .. ".")) end
  T.shot("street-league")
  local k, v = T.sent("news") T.ok("the news hear of each race", k >= 1 and v.kind == "sport", v and v.text or "")
  T.get("league", "=modes").race = 8 T.get("league", "=modes").points = {You = 70}
  mark() T.press("Next race of the season") at(0, 0) T.till(4000, function() return race().state == "count" end) race().go = vh.ticks() - 1 T.wait(60) finish(40)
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
  T.ok("saved", vh.store.get("mem", {})[name] ~= nil)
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
  W.me.car = nil T.wait(1300) T.ok("then its doors are locked", did("SET_VEHICLE_DOORS_LOCKED") == 1)
  local _, v = T.sent("car_lost") T.ok("whoever keeps your cars hears whose it is now", v and v.key == "555" and v.to == r.name and v.at ~= nil, v and tostring(v.to)) W.me.car = W.mine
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
T.case("something stands on the grid", function()
  begin({west()})
  T.choose("How many", "2") T.toggle("Small tasks", false)
  local taken = 4
  T.fake("MISC::IS_POSITION_OCCUPIED", function() taken = taken - 1 return taken >= 0 end)
  mark() local r = go().rivals
  T.ok("two rows taken: they line up behind them", #r == 2 and math.min(r[1].car.who.x, r[2].car.who.x) >= 22, tostring(r[1] and r[1].car.who.x)) T.press("Give up the race")
  taken = 7 mark() T.choose("How many", "2") r = go().rivals T.ok("room for one: one drives, and it says so", #r == 1 and race().field == 1 and T.told("room for 1 of 2 others"), T.notices()) T.press("Give up the race")
  local full = true T.fake("MISC::IS_POSITION_OCCUPIED", function() return full end)
  local before = #W.spawned mark() T.press("Race this track") at(0, 0) T.wait(500)
  T.ok("no room at all: nobody is put into another car, the start waits", #W.spawned == before and race().state == "to_start" and T.told("Wait here"), T.notices())
  mark() full = false race().look = 0 T.wait(300) T.ok("then there is room: it goes on, and it was said once", race().state == "count" and #race().rivals == 2 and not T.told("Wait here"), race().state)
  T.press("Give up the race")
end)
local function bet()                                          -- a race with $500 on it
  T.choose("How many", "1") T.toggle("Prize money", false) T.choose("Without prize money you race for", "$500") T.purse(2000) mark() go() T.wait(250)
  return T.purse() == 1500 and race().stake == 500
end
T.case("nobody's fault: the stake comes back", function()
  begin({west()})
  T.ok("the stake is out", bet() and T.need("away", "=modes")["22B"].sum == 500, "$" .. T.purse())
  W.story = true T.wait(1300) T.ok("a mission: called off, and the money is back", not race() and T.purse() == 2000 and T.told("a mission begins") and T.sent("expense") == 0 and T.sent("income") == 0, "$" .. T.purse() .. ", " .. T.notices())
  local k, v = T.sent("untaxed") T.ok("not an income, and not spent", k == 2 and v.amount == 500 and next(T.need("away", "=modes")) == nil, k .. " told")
  W.story = false T.wait(60) bet() W.arrest = true T.wait(1300) T.ok("an arrest", not race() and T.purse() == 2000 and T.told("under arrest"), "$" .. T.purse())
  W.arrest = false bet() W.arrest = true W.me.car = nil T.wait(200) T.ok("pulled out of the car by an officer: no leaving", not race() and T.purse() == 2000, "$" .. T.purse())
  W.arrest, W.me.car = false, W.mine bet() T.emit("custody", {on = true, place = "prison"}) T.wait(200) T.ok("a cell", not race() and T.purse() == 2000, "$" .. T.purse())
  bet() T.emit("own_arrest", {}) T.wait(200) T.ok("Police Supremacy", not race() and T.purse() == 2000, "$" .. T.purse())
  T.emit("custody", "rubbish") T.emit("custody", {}) T.wait(60)
  -- a load: the wallet tells which save it is
  local M, back = T.need("M"), T.need("lookBack", "=modes")
  bet() mark() M.loaded(race()) T.set("race", nil) back(1) T.wait(200) T.ok("a save from the middle of the race: it comes back", T.purse() == 2000 and T.told("your stake of $500 comes back"), "$" .. T.purse())
  back(1) T.wait(200) T.ok("once", T.purse() == 2000, "$" .. T.purse())
  bet() M.loaded(race()) T.set("race", nil) T.purse(2000) mark() back(1) T.wait(200) T.ok("an older save: the wallet has it already", T.purse() == 2000 and T.sent("untaxed") == 0, "$" .. T.purse())
  bet() M.loaded(race()) T.set("race", nil) W.who = 556 back(1) T.wait(200) T.ok("the other one of the two: not theirs", T.purse() == 1500, "$" .. T.purse())
  W.who = nil back(1) T.wait(200) T.ok("it waits for whoever put it down", T.purse() == 2000, "$" .. T.purse())
  bet() W.me.car = nil T.wait(100) race().outAt = vh.ticks() - 10500 T.wait(200) T.ok("whoever gets out has lost it", not race() and T.purse() == 1500 and T.told("is gone"), "$" .. T.purse())
  local n_, e = T.sent("expense") T.ok("with a reason and the time", n_ == 1 and e.from == ID and e.what:find("lost") and e.free and type(e.t) == "number", tostring(e and e.what)) W.me.car = W.mine
end)
T.case("tempers and what they remember", function()
  begin({west()})
  local M, mem = T.need("M"), T.need("mem", "=modes")
  M.look = 6 T.ok("a stranger", T.says("Temper"):find("Hot", 1, true) and T.says("Your last race") == "You have not met yet" and T.says("Between you two") == "Nothing yet", T.says("Between you two"))
  local function push(name) local p, h = 0, 0 for _ = 1, 200 do local a, b = M.profile(name) p, h = p + a / 200, h + b / 200 end return p, h end
  local p1, h1 = push("Knox") local c1 = push("Santos")
  for _, x in ipairs({"Knox", "Santos"}) do mem[x] = {met = 1, won = 1, lost = 0, last = "won"} end
  local p2, h2 = push("Knox") local c2 = push("Santos")
  T.ok("beaten: the hot-headed one pushes and loses time, the cold one learns", h2 > h1 + .2 and p2 < p1 and c2 > c1 + .01, string.format("%.2f %.2f, %.3f %.3f", h1, h2, c1, c2))
  T.toggle("Prize money", false) T.need("challenge", "=modes")(T.need("tracks")[1], "Knox", 0) at(0, 0) T.till(4000, function() return race().state == "count" end) race().go = vh.ticks() - 1 T.wait(60)
  T.ok("the one you asked for", #race().rivals == 1 and race().rivals[1].name == "Knox")
  local r = race().rivals[1] for _, x in ipairs({-700, -1400, -2100}) do r.car.who.x = x follow() end r.ms = 57600 finish(60)
  T.ok("the race in words", T.says("Your last race"):find("^They beat you on .+ by 2%.%d s, today$") ~= nil, T.says("Your last race"))
  mem.Knox.run = 3 T.ok("three in a row", T.says("Between you two") == "They do not take you seriously any more", T.says("Between you two"))
  mem.Knox.grudge = true T.purse(500) mark() T.press("Pay what you owe them") T.wait(200) T.ok("a debt, and no money", T.told("not paid") and mem.Knox.grudge, T.notices())
  T.purse(2500) mark() T.press("Pay what you owe them") T.wait(200) local k, e = T.sent("expense") T.ok("settled: back in the game", not mem.Knox.grudge and T.purse() == 500 and k == 1 and e.what == "a car owed to Knox" and e.t ~= nil, "$" .. T.purse())
  mark() T.press("Pay what you owe them") T.ok("nothing owed", T.told("you owe Knox nothing"), T.notices())
  mem["Rosa of the crew"] = {met = 1, won = 0, lost = 1, grudge = true} T.later(function() mem["Rosa of the crew"] = nil end) T.purse(2500)
  mark() T.emit("contacts_ask", {}) T.wait(60) local _, c = T.sent("contacts") local there for _, a in ipairs(c.list[1].acts) do if a.act == "debt:Rosa of the crew" then there = true end end T.ok("somebody of your crew you owe a car: in Beto's list", there == true)
  T.press("Pay what you owe them") T.wait(60) T.ok("and on the page: it asks first", T.panel() ~= nil and T.purse() == 2500, T.panel() and T.panel().text) T.answer("yes") T.wait(200) T.ok("settled", not mem["Rosa of the crew"].grudge and T.purse() == 500, "$" .. T.purse())
end)
T.case("a rematch, and Beto", function()
  begin({west()})
  local c = T.need("cfg") T.toggle("Prize money", false) T.choose("How many", "1")
  mark() T.press("Race them again") T.ok("nobody yet", T.told("nobody to race again yet"), T.notices())
  c.again = true local real = math.random math.random = function(a, b) if not a then return .5 end return b and a or 1 end T.later(function() math.random = real end)
  -- the long ones stay out, as in begin(): handed to the menu as they are they fired in a later case, on cars that exist only here
  T.fakeVh("after", function(ms, fn) if ms >= 30000 then W.after[#W.after + 1] = {ms, fn} return end return vh.after(ms == 8000 and 50 or ms, fn) end) local S = T.need("S", "=modes") T.keep(S) S.free = function() return not W.story end
  T.purse(2000) go() local name = race().rivals[1].name finish(60) T.wait(250)
  T.answer("yes") T.wait(200) T.ok("the loser wants another go, and gets it", race() ~= nil and race().only[1] == name and race().bet == 100, race() and tostring(race().bet) or T.notices())
  T.press("Give up the race") T.ok("the row does it, too", T.says("Ready for a rematch"):find(name, 1, true) == 1, T.says("Ready for a rematch"))
  c.again = false mark() T.press("Race them again") T.wait(60) T.ok("the same one", race() ~= nil and race().only[1] == name, T.notices()) T.press("Give up the race")
  -- Beto
  T.set("beto", {}, "=modes") T.ok("he does not know you", T.says("Beto's word on you") == "50 of 100, stakes of $500" and T.says("Why") == "He does not know you yet", T.says("Beto's word on you"))
  mark() T.emit("contacts_ask", {}) T.wait(60) local n_, v for _, x in ipairs({T.sent("contacts")}) do if type(x) == "table" then v = x end end
  T.ok("he is in the phone", v and v.from == ID and v.list[1].name == "Beto" and v.list[1].acts[1].right == "$500" and not v.list[1].acts[1].why, v and vh.json.encode(v.list) or "nothing")
  T.emit("contact_call", {from = ID, id = "beto", act = "race"}) T.wait(60) T.ok("a race for $500", race() ~= nil and race().bet == 500 and race().invited and #race().only == 1, T.notices())
  T.press("Give up the race") T.ok("left standing: he remembers it", T.says("Beto's word on you") == "42 of 100, stakes of $500" and T.says("Why"):find("(-8)", 1, true), T.says("Why"))
  T.press("Ask Beto for a race") at(0, 0) T.till(4000, function() return race().state == "count" end) race().go = vh.ticks() - 1 T.wait(250) T.ok("the stake is his, not the one of the row", race().stake == 500 and T.purse() == 1500, "$" .. T.purse()) finish(60) T.wait(200)
  T.ok("driven to the end: +5, and the pot", T.says("Beto's word on you") == "47 of 100, stakes of $500" and T.purse() == 2500, T.says("Beto's word on you") .. ", $" .. T.purse())
  W.who = 556 T.ok("the other one starts anew", T.says("Beto's word on you"):find("^50") ~= nil, T.says("Beto's word on you")) W.who = nil
  W.mine.x, W.me.x = 9000, 9000 T.wait(60) mark() T.press("Ask Beto for a race") T.ok("no track near", not race() and T.told("within five kilometres"), T.notices()) W.mine.x, W.me.x = 0, 0
  W.me.car = nil mark() T.press("Ask Beto for a race") T.ok("on foot", not race() and T.told("get into a vehicle first"), T.notices()) W.me.car = W.mine
  -- he calls
  local invite = T.need("invite", "=modes") S.mayCall = function() return S.free() end S.called = function() W.called = (W.called or 0) + 1 end S.hour = function() return 20 end
  T.set("nextCall", 0, "=modes") invite() T.ok("switched off: he does not", not W.called)
  c.invite, W.story = true, true invite() T.ok("nor in a mission", not W.called) W.story = false
  invite() T.ok("now he does, and the others wait", W.called == 1) T.answer("no") T.wait(60) T.ok("not tonight: nothing happens", not race() and T.says("Beto's word on you"):find("^47") ~= nil, T.says("Beto's word on you"))
  invite() T.ok("not again at once", W.called == 1) T.set("nextCall", 0, "=modes") invite() T.answer("yes") T.wait(60) T.ok("on my way", race() ~= nil and race().invited, T.notices())
  W.story = true T.wait(1300) T.ok("a mission in between is not your fault", not race() and T.says("Beto's word on you"):find("^47") ~= nil, T.says("Beto's word on you")) W.story = false
  -- he stands at the start
  local stood, sent = nil, 0 S.room = function() return W.full and 0 or 3 end S.seen = function() return W.look end S.passer = function() return 77 end S.keep = function() return "0x4D" end
  S.person = function(o) stood = o return {ped = as({name = "Beto", x = o.at.x, y = o.at.y})} end S.leave = function() sent = sent + 1 end
  c.beto = true T.choose("How many", "1") W.mine.x, W.mine.speed, W.look = 100, 5.0, true T.press("Race this track") T.wait(1200) T.ok("not while you look", not stood)
  W.look = false T.wait(1200) T.ok("beside the line, facing the road", stood and stood.name == "Beto" and math.abs(math.abs(stood.at.y) - 7) < .1 and math.abs(stood.at.x) < .1, stood and vh.json.encode(stood.at) or "nobody")
  T.press("Give up the race") T.ok("he goes when it is over", sent == 1) c.beto = false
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

-- L6-11: the count of the minutes lived was written every 20 seconds, for 75 minutes after the first race of a day.
T.case("the minutes lived are counted often and written seldom", function()
  begin({west()})
  local writes, own, counted = 0, T.need("_ENV").vh.store, {}      -- the part's own store: its keys carry no name of the part
  for k, v in pairs(own) do counted[k] = v end
  counted.set = function(key, value) if key == "prizeLived" then writes = writes + 1 end return own.set(key, value) end
  T.fakeVh("store", counted)
  local was = T.get("lived", "=modes")
  T.later(function() T.set("lived", was, "=modes") if T.has("livedKept", "=modes") then T.set("livedKept", was, "=modes") end own.set("prizeLived", was) end)
  T.set("lived", 0, "=modes")
  T.wait(41000)
  local lived = T.get("lived", "=modes")
  T.ok("forty seconds: counted twice, written not once", lived >= 40 and lived <= 60 and writes == 0, lived .. " s counted, " .. writes .. " written")
  T.set("livedKept", lived - 290, "=modes") T.wait(20500)
  T.ok("after five minutes it is written", writes == 1 and vh.store.get("prizeLived") == T.get("lived", "=modes"), writes .. " written")
  T.set("lived", 4480, "=modes") T.wait(20500)
  T.ok("and when the day is full", writes == 2 and vh.store.get("prizeLived") == 4500, writes .. " written, " .. tostring(vh.store.get("prizeLived")))
end)

-- L6-10: with no race and no recording the frame asked the game for you and your car, in every picture.
T.case("nothing runs: the game is asked nothing", function()
  begin({west()})
  local asked, ped = 0, ASK.PLAYER_PED_ID
  ASK.PLAYER_PED_ID = function() asked = asked + 1 return ped() end
  T.later(function() ASK.PLAYER_PED_ID = ped end)
  T.wait(400)
  T.ok("no race: not once a picture", asked <= 1, asked .. " times in 400 ms")
  local r = go() asked = 0 T.wait(200)
  T.ok("a race: it looks again", asked >= 2 and r ~= nil, asked .. " times in 200 ms")
  T.press("Give up the race")
end)

-- L6-13: a race was no scene for the others: Street life and City traffic began theirs on the track, Speed records offered a duel.
T.case("a race is a scene for the others, until it ends", function()
  begin({west()})
  local function told() return (T.sent("event_running")) end
  local function scene(what, finish)
    mark() go() T.wait(100)
    local n_, v = T.sent("event_running")
    T.ok(what .. ": told while it runs", race() ~= nil and n_ >= 1 and v.id == ID, n_ .. " told")
    finish() T.wait(250) mark() T.wait(3300)
    T.ok(what .. ": over, and not told any more", not race() and told() == 0, told() .. " told, " .. tostring(race() and race().state))
  end
  T.press("Race this track") T.wait(60)      -- you stand at the start: a look or two later it counts down
  T.ok("on the way to the start it is none yet", race().state == "to_start" and told() == 0, told() .. " told")
  T.press("Give up the race")
  mark() go() T.wait(3200)
  T.ok("every three seconds", told() >= 2 and told() <= 3, told() .. " told in 3.2 s")
  T.press("Give up the race")
  scene("the finish", function() drive(2, 4) end)
  scene("giving up", function() T.press("Give up the race") end)
  scene("death", function() T.emit("player_died", {}) end)
  scene("an arrest", function() W.arrest = true T.wait(1100) W.arrest = false end)
  scene("a mission", function() W.story = true T.wait(1100) W.story = false end)
  scene("a cell", function() T.emit("custody", {on = true, place = "prison"}) end)
  scene("a load", function() T.emit("player_spawned", {}) end)
  scene("out of the car", function() W.me.car = nil T.wait(100) race().outAt = vh.ticks() - 10500 T.wait(100) W.me.car = W.mine end)
end)

local function taken() local left = 0 for _, e in ipairs(W.spawned) do if not e.gone then left = left + 1 end end return #W.spawned > 0 and left == 0, left .. " of " .. #W.spawned .. " left" end
T.case("the mod goes off in the middle of a race", function()
  begin({west()})
  T.choose("How many", "2") mark() go() T.wait(100)
  local told = T.sent("event_running")
  T.need("over")()
  T.ok("the rivals are taken away", taken())
  mark() T.wait(3300)
  T.ok("and the race is no scene for the others any more", told >= 1 and T.sent("event_running") == 0, told .. " told before, " .. T.sent("event_running") .. " after")
end)

-- L6-12: the stake of a race the part went off in was kept, and stayed kept until somebody found the row 'Collect prize money'.
T.case("the mod goes off with a stake out", function()
  begin({west()})
  T.ok("the stake is out", bet(), "$" .. T.purse())
  T.need("over")()
  T.ok("off: it is kept, not gone and not paid twice", vh.store.get("owed") == 500 and vh.store.get("own") == 500 and next(vh.store.get("away") or {}) == nil and T.purse() == 1500,
    "kept $" .. tostring(vh.store.get("owed")) .. ", wallet $" .. T.purse())
  T.mark() T.need("payOut")()
  T.till(12000, function() return T.purse() == 2000 end) T.wait(3000)
  local k, v = T.sent("untaxed")
  T.ok("paid out: it comes back once and is no income", T.purse() == 2000 and vh.store.get("owed") == 0 and k == 1 and v.amount == 500 and T.sent("income") == 0, "$" .. T.purse() .. ", " .. k .. " told")
end)

T.case("the mod goes off after a race", function()
  begin({west()})
  T.choose("How many", "2") go() T.press("Give up the race")
  T.ok("they drive off", did("TASK_VEHICLE_DRIVE_WANDER") == 2 and not taken())
  T.need("over")()
  T.ok("the rivals on their way home are taken away, too", taken())
end)

T.case("fair opponents: settled before the start", function()
  begin({line(2000, 9)})
  T.choose("How many", "2") T.choose("How good", "Fast") T.toggle("Small tasks", false) T.toggle("Fair opponents", true)
  W.mine.x = 60 T.press("Race this track") at(0, -60) T.till(2000, function() return race().drawn ~= nil end)
  local d = race().drawn
  T.ok("on the way to the start the page names them, and how strong they are", #W.spawned == 0 and d and #d == 2 and T.says("Strength: " .. d[1].name) == d[1].plan.strength .. " of 100", d and d[1].name)
  mark() at(0, 0) T.till(4000, function() return race().state == "count" end)
  local r, plans = race().rivals, {}
  local function said(p) return string.format("%.4f %d %d %d %.2f", p.speed, p.strength, p.react, p.many, p.slips[2].share) end
  T.ok("the same two stand there, and it is said", #r == 2 and r[1].name == d[1].name and r[2].name == d[2].name and T.told("strength of 100: " .. r[1].name .. " " .. r[1].plan.strength), T.notices())
  for i, x in ipairs(r) do x.plan.slips = {[2] = {share = .55, ms = 400}} x.plan.react = 400 plans[i] = said(x.plan) end
  T.choose("How good", "Professional")                       -- for the next race, not for this one
  mark() race().go = vh.ticks() - 1 T.wait(100)
  T.ok("nobody is off at the same blink", did("TASK_VEHICLE_DRIVE_TO_COORD") == 0)
  T.till(1500, function() return did("TASK_VEHICLE_DRIVE_TO_COORD") == 2 end)
  local _, a = did("TASK_VEHICLE_DRIVE_TO_COORD", r[1].ped.who)
  T.near("then at the speed of the plan", a[4] or 0, r[1].plan.speed, .01) T.near("which is the one of Fast, the driver's own", a[4] or 0, 34, 34 * .061)
  local function arrow(x, i) x.car.who.x, x.car.who.y = 0, (i - 1) * 250 mark() follow() return select(2, did("TASK_VEHICLE_DRIVE_TO_COORD", x.ped.who))[4] end
  T.near("through an arrow: on at the same speed", arrow(r[1], 2) or 0, r[1].plan.speed, .01)
  T.near("a mistake of the plan at the next: half off the throttle", arrow(r[1], 3) or 0, r[1].plan.speed * .55, .01)
  mark() T.wait(500) follow()
  T.near("a moment later on as before", select(2, did("SET_DRIVE_TASK_CRUISE_SPEED", r[1].ped.who))[2] or 0, r[1].plan.speed, .01)
  drive(2, 7) local ahead = arrow(r[2], 2) local slip = arrow(r[2], 3)       -- you are far ahead, then behind both
  T.near("you far ahead: nobody gets faster", ahead or 0, r[2].plan.speed, .01) T.near("and nobody is spared a mistake", slip or 0, r[2].plan.speed * .55, .01)
  for i, x in ipairs(r) do T.ok("the plan of " .. i .. " is untouched", said(x.plan) == plans[i], plans[i]) end
  T.press("Give up the race") T.ok("over: the page names nobody", T.row("Strength: ") == nil)
  T.toggle("Fair opponents", false) go() T.ok("switched off: no plan, off at once", race().rivals[1].plan == nil and race().rivals[1].at ~= nil) T.press("Give up the race")
end)
T.case("fair opponents: stuck, put back where nobody sees it, or out", function()
  begin({line(2000, 9)})
  T.choose("How many", "1") T.toggle("Small tasks", false) T.toggle("Fair opponents", true)
  local M, hidden = T.need("M"), false T.keep(M) M.hidden = function() return hidden end
  local r = go().rivals[1] r.plan.slips = {} T.till(2000, function() return r.at ~= nil end)
  r.car.who.x, r.car.who.y = 0, 250 follow() r.car.who.x, r.car.who.y = 30, 400 follow()
  local function stands(ms) r.still.at, r.still.told = vh.ticks() - ms, vh.ticks() - ms mark() follow() end
  stands(6500) T.ok("told again, and not put on its wheels while you look", did("TASK_VEHICLE_DRIVE_TO_COORD") == 1 and did("SET_VEHICLE_ON_GROUND_PROPERLY") == 0 and did("SET_ENTITY_COORDS_NO_OFFSET") == 0)
  stands(30000) T.ok("in sight nobody is moved", did("SET_ENTITY_COORDS_NO_OFFSET") == 0 and r.car.who.x == 30 and not r.out)
  hidden = true stands(20500)
  local _, h = did("SET_ENTITY_HEADING")
  T.ok("out of sight: at the last arrow they passed, facing the next", r.car.who.x == 0 and r.car.who.y == 250 and math.abs(h[2] or 9) < .001 and r.i == 3, r.car.who.y .. " m, on the way to " .. r.i)
  T.ok("and it costs them time", did("TASK_VEHICLE_DRIVE_TO_COORD") == 0) T.ok("four seconds of it", r.goAt - vh.ticks() > 3000, r.goAt - vh.ticks())
  mark() r.goAt = vh.ticks() follow() T.ok("then they drive on", did("TASK_VEHICLE_DRIVE_TO_COORD") == 1)
  hidden = false stands(45500) T.ok("45 s in one place: they give up", r.out and T.told(r.name .. " gives up"), T.notices())
  mark() stands(45500) T.ok("said once", not T.told("gives up") and did("TASK_VEHICLE_DRIVE_TO_COORD") == 0)
  mark() finish(60) T.ok("and are behind you", T.told("place 1 of 2"), T.notices())
end)
T.case("fair opponents: what a win is worth", function()
  begin({west()})
  T.choose("How many", "1") T.toggle("Small tasks", false) T.toggle("Fair opponents", true)
  for _, x in ipairs({{"Relaxed", 1500}, {"Fast", 1875}, {"Professional", 2250}}) do
    T.need("prizeDay", "=modes").count = 0
    T.choose("How good", x[1]) T.purse(0) go() finish(60) T.wait(150) T.ok(x[1] .. ": $" .. x[2], T.purse() == x[2], "$" .. T.purse())
  end
  T.purse(0) go() finish(60) T.wait(150) T.ok("the second one of the day still pays all of it", T.purse() == 2250, "$" .. T.purse())
  local all = 0
  for i = 1, 3 do T.purse(0) go() finish(60) T.wait(150) all = all + T.purse() if i == 1 then T.ok("the third half", T.purse() == 1125, "$" .. T.purse()) end end
  T.ok("three more bring less than one alone", all < 2250, "$" .. all)
  T.toggle("Prize money", false) T.choose("Without prize money you race for", "$1,000")
  for _, x in ipairs({{"Relaxed", 2500}, {"Fast", 2750}, {"Professional", 3000}}) do
    T.need("prizeDay", "=modes").stakes = 0
    T.choose("How good", x[1]) T.purse(2000) go() T.wait(200) finish(60) T.wait(200) T.ok("a stake of $1,000, " .. x[1], T.purse() == x[2], "$" .. T.purse())
  end
  T.set("beto", {}, "=modes") T.choose("How good", "Relaxed") T.ok("against the weak ones Beto finds only half", T.says("Beto's word on you") == "50 of 100, stakes of $250", T.says("Beto's word on you"))
  local c = T.need("cfg") c.beto = false T.purse(2000) T.press("Ask Beto for a race") at(0, 0) T.till(4000, function() return race().state == "count" end) race().go = vh.ticks() - 1 T.wait(250)
  finish(60) T.wait(200) T.ok("but there the winner takes both", T.purse() == 2250, "$" .. T.purse())
  T.need("prizeDay", "=modes").stakes = 3 T.choose("Without prize money you race for", "The car") mark() go() T.wait(200)
  T.ok("three won today: nobody puts a car against you either", not race().forCar and T.told("three stakes today"), T.notices())
end)
T.case("fair opponents: the league goes by their own way, not by yours", function()
  begin({line(2000, 9)})
  T.choose("How many", "2") T.toggle("Prize money", false) T.toggle("Fair opponents", true)
  local still = T.need("stillDrives", "=modes")
  local r = go().rivals T.till(2000, function() return r[1].at and r[2].at end)
  r[1].car.who.x, r[2].car.who.x = 0, 0
  r[1].i, r[1].car.who.y, r[2].i, r[2].car.who.y = 8, 1600, 5, 1000
  local one, two = still(race(), r[1], 80000), still(race(), r[2], 80000)
  T.near("1,600 of 2,000 m in 80 s", one, 100000, 100) T.near("1,000 of 2,000 m in 80 s", two, 160000, 100)
  T.ok("the same every time it is asked", still(race(), r[1], 80000) == one)
  T.press("Give up the race")
end)

-- Question 418. Real cars on a real road, about three and a half minutes. You sit in a car at the line and stay there; the two drive off, so the same
-- driver is measured near you and far from you: does the GAME make somebody quicker or slower by where you are? Nothing of the mod does.
T.case("in the game: fair opponents on a real road", function()
  local name = "fair opponents on a real road"
  if T.rehearsal then return T.skip(name, "only in the game") end
  local function N(f, ...) return vh.native(f, ...) end
  local S = T.need("S", "=modes") T.keep(S) S.mayCall = function() return false end
  local ped = S.me() local from = S.pos(ped)
  local road, deg = vh.road_near(from)
  if not road or S.far(road, from) > 150 then return T.skip(name, "no road here") end
  if S.car(ped) or N("PLAYER::GET_PLAYER_WANTED_LEVEL", ped) > 0 then return T.skip(name, "you must stand on foot, without stars") end
  local model = vh.find_model("sultan")
  local mine = model and vh.spawn_vehicle(model, {x = road.x, y = road.y, z = road.z + .6}, math.rad(deg))
  if not mine then return T.skip(name, "the game made no car: experimental spawning is off") end
  local c, tracks, made = T.need("cfg"), T.get("tracks"), T.get("made")
  T.later(function()
    T.set("tracks", tracks) T.set("made", made) T.need("rebuild")()
    vh.native("TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, false, false) vh.delete(mine)
    vh.native("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, from, false, false, false, 0.0)
  end)
  T.keep(c)
  c.kind, c.two, c.stake, c.night, c.ghost, c.again, c.invite, c.beto, c.fair, c.prizes, c.tasks = 1, false, 1, false, false, false, false, false, true, false, false
  c.rivals, c.skill, c.cars, c.crew, c.length, c.shape, c.laps = 2, 2, 1, false, 1, 2, 1
  T.set("tracks", {}) T.need("rebuild")()
  N("PED::SET_PED_INTO_VEHICLE", ped, mine, -1) N("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", mine, true, 0, false) T.wait(1500)
  T.press("New track: go") T.till(25000, function() return not T.need("making") end)
  if not race() then return T.skip(name, "no track from here: " .. T.notices()) end
  T.later(function() if race() then T.press("Give up the race") end T.need("clearRivals")(false) for r in pairs(T.need("leaving")) do vh.delete(r.ped) vh.delete(r.car) end end)
  local a = race().t.cps[1]                                   -- the line may lie some metres off
  N("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", mine, {x = a.x, y = a.y, z = a.z + .6}, false, false, false, 0.0) N("ENTITY::SET_ENTITY_HEADING", mine, math.rad(a.h))
  N("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", mine, true, 0, false)
  T.till(15000, function() return race() and race().state == "count" end)
  local r = race() and race().rivals or {}
  T.game("two stand at the line and the page says how strong they are", #r == 2 and T.says("Strength: " .. r[1].name):find("of 100", 1, true) ~= nil, T.notices())
  if #r < 2 then return end
  T.shot("fair-race-line")
  T.till(6000, function() return race() and race().state == "run" end)
  local list = {r[1], r[2]}
  for _, x in ipairs(list) do x.got = {near = {0, 0}, far = {0, 0}, worst = 0} T.value(x.name .. ": strength", x.plan.strength) T.value(x.name .. ": speed of the plan", x.plan.speed) T.value(x.name .. ": mistakes of the plan", x.plan.many) end
  local began, shot = vh.ticks(), false
  repeat                                                      -- metres by metres, near you and far from you, and whether one ever jumps
    T.wait(400)
    local here, now = S.pos(mine), vh.ticks()
    for _, x in ipairs(list) do
      if S.there(x.car) and not x.done and not x.out then
        local p = S.pos(x.car)
        if x.was then
          local way, seconds = S.far(p, x.was.p), (now - x.was.at) / 1000
          local g = S.far(p, here) < 200 and x.got.near or x.got.far
          g[1], g[2] = g[1] + way, g[2] + seconds
          x.got.worst = math.max(x.got.worst, way / seconds)
        end
        x.was = {p = p, at = now}
      end
    end
    if not shot and now - began > 4000 then shot = true T.shot("fair-race-off") end
  until not race() or vh.ticks() - began > 140000 or (list[1].done or list[1].out) and (list[2].done or list[2].out)
  T.ok("the race still runs while you wait at the line", race() ~= nil, T.notices())
  local arrows = #((race() or {t = T.get("made")}).t or {cps = {}}).cps - 1
  for i, x in ipairs(list) do
    local function mean(g) return g[2] > 0 and g[1] / g[2] or -1 end
    T.value(x.name .. ": m/s within 200 m of you", mean(x.got.near)) T.value(x.name .. ": m/s further off", mean(x.got.far)) T.value(x.name .. ": the most in one step", x.got.worst)
    T.value(x.name .. ": arrows passed", x.i - 2) T.value(x.name .. ": seconds to the finish", x.ms and x.ms / 1000 or -1) T.value(x.name .. ": put back", x.still and x.still.backs or 0)
    T.game("rival " .. i .. " drives the track", x.done or x.i > 5, string.format("%d of %d arrows, %.1f m/s near you, %.1f m/s far off%s", x.i - 2, arrows, mean(x.got.near), mean(x.got.far), x.out and ", gave up" or ""))
    T.game("rival " .. i .. " never jumps", x.got.worst < x.plan.speed * 2 + 10 or (x.still and x.still.backs or 0) > 0, string.format("%.1f m/s at the most between two looks", x.got.worst))
  end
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
