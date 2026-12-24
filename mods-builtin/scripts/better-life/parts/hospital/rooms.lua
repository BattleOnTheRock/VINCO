-- Hospital, the rooms: which hospitals have rooms in the game's own data, and a careful way in.
-- Known: the data has rooms at two of the thirteen hospitals, Vice City Hospital (three pieces, 64 rooms) and St. Vitus Medical Center (the
-- hospital, 6 rooms, and a treatment building 160 m away). The other eleven have none near them; at Hamlet it is a pharmacy next door.
-- Not known: whether their doors are open outside the story, whether people are in there, and where in them a floor is. So nothing here takes
-- that for granted: a place counts only when the game says that it is inside AND the floor holds. Otherwise you are back at the entrance.
-- x, y, z: where the piece lies; reach: how far from there one may look, whichever way it is turned.

return function(vh, H)
  local n, S = H.n, H.S
  local function log(...) H.log(string.format(...)) end
  local ROOMS = {
    city = {{name = "ground floor, first piece", x = -1100.25, y = 947.03, z = 6.6, reach = 21}, {name = "ground floor, second piece", x = -1100.25, y = 947.03, z = 6.6, reach = 42},
            {name = "ground floor, third piece", x = -1100.25, y = 947.03, z = 6.6, reach = 37}},
    vitus = {{name = "St. Vitus Medical", x = 1026.84, y = 2078.56, z = 3.2, reach = 21}, {name = "St. Vitus Treatment", x = 1194.0, y = 2139.03, z = 2.9, reach = 7}},
  }
  local M = {rooms = ROOMS}

  function M.put(ped, p, heading)
    n("STREAMING::REQUEST_COLLISION_AT_COORD", {x = p.x, y = p.y, z = p.z})
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", ped, {x = p.x, y = p.y, z = p.z}, false, false, false, 0.0)
    if heading then n("ENTITY::SET_ENTITY_HEADING", ped, heading) end
  end
  -- Waits until the ground is there. on(ms) waits and says whether it still makes sense. Answers false when it does not.
  function M.ground(ped, on, most)
    for i = 1, most or 40 do
      if not on(200) then return false end
      if i > 2 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", ped) then return true end
    end
    log("the ground was not reported as loaded in %.0f s", (most or 40) / 5)
    return true
  end
  -- The places to try: the middle of the piece first, then rings around it.
  function M.places(piece)
    local list = {{x = piece.x, y = piece.y, z = piece.z}}
    for _, d in ipairs({4, 9, 15, 24}) do
      if d <= piece.reach then
        for k = 0, 3 do local a = k * math.pi / 2 + d; list[#list + 1] = {x = piece.x + math.cos(a) * d, y = piece.y + math.sin(a) * d, z = piece.z} end
      end
    end
    return list
  end
  -- One place: put there and held, then let go for a moment. Answers what the game says about it; good: inside, and the floor holds.
  -- The one who calls holds the player before and after.
  function M.try(ped, p, on, first)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    M.put(ped, {x = p.x, y = p.y, z = p.z + 1.0})
    if not M.ground(ped, on, first and 40 or 8) then return nil end
    local r = {id = n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0, at = n("INTERIOR::GET_INTERIOR_AT_COORDS", {x = p.x, y = p.y, z = p.z + 1.0}) or 0, room = n("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", ped) or 0}
    if r.id == 0 and r.at == 0 then return r end
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, false)
    if not on(900) then return nil end
    local z = S.pos(ped)
    n("ENTITY::FREEZE_ENTITY_POSITION", ped, true)
    r.drop, r.id, r.room = p.z + 1.0 - z.z, n("INTERIOR::GET_INTERIOR_FROM_ENTITY", ped) or 0, n("INTERIOR::GET_ROOM_KEY_FROM_ENTITY", ped) or 0
    r.x, r.y, r.z = z.x, z.y, z.z
    r.good = r.id ~= 0 and r.drop > -1.5 and r.drop < 2.5
    return r
  end
  -- The first good place of a hospital, or nil. each(piece, place, r) hears of every one tried; till: ms after which it gives up.
  function M.find(ped, id, on, till, each)
    local start, first = vh.ticks(), true
    for _, piece in ipairs(ROOMS[id] or {}) do
      for _, p in ipairs(M.places(piece)) do
        if vh.ticks() - start > till then return nil end
        local r = M.try(ped, p, on, first)
        first = false
        if not r then return nil end
        if each then each(piece, p, r) end
        if r.good then return {x = r.x, y = r.y, z = r.z}, piece end
      end
    end
  end
  return M
end
