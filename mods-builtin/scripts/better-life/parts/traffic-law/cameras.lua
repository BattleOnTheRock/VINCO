-- Traffic rules, speed cameras: thirty that always stand in the same places and three that move every day of the game.
-- The places are those of cameras.txt; the camera itself is put at the road nearest to it (vh.road_near), once you are close. The
-- moving ones stand at a road 300 to 600 m from three of those places, chosen by the number of the day: the same after a load.
-- Too fast past one: a flash, and one or two hours of the game later the letter. Only then it costs money.

return function(vh, H, S)
  local n, cfg = H.n, H.cfg
  local C = {}
  local WAIT, MOVING, REACH = 100, 3, 24         -- minutes of the game until the letter; how many move; metres
  local list = {}                                -- {x, y, z (the place), name, at (the road), day (a moving one)}
  for line in (vh.read_file("cameras.txt") or ""):gmatch("[^\r\n]+") do
    local kind, x, y, z, name = line:match("^(%l+)|([-%d.]+)|([-%d.]+)|([-%d.]+)|(.+)$")
    if kind then list[#list + 1] = {x = tonumber(x), y = tonumber(y), z = tonumber(z), name = name} end
  end
  local FIXED = #list
  C.list = list
  local letters = vh.store.get("letters", {})    -- flashed, and the letter is on its way: {what, speed, limit, fine, points, at, area, photo, name}
  if type(letters) ~= "table" then letters = {} end
  C.letters = letters
  local function save() vh.store.set("letters", letters) end

  local movedOn
  local function move(day)                       -- numbers that look like luck, but are the same all day
    if movedOn == day then return end
    movedOn = day
    for i = #list, FIXED + 1, -1 do table.remove(list, i) end
    if FIXED == 0 then return end
    local seed = day * 7919 + 13
    local function next_number(most) seed = (seed * 1103515245 + 12345) % 2147483648; return (seed >> 8) % most end
    for _ = 1, MOVING do
      local from, turn, far = list[next_number(FIXED) + 1], math.rad(next_number(360)), 300 + next_number(300)
      list[#list + 1] = {x = from.x + math.cos(turn) * far, y = from.y + math.sin(turn) * far, z = from.z, name = "near " .. from.name, day = day}
    end
  end
  function C.today(day) move(day) end

  local function stand(c, p)                     -- where it really stands: the road there
    if c.at ~= nil or S.far(p, c) > 420 then return c.at end
    local r = vh.road_near{x = c.x, y = c.y, z = c.z}
    c.at = r and S.far(r, c) < 220 and {x = r.x, y = r.y, z = r.z} or false
    vh.log(string.format("traffic-law: camera %s: %s", c.name, c.at and string.format("at %.0f, %.0f, %.0f m from its place", r.x, r.y, S.far(r, c)) or "no road there, left out"))
    return c.at
  end
  local flashTill = 0
  function C.flash() return cfg.flash and vh.ticks() < flashTill end
  -- You passed one. speed, limit and allowed in m/s; price: what it costs. Answers the letter to come, or nil.
  function C.pass(c, speed, limit, allowed, price, who)
    if speed <= allowed then return nil end
    local by = speed > allowed * 1.35
    local hour = S.hour()
    local m = {what = by and "fast" or "speed", speed = speed, limit = limit, fine = price(by and "fast" or "speed"), at = S.minute(), photo = hour >= 6 and hour < 20 or nil, name = c.name, area = S.area(c.at or c), who = who}
    letters[#letters + 1] = m
    while #letters > 12 do table.remove(letters, 1) end
    save()
    flashTill = vh.ticks() + 180
    vh.log(string.format("traffic-law: flashed by the camera %s at %.1f m/s, limit %.1f, %.1f allowed", c.name, speed, limit, allowed))
    return m
  end
  -- Twice a second at the wheel.
  function C.tick(now, p, speed, limit, allowed, price, who)
    if not cfg.cameras or #list == 0 then return end
    move(S.day())
    for _, c in ipairs(list) do
      if S.far(p, c) < 700 then
        local at = stand(c, p)
        if at then
          local d = S.far(p, at)
          if d < REACH and math.abs(p.z - at.z) < 9 then
            if not c.next or now >= c.next then
              c.next = now + 180000
              C.pass(c, speed, limit, allowed, price, who)
            end
          elseif d > 200 then c.next = nil end
        end
      end
    end
  end
  function C.due(who)                            -- the letters to this one whose time has come, out of the list
    local out, now = {}, S.minute()
    for i = #letters, 1, -1 do
      local m = letters[i]
      if type(m) ~= "table" then table.remove(letters, i)
      elseif (tonumber(m.at) or 0) > now then table.remove(letters, i); save()      -- an older save was loaded: that has not happened
      elseif (not m.who or m.who == who) and now - (tonumber(m.at) or 0) >= WAIT then table.insert(out, 1, table.remove(letters, i)) end
    end
    if #out > 0 then save() end
    return out
  end
  -- The four nearest fixed ones on the map.
  local marks = {}
  function C.hide() for _, id in ipairs(marks) do vh.marker_remove(id) end marks = {} end
  function C.show(p)
    C.hide()
    if not cfg.camera_map or not cfg.cameras then return end
    local by = {}
    for i = 1, FIXED do by[i] = list[i] end
    table.sort(by, function(a, b) return S.far(p, a) < S.far(p, b) end)
    for i = 1, math.min(4, #by) do
      local id = vh.marker_add(by[i].at or {x = by[i].x, y = by[i].y, z = by[i].z}, "waypoint")
      if id then marks[#marks + 1] = id; vh.marker_colour(id, "orange"); vh.marker_scale(id, 0.6) end
    end
  end
  function C.nearest(p)
    local best, d
    for _, c in ipairs(list) do local far = S.far(p, c.at or c); if not d or far < d then best, d = c, far end end
    return best, d
  end
  function C.count() return FIXED, #list - FIXED end
  return C
end
