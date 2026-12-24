-- Test of Police duty (docs/mod-tests.md): the radio, an arrest from the first aim to the cuffs, armed suspects, the car chase,
-- backup, ranks and every way a call ends.
local FLEE, FIGHT, HANDS, CUFF, ARREST, WANDER = "TASK::TASK_FLEE_PED", "TASK::TASK_COMBAT_PED", "TASK::TASK_HANDS_UP", "TASK::CUFF_PED", "TASK::TASK_ARREST_PED", "TASK::TASK_WANDER_STANDARD"
local DRIVE, LEAVE, HALT, SEAT = "TASK::TASK_VEHICLE_DRIVE_WANDER", "TASK::TASK_LEAVE_ANY_VEHICLE", "VEHICLE::BRING_VEHICLE_TO_HALT", "PED::SET_PED_INTO_VEHICLE"

-- The stage. Suspects, officers and cars are real ones, put beside you whatever place the mod asks for, and deleted after the
-- case. Where they are, what they sit in and who is dead is the test's word; tasks are only noted, so nobody shoots at you.
local at, sits, dead, gone, let, did, got, armed, stars, speed, engine, aim, marks
local function id(e) return tostring(e) end
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function put(e, x, y, z) at[id(e)] = {x = x, y = y, z = z or 5} end
local function tick(ms) T.set("nextTick", 0) T.wait(ms or 100) end
local function call() return T.get("call") end
local function luck(v)                                        -- math.random answers v (0 to just below 1) of its range
  local was = math.random
  math.random = function(a, b) if not a then return v end if not b then a, b = 1, a end return a + math.floor(v * (b - a + 1)) end
  T.later(function() math.random = was end)
end
local cuffed, seen
local function stage(armedShare, chaseShare)
  if at then T.need("arrest").stop() end
  cuffed, seen = {}, true
  at, sits, dead, gone, let, did, got, armed, stars, speed, engine, aim, marks = {}, {}, {}, {}, {}, {}, {}, {}, 0, 20, 1.0, nil, 0
  local home, delete, addFor, remove = vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.delete, vh.marker_add_for, vh.marker_remove
  for name, side in pairs({spawn_ped = 4, spawn_vehicle = -9}) do
    local real = vh[name]
    T.fakeVh(name, function(model, where, h)
      local e = real(model, {x = home.x + side, y = home.y + 2 + 3 * #got, z = home.z + .5}, h)
      if e then got[#got + 1] = e put(e, where.x, where.y, where.z) did[name] = h end
      return e
    end)
  end
  T.fakeVh("release", function(e) let[id(e)] = true return true end)
  T.fakeVh("give_weapon", function(p, w) armed[id(p)] = w return true end)
  T.fakeVh("marker_add_for", function(...) marks = marks + 1 return addFor(...) end)
  T.fakeVh("marker_remove", function(...) marks = marks - 1 return remove(...) end)
  T.fakeVh("units", function() return "metric" end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 5}, 90 end)              -- a road that runs west; degrees, as the host answers
  put(me(), 0, 0)
  T.fake("ENTITY::GET_ENTITY_COORDS", function(e) return at[id(e)] end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and not gone[id(e)] end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return dead[id(e)] == true end)
  T.fake("ENTITY::GET_ENTITY_SPEED", function() return speed end)
  T.fake("ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY", true)
  T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return sits[id(p)] end)
  T.fake("PED::IS_PED_ON_FOOT", function(p) return sits[id(p)] == nil end)
  T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return engine end)              -- 0 to 1, as the game answers
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", function(_, e) return aim ~= nil and aim == e end)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return stars end)
  T.fake("ENTITY::IS_ENTITY_ON_SCREEN", function() return seen end)
  T.fake("TASK::IS_PED_CUFFED", function(p) return cuffed[id(p)] == true end)
  T.fake("TASK::UNCUFF_PED", function(p) cuffed[id(p)] = nil end)
  T.fake(SEAT, function(p, car, s) did[SEAT] = {p, car, s} sits[id(p)] = car end)
  T.fake(LEAVE, function(p) sits[id(p)] = nil end)
  for _, t in ipairs({FLEE, FIGHT, HANDS, CUFF, ARREST, WANDER, DRIVE, HALT}) do T.fake(t, function(...) did[t] = {...} if t == CUFF then cuffed[id((...))] = true end end) end
  T.later(function() for _, e in ipairs(got) do delete(e) end end)
  T.later(function() T.need("arrest").stop() if call() then T.need("close")() end T.set("arrests", 0) T.set("onDuty", false) end)
  T.set("arrests", 0) T.purse(1000)
  T.slide("Armed suspects", armedShare or 0) T.slide("Car chases", chaseShare or 0)
  T.slide("Calm calls", 0) T.toggle("A report after an arrest", false) T.toggle("Offer a shift at every station", false)      -- the hunt alone; the cases at the end switch them on
end
local function radio() put(me(), 0, 0) aim = nil T.press("Call me now") return call() end
local function off(m) local s = at[id(call().suspect)] put(me(), s.x + m, s.y, s.z) tick() end     -- you stand so many metres from them
local function paid() return T.purse() - 1000 end
local function arrest() off(2) call().covered = vh.ticks() - 2000 off(2) end
local function car() return vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) end

