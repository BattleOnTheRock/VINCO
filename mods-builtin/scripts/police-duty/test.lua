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
local function tick(ms) T.set("nextTick", 0) T.till(2000, function() return T.get("nextTick") > 0 end) T.wait(ms or 50) end      -- a slow frame: the mod has its turn first. One more frame after it (two until 2026-12-26: the whole test has 300 s)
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
  -- Whether a place is before your eyes was asked of the real camera. On 2026-12-27, 14:44, it looked towards the made-up places, none of them
  -- was free, and the suspect began two metres higher the old way: near enough for hands up, too far for the officer's cuffs.
  T.fakeVh("world_to_screen", function() end)
  put(me(), 0, 0)
  T.fakeVh("nearby_vehicles", function() return did.cars or {} end) T.fakeVh("nearby_people", function() return {} end) T.fake("MISC::IS_POSITION_OCCUPIED", function(p) return did.taken ~= nil and did.taken(p) end)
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
  T.toggle("Bring down somebody who runs", false) T.toggle("Spike strips in a car chase", false) T.toggle("The speed radar", false) T.toggle("Traffic stops in steps", false) T.toggle("Calls that turn out differently", false) T.toggle("Questions in cuffs", false) T.toggle("Orders to your backup", false) T.toggle("Right in front of you", false) T.toggle("Orders from a distance", false)
  T.slide("Calm calls", 0) T.toggle("Calls with a witness", false) T.toggle("Who got away stays on a list", false) T.toggle("The radio may break off a chase", false) T.toggle("An inquiry after a shot", false) T.toggle("A shift with a beginning and an end", false) T.toggle("Choose the charges", false) T.toggle("Calls with two sides", false) T.toggle("A report after an arrest", false) T.toggle("Offer a shift at every station", false) T.toggle("Search whoever you arrest", false) T.toggle("The desk inside the station", false)      -- the hunt alone; the cases at the end switch them on
end
local function radio() put(me(), 0, 0) aim = nil T.press("Call me now") return call() end
local function off(m) local s = at[id(call().suspect)] put(me(), s.x + m, s.y, s.z) tick() end     -- you stand so many metres from them
local function paid() return T.purse() - 1000 end
local function arrest() off(2) call().covered = vh.ticks() - 2000 off(2) end
local function car() return vh.spawn_vehicle(vh.find_model("sultan"), {x = 0, y = 0, z = 5}, 0) end

-- The questions come as windows (window.lua). The cases below are about what the answers do and press them on the panel, as on an older
-- menu; windowCase is for the window itself.
local windowCase = T.case
local function panelCase(name, fn) windowCase(name, function() T.fakeVh("screen_open", function() return false end) fn() end) end
panelCase("an arrest from the radio to the cuffs", function()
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

panelCase("no patrol car for the arrested", function()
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
  local again = T.need("arrest").has(s)
  T.ok("without backup they stay in their cuffs, and the car is asked again", again and T.says("Last arrest"):find("asked again", 1, true) ~= nil and T.called(WANDER) == 0 and T.told("no car gets through to them"), T.says("Last arrest"))
  T.need("list", "=arrest")[1].since = vh.ticks() - 21000 T.mark() T.wait(600) T.ok("after twenty seconds", T.sent("suspect_ready") == 1, T.says("Last arrest"))
  T.need("list", "=arrest")[1].again = 3 T.emit("suspect_state", {who = id(s), state = "refused", text = "no road near you"}) T.wait(600)
  T.ok("three times: they stand there until you go", T.says("Last arrest") == "stands there in cuffs: no road near you" and T.called(WANDER) == 0 and T.told("nobody can fetch them"), T.says("Last arrest"))
  put(me(), at[id(s)].x + 60, at[id(s)].y) seen = false T.wait(900) T.ok("out of sight: let go", let[id(s)] == true, T.effects()) seen = true
  s = caught() dead[id(s)] = true T.wait(600) T.ok("they die: handed back", let[id(s)] and not T.need("arrest").has(s), T.says("Last arrest"))
  s = caught() T.need("arrest").stop() T.ok("switched off: handed back, the car called off", let[id(s)] and (T.sent("suspect_drop")) == 1, T.effects())
  s = caught() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: handed back", let[id(s)] and not T.need("arrest").has(s), T.says("Last arrest"))
end)

panelCase("what an arrest is worth", function()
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
  do local bank = vh.bank() worth(0) T.ok("a full wallet: an arrest goes into the account", vh.bank() > bank, vh.bank() - bank) bank = vh.bank() T.need("U").reward(100, "Well done") T.ok("a decision, too", vh.bank() > bank, vh.bank() - bank) end
  T.fakeVh("bank_add", function() return false, "the bank does not answer" end)
  local earned = T.need("earned")
  worth(0) T.ok("neither takes it: it says so and counts no money", T.told("not paid - the bank does not answer") and T.need("earned") == earned, T.notices())
end)

panelCase("armed suspects", function()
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
  local c = radio() T.mark() T.ok("while a call runs Gun permits hears of it", T.till(4000, function() return T.sent("guns_free") > 0 end))
  T.ok("0 %: nobody is armed", not c.kind.armed and armed[id(c.suspect)] == nil, c.kind.text)
  dead[id(c.suspect)] = true T.mark() tick()
  T.ok("an unarmed one who dies pays nothing", call() == nil and paid() == 0 and T.told("no pay for an unarmed one"), T.notices())
end)

panelCase("how a call ends without an arrest", function()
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

panelCase("backup", function()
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

panelCase("your backup makes the arrest", function()
  stage()
  local c = radio() T.press("Send backup (two officers)") local o = T.need("officers")[1]
  local s = at[id(c.suspect)] put(me(), s.x + 80, s.y) put(o, s.x + 2, s.y, s.z) T.mark() tick()
  T.ok("an officer beside them: hands up, wherever you are", c.state == "hands up", c.state)
  c.covered = vh.ticks() - 3000 tick() T.ok("they cuff them, and you are paid", call() == nil and T.called(CUFF) == 1 and paid() > 0 and T.told("your backup has them"), T.notices())
  c = radio() cuffed[id(c.suspect)] = true T.mark() tick() T.ok("the game's own officer was quicker: it counts as well", call() == nil and T.told("suspect arrested"), T.notices())
end)
panelCase("a wounded suspect, and stars for the fight", function()
  stage(100)
  local asked = T.need("medics") T.ok("Hospital can be asked", type(asked) == "function")
  T.fakeVh("better", {running = function(what) return what == "hospital" end, level = function() end})
  local hp = {} T.fake("ENTITY::GET_ENTITY_HEALTH", function(e) return hp[id(e)] or 200 end) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200) T.fake("TASK::TASK_STAND_STILL", nil)
  local c = radio() local s = c.suspect
  local cleared = 0 T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() cleared, stars = cleared + 1, 0 end)
  T.set("forceAt", -1e9) T.mark() stars = 2 tick() T.wait(60) T.ok("armed: Police Supremacy hears of it, and the stars go", T.sent("duty_force") == 1 and select(2, T.sent("duty_force")).ped == id(s) and cleared == 1, cleared)
  T.set("cleared", {1, 2, 3, 4}) for i = 1, 4 do T.need("cleared")[i] = vh.ticks() end stars = 2 tick() T.ok("four times in twenty seconds at the most", cleared == 1, cleared) stars = 0
  hp[id(s)] = 60 T.mark() T.need("handOver")(s, {}) T.wait(60)
  local n, v = T.sent("hospital_ask") T.ok("under half: an ambulance before the patrol car", n == 1 and v.who == "person" and v.ped == id(s) and v.hurt == 70 and T.sent("suspect_ready") == 0, n)
  do local k, a = T.sent("first_aid_ask") T.ok("and you may give them first aid meanwhile", k == 1 and a.who == id(s), k) end
  T.emit("hospital_state", {id = v and v.id, state = "coming"}) T.wait(60) T.ok("you hear it", T.told("they stay under arrest") and not let[id(s)], T.notices())
  T.emit("hospital_state", {id = v and v.id, state = "care"}) T.wait(60) T.ok("the medics have them", let[id(s)] == true and T.sent("suspect_ready") == 0)
  let = {} T.mark() T.need("handOver")(s, {}) T.wait(60) v = select(2, T.sent("hospital_ask")) T.emit("hospital_state", {id = v and v.id, state = "none"}) T.wait(60)
  T.ok("nobody can come: the patrol car, as before", T.sent("suspect_ready") == 1 and not let[id(s)])
  local after = vh.after T.fakeVh("after", function(ms, fn) return after(ms >= 200000 and 600 or ms, fn) end)     -- four minutes are 0.6 s here: a wait of 20 ms is a whole picture in the game
  T.need("arrest").stop("again") let = {} T.mark() T.need("handOver")(s, {}) T.wait(60) v = select(2, T.sent("hospital_ask"))
  T.emit("hospital_state", {id = v and v.id, state = "coming"}) T.wait(20) T.ok("an ambulance says it comes", T.told("they stay under arrest") and T.sent("suspect_ready") == 0, T.notices())
  T.wait(900) T.ok("and is never heard of again: the patrol car after all", T.sent("suspect_ready") == 1 and not let[id(s)], T.sent("suspect_ready"))
end)
panelCase("on duty the others hear that you work", function()
  stage() local told = T.need("told") local function look() told.look(vh.ticks()) T.wait(20) return T.sent("job_on") end      -- what a timer does once a second
  look() T.mark()
  T.toggle("On duty", true) local n, v = look()
  T.ok("on duty: said once", n == 1 and v.on == true and v.from == "police-duty" and v.id == "duty", n)
  T.mark() look() T.ok("and not every second", look() == 0, T.sent("job_on"))
  told.at = vh.ticks() - 1201000 n, v = look() T.ok("again after twenty minutes: the others forget a job after an hour", n == 1 and v.on == true, n)
  T.mark() T.emit("player_spawned", {}) T.wait(20) n, v = look() T.ok("and after a load, when they have forgotten all of them", n == 1 and v.on == true, n)
  T.mark() T.emit("custody", {on = true, place = "x"}) T.wait(20) n, v = look() T.ok("a cell: off duty, and they hear it", n == 1 and v.on == false, n)
  T.emit("custody", {on = false}) T.toggle("On duty", true) look() T.mark() T.toggle("On duty", false) n, v = look() T.ok("off duty by the row: the same", n == 1 and v.on == false, n)
  T.emit("job_on", {from = "city-jobs", id = "shift", on = true}) T.wait(20) T.mark() T.toggle("On duty", true)
  T.ok("a job of another mod runs: no duty beside it, and it says why", T.get("onDuty") == false and T.row("On duty", "toggle").on == false and T.told("first finish the job you are doing"), T.notices())
  T.mark() T.need("U").begin() T.ok("nor a shift", T.need("U").shift() == nil and T.told("first finish the job you are doing"), T.notices())
  T.emit("job_on", {from = "city-jobs", id = "shift", on = false}) T.wait(20) T.toggle("On duty", true) T.ok("that job is over: on duty", T.get("onDuty") == true, T.notices()) T.toggle("On duty", false) look()
  T.emit("body", {on = true, drunk = 60}) T.wait(20) T.mark() T.toggle("On duty", true)
  T.ok("drunk (Needs says so): no duty, and it says why", T.get("onDuty") == false and T.row("On duty", "toggle").on == false and T.told("you have been drinking"), T.notices())
  T.mark() T.need("U").begin() T.ok("nor a shift", T.need("U").shift() == nil and T.told("you have been drinking"), T.notices())
  T.emit("body", {on = true, drunk = 10}) T.wait(20) T.toggle("On duty", true) T.ok("a glass is no reason", T.get("onDuty") == true, T.notices()) T.toggle("On duty", false)
  T.emit("body", {on = true}) T.wait(20) T.toggle("On duty", true) T.ok("drinking is switched off in Needs: nobody asks", T.get("onDuty") == true, T.notices()) T.toggle("On duty", false) look()
end)

panelCase("on duty", function()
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

panelCase("where they are", function()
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

panelCase("a car chase", function()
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
  aim = nil                                                       -- before they get out: the mod goes on by itself, and would call "hands up" at once
  for _ = 1, 8 do if T.called(LEAVE) == 0 then off(10) end end
  T.ok("boxed in: they have to get out", T.called(HALT) >= 1 and T.called(LEAVE) >= 1 and not sits[id(s)], T.effects())
  if c.state ~= "running" then off(10) end
  T.ok("and run", c.state == "running" and T.called(FLEE) == 1 and T.told("out of the car and run") and marks == 1, T.notices())
  sits = {} local chases = T.need("chases")
  arrest()
  T.ok("the arrest pays and counts as a chase", call() == nil and paid() == c.kind.pay and T.need("chases") == chases + 1 and let[id(theirs)], T.notices())
end)

panelCase("how a chase goes on", function()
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

panelCase("no room for the car, a mission, a load, a cell", function()
  stage(0, 100) local mine, other = car(), car() sits[id(me())] = mine luck(0) local mission T.fakeVh("mission", function() return mission == true end)
  put(other, 90, 0) did.cars = {other} local c = radio() local p = at[id(c.car)] T.ok("a car stands on that lane: a little further along it", c.chase and math.abs(p.y) < .1 and math.abs(p.x - 90) >= 6 and math.abs(p.x - 90) <= 41, string.format("%.0f, %.0f", p.x, p.y)) T.need("close")()
  local F = T.need("F") local was = F.near F.near = function() return nil, nil, nil, "no free place" end T.later(function() F.near = was end) did.spawn_vehicle = nil
  c = radio() T.ok("every road is full: a suspect on foot, no car", c ~= nil and not c.chase and did.spawn_vehicle == nil, T.says("Call")) F.near = was did.cars = nil
  mission = true T.mark() tick() T.ok("a mission: another unit takes it", call() == nil and T.told("something else to do"), T.notices()) mission = nil
  radio() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: no old call", call() == nil and marks == 0, T.says("Call"))
  T.need("H").duty(true) radio() T.mark() T.emit("custody", "x") T.emit("custody", {on = false}) T.wait(50) T.ok("out of a cell: nothing", call() ~= nil, "") T.emit("custody", {on = true, place = "prison"}) T.wait(100) T.ok("into one: off duty, no call", call() == nil and T.need("onDuty") == false and T.told("off duty"), T.notices())
end)

panelCase("a real suspect", function()
  local delete, here, spawn = vh.delete, vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.spawn_ped
  T.fakeVh("release", function(e) return delete(e) end)       -- taken away at once
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 1.5, y = 7.0, z = 0.0})      -- in front of you, so that the picture shows them
  T.fakeVh("spawn_ped", function(m, _, h) return spawn(m, {x = ahead.x, y = ahead.y, z = here.z + 1}, h) end)
  T.later(function() if call() then T.need("close")() end end)
  T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", true) T.fake("PED::IS_PED_ON_FOOT", false)   -- held at gunpoint, never cuffed
  T.slide("Armed suspects", 0) T.slide("Car chases", 0) T.toggle("Calls with a witness", false)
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

-- Nobody can fetch them (City services does not answer here): in cuffs they stay where they are until you go; asking again would not help.
panelCase("cuffed for real, and nobody comes", function()
  local n, delete, A = vh.native, vh.delete, T.need("arrest")
  T.fakeVh("release", function(e) return delete(e) end)
  local ahead = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 1.0, y = 4.5, z = 0.0})
  local key = vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00")
  local who = key and vh.spawn_ped(key, {x = ahead.x, y = ahead.y, z = n("ENTITY::GET_ENTITY_COORDS", me(), true).z + 1}, 0)
  if not who then return T.skip("cuffed for real", "nobody could be put there") end
  T.later(function() A.stop() if n("ENTITY::DOES_ENTITY_EXIST", who) then delete(who) end end)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, true) T.wait(900)
  n("TASK::CUFF_PED", who)
  if not T.till(6000, function() return n("TASK::IS_PED_CUFFED", who) == true end) then return T.skip("cuffed for real", "the cuffs did not go on") end
  local from, most, began = n("ENTITY::GET_ENTITY_COORDS", who, true), 0, vh.ticks()
  T.ok("taken over", A.take(who, {mine = true}) == true, A.text())
  T.till(20000, function()
    if not n("ENTITY::DOES_ENTITY_EXIST", who) then return true end
    most = math.max(most, T.need("dist")(from, n("ENTITY::GET_ENTITY_COORDS", who, true))) return false
  end)
  T.game("they stand there in cuffs, twenty seconds long", most < 1.5 and n("TASK::IS_PED_CUFFED", who) == true, string.format("moved %.1f m in %.0f s, %s", most, (vh.ticks() - began) / 1000, tostring(A.state(who))))
  local st = A.state(who)
  T.game("nobody answers: they stay until you go; a car that was refused is asked again", st == "again" or st == "foot" and A.text():find("stands there in cuffs", 1, true) ~= nil, tostring(st) .. ", " .. tostring(A.text()))
  T.shot("cuffed-and-waiting")
end)

