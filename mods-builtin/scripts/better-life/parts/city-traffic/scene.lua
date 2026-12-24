-- City traffic, the scene of an accident: what you can say to the other driver, and an ambulance and a patrol car that really come.
-- The vehicles are those of City services (events "service_ask", "service_state", "service_done"). Nobody answers within a second and a
-- quarter: the part Hospital is asked for the hurt one ("hospital_ask"), and without that a passer-by looks after it, as before.
--   talk     pay on the spot; report it to the insurance; argue; ask a witness. Each of them ends the accident in its own way
--   hurt     after a hard crash the other driver is hurt: call an ambulance, or leave them, which counts as driving off

return function(vh, H)
  local n, S, cfg = H.n, H.S, H.cfg
  local function log(...) vh.log("city-traffic: " .. string.format(...)) end
  local F = {}
  local calls, last = {}, 0                      -- id -> {kind, state, at, hear}

  -- ---------------------------------------------------------------- vehicles that come
  -- KIND "ambulance" or "patrol"; hear(state): "coming", "here", "working", "gone", or "none" when there is nobody.
  local function call(kind, at, hear)
    last = last + 1
    local id = H.ID .. ":" .. last
    local c = {id = id, kind = kind, hear = hear, at = vh.ticks()}
    calls[id] = c
    vh.emit("service_ask", {id = id, from = "City traffic", kind = kind, at = {x = at.x, y = at.y, z = at.z}})
    vh.after(1250, function() if calls[id] and not c.state then calls[id] = nil; hear("none", "nobody answers") end end)
    return c
  end
  local function hangUp(c) if c and calls[c.id] then calls[c.id] = nil; vh.emit("service_done", {id = c.id}) end end
  vh.on("service_state", function(_, v)
    local c = type(v) == "table" and calls[v.id]
    if not c or type(v.state) ~= "string" then return end
    c.state, c.ped = v.state, v.ped
    if v.state == "none" or v.state == "gone" then calls[v.id] = nil end
    c.hear(v.state, v.text)
  end)
  local asks = {}                                -- id -> {hear, ped}
  local function hospital(ped, at, hear)
    last = last + 1
    local id = H.ID .. ":h" .. last
    asks[id] = {hear = hear}
    local h, most = n("ENTITY::GET_ENTITY_HEALTH", ped) or 0, math.max(1, n("ENTITY::GET_ENTITY_MAX_HEALTH", ped, false) or 1)
    vh.emit("hospital_ask", {id = id, from = H.ID, who = "person", ped = tostring(ped), hurt = math.floor(math.max(10, 100 - h / most * 100)), at = {x = at.x, y = at.y, z = at.z}})
    vh.after(1250, function() local a = asks[id]; if a and not a.state then asks[id] = nil; hear("none") end end)
    return id
  end
  vh.on("hospital_state", function(_, v)
    local a = type(v) == "table" and asks[v.id]
    if not a or type(v.state) ~= "string" then return end
    a.state = v.state
    if v.state == "none" or v.state == "arrived" or v.state == "treated" or v.state == "over" then asks[v.id] = nil end
    a.hear(v.state)
  end)

  -- Somebody is looked after: over("ambulance"), over("hospital"), over("passer-by") or over("left"). RESCUE: {ped, at, text}, its text for the page.
  local rescue
  local function endRescue(how)
    local r = rescue
    rescue = nil
    if not r then return end
    if r.call then hangUp(r.call) end
    vh.task_line("rescue")
    log("the hurt one: %s after %.0f s", how, (vh.ticks() - r.since) / 1000)
    r.over(how)
  end
  function F.rescue(ped, over, say)              -- say: a notice when somebody is on the way
    if rescue then return over("passer-by") end
    local at = H.pos(ped)
    local r
    local function coming(state) if say and state == "coming" then vh.notify(say); say = nil end end
    r = {ped = ped, at = at, over = over, since = vh.ticks(), text = "The ambulance is on its way"}
    rescue = r
    local function byHospital()
      r.call = nil
      hospital(ped, at, function(state)
        if rescue ~= r then return end
        if state == "none" then return endRescue("passer-by") end
        coming(state)
        r.text = state == "coming" and "The hospital sends an ambulance" or "They are taken to the hospital"
        if state == "driving" or state == "arrived" or state == "treated" or state == "over" then endRescue("hospital") end
      end)
    end
    r.call = call("ambulance", at, function(state)
      if rescue ~= r then return end
      if state == "none" then return byHospital() end
      coming(state)
      if state == "near" or state == "here" then r.text = "The paramedics are here"
      elseif state == "working" then
        r.text = "The paramedics look after them"
        vh.after(12000, function() if rescue == r then endRescue("ambulance") end end)
      elseif state == "gone" then r.call = nil; endRescue("ambulance") end
    end)
  end
  -- A patrol car writes it down: over(true) when an officer was here, over(false) when none came.
  local patrol
  function F.patrol(at, over)
    local r = {over = over}
    patrol = r
    r.call = call("patrol", at, function(state)
      if patrol ~= r then return end
      if state == "working" then
        r.text = "The officer writes it down"
        vh.after(6000, function() if patrol == r then patrol = nil; hangUp(r.call); vh.task_line("rescue"); over(true) end end)
      elseif state == "none" or state == "gone" then patrol = nil; vh.task_line("rescue"); over(false)
      else r.text = state == "coming" and "A patrol car is on its way" or "An officer comes to you" end
    end)
  end
  function F.busy() return rescue ~= nil or patrol ~= nil end
  function F.text() return rescue and rescue.text or patrol and patrol.text or nil end
  vh.every(1000, function()
    local text = F.text()
    if not text then return end
    vh.task_line("rescue", {left = text, mid = "Stay here"})
    local me = H.me()
    if rescue and (not me or H.dist(H.pos(me), rescue.at) > 120) then return endRescue("left") end
    if rescue and vh.ticks() - rescue.since > 240000 then return endRescue("passer-by") end
  end)

  -- ---------------------------------------------------------------- what you say to the other driver
  -- C: the accident of main.lua. True when a question stands on the screen.
  local function witness(c)                      -- somebody on foot who was near
    for _, q in ipairs(H.candidates(0, 35)) do if q ~= c.ped and not (vh.has("story_person") and vh.story_person(q)) then return q end end
  end
  local function argue(c)
    local luck = H.random(100) + (H.reputation() - 50) // 3
    log("accident: you argue, luck %d", luck)
    if luck > 60 then
      if c.mine then c.cost = math.max(10, c.cost // 20 * 10); vh.notify("The driver takes half of the blame"); return H.settle(c) end
      c.cost = c.cost + c.cost // 2
      vh.notify("The driver gives in and pays more")
      return H.settle(c)
    end
    if luck > 25 or not cfg.rage then
      vh.notify("The driver does not give in and calls the police")
      c.scene = true
      return F.patrol(H.pos(c.ped), function(came)
        if H.crash() ~= c then return end
        c.scene = nil
        if not came then return H.settle(c) end
        if c.mine then F.offence("accident", 1, S.cost(80), c.at) c.cost = c.cost + (H.runs("police-supremacy") and 0 or S.cost(80)) end
        vh.notify(c.mine and "The officer: it was your fault" or "The officer: it was the other driver's fault")
        H.settle(c)
      end)
    end
    local driver, theirs = c.ped, c.car
    H.endCrash("The driver has heard enough of you", -1, "accident_quarrel")
    H.angry(theirs, driver)
  end
  local function askWitness(c, w)
    c.scene = true
    H.hold(w)
    n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", w, H.me(), 6000, 0.0, 0.0, 0.0)
    vh.after(2500, function()
      H.release(w)
      if H.crash() ~= c then return end
      c.scene = nil
      local saw = H.random(100)
      if saw > 70 then vh.notify("The witness was looking at the phone") return H.settle(c) end
      if c.mine then
        vh.notify("The witness: you drove into the car")
        return H.settle(c)
      end
      c.cost = c.cost + c.cost // 4
      vh.notify("The witness saw it: the other driver drove into you")
      H.settle(c)
    end)
  end
  local function insurance(c)
    if c.mine then
      local own = math.min(50, c.cost)
      vh.emit("bill", {from = "Your insurance", what = "your share of an accident", amount = own, kind = "damage"})
      H.moods().paid = H.moods().paid + 1
      return H.endCrash("Reported: your insurance pays, your share of $" .. own .. " comes as a bill", 1, "accident_reported")
    end
    c.cost = c.cost + 40                         -- the paperwork is worth something: more than cash in the hand
    H.settle(c, true)
  end
  function F.talk(c)
    if not cfg.talk or not vh.has("talk") or c.panel then return false end
    local w = witness(c)
    local covered = H.covered()
    local options = {{id = "pay", text = c.mine and "I pay for it now" or "Pay me and we are done", right = "$" .. (c.mine and covered and math.min(50, c.cost) or c.cost)},
      {id = "insurance", text = "Report it to the insurance", why = not covered and "You have no car insurance" or nil},
      {id = "argue", text = c.mine and "That was your fault" or "That is not enough", danger = true},
      {id = "witness", text = "Ask somebody who saw it", why = not w and "Nobody is near" or nil}}
    c.panel = vh.talk{ped = c.ped, name = "The other driver", text = c.mine and "Look at my car! Who pays for that?" or "I did not see you. What do we do now?", options = options, seconds = 30,
      on_answer = function(id)
        c.panel = nil
        if H.crash() ~= c then return end
        c.at = vh.ticks()
        if id == "insurance" then insurance(c) elseif id == "argue" then argue(c) elseif id == "witness" and w then askWitness(c, w) else H.settle(c) end
      end}
    return c.panel ~= nil
  end
  -- After a hard crash the other driver is hurt: the first question is whether you help.
  function F.hurt(c)
    if c.panel then return true end
    local function no() c.left = true vh.notify("The driver holds their head. Call an ambulance, or drive off") end
    c.panel = vh.talk{ped = c.ped, name = "The other driver", text = "My head ... I think I need a doctor.", seconds = 30, options = {{id = "help", text = "Call an ambulance"}, {id = "no", text = "It is not that bad"}},
      on_answer = function(id)
        c.panel = nil
        if H.crash() ~= c then return end
        if id ~= "help" then return no() end
        c.scene, c.hurt = true, false
        F.rescue(c.ped, function(how)
          if H.crash() ~= c then return end
          c.scene = nil
          if how == "left" then return end         -- the ordinary way out: you drove off
          c.helped = how
          vh.notify(how == "passer-by" and "A passer-by takes the driver to a doctor" or how == "hospital" and "The driver is on the way to the hospital" or "The driver is looked after")
          H.settle(c)
        end)
        local s = H.pos(c.ped)
        if not patrol then vh.after(1500, function() if H.crash() == c and c.scene then F.patrol(s, function(came) if came then vh.notify("The officer has written it down") end end) end end) end
      end}
    if not c.panel then no() end
    return true
  end
  -- The police hear of it once: Police Supremacy as an offence, else nobody (the sums are booked by whoever calls this).
  function F.offence(what, grade, fine, at, area)
    last = last + 1
    vh.emit("offence", {id = H.ID .. ":" .. S.minute() .. ":" .. last, from = H.ID, what = what, grade = grade, seen = "officer", evidence = 60, fine = fine, area = area or S.area(), day = S.day()})
  end
  function F.stop()
    if rescue then hangUp(rescue.call); rescue = nil end
    if patrol then hangUp(patrol.call); patrol = nil end
    calls, asks = {}, {}
    vh.task_line("rescue")
  end
  return F
end
