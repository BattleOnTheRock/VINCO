-- City traffic, an accident of others: a car ahead of you will not go on, and its driver may be hurt. What is wrong shows only when you get out and look:
--   shaken   nothing broken, but frightened: a few words are enough, an ambulance is too much
--   hurt     sits beside the car and needs a doctor
--   stuck    cannot get out. Whoever pulls them out makes it worse, unless the car burns
--   fuel     stuck, and it smells of fuel: switch the engine off, or it burns after a while
-- You may call for help (one scene for police, fire service and medics: "incident_open" of City services), help yourself, or drive on. Drive past,
-- and somebody else calls. On duty it comes over the radio at once, as an incident with your role. It uses a driver who is there already, and
-- puts out what it lit. Built and tested outside the game.

return function(vh, H)
  local n, S, cfg, KINDS, STEP = H.n, H.S, H.cfg, H.KINDS, H.STEP
  local function log(...) vh.log("city-traffic: accident of others: " .. string.format(...)) end
  local FAR, PAST, LONG = 45, 45000, 420000      -- metres the least; ms until somebody else calls; ms with help on its way
  local BURNS = 50000                            -- ms after you came near: the fuel
  local roles = {}                               -- role -> when it was last said ("duty_role")
  vh.on("duty_role", function(_, v) if type(v) == "table" and v.role then roles[v.role] = v.on ~= false and vh.ticks() or nil end end)
  local function onDuty() for _, at in pairs(roles) do if vh.ticks() - at < 10000 then return true end end return false end
  local no = 0

  local TEXT = {
    shaken = {"It went so fast ... I am all right. I think I am all right.", "My hands do not stop shaking."},
    hurt = {"My chest hurts when I breathe. Is that bad?", "I cannot stand up. Something is wrong with my leg."},
    stuck = {"I cannot get out. My leg is under the dashboard.", "The door does not move. Please, do something."},
  }
  local function pick(list) return list[H.random(#list)] end
  local function health(p, share) n("ENTITY::SET_ENTITY_HEALTH", p, math.floor((n("ENTITY::GET_ENTITY_MAX_HEALTH", p, false) or 200) * share), nil, false, false) end

  KINDS.wreck = function(me)
    local here, best, who, bestD = H.pos(me), nil, nil, nil
    for _, v in ipairs(vh.nearby_vehicles(120, 24)) do
      local driver = H.driverOf(v)
      local d = driver and H.dist(H.pos(v), here)
      if d and d > FAR and not H.isCop(driver) and not (vh.story_person and vh.story_person(driver)) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) and not S.taken(driver) and (not bestD or d < bestD) then best, who, bestD = v, driver, d end
    end
    if not best then return false end
    local roll, ev = H.random(100), H.ev()
    ev.how = roll <= 25 and "shaken" or roll <= 60 and "hurt" or roll <= 80 and "stuck" or "fuel"
    ev.car, ev.people, ev.line, ev.late = best, {who}, "An accident ahead: stop and look whether somebody is hurt", "Somebody else looks after the accident"
    H.hold(who)
    n("VEHICLE::BRING_VEHICLE_TO_HALT", best, 6.0, 4, false, false)
    S.engine(best, 0.3)
    S.body(best, 0.45)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", best, false, true, true)
    health(who, ev.how == "shaken" and 0.85 or ev.how == "hurt" and 0.3 or 0.35)
    ev.sealed = ev.how == "stuck" or ev.how == "fuel"
    if not ev.sealed then n("TASK::TASK_LEAVE_VEHICLE", who, best, 0, nil, 0, 0) end
    H.mark(best, "orange")
    ev.undo = function()
      if ev.fire then n("FIRE::STOP_FIRE_IN_RANGE", ev.fire, 6.0) ev.fire = nil end
      if ev.panel then vh.note_close(ev.panel) ev.panel = nil end
      if ev.id and not ev.solved then vh.emit("incident_over", {id = ev.id}) end
      if ev.cared or ev.solved and ev.said and ev.state ~= "refused" then ev.people = {}      -- the services have them: hands off
      else
        if ev.posed then S.still(who) end
        ev.people = {}
        if not ev.solved and H.alive(who) then health(who, 1.0) end      -- it ended without you (a mission, a load, the time): they are not left hurt
        H.letOut(who, best)
      end      -- nobody drives on with this car
    end
    log("%s, %.0f m away", ev.how, bestD)
    return true
  end

  -- Help is called, by you or by somebody else. The state of it comes back as "incident_state".
  local function open(ev, mine)
    if ev.id then return end
    no = no + 1
    ev.id, ev.asked, ev.mine = "city-traffic:w" .. no, vh.ticks(), mine
    ev.started, ev.limit = vh.ticks(), LONG // 1000
    local at = H.pos(ev.car)
    vh.emit("incident_open", {id = ev.id, from = "city-traffic", kind = "crash", at = {x = at.x, y = at.y, z = at.z}, hurt = ev.how ~= "shaken" and 1 or 0, trapped = ev.sealed and 1 or 0,
      fire = ev.fire ~= nil, danger = false, mine = mine, who = {tostring(ev.people[1])}, text = "An accident in " .. S.area(at)})
    log("help is called %s", mine and "by you" or "by somebody else")
  end
  local FIELD = {"police", "fire_crew", "medic"}
  vh.on("incident_state", function(_, v)
    local ev = H.ev()
    if type(v) ~= "table" or not ev or ev.kind ~= "wreck" or v.id ~= ev.id then return end
    ev.said, ev.state = vh.ticks(), v.state
    if v.trapped == 0 and ev.sealed and v.state ~= "refused" then ev.sealed = false end
    if v.fire == false and ev.fire and v.state ~= "refused" then ev.fire = nil end      -- somebody put it out
    if v.hurt == 0 then ev.cared = true end
    for _, k in ipairs(FIELD) do if v[k] == "you" then ev.yours = true end end
    ev.line = v.state ~= "refused" and type(v.text) == "string" and v.text or ev.line
  end)
  local function alone(ev)                       -- nobody of City services answers: a passer-by takes them to a doctor
    ev.solved = true
    H.finish(ev.mine and "A passer-by takes them to a doctor. You did what you could" or nil, ev.mine and 60 or nil, ev.mine and 3 or nil)
  end

  local function calm(ev)
    ev.solved = true
    health(ev.people[1], 1.0)
    local car, at = ev.car, S.pos(ev.car)
    H.finish("They thank you and wait for a tow truck", 60, 3)
    -- And one comes (tow.lua of City services), once the scene has let go of the car. Nobody there who tows: they wait on, as before.
    vh.after(2000, function() if S.there(car) and at then vh.emit("service_ask", {id = "city-traffic:tow" .. vh.ticks(), from = "City traffic", kind = "tow", car = tostring(car), to = "away", at = {x = at.x, y = at.y, z = at.z}}) end end)
  end
  local function pull(ev)
    local p = ev.people[1]
    n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0)
    ev.sealed, ev.pulled = false, true
    if ev.fire or ev.how == "fuel" then
      vh.notify("You get them out, away from the car. That was right")
      ev.right = true
      return
    end
    health(p, 0.15)
    vh.notify("They scream. You got them out, but the leg is worse now")
    ev.worse = true
  end
  local function engineOff(ev)
    ev.off = true
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", ev.car, false, true, true)
    vh.notify(ev.how == "fuel" and "The key is out. It still smells of fuel, but nothing sparks any more" or "The key is out. Better safe than sorry")
  end
  local function talk(ev, now)
    local p = ev.people[1]
    local options = {}
    local function put(id, text, danger) options[#options + 1] = {id = id, text = text, danger = danger} end
    if ev.how == "shaken" then put("sit", "Sit down for a moment and breathe") end
    if not ev.id then put("call", "I call for help") end
    if ev.sealed then
      put("pull", "I pull you out", true)
      if not ev.off then put("key", "Give me the key first") end
    end
    if ev.id then put("stay", "They are on their way. I stay with you") end
    put("go", "I have to go on")
    local text = pick(TEXT[ev.how] or TEXT.stuck) .. (ev.how == "fuel" and not ev.off and " It smells of fuel here ..." or "")
    ev.met = true
    ev.panel = vh.talk{ped = p, name = "Somebody in an accident", text = text, options = options, seconds = 25, on_answer = function(id)
      ev.panel, ev.nextTalk = nil, vh.ticks() + 9000
      if H.ev() ~= ev then return end
      if id == "sit" then return calm(ev)
      elseif id == "call" then open(ev, true)
      elseif id == "pull" then pull(ev)
      elseif id == "key" then engineOff(ev) ev.nextTalk = vh.ticks() + 1500
      elseif id == "stay" then ev.stayed = (ev.stayed or 0) + 1 ev.nextTalk = vh.ticks() + 30000 vh.notify("They hold on to your sleeve")
      elseif id == "go" then
        if ev.id then ev.nextTalk = vh.ticks() + 60000 return end
        ev.left = true
        if ev.how == "shaken" then ev.solved = true return H.finish("They nod. Somebody else stops already", nil, 0) end
        vh.notify("They look after you")
        ev.nextTalk = vh.ticks() + 60000
      end
    end}
    if not ev.panel then ev.nextTalk = now + 3000 end
  end

  STEP.wreck = function(me, here, now)
    local ev = H.ev()
    local p = ev.people[1]
    if ev.solved then return end
    if not H.there(ev.car) then ev.solved = true return H.finish("The accident is cleared away") end
    if not H.alive(p) then
      ev.solved = true
      return H.finish(ev.met and "They did not make it" or "Too late for the driver", nil, ev.left and -4 or ev.pulled and ev.worse and -2 or 0)
    end
    if ev.sealed and now >= (ev.held or 0) then      -- a halt holds for two seconds, then the car creeps on
      ev.held = now + 1000
      if (n("ENTITY::GET_ENTITY_SPEED", ev.car) or 0) > 0.3 then
        n("VEHICLE::BRING_VEHICLE_TO_HALT", ev.car, 5.0, 2, false, false)
        n("VEHICLE::SET_VEHICLE_ENGINE_ON", ev.car, false, true, true)
      end
    end
    local at = H.pos(ev.car)
    local d = H.dist(at, here)
    if d < 30 then ev.nearAt = ev.nearAt or now end
    if d < 12 and H.onFoot(me) then ev.looked = true end
    if not ev.posed and not ev.sealed and H.onFoot(p) and now - ev.started > 3000 then      -- they sit down beside it
      ev.posed = true
      S.pose(p, ev.how == "shaken" and "stressed" or "sit")
    end
    if ev.how == "fuel" and not ev.off and not ev.fire and not ev.burnt and ev.nearAt and now - ev.nearAt > BURNS then
      ev.burnt, ev.fire = true, {x = at.x, y = at.y, z = at.z}
      n("FIRE::START_SCRIPT_FIRE", ev.fire, 25.0, 0, 1.0, 0)
      vh.note{kind = "alarm", text = ev.sealed and "The car burns, and somebody is in it" or "The car burns. Keep away from it"}
      ev.nextTalk = 0
      log("the fuel burns, %s", ev.sealed and "somebody is in it" or "nobody is in it")
      if ev.id then vh.emit("incident_open", {id = ev.id .. "f", from = "city-traffic", kind = "fire", at = ev.fire, hurt = 1, trapped = ev.sealed and 1 or 0, fire = true, mine = ev.mine}) end
    end
    if not ev.id then
      if onDuty() then return open(ev, false) end                              -- over the radio
      local gone = ev.looked and d > 60 or not ev.looked and (now - ev.started > PAST or ev.nearAt and d > 90)
      if gone then
        local left = ev.looked and ev.how ~= "shaken"
        if left then S.deed("left_hurt", {points = -3, seen = "witness", at = at}) vh.notify("Behind you somebody else stops and calls for help") end
        if ev.how == "shaken" then ev.solved = true return H.finish(not left and "The accident ahead looks after itself" or nil) end
        open(ev, false)
        ev.line = "Somebody else has called for help"
      end
    elseif ev.state == "refused" or ev.said == nil and now - ev.asked > 1500 then return alone(ev)
    elseif ev.state == "over" or ev.state == "clear" and ev.cared then
      ev.solved = true
      if not ev.mine then return H.finish(ev.yours and "The accident is dealt with" or nil) end
      local deed = math.max(1, 4 + (ev.right and 2 or 0) + (ev.stayed and 1 or 0) - (ev.worse and 3 or 0))
      return H.finish(ev.worse and "They are in good hands. Pulling them out has made it worse" or ev.right and "They are in good hands, thanks to you" or "They are in good hands", ev.right and 120 or 80, deed)
    elseif not ev.mine and d > 150 then ev.solved = true return H.finish() end
    if H.onFoot(me) and not ev.panel and now >= (ev.nextTalk or 0) and H.dist(H.pos(p), here) < (ev.sealed and 4 or 3) and not ev.yours then talk(ev, now) end
  end
  return {open = open}
end
