-- Test of Sandbox guns (docs/mod-tests.md): what each gun does to what you aim at, whom it never touches, and letting go.
-- What it aims at is the test's own: nobody in the street is thrown or frozen, but for one person in the last case.
local FREEZE, STAND, DEAF, CLEAR = "ENTITY::FREEZE_ENTITY_POSITION", "TASK::TASK_STAND_STILL", "PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", "TASK::CLEAR_PED_TASKS"
local CAR, SIDE, EXISTS, PERSON = "PED::GET_VEHICLE_PED_IS_USING", "PED::GET_PED_RELATIONSHIP_GROUP_HASH", "ENTITY::DOES_ENTITY_EXIST", "ENTITY::IS_ENTITY_A_PED"
local COORDS, CAM, LOOK, SHOOTS = "ENTITY::GET_ENTITY_COORDS", "CAM::GET_GAMEPLAY_CAM_COORD", "CAM::GET_GAMEPLAY_CAM_ROT", "PED::IS_PED_SHOOTING"
local OFF, RAGDOLL, ICE, GRAVITY = 1, 2, 3, 4
local KEY = "Use the gun"
local native = vh.native
local function me() return native("PLAYER::PLAYER_PED_ID") end

-- a person or car of the test: a table in an entity's place. As the game does it, every answer is a new object.
local ONE = {__eq = function(a, b) return a.id == b.id end}
local function one(id) return setmetatable({id = id}, ONE) end
local held, given = {}, {}                           -- what the mod holds with vh.adopt, and how often it was given back
local all, state, throws, aim, shooting, look       -- id -> what it is; what was done to it; throws; what I aim at; where I look
local ANSWER = {[PERSON] = function(w) return w.person == true end, [EXISTS] = function(w) return not w.gone end, ["ENTITY::IS_ENTITY_DEAD"] = function() return false end,
                [CAR] = function(w) return w.car and one(w.car) or nil end, ["PED::IS_PED_A_PLAYER"] = function(w) return w.player == true end,
                [SIDE] = function(w) return w.side or 7 end, [COORDS] = function(w) return {x = w.x or 0, y = w.y or 0, z = w.z or 0} end,
                ["ENTITY::GET_ENTITY_HEADING"] = function(w) return w.h or 0 end, ["ENTITY::GET_ENTITY_SPEED"] = function(w) return w.speed or 0 end,
                ["ENTITY::IS_ENTITY_A_VEHICLE"] = function(w) return not w.person and not w.thing end, ["VEHICLE::GET_PED_IN_VEHICLE_SEAT"] = function(w) return w.driver and one(w.driver) or nil end}
