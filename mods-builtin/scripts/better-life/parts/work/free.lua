-- Is a place free for a car? The same file lies in every mod that puts a car somewhere (tests/stage_copies_test.py keeps the copies equal).
-- Seen in the game on 24 December 2026, in a full car park: a car that was brought stood on top of a parked one, because nobody had looked.
--   local free = load(vh.read_file("free.lua"), "=free")()(vh, S)
--   free.at(place, sure, room, mine)   true, or false and what is there: a vehicle, somebody, you. room: metres from middle to middle that are
--                                   enough here, for a car that goes back into its own parking bay between two others. mine = true: you do
--                                   not count, because you get in at once
--   free.near(road, r, off, most, sure)   the first free place off metres to the right of that lane, there or up to most metres along it, both
--                                   ways -> place, the lane's direction in radians, the point of the road; nothing when all of it is taken, and as
--                                   the fourth by what, for the log
--   free.wide(place, metres, mine)  the same for something large, a helicopter or a plane: nothing nearer than so many metres
--   free.line(place, r, most, room, mine)   that place, or the nearest one in the same line, behind it or before it, up to most metres
--                                   away: for a car that stood somewhere off the road. Nothing when all is taken, and as the second by what
--   free.under(car)                 does this car stand on or in another one?
--   free.stand(p, c)                for somebody on foot: p, or the nearest place as far from c as p that no vehicle and nobody takes; when all
--                                   are taken, p. On 25 December 2026 a companion called beside a parked car stood on its bonnet
-- It knows vehicles and people. Walls, trees and things it does not know: whoever leaves the road with it says so in the row's help.
-- vh.nearby_vehicles is complete only up to the 16th car (docs/lua-api.md). Further away the game itself is asked, and without its yes a
-- place there does not count as free. sure = true: such a place never counts. Nobody has seen yet how good that answer of the game is
-- (MISC::IS_POSITION_OCCUPIED), so a place we can see is taken first, and free.under looks once more when the car stands.
return function(vh, S)
  local n = vh.native
  local F = {}
  local ROOM, LARGE, DRIVES, PERSON, YOU, STACKED = 6.0, 10.0, 3.5, 2.5, 3.0, 3.0      -- metres from middle to middle
  local MANY, REACH = 16, 120
  local LEVEL = 5                                -- metres of height: above that it is another road
  local world                                    -- who stands where, looked at once in a moment

  local function look()
    local now = vh.ticks()
    if world and world.now == now then return world end
    local me = S.me()
    world = {now = now, cars = {}, people = {}, me = me and S.pos(me), sight = REACH}
    local list = vh.nearby_vehicles(REACH, 32)
    local own = me and S.car(me)                 -- the list may leave out the one you sit in
    if own then list[#list + 1] = own end
    for i, v in ipairs(list) do
      local p = S.there(v) and S.pos(v)          -- now and then the game names one and has no place for it
      if p then
        local drives = (tonumber((n("ENTITY::GET_ENTITY_SPEED", v))) or 0) > 3
        local large = (tonumber((n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", v))) or 0) >= 6
        world.cars[#world.cars + 1] = {e = v, p = p, room = drives and DRIVES or large and LARGE or ROOM}
        if i == MANY and world.me then world.sight = math.min(REACH, S.far(p, world.me)) end
      end
    end
    for _, p in ipairs(vh.nearby_people(REACH, 48)) do
      local at = S.there(p) and not S.car(p) and S.pos(p)
      if at then world.people[#world.people + 1] = at end
    end
    return world
  end
  local function close(a, b, metres) return math.abs(a.z - b.z) < LEVEL and S.far(a, b) < metres end

  local function ask(p, radius)                  -- out of our sight: the game's word
    local ok, taken = pcall(n, "MISC::IS_POSITION_OCCUPIED", {x = p.x, y = p.y, z = p.z + 1.0}, radius, false, true, true, false, false, nil, false)
    if not ok or taken ~= false then return false, "something, by the game's word" end
    return true
  end

  function F.at(p, sure, room, mine)
    local w = look()
    for _, c in ipairs(w.cars) do if close(c.p, p, math.min(c.room, room or c.room)) then return false, "a vehicle" end end
    for _, q in ipairs(w.people) do if close(q, p, PERSON) then return false, "somebody" end end
    if w.me and not mine and close(w.me, p, YOU) then return false, "you" end
    if w.me and S.far(p, w.me) + ROOM > w.sight then      -- vehicles and people; no buildings, no things
      if sure then return false, "too far off to be sure" end
      return ask(p, room and 1.0 or 2.5)
    end
    return true
  end
  function F.wide(p, metres, mine)
    local w = look()
    for _, c in ipairs(w.cars) do if close(c.p, p, math.max(metres, c.room)) then return false, "a vehicle" end end
    for _, q in ipairs(w.people) do if close(q, p, metres * 0.6) then return false, "somebody" end end
    if w.me and not mine and close(w.me, p, metres * 0.6) then return false, "you" end
    if w.me and S.far(p, w.me) + metres > w.sight then return ask(p, metres * 0.6) end
    return true
  end
  function F.line(p, r, most, room, mine)
    local ok, what = F.at(p, false, room, mine)
    if ok then return {x = p.x, y = p.y, z = p.z} end
    for d = 7, most or 21, 7 do
      for _, way in ipairs({-d, d}) do            -- behind it first: who drives on has the road before them
        local q = {x = p.x - math.sin(r) * way, y = p.y + math.cos(r) * way, z = p.z}
        if F.at(q, false, room, mine) then return q end
      end
    end
    return nil, what
  end
  function F.near(road, r, off, most, sure)
    local why = {}
    for d = 0, most or 0, 8 do
      for _, way in ipairs(d == 0 and {0} or {-d, d}) do      -- first behind, as somebody would who comes along that lane
        local at, h = road, r
        if d > 0 then
          local q = {x = road.x - math.sin(r) * way, y = road.y + math.cos(r) * way, z = road.z}
          local other, degrees = vh.road_near(q)
          h = math.rad(degrees or 0)
          at = other and S.far(other, q) < 10 and math.cos(h - r) > 0.7 and other or nil      -- the same road, the same way
        end
        if at then
          local p = {x = at.x + math.cos(h) * off, y = at.y + math.sin(h) * off, z = at.z}
          local ok, what = F.at(p, sure)
          if ok then return p, h, at end
          why[what] = (why[what] or 0) + 1
        end
      end
    end
    local said = {}
    for what, times in pairs(why) do said[#said + 1] = what .. " (" .. times .. ")" end
    table.sort(said)
    return nil, nil, nil, string.format("no free place within %d m of %.0f %.0f: %s", most or 0, road.x, road.y, table.concat(said, ", "))
  end
  function F.stand(p, c)
    local w = look()
    local function taken(q)
      for _, v in ipairs(w.cars) do
        if close(v.p, q, 12) then
          local o = n("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", v.e, {x = q.x, y = q.y, z = q.z})
          local wide, long = 1.6, 3.2
          if v.room == LARGE then wide, long = 2.0, 6.5 end
          if type(o) == "table" and math.abs(o.x) < wide and math.abs(o.y) < long then return true end
        end
      end
      for _, e in ipairs(w.people) do if close(e, q, 0.7) then return true end end
      return false
    end
    if not taken(p) then return p end
    local x, y = p.x - c.x, p.y - c.y
    for _, far in ipairs({1, 1.6, 2.4}) do
      for turn = 40, 180, 35 do
        for _, side in ipairs({1, -1}) do
          local a = math.rad(turn * side)
          local q = {x = c.x + (x * math.cos(a) - y * math.sin(a)) * far, y = c.y + (x * math.sin(a) + y * math.cos(a)) * far, z = p.z}
          if not taken(q) then return q end
        end
      end
    end
    return p
  end
  function F.under(car)
    local p = S.pos(car)
    for _, c in ipairs(look().cars) do if c.e ~= car and close(c.p, p, STACKED) then return true end end
    return false
  end
  return F
end
