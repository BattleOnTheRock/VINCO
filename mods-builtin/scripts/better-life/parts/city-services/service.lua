-- City services, vehicles with a crew for whoever asks: a tow truck, a mechanic, a delivery, a collector, a patrol car, an ambulance.
-- The vehicle and its people are those of crew.lua. Any mod may ask:
--   "service_ask" {id, from, kind, at, text, stay}      at: where the person should stand; text: what the marker and the log call it; stay: seconds, 300 at most
--   "service_state" {id, state, ped, text}        the answer, always at once: "none" (text: why) or "coming", then "near" (they get out), "here" (the
--                                                 person is at the place), "working" (in their posture), and in the end "gone".
--                                                 ped: tostring() of the person, from "near" on. Talk with them and give them no tasks
--   tow.lua: with car, ask or clear a tow truck really takes a car away, see there: more words come back ("asking", "waiting", "towing", "delivered")
--   "service_done" {id}                           they may go. Without it they go by themselves after a while (KINDS, stay)
--   "service_order" {id, n, to, pose, look, key, fast}      n: which of the crew; walk to a place, turn to look and take a posture of ours (none: just stand)
--   "service_at" {id, n, key, ok, ped}            the answer: they stand there, or could not get there
-- Three kinds are for a place that is closed off (part Crime scene): "cordon" (two officers), "forensics" and "press". Everybody gets out, they stay longer and have
-- slots of their own. A "cordon" takes over the officers who secured the same place, so the same two stay. park: metres before the place where the vehicle stops;
-- parked = {x, y, z, h}: it stands there already, where nobody looks.
-- One vehicle at a time, and beside it one patrol car and one ambulance. An ambulance that finds somebody badly hurt hands them on to the part
-- Hospital ("hospital_ask"), when that takes them.

