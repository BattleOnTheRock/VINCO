-- A car that waits beside a road: parallel to the lane, beside it and not on it, upright. The same file lies in Backroom, Work and Car
-- trade. Seen in the game on 24 December 2026 (US-82, under the bridge): set down at once, a car slid 6.6 m away from the lane and
-- stood 13 degrees off it. So the ground is waited for, the car is looked at once more a second later, and put right.
--   local stand = load(vh.read_file("stand.lua"), "=stand")()(vh, S, log)
--   stand(car, road, heading, done): the point vh.road_near gave and its direction in radians; done(ok), false: the car is gone
return function(vh, S, log)
  local n = vh.native
  local function right(p, r, d) return {x = p.x + math.cos(r) * d, y = p.y + math.sin(r) * d, z = p.z} end      -- of the lane
  local function apart(a, b) return math.abs(math.deg((a - b + math.pi) % (2 * math.pi) - math.pi)) end
  local function put(car, road, r)
    local off = 4.5                               -- its left wheels are 1.3 m nearer: outwards until they are off the road
    while off < 7.5 and n("PATHFIND::IS_POINT_ON_ROAD", right(road, r, off - 1.3), car) == true do off = off + 0.5 end
    local p = right(road, r, off)
    n("ENTITY::SET_ENTITY_COORDS", car, {x = p.x, y = p.y, z = p.z + 0.5}, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", car, r)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
    return p, off
  end
  return function(car, road, r, done)
    local waited, tries = 0, 0
    local function over(ok) if done then done(ok) end end
    local function yours() local p = S.me() return p ~= nil and S.car(p) == car end      -- you sit in it: nobody moves it any more
    local function set()
      tries = tries + 1
      n("ENTITY::FREEZE_ENTITY_POSITION", car, false)
      if yours() then return over(true) end
      local p, off = put(car, road, r)
      vh.after(1000, function()
        if not S.there(car) then return over(false) end
        if yours() then return over(true) end
        local turned, pushed = apart(n("ENTITY::GET_ENTITY_HEADING", car) or r, r), S.far(S.pos(car), p)
        log(string.format("car beside the road: %.1f m from the lane, %.1f degrees off it, pushed %.1f m, try %d", off, turned, pushed, tries))
        if tries > 1 or turned <= 5 and pushed <= 1 then return over(true) end
        if pushed > 1 then                         -- something solid stands there: 20 m back along the lane, if that is the same road
          local other, degrees = vh.road_near({x = road.x + math.sin(r) * 20, y = road.y - math.cos(r) * 20, z = road.z})
          if other and S.far(other, road) > 8 and S.far(other, road) < 60 and math.cos(math.rad(degrees or 0) - r) > 0.7 then road, r = other, math.rad(degrees or 0) end
        end
        set()
      end)
    end
    local function ground()
      if not S.there(car) then return over(false) end
      waited = waited + 1
      if waited <= 16 and n("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", car) == false then return vh.after(250, ground) end
      set()
    end
    n("ENTITY::FREEZE_ENTITY_POSITION", car, true)
    ground()
  end
end
