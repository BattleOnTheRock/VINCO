-- City traffic, whoever is behind you waits. Part of City traffic (main.lua loads it). VINCO (PolyForm Noncommercial 1.0.0), own work. In testing.
-- You stand at a red light, at a stop sign, before a closed crossing or behind a car that stands: the drivers behind you do not honk and do
-- not pull out. Three ways at once, and each is given back the moment you drive, get out, switch it off, begin a mission or are wanted:
--   force   the game's own switch of your car, _UNNAMED::_0x45EDAF98C943DDED (vehicle, on). The public list of names calls it
--           SET_VEHICLE_WILL_FORCE_OTHER_VEHICLES_TO_STOP; what it really does has not been measured
--   horn    SET_HORN_ENABLED off for up to three cars behind you, within 25 m of your lane
--   halt    the nearest of them is told to stand, as "Patience at a light" does it (caution.lua)
-- Why you stand: the game says that you are at a light, or the car ahead of you stands: 40 s. A sign or a barrier it does not tell: so any stop
-- on a road, out of driving, counts for 20 s. Then it is over until you have driven again, so that no jam stays.
-- Looked at once a second, and only while you stand.
return function(vh, H)                           -- H: n, cfg, atWheel, lane, pos, driverOf, may(car, driver, mine), turn, there, wanted, mission
  local Q = {ways = {force = true, horn = true, halt = true}}      -- a measurement takes one of them away
  local n = H.n
  local AHEAD, BEHIND, WIDE, MOST = 12, 25, 3.5, 3
  local LONG, SHORT, ROLLED = 40000, 20000, 6000
  local stand = nil                              -- {car, since, why, over}: you stand
  local forced, quiet = nil, {}                  -- your car, while its switch is on; cars whose horn is off
  local rolled, asked = -1e9, false              -- when you last drove; the road is asked once for each stop
  local road = false

  local function force(car)
    if forced and (not car or forced ~= car) then
      if H.there(forced) then n("_UNNAMED::_0x45EDAF98C943DDED", forced, false) end
      forced = nil
    end
    if car and not forced then forced = car n("_UNNAMED::_0x45EDAF98C943DDED", car, true) end
  end
  local function loud(keep)                      -- everybody not in KEEP has their horn again
    for i = #quiet, 1, -1 do
      local still = false
      for _, v in ipairs(keep or {}) do still = still or v == quiet[i] end
      if not still then
        if H.there(quiet[i]) then n("AUDIO::SET_HORN_ENABLED", quiet[i], true) end
        table.remove(quiet, i)
      end
    end
  end
  local function back() force(nil) loud() end
  local function onRoad(car)                     -- in a lane, along the road: not in a drive, not across it
    local at = H.pos(car)
    local r, degrees = vh.road_near(at)
    if not r or (r.x - at.x) ^ 2 + (r.y - at.y) ^ 2 > 64 then return false end
    local off = H.turn(math.deg(n("ENTITY::GET_ENTITY_HEADING", car)), degrees or 0)
    return off < 35 or off > 145
  end
  local function reason(car)
    if n("VEHICLE::IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS", car) then return "light", LONG end
    local ahead = H.lane(car, 1, AHEAD)
    if ahead and n("ENTITY::GET_ENTITY_SPEED", ahead) < 0.5 then return "queue", LONG end
    if not asked then asked, road = true, stand.since - rolled <= ROLLED and onRoad(car) end
    if road then return "sign", SHORT end
  end
  local function behind(mine)                    -- up to three, the nearest first
    local p, h, list = H.pos(mine), n("ENTITY::GET_ENTITY_HEADING", mine), {}
    local fx, fy = math.sin(h), -math.cos(h)
    for _, v in ipairs(vh.nearby_vehicles(BEHIND + 5, 24)) do
      if v ~= mine then
        local q = H.pos(v)
        local dx, dy = q.x - p.x, q.y - p.y
        local along = dx * fx + dy * fy
        if along > 3 and along < BEHIND and math.abs(dx * fy - dy * fx) < WIDE and math.abs(q.z - p.z) < 6 and H.turn(math.deg(n("ENTITY::GET_ENTITY_HEADING", v)), math.deg(h)) < 40 then
          local d = H.driverOf(v)
          if d and H.may(v, d, mine) then list[#list + 1] = {car = v, far = along} end
        end
      end
    end
    table.sort(list, function(a, b) return a.far < b.far end)
    local out = {}
    for i = 1, math.min(MOST, #list) do out[i] = list[i].car end
    return out
  end

  function Q.tick(now)
    local mine = H.cfg.queue and not H.mission() and H.atWheel() or nil
    if mine and H.wanted() then mine = nil end
    if not mine then stand = nil return back() end
    local speed = n("ENTITY::GET_ENTITY_SPEED", mine)
    if speed > 3 then rolled = now end
    if speed > 0.5 or stand and stand.car ~= mine then stand = nil return back() end
    if not stand then stand, asked, road = {car = mine, since = now}, false, false end
    if stand.over then return end
    local why, long = reason(mine)
    if why and now - stand.since > long then stand.over, why = true, nil end
    stand.why = why
    if not why then return back() end
    if Q.ways.force then force(mine) end
    local list = Q.ways.horn and behind(mine) or {}
    loud(list)
    for _, v in ipairs(list) do
      local has = false
      for _, q in ipairs(quiet) do has = has or q == v end
      if not has then quiet[#quiet + 1] = v n("AUDIO::SET_HORN_ENABLED", v, false) end
    end
  end
  function Q.why() return stand and stand.why end
  function Q.halts() return Q.ways.halt and Q.why() ~= nil end      -- caution.lua asks: does the one behind you stand?
  function Q.stop() stand = nil back() end
  function Q.forget() stand, forced, quiet, rolled = nil, nil, {}, -1e9 end      -- after a load the numbers are somebody else's
  function Q.state() return Q.why(), forced ~= nil, #quiet end
  return Q
end
