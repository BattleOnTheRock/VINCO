-- Map markers: the name of the part of town you come to, usual opening hours, and signs for your dates and your work. main.lua loads this
-- file and hands over "app". Part of Better Life. VINCO (PolyForm Noncommercial 1.0.0).
--   part of town   looked at every two seconds; said once you have been in it for four, and not again within five minutes
--   opening hours  by the kind of place, not by the single one: the game tells nobody its own, so the page says "usually"
--   dates          "date_add" {from, id, title, day, hour, at} and "date_drop" {from, id}, asked for with "date_ask" at the start
--   work           "job_offer" {from, id, title, pay, at, ok}: asked for with "job_ask" every three minutes; "job_take" keeps the one you took
return function(vh, S, app)
  local M = {}
  local function text(v, most) return type(v) == "string" and v ~= "" and v:sub(1, most) or nil end
  local function spot(at) return type(at) == "table" and tonumber(at.x) and tonumber(at.y) and {x = at.x + 0.0, y = at.y + 0.0, z = (tonumber(at.z) or 0) + 0.0} or nil end

  -- ---------------------------------------------------------------- opening hours
  local HOURS = {                                -- kind -> from, to (after midnight: more than 24); what is not here is always open
    pharmacy = {8, 22}, court = {9, 17}, civic = {8, 18}, school = {7, 17}, bank = {9, 17}, loan = {9, 20}, repair = {7, 20}, wash = {7, 21},
    dealer = {9, 20}, rental = {7, 22}, gun = {9, 20}, range = {10, 21}, clothes = {10, 21}, shop = {7, 23}, electronics = {10, 20}, pawn = {10, 19},
    hair = {9, 19}, tattoo = {12, 24}, gym = {6, 23}, food = {8, 24}, bar = {16, 28}, snack = {10, 22}, club = {21, 29}, fun = {12, 24}, church = {8, 19},
    service = {8, 18},
  }
  function M.usual(kind) local h = HOURS[kind] if h then return h[1], h[2] end end      -- from, to; nothing: always
  function M.open(kind, hour)                    -- true or false, and when that changes; nil: always open
    local h = HOURS[kind]
    if not h then return nil end
    hour = hour or S.hour()
    local open = hour >= h[1] and hour < h[2] or hour + 24 < h[2]
    return open, (open and h[2] or h[1]) % 24
  end
  function M.says(kind)
    local open, till = M.open(kind)
    if open == nil then return "always open" end
    return string.format(open and "usually open until %d:00" or "usually closed until %d:00", till)
  end
  function M.shut(kind)                          -- for the sign in the world: nil when there is nothing to say
    if not app.cfg().hours then return nil end
    local open, till = M.open(kind)
    return open == false and string.format("closed until %d:00", till) or nil
  end

  -- ---------------------------------------------------------------- the part of town
  local shown = {since = -9e9}                   -- {name, sub, since}: on the screen
  local at, before, said = nil, nil, {}          -- the area you are in; the one of the last look; area -> when it was said
  local streets                                  -- what Street life knows of this area: {area, known}
  vh.on("area_name", function(_, v) if type(v) == "table" and text(v.area, 60) then streets = {area = v.area, value = tonumber(v.value), known = v.known == true} end end)
  local function lookArea()
    if not app.cfg().area or not vh.has("street") or not vh.has("draw_text") then return end
    local p = app.position()
    if not p then return end
    local _, _, area, region = vh.street(p)
    area = area or region
    local same = area == before
    before = area
    if not area or area == at or not same then return end
    local first = at == nil
    at = area
    local now = vh.ticks()
    if first or said[area] and now - said[area] < 300000 or vh.mission() then return end      -- at the start you know where you are
    said[area] = now
    shown = {name = area, sub = region and region ~= area and region or nil, since = now}
  end
  function M.frame()
    local t = vh.ticks() - shown.since
    if t > 4200 or vh.has("shown") and vh.shown("street") then return end      -- the menu names street and district already
    local a = math.floor(235 * math.max(0, math.min(1, t / 350, (4200 - t) / 700)))
    if a < 8 then return end
    vh.draw_text(shown.name, 0.5008, 0.7412, 0.030, 0x00000000 | a * 3 // 4, 1)
    vh.draw_text(shown.name, 0.5, 0.74, 0.030, 0xF2F5F900 | a, 1)
    if shown.sub then vh.draw_text(shown.sub, 0.5, 0.776, 0.016, 0xC4CCD600 | a, 1) end
  end
  function M.where()
    if not at then return "-" end
    return at .. (streets and streets.area == at and streets.value and (streets.value >= 65 and ", they like you here" or streets.value <= 35 and ", they do not like you here" or "") or "")
  end

  -- ---------------------------------------------------------------- dates and work
  local dates, jobs, taken = {}, {}, nil         -- from|id -> {title, minute, at}; from|id -> {title, pay, at, since}; the key of the job you took
  local pins = {}                                -- key -> marker of the map
  local function drop(key) dates[key] = nil; if pins[key] then vh.marker_remove(pins[key]); pins[key] = nil end end
  vh.on("date_add", function(_, v)
    if type(v) ~= "table" or not text(v.title, 70) or not math.tointeger(v.day) or not tonumber(v.hour) then return end
    local key, p = tostring(v.from) .. "|" .. tostring(v.id), spot(v.at)
    drop(key)
    if p then dates[key] = {title = v.title:sub(1, 40), minute = v.day * 1440 + math.floor(v.hour * 60 + 0.5), at = p} end
  end)
  vh.on("date_drop", function(_, v) if type(v) == "table" then drop(tostring(v.from) .. "|" .. tostring(v.id)) end end)
  vh.on("job_offer", function(_, v)
    if type(v) ~= "table" or not text(v.title, 70) then return end
    local p = spot(v.at)
    if p then jobs[tostring(v.from) .. "|" .. tostring(v.id)] = {title = v.title:sub(1, 40), pay = tonumber(v.pay), at = p, since = vh.ticks(), no = v.ok == false} end
  end)
  vh.on("job_take", function(_, v)
    local key = type(v) == "table" and tostring(v.from) .. "|" .. tostring(v.id)
    taken = key and jobs[key] and key or nil
  end)
  vh.on("job_over", function() taken = nil end)
  local function clock(minute) return string.format("%02d:%02d", minute // 60 % 24, minute % 60) end
  local function when(minute)
    local d = minute // 1440 - S.day()
    return (d <= 0 and "today" or d == 1 and "tomorrow" or "in " .. d .. " days") .. ", " .. clock(minute)
  end
  M.when = when
  function M.signs()                             -- what stands in the world now: {name, sub, icon, colour, x, y, ground, d}, at most six
    local out = {}
    if not app.cfg().dates then return out end
    local now = S.minute()
    for _, d in pairs(dates) do
      if d.minute > now - 60 and d.minute < now + 1440 then out[#out + 1] = {name = d.title, sub = when(d.minute), icon = "flag", colour = 4, x = d.at.x, y = d.at.y, ground = d.at.z ~= 0 and d.at.z or nil, date = d.minute} end
    end
    for key, j in pairs(jobs) do
      if key == taken or not taken and not j.no then
        out[#out + 1] = {name = j.title, sub = key == taken and "your work" or j.pay and "$" .. math.floor(j.pay) or "work", icon = "signpost", colour = 5, x = j.at.x, y = j.at.y, ground = j.at.z ~= 0 and j.at.z or nil}
      end
    end
    local p = app.position()
    for _, s in ipairs(out) do s.d = p and app.flat(p, s) or 0 end
    table.sort(out, function(a, b) if a.d ~= b.d then return a.d < b.d end return a.name < b.name end)
    for i = #out, 7, -1 do out[i] = nil end
    return out
  end
  local list, listAt = {}, -9e9
  function M.near()                              -- the same, made at most once a second
    local now = vh.ticks()
    if now - listAt > 1000 then listAt, list = now, M.signs() end
    return list
  end
  local function pin()                           -- dates of the next game day stand on the map
    local now, on = S.minute(), app.cfg().dates
    for key, d in pairs(dates) do
      local want = on and d.minute > now - 60 and d.minute < now + 1440
      if want and not pins[key] then
        pins[key] = vh.marker_add(d.at, "objective") or nil
        if pins[key] then
          if vh.has("marker_colour") then vh.marker_colour(pins[key], "gold") end
          if vh.has("marker_name") then vh.marker_name(pins[key], d.title) end
        end
      elseif not want and pins[key] then vh.marker_remove(pins[key]); pins[key] = nil end
      if d.minute < now - 1440 then drop(key) end
    end
    for key, j in pairs(jobs) do if vh.ticks() - j.since > 600000 and key ~= taken then jobs[key] = nil end end
  end
  local function ask() if app.cfg().dates and not vh.mission() then vh.emit("job_ask", {}) end end

  vh.every(2000, lookArea)
  vh.every(5000, pin)
  vh.after(2500, function() if app.cfg().dates then vh.emit("date_ask", {}) end ask() end)
  vh.every(180000, ask)
  vh.on("player_spawned", function()
    for key, id in pairs(pins) do vh.marker_remove(id); pins[key] = nil end
    at, before, shown = nil, nil, {since = -9e9}
  end)
  function M.stop() for key, id in pairs(pins) do vh.marker_remove(id); pins[key] = nil end end

  -- ---------------------------------------------------------------- favourites with a note
  local read = {}                                -- marker -> when its note was shown
  function M.notes(spots, p)                     -- once a second: you come to a marker of yours that has one
    if not p then return end
    for _, s in ipairs(spots) do
      if s.note then
        local d = app.flat(p, s)
        if d < 35 and (not read[s] or vh.ticks() - read[s] > 600000) then
          read[s] = vh.ticks()
          vh.note{kind = "info", title = s.name or "Marker " .. (s.no or ""), text = s.note}
        elseif d > 100 and read[s] and vh.ticks() - read[s] > 120000 then read[s] = nil end
      end
    end
  end
  function M.rows(page)
    page:status("You are in", M.where)
    page:status("Dates and work", function()
      local l = M.signs()
      return #l == 0 and "none with a place" or l[1].name .. ", " .. l[1].sub .. (#l > 1 and ", and " .. #l - 1 .. " more" or "")
    end)
    page:action("Lead me to the nearest of them", function()
      local s = M.signs()[1]
      if s then app.lead({x = s.x, y = s.y, z = s.ground or 0}, s.name) else vh.notify("No date and no work with a place") end
    end)
  end
  return M
end