-- ---------------------------------------------------------------- calm calls, traffic stops, the report, shifts and ranks (duty.lua)
local U, uses, W
local function run(fn) local d vh.after(0, function() fn() d = true end) T.till(8000, function() return d end) end
local after, wait = vh.after, vh.wait                         -- the real ones
local function town(rank)                                     -- as stage(), with luck 0, nobody looking, and roads, cars and drivers that the test names
  stage()
  U, uses, W = T.need("U"), {}, {cars = {}, driver = {}, heading = 0}
  local my, was = U.my, {}
  for k, v in pairs(my) do was[k] = v end
  T.later(function() U.halt() T.need("S").clear("the test is over") for k in pairs(my) do my[k] = nil end for k, v in pairs(was) do my[k] = v end U.save() end)
  my.standing, my.reports, my.calm, my.caseDay = 50, {}, 0, nil
  T.set("arrests", ((rank or 1) - 1) * 10)
  T.emit("may", {id = "police-duty.badge", ok = true})
  T.fakeVh("after", function(ms, fn) return after(ms >= 1500 and ms <= 6000 and ms // 8 or ms, fn) end)      -- the moments between two calls: an eighth as long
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
local function use(text) if not uses[text] then error("no key \"" .. text .. "\" is offered", 2) end uses[text]() T.wait(50) end
local function say(answer) T.answer(answer) T.wait(50) end      -- one frame, as with a key above (two until 2026-12-26: the whole test has 300 s)
local function traffic(x, y)                                  -- a car with a driver at this place; you sit in yours at 0, 0 and look north
  local c, who = car(), vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = y, z = 5}, 0)
  put(c, x, y) sits[id(who)] = c W.driver[id(c)] = who W.cars[#W.cars + 1] = c
  return c, who
end

panelCase("a quarrel: hear both, then decide", function()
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
  T.wait(350) T.ok("they go their way", T.called(WANDER) == 2 and marks == 0, T.effects())
  calm("quarrel") use("Person 1") say("ok") use("Person 2") say("ok") use("Person 1") T.mark() say("2")
  T.ok("the wrong one: nothing, standing down", paid() == 250 and U.my.standing == 49 and T.told("that was the wrong one"), "standing " .. U.my.standing)
  T.wait(350) calm("quarrel") use("Person 1") say("ok") use("Person 2") say("ok") use("Person 1") say("both")
  T.ok("both go home: $120 and no word about it", paid() == 370 and U.my.standing == 49, "$" .. paid())
end)

panelCase("the other calm calls", function()
  town()
  calm("thief") use("Talk") say("shop") T.ok("the shop is asked first", T.told("never seen before"), T.notices())
  use("Talk") say("take") T.ok("soup and an arrest: too hard", U.my.standing == 45 and paid() == 0, "standing " .. U.my.standing)
  T.wait(350) calm("thief") use("Talk") say("shop") use("Talk") say("warn") T.ok("a warning: right, $220", paid() == 220 and U.my.standing == 49, "$" .. paid())
  T.wait(350) calm("thief") local of, q = U.case.of, U.case.people[1] local right = of.right of.right = "take" do local p = at[id(q.ped)] put(me(), p.x + 2, p.y) end use("Talk") say("shop") use("Talk") T.mark() say("take") T.wait(100)
  T.ok("take them in, and it is right: a real arrest", call() ~= nil and call().suspect == q.ped and call().state == "hands up" and T.told("the shop agrees"), T.notices())
  T.ok("they stay ours while the arrest runs", let[id(q.ped)] == nil and q.over == true, tostring(let[id(q.ped)]))
  of.right = right T.press("Give up this call") put(me(), 0, 0) T.purse(1220) U.my.standing = 49
  T.wait(350) calm("missing") T.ok("the marker is only near them", T.told("Seen last around the marker"), T.notices())
  use("Talk") say("call") T.ok("found: $300", paid() == 520, "$" .. paid())
  T.wait(350) calm("help") use("Talk") T.mark() say("ambulance")
  local n, v = T.sent("service_ask") T.ok("an ambulance is asked for, and it was right", n == 1 and v.kind == "ambulance" and v.at ~= nil and paid() == 760, "$" .. paid())
  T.wait(350) calm("help") use("Talk") say("home") T.ok("sent home with a numb arm: wrong", paid() == 760 and T.told("did not help them"), T.notices())
  T.wait(350) local c = car() put(c, 30, 0) W.cars = {c}
  calm("parked") T.ok("a car that stands there, nobody made it", U.case and #U.case.people == 0 and U.case.kind.id == "parked", U.case and U.case.kind.id)
  use("Look at the car") say("ticket") T.wait(750) T.ok("a ticket: $150", paid() == 910 and U.case == nil, "$" .. paid())
  T.fakeVh("better", {running = function(id) return id == "city-services" end, level = function() end})
  calm("parked") use("Look at the car") T.mark() say("tow") n, v = T.sent("service_ask") T.ok("towed: City services is asked, $100", n == 1 and v.kind == "tow" and paid() == 1010, "$" .. paid())
  do T.fake("CLOCK::GET_CLOCK_MINUTES", 7) local service, ids = T.need("service", "=duty"), {}      -- two orders in one minute of the game
    for i = 1, 2 do T.mark() service("tow", {x = 0, y = 0, z = 5}, "A car on the wrong spot") T.wait(20) ids[i] = select(2, T.sent("service_ask")).id end
    T.ok("a second one in the same minute is another order", ids[1] ~= nil and ids[1] ~= ids[2], tostring(ids[1]) .. ", " .. tostring(ids[2])) T.real("CLOCK::GET_CLOCK_MINUTES") end
  T.wait(350) calm("missing") put(me(), 400, 0) U.tick(vh.ticks()) T.ok("you walk away: the call goes to others", U.case == nil and T.told("goes to another unit"), T.notices())
  put(me(), 0, 0) T.wait(350) calm("missing") W.mission = true U.tick(vh.ticks()) T.ok("a mission: it is over", U.case == nil)
  T.wait(350) T.ok("and none comes in one", calm("missing") == nil) W.mission = false
  T.emit("stage_people", {from = "test", n = 3}) T.ok("three people of others: none is placed", calm("missing") == nil, T.notices())
  T.emit("stage_people", {from = "test", n = 0})
  T.toggle("On duty", true) T.slide("Calm calls", 100) T.mark() T.set("nextCall", 1) tick() T.till(3000, function() return U.case and U.case.mark end)
  T.ok("on duty the radio brings them as well", U.case ~= nil and call() == nil and T.told("Dispatch:"), T.notices())
  T.press("Give up this call") T.ok("handed back", U.case == nil and T.told("handed back"), T.notices())
end)

panelCase("your dog finds the missing person", function()
  town()
  local begun, over, after = 0, 0, vh.after                  -- the two seconds for an answer: a quarter of a second would be over before it can come
  T.fakeVh("after", function(ms, fn)
    if ms ~= 2000 then return after(ms, fn) end
    begun = begun + 1 return after(6000, function() fn() over = over + 1 end)
  end)
  local function waited() T.till(5000, function() return over == begun end) end
  T.emit("with", {from = "pet", kind = "pet", n = 0}) T.wait(60)
  calm("missing") U.tick(vh.ticks()) T.ok("without a dog nothing changes", uses["Let your dog search"] == nil and T.sent("with_ask") >= 1, T.sent("with_ask"))
  T.emit("with", {from = "pet", kind = "pet", n = 1}) T.wait(60) U.tick(vh.ticks())
  T.ok("with one it may search", uses["Let your dog search"] ~= nil) T.mark() use("Let your dog search")
  local n, v = T.sent("dog_trail") local p = at[id(U.case.people[1].ped)]
  T.ok("the trail leads to them, not to the marker", n == 1 and v.from == "police-duty" and v.x == p.x and v.y == p.y, n)
  T.emit("with", {from = "pet", kind = "pet", n = 1}) waited() T.ok("no answer yet: it is on its way", begun == 1 and over == 1 and not T.told("no dog with you"), T.notices())
  T.emit("dog_trail_done", {from = "somebody", ok = true}) T.wait(60) T.ok("the trail of another mod is none of ours", not T.told("has found them"))
  T.emit("dog_trail_done", {from = "police-duty", ok = true}) T.wait(60) T.ok("there", T.told("your dog has found them") and U.case ~= nil, T.notices())
  use("Talk") say("call") T.ok("the call goes on as always", paid() == 300, "$" .. paid())
  local function again() waited() calm("missing") U.tick(vh.ticks()) T.mark() use("Let your dog search") end
  again() T.emit("dog_trail_done", {from = "police-duty", ok = false}) T.wait(60) T.ok("it says no at once", T.told("does not search now") and U.case ~= nil, T.notices()) U.over("the test")
  again() waited() T.ok("the mod Pet was switched off: no answer, no dog", T.told("there is no dog with you"), T.notices())
  T.emit("with", {from = "pet", kind = "pet", n = 0}) T.wait(60)
end)

panelCase("a traffic stop with every kind of papers", function()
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
  local _, kept = T.sent("duty_memory") T.ok("and they keep it in mind: not fair", kept and kept.how == "ticket" and kept.fair == false and type(kept.key) == "string" and type(kept.name) == "string")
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

panelCase("casework: the stopped car is sent to a better place", function()
  town(2) local frozen, TO = {}, "TASK::TASK_VEHICLE_DRIVE_TO_COORD"
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) frozen[id(e)] = on end)
  T.fake("ENTITY::GET_ENTITY_HEADING", function() return 0.0 end) T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return math.abs(p.x) < 5 end)
  T.fakeVh("road_near", function(p) return {x = 0, y = p.y, z = 5}, 0 end)
  T.fakeVh("adopt", function() return true end)
  local mine, c, who = car(), nil, nil
  local function pull(fault)
    W.cars = {} if U.stop then U.stopOver("the test") end if call() then T.need("H").close("off") end
    sits[id(me())] = mine put(me(), 0, 0) speed = 12 c, who = traffic(1, 15) T.mark() T.press("Stop the car ahead")
    U.stop.fault, U.stop.papers = fault or "none", nil U.tick(vh.ticks()) speed = 0 U.tick(vh.ticks()) U.tick(vh.ticks())
    return U.stop
  end
  local s = pull() T.ok("it stands: the key offers another place", s.state == "stopped" and frozen[id(c)] == true and uses["Send them to another place"] ~= nil)
  use("Send them to another place") say("find") T.wait(60)
  T.ok("off the road, ahead, and it drives", s.state == "moving" and s.move.at.x > 5 and s.move.at.y > 30 and frozen[id(c)] == false and T.called(TO) == 1 and T.told("Follow them"), T.notices())
  speed = 6 put(c, s.move.at.x, s.move.at.y - 3) U.tick(vh.ticks()) T.ok("there: it is stopped again", s.move == nil and s.goalMark == nil and s.state == "stopping" and T.told("they stand better now"), T.notices())
  speed = 0 U.tick(vh.ticks()) T.ok("and fixed as before", s.state == "stopped" and frozen[id(c)] == true)
  s = pull() U.move.go(s, "find") use("They shall stop here") T.ok("stop here: at any time", s.move == nil and (s.state == "stopping" or s.state == "stopped") and T.told("they stop there"), T.notices())
  s = pull() U.move.go(s, "find") s.move.since, s.move.still = vh.ticks() - 46000, vh.ticks() speed = 5 U.tick(vh.ticks()) T.ok("too long: it stops where it is", s.move == nil and T.told("do not find it"), T.notices())
  s = pull() U.move.go(s, "find") s.move.still = vh.ticks() - 10000 U.tick(vh.ticks()) T.ok("it does not drive: the stop goes on", s.move == nil and s.state ~= "moving" and U.stop == s and T.told("do not get there"), T.notices())
  s = pull() U.move.go(s, "find") put(me(), 0, 200) U.tick(vh.ticks()) T.ok("200 m while it drives is not too far", U.stop == s) put(me(), 900, 0) U.tick(vh.ticks()) T.ok("900 m is", U.stop == nil and s.goalMark == nil, T.notices())
  s = pull() U.move.go(s, "find") W.mission = true U.tick(vh.ticks()) W.mission = nil T.ok("a mission: all of it is given back", U.stop == nil and s.move == nil and s.goalMark == nil)
  s = pull("warrant") s.runs = true U.move.go(s, "find") s.move.since = vh.ticks() - 5000 T.mark() U.tick(vh.ticks())
  T.ok("something to hide: away, and it is a car chase", U.stop == nil and call() and call().suspect == who and call().state == "driving" and T.told("they drive away"), T.notices())
  T.need("H").close("off") T.wait(60)
  pull() T.fakeVh("road_near", function() end) T.mark() T.ok("no road ahead: it is said, and they stay", U.move.go(U.stop, "find") == false and T.told("no better place") and U.stop.state == "stopped" and frozen[id(U.stop.car)] == true, T.notices())
  local A = T.need("A", "=move") c = U.stop.car
  T.fakeVh("road_near", function(p) if p.x > 10 then return {x = p.x, y = 45, z = 5}, 90 end return {x = 0, y = p.y, z = 5}, 0 end)      -- a side street to the east, at y = 45
  T.fake("PATHFIND::IS_POINT_ON_ROAD", function(p) return math.abs(p.x) < 5 or math.abs(p.y - 45) < 4 end)
  local at = A.find(c) T.ok("never on the crossing, and off the road", at and math.abs(at.x) >= 5 and math.abs(at.y - 45) >= 4, at and string.format("%.0f, %.0f", at.x, at.y))
  T.fakeVh("road_near", function(p) return {x = -4, y = p.y, z = 5}, 180 end) T.ok("the lanes the other way are no place", A.find(c) == nil, select(2, A.find(c)))
  U.stopOver("the test")
end)

panelCase("the car and the driver of a traffic stop are held, and given back", function()
  town(5) for _, t in ipairs({"ENTITY::FREEZE_ENTITY_POSITION"}) do T.fake(t, true) end
  local mine, ours, no = car(), {}, {}
  -- As the menu answers it: a car with a driver whom a mod holds already counts as one of the story, so the car has to be asked for first.
  T.fakeVh("adopt", function(e)
    if no[id(e)] then return false, no[id(e)] end
    if W.driver[id(e)] and ours[id(W.driver[id(e)])] then return false, "story" end
    ours[id(e)] = true return true
  end)
  T.fakeVh("release", function(e) let[id(e)] = true if not ours[id(e)] then return false, "not yours" end ours[id(e)] = nil return true end)
  local c, who
  local function pull(fault)
    W.cars = {} no = {} sits[id(me())] = mine put(me(), 0, 0) speed = 12 c, who = traffic(1, 15) T.mark() T.press("Stop the car ahead")
    if fault and U.stop then U.stop.fault = fault speed = 0 U.tick(vh.ticks()) U.tick(vh.ticks()) sits[id(me())] = nil put(me(), 2.5, 15) U.tick(vh.ticks()) T.wait(60) end
  end
  for _, e in ipairs({{"waved on", "none", function() say("wave") end}, {"no answer", "none", function() T.answer(nil, "closed") T.wait(60) end}, {"too far", nil, function() put(me(), 900, 0) U.tick(vh.ticks()) end},
    {"they do not stop", nil, function() U.stop.since = vh.ticks() - 21000 U.tick(vh.ticks()) end}, {"the driver is dead", nil, function() dead[id(who)] = true U.tick(vh.ticks()) end}, {"the car is gone", nil, function() gone[id(c)] = true U.tick(vh.ticks()) end},
    {"the driver is gone", nil, function() gone[id(who)] = true U.tick(vh.ticks()) end}, {"a mission", nil, function() W.mission = true U.tick(vh.ticks()) W.mission = nil end}, {"switched off, or a load", nil, function() U.halt() end}}) do
    pull(e[2]) T.ok("held, the game clears neither away: " .. e[1], U.stop ~= nil and ours[id(c)] and ours[id(who)], T.notices())
    e[3]() T.ok("given back: " .. e[1], U.stop == nil and not ours[id(c)] and not ours[id(who)], tostring(ours[id(c)]) .. ", " .. tostring(ours[id(who)]))
  end
  pull("warrant") say("take") T.ok("arrested: the car is the game's again, the driver not yet", call() ~= nil and call().suspect == who and not ours[id(c)] and ours[id(who)] == true, T.notices())
  T.need("H").close("off") T.wait(60) T.ok("and the driver when the call is over", not ours[id(who)], tostring(ours[id(who)]))
  for _, x in ipairs({{"car", "story", "the story needs them"}, {"driver", "story", "the story needs them"}, {"car", "mission", "something else to do"}, {"driver", "taken", "something else to do"}, {"driver", "gone", "they are gone"}, {"car", "full", "nobody more can be held now"}}) do
    W.cars = {} sits[id(me())] = mine put(me(), 0, 0) speed = 12 c, who = traffic(1, 15) no = {[id(x[1] == "car" and c or who)] = x[2]} T.mark() T.press("Stop the car ahead")
    T.ok("the menu does not give us the " .. x[1] .. " (" .. x[2] .. "): no stop, nothing is done to them, and it says why", U.stop == nil and T.called(HALT) == 0 and T.called("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS") == 0 and not ours[id(c)] and not ours[id(who)] and T.told(x[3]), T.notices())
  end
  T.mark() U.flash({car = c, who = who}) T.ok("at your checkpoint it is not said: the next one comes", U.stop == nil and T.notices() == "", T.notices())
end)

