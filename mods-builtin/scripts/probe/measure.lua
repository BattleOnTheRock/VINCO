-- Measurements for the parts that put people and things into the world: which postures run, how many people the picture bears,
-- what can be attached, which seats are taken, what the parts of town are called. Every answer is a line "measure: ..." in the
-- log. One measurement at a time; all of them clean up behind them, also when they are broken off.
return function(vh, S)
  local M = {rows = {}, busy = nil, results = {}, poses = {}, poseShot = nil}
  M.wait = vh.wait                                 -- the round (run.lua) puts its own here, which also looks whether it may go on
  local function n(name, ...) return vh.native(name, ...) end
  local function try(name, ...) local ok, v = pcall(n, name, ...); if ok then return v end end
  local function say(what, fmt, ...)
    local text = select("#", ...) > 0 and string.format(fmt, ...) or fmt
    M.results[what] = text
    vh.log("measure: " .. what .. ": " .. text)
  end
  local made = {}
  local function mine(e) if e then made[#made + 1] = e end return e end
  local function clean() for _, e in ipairs(made) do if S.there(e) then vh.delete(e) end end made = {} end
  local function around(i, of, r)                   -- a place on a half circle in front of the camera, so that the pictures show it
    local me = S.me()
    local p, turn = S.pos(me), n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
    local h = (turn and turn.z or n("ENTITY::GET_ENTITY_HEADING", me) or 0) + math.pi / 2 + (of > 1 and (i - 1) / (of - 1) - 0.5 or 0) * 1.2
    return {x = p.x + math.cos(h) * r, y = p.y + math.sin(h) * r, z = p.z}
  end
  local function person(names, at)
    local key = S.model(names)
    local t = vh.ticks()
    local ped = key and mine(vh.spawn_ped(key, {x = at.x, y = at.y, z = at.z + 0.3}, 0))
    if ped and ped ~= 0 then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, true); n("PED::SET_PED_KEEP_TASK", ped, true)
      return ped, vh.ticks() - t
    end
  end
  local PEOPLE = {"a_f_y_aa_nightlife_casual_mixed_mid_00", "a_m_x_aa_scubaboat_mixed_mixed_mid_00"}
  local function ordinary() return S.passer(80) or S.model(PEOPLE) end
  local frames = 0
  vh.on_frame(function() if M.busy then frames = frames + 1 end end)
  -- What the round uses too.
  M.tools = {n = n, try = try, mine = mine, clean = clean, around = around, person = person, ordinary = ordinary, dogs = {"crm_dog_retrieverlabrador_m_00", "crm_dog_shepherdgerman_m_00"}}
  local function rate(ms) local a, t = frames, vh.ticks(); M.wait(ms); return (frames - a) * 1000 / math.max(1, vh.ticks() - t) end

  local function row(id, label, help, fn) M.rows[#M.rows + 1] = {id = id, label = label, help = help, fn = fn} end
  function M.start(id, ...)                        -- what follows is handed to the measurement
    local more = {...}
    if M.busy then return vh.notify("Game probe: one measurement at a time") end
    if not S.me() then return end
    for _, r in ipairs(M.rows) do
      if r.id == id then
        M.busy = id
        vh.after(0, function()
          local ok, why = pcall(r.fn, table.unpack(more, 1, 2))
          if not ok then say(id, "broke off: %s", tostring(why)) end
          clean()
          M.busy = nil
          vh.notify("Game probe: " .. r.label .. ": done, see the log")
        end)
        return
      end
    end
  end

  -- M1: three people and a dog go through every posture of stage.lua. Each gets up to seven seconds: on 2026-12-24 many began only when
  -- the one before had ended, which looked like a refusal. Started without its second name: only what runs counts.
  row("poses", "Measure: postures", "Three people and a dog in front of you go through every posture the mods use. Two to three minutes.", function(only, most)
    local human, animal = {}, {}
    for name in pairs(S.poses) do
      if only and not only[name] then      -- the round asks for those that did not start before
      elseif name:find("^dog_") then animal[#animal + 1] = name elseif not name:find("^cat_") then human[#human + 1] = name end
    end
    table.sort(human); table.sort(animal)
    local ran, not_, cast, lost = {}, {}, {}, 0
    local DOGS = {"crm_dog_retrieverlabrador_m_00", "crm_dog_shepherdgerman_m_00"}
    local function there(i)                         -- somebody the game took away is made again
      local c = cast[i] or {}
      cast[i] = c
      if c.ped and S.alive(c.ped) then return c.ped end
      if c.ped then lost = lost + 1 end
      c.ped = i < 4 and person(ordinary(), around(i, 3, 5)) or i == 4 and person(DOGS, around(2, 3, 3.2)) or nil
      return c.ped
    end
    for i = 1, 4 do there(i); M.wait(400) end
    local at, dogAt = 0, 0
    while at < #human or dogAt < #animal do
      local now, names = {}, {}
      for i = 1, 4 do
        local name
        if i < 4 then at = at + 1; name = human[at] else dogAt = dogAt + 1; name = animal[dogAt] end
        local ped = name and there(i)
        if ped then
          n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", ped, true, false)
          now[#now + 1] = {ped, name}
        elseif name then not_[#not_ + 1] = name .. " (nobody there)" end
      end
      M.wait(150)
      local from, open = vh.ticks(), #now
      for _, x in ipairs(now) do n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", x[1], vh.joaat(S.poses[x[2]][1]), 0, true, 0, -1.0, false) end
      while open > 0 and vh.ticks() - from < (most or 7000) do
        M.wait(200)
        for _, x in ipairs(now) do if not x[3] and S.alive(x[1]) and S.runs(x[1], x[2]) then x[3] = vh.ticks() - from; open = open - 1 end end
      end
      M.wait(700)                                  -- into the picture
      for _, x in ipairs(now) do
        M.poses[x[2]] = x[3] ~= nil
        names[#names + 1] = x[2]
        local list = x[3] and ran or not_
        list[#list + 1] = x[3] and string.format("%s %.1f s%s", x[2], x[3] / 1000, S.alive(x[1]) and S.runs(x[1], x[2]) and "" or " (ended)") or x[2] .. (S.alive(x[1]) and "" or " (gone)")
      end
      if M.poseShot then M.poseShot(table.concat(names, " ")) end
    end
    say("poses", "%d run, %d do not, %d times somebody was gone. Run: %s", #ran, #not_, lost, table.concat(ran, ", "))
    M.ran = {#ran, #ran + #not_, table.concat(ran, ", ")}
    say("poses that do not run", #not_ > 0 and table.concat(not_, ", ") or "none")
  end)

  row("crowd", "Measure: how many people", "One, three, six and twelve people in front of you, with the picture rate and the pause of each.", function(sizes)
    local out, base, last = {}, rate(2000), 0
    local have = 0
    for _, want in ipairs(sizes or {1, 3, 6, 12}) do
      local longest, sum = 0, 0
      local first = have + 1
      for i = first, want do
        local _, ms = person(ordinary(), around((i - 1) % 12 + 1, 12, 6 + (i - 1) // 12 * 2))
        if ms then have = have + 1; longest, sum = math.max(longest, ms), sum + ms end
        M.wait(300)
      end
      last = rate(2000)
      out[#out + 1] = string.format("%d people %.1f fps (pause up to %d ms, %d ms in all)", have, last, longest, sum)
    end
    say("crowd", "without %.1f fps; %s", base, table.concat(out, "; "))
    M.crowd = {base = base, last = last, have = have}
  end)

  row("things", "Measure: things that stand", "Six things in front of you: how long it takes and whether they stay where they were put.", function()
    local names = {"prop_am_camping_tent_s_01a", "prop_am_camping_packed_tent_01a", "prop_am_chair_arm_01a", "prop_am_ammo_crate_01a", "prop_am_bread_crate_01a", "prop_am_champagne_bleuterd_cooler_01a"}
    local put, t = {}, vh.ticks()
    for i, name in ipairs(names) do
      local key, at = S.model(name), around(i, #names, 7)
      local e = key and mine(vh.spawn_object(key, at))
      put[#put + 1] = {name = name, e = e, at = e and e ~= 0 and S.pos(e)}
      M.wait(150)
    end
    t = vh.ticks() - t
    M.wait(3000)
    local out = {}
    for _, p in ipairs(put) do
      local there = p.at and S.there(p.e)
      local now = there and S.pos(p.e)
      out[#out + 1] = p.name .. (not p.at and " not made" or not there and " gone" or string.format(" moved %.2f m, height %+.2f m to you", S.far(p.at, now), now.z - S.pos(S.me()).z))
    end
    say("things", "%d ms for %d: %s", t, #names, table.concat(out, "; "))
    if M.poseShot then M.poseShot("things") end
  end)

  row("attach", "Measure: something in the hand", "A box is attached to somebody and to a dog: does it hold?", function()
    local out = {}
    for _, who in ipairs({{"person", ordinary()}, {"dog", "crm_dog_retrieverlabrador_m_00"}}) do
      local at = around(1, 1, 4)
      local ped = person(who[2], at)
      local key = S.model("prop_am_bread_crate_01a")
      local box = key and mine(vh.spawn_object(key, {x = at.x, y = at.y, z = at.z + 1}))
      if ped and box then
        try("ENTITY::ATTACH_ENTITY_TO_ENTITY", box, ped, 0, {x = 0, y = 0.4, z = 0.2}, {x = 0, y = 0, z = 0}, false, false, false, false, 2)
        M.wait(1200)
        local held = try("ENTITY::IS_ENTITY_ATTACHED", box)
        out[#out + 1] = string.format("%s: attached %s, %.2f m away", who[1], tostring(held), S.far(S.pos(box), S.pos(ped)))
        if M.poseShot then M.poseShot("attached to a " .. who[1]) end
      else out[#out + 1] = who[1] .. ": not made" end
      clean()
    end
    say("attach", table.concat(out, "; "))
  end)

  row("seats", "Measure: passengers", "A person is put beside the driver's seat of a helicopter and of two boats.", function()
    local out = {}
    for _, name in ipairs({"Maverick (maverick)", "Como (dinghy)", "Pontoon (pontoon)"}) do
      local key, at = S.model(name), around(1, 1, 12)
      local t = vh.ticks()
      local car = key and mine(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 1}, 0))
      t = vh.ticks() - t
      if car and car ~= 0 then
        M.wait(800)
        local ped = person(ordinary(), around(2, 3, 6))
        if ped then
          n("PED::SET_PED_INTO_VEHICLE", ped, car, 0)
          M.wait(1500)
          local sits = try("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, 0)
          out[#out + 1] = string.format("%s: made in %d ms, passenger sits %s, plate type %s", name, t, tostring(sits == ped), tostring(try("VEHICLE::GET_VEHICLE_PLATE_TYPE", car)))
          if M.poseShot then M.poseShot("passenger " .. name) end
        else out[#out + 1] = name .. ": nobody made" end
      else out[#out + 1] = name .. ": not made" end
      clean()
      M.wait(400)
    end
    say("seats", table.concat(out, "; "))
  end)

  row("areas", "Measure: names of the town", "Asks 900 places around you, up to 9 km away, for the name of the part of town.", function()
    local p, seen, list, regions = S.pos(S.me()), {}, {}, {}
    for i = -15, 14 do
      for k = -15, 14 do
        local _, _, area, region = vh.street({x = p.x + i * 600, y = p.y + k * 600, z = p.z})
        if area and not seen[area] then seen[area] = true; list[#list + 1] = area end
        if region then regions[region] = true end
      end
      M.wait(0)
    end
    table.sort(list)
    local r = {}
    for name in pairs(regions) do r[#r + 1] = name end
    table.sort(r)
    say("areas", "%d parts of town in %d regions (%s)", #list, #r, table.concat(r, ", "))
    for i = 1, #list, 40 do vh.log("measure: areas, names: " .. table.concat(list, " | ", i, math.min(i + 39, #list))) end
  end)

  row("animals", "Measure: animals around you", "Which animals a mod sees within 120 m.", function()
    local seen, list, people = {}, {}, 0
    for _, p in ipairs(vh.nearby_people(120, 48)) do
      if n("PED::IS_PED_HUMAN", p) then people = people + 1
      else
        local name = vh.model_name(vh.model_key(p) or 0) or "not known"
        if not seen[name] then list[#list + 1] = name end
        seen[name] = (seen[name] or 0) + 1
      end
    end
    for i, name in ipairs(list) do list[i] = name .. " " .. seen[name] end
    say("animals", "%s; %d people", #list > 0 and table.concat(list, ", ") or "none", people)
  end)

  -- M14 runs by itself: what the mods pay, and what that is in an hour of play.
  local since, sums, total = vh.ticks(), {}, 0
  vh.on("income", function(_, v)
    if type(v) ~= "table" or not tonumber(v.sum) then return end
    local from = tostring(v.from)
    sums[from] = (sums[from] or 0) + v.sum
    total = total + v.sum
    local hours = math.max(1 / 60, (vh.ticks() - since) / 3600000)
    vh.log(string.format("measure: income %s %s $%d (%s); since the start $%d, that is $%d an hour", from, tostring(v.what), v.sum, tostring(v.kind), total, math.floor(total / hours)))
  end)
  function M.earned()
    local list = {}
    for from, sum in pairs(sums) do list[#list + 1] = {from, sum} end
    table.sort(list, function(a, b) return a[2] > b[2] end)
    for i, x in ipairs(list) do list[i] = x[1] .. " $" .. x[2] end
    return #list > 0 and table.concat(list, ", ") or "nothing yet"
  end
  function M.row(id) for _, r in ipairs(M.rows) do if r.id == id then return r.fn end end end
  vh.on_stop(clean)
  return M
end
