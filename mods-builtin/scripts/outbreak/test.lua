-- Test of Outbreak (docs/mod-tests.md). Without the game: a small street of our own, so that a whole night passes in a moment and every way out is
-- gone through. In the game: the same rules, and one short night with pictures ("in the game").
local H = T.need("H")
local S, P, C = H.S, H.play, H.C
local cfg = H.cfg
local HEALTH, MOST = "ENTITY::GET_ENTITY_HEALTH", "ENTITY::GET_ENTITY_MAX_HEALTH"
local w                                             -- the street: everything the mode may change
local function me() return vh.native("PLAYER::PLAYER_PED_ID") end
local function id(e) return tostring(e) end

local function world(o)
  o = o or {}
  w = {at = {}, health = {}, most = {}, dead = {}, made = {}, lent = {}, given = 0, deleted = 0, rows = {Traffic = 5, Pedestrians = 5}, stars = 5, minutes = 14 * 60 + 20, day = 6, sky = 0x1111, look = -1,
    ammo = {[77] = 40}, gun = 555, street = {}, frames = 0, asked = {}, mission = false, hits = {}, orders = {}, spawnFails = 0, perFrame = 0, mostPerFrame = 0}
  local home = {x = 100.0, y = 200.0, z = 10.0}
  w.at[id(me())], w.health[id(me())], w.most[id(me())] = home, 180, 200
  local function place(e) local a = w.at[id(e)] or home return {x = a.x, y = a.y, z = a.z} end
  T.fake("ENTITY::GET_ENTITY_COORDS", place)
  T.fake(HEALTH, function(e) return w.dead[id(e)] and 0 or w.health[id(e)] or 200 end)
  T.fake(MOST, function(e) return w.most[id(e)] or 200 end)
  T.fake("ENTITY::SET_ENTITY_MAX_HEALTH", function(e, v) w.most[id(e)] = v end)
  T.fake("ENTITY::SET_ENTITY_HEALTH", function(e, v) w.health[id(e)] = v if v <= 0 then w.dead[id(e)] = true end end)
  T.fake("ENTITY::IS_ENTITY_DEAD", function(e) return w.dead[id(e)] == true end)
  T.fake("ENTITY::DOES_ENTITY_EXIST", function(e) return e ~= nil and not (w.gone or {})[id(e)] end)
  T.fake("ENTITY::GET_ENTITY_HEADING", 0.0) T.fake("ENTITY::GET_ENTITY_SPEED", function() return w.speed or 0 end)
  T.fake("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", function() return w.sight ~= false end)
  T.fake("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", function(a, b) return w.hits[id(a) .. ">" .. id(b)] == true end)
  T.fake("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", function(a) for k in pairs(w.hits) do if k:find(id(a) .. ">", 1, true) == 1 then w.hits[k] = nil end end end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", true)
  T.fake("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", function(e, p) w.at[id(e)] = {x = p.x, y = p.y, z = p.z} w.moved = (w.moved or 0) + 1 end)
  T.fake("ENTITY::FREEZE_ENTITY_POSITION", function(_, on) w.frozen = on end)
  T.fake("PED::IS_PED_HUMAN", true) T.fake("PED::IS_PED_ON_FOOT", true) T.fake("PED::IS_PED_RAGDOLL", false) T.fake("PED::IS_PED_FLEEING", function() return w.fleeing == true end)
  T.fake("PED::IS_PED_IN_ANY_VEHICLE", false) T.fake("PED::GET_VEHICLE_PED_IS_USING", function() return w.car end) T.fake("PED::IS_PED_SHOOTING", function() return w.shooting == true end)
  T.fake("PED::HAS_MOTION_TYPE_ASSET_LOADED", true)
  T.fake("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", function(e, p, v)      -- they walk: a second's way at once, never nearer than a metre
    w.orders[#w.orders + 1] = {who = id(e), at = vh.ticks()}
    local a = place(e)
    local d = math.sqrt((p.x - a.x) ^ 2 + (p.y - a.y) ^ 2)
    local k = d > 1 and math.min(1, (v >= 3 and 7 or v >= 2 and 5 or 1.4) / d, (d - 1) / d) or 0
    w.at[id(e)] = {x = a.x + (p.x - a.x) * k, y = a.y + (p.y - a.y) * k, z = p.z}
  end)
  T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 0)
  T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0)
  T.fake("PLAYER::GET_MAX_WANTED_LEVEL", function() return w.stars end) T.fake("PLAYER::SET_MAX_WANTED_LEVEL", function(v) w.stars = v end)
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return w.minutes // 60 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return w.minutes % 60 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() return w.day end)
  T.fake("CLOCK::SET_CLOCK_TIME", function(h, m) w.minutes = h * 60 + m end)
  T.fake("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME", function() return w.sky end)
  T.fake("MISC::SET_WEATHER_TYPE", function(h, _, stay) w.sky, w.stays = h, stay end) T.fake("MISC::CLEAR_WEATHER_TYPE_PERSIST", function() w.stays = false end)
  T.fake("MISC::GET_FRAME_COUNT", function() return math.floor(vh.ticks() * (w.fps or 60) / 1000) end)
  T.fake("GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX", function() return w.look end)
  T.fake("GRAPHICS::_0xDF6B189FEBC2F881", function() w.look = 7 end) T.fake("GRAPHICS::CLEAR_TIMECYCLE_MODIFIER", function() w.look = -1 end)
  T.fake("WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON", function(_, g) return g == 555 and 77 or g == 556 and 78 or 0 end)
  T.fake("WEAPON::GET_PED_AMMO_BY_TYPE", function(_, k) return w.ammo[k] or 0 end)
  T.fake("WEAPON::SET_PED_AMMO_BY_TYPE", function(_, k, c) if not w.stuck then w.ammo[k] = c end end)
  T.fake("CAM::GET_GAMEPLAY_CAM_ROT", function() return {x = 0.0, y = 0.0, z = 0.0} end)
  T.fakeVh("mission", function() return w.mission end)
  T.fakeVh("paused", function() return w.paused == true end)
  T.fakeVh("weapon", function() return w.gun end)
  T.fakeVh("hit_bone", function(e) return (w.bone or {})[id(e)] end)
  T.fakeVh("world_to_screen", function() return nil end)
  T.fakeVh("story_person", function(e) return id(e) == w.story and "story" or nil end)
  T.fakeVh("nearby_people", function() return w.street end)
  T.fakeVh("row_state", function(_, r) return true, w.rows[r] end)
  w.save = {matched = true, on = true}
  T.fakeVh("save_state", function() return w.save end)
  T.fakeVh("row", function(_, r, v) w.rows[r] = v return true, v end)
  T.fakeVh("road_near", function(p) return {x = p.x, y = p.y, z = 10.0}, 0 end)
  T.fakeVh("adopt", function(e) if id(e) == w.story then return false, "story" end w.lent[id(e)] = true return true end)
  local spawn = vh.spawn_ped
  T.fakeVh("spawn_ped", function(key, at, h)
    if w.spawnFails > 0 then w.spawnFails = w.spawnFails - 1 return nil end
    local e = spawn(key, at, h)
    if e then w.made[#w.made + 1] = e w.at[id(e)] = {x = at.x, y = at.y, z = w.roof and at.z + 9 or at.z} w.live = (w.live or 0) + 1 end
    return e
  end)
  T.fakeVh("release", function(e) if w.lent[id(e)] then w.lent[id(e)] = nil w.given = w.given + 1 else w.released = (w.released or 0) + 1 end return true end)
  T.fakeVh("delete", function(e) w.deleted = w.deleted + 1 w.gone = w.gone or {} w.gone[id(e)] = true return true end)
  T.keep(C) T.keep(cfg)
  C.measure, C.dark, C.back, C.known = 100, 0.1, 1, 4000
  while T.panel() do T.answer(nil, "closed") end
  cfg.hard, cfg.number, cfg.runners, cfg.spread, cfg.hordes, cfg.length, cfg.sky, cfg.blood, cfg.look, cfg.hints, cfg.after = 2, 1, true, true, true, 1, true, 2, 2, true, 2
  T.later(function() if H.run then P.over("off") end vh.store.set("borrowed", nil) vh.store.set("borrowed_others", nil) vh.store.set("best", nil) H.last = nil end)
  local function calm() T.set("waits", false, "=borrowed") T.set("settledAt", -1e9, "=borrowed") end      -- no load of an earlier test is open any more
  calm() T.later(calm)
  T.mark()
  return home
end
local walkers = {}                                  -- made once: each test puts the same ones into its own street
local function street(k, d)                         -- people who only walk by
  for i = 1, k do
    local at = {x = 100.0 + (d or 20) + i * 3, y = 200.0, z = 10.0}
    local no = #w.street + 1
    if not walkers[no] then
      walkers[no] = vh.spawn_ped(vh.find_model(C.people[1]) or 1, at, 0)
      w.made[#w.made] = nil
    end
    w.at[id(walkers[no])] = at
    w.street[no] = walkers[no]
  end
  w.live = 0
end
local function go()
  T.press("Start tonight")
  if not T.panel() then return nil end
  T.answer("yes")
  T.till(9000, function() return H.run ~= nil and not H.starting end)
  return H.run
end
local function asBefore(name, o)                    -- the promise of the mode, value by value
  o = o or {}
  T.ok(name .. ": nothing runs", H.run == nil)
  T.ok(name .. ": traffic and people", w.rows.Traffic == (o.cars or 5) and w.rows.Pedestrians == 5, w.rows.Traffic .. ", " .. w.rows.Pedestrians)
  T.ok(name .. ": police", w.stars == 5, w.stars)
  T.ok(name .. ": the picture", w.look == -1, w.look)
  T.ok(name .. ": nobody of the street is kept", next(w.lent) == nil)
  T.ok(name .. ": nobody of ours is left", w.deleted + (w.released or 0) == (w.live or 0), string.format("%d made, %d deleted, %d let go", w.live or 0, w.deleted, w.released or 0))
  T.ok(name .. ": you can move", w.frozen ~= true)
  if not o.loaded then
    T.ok(name .. ": the clock", w.minutes == 14 * 60 + 20, w.minutes)
    T.ok(name .. ": the weather, and it goes on", w.sky == 0x1111 and w.stays == false, string.format("%X", w.sky))
  end
  if not o.loaded and not o.dead then
    T.ok(name .. ": ammunition", w.ammo[77] == 40, w.ammo[77])
    T.ok(name .. ": health", w.health[id(me())] >= 180, w.health[id(me())])
    T.ok(name .. ": no mark is left", vh.store.get("borrowed", nil) == nil)
  end
  local job = T.sent("job_on")
  T.ok(name .. ": the other mods hear that it is over", job >= 2 and select(2, T.sent("job_on")).on == false)
end

-- ---------------------------------------------------------------- the rules, no game needed
T.case("rules: the course of a night", function()
  T.ok("it begins at dusk", P.phase(0).id == "dusk")
  T.ok("the streets empty before they are empty", P.phase(0.14).id == "dry" and P.phase(0.3).id == "alone")
  T.ok("two hordes", P.phase(0.5).horde and P.phase(0.7).id == "calm" and P.phase(0.99).horde)
  T.ok("directions", P.points(0) == "north" and P.points(math.pi / 2) == "west" and P.points(-math.pi / 2) == "east" and P.points(math.pi) == "south")
  T.ok("the longest night ends before midnight", 23 * 60 + 55 - P.LENGTHS[3] // 5 == 21 * 60)
end)
T.case("rules: noise and sight", function()
  local N = H.senses
  T.ok("a shot is the loudest", N.loud{shooting = true, speed = 0} > N.loud{car = true, speed = 30} and N.loud{car = true, speed = 30} > N.loud{speed = 6})
  T.ok("standing still is silent, walking slowly nearly", N.loud{speed = 0} == 0 and N.loud{speed = 1.4} < 8)
  local p = {x = 0, y = 0, z = 0}
  T.ok("seen in front, not behind", N.before(p, 0, {x = 0, y = 20, z = 0}, 26) and not N.before(p, 0, {x = 0, y = -20, z = 0}, 26))
  T.ok("not too far away", not N.before(p, 0, {x = 0, y = 30, z = 0}, 26))
  T.ok("right behind them they notice you", N.before(p, 0, {x = 0, y = -2, z = 0}, 26))
  world()
  N.clear()
  T.ok("nothing is heard", N.heard(p) == nil)
  H.run = {ms = 1000}
  N.make({x = 50, y = 0, z = 0}, 120, 10, "shot")
  N.make({x = 5, y = 0, z = 0}, 14, 3, "steps")
  T.ok("near steps before a far shot", N.heard(p).what == "steps")
  H.run.ms = 6000
  N.listen()
  T.ok("steps are forgotten, the shot is not", N.heard(p).what == "shot")
  H.run = nil
  N.clear()
end)
T.case("rules: what stops them", function()
  local hurt = H.dead.hurt
  T.ok("the head counts twice", hurt(120, 40, true, 2, "shambler") == 40 and hurt(120, 40, false, 2, "shambler") == 80)
  T.ok("on Hard only the head", hurt(100, 90, false, 3, "shambler") == 100 and hurt(100, 40, true, 3, "shambler") < 0)
  T.ok("a tank feels only the head", hurt(420, 90, false, 2, "tank") == 420 and hurt(420, 40, true, 2, "tank") < 420)
  T.ok("who is close and seen attacks", H.dead.choose{sees = true, d = 2} == "attack" and H.dead.choose{sees = true, d = 9} == "hunt" and H.dead.choose{d = 9, noise = {}} == "noise" and H.dead.choose{d = 9} == "wander")
end)
T.case("rules: fewer of them when the picture gets slow", function()
  local f = H.herd.fewer
  T.ok("two fewer", f(40, 60, 16, 16) == 14)
  T.ok("never below six", f(10, 60, 6, 16) == 6)
  T.ok("one more when it is good again", f(59, 60, 12, 16) == 13 and f(59, 60, 16, 16) == 16)
  T.ok("in between nothing changes", f(53, 60, 12, 16) == 12)
  T.ok("without a value from before the number stands", f(20, nil, 12, 16) == 12)
end)
-- The cases in our own street run without the game only: in the game the real street answers, in the last case.
local function sim(name, fn) if T.rehearsal then T.case(name, fn) end end
local function skip(ms) if H.run then H.run.ms = H.run.ms + ms if w then w.orders[#w.orders + 1] = {} end end end      -- a stretch of the night that nobody has to wait for

-- ---------------------------------------------------------------- whole nights in our own street
sim("a whole night, and all of it back", function()
  world()
  street(6, 14)
  cfg.length = 1
  local r = go()
  T.ok("it asks first, then it begins", r ~= nil, T.notices())
  if not r then return end
  T.ok("the mark lies in the store", type(vh.store.get("borrowed", nil)) == "table" and vh.store.get("borrowed").health == 180)
  T.ok("dusk, fog, no police", w.minutes >= 22 * 60 + 50 and w.sky == vh.joaat("fog") & 0xFFFFFFFF and w.stars == 0, w.minutes)
  T.ok("you are told how long", (T.task("outbreak") or ""):find("^Outbreak | Dusk") ~= nil, T.task("outbreak"))
  w.sight = false                                   -- nobody sees you: they wander, bite and listen
  skip(9000)
  T.till(15000, function() return H.herd.count() > 0 end)
  T.ok("the first one of the street has turned", H.herd.count() > 0 and r.stats.turned > 0, r.stats.turned)
  T.wait(1000) skip(85000 - r.ms)
  T.till(5000, function() return w.rows.Traffic == 1 end)
  T.ok("the streets are empty", w.rows.Traffic == 1 and w.rows.Pedestrians == 1)
  w.ammo[77], w.gun = 12, 556                       -- shots, and another weapon in the hand
  w.ammo[78] = 9
  T.wait(1000)
  w.ammo[78] = 2
  skip(145000 - r.ms)
  T.till(5000, function() return r.horde ~= nil end)
  T.ok("a horde is announced with a direction", T.told("A horde is coming from the"), T.notices())
  if r.horde then skip(r.horde.from - r.ms) end
  T.till(12000, function() return r.horde and H.now() > r.horde.from + 4000 end)
  local hunts = 0
  for _, m in ipairs(H.herd.list) do if m.horde then hunts = hunts + 1 end end
  T.ok("it comes, one after the other", hunts > 0, hunts)
  T.ok("never more than allowed", H.herd.count() <= H.herd.cap() and #H.herd.list <= C.most, #H.herd.list)
  local last, tooSoon = {}, 0
  for _, o in ipairs(w.orders) do if not o.who then last = {} goto on end if last[o.who] and o.at - last[o.who] < 900 then tooSoon = tooSoon + 1 end last[o.who] = o.at ::on:: end
  T.ok("nobody gets more than one order a second", tooSoon == 0, tooSoon)
  T.ok("the mode tells the others", T.sent("mode_on") > 3 and T.sent("guns_free") > 3)
  skip(298000 - r.ms)
  T.till(8000, function() return r.ending end)
  T.ok("midnight is not reached", w.day == 6)
  T.till(20000, function() return H.run == nil end)
  T.wait(1000)
  asBefore("the end of the night")
  T.ok("the second weapon, too", w.ammo[78] == 9, w.ammo[78])
  T.ok("a card with the result", T.told("You made it through the night"), T.notices())
  T.value("undead beaten and turned", string.format("%d, %d", r.stats.beaten, r.stats.turned))
end)

local function started(o)
  world(o)
  street(4, 14)
  local r = go()
  if not r then T.fail("it did not begin", T.notices()) return end
  w.sight = false
  skip(41000)
  for i = 1, 3 do local m = H.dead.bite(w.street[i]) if m then m.due = 0 end end
  T.till(6000, function() return H.herd.count() >= 3 and w.rows.Traffic < 5 end)
  w.ammo[77], w.health[id(me())] = 5, 100
  return r
end
for _, x in ipairs({
  {"Stop", function() T.press("Stop") end},
  {"a mission", function() w.mission = true end},
  {"nobody knows whether a mission runs", function() w.mission = nil end},
  {"overwhelmed", function() w.health[id(me())] = 20 end},
  {"the mod is switched off", function() P.over("off") end},
  {"an error", function() P.over("error", "Something went wrong.") end},
}) do
  sim("way out: " .. x[1], function()
    if not started() then return end
    x[2]()
    T.till(20000, function() return H.run == nil end)
    T.wait(1000)
    asBefore(x[1])
  end)
end
sim("way out: you die", function()
  if not started() then return end
  w.dead[id(me())] = true
  T.till(5000, function() return H.run == nil end)
  asBefore("death", {dead = true})
  T.ok("ammunition and health are still owed", type(vh.store.get("borrowed", nil)) == "table")
  w.dead[id(me())] = nil w.health[id(me())] = 200
  T.till(8000, function() return vh.store.get("borrowed", nil) == nil end)
  T.ok("and come once you stand again", w.ammo[77] == 40 and vh.store.get("borrowed", nil) == nil, w.ammo[77])
end)
sim("way out: another save is loaded", function()
  if not started() then return end
  vh.store.set("borrowed", nil)                     -- the store of the other save knows nothing of a night
  w.ammo[77] = 3
  T.emit("player_spawned", {why = "load"})
  T.wait(300)
  asBefore("load", {loaded = true})
  T.ok("the other save's ammunition is not touched", w.ammo[77] == 3, w.ammo[77])
end)
sim("a save from the middle of a night", function()
  world()
  w.ammo[77], w.minutes = 4, 22 * 60
  vh.store.set("borrowed", {who = string.format("%X", vh.model_key(me()) or 0), health = 180, ammo = {["77"] = 40}, hour = 14, minute = 20, day = 6, sky = 0x1111, x = 0, y = 0, z = 0})
  w.health[id(me())] = 60
  T.till(8000, function() return vh.store.get("borrowed", nil) == nil end)
  T.ok("everything of yours is put right", w.ammo[77] == 40 and w.minutes == 14 * 60 + 20 and w.sky == 0x1111 and w.health[id(me())] == 180, w.ammo[77])
  T.ok("and it says so", T.told("from the middle of the mode"), T.notices())
end)
sim("the game ended in the middle: the streets", function()
  world()
  w.rows.Traffic, w.rows.Pedestrians = 1, 3
  vh.write_file("away.json", vh.json.encode{session = 1, cars = {was = 5, set = 1}, walkers = {was = 5, set = 2}, stars = {was = 5, set = 0}})
  T.later(function() vh.write_file("away.json", "{}") end)
  w.stars = 4
  H.B.lookAgain()
  T.wait(1700)
  T.ok("traffic is back", w.rows.Traffic == 5, w.rows.Traffic)
  T.ok("a row somebody turned meanwhile stays", w.rows.Pedestrians == 3, w.rows.Pedestrians)
  T.ok("a new game has its own police", w.stars == 4, w.stars)
end)
sim("what somebody else changed meanwhile is theirs", function()
  if not started() then return end
  w.rows.Traffic, w.sky, w.stars, w.look = 7, 0x2222, 3, 9
  P.over("off")
  T.ok("traffic", w.rows.Traffic == 7, w.rows.Traffic)
  T.ok("weather", w.sky == 0x2222) T.ok("police", w.stars == 3) T.ok("the look of the picture", w.look == 9)
end)
sim("all is back: nothing is said to be missing", function()
  if not started() then return end
  T.press("Stop")
  T.till(20000, function() return H.run == nil end) T.wait(800)
  T.ok("no word of anything missing", not T.told("Not everything could be put back"), T.notices())
end)
sim("what does not come back is named", function()
  if not started() then return end
  w.ammo[77] = (w.ammo[77] or 0) + 5              -- something to give back, and it does not work
  w.stuck = true
  T.press("Stop")
  T.till(20000, function() return H.run == nil end) T.wait(800)
  T.ok("the player reads it", T.told("Not everything could be put back: ammunition"), T.notices())
end)
sim("nothing begins where it must not", function()
  for _, x in ipairs({{"in a mission", function() w.mission = true end}, {"when nobody knows", function() w.mission = nil end}, {"in a car", function() w.car = 201 end},
    {"wanted", function() T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 2) end}, {"indoors", function() T.fake("PLAYER::GET_PLAYER_WANTED_LEVEL", 0) T.fake("INTERIOR::GET_INTERIOR_FROM_ENTITY", 9) end}}) do
    world() x[2]()
    T.press("Start tonight") T.wait(200)
    T.ok(x[1], H.run == nil and T.panel() == nil and vh.store.get("borrowed", nil) == nil)
  end
  world()
  T.press("Start tonight") T.answer(nil, "timeout") T.wait(1000)
  T.ok("without a yes nothing happens", H.run == nil and w.stars == 5)
  T.fakeVh("write_file", function() error("held") end)
  T.press("Start tonight") T.answer("yes") T.wait(1700)
  T.ok("nor when what is borrowed cannot be written down", H.run == nil and w.stars == 5 and w.rows.Traffic == 5, T.notices())
end)

-- ---------------------------------------------------------------- one of them
sim("bitten, helped and turned", function()
  world() street(2, 6)
  local r = go()
  if not r then return T.fail("it did not begin") end
  r.share, H.run.step = 0, 1
  local a, b = w.street[1], w.street[2]
  local m = H.dead.bite(a)
  T.ok("somebody of the street is lent and goes down", m ~= nil and m.state == "down" and w.lent[id(a)] == true)
  H.dead.save(m)
  T.wait(200)
  T.ok("helped: given back alive", w.lent[id(a)] == nil and w.given == 1 and r.stats.saved == 1 and not w.dead[id(a)])
  local k = H.dead.bite(b)
  T.ok("not at once", k.due - r.ms >= 5500 and k.due - r.ms <= 12000, k.due - r.ms)
  skip(12000)
  T.till(3000, function() return k.up end)
  T.ok("nobody helped: one of them after 6 to 12 s", k.up == true and w.most[id(b)] == H.herd.FULL)
  w.story = id(a)
  T.ok("nobody of the story is ever taken", H.dead.bite(a) == nil and w.lent[id(a)] == nil)
  P.over("off")
  T.ok("the one who turned is as before", w.most[id(b)] == 200 and w.lent[id(b)] == nil and not w.dead[id(b)], w.most[id(b)])
end)
sim("they hurt you, and never kill you by our hand", function()
  world() cfg.spread = false C.patience, C.pause = 700, 500
  local r = go()
  if not r then return T.fail("it did not begin") end
  local m = H.herd.make("shambler", {x = 101.0, y = 200.5, z = 10.0})
  H.dead.up(m)
  local before = w.health[id(me())]
  T.till(15000, function() return r.stats.hits > 0 end)
  T.ok("nothing came of the game's fight: a hit is reckoned", w.health[id(me())] < before and (H.reckoned or 0) > 0, w.health[id(me())])
  T.ok("the game's fight was asked for first", T.called("TASK::TASK_COMBAT_PED") > 0)
  local now = r.stats.hits
  w.hits[id(me()) .. ">" .. id(m.ped)] = true
  local h = w.health[id(me())]
  T.wait(400)
  T.ok("a real hit counts and nothing is added", r.stats.hits == now + 1 and w.health[id(me())] == h, r.stats.hits)
  w.health[id(me())] = 45
  T.till(20000, function() return r.ending end)
  T.ok("you are overwhelmed, not dead", r.ending == true and w.health[id(me())] > 0, w.health[id(me())])
  T.till(20000, function() return H.run == nil end) T.wait(800)
  asBefore("overwhelmed by them")
end)
sim("shot in the body, shot in the head", function()
  world() cfg.spread = false
  local r = go()
  if not r then return T.fail("it did not begin") end
  w.sight = false
  local m = H.herd.make("shambler", {x = 120.0, y = 200.0, z = 10.0})
  H.dead.up(m)
  T.wait(1000)
  w.bone = {[id(m.ped)] = vh.joaat("skel_spine3")}
  w.health[id(m.ped)] = w.health[id(m.ped)] - 50
  T.till(3000, function() return m.life == 70 end)
  T.ok("the body counts once", m.life == 70, m.life)
  w.bone[id(m.ped)] = vh.joaat("skel_head")
  w.health[id(m.ped)] = w.health[id(m.ped)] - 40
  T.till(4000, function() return m.gone end)
  T.ok("the head twice, and that is the end", m.gone ~= nil and w.dead[id(m.ped)] == true)
end)
sim("no roofs, no failed ones", function()
  world() cfg.spread = false
  local r = go()
  if not r then return T.fail("it did not begin") end
  w.roof = true
  T.ok("on a roof: taken away again", H.herd.make("shambler", {x = 140.0, y = 200.0, z = 10.0}) == nil)
  w.roof, w.spawnFails = false, 1
  local m, why = H.herd.make("shambler", {x = 140.0, y = 200.0, z = 10.0})
  T.ok("the game says no: nothing breaks", m == nil and why == "spawn")
  T.wait(300)
  T.ok("nothing is left of it", H.herd.left() == 0, H.herd.left())
  C.figures = "arcade"
  T.ok("an arcade figure, or an ordinary one in its place", H.herd.make("shambler", {x = 140.0, y = 200.0, z = 10.0}) ~= nil)
end)
sim("a pause stops the night", function()
  world()
  local r = go()
  if not r then return T.fail("it did not begin") end
  T.wait(1000) w.paused = true T.wait(200)
  local ms = r.ms
  T.wait(1700)
  T.ok("the time stands", r.ms == ms, r.ms - ms)
  w.paused = false T.wait(1000)
  T.ok("and goes on", r.ms > ms and r.ms - ms < 1600, r.ms - ms)
end)

-- ---------------------------------------------------------------- stage 2: infection, bag, searching, the special ones
T.case("rules: your infection", function()
  local K = H.sick
  T.ok("without a hit nothing rises", K.next(0, 60000, 2, false) == 0)
  T.ok("it rises slowly, faster on Hard", K.next(10, 60000, 2, false) < K.next(10, 60000, 3, false) and K.next(10, 60000, 2, false) > 10)
  T.ok("from one hit there are at least ten minutes on Normal", K.next(12, 600000, 2, false) < 100, K.next(12, 600000, 2, false))
  T.ok("medicine stops it for a while", K.next(50, 60000, 2, true) == 50)
  T.ok("the display names the way out", K.text(30, true, false):find("Take medicine", 1, true) ~= nil and K.text(30, false, false):find("pharmacy", 1, true) ~= nil and K.text(80, true, true):find("antidote", 1, true) ~= nil)
end)
T.case("rules: what lies where", function()
  local L = H.loot
  local function most(use) local all = {} for _ = 1, 300 do for k, c in pairs(L.roll(use, math.random)) do all[k] = (all[k] or 0) + c end end local best for k, c in pairs(all) do if not best or c > all[best] then best = k end end return best, all end
  T.ok("medicine in a pharmacy", most("pharmacy") == "medicine")
  T.ok("material in a tool shop", most("tools") == "material")
  T.ok("the antidote only there and in a practice or a drop", (select(2, most("pharmacy")).antidote or 0) > 0 and select(2, most("market")).antidote == nil and select(2, most("car")).antidote == nil)
  local kinds = 0 for _ in pairs(L.TABLE) do kinds = kinds + 1 end
  T.ok("every kind of room is in the list", kinds >= 25, kinds)
  local s = L.share({food = 3, medicine = 2}, 2)
  T.ok("nothing is lost between the places", #s == 2 and (s[1].food or 0) + (s[2].food or 0) == 3 and (s[1].medicine or 0) + (s[2].medicine or 0) == 2)
  local b = H.bag.clean({food = 99, water = -3, medicine = "2", junk = 7})
  T.ok("a bag out of a file is put right", b.food == H.bag.MOST.food and b.water == 0 and b.medicine == 2 and b.junk == nil and b.antidote == 0)
end)
T.case("rules: the special ones", function()
  T.keep(cfg) cfg.special, cfg.runners = true, false
  H.run = {late = false}
  T.ok("early in the night all are ordinary", H.kindFor(false, 0.01) == "shambler")
  H.run.late = true
  T.ok("later callers, tanks and some that lie there", H.kindFor(false, 0.01) == "caller" and H.kindFor(false, 0.07) == "tank" and H.kindFor(false, 0.12) == "lying")
  T.ok("nobody of the street turns into a tank", H.kindFor(true, 0.07) == "shambler" and H.kindFor(true, 0.12) == "shambler")
  cfg.special = false
  T.ok("switched off: none", H.kindFor(false, 0.01) == "shambler")
  H.run = nil
  T.ok("somebody lying there wakes when you are close, loud or take something", H.dead.wakes(2) and H.dead.wakes(20, true) and H.dead.wakes(99, false, true) and not H.dead.wakes(10, false, false) and not H.dead.wakes(40, true))
end)
local shop                                          -- a stand-in for the part Shops and counters
local function shops()
  shop = {asked = 0}
  local emit = vh.emit
  T.fakeVh("emit", function(name, v)
    if name == "rooms_ask" then vh.after(0, function() T.emit("rooms", {from = "shops", part = 1, parts = 1, list = {{id = "r1", x = 101, y = 200, z = 9, kind = "pharmacy", name = "Test Pharmacy"}, {id = "r2", x = 400, y = 200, z = 9, kind = "food", name = "Far away"}}}) end)
    elseif name == "inside_go" then
      shop.asked, shop.room = shop.asked + 1, v.room
      if shop.silent then return emit(name, v) end
      vh.after(400, function()
        if shop.no then return T.emit("inside_ready", {["for"] = "outbreak", id = v.room, ok = false, why = "floor"}) end
        shop.inside = true
        T.emit("inside_ready", {["for"] = "outbreak", id = v.room, ok = true, use = "pharmacy", name = "Test Pharmacy", spots = {door = {x = 101, y = 201, z = 9}, counter = {x = 101, y = 206, z = 9}, back = {x = 101, y = 211, z = 9}}})
      end)
    elseif name == "inside_leave" and shop.inside then
      shop.inside = false
      vh.after(300, function() T.emit("inside_left", {["for"] = "outbreak", id = shop.room, why = "done"}) end)
    end
    return emit(name, v)
  end)
  local prompts = {}
  local id = 0
  T.fakeVh("prompt", function(o) id = id + 1 prompts[id] = o return id end)
  T.fakeVh("note_close", function(i) prompts[i] = nil end)
  shop.text = function(text) for _, o in pairs(prompts) do if o.text:find(text, 1, true) then return o end end end
  shop.use = function(text) local o = T.till(4000, function() return shop.text(text) end) and shop.text(text) if not o then T.fail("prompt: " .. text) return end o.on_use() return true end
  H.loot.offer(nil)
end
local function quietNight()                         -- a night in which nobody comes
  world() cfg.spread = false shops()
  local r = go()
  if not r then T.fail("it did not begin", T.notices()) return end
  r.share, r.len = 0, 9e9
  return r
end
local function walk(x, y) w.at[id(me())] = {x = x, y = y, z = 10.0} end
sim("into a pharmacy, searched, and out again", function()
  local r = quietNight() if not r then return end
  T.keep(H.loot) H.loot.BODY = 1
  T.till(3000, function() return #H.loot.rooms() == 2 end)
  if not shop.use("Go in and search: Test Pharmacy") then return end
  T.ok("the time stands while the picture is dark", r.hold ~= nil)
  T.till(4000, function() return r.inside ~= nil and not r.hold end)
  T.ok("you are in", r.inside ~= nil and shop.room == "r1")
  local m = H.herd.list[1]
  T.ok("somebody lies in there", m ~= nil and m.kind == "lying" and m.inside == true and m.wait == true)
  T.ok("nobody of the street sees you, the one in there would", H.hidden(nil) == true and H.hidden(m) == false)
  walk(101, 206)
  if not shop.use("Search here") then return end
  T.ok("it takes a while", r.search ~= nil and H.loot.part() ~= nil and r.search.ms >= 3000 and r.search.ms <= 8000)
  skip(8000) T.wait(600)
  T.ok("something was found", r.stats.searched == 1 and T.told("Found"), H.bag.text())
  T.till(5000, function() return not m.wait end)
  T.ok("and the one who lay there gets up", not m.wait)
  walk(101, 201)
  shop.use("Go outside")
  T.till(3000, function() return r.inside == nil end)
  T.ok("outside again", r.inside == nil and not r.hold)
  T.till(2000, function() return #H.herd.list == 0 end)
  T.ok("the one in there is gone", #H.herd.list == 0)
  walk(100, 200)
  T.till(3000, function() return shop.text("Already searched") ~= nil end)
  T.ok("the shop is empty now", shop.text("Already searched") ~= nil)
  P.over("off")
  asBefore("after searching")
end)
sim("a shop that does not open, or never answers", function()
  local r = quietNight() if not r then return end
  T.till(3000, function() return #H.loot.rooms() == 2 end)
  shop.no = true
  shop.use("Go in and search") T.wait(1200)
  T.ok("told, and the night goes on", r.inside == nil and not r.hold and T.told("does not open"), T.notices())
  shop.no, shop.silent = nil, true
  T.wait(600) shop.use("Go in and search") T.wait(300)
  T.ok("waiting", r.hold ~= nil)
  if r.going then r.going.at = r.going.at - 31000 end
  T.wait(1000)
  T.ok("after half a minute it goes on without it", not r.hold and r.going == nil)
end)
sim("the mode ends while you are in a room", function()
  for _, x in ipairs({{"Stop", function() T.press("Stop") end}, {"mission", function() w.mission = true end}, {"off", function() P.over("off") end}}) do
    local r = quietNight() if not r then return end
    T.keep(H.loot) H.loot.BODY = 0
    T.till(3000, function() return #H.loot.rooms() == 2 end)
    shop.use("Go in and search") T.till(4000, function() return r.inside ~= nil and not r.hold end)
    x[2]()
    T.till(20000, function() return H.run == nil end) T.wait(400)
    T.ok(x[1] .. ": let out of the room", shop.inside == false)
    asBefore("in a room, " .. x[1])
  end
end)
sim("a car, and its alarm", function()
  local r = quietNight() if not r then return end
  walk(300, 200)
  local car = me() w.at["car"] = nil
  T.fakeVh("nearby_vehicles", function() return {car} end)
  T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true)
  T.keep(H.loot) H.loot.ALARM = 1
  if not shop.use("Search the car") then return end
  skip(6000) T.wait(500)
  T.ok("searched once", r.stats.searched == 1)
  T.ok("the alarm brings them", H.senses.heard({x = 380, y = 200, z = 10}) ~= nil and T.last("VEHICLE::SET_VEHICLE_ALARM", 2) ~= false, "")
  T.wait(1000) T.ok("not twice", shop.text("Search the car") == nil)
  local calls = T.called("VEHICLE::SET_VEHICLE_ALARM")
  P.over("off")
  T.ok("the alarm is off again", T.called("VEHICLE::SET_VEHICLE_ALARM") == calls + 1)
end)
sim("searching is broken off when you walk away", function()
  local r = quietNight() if not r then return end
  H.loot.search{at = {x = 100, y = 200, z = 10}, ms = 5000, reach = 10, name = "Searching", done = function() r.wrong = true end}
  T.wait(300) walk(110, 200) T.wait(300)
  T.ok("over, and nothing found", r.search == nil and not r.wrong and T.told("you stopped searching"), T.notices())
end)
sim("infected, treated, healed and turned", function()
  local r = quietNight() if not r then return end
  local DRUNK = "PED::_SET_PED_DRUNKNESS"
  T.press("Take medicine") T.ok("an empty bag gives nothing", T.told("you have none"), T.notices())
  H.sick.hit() T.wait(700)
  T.ok("a hit: 8 to 15", r.sick >= 8 and r.sick < 16, r.sick)
  r.bag.medicine, r.bag.antidote = 2, 1
  r.sick = 45 T.wait(700)
  T.ok("from 40 you sway", T.last(DRUNK) == 0.3, tostring(T.last(DRUNK)))
  r.sick = 75 T.wait(1200)
  T.ok("from 70 fever", T.last(DRUNK) == 0.55 and T.told("Fever"), tostring(T.last(DRUNK)))
  T.press("Take medicine") T.wait(300)
  T.ok("medicine: 25 less, and it stands", math.abs(r.sick - 50) < 1 and r.bag.medicine == 1 and r.calm > r.ms, r.sick)
  T.press("Take the antidote") T.wait(700)
  T.ok("the antidote heals", r.sick == 0 and r.bag.antidote == 0 and T.last(DRUNK) == 0.0)
  r.sick, r.calm = 99.9, nil T.till(4000, function() return r.ending end)
  T.ok("at 100 the run is over", r.ending == true)
  T.till(20000, function() return H.run == nil end) T.wait(700)
  asBefore("turned")
  T.ok("and you walk straight", T.last(DRUNK) == 0.0)
end)
sim("rounds out of the bag, and what you had comes back", function()
  local r = quietNight() if not r then return end
  r.bag.ammo = 1 T.press("Load ammunition")
  T.ok("24 more", w.ammo[77] == 40 + H.bag.ROUNDS and r.bag.ammo == 0, w.ammo[77])
  w.gun = 0 r.bag.ammo = 1 T.press("Load ammunition")
  T.ok("nothing in your hand: it stays in the bag", r.bag.ammo == 1)
  P.over("off") T.ok("afterwards the old number", w.ammo[77] == 40, w.ammo[77])
end)
sim("a caller, and one that lies there", function()
  local r = quietNight() if not r then return end
  w.sight = true
  local c = H.herd.make("caller", {x = 100.0, y = 190.0, z = 10.0}) H.dead.up(c)
  T.fake("ENTITY::GET_ENTITY_HEADING", 0.0)
  T.till(6000, function() return c.calledAt ~= nil end)
  T.ok("it calls", c.calledAt ~= nil and T.told("A caller has seen you"), T.notices())
  T.ok("and all of them hear it", (H.senses.heard({x = 100, y = 120, z = 10}) or {}).what == "caller")
  H.herd.leave(c) H.senses.clear() w.sight = false
  local m = H.herd.make("lying", {x = 100.0, y = 230.0, z = 10.0}) H.dead.lie(m) T.wait(1700)
  T.ok("it lies there", m.wait == true and T.called("TASK::TASK_KNOCKED_OUT") > 0)
  walk(100, 228) T.till(4000, function() return not m.wait end)
  T.ok("close by it gets up", not m.wait)
end)

-- ---------------------------------------------------------------- stage 3: the campaign
T.case("rules: the days of the campaign", function()
  local M = H.camp
  T.ok("day, evening, night", M.part(16 * 60) == "day" and M.part(19 * 60) == "evening" and M.part(21 * 60) == "night")
  T.ok("four chapters", select(2, M.chapter(3)) == "Outbreak" and select(2, M.chapter(4)) == "Emptiness" and select(2, M.chapter(11)) == "Gangs" and select(2, M.chapter(21)) == "Storm time")
  T.ok("a new wave every ten days", M.wave(10) == 0 and M.wave(11) == 1 and M.wave(31) == 3)
  local a, _, h = M.press(5, "day", 0) local b, _, g = M.press(5, "night", 0) local c, _, k = M.press(5, "night", 100)
  T.ok("more at night, most after a loud day", a < b and b < c and h == 0 and g > 0 and k > g, string.format("%.2f %.2f %.2f, hordes %d %d", a, b, c, g, k))
  T.ok("no horde in the first night", select(3, M.press(1, "night", 50)) == 0)
  T.ok("fewer in an area you cleared, none in a silent night", M.press(5, "night", 0, true) < b and M.press(5, "night", 0, false, true) == 0)
  T.ok("it never gets out of hand", M.press(900, "night", 100) == 1)
  T.ok("the night ends before midnight", M.END < 24 * 60)
end)
T.case("rules: shelter, hunger and fuel", function()
  local G, B = H.shelter, H.body
  local function night(o) local t = {doors = 70, windows = 60, loud = 0, day = 5, hard = 2, dice = 0.5} for k, v in pairs(o or {}) do t[k] = v end return G.night(t) end
  local d, wi, inn = night()
  T.ok("a home holds a quiet night", inn == 0 and d < 70 and wi < 60, string.format("%.0f, %.0f", d, wi))
  T.ok("noise, light and time make it harder", night{loud = 100} < d and night{light = true} < d and night{day = 30} < d)
  T.ok("a guard helps, a silent night does nothing", night{guards = 1} > d and night{quiet = true} == 70)
  T.ok("a camp in the open is overrun", select(3, G.night{doors = 15, windows = 10, loud = 60, day = 12, hard = 2, dice = 0.5}) > 0)
  local dd, ww = G.wear({doors = 10, windows = 50}, 5, 20)
  T.ok("doors break first", dd == 0 and ww < 50 and ww > 0, ww)
  local t = B.after({food = 80, water = 80, sleep = 90}, 10)
  T.ok("ten hours: thirst before hunger", t.food == 40 and t.water == 20 and t.sleep == 50)
  T.ok("sleep brings sleep back", B.after({food = 80, water = 80, sleep = 20}, 9, true).sleep == 100 and B.after({food = 1, water = 1, sleep = 1}, 50).food == 0)
  T.ok("a tank lasts some kilometres", math.abs(H.fuel.need(20, 100) - 100 * 2000 / H.fuel.FAR - 100 * H.fuel.IDLE) < 1e-6)
end)
T.case("rules: a campaign out of a damaged file", function()
  local c = H.camp.clean({day = "x", hard = 9, minute = 99999, bag = "no", store = {food = 1e9}, shelter = {kind = "castle"}, people = 3, areas = {a = 1}, empty = {r1 = 1, r2 = "z"}})
  T.ok("put right", c.day == 1 and c.hard == 3 and c.minute == nil and c.bag.food == 0 and c.store.food == 99 and c.shelter == nil and next(c.areas) == nil and c.empty.r1 == 1 and c.empty.r2 == nil)
  local o = H.camp.new(2) o.day, o.minute = 7, 1200 o.shelter = {kind = "home", name = "Home", x = 1, y = 2, z = 3, doors = 50, windows = 40, light = true}
  local d = H.camp.clean(vh.json.decode(vh.json.encode(o)))
  T.ok("a good one comes back whole", d.day == 7 and d.minute == 1200 and d.shelter.doors == 50 and d.shelter.light == true and d.bag.food == 2)
  local n = H.camp.new(2) n.bag.food, n.store.food, n.sick = 3, 9, 80
  T.ok("Normal: a third is gone", H.camp.lose(n) == "back" and n.bag.food == 2 and n.store.food == 6 and n.sick == 40)
  T.ok("Hard: it is over", H.camp.lose(H.camp.new(3)) == "over") T.ok("Film: the day once more", H.camp.lose(H.camp.new(1)) == "again")
end)
local files
local function disk()
  files = {}
  T.fakeVh("read_file", function(f) return files[f] end)
  T.fakeVh("write_file", function(f, t) if files.held then error("held") end files[f] = t return true end)
end
T.case("the three places on the disk", function()
  disk()
  local K = H.keep
  T.ok("empty at first", K.load(1) == nil)
  T.ok("written", K.save(1, {day = 3}) == true and K.load(1).day == 3)
  K.save(1, {day = 4})
  T.ok("the one before lies beside it", vh.json.decode(files["campaign-1-copy.json"]).day == 3)
  files["campaign-1.json"] = "{\"day\": 4, "
  local t, why = K.load(1)
  T.ok("a damaged file: the copy", t ~= nil and t.day == 3 and why == "copy")
  files["campaign-2.json"] = vh.json.encode({day = 9, version = 99})
  T.ok("one from a newer version is never written over", K.load(2) == nil and K.save(2, {day = 1}) == false and vh.json.decode(files["campaign-2.json"]).day == 9)
  T.fakeVh("read_file", function(f) if f == "campaign-3.json" then return nil, "held" end return files[f] end)
  T.ok("nor one that somebody holds", K.load(3) == nil and K.save(3, {day = 1}) == false)
  T.ok("best marks only get better", K.better(5, 1, 0) == true and K.better(3, 0, 0) == false and K.better(3, 2, 0) == true and K.best().days == 5 and K.best().people == 2)
end)
local function campaign(o)
  world() disk() shops()
  cfg.day, cfg.place, cfg.hunger, cfg.fuel, cfg.spread = 1, 1, true, true, false
  for k, v in pairs(o or {}) do cfg[k] = v end
  T.press("Begin a new campaign")
  if not T.panel() then T.fail("no question", T.notices()) return end
  T.answer("yes")
  T.till(9000, function() return H.run ~= nil and not H.starting end)
  local r = H.run
  if not r or not r.camp then T.fail("the campaign did not begin", T.notices()) return end
  w.sight = false
  return r
end
sim("a day, a night asleep, and the next day", function()
  local r = campaign() if not r then return end
  T.ok("day one, 16:00", r.camp.day == 1 and math.abs(w.minutes - 16 * 60) <= 1 and files["campaign-1.json"] ~= nil, w.minutes)
  T.ok("others hear that it is the long one", select(2, T.sent("mode_on")).campaign == true)
  T.press("Sleep until the morning") T.ok("not without a shelter", r.hold == nil and T.told("go to your shelter"))
  T.press("Make this my shelter") T.ok("a camp in the open", r.shelter ~= nil and r.shelter.kind == "camp" and r.shelter.doors == 15)
  T.emit("home_folk", {from = "home", list = {{k = "h1", name = "Test Home", x = 200, y = 200, z = 10}}})
  walk(202, 200) T.wait(300) T.press("Make this my shelter") T.ok("your home is better", r.shelter.kind == "home" and r.shelter.name == "Test Home" and r.shelter.doors == 70)
  T.press("Sleep until the morning") T.ok("not by day", r.hold == nil and T.told("from 19:00"))
  r.bag.food, r.bag.material = 5, 1 T.press("Put everything into the store") T.ok("in store", r.store.food == 5 and r.bag.food == 0, H.shelter.stored())
  T.press("Pack for the day") T.ok("packed", r.bag.food == 2 and r.store.food == 3, H.bag.text())
  r.shelter.doors = 40 r.bag.material = 1 T.press("Repair doors or windows") skip(3500) T.wait(400) T.ok("repaired", r.shelter.doors == 40 + H.shelter.PATCH and r.bag.material == 0, r.shelter.doors)
  local food = r.body.food
  r.minute = 19 * 60 + 5 T.wait(1200) T.ok("evening", r.part == "evening" and math.abs(w.minutes - 19 * 60 - 5) <= 2, w.minutes)
  T.press("Sleep until the morning")
  T.till(20000, function() return r.camp.day == 2 and not r.hold end)
  T.ok("the next morning, the same date", r.camp.day == 2 and r.part == "day" and w.day == 6 and math.abs(w.minutes - 16 * 60) <= 1, w.minutes)
  T.ok("rested and hungrier", r.body.food < food and r.body.sleep > 80, H.body.text())
  T.till(3000, function() return T.panel() ~= nil end) T.ok("a report", T.told("Day 2"), T.notices())
  local kept = vh.json.decode(files["campaign-1.json"]) T.ok("kept", kept.day == 2 and kept.shelter.name == "Test Home")
  T.press("Stop") T.till(20000, function() return H.run == nil end) T.wait(700)
  asBefore("the campaign rests")
  T.ok("the difficulty of the page is as it was", cfg.hard == 2)
  while T.panel() do T.answer(nil, "closed") end
  T.press("Go on with the campaign") T.answer("yes") T.till(12000, function() return H.run ~= nil and not H.starting end)
  local q = H.run
  T.ok("and goes on at your shelter", q ~= nil and q.camp.day == 2 and q.shelter ~= nil and S.far(w.at[id(me())], q.shelter) < 2, q and q.camp.day)
  P.over("off") asBefore("switched off")
end)
sim("a night held awake, with a horde at the door", function()
  local r = campaign() if not r then return end
  r.camp.day = 4 T.press("Make this my shelter") r.shelter.doors, r.shelter.windows = 10, 0.5
  r.minute = 21 * 60 + 41 T.till(3000, function() return r.horde ~= nil end)
  T.ok("the horde of the night", r.horde ~= nil and T.told("A horde is coming"))
  for i = 1, 4 do local m = H.herd.make("shambler", {x = 104.0 + i, y = 200.0, z = 10.0}) if m then H.dead.up(m) end end
  T.till(20000, function() return r.shelter.doors < 10 end) T.ok("they wear your doors down", r.shelter.doors < 10, r.shelter.doors)
  r.minute = H.camp.END - 0.05 T.till(25000, function() return r.camp.day == 5 and not r.hold end)
  T.ok("morning, and nobody is left", r.camp.day == 5 and #H.herd.list == 0, #H.herd.list)
  P.over("off")
end)
for i, what in ipairs({"again", "back", "over"}) do
  sim("overwhelmed in the campaign: " .. what, function()
    local r = campaign({hard = i}) if not r then return end
    T.press("Make this my shelter") r.camp.day, r.store.food = 6, 9 r.shelter = H.shelter.clean({kind = "home", name = "Home", x = 150, y = 200, z = 10, doors = 50, windows = 50})
    walk(300, 300) w.health[id(me())] = 20
    if what == "over" then
      T.till(20000, function() return H.run == nil end) T.wait(700)
      T.ok("the campaign is over", vh.json.decode(files["campaign-1.json"]).over == true) asBefore("campaign over")
      while T.panel() do T.answer(nil, "closed") end
      T.press("Go on with the campaign") T.ok("it cannot go on", T.told("this campaign is over") and H.run == nil)
      return
    end
    T.till(20000, function() return r.hold ~= nil end) T.till(20000, function() return not r.hold end)
    T.ok("the mode goes on at the shelter", H.run == r and S.far(w.at[id(me())], r.shelter) < 2)
    T.ok("the day", r.camp.day == (what == "again" and 6 or 7), r.camp.day)
    T.ok("the supplies", r.store.food == (what == "again" and 9 or 6), r.store.food)
    T.ok("on your feet again", w.health[id(me())] >= 120, w.health[id(me())])
    P.over("off") asBefore("after it")
  end)
end
sim("a mission, a load and a death keep the campaign", function()
  local r = campaign() if not r then return end
  r.camp.day = 3 w.mission = true T.till(4000, function() return H.run == nil end)
  asBefore("mission") T.ok("kept on day 3", vh.json.decode(files["campaign-1.json"]).day == 3)
  r = campaign() if not r then return end
  r.camp.day = 8 T.emit("player_spawned", {why = "load"}) T.wait(300)
  T.ok("a load does not take it back", H.run == nil and vh.json.decode(files["campaign-1.json"]).day == 8)
  r = campaign() if not r then return end
  r.camp.day, r.store.food = 8, 9 w.dead[id(me())] = true T.till(4000, function() return H.run == nil end)
  local c = vh.json.decode(files["campaign-1.json"]) T.ok("a death costs a third and the day", c.day == 9 and c.store.food == 6, c.day)
end)
sim("the clock is turned by somebody, and nothing is lost", function()
  local r = campaign() if not r then return end
  T.wait(1000) w.minutes = 3 * 60 T.wait(1800)
  T.ok("back to the campaign's hour", math.abs(w.minutes - 16 * 60) <= 1, w.minutes)
  files.held = true r.minute = 19 * 60 H.changed(true) T.ok("a disk that refuses is told", T.told("cannot be kept"), T.notices()) files.held = nil
  P.over("off")
end)
sim("an empty tank, and a can", function()
  local r = campaign() if not r then return end
  local ENGINE = "VEHICLE::SET_VEHICLE_ENGINE_ON"
  w.car, w.speed = me(), 20 T.wait(1200)
  local key = tostring(w.car) T.ok("a car of the street has some", (r.tanks[key] or 0) > 5, r.tanks[key])
  local had = r.tanks[key] T.wait(2000) T.ok("driving takes it", r.tanks[key] < had, r.tanks[key])
  r.tanks[key] = 0.01 T.wait(1000) T.ok("empty: the engine stands", r.tanks[key] == 0 and T.called(ENGINE) > 0 and T.last(ENGINE, 2) ~= nil and T.told("the tank is empty"), T.notices())
  r.bag.fuel = 1 T.press("Fill up a car") T.wait(800) T.ok("a can: it runs again", r.tanks[key] > 30 and r.bag.fuel == 0, r.tanks[key])
  P.over("off")
end)
sim("hunger wears you down and does not kill", function()
  local r = campaign() if not r then return end
  r.body.food, r.body.water = 0, 20 T.fake(HEALTH, function(e) return w.health[id(e)] or 200 end) w.health[id(me())] = 74
  T.wait(5500) T.ok("a little at a time", w.health[id(me())] < 74 and w.health[id(me())] >= 66, w.health[id(me())])
  r.bag.food, r.bag.water = 1, 1 T.press("Eat something") T.press("Drink something") T.ok("eaten and drunk", r.body.food >= 44 and r.body.water > 60, H.body.text())
  P.over("off")
end)

-- ---------------------------------------------------------------- stage 4: people, the radio, events, another group
T.case("rules: survivors", function()
  local G = H.people
  local list = {}
  for _ = 1, 8 do local p = G.new(list, math.random) list[#list + 1] = p end
  local names, same = {}, false for _, p in ipairs(list) do same = same or names[p.name] ~= nil names[p.name] = true end
  T.ok("nobody is there twice", #list == 8 and not same)
  T.ok("six out of a file, the broken ones left out", #G.clean(list) == 6 and #G.clean({{name = "X", job = "pilot", flaw = "slow"}, 5}) == 0)
  local function one(flaw, job, mood) return {name = "A", job = job or "guard", flaw = flaw or "slow", life = 50, mood = mood or 70} end
  local store = {food = 3, water = 3} local a = {one(), one("hungry")}
  local gone, hungry = G.night(a, store, function() return 0.9 end)
  T.ok("they eat, one for two, and get better", store.food == 0 and store.water == 1 and #gone == 0 and hungry == 0 and a[1].life == 75, store.food)
  local b = {one(nil, nil, 20), one(nil, nil, 90)} gone, hungry = G.night(b, {food = 0, water = 0}, function() return 0.9 end)
  T.ok("without food somebody leaves", #gone == 1 and #b == 1 and hungry == 2)
  local s = {food = 5, water = 5} G.night({one(nil, "cook")}, s, function() return 0 end) T.ok("a cook saves food", s.food == 5 and s.water == 4)
  local c = {one("moody"), one()} G.night(c, {food = 9, water = 9}, function() return 0 end) T.ok("a quarrel costs the others their mood", c[2].mood < c[1].mood)
end)
T.case("rules: what a day brings", function()
  local E = H.events
  T.ok("nothing on the first day", E.plan(1, 0) == nil)
  T.ok("a drop, a bell, a patrol, or nothing", E.plan(3, 0.1) == "drop" and E.plan(3, 0.4) == "bell" and E.plan(3, 0.6) == "patrol" and E.plan(3, 0.9) == nil)
  T.ok("the silent night only later", E.plan(3, 0.7) == nil and E.plan(6, 0.7) == "still")
  T.ok("the others get more", H.rivals.many(11) == 2 and H.rivals.many(20) == 3 and H.rivals.many(40) == 4)
  local q = H.radio.where({{id = "a", x = 20, y = 0}, {id = "b", x = 300, y = 0}, {id = "c", x = 5000, y = 0}, {id = "d", x = 400, y = 0}}, {x = 0, y = 0}, function(x) return x end, function(i) return i == "d" end)
  T.ok("a call comes from a room that is neither too near, nor too far, nor searched", q ~= nil and q.id == "b")
  local none = true for day = 1, 60 do for k = 0, 20 do local e = E.plan(day, k / 20) none = none and (e == nil or e == "still" or e == "drop" or e == "bell" or e == "patrol") end end T.ok("nothing else", none)
end)
sim("somebody calls, is fetched and goes along", function()
  local r = campaign() if not r then return end
  r.wantsCall, r.today = false, nil
  T.keep(H.loot) H.loot.BODY = 0
  T.till(3000, function() return #H.loot.rooms() == 2 end)
  T.fakeVh("marker_add", function() w.marks = (w.marks or 0) + 1 return 7 end) T.fakeVh("marker_remove", function() w.marks = w.marks - 1 return true end)
  T.ok("the radio", H.radio.new(r) == true and r.call.room == "r2" and w.marks == 1 and T.told("This is " .. r.call.person.name), T.notices())
  r.call.room = "r1"                                -- the room beside you
  shop.use("Go in and search") T.till(6000, function() return r.inside ~= nil and not r.hold end)
  T.till(3000, function() return shop.text("Come with me") ~= nil end)
  T.ok("they are in there", shop.text("Come with me") ~= nil and H.cast.count("caller") == 1)
  local name = r.call.person.name shop.use("Come with me")
  T.ok("one of yours now, and the mark is gone", #r.camp.people == 1 and r.camp.people[1].name == name and r.call == nil and w.marks == 0 and vh.json.decode(files["campaign-1.json"]).people[1].name == name)
  H.loot.leave() T.till(4000, function() return H.cast.count("friend") == 1 end)
  local a = H.cast.list[1] T.ok("beside you in the street", a ~= nil and a.kind == "friend" and a.person.name == name)
  T.till(3000, function() return a.task == "follow" end) T.ok("they follow", a.task == "follow", a.task)
  local m = H.herd.make("shambler", {x = 104.0, y = 200.0, z = 10.0}) H.dead.up(m) w.at[id(a.ped)] = {x = 103, y = 200, z = 10} w.at[id(m.ped)] = {x = 104, y = 200, z = 10}
  T.till(3000, function() return a.task == "fight" end) T.ok("they fight", a.task == "fight", a.task)
  local life = a.life T.till(15000, function() return a.life < life end) T.ok("and can be hurt", a.life < life, a.life)
  T.ok("never turned", H.herd.may(a.ped) == false)
  a.life = 1 T.till(8000, function() return a.gone ~= nil end) T.ok("lost for good", a.gone ~= nil and #r.camp.people == 0 and T.told(name .. " is dead"), #r.camp.people)
  P.over("off") asBefore("with people")
end)
sim("too late for the radio", function()
  local r = campaign() if not r then return end
  r.wantsCall, r.today = false, nil T.till(3000, function() return #H.loot.rooms() == 2 end) H.radio.new(r) if not r.call then return T.fail("a call") end
  r.minute = r.call.till T.till(3000, function() return r.call == nil end) T.ok("the radio is silent", r.call == nil and T.told("could not wait"), T.notices())
  P.over("off")
end)
sim("two go along, from the shelter", function()
  local r = campaign() if not r then return end
  r.wantsCall, r.today = false, nil T.press("Make this my shelter")
  for i = 1, 3 do r.camp.people[i] = {name = "P" .. i, sex = "f", job = "guard", flaw = "slow", life = 100, mood = 70} end
  for i = 1, 2 do T.press("Take somebody along") T.answer("p" .. i) T.till(3000, function() return H.cast.count("friend") == i end) end
  T.ok("two", H.cast.count("friend") == 2) T.press("Take somebody along") T.ok("not three", T.told("two go along at most"))
  for _, a in ipairs(H.cast.list) do w.at[id(a.ped)] = {x = 102, y = 200, z = 10} end
  T.ok("a guard at home counts", H.helped("guard") and not H.helped("medic"))
  local mine = id(me()) w.car, w.speed = me(), 0 T.fake("PED::GET_VEHICLE_PED_IS_USING", function(p) return id(p) == mine and w.car or nil end) T.fake("VEHICLE::IS_VEHICLE_SEAT_FREE", true) T.till(3000, function() return H.cast.list[1].task == "enter" end) T.ok("they get in", H.cast.list[1].task == "enter")
  w.car = nil T.press("Send them back to the shelter") T.ok("sent back", H.cast.count("friend") == 0 and #r.camp.people == 3)
  P.over("off") asBefore("after going along")
end)
local function drop(day)
  local r = campaign() if not r then return end
  r.camp.day = day r.wantsCall, r.today, r.eventAt = false, "drop", r.minute
  T.fakeVh("marker_add", function() w.marks = (w.marks or 0) + 1 return 7 end) T.fakeVh("marker_remove", function() w.marks = w.marks - 1 return true end)
  T.fakeVh("spawn_object", function() w.live = (w.live or 0) + 1 return me() end)
  T.till(4000, function() return r.event ~= nil end) if not r.event then T.fail("a drop", T.notices()) return end
  return r
end
sim("a supply drop", function()
  local r = drop(3) if not r then return end
  T.ok("told and marked", T.told("A supply drop came down") and w.marks == 1)
  T.ok("they hear it, too", (H.senses.heard({x = r.event.at.x + 50, y = r.event.at.y, z = 10}) or {}).what == "the drop")
  walk(r.event.at.x, r.event.at.y) if not shop.use("Open the supply drop") then return end
  skip(5500) T.wait(600) local c = 0 for k, v in pairs(r.bag) do c = c + v end
  T.ok("five to seven things", c >= 5 and r.event == nil and w.marks == 0, H.bag.text())
  P.over("off") asBefore("after a drop")
end)
for _, how in ipairs({"share", "go", "fight"}) do
  sim("another group at the drop: " .. how, function()
    local r = drop(12) if not r then return end
    local was = math.random math.random = function(...) if select("#", ...) == 0 then return 0.3 end return was(...) end T.later(function() math.random = was end)
    local e = r.event walk(e.at.x + 10, e.at.y) T.till(6000, function() return T.panel() ~= nil and H.cast.count("rival") == 2 end)
    T.ok("they talk first", T.panel() ~= nil and H.cast.count("rival") == 2, H.cast.count("rival")) if not T.panel() then return P.over("off") end
    T.answer(how) T.wait(1200)
    if how == "go" then T.ok("they take it", r.event == nil)
    elseif how == "share" then T.ok("half is yours", e.share == 0.5 and not e.gang and r.event == e)
    else
      T.ok("they fight", r.gang.angry == true and H.cast.list[1].task == "you")
      for _, a in ipairs(H.cast.list) do w.dead[id(a.ped)] = true end T.wait(1200) T.ok("beaten: all is yours", not e.gang and e.share == 1 and r.event == e)
    end
    local calm = T.called("TASK::TASK_WANDER_STANDARD") local left = 0 for _, a in ipairs(H.cast.list) do if S.alive(a.ped) then left = left + 1 end end
    P.over("off") T.ok("whoever still stands walks away", T.called("TASK::TASK_WANDER_STANDARD") >= calm + left and #H.cast.list == 0) asBefore("after another group, " .. how)
  end)
end
sim("a bell, the last patrol, a silent night", function()
  local r = campaign() if not r then return end
  r.camp.day, r.wantsCall, r.today, r.eventAt = 6, false, "bell", r.minute T.till(3000, function() return r.event ~= nil end)
  local e = r.event T.till(3000, function() return e.rangAt ~= nil end) local s = H.senses.heard({x = e.at.x + 200, y = e.at.y, z = 10})
  T.ok("the bell is heard far away", s ~= nil and s.what == "bell") r.minute = e.till + 0.1 T.wait(1200) T.ok("and falls silent", r.event == nil)
  r.today, r.eventAt = "patrol", r.minute T.till(3000, function() return r.event ~= nil end) e = r.event
  walk(e.at.x + 5, e.at.y) T.till(6000, function() return H.cast.count("patrol") == 2 and e.from ~= nil end) T.ok("two officers and those they hold off", H.cast.count("patrol") == 2) T.wait(1700)
  r.stats.beaten = r.stats.beaten + 3 T.wait(1200) T.ok("you helped: they share what they have", r.event == nil and T.told("We pull out now") and r.bag.ammo == 2, H.bag.text())
  r.today = "still" r.minute = H.camp.NIGHT T.till(4000, function() return r.still == true and r.share == 0 end) T.ok("a silent night", r.still == true and r.share == 0 and T.told("It is quiet tonight")) r.minute = H.camp.NIGHT + 45 T.wait(1200) T.ok("without a horde", r.horde == nil)
  P.over("off") asBefore("after events")
end)
sim("a storm: nobody hears, nobody sees, and something comes out of the reeds", function()
  local r = campaign() if not r then return end
  r.camp.day, r.part = 21, nil r.minute = H.camp.NIGHT T.wait(1200)
  T.ok("the sky", w.sky == vh.joaat(C.storm) & 0xFFFFFFFF and r.stormy == true) T.ok("less is heard and seen", H.storm < 0.5 and H.dim < 0.5)
  T.ok("swamp creatures", H.kindFor(false, 0.25) == "swamp" and H.kindFor(true, 0.25) ~= "swamp")
  P.over("off") asBefore("after a storm") T.ok("ears and eyes as before", H.storm == nil and H.dim == nil)
end)

-- ---------------------------------------------------------------- stage 5: animals, the dog, pictures and films
T.case("rules: animals and the dog's nose", function()
  T.ok("an animal falls to any hit, on Hard, too", H.dead.hurt(60, 25, false, 3, "beast") == 35 and H.dead.hurt(60, 25, false, 3, "shambler") == 60)
  local function no() return false end
  local list = {{up = true, at = {x = 30, y = 0, z = 0}}, {up = true, at = {x = 15, y = 0, z = 0}}, {up = true, at = {x = 2, y = 0, z = 0}}, {at = {x = 8, y = 0, z = 0}}}
  T.ok("the nearest you may not have noticed", H.warner.which(list, {x = 0, y = 0}, no) == list[2])
  T.ok("nothing for those in the picture", H.warner.which(list, {x = 0, y = 0}, function() return true end) == nil)
end)
sim("infected animals, only when wanted", function()
  local r = quietNight() if not r then return end cfg.beasts = false T.ok("off from the start", H.kindFor(false, 0.35) ~= "beast")
  cfg.beasts, r.late = true, true T.ok("made ones only", H.kindFor(false, 0.35) == "beast" and H.kindFor(true, 0.35) ~= "beast")
  local key = H.herd.look("beast") T.ok("a model there is", key ~= nil, key)
  local m = H.herd.make("beast", {x = 110.0, y = 200.0, z = 10.0}) if not m then return T.fail("one of them") end
  local packs = T.called("PED::APPLY_PED_DAMAGE_PACK") H.dead.up(m) T.ok("no blood pack and no gait for people", T.called("PED::APPLY_PED_DAMAGE_PACK") == packs and m.style == nil)
  P.over("off") asBefore("after animals")
end)
sim("the dog hears them", function()
  local r = quietNight() if not r then return end
  local at vh.on("dog_alert", function(_, v) at = v vh.emit("dog_alerted", {from = v.from, name = "Rex"}) end)
  local m = H.herd.make("shambler", {x = 100.0, y = 225.0, z = 10.0}) H.dead.up(m) w.sight = false
  T.till(4000, function() return at ~= nil end) T.wait(200)
  T.ok("asked where they are", at ~= nil and at.from == "outbreak") T.ok("told with a direction", T.told("Rex growls: something is to the north"), T.notices())
  P.over("off")
end)
sim("the free camera: everybody stands", function()
  local r = quietNight() if not r then return end
  local m = H.herd.make("shambler", {x = 101.0, y = 200.0, z = 10.0}) H.dead.up(m) T.wait(400)
  local scene = "photo" T.fakeVh("scene", function() return scene, "on_foot" end) w.rows["Freecam"] = true T.wait(700)
  local ms, health, still = r.ms, w.health[id(me())], T.called("TASK::TASK_STAND_STILL") T.wait(2000)
  T.ok("no time and no hit", r.ms == ms and w.health[id(me())] == health and still > 0, r.ms - ms)
  w.rows["Freecam"] = false T.wait(900) T.ok("then it goes on, also with the clean picture", r.ms > ms)
  w.rows["Freecam"] = true T.wait(700) w.mission = true T.till(3000, function() return H.run == nil end) T.ok("a mission still ends it", H.run == nil) asBefore("out of the free camera")
end)
sim("for filming they do not see you", function()
  local r = quietNight() if not r then return end
  cfg.tame = true local m = H.herd.make("shambler", {x = 101.0, y = 200.0, z = 10.0}) H.dead.up(m)
  local health = w.health[id(me())] T.wait(3500) T.ok("nobody does anything to you", w.health[id(me())] == health and m.sees == false and (m.hitAt == nil))
  cfg.tame = false P.over("off") asBefore("after filming")
end)
sim("a hit infects, and sounds are only sent when switched on", function()
  local r = quietNight() if not r then return end
  cfg.infect = true H.onHit({kind = "shambler"}) T.ok("infected", (r.sick or 0) >= 8, r.sick)
  H.sound("horde", nil, 1) T.ok("silent", T.sent("outbreak_sound") == 0) T.keep(C) C.sounds = true H.sound("caller", {x = 1, y = 2, z = 3}) T.wait(60)
  T.ok("sent", T.sent("outbreak_sound") == 1) P.over("off")
end)

-- ---------------------------------------------------------------- what belongs to whom, and to which save
local LUCIA = 0x7777
sim("X1 switch to the other character", function()
  if not started() then return end
  local clock = w.minutes
  local key = vh.model_key
  T.fakeVh("model_key", function(e) if e == me() and w.lucia then return LUCIA end return key(e) end)
  w.lucia = true
  T.emit("player_spawned", {why = "switch"})
  T.wait(300)
  T.ok("X1 clock back after the switch", w.minutes == 14 * 60 + 20, w.minutes)
  T.ok("X1 weather back after the switch", w.sky == 0x1111, string.format("%X", w.sky))
  T.wait(1700)
  w.minutes, w.sky = 9 * 60, 0x3333          -- hours later, another day
  w.day = 8
  w.lucia = false
  T.till(9000, function() return vh.store.get("borrowed", nil) == nil end)
  T.ok("X1 Jason again: the clock of now stays", w.minutes == 9 * 60, w.minutes)
  T.ok("X1 weather of now stays", w.sky == 0x3333, string.format("%X", w.sky))
end)
sim("X2 a save the menu does not know: the store stays as it is", function()
  if not started() then return end
  w.ammo[77], w.minutes, w.sky, w.day = 500, 9 * 60, 0x3333, 2      -- the loaded save
  T.emit("save_loaded", {matched = false, from = "unknown"})
  T.emit("player_spawned", {why = "load"})
  T.wait(3000)
  T.ok("X2 the loaded save's ammunition", w.ammo[77] == 500, w.ammo[77])
  T.ok("X2 the loaded save's clock", w.minutes == 9 * 60, w.minutes)
  T.ok("X2 the loaded save's weather", w.sky == 0x3333, string.format("%X", w.sky))
end)
sim("X3 what Jason is owed, and Lucia begins a night", function()
  if not started() then return end
  w.dead[id(me())] = true
  T.till(5000, function() return H.run == nil end)
  w.dead[id(me())] = nil w.health[id(me())] = 200
  T.ok("X3 owed", (vh.store.get("borrowed", {}).ammo or {})["77"] == 40)
  while T.panel() do T.answer(nil, "closed") end
  go()                                            -- at once, before the five seconds are over
  T.ok("X3 a second night began", H.run ~= nil)
  P.over("off")
  T.wait(1700)
  T.ok("X3 ammunition of the first night came back", w.ammo[77] == 40, w.ammo[77])
end)
local function slowly()                            -- as if a whole herd had to be taken away first
  T.keep(P) local sweep = P.sweepOut P.sweepOut = function(r) vh.wait(700) return sweep(r) end
end
sim("X4 overwhelmed in a room of the campaign", function()
  local r = campaign() if not r then return end
  r.camp.day, r.store.food = 6, 90 slowly()
  T.keep(H.loot) H.loot.BODY = 0
  T.till(3000, function() return #H.loot.rooms() == 2 end)
  if not shop.use("Go in and search") then return end
  T.till(4000, function() return r.inside ~= nil and not r.hold end)
  for i = 1, 3 do local m = H.herd.make("shambler", {x = 104.0 + i, y = 240.0, z = 10.0}) if m then H.dead.up(m) end end
  local n0 = #H.herd.list
  w.health[id(me())] = 20
  T.till(20000, function() return r.hold ~= nil end) T.till(15000, function() return not r.hold end) T.wait(1000)
  T.ok("X4 one day is lost", r.camp.day == 7, r.camp.day .. ", herd " .. n0)
  T.ok("X4 one third is lost", r.store.food == 60, r.store.food)
  P.over("off")
end)
sim("X5 the night held in a room", function()
  local r = campaign() if not r then return end
  r.camp.day = 6 slowly()
  T.keep(H.loot) H.loot.BODY = 0
  T.till(3000, function() return #H.loot.rooms() == 2 end)
  if not shop.use("Go in and search") then return end
  T.till(4000, function() return r.inside ~= nil and not r.hold end)
  for i = 1, 3 do local m = H.herd.make("shambler", {x = 104.0 + i, y = 240.0, z = 10.0}) if m then H.dead.up(m) end end
  r.minute = H.camp.END - 0.02
  T.till(20000, function() return r.hold ~= nil end) T.till(15000, function() return not r.hold end) T.wait(1000)
  T.ok("X5 the next day is day 7", r.camp.day == 7, r.camp.day)
  P.over("off")
end)
sim("X6 clean recording mode or freecam over midnight", function()
  world() local r = go() if not r then return end
  T.fakeVh("scene", function() return "photo", "on_foot" end)
  local base, from = 23 * 60 + 54, vh.ticks()      -- the game's clock goes on: two minutes a second
  local function roll() local a = base + (vh.ticks() - from) / 500 if a >= 1440 then w.day, base, from = w.day + 1, a - 1440, vh.ticks() a = base end return math.floor(a) end
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return roll() // 60 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return roll() % 60 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() roll() return w.day end)
  T.fake("CLOCK::SET_CLOCK_TIME", function(h, m) roll() base, from = h * 60 + m, vh.ticks() end)
  local ms = r.ms
  T.wait(2000)
  T.ok("X6 the mode goes on", r.ms > ms, r.ms - ms)
  w.rows["Freecam"] = true T.wait(700) ms = r.ms T.wait(2000)
  T.ok("X6 in the free camera it stands", r.ms == ms, r.ms - ms)
  T.press("Stop") T.till(20000, function() return H.run == nil end) T.wait(700)
  T.ok("X6 the date", w.day == 6, w.day)
end)
sim("X7 a load while the picture is dark", function()
  local dim = {}
  local r = campaign() if not r then return end
  T.fakeVh("dim", function(a) dim[#dim + 1] = a end)
  C.dark = 1
  r.camp.day = 3 r.minute = H.camp.END - 0.02
  T.till(9000, function() return dim[#dim] == 1 end)
  T.emit("player_spawned", {why = "load"}) T.wait(1700)
  T.ok("X7 the picture is light again", dim[#dim] == 0, tostring(dim[#dim]) .. ", " .. #dim)
end)
sim("X11 the night is won in a room, late", function()
  local r = quietNight() if not r then return end
  T.keep(H.loot) H.loot.BODY = 0 C.dark = 0.4
  T.till(3000, function() return #H.loot.rooms() == 2 end)
  shop.use("Go in and search") T.till(4000, function() return r.inside ~= nil and not r.hold end)
  local base, from = 23 * 60 + 56, vh.ticks()      -- five seconds are a minute; the mode's own guard only steps in at 23:57
  local function abs() return base + (vh.ticks() - from) / 5000 end
  local function roll() local a = abs() if a >= 1440 then w.day, base, from = w.day + 1, a - 1440, vh.ticks() end return math.floor(abs()) end
  T.fake("CLOCK::GET_CLOCK_HOURS", function() return roll() // 60 end) T.fake("CLOCK::GET_CLOCK_MINUTES", function() return roll() % 60 end)
  T.fake("CLOCK::GET_CLOCK_DAY_OF_MONTH", function() roll() return w.day end)
  T.fake("CLOCK::SET_CLOCK_TIME", function(h, m) roll() base, from = h * 60 + m, vh.ticks() end)
  T.fake("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", false)
  T.wait(1000)
  r.len = r.ms
  T.till(60000, function() return H.run == nil end) T.wait(700)
  T.ok("X11 the date", w.day == 6, w.day .. " " .. T.notices())
end)
sim("X12 Film: that did not happen", function()
  local r = campaign({hard = 1}) if not r then return end
  r.camp.day, r.store.food, r.store.water = 12, 40, 40 T.keep(math) math.random = function(a, b) return a and (b and a or 1) or 0.1 end      -- the dice for a gang at the store
  r.camp.people[1] = {name = "Rosa", sex = "f", job = "medic", flaw = "hungry", life = 100, mood = 20}
  r.camp.people[2] = {name = "Hank", sex = "m", job = "medic", flaw = "slow", life = 100, mood = 70}
  w.health[id(me())] = 20
  T.till(20000, function() return r.hold ~= nil end) T.till(20000, function() return not r.hold end)
  T.ok("X12 the same day, the same supplies", r.camp.day == 12 and r.store.food == 40, r.camp.day .. ", food " .. r.store.food .. " " .. T.notices())
  P.over("off")
end)

-- ---------------------------------------------------------------- the way back, further
local function lucia()                              -- the other one of the two is played
  local key = vh.model_key
  T.fakeVh("model_key", function(e) if e == me() and w.lucia then return LUCIA end return key(e) end)
  w.lucia = true
  T.emit("player_spawned", {why = "switch"})
  T.wait(300)
end
local function owed(who) return ((vh.store.get("borrowed_others", nil) or {})[who] or {}).ammo ~= nil end
sim("each of the two has a mark of their own", function()
  if not started() then return end
  local jason = vh.store.get("borrowed", {}).who
  w.ammo[77] = 10
  lucia()
  T.ok("the night is over at once, the rest is Jason's", H.run == nil and vh.store.get("borrowed", {}).rest == true)
  w.ammo[77] = 90
  T.wait(1700)
  T.ok("nothing of his goes to Lucia", w.ammo[77] == 90, w.ammo[77])
  while T.panel() do T.answer(nil, "closed") end
  go()
  T.ok("Lucia may begin a night of hers", H.run ~= nil and vh.store.get("borrowed", {}).who == string.format("%X", LUCIA) and owed(jason))
  w.ammo[77] = 1
  P.over("off")
  T.ok("Lucia has hers again", w.ammo[77] == 90 and vh.store.get("borrowed", nil) == nil and owed(jason), w.ammo[77])
  w.lucia, w.ammo[77] = false, 25                   -- he had 10 at the end and has bought 15
  T.emit("player_spawned", {why = "switch"})
  T.till(9000, function() return not owed(jason) end)
  T.ok("Jason has his 40 and the 15 he bought", w.ammo[77] == 55, w.ammo[77])
end)
sim("a new body and nobody says why", function()
  if not started() then return end
  w.dead[id(me())] = true
  T.till(5000, function() return H.run == nil end)
  w.dead[id(me())] = nil w.health[id(me())] = 200
  local few = w.ammo[77]
  T.emit("player_spawned", {})
  T.wait(1700)
  T.ok("it waits: a save may have been loaded", w.ammo[77] == few and P.whyNot() ~= nil, w.ammo[77])
  T.till(30000, function() return vh.store.get("borrowed", nil) == nil end)
  T.ok("no save was loaded: everything comes back", w.ammo[77] == 40, w.ammo[77])
end)
sim("a load that nobody can name", function()
  if not started() then return end
  w.save = {matched = true, on = false}
  T.emit("player_spawned", {why = "load"})
  w.ammo[77], w.minutes = 500, 9 * 60
  T.wait(3000)
  T.ok("the loaded save counts", w.ammo[77] == 500 and w.minutes == 9 * 60 and vh.store.get("borrowed", nil) == nil, w.ammo[77])
  T.ok("and a night may begin again", P.whyNot() == nil, P.whyNot())
end)
sim("a known save from the middle of a night is loaded in the night", function()
  if not started() then return end
  T.wait(1000)
  w.ammo[77], w.minutes, w.sky = 3, 22 * 60, 0x9999
  T.mark()
  T.emit("player_spawned", {why = "load"})
  T.wait(1000)
  local c, v = T.sent("mode_on")
  T.ok("until then the others are told which hour is yours", c >= 1 and v and v.on == true and v.hour == 14 and v.minute == 20, v and tostring(v.hour))
  T.emit("save_loaded", {matched = true, on = true})
  T.till(9000, function() return vh.store.get("borrowed", nil) == nil end) T.wait(1200)
  T.ok("everything of yours is put right", w.ammo[77] == 40 and w.minutes == 14 * 60 + 20, w.ammo[77] .. ", " .. w.minutes)
  T.ok("and they hear that it is over", select(2, T.sent("mode_on")).on == false)
end)
sim("weapons and armour", function()
  world()
  w.guns, w.armour = {}, 60.0
  local list = {}
  for key in vh.read_file("guns.txt"):gmatch("\n(0x%x+)|") do list[#list + 1] = math.tointeger(tonumber(key)) end
  T.ok("the list is there", #list == 62, #list)
  w.guns[list[1]], w.guns[list[2]] = true, true
  T.fake("WEAPON::HAS_PED_GOT_WEAPON", function(_, g) return w.guns[g] == true end)
  T.fake("PED::VI_GET_PED_VITAL", function() return w.armour end) T.fake("PED::VI_SET_PED_VITAL", function(_, v) w.armour = v end)
  T.fakeVh("give_weapon", function(_, g) w.guns[g] = true return true end)
  if not go() then return T.ok("it did not begin", false, T.notices()) end
  w.guns[list[2]], w.guns[list[3]], w.armour = nil, true, 5.0
  P.over("off")
  T.ok("the one thrown away is back, the one picked up stays", w.guns[list[1]] and w.guns[list[2]] and w.guns[list[3]])
  T.ok("armour", w.armour == 60.0, w.armour)
  w.guns[list[2]] = nil T.wait(1700)
  T.ok("what you throw away afterwards is gone", not w.guns[list[2]])
end)
sim("a group you leave behind", function()
  local r = campaign() if not r then return end
  local how
  vh.after(0, function() H.rivals.meet(r, {x = 110.0, y = 200.0, z = 10.0}, function(x) how = x end) end)
  T.till(6000, function() return r.gang ~= nil end)
  T.ok("they are there", H.cast.count("rival") > 0 and how == nil, H.cast.count("rival"))
  walk(500, 200) T.till(2000, function() return H.cast.count("rival") == 0 end)
  T.ok("their places are free again, and what they guarded is open", H.cast.count("rival") == 0 and how == "left", tostring(how))
  P.over("off")
end)
sim("another mod holds the police", function()
  world() w.stars = 1
  T.ok("it does not begin", tostring(P.whyNot()):find("keeps the police away", 1, true) ~= nil, P.whyNot())
  w.stars, w.rows["Never wanted"] = 0, true
  T.ok("with Never wanted it does", P.whyNot() == nil, P.whyNot())
end)
sim("the others hear of it before the clock is turned, and again and again", function()
  world()
  local at
  T.fake("CLOCK::SET_CLOCK_TIME", function(h, m) if not at then at = T.sent("mode_on") end w.minutes = h * 60 + m end)
  if not go() then return T.ok("it did not begin", false, T.notices()) end
  T.ok("first the word, then the clock", (at or 0) >= 1, at)
  T.set("saidAt", -1e9, "=night") T.mark() T.wait(4000)
  T.ok("the job is said again", T.sent("job_on") == 1, T.sent("job_on"))
end)
sim("the engine and the sway", function()
  if not started() then return end
  local on = {}
  T.fake("VEHICLE::SET_VEHICLE_ENGINE_ON", function(_, v) on[#on + 1] = v end)
  T.set("held", me(), "=fuel") P.over("off")
  T.ok("a car you left stays off", on[#on] == false, tostring(on[#on]))
  local r = quietNight() if not r then return end
  local sways = {}
  T.fake("PED::_SET_PED_DRUNKNESS", function(e, _, v) sways[id(e)] = v end)
  r.sick = 45 T.till(2000, function() return (sways[id(me())] or 0) > 0 end)
  local jason, other = me(), walkers[1]
  T.ok("you sway", (sways[id(jason)] or 0) > 0)
  T.fake("PLAYER::PLAYER_PED_ID", other)
  T.emit("player_spawned", {why = "switch"}) T.wait(300)
  T.ok("the one you leave stands straight again", sways[id(jason)] == 0.0 and H.run == nil, tostring(sways[id(jason)]))
end)

-- ---------------------------------------------------------------- the real street: about two minutes, outside and on foot
if not T.rehearsal then T.case("in the game: one short night with pictures", function()
  local n = vh.native
  local why = P.whyNot() or vh.mission() ~= false and "a mission is running"
  if why then return T.skip("a short night", why) end
  T.keep(cfg)
  cfg.length, cfg.hordes, cfg.spread, cfg.sky, cfg.after, cfg.number = 1, true, true, true, 2, 2
  local function state()
    local _, cars = vh.row_state("City", "Traffic")
    local _, people = vh.row_state("City", "Pedestrians")
    return {cars = cars, people = people, stars = n("PLAYER::GET_MAX_WANTED_LEVEL"), health = n(HEALTH, me()), day = n("CLOCK::GET_CLOCK_DAY_OF_MONTH"), minute = n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES"),
      sky = n("MISC::GET_PREV_WEATHER_TYPE_HASH_NAME"), at = S.pos(me())}
  end
  local a = state()
  T.later(function() if H.run then P.over("off") end end)
  P.begin(P.night)
  if not T.till(12000, function() return H.run ~= nil and not H.starting end) then return T.fail("it begins", T.notices()) end
  local r = H.run
  T.wait(2500) T.shot("outbreak-dusk")
  skip(12000)
  T.till(25000, function() return H.herd.count() + H.lying() >= 2 end)
  T.wait(1500) T.shot("outbreak-first")
  skip(math.max(0, 82000 - r.ms))
  T.till(35000, function() return H.herd.count() >= 6 end)
  T.shot("outbreak-streets")
  T.value("undead after a minute", string.format("%d on their feet, %d of ours, %.0f frames a second, %.0f before", H.herd.count(), #H.herd.list, H.herd.fps or 0, H.herd.base() or 0))
  skip(math.max(0, 142000 - r.ms))
  T.wait(3000)
  if r.horde then skip(math.max(0, r.horde.from - r.ms)) end
  T.wait(20000) T.shot("outbreak-horde")
  T.value("hits", string.format("%d, %d of them reckoned", r.stats.hits, H.reckoned or 0))
  if H.run == r then P.over("stopped", "The mode ends ...") end
  T.till(25000, function() return H.run == nil end)
  T.wait(3000)
  local b = state()
  T.ok("traffic and people are back", a.cars == b.cars and a.people == b.people, tostring(b.cars) .. ", " .. tostring(b.people))
  T.ok("the police are back", a.stars == b.stars, b.stars)
  T.ok("the health is back", b.health >= a.health - 2, b.health)
  T.ok("the date is the same", a.day == b.day)
  T.near("the clock is back", b.minute, a.minute, 3)
  T.ok("you stand where you began", S.far(a.at, b.at) < 5, S.far(a.at, b.at))
  T.ok("nobody is left", H.herd.left() == 0, H.herd.left())
  T.shot("outbreak-after")
  T.look("a short night", "do the undead look and walk like undead, does the horde come from the direction that was told, and is the city as before?")
end) end
-- The campaign for real, in a file of the test: nothing of yours on the disk is touched. About three minutes, outside and on foot.
if not T.rehearsal then T.case("in the game: a day of the campaign", function()
  local n = vh.native
  local why = P.whyNot() or vh.mission() ~= false and "a mission is running"
  if why then return T.skip("a day of the campaign", why) end
  T.keep(cfg) T.keep(H.loot)
  local kept, read, write = {}, vh.read_file, vh.write_file
  T.fakeVh("read_file", function(f) if f:find("^campaign") or f:find("^best") then return kept[f] end return read(f) end)
  T.fakeVh("write_file", function(f, t) if f:find("^campaign") or f:find("^best") then kept[f] = t return true end return write(f, t) end)
  cfg.place, cfg.day, cfg.hard, cfg.number, cfg.events, cfg.beasts, cfg.after = 3, 1, 2, 2, true, true, 2
  T.later(function() if H.run then P.over("off") end end)
  local health, minute = n(HEALTH, me()), n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES")
  T.press("Begin a new campaign") T.answer("yes")
  if not T.till(15000, function() return H.run ~= nil and not H.starting end) then return T.fail("it begins", T.notices()) end
  local r = H.run
  r.wantsCall, r.today, r.camp.day = false, nil, 12
  T.wait(2000) T.press("Make this my shelter") T.ok("a shelter", r.shelter ~= nil, H.shelter.text())
  r.camp.people[1] = {name = "Rosa", sex = "f", job = "guard", flaw = "slow", life = 100, mood = 70}
  T.press("Take somebody along") T.answer("p1")
  T.till(8000, function() return H.cast.count("friend") == 1 end) T.wait(4000)
  T.ok("somebody is at your side", H.cast.count("friend") == 1) T.shot("outbreak-friend")
  local here = S.pos(me())
  vh.after(0, function() local at = H.herd.place(12, 30) or {x = here.x + 14, y = here.y, z = here.z - 1} local m = H.run == r and H.herd.make("beast", at) if m then H.dead.up(m) end end)
  T.till(6000, function() return H.herd.count("beast") >= 1 end)
  local m for _, x in ipairs(H.herd.list) do if x.kind == "beast" then m = x end end
  if m then
    local from = S.far(S.pos(m.ped), here) T.wait(8000) T.shot("outbreak-animal")
    T.value("an infected animal", string.format("%s, %.0f m away, then %.0f m, fled %s, hits %d (%d reckoned)", tostring(vh.model_name(vh.model_key(m.ped) or 0)), from, S.there(m.ped) and S.far(S.pos(m.ped), S.pos(me())) or -1, tostring(n("PED::IS_PED_FLEEING", m.ped)), r.stats.hits, H.reckoned or 0))
  else T.value("an infected animal", "did not come") end
  r.minute = 21 * 60 + 5 T.wait(3000) T.ok("night on the game's clock", n("CLOCK::GET_CLOCK_HOURS") == 21, n("CLOCK::GET_CLOCK_HOURS")) T.shot("outbreak-camp-night")
  T.till(25000, function() local a = H.cast.list[1] return a ~= nil and (a.task == "fight" or a.gone ~= nil) end)
  local a = H.cast.list[1] T.value("your companion", a and string.format("%s, %.0f %% left", tostring(a.task), a.life) or "gone") T.shot("outbreak-fight")
  if H.run == r and not r.hold then H.camp.morning(r, "slept") end
  T.till(30000, function() return H.run ~= r or r.camp.day >= 13 and not r.hold end) T.wait(2500)
  T.ok("the next morning", H.run == r and r.camp.day == 13 and n("CLOCK::GET_CLOCK_HOURS") == 16, r.camp.day) T.shot("outbreak-morning")
  while T.panel() do T.answer(nil, "closed") end
  if H.run == r then P.over("stopped", "The mode ends ...") end
  T.till(25000, function() return H.run == nil end) T.wait(3000)
  T.ok("the health is back", n(HEALTH, me()) >= health - 2, n(HEALTH, me()))
  T.near("the clock is back", n("CLOCK::GET_CLOCK_HOURS") * 60 + n("CLOCK::GET_CLOCK_MINUTES"), minute, 4)
  T.ok("nobody is left", H.herd.left() == 0 and #H.cast.list == 0, H.herd.left())
  T.look("a day of the campaign", "does the companion walk and fight beside you, does the animal come at you, and does the next day begin in the afternoon of the same date?")
end) end
