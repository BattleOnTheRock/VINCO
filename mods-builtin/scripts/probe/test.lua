-- The measurements, one after the other. Whether a posture runs or a thing stays is the game's answer: it goes into the log and
-- the value log, and nothing here fails because of it. What fails is a measurement that breaks off or leaves something behind.
T.noSweep = true
local M = T.need("measure")
local function run(id, most, shots, ...)
  M.poseShot = shots and function(name) T.shot(name) end or nil
  M.results = {}
  M.start(id, ...)
  local ended = T.till(most, function() return M.busy == nil end)
  M.poseShot = nil
  local got = false
  for what, text in pairs(M.results) do got = got or not text:find("broke off", 1, true); T.value("measure " .. what, text) end
  T.ok(id .. ": measured to the end", ended and got, M.results[id] or "no answer")
end
-- In the game the round takes as many of the open questions as fit into 25 minutes (menu/release_mods.inc gives this part the time). In a rehearsal each measurement of people and things runs by itself, and the round in its short form.
local R, P = T.need("round"), T.need("shops")
local QUESTIONS = R.questions
local one
local function madeUp()                            -- what a case makes up is neither kept nor written as an answer
  T.fakeVh("write_file", function() end)
  R.begins = "made up by a test: "
  T.later(function() R.begins = "measure: " end)
end
-- A round of the release test (menu/release_rounds.inc) leaves its list in the store, as "38:60,39:30": only these are asked then, in this
-- order, and the menu hears of each when it begins and what became of it.
local function asked(text)
  local list = {}
  for nr in tostring(text or ""):gmatch("(%d+):%d+") do list[#list + 1] = math.tointeger(tonumber(nr)) end
  return list
end
-- The log of a test keeps 400 lines from one T.mark to the next. M49 puts you at hundreds of places, and on 2026-12-25 its "done" was the line
-- too many: the round took its last question for skipped. So the count begins anew before every word about a question.
local function roundOf(list, budget, quick, tell)
  local over, stopped = false, nil
  local function start() return R.start({list = list, quick = quick, budget = budget, shot = not quick and function(name) T.shot(name) end or nil,
    said = function(text) T.mark() tell(text) end, done = function(stop) over, stopped = true, stop end}) end
  -- A mission, a load or a star in just this second is no reason to give up the whole round: up to three minutes it waits.
  local ok, why = start()
  if not ok then tell("waits " .. tostring(why)) T.till(quick and 3000 or 180000, function() ok, why = start() return ok end) end
  if not ok then return false, why end
  if not T.till(budget + 60000, function() return over end) then R.stop("the test's time is over") T.till(20000, function() return over end) return false, "time over" end
  return stopped == nil, stopped
end
local list, most = R.waiting()
local waiting = asked(list)
if #waiting > 0 then
  T.case("the questions of the round", function()
    if T.rehearsal then T.fakeVh("mission", function() return false end) end      -- without the game nobody can tell
    local ok, why = roundOf(waiting, tonumber(most) or 1500000, T.rehearsal, function(text) T.log("round", text) end)
    for _, nr in ipairs(waiting) do for _, q in ipairs(QUESTIONS) do if q.nr == nr then local v, text = R.of(q) T.value("M" .. nr .. " " .. v, text) end end end
    T.ok("nothing is left running", R.on == false and M.busy == nil)
    if not ok then T.skip("the round", why) end
  end)
  return
end
if T.rehearsal then
  T.case("which postures run", function()
    run("poses", 240000, true, nil, 2500)          -- nobody there needs seven seconds to begin
    local ran, of = 0, 0
    for name, ok in pairs(M.poses) do of = of + 1; if ok then ran = ran + 1 end; T.value("posture " .. name, ok) end
    T.game("half of the postures run or more", ran * 2 >= of and of > 0, ran .. " of " .. of)
  end)
  T.case("how many people", function() run("crowd", 40000) end)
  T.case("things stand", function() run("things", 15000, true) end)
  T.case("something in the hand", function() run("attach", 15000, true) end)
  T.case("passengers", function() run("seats", 25000, true) end)
  T.case("names of the town", function() run("areas", 15000) end)
  T.case("animals", function() run("animals", 5000) end)
  function one(nr)                                 -- the short form of one measurement, with a world made up for it
    local done
    local ok, why = R.start({only = nr, quick = true, done = function(stop) done = stop or "through" end})
    T.ok("M" .. nr .. " begins", ok, why)
    T.till(20000, function() return done end)
    T.ok("M" .. nr .. " comes to its end", done == "through", tostring(done))
    return R.state[nr] and R.state[nr][1], R.state[nr] and R.state[nr][2] or "nothing"
  end
  T.case("a gun that goes away cleanly is a yes, and you have it again", function()
    madeUp()
    local GUN, NONE = 0x5875B5DC, 0x5595784F
    local hand = GUN
    R.state[19] = nil
    T.fakeVh("weapon", function() return hand end)
    T.fake("WEAPON::SET_CURRENT_PED_WEAPON", function(_, w) hand = w end)
    local v, text = one(19)
    T.ok("yes", v == "yes", text)
    T.ok("the gun is back in the hand", hand == GUN)
    hand, R.state[19] = GUN, nil
    T.fake("WEAPON::SET_CURRENT_PED_WEAPON", function() end)      -- it never goes away
    v, text = one(19)
    T.ok("no when it stays", v == "no", text)
    hand, R.state[19] = NONE, nil
    T.fake("WEAPON::GET_BEST_PED_WEAPON", NONE)
    v, text = one(19)
    T.ok("open without a gun", v == "open", text)
  end)
  T.case("doors near are a yes, locked ones a no, and you stand where you began", function()
    madeUp()
    local at, locked, frozen, first = {x = 100, y = 200, z = 10}, false, false, nil
    T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = at.x, y = at.y, z = at.z} end)
    T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(_, to) first = first or to; at = {x = to.x, y = to.y, z = to.z} end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) frozen = on end)
    T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
    T.fakeVh("doors_near", function(x, y, z) return {{id = 1, x = x + 4, y = y, z = z, far = 4.0, open = 0.0, locked = locked, lockable = true}} end)
    R.state[28] = nil
    local _, text = one(28)
    T.ok("a door that is not locked counts", text:find("^1 of 1 places") ~= nil, text)
    T.ok("you were there", first and (first.x ~= 100 or first.y ~= 200))
    T.ok("and are back, free to go", at.x == 100 and at.y == 200 and at.z == 10 and not frozen, string.format("%.0f %.0f %.0f", at.x, at.y, at.z))
    locked = true
    _, text = one(28)
    T.ok("a locked one does not", text:find("^0 of 1 places") ~= nil and text:find("1 have any door", 1, true) ~= nil, text)
  end)
  T.case("you die: nothing is moved, everything is let go", function()
    madeUp()
    local moved, frozen, safe, dead, most = 0, false, false, false, nil
    T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function() moved = moved + 1 end)
    T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) frozen = on end)
    T.fake("ENTITY::SET_ENTITY_INVINCIBLE", function(_, on) safe = on end)
    T.fake("ENTITY::IS_ENTITY_DEAD", function() return dead end)
    T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(v) most = v end)
    local done
    T.ok("begins", R.start({only = 28, done = function(stop) done = stop end}))
    T.ok("held", T.till(3000, function() return frozen and safe end))
    local before = moved
    dead = true
    T.ok("over", T.till(3000, function() return done end) and done == "you died", tostring(done))
    T.ok("let go where you are", moved == before and not frozen and not safe and (most or 0) > 0)
  end)