local WRITE = {[FREEZE] = "frozen", [DEAF] = "deaf", [STAND] = "stands", [CLEAR] = "cleared"}
local function stage()
  all, state, throws, aim, shooting = {}, {}, {}, nil, false
  look = {x = .2, y = 0, z = 1}                                -- radians: a little up, to the left of north
  for name in pairs(WRITE) do T.fake(name, nil) end
  T.fake(LOOK, function() return look end)
  T.fake(CAM, {x = 0, y = 0, z = 50})
  T.fake(SHOOTS, function() return shooting end)
  T.fake(SIDE, 99)                                             -- my side
  T.fake("PLAYER::VI_GET_SECONDARY_PLAYER_PED", function() return one("other") end)
  T.fakeVh("native", function(name, ...)
    local a, who = table.pack(...), nil
    for i = 1, a.n do if getmetatable(a[i]) == ONE then who, a[i] = who or a[i].id, me() end end
    local answer = native(name, table.unpack(a, 1, a.n))      -- the host checks the arguments, as for a real one
    if not who then return answer end
    if name == "ENTITY::SET_ENTITY_COORDS" then all[who].x, all[who].y, all[who].z = a[2].x, a[2].y, a[2].z return end
    if name == "ENTITY::SET_ENTITY_HEADING" then all[who].h = a[2] return end
    local s = state[who] or {}
    state[who] = s
    if WRITE[name] then s[WRITE[name]] = name == STAND or name == CLEAR or a[2] return end
    return (ANSWER[name] or error("no answer for " .. name))(all[who])
  end)
  T.fakeVh("aimed_entity", function() return aim and one(aim) or nil end)
  T.fakeVh("story_person", function(e) return getmetatable(e) == ONE and all[e.id] ~= nil and (all[e.id].story == true or all[e.id].person == true and held[e.id] == true) end)      -- the real one calls everybody one of the story whom a mod holds
  held, given = {}, {}
  T.fakeVh("adopt", function(e) local w = all[e.id] if w.gone then return false, "gone" elseif w.no then return false, w.no end held[e.id] = true return true end)
  T.fakeVh("release", function(e) given[e.id] = (given[e.id] or 0) + 1 if not held[e.id] then return false, "not yours" end held[e.id] = nil return true end)
  T.fakeVh("mission", function() return false end) T.set("storyAt", -1e9)
  local mine = nil T.fake(CAR, function() return mine end)
  T.fakeVh("throw", function(e, x, y, z)
    if x * x + y * y + z * z > 6400 then error("throw: at most 80 m/s") end
    if all[e.id].safe then return false, all[e.id].why end
    throws[#throws + 1] = {id = e.id, x = x, y = y, z = z, v = math.sqrt(x * x + y * y + z * z)}
    return true
  end)
  T.later(function() aim = nil T.press("Let go of everything frozen") T.press("Put down what I hold") end)
end
local function last() return throws[#throws] or {id = "nobody", x = 0, y = 0, z = 0, v = 0} end
local function text(t) return string.format("%s: %.1f east, %.1f north, %.1f up", t.id, t.x, t.y, t.z) end

T.case("choosing a gun", function()
  stage()
  T.choose("Gun", OFF)
  T.mark() T.key(KEY)
  T.ok("without a gun the key says so", T.told("choose a gun"), T.notices())
  local seen = {}
  for i = 1, 4 do T.key("Next gun") seen[i] = T.says("Gun") end
  T.ok("the next one, and round again", table.concat(seen, ", ") == "Ragdoll gun, Freeze gun, Gravity gun, Off", table.concat(seen, ", "))
  T.choose("Gun", ICE)
  T.ok("the page shows it and it is kept", T.says("Gun") == "Freeze gun" and T.row("Gun", "choice").value == ICE and vh.store.get("cfg.gun") == ICE, T.says("Gun"))
  for gun, word in pairs({[RAGDOLL] = "Ragdoll", [ICE] = "Freeze", [GRAVITY] = "Gravity"}) do
    T.choose("Gun", gun)
    T.mark() T.key(KEY)
    T.ok(word .. " gun: nothing in sight", T.told(word .. " gun: aim at") and #throws == 0, T.notices())
  end
end)

T.case("the ragdoll gun", function()
  stage()
  all.p1, all.c1, all.driver = {person = true}, {}, {person = true, car = "c1"}
  T.choose("Gun", RAGDOLL)
  aim = "p1"
  local was = 0
  for _, push in ipairs({0, 6, 30}) do
    T.slide("Push of the ragdoll gun", push)
    T.key(KEY)
    local t = last()
    T.ok("push " .. push .. ": the way I look", t.id == "p1" and math.abs(t.x + math.sin(1) * math.cos(.2) * push) < .1 and math.abs(t.y - math.cos(1) * math.cos(.2) * push) < .1, text(t))
    T.ok("push " .. push .. ": up a little, and more than before", t.z >= 1 and t.v > was, string.format("%.1f m/s", t.v))
    was = t.v
  end
  throws, shooting = {}, true
  T.wait(500) shooting = false
  T.ok("a shot works too, not more than eight a second", #throws >= 2 and #throws <= 5, #throws .. " in half a second of fire")
  for _, id in ipairs({"c1", "driver"}) do
    throws, aim = {}, id
    T.mark() T.key(KEY)
    T.ok("not for " .. (id == "c1" and "a car" or "a driver"), #throws == 0 and T.told("people only"), T.notices())
  end
end)

local function fire()                                          -- one shot, however long a frame takes
  local was = T.get("lastShot")
  T.wait(200) shooting = true
  for _ = 1, 40 do T.wait(10) if T.get("lastShot") ~= was then break end end
  shooting = false
end

T.case("the freeze gun", function()
  stage()
  all.p1, all.c1, all.driver = {person = true}, {}, {person = true, car = "c1"}
  T.choose("Gun", ICE)
  aim = "p1" T.key(KEY)
  T.ok("a person stops and stands", state.p1.frozen == true and state.p1.stands and state.p1.deaf == true and #throws == 0 and T.says("Frozen") == "1", T.says("Frozen") .. " frozen")
  T.mark() T.key(KEY)
  T.ok("once more lets them go", state.p1.frozen == false and state.p1.deaf == false and state.p1.cleared and T.says("Frozen") == "0" and T.told("let go"), T.notices())
  aim = "driver" T.key(KEY)
  T.ok("the driver stands for the car", state.c1.frozen == true and state.driver.frozen == nil and T.says("Frozen") == "1")
  aim = "c1" fire()
  T.ok("a shot lets it go", state.c1.frozen == false and T.says("Frozen") == "0", T.says("Frozen") .. " frozen")
  aim = "p1" fire()
  T.ok("a shot freezes", state.p1.frozen == true)
  T.mark() T.press("Let go of everything frozen")
  T.ok("the row lets all go", state.p1.frozen == false and T.says("Frozen") == "0" and T.told("let go of 1"), T.notices())
  for i = 1, 33 do all["n" .. i] = {} aim = "n" .. i T.key(KEY) end
  T.ok("32 at once: the first goes free for the 33rd", T.says("Frozen") == "32" and state.n1.frozen == false and state.n33.frozen == true, T.says("Frozen") .. " frozen")
  all.n2.gone = true
  T.press("Let go of everything frozen")
  T.ok("one that is gone does no harm", state.n33.frozen == false and T.says("Frozen") == "0")
  aim = "p1" T.key(KEY) T.choose("Gun", GRAVITY) aim = "c1" T.key(KEY)
  T.ok("one frozen, one in the hand", state.p1.frozen == true and T.need("hand").thing ~= nil, T.says("Frozen") .. " frozen")
  T.mark() T.need("letAll")()
  T.ok("the mod is switched off: nobody stays frozen, the hand is empty, nothing is said", state.p1.frozen == false and state.p1.deaf == false and T.says("Frozen") == "0" and T.need("hand").thing == nil and T.notices() == "", T.notices())
end)

T.case("what stands frozen is held, and given back", function()
  local function ice(id) T.choose("Gun", ICE) aim = id T.mark() T.key(KEY) return state[id] and state[id].frozen == true end
  stage() all.p1, all.c1 = {person = true}, {}
  local ENDS = {
    {"once more", function() T.key(KEY) end}, {"a shot", fire}, {"the row", function() T.press("Let go of everything frozen") end}, {"everything back", function() T.press("Everything back") end},
    {"the gravity gun takes it", function() T.choose("Gun", GRAVITY) T.key(KEY) end, true}, {"alive again or a load", function() T.emit("player_spawned", {}) T.wait(100) end},
    {"a mission", function() T.fakeVh("mission", function() return true end) T.wait(3300) T.fakeVh("mission", function() return false end) T.wait(600) end}, {"the mod is switched off", function() T.need("letAll")() end},
    {"the game took it away", function(id) all[id].gone = true T.wait(3200) end}}
  for _, id in ipairs({"p1", "c1"}) do
    for _, e in ipairs(ENDS) do
      T.need("letAll")() all[id].gone, given = nil, {}
      local on = ice(id) T.ok("held, the game does not clear it away: " .. id .. ", " .. e[1], on and held[id] == true, T.notices())
      e[2](id) T.ok("given back: " .. id .. ", " .. e[1], held[id] == nil and given[id] == 1 and T.says("Frozen") == "0" and (all[id].gone or state[id].frozen == false), tostring(given[id]) .. ", " .. T.notices())
      if e[3] then T.ok("and it is in the hand: " .. id, T.says("Holding") ~= "nothing", T.notices()) T.press("Put down what I hold") end
    end
  end
  for i = 1, 33 do all["n" .. i] = {} ice("n" .. i) end T.ok("the 33rd: the first one is given back", held.n1 == nil and given.n1 == 1 and held.n33 == true) T.need("letAll")() all.p1.gone, all.c1.gone = nil, nil
  for _, x in ipairs({{"p1", "story", false, "the story needs them"}, {"c1", "story", false, "the story needs them"}, {"p1", "mission", false, "can't be stopped"}, {"p1", "taken", false, "can't be stopped"},
    {"c1", "mission", true}, {"c1", "taken", true}, {"c1", "full", true}, {"p1", "full", true}, {"p1", "gone", false, "aim at a person or car first"}}) do
    state, all[x[1]].no = {}, x[2] local on = ice(x[1])
    T.ok("the menu says no (" .. x[2] .. "), " .. x[1] .. (x[3] and ": somebody else holds it, or nobody can: frozen as before" or ": left alone, and it says why"), on == x[3] and T.says("Frozen") == (on and "1" or "0") and (on or T.told(x[4]) and not (state[x[1]] or {}).deaf), T.notices())
    T.need("letAll")() all[x[1]].no = nil
  end
end)
T.case("the menu keeps something of the story, and the key says so", function()
  stage() all.p1, all.c1 = {person = true, safe = true, why = "story"}, {safe = true, why = "story"}
  for _, x in ipairs({{RAGDOLL, "p1"}, {GRAVITY, "p1"}, {GRAVITY, "c1"}, {ICE, "c1"}}) do
    T.choose("Gun", x[1]) aim = x[2] T.mark() T.key(KEY) T.ok("gun " .. x[1] .. ", " .. x[2], T.told("the story needs them") and not T.told("can't be") and #throws == 0, T.notices())
  end
  T.choose("Gun", RAGDOLL) aim = "p1" T.mark() fire() T.ok("a shot says nothing", T.notices() == "", T.notices())
  all.c1.safe = nil T.choose("Gun", GRAVITY) aim = "c1" T.key(KEY) all.c1.safe = true T.mark() T.need("hand").throw() T.ok("in the hand, and somebody of the story got in: the throw says so", T.told("the story needs them") and T.says("Holding") == "nothing", T.notices())
  all.c1.why = "busy" T.mark() T.key(KEY) T.ok("any other no: as before", T.told("can't be grabbed") and not T.told("the story"), T.notices())
end)

T.case("never you, your car, the other character or your bodyguards", function()
  stage()
  all.me, all.other, all.guard, all.mycar = {person = true, player = true, safe = true}, {person = true, safe = true}, {person = true, side = 99, safe = true}, {safe = true}
  for _, id in ipairs({"me", "other", "guard", "mycar"}) do
    aim = id
    T.choose("Gun", ICE) T.mark() T.key(KEY)
    T.ok("not frozen: " .. id, not (state[id] or {}).frozen and T.says("Frozen") == "0" and T.told("can't be stopped"), T.notices())
    T.choose("Gun", GRAVITY) T.mark() T.key(KEY)
    T.ok("not grabbed: " .. id, T.says("Holding") == "nothing" and T.told("can't be grabbed"), T.notices())
    T.choose("Gun", RAGDOLL) T.key(KEY)
    T.ok("not thrown: " .. id, #throws == 0)
  end
end)

T.case("nobody of the story, nothing in a mission, nobody left frozen", function()
  stage()
  all.lead, all.car, all.p1, all.taxi, all.cab, all.box = {person = true, story = true}, {driver = "lead"}, {person = true}, {driver = "cab"}, {person = true}, {thing = true}
  for gun, word in pairs({[RAGDOLL] = "thrown", [ICE] = "frozen", [GRAVITY] = "grabbed"}) do
    T.choose("Gun", gun)
    for _, id in ipairs({"lead", "car"}) do
      aim = id T.mark() T.key(KEY)
      T.ok("not " .. word .. ": " .. (id == "lead" and "somebody of the story" or "the car they drive"), #throws == 0 and not (state[id] or {}).frozen and T.says("Holding") == "nothing" and T.told("the story needs them"), T.notices())
    end
    if gun ~= GRAVITY then aim = "lead" shooting = true T.wait(300) shooting = false T.ok("nor by a shot", #throws == 0 and not (state.lead or {}).frozen) end
  end
  T.choose("Gun", ICE) aim = "taxi" T.key(KEY) aim = "box" T.key(KEY) T.ok("a car anybody else drives, and a thing: as before", state.taxi.frozen == true and state.box.frozen == true and T.says("Frozen") == "2", T.says("Frozen"))
  aim = "p1" T.key(KEY) T.ok("three are frozen", T.says("Frozen") == "3")
  all.box.gone = true T.wait(3200) T.ok("what the game takes away leaves the list", T.says("Frozen") == "2", T.says("Frozen"))
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("alive again or a load: they are let go, the list is empty", state.p1.frozen == false and state.p1.deaf == false and state.taxi.frozen == false and T.says("Frozen") == "0", T.says("Frozen"))
  aim = "p1" T.key(KEY) T.choose("Gun", GRAVITY) aim = "taxi" T.key(KEY) T.ok("one frozen, one in the hand", T.says("Frozen") == "1" and T.says("Holding") == "A vehicle")
  T.fakeVh("mission", function() return true end) T.wait(3300)
  T.ok("a mission begins: let go, the hand is empty", state.p1.frozen == false and T.says("Frozen") == "0" and T.says("Holding") == "nothing", T.says("Frozen") .. ", " .. T.says("Holding"))
  local k = #throws aim = "p1" T.mark() T.key(KEY) shooting = true T.wait(300) shooting = false
  T.ok("and nothing of it works in one, it says so", #throws == k and T.says("Holding") == "nothing" and T.told("not during a mission"), T.notices())
  T.fakeVh("mission", function() return false end) T.wait(600) T.key(KEY) T.ok("afterwards it does again", T.says("Holding") == "A person", T.says("Holding"))
  k = #throws T.emit("player_died", {}) T.wait(300)
  T.ok("you die: nothing floats in front of you any more", T.says("Holding") == "nothing" and #throws == k + 1 and last().v < 1, #throws - k)
  T.fake("ENTITY::SET_ENTITY_COORDS", nil) T.fake("ENTITY::SET_ENTITY_HEADING", nil) T.need("tasks").back()      -- nothing of this case is kept for the next
end)

T.case("Gun permits: a toy that is only aimed", function()
  stage() T.choose("Gun", ICE) T.later(function() T.set("strictAt", -1e9) T.set("usedAt", -1e9) end)
  local aiming = true T.fake("PLAYER::IS_PLAYER_FREE_AIMING", function() return aiming end) T.set("usedAt", -1e9)
  T.mark() T.wait(3100) T.ok("aimed: no gun permit is asked for", T.sent("guns_free") >= 1 and select(2, T.sent("guns_free")).from == "sandbox-guns", T.sent("guns_free"))
  aiming = false T.mark() T.wait(3100) T.ok("only chosen: nothing is said", T.sent("guns_free") == 0, T.sent("guns_free")) aiming = true
  T.emit("gun_law", "x") T.emit("gun_law", {mode = "consequences"}) T.emit("gun_law", {mode = "strict", off = true}) T.mark() T.wait(3100) T.ok("the law is not strict, or goes: as before", T.sent("guns_free") >= 1, T.sent("guns_free"))
  T.emit("gun_law", {mode = "strict"}) T.wait(50) T.mark() T.wait(3100) T.ok("strict: a toy that is only aimed frees nobody", T.sent("guns_free") == 0, T.sent("guns_free"))
  T.set("usedAt", vh.ticks()) T.mark() T.wait(3100) T.ok("used a moment ago: it is a toy", T.sent("guns_free") >= 1, T.sent("guns_free")) T.set("usedAt", -1e9)
  T.set("strictAt", vh.ticks() - 30001) T.mark() T.wait(3100) T.ok("30 seconds without a word of Gun permits: nobody keeps that law", T.sent("guns_free") >= 1, T.sent("guns_free"))
end)

T.case("where you look", function()
  local ahead = T.need("ahead")
  for _, c in ipairs({{0, 0, 0, 1, 0, "north"}, {0, math.pi / 2, -1, 0, 0, "west"}, {0, math.pi, 0, -1, 0, "south"}, {0, -math.pi / 2, 1, 0, 0, "east"},
                      {math.pi / 2, 1, 0, 0, 1, "straight up"}, {-math.pi / 6, 0, 0, math.sqrt(.75), -.5, "down, to the north"}}) do
    T.fake(LOOK, {x = c[1], y = 0, z = c[2]})
    local d = ahead()
    T.ok(c[6], math.abs(d.x - c[3]) + math.abs(d.y - c[4]) + math.abs(d.z - c[5]) < .001, string.format("%.2f %.2f %.2f", d.x, d.y, d.z))
  end
end)

T.case("the way into the hand", function()                     -- approach(): two places and a time give a speed, no game in it
  local approach = T.need("approach")
  local function trip(metres, seconds, step)                   -- moved step by step -> the way that is left, the fastest, went it too far
    local p, goal, fastest, beyond = {x = 0, y = 0, z = 0}, {x = metres * .6, y = 0, z = metres * -.8}, 0, false
    for _ = 1, math.floor(seconds / step + .5) do
      local x, y, z = approach(p, goal, step)
      fastest = math.max(fastest, math.sqrt(x * x + y * y + z * z))
      p = {x = p.x + x * step, y = p.y + y * step, z = p.z + z * step}
      beyond = beyond or p.x > goal.x + .001 or p.z < goal.z - .001
    end
    return math.sqrt((goal.x - p.x) ^ 2 + (goal.z - p.z) ^ 2), fastest, beyond
  end
  for _, step in ipairs({.04, .05, .1, .2}) do
    local left, _, beyond = trip(1, T.need("ARRIVE") * 2, step)
    T.ok(string.format("a push every %.0f ms: the same way in the same time", step * 1000), math.abs(left - .05 ^ 2) < .0005 and not beyond, string.format("%.4f m left of 1 m", left))
  end
  local left, fastest, beyond = trip(100, 5, .04)
  T.ok("from 100 m away: never over 30 m/s, and it comes to rest", fastest <= 30.001 and fastest > 29.9 and left < .05 and not beyond, string.format("%.1f m/s, %.3f m left", fastest, left))
  local x, y, z = approach({x = 1, y = 2, z = 3}, {x = 1, y = 2, z = 3}, .04)
  T.ok("there: no speed", x == 0 and y == 0 and z == 0)
end)

T.case("the gravity gun", function()
  stage()
  all.c1, all.p1 = {x = 0, y = 0, z = 0}, {person = true, x = 0, y = 0, z = 50}
  T.choose("Gun", GRAVITY)
  T.slide("Holds things this far away", 10)
  local goal = {x = -math.sin(1) * math.cos(.2) * 10, y = math.cos(1) * math.cos(.2) * 10, z = 50.5 + math.sin(.2) * 10}
  aim = "c1" T.key(KEY)
  T.ok("the key grabs it", T.says("Holding") == "A vehicle", T.says("Holding"))
  T.wait(200)
  local t = last()
  T.ok("far off: it comes, at most 30 m/s", t.id == "c1" and math.abs(t.v - 30) < .1 and t.z > 20, text(t))
  all.c1.x, all.c1.y, all.c1.z = goal.x + 1, goal.y, goal.z
  T.wait(200) t = last()
  T.ok("near: gently back to 10 m in front of the camera", t.x < -2 and t.v < 10 and math.abs(t.y) < 1 and math.abs(t.z) < 1, text(t))
  all.c1.x = goal.x T.wait(200)
  T.ok("there it stays", last().v < .5, text(last()))
  T.mark() T.wait(3100)
  T.ok("no gun permit is asked for meanwhile", T.sent("guns_free") >= 1, T.sent("guns_free"))
  for _, power in ipairs({5, 35, 999}) do                      -- 999: as far as the slider goes
    T.slide("Throw power", power)
    local r = T.row("Throw power")
    local v = r.low + (r.value - 1) * r.step
    if T.says("Holding") == "nothing" then T.key(KEY) end
    look = {x = power > 100 and 1.5 or .2, y = 0, z = 1}
    T.key(KEY) t = last()
    T.ok(string.format("thrown where I look with %d m/s", v), T.says("Holding") == "nothing" and math.abs(t.v - v) < 2.1 and math.abs(t.x + math.sin(1) * math.cos(look.x) * v) < .1 and t.z > 2, string.format("%.1f m/s, ", t.v) .. text(t))
  end
  local n = #throws T.wait(300)
  T.ok("then it is left alone", #throws == n)
  all.c1.gone = nil T.key(KEY) n = #throws T.wait(1000)
  T.ok("a push at most every 40 ms", #throws - n >= 5 and #throws - n <= 25, #throws - n .. " in a second")
  all.c1.gone, aim = true, nil n = #throws T.mark() T.key(KEY)
  T.ok("gone from the hand: the key throws nothing and wants a new aim", #throws == n and T.says("Holding") == "nothing" and T.told("aim at a person or car"), T.notices())
  all.c1.gone, aim = nil, "c1"
  T.choose("Gun", ICE) T.key(KEY) T.ok("frozen first", state.c1.frozen == true)
  T.choose("Gun", GRAVITY) T.key(KEY)
  T.ok("grabbed it is no longer frozen", state.c1.frozen == false and T.says("Frozen") == "0" and T.says("Holding") == "A vehicle", T.says("Frozen") .. " frozen")
  T.press("Put down what I hold")
  aim = "p1" T.key(KEY)
  T.ok("a person", T.says("Holding") == "A person", T.says("Holding"))
  T.mark() T.key("Put down gently")
  T.ok("put down gently", T.says("Holding") == "nothing" and last().v < 1 and T.told("put down"), T.notices())
  T.key(KEY) all.p1.gone = true T.wait(200)
  T.ok("gone: nothing in hand", T.says("Holding") == "nothing", T.says("Holding"))
  all.p1.gone = nil T.key(KEY) T.key("Next gun")
  T.ok("another gun lets go", T.says("Holding") == "nothing", T.says("Holding"))
  T.choose("Gun", GRAVITY) T.key(KEY) all.p1.safe = true T.wait(200)
  T.ok("got into a car: let go", T.says("Holding") == "nothing", T.says("Holding"))
end)

-- ---------------------------------------------------------------- the small tasks
local K = T.need("tasks")
local function field()                                          -- the gravity gun, a car and a person, and you
  stage()
  T.fake("ENTITY::SET_ENTITY_COORDS", nil) T.fake("ENTITY::SET_ENTITY_HEADING", nil)
  local p = native(COORDS, me(), true)
  T.fakeVh("road_near", function() end)
  T.fakeVh("mission", function() return false end)
  T.fakeVh("nearby_vehicles", function() local out = {} for id in pairs(all) do if id:sub(1, 1) == "c" then out[#out + 1] = one(id) end end return out end)
  all.c1, all.p1 = {}, {person = true} K.back()                 -- nothing kept of an earlier case
  all.c1, all.p1 = {x = p.x + 3, y = p.y, z = p.z, h = 1.5}, {person = true, x = p.x, y = p.y + 3, z = p.z}
  vh.store.delete("tasks") for _, id in ipairs({"circle", "float", "stack"}) do T.need("tasks").finish(true) end
  T.choose("Gun", GRAVITY)
  T.later(function() K.finish(true) end)
  return p
end
local function throwAt(x, y)                                   -- take the car, throw it, and it lies still over there
  aim = "c1" T.key(KEY) T.key(KEY)
  all.c1.x, all.c1.y, all.c1.speed = x, y, 0
  K.running().flying.at = vh.ticks() - 2000
  T.wait(1500)
end
T.case("task: into the circle", function()
  local p = field()
  T.press("Into the circle")
  local r = K.running()
  T.near("the first circle is 20 m away", r and math.sqrt((r.goal.x - p.x) ^ 2 + (r.goal.y - p.y) ^ 2), 20, .1)
  throwAt(r.goal.x + 2, r.goal.y)
  T.ok("in it: the next one is 25 m away", r.mark == 20 and r.metres == 25 and T.told("In the circle"), r.mark .. ", " .. r.metres)
  T.shot("circle")
  aim = "c1" all.c1.x, all.c1.y = r.goal.x + 5, r.goal.y T.mark() T.key(KEY) T.key(KEY)
  T.ok("from beside it does not count", r.flying == nil and T.told("from further away"))
  for i = 1, 3 do all.c1.x, all.c1.y = p.x, p.y throwAt(r.goal.x + 14, r.goal.y) end
  T.ok("three misses: over, with the mark of the first", K.running() == nil and T.says("Farthest circle") == "20 m" and T.told("best mark"), T.says("Farthest circle"))
  T.press("Into the circle") r = K.running()
  T.mark() for i = 1, 3 do all.c1.x, all.c1.y = p.x, p.y throwAt(r.goal.x + 14, r.goal.y) end
  T.ok("never hit: not this time, the best mark stays", T.told("Not this time") and T.says("Farthest circle") == "20 m", T.notices())
  T.wait(300) T.ok("the line is gone", T.task("sandbox") == nil)
end)
T.case("task: floating", function()
  field()
  T.press("Floating") aim = "p1" T.key(KEY) T.wait(600)
  T.ok("the time runs", K.running() ~= nil and K.running().up ~= nil)
  K.running().up = vh.ticks() - 12000 T.wait(300) T.mark() T.press("Put down what I hold") T.wait(500)
  T.ok("12 seconds: not done", K.running() == nil and T.told("Not this time") and T.says("Longest float") == "none yet", T.notices())
  T.press("Floating") T.key(KEY) T.wait(600) K.running().up = vh.ticks() - 31000 T.mark() T.wait(400)
  T.ok("30 seconds are said", T.told("30 seconds"), T.notices())
  T.shot("floating")
  T.press("Put down what I hold") T.wait(500)
  T.ok("done, 31 s is the best mark", T.says("Longest float") == "31 s", T.says("Longest float"))
  aim = "c1" T.press("Floating") T.key(KEY) T.wait(600) T.ok("a car does not count", K.running() ~= nil and K.running().up == nil)
end)
T.case("task: stacking", function()
  local p = field()
  all.c2 = {x = p.x + 3.5, y = p.y, z = p.z + 1.4} all.c3 = {x = p.x + 20, y = p.y, z = p.z}
  all.c2.speed = 2
  T.press("Stacking") T.wait(3600)
  T.ok("still rocking: it does not count", K.running().mark == 0, K.running().mark)
  all.c2.speed = 0 T.wait(2000) T.ok("not before 3 seconds", K.running().mark == 0, K.running().mark)
  T.wait(1800) T.ok("two on top of each other", K.running().mark == 2 and T.told("It stands: 2 cars"), T.notices())
  all.c3.x, all.c3.z = p.x + 3, p.z + 2.8 T.wait(3800) T.ok("three", K.running().mark == 3, K.running().mark)
  T.shot("stack")
  T.press("End the task") T.ok("the best mark", T.says("Highest stack") == "3 cars", T.says("Highest stack"))
  all.c2.x, all.c3.x = p.x + 40, p.x + 60 T.press("Stacking") T.wait(300) K.running().since = vh.ticks() - 181000 T.mark() T.wait(400)
  T.ok("the time is up: not done", K.running() == nil and T.told("Not this time"), T.notices())
  T.fakeVh("mission", function() return true end) T.mark() T.press("Stacking") T.ok("not during a mission", K.running() == nil and T.told("not during a mission"))
end)
T.case("everything back", function()
  local p = field()
  aim = "c1" T.key(KEY) T.key(KEY) aim = "p1" T.key(KEY)
  all.c1.x, all.c1.h = p.x + 60, 0 all.p1.x = p.x + 9
  T.ok("two were taken", K.count() == 2, K.count())
  T.mark() T.press("Everything back")
  T.ok("the car stands where it stood, turned as before", math.abs(all.c1.x - p.x - 3) < .01 and all.c1.h == 1.5, all.c1.x - p.x)
  T.ok("and the person; the hand is empty", math.abs(all.p1.x - p.x) < .01 and T.says("Holding") == "nothing" and T.told("put back 2"), T.notices())
  T.ok("nothing is left to put back", K.count() == 0)
  aim = "c1" T.key(KEY) T.key(KEY) all.c1.x = p.x + 40 T.fake(CAR, function() return one("c1") end) T.press("Everything back")
  T.ok("a car you have got into since stays where it is, with you in it", math.abs(all.c1.x - p.x - 40) < .01, all.c1.x - p.x)
end)

T.case("in the game: the camera, and one real person", function()
  local r, c, p = T.need("ahead")(), native(CAM), native(COORDS, me(), true)
  local d = {x = p.x - c.x, y = p.y - c.y, z = p.z + .4 - c.z}
  local far = math.sqrt(d.x ^ 2 + d.y ^ 2 + d.z ^ 2)
  local dot = (r.x * d.x + r.y * d.y + r.z * d.z) / far
  if far < .8 then T.skip("the throws go where the camera looks", "first person view: the camera sits in your head")
  else T.game("the throws go where the camera looks", dot > .7, string.format("%.2f of 1 towards you", dot)) end
  local who
  for _, e in ipairs(vh.nearby_people(40, 24)) do if not who and not native(CAR, e, false) and native(SIDE, e) ~= native(SIDE, me()) then who = e end end
  if not who then return T.skip("a real person stands still", "nobody on foot near you") end
  T.fakeVh("aimed_entity", function() return who end)
  T.choose("Gun", ICE)
  T.key(KEY)
  T.later(function() T.press("Let go of everything frozen") end)
  T.wait(500)
  local a = native(COORDS, who, true) T.wait(1200)
  local b = native(COORDS, who, true)
  T.game("a real person stands still", T.says("Frozen") == "1" and math.abs(a.x - b.x) + math.abs(a.y - b.y) < .05, string.format("%.2f m in 1.2 s", math.abs(a.x - b.x) + math.abs(a.y - b.y)))
  T.shot("frozen")
end)
