-- Small businesses, a storm, and a robbery you cannot come to. In testing: not yet seen in the game.
--   a storm       "storm_state" of Storm season: the shutters are down. No income, no customers, nobody behind the counter, no robbery, no street stall.
--                 Over: open as always. A state nobody takes back is forgotten after an hour
--   cannot come   you sit in a cell, lie in hospital, work a shift ("job_on") or have a fare in your taxi ("with", kind "fare"): no "be there in 180
--                 seconds". It happens without you, they take less, and whoever works there tells you about it afterwards: at the counter if you
--                 come there first, else once on the phone
-- In a shop: raid = {sum, why, hour, day}.
return function(vh, S, E)
  local A = {}
  local shops, save = E.shops, E.save
  local function log(...) vh.log("business: " .. string.format(...)) end
  local function on(id) local c = E.cfg() return c ~= nil and c[id] ~= false end

  -- ---------------------------------------------------------------- the storm
  local storm, stormAt = false, -1e9
  function A.shut() return storm and vh.ticks() - stormAt < 3600000 and on("storm") end
  local function note(text) if #shops > 0 then vh.note{kind = "info", title = shops[1].staff and shops[1].staff.name or shops[1].name, text = text, seconds = 9} end end
  vh.on("storm_state", function(_, v)
    if type(v) ~= "table" then return end
    local was = A.shut()
    storm, stormAt = v.state == "on", vh.ticks()
    if A.shut() == was then return end
    log("the shutters are %s", was and "up again" or "down")
    if was then return note("The sign still hangs and the glass is whole. We open again.") end
    note("The shutters are down and everybody is at home. We open again when it is over.")
    if E.heist() then E.endHeist("the storm was quicker than the robbers. The till is safe") end
  end)

  -- ---------------------------------------------------------------- where you are
  local cell, bed, fare, work, workAt = -1e9, -1e9, -1e9, nil, 0
  local BED = {lifting = true, dark = true, driving = true, arrived = true, waking = true}
  vh.on("custody", function(_, v) if type(v) == "table" then cell = v.on == true and vh.ticks() or -1e9 end end)      -- said again every three seconds
  vh.on("hospital_state", function(_, v)
    if type(v) == "table" and v.who == "player" then bed = BED[v.state] and vh.ticks() or -1e9 end
  end)
  vh.on("with", function(_, v) if type(v) == "table" and v.kind == "fare" then fare = (tonumber(v.n) or 0) > 0 and vh.ticks() or -1e9 end end)
  vh.on("job_on", function(_, v)
    if type(v) ~= "table" or type(v.from) ~= "string" or v.from == "business" then return end
    if v.on == true then work, workAt = v.from, vh.ticks() elseif work == v.from then work = nil end
  end)
  vh.on("player_spawned", function() cell, bed, fare, work = -1e9, -1e9, -1e9, nil end)
  function A.where()                              -- why you cannot come, or nil
    local now = vh.ticks()
    if now - cell < 15000 then return "cell" end
    if now - bed < 600000 then return "bed" end
    if work and now - workAt < 3600000 or now - fare < 1200000 then return "work" end
  end

  -- ---------------------------------------------------------------- a robbery without you
  function A.raid(s, why)
    local sum = math.floor(s.till * (0.25 + math.random() * 0.2))      -- half of what they take while you are on the way: nobody could stop them
    if sum < 1 then return end
    s.till, s.full = s.till - sum, nil
    s.raid = {sum = sum + (s.raid and tonumber(s.raid.sum) or 0), why = why, hour = S.hour(), day = S.day()}
    E.stats().robbed = E.stats().robbed + 1
    log("robbed at %s without you (%s): %d", s.name, why, sum)
    save()
  end
  local WHY = {cell = "while they had you locked up", bed = "while you were in hospital", work = "while you were at work"}
  local function words(s)
    local r = s.raid
    return string.format("They were here %s, at about %d o'clock. $%d are gone from the till of %s. I am all right, only my hands still shake.", WHY[r.why] or WHY.work, tonumber(r.hour) or 12, math.floor(tonumber(r.sum) or 0), s.name)
  end
  local function heard(s, id)
    local r, w = s.raid, s.staff
    s.raid = nil
    if id == "face" and r then                    -- a face, and the police: what they took may come back, as with a photo of yours
      if math.random(100) <= (s.camera and 70 or 35) then
        s.back = s.back or {sum = r.sum, hours = 20, who = "The man from the drawing"}
        vh.notify("Business: one of them had his scarf down. The police have a drawing of him now")
      else vh.notify("Business: caps, scarves, gloves. It could have been anybody") end
    elseif id == "well" then
      if w then w.honest = math.min(95, (tonumber(w.honest) or 50) + 5) end
      s.good = math.min(100, (s.good or 50) + 2)
      vh.notify("Business: that is good to hear. Then I open again tomorrow as always")
    end
    save()
  end
  function A.keeper(s, q)                         -- at the counter, before anything else. True when it was said
    local r = s.raid
    if not r then return false end
    return vh.talk{ped = q.ped, name = s.staff and s.staff.name or "Behind the counter", seconds = 30, text = words(s), options = {
      {id = "well", text = "The main thing is that you are well"}, {id = "face", text = "Did you see a face?"}}, on_answer = function(id) if s.raid == r then heard(s, id) end end} ~= nil
  end
  function A.tick()                               -- once a second
    if A.where() then return end
    for _, s in ipairs(shops) do
      local r = s.raid
      if r then
        if type(r) ~= "table" or S.day() - (tonumber(r.day) or 0) > 3 or S.day() < (tonumber(r.day) or 0) then s.raid = nil return save() end
        if not S.mayCall(1) then return end
        local _, d = E.nearest()
        if d and d < 25 and E.M.keeper() then return end      -- they stand in front of you: there
        S.called()
        vh.call{name = s.staff and s.staff.name or s.name, text = words(s), yes = "The main thing is that you are well", no = "Did you see a face?", seconds = 25, on_answer = function(a)
          if s.raid == r then heard(s, a == "no" and "face" or a == "yes" and "well" or nil) end
        end}
        return
      end
    end
  end
  return A
end
