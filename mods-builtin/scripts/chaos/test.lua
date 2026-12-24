-- Test of Chaos (docs/mod-tests.md): what each disaster does to people and cars, whom it leaves alone, and that it ends.
-- The people and cars are the test's own: nobody in the street is thrown about, and no explosion is real.
local PUSH, BLAST, HEADING, CAR = "ENTITY::SET_ENTITY_VELOCITY", "FIRE::ADD_EXPLOSION", "ENTITY::GET_ENTITY_HEADING", "PED::GET_VEHICLE_PED_IS_USING"
local TORNADO, HOLE, METEORS, QUAKE = 1, 2, 3, 4
local native, cfg = vh.native, T.need("cfg")
local function me() return native("PLAYER::PLAYER_PED_ID") end
local function here() return native("ENTITY::GET_ENTITY_COORDS", me(), true) end
local function run() return T.need("run") end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end

-- a person or car of the test: a table in an entity's place. As the game does it, every answer is a new object.
local ONE = {__eq = function(a, b) return a.id == b.id end}
local function one(id) return setmetatable({id = id}, ONE) end
local all, hits, blasts, mine              -- id -> {x, y, z, car, speed, heading}; what was thrown; the explosions; my car's id
local ANSWER = {["ENTITY::GET_ENTITY_COORDS"] = function(w) return {x = w.x, y = w.y, z = w.z} end, [HEADING] = function(w) return w.heading or 0 end,
                ["ENTITY::GET_ENTITY_SPEED"] = function(w) return w.speed or 0 end, [CAR] = function(w) return w.car and one(w.car) or nil end}
local function hit(id, x, y, z) hits[id] = {x = x, y = y, z = z, n = (hits[id] and hits[id].n or 0) + 1} end
local function near(letter)
  return function(radius, max)
    local out, at = {}, here()
    for id, w in pairs(all) do if id:sub(1, 1) == letter and flat(w, at) <= radius and #out < max then out[#out + 1] = one(id) end end
    return out
  end