end
-- A real error in the part's own code: vh.nearby_people answers nothing, once. Better Life has to catch it, log it, and let the part go on; the menu
-- reads that line and knows the fault (question 640, menu/release_faults.inc). Only one: three within a minute would stop the part.
-- Only in the game: outside of it every error in the log is a fault of the mod (tests/modtest.cpp).
if not T.rehearsal then T.case("an error in this part is caught and logged", function()
  local calls = 0
  T.fakeVh("nearby_people", function() calls = calls + 1; if calls > 1 then return {} end end)
  T.toggle("Learn what people say", true)
  T.ok("the part goes on after it", T.till(8000, function() return calls >= 3 end), calls .. " calls")
  T.toggle("Learn what people say", false)
end) end
T.case("the round answers what needs no player", function()
  if T.rehearsal then T.fakeVh("write_file", function() end) end
  local most = T.rehearsal and 120000 or 1740000
  local want, stopped, done = #R.plan({}), nil, false
  local before = T.real("PLAYER::PLAYER_PED_ID")
  local ok, why = R.start({quick = T.rehearsal, again = T.rehearsal, budget = 1500000, shot = function(name) T.shot(name) end, done = function(stop) done, stopped = true, stop end})
  if not ok then return T.skip("the round", why) end
  local ended = T.till(most, function() return done end)
  if not ended then R.stop("the test's time is over"); T.till(20000, function() return done end) end
  T.ok("it comes to its end", ended and stopped == nil, stopped or not ended and "time over" or want .. " questions")
  T.ok("nothing is left running", R.on == false and M.busy == nil)
  for _, q in ipairs(QUESTIONS) do
    local v, text = R.of(q)
    T.value("M" .. q.nr .. " " .. v, text)
    if q.kind == "auto" then T.game("M" .. q.nr .. " " .. q.title .. ": answered", v ~= "open", text) end
    T.ok("M" .. q.nr .. ": not broken off", not text:find("broke off", 1, true), text)
  end
  T.ok("you are the same", before == T.real("PLAYER::PLAYER_PED_ID"))
end)
-- A small world for the measurements of more.lua: places have ground, bullets hit, cars drive into what is before them, the police come to
-- airfields and to crimes. With it each of them has to come to a yes; without it (every other case here) none may break off.
local function world()
  local real, W = T.need("_ENV").vh, {e = {}, level = 0, most = 5, hand = 0x5595784F, doors = {}, keys = {}, sight = true}
  local me, GUN, sky = real.native("PLAYER::PLAYER_PED_ID"), 0x5875B5DC, R.places
  local function id(e) return tostring(e) end      -- an entity is a new value each time: only its text is a key
  local function of(e) local k = id(e) W.e[k] = W.e[k] or {x = 0, y = 0, z = 11, h = 0, hp = 200, hurt = {}} return W.e[k] end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function near(at, kind, r)
    local best
    for _, p in ipairs(sky) do if (not kind or p.kind == kind) and flat(p, at) < r then best, r = p, flat(p, at) end end
    return best
  end
  local function ground(at)
    if at.x > 2100 and at.x < 2600 and math.abs(at.y - 605) < 600 then return -30 end
    local p = near(at, nil, 200)
    if p and W.wall and flat(p, at) > 6 then return p.z + 5 end
    return p and (p.kind == "boat" and flat(p, at) > 10 and p.z - 3 or p.z) or 10
  end
  local function law(crime) if W.most == 5 and (crime or not W.ignore and not W.all) then W.level = 1 end end
  local function hit(v, by, damage)
    if v.safe or v.dead then return end
    v.hp, v.hurt[id(by)] = v.hp - damage, true
    if v.hp <= 0 then v.dead, v.killer, v.when = true, by, vh.ticks() end
    if by == me then law(true) end
  end
  for _, name in ipairs({"spawn_ped", "spawn_vehicle", "spawn_object"}) do
    local make = real[name]
    T.fakeVh(name, function(key, at, h, ...) local made = make(key, at, h, ...) if made then W.e[id(made)] = nil; local v = of(made) v.x, v.y, v.z, v.kind = at.x, at.y, at.z, name; if name == "spawn_vehicle" then v.h = tonumber(h) or 0 end end return made end)
  end
  local delete = real.delete
  T.fakeVh("delete", function(e) W.e[id(e)] = nil return delete(e) end)
  T.fakeVh("weapon", function(e) return e == me and W.hand or GUN end)
  T.fakeVh("hands_up", function(e) of(e).up = true return true end)
  T.fakeVh("nearby_vehicles", function() return {} end)
  T.fakeVh("world_to_screen", function() return 0.5 + (W.turn or 0), 0.5 + (W.tilt or 0) end)
  T.fakeVh("doors_near", function(x, y, z) return {{id = 1, x = x + 1, y = y, z = z, far = 1.0, open = 0.0, locked = W.doors[1] == true, lockable = true, fixed = true}} end)
  T.fakeVh("door_lock", function(id, on) W.doors[id] = on end)
  local function all(list) for name, fn in pairs(list) do T.fake(name, fn) end end
  all({["ENTITY::GET_ENTITY_COORDS"] = function(e) local v = of(e) return {x = v.x, y = v.y, z = v.z} end,
    ["ENTITY::SET_ENTITY_COORDS_NO_OFFSET"] = function(e, to) local v = of(e) v.x, v.y, v.z = to.x, to.y, to.z end,
    ["ENTITY::GET_ENTITY_HEADING"] = function(e) return of(e).h end, ["ENTITY::SET_ENTITY_HEADING"] = function(e, h) of(e).h = h end,
    ["ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND"] = function(e) return of(e).z - ground(of(e)) end,
    ["ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY"] = true, ["ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION"] = true,
    ["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_COORD"] = function(_, to) return W.sight and to.z > ground(to) end,
    ["PAD::SET_CONTROL_VALUE_NEXT_FRAME"] = function(_, key, value)
      W.keys[key] = vh.ticks()
      if key ~= vh.joaat("INPUT_ATTACK") or value < 0.5 or W.tame then return true end
      local my, gun = of(me), W.hand == GUN
      if gun and vh.ticks() - (W.keys[vh.joaat("INPUT_AIM")] or -9999) > 100 then return true end
      W.shotAt = gun and vh.ticks() or W.shotAt
      for k, v in pairs(W.e) do                    -- whoever stands before you
        if v.kind == "spawn_ped" and flat(v, my) < (gun and 12 or 2) and math.cos(my.h - math.atan(my.x - v.x, v.y - my.y)) > 0.98 then hit(v, me, 500) end
      end
      return true
    end,
    ["PAD::IS_CONTROL_PRESSED"] = function(_, key) return vh.ticks() - (W.keys[key] or -9999) < 100 end,
    ["CAM::GET_GAMEPLAY_CAM_COORD"] = function() local v = of(me) return {x = v.x, y = v.y, z = v.z + 0.3} end,
    ["CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING"] = function() return W.turn or 0 end, ["CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH"] = function() return W.tilt or 0 end,
    ["CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH"] = function(turn, tilt) W.turn, W.tilt = turn, tilt end,
    ["CAM::GET_GAMEPLAY_CAM_ROT"] = function() return {x = 0, y = 0, z = of(me).h} end,
    ["VEHICLE::SET_VEHICLE_FORWARD_SPEED"] = function(v, speed)
      local a = of(v)
      a.speed = speed
      a.x, a.y = a.x - math.sin(a.h) * 5, a.y + math.cos(a.h) * 5
      for _, o in pairs(W.e) do
        if o.kind == "spawn_ped" and flat(o, a) < 4 then hit(o, me, 500) end
        if o.kind == "spawn_object" and flat(o, a) < 3 then o.x = o.x + 1 end
      end
    end,
    ["ENTITY::GET_ENTITY_UPRIGHT_VALUE"] = 1.0, ["ENTITY::IS_ENTITY_ON_SCREEN"] = true, ["ENTITY::IS_ENTITY_IN_AIR"] = false,
    ["ENTITY::IS_ENTITY_IN_WATER"] = function(e)      -- the sea at 0.5, at a dock as high as the land there
      local v = of(e)
      local p = near(v, "boat", 200)
      if p and flat(p, v) > 10 and v.y ~= p.y + 420 then return v.z < p.z + 0.5 end
      return v.z < 0.5 and ground(v) < 0
    end,
    ["ENTITY::SET_ENTITY_VELOCITY"] = function(e, by) local v = of(e) if by.z < 0 then v.z = math.max(v.z - 0.5, ground(v) + 1) end end,
    ["ENTITY::IS_ENTITY_DEAD"] = function(e) return of(e).dead == true end,
    ["ENTITY::GET_ENTITY_HEALTH"] = function(e) return of(e).hp end, ["ENTITY::SET_ENTITY_HEALTH"] = function(e, hp) of(e).hp = hp end,
    ["ENTITY::SET_ENTITY_INVINCIBLE"] = function(e, on) of(e).safe = on end,
    ["ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY"] = function(e, by) return of(e).hurt[id(by)] == true end,
    ["ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY"] = function(e) of(e).hurt = {} end,
    ["ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY"] = function() for _, v in pairs(W.e) do if v.kind == "spawn_vehicle" then return false end end return true end,
    ["PED::IS_PED_FACING_PED"] = function(a, b) local p, q = of(a), of(b) return math.cos(p.h - math.atan(p.x - q.x, q.y - p.y)) > 0.5 end,
    ["PED::GET_PED_SOURCE_OF_DEATH"] = function(e) return of(e).killer end, ["PED::GET_PED_TIME_OF_DEATH"] = function(e) return of(e).when or 0 end,
    ["PED::GET_PED_BONE_COORDS"] = function(e, bone) local v = of(e) return {x = v.x, y = v.y, z = v.z + (bone == vh.joaat("skel_head") and 1.7 or bone == vh.joaat("skel_spine3") and 0.3 or v.up and 2.1 or 0.8)} end,
    ["PED::GET_VEHICLE_PED_IS_USING"] = function(e) return of(e).car or 0 end, ["PED::SET_PED_INTO_VEHICLE"] = function(e, v) of(e).car = v end,
    ["PED::_WARP_PED_OUT_OF_VEHICLE"] = function(e) of(e).car = nil end,
    ["PED::IS_PED_SHOOTING"] = function() return W.shotAt ~= nil and vh.ticks() - W.shotAt < 100 end,
    ["PED::GET_PED_PARACHUTE_STATE"] = function() return W.open and 2 or -1 end, ["PED::IS_PED_IN_PARACHUTE_FREE_FALL"] = true,
    ["PED::_GET_PED_STAMINA"] = function() return W.ran and 60.0 or 100.0 end,
    ["TASK::TASK_PARACHUTE"] = function() W.open = true end,
    ["TASK::TASK_COMBAT_PED"] = function(by, e) if by ~= me then hit(of(e), by, 500) end end,      -- on you it does nothing, as in the game
    ["TASK::TASK_GO_TO_COORD_ANY_MEANS"] = function(e, to) local v = of(e) v.x, v.y, W.ran = to.x, to.y, true end,
    ["TASK::TASK_VEHICLE_DRIVE_TO_COORD"] = function(driver, v, to)
      if W.miss and driver == me then return end
      local a, spot = of(v), nil
      for k, o in pairs(W.e) do
        if k ~= id(driver) and k ~= id(v) and o.kind and o.kind ~= "spawn_vehicle" and math.abs(flat(a, o) + flat(o, to) - flat(a, to)) < 0.5 then
          spot = {x = o.x, y = o.y}
          if o.kind == "spawn_ped" then hit(o, driver, 500) else o.x = o.x + 1 end
        end
      end
      a.x, a.y = (spot or to).x, (spot or to).y
    end,
    ["MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS"] = function(_, to, damage, _, _, by) for k, v in pairs(W.e) do if v.kind == "spawn_ped" and k ~= id(by) and flat(v, to) < 0.3 then hit(v, by, damage) end end end,
    ["MISC::GET_GAME_TIMER"] = function() return vh.ticks() end,
    ["MISC::IS_POSITION_OCCUPIED"] = function(at) for _, v in pairs(W.e) do if v.kind == "spawn_vehicle" and flat(v, at) < 3 then return true end end return false end,
    ["OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY"] = function(e) local v = of(e) v.z = ground(v) return true end,
    ["VEHICLE::IS_VEHICLE_ON_ALL_WHEELS"] = true, ["VEHICLE::IS_VEHICLE_WINDOW_INTACT"] = true,
    ["WEAPON::GET_BEST_PED_WEAPON"] = GUN, ["WEAPON::HAS_PED_GOT_WEAPON"] = function(e, key) return e == me and key == GUN end, ["WEAPON::SET_CURRENT_PED_WEAPON"] = function(e, gun) if e == me then W.hand = gun end end,
    ["WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON"] = 5, ["WEAPON::GET_PED_AMMO_BY_TYPE"] = function(e) return of(e).ammo or 40 end,
    ["WEAPON::SET_PED_AMMO_BY_TYPE"] = function(e, _, count) of(e).ammo = count end,
    ["PLAYER::GET_MAX_WANTED_LEVEL"] = function() return W.most end, ["PLAYER::SET_MAX_WANTED_LEVEL"] = function(v) W.most, W.let = v, W.let or v == 5 end,
    ["PLAYER::SET_POLICE_IGNORE_PLAYER"] = function(_, on) W.ignore = on end, ["PLAYER::SET_EVERYONE_IGNORE_PLAYER"] = function(_, on) W.all = on end,
    ["PLAYER::CLEAR_PLAYER_WANTED_LEVEL"] = function() W.level = 0 end,
    ["PLAYER::GET_PLAYER_WANTED_LEVEL"] = function()
      if near(of(me), "plane", 60) and not W.asleep then law() W.asleep = W.once and W.level > 0 end
      if not W.nobody and W.hand == GUN and W.officer then law(true) end
      return W.level
    end})
  W.me = of(me)
  W.me.x, W.me.y, W.me.z = 100, 200, 11
  return W
