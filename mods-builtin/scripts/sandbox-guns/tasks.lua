-- Sandbox guns, the small tasks: throw a car into a circle, let somebody float, stack cars. One at a time, each with a best mark and
-- nothing else to win. It also remembers where everything stood that the gravity gun took, so that "Everything back" can tidy up.
--   K.taken(e) / K.thrown(e) / K.dropped()  told by the gravity gun
return function(vh, H)                             -- H: holds() -> thing, person
  local K, run, moved = {}, nil, {}
  local RADIUS, THROWS, FLOAT, STACK = 4, 3, 30, 180
  local NAMES = {circle = "Into the circle", float = "Floating", stack = "Stacking"}
  local best = vh.store.get("tasks", {})
  if type(best) ~= "table" then best = {} end
  local function n(name, ...) return vh.native(name, ...) end
  local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function me() return n("PLAYER::PLAYER_PED_ID") or nil end
  function K.running() return run end
  function K.best(id) return tonumber(best[id]) or 0 end

  local UNIT = {circle = "%d m", float = "%d s", stack = "%d cars"}
  local function text(id, v) return v > 0 and string.format(UNIT[id], v) or "none yet" end
  function K.bestText(id) return text(id, K.best(id)) end
  function K.finish(silent)                        -- run.mark is what counts
    if not run then return end
    local r = run
    run = nil
    vh.task_line("sandbox")
    local good = r.mark >= (r.id == "float" and FLOAT or r.id == "stack" and 2 or 1)
    vh.log(string.format("sandbox guns: task %s: %s, %d", r.id, good and "done" or "not done", r.mark))
    if silent then return end
    local record = good and r.mark > K.best(r.id)
    if record then best[r.id] = r.mark; vh.store.set("tasks", best) end
    vh.note{kind = record and "receipt" or "info", title = NAMES[r.id], amount = r.mark > 0 and text(r.id, r.mark) or nil, seconds = 8,
      text = record and "Done, and your best mark." or good and "Done." or "Not this time."}
  end
  local function circle(metres)                    -- so far ahead of you, on the road's height if there is one
    local at, h = pos(me()), run.way
    local c = {x = at.x - math.sin(h) * metres, y = at.y + math.cos(h) * metres, z = at.z - 0.9}
    local road = vh.has("road_near") and vh.road_near(c)
    if road and far(road, c) < 12 and math.abs(road.z - at.z) < 8 then c.z = road.z end
    run.goal, run.metres = c, metres
  end
  function K.start(id)
    if not me() then return end
    if vh.has("mission") and vh.mission() == true then return vh.notify("Sandbox guns: not during a mission") end
    K.finish(true)
    run = {id = id, mark = 0, since = vh.ticks(), left = THROWS, way = n("CAM::GET_GAMEPLAY_CAM_ROT", 2).z}
    if id == "circle" then
      circle(20)
      vh.notify("Into the circle: throw a car with the gravity gun. Three misses and it is over")
    elseif id == "float" then vh.notify("Floating: take somebody with the gravity gun and keep them up for 30 seconds")
    else vh.notify("Stacking: put one car on another. It has to stand for 3 seconds") end
  end

  function K.taken(e)
    for _, m in ipairs(moved) do if m.e == e then return end end
    if #moved >= 40 then table.remove(moved, 1) end
    local p = pos(e)
    moved[#moved + 1] = {e = e, x = p.x, y = p.y, z = p.z, h = n("ENTITY::GET_ENTITY_HEADING", e)}
  end
  function K.count() return #moved end
  function K.back()                                -- everything to where it stood; who is dead or far away stays
    local here, k = me() and pos(me()), 0
    local mine = me() and n("PED::GET_VEHICLE_PED_IS_USING", me(), false) or nil      -- a car you have got into since is yours: it stays
    for _, m in ipairs(moved) do
      if here and there(m.e) and (mine == nil or m.e ~= mine) and not n("ENTITY::IS_ENTITY_DEAD", m.e) and far(pos(m.e), here) < 400 then
        n("ENTITY::SET_ENTITY_COORDS", m.e, {x = m.x, y = m.y, z = m.z}, false, false, false, false, -1.0)
        n("ENTITY::SET_ENTITY_HEADING", m.e, m.h)
        k = k + 1
      end
    end
    moved = {}
    vh.log("sandbox guns: put back " .. k)
    return k
  end
  function K.thrown(e)
    if not run then return end
    if run.id == "circle" and not n("ENTITY::IS_ENTITY_A_PED", e) then
      if far(pos(e), run.goal) < RADIUS + 6 then return vh.notify("Into the circle: from further away") end
      run.flying = {e = e, at = vh.ticks()}
    end
  end

  local function tower(cars)                       -- the most cars on top of each other, all of them at rest
    local list, most = {}, 1
    for _, c in ipairs(cars) do
      if n("ENTITY::GET_ENTITY_SPEED", c) < 0.5 and c ~= H.holds() then local p = pos(c) list[#list + 1] = {x = p.x, y = p.y, z = p.z} end
    end
    table.sort(list, function(a, b) return a.z < b.z end)
    for i = 1, #list do
      local top, high = list[i], 1
      for k = i + 1, #list do
        local up = list[k].z - top.z
        if far(list[k], top) < 2.4 and up > 0.8 and up < 3.5 then top, high = list[k], high + 1 end
      end
      most = math.max(most, high)
    end
    return most
  end
  vh.every(250, function()
    if not run then return end
    local now, p = vh.ticks(), me()
    if not p or n("ENTITY::IS_ENTITY_DEAD", p) or vh.has("mission") and vh.mission() == true then return K.finish(true) end
    local mid, right
    if run.id == "circle" then
      local f = run.flying
      if f then
        local speed = there(f.e) and n("ENTITY::GET_ENTITY_SPEED", f.e)
        if speed and speed > 0.7 then f.still = nil else f.still = f.still or now end
        if f.still and now - f.still > 900 and now - f.at > 1500 or now - f.at > 15000 then
          local off = there(f.e) and far(pos(f.e), run.goal) or 999
          run.flying = nil
          if off <= RADIUS + 1.5 then              -- its middle; a car is about 4.5 m long
            run.mark = run.metres
            vh.notify("In the circle! The next one is further away")
            circle(run.metres + 5)
          else
            run.left = run.left - 1
            if run.left == 0 then return K.finish() end
            vh.notify(string.format("Missed by %d m", math.floor(off - RADIUS)))
          end
        end
      elseif now - run.since > 600000 then return K.finish() end
      mid, right = string.format("%d m away", run.metres), string.format("%d throws left", run.left)
    elseif run.id == "float" then
      local e, person = H.holds()
      if e and person then
        run.up = run.up or now
        local s = (now - run.up) // 1000
        if s >= FLOAT and run.mark < FLOAT then vh.notify("30 seconds. Hold on for a better mark") end
        run.mark = s
        if s >= 300 then return K.finish() end
      elseif run.up or now - run.since > 90000 then return K.finish() end
      mid, right = "Best mark " .. K.best("float") .. " s", run.mark .. " s"
    else
      local high = tower(vh.nearby_vehicles(60, 16))
      if high ~= run.high then run.high, run.highAt = high, now end
      if high >= 2 and now - run.highAt > 3000 and high > run.mark then run.mark = high; vh.notify(string.format("It stands: %d cars", high)) end
      local left = STACK - (now - run.since) // 1000
      if left <= 0 then return K.finish() end
      mid, right = run.mark > 0 and run.mark .. " cars" or "one on another", string.format("%d:%02d", left // 60, left % 60)
    end
    vh.task_line("sandbox", {left = NAMES[run.id], mid = mid, right = right})
  end)
  vh.on_frame(function()                           -- the circle on the ground
    local c = run and run.id == "circle" and run.goal
    if not c or vh.paused() then return end
    for i = 0, 35 do
      local a = i * math.pi / 18
      local x, y = vh.world_to_screen(c.x + math.cos(a) * RADIUS, c.y + math.sin(a) * RADIUS, c.z + 0.05)
      if x then vh.draw_rect(x - 0.002, y - 0.0035, 0.004, 0.007, 0x35E0A0E0) end
    end
  end)
  vh.on("player_spawned", function() moved = {} K.finish(true) end)
  vh.on_stop(function() K.finish(true) end)
  return K
end