end
local function stage(heading)              -- heading: where I look, in radians as the game says it
  all, hits, blasts, mine = {}, {}, {}, nil
  T.fake(PUSH, nil)
  T.fake(BLAST, function(at, kind, size) blasts[#blasts + 1] = {x = at.x, y = at.y, z = at.z, kind = kind, size = size} end)
  T.fake(HEADING, heading or 0)
  T.fake(CAR, function() return mine and one(mine) or nil end)
  T.fakeVh("native", function(name, ...)
    local a, who = table.pack(...), nil
    for i = 1, a.n do if getmetatable(a[i]) == ONE then who, a[i] = who or a[i].id, me() end end
    local answer = native(name, table.unpack(a, 1, a.n))      -- the host checks the arguments, as for a real one
    if not who then return answer end
    if name == PUSH then return hit(who, a[2].x, a[2].y, a[2].z) end
    return (ANSWER[name] or error("no answer for " .. name))(all[who])
  end)
  T.fakeVh("nearby_people", near("p"))
  T.fakeVh("nearby_vehicles", near("c"))
  T.fakeVh("throw", function(e, x, y, z)
    if x * x + y * y + z * z > 6400 then error("throw: at most 80 m/s") end
    hit(e.id, x, y, z)
    return true
  end)
  T.fakeVh("road_near", function() end)
  T.fakeVh("mission", function() return false end)
  T.later(function() T.need("stop")() end)
end
local function put(id, x, y, more)         -- metres from the middle of it
  local c = run().at
  all[id] = more or {}
  all[id].x, all[id].y, all[id].z = c.x + x, c.y + y, all[id].z or c.z
end
local function speed(id) local h = hits[id] return h and math.sqrt(h.x ^ 2 + h.y ^ 2 + h.z ^ 2) or 0 end
local function begin(kind) T.choose("What", kind) T.press("Start it") end

T.case("it starts in front of you, as far away as you set", function()
  for _, w in ipairs({{0, 60}, {math.pi / 2, 20}, {2.5, 120}, {5.9, 60}}) do
    stage(w[1])
    T.slide("Starts in front of me", w[2])
    begin(HOLE)
    local p, c = here(), run().at
    T.ok(string.format("looking at %.1f, %d m away", w[1], w[2]), math.abs(c.x - (p.x - math.sin(w[1]) * w[2])) < 1 and math.abs(c.y - (p.y + math.cos(w[1]) * w[2])) < 1,
      string.format("%.1f m east, %.1f m north of you", c.x - p.x, c.y - p.y))
  end
  T.real(HEADING)
  begin(HOLE)
  local f, p, c = native("ENTITY::GET_ENTITY_FORWARD_VECTOR", me()), here(), run().at
  local d = flat(c, p)
  T.ok("the way the game says you face", ((c.x - p.x) * f.x + (c.y - p.y) * f.y) / d > .97, string.format("%.2f of 1", ((c.x - p.x) * f.x + (c.y - p.y) * f.y) / d))
  T.mark()
  begin(QUAKE)
  T.ok("the earthquake is where you stand", flat(run().at, here()) < 1, string.format("%.1f m away", flat(run().at, here())))
  T.ok("it says so and tells the other mods", T.told("earthquake") and T.sent("chaos_started") == 1, T.notices())
end)

T.case("the tornado throws people and cars about", function()
  stage()
  T.choose("Power", 2) T.slide("Reach", 30)
  begin(TORNADO)
  put("p near", 10, 0) put("p far", 45, 0) put("p driving", 5, 5, {car = "c1"}) put("p high", 0, 6, {z = run().at.z + 35})
  put("c1", 8, 0) put("c far", 0, 50) put("c mine", 0, 8)
  mine = "c mine"
  local from = {x = run().at.x, y = run().at.y}
  T.wait(500)
  T.ok("somebody 10 m away flies, upwards", speed("p near") > 8 and hits["p near"].z > 0, string.format("%.1f m/s", speed("p near")))
  T.ok("round it more than into it", math.abs(hits["p near"].y) > math.abs(hits["p near"].x), string.format("round %.1f, in %.1f m/s", hits["p near"].y, -hits["p near"].x))
  T.ok("a car too", speed("c1") > 5, string.format("%.1f m/s", speed("c1")))
  T.ok("at the top it throws them out", hits["p high"] and hits["p high"].z < 0 and hits["p high"].y > 0 or false, string.format("%.1f m/s", speed("p high")))
  T.ok("not beyond its reach", not hits["p far"] and not hits["c far"], "45 and 50 m away with a reach of 30 m")
  T.ok("nobody who sits in a car", not hits["p driving"])
  T.ok("not my car", not hits["c mine"])
  T.toggle("My car and I are not safe", true)
  T.wait(300)
  T.ok("my car when I say so", speed("c mine") > 5, string.format("%.1f m/s", speed("c mine")))
  T.wait(4500)
  local way = flat(run().at, from)
  T.ok("it wanders, about 4 m a second at most", way > .5 and way < 24, string.format("%.1f m in 5 s", way))
end)

T.case("the black hole pulls them in, harder with more power", function()
  stage()
  T.slide("Reach", 30)
  local last, was = 0, nil
  for power, name in ipairs({"Mild", "Strong", "Extreme"}) do
    hits = {}
    T.choose("Power", power)
    begin(HOLE)
    was = {x = run().at.x, y = run().at.y}
    put("p1", 12, 0) put("c1", 0, -12)
    T.wait(500)
    T.ok(name .. ": to the middle and off the ground", hits.p1 and hits.p1.x < -3 and math.abs(hits.p1.x) > math.abs(hits.p1.y) and hits.c1.y > 3 and hits.p1.z > 0,
      string.format("%.1f m/s in, %.1f up", -hits.p1.x, hits.p1.z))
    if power > 1 then T.ok(name .. ": more than the step before", speed("p1") > last * 1.3, string.format("%.1f after %.1f m/s", speed("p1"), last)) end
    last = speed("p1")
  end
  T.ok("it stays where it is", flat(run().at, was) < .01)
end)

T.case("the meteor shower", function()
  stage()
  T.choose("Power", 2) T.slide("How long", 10) T.slide("Starts in front of me", 60)
  T.fakeVh("road_near", function(at) return {x = at.x, y = at.y, z = at.z + 3}, 0 end)
  begin(METEORS)
  local c, ground = run().at, here().z + 3
  T.wait(12500)
  T.ok("about one in a second and a half", #blasts >= 6 and #blasts <= 8, #blasts .. " in 10 s")
  local good = true
  for _, b in ipairs(blasts) do good = good and b.kind == 0 and b.size == 1 and flat(b, c) <= 40.5 and b.z >= ground - 1 and b.z < ground + 4 end
  T.ok("they hit the road round the middle, strong ones", good)
  T.ok("then it is over", run() == nil and T.says("Now") == "All quiet" and T.told("it is over"), T.says("Now"))
  local function shower(safe)              -- sixty of them, close by
    blasts = {}
    T.toggle("My car and I are not safe", not safe)
    T.slide("Starts in front of me", 20)
    begin(METEORS)
    for _ = 1, 60 do run().nextRock = 0 T.wait(50) end
    T.wait(1800)
    local least = 999
    for _, b in ipairs(blasts) do least = math.min(least, flat(b, here())) end
    return least
  end
  local least = shower(true)
  T.ok("none within 16 m of me", #blasts > 10 and least >= 15, string.format("%d, the nearest %.1f m away", #blasts, least))
  least = shower(false)
  T.ok("closer when I am not safe", least < 16, string.format("%d, the nearest %.1f m away", #blasts, least))
end)

T.case("the earthquake", function()
  stage()
  T.choose("Power", 2)
  T.keep(math)
  math.random = function(a, b) if a then return b or a end return .1 end      -- .1: somebody loses their footing
  begin(QUAKE)
  put("c drives", 10, 10, {heading = 1.2, speed = 20}) put("c parked", -10, 0) put("c mine", 0, 3) put("p1", 6, 0) put("p driving", 7, 0, {car = "c drives"})
  mine = "c mine"
  T.wait(400)
  local h = hits["c drives"]
  T.ok("a car goes on the way it faces", h and math.abs(h.x + math.sin(1.2) * 20) < 2 and math.abs(h.y - math.cos(1.2) * 20) < 2, h and string.format("%.1f east, %.1f north", h.x, h.y))
  T.ok("and jumps a little", h and h.z > .5 and h.z < 4 and speed("c parked") > .5, h and string.format("%.1f m/s up", h.z))
  T.ok("people lose their footing", hits.p1 and hits.p1.z > 0 and not hits["p driving"])
  T.ok("my car stays calm", not hits["c mine"])
  local before = h.n
  T.wait(2800)
  T.ok("a jolt every 0.7 s", h and hits["c drives"].n - before >= 3 and hits["c drives"].n - before <= 5, hits["c drives"].n - before .. " in 2.8 s")
  T.toggle("My car and I are not safe", true) T.wait(800)
  T.ok("my car too when I say so", hits["c mine"] ~= nil)
  math.random = function(a, b) if a then return b or a end return .9 end
  hits = {} T.wait(800)
  T.ok("not everybody falls", not hits.p1 and hits["c parked"] ~= nil)
end)

T.case("a real car", function()                                -- one car near you, nobody else: does it really move
  local car = vh.nearby_vehicles(60, 1)[1]
  if not car then return T.skip("a real car jumps", "no car near you") end
  T.fakeVh("nearby_vehicles", function() return {car} end)
  T.fakeVh("nearby_people", function() return {} end)
  T.later(function() T.need("stop")() end)
  T.choose("Power", 2)
  local z, most = native("ENTITY::GET_ENTITY_COORDS", car, true).z, 0
  begin(QUAKE)
  for _ = 1, 20 do T.wait(100) most = math.max(most, math.abs(native("ENTITY::GET_ENTITY_COORDS", car, true).z - z)) end
  T.game("a real car jumps", most > .02, string.format("%.2f m", most))
end)

T.case("the end: time, Stop, the key, death, a dark screen", function()
  stage()
  T.slide("How long", 10)
  begin(HOLE)
  put("p1", 5, 0)
  T.wait(1000)
  T.ok("it counts down", T.says("Now"):find("Black hole, [89] s left") ~= nil, T.says("Now"))
  T.wait(8500)
  T.ok("still there after 9.5 s", run() ~= nil, T.says("Now"))
  T.wait(1000)
  T.ok("over after 10 s", run() == nil and T.told("it is over") and T.says("Now") == "All quiet", T.says("Now"))
  hits = {} T.wait(500)
  T.ok("nobody is touched any more", next(hits) == nil)
  begin(TORNADO) T.mark() T.press("Stop")
  T.ok("Stop", run() == nil and T.told("stopped"), T.notices())
  T.key("Start / stop it")
  T.ok("the key starts it", run() ~= nil and run().kind == TORNADO, T.says("Now"))
  T.key("Start / stop it")
  T.ok("the key ends it", run() == nil)
  begin(TORNADO) T.emit("player_died", {}) T.wait(200)
  T.ok("over when you die", run() == nil)
  begin(TORNADO) T.fake("CAM::IS_SCREEN_FADED_OUT", true) T.wait(200)
  T.ok("over when the screen goes dark", run() == nil)
  T.press("Start it")
  T.ok("it does not start in the dark", run() == nil)
  T.real("CAM::IS_SCREEN_FADED_OUT") T.fake("ENTITY::IS_ENTITY_DEAD", true)
  T.press("Start it")
  T.ok("nor when you are dead", run() == nil)
end)

T.case("not in a mission", function()
  stage()
  local on = true
  T.fakeVh("mission", function() return on end)
  T.mark() begin(TORNADO)
  T.ok("it does not start, and says why", run() == nil and T.told("not in a mission"), T.notices())
  T.press("Surprise me") T.ok("no surprise either", run() == nil)
  on = false begin(HOLE) T.ok("after the mission it does", run() ~= nil)
  T.mark() on = true T.wait(700)
  T.ok("a mission begins: over", run() == nil and T.told("a mission begins"), T.notices())
  on = nil begin(HOLE) T.ok("it can't be told: it starts", run() ~= nil)
end)

T.case("Surprise me leaves the choice on the page alone", function()
  stage()
  T.choose("What", TORNADO)
  T.keep(math)
  math.random = function(a, b) if a then return b or a end return .5 end
  T.press("Surprise me")
  T.ok("something else came", run() and run().kind == QUAKE, T.says("Now"))
  T.press("Start it")
  T.ok("Start it starts what the page shows", run() and run().kind == TORNADO and T.row("What").value == TORNADO, T.says("Now"))
end)

T.case("what you see", function()
  stage()
  local drawn = 0
  T.fakeVh("world_to_screen", function(x, y, z) return .5, .5 - z / 50 end)
  T.fakeVh("draw_rect", function(_, _, w, h) if w > 0 and h > 0 then drawn = drawn + 1 end end)
  for kind, least in ipairs({100, 60, 1, 10}) do
    begin(kind)
    if kind == METEORS then run().nextRock = 0 T.wait(400) end
    T.wait(300) drawn = 0 T.wait(100)
    T.ok("something to see: " .. T.need("KINDS")[kind], drawn >= least, drawn .. " shapes in 0.1 s")
  end
  T.press("Stop") drawn = 0 T.wait(300)
  T.ok("nothing is drawn afterwards", drawn == 0)
end)
T.case("pictures", function()
  stage()
  T.slide("Starts in front of me", 40)
  begin(TORNADO) T.wait(600) T.shot("tornado")
  begin(HOLE) T.wait(600) T.shot("black-hole")
end)

-- ---------------------------------------------------------------- the storm evening
local evening = T.need("evening")
local function storm(number)                -- an evening whose pauses and events are over in no time
  T.need("cfg").number = number
  T.press("Start the storm evening")
  return evening.running()
end
local function hurry() local e = evening.running() if e then e.till = 0 end if run() then run().till = 0 run().rocks = {} end end

T.case("the storm evening: the same number is the same evening", function()
  stage()
  local a, b = vh.json.encode(evening.plan(7)), vh.json.encode(evening.plan(7))
  T.ok("the same twice", a == b, a)
  local counts, kinds, twice, others = {}, {}, 0, 0
  for k = 1, 99 do
    local p = evening.plan(k)
    counts[#p] = (counts[#p] or 0) + 1
    if vh.json.encode(p) ~= a then others = others + 1 end
    for i, e in ipairs(p) do
      kinds[e.kind] = true
      if i > 1 and p[i - 1].kind == e.kind then twice = twice + 1 end
      if e.seconds < 15 or e.seconds > 40 or e.away < 30 or e.power > 3 then T.fail("out of bounds", vh.json.encode(e)) end
    end
  end
  T.ok("three to five events, all four kinds", counts[3] and counts[4] and counts[5] and not counts[2] and not counts[6] and #kinds == 4, string.format("%s, %s, %s", counts[3], counts[4], counts[5]))
  T.ok("never the same twice in a row, and other numbers are other evenings", twice == 0 and others == 98, twice .. ", " .. others)
end)
T.case("the storm evening from beginning to end", function()
  stage()
  T.toggle("My car and I are not safe", true)
  T.fakeVh("nearby_people", function() return {} end)
  local e = storm(7) T.mark()
  local n, seen = #e.list, 0
  for i = 1, n do
    T.wait(700)
    T.ok("event " .. i .. " is announced or running", e.i == i and e.phase == "pause", e.i .. " " .. e.phase)
    e.till = vh.ticks() + 1000 T.wait(1700)
    if run() and run().kind == e.list[i].kind and run().power == ({0.6, 1.0, 1.6})[e.list[i].power] then seen = seen + 1 end
    if i == 1 then T.shot("storm-evening") local line = T.task("chaos") T.ok("the line", line and line:find("Storm evening 7 | 1 of " .. n, 1, true) ~= nil, line) end
    hurry() T.wait(200) hurry() T.wait(900)
  end
  T.ok("all of them came, as the plan says", seen == n, seen .. " of " .. n)
  T.ok("over, everything is quiet", evening.running() == nil and run() == nil and T.says("Now") == "All quiet")
  T.ok("points, and a best mark", T.told("You are through it") and evening.best().points >= n * 50 and T.says("Best storm evening"):find("number 7", 1, true) ~= nil, T.says("Best storm evening"))
  T.ok("in the news", T.sent("news") == 1)
  T.wait(1200) T.ok("the line is gone", T.task("chaos") == nil)
end)
T.case("the storm evening ends early, and the hurt are reported", function()
  stage()
  storm(3) T.wait(600) T.emit("player_died", {}) T.wait(200)
  T.ok("you died: over", evening.running() == nil and T.told("It got you"), T.notices())
  storm(3) T.wait(600) T.fakeVh("mission", function() return true end) T.wait(700)
  T.ok("a mission: over", evening.running() == nil, T.notices())
  T.mark() T.press("Start the storm evening") T.ok("and it does not start in one", evening.running() == nil and T.told("not in a mission"))
  T.fakeVh("mission", function() return false end)
  local e = storm(3) T.wait(100) T.press("Stop") T.ok("stopped by hand", evening.running() == nil and T.told("It is over early"))
  T.fakeVh("nearby_people", function() return {one("p1")} end)
  all.p1 = {x = here().x + 5, y = here().y, z = here().z}
  ANSWER["ENTITY::GET_ENTITY_HEALTH"] = function() return 60 end ANSWER["ENTITY::GET_ENTITY_MAX_HEALTH"] = function() return 200 end
  ANSWER["ENTITY::DOES_ENTITY_EXIST"] = function() return true end ANSWER["ENTITY::IS_ENTITY_DEAD"] = function() return false end
  T.fakeVh("story_person", function() return false end)
  e = storm(3) e.i, e.phase = #e.list, "event" T.mark() T.wait(700)
  local times, v = T.sent("hospital_ask")
  T.ok("somebody hurt is handed on", times == 1 and v.who == "person" and v.from == "chaos" and v.hurt == 70, times)
end)
T.case("what it moves", function()
  for level, want in ipairs({{false, false}, {false, true}, {true, true}}) do
    stage()
    T.choose("What it moves", level)
    begin(HOLE)
    put("p1", 8, 0) put("c1", 0, 8)
    T.wait(500)
    T.ok("setting " .. level .. ": people " .. tostring(want[1]) .. ", cars " .. tostring(want[2]), (speed("p1") > 0) == want[1] and (speed("c1") > 0) == want[2], speed("p1") .. ", " .. speed("c1"))
    T.need("stop")()
    begin(METEORS) local r = run() r.till = 0
    put("p1", 0, 0) all.c1 = nil
    r.rocks = {{x = r.at.x + 3, y = r.at.y, z = r.at.z, born = vh.ticks() - 1600}} T.wait(100)
    T.ok("setting " .. level .. ": a meteor beside somebody " .. (level == 3 and "strikes" or "is only dust"), (#blasts == 1) == (level == 3), #blasts)
  end
end)