return function(vh, H)
  local n, crews, cfg, S = H.n, H.crews, H.cfg, H.S
  local function log(...) H.log(string.format(...)) end
  local SOON = 1200                              -- ms after the person arrived: the posture
  local KINDS = {                                -- models: a list, the first that this game has is taken; stay: seconds at the place
    -- Not "towtruck": with a driver of ours it stood still in every run, the pickup from the same place drove 65 m in 10 s (2026-12-28).
    -- Which vehicle that is decides truck.lua.
    tow = {name = "Tow truck", cars = H.truck.cars(), dress = H.truck.dress, bare = H.truck.ended, people = {"s_m_x_aa_towtruckdriver_00", "s_m_x_aa_genmechanic_00"}, pose = "inspect", stay = 90, colour = "yellow"},
    mechanic = {name = "Mechanic", cars = {{"burrito"}, {"rumpo"}, {"speedo"}}, people = {"s_m_x_aa_genmechanic_00", "s_m_x_aa_towtruckdriver_00"}, pose = "hood", stay = 90, colour = "yellow"},
    delivery = {name = "Delivery", cars = {{"boxville"}, {"speedo"}, {"mule"}}, people = {"s_m_x_aa_deliverydrivercorporate_00", "s_m_x_aa_deliverydriverindependent_00", "s_m_x_aa_deliverydriverfood_00"},
      pose = "box_down", stay = 60, colour = "green"},
    collector = {name = "Debt collector", cars = {{"schafters"}, {"tailgater2"}, {"stanier"}}, people = {"a_m_m_aa_corporate_formal_mixed_high_00", "a_m_y_aa_genpop_casual_mixed_mid_00"},
      pose = "arms", stay = 90, colour = "orange"},
    patrol = {name = "Patrol car", cars = H.patrol.CARS, people = {H.patrol.COP}, pose = "notes", stay = 120, colour = "light_blue", siren = "quiet", urgent = true},
    ambulance = {name = "Ambulance", cars = {{"ambulance", 0x7F996E99}, {"ambulance2", 0xFA358EC9}}, people = {"s_m_x_aa_emt_00", "s_f_x_aa_emt_00", "s_m_x_aa_medicalstaff_00"},
      pose = "inspect", stay = 60, colour = "green", siren = "loud", urgent = true},
    cordon = {name = "Patrol car", cars = H.patrol.CARS, people = {H.patrol.COP}, pose = "police", stay = 900, most = 1200, colour = "light_blue", siren = "quiet", urgent = true, slot = "scene", count = 2},
    forensics = {name = "Forensics", cars = {{"speedo"}, {"rumpo"}, {"burrito"}}, people = {"s_m_x_aa_photographer_00", "s_m_x_aa_labresearcher_00"}, pose = "inspect", stay = 420, most = 900,
      colour = "light_blue", urgent = true, slot = "forensics", count = 2},
    press = {name = "Television van", cars = {{"rumpo"}, {"burrito"}, {"speedo"}}, people = {"s_m_x_aa_photographer_00", "a_f_m_aa_corporate_formal_mixed_high_00", "s_f_x_aa_officeworkermid_00"},
      pose = "notes", stay = 240, most = 600, colour = "white", slot = "press", count = 2},
  }
  local SLOTS = {"ordinary", "patrol", "ambulance", "scene", "forensics", "press"}      -- they come to the same place at the same time: each has a slot of its own
  local out = {}                                 -- slot -> the job that runs: {id, from, kind, at, unit, state}
  local function slotOf(kind) return kind.slot or kind == KINDS.patrol and "patrol" or kind == KINDS.ambulance and "ambulance" or "ordinary" end
  local timer
  local F = {KINDS = KINDS}

  local function tell(j, state, text)
    if j.told == state then return end
    j.told, j.state = state, state
    local p, crew = j.unit and j.unit.crew and j.unit.crew[1], nil
    if j.kind and j.kind.slot and p and state ~= "none" then crew = {} for i, q in ipairs(j.unit.crew) do crew[i] = tostring(q) end end
    vh.emit("service_state", {id = j.id, state = state, ped = p and state ~= "none" and state ~= "coming" and tostring(p) or nil, crew = crew, text = text, hook = j.car ~= nil or nil})
    if j.hear then j.hear(state, text, p) end
  end
  function F.whyNot(k, scene)                    -- why KINDS[k] cannot come now, or nil; scene: police or medics are there, and it belongs to them
    local kind, me = KINDS[k], crews.me()
    if not kind then return "nobody does that" end
    if not cfg.crews then return "it is switched off" end
    if not crews.can() then return "this needs a newer menu" end
    if not me or not crews.alive(me) then return "not now" end
    if H.mission() then return "a mission runs" end
    if (n("PLAYER::GET_PLAYER_WANTED_LEVEL", me) or 0) > 0 then return "the police are after you" end
    if out[slotOf(kind)] then return "another one is on its way" end
    if H.taken(k) then return "it is busy with something else" end
    if not kind.urgent and not kind.slot and not scene and S.room() < 2 then return "too many people are about" end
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
  local function said(j, i, o, ok)
    local p = j.unit.crew[i]
    if j.orders[i] == o then j.orders[i] = nil end
    vh.emit("service_at", {id = j.id, n = i, key = o.key, ok = ok, ped = p and tostring(p) or nil})
  end
  local function orders(j, u, now)               -- who of them was sent somewhere: there, turned round, in their posture
    for i, o in pairs(j.orders) do
      local p = u.crew[i]
      if not crews.alive(p) then said(j, i, o, false)
      elseif not o.there then
        local d = crews.flat(crews.pos(p), o.to)
        if d < 1.3 or now - o.since > o.most and d < 4 then
          o.there = now
          if o.look then n("TASK::TASK_TURN_PED_TO_FACE_COORD", p, o.look, 1000) end
        elseif now - o.since > o.most then said(j, i, o, false)
        elseif now - (o.asked or -9e9) > 5000 then
          o.asked = now
          n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, o.to, o.fast and 3.0 or 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
        end
      elseif now - o.there > SOON then
        if o.pose then S.pose(p, o.pose) end
        said(j, i, o, true)
      end
    end
  end
  local function spot(p) return type(p) == "table" and tonumber(p.x) and tonumber(p.y) and {x = p.x + 0.0, y = p.y + 0.0, z = (tonumber(p.z) or 0) + 0.0} or nil end
  function F.order(v)
    for _, j in pairs(out) do
      if j.id == v.id and not j.over and not j.own then
        local i = math.tointeger(tonumber(v.n) or 1) or 1
        local p = j.unit and j.unit.crew and j.unit.crew[i]
        local o = {key = v.key, to = spot(v.to), look = spot(v.look), pose = type(v.pose) == "string" and S.poses[v.pose] and v.pose or nil, fast = v.fast == true, since = vh.ticks()}
        if not j.posed or not crews.alive(p) then return vh.emit("service_at", {id = j.id, n = i, key = o.key, ok = false}) end
        o.to = o.to or crews.pos(p)
        o.most = 12000 + crews.flat(crews.pos(p), o.to) * 1300
        S.still(p)
        j.orders[i] = o
        return true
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
      if next(j.orders) then orders(j, u, now) end
      if now - j.here > j.stay * 1000 then log("%s: nobody sent them home, they go", j.kind.name); j.over = true end
      return j.over
    end
  end
  local function ended(j)
    return function(u, why, was)
      local slot = slotOf(j.kind)
      if j.kind.bare then j.kind.bare(u) end
      if out[slot] == j then out[slot] = nil end
      if j.over or j.here or j.told == "near" then tell(j, "gone", why)
      else tell(j, "none", why or "nobody is free") end
      j.over = true
      count()
    end
  end
  -- The officers who secured a place stay to close it off: the incident lets go of them, and they are the cordon's from now on.
  local function takeOver(v, at, hear)
    local o = out.patrol
    if not o or o.over or o.from ~= "City services" or not o.posed or not o.unit or o.unit.state ~= "working" or out.scene or crews.flat(crews.pos(o.unit.car), at) > 60 then return end
    local before = o.hear
    out.patrol, out.scene = nil, o
    o.id, o.from, o.kind, o.hear, o.at, o.look = v.id, tostring(v.from or "a mod"):sub(1, 40), KINDS.cordon, hear, at, at
    o.stay, o.here, o.told = math.min(KINDS.cordon.most, tonumber(v.stay) or KINDS.cordon.stay), vh.ticks(), nil
    if before then before("handed") end
    crews.join(o.unit)
    log("the officers who are there stay, for %s", o.from)
    tell(o, "here")
    tell(o, "working")
    return o
  end
  -- J: {id, from, kind = its name, at, text}; hear(state, text, person) is called as well, for City services itself.
  function F.send(v, hear)
    if type(v) ~= "table" or type(v.id) ~= "string" and type(v.id) ~= "number" then return end
    if H.tow and H.tow.takes(v) then return H.tow.ask(v, hear) end      -- a car that goes with them (tow.lua)
    local at = type(v.at) == "table" and tonumber(v.at.x) and tonumber(v.at.y) and {x = v.at.x + 0.0, y = v.at.y + 0.0, z = (tonumber(v.at.z) or 0) + 0.0} or nil
    local me = crews.me()
    at = at or me and crews.pos(me)
    local taken = v.kind == "cordon" and at and takeOver(v, at, hear)
    if taken then return taken end
    local j = {id = v.id, from = tostring(v.from or "a mod"):sub(1, 40), kind = KINDS[v.kind], at = at, look = at, hear = hear, orders = {}}
    j.stay = math.min(j.kind and j.kind.most or 300, tonumber(v.stay) or j.kind and j.kind.stay or 60)
    local no = F.whyNot(v.kind)
    if not no and crews.flat(crews.pos(me), at) > 200 then no = "that is too far away" end
    if not no and not crews.reaches(at) then no = "no road leads there" end
    if no then
      log("%s for %s: %s", tostring(v.kind), j.from, no)
      j.unit = nil
      return tell(j, "none", no)
    end
    local k = j.kind
    out[slotOf(k)] = j
    tell(j, "coming")
    j.unit = crews.send{name = k.name, cars = k.cars, dress = k.dress, people = k.people, count = 1, allOut = k.count == 2, near = k.urgent and 130 or 110, away = k.urgent and 250 or 220,
      park = math.max(8, math.min(45, tonumber(v.park) or 12)), reach = 2.6, parked = k.slot and spot(v.parked) and {x = v.parked.x + 0.0, y = v.parked.y + 0.0, z = v.parked.z + 0.0, h = tonumber(v.parked.h) or 0} or nil,
      speed = k.siren == "loud" and 21.0 or k.urgent and 18.0 or 15.0, colour = k.colour, siren = k.siren or "off", calm = not k.urgent, patience = k.urgent and 100 or 120, tries = k.urgent and 3 or 1,
      goal = function() return j.at end, place = function(i) return i == 1 and j.at or {x = j.at.x + 1.4, y = j.at.y + 1.0, z = j.at.z} end, work = work(j), ended = ended(j)}
    log("%s for %s", k.name, j.from)
    count()
    if out[slotOf(k)] ~= j then return end      -- it failed at once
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
    if H.tow then H.tow.cancel(id, why) end
    for _, j in pairs(out) do
      if j.id == id and not j.over and j.own then j.own(why or "sent home")
      elseif j.id == id and not j.over then
        j.over = true
        log("%s: %s", j.kind.name, why or "sent home")
        if j.unit and j.unit.crew and j.unit.crew[1] then S.still(j.unit.crew[1]) end
        if j.unit then crews.back(j.unit) end
      end
    end
  end
  vh.on("service_ask", function(_, v) F.send(v) end)
  vh.on("service_done", function(_, v) if type(v) == "table" then F.done(v.id) end end)
  vh.on("service_order", function(_, v) if type(v) == "table" then F.order(v) end end)

  function F.text(distText)
    for _, slot in ipairs(SLOTS) do
      local j = out[slot]
      if j then
        local u = j.unit
        local what = j.told == "coming" and "on its way" .. (u and u.far and ", " .. distText(u.far) or "") or j.told == "near" and "gets out" or j.over and "drives off" or "at work"
        return j.kind.name .. ": " .. what
      end
    end
    return "nobody is on the way"
  end
  local ORDER, nextTest = {"tow", "mechanic", "delivery", "collector", "patrol", "ambulance", "cordon", "forensics", "press"}, 0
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
  -- The tow service (tow.lua) drives its own truck in the same slot, and answers with the same words.
  F.tell, F.count = tell, count
  function F.take(j) out.ordinary = j count() end
  function F.give(j) if out.ordinary == j then out.ordinary = nil end count() end
  function F.helps(at)                           -- does an ambulance or a patrol car that somebody called work there, or come there?
    for _, slot in ipairs({"ambulance", "patrol", "scene"}) do
      local j = out[slot]
      if j and not j.over and j.at and crews.flat(j.at, at) < 45 then return true end
    end
    return false
  end
  function F.job(slot) return out[slot or "ordinary"] end
  function F.stop(why)
    for _, slot in ipairs(SLOTS) do
      local j = out[slot]
      if j and j.own then j.own(why or "called off") elseif j and j.unit then crews.over(j.unit, why or "called off") end
      out[slot] = nil
    end
    if timer then vh.cancel(timer); timer = nil end
    vh.emit("stage_people", {from = "city-services.crew", n = 0})
  end
  return F
end
