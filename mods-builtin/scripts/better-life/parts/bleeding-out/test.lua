-- Test of Bleeding out (docs/mod-tests.md). Everything it decides runs in a pretended world: you are not hurt, not held and not moved, nobody of the
-- street is touched, and only the test's money is paid. In the game two things more: you lie down for real for a few seconds and get up again, and
-- a real ambulance comes for you (it turns back before it drives off). Dying for real is a row of the page, "Test: the real end", never part of this.
local COP, ANNA, BEN, CARLA, DORA, CAR = 910001, 910002, 910003, 910004, 910005, 910006
local FACTORS, LIFE = "PED::_SET_PED_INDEXED_COMPONENT_FLOAT", "ENTITY::SET_ENTITY_HEALTH"
local me = "you"                                 -- in the pretended world: every script gets objects of its own for the same person
local cfg = T.need("cfg")
local w
-- The part sees a loss in one picture and takes its share in the next, when everybody has told what was theirs: pictures count here, not time.
local function pictures(count) for _ = 1, count or 4 do T.wait(20) end end
local function world(o)
  if T.get("down") then T.need("finish")("the next world begins", {calls = true}) end      -- while the one before still answers; else its floor holds the new one
  local was = {}
  for k, v in pairs(cfg) do was[k] = v end
  T.later(function() for k, v in pairs(was) do cfg[k] = v end end)
  cfg.on, cfg.minutes, cfg.grey, cfg.police, cfg.passers, cfg.press = true, 3, true, true, true, true
  cfg.friends, cfg.talk = false, false
  w = {life = 200, factor = 1.0, at = {[me] = {x = -1046.0, y = -600.0, z = 5.0}, [CAR] = {x = -1046.0, y = -600.0, z = 5.0}}, people = {}, stars = 0, mission = false, rows = {}, tasks = {}, poses = {}, free = {}, calls = {}}
  for k, v in pairs(o or {}) do w[k] = v end
  local mine = {}
  local function own(name, fn) mine[name] = fn end
  own("PLAYER::PLAYER_PED_ID", function() return w.nobody and 0 or me end)
  own("PLAYER::GET_PLAYER_WANTED_LEVEL", function() return w.stars end)
  own("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() w.stars = 0 end)
  own("PLAYER::IS_PLAYER_BEING_ARRESTED", function() return w.arrested == true end)
  own("PLAYER::SET_EVERYONE_IGNORE_PLAYER", function(_, on) w.ignored = on end)
  own("PLAYER::SET_POLICE_IGNORE_PLAYER", function(_, on) w.unseen = on end)
  own("ENTITY::DOES_ENTITY_EXIST", function(e) return e == me or w.at[e] ~= nil end)
  own("ENTITY::IS_ENTITY_DEAD", function(e) return e == me and w.life <= 0 or w.dead == e end)
  own("ENTITY::GET_ENTITY_COORDS", function(e) return w.at[e] or w.at[me] end)
  own("ENTITY::GET_ENTITY_HEALTH", function(e) return e == me and math.floor(w.life) or 200 end)
  own("ENTITY::GET_ENTITY_MAX_HEALTH", function() return 200 end)
  own(LIFE, function(e, v) if e == me then if v == 0 then w.factorAtDeath = w.factor end w.life = v end end)
  own(FACTORS, function(e, kind, v) if e == me then w.factor = v w.kinds = math.max(w.kinds or 0, kind) end end)
  own("ENTITY::FREEZE_ENTITY_POSITION", function(e, on) if e == me then w.held = on end end)
  own("ENTITY::GET_ENTITY_SPEED", function(e) return w.speed or 0.0 end)
  own("ENTITY::IS_ENTITY_IN_AIR", function() return w.air == true end)
  own("ENTITY::IS_ENTITY_IN_WATER", function() return w.wet == true end)
  own("ENTITY::GET_ENTITY_SUBMERGED_LEVEL", function() return w.deep or 0.0 end)
  own("MISC::HAS_BULLET_IMPACTED_IN_AREA", function() return w.shots == true end)
  own("PED::IS_PED_FLEEING", function(p) return w.flees == p end)
  own("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function(a) w.rays = (w.rays or 0) + 1 return w.blind ~= true and w.behind ~= a end)
  own("ENTITY::IS_ENTITY_A_MISSION_ENTITY", function(e) return w.staged == e end)
  own("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", function() return true end)
  own("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) w.at[e] = {x = p.x, y = p.y, z = p.z} w.moved = true end)
  own("FIRE::IS_ENTITY_ON_FIRE", function(e) return w.fire == e end)
  own("FIRE::STOP_ENTITY_FIRE", function() w.fire = nil end)
  own("PED::GET_VEHICLE_PED_IS_USING", function(e) return e == me and w.car or w.riding == e and CAR or 0 end)
  own("PED::_WARP_PED_OUT_OF_VEHICLE", function() w.car, w.out = nil, true end)
  own("PED::IS_PED_RAGDOLL", function(e) return e == me and w.limp == true end)
  own("PED::IS_PED_HUMAN", function() return true end)
  own("PED::GET_PED_RELATIONSHIP_GROUP_HASH", function(e) return w.group == e and vh.joaat("COP") or 1 end)
  T.fakeVh("go_limp", function(_, ms) w.limps = (w.limps or 0) + 1 if not w.loose then return false, "yours" end if not w.springs then w.limp = true vh.after(ms, function() w.limp = w.kept == true end) end return true end)
  own("PED::IS_PED_IN_COMBAT", function() return false end)
  own("PED::IS_PED_USING_SCENARIO_HASH", function(e, hash) return w.poses[e] == hash end)
  own("PED::IS_PED_USING_ANY_SCENARIO", function(e) return w.poses[e] ~= nil end)
  own("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", function(e, on) w.free[e] = not on end)
  own("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", function(e, hash) if not w.stiff then w.poses[e] = hash end end)
  own("TASK::CLEAR_PED_TASKS", function(e) w.poses[e] = nil end)
  own("TASK::CLEAR_PED_TASKS_IMMEDIATELY", function(e) w.poses[e] = nil end)
  own("TASK::TASK_GO_TO_ENTITY", function(e) w.tasks[e] = "comes" local p = w.at[me] w.at[e] = {x = p.x + 2, y = p.y, z = p.z} end)
  own("TASK::TASK_GO_TO_COORD_ANY_MEANS", function(e, to) w.tasks[e] = "walks" w.at[e] = {x = to.x, y = to.y, z = to.z} end)
  own("ENTITY::SET_ENTITY_HEADING", function() end)
  own("TASK::TASK_WANDER_STANDARD", function(e) w.tasks[e] = "wanders" end)
  own("VEHICLE::GET_PED_IN_VEHICLE_SEAT", function() return w.passenger and 0 or me end)
  own("VEHICLE::SET_VEHICLE_ENGINE_ON", function(_, on) w.engine = on end)
  own("VEHICLE::BRING_VEHICLE_TO_HALT", function() w.speed = 0.0 w.halted = true end)
  for _, name in ipairs({"WEAPON::SET_CURRENT_PED_WEAPON", "TASK::TASK_TURN_PED_TO_FACE_ENTITY", "TASK::TASK_LEAVE_ANY_VEHICLE", "PED::SET_PED_KEEP_TASK", "PAD::DISABLE_CONTROL_ACTION",
    "STREAMING::REQUEST_COLLISION_AT_COORD", "VEHICLE::STOP_BRINGING_VEHICLE_TO_HALT", "CLOCK::ADD_TO_CLOCK_TIME",
    "PED::_GET_FIRST_ENTITY_PED_IS_CARRYING", "PED::DROP_AMBIENT_PROP"}) do own(name, function() end) end
  local function answer(real)
    return function(name, ...)
      local f = mine[name]
      if not f then return real(name, ...) end
      w.calls[name] = (w.calls[name] or 0) + 1
      local args = table.pack(...)
      return f(table.unpack(args, 1, args.n))
    end
  end
  for _, part in ipairs({false, "=stage", "=aid"}) do
    local from = part or nil
    local real = T.need("n", from)
    T.set("n", answer(real), from)
    T.later(function() T.set("n", real, from) end)
  end
  do local C = T.need("care") local roll = C.roll C.roll = function() return w.kind and 0 or 1 end T.later(function() C.roll = roll end) end      -- does a passer-by press on the wound? Only where a case says so
  T.fakeVh("mission", function() return w.mission end)
  T.fakeVh("wait", function(ms) return vh.wait(ms >= 300 and ms // 4 or ms) end)      -- the dark on the way to a hospital: the same steps, a quarter of the time
  T.fakeVh("nearby_people", function() return w.people end)
  T.fakeVh("story_person", function(p) return w.story == p end)
  T.fakeVh("model_key", function(p) return p == COP and 0xC0B or 0xA11 end)
  T.fakeVh("model_name", function(k) return k == 0xC0B and "s_m_x_aa_police_00" or "a_m_y_aa_genpop_00" end)
  T.fakeVh("weapon", function() return 0x5595784F end)
  T.fakeVh("row_state", function(_, row) return true, w.rows[row] == true end)
  T.fakeVh("key_down", function() return w.key == true end)
  T.fakeVh("road_near", function(p) return {x = p.x + 12, y = p.y, z = 4}, 0 end)
  T.fakeVh("dim", function(v, _, text) w.dark = v if text and text ~= "" then w.caption = text end end)
  T.fakeVh("draw_rect", function(_, _, _, _, colour) w.veil, w.red, w.rest = colour & 0xFF, colour >> 24 & 0xFF, colour >> 8 & 0xFFFF end)
  w.parts = w.parts or {}
  local runs = T.need("runs")
  T.set("runs", function(part) return w.parts[part] == true end)
  T.later(function() T.set("runs", runs) end)
  T.later(function()                             -- first of all: stand up while this world still answers
    if T.get("down") then T.need("finish")("the case is over", {calls = true}) end
    T.set("armed", nil) T.set("last", nil) T.set("pending", 0) T.set("credit", 0) T.set("quietTill", 0)
  end)
  T.set("armed", nil) T.set("last", nil) T.set("pending", 0) T.set("credit", 0) T.set("quietTill", 0) T.set("custodyAt", -99999) T.set("arrestAt", -99999) T.set("economyAt", -99999)
  T.purse(1000, 0)
  T.need("arm")()                                -- its clock would come within half a second
  T.wait(60)
  T.mark()
end
local function hit(trueLoss) w.life = math.max(0, w.life - trueLoss * w.factor) end      -- as the game does it: with the factor it was told
local function down() return T.get("down") end
local function person(p, metres) w.at[p] = {x = w.at[me].x + metres, y = w.at[me].y, z = 5.0} w.people[#w.people + 1] = p end
local function goDown(o) world(o) hit(500) T.till(1000, function() return down() ~= nil end) T.wait(300) end
local function up() return down() == nil and w.held ~= true and w.factor ~= 0.0 and w.ignored ~= true and w.unseen ~= true end
T.case("starved, or dead with thirst: you go down as after a hit", function()
  world() T.emit("go_down", {from = "needs", why = "thirst"}) T.wait(300)
  T.ok("down, and alive", down() ~= nil and w.life > 0, tostring(w.life))
end)
local function long(name, fn) T.case(name, function() if T.rehearsal then fn() else T.skip(name, "checked without the game") end end) end

long("the guard", function()
  world()
  T.ok("a tenth of the damage, all 19 kinds", w.factor == 0.1 and w.kinds == 18, w.factor .. " up to kind " .. tostring(w.kinds))
  local before = w.calls[FACTORS]
  T.wait(1100)
  T.ok("said again twice a second", w.calls[FACTORS] >= before + 38, w.calls[FACTORS] - before)
  T.ok("the others are told the floor", (function() local c, v = T.sent("bleeding_out") return c > 0 and v.guard == true and v.floor == 20 and v.down == false end)())
  T.ok("the page says so", T.says("Ready") == "yes", T.says("Ready"))
end)
long("a hit costs what it always did", function()
  for _, k in ipairs({{"a shot", 30}, {"a fall", 90}, {"a punch", 7}, {"a car", 150}}) do
    world()
    hit(k[2]) pictures()
    T.near(k[1] .. " of " .. k[2], w.life, 200 - k[2], 9)
    T.ok(k[1] .. ": you are still on your feet", down() == nil)
  end
  world()
  for _ = 1, 5 do hit(20) T.wait(20) end
  pictures()
  T.near("a burst of five times 20", w.life, 100, 10)
end)
long("no single hit kills", function()
  for _, k in ipairs({{"a shot too many", 210}, {"a fall from a roof", 600}, {"a blast", 1500}, {"a truck", 1900}}) do
    world()
    hit(k[2])
    T.ok(k[1] .. ": alive after the game's share", w.life > 0, w.life)
    pictures()
    T.ok(k[1] .. ": down, not dead", down() ~= nil and w.life == 20, w.life)
  end
  world({life = 40})
  hit(5000) pictures()
  T.ok("far more than that stays the game's own death", w.life == 0 and down() == nil, w.life)
end)
long("what other parts take is no hit", function()
  world()
  for _ = 1, 10 do w.life = w.life - 2 T.emit("health_taken", {by = 2}) pictures(2) end
  pictures()
  T.near("ten times two of hunger and blood", w.life, 180, 1)
  w.life = w.life - 2 T.emit("health_taken", {by = 2}) hit(40) pictures()
  T.near("a shot in between counts in full", w.life, 138, 10)
  w.life = 20 T.emit("health_taken", {by = 118}) pictures()
  T.ok("bled down to the floor: you go down as well", down() ~= nil)
end)
long("when it keeps out", function()
  for _, k in ipairs({{"God mode", "God mode is on"}, {"Full damage proofs", "Full damage proofs is on"}}) do
    world({rows = {[k[1]] = true}})
    T.ok(k[1] .. ": the game's own factors", w.factor == 1.0 and T.get("armed") == nil, w.factor)
    T.ok(k[1] .. ": it says why", T.says("Ready"):find(k[2], 1, true) ~= nil, T.says("Ready"))
  end
  world()
  w.rows["Zero damage (all 19 damage types)"] = true w.factor = 0.0
  T.wait(1100)
  T.ok("Zero damage of the menu is left alone", w.factor == 0.0 and T.get("armed") == nil, w.factor)
  world({mission = true})
  T.ok("in a mission nothing is touched", w.factor == 1.0 and T.get("armed") == nil)
  w.mission = nil T.wait(600)
  T.ok("nor when it cannot be told", T.get("armed") == nil)
  world() T.emit("custody", {on = true, place = "yard"}) T.wait(600)
  T.ok("not in prison", w.factor == 1.0 and T.get("armed") == nil, T.says("Ready"))
  world() T.emit("own_arrest_state", {state = "driving"}) T.wait(600)
  T.ok("not under arrest", w.factor == 1.0 and T.get("armed") == nil, T.says("Ready"))
  world() cfg.on = false T.wait(600)
  T.ok("switched off: as in the game", w.factor == 1.0 and T.get("armed") == nil)
end)

long("lying on the ground", function()
  goDown({stars = 3})
  T.ok("held on the ground", w.held == true)
  T.ok("in a posture that lies", w.poses[me] == vh.joaat("lying_ground_passedout"), tostring(w.poses[me]))
  T.ok("nobody fights you any more", w.ignored == true and w.unseen == true)
  T.ok("no more damage", w.factor == 0.0, w.factor)
  w.life = 12 pictures(2)
  T.ok("and the health is held", w.life == 20, w.life)
  local line = T.till(2000, function() local l = T.task("bleeding-out") return l and l:find("4:5", 1, true) and l end) or T.task("bleeding-out")
  T.ok("five minutes at the top", line ~= nil and line:find("4:5", 1, true) ~= nil and line:find("You are bleeding out", 1, true) ~= nil, tostring(line))
  T.ok("the others are told", (function() local _, v = T.sent("bleeding_out") local _, l = T.sent("lies_down") return v ~= nil and v.down == true and l ~= nil and l.down == true end)())
  T.ok("nobody comes unasked", T.sent("uninvited") >= 1)
  local early, bright = w.veil, w.red
  down().left = 5000 T.wait(500)
  T.ok("the picture gets darker towards the end", w.veil > early + 60 and w.red < bright, early .. " to " .. w.veil .. ", red " .. bright .. " to " .. w.red)
  T.ok("red, never white", w.rest == 0 and w.red > 0, w.red .. " and " .. w.rest)
  T.ok("the stars stay until somebody finds you", w.stars == 3)
end)
long("shot by the police: they stop at once", function()
  world({stars = 2, blind = true}) person(COP, 12) hit(500)
  T.ok("the stars go, seen or not", T.till(2500, function() return w.stars == 0 end), w.stars)
  T.ok("and they call an ambulance", T.till(14000, function() return down() and down().called == "officer" end), tostring(down() and down().called))
  T.need("finish")("test", {heal = 0.3})
end)
long("somebody who only watches", function()
  T.set("WONT", 1) local phone = T.need("PHONE_TIME") T.set("PHONE_TIME", {2000, 2500}) T.later(function() T.set("PHONE_TIME", phone) end)
  goDown()
  person(ANNA, 5) person(BEN, 8)
  T.wait(4500)
  T.ok("nobody phones: not everybody does", down() ~= nil and down().called == nil and w.poses[ANNA] ~= vh.joaat("stand_cellphone"), tostring(down() and down().called))
  T.set("WONT", 0)
  person(CARLA, 6)
  T.ok("the next one does", T.till(20000, function() return down() and down().called == "passer-by" end), tostring(down() and down().called))
  T.need("finish")("test", {calls = true, heal = 0.3})
end)
long("in a car", function()
  goDown({car = CAR, speed = 20.0})
  T.ok("the car stops, the engine is off", w.halted == true and w.engine == false)
  T.ok("you stay in the seat", w.car == CAR and w.held ~= true and w.poses[me] == nil)
  T.need("finish")("test", {heal = 0.3})
  T.ok("afterwards it runs again", w.engine == true and up())
  goDown({car = CAR, passenger = true, speed = 20.0})
  T.ok("beside a driver the car drives on", w.halted == nil and w.engine == nil and down() ~= nil)
  goDown({car = CAR, air = true, speed = 40.0})
  T.ok("in the air: a moment to land", down() ~= nil and w.life == 20)
  T.wait(600) down().air = down().air - 9000 T.wait(1200)      -- ten seconds are up at once
  T.ok("then the game's own death", w.life == 0 and down() == nil, w.life)
end)
long("water and fire", function()
  world({wet = true, deep = 0.8}) hit(500) pictures()
  T.ok("in the water: the game's own death", w.life == 0 and w.factorAtDeath == 1.0, w.life)
  world({wet = true, deep = 0.1}) hit(500) pictures()
  T.ok("with wet feet: down", down() ~= nil)
  world({car = CAR, fire = CAR}) hit(500) pictures()
  T.ok("in a burning car: the game's own death", w.life == 0 and w.factorAtDeath == 1.0)
  world({fire = me}) hit(500) pictures()
  T.ok("on foot the flames go out", down() ~= nil and w.fire == nil)
end)

long("nobody comes", function()
  goDown()
  T.ok("nobody has seen you", (T.task("bleeding-out") or ""):find("Hold Space to give up", 1, true) ~= nil, tostring(T.task("bleeding-out")))
  down().left = 700
  T.wait(1100)
  T.ok("time over: dead by the game's own hand", w.life == 0 and w.factorAtDeath == 1.0, w.life)
  T.ok("and nothing of ours is left", up() and T.task("bleeding-out") == nil)
  T.wait(1500)
  T.ok("the guard waits for the new body", T.get("armed") == nil)
end)
long("giving up", function()
  goDown({key = true})
  T.wait(2000)
  T.ok("a key held since before does not count", down() ~= nil)
  w.key = false T.wait(100) w.key = true T.wait(700)
  T.ok("held for a moment: not yet", down() ~= nil and (T.task("bleeding-out") or ""):find("You let go", 1, true) ~= nil, tostring(T.task("bleeding-out")))
  T.wait(1000)
  T.ok("held for one and a half seconds: over", w.life == 0 and w.factorAtDeath == 1.0)
  goDown()
  T.press("Give up") T.wait(50)
  T.ok("the row does the same", w.life == 0 and up())
end)

long("an officer finds you", function()
  goDown({stars = 3})
  person(COP, 40) person(ANNA, 10)
  T.till(4000, function() return w.stars == 0 end)
  T.ok("the stars go", w.stars == 0 and T.told("An officer has found you"), T.notices())
  T.ok("and Police Supremacy hears how many there were", T.sent("wanted_hurt") == 1 and select(2, T.sent("wanted_hurt")).level == 3, T.sent("wanted_hurt"))
  T.ok("the officer comes, nobody else is needed", w.tasks[COP] == "comes" and w.tasks[ANNA] == nil)
  person(BEN, 12) person(CARLA, 30) w.rays = 0 local d = down() local looked = d.nextLook d.nextLook = 0 T.wait(300)
  T.ok("with the officer there nobody else is looked for: no ray through the world any more", d.nextLook > 0 and w.rays == 0 and w.tasks[BEN] == nil, w.rays .. " rays in one look" .. (d.called and ", called already" or ""))
  T.ok("and calls an ambulance", T.till(9000, function() return down() and down().called == "officer" end) and T.told("The police call an ambulance"), T.notices())
end)
long("the police who shot you", function()
  goDown({stars = 3, group = ANNA}) person(ANNA, 12)      -- an officer by the game's group only, the model says nothing
  T.ok("known as an officer all the same, and the stars go", T.till(3000, function() return w.stars == 0 end) and down().hunted ~= nil, w.stars)
  down().hunted = down().hunted - 5900 down().nextStop = 0      -- six seconds are up at once
  T.ok("six seconds later an ambulance is called, whoever comes close or not", T.till(2500, function() return down().called == "officer" end), tostring(down().called))
  w.stars = 3 down().nextStop = 0
  T.ok("the stars come back: gone again within a second or so", T.till(2500, function() return w.stars == 0 end) and down() ~= nil, w.stars)
end)
-- First aid by officers (aid.lua). The roll is put there by the case: 0 always holds, .999 always fails.
local KNEEL, WATCHES = vh.joaat("kneel_inspect_ground"), vh.joaat("stand_guard_unarmed")
local function aided(roll, o, v)                 -- down with an officer beside you who has called; their hands are on the wound
  T.emit("wounds", v or {count = 1, bleed = 1.5, name = "Gunshot wound, left thigh", zone = "thigh", part = "leg", cause = "pistol"}) T.wait(50)
  local F = T.get("F", "=aid") local real, takes, again = F.roll, F.TAKES, F.AGAIN
  F.roll, F.TAKES, F.AGAIN = function() return roll end, 100, 200
  T.later(function() F.roll, F.TAKES, F.AGAIN = real, takes, again T.emit("wounds", {count = 0, bleed = 0}) end)
  goDown(o) person(COP, 6)
  T.need("called")(down(), "officer", vh.ticks()) down().askAt = vh.ticks() + 600000      -- the ambulance is not what is looked at here
  T.wait(150) if down().care then down().care.look = 0 end
  T.till(w.car and 600 or 4000, function() return w.poses[COP] == KNEEL end) T.mark()
  return down()
end
local function pace() return down() and T.need("care").tick(down(), vh.ticks()) end      -- how fast your time runs
long("first aid: held, slowed, failed", function()
  local d = aided(0)
  T.ok("the officer who called kneels beside you", w.poses[COP] == KNEEL and d.officer ~= nil and d.officer.ped == COP)
  T.ok("held", T.till(3000, function() return d.care.state == "held" end), tostring(d.care.state))
  T.ok("and your time stands still", (function() T.wait(300) local before = d.left T.wait(600) return d.left == before and pace() == 0 end)()) T.ok("the line says so", (T.task("bleeding-out") or ""):find("They hold the bleeding", 1, true) ~= nil, tostring(T.task("bleeding-out")))
  local k, v = T.sent("first_aid_state") T.ok("the others hear of it", k > 0 and v.state == "held" and v.who == "player" and v.name == "Gunshot wound, left thigh")
  T.need("finish")("test", {heal = .3}) T.wait(50) T.ok("the end is said, the officer is free", select(2, T.sent("first_aid_state")).state == "over" and w.free[COP] == true and w.poses[COP] == nil and up())
  d = aided(.8) local F = T.get("F", "=aid")
  local hold, slow = F.odds{zone = "thigh", part = "leg", cause = "pistol", lost = .9, who = "officer", bandage = true} T.ok("the number lies between", .8 > hold and .8 < hold + slow, hold .. " and " .. slow)
  T.till(3000, function() return d.care.state == "slowed" end) local by = pace()
  T.ok("slowed: less than half", d.care.state == "slowed" and by == .4, by)
  T.till(3000, function() return d.care.tries == 2 end) T.wait(600) T.ok("one more try, no third", d.care.tries == 2 and d.care.state == "slowed", d.care.tries .. " " .. d.care.state)
  d = aided(.999) T.till(5000, function() return d.care.tries == 2 end) by = pace()
  T.ok("failed twice: it goes on as ever", d.care.state == "failed" and by == 1, by) d.left = 300 T.wait(700) T.ok("and ends as ever", w.life == 0 and up())
end)
long("first aid: who helps, and what stops them", function()
  goDown({stars = 1}) person(COP, 6) person(ANNA, 9) person(BEN, 7)
  do local H = T.get("H", "=aid") local was = H.isCop H.isCop = function(p) return p ~= BEN end T.later(function() H.isCop = was end) end
  T.need("called")(down(), "officer", vh.ticks()) down().askAt = vh.ticks() + 600000
  T.ok("one kneels, one keeps watch", T.till(6000, function() return w.poses[COP] == KNEEL and w.poses[ANNA] == WATCHES end), tostring(#down().people)) T.ok("the passer-by is not made to", w.poses[BEN] ~= KNEEL)
  w.dead = COP T.ok("the first one dies: the other one kneels", T.till(4000, function() return w.poses[ANNA] == KNEEL end)) w.at[ANNA], w.people, w.dead = nil, {}, nil w.at[COP] = nil T.wait(300)
  T.ok("nobody is left: your time runs on", down() ~= nil and pace() == 1)
  local d = aided(0) T.till(3000, function() return d.care.state == "held" end) w.people = {} w.dead = COP T.wait(300) local by = pace()
  T.ok("held, and they are gone: the dressing still slows it", by == .4, by)
  d = aided(0) T.till(3000, function() return d.care.state == "held" end) w.mission = true T.wait(900) T.ok("a mission: all is given back", up() and w.free[COP] == true)
  d = aided(0) T.need("loaded")() T.wait(50) T.ok("a load: nothing of it goes on", down() == nil and T.task("bleeding-out") == nil)
  d = aided(0) w.nobody = true T.wait(400) T.ok("somebody else is played", down() == nil and w.free[COP] == true) w.nobody = nil
  d = aided(0, {car = CAR}) T.ok("in the seat nobody kneels, and it runs on", w.poses[COP] ~= KNEEL and pace() == 1)
end)
long("first aid: hunger, and the ambulance that is on its way already", function()
  world() T.emit("go_down", {from = "needs", why = "thirst"}) T.wait(300) person(COP, 6) T.need("called")(down(), "officer", vh.ticks()) down().askAt = vh.ticks() + 600000
  T.till(4000, function() return w.poses[COP] == KNEEL end) T.wait(300) T.ok("no blood: only a picture", down().care.state == "scene" and pace() == 1, tostring(down().care.state))
  goDown({parts = {hospital = true}}) T.emit("aid_handover", {id = "x:1", way = "hospital", state = "coming"}) T.wait(400)
  T.ok("no second ambulance is asked for", down().aid.id == "x:1" and down().aid.state == "coming" and down().called == "officer" and T.sent("hospital_ask") == 0)
  T.emit("hospital_state", {id = "x:1", state = "loading"}) T.wait(300) T.ok("the medics are here: the clock stands", down().still == true)
  T.emit("hospital_state", {id = "x:1", state = "driving"}) T.wait(300) T.ok("and they take you along", up())
end)
local function pressed(roll, v, o)               -- down, a passer-by has phoned, and one of them kneels down
  T.emit("wounds", v or {count = 1, bleed = 1.5, name = "Gunshot wound, left thigh", zone = "thigh", part = "leg", cause = "pistol"}) T.wait(50)
  local F = T.get("F", "=aid") local real, takes = F.roll, F.TAKES F.roll, F.TAKES = function() return roll end, 100
  T.later(function() F.roll, F.TAKES = real, takes T.emit("wounds", {count = 0, bleed = 0}) end)
  o = o or {} if o.kind == nil then o.kind = true end goDown(o) person(ANNA, 5) person(BEN, 6)
  local d = down() d.nextLook = 0 T.till(2500, function() return #d.people == 2 and d.people[1].there end)
  T.need("called")(d, "passer-by", vh.ticks()) d.askAt = vh.ticks() + 600000 T.mark()
  T.till(1500, function() return d.press and (d.press.no or d.press.hands and d.press.tries > 0) end)
  return d
end
local function kneeling() return (w.poses[ANNA] == KNEEL and 1 or 0) + (w.poses[BEN] == KNEEL and 1 or 0) end
long("a passer-by presses on the wound: one, once, and less good than an officer", function()
  local F = T.get("F", "=aid") local worse = true
  for zone in pairs(F.HOLD) do
    local part = ({head = "head", neck = "head", chest = "chest", belly = "belly", thigh = "leg", calf = "leg", foot = "leg"})[zone] or "arm"
    local h1, s1 = F.odds{zone = zone, part = part, who = "officer", bandage = true} local h2, s2, f2 = F.odds{zone = zone, part = part, who = "passer"}
    if h2 >= h1 * .75 or h2 + s2 >= h1 + s1 or math.abs(h2 + s2 + f2 - 1) > .001 or (part == "chest" or part == "belly") and h2 ~= 0 then worse = false end
  end
  T.ok("worse than an officer in every zone, and on the trunk nothing is held", worse) T.ok("head and neck are left alone", not F.may{zone = "neck"} and not F.may{part = "head"} and F.may{zone = "hand"} and F.may{part = "chest"} and F.may{})
  local d = pressed(0) T.ok("one kneels, not two", d.press.q ~= nil and w.poses[d.press.q.ped] == KNEEL, kneeling()) T.ok("held", d.press.state == "held" and pace() == 0, tostring(d.press.state))
  local k, v = T.sent("known_add") T.ok("you remember them", k == 1 and v.note:find("pressed on your wound", 1, true) ~= nil or d.found == d.press.q, k)
  local who = d.press.q.ped T.wait(700) T.ok("one attempt", d.press.tries == 1) d.press.since = d.press.since - 60000 T.wait(300)
  T.ok("a minute is over: they go, the other one stays", d.press.q == nil and w.free[who] == true and w.poses[who] == nil and #d.people == 1 and pace() == .4, #d.people)
  d = pressed(.999) T.ok("it fails, and time runs on", d.press.state == "failed" and pace() == 1 and d.press.tries == 1, tostring(d.press.state))
  d = pressed(0, {count = 1, bleed = 1, name = "Gunshot wound, lung", zone = "chest", part = "chest", cause = "pistol"}) T.ok("the trunk: slowed at best", d.press.state == "slowed" and pace() == .4, tostring(d.press.state))
end)
long("a passer-by presses on the wound: when not, and when they stop", function()
  local d = pressed(0, {count = 1, bleed = 1, name = "Gunshot wound, neck", zone = "neck", part = "head"}) T.ok("not at the neck", d.press.no == true and d.press.q == nil)
  d = pressed(0, {count = 1, bleed = 1, name = "x", zone = "thigh", part = "leg", passer = true}) T.ok("not where one has tried already", d.press.no == true)
  d = pressed(0, nil, {kind = false}) T.ok("mostly nobody dares", d.press.no == true and d.press.q == nil and #d.people == 2)
  for _, e in ipairs({{"shots", function() w.shots = true end}, {"stars", function() w.stars = 2 cfg.police = false end}, {"the switch", function() cfg.press = false end}, {"the medics", function(x) x.aid = {state = "working", way = "hospital", workAt = vh.ticks(), at = vh.ticks(), tries = 0} end}}) do
    d = pressed(0) local who = d.press.q and d.press.q.ped e[2](d) T.wait(300)
    T.ok(e[1] .. ": they go", who ~= nil and d.press.q == nil and w.free[who] == true and w.poses[who] == nil) w.shots = nil
  end
  d = pressed(0) local who = d.press.q.ped person(COP, 6) d.officer = T.need("come")(d, COP, vh.ticks(), true) T.wait(600)
  T.ok("an officer takes over, and what was won stays", d.press.q == nil and w.free[who] == true and d.care ~= nil and d.care.state == "held", d.care and tostring(d.care.state))
  d = pressed(0) who = d.press.q.ped T.need("loaded")() T.wait(50) T.ok("a load: over", down() == nil and T.task("bleeding-out") == nil)
end)
long("passers-by", function()
  local phone = T.need("PHONE_TIME") T.set("PHONE_TIME", {2000, 2500}) T.later(function() T.set("PHONE_TIME", phone) end)
  T.set("WONT", 0)
  goDown({stars = 1})
  person(ANNA, 12) person(BEN, 8) person(CARLA, 15) person(DORA, 20) person(COP, 200)
  w.people[#w.people] = nil                      -- the officer is far away
  T.till(4000, function() return #down().people == 3 end)
  T.ok("three come closer, no more", #down().people == 3 and w.tasks[DORA] == nil, #down().people)
  do local k, v = T.sent("person_held") T.ok("the other mods hear that they are taken", k >= 3 and k % 3 == 0 and v.on == true and v.from == "bleeding-out", k .. " times") end
  T.ok("the nearest one phones", T.till(5000, function() return w.poses[BEN] == vh.joaat("stand_cellphone") end), tostring(w.poses[BEN]))
  T.ok("the stars are still there", w.stars == 1)
  T.ok("after a while an ambulance is called, and the stars go", T.till(14000, function() return down().called == "passer-by" end) and w.stars == 0, tostring(down().called))
  T.mark() T.need("finish")("test", {calls = true, heal = 0.3})
  T.ok("everybody goes on with their own life", w.tasks[ANNA] == "wanders" and w.tasks[BEN] == "wanders" and w.free[BEN] == true and w.poses[BEN] == nil)
  do local k, v = T.sent("person_held") T.ok("and is free for the other mods again", k == 3 and v.on == false, k .. " times") end
  goDown()
  person(ANNA, 12) person(BEN, 8)
  T.emit("person_held", {who = tostring(BEN), from = "another mod", on = true}) down().nextLook = 0 T.wait(700)
  T.ok("somebody another mod holds just now is left to it", #down().people == 1 and down().people[1].ped == ANNA and w.tasks[BEN] == nil, #down().people)
  T.emit("person_held", {who = tostring(BEN), from = "another mod", on = false})
  goDown()
  person(ANNA, 12) person(BEN, 14) w.story = ANNA w.staged = BEN person(CARLA, 40)
  down().nextLook = 0 T.wait(700)
  T.ok("nobody of the story, of other mods, or from too far away", #down().people == 0, #down().people)
  w.story, w.staged, w.blind = nil, nil, true down().nextLook = 0 T.wait(600)
  T.ok("nor without seeing you", #down().people == 0)
  cfg.passers = false w.blind = nil down().nextLook = 0 T.wait(600)
  T.ok("nor with the switch off", #down().people == 0)
end)
long("a friend with you, and somebody who talks to you", function()
  world() cfg.friends = true
  local talk = vh.talk T.fakeVh("talk", function(o) o.ped = nil return talk(o) end)      -- a pretended person has no place on the screen
  local n = 1 local id = vh.on("with_ask", function() vh.emit("with", {from = "friends", kind = "friend", n = n, names = n > 0 and {"Rosa"} or {}}) end) T.later(function() vh.off(id) end)
  hit(500) T.till(1000, function() return down() ~= nil end)
  T.wait(400) T.ok("your friend needs a moment", down().called == nil) down().since = down().since - 3500
  T.ok("nobody of the street there: your friend phones", T.till(7000, function() return down().called == "friend" end) and T.told("Rosa calls an ambulance"), tostring(down().called))
  T.mark() T.need("finish")("saved", {saved = true}) T.wait(60)
  T.ok("the diary knows it", T.sent("diary_line") == 1 and select(2, T.sent("diary_line")).text == "Rosa stayed with you when you bled")
  do
    local k, v = T.sent("news")
    T.ok("and the paper: a life saved", k == 1 and v.kind == "people" and v.from == "bleeding-out" and v.text:find("was found in time", 1, true) ~= nil, k .. ": " .. tostring(v and v.text))
    world() hit(500)
    if T.ok("down once more", T.till(1000, function() return down() ~= nil end)) then
      down().aid = {tries = 0, way = "hospital"}
      T.mark() T.need("finish")("saved", {saved = true}) T.wait(60)
      T.ok("Hospital carried you: it tells of its patients itself, no second line", T.sent("news") == 0, T.sent("news"))
    end
  end
  n = 0 world() cfg.friends = true cfg.talk = true person(ANNA, 12) hit(500) T.till(1000, function() return down() ~= nil end)
  T.ok("somebody asks whether you hear them", T.till(12000, function() return T.panel() ~= nil end) and T.panel().text:find("Can you hear me", 1, true) ~= nil, T.panel() and T.panel().text)
  local left = down().left down().left = left - 60000 left = down().left T.answer("a") T.wait(100)
  T.ok("you answer: 20 seconds more", down().left - left > 19000 and down().left - left <= 20000, down().left - left)
  T.ok("the second time not before a while", T.panel() == nil)
  T.need("called")(down(), "passer-by", vh.ticks()) T.mark() T.need("finish")("saved", {saved = true}) T.wait(60)
  local k, v = T.sent("known_add") T.ok("you know who called", k == 1 and v.note == "called the ambulance for you" and #v.name > 1, k)
end)
long("the one on the phone goes away", function()
  local phone = T.need("PHONE_TIME") T.set("PHONE_TIME", {2000, 2500}) T.later(function() T.set("PHONE_TIME", phone) end)
  goDown()
  person(ANNA, 8) person(BEN, 12)
  T.till(5000, function() return w.poses[ANNA] == vh.joaat("stand_cellphone") end)
  w.dead = ANNA
  T.ok("the next one phones", T.till(6000, function() return w.poses[BEN] == vh.joaat("stand_cellphone") end), tostring(w.poses[BEN]))
  T.ok("and calls", T.till(14000, function() return down().called ~= nil end))
end)

local function called() T.need("called")(down(), "passer-by", vh.ticks()) T.wait(1200) end
long("the voice on the emergency line", function()
  goDown() called()
  local d = down() d.aid.id = "x:1" d.left = 60000
  T.emit("aid_line", {id = "somebody else", what = "press"}) T.wait(60)
  T.ok("only that of your own ambulance", d.online == nil)
  for _ = 1, 5 do T.emit("aid_line", {id = "x:1", what = "press"}) T.wait(40) end
  T.ok("ten seconds more for each, three times at the most", d.online == 3 and d.left > 80000 and d.left <= 90000, d.left)
end)
long("the short way", function()
  goDown() called()
  local a = down().aid
  T.ok("without Hospital and City services", a ~= nil and a.way == "short" and a.state == "waiting")
  local left = down().left
  T.wait(2000)
  T.ok("the clock stands", down().left == left)
  T.ok("twenty to thirty seconds", a.due - vh.ticks() > 15000 and a.due - vh.ticks() < 30000, a.due - vh.ticks())
  a.due = 0
  T.ok("then you are at a hospital", T.till(9000, function() return down() == nil end) and T.need("S").far(w.at[me], {x = -1046.4, y = 908.8}) < 40, string.format("%.0f %.0f", w.at[me].x, w.at[me].y))
  T.ok("healed, free, and paid", w.life == 200 and up() and T.told("You have been treated"), T.notices())
  T.ok("the dark goes", w.dark == 0, tostring(w.dark))
end)
long("the short way with Injuries", function()
  goDown({parts = {injuries = true}}) called()
  down().aid.due = 0
  T.ok("Injuries does the way, the wounds and the bill", T.till(3000, function() return T.sent("clinic_take") == 1 end) and select(2, T.sent("clinic_take")).fee == 220)
  T.emit("clinic_done", {ok = true, name = "Vice City Hospital", price = 500}) T.wait(400)
  T.ok("and you are up again", up() and w.moved == nil and w.life == 200, w.life)
end)
long("the ambulance of Hospital", function()
  goDown({parts = {hospital = true, ["city-services"] = true}, stars = 2}) called()
  local c, v = T.sent("hospital_ask")
  T.ok("it is asked, and told that you lie there", c == 1 and v.lying == true and v.who == "player" and w.stars == 0, c)
  local id = v and v.id
  T.emit("hospital_state", {id = "somebody else", state = "driving"}) T.wait(60)
  T.ok("the case of somebody else changes nothing", down() ~= nil)
  T.emit("hospital_state", {id = id, state = "coming"}) T.wait(300)
  T.ok("on its way", (T.task("bleeding-out") or ""):find("An ambulance is on its way", 1, true) ~= nil, tostring(T.task("bleeding-out")))
  local left = down().left
  T.wait(1000)
  T.ok("the clock runs until they are there", down().left < left)
  T.emit("hospital_state", {id = id, state = "loading"}) T.wait(300)
  left = down().left
  w.life = 120 T.wait(1000)
  T.ok("while they look after you it stands, and what they heal stays", down().left == left and w.life == 120, w.life)
  T.emit("hospital_state", {id = id, state = "lifting"}) T.wait(600)
  T.ok("for the lift you are free, and nothing holds you again", w.held == false and w.poses[me] == nil and down() ~= nil)
  T.emit("hospital_state", {id = id, state = "driving"}) T.wait(600)
  T.ok("on the ride it is over", up() and w.life == 120 and w.factor == 0.1, w.factor)
  T.emit("hospital_state", {id = id, state = "over"}) T.wait(300)
  T.ok("the end of the ride changes nothing", down() == nil and w.life == 120)
end)
long("no ambulance gets through", function()
  goDown({parts = {hospital = true}}) called()
  for i = 1, 3 do
    local _, v = T.sent("hospital_ask")
    T.emit("hospital_state", {id = v.id, state = "none"})
    T.wait(100) if i == 1 then T.ok("not at once: three seconds later", down().askAt - vh.ticks() > 2000 and T.sent("hospital_ask") == 1) end down().askAt = 0 T.wait(400)
  end
  T.ok("asked three times, then the short way", T.sent("hospital_ask") == 3 and down().aid.way == "short", T.sent("hospital_ask"))
  goDown({parts = {hospital = true}}) called()
  down().aid.at = down().aid.at - 2300 T.wait(700)
  T.ok("no answer counts as nobody", down().aid.tries >= 1)
  goDown({parts = {hospital = true}}) called()
  local patience = T.need("PATIENCE") T.set("PATIENCE", 600) T.later(function() T.set("PATIENCE", patience) end)
  local _, v = T.sent("hospital_ask")
  T.emit("hospital_state", {id = v.id, state = "coming"}) T.wait(1100)
  T.ok("too long on its way: it turns back, the short way", T.sent("hospital_stop") >= 1 and (down() == nil or down().aid.way == "short"))
  T.ok("and you get there", T.till(9000, function() return down() == nil end) and w.life == 200)
end)
long("your body lies loose, and stays so", function()
  goDown({loose = true, kept = true}) T.wait(700)
  T.ok("down at once, in no posture and not held to the place", down() ~= nil and w.limp == true and w.held ~= true and w.poses[me] == nil and w.limps == 1, w.limps) down().limpAt = down().limpAt - 2500
  T.ok("said again before the game would let you get up", T.till(6000, function() return w.limps >= 2 end) and w.limp == true)
  w.kept, w.limp = false, false local k = w.limps
  T.ok("up all the same: down again at once", T.till(2500, function() return w.limps > k and w.limp == true end), w.limps)
  goDown({loose = true, springs = true})
  T.ok("the body never lies: the posture instead", T.till(9000, function() return w.poses[me] ~= nil end) and w.held == true and down().limp == false)
  goDown({loose = true, kept = true}) T.wait(700) w.life = 200 T.wait(300)
  T.ok("health filled: nothing holds you", down() == nil and w.held ~= true)
end)
long("the ambulance of City services", function()
  goDown({parts = {["city-services"] = true}, car = CAR}) called()
  local c, v = T.sent("service_ask")
  T.ok("it is asked", c == 1 and v.kind == "ambulance", c)
  T.emit("service_state", {id = v.id, state = "coming"}) T.wait(100)
  T.emit("service_state", {id = v.id, state = "here"}) T.wait(800)
  T.ok("they get you out of the seat, and you lie on the ground", w.car == nil and w.held == true and w.poses[me] ~= nil)
  T.ok("they take their time", down().aid.state == "working") down().aid.workAt = down().aid.workAt - 6500
  T.ok("treated, thanked, and on to a hospital", T.till(12000, function() return T.sent("service_done") >= 1 end) and T.sent("ambulance") >= 1)
  T.ok("healed there", T.till(9000, function() return down() == nil end) and w.life == 200 and up())
end)
long("an ambulance of your own", function()
  goDown() w.life = 200 T.wait(100)
  T.ok("health filled by a row of the menu: you get up", up() and w.life == 200)
  goDown() T.emit("ambulance", {}) T.wait(700)
  T.ok("medics somebody else sent: you get up", up() and w.life >= 120, w.life)
end)

long("every other end leaves nothing behind", function()
  local ends = {
    {"a mission begins", function() w.mission = true end}, {"God mode", function() w.rows["God mode"] = true end}, {"the switch", function() cfg.on = false end},
    {"custody", function() T.emit("custody", {on = true}) end}, {"another character", function() w.nobody = true end},
  }
  for _, e in ipairs(ends) do
    goDown({parts = {hospital = true}}) called()
    person(ANNA, 5)
    e[2]() T.wait(620)
    T.ok(e[1] .. ": up again and free", down() == nil and w.held ~= true and w.ignored ~= true and w.unseen ~= true and T.task("bleeding-out") == nil)
    T.ok(e[1] .. ": the ambulance turns back", T.sent("hospital_stop") >= 1)
    if e[1] ~= "another character" then T.ok(e[1] .. ": the game's own damage, and some health", w.factor == 1.0 and w.life >= 60, w.factor .. ", " .. w.life) end
  end
  goDown() T.emit("player_spawned", {}) T.wait(300)
  T.ok("a load: nothing is held, nothing is healed", down() == nil and w.held == false and w.ignored == false and w.life == 20)
  world() T.till(1500, function() return w.factor < 1.0 end)
  T.ok("the guard is on", w.factor < 1.0, w.factor)
  T.emit("player_spawned", {why = "switch"}) T.wait(20)
  T.ok("somebody else is played: the body you leave has the game's own damage", w.factor == 1.0, w.factor)
  goDown() T.emit("player_died", {}) T.wait(300)
  T.ok("the game's own death on the way: over", down() == nil and T.task("bleeding-out") == nil)
end)
long("the game's own death while you lie there: what was ours is given back", function()
  goDown()
  T.ok("held and unseen while you lie", down() ~= nil and w.held == true and w.ignored == true and w.unseen == true, tostring(w.held) .. " " .. tostring(w.ignored))
  w.life = 0 T.wait(600)                          -- the game kills you all the same: a fire, a fall with the body
  T.ok("over: everybody sees you again, and nothing holds the body", down() == nil and w.ignored == false and w.unseen == false and w.held == false, "ignored " .. tostring(w.ignored) .. ", unseen " .. tostring(w.unseen) .. ", held " .. tostring(w.held))
  goDown() person(ANNA, 10) T.till(4000, function() return #down().people == 1 end) T.mark() T.emit("player_died", {}) T.wait(300)
  T.ok("the same when the game says so first", down() == nil and w.ignored == false and w.unseen == false and w.held == false, "ignored " .. tostring(w.ignored) .. ", held " .. tostring(w.held))
  T.ok("and whoever came to help walks on: the world is the same", w.tasks[ANNA] == "wanders" and w.free[ANNA] == true and T.sent("person_held") == 1, tostring(w.tasks[ANNA]) .. ", free " .. tostring(w.free[ANNA]))
  goDown({rows = {["Everyone ignores you"] = true, ["Police ignore you"] = true}}) w.life = 0 T.wait(600)
  T.ok("the menu's own switches stay on then, too", down() == nil and w.ignored == true and w.unseen == true)
end)
long("the Hospital part goes silent while it carries you", function()
  local function carried()
    goDown({parts = {hospital = true}}) called()
    local _, v = T.sent("hospital_ask")
    T.emit("hospital_state", {id = v.id, state = "loading"}) T.wait(300)
    T.emit("hospital_state", {id = v.id, state = "lifting"}) T.wait(600)
    return down() ~= nil and down().away == true and down().aid.state == "carried"
  end
  T.ok("it carries you", carried())
  T.wait(600)
  T.ok("as long as it runs, it has you", down() ~= nil and down().aid.way == "hospital")
  w.parts.hospital = false
  T.ok("switched off in the middle: the short way takes over", T.till(3000, function() return down() == nil or down().aid.way == "short" end))
  T.ok("and you get to a hospital, healed and free", T.till(9000, function() return down() == nil end) and w.life == 200 and up(), w.life)
  T.ok("it carries you again", carried())
  down().aid.heardAt = vh.ticks() - 119000 T.wait(600)
  T.ok("two minutes are not over: it still has you", down() ~= nil and down().aid.way == "hospital")
  down().aid.heardAt = vh.ticks() - 121000
  T.ok("no word for two minutes: the short way as well", T.till(9000, function() return down() == nil end) and w.life == 200 and up(), w.life)
end)
long("the bill of the short way: from the account when the wallet does not hold it", function()
  goDown() called() T.purse(50, 5000) T.mark()
  down().aid.due = 0
  T.till(9000, function() return down() == nil end) T.wait(1500)
  T.ok("the account holds it, but its switch is off (as it is at first): the account is left alone", cfg.account == false and T.purse() == 0 and select(2, T.purse()) == 5000 and T.told("the rest is written off"), "$" .. T.purse() .. " and $" .. tostring(select(2, T.purse())))
  cfg.account = true T.later(function() cfg.account = false end)
  goDown() called() T.purse(50, 5000) T.mark()
  down().aid.due = 0
  T.till(9000, function() return down() == nil end)
  T.till(4000, function() return select(2, T.purse()) == 5000 - 220 end) T.wait(1200)
  T.ok("$220 from the account, once, the wallet is left alone", T.purse() == 50 and select(2, T.purse()) == 5000 - 220 and T.told("Paid from your account"), "$" .. T.purse() .. " and $" .. tostring(select(2, T.purse())) .. ", " .. T.notices())
  goDown() called() T.purse(50, 100) T.mark()
  down().aid.due = 0
  T.till(9000, function() return down() == nil end) T.wait(300)
  T.ok("neither holds it: what the wallet has, the rest is written off, as it was", T.purse() == 0 and select(2, T.purse()) == 100 and T.told("the rest is written off"), "$" .. T.purse() .. ", " .. T.notices())
end)
long("the part of the bill the wallet has is refused: nothing is written off, the whole bill waits", function()
  goDown() T.need("finish")("test", {heal = 0.3})
  local B, refuse = T.need("bills"), true
  T.later(function() local l = B.list() for i = #l, 1, -1 do l[i] = nil end vh.store.set("bleeding-out.bills", nil) end)
  T.fakeVh("cash_take", function(...) if refuse then return false, "the save is protected" end return vh.cash_take(...) end)
  T.purse(50, 0) local text = T.need("charge")("first aid", 220)
  T.ok("nothing taken, all of it waits", T.purse() == 50 and B.open() == 1 and B.list()[1].sum == 220 and text:find("waits: the save is protected", 1, true) ~= nil, "$" .. T.purse() .. ", " .. tostring(text))
  refuse = false T.purse(500, 0) B.tick(vh.ticks() + 400000) T.wait(100)
  T.ok("later it is paid whole, once", T.purse() == 280 and B.open() == 0, "$" .. T.purse())
end)
long("the part ends because another save was loaded: you are as healthy as in that one", function()
  goDown() w.life = 20 T.need("ended")("load")
  T.ok("nothing is healed, nothing holds you", down() == nil and w.life == 20 and w.held ~= true and w.ignored ~= true, w.life)
  goDown() w.life = 20 T.need("ended")("off")
  T.ok("switched off: you get up with 30 %", down() == nil and w.life > 20 and w.held ~= true, w.life)
end)
long("switched off while you lie there in the posture", function()
  goDown() w.loose = nil down().limp = false T.till(12000, function() return w.held == true and w.poses[me] ~= nil end)
  T.ok("held, and in the posture", w.held == true and w.poses[me] ~= nil)
  T.need("ended")("off") T.wait(7000)
  T.ok("free, on your feet, and nothing begins anew", down() == nil and w.held ~= true and w.poses[me] == nil and w.ignored ~= true, tostring(w.poses[me]))
end)
long("the menu's own switches stay on", function()
  goDown({rows = {["Everyone ignores you"] = true, ["Police ignore you"] = true}})
  T.need("finish")("test", {heal = 0.3})
  T.ok("everyone and the police still ignore you", w.ignored == true and w.unseen == true)
end)
long("the rows to try it", function()
  world() T.press("Test: go down now") T.wait(300)
  T.ok("down without a scratch", down() ~= nil and w.life == 20)
  T.press("Test: somebody calls an ambulance") T.wait(100)
  T.ok("called", down().called == "passer-by")
  world() T.press("Test: the real end")
  T.ok("step by step, then down", T.till(9000, function() return down() ~= nil end))
  T.wait(300) T.ok("ten seconds are left", down().left > 8500 and down().left <= 10000, down().left) down().left = 1200
  T.ok("then it is over", T.till(12000, function() return w.life == 0 end) and up())
end)

-- Only in the game: you lie down for real for some seconds. Nothing hurts you, and at the end your health, your place and your freedom are as before.
if not T.rehearsal then
  local S, n = T.need("S"), T.need("n")
  local function real(name, ms, fn)
    T.case(name, function()
      local ped = S.me()
      if not ped or S.car(ped) or vh.mission() ~= false then return T.skip(name, "needs you on foot and no mission") end
      local state = vh.row_state                 -- the release test holds God mode over everybody: here the part looks past it
      T.fakeVh("row_state", function(tab, row) if row == "God mode" then return true, false end return state(tab, row) end)
      if not T.till(4000, function() return T.get("armed") ~= nil end) then return T.game("the guard is on", false, T.says("Ready")) end
      -- On your feet for two seconds first: on 2026-12-26 one try ended and the next began in the same moment, which looked like getting up and
      -- falling down again.
      T.till(9000, function() return n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) ~= true and n("TASK::IS_PED_GETTING_UP", ped) ~= true end)
      T.wait(2000)
      local at, h, max = S.pos(ped), n("ENTITY::GET_ENTITY_HEALTH", ped), n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
      T.later(function()
        if T.get("down") then T.need("finish")("the test is over", {calls = true}) end
        n("ENTITY::SET_ENTITY_HEALTH", ped, h, nil, false, false)
      end)
      T.value("health before", h .. " of " .. max)
      T.press("Test: go down now")
      T.game("you go down", T.till(1000, function() return T.get("down") ~= nil end), T.notices())
      if T.get("down") then T.get("down").total, T.get("down").left = ms, ms fn(ped, at, max) end
    end)
  end
  real("in the game: lying down and getting up", 60000, function(ped, at, max)
    local d = T.get("down")
    T.game("the posture holds", T.till(12000, function() return d.pose ~= nil and S.runs(ped, d.pose) end), tostring(d.pose))
    T.wait(2500)
    T.shot("bleeding-out-lying")
    local here, h = S.pos(ped), n("ENTITY::GET_ENTITY_HEALTH", ped)
    T.game("you lie where you stood", S.far(here, at) < 2.5, string.format("%.1f m, height %+.1f", S.far(here, at), here.z - at.z))
    T.game("alive at the floor", S.alive(ped) and h > 0 and h <= max * 0.2, h .. " of " .. max)
    d.left = 9000 T.wait(700)
    T.look("the picture is dark red, the line at the top counts down", "bleeding-out-dark-red") T.shot("bleeding-out-dark-red")
    T.need("finish")("the test is over", {heal = 0.5})
    local t0 = vh.ticks()
    T.game("up again", T.till(14000, function() return T.get("down") == nil and n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) ~= true end))
    T.value("seconds until you stand again", (vh.ticks() - t0) / 1000)
    T.shot("bleeding-out-up")
  end)
  -- What nobody has looked at yet: after a hard fall the part waits until the body is still, and lays you down then. Do you stand up in between?
  T.case("in the game: down after a hard fall", function()
    local ped = S.me()
    if not ped or S.car(ped) or vh.mission() ~= false then return T.skip("a hard fall", "needs you on foot and no mission") end
    local state = vh.row_state
    T.fakeVh("row_state", function(tab, row) if row == "God mode" then return true, false end return state(tab, row) end)
    if not T.till(4000, function() return T.get("armed") ~= nil end) then return T.game("the guard is on", false, T.says("Ready")) end
    T.till(9000, function() return n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) ~= true and n("TASK::IS_PED_GETTING_UP", ped) ~= true end)
    T.wait(1500)
    local at, h = S.pos(ped), n("ENTITY::GET_ENTITY_HEALTH", ped)
    T.later(function()
      if T.get("down") then T.need("finish")("the test is over", {calls = true}) end
      n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, at, false, false, false, 0.0)
      n("ENTITY::SET_ENTITY_HEALTH", ped, h, nil, false, false)
    end)
    local function head() local b = n("PED::GET_PED_BONE_COORDS", ped, vh.joaat("skel_head"), {x = 0, y = 0, z = 0}) return b and b.z - (at.z - 1.0) or -1 end
    T.value("head over the ground, standing", head())
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = at.x, y = at.y, z = at.z + 6.0}, false, false, false, 0.0)
    local t0, limp, low, after, line, last = vh.ticks(), nil, nil, 0, {}, 0
    while vh.ticks() - t0 < 12000 do
      T.wait(100)
      local now, z = vh.ticks() - t0, head()
      local r, up, pose = n("PED::IS_PED_RAGDOLL", ped) == true, n("TASK::IS_PED_GETTING_UP", ped) == true, n("PED::IS_PED_USING_ANY_SCENARIO", ped, false) == true
      if r and not limp then limp = now T.press("Test: go down now") end
      if limp and not low and z < 0.7 then low = now end
      if low then after = math.max(after, z) end
      if now - last >= 300 then last = now line[#line + 1] = string.format("%.1f:%.1f%s%s%s", now / 1000, z, r and "r" or "", up and "u" or "", pose and "p" or "") end
      if pose and T.get("down") and now > 7000 then break end
    end
    vh.log("bleeding-out: measured: a fall, seconds:head over the ground, r limp, u getting up, p in the posture: " .. table.concat(line, " "))
    if not limp then return T.skip("a hard fall", "six metres did not knock you over") end
    T.value("highest head after you lay for the first time, m", after)
    T.game("you stay on the ground after the fall", low ~= nil and after < 1.1, string.format("limp after %.1f s, on the ground after %.1f s, then the head at most %.1f m high", limp / 1000, (low or -1000) / 1000, after))
    T.shot("bleeding-out-after-a-fall")
  end)
  T.case("in the game: real shots", function()     -- the protection of the test goes for some seconds, and comes back whatever happens
    local ped = S.me()
    if not ped or S.car(ped) or vh.mission() ~= false then return T.skip("real shots", "needs you on foot and no mission") end
    local state = vh.row_state
    local _, god = state("Vitals", "God mode")
    if god then vh.row("Vitals", "God mode", false) T.later(function() vh.row("Vitals", "God mode", true) end) T.wait(400) end
    if not T.till(4000, function() return T.get("armed") ~= nil end) then return T.game("the guard is on", false, T.says("Ready")) end
    local h, max = n("ENTITY::GET_ENTITY_HEALTH", ped), n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false)
    local function mortal(on) n("ENTITY::SET_ENTITY_INVINCIBLE", ped, not on) n("ENTITY::SET_ENTITY_CAN_BE_DAMAGED", ped, on) end
    T.later(function()
      if T.get("down") then T.need("finish")("the test is over", {calls = true}) end
      mortal(true)
      n("ENTITY::SET_ENTITY_HEALTH", ped, h, nil, false, false)
    end)
    -- On his feet first: on 2026-12-24 he was still getting up from the case before, and fourteen shots went past him.
    n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, false, true)
    T.wait(1200)
    n("ENTITY::SET_ENTITY_HEALTH", ped, max, nil, false, false)
    T.wait(300)
    local seen = {}
    for shot = 1, 14 do
      mortal(true)
      local p = S.pos(ped)
      n("MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS", {x = p.x + 1.2, y = p.y, z = p.z + 0.3}, {x = p.x - 0.4, y = p.y, z = p.z + 0.3}, 40, true, 0x5875B5DC, nil, true, 400.0, false)
      T.wait(450)
      seen[shot] = n("ENTITY::GET_ENTITY_HEALTH", ped)
      if T.get("down") or not S.alive(ped) then break end
    end
    T.value("health after each shot", table.concat(seen, " "))
    vh.log("bleeding-out: measured: shots of 40, health after each: " .. table.concat(seen, " ") .. " of " .. max .. ", down " .. tostring(T.get("down") ~= nil) .. ", alive " .. tostring(S.alive(ped)))
    T.game("shots hurt", seen[1] ~= nil and seen[1] < max, table.concat(seen, " "))
    T.game("they bring you down, and you are alive", T.get("down") ~= nil and S.alive(ped), table.concat(seen, " "))
    T.wait(3500) T.shot("bleeding-out-shot-down")
    T.game("still alive on the ground", S.alive(ped) and T.get("down") ~= nil, tostring(n("ENTITY::GET_ENTITY_HEALTH", ped)))
  end)
  real("in the game: a real ambulance", 240000, function(ped)
    T.part("hospital")
    T.wait(1500)
    local d, said = T.get("down"), {}
    local id = vh.on("hospital_state", function(_, v) said[#said + 1] = tostring(v.state) end)
    T.later(function() vh.off(id) end)
    T.press("Test: somebody calls an ambulance")
    T.game("the medics are with you", T.till(110000, function() return d.still end), table.concat(said, " "))
    T.value("seconds from the call to the medics", math.floor((vh.ticks() - d.since) / 1000))
    T.wait(4000) T.shot("bleeding-out-medics")
    T.game("they lift you in, and it is over", T.till(40000, function() return T.get("down") == nil end), table.concat(said, " "))
    T.wait(2500) T.shot("bleeding-out-ride")
    T.game("you sit in the ambulance", S.car(ped) ~= nil, table.concat(said, " "))
    local van = S.car(ped)
    vh.emit("hospital_stop", {id = d.aid and d.aid.id})
    T.game("called off: it stops, and you are out", T.till(15000, function() return S.car(ped) == nil end), table.concat(said, " "))
    -- first run of 2026-12-25: up from the seat counted as out, and you stood locked in the box
    local o
    local free = T.till(9000, function()
      if not van or not S.there(van) then return true end
      o = vh.native("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", van, S.pos(ped))
      return math.abs(o.x) > 1.2 or math.abs(o.y) > 4.2
    end)
    T.game("and you do not stand in the ambulance", free, o and string.format("%.1f to the side, %.1f along, %.1f up", o.x, o.y, o.z) or "it is gone")
    T.shot("bleeding-out-set-down")
  end)
end

T.case("a mode of its own takes you back itself", function()
  world() T.later(function() T.emit("mode_on", {from = "test", on = false}) end)
  local keepOut = T.need("keepOut")
  T.emit("mode_on", {from = "test", on = true}) pictures()
  T.ok("the guard keeps out", keepOut(me, vh.ticks()) == "a mode of its own runs", (keepOut(me, vh.ticks())) or "nothing")
  T.emit("mode_on", {from = "test", on = false}) pictures()
  T.ok("and is there again", keepOut(me, vh.ticks()) ~= "a mode of its own runs", (keepOut(me, vh.ticks())) or "nothing")
end)