end
if T.rehearsal then
  T.case("each new measurement comes to a yes in a world that behaves", function()
    madeUp()
    local W = world()
    for nr = 38, 65 do
      R.state[nr] = nil
      W.officer = nr == 58
      local v, text = one(nr)
      T.ok("M" .. nr .. " yes", v == "yes", text)
      T.ok("M" .. nr .. " gave you back", W.me.x == 100 and W.me.y == 200 and W.me.z == 11 and W.me.hp == 200 and W.hand == 0x5595784F and not W.me.safe and not W.me.car and W.level == 0 and W.most == 5 and not W.ignore and not W.doors[1],
        string.format("%.0f %.0f %.0f, stars %d of %d, gun 0x%X", W.me.x, W.me.y, W.me.z, W.level, W.most, W.hand))
      W.open, W.ran = nil, nil
    end
  end)
  T.case("a measuring that sees nothing says open, never no", function()
    madeUp()
    local W = world()
    local function ask(nr, how) R.state[nr] = nil how(W) local v, text = one(nr) for _, k in ipairs({"tame", "miss", "wall", "once", "asleep"}) do W[k] = nil end W.sight = true return v, text end
    local v, text = ask(38, function(w) w.tame = true end)
    T.ok("nothing was shot", v == "open" and text:find("gun open", 1, true) and text:find("fists open", 1, true), text)
    v, text = ask(39, function(w) w.tame = true end)
    T.ok("you did not shoot", v == "open", text)
    v, text = ask(41, function(w) w.miss = true end)
    T.ok("driven past them: pushed at them", v == "yes" and text:find("^pushed straight on") ~= nil, text)
    v, text = ask(42, function(w) w.sight = false end)
    T.ok("a sight that is blind is left out", v == "yes" and text:find("left out", 1, true) ~= nil, text)
    v, text = ask(42, function(w) w.wall = true end)
    T.ok("no room anywhere is no answer", v == "open", text)
    v, text = ask(43, function(w) w.wall = true R.forget() end)
    T.ok("the plane: what was in the way is named", v == "open" and text:find("in the way: ", 1, true) and text:find("sight blocked", 1, true), text)
    v, text = ask(46, function(w) w.once = true end)
    T.ok("the airfield sleeps after the first star: no way is proven", v == "open" and text:find("not proven", 1, true) and not text:find(" holds", 1, true), text)
  end)
  T.case("the last word of a round gets through, whatever the question wrote before it", function()
    madeUp()
    world()
    local heard = {}
    local ok, why = roundOf({49}, 120000, true, function(text)
      heard[#heard + 1] = text .. (T.called("ENTITY::SET_ENTITY_VELOCITY") > 0 and " (not counted anew)" or "")
      vh.native("ENTITY::SET_ENTITY_VELOCITY", vh.native("PLAYER::PLAYER_PED_ID"), {x = 0.0, y = 0.0, z = 0.0})
    end)
    T.ok("the count of the lines begins anew before each word", ok and heard[1] == "begun 49" and (heard[2] or ""):find("^done 49 answered$") ~= nil, tostring(why) .. ": " .. table.concat(heard, "; "))
  end)
  T.case("an answer of an older way of measuring counts for nothing", function()
    madeUp()
    T.fakeVh("read_file", function() return "M42|no|the old one\nM40|yes|still good\nM46|no@2|the new one\n" end)
    local was = R.state
    T.later(function() R.state = was end)
    R.state = {}
    R.reload()
    T.ok("forgotten, kept, kept", R.state[42] == nil and R.state[40] and R.state[40][1] == "yes" and R.state[46] and R.state[46][1] == "no")
  end)
  T.case("land for sale: ground, water and the police are read", function()
    madeUp()
    world()
    R.state[72] = nil
    local v, text = one(72)                        -- the first of the list lies on an airfield, and there the police of this world come
    T.ok("a star is a no, with its name", v == "no" and text:find("1 of 1 places are good", 1, true) and text:find("the police came at Sundown", 1, true), tostring(v) .. " " .. text)
  end)
  T.case("the round breaks off while the police may come: no star is left, and the law is as before", function()
    madeUp()
    local W, stopped = world(), nil
    T.ok("begins", R.start({only = 46, done = function(stop) stopped = stop or "through" end}))
    T.ok("the police may come", T.till(20000, function() return W.let == true end))
    W.level = 2
    R.stop("a test")
    T.ok("over", T.till(20000, function() return stopped end) and stopped == "a test", tostring(stopped))
    T.ok("all of it is back", W.level == 0 and W.most == 5 and W.me.x == 100 and not W.ignore, W.level .. " of " .. W.most)
  end)
end
if T.rehearsal then
  T.case("a round with a list: every question is told, and nothing else is asked", function()
    madeUp()
    local heard = {}
    local ok, why = roundOf(asked("40:20,15:12,64:8"), 120000, true, function(text) heard[#heard + 1] = text end)
    T.ok("to its end", ok, why)
    local all = table.concat(heard, "; ")
    T.ok("three begun and three done, in this order", all:find("^begun 40; done 40 %a+; begun 15; done 15 %a+; begun 64; done 64 %a+$") ~= nil, all)
  end)
  T.case("a round that cannot begin yet waits for it", function()
    madeUp()
    local mission, heard = true, {}
    T.fakeVh("mission", function() return mission end)
    vh.after(700, function() mission = false end)
    local ok, why = roundOf({64}, 120000, true, function(text) heard[#heard + 1] = text end)
    T.ok("asked after all", ok and heard[1] and heard[1]:find("^waits not during a mission") and heard[2] == "begun 64", tostring(why) .. ": " .. table.concat(heard, "; "))
  end)
  T.case("a round waits while a mission runs, and goes on after it", function()
    madeUp()
    local mission, heard, over = false, {}, nil
    T.fakeVh("mission", function() return mission end)
    local ok, why = R.start({list = {28, 64}, quick = true, budget = 120000, said = function(text)
      heard[#heard + 1] = text
      if text == "begun 28" then mission = true elseif text:find("^waits") then vh.after(500, function() mission = false end) end
    end, done = function(stop) over = stop or "through" end})
    T.ok("begins", ok, why)
    T.till(30000, function() return over end)
    local all = table.concat(heard, "; ")
    T.ok("skipped, waited, went on", over == "through" and all:find("done 28 skipped; waits a mission runs; begun 64; done 64", 1, true) ~= nil, tostring(over) .. ": " .. all)
  end)
  T.case("the law is let in for the police questions only, and shut out again", function()
    madeUp()
    local most, ignore, level = nil, nil, 0
    T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(v) most = v end)
    T.fake("PLAYER::GET_MAX_WANTED_LEVEL", 5)
    T.fake("PLAYER::SET_POLICE_IGNORE_PLAYER", function(_, on) ignore = on end)
    T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", function() if most == 5 and ignore == false then level = 1 end return level end)
    T.fake("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", function() level = 0 end)
    local _, text = one(44)
    T.ok("a star at the airfield is an answer, not the end", R.last[44] == "yes", tostring(R.last[44]) .. " " .. text)
    T.ok("afterwards none is left, and the law is as before", level == 0 and most == 5, level .. " " .. tostring(most))
  end)
end
T.case("what the mods pay is added up", function()
  T.emit("income", {from = "taxi", what = "a fare", sum = 120, kind = "wage"}); T.wait(200)
  T.emit("income", {from = "taxi", what = "a fare", sum = 80, kind = "wage"}); T.wait(200)
  T.ok("both", T.says("Paid by the mods so far"):find("taxi $200", 1, true) ~= nil, T.says("Paid by the mods so far"))
end)
if T.rehearsal then
  T.case("the round with you: it goes through, over a load, and leaves nothing behind", function()
    madeUp()
    local E, W, now = T.need("evening"), world(), {}
    local bag, pads, files = 3, 0.4, {}
    T.fakeVh("read_file", function(name) return files[name] end)
    T.fakeVh("write_file", function(name, text) files[name] = text end)
    T.fakeVh("give_item", function() bag = bag + 1 return true end)
    T.fakeVh("take_item", function() bag = bag - 1 return true end)
    T.fakeVh("save_state", function() return {matched = true, from = "save 3"} end)
    T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7)
    T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function() return bag end)
    T.fake("ENTITY::GET_ENTITY_SPEED", function() return now.speed or 0 end)
    T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 5)
    T.ok("begins", E.start(true))
    local function at(nr) return T.till(8000, function() return E.now and E.steps[E.now].nr == nr end) end
    T.ok("cover: left out with no", at(22)) E.answer("no")
    T.ok("the horn", at(68)) T.fake("PAD::IS_CONTROL_PRESSED", true)
    local ride = vh.spawn_vehicle(vh.find_model("stanier"), {x = W.me.x, y = W.me.y, z = W.me.z}, 0)
    T.later(function() vh.delete(ride) end)
    W.me.car = ride
    T.ok("the horn by a mod", at(73)) T.ok("it asks once it was pressed", T.till(9000, function() return E.honked end)) E.answer("no")
    T.ok("nothing heard is a no", T.till(3000, function() return R.last[73] end) == "no", tostring(R.last[73]))
    T.ok("the lane: left out", at(67)) E.answer("no")
    T.ok("the brakes", at(71))
    T.till(4000, function() return E.pads end)
    local was = pads
    for i = 1, 4 do
      T.emit("probe_brakes_set", {was = was, worn = i > 2 and 1 or 0}) T.wait(300)
      now.speed = 28 T.wait(300) W.me.x = W.me.x + (i > 2 and 60 or 40) now.speed = 0 T.wait(300)
    end
    T.ok("longer with worn pads", R.last[71] == "yes", tostring(R.last[71]) .. " " .. tostring(R.state[71] and R.state[71][2]))
    local n, pay = T.sent("probe_brakes")
    T.ok("the pads are as before", n > 0 and pay and math.abs((pay.worn or -1) - 0.4) < 0.001, tostring(pay and pay.worn))
    W.me.car = nil
    T.ok("a tow truck: left out with no, twice", at(975)) E.answer("no") T.till(3000, function() return E.steps[E.now].most == 420 end) T.ok("one of the game", at(975)) E.answer("no")
    T.ok("the parked car: left out", at(8)) E.answer("no")
    T.ok("saving", at(5)) T.wait(300) E.answer("yes")
    T.ok("waits for your load", at(66)) T.wait(600)
    T.ok("two apples more", bag == 5, bag)
    bag = 4                                        -- the save has the first one only
    T.emit("save_loaded", {matched = true, from = "save 3"})
    T.ok("goes on by itself", T.till(30000, function() return R.last[66] end) == "yes", tostring(R.last[66]))
    T.ok("the bag follows the save", R.last[5] == "yes", tostring(R.state[5] and R.state[5][2]))
    T.ok("your bag is as before", bag == 3, bag)
    T.ok("a room", T.till(8000, function() return R.last[4] == "yes" end))
    T.ok("the shops", at(34)) E.answer("yes")
    T.ok("our screen", at(69)) E.answer("yes")
    T.ok("a mission", at(70)) T.fakeVh("mission", function() return true end)
    T.ok("through", T.till(8000, function() return not E.running() end))
    T.ok("nothing is kept for the next time", not (files["with-you.txt"] or ""):find("at=", 1, true), files["with-you.txt"])
  end)
  T.case("the round with you: the apples it gave go back when the load never comes, and when you begin again", function()
    madeUp()
    local E = T.need("evening")
    local bag, files = 3, {}
    T.fakeVh("read_file", function(name) return files[name] end)
    T.fakeVh("write_file", function(name, text) files[name] = text end)
    T.fakeVh("give_item", function() bag = bag + 1 return true end)
    T.fakeVh("take_item", function(_, count) bag = bag - (count or 1) return true end)
    T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7)
    T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", function() return bag end)
    T.later(function() E.stop() end)
    local five for i, s in ipairs(E.steps) do if s.nr == 5 then five = i end end
    local function at(nr) return T.till(8000, function() return E.now and E.steps[E.now].nr == nr end) end
    local function toTheLoad() files["with-you.txt"] = "at=" .. five .. "\n" E.start() at(5) T.wait(300) E.answer("yes") at(66) T.wait(600) end
    local load = E.steps[five + 1] local most = load.most T.later(function() load.most = most end)
    load.most = 3                                  -- fifteen minutes in the game; three seconds here
    toTheLoad()
    T.ok("it waits for your load, with two apples of its own in your bag", E.now and E.steps[E.now].nr == 66 and bag == 5, bag)
    T.mark() T.wait(4000)
    T.ok("no load in all its time: the step is given up, and both apples are taken back", not (E.now and E.steps[E.now].nr == 66) and bag == 3, bag .. " apples")
    load.most = most
    E.stop()
    toTheLoad()
    T.ok("once more up to the load", E.now and E.steps[E.now].nr == 66 and bag == 5, bag)
    E.answer("no") T.wait(600)
    T.ok("left out with N: both go back", bag == 3, bag .. " apples")
    E.stop()
    toTheLoad()
    E.stop()
    T.ok("stopped while it waits: it goes on here the next time, the apples stay for that", bag == 5, bag)
    T.ok("from the beginning: they go back first", E.start(true) and bag == 3, bag .. " apples")
  end)
end
T.case("the questions are whole", function()
  local seen, twice = {}, nil
  for _, q in ipairs(QUESTIONS) do
    if seen[q.nr] then twice = q.nr end
    seen[q.nr] = true
    T.ok("M" .. q.nr .. " says everything", q.title and q.q and q.who and q.how and q.yes and (q.kind ~= "auto" or q.secs and q.first) and (q.kind ~= "known" or q.known) and true or false)
  end
  T.ok("no number twice", twice == nil, twice)
  -- rounds.txt is what the release test goes by: the same numbers, seconds and titles, each once, and the short round is short.
  local lines, short, two = {}, 0, nil
  for line in R.rounds():gmatch("[^\r\n]+") do
    local nr, which, secs, who, title = line:match("^(%d+)|([ab])|(%d+)|([^|]+)|([^|]+)")
    if nr then
      if lines[tonumber(nr)] then two = nr end
      lines[tonumber(nr)] = {who = who, secs = tonumber(secs), title = title}
      if which == "a" then short = short + tonumber(secs) end
    end
  end
  T.ok("no number twice in rounds.txt", two == nil, two)
  for _, q in ipairs(QUESTIONS) do
    if q.kind == "auto" then
      local l = lines[q.nr]
      T.ok("M" .. q.nr .. " stands in rounds.txt", l and l.who == "probe" and l.secs == q.secs and l.title == q.title, string.format("%d|b|%d|probe|%s", q.nr, q.secs, q.title))
    end
  end
  T.ok("round a fits into 25 minutes", short > 0 and short <= 1440, short .. " s")
end)
T.case("a mission ends the round at once, and you are given back", function()
  local frozen, safe, most, mission = false, false, nil, false
  madeUp()
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) frozen = on end)
  T.fake("ENTITY::SET_ENTITY_INVINCIBLE", function(_, on) safe = on end)
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function() end)
  T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(v) most = v end)
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", 5)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
  T.fakeVh("mission", function() return mission end)
  local stop, done
  local ok, why = R.start({only = 28, done = function(x) done, stop = true, x end})
  if not ok then return T.skip("the round", why) end
  T.ok("held and safe at a door", T.till(3000, function() return frozen and safe end))
  T.ok("no stars can come", most == 0, tostring(most))
  mission = true
  T.ok("over within two seconds", T.till(12000, function() return done end) and stop == "a mission began", tostring(stop))
  T.ok("free again", frozen == false and safe == false)
  T.ok("the law as before", most == 5, tostring(most))
