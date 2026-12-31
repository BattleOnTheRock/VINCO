-- Police duty, what a shift gives you: a uniform and a duty car. Both are given back when it ends, however it ends.
--   the uniform   the menu's own, only the clothes (vh.wear_uniform). Do you wear one already, it stays as it is, and stays on afterwards.
--                 After a load the game has dressed you itself
--   the car       a patrol car beside a road near the station, parked by stand.lua where nothing stands (free.lua). A marker until you
--                 have sat in it. The siren key works in it. Wrecked, it costs standing; there is one for each shift
--   the end       K.over(why): the car is let go where it stands, and the game clears it away once you are gone
-- In testing: neither has been seen in the game.
return function(vh, H, S, F)                       -- H: n, cfg, log, say, wrong(text)
  local n, cfg, log, say = H.n, H.cfg, H.log, H.say
  local K = {}
  local CARS = {{"stanierg2", 0x8BDE041C}, {"buffalo6", 0x845C4327}}      -- with their police looks
  local stand = load(vh.read_file("stand.lua"), "=stand")()(vh, S, function(text) log("%s", text) end)
  local kit                                        -- {car, mark, sat, worn}
  local turn = 0                                   -- a newer order for the clothes takes over from an older one

  local function clothes(on, tries)                -- the menu may still be reading its list, or something goes on or comes off right now
    if not vh.has("wear_uniform") then return end
    local mine = turn
    local ok, why
    if on then ok, why = vh.wear_uniform("police") else ok, why = vh.wear_own() end
    if ok then
      if on and kit then kit.worn = true end
      return log("the uniform %s", on and "goes on" or "comes off")
    end
    why = tostring(why)
    if why:find("^busy") and tries > 0 then
      return vh.after(1500, function() if turn == mine and (not on or kit) then clothes(on, tries - 1) end end)
    end
    log("the uniform, %s: %s", on and "on" or "off", why)
  end

  local function bring(k, s)                       -- in a timer: the game takes a moment for the car
    local road, way
    local at, r = S.approach(s, 15, 60)
    if at then road, way = at, r end
    if not road or not F.at({x = road.x + math.cos(way) * 5, y = road.y + math.sin(way) * 5, z = road.z}) then
      local near, degrees = vh.road_near({x = s.x, y = s.y, z = s.z})
      if near and S.far(near, s) < 80 then
        local _, h, point = F.near(near, math.rad(degrees or 0), 5, 40)
        if point then road, way = point, h end
      end
    end
    if not road then return log("no duty car: no road near the station") end
    local first = math.random(#CARS)
    for i = 0, #CARS - 1 do
      local m = CARS[(first + i - 1) % #CARS + 1]
      local key = vh.find_model(m[1])
      local car = key and vh.spawn_vehicle(key, {x = road.x + math.cos(way) * 5, y = road.y + math.sin(way) * 5, z = road.z + 0.6}, way)
      if car then
        if kit ~= k then vh.delete(car) return end      -- the shift ended while the game made it
        k.car = car
        n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
        pcall(n, "_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, m[2])      -- its livery and light bar
        k.mark = vh.marker_add_for(car, "friendly")
        if k.mark then vh.marker_colour(k.mark, "light_blue") end
        stand(car, road, way, function(ok) if not ok then log("the duty car is gone before it stood") end end, F)
        log("the duty car stands %.0f m from the station", S.far(road, s))
        return say("your duty car stands beside the road, marked on the map")
      end
    end
    log("no duty car: none could be placed")
  end
  local function noMark(k) if k.mark then vh.marker_remove(k.mark) k.mark = nil end end

  function K.begin(s)                              -- s: the station, or nil when the shift began elsewhere
    K.over("a new shift")
    local k = {}
    kit = k
    turn = turn + 1
    if cfg.uniform then clothes(true, 10) end
    if s and cfg.dutycar then vh.after(500, function() if kit == k then bring(k, s) end end) end
  end
  function K.over(why)
    local k = kit
    if not k then return end
    kit = nil
    turn = turn + 1
    noMark(k)
    if k.car and S.there(k.car) then vh.release(k.car) end
    if k.car then log("the duty car is given back: %s", why) end
    if k.worn then clothes(false, 10) end
  end
  function K.car() return kit and kit.car and S.there(kit.car) and kit.car or nil end
  function K.tick(me)                              -- once a second
    local k = kit
    if not k or not k.car then return end
    if not S.there(k.car) then noMark(k) k.car = nil return log("the duty car is gone") end
    if S.car(me) == k.car and not k.sat then k.sat = true noMark(k) end
    local engine = n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", k.car) or 1.0      -- 0 to 1 in this game
    if k.sat and (n("ENTITY::IS_ENTITY_DEAD", k.car) == true or (engine > 1.5 and engine / 1000 or engine) < 0.1) then
      noMark(k)
      vh.release(k.car)
      k.car = nil
      H.wrong("your duty car is a wreck. That is noted against you")
    end
  end
  return K
end
