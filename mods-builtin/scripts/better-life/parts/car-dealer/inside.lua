-- inside.lua: real rooms of the game: load one, stand in it, come out again. The same file lies in every mod that uses it.
--   local I = load(vh.read_file("inside.lua"), "=inside")()(vh, {n = n, log = log})     n(name, ...) calls a native, log(text) writes a line
--   {earned = function() return bool end}: optional; true when the player did something lately that stars may still come for: then they stay
-- Measured in the game on 25 December 2026:
--   a room is often not in memory: it is asked for and waited for, else there is no floor
--   GET_INTERIOR_AT_COORDS answers with the rough box of a house; only GET_INTERIOR_FROM_ENTITY says that somebody is inside
--   floors lie beside doors, seldom in the middle of a house
-- on(ms) waits and says whether it still makes sense, as everywhere in these mods; false: it stops, nobody is held, and where the player stands is the caller's.
-- spots: places we stood in ourselves, the floor there. open: the doors were not locked, so people walk in and out by themselves.
-- door: no spot was measured, only that a door opens and a room lies behind it; a floor is looked for beside the doors, on the spot.
return function(vh, H)
  local n = H.n
  local function log(...) H.log("inside: " .. string.format(...)) end
  local HOUSES = {
    hospital = {name = "Vice City Hospital", open = true, spots = {{x = -1098.6, y = 938.1, z = 6.5}, {x = -1107.6, y = 930.4, z = 6.5}, {x = -1085.5, y = 935.1, z = 6.5}, {x = -1097.9, y = 937.4, z = 6.5}, {x = -1097.2, y = 941.7, z = 6.5}, {x = -1096.7, y = 941.0, z = 6.5}}},
    vitus = {name = "St. Vitus Medical", open = false, spots = {{x = 1027.0, y = 2080.6, z = 3.1}, {x = 1025.6, y = 2080.4, z = 3.0}, {x = 1041.5, y = 2082.2, z = 3.1}, {x = 1041.4, y = 2083.1, z = 3.0}}},
    hamlet = {name = "Hamlet Police Dept.", open = true, spots = {{x = -2651.5, y = -3536.2, z = 14.8}, {x = -2651.8, y = -3537.2, z = 14.8}, {x = -2646.9, y = -3520.1, z = 11.4}, {x = -2647.0, y = -3521.4, z = 11.8}}},
    warehouse = {name = "Hamlet warehouse", open = false, spots = {{x = -2484.5, y = -3407.5, z = 9.9}}},
    terminal = {name = "VCIA Central Terminal", open = true, spots = {{x = -2337.8, y = -763.3, z = 11.1}}},
  }
  local M, pinned = {houses = HOUSES}, {}
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function stars() return n("PLAYER::GET_PLAYER_WANTED_LEVEL", n("PLAYER::PLAYER_PED_ID")) or 0 end

  function M.add(id, house) HOUSES[id] = house end       -- a house of the mod's own: name, spots, open; or name, door = {x, y, z}, reach
  -- The room somebody is really in, 0: none.
  function M.room(e) return there(e) and n("INTERIOR::GET_INTERIOR_FROM_ENTITY", e) or 0 end

  -- Asks for the rooms at a place and waits until they are there. The room, or nil.
  function M.load(p, on, most)
    local id = n("INTERIOR::GET_INTERIOR_AT_COORDS", {x = p.x, y = p.y, z = p.z + 1.0}) or 0
    if id == 0 then return nil, "no room" end
    if not pinned[id] then n("INTERIOR::PIN_INTERIOR_IN_MEMORY", id) pinned[id] = true end
    for _ = 1, math.ceil((most or 6000) / 200) do
      if n("INTERIOR::IS_INTERIOR_READY", id) == true then return id end
      if not on(200) then return nil, "stopped" end
    end
    return nil, "not loaded"
  end
  function M.unload()                             -- the game may forget them again
    for id in pairs(pinned) do n("INTERIOR::UNPIN_INTERIOR", id) end
    pinned = {}
  end

  function M.put(e, p, heading)
    n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = p.x, y = p.y, z = p.z})
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", e, {x = p.x, y = p.y, z = p.z + 1.0}, false, false, false, 0.0)
    if heading then n("ENTITY::SET_ENTITY_HEADING", e, heading) end
  end
  -- You look at somebody, and so does the view: it keeps its direction when you are put somewhere, and on 2026-12-25 the doctor stood 1.7 m
  -- off in two halls and was in no picture. A little to the side, so that you do not stand in front of them.
  function M.face(e, heading)
    n("ENTITY::SET_ENTITY_HEADING", e, heading)
    vh.wait(60)
    if n("CAM::IS_GAMEPLAY_CAM_RENDERING") then n("CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH", 0.25, 0.0) end
  end
  function M.ground(e, on, most)
    for i = 1, math.ceil((most or 8000) / 200) do
      if not on(200) then return false end
      if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", e) then break end
    end
    return true
  end
  -- One spot: let go there for a moment. The place, when the floor holds and the game says "inside"; nil: not here; false: stopped.
  function M.try(ped, p, on)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    M.put(ped, p, p.h)
    if not M.ground(ped, on, 3000) then return false end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    if not on(900) then return false end
    local q = n("ENTITY::GET_ENTITY_COORDS", ped, true)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    if not q then return nil end
    local drop, room = p.z + 1.0 - q.z, M.room(ped)
    log("%.1f %.1f %.1f: room %s, fell %.1f", q.x, q.y, q.z, tostring(room), drop)
    if room ~= 0 and drop > -1.0 and drop < 2.0 then return {x = q.x, y = q.y, z = q.z, room = room} end
  end

  local function spotsOf(house)
    if house.spots then return house.spots end
    local list, d = {}, house.door
    for _, o in ipairs(d and vh.has("doors_near") and vh.doors_near(d.x, d.y, d.z, house.reach or 25) or {}) do
      if #list >= 24 then break end
      for k = 0, 3 do list[#list + 1] = {x = o.x + math.cos(k * math.pi / 2) * 1.6, y = o.y + math.sin(k * math.pi / 2) * 1.6, z = o.z} end
    end
    return list
  end
  local function stop(ped)
    if there(ped) then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
    M.unload()
    return nil, "stopped"
  end
  -- Into a house. Answers the place, or nil and why; then the player stands where they were. At the end nobody is held.
  -- The picture is the caller's: dark before, bright after. Never with stars, in a mission or in a car.
  function M.enter(ped, id, on, most)
    local house = HOUSES[id]
    if not house then return nil, "unknown" end
    if vh.mission() ~= false then return nil, "mission" end
    if stars() > 0 then return nil, "stars" end
    if n("PED::IS_PED_ON_FOOT", ped) ~= true then return nil, "car" end
    local back, turn, began = n("ENTITY::GET_ENTITY_COORDS", ped, true), n("ENTITY::GET_ENTITY_HEADING", ped), vh.ticks()
    local first = house.spots and house.spots[1] or house.door
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    local why, at = "no floor", nil
    M.put(ped, first)                             -- the game knows its rooms only near the player
    if not M.ground(ped, on) then return stop(ped) end
    local room, no = M.load(first, on)
    if no == "stopped" then return stop(ped) end
    if not room and house.spots then log("%s: %s", house.name, no) end
    for _, p in ipairs(spotsOf(house)) do
      if vh.ticks() - began > (most or 25000) then why = "too slow" break end
      at = M.try(ped, p, on)
      if at == false then return stop(ped) end
      if at then break end
    end
    -- Stars that came while nobody but us moved the player are ours (seen twice, outside a door): they go again.
    if stars() > 0 and H.earned and H.earned() then log("stars came, and they are earned: they stay")
    elseif stars() > 0 then n("PLAYER::CLEAR_PLAYER_WANTED_LEVEL", ped) log("stars came with the move, taken back") end
    if at then
      n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
      log("%s: stands at %.1f %.1f %.1f", house.name, at.x, at.y, at.z)
      return at
    end
    log("%s: %s", house.name, why)
    if back then M.leave(ped, {x = back.x, y = back.y, z = back.z - 1.0, h = turn}, on) end
    return nil, why
  end
  -- Out again, to a place outside; nobody is held afterwards and the rooms are given back.
  function M.leave(ped, back, on)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    M.put(ped, back, back.h)
    local fine = M.ground(ped, on)
    if there(ped) then n("ENTITY::FREEZE_ENTITY_POSITION", ped, false) end
    M.unload()
    return fine
  end
  -- For a house whose doors are open: the measured spot nearest to p, and how far. Somebody of ours can stand there.
  function M.near(id, p)
    local best, far
    for _, s in ipairs(HOUSES[id] and HOUSES[id].spots or {}) do
      local d = flat(s, p)
      if not far or d < far then best, far = s, d end
    end
    return best, far
  end
  -- Does somebody we put up really stand in the room, on its floor? Else take them away and use the place outside.
  function M.holds(e, p)
    local q = there(e) and n("ENTITY::GET_ENTITY_COORDS", e, true)
    return q and M.room(e) ~= 0 and math.abs(q.z - p.z) < 1.5 and flat(q, p) < 4 or false
  end
  return M
end