T.case("an arrest from the radio to the cuffs", function()
  stage()
  T.mark()
  local c = radio()
  local s = c.suspect
  local p = at[id(s)]
  local d = math.sqrt(p.x ^ 2 + p.y ^ 2)
  T.ok("a suspect about 60 m away, marked", d > 45 and d < 75 and marks == 1 and T.told("dispatch: " .. c.kind.text) and T.says("Call") == "Suspect on the run", T.notices())
  T.ok("they run from you", T.called(FLEE) == 1 and did[FLEE][1] == s and did[FLEE][2] == me() and did[FLEE][3] == 0 and did[FLEE][4] == 0, T.effects())
  off(20) T.ok("20 m behind them without aiming: they run on", c.state == "running", T.says("Suspect"))
  aim = s off(30) T.ok("aimed at from 30 m: too far", c.state == "running", T.says("Suspect"))
  T.mark() off(24)
  T.ok("aimed at from 24 m: hands up", c.state == "hands up" and T.called(HANDS) == 1 and did[HANDS][1] == s and T.told("hands up!") and T.says("Call") == "Cuff them", T.notices())
  aim = nil T.mark() off(35)
  T.ok("35 m away: they run again", c.state == "running" and T.called(FLEE) == 1 and T.told("too far"), T.notices())
  sits[id(me())] = car() off(2) T.ok("beside them in the car: they run on", c.state == "running", T.says("Call"))
  sits = {} off(2.8) T.ok("caught on foot: hands up", c.state == "hands up", T.says("Call"))
  T.ok("no cuffs in the same breath", call() == c and paid() == 0, T.says("Call"))
  c.covered = vh.ticks() - 2000 off(6) T.ok("6 m away: no cuffs", call() == c, T.says("Suspect"))
  T.mark() off(2)
  T.ok("up close: cuffed and paid", call() == nil and T.called(CUFF) == 1 and paid() == c.kind.pay and T.told("suspect arrested - $" .. c.kind.pay) and T.sent("police_arrest") == 1, T.notices())
  T.ok("counted, the marker gone, the suspect waits for the patrol", T.says("Arrests"):find("1, ", 1, true) == 1 and marks == 0 and not let[id(s)] and T.called(WANDER) == 0, T.says("Arrests") .. "; " .. T.says("Earned"))
  local n, v = T.sent("suspect_ready")
  T.ok("the patrol car is asked, and hears that this mod made them", n == 1 and v.who == id(s) and v.mine == true, T.says("Last arrest"))
  T.emit("suspect_state", {who = id(s), state = "coming"}) T.emit("suspect_state", {who = id(s), state = "here"}) T.emit("suspect_state", {who = id(s), state = "taken"}) T.wait(100)
  T.ok("taken: handed to the menu, which removes them out of sight", let[id(s)] and T.says("Last arrest") == "taken away in a patrol car", T.says("Last arrest"))
end)

