-- City jobs, the shift of a firefighter around the calls, and the scenes that are shared with police and medics.
--   the alarm  a call that comes in while you are at a station: how long until you are out counts a little
--   the engine at a station it is filled again, extinguishers and foam as well
--   duty_role  every three seconds while you are on duty, so City services leaves the fires to you ("incident_*", docs/lua-api.md)
--   the city   a scene of the city that needs the fire service is offered to you as a call. Its cars and people belong to whoever made them
--   the big call-out (from rank 3) opens a scene of its own: medics and police come and do their part. Nobody answers: you do it alone, as before
-- In testing: not seen in the game yet.

return function(vh, H, FJ)
  local S, J, n, W, C, B, STORY = H.S, H.J, H.n, FJ.W, FJ.C, FJ.B, FJ.STORY
  local HOME, OUT = 60, 90                       -- metres: at the station, and out of it
  local function log(...) H.log("fire: " .. string.format(...)) end
  local function on() return H.working() and H.job() == 1 and H.cfg().alive ~= false end
  local role = false
  local function tellRole()
    if on() then role = true vh.emit("duty_role", {from = H.ID, role = "fire", on = true})
    elseif role then role = false vh.emit("duty_role", {from = H.ID, role = "fire", on = false}) end
  end
  vh.every(3000, function() if not vh.paused() then tellRole() end end)

  -- ---------------------------------------------------------------- the station
  function FJ.called(c)
    local q, d = H.station()
    if not q or d > HOME then return end
    c.alarm = {at = {x = q.x, y = q.y}, since = vh.ticks()}
    W.hint("Alarm! Out with you", 8000)
  end
  local function out(c, now, here)
    local a = c.alarm
    if not a or S.far(a.at, here) < OUT then return end
    c.alarm = nil
    local s = (now - a.since) / 1000
    log("out of the station after %.0f s", s)
    if s <= 45 then W.good(5, "out quickly") elseif s > 120 then W.fault(5, "It took two minutes until you were out") end
  end
  local fillAt = 0
  local function fill(now)                       -- the engine stands at the station
    if now < fillAt then return end
    fillAt = now + 3000
    local g, engine = B.gear, C.engine()
    if not engine or g.tank >= 0.99 and g.foam >= 0.99 and g.powder >= 0.99 and g.bottles >= 2 and g.reserve then return end
    local q = H.station()
    if not q or S.far(q, S.pos(engine)) > HOME or (n("ENTITY::GET_ENTITY_SPEED", engine) or 0) > 1 then return end
    B.fill(true)
    vh.notify("Fire service: the engine is full again")
  end

  -- ---------------------------------------------------------------- the shared scenes
  local city                                     -- the last word about a scene that waits for the fire service: {v, at}
  local refused = {}                             -- ids you did not want
  local BUSY = {called = true, coming = true, waiting = true, here = true}
  vh.on("incident_state", function(_, v)
    if type(v) ~= "table" or v.id == nil or type(v.at) ~= "table" or not tonumber(v.at.x) or not tonumber(v.at.y) then return end
    local c = W.now()
    if c and c.incident == v.id then
      if not c.scene then log("the shared scene answers: %s, police %s, medics %s", tostring(v.state), tostring(v.police), tostring(v.medic)) end
      c.scene = v
      if v.state == "refused" then c.incident, c.scene = nil, nil
      elseif not c.city and tonumber(v.hurt) == 0 then      -- the medics have them
        for _, q in ipairs(c.victims or {}) do if q.where == "out" then q.where = "safe" end end
      end
      return
    end
    if v.fire_crew == "you" and (v.state == "open" or v.state == "safe") and (v.fire or (tonumber(v.trapped) or 0) > 0) then city = {v = v, at = vh.ticks()}
    elseif city and city.v.id == v.id then city = nil end
  end)
  function W.medics() local c = W.now() return c ~= nil and c.scene ~= nil and BUSY[c.scene.medic] == true end      -- the city's own are coming, or there
  function FJ.share(c)                           -- the big call-out: the others come as well
    local who = {}
    for _, q in ipairs(c.victims) do who[#who + 1] = tostring(q.ped) end
    c.incident = H.ID .. ":big" .. vh.ticks()
    local inside = 0
    for _, q in ipairs(c.victims) do if q.where == "in" then inside = inside + 1 end end
    vh.emit("incident_open", {id = c.incident, from = H.ID, kind = "fire", at = {x = c.at.x, y = c.at.y, z = c.at.z}, hurt = #c.victims, trapped = inside, fire = true, danger = false, mine = true, who = who, ours = true, text = "A burning car and people in danger"})
    local mine = c
    vh.after(1200, function() if W.now() == mine and mine.incident and not mine.scene then mine.incident = nil log("nobody answers for a shared scene: alone, as before") end end)
  end
  local function take(v)
    vh.emit("incident_take", {id = v.id, from = H.ID, role = "fire", on = true})
    if v.fire then FJ.fire(1, {city = v, at = v.at, fire = "car", title = "A call of the city", text = "the city needs you"})
    else STORY.trapped.start{id = v.id, at = v.at} end
    local c = W.now()
    if c then c.scene = v log("a scene of the city: %s", tostring(v.kind)) else vh.emit("incident_take", {id = v.id, from = H.ID, role = "fire", on = false}) end
  end
  local asking
  local function offer(now)
    if not city or asking then return end
    if now - city.at > 8000 then city = nil return end
    local v = city.v
    local d = S.far(v.at, S.pos(S.me()))
    if refused[v.id] or d > 900 then return end
    asking = true
    local id = J.ask(string.format("%s, %s away. Police and medics may be there already. Do you take it?", v.fire and "Something burns" or "Somebody is trapped", J.dist(d)), "Control room", "I take it", "Somebody else", function(yes)
      asking = nil
      if not yes then refused[v.id] = true vh.emit("incident_take", {id = v.id, from = H.ID, role = "fire", on = false}) return end
      if on() and not H.call() and city and city.v.id == v.id then vh.after(0, function() if on() and not H.call() then take(v) end end) end
    end)
    if not id then asking = nil end
  end
  function FJ.shift(now)                         -- a few times a second on duty
    local c, me = H.call(), S.me()
    if not on() or not me then return end
    if c then
      if c.alarm then out(c, now, S.pos(me)) end
      if c.city and c.scene and (c.scene.state == "over" or c.scene.state == "clear" and not c.scene.fire) and c.phase ~= "over" then
        return W.done(c.fought and "the scene is cleared" or "others have done it", c.arrived and (c.fought and 1 or 0.4) or nil, nil, not c.arrived)      -- others were quicker: no mark against you, as with the ambulance
      end
      return
    end
    fill(now)
    offer(now)
  end
  function FJ.shiftOver() city, asking, refused = nil, nil, {} if role then role = false vh.emit("duty_role", {from = H.ID, role = "fire", on = false}) end end
end