panelCase("who may do what", function()
  town(1)
  sits[id(me())] = car() traffic(1, 15)
  T.press("Stop the car ahead") T.ok("as Officer: not yet", U.stop == nil and T.told("This needs the rank Senior officer"), T.notices())
  T.set("arrests", 10) local function badge(ok, why, help) T.mark() T.emit("may", {id = "police-duty.badge", ok = ok, why = why, help = help}) T.wait(60) end
  T.mark() T.emit("register_changed", {id = "x"}) T.till(3000, function() return T.sent("may_ask") > 0 end) local _, q = T.sent("may_ask") T.ok("the register is asked, and wants no open matter", q and q.id == "police-duty.badge" and q.need.clean == true, tostring(q and q.id))
  badge(false, "Something is open in your record", "Settle it first: Documents, Register") T.press("Stop the car ahead") T.ok("something open in your own record: why, and what helps", U.stop == nil and T.told("Something is open in your record") and T.told("Settle it first"), T.notices())
  badge(false, "Convicted: robbery. 12 days to go") U.begin() T.ok("convicted: no shift, with the reason", U.shift() == nil and T.told("Convicted: robbery. 12 days to go"), T.notices())
  T.set("answerAt", vh.ticks() - 46000, "=duty") T.ok("nobody answers any more: allowed", U.unclean() == nil, tostring(U.unclean()))
  badge(true) U.my.standing = 25 T.press("Stop the car ahead") T.ok("standing too low", U.stop == nil and T.told("standing is too low"), T.notices())
  U.my.standing = 50 T.press("Stop the car ahead") T.ok("all in order", U.stop ~= nil) U.stopOver("the test")
  luck(.7) W.name = nil T.press("Stop the car ahead") T.ok("a car without a name: no fault nobody could see", U.stop.fault == "none", U.stop.fault) U.stopOver("the test") T.set("kept", {}, "=check") W.name = "Karin Sultan (sultan)" T.press("Stop the car ahead") T.ok("with one it can be", U.stop.fault == "car", U.stop.fault) U.stopOver("the test") luck(0)
  T.set("arrests", 20) T.mark() T.press("Take over a case") local n, v = T.sent("case_open")
  T.ok("Corporal: a case for the mod Cases", n == 1 and v.id:find("duty-", 1, true) == 1 and #v.title > 3, v and v.id) T.press("Take over a case") T.ok("one a day", T.sent("case_open") == 1 and T.told("one case a day"), T.notices())
  sits = {} T.set("arrests", 30) local c = radio() off(20)
  T.ok("Sergeant without a dog: they run", c.state == "running" and T.sent("with_ask") >= 1, T.sent("with_ask"))
  T.emit("with", {from = "pet-dog", kind = "pet", n = 1}) off(20) T.ok("the dog needs a moment", c.state == "running") c.dogSince = vh.ticks() - 5000 off(20)
  T.ok("then it has them", c.state == "hands up" and T.told("your dog has them"), T.notices()) T.need("close")()
  T.press("Another unit takes this call") T.ok("only a Captain hands over", T.told("This needs the rank Captain"), T.notices())
  T.set("arrests", 50) c = radio() local after = vh.after T.fakeVh("after", function(ms, fn) return after(ms == 20000 and 50 or ms, fn) end) local pay = math.floor(math.floor(c.kind.pay / 3) * 1.5) T.press("Another unit takes this call") T.ok("handed over", call() == nil and T.told("another unit takes it"), T.notices())
  T.wait(200) T.ok("a third of the pay", paid() == pay, "$" .. paid() .. " of $" .. pay)
  c = radio() T.purse(1000) T.mark() T.press("Another unit takes this call") T.wait(200)
  T.ok("the next one at once: they are busy, and nothing is paid", call() == c and paid() == 0 and T.told("the other units are busy"), T.notices()) T.need("close")()
  T.set("handAt", -1e9, "=duty") radio() T.purse(1000) T.mark() T.press("Another unit takes this call") T.emit("player_spawned", {}) T.wait(200)
  T.ok("a load in between: that pay belongs to another game and does not come", paid() == 0 and not T.told("the other unit has them"), "$" .. paid())
  for _, w in ipairs({{"load", false}, {"switch", false}, {"death", true}}) do
    T.set("handAt", -1e9, "=duty") T.set("onDuty", true) c = radio() pay = math.floor(math.floor(c.kind.pay / 3) * 1.5) T.purse(1000) T.mark() T.press("Another unit takes this call") T.emit("player_spawned", {why = w[1]}) T.wait(200)
    T.ok("why = " .. w[1] .. (w[2] and ": it is the same game, the pay comes" or ": it does not come"), paid() == (w[2] and pay or 0), "$" .. paid() .. " of $" .. pay)
  end
end)

local function key(text) for _, i in ipairs((T.screen(T.screen(), ""))) do if i.text == text and i.on then i.on() T.wait(50) return true end end end
local function row(page, text) for _, i in ipairs(page) do if i.text == text then return i end end return {} end
windowCase("the duty desk, the papers and the report as windows", function()
  town(2)
  T.press("The duty desk") local open = T.screen() local page, words = T.screen("desk", "") T.shot("duty desk")
  T.ok("four tabs, how you stand, and calls to begin with", open ~= nil and #page.groups == 4 and row(page, "Standing").value == U.my.standing / 100 and row(page, "Call me now").on ~= nil and row(page, "Send backup (two officers)").on == nil, words)
  page, words = T.screen("desk", "shift") T.ok("no shift: it says so, and none can be ended", row(page, "End the shift here").why ~= nil and words:find("No shift runs", 1, true) ~= nil, words)
  local list = T.need("H").book.my.list T.need("H").book.my.list = {} page = T.screen("desk", "cases") T.ok("an empty book says so", page.empty ~= nil and #page == 0)
  T.need("H").book.my.list = {{day = 1, hour = 3, what = "a traffic stop", how = "mistake", sum = 0}, {day = 1, hour = 4, what = "a pickpocket", how = "arrest", sum = 450}} page = T.screen("desk", "cases") T.shot("duty book")
  T.ok("the latest first, and a mistake stands out", page[1].right == "$450" and page[2].tone == "bad", page[1].text) T.need("H").book.my.list = list
  T.ok("who got away has a page", T.screen("desk", "wanted") ~= nil)
  T.set("onDuty", true) key("Call me now") T.till(1000, function() return call() ~= nil end) T.ok("the window goes, the call comes", T.screen() == nil and call() ~= nil)
  page, words = T.screen("desk", "") T.ok("now it is about that call", row(page, "Give up this call").on ~= nil and row(page, "Call me now").on == nil and row(page, "Suspect").right ~= nil, words)
  T.press("Give up this call") U.halt()
  local mine = car() sits[id(me())] = mine local c = traffic(1, 15) speed = 12 T.press("Stop the car ahead") U.stop.fault, U.stop.papers = "warrant", nil U.tick(vh.ticks()) speed = 0 U.tick(vh.ticks()) sits[id(me())] = nil put(me(), 2.5, 15) U.tick(vh.ticks()) T.wait(60)
  page, words = T.screen(T.screen(), "") T.shot("papers window")
  T.ok("the papers line by line, and no word about the warrant", page ~= nil and row(page, "You see").right ~= nil and row(page, "The radio said").right == "not asked" and row(page, "You see").tone == nil, words)
  key("Ask the radio") T.till(3500, function() return T.screen() ~= nil end) page, words = T.screen(T.screen(), "") T.ok("the radio's answer stands there", row(page, "The radio said").right == "a warrant", words)
  U.stopOver("the test") T.till(1000, function() return T.screen() == nil end) T.ok("the stop is over: the window goes", T.screen() == nil)
  T.set("onDuty", false) T.toggle("A report after an arrest", true) U.report({what = "a pickpocket", pay = 100}) T.till(4000, function() return T.screen() ~= nil end) page, words = T.screen(T.screen(), "") T.shot("report window") T.ok("the report: which question it is", page ~= nil and page.paper == true and row(page, "Question 1 of 3").value ~= nil, words)
  key("No report") T.ok("left out", T.screen() == nil)
  local f = T.need("H").desk.facts({since = vh.ticks(), arrests = 0, good = 2, bad = 1}, 15, 0) T.ok("the end of a shift: well done and mistakes", f[5][2] == "2" and f[6].tone == "warn")
end)
panelCase("the report and the verdict", function()
  town()
  T.toggle("A report after an arrest", true)
  local clock = T.need("S").minute
  local minutes = clock() T.need("S").minute = function() return minutes end T.later(function() T.need("S").minute = clock end)
  local function catch(answers)
    local c = radio() local pay = c.kind.pay arrest() T.wait(560)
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

panelCase("a shift from a station", function()
  town()
  T.ok("20 stations", #U.stations == 20 and U.stations[1].name ~= "", #U.stations)
  local s = U.stations[3] put(me(), s.x + 200, s.y, 5) T.mark() T.emit("job_ask", {}) T.wait(60)
  local n, o = T.sent("job_offer")
  T.ok("on the job board", n == 1 and o.from == "police-duty" and o.id == "shift" and o.place == s.name and o.pay == 600 and o.minutes == 15 and o.ok == true and o.rank == 1 and o.ranks == 6, o and o.place)
  T.emit("may", {id = "police-duty.badge", ok = false, why = "The police are looking for you", help = "Pay what you owe"}) T.emit("job_ask", {}) T.wait(60) T.ok("not with a warrant", select(2, T.sent("job_offer")).ok == false, select(2, T.sent("job_offer")).why)
  T.mark() T.emit("may", {id = "police-duty.badge", ok = false, why = "Convicted: a brawl. 3 days to go"}) T.emit("job_ask", {}) T.wait(60) o = select(2, T.sent("job_offer")) T.ok("nor with a conviction, and the board says how long", o.ok == false and o.why == "Convicted: a brawl. 3 days to go", o.why)
  U.begin() T.ok("no shift", U.shift() == nil and T.told("Convicted: a brawl. 3 days to go. No shift for you"), T.notices())
  T.emit("may", {id = "police-duty.badge", ok = false, why = "You are on probation: 4 days to go"}) T.wait(60) U.begin() T.ok("nor on probation", U.shift() == nil and T.told("ou are on probation: 4 days to go. No shift for you"), T.notices())
  T.emit("may", {id = "police-duty.badge", ok = true}) T.emit("job_take", {from = "police-duty", id = "shift"}) T.wait(60) T.ok("taken: the way there", select(2, T.sent("guide_to")).name == s.name and T.told("begin your shift at"), T.notices())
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

-- The rooms of the police station of Hamlet, as inside.lua measured them. The officer is a real one; where they stand is the test's word.
panelCase("a shift from the desk inside the station", function()
  local R, SHUT, FALLS, SHOOT, HOLD, dark, pinned, frozen
  local function room(p) return p and p.z > 14 and p.z < 17 and math.abs(p.x + 2651.6) < 3 and math.abs(p.y + 3536.7) < 3 end
  local s
  local function world()
    if R then U.halt() T.need("S").clear("again", "now") stars, uses = 0, {} T.mark() else town() R = U.room end
    T.toggle("The desk inside the station", true) T.toggle("Offer a shift at every station", true)
    R.stop() R.settled() R.failed, SHUT, FALLS, SHOOT, HOLD, dark, pinned, frozen = nil, nil, nil, nil, nil, 0, nil, false
    for _, x in ipairs(U.stations) do if x.name:find("Hamlet", 1, true) then s = x end end
    put(me(), s.x + 6, s.y + 5, 9)
    T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) put(e, p.x, p.y, p.z) if HOLD and e == me() and room(p) then stars = 2 end end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if e == me() then frozen = on end end)
    T.fake("ENTITY::SET_ENTITY_HEADING", nil) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
    T.fake("PED::IS_PED_SHOOTING", function() return SHOOT == true end) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false) T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false)
    T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() stars = HOLD == "always" and 2 or 0 end)
    T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 7) T.fake("INTERIOR::IS_INTERIOR_READY", true)
    T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", function() pinned = true end) T.fake("INTERIOR::UNPIN_INTERIOR", function() pinned = false end)
    T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function(e) if e == me() then return not SHUT and room(at[id(e)]) and 7 or 0 end return not FALLS and room(at[id(e)]) and 7 or 0 end)
    T.fakeVh("dim", function(v) dark = v end) T.fakeVh("wait", function(ms) return wait((ms or 0) // 9) end)
    U.tick(vh.ticks())
  end
  local function asked(what) return T.till(5000, function() return R.here() ~= nil and T.panel() ~= nil and T.panel().text:find(what, 1, true) ~= nil end) end
  local function out() return T.till(6000, function() return R.here() == nil and dark == 0 and frozen == false end) and math.abs(at[id(me())].x - s.x - 6) < 1 and pinned ~= true end
  world() use("Begin a shift")
  T.ok("Hamlet: you go in, and an officer has the list", asked("You are on the list") and room(at[id(me())]) and dark == 0 and frozen == false, T.panel() and T.panel().text)
  T.ok("no call reaches you in there", radio() == nil and T.told("not in the station"), T.notices()) put(me(), -2651.5, -3536.2, 15.8) T.shot("desk")
  say("go") T.ok("outside again, and the shift runs", out() and T.till(1000, function() return U.shift() ~= nil end) and T.get("onDuty") == true, T.notices())
  U.judged(true, 0, "one") U.tick(vh.ticks()) use("End your shift")
  T.ok("the end at the desk as well", asked("0 arrests, 1 calls well done, 0 mistakes"), T.panel() and T.panel().text)
  say("no") T.ok("you stay on: nothing is lost", out() and U.shift() ~= nil and T.told("you stay on your shift"), T.notices())
  U.tick(vh.ticks()) use("End your shift") asked("Back again") say("go") T.ok("over", out() and T.till(1000, function() return U.shift() == nil end), T.notices())
  for _, e in ipairs({{"the door stays shut", function() SHUT = true end}, {"the officer does not hold", function() FALLS = true end}}) do
    world() e[2]() use("Begin a shift") T.ok(e[1] .. ": the shift begins outside", T.till(9000, function() return U.shift() ~= nil end) and out(), T.notices())
  end
  world() HOLD = "once" use("Begin a shift") T.ok("stars that came with the move go", asked("on the list") and stars == 0, stars)
  HOLD = "always" stars = 2 T.ok("the game insists: out, and the shift begins outside", T.till(6000, function() return R.here() == nil end) and out() and T.till(1000, function() return U.shift() ~= nil end), tostring(R.failed)) stars = 0
  world() use("Begin a shift") asked("on the list") SHOOT = true T.wait(400) SHOOT = nil stars = 3
  T.ok("stars you earned are not touched", out() and stars == 3 and U.shift() == nil, stars) stars = 0
  world() use("Begin a shift") asked("on the list") T.toggle("The desk inside the station", false) T.ok("switched off inside: out", out(), T.notices())
  world() T.toggle("A duty car for the shift", false) T.toggle("A shift with a beginning and an end", true) use("Begin a shift") asked("on the list") say("go") T.ok("the word on the district is said in there", asked("lose a bag a day"), T.panel() and T.panel().text) say("ok")
  T.ok("and then the shift runs, and nobody says it twice", out() and T.till(1000, function() return U.shift() ~= nil end) and T.panel() == nil and T.need("H").arc.on(), T.notices()) T.need("H").arc.told({what = {text = "a car thief on foot"}}, "arrest")
  U.tick(vh.ticks()) use("End your shift") asked("Back again") say("go") T.ok("what became of them, too", asked("a car thief on foot: sits in a cell"), T.panel() and T.panel().text) say("ok") T.ok("and over", out() and T.till(1000, function() return U.shift() == nil end), T.notices())
end)

-- The same desk, but you walk in by a real door of the station (2026-12-30): which doors there are, and who stands where, is the test's word.
panelCase("a shift from the desk, in by the door", function()
  town()
  local R, dark, moved, shutDoors, orders, sees = U.room, 0, 0, {}, {}, true
  T.toggle("The desk inside the station", true) T.toggle("Offer a shift at every station", true) T.toggle("A duty car for the shift", false)
  R.stop() R.settled() R.failed, R.later = nil, nil
  local w, s = R.WAYS.evidence, nil
  for _, x in ipairs(U.stations) do if x.name:find("Hamlet", 1, true) then s = x end end
  local function behind(p) return (p.x - w.at.x) * w.dir.x + (p.y - w.at.y) * w.dir.y end
  local function room(p) return p and math.abs(p.x - w.at.x) < 6 and behind(p) > 0 and behind(p) < 8 and p.z < 12 end
  local function step(along) put(me(), w.at.x + w.dir.x * along, w.at.y + w.dir.y * along, w.at.z + 1) end
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) if e == me() then moved = moved + 1 end put(e, p.x, p.y, p.z) end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", nil) T.fake("ENTITY::SET_ENTITY_HEADING", nil) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
  T.fake("PED::IS_PED_SHOOTING", false) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false) T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false) T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() stars = 0 end)
  T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 7) T.fake("INTERIOR::IS_INTERIOR_READY", true) T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", nil) T.fake("INTERIOR::UNPIN_INTERIOR", nil)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function(e) return room(at[id(e)]) and 7 or 0 end)
  T.fakeVh("dim", function(v) dark = math.max(dark, v) end) T.fakeVh("wait", function(ms) return wait((ms or 0) // 9) end) T.fakeVh("ray", function() return not sees and {far = 0.5} or nil end)
  T.fakeVh("doors_near", function(x, y) return {{id = 11, x = x, y = y, far = 0.5, locked = shutDoors[11] ~= false, lockable = true, fixed = false}, {id = 12, x = x, y = y, far = 2.1, locked = shutDoors[12] ~= false, lockable = true, fixed = false}} end)
  T.fakeVh("door_lock", function(d, on) shutDoors[d] = on orders[#orders + 1] = d .. tostring(on) return true end)
  local function start() dark, moved, orders = 0, 0, {} T.mark() step(-4) U.tick(vh.ticks()) use("Begin a shift") return T.till(5000, function() return T.told("barred door") end) end
  T.ok("the doors are opened, and you are told where", start() and shutDoors[11] == false and shutDoors[12] == false, T.notices())
  T.wait(500) T.ok("nobody asks as long as you stand outside", T.panel() == nil and U.shift() == nil)
  step(2.2) T.ok("inside, before the officer: they ask", T.till(5000, function() return T.panel() ~= nil and T.panel().text:find("on the list", 1, true) ~= nil end), T.notices())
  T.ok("nothing went dark, nobody was set down", dark == 0 and moved == 0, dark .. ", " .. moved)
  stars = 2 T.till(3000, function() return stars == 0 end) T.ok("stars for standing there go again", stars == 0 and R.here() ~= nil)
  say("go") T.ok("the shift runs, and you are still in there", T.till(3000, function() return U.shift() ~= nil end) and R.here() == nil and moved == 0, T.notices())
  T.ok("the doors stay open until you are out", shutDoors[11] == false and R.why() == "you are still in there", tostring(R.why()))
  step(-2) T.ok("outside: locked again", T.till(3000, function() return shutDoors[11] == true and shutDoors[12] == true end) and R.why() ~= "you are still in there", table.concat(orders, " "))
  U.finish() T.wait(300)
  start() step(-90) T.ok("you walk away: no shift, and locked", T.till(5000, function() return R.here() == nil end) and U.shift() == nil and shutDoors[11] == true and T.told("no shift then"), T.notices())
  sees = false step(-4) dark = 0 U.tick(vh.ticks()) use("Begin a shift")
  T.ok("no place for an officer: the way of before, in the dark, and locked", T.till(8000, function() return dark == 1 end) and shutDoors[11] == true, table.concat(orders, " "))
  T.till(4000, function() return R.here() == nil end) sees = true if U.shift() then U.finish() end R.failed = nil T.wait(200)
  start() step(2.2) T.till(5000, function() return T.panel() ~= nil end) U.halt() R.stop()
  T.ok("switched off in there: outside, and locked", R.here() == nil and behind(at[id(me())]) < -1 and shutDoors[11] == true, behind(at[id(me())]))
end)

panelCase("a station without rooms borrows those of Hamlet", function()
  town()
  local R, held, fixed, dark, pinned = U.room, {}, nil, 0, nil
  T.toggle("The desk inside the station", true) T.toggle("Offer a shift at every station", true) T.toggle("A duty car for the shift", false)
  R.stop() R.settled() R.failed, R.later = nil, nil
  local function room(p) return p and p.z > 14 and p.z < 17 and math.abs(p.x + 2651.6) < 3 and math.abs(p.y + 3536.7) < 3 end
  local far for _, x in ipairs(U.stations) do if math.abs(x.x + 2650) + math.abs(x.y + 3530) > 2000 then far = far or x end end
  local home = {x = far.x + 6, y = far.y + 5, z = 9} put(me(), home.x, home.y, home.z)
  local mine = car() put(mine, home.x + 10, home.y, 9) speed = 0
  T.fake("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return mine end) T.fakeVh("adopt", function(e) held[id(e)] = true return true end)
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) put(e, p.x, p.y, p.z) end) T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if e == mine then fixed = on end end)
  T.fake("ENTITY::SET_ENTITY_HEADING", nil) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true) T.fake("STREAMING::REQUEST_COLLISION_AT_COORD", nil) T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", false)
  T.fake("PED::IS_PED_SHOOTING", false) T.fake("PED::IS_PED_IN_MELEE_COMBAT", false) T.fake("PLAYER::IS_PLAYER_FREE_AIMING", false) T.fake("INTERIOR::GET_INTERIOR_AT_COORDS", 7) T.fake("INTERIOR::IS_INTERIOR_READY", true)
  T.fake("INTERIOR::PIN_INTERIOR_IN_MEMORY", function() pinned = true end) T.fake("INTERIOR::UNPIN_INTERIOR", function() pinned = false end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", function(e) return room(at[id(e)]) and 7 or 0 end)
  T.fakeVh("dim", function(v) dark = v end) T.fakeVh("wait", function(ms) return wait((ms or 0) // 9) end)
  local function inside() return T.till(6000, function() return R.here() ~= nil and T.panel() ~= nil and T.panel().text:find("on the list", 1, true) ~= nil end) end
  local function near(p) local q = at[id(me())] return math.abs(q.x - p.x) < 1 and math.abs(q.y - p.y) < 1 end
  local function kept() return vh.store.get("station_of_police-duty") end
  U.tick(vh.ticks()) use("Begin a shift")
  T.ok(far.name .. ": the desk in Hamlet's rooms", inside() and room(at[id(me())]) and dark == 0, tostring(R.failed))
  T.ok("your car is held meanwhile, and the way back is kept", held[id(mine)] and fixed == true and kept() and math.abs(kept().x - home.x) < 1, tostring(fixed))
  say("go") T.ok("out again at your own station, on a shift", T.till(6000, function() return R.here() == nil and U.shift() ~= nil end) and near(home) and dark == 0 and pinned == false)
  T.ok("the car is given back, nothing is kept", fixed == false and let[id(mine)] and not kept())
  U.finish() R.settled() U.tick(vh.ticks()) T.wait(100) U.tick(vh.ticks()) use("Begin a shift") inside() U.halt() R.stop()
  T.ok("switched off in there: at once outside the station of Hamlet, whose ground is loaded", R.here() == nil and near({x = -2654.6, y = -3530.5}) and fixed == false and not kept(), at[id(me())].x)
  vh.store.set("station_of_police-duty", {x = home.x, y = home.y, z = 8, h = 0}) put(me(), -2651.5, -3536.2, 15.8) T.emit("player_spawned", {})
  T.ok("a save from in there leads out at your own station", T.till(9000, function() return near(home) end) and not kept(), at[id(me())].x)
  vh.store.set("station_of_police-duty", {x = home.x, y = home.y, z = 8, h = 0}) put(me(), 500, 500, 5) T.emit("player_spawned", {}) T.till(6000, function() return not kept() end)
  T.ok("a save from elsewhere: nobody is moved", near({x = 500, y = 500}) and not kept())
end)

-- ---------------------------------------------------------------- 0.12.0: a prisoner in your own car (bring.lua), the uniform and the duty car (kit.lua)
local ENTER, WALK, FOLLOW2 = "TASK::TASK_ENTER_VEHICLE", "TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", "TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY"
local function own()                                          -- a town, your car ten metres off, and nobody searches or reports; -> bring.lua, your car
  town()
  T.toggle("Take prisoners in yourself", true) T.toggle("The desk inside the station", false)
  local B, mine, most = T.need("T"), car(), {4}
  B.over("again", "cut")
  put(mine, 10, 0) speed = 0 did.own = mine
  T.fake("PLAYER::GET_PLAYERS_LAST_VEHICLE", function() return mine end) T.fake("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", function() return most[1] end) T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true)
  T.fake("PED::IS_PED_ON_ANY_BIKE", function() return did.bike == true end) T.fake("ENTITY::GET_ENTITY_HEALTH", 200) T.fake("ENTITY::GET_ENTITY_MAX_HEALTH", 200)
  for _, t in ipairs({ENTER, WALK, FOLLOW2, "TASK::TASK_STAND_STILL"}) do T.fake(t, function(...) did[t] = {...} end) end
  T.fake("PED::_WARP_PED_OUT_OF_VEHICLE", function(p) sits[id(p)] = nil end)
  T.later(function() B.over("the test is over", "cut") end)
  return B, mine, most
end
local function look2() T.need("tick", "=bring")(vh.ticks()) T.wait(60) end
local caughtAt
local function caught()                                       -- a suspect in cuffs beside your car, and the patrol car is asked. With luck 0 they give up, with .9 nobody offers money
  luck(0) local s = radio().suspect arrest() luck(.9)
  if not T.need("arrest").has(s) then error("the suspect was not arrested", 2) end
  caughtAt = at[id(s)] put(did.own, caughtAt.x + 6, caughtAt.y, caughtAt.z) put(me(), caughtAt.x - 1, caughtAt.y, caughtAt.z) uses = {} look2() return s
end
panelCase("a prisoner in your own car", function()
  local B, mine = own()
  local s = caught()
  T.ok("the patrol car is asked, and a key is beside them", T.sent("suspect_ready") > 0 and uses["Take them in yourself"] ~= nil and T.need("arrest").has(s), T.says("Last arrest"))
  T.purse(1000) T.mark() use("Take them in yourself")
  local to = U.nearest(at[id(s)])
  T.ok("the car is called off, and they walk to the back seat", T.sent("suspect_drop") == 1 and not T.need("arrest").has(s) and not let[id(s)] and did[ENTER][1] == s and did[ENTER][2] == mine and did[ENTER][4] == 2, T.effects())
  T.ok("the way to the station", select(2, T.sent("guide_to")).name == to.name and T.told("Take them to " .. to.name) and T.says("Call"):find("gets into your car", 1, true) ~= nil, T.notices())
  T.press("Call me now") T.ok("no call meanwhile", call() == nil and T.told("bring your prisoner to the station first"), T.notices())
  sits[id(s)], sits[id(me())] = mine, mine speed = 15 look2() look2()
  T.ok("on the way, with the distance", (T.task("prisoner") or ""):find("On the way to " .. to.name, 1, true) ~= nil and T.panel() == nil, tostring(T.task("prisoner"))) T.shot("prisoner")
  for _, e in ipairs({mine, s, me()}) do put(e, to.x + 20, to.y) end look2() T.ok("driving past does not count", uses["Hand over the prisoner"] == nil)
  speed = 0 look2() T.mark() use("Hand over the prisoner") T.till(3000, function() return not B.busy() or look2() end)
  T.ok("an officer comes and walks in with them", did[WALK] and did[FOLLOW2] and did[FOLLOW2][1] == s and did[FOLLOW2][2] == did[WALK][1] and sits[id(s)] == nil and let[id(s)], T.effects())
  T.ok("paid by the distance, and it counts", not B.busy() and paid() >= 100 and paid() <= 400 and U.my.standing == 54 and T.told("the prisoner is in the station") and T.task("prisoner") == nil, "$" .. paid() .. ", " .. U.my.standing)
end)
T.case("casework: a prisoner and the door of the car", function()
  local B, mine, most = own()
  local OPEN, SHUT, MARK, FULL, BROKEN = "VEHICLE::SET_VEHICLE_DOOR_OPEN", "VEHICLE::SET_VEHICLE_DOOR_SHUT", "PED::SET_PED_CONFIG_FLAG", "VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN", "VEHICLE::_IS_VEHICLE_DOOR_BROKEN"
  local doors, broken = {}, false
  T.fake(OPEN, function(c, d) doors[#doors + 1] = "open " .. d end) T.fake(SHUT, function(c, d) doors[#doors + 1] = "shut " .. d end)
  T.fake(MARK, function(p, mark, on) doors[#doors + 1] = "mark " .. mark .. " " .. tostring(on) end) T.fake(FULL, true) T.fake(BROKEN, function() return broken end)
  local function now(want) local is = table.concat(doors, ", ") doors = {} return is == want, is end
  local s = caught() use("Take them in yourself") put(s, caughtAt.x - 4, caughtAt.y) look2() T.ok("still ten metres off: nothing yet", now(""))
  put(s, caughtAt.x + 3, caughtAt.y) look2() T.ok("near: the door of their seat is opened from outside", now("mark 546 true, open 3")) look2() T.ok("once", now(""))
  sits[id(s)] = mine look2() T.ok("they sit: not yet", now("")) T.wait(800) look2() T.ok("a moment later it is shut for them", now("shut 3"))
  sits[id(s)] = nil look2() look2() T.ok("out again: opened anew", now("open 3")) B.over("again", "cut") T.ok("whatever ends it shuts the door and takes the mark back", now("shut 3, mark 546 false"))
  most[1] = 1 s = caught() use("Take them in yourself") put(s, caughtAt.x + 3, caughtAt.y) look2() T.ok("two seats: the door beside you", now("mark 546 true, open 1")) B.over("again", "cut") now() most[1] = 4
  s = caught() use("Take them in yourself") put(s, caughtAt.x + 3, caughtAt.y) look2() now() gone[id(mine)] = true look2() T.ok("the car is gone in the middle: over, the mark is taken back, no call for a car that is not there", not B.busy() and now("mark 546 false")) gone = {} T.need("arrest").stop()
  broken = true s = caught() use("Take them in yourself") put(s, caughtAt.x + 3, caughtAt.y) look2() T.ok("a door that is torn off: the way it always was", did[ENTER][1] == s and now("")) B.over("again", "cut")
end)
T.case("casework: a suspect in the patrol car, until it has left", function()
  own() local R, there = T.need("ride"), {}
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true) T.fake("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return nil end)
  local function taken()                                       -- the car has them and stands beside you
    R.stop() T.need("arrest").stop() local s = caught() local c = car() put(c, 5, 5) there.car = c
    T.emit("suspect_state", {who = id(s), state = "here"}) T.wait(60) sits[id(s)], cuffed[id(s)] = c, true put(s, 5, 5)
    T.emit("suspect_state", {who = id(s), state = "taken"}) T.wait(100) return s, c
  end
  local s, c = taken() T.ok("the car has them: still ours", R.count() == 1 and not let[id(s)])
  put(c, 70, 5) T.wait(400) T.ok("it has left with them: let go of, in it, in cuffs", R.count() == 0 and let[id(s)] and sits[id(s)] == c and cuffed[id(s)] == true)
  s, c = taken() sits[id(s)] = nil put(s, 7, 5) T.wait(900) T.ok("they get out: put back once", sits[id(s)] == c and R.count() == 1 and not let[id(s)])
  T.wait(400) sits[id(s)] = nil put(s, 7, 5) T.wait(2400) T.ok("out a second time: free, without cuffs", R.count() == 0 and let[id(s)] and not cuffed[id(s)] and sits[id(s)] == nil)
  s, c = taken() sits[id(s)] = nil put(s, 40, 5) T.wait(900) T.ok("far from it already: not pulled back", R.count() == 0 and let[id(s)] and sits[id(s)] == nil)
  s, c = taken() gone[id(c)] = true sits[id(s)] = nil T.wait(400) T.ok("the car is lost: let go", R.count() == 0 and let[id(s)] and not cuffed[id(s)])
  s, c = taken() gone[id(s)] = true T.wait(400) T.ok("they are gone: no call to them, forgotten", R.count() == 0 and not let[id(s)])
  s, c = taken() put(me(), 300, 0) T.wait(400) T.ok("far from you: left to the car", R.count() == 0 and let[id(s)]) put(me(), 0, 0)
  s, c = taken() T.need("list", "=ride")[1].since = vh.ticks() - 91000 T.wait(400) T.ok("a time limit", R.count() == 0 and let[id(s)])
  s, c = taken() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: given back", R.count() == 0 and let[id(s)] and T.get("timer", "=ride") == nil)
end)
T.case("casework: somebody who cannot leave their posture is not chosen", function()
  stage() local S, arrest = T.need("S"), T.need("arrest")
  local uses_, active = true, false
  T.fake("PED::IS_PED_USING_ANY_SCENARIO", function() return uses_ end) T.fake("TASK::IS_PED_ACTIVE_IN_SCENARIO", function() return active end)
  T.fake("ENTITY::IS_ENTITY_A_MISSION_ENTITY", false) T.fake("PED::IS_PED_FLEEING", false) T.fake("PED::IS_PED_IN_COMBAT", false)
  for _, t in ipairs({"TASK::TASK_TURN_PED_TO_FACE_ENTITY", "TASK::CLEAR_PED_TASKS", "TASK::TASK_STAND_STILL"}) do T.fake(t, nil) end
  T.fakeVh("adopt", function() return true end) T.fakeVh("story_person", function() return false end)
  local logs = {} T.fakeVh("log", function(text) logs[#logs + 1] = tostring(text) end)
  local function body(x) local p = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = x, y = 3, z = 5}, 0) return p end
  local p = body(3) T.ok("in a posture and not active in it: no time", S.borrow(p) == false) T.wait(1200)
  T.ok("the second look says the same, and the log has it", S.borrow(p) == false and table.concat(logs, "|"):find("cannot leave their posture: left alone", 1, true) ~= nil, table.concat(logs, "|"))
  T.ok("nor are they arrested", arrest.take(p, {}) == true and arrest.has(p)) T.wait(5000) T.ok("seen for four seconds: let go", not arrest.has(p), arrest.text()) T.ok("the next one who asks hears no at once", arrest.take(p, {}) == false)
  cuffed[id(p)] = true T.ok("in cuffs already: never refused", arrest.take(p, {}) == true) arrest.stop() cuffed = {}
  local q = body(6) T.ok("one of ours is not asked", arrest.take(q, {mine = true}) == true) T.wait(5000) T.ok("and kept", arrest.has(q)) arrest.stop()
  p = body(9) S.borrow(p) active = true T.wait(1200) T.ok("only the beginning of a posture: a second later they have time", S.borrow(p) == true and table.concat(logs, "|"):find("only between two postures", 1, true) ~= nil)
  T.mark() S.give(p) local once = T.called(WANDER) T.wait(1000) T.ok("out of a posture the order to walk on is given twice", once == 1 and T.called(WANDER) == 2, T.called(WANDER))
  p, active = body(12), false arrest.take(p, {}) T.wait(1500) uses_ = false T.wait(4000) T.ok("they got out of it in time: the arrest goes on", arrest.has(p)) arrest.stop()
end)
T.case("casework: a tow truck by radio, and the car of somebody arrested", function()
  stage() local U, H = T.need("U"), T.need("H") local onDuty = H.onDuty T.later(function() H.onDuty = onDuty end)
  local after = vh.after T.fakeVh("after", function(ms, fn) return after(ms >= 10000 and ms // 100 or ms >= 1500 and ms // 10 or ms, fn) end)
  H.onDuty = function() return false end T.mark() U.orderTow() T.wait(60) T.ok("off duty: no order", T.sent("service_ask") == 0 and T.told("only on duty"), T.notices())
  H.onDuty = function() return true end T.mark() U.orderTow() local times, v = T.sent("service_ask") T.ok("the road round you is to be cleared", times == 1 and v.kind == "tow" and v.clear == true and v.at ~= nil)
  T.wait(300) T.ok("nobody answers: it says so", T.told("nobody answers"), T.notices())
  T.mark() U.orderTow() times, v = T.sent("service_ask") T.emit("service_state", {id = v.id, state = "coming"}) T.wait(300) T.ok("one comes", T.told("a tow truck is on its way") and not T.told("nobody answers"), T.notices())
  T.mark() U.orderTow() times, v = T.sent("service_ask") T.emit("service_state", {id = v.id, state = "none", text = "nothing blocks the road"}) T.wait(300) T.ok("or why not", T.told("nothing blocks the road"), T.notices())
  local car = vh.spawn_vehicle(vh.find_model("sultan"), {x = 5, y = 5, z = 5}, 0.0) if not car then return end
  local free = true T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", function() return free end)
  T.mark() U.towAway(car) T.wait(300) times, v = T.sent("service_ask") T.ok("the car they left behind goes to the pound", times == 1 and v.car == id(car) and v.to == "pound" and v.police == true, tostring(times))
  T.mark() free = false U.towAway(car) T.wait(300) T.ok("not with somebody at the wheel", T.sent("service_ask") == 0)
  T.mark() free = true U.towAway(car) put(car, 60, 5) T.wait(300) T.ok("nor when it was driven away", T.sent("service_ask") == 0)
end)
panelCase("a prisoner: every other end", function()
  if not T.rehearsal then return T.skip("a prisoner: every other end", "checked without the game") end      -- a dozen arrests: minutes in the game, where every suspect takes half a second
  local B, mine, most = own()
  local function aboard() let = {} local s = caught() use("Take them in yourself") sits[id(s)] = mine look2() return s end
  local s = caught() put(mine, caughtAt.x + 90, caughtAt.y) look2() T.ok("your car is far away: no key", T.panel() == nil) put(mine, caughtAt.x + 6, caughtAt.y) did.bike = true look2() T.ok("nor with a motorcycle", T.panel() == nil) did.bike = nil most[1] = 0 look2() T.ok("nor without a seat", T.panel() == nil)
  most[1] = 1 uses = {} look2() use("Take them in yourself") T.ok("two seats: beside you", did[ENTER][4] == 0) B.over("again", "cut") most[1] = 4 T.need("arrest").stop()
  s = caught() T.emit("suspect_state", {who = id(s), state = "here"}) T.wait(60) look2() T.ok("the officer has them already: too late", T.panel() == nil) T.need("arrest").stop()
  s = caught() use("Take them in yourself") T.need("run", "=bring").since = vh.ticks() - 14100 look2() T.ok("no way in found: they are put there", sits[id(s)] == mine and did[SEAT][3] == 2) sits[id(s)] = nil
  B.over("again", "cut") s = aboard() T.mark() T.press("Give up this call") T.ok("given back: the patrol car is asked again", not B.busy() and T.need("arrest").has(s) and T.told("fetches your prisoner"), T.notices()) T.need("arrest").stop()
  s = aboard() local away = T.need("escaped") put(me(), caughtAt.x + 200, caughtAt.y) look2() T.ok("you leave them: they run", not B.busy() and did[FLEE][1] == s and let[id(s)] and T.told("they ran") and T.need("escaped") == away + 1, T.notices())
  s = aboard() local was = U.my.standing dead[id(s)] = true look2() T.ok("they die in your car: that counts against you", not B.busy() and U.my.standing == was - 5, U.my.standing) dead = {}
  s = aboard() T.need("run", "=bring").start = vh.ticks() - 901000 look2() T.ok("a quarter of an hour: a patrol car", not B.busy() and T.need("arrest").has(s)) T.need("arrest").stop()
  s = aboard() W.mission = true look2() T.ok("a mission: over", not B.busy()) W.mission = nil T.need("arrest").stop()
  s = aboard() T.emit("custody", {on = true, place = "station"}) T.wait(60) T.ok("a cell: over", not B.busy()) T.need("arrest").stop()
  s = aboard() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: let go", not B.busy() and let[id(s)] and T.task("prisoner") == nil)
  T.toggle("Take prisoners in yourself", false) caught() T.ok("switched off: no key", T.panel() == nil) T.toggle("Take prisoners in yourself", true) T.need("arrest").stop()
  s = aboard() sits[id(me())] = mine luck(0) look2() T.ok("one of four offers money", T.panel() and T.panel().text:find("I have $", 1, true) ~= nil, T.panel() and T.panel().text) T.shot("bribe")
  T.purse(1000) was = U.my.standing T.mark() local got = T.need("caught", "=asks") got = got[#got].facts.got say("take") T.ok("the pay for the arrest goes back", got > 0 and T.told("the pay for the arrest goes back: $" .. got), T.notices()) T.ok("taken, and somebody saw it", paid() == 150 - got and U.my.standing == was - 25 and not B.busy() and select(2, T.sent("income")).kind == "dirty" and sits[id(s)] == nil, "$" .. paid() .. ", " .. U.my.standing)
end)
panelCase("the uniform and the duty car", function()
  town()
  local worn, orders, busy, refuse = false, {}, 0, nil
  T.fakeVh("wear_uniform", function(job) orders[#orders + 1] = job if busy > 0 then busy = busy - 1 return false, "busy: the list is read" end if refuse then return false, refuse end worn = true return true, "" end)
  T.fakeVh("wear_own", function() orders[#orders + 1] = "own" worn = false return true, "" end)
  T.toggle("A uniform for the shift", true) T.toggle("A duty car for the shift", true) T.toggle("The desk inside the station", false) T.toggle("The siren on my car", false)
  T.fake("PATHFIND::IS_POINT_ON_ROAD", false) T.fake("ENTITY::SET_ENTITY_COORDS", function(e, p) put(e, p.x, p.y, p.z) end) T.fake("ENTITY::SET_ENTITY_HEADING", function(_, h) W.heading = h end) T.fake("ENTITY::FREEZE_ENTITY_POSITION", nil) T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
  local K, s = U.kit, U.stations[3]
  local function start() busy = 2 put(me(), s.x + 5, s.y) U.begin(s) return T.till(5000, function() return K.car() ~= nil and worn end) end
  T.ok("both are there, though the list was still read", start() and orders[1] == "police" and #orders == 3 and T.told("your duty car stands beside the road"), T.notices())
  local c = K.car() T.wait(1300) local far = math.sqrt((at[id(c)].x - s.x) ^ 2 + (at[id(c)].y - s.y) ^ 2)
  T.ok("near the station, marked", far < 110 and marks == 1, string.format("%.0f m, %d marks", far, marks))
  sits[id(me())] = c U.tick(vh.ticks()) T.ok("you sit in it: the marker goes", marks == 0)
  U.siren(true) T.ok("the siren key works in it, though it is off for your own cars", U.sirenOn() == true) sits = {} U.siren(false)
  U.finish() T.ok("the end: the car is given back, your own clothes", K.car() == nil and let[id(c)] and T.till(2000, function() return not worn end) and orders[#orders] == "own")
  refuse, orders = "a uniform is on already", {} put(me(), s.x + 5, s.y) U.begin(s) T.till(3000, function() return K.car() ~= nil end) U.finish() T.wait(100) T.ok("you wore one already: it stays on", #orders == 1, #orders) refuse = nil
  start() c = K.car() local was = U.my.standing sits[id(me())] = c U.tick(vh.ticks()) engine = 0.05 T.mark() U.tick(vh.ticks()) T.ok("a wreck costs standing, once", U.my.standing == was - 5 and T.told("is a wreck") and K.car() == nil, U.my.standing) engine, sits = 1.0, {}
  U.finish() start() T.emit("custody", {on = true, place = "station"}) T.wait(300) T.ok("a cell: both go", K.car() == nil and not worn)
  start() W.mission = true U.tick(vh.ticks()) T.wait(200) T.ok("a mission: both go, the shift goes on", K.car() == nil and not worn and U.shift() ~= nil) W.mission = nil U.finish()
  start() T.emit("player_spawned", {}) T.wait(200) T.ok("a load: nothing is left", K.car() == nil and U.shift() == nil)
  T.toggle("A uniform for the shift", false) T.toggle("A duty car for the shift", false) orders = {} U.begin(s) T.wait(1200) T.ok("both switched off", #orders == 0 and K.car() == nil) T.mark() T.till(4000, function() return T.sent("duty_badge") > 0 end) T.ok("Police Supremacy hears that the uniform is real", T.sent("duty_badge") > 0) U.finish()
  T.toggle("A uniform for the shift", true) T.toggle("A duty car for the shift", true)
end)
panelCase("the siren and a checkpoint, in testing", function()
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
  T.toggle("A checkpoint of my own", true) T.press("My checkpoint: build or take away") T.till(9000, function() return U.point() and U.point().set end)      -- four things, each up to 0.6 s
  local a, b = at[id(objects[1])], at[id(objects[4])]
  T.ok("four cones along the edge of the road", #objects == 4 and math.abs(math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) - 12) < .1 and T.told("the checkpoint stands"), T.notices())
  local c, who = traffic(5, 5) speed = 8 U.tick(vh.ticks())
  T.ok("the next car is stopped", U.stop and U.stop.car == c and U.stop.who == who and U.point().count == 1, T.notices())
  U.stopOver("the test") U.point().next = 0 U.tick(vh.ticks()) T.ok("nobody twice", U.stop == nil and U.point().count == 1)
  T.press("My checkpoint: build or take away") T.wait(100) T.ok("taken away: the game gets the cones", U.point() == nil and let[id(objects[1])] and let[id(objects[4])])
  T.press("My checkpoint: build or take away") T.till(3000, function() return U.point() and U.point().set end) put(me(), 90, 0) U.tick(vh.ticks()) T.ok("you leave: it goes", U.point() == nil)
end)

panelCase("a load or the switch in the middle", function()
  town(2)
  calm("quarrel") U.begin() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: call and shift are gone, and you are off duty", U.case == nil and U.shift() == nil and T.get("onDuty") == false)
  T.till(7000, function() return T.told("ended with the load") end) T.ok("with a word", T.told("ended with the load"), T.notices())
  U.begin() U.shift().since = vh.ticks() - 300000 T.mark() T.emit("player_died", {}) T.emit("player_spawned", {}) T.till(7000, function() return T.sent("job_over") > 0 end)
  T.ok("shot down: the minutes are paid", T.sent("job_over") == 1 and T.told("your shift is over"), T.notices())
    do local _, v = T.sent("job_over") T.ok("and others hear that it was cut short", v and v.why == "cut short", v and tostring(v.why)) end
  -- The word of the menu since 2026-12-26: "player_spawned" {why}. It counts more than what the mod saw itself.
  U.begin() U.shift().since = vh.ticks() - 300000 T.mark() T.purse(1000) T.emit("player_died", {}) T.emit("player_spawned", {why = "load"}) T.till(7000, function() return T.told("ended with the load") or T.sent("job_over") > 0 end)
  T.ok("the menu says it was a load: no minutes are paid into it", T.told("ended with the load") and T.sent("job_over") == 0 and T.purse() == 1000, "$" .. T.purse() .. " " .. T.notices())
  U.begin() U.shift().since = vh.ticks() - 300000 T.mark() T.purse(1000) T.emit("player_died", {}) T.emit("player_spawned", {}) T.wait(100) T.emit("save_loaded", {matched = true}) T.till(7000, function() return T.told("ended with the load") or T.sent("job_over") > 0 end)
  T.ok("you died and then loaded a save, without a reason said: the same", T.told("ended with the load") and T.sent("job_over") == 0 and T.purse() == 1000, "$" .. T.purse() .. " " .. T.notices())
  U.begin() U.shift().since = vh.ticks() - 300000 T.mark() T.emit("player_spawned", {why = "death"}) T.till(7000, function() return T.told("ended with the load") or T.sent("job_over") > 0 end)
  T.ok("the menu says it was a death: the minutes are paid, whether or not the mod saw you die", T.sent("job_over") == 1 and not T.told("ended with the load"), T.notices())
  U.begin() U.shift().since = vh.ticks() - 300000 T.mark() T.purse(1000) T.emit("player_spawned", {why = "switch"}) T.till(7000, function() return T.told("shift") or T.sent("job_over") > 0 end)
  T.ok("the other one is played: said as it is, and not paid into their wallet", T.told("somebody else is played now") and T.sent("job_over") == 0 and T.purse() == 1000, T.notices())
  U.begin() U.shift().told = true T.ok("the time is up: the radio leaves you alone", U.tired() == true) U.finish()
  sits[id(me())] = car() local c, who = traffic(1, 15) T.press("Stop the car ahead") U.halt() T.ok("switched off: they drive on", U.stop == nil and let[id(c)] and let[id(who)] and T.called(DRIVE) == 1, T.effects())
end)

-- ---------------------------------------------------------------- 0.9.0: the patrol car (car.lua), the search (search.lua), the duty book (book.lua)
local TO, OUT, STILL = "TASK::TASK_VEHICLE_DRIVE_TO_COORD", "PED::_WARP_PED_OUT_OF_VEHICLE", "TASK::TASK_STAND_STILL"
local LIGHTS, SOUND, MUTED, ALONE = "VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", "VEHICLE::_0xBF8DB1700AE93DC1", "VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", "AUDIO::SET_SIREN_WITH_NO_DRIVER"
local C
local function patrol(chaseShare)                             -- the stage for it: nobody looks, no car drives, and the tasks are noted
  stage(0, chaseShare)
  C = T.need("C")
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("mission", function() return did.mission == true end)
  for _, t in ipairs({TO, STILL, LIGHTS, SOUND, MUTED, ALONE, "VEHICLE::_0x1B9107B9A2DDFF65", "TASK::SET_DRIVE_TASK_DRIVING_STYLE", "TASK::SET_DRIVE_TASK_CRUISE_SPEED"}) do T.fake(t, function(...) did[t] = {...} end) end
  T.fake(OUT, function(p) if not did.stay then sits[id(p)] = nil end end)
  T.fake(LEAVE, function(p) if not did.stay and not did.slow then sits[id(p)] = nil end end)
  T.toggle("Backup comes by patrol car", true)
  luck(0)
end
local function sent()                                         -- a call, and the patrol car on its way to it
  if not call() then T.need("arrest").stop() for _, e in ipairs(got) do vh.delete(e) end got, let = {}, {} end      -- the last ones are taken away: in the game they are real
  dead, gone, sits, did.mission, speed = {}, {}, {}, nil, 20
  local c = call() or radio()
  T.press("Send backup (two officers)")
  T.till(4000, function() return C.unit() and C.unit().state == "driving" or C.unit() == nil end)
  return C.unit(), c
end
local function carAt(m) local s, u = at[id(call().suspect)], C.unit() put(u.car, s.x + m, s.y, s.z) end      -- so many metres from the suspect
local function officers() return T.need("officers") end
local function back(u, people) for _, p in ipairs(people) do if not let[id(p)] then return false end end return let[id(u.car)] == true and C.unit() == nil end      -- car and people handed back
local function look() T.need("tick", "=car")() end            -- the car is looked at twice a second; here at once
local function step(fn) for _ = 1, 6 do if fn() then return true end look() end return fn() end

panelCase("backup by patrol car", function()
  patrol() T.mark()
  local before = #got
  local u, c = sent()
  if not T.ok("it is on its way", u ~= nil, T.notices()) then return end
  local p, s = at[id(u.car)], at[id(c.suspect)]
  T.ok("one car, two officers in it, none beside the suspect", #got == before + 4 and #u.crew == 2 and sits[id(u.crew[1])] == u.car and sits[id(u.crew[2])] == u.car and did[SEAT][3] == 0 and #officers() == 0, #got - before)
  T.ok("from a road some way off, in radians", math.sqrt((p.x - s.x) ^ 2 + (p.y - s.y) ^ 2) >= 40 and math.abs(did.spawn_vehicle - math.pi / 2) < .01, string.format("%.0f, %.0f, heading %.2f", p.x, p.y, did.spawn_vehicle))
  T.ok("it says so, and what it costs", T.told("a patrol car is on its way (a quarter less pay)") and T.says("Backup"):find("on its way", 1, true) == 1 and marks == 2, T.says("Backup"))
  T.ok("the siren sounds", step(function() return did[SOUND] ~= nil end) and did[LIGHTS][2] == true and did[SOUND][2] == true and did[MUTED][2] == false and did[ALONE][2] == true, T.effects())
  T.ok("it drives to the suspect", did[TO][1] == u.driver and did[TO][2] == u.car and math.abs(did[TO][3].x - s.x) < 1 and math.abs(did[TO][3].y - s.y) < 1)
  T.mark() T.press("Send backup (two officers)") T.ok("only once", T.told("already on its way") and #got == before + 4, T.notices())
  put(c.suspect, s.x + 30, s.y, s.z) carAt(60) u.taskAt = u.taskAt - 4000
  T.ok("the suspect runs on: a new goal", step(function() return math.abs(did[TO][3].x - s.x - 30) < 1 end), did[TO][3].x)
  carAt(34) look() T.ok("34 m: it drives on", u.state == "driving", u.state)
  carAt(28) speed = 0 T.mark()
  T.ok("28 m: both get out and go for the suspect", step(function() return #officers() == 2 end) and T.called(LEAVE) == 2 and T.called(ARREST) == 2 and did[ARREST][2] == c.suspect and T.told("the patrol car is here") and T.says("Backup") == "with you", T.notices())
  T.ok("lights only", did[SOUND][2] == true and did[MUTED][2] == true and u.state == "there")
  local two = {officers()[1], officers()[2]}
  arrest()
  T.near("a quarter less pay", paid(), c.kind.pay * .75, 1)
  T.ok("the car goes back, the officers stay with the arrested one", let[id(u.car)] and C.unit() == nil and did[LIGHTS][2] == false and marks == 0 and T.need("arrest").has(two[1]) and T.need("arrest").has(two[2]) and not let[id(two[1])], T.says("Last arrest"))
  T.toggle("Backup comes by patrol car", false) radio() T.mark() T.press("Send backup (two officers)") T.ok("switched off: on foot at once, as always", #officers() == 2 and C.unit() == nil and T.told("two officers are with you"), T.notices())
end)

panelCase("behind a car, stuck, or late", function()
  patrol(100)
  sits[id(me())] = car() local c = radio() at[id(c.car)] = at[id(c.suspect)] local kept = sits
  T.press("Send backup (two officers)") T.till(4000, function() return C.unit() and C.unit().state == "driving" end)
  local u = C.unit() if not T.ok("in a chase as well", c.chase and u ~= nil, T.notices()) then return end
  speed = 20 carAt(20) u.sent = vh.ticks() - 61000 look() look() T.ok("while they drive it stays behind them, a minute and more", C.unit() == u and u.state == "driving", u.state)
  speed = 0 T.ok("they stand: out", step(function() return #officers() == 2 end), u.state) T.need("close")()
  T.slide("Car chases", 0)
  u = sent() carAt(60) look() T.ok("60 m: not yet", u.state == "driving", u.state) u.best, u.bestAt = 60, vh.ticks() - 9500 speed = 0
  T.ok("stuck 60 m off: they walk from there", step(function() return #officers() == 2 end), u.state) T.need("close")()
  u = sent() carAt(75) look() u.sent, speed = vh.ticks() - 61000, 0
  T.ok("a minute, 75 m off: they walk, too", step(function() return #officers() == 2 end), u.state) T.need("close")()
  u = sent() carAt(120) look() u.best, u.bestAt = 120, vh.ticks() - 9500 T.mark() look() T.ok("stuck 120 m off: told the way again", T.called(TO) >= 1 and u.state == "driving", T.effects())
  did.slow = true carAt(20) speed = 0 T.ok("slow to get out", step(function() return u.state == "out" end) and #officers() == 0, u.state) u.since = vh.ticks() - 8100
  T.ok("after eight seconds they are put there", step(function() return #officers() == 2 end) and T.called(OUT) == 2, T.effects())
  T.need("close")() sits = kept
end)

panelCase("the patrol car drives away from you: it begins anew, once", function()
  patrol()
  local u, put = sent(), {}
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) if id(e) == id(u.car) then put[#put + 1] = p at[id(u.car)] = {x = p.x, y = p.y, z = p.z} end end)
  T.fake("ENTITY::SET_ENTITY_HEADING", function() end)
  local function waits() carAt(120) u.best, u.bestAt = 118, vh.ticks() - 9100 T.wait(600) end
  waits() T.ok("nine seconds no nearer, unseen: put onto another road", #put == 1 and u.again == true and C.unit() == u, #put)
  waits() T.ok("only once", #put == 1 and C.unit() == u, #put)
  u.again = nil T.fakeVh("world_to_screen", function() return 1, 1 end) waits() T.ok("never before your eyes", #put == 1, #put) T.fakeVh("world_to_screen", function() return nil end)
  T.need("close")()
end)
panelCase("the patrol car does not come: on foot", function()
  patrol()
  local function foot(what, how)                              -- how(unit): what goes wrong on the way; without a unit it never started
    T.mark() local u = sent()
    local crew = u and {u.crew[1], u.crew[2]} or {}
    if u then how(u) step(function() return C.unit() == nil end) end
    T.ok(what, C.unit() == nil and #officers() == 2 and T.told("Two officers come on foot") and call().backup == true and marks == 1 and (not u or gone[id(u.car)] or back(u, crew)), T.notices())
    T.need("close")()
  end
  foot("a minute, 120 m off", function(u) carAt(120) u.sent = vh.ticks() - 61000 end)
  foot("the driver is dead", function(u) dead[id(u.driver)] = true end)
  foot("the car is gone", function(u) gone[id(u.car)] = true end)
  foot("nobody gets out", function(u) did.stay = true carAt(20) speed = 0 step(function() return u.state == "out" end) u.since = vh.ticks() - 12100 end) did.stay = nil
  local road, spawn, F = vh.road_near, vh.spawn_vehicle, T.need("F")
  T.fakeVh("road_near", function() end) foot("no road") vh.road_near = road
  T.fakeVh("spawn_vehicle", function() end) foot("no car can be placed") vh.spawn_vehicle = spawn
  local near = F.near F.near = function() return nil, nil, nil, "no free place" end T.later(function() F.near = near end) foot("every place is taken") F.near = near
  T.fakeVh("world_to_screen", function() return 1, 1 end) local u = sent() T.ok("every road is in your sight: from far off", u ~= nil and math.sqrt(at[id(u.car)].x ^ 2 + at[id(u.car)].y ^ 2) > 100) T.need("close")() T.fakeVh("world_to_screen", function() return nil end)
  local ped = vh.spawn_ped radio() T.fakeVh("spawn_ped", function() end) T.mark() u = sent() vh.spawn_ped = ped
  T.ok("nobody at all: it says so, the full pay stays, and the car goes back", u == nil and #officers() == 0 and not call().backup and T.told("nobody is free") and let[id(got[#got])], T.notices())
end)

panelCase("every end of the patrol car", function()
  patrol()
  local ENDS = {
    {"handed back", function() T.press("Give up this call") end},
    {"you are down", function() dead[id(me())] = true tick() end},
    {"a mission", function() did.mission = true tick() end},
    {"a load", function() T.emit("player_spawned", {}) T.wait(60) end},
    {"a cell", function() T.emit("custody", {on = true}) T.wait(60) end},
    {"the mod stops", function() T.need("halt")("the test") end},
    {"the suspect is dead", function(c) dead[id(c.suspect)] = true tick() end},
    {"arrested before it came", function() arrest() T.need("arrest").stop() end},
  }
  for _, e in ipairs(ENDS) do
    local u, c = sent() if not u then T.fail(e[1], T.notices()) return end
    local two = {u.crew[1], u.crew[2]}
    e[2](c)
    T.ok(e[1] .. ", on its way: car and people go back", call() == nil and back(u, two) and marks == 0 and did[LIGHTS][2] == false, u.state)
  end
  for _, i in ipairs({1, 4, 6}) do
    local u, c = sent() local two = {u.crew[1], u.crew[2]}
    carAt(20) speed = 0 step(function() return #officers() == 2 end) ENDS[i][2](c)
    T.ok(ENDS[i][1] .. ", when they are out: the same", call() == nil and back(u, two) and #officers() == 0 and marks == 0, u.state)
  end
  sent() T.need("close")() local n = #got radio() T.press("Send backup (two officers)") local u = C.unit() T.need("close")() T.wait(350)
  T.ok("called off while it is made: nothing comes", u.state == "making" and C.unit() == nil and marks == 0 and #officers() == 0 and #got == n + 1, #got - n)
end)

local Q, B
local function searching(v)                                   -- the stage with the search switched on; v: the luck
  town() luck(v or 0)
  Q, B = T.need("Q"), T.need("B")
  T.fake(STILL, function(...) did[STILL] = {...} end) T.fake("TASK::TASK_TURN_PED_TO_FACE_ENTITY", true)
  T.fakeVh("after", function(ms, fn) return after((ms == 2500 or ms == 3500) and 50 or ms, fn) end)      -- the search itself and the pause before the report
  T.toggle("Search whoever you arrest", true)
end
local function watch() T.need("tick", "=search")() T.wait(30) end      -- twice a second in the game, here at once
local function find() use("Search them") T.wait(120) end      -- the key, and what comes out

local function book(cases, count, had)                        -- the duty book with these things in it, and back after the case
  B = T.need("B") local my, was = B.my, {}
  for k, v in pairs(my) do was[k] = v end
  T.later(function() for k in pairs(my) do my[k] = nil end for k, v in pairs(was) do my[k] = v end vh.store.set("book", my) end)
  my.list, my.count, my.had = cases or {}, count or {}, had or {}
  return my
end
local ALL = {bar = true, clasp = true, calm = true, pen = true, shift = true, long = true}

-- The stun gun: which guns you have, what is in the hand and who is stunned is the test's word.
local STUN, PISTOL, FIST = 0xF591E1D5, 0x5875B5DC, 0x5595784F
panelCase("the stun gun: taken, and your own comes back", function()
  local own, hand, given, gives
  local function world(o)
    own, hand, given, gives = {[PISTOL] = true}, PISTOL, {}, o or function(k) own[k] = true end
    T.need("Z").forget() T.need("Z").failed = nil T.mark()
  end
  stage() T.set("onDuty", false)
  T.fake("WEAPON::HAS_PED_GOT_WEAPON", function(_, k) return own[k] == true end)
  T.fake("WEAPON::SET_CURRENT_PED_WEAPON", function(_, k) if k == FIST or own[k] then hand = k end end)
  T.fakeVh("weapon", function() return hand end)
  T.fakeVh("give_weapon", function(_, k) given[#given + 1] = k return gives(k) end)
  local function press() T.press("Stun gun: take or put away") T.wait(450) end
  world() press() T.ok("not off duty", hand == PISTOL and #given == 0 and T.told("for duty only"), T.notices())
  T.toggle("On duty", true) press() T.ok("in your hand, the other one is still yours", hand == STUN and own[PISTOL] and given[1] == STUN and #given == 1, T.notices())
  press() T.ok("put away: the pistol is in your hand", hand == PISTOL and own[PISTOL] and T.told("is put away"), T.notices())
  T.key("Stun gun: take or put away") T.wait(450) T.ok("the key does it as well, and it is not given twice", hand == STUN and #given == 1)
  T.toggle("On duty", false) T.ok("off duty: the pistol again", hand == PISTOL)
  T.toggle("On duty", true) press() hand = FIST T.toggle("On duty", false) T.ok("another choice of yours stays", hand == FIST)
  world() hand = FIST T.toggle("On duty", true) press() T.toggle("A stun gun on duty", false) T.ok("switched off: empty hands, as before", hand == FIST) T.toggle("A stun gun on duty", true)
  world(function(k) if k == STUN then own = {[STUN] = true} else own[k] = true end end) press()
  T.ok("the game would swap your pistol for it: you keep the pistol", own[PISTOL] and hand == PISTOL and T.told("you keep your own"), T.notices())
  T.mark() press() T.ok("and it is not tried again", hand == PISTOL and T.told("no stun gun for you"), T.notices())
  world(function() return true end) press() T.wait(3300) T.ok("the game hands out none: as before", hand == PISTOL and T.told("goes on as before"), T.notices())
  world() press() T.emit("player_spawned", {}) T.wait(60) T.ok("a load: the save says what you carry", T.need("Z").taken() == false)
  for _, w in ipairs({{"off", PISTOL}, {"reload", PISTOL}, {"load", STUN}, {"undo", STUN}, {"fresh", STUN}}) do
    world() T.toggle("On duty", true) press() local held = hand T.need("told").ended(w[1])
    T.ok("the mod ends, " .. w[1] .. (w[2] == PISTOL and ": the pistol is in your hand again" or ": the hand of the loaded save is left alone"), held == STUN and hand == w[2] and T.need("Z").taken() == false, held == STUN and "hand" or "not taken")
  end
  world(function(k) vh.after(900, function() own[k] = true end) return true end) press() T.wait(900) T.ok("handed out a second late: in your hand", hand == STUN and own[PISTOL], T.notices())
  T.need("Z").forget() T.toggle("On duty", false)
end)
panelCase("stunned, and cuffed at once", function()
  local hand, down, holds = STUN, {}, true
  town()                                         -- with luck 0: the first of the list
  T.set("onDuty", true) T.set("nextCall", 0)
  T.fakeVh("weapon", function(p) if p == me() then return hand end return nil end)
  T.fake("PED::IS_PED_BEING_STUNNED", function(p) return down[id(p)] == true end)
  T.fake("PED::IS_PED_SHOOTING", function(p) return p == me() and down.shot == true end)
  T.fake(CUFF, function(p) did[CUFF] = {p} if holds then cuffed[id(p)] = true end end)
  local my = book(nil, nil, ALL)
  local function last() local c = my.list[#my.list] return c and c.how end
  local function noted(text) for _, c in ipairs(my.list) do if c.how == "mistake" and c.what:find(text, 1, true) then return true end end return false end
  local function fresh(share) down, holds, hand = {}, true, STUN T.need("Z").forget() if call() then T.need("close")() end T.need("arrest").stop() T.slide("Armed suspects", share) my.list = {} T.purse(1000) U.my.standing = 50 local c = radio() T.mark() return c, id(c.suspect) end

  U.begin() T.ok("a shift begins: it is offered", T.told("a stun gun is there for you"), T.notices())
  local c, s = fresh(100)
  aim = c.suspect off(10) T.ok("somebody armed does not give up before a stun gun", c.state == "running", c.state)
  down[s] = true off(10) T.ok("hit: stunned", c.state == "stunned" and T.told("stunned. Walk up"), T.says("Call"))
  off(2) tick(300) T.ok("cuffed at once, full pay", call() == nil and paid() == c.kind.pay and T.told("suspect stunned and arrested"), "$" .. paid())
  T.ok("the book has it, and alive counts for you", last() == "stun" and U.my.standing == 52 and U.shift().good == 1 and U.shift().bad == 0, U.my.standing)
  c = fresh(100) dead[id(c.suspect)] = true tick() T.ok("dead: half the pay, and nothing on top", paid() == c.kind.pay // 2 and U.my.standing == 50 and U.shift().good == 1, "$" .. paid())
  c, s = fresh(100) holds = false down[s] = true off(2) tick(300) c.cuffing = vh.ticks() - 1600 tick(300) T.ok("the game does not cuff them on the ground: nothing is paid yet", call() == c and c.noCuffs == true and paid() == 0, c.state)
  down[s] = nil c.stunAt = vh.ticks() - 1300 tick() T.ok("they come to: hands up, as always", c.state == "hands up" and T.called(HANDS) == 1, c.state)
  holds = true arrest() T.ok("and are arrested the old way", call() == nil and paid() == c.kind.pay and not noted("stun gun"), "$" .. paid())
  c, s = fresh(0) down[s] = true off(10) T.ok("somebody without a weapon: noted against you", noted("not armed") and U.my.standing == 45 and U.shift().bad == 1 and c.state == "stunned", U.my.standing)
  tick(300) T.ok("once", #my.list == 1) off(2) tick(300) T.ok("the arrest counts all the same", call() == nil and paid() == c.kind.pay, "$" .. paid())
  c, s = fresh(100) hand = PISTOL aim = c.suspect off(10) hand = STUN T.ok("a pistol: hands up as before", c.state == "hands up", c.state)
  down[s] = true off(10) T.ok("in the same second: that was no crime", c.state == "stunned" and #my.list == 0)
  down[s] = nil c.stunAt = vh.ticks() - 1300 tick() down[s] = true tick(300) T.ok("a second time, with the hands up: noted", noted("given up") and U.my.standing == 45, U.my.standing)
  c, s = fresh(100) hand = PISTOL down[s] = true off(10) T.ok("stunned by somebody else: not your doing", c.state == "running", c.state)
  fresh(0) local by = vh.spawn_ped(vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00"), {x = 4, y = 4, z = 5}, 0) put(by, 4, 4)
  T.fakeVh("nearby_people", function() return {by} end) down[id(by)], down.shot = true, true tick(300) tick(300)
  T.ok("somebody who only stood there: noted, once", #my.list == 1 and noted("not armed") and U.my.standing == 45, #my.list) T.fakeVh("nearby_people", function() return {} end)
  c, s = fresh(100) T.toggle("A stun gun on duty", false) down[s] = true off(10) T.ok("switched off: as before", c.state == "running") T.toggle("A stun gun on duty", true)
  T.need("close")() T.set("onDuty", false)
end)
panelCase("the stun gun in the game", function()      -- what only the game can say; a real gun, a real person, and nobody's life
  if T.rehearsal then return T.skip("a real stun gun", "only in the game") end
  local n, delete = vh.native, vh.delete
  local you = me() local before = vh.weapon(you)
  local had = n("WEAPON::HAS_PED_GOT_WEAPON", you, STUN, 0, false)
  T.later(function() n("WEAPON::SET_CURRENT_PED_WEAPON", you, before or FIST, true, 0, false, false, 0) T.need("Z").forget() T.need("Z").failed = nil T.set("onDuty", false) end)
  T.set("onDuty", true) T.set("nextCall", 0) T.need("Z").failed = nil T.need("Z").take() T.wait(500)
  T.value("the stun gun: had it before, has it now", tostring(had) .. ", " .. tostring(n("WEAPON::HAS_PED_GOT_WEAPON", you, STUN, 0, false)))
  T.value("the gun of before is still there", before and before ~= FIST and tostring(n("WEAPON::HAS_PED_GOT_WEAPON", you, before, 0, false)) or "there was none")
  T.game("it is in the hand", vh.weapon(you) == STUN, T.notices())
  local p = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", you, {x = 0.0, y = 5.0, z = 0.0})
  local key = vh.find_model("a_m_y_aa_genpop_casual_mixed_mid_00")
  local who = key and vh.spawn_ped(key, {x = p.x, y = p.y, z = p.z + 0.5}, 0) if not who then return T.skip("somebody to try it on", "nobody could be placed") end
  T.later(function() if n("ENTITY::DOES_ENTITY_EXIST", who) then delete(who) end end)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, true) T.wait(900)
  local a, b = n("ENTITY::GET_ENTITY_COORDS", you, true), n("ENTITY::GET_ENTITY_COORDS", who, true)
  local function at(k, z) return {x = a.x + (b.x - a.x) * k, y = a.y + (b.y - a.y) * k, z = b.z + z} end
  n("MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS", at(0.6, 0.3), at(1.1, 0.3), 1, true, STUN, you, true, -1.0, false)
  local began = vh.ticks() local is = T.till(2500, function() return n("PED::IS_PED_BEING_STUNNED", who, 0) == true end)
  T.value("the game says stunned, after ms", is and tostring(vh.ticks() - began) or "never") T.shot("stunned")
  if is then
    n("TASK::CUFF_PED", who) local on = T.till(2500, function() return n("TASK::IS_PED_CUFFED", who) == true end)
    T.value("the cuffs hold on somebody stunned, after ms", on and tostring(vh.ticks() - began) or "never") T.shot("stunned-cuffed")
    T.till(9000, function() return n("PED::IS_PED_BEING_STUNNED", who, 0) ~= true end) T.value("stunned for ms", tostring(vh.ticks() - began))
  end
  T.value("alive", tostring(n("ENTITY::IS_ENTITY_DEAD", who) ~= true)) T.value("stars after it", tostring(n("PLAYER::GET_PLAYER_WANTED_LEVEL", you)))
  T.need("Z").back("the test") T.wait(400) T.game("what you had before is in your hand", vh.weapon(you) == (before or FIST) or before == nil, tostring(vh.weapon(you)))
end)

panelCase("the station of Hamlet from inside, in the game", function()      -- the real rooms: in, an officer, twelve seconds, out, and no stars
  if T.rehearsal then return T.skip("the real rooms", "only in the game") end
  local R, n, S = T.need("U").room, vh.native, T.need("S")
  local you = me()
  local function stars() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", me()) or 0 end
  R.failed = nil
  local why = R.why()
  local _, far = R.I.near("hamlet", S.pos(you))      -- asked as a whole, the mod is tested somewhere else
  T.game("the way in is near, and nothing speaks against it", why == nil and (R.at(S.pos(you)) == true or (far or 1e9) > 60), string.format("%s, %.0f m from the station", tostring(why), far or -1))
  if why then return end
  local x, no, done
  vh.after(0, function() x, no = R.open{name = "Desk officer", caption = "Police station"} done = true end)
  T.till(40000, function() return done end)
  T.game("you are in", x ~= nil, tostring(no))
  if x then
    T.later(function() R.stop() end)
    local most = 0
    local p, q = S.pos(you), x.q and S.pos(x.q.ped)
    T.value("you and the officer", string.format("%.1f %.1f %.1f, %.1f m apart, room %s and %s", p.x, p.y, p.z, q and S.far(p, q) or -1, tostring(R.I.room(you)), x.q and tostring(R.I.room(x.q.ped)) or "-"))
    T.wait(2500) T.shot("station-inside")
    T.look("an officer at the desk", "on the floor, not in a doorway, looking at you")
    local got
    vh.after(0, function() got = R.ask(x, "What can we do for you?", {{id = "a", text = "Nothing, thank you"}}, 6) or "none" end)
    T.wait(1200) T.shot("station-question") T.answer("a") T.till(3000, function() return got end)
    T.game("the officer asks and hears the answer", got == "a", tostring(got))
    T.till(12000, function() most = math.max(most, stars()) return R.here() ~= x end)
    T.game("twelve seconds in there: nobody throws you out", R.here() == x, tostring(x.why))
    T.value("the most stars seen in there, taken back", most .. ", " .. tostring(x.count or 0) .. " times")
    local out vh.after(0, function() R.close(x) out = true end) T.till(20000, function() return out end)
    T.game("out again, where you came from", R.here() == nil and S.far(S.pos(you), x.back) < 3, string.format("%.1f m", S.far(S.pos(you), x.back)))
    most = 0 T.till(14000, function() most = math.max(most, stars()) return false end)
    T.game("no star is left of it", stars() == 0, "most " .. most)
  end
end)

panelCase("the doors of the station of Hamlet, for real", function()      -- two doors: in on your own feet, an officer, out, locked again
  if T.rehearsal then return T.skip("the doors of the station", "only in the game") end
  local R, n, S = T.need("U").room, vh.native, T.need("S")
  local you = me()
  if n("PED::IS_PED_ON_FOOT", you) ~= true then return T.skip("the doors of the station", "you are not on foot") end
  local home = S.pos(you)
  R.failed = nil
  T.later(function()
    R.stop() n("ENTITY::SET_ENTITY_INVINCIBLE", you, false) n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", you)
    n("ENTITY::FREEZE_ENTITY_POSITION", you, true) R.I.put(you, {x = home.x, y = home.y, z = home.z - 1.0}) R.I.ground(you, function(ms) vh.wait(ms) return true end) n("ENTITY::FREEZE_ENTITY_POSITION", you, false)
  end)
  n("ENTITY::SET_ENTITY_INVINCIBLE", you, true)
  local function on(ms) T.wait(ms) return true end
  local function walk(w, along, most)             -- on their own feet along the middle of the door
    n("TASK::TASK_GO_TO_COORD_ANY_MEANS", you, {x = w.at.x + w.dir.x * along, y = w.at.y + w.dir.y * along, z = w.at.z + 1.0}, 1.0, nil, false, 0, -1.0)
    local function far() local p = S.pos(you) return (p.x - w.at.x) * w.dir.x + (p.y - w.at.y) * w.dir.y end
    T.till(most, function() if along > 0 then return R.here() and not R.here().opening or far() > along - 0.5 end return far() < along + 0.5 end)
    n("TASK::CLEAR_PED_TASKS", you, true, false)
    return far()
  end
  local function locks(w) local out = {} for _, d in ipairs(vh.doors_near(w.at.x, w.at.y, w.at.z, 2.6) or {}) do out[#out + 1] = d.locked and "locked" or "open" end return table.concat(out, ", ") end
  for _, name in ipairs({"evidence", "prisoners"}) do
    local w = R.WAYS[name]
    local front = {x = w.at.x - w.dir.x * 5, y = w.at.y - w.dir.y * 5, z = w.at.z}
    n("ENTITY::FREEZE_ENTITY_POSITION", you, true) R.I.put(you, front, w.turn) R.I.ground(you, on) n("ENTITY::FREEZE_ENTITY_POSITION", you, false) R.I.face(you, w.turn) T.wait(3000)
    local before, x, no, done = locks(w), nil, nil, nil
    R.settled() w.failed = nil
    vh.after(0, function() x, no = R.open{name = "Desk officer", caption = "Police station", way = name} done = true end)
    T.till(20000, function() return done or T.told(w.text) end)
    T.value(name .. ", doors before and after opening", before .. " / " .. locks(w))
    T.shot("way-" .. name .. "-1-before")
    local far = walk(w, 2.6, 12000)
    T.till(5000, function() return done end)
    local q = x and x.q and S.pos(x.q.ped)
    T.value(name, string.format("%.1f m behind the door, room %s, officer %s, nothing dark: %s, stars %d", far, tostring(R.I.room(you)), q and string.format("%.1f m away", S.far(S.pos(you), q)) or "none: " .. tostring(no or "still waiting"), tostring(x ~= nil and x.walk ~= nil), n("PLAYER::GET_PLAYER_WANTED_LEVEL", you) or 0))
    T.game(name .. ": in by the door, an officer before you", x ~= nil and x.walk ~= nil, tostring(no))
    if q then R.I.face(you, math.atan(-(q.x - S.pos(you).x), q.y - S.pos(you).y)) T.wait(1000) end
    T.shot("way-" .. name .. "-2-inside")
    if x then
      R.close(x) T.wait(500)
      far = walk(w, -3.0, 12000)
      T.game(name .. ": out again, and locked as before", far < -1 and T.till(4000, function() return locks(w) == before end), string.format("%.1f m, %s", far, locks(w)))
    else R.stop() end
    T.wait(1000) T.shot("way-" .. name .. "-3-after")
  end
  T.look("the doors of the station", "pictures way-...: before the door, the officer free on the floor and to be seen (not behind glass, not in a shelf), and the door shut at the end")
end)

panelCase("a search after the cuffs", function()
  searching() T.mark()
  local c = radio() local s = c.suspect arrest()
  T.ok("paid as always, and they wait in their cuffs", call() == nil and paid() == c.kind.pay and Q.busy() and T.says("Last arrest") == "waits to be searched" and T.sent("suspect_ready") == 0 and not let[id(s)], T.says("Last arrest"))
  T.ok("a key beside them", T.panel() and T.panel().kind == "prompt" and uses["Search them"] ~= nil, T.panel() and T.panel().text)
  find() local p = T.panel()
  T.ok("a shoplifter has stolen goods, and there is nothing to keep", p and p.name == "What they carry" and p.text:find("headphones", 1, true) and #p.options == 1, p and p.text) T.shot("search")
  say("bag") T.ok("into the bag, and only now the patrol car is asked", not Q.busy() and T.told("it is in the evidence bag") and T.sent("suspect_ready") == 1 and T.need("arrest").has(s), T.notices())
  T.need("arrest").stop()
  T.purse(1000) radio() arrest() T.need("run", "=search").since = vh.ticks() - 20100 T.mark() watch()
  T.ok("20 seconds: over, unsearched", not Q.busy() and T.panel() == nil and T.sent("suspect_ready") == 1, T.says("Last arrest")) T.need("arrest").stop()
  radio() arrest() T.need("run", "=search").heldAt = vh.ticks() - 8100 T.mark() watch() T.ok("they stand still meanwhile", T.called(STILL) == 1, T.effects())
  put(me(), 500, 0) watch() T.ok("you walk off: over", not Q.busy()) T.need("arrest").stop()
  c = radio() arrest() find() dead[id(c.suspect)] = true watch() T.ok("they die: over, the question goes", not Q.busy() and T.panel() == nil and let[id(c.suspect)]) dead = {}
  c = radio() arrest() W.mission = true watch() T.ok("a mission: over", not Q.busy()) W.mission = nil T.need("arrest").stop()
  c = radio() T.press("Send backup (two officers)") local two = {T.need("officers")[1], T.need("officers")[2]} arrest() T.emit("player_spawned", {}) T.wait(100) T.ok("a load: they and your backup go back", not Q.busy() and let[id(c.suspect)] and let[id(two[1])] and let[id(two[2])])
  c = radio() arrest() T.need("halt")("the test") T.need("arrest").stop() T.ok("the mod stops: the same", not Q.busy() and let[id(c.suspect)])
  c = radio() arrest() local d = radio() T.ok("the next call: over", d ~= nil and not Q.busy() and call() == d and T.need("arrest").has(c.suspect)) T.need("close")() T.need("arrest").stop()
  c = radio() arrest() T.toggle("Search whoever you arrest", false) T.ok("switched off in the middle: over", not Q.busy()) T.need("arrest").stop()
  radio() arrest() T.ok("switched off: straight to the patrol car", not Q.busy() and T.need("arrest").has(did[CUFF][1]))
end)

panelCase("what they carry, and the money", function()
  searching()
  for _, k in ipairs(T.need("ARMED")) do T.ok(k.text .. ": the weapon", Q.carry(k) == (k.armed == "weapon_knife" and "knife" or "pistol"), Q.carry(k)) end
  local ok, seen = true, {} for _, k in ipairs(T.need("UNARMED")) do for i = 0, 3 do luck(i / 4) local x = Q.carry(k) seen[x] = true if x == "knife" or x == "pistol" then ok = false end end end
  T.ok("nobody else has one, and all the rest turns up", ok and seen.wallet and seen.goods and seen.tools and seen.phone and seen.nothing)
  local function wallet(v)                                    -- an arrest of somebody with a wallet; -> what was in it
    luck(0) T.purse(1000) local c = radio() c.kind = {text = "a test", pay = 100, has = {"wallet"}} arrest() find() T.purse(1000) luck(v) T.mark() return T.need("run", "=search").sum
  end
  local sum = wallet(.9) T.ok("a wallet: two ways", #T.panel().options == 2 and T.panel().options[2].id == "keep" and T.panel().text:find("$" .. sum, 1, true) and sum >= 40 and sum <= 220, T.panel().text) T.shot("wallet")
  say("bag") T.ok("into the bag: no money, nothing lost", paid() == 0 and U.my.standing == 50, "$" .. paid())
  sum = wallet(.9) say("keep") local n, v = T.sent("income") T.ok("kept, nobody saw it", paid() == sum and U.my.standing == 50 and T.told("Nobody saw it") and n == 1 and v.kind == "dirty" and v.sum == sum, T.notices())
  sum = wallet(0) say("keep") T.ok("kept, and somebody saw it: 15 standing", paid() == sum and U.my.standing == 35 and T.told("somebody saw you take the money"), "standing " .. U.my.standing)
  local times = 0 for i = 0, 8 do luck(i / 9) if math.random(3) == 1 then times = times + 1 end end T.ok("a third of the times", times == 3, times .. " of 9")
  wallet(0) T.answer(nil, "timeout") T.wait(60) T.ok("no answer: into the bag", paid() == 0 and not Q.busy() and T.told("evidence bag"), T.notices())
  wallet(0) local add = vh.cash_add T.fakeVh("cash_add", function() return false, "the wallet is full" end) say("keep") vh.cash_add = add T.ok("your own wallet is full: into the bag, nobody minds", paid() == 0 and U.my.standing == 35 and T.told("the wallet is full"), T.notices())
  luck(0) local c = radio() c.kind = {text = "a test", pay = 100, has = {"nothing"}} arrest() T.mark() find() T.ok("nothing: no question", T.told("they have nothing on them") and T.panel() == nil and not Q.busy(), T.notices())
end)

panelCase("the fourth question", function()
  searching() T.toggle("A report after an arrest", true)
  local host = T.need("S") local clock, minutes = host.minute, host.minute() host.minute = function() return minutes end T.later(function() host.minute = clock end)
  local function catch(answers)                               -- arrested, searched, reported; -> the pay
    luck(0) local pay = radio().kind.pay arrest() find() say("bag") T.wait(150)
    for _, a in ipairs(answers) do if T.panel() then say(a) end end
    return pay
  end
  luck(0) radio() arrest() T.wait(150) T.ok("no report while they wait to be searched", Q.busy() and T.panel().kind == "prompt", T.panel().text)
  find() say("bag") T.wait(150) T.ok("then it comes", T.panel() and T.panel().text == "What were they wanted for?", T.panel() and T.panel().text)
  say("a") say("foot") say("no") local p = T.panel() local ids = {} for _, o in ipairs(p.options) do ids[o.id] = (ids[o.id] or 0) + 1 end
  T.ok("a fourth one: the thing and two others", p.text == "What did you find on them?" and #p.options == 4 and ids.goods == 1 and ids.stop == 1, p.text) T.shot("fourth")
  say("goods") T.ok("it is in", #U.my.reports == 1 and U.my.reports[1].right == 4 and U.my.reports[1].of == 4) U.my.reports = {}
  local pay = catch({"a", "foot", "no", "goods"}) local had, was = paid(), U.my.standing minutes = minutes + 121 U.verdicts()
  T.ok("all four right: six tenths more", paid() == had + math.floor(pay * .6) and U.my.standing == was + 3 and T.told("Your report held"), "$" .. paid() - had)
  catch({"a", "foot", "no", "knife"}) had, was = paid(), U.my.standing T.mark() minutes = minutes + 121 U.verdicts() T.ok("the fourth one wrong: a hole", paid() == had and U.my.standing == was and T.told("had a hole"), T.notices())
  catch({"b", "car", "no", "knife"}) T.mark() minutes = minutes + 121 U.verdicts() T.ok("one of four: not guilty", T.told("not guilty"), T.notices())
  U.my.reports = {{at = minutes, right = 3, pay = 100}} had = paid() T.mark() U.verdicts() T.ok("a report of an older version: three right are all right, four tenths", paid() == had + 40 and T.told("Your report held"), "$" .. paid() - had)
  U.my.reports = {{at = minutes, right = 2, pay = 100}} T.mark() U.verdicts() T.ok("and two are a hole", T.told("had a hole"), T.notices())
  luck(0) radio() arrest() T.need("run", "=search").since = vh.ticks() - 20100 watch() T.wait(150) say("a") say("foot") say("no") T.ok("not searched: three questions, as before", T.panel() == nil and U.my.reports[1].of == 3 and U.my.reports[1].right == 3)
  T.need("arrest").stop() radio() arrest() find() T.emit("player_spawned", {}) T.wait(250) T.ok("a load in the middle: no report about it afterwards", T.panel() == nil and not Q.busy())
end)


panelCase("the duty book", function()
  town(2) local my = book(nil, nil, ALL)
  T.ok("empty", T.says("Case 1") == "-") T.mark() T.press("Write my duty book into a file") T.ok("nothing to write", T.told("your duty book is empty"), T.notices())
  local c = radio() arrest() T.ok("an arrest", #my.list == 1 and my.list[1].what == c.kind.text and my.list[1].how == "arrest" and my.list[1].sum == paid() and my.list[1].day == T.need("S").day(), T.says("Case 1"))
  T.ok("in words", T.says("Case 1"):find("^today, %d%d:00: ") ~= nil and T.says("Case 1"):find("arrested, $" .. paid(), 1, true) ~= nil and T.says("Case 2") == "-", T.says("Case 1"))
  radio() off(260) T.ok("somebody who got away", my.list[2].how == "away" and my.list[2].sum == 0 and T.says("Case 1"):find("got away$") ~= nil, T.says("Case 1"))
  radio() T.press("Give up this call") T.ok("handed back: not in it", #my.list == 2)
  put(me(), 0, 0) calm("thief") use("Talk") say("shop") use("Talk") say("warn") T.ok("a calm call, decided right", my.list[3].how == "right" and my.list[3].sum > 0 and my.count.calm == 1, T.says("Case 1"))
  T.wait(350) calm("help") use("Talk") say("home") T.ok("one decided wrong", my.list[4].how == "mistake" and my.count.calm == 1, T.says("Case 1"))
  T.wait(350) sits[id(me())] = car() local x, who = traffic(1, 15) T.press("Stop the car ahead") U.stop.fault, U.stop.papers = "none", nil speed = 0 U.tick(vh.ticks()) sits[id(me())] = nil put(me(), 2.5, 15) U.tick(vh.ticks()) T.wait(60) say("wave")
  T.ok("a traffic stop", my.list[5] and my.list[5].what == "a traffic stop" and my.list[5].how == "right", T.says("Case 1")) T.ok("five rows, the latest first", T.says("Case 5"):find("arrested", 1, true) ~= nil, T.says("Case 5"))
  for i = 1, 30 do B.add("a test", "arrest", i) end T.ok("it keeps twenty", #my.list == 20 and my.list[20].sum == 30 and my.list[1].sum == 11, #my.list)
  local today = T.need("S").day() my.list[20].day, my.list[19].day, my.list[18].day = today - 1, today - 4, today + 3
  T.ok("yesterday, days ago, an older save", T.says("Case 1"):find("^yesterday") ~= nil and T.says("Case 2"):find("^4 days ago") ~= nil and T.says("Case 3"):find("^earlier") ~= nil, T.says("Case 2"))
  local good = true for _, d in ipairs({{2026, 1, 1}, {2026, 2, 28}, {2028, 2, 29}, {2026, 3, 1}, {2026, 12, 31}}) do      -- the day of stage.lua, there and back
    T.fake("CLOCK::GET_CLOCK_YEAR", d[1]) T.fake("CLOCK::GET_CLOCK_MONTH", d[2] - 1) T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", d[3])
    if B.date(T.need("S").day()) ~= string.format("%04d-%02d-%02d", d[1], d[2], d[3]) then good = false end
  end T.ok("the date in the file is the game's", good)
  local name, text T.fakeVh("write_file", function(a, b) name, text = a, b end) T.mark() T.press("Write my duty book into a file")
  T.ok("the file: twenty lines and a head", name == "duty-book.txt" and select(2, text:gsub("\n", "")) == 23 and text:find(" | a test | arrested | $30", 1, true) ~= nil and T.told("your last 20 cases are in duty-book.txt"), T.notices())
  T.fakeVh("write_file", function() error("disk full") end) T.mark() T.press("Write my duty book into a file") T.ok("it cannot be written: said, not broken", T.told("could not be written"), T.notices())
end)

panelCase("six awards", function()
  town() local my = book() T.ok("none yet", T.says("Awards") == "none yet", T.says("Awards"))
  local function award(what, name, set, bring) set() T.mark() bring() T.ok(what, T.told("Your standing goes up by 3") and T.says("Awards"):find(name, 1, true) ~= nil, T.notices()) end
  T.set("arrests", 8) radio() arrest() T.ok("nine arrests: not yet", T.says("Awards") == "none yet" and U.my.standing == 50) T.mark() radio() arrest() T.ok("the tenth: the first bar, standing 53", T.says("Awards") == "First bar" and U.my.standing == 53 and T.told("The first bar: ten arrests"), T.notices())
  T.mark() radio() arrest() T.ok("only once", not T.told("The first bar") and U.my.standing == 53)
  local chases = T.need("chases") T.later(function() T.set("chases", chases) end)
  award("five car chases", "Pursuit clasp", function() T.set("chases", 4) end, function() local c = radio() c.chase = true arrest() end)
  award("ten calm calls decided right", "Calm hand", function() my.count.calm = 9 end, function() put(me(), 0, 0) calm("missing") use("Talk") say("call") end)
  award("five perfect reports", "Clear pen", function() my.count.reports = 4 end, function() U.my.reports = {{at = 0, right = 3, pay = 100}, {at = 0, right = 2, pay = 100}} U.verdicts() end) T.ok("a report with a hole does not count", my.count.reports == 5, my.count.reports)
  local function shift(good, bad) U.begin() local x = U.shift() x.since, x.good, x.bad = vh.ticks() - 901000, good, bad U.finish() end
  shift(0, 0) T.ok("three stars: no award", not my.had.shift) award("a shift with five stars", "Model shift", function() end, function() shift(4, 0) end)
  award("fifty arrests", "Long service", function() T.set("arrests", 49) end, function() radio() arrest() end)
  T.ok("the row has all six", select(2, T.says("Awards"):gsub(",", "")) == 5, T.says("Awards"))
end)

panelCase("an old hand opens the book", function()
  town() local my = book() local chases = T.need("chases") T.later(function() T.set("chases", chases) end)
  T.set("arrests", 60) T.set("chases", 7) T.set("new", true, "=book") T.mark() B.open()
  T.ok("60 arrests, 7 chases: three awards without a note", T.says("Awards") == "First bar, Pursuit clasp, Long service" and T.notices() == "" and U.my.standing == 59, T.says("Awards") .. ", standing " .. U.my.standing)
  B.open() B.add("a test", "arrest", 1) T.ok("and never again", U.my.standing == 59 and T.notices() == "", T.notices())
end)

panelCase("the patrol car and the search in the game", function()
  if T.rehearsal then return T.skip("a real patrol car", "only in the game") end
  local delete, here, spawn, first = vh.delete, vh.native("ENTITY::GET_ENTITY_COORDS", me(), true), vh.spawn_ped, true
  local ahead = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", me(), {x = 1.5, y = 7.0, z = 0.0})
  local all = {} T.later(function() for _, e in ipairs(all) do if vh.native("ENTITY::DOES_ENTITY_EXIST", e) then delete(e) end end end)
  T.fakeVh("release", function() return true end)             -- deleted at the end of the case, after they were looked at
  T.fakeVh("spawn_ped", function(m, p, h) local e = spawn(m, first and {x = ahead.x, y = ahead.y, z = here.z + 1} or p, h) first = false all[#all + 1] = e return e end)
  local make = vh.spawn_vehicle T.fakeVh("spawn_vehicle", function(...) local e = make(...) all[#all + 1] = e return e end)
  T.later(function() if call() then T.need("close")() end T.need("Q").over("the test") T.need("arrest").stop() end)
  T.fake("PED::IS_PED_ON_FOOT", false) T.fake("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", true)      -- held at gunpoint, never cuffed by you
  T.slide("Armed suspects", 0) T.slide("Car chases", 0) T.toggle("Search whoever you arrest", true) T.toggle("Backup comes by patrol car", true) T.toggle("Calls with a witness", false)
  T.press("Call me now") if not call() then return T.fail("a real suspect", T.notices()) end
  local s, cars, began = call().suspect, T.need("C"), vh.ticks()
  T.press("Send backup (two officers)") T.till(6000, function() local u = cars.unit() return not u or u.state == "driving" end)
  local u = cars.unit() if not u then T.value("patrol car", "it did not start: " .. T.notices()) else
    local function far() return T.need("dist")(vh.native("ENTITY::GET_ENTITY_COORDS", u.car, true), here) end
    T.value("patrol car: placed at, m", string.format("%.0f, after %.1f s", far(), (vh.ticks() - began) / 1000))
    T.wait(1500) T.value("siren on, its sound", tostring(vh.native("VEHICLE::IS_VEHICLE_SIREN_ON", u.car)) .. ", " .. tostring(vh.native("VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON", u.car)))
    local top, least = 0, 1e9
    T.till(62000, function() if cars.unit() == u and u.state == "driving" then top, least = math.max(top, vh.native("ENTITY::GET_ENTITY_SPEED", u.car)), math.min(least, far()) end return cars.unit() ~= u or u.state == "there" or call() == nil end)
    T.value("patrol car: how far it is", string.format("%s after %.1f s, at most %.1f m/s, nearest %.0f m", u.state, (vh.ticks() - began) / 1000, top, least))
    T.game("both officers are out", u.state == "there" and #T.need("officers") == 2, u.state .. ", " .. #T.need("officers")) T.shot("patrol-car")
    if u.state == "there" then T.value("the officers after 3 s", (function() T.wait(3000) local t = {} for _, o in ipairs(T.need("officers")) do t[#t + 1] = string.format("%.0f m from the suspect", T.need("dist")(vh.native("ENTITY::GET_ENTITY_COORDS", o, true), vh.native("ENTITY::GET_ENTITY_COORDS", s, true))) end return table.concat(t, ", ") end)()) end
  end
  if not call() then return end
  vh.native("TASK::CUFF_PED", s) T.need("pay")(100, "a test")
  local from = vh.native("ENTITY::GET_ENTITY_COORDS", s, true) T.game("the search waits for you", T.need("Q").busy()) T.wait(3000)
  T.value("cuffed, and moved in 3 s, m", tostring(vh.native("TASK::IS_PED_CUFFED", s)) .. string.format(", %.1f", T.need("dist")(from, vh.native("ENTITY::GET_ENTITY_COORDS", s, true)))) T.shot("search-key")
end)

-- Every kind of call against every end that is not its own: you die, the game is loaded, a cell, a mission, the mod is switched off.
-- Nothing may go on, and nobody and nothing of it may stay ours: no marker, no question, no person, no car.
panelCase("every police call ends cleanly, however it ends", function()
  if not T.rehearsal then return T.skip("every police call ends cleanly, however it ends", "checked without the game") end
  town(3)
  local X, mine = T.need("X"), {}
  T.fakeVh("delete", function(e) let[id(e)] = true return true end)
  T.fakeVh("after", function(ms, fn) return after(ms >= 1500 and ms <= 6000 and 20 or ms, fn) end)      -- the moments in which somebody walks off
  local function myCar() local c = car() mine[id(c)] = true sits[id(me())] = c return c end
  local KINDS = {
    {"a suspect on foot", function() return radio() end},
    {"a car chase", function() T.slide("Car chases", 100) myCar() local c = radio() T.slide("Car chases", 0) return c and c.chase and c end},
    {"a suspect and your backup", function() local c = radio() T.press("Send backup (two officers)") T.till(1000, function() return #T.need("officers") > 0 end) return #T.need("officers") > 0 and c end},
    {"a calm call", function() T.wait(350) return calm("quarrel") end},
    {"a traffic stop", function() myCar() traffic(1, 15) T.press("Stop the car ahead") T.wait(60) return U.stop end},
    {"a call with a witness", function() T.toggle("Calls with a witness", true) run(function() X.begin{what = "bag", nature = "gives", wrong = false, innocent = false} end) return X.on() end},
  }
  local ENDS = {
    {"you die", function() dead[id(me())] = true tick() U.tick(vh.ticks()) T.emit("player_died", {}) dead[id(me())] = nil T.emit("player_spawned", {}) end},
    {"a load", function() T.emit("player_spawned", {}) end},
    {"a cell", function() T.emit("custody", {on = true, place = "x"}) T.wait(50) T.emit("custody", {on = false}) end},
    {"a mission", function() W.mission = true tick() U.tick(vh.ticks()) W.mission = nil end},
    {"the mod is switched off", function() T.need("halt")("the mod stops") T.need("arrest").stop() T.need("S").clear("stopped") end},      -- the last is what stage.lua does itself then
  }
  for _, k in ipairs(KINDS) do
    for _, e in ipairs(ENDS) do
      local name, from = k[1] .. ", " .. e[1], #got + 1
      dead, gone, sits, W.cars, W.driver, W.mission = {}, {}, {}, {}, {}, nil put(me(), 0, 0)
      if not k[2]() then T.fail(name .. ": it begins", T.notices()) else
        T.mark() e[2]() T.wait(50)
        local function left() local n = 0 for i = from, #got do if not let[id(got[i])] and not mine[id(got[i])] then n = n + 1 end end return n end
        T.till(700, function() return left() == 0 end)
        T.ok(name .. ": nothing goes on", call() == nil and U.case == nil and U.stop == nil and X.on() == nil and T.panel() == nil and marks == 0,
          (call() and "a call " or "") .. (U.case and "a calm call " or "") .. (U.stop and "a stop " or "") .. (X.on() and "a witness call " or "") .. (T.panel() and "a question " or "") .. marks .. " markers")
        T.ok(name .. ": everybody and everything is given back", left() == 0, left() .. " of " .. (#got - from + 1) .. " left")
      end
      T.need("halt")("the next one") T.need("arrest").stop() T.toggle("Calls with a witness", false) T.set("onDuty", false)
    end
  end
end)

-- The handcuffs that are seen (cuffs.lua): alone, and measured in the game on a man, a woman and you.
local OLD = setmetatable({case = panelCase}, {__index = T})      -- the same cases on the panel
load(vh.read_file("cuffs_test.lua"), "=cuffs_test.lua")()(OLD)

-- Newer subjects in files of their own. C: what the cases above use.
local C = {FLEE = FLEE, FIGHT = FIGHT, HANDS = HANDS, town = town, call = call, radio = radio, arrest = arrest, paid = paid, luck = luck, use = use, say = say, put = put, id = id, me = me, U = function() return U end, W = function() return W end, marks = function() return marks end, given = function(e) return let[id(e)] end}
function C.at(e) return at[id(e)] end
function C.far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
function C.armed(e) return armed[id(e)] end
function C.dead(e, no) dead[id(e)] = not no or nil end
function C.sit(e, c) sits[id(e)] = c end
C.calm, C.off, C.car, C.traffic, C.sits = calm, off, car, traffic, C.sit function C.uses() return uses end function C.pace(v) speed = v end
function C.outside(name, fn) panelCase(name, function() if not T.rehearsal then return T.skip(name, "checked without the game") end fn() end) end      -- many people one after the other: minutes in the game
load(vh.read_file("truth_test.lua"), "=truth_test.lua")()(OLD, C)
load(vh.read_file("charges_test.lua"), "=charges_test.lua")()(OLD, C)
load(vh.read_file("scene_test.lua"), "=scene_test.lua")()(OLD, C)
load(vh.read_file("known_test.lua"), "=known_test.lua")()(OLD, C)
load(vh.read_file("inquiry_test.lua"), "=inquiry_test.lua")()(OLD, C)
load(vh.read_file("arc_test.lua"), "=arc_test.lua")()(OLD, C)
load(vh.read_file("city_test.lua"), "=city_test.lua")()(OLD, C)
load(vh.read_file("radar_test.lua"), "=radar_test.lua")()(OLD, C)
load(vh.read_file("steps_test.lua"), "=steps_test.lua")()(OLD, C)
load(vh.read_file("turns_test.lua"), "=turns_test.lua")()(OLD, C)
load(vh.read_file("crew_test.lua"), "=crew_test.lua")()(OLD, C)
load(vh.read_file("front_test.lua"), "=front_test.lua")()(OLD, C)
-- Cases of real_test.lua, only in the real game; named here because the menu looks for their names in this file:
--   T.case("for real: the sobriety scenes")
--   T.case("for real: a suspect kneels")
--   T.case("for real: a driver gets out and in again")
--   T.case("for real: your backup obeys")
--   T.case("for real: the cars in the street")
load(vh.read_file("real_test.lua"), "=real_test.lua")()(OLD, C)
-- And of street_test.lua, on a road:
--   T.case("for real: the strip, four drives without and four with")
--   T.case("for real: ten places in the city")
--   T.case("for real: ten places in the country")
--   T.case("for real: how many patrols, day and night")
--   T.case("for real: three stars, cars across the road")
--   T.case("for real: catching up with somebody who runs")
--   T.case("for real: half a roadblock and the traffic")
--   T.case("for real: ten cars checked, twice each")
--   T.case("for real: a roadblock called off, they drive on")
load(vh.read_file("street_test.lua"), "=street_test.lua")()(OLD, C)
load(vh.read_file("lookout_test.lua"), "=lookout_test.lua")()(OLD, C)
load(vh.read_file("order_test.lua"), "=order_test.lua")()(OLD, C)
-- The cases of these files, named here because the menu looks for their names in this file only (tests/rounds_cases_test.py):
--   T.case("tackle: ")
--   T.case("spikes: ")
--   T.case("block: ")
--   T.case("check: ")
--   T.case("patrol: ")
load(vh.read_file("tackle_test.lua"), "=tackle_test.lua")()(OLD, C)
load(vh.read_file("spikes_test.lua"), "=spikes_test.lua")()(OLD, C)
load(vh.read_file("block_test.lua"), "=block_test.lua")()(OLD, C)
load(vh.read_file("check_test.lua"), "=check_test.lua")()(OLD, C)
load(vh.read_file("more_test.lua"), "=more_test.lua")()(setmetatable({case = C.outside}, {__index = OLD}), C)
