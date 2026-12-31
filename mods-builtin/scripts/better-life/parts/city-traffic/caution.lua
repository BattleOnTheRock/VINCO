-- City traffic, the drivers' nature and their caution. Part of City traffic (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work.
-- In testing.
--   nature    45 of 100 drivers are calm, 40 as always, 15 hot-headed: how soon they flash at you, pass you, brake or get angry. The same driver
--             stays the same. Whoever has to do with you is told to the game as well (SET_DRIVER_AGGRESSIVENESS; what that changes is unmeasured).
--   caution   the cars go slowly past an accident or a closed off place, 45 m before it, and drive on behind it. Six at a time, near you.
--   patience  you stand at a light or in a queue: the one behind you waits instead of passing you. 40 s at most, and not the hot-headed.
-- The last two are off until question "caution" was seen in the game. Only drivers who are already there; no police, no siren, nobody of a
-- mission, of the story or of another mod.
return function(vh, H)                           -- H: what main.lua lends
  local C = {}
  local n, S, cfg = H.n, H.S, H.cfg
  local FLASH, PASS = {calm = 11000, normal = 7000, hot = 4000}, {calm = 22000, normal = 14000, hot = 8000}
  local HEAT, WILD = {calm = 0.3, normal = 1, hot = 2}, {calm = 0.1, normal = 0.4, hot = 0.9}
  local CAR, YOU, PAST, SLOW, MOST = 45, 120, 60, 5.0, 6
  local WAIT, AGAIN, LAST = 12, 2000, 40000

  -- ---------------------------------------------------------------- what kind of driver
  local touched = {}                             -- drivers told to the game: {{ped, at}, ...}, forty at most
  function C.number(driver)                      -- 0 to 99, always the same for the same driver
    local k = 7
    for i, b in ipairs({tostring(driver):byte(1, -1)}) do k = (k * 31 + b * i) % 10007 end
    return k % 100
  end
  function C.kind(number) return number < 45 and "calm" or number < 85 and "normal" or "hot" end
  function C.nature(driver) return cfg.nature and C.kind(C.number(driver)) or "normal" end
  local function calmDown(t) if H.alive(t.ped) then n("PED::SET_DRIVER_AGGRESSIVENESS", t.ped, 0.5) end end
  function C.touch(driver, now)                  -- they have to do with you
    if not cfg.nature then return end
    for _, t in ipairs(touched) do if t.ped == driver then t.at = now return end end
    touched[#touched + 1] = {ped = driver, at = now}
    n("PED::SET_DRIVER_AGGRESSIVENESS", driver, WILD[C.nature(driver)])
    if #touched > 40 then calmDown(table.remove(touched, 1)) end
  end
  function C.flash(driver) return FLASH[C.nature(driver)] end
  function C.pass(driver) return PASS[C.nature(driver)] end
  function C.heat(driver) return HEAT[C.nature(driver)] end

  -- ---------------------------------------------------------------- past an accident, slowly
  local places = {}                              -- id -> {x, y, z, at}: said again every three seconds while it is near
  local slowed = {}                              -- {ped, car, speed, place}
  local function place(id, at, over)
    if over or type(at) ~= "table" or not (tonumber(at.x) and tonumber(at.y) and tonumber(at.z)) then places[id] = nil return end
    places[id] = {x = at.x, y = at.y, z = at.z, at = vh.ticks()}
  end
  vh.on("incident_state", function(_, v) if type(v) == "table" and v.id ~= nil then place("i" .. tostring(v.id), v.at, v.state == "over" or v.state == "refused") end end)
  vh.on("crime_scene", function(_, v) if type(v) == "table" and v.id ~= nil then place("c" .. tostring(v.id), v.at, v.state == "over" or v.state == "none") end end)
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function towards(car, at, to)
    local h = n("ENTITY::GET_ENTITY_HEADING", car)
    return -math.sin(h) * (to.x - at.x) + math.cos(h) * (to.y - at.y) > 0
  end
  local SERVICE = {"police", "ambul", "fire", "sheriff", "swat"}
  function C.may(car, driver, mine)              -- a driver nobody else has to do with
    if car == mine or H.isCop(driver) or H.inUse(driver) or S.taken(driver) then return false end
    if n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", car) or n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", driver) or vh.has("story_person") and vh.story_person(driver) then return false end
    if n("VEHICLE::IS_VEHICLE_SIREN_ON", car) then return false end
    local name = string.lower(vh.model_name(vh.model_key(car) or 0) or "")
    for _, w in ipairs(SERVICE) do if name:find(w, 1, true) then return false end end
    return true
  end
  local function has(car) for _, s in ipairs(slowed) do if s.car == car then return s end end end
  local function pastPlaces(me, mine, now)
    local here = H.pos(me)
    local list = {}
    for id, q in pairs(places) do if now - q.at > 10000 then places[id] = nil elseif flat(q, here) < YOU + CAR then list[#list + 1] = q end end
    local own = H.crash()
    if own and H.there(own.car) then list[#list + 1] = H.pos(own.car) end
    for i = #slowed, 1, -1 do                    -- behind it, or it is over
      local s = slowed[i]
      if not H.alive(s.ped) or not H.there(s.car) then table.remove(slowed, i)
      else
        local at, still = H.pos(s.car), false
        for _, q in ipairs(list) do still = still or flat(at, q) < PAST and towards(s.car, at, q) end
        if not still then table.remove(slowed, i) if not H.inUse(s.ped) then H.driveOn(s.ped, s.car, s.speed) end end
      end
    end
    if #list == 0 or #slowed >= MOST then return end
    for _, v in ipairs(vh.nearby_vehicles(YOU, 32)) do
      if #slowed >= MOST then return end
      local at = H.pos(v)
      for _, q in ipairs(list) do
        if flat(at, q) < CAR and math.abs(at.z - q.z) < 8 and not has(v) and towards(v, at, q) then
          local speed, d = n("ENTITY::GET_ENTITY_SPEED", v), H.driverOf(v)
          if speed > 6 and d and C.may(v, d, mine) then
            slowed[#slowed + 1] = {ped = d, car = v, speed = speed}
            n("TASK::SET_DRIVE_TASK_CRUISE_SPEED", d, SLOW)
          end
          break
        end
      end
    end
  end
  local function speedUp() for _, s in ipairs(slowed) do if H.alive(s.ped) and H.there(s.car) and not H.inUse(s.ped) then H.driveOn(s.ped, s.car, s.speed) end end slowed = {} end

  -- ---------------------------------------------------------------- you stand, and the one behind you waits
  local waits, enough = nil, nil                 -- {ped, car, since, told}; the one whose patience is over
  local function go() local w = waits waits = nil if w and H.alive(w.ped) and H.there(w.car) and not H.inUse(w.ped) then H.driveOn(w.ped, w.car, 15) end end
  local function behind(mine, now)
    if not mine or n("ENTITY::GET_ENTITY_SPEED", mine) > 0.5 then enough = nil return go() end
    if waits and now - waits.since > LAST then enough = waits.car return go() end
    if waits and now - waits.told < AGAIN then return end
    local reason = H.halts() or n("VEHICLE::IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS", mine)      -- queue.lua knows more reasons
    if not reason then
      local ahead = H.lane(mine, 1, WAIT)
      reason = ahead ~= nil and n("ENTITY::GET_ENTITY_SPEED", ahead) < 0.5
    end
    if not reason then return go() end
    local v, d = H.lane(mine, -1, WAIT)
    if waits and v ~= waits.car then go() end
    if not v or v == enough or C.nature(d) == "hot" or not C.may(v, d, mine) then return go() end
    waits = waits or {ped = d, car = v, since = now}
    waits.told = now
    n("VEHICLE::BRING_VEHICLE_TO_HALT", v, 3.0, 2, false, false)
  end

  function C.tick(now)
    for i = #touched, 1, -1 do
      local t = touched[i]
      if not cfg.nature or now - t.at > 30000 and not H.inUse(t.ped) then calmDown(t) table.remove(touched, i) end
    end
    local me = H.me()
    if not me or H.mission() or n("ENTITY::IS_ENTITY_DEAD", me) then speedUp() return go() end
    local mine = H.atWheel()
    if cfg.caution then pastPlaces(me, mine, now) elseif #slowed > 0 then speedUp() end
    if cfg.patience or H.halts() then behind(mine, now) elseif waits then go() end
  end
  function C.stop() speedUp() go() for _, t in ipairs(touched) do calmDown(t) end touched = {} end
  function C.forget() touched, places, slowed, waits, enough = {}, {}, {}, nil, nil end      -- after a load the numbers are somebody else's
  function C.state() return #slowed, waits ~= nil, #touched end
  return C
end
