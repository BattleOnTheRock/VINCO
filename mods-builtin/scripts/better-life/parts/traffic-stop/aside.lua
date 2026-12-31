-- A better place for a car that was stopped in the way. The same file lies in police-duty and in traffic-stop. Nothing is moved here: it only
-- says where. local A = load(vh.read_file("aside.lua"), "=aside")()(vh, S, free)
--   A.find(car)     the nearest place beside a road ahead, on the right, that is no crossing: a side street counts a little more than the edge of
--                   the same road, the lanes the other way do not count. -> place, metres; or nil and why
--   A.ahead(car)    only a little further on, at the right edge, also on the road
--   A.inWay(car)    does it stand on a crossing?
-- free (may be left out): free.lua, else only the vehicles near the place are looked at. Tunnels and bridges are not known, and neither is how
-- fast a road is: a height that differs by more than four metres is left out, and near wins over perfect.
return function(vh, S, free)
  local A = {}
  local function n(name, ...) return vh.native(name, ...) end
  local function way(car) return tonumber((n("ENTITY::GET_ENTITY_HEADING", car))) or 0 end
  local function taken(p, car)
    if free then return not free.at(p, false) end
    for _, v in ipairs(vh.nearby_vehicles(120, 32)) do if v ~= car and S.there(v) and S.far(S.pos(v), p) < 6 then return true end end
    return false
  end
  local function crossing(q, h)                   -- points of a road close by that lead across: a crossing
    for _, d in ipairs({{12, 0}, {-12, 0}, {0, 12}, {0, -12}}) do
      local x, y = -math.sin(h), math.cos(h)
      local at = {x = q.x + x * d[1] + y * d[2], y = q.y + y * d[1] - x * d[2], z = q.z}
      local r, deg = vh.road_near(at)
      if r and S.far(r, at) < 8 and math.abs(r.z - q.z) < 4 and math.abs(math.cos(math.rad(deg or 0) - h)) < 0.7 then return true end
    end
    return false
  end
  local function look(car, rings, sides, loose)
    local p, h = S.pos(car), way(car)
    local x, y, why = -math.sin(h), math.cos(h), "no-road"
    for _, r in ipairs(rings) do
      local best, least
      for _, side in ipairs(sides) do
        local q, deg = vh.road_near({x = p.x + (x + y * side) * r, y = p.y + (y - x * side) * r, z = p.z})
        if q and math.abs(q.z - p.z) < 4 and (q.x - p.x) * x + (q.y - p.y) * y > 12 then
          local road = math.rad(deg or 0)
          local along = math.cos(road - h)
          if along < -0.8 then why = "other-way"
          elseif crossing(q, road) then why = "crossing"
          else
            local at = S.beside(q, nil, deg or 0, 4)
            if not loose and n("PATHFIND::IS_POINT_ON_ROAD", at, nil) == true then why = "no-edge"
            elseif taken(at, car) then why = "taken"
            else
              local cost = S.far(at, p) - (along < 0.8 and 20 or 0)
              if not least or cost < least then best, least = at, cost end
            end
          end
        end
      end
      if best then return best, S.far(best, p) end
    end
    return nil, why
  end
  function A.find(car) return look(car, {30, 45, 60, 80, 105, 135}, {0, 0.4, -0.4}, false) end
  function A.ahead(car) return look(car, {28, 38, 50}, {0}, true) end
  function A.inWay(car) local q, deg = vh.road_near(S.pos(car)) return q ~= nil and S.far(q, S.pos(car)) < 15 and crossing(q, math.rad(deg or 0)) end
  A.taken = taken
  return A
end
