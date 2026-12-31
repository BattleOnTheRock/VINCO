-- Firefights, who stands around. Part of the mod firefights (main.lua loads it after nerves.lua). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- Most people run by themselves, the game sees to that. This is for the few who do something else, seven of them in a fight at most, one every
-- 0.7 s, and each looks before they act (S.borrow turns them to you):
--   duck      within 22 m, when shots fall: down on the spot for a while, then they run
--   a door    8 to 35 m, when shots fall: to the nearest open place the menu knows (vh.places_near)
--   the call  20 to 60 m: one rings the police. Six seconds; your gun on them or a step towards them ends it. Then the shooting is known, once for
--             a fight (nerves.lua has its own caller among the opponents), and three points of your name go only when you began
--   filming   25 to 70 m: one or two hold up a phone; in a fight without shots, too
--   cars      up to three near you drive away from it
--   quiet     half a minute afterwards with fewer people and cars, by the game's own switches for a frame. City rhythm sets the same ones: the later
--             of the two counts
-- In testing: ducking (TASK_COWER) and the way to a door have not been seen in the game yet, the log says how far they got.

return function(vh, H)
  local T, S, N, cfg = {}, H.S, H.N, H.cfg
  local function n(name, ...) return vh.native(name, ...) end
  local FILM = 0xF7356024                         -- the posture of somebody filming, seen in the game with Conversations
  local EVERY, QUIET = 700, 30000
  local count = {duck = 0, door = 0, call = 0, film = 0, cars = 0}
  local mine = {}                                 -- key -> {ped, what, till}
  local seen, had = {}, {duck = 0, door = 0, call = 0, film = 0, cars = 0}
  local ours                                      -- the fight these numbers belong to
  local away = {}                                 -- the cars that were sent off: {ped, car, till}
  local nextLook, nextCar, quietTill = 0, 0, 0
  T.count = count
  local function log(...) vh.log("firefights: " .. string.format(...)) end
  local function chance(c) return math.random(100) <= c end

  local function free(key)                        -- done with it
    local o = mine[key]
    mine[key] = nil
    if not o then return end
    local me = S.me()
    S.give(o.ped)
    if me and S.alive(o.ped) and not S.car(o.ped) and N.fight() and vh.ticks() - (N.fight().at or 0) < 8000 then n("TASK::TASK_FLEE_PED", o.ped, me, 0, 0) end      -- it still goes on
  end
  local function take(p, key, what, ms)
    if not S.borrow(p, nil, ms + 3000) then return nil end
    local o = {ped = p, what = what, till = vh.ticks() + ms}
    mine[key], had[what], count[what] = o, had[what] + 1, count[what] + 1
    return o
  end
  local function begin(o, key, ms, fn) vh.after(ms, function() if mine[key] == o and S.alive(o.ped) then fn() end end) end
  local function door(at)                         -- the nearest open place
    if not vh.has("places_near") then return nil end
    for _, q in ipairs(vh.places_near(at.x, at.y, at.z, 40) or {}) do if not q.shut and not q.hidden and math.abs(q.z - at.z) < 4 then return q end end
  end
  local function react(p, key, d, loud)
    local at = S.pos(p)
    if loud and d < 22 and had.duck < 2 and H.mind and chance(60) then
      local ms = 8000 + math.random(5000)
      local o = take(p, key, "duck", ms)
      if o then begin(o, key, 700, function() H.mind.duck(p, ms, function() return mine[key] == o end) end) end
    elseif loud and d > 8 and d < 35 and had.door < 2 and chance(50) and door(at) then
      local to = door(at)
      local o = take(p, key, "door", 14000)
      if o then
        o.to = {x = to.x, y = to.y, z = to.z}
        begin(o, key, 700, function() n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, o.to, 3.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end)
      end
    elseif d > 20 and d < 60 and had.call < 1 and not N.fight().helped and chance(50) then
      local o = take(p, key, "call", 8500)
      if o then begin(o, key, 1200, function() S.pose(p, "phone") o.calls = vh.ticks() end) end
    elseif d > 25 and d < 70 and had.film < 2 and chance(35) then
      local o = take(p, key, "film", 12000 + math.random(8000))
      if o then begin(o, key, 1200, function() n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, FILM, 0, true, 0, -1.0, false) end) end
    end
  end
  local function called(o)                        -- the call went through
    local fight = N.fight()
    if not fight or fight.helped then return end
    fight.helped = true
    S.deed("shooting", {points = H.began() == "you" and -3 or 0, seen = "witness", who = "passer-by"})
    S.news("Shots reported in " .. S.area(), {kind = "crime"})
    log("a passer-by called the police")
  end
  local function drive(now, me)                   -- a car near it: away from here
    local here = S.pos(me)
    local yours = S.car(me)
    for _, v in ipairs(vh.nearby_vehicles(45, 12)) do
      local key = "v" .. tostring(v)
      if not seen[key] and v ~= yours then
        seen[key] = true
        local p = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
        if p and p ~= 0 and p ~= me and S.alive(p) and not N.known()[tostring(p)] and not S.taken(p) and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) ~= true
          and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", p) ~= true and N.kind(p) ~= "police" and not N.service(p) and not (vh.has("story_person") and vh.story_person(p)) then
          local at = S.pos(v)
          local d = math.max(1, S.far(at, here))
          local to = vh.road_near({x = at.x + (at.x - here.x) / d * 110, y = at.y + (at.y - here.y) / d * 110, z = at.z})
          if to and S.far(to, here) > d + 30 then
            had.cars, count.cars = had.cars + 1, count.cars + 1
            n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", p, v, {x = to.x, y = to.y, z = to.z}, 18.0, 0, 0, 786603, 6.0, 0.0)
            away[#away + 1] = {ped = p, car = v, till = now + 15000}
            log("a car drives away from it, %.0f m", d)
            return
          end
        end
      end
    end
  end
  local function calm(c) if S.alive(c.ped) and S.car(c.ped) == c.car and not S.taken(c.ped) then n("TASK::TASK_VEHICLE_DRIVE_WANDER", c.ped, c.car, 14.0, 786603, false) end end
  function T.tick(now)
    local me, fight = S.me(), N.fight()
    if not me then return end
    local here = S.pos(me)
    for i = #away, 1, -1 do if now > away[i].till then calm(table.remove(away, i)) end end
    for key, o in pairs(mine) do
      local p, over = o.ped, now >= o.till
      if not S.alive(p) then S.give(p) mine[key] = nil break end
      if o.what == "door" and o.to then
        local left = S.far(S.pos(p), o.to)
        if left < 2.5 or over then log("to the door: %.0f m left", left) over = true end
      elseif o.what == "call" or o.what == "film" then      -- your gun on them, or you come: enough
        local aimed = vh.has("aimed_entity") and vh.aimed_entity(500)
        if aimed ~= nil and aimed == p or S.far(S.pos(p), here) < 6 then log("%s: broken off", o.what) free(key) if S.alive(p) then n("TASK::TASK_FLEE_PED", p, me, 0, 0) end break end
        if o.calls and now - o.calls > 6000 then o.calls = nil called(o) over = true end
      end
      if over then free(key) break end
    end
    if not cfg.street or not fight or now - (fight.at or 0) > 3000 then return end
    if fight ~= ours then
      ours, seen = fight, {}
      for k in pairs(had) do had[k] = 0 end
    end
    local loud = now - (fight.loud or -1e9) < 6000
    if now >= nextLook then
      nextLook = now + EVERY
      local tried = 0
      if had.duck + had.door + had.call + had.film < 7 then
        for _, p in ipairs(vh.nearby_people(70, 24)) do
          local key = tostring(p)
          if tried == 4 then break end
          if not seen[key] and not N.known()[key] then
            seen[key], tried = true, tried + 1
            if N.free(p) then react(p, key, S.far(S.pos(p), here), loud) break end
          end
        end
      end
    end
    if loud and had.cars < 3 and now >= nextCar then nextCar = now + 1500 drive(now, me) end
  end
  function T.ended(now, _, fight) if cfg.quiet and fight and fight.shots then quietTill = now + QUIET log("quiet for half a minute") end end
  vh.on_frame(function()                          -- the game asks for these anew in every frame; nothing is done outside this half minute
    if quietTill == 0 then return end
    if vh.ticks() >= quietTill or not H.on() then quietTill = 0 return end
    n("PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0.25)
    n("PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME", 0.25)
    n("VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0.35)
    n("VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", 0.35)
  end)
  function T.quiet() return quietTill > 0 and math.max(0, quietTill - vh.ticks()) or 0 end
  function T.stop() for key, o in pairs(mine) do mine[key] = nil S.give(o.ped) end while #away > 0 do calm(table.remove(away)) end quietTill = 0 end
  function T.forget() mine, away, seen, quietTill = {}, {}, {}, 0 end
  function T.word() return string.format("%d ducked, %d to a door, %d called, %d filmed, %d cars", count.duck, count.door, count.call, count.film, count.cars) end
  return T
end
