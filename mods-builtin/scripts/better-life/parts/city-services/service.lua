-- City services, vehicles with a crew for whoever asks: a tow truck, a mechanic, a delivery, a collector, a patrol car, an ambulance.
-- The vehicle and its people are those of crew.lua. Any mod may ask:
--   "service_ask" {id, from, kind, at, text}      at: where the person should stand; text: what the marker and the log call it
--   "service_state" {id, state, ped, text}        the answer, always at once: "none" (text: why) or "coming", then "near" (they get out), "here" (the
--                                                 person is at the place), "working" (in their posture), and in the end "gone".
--                                                 ped: tostring() of the person, from "near" on. Talk with them and give them no tasks
--   "service_done" {id}                           they may go. Without it they go by themselves after a while (KINDS, stay)
-- One vehicle at a time, and beside it one patrol car or ambulance. An ambulance that finds somebody badly hurt hands them on to the part
-- Hospital ("hospital_ask"), when that takes them.

return function(vh, H)
  local n, crews, cfg, S = H.n, H.crews, H.cfg, H.S
  local function log(...) H.log(string.format(...)) end
  local SOON = 1200                              -- ms after the person arrived: the posture
  local KINDS = {                                -- models: a list, the first that this game has is taken; stay: seconds at the place
    tow = {name = "Tow truck", cars = {{"towtruck"}}, people = {"s_m_x_aa_towtruckdriver_00", "s_m_x_aa_genmechanic_00"}, pose = "inspect", stay = 90, colour = "yellow"},
    mechanic = {name = "Mechanic", cars = {{"burrito"}, {"rumpo"}, {"speedo"}}, people = {"s_m_x_aa_genmechanic_00", "s_m_x_aa_towtruckdriver_00"}, pose = "hood", stay = 90, colour = "yellow"},
    delivery = {name = "Delivery", cars = {{"boxville"}, {"speedo"}, {"mule"}}, people = {"s_m_x_aa_deliverydrivercorporate_00", "s_m_x_aa_deliverydriverindependent_00", "s_m_x_aa_deliverydriverfood_00"},
      pose = "box_down", stay = 60, colour = "green"},
    collector = {name = "Debt collector", cars = {{"schafters"}, {"tailgater2"}, {"stanier"}}, people = {"a_m_y_aa_streetwear_casual_mixed_mid_00", "a_m_y_aa_genpop_casual_mixed_mid_00"},
      pose = "arms", stay = 90, colour = "orange"},
    patrol = {name = "Patrol car", cars = H.patrol.CARS, people = {H.patrol.COP}, pose = "notes", stay = 120, colour = "light_blue", siren = "quiet", urgent = true},
    ambulance = {name = "Ambulance", cars = {{"ambulance", 0x7F996E99}, {"ambulance2", 0xFA358EC9}}, people = {"s_m_x_aa_emt_00", "s_f_x_aa_emt_00", "s_m_x_aa_medicalstaff_00"},
      pose = "inspect", stay = 60, colour = "green", siren = "loud", urgent = true},
  }
  local out = {}                                 -- "ordinary", "urgent" -> the job that runs: {id, from, kind, at, unit, state}
  local timer
  local F = {KINDS = KINDS}

  local function tell(j, state, text)
    if j.told == state then return end
    j.told, j.state = state, state
    local p = j.unit and j.unit.crew and j.unit.crew[1]
    vh.emit("service_state", {id = j.id, state = state, ped = p and state ~= "none" and state ~= "coming" and tostring(p) or nil, text = text})
    if j.hear then j.hear(state, text, p) end
  end
  function F.whyNot(k)                           -- why KINDS[k] cannot come now, or nil
    local kind, me = KINDS[k], crews.me()
    if not kind then return "nobody does that" end
    if not cfg.crews then return "it is switched off" end
    if not crews.can() then return "this needs a newer menu" end
    if not me or not crews.alive(me) then return "not now" end
    if H.mission() then return "a mission runs" end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return "the police are after you" end
    if out[kind.urgent and "urgent" or "ordinary"] then return "another one is on its way" end
    if H.taken(k) then return "it is busy with something else" end
    if not kind.urgent and S.room() < 2 then return "too many people are about" end
  end
  local function count()                         -- the other mods count our people as theirs
    local c = 0
    for _, j in pairs(out) do if not j.over then c = c + 2 end end
    vh.emit("stage_people", {from = "city-services.crew", n = c})
    if c == 0 and timer then vh.cancel(timer); timer = nil end
  end
  local function patient(at)                     -- somebody badly hurt lies where the ambulance was called to
    for _, p in ipairs(vh.nearby_people(60, 24)) do
      if crews.flat(crews.pos(p), at) < 5 and not (vh.has("story_person") and vh.story_person(p)) then
        local h, most = n("ENTITY::GET_ENTITY_HEALTH", p) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 1)
        if h > 0 and h / most < 0.5 then return p, math.floor(100 - h / most * 100) end
      end
    end
  end
  local function work(j)
    return function(u, now)
      if j.over then return true end
      if not j.here then
        j.here = now
        tell(j, "here")
        local me = crews.me()
        if me and crews.flat(crews.pos(me), j.at) < 12 and j.kind.pose ~= "hood" and j.kind.pose ~= "inspect" then crews.face(u, 1, me)
        else n("TASK::TASK_TURN_PED_TO_FACE_COORD", u.crew[1], {x = j.look.x, y = j.look.y, z = j.look.z}, 1000) end
        return
      end
      if not j.posed and now - j.here > SOON then
        j.posed = true
        if crews.alive(u.crew[1]) then S.pose(u.crew[1], j.kind.pose, function(name, ok) log("%s: posture %s %s", j.kind.name, tostring(name), ok and "runs" or "did not start") end) end
        tell(j, "working")
        return
      end
      if j.kind == KINDS.ambulance and j.posed and not j.asked and now - j.here > 6000 then
        j.asked = true
        local p, hurt = patient(j.at)
        if p then H.hospital({who = "person", ped = tostring(p), hurt = hurt, at = j.at}, function(taken) if taken then j.over = true end end) end
      end
      if now - j.here > j.kind.stay * 1000 then log("%s: nobody sent them home, they go", j.kind.name); j.over = true end
      return j.over
    end
  end
  local function ended(j)
    return function(u, why, was)
      local slot = j.kind.urgent and "urgent" or "ordinary"
      if out[slot] == j then out[slot] = nil end
      if j.over or j.here or j.told == "near" then tell(j, "gone", why)
      else tell(j, "none", why or "nobody is free") end
      j.over = true
      count()
    end
  end
  -- J: {id, from, kind = its name, at, text}; hear(state, text, person) is called as well, for City services itself.
  function F.send(v, hear)
    if type(v) ~= "table" or type(v.id) ~= "string" and type(v.id) ~= "number" then return end
    local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and {x = v.at.x + 0.0, y = v.at.y + 0.0, z = (tonumber(v.at.z) or 0) + 0.0} or nil
    local me = crews.me()
    at = at or me and crews.pos(me)
    local j = {id = v.id, from = tostring(v.from or "a mod"):sub(1, 40), kind = KINDS[v.kind], at = at, look = at, hear = hear}
    local no = F.whyNot(v.kind)
    if not no and crews.flat(crews.pos(me), at) > 200 then no = "that is too far away" end
    if not no and not crews.road(at, 90) then no = "no road leads there" end
    if no then
      log("%s for %s: %s", tostring(v.kind), j.from, no)
      j.unit = nil
      return tell(j, "none", no)
    end
    local k = j.kind
    out[k.urgent and "urgent" or "ordinary"] = j
    tell(j, "coming")
    j.unit = crews.send{name = k.name, cars = k.cars, people = k.people, count = 1, near = k.urgent and 130 or 110, away = k.urgent and 250 or 220, park = 12, reach = 2.6,
      speed = k.siren == "loud" and 21.0 or k.urgent and 18.0 or 15.0, colour = k.colour, siren = k.siren or "off", calm = not k.urgent, patience = k.urgent and 100 or 120, tries = k.urgent and 3 or 1,
      goal = function() return j.at end, place = function() return j.at end, work = work(j), ended = ended(j)}
    log("%s for %s", k.name, j.from)
    count()
    if out[k.urgent and "urgent" or "ordinary"] ~= j then return end      -- it failed at once
    timer = timer or vh.every(400, function()
      for _, o in pairs(out) do
        local u = o.unit
        if u and not o.over then
          local bad = H.mission() and "a mission runs" or (n("PLAYER::GET_PLAYER_WANTED_LEVEL", crews.me() or 0) or 0) > 0 and not o.kind.urgent and "the police are after you"
          if bad then F.done(o.id, bad)
          elseif u.state == "out" or u.state == "walking" then if o.told == "coming" then tell(o, "near") end end
        end
      end
      local now = vh.ticks()
      if now - (F.counted or -9e9) > 5000 then F.counted = now; count() end
    end)
    return j
  end
  function F.done(id, why)
    for _, j in pairs(out) do
      if j.id == id and not j.over then
        j.over = true
        log("%s: %s", j.kind.name, why or "sent home")
        if j.unit and j.unit.crew and j.unit.crew[1] then S.still(j.unit.crew[1]) end
        if j.unit then crews.back(j.unit) end
      end
    end
  end
  vh.on("service_ask", function(_, v) F.send(v) end)
  vh.on("service_done", function(_, v) if type(v) == "table" then F.done(v.id) end end)

  function F.text(distText)
    for _, slot in ipairs({"ordinary", "urgent"}) do
      local j = out[slot]
      if j then
        local u = j.unit
        local what = j.told == "coming" and "on its way" .. (u and u.far and ", " .. distText(u.far) or "") or j.told == "near" and "gets out" or j.over and "drives off" or "at work"
        return j.kind.name .. ": " .. what
      end
    end
    return "nobody is on the way"
  end
  local ORDER, nextTest = {"tow", "mechanic", "delivery", "collector", "patrol", "ambulance"}, 0
  function F.test()
    local k = ORDER[nextTest % #ORDER + 1]
    local no = F.whyNot(k)
    if no then return H.say(KINDS[k].name .. ": " .. no) end
    nextTest = nextTest + 1
    H.say(KINDS[k].name .. " is on its way")
    F.send({id = "test", from = "the test", kind = k}, function(state, text)
      if state == "working" then vh.after(15000, function() F.done("test") end) elseif state == "none" then H.say(KINDS[k].name .. ": " .. tostring(text)) end
    end)
  end
  function F.job(slot) return out[slot or "ordinary"] end
  function F.stop(why)
    for _, slot in ipairs({"ordinary", "urgent"}) do
      local j = out[slot]
      if j and j.unit then crews.over(j.unit, why or "called off") end
      out[slot] = nil
    end
    if timer then vh.cancel(timer); timer = nil end
    vh.emit("stage_people", {from = "city-services.crew", n = 0})
  end
  return F
end