T.case("no patrol car for the arrested", function()
  stage()
  local FOLLOW = "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY"
  T.fake(FOLLOW, function(...) did[FOLLOW] = {...} end)
  local function caught(backup)
    local s = radio().suspect
    if backup then T.press("Send backup (two officers)") end
    T.mark() arrest() return s
  end
  local s = caught(true)
  local cops = {got[#got - 1], got[#got]}
  T.ok("the backup stays with them", not let[id(cops[1])] and not let[id(cops[2])], T.says("Last arrest"))
  T.emit("suspect_state", {who = id(s), state = "refused", text = "no vehicle could be placed"}) T.wait(600)
  T.ok("spawning is off: led away on foot, and the panel says so", did[FOLLOW] and did[FOLLOW][1] == s and did[FOLLOW][2] == cops[1] and T.says("Last arrest") == "led away on foot: no vehicle could be placed", T.says("Last arrest"))
  put(me(), at[id(s)].x + 60, at[id(s)].y) seen = false T.wait(900)
  T.ok("out of sight: all three are handed back", let[id(s)] and let[id(cops[1])] and let[id(cops[2])], T.effects())
  seen = true s = caught() T.emit("suspect_state", {who = id(s), state = "refused", text = "no road near you"}) T.wait(600)
  T.ok("without backup they walk off", T.says("Last arrest") == "walked off: no road near you" and T.called(WANDER) >= 1, T.says("Last arrest"))
  s = caught() dead[id(s)] = true T.wait(600) T.ok("they die: handed back", let[id(s)] and not T.need("arrest").has(s), T.says("Last arrest"))
  s = caught() T.need("arrest").stop() T.ok("switched off: handed back, the car called off", let[id(s)] and (T.sent("suspect_drop")) == 1, T.effects())
  s = caught() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: handed back", let[id(s)] and not T.need("arrest").has(s), T.says("Last arrest"))
end)

T.case("what an arrest is worth", function()
  stage()
  local least, most = 1e9, 0
  for _, l in ipairs({"UNARMED", "ARMED", "CHASE"}) do for _, k in ipairs(T.need(l)) do least, most = math.min(least, k.pay), math.max(most, k.pay) end end
  T.ok("$300 to $1,300", least == 300 and most == 1300, "$" .. least .. " to $" .. most)
  local function worth(arrests, backup)
    T.purse(1000) T.set("arrests", arrests)
    local c = radio()
    c.kind = {text = "a test", pay = 400}
    if backup then T.press("Send backup (two officers)") end
    T.mark() arrest()
    return paid()
  end
  for i, name in ipairs({"Officer", "Senior officer", "Corporal", "Sergeant", "Lieutenant", "Captain"}) do
    local sum = worth((i - 1) * 10)
    T.ok(name .. ": 10 % more for each rank", math.abs(sum - 400 * (1 + .1 * (i - 1))) <= 1 and T.says("Rank"):find(name, 1, true) == 1, "$" .. sum .. ", " .. T.says("Rank"))
  end
  worth(9) T.ok("the tenth arrest: a promotion", T.told("promoted to Senior officer") and T.says("Rank") == "Senior officer (10 to the next)", T.notices())
  T.near("with backup a quarter less", worth(0, true), 300, 1)
  for _, p in ipairs({25, 300}) do T.slide("Pay", p) T.near("Pay " .. p .. " %", worth(0), 4 * p, 1) end
  T.slide("Pay", 100)
  T.emit("economy", {pays = {["police-duty"] = .5}, pay = .5, cost = 1.5, shops = 6}) T.wait(60)
  T.near("the money balance of Economy reaches an arrest", worth(0), 200, 1) T.ok("and the event tells the same sum", select(2, T.sent("income")).sum == paid(), "$" .. paid())
  T.emit("economy", {pay = 1, cost = 1}) T.wait(60)
  T.fakeVh("cash_add", function() return false, "the wallet is full" end)
  local earned = T.need("earned")
  worth(0) T.ok("a full wallet: it says so and counts no money", T.told("not paid - the wallet is full") and T.need("earned") == earned, T.notices())
end)

T.case("armed suspects", function()
  stage(100)
  for i, kind in ipairs(T.need("ARMED")) do
    luck((i - 1) / 2) T.mark() T.purse(1000)
    local c = radio()
    T.ok(kind.text .. " fights", c.kind == kind and armed[id(c.suspect)] == kind.armed and T.called(FIGHT) == 1 and did[FIGHT][2] == me() and T.called(FLEE) == 0, T.effects())
    aim = c.suspect off(10) T.ok("but gives up like the others", c.state == "hands up", T.says("Call"))
    dead[id(c.suspect)] = true T.mark() tick()
    T.ok("dead: half the pay", call() == nil and paid() == kind.pay // 2 and T.told("armed suspect stopped"), T.notices())
  end
  T.slide("Armed suspects", 0) luck(0) T.purse(1000)
  local c = radio()
  T.ok("0 %: nobody is armed", not c.kind.armed and armed[id(c.suspect)] == nil, c.kind.text)
  dead[id(c.suspect)] = true T.mark() tick()
  T.ok("an unarmed one who dies pays nothing", call() == nil and paid() == 0 and T.told("no pay for an unarmed one"), T.notices())
end)

T.case("how a call ends without an arrest", function()
  stage()
  local function ends(what, text, away, how)
    local before = T.need("escaped")
    radio() T.mark() how(call()) tick()
    T.ok(what, call() == nil and T.told(text) and paid() == 0 and marks == 0 and T.need("escaped") == before + away, T.notices())
  end
  ends("250 m away: they got away", "the suspect got away", 1, function() off(260) end)
  ends("after four minutes: timed out", "timed out", 1, function(c) c.started = vh.ticks() - 241000 end)
  ends("the suspect is gone", "the suspect is gone", 0, function(c) gone[id(c.suspect)] = true end)
  ends("you are down", "you are down", 0, function() dead[id(me())] = true end)
  dead = {}
  ends("handed back", "handed back", 0, function() T.press("Give up this call") end)
  T.ok("the panel counts who got away", T.says("Got away") == tostring(T.need("escaped")), T.says("Got away"))
  T.mark() T.press("Give up this call") T.ok("no call to give up", T.told("no call"), T.notices())
  radio() T.mark() T.key("Call me now") T.ok("one call at a time", #got == 6 and T.told("finish the current call first"), T.notices())
  T.need("close")()
  T.fakeVh("spawn_ped", function() end) T.mark() radio()
  T.ok("nobody can be spawned: it says which switch", call() == nil and T.told("experimental spawning"), T.notices())
end)

T.case("backup", function()
  stage()
  T.mark() T.press("Send backup (two officers)") T.ok("no call, no backup", T.told("no call"), T.notices())
  local c = radio() T.mark() T.key("Send backup")
  local officers = T.need("officers")
  T.ok("two officers go for the suspect", #officers == 2 and T.called(ARREST) == 2 and did[ARREST][2] == c.suspect and T.told("a quarter less pay"), T.notices())
  T.mark() T.press("Send backup (two officers)") T.ok("only once", #T.need("officers") == 2 and T.told("already on its way"), T.notices())
  T.mark() arrest()
  T.ok("afterwards they stay with the arrested one", #T.need("officers") == 0 and T.need("arrest").has(officers[1]) and T.need("arrest").has(officers[2]) and T.called(WANDER) == 0, T.says("Last arrest"))
  T.mark() T.emit("suspect_state", {who = id(c.suspect), state = "taken"}) T.wait(100)
  T.ok("and walk off once the patrol car has them", T.called(WANDER) == 2 and let[id(officers[1])] and let[id(officers[2])], T.effects())
  c = radio()
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function() end) T.mark() T.press("Send backup (two officers)") vh.spawn_ped = spawn
  T.ok("nobody free: the full pay stays", not c.backup and T.told("nobody is free"), T.notices())
end)

T.case("on duty", function()
  stage()
  T.ok("off duty at first", T.says("Call") == "Off duty", T.says("Call"))
  T.set("nextCall", 1) tick() T.ok("off duty the radio is silent", call() == nil, T.says("Call"))
  T.toggle("On duty", true)
  T.ok("waiting for the radio", T.says("Call"):find("Next one in about", 1, true) == 1, T.says("Call"))
  for _, m in ipairs({.5, 10}) do
    T.slide("A call about every", m)
    local least, most = 1e9, 0
    for i = 0, 9 do luck(i / 10) T.need("schedule")() local s = (T.need("nextCall") - vh.ticks()) / 60000 least, most = math.min(least, s), math.max(most, s) end
    T.ok("a call about every " .. m .. " min", least >= m * .65 and most <= m * 1.35 and most > least, string.format("%.1f to %.1f min", least, most))
  end
  stars = 2 T.set("nextCall", 1) tick() T.ok("not while the police are after you", call() == nil, T.says("Call"))
  stars = 0 tick() T.ok("then the radio calls by itself", call() ~= nil, T.says("Call"))
  T.need("close")() T.ok("and later again", T.need("nextCall") > vh.ticks(), T.says("Call"))
  T.toggle("On duty", false) T.set("nextCall", 1) tick() T.ok("off duty: silent again", call() == nil and T.says("Call") == "Off duty", T.says("Call"))
end)

T.case("where they are", function()
  stage()
  for _, m in ipairs({30, 150}) do
    T.slide("Distance of a call", m)
    local least, most, turn = 1e9, 0, 0
    for i = 0, 9 do
      luck(i / 10) local p = at[id(radio().suspect)]
      local d = math.sqrt(p.x ^ 2 + p.y ^ 2) least, most, turn = math.min(least, d), math.max(most, d), math.max(turn, did.spawn_ped)
      T.need("close")()
    end
    T.ok("about " .. m .. " m away", least >= m * .75 and most <= m * 1.25, string.format("%.0f to %.0f m", least, most))
    T.ok("they face somewhere, in radians", turn > 1 and turn < 2 * math.pi, string.format("up to %.2f", turn))
  end
  T.slide("Distance of a call", 60) radio() off(100)
  T.ok("metres", T.says("Suspect") == "100 m away", T.says("Suspect"))
  T.fakeVh("units", function() return "imperial" end) T.ok("yards", T.says("Suspect") == "109 yd away", T.says("Suspect"))
end)

T.case("a car chase", function()
  stage(0, 100)
  T.ok("on foot there is none", not radio().chase, T.says("Call")) T.need("close")()
  local mine = car() sits[id(me())] = mine
  luck(0) T.mark()
  local c = radio()
  local s, theirs = c.suspect, c.car
  T.ok("in a car you get one", c.chase and T.says("Call") == "Car chase" and T.called(DRIVE) == 1 and did[SEAT][2] == theirs and did[SEAT][3] == -1 and marks == 1, T.notices())
  T.near("their car stands along the road", did.spawn_vehicle, math.pi / 2, .01)
  T.near("the driver too", did.spawn_ped, math.pi / 2, .01)
  at[id(theirs)] = at[id(s)]
  aim = s off(10) T.ok("aiming does not stop a car", c.state == "driving", T.says("Call"))
  T.mark() speed = 0 for _ = 1, 5 do off(10) end
  T.ok("a moment without speed is not enough", T.called(LEAVE) == 0, T.effects())
  speed = 20 off(10) speed = 0 for _ = 1, 5 do off(10) end        -- the mod counts on by itself between two of ours
  T.ok("nor if they get going again", T.called(LEAVE) == 0, T.effects())
  for _ = 1, 8 do if T.called(LEAVE) == 0 then off(10) end end
  T.ok("boxed in: they have to get out", T.called(HALT) >= 1 and T.called(LEAVE) >= 1 and not sits[id(s)], T.effects())
  aim = nil T.mark() off(10)
  T.ok("and run", c.state == "running" and T.called(FLEE) == 1 and T.told("out of the car and run") and marks == 1, T.notices())
  sits = {} local chases = T.need("chases")
  arrest()
  T.ok("the arrest pays and counts as a chase", call() == nil and paid() == c.kind.pay and T.need("chases") == chases + 1 and let[id(theirs)], T.notices())
end)

T.case("how a chase goes on", function()
  stage(0, 100)
  local mine = car()
  local function go(v) sits[id(me())] = mine luck(v or 0) local c = radio() at[id(c.car)] = at[id(c.suspect)] return c end
  local c = go() engine = .10 T.mark() off(60)
  T.ok("the engine gives up: they get out", T.called(LEAVE) == 1, T.effects())
  engine = 1.0 T.need("close")()
  c = go() speed = 0 T.mark() for _ = 1, 10 do off(60) end
  T.ok("standing far from you: they stay in", T.called(LEAVE) == 0 and c.state == "driving", T.says("Suspect"))
  speed = 20 local before = T.need("escaped") T.mark() off(410)
  T.ok("400 m away: the car got away", call() == nil and T.told("the car got away") and T.need("escaped") == before + 1, T.notices())
  c = go() c.started = vh.ticks() - 421000 T.mark() off(50)
  T.ok("after seven minutes: timed out", call() == nil and T.told("timed out"), T.notices())
  c = go(.99)
  T.ok("a robber has a gun", c.kind.armed ~= nil and armed[id(c.suspect)] == c.kind.armed, c.kind.text)
  sits[id(c.suspect)] = nil T.mark() off(30)
  T.ok("and fights when out of the car", T.called(FIGHT) == 1 and T.called(FLEE) == 0, T.effects())
  T.need("close")()
  T.fakeVh("road_near", function() end) sits[id(me())] = mine
  T.ok("no road around: a suspect on foot", radio() ~= nil and not call().chase, T.says("Call"))
  T.need("close")() T.slide("Car chases", 0) T.ok("0 %: never", not go().chase, "")
end)

T.case("a real suspect", function()
  local delete, here, spawn = vh.delete, vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.spawn_ped
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 1.5, y = 7.0, z = 0.0})      -- in front of you, so that the picture shows them
  T.fakeVh("spawn_ped", function(m, _, h) return spawn(m, {x = ahead.x, y = ahead.y, z = here.z + 1}, h) end)
  T.later(function() if call() then T.need("close")() end end)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", true) T.fake("PED::IS_PED_ON_FOOT", false)   -- held at gunpoint, never cuffed
  T.slide("Armed suspects", 0) T.slide("Car chases", 0)
  T.press("Call me now")
  local s = call() and call().suspect
  T.ok("a suspect is there", s ~= nil and vh.native("ENTITY::DOES_ENTITY_EXIST", s), T.notices())
  T.till(3000, function() return not call() or call().state == "hands up" end)
  T.wait(2000)
  if not call() then return T.fail("a real suspect", "the call ended by itself: " .. T.notices()) end
  T.game("hands up: they stand still", call().state == "hands up" and vh.native("ENTITY::GET_ENTITY_SPEED", s) < .5, string.format("%.1f m/s", vh.native("ENTITY::GET_ENTITY_SPEED", s)))
  T.shot("hands-up")
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", false)
  call().state = "running" T.need("flee")(s, me())
  local function far() return T.need("dist")(vh.native("ENTITY::GET_ENTITY_COORDS", s, true), vh.native("ENTITY::GET_ENTITY_COORDS", me(), true)) end
  local from = far()
  T.game("let go they run away", T.till(8000, function() return far() > from + 8 end), string.format("from %.0f to %.0f m", from, far()))
end)

-- ---------------------------------------------------------------- calm calls, traffic stops, the report, shifts and ranks (duty.lua)
local U, uses, W
local function run(fn) local d vh.after(0, function() fn() d = true end) T.till(8000, function() return d end) end
local function town(rank)                                     -- as stage(), with luck 0, nobody looking, and roads, cars and drivers that the test names
  stage()
  U, uses, W = T.need("U"), {}, {cars = {}, driver = {}, heading = 0}
  local my, was = U.my, {}
  for k, v in pairs(my) do was[k] = v end
  T.later(function() U.halt() T.need("S").clear("the test is over") for k in pairs(my) do my[k] = nil end for k, v in pairs(was) do my[k] = v end U.save() end)
  my.standing, my.reports, my.calm, my.caseDay = 50, {}, 0, nil
  T.set("arrests", ((rank or 1) - 1) * 10)
  T.emit("record", {open = 0, count = 0, warrant = false, last = {}})
  T.fakeVh("mission", function() return W.mission == true end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("story_person", function(p) return W.story ~= nil and W.story == p end)
  T.fakeVh("nearby_vehicles", function() return W.cars end)
  T.fakeVh("model_name", function() return W.name end) W.name = "Karin Sultan (sultan)"
  local prompt, add = vh.prompt, vh.marker_add
  T.fakeVh("marker_add", function(...) marks = marks + 1 return add(...) end)
  T.fakeVh("prompt", function(q) uses[q.text] = q.on_use return prompt(q) end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return W.heading end)
  T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function(c) return W.driver[id(c)] end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function(c) return W.driver[id(c)] == nil end)
  T.fake("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return nil end)
  T.fake("PED::IS_PED_USING_SCENARIO_HASH", true)
  T.fake("CLOCK::GET_CLOCK_YEAR", 2026)
  luck(0)
end
local function calm(which) run(function() U.calm(which) end) return U.case end
local function use(text) uses[text]() T.wait(60) end
local function say(answer) T.answer(answer) T.wait(60) end
local function traffic(x, y)                                  -- a car with a driver at this place; you sit in yours at 0, 0 and look north
  local c, who = car(), vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = y, z = 5}, 0)
  put(c, x, y) sits[id(who)] = c W.driver[id(c)] = who W.cars[#W.cars + 1] = c
  return c, who
end

T.case("a quarrel: hear both, then decide", function()
  town()
  T.press("A calm call now") T.till(3000, function() return U.case and U.case.mark end)
  local c = calm("quarrel") or U.case
  T.ok("two people, marked, and the radio says what it is about", c and #c.people == 2 and c.mark ~= nil and T.told("two people quarrel about a dented door"), T.notices())
  T.ok("nothing else meanwhile", radio() == nil and T.told("finish the current call first"), T.notices())
  use("Person 1") T.ok("the first one tells it their way", T.panel().text:find("My door was dented", 1, true) ~= nil or T.panel().text:find("I parked here at noon", 1, true) ~= nil, T.panel().text) say("ok")
  use("Person 1") T.ok("no verdict after one side", T.panel().name == "Person 1" and #T.panel().options == 1, T.panel().name) say("ok")
  use("Person 2") say("ok") T.ok("both heard", T.told("you have heard both"), T.notices())
  use("Person 2") T.shot("quarrel") T.mark() say("1")
  T.ok("the right one: $250, standing up", paid() == 250 and U.my.standing == 54 and U.case == nil and T.told("a fair decision. $250") and select(2, T.sent("income")).kind == "wage", "$" .. paid() .. ", standing " .. U.my.standing)
  T.wait(2200) T.ok("they go their way", T.called(WANDER) == 2 and marks == 0, T.effects())
  calm("quarrel") use("Person 1") say("ok") use("Person 2") say("ok") use("Person 1") T.mark() say("2")
  T.ok("the wrong one: nothing, standing down", paid() == 250 and U.my.standing == 49 and T.told("that was the wrong one"), "standing " .. U.my.standing)
  T.wait(2200) calm("quarrel") use("Person 1") say("ok") use("Person 2") say("ok") use("Person 1") say("both")
  T.ok("both go home: $120 and no word about it", paid() == 370 and U.my.standing == 49, "$" .. paid())
end)

T.case("the other calm calls", function()
  town()
  calm("thief") use("Talk") say("shop") T.ok("the shop is asked first", T.told("never seen before"), T.notices())
  use("Talk") say("take") T.ok("soup and an arrest: too hard", U.my.standing == 45 and paid() == 0, "standing " .. U.my.standing)
  T.wait(2200) calm("thief") use("Talk") say("shop") use("Talk") say("warn") T.ok("a warning: right, $220", paid() == 220 and U.my.standing == 49, "$" .. paid())
  T.wait(2200) calm("missing") T.ok("the marker is only near them", T.told("Seen last around the marker"), T.notices())
  use("Talk") say("call") T.ok("found: $300", paid() == 520, "$" .. paid())
  T.wait(2200) calm("help") use("Talk") T.mark() say("ambulance")
  local n, v = T.sent("service_ask") T.ok("an ambulance is asked for, and it was right", n == 1 and v.kind == "ambulance" and v.at ~= nil and paid() == 760, "$" .. paid())
  T.wait(2200) calm("help") use("Talk") say("home") T.ok("sent home with a numb arm: wrong", paid() == 760 and T.told("did not help them"), T.notices())
  T.wait(2200) local c = car() put(c, 30, 0) W.cars = {c}
  calm("parked") T.ok("a car that stands there, nobody made it", U.case and #U.case.people == 0 and U.case.kind.id == "parked", U.case and U.case.kind.id)
  use("Look at the car") say("ticket") T.wait(5200) T.ok("a ticket: $150", paid() == 910 and U.case == nil, "$" .. paid())
  calm("parked") use("Look at the car") T.mark() say("tow") n, v = T.sent("service_ask") T.ok("towed: City services is asked, $100", n == 1 and v.kind == "tow" and paid() == 1010, "$" .. paid())
  T.wait(2200) calm("missing") put(me(), 400, 0) U.tick(vh.ticks()) T.ok("you walk away: the call goes to others", U.case == nil and T.told("goes to another unit"), T.notices())
  put(me(), 0, 0) T.wait(2200) calm("missing") W.mission = true U.tick(vh.ticks()) T.ok("a mission: it is over", U.case == nil)
  T.wait(2200) T.ok("and none comes in one", calm("missing") == nil) W.mission = false
  T.emit("stage_people", {from = "test", n = 3}) T.ok("three people of others: none is placed", calm("missing") == nil, T.notices())
  T.emit("stage_people", {from = "test", n = 0})
  T.toggle("On duty", true) T.slide("Calm calls", 100) T.mark() T.set("nextCall", 1) tick() T.till(3000, function() return U.case and U.case.mark end)
  T.ok("on duty the radio brings them as well", U.case ~= nil and call() == nil and T.told("Dispatch:"), T.notices())
  T.press("Give up this call") T.ok("handed back", U.case == nil and T.told("handed back"), T.notices())
end)

T.case("your dog finds the missing person", function()
  town()
  T.emit("with", {from = "pet", kind = "pet", n = 0}) T.wait(60)
  calm("missing") U.tick(vh.ticks()) T.ok("without a dog nothing changes", uses["Let your dog search"] == nil and T.sent("with_ask") >= 1, T.sent("with_ask"))
  T.emit("with", {from = "pet", kind = "pet", n = 1}) T.wait(60) U.tick(vh.ticks())
  T.ok("with one it may search", uses["Let your dog search"] ~= nil) T.mark() use("Let your dog search")
  local n, v = T.sent("dog_trail") local p = at[id(U.case.people[1].ped)]
  T.ok("the trail leads to them, not to the marker", n == 1 and v.from == "police-duty" and v.x == p.x and v.y == p.y, n)
  T.emit("with", {from = "pet", kind = "pet", n = 1}) T.wait(2100) T.ok("no answer yet: it is on its way", not T.told("no dog with you"), T.notices())
  T.emit("dog_trail_done", {from = "somebody", ok = true}) T.wait(60) T.ok("the trail of another mod is none of ours", not T.told("has found them"))
  T.emit("dog_trail_done", {from = "police-duty", ok = true}) T.wait(60) T.ok("there", T.told("your dog has found them") and U.case ~= nil, T.notices())
  use("Talk") say("call") T.ok("the call goes on as always", paid() == 300, "$" .. paid())
  local function again() T.wait(2200) calm("missing") U.tick(vh.ticks()) T.mark() use("Let your dog search") end
  again() T.emit("dog_trail_done", {from = "police-duty", ok = false}) T.wait(60) T.ok("it says no at once", T.told("does not search now") and U.case ~= nil, T.notices()) U.over("the test")
  again() T.wait(2100) T.ok("the mod Pet was switched off: no answer, no dog", T.told("there is no dog with you"), T.notices())
end)

T.case("a traffic stop with every kind of papers", function()
  town(2)
  local mine = car() sits[id(me())] = mine
  traffic(0, 60) traffic(20, 15) traffic(0, -10)
  T.press("Stop the car ahead") T.ok("too far, beside or behind: none", U.stop == nil and T.told("no car ahead of you"), T.notices())
  local c, who = traffic(1, 15)
  W.story = who T.press("Stop the car ahead") T.ok("somebody of the story is let alone", U.stop == nil) W.story = nil
  local function pull(fault)                                  -- from the signal to the window
    sits[id(me())] = mine put(me(), 0, 0) speed = 12 T.press("Stop the car ahead")
    if not U.stop then return end
    U.stop.fault, U.stop.papers = fault, nil
    U.tick(vh.ticks()) local rolling = U.stop.state
    speed = 0 U.tick(vh.ticks()) sits[id(me())] = nil put(me(), 2.5, 15) U.tick(vh.ticks()) T.wait(60)
    return rolling
  end
  T.mark() local rolling = pull("none")
  T.ok("they brake, you walk up, the papers", rolling == "stopping" and T.called(HALT) == 1 and T.told("they pull over") and T.panel().name == "Traffic stop" and #T.panel().options == 5, T.notices())
  T.ok("in order: valid, and for this car", T.panel().text:find("until the end of 2027", 1, true) ~= nil and select(2, T.panel().text:gsub("Karin Sultan[^(]", "")) == 2, T.panel().text)
  T.shot("papers") T.mark() say("wave")
  T.ok("right: $132 as Senior officer, and they drive on", paid() == 132 and U.my.standing == 54 and U.stop == nil and T.called(DRIVE) == 1 and let[id(c)] and let[id(who)], "$" .. paid())
  pull("none") say("ticket") T.ok("a ticket for nothing: a mistake", paid() == 132 and U.my.standing == 49 and T.told("a mistake: their papers were in order"), T.notices())
  pull("expired") T.ok("run out: 2025", T.panel().text:find("until the end of 2025", 1, true) ~= nil, T.panel().text) say("ticket")
  T.ok("a ticket: $220", paid() == 352, "$" .. paid())
  pull("expired") say("warn") T.ok("a warning is right as well, for less", paid() == 352 + 99, "$" .. paid())
  pull("expired") say("wave") T.ok("waved on: a mistake", T.told("a mistake: their licence has run out"), T.notices())
  pull("warrant") T.ok("the paper alone shows no warrant", not T.panel().text:find("warrant", 1, true), T.panel().text)
  say("radio") T.wait(3100) T.ok("the radio knows it", T.told("There is a warrant") and T.panel().text:find("The radio: a warrant", 1, true) ~= nil and T.panel().options[1].why ~= nil, T.panel().text)
  local before = paid() T.mark() say("take") local s = call()
  T.ok("arrested: out of the car", s and s.suspect == who and s.state == "hands up" and T.called(LEAVE) == 1 and U.stop == nil, T.notices())
  T.wait(2600) T.ok("hands up", did[HANDS] and did[HANDS][1] == who, T.effects())
  arrest() T.ok("cuffed: $450 and a tenth more, as every arrest", call() == nil and paid() == before + 495 and T.called(CUFF) == 1, "$" .. paid() - before)
  U.halt() c, who = traffic(1, 15) W.cars = {c}
  pull("car") T.ok("papers for another car", T.panel().text:find("The papers are for: Buffalo", 1, true) ~= nil and T.panel().text:find("You see: Karin Sultan", 1, true) ~= nil, T.panel().text) say("wave")
  T.ok("not noticed: a mistake", T.told("the papers belong to another car"), T.notices())
  pull("none") T.answer(nil, "closed") T.wait(60) T.ok("no answer: they drive on", U.stop == nil)
  sits[id(me())] = mine put(me(), 0, 0) speed = 12 T.press("Stop the car ahead") U.stop.since = vh.ticks() - 21000 U.tick(vh.ticks())
  T.ok("they do not stop: let go", U.stop == nil and T.told("they do not stop"), T.notices())
end)

T.case("who may do what", function()
  town(1)
  sits[id(me())] = car() traffic(1, 15)
  T.press("Stop the car ahead") T.ok("as Officer: not yet", U.stop == nil and T.told("This needs the rank Senior officer"), T.notices())
  T.set("arrests", 10) T.emit("record", {open = 1}) T.wait(60) T.press("Stop the car ahead") T.ok("something open in your own record", U.stop == nil and T.told("record is not clean"), T.notices())
  T.emit("record", {open = 0}) T.wait(60) U.my.standing = 25 T.press("Stop the car ahead") T.ok("standing too low", U.stop == nil and T.told("standing is too low"), T.notices())
  U.my.standing = 50 T.press("Stop the car ahead") T.ok("all in order", U.stop ~= nil) U.stopOver("the test")
  luck(.7) W.name = nil T.press("Stop the car ahead") T.ok("a car without a name: no fault nobody could see", U.stop.fault == "none", U.stop.fault) U.stopOver("the test") W.name = "Karin Sultan (sultan)" T.press("Stop the car ahead") T.ok("with one it can be", U.stop.fault == "car", U.stop.fault) U.stopOver("the test") luck(0)
  T.set("arrests", 20) T.mark() T.press("Take over a case") local n, v = T.sent("case_open")
  T.ok("Corporal: a case for the mod Cases", n == 1 and v.id:find("duty-", 1, true) == 1 and #v.title > 3, v and v.id) T.press("Take over a case") T.ok("one a day", T.sent("case_open") == 1 and T.told("one case a day"), T.notices())
  sits = {} T.set("arrests", 30) local c = radio() off(20)
  T.ok("Sergeant without a dog: they run", c.state == "running" and T.sent("with_ask") >= 1, T.sent("with_ask"))
  T.emit("with", {from = "pet-dog", kind = "pet", n = 1}) off(20) T.ok("the dog needs a moment", c.state == "running") c.dogSince = vh.ticks() - 5000 off(20)
  T.ok("then it has them", c.state == "hands up" and T.told("your dog has them"), T.notices()) T.need("close")()
  T.press("Another unit takes this call") T.ok("only a Captain hands over", T.told("This needs the rank Captain"), T.notices())
  T.set("arrests", 50) c = radio() local after = vh.after T.fakeVh("after", function(ms, fn) return after(ms == 20000 and 50 or ms, fn) end) local pay = math.floor(math.floor(c.kind.pay / 3) * 1.5) T.press("Another unit takes this call") T.ok("handed over", call() == nil and T.told("another unit takes it"), T.notices())
  T.wait(200) T.ok("a third of the pay", paid() == pay, "$" .. paid() .. " of $" .. pay)
end)

T.case("the report and the verdict", function()
  town()
  T.toggle("A report after an arrest", true)
  local clock = T.need("S").minute
  local minutes = clock() T.need("S").minute = function() return minutes end T.later(function() T.need("S").minute = clock end)
  local function catch(answers)
    local c = radio() local pay = c.kind.pay arrest() T.wait(3700)
    for _, a in ipairs(answers) do if T.panel() then say(a) end end
    return pay
  end
  local function first() return T.panel() and T.panel().text end
  local pay = catch({}) T.ok("three questions after the arrest", first() == "What were they wanted for?" and #T.panel().options == 3, first())
  T.shot("report") say("a") T.ok("how", first() == "How did you get them?", first()) say("foot") T.ok("the weapon", first() == "Did they have a weapon?", first()) say("no")
  T.ok("it is in", #U.my.reports == 1 and U.my.reports[1].right == 3 and T.told("the report is in"), T.notices())
  local had = paid() minutes = minutes + 119 U.verdicts() T.ok("not before two hours", paid() == had and #U.my.reports == 1)
  minutes = minutes + 1 U.verdicts() T.ok("guilty: four tenths more", paid() == had + math.floor(pay * .4) and U.my.standing == 53 and T.told("Your report held"), "$" .. paid() - had)
  had = paid() pay = catch({"a", "car", "no"}) minutes = minutes + 121 U.verdicts() T.ok("one wrong: guilty, nothing more", paid() == had + pay and T.told("had a hole"), T.notices())
  had = paid() pay = catch({"b", "car", "yes"}) minutes = minutes + 121 U.verdicts() T.ok("all wrong: not guilty", paid() == had + pay and U.my.standing == 50 and T.told("not guilty"), T.notices())
  catch({"stop"}) T.ok("no report is a choice, too", #U.my.reports == 0 and T.told("no report. The arrest is paid all the same"), T.notices())
  U.my.reports[1] = {at = minutes + 9000, right = 3, pay = 100} U.verdicts() T.ok("an older save: it comes in two hours, not in days", U.my.reports[1].at == minutes + 120, U.my.reports[1].at - minutes)
end)

T.case("a shift from a station", function()
  town()
  T.ok("20 stations", #U.stations == 20 and U.stations[1].name ~= "", #U.stations)
  local s = U.stations[3] put(me(), s.x + 200, s.y, 5) T.mark() T.emit("job_ask", {}) T.wait(60)
  local n, o = T.sent("job_offer")
  T.ok("on the job board", n == 1 and o.from == "police-duty" and o.id == "shift" and o.place == s.name and o.pay == 600 and o.minutes == 15 and o.ok == true and o.rank == 1 and o.ranks == 6, o and o.place)
  T.emit("record", {open = 0, warrant = true}) T.emit("job_ask", {}) T.wait(60) T.ok("not with a warrant", select(2, T.sent("job_offer")).ok == false, select(2, T.sent("job_offer")).why)
  T.emit("record", {open = 0}) T.emit("job_take", {from = "police-duty", id = "shift"}) T.wait(60) T.ok("taken: the way there", select(2, T.sent("guide_to")).name == s.name and T.told("begin your shift at"), T.notices())
  U.tick(vh.ticks()) T.ok("200 m away: nothing to press", uses["Begin a shift"] == nil)
  put(me(), s.x + 10, s.y, 5) U.tick(vh.ticks()) use("Begin a shift")
  T.ok("it begins, and you are on duty", U.shift() ~= nil and T.get("onDuty") == true and T.row("On duty", "toggle").on == true and T.says("Shift") == "0 of 15 min, 0 well done, 0 mistakes", T.says("Shift"))
  U.judged(true, 0, "one") U.judged(true, 0, "two") U.judged(false, 0, "three")
  T.ok("what you do counts", T.says("Shift") == "0 of 15 min, 2 well done, 1 mistakes", T.says("Shift"))
  U.shift().since = vh.ticks() - 901000 U.tick(vh.ticks()) T.ok("fifteen minutes: over", T.told("your shift is over"), T.notices())
  T.mark() use("End your shift") local k, d = T.sent("job_over")
  T.ok("paid by the minute, and the board hears it", paid() == 600 and k == 1 and d.pay == 600 and d.stars == 3 and d.good == true and d.minutes == 15 and T.get("onDuty") == false and T.row("On duty", "toggle").on == false, "$" .. paid() .. ", " .. (d and d.stars or "no") .. " stars")
  T.toggle("Offer a shift at every station", false) U.tick(vh.ticks()) uses = {} U.tick(vh.ticks()) T.ok("switched off: only from the board", uses["Begin a shift"] == nil)
  U.begin() U.shift().since = vh.ticks() - 300000 T.mark() T.press("End the shift here") k, d = T.sent("job_over") T.ok("left after five minutes: paid for five, at most two stars", paid() == 800 and d.stars == 2 and d.good == false, "$" .. paid())
  T.press("Way to the nearest station") T.ok("the way to a station", T.sent("guide_to") == 1)
end)

T.case("the siren and a checkpoint, in testing", function()
  town(5)
  local ON, SOUND, MUTE = "VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", "VEHICLE::_0xBF8DB1700AE93DC1", "VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS"
  for _, t in ipairs({ON, SOUND, MUTE}) do T.fake(t, function(...) did[t] = {...} end) end
  local mine = car() sits[id(me())] = mine
  T.key("Siren on my car") T.ok("off at first", not U.sirenOn() and T.told("switched off on the page"), T.notices())
  T.toggle("The siren on my car", true) T.key("Siren on my car") U.tick(vh.ticks())
  T.ok("on: your car", U.sirenOn() and did[ON][1] == mine and did[ON][2] == true and did[SOUND][2] == true and did[MUTE][2] == false, T.effects())
  T.key("Siren on my car") T.ok("off again", not U.sirenOn() and did[ON][2] == false and did[SOUND][2] == false and did[MUTE][2] == true)
  T.key("Siren on my car") U.tick(vh.ticks()) sits = {} U.tick(vh.ticks()) T.ok("you get out: it stops", not U.sirenOn() and did[SOUND][2] == false)
  local objects = {}
  T.fakeVh("spawn_object", function(_, p) local e = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), p, 0) objects[#objects + 1] = e return e end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", true) T.fake("ENTITY::SET_ENTITY_HEADING", true)
  T.press("My checkpoint: build or take away") T.wait(100) T.ok("off at first, too", U.point() == nil and #objects == 0 and T.told("the checkpoint is switched off"), T.notices())
  T.toggle("A checkpoint of my own", true) T.press("My checkpoint: build or take away") T.till(3000, function() return U.point() and U.point().set end)
  local a, b = at[id(objects[1])], at[id(objects[4])]
  T.ok("four cones along the edge of the road", #objects == 4 and math.abs(math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) - 12) < .1 and T.told("the checkpoint stands"), T.notices())
  local c, who = traffic(5, 5) speed = 8 U.tick(vh.ticks())
  T.ok("the next car is stopped", U.stop and U.stop.car == c and U.stop.who == who and U.point().count == 1, T.notices())
  U.stopOver("the test") U.point().next = 0 U.tick(vh.ticks()) T.ok("nobody twice", U.stop == nil and U.point().count == 1)
  T.press("My checkpoint: build or take away") T.wait(100) T.ok("taken away: the game gets the cones", U.point() == nil and let[id(objects[1])] and let[id(objects[4])])
  T.press("My checkpoint: build or take away") T.till(3000, function() return U.point() and U.point().set end) put(me(), 90, 0) U.tick(vh.ticks()) T.ok("you leave: it goes", U.point() == nil)
end)

T.case("a load or the switch in the middle", function()
  town(2)
  calm("quarrel") U.begin() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: call and shift are gone", U.case == nil and U.shift() == nil)
  sits[id(me())] = car() local c, who = traffic(1, 15) T.press("Stop the car ahead") U.halt() T.ok("switched off: they drive on", U.stop == nil and let[id(c)] and let[id(who)] and T.called(DRIVE) == 1, T.effects())
end)

-- The handcuffs that are seen (cuffs.lua): alone, and measured in the game on a man, a woman and you.
load(vh.read_file("cuffs_test.lua"), "=cuffs_test.lua")()(T)