end)
-- M64 sets the ammunition you carry seven ways and puts the number back at its end. Broken off in between it stayed (until 2026-12-26).
T.case("a mission in the middle of the ammunition question: the number you carried is back", function()
  local GUN, KIND, ammo, stop, done = 0x5875B5DC, 77, 100, nil, nil
  madeUp()
  for _, name in ipairs({"ENTITY::FREEZE_ENTITY_POSITION", "ENTITY::SET_ENTITY_INVINCIBLE", "ENTITY::SET_ENTITY_COORDS_NO_OFFSET", "PLAYER::SET_MAX_WANTED_LEVEL",
    "WEAPON::SET_CURRENT_PED_WEAPON", "WEAPON::SET_PED_INFINITE_AMMO_CLIP", "WEAPON::_REFILL_AMMO_IN_CURRENT_PED_WEAPON"}) do T.fake(name, function() end) end
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", 5)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
  T.fake("WEAPON::GET_CURRENT_PED_WEAPON", function() return true, GUN end)
  T.fake("WEAPON::GET_BEST_PED_WEAPON", GUN) T.fake("WEAPON::HAS_PED_GOT_WEAPON", true)
  T.fake("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", KIND)
  T.fake("WEAPON::GET_PED_AMMO_BY_TYPE", function() return ammo end)
  T.fake("WEAPON::SET_PED_AMMO_BY_TYPE", function(_, _, count, reason) if reason == 0 then ammo = count end end)      -- the way with a reason does nothing here: 100, 90, 95
  T.fakeVh("mission", function() return ammo ~= 100 and not done end)      -- it begins while the number is another
  T.fakeVh("give_weapon", function() end) T.fakeVh("give_item", function() end)
  local ok, why = R.start({only = 64, done = function(x) done, stop = true, x end})
  if not ok then return T.skip("the round", why) end
  T.ok("the mission ends it in the middle", T.till(30000, function() return done end) and stop == "a mission began", tostring(stop))
  T.ok("you carry the 100 rounds of before", ammo == 100, ammo)
end)
T.case("the recorder: a gun shop", function()
  madeUp()
  local shop
  for _, p in ipairs(P.places) do if p.kind == "gun" then shop = p break end end
  local bought = false
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = shop.x + 3, y = shop.y, z = shop.z or 3} end)
  T.fake("PED::IS_PED_HUMAN", true)
  T.fake("WEAPON::HAS_PED_GOT_WEAPON", function(_, key) return bought and key == 0x5875B5DC end)
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED", 7)
  T.fake("INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID", 0)
  T.purse(1000, 5000); T.emit("player_spawned", {}); T.wait(1500)      -- begins anew with this money
  T.ok("what you carry is known", T.till(90000, function() return P.counting() == "what you carry is known" end), P.counting())
  local missing = #P.missing()
  T.wait(900)
  T.emit("game_screen", {name = "pause_menu", open = true}); T.wait(300); T.emit("game_screen", {name = "pause_menu", open = false})
  T.emit("game_screen", {name = "0x04802F75", open = true}); T.wait(900)
  bought = true
  T.purse(400, 5000)
  T.wait(900)
  T.emit("game_screen", {name = "0x04802F75", open = false})
  T.ok("the visit is noted", T.till(10000, function() return P.visits == 1 end))
  T.ok("which screen a gun shop has", P.seen.gun == "0x04802F75", tostring(P.seen.gun))
  T.ok("one kind less is missing", #P.missing() == missing - 1)
  T.ok("one price", P.prices == 1 and P.paid == 600, P.prices .. ", $" .. tostring(P.paid))
  T.ok("the page says so", T.says("The last visit"):find("0x04802F75", 1, true) ~= nil, T.says("The last visit"))
end)
T.case("the recorder: money without a screen, and off", function()
  madeUp()
  local stand
  for _, p in ipairs(P.places) do if p.kind == "snack" then stand = p break end end
  T.fake("ENTITY::GET_ENTITY_COORDS", function() return {x = stand.x, y = stand.y, z = stand.z or 3} end)
  T.purse(100, 0); T.emit("player_spawned", {})
  T.wait(1500)
  local visits = P.visits
  T.purse(92, 0)
  T.ok("noted", T.till(12000, function() return P.visits == visits + 1 end) and P.seen.snack == "no screen", tostring(P.seen.snack))
  T.toggle("Note what opens where", false)
  T.wait(1500)
  T.purse(50, 0)
  T.wait(4200)
  T.ok("off is off", P.visits == visits + 1, P.visits)
  T.toggle("Note what opens where", true)
end)
T.case("lead me to a kind that is missing", function()
  T.mark()
  P.lead("gym")
  T.wait(100)
  T.ok("it says where", T.told("is marked on the map"))
end)

