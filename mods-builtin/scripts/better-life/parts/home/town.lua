-- Prices by part of town, and how many hours of work a home is. Part of parts/home (estate.lua loads it and shares the table A).
-- VINCO (PolyForm Noncommercial 1.0.0), own work.
--   prices   every part of town has an index: 1 is as listed. Once a day at noon it goes back a little to where it belongs, and what the
--            news said about the place pushes it (the part News: event "headlines"; without it the event "news"). Your name in the
--            streets there (Street life: "area_name") moves where it belongs by up to 8 %. Never more than 5 % a day by the news
--   work     what you earned lately by the hour, from the event "income" (rent and sales do not count). Before the first hour of that is
--            full: $4,000, what the first jobs bring
return function(vh, A)
  local H, S, T = A.H, A.S, {}
  local town = vh.store.get("town", {})           -- part of town -> {i = index, hist = {.. 30 days}, why, day}
  local earned = vh.store.get("earned", {sum = 0, s = 0})
  local rep, push = {}, {}                        -- of today: your name there; what the news did
  local heard = vh.store.get("town_heard", {})    -- the headlines counted already -> the day; the paper keeps them for days. Written at noon only, with the prices
  local PUSH = {crime = -0.02, police = -0.008, traffic = -0.006, weather = -0.01, sport = 0.015, people = 0.01, city = 0.006}
  local LOW, HIGH, STEP = 0.8, 1.25, 0.05

  T.areas = {}
  local of, near = {}, {}                         -- small letters -> the name in homes.txt; the same by what the game calls the streets there
  for _, h in ipairs(H.list) do                   -- land lies in one of these parts, it makes no new one
    if not h.land and not of[h.area:lower()] then of[h.area:lower()] = h.area; T.areas[#T.areas + 1] = h.area end
  end
  table.sort(T.areas)
  local function place(name)                      -- which of ours is meant
    if type(name) == "string" then return of[name:lower()] or near[name:lower()] end
  end
  if vh.has("street") then
    vh.after(9000, function()                     -- one at a time: the game goes on beside it
      for _, h in ipairs({table.unpack(H.list)}) do if not h.land then
        local _, _, area, region = vh.street({x = h.x, y = h.y, z = h.z})
        if area then near[area:lower()] = near[area:lower()] or h.area end
        if region then near[region:lower()] = near[region:lower()] or h.area end
        vh.wait(60)
      end end
    end)
  end
  local function story(v)
    if type(v) ~= "table" or type(v.text) ~= "string" then return end
    local a, key = place(v.area), v.text .. tostring(v.day)
    if not a or heard[key] then return end
    heard[key] = S.day()
    local p = push[a] or {by = 0}
    p.by, p.why = p.by + (PUSH[v.kind] or 0), v.text:sub(1, 70)
    push[a] = p
  end
  local paper = -1e9
  vh.on("headlines", function(_, v)
    if type(v) ~= "table" or type(v.list) ~= "table" then return end
    paper = vh.ticks()
    for _, x in ipairs(v.list) do story(x) end
  end)
  vh.on("news", function(_, v) if vh.ticks() - paper > 180000 then story(v) end end)
  vh.on("area_name", function(_, v)
    local a = type(v) == "table" and v.known == true and place(v.area)
    if a then rep[a] = tonumber(v.value) end
  end)

  function T.index(h) local t = town[h.area]; return type(t) == "table" and tonumber(t.i) or 1 end
  function T.of(area) return type(town[area]) == "table" and town[area] or {i = 1, hist = {}} end
  function T.trend(area)                          -- against a week ago: 0.02 is two per cent more
    local list = T.of(area).hist
    return #list > 1 and list[#list] / list[math.max(1, #list - 7)] - 1 or 0
  end
  function T.noon()
    if H.cfg().market == false then push = {}; return end
    for _, a in ipairs(T.areas) do
      local t = T.of(a)
      local goal = 1 + (math.max(0, math.min(100, rep[a] or 50)) - 50) / 50 * 0.08
      local by = push[a] and math.max(-STEP, math.min(STEP, push[a].by)) or 0
      t.i = math.max(LOW, math.min(HIGH, t.i + (goal - t.i) * 0.06 + (math.random() - 0.5) * 0.02 + by))
      if by ~= 0 then t.why, t.day = push[a].why, S.day() end
      t.hist[#t.hist + 1] = math.floor(t.i * 1000 + 0.5) / 10
      if #t.hist > 30 then table.remove(t.hist, 1) end
      town[a] = t
    end
    push = {}
    for key, day in pairs(heard) do if (tonumber(day) or 0) < S.day() - 30 then heard[key] = nil end end
    A.save("town", town)
    A.save("town_heard", heard)
  end

  -- What the homes and the land may cost, in hours of work at the start ($4,000 an hour; the best jobs bring $11,000, that is about a third of
  -- the time). The one table of the curve: tests/ and test.lua hold homes.txt against it.
  T.WAGE, T.BEST = 4000, 11000
  T.CURVE = {room = {0.3, 1}, trailer = {0.5, 1.2}, flat = {1.2, 38}, house = {2, 42}, villa = {140, 260},
    airstrip = {120, 200}, helipad = {10, 50}, hangar = {12, 38}, dock = {3, 34}, boathouse = {12, 44}, shop = {8, 38}, plot = {2, 16}}
  local told, toldAt = nil, -1e9                  -- Economy knows it better: from the pay and the minutes of your jobs
  vh.on("economy", function(_, v) if type(v) == "table" and tonumber(v.rate) then told, toldAt = math.max(500, tonumber(v.rate)), vh.ticks() end end)
  function T.wage()
    if told and vh.ticks() - toldAt < 60000 then return told end
    return earned.s >= 3600 and math.max(1000, earned.sum / earned.s * 3600) or T.WAGE
  end
  function T.hours(sum) return sum / T.wage() end
  function T.work(sum)                            -- in words
    local v = T.hours(sum)
    if v < 0.75 then return "Less than an hour of work" end
    if v < 1.5 then return "About an hour of work" end
    return "About " .. math.floor(v + 0.5) .. " hours of work"
  end
  vh.on("income", function(_, v)
    if type(v) == "table" and v.kind ~= "sale" and v.kind ~= "rent" then earned.sum = earned.sum + math.max(0, tonumber(v.sum) or 0) end
  end)
  vh.every(60000, function()
    if vh.paused() then return end
    earned.s = earned.s + 60
    if earned.s > 21600 then earned.s, earned.sum = earned.s / 2, earned.sum / 2 end      -- the last hours count most
    A.save("earned", earned)
  end)
  return T
end