-- "Try: the car you sit in": until 2026-12-26 the car kept what the rows did to it when the mod went off.
T.case("what a row tried on a car does not stay with the car", function()
  local ride = vh.spawn_vehicle(vh.find_model("stanier"), {x = 5.0, y = 5.0, z = 5.0}, 0)
  if not ride then return T.skip("a car", "none could be made here") end
  T.later(function() vh.delete(ride) end)
  local st = {engine = 0.8, dirt = 0.25, tank = 0.6, misfire = false, grip = false, top = 0.0, left = false, right = false}
  T.fake("PED::GET_VEHICLE_PED_IS_USING", ride)
  T.fake("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", function() return st.engine end) T.fake("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", function(_, v) st.engine = v end)
  T.fake("VEHICLE::_0x08DEC77710F86AAA", function() return st.dirt end) T.fake("VEHICLE::SET_VEHICLE_DIRT_LEVEL", function(_, v) st.dirt = v end)
  T.fake("_UNNAMED::_0x27AF2B2CB362AC7B", function(_, v) st.tank = v end)
  T.fake("VEHICLE::_0xBC58A442E1F84703", function(_, on) st.misfire = on end) T.fake("VEHICLE::_0x119635536CC86D8E", function(_, on) st.grip = on end)
  T.fake("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", function(_, v) st.top = v end)
  T.fake("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", function(_, side, on) if side then st.left = on else st.right = on end end)
  for _, row in ipairs({"Engine at 0.3", "Dirty car", "Tank empty", "Misfiring on", "Less grip on", "Top speed -25 %", "Indicator left"}) do T.press(row) T.wait(50) end
  T.ok("seven rows changed the car", st.engine == 0.3 and st.dirt == 1.0 and st.tank == 0.0 and st.misfire == true and st.grip == true and st.top == -25.0 and st.left == true,
    string.format("engine %.1f, dirt %.2f, tank %.1f", st.engine, st.dirt, st.tank))
  T.press("Less grip off") T.wait(50) st.grip = "yours"      -- put right by its own row: that one is not touched again
  T.need("over")() T.wait(100)
  T.ok("the mod goes off: the engine and the dirt are as before, the tank is full", st.engine == 0.8 and st.dirt == 0.25 and st.tank == 1.0, string.format("engine %.1f, dirt %.2f, tank %.1f", st.engine, st.dirt, st.tank))
  T.ok("no misfiring, the top speed as built, no indicator", st.misfire == false and st.top == 0.0 and st.left == false and st.right == false, tostring(st.misfire) .. ", " .. tostring(st.top))
  T.ok("what a row of its own had put right is left alone", st.grip == "yours", tostring(st.grip))
  T.press("Misfiring on") T.wait(50) T.mark()
  T.emit("player_spawned", {}) T.wait(100)
  T.ok("you died and stand there again: the car is put right then, too", st.misfire == false, tostring(st.misfire))
end)
