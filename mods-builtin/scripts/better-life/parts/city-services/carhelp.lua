-- City services, help for your car: a mechanic and a tow truck in the City app, beside ambulance, fire service and police. Own work. In testing.
-- With Car care on it is Car care's roadside service: its price, its work, its bill. Without it the city sends the same two vehicles
-- (service.lua): the mechanic mends engine and tyres, the tow truck gets a car that will not go on running again, enough for the way to a
-- workshop. You pay when they have done it. Only with a car within 15 m.
return function(vh, H)
  local n, S, crews = H.n, H.S, H.crews
  local C = {}
  local COST = {mechanic = 250, tow = 120}       -- Car care's roadside service at 100 %; what City traffic takes for a car that was towed
  local NAME = {mechanic = "Mechanic", tow = "Tow truck"}
  local REACH, WORK, LONG = 15, 9000, 240000
  local job                                      -- {kind, id, car, state, since, at}
  local count = 0
  local care, careAt = {}, -99999                -- Car care's offers in Contacts: act -> {right, why}
  vh.on("contacts", function(_, v)
    if type(v) ~= "table" or v.from ~= "car-care" or type(v.list) ~= "table" then return end
    for _, c in ipairs(v.list) do
      if type(c) == "table" and c.id == "service" and type(c.acts) == "table" then
        care, careAt = {}, vh.ticks()
        for _, a in ipairs(c.acts) do if type(a) == "table" and a.act then care[a.act] = {right = a.right, why = a.why} end end
      end
    end
  end)
  local function careOn() return vh.ticks() - careAt < 30000 and care.service ~= nil end
  -- Your car: the one you sit in, else the one you drove last, within 15 m.
  function C.car()
    local me = S.me()
    if not me then return end
    local car = S.car(me) or n("PLAYER::GET_PLAYERS_LAST_VEHICLE")
    if car and car ~= 0 and S.there(car) and S.far(S.pos(car), S.pos(me)) <= REACH then return car end
  end
  local ACT = {mechanic = "service", tow = "upright"}
  local function byCare(kind) return careOn() and (kind == "mechanic" or care.upright ~= nil and not care.upright.why) end
  function C.price(kind) return byCare(kind) and tostring(care[ACT[kind]].right or "$" .. COST[kind]) or "$" .. S.cost(COST[kind]) end
  function C.why(kind)                           -- why it cannot come now, or nil
    if job then return job.kind == kind and "It is on its way" or "Another one is on its way" end
    local no = H.busy()
    if no then return no end
    if not C.car() then return "Your car has to be within " .. H.distText(REACH) end
    if byCare(kind) then return care[ACT[kind]].why end
    if (n("ENTITY::GET_ENTITY_SPEED", C.car()) or 0) > 0.5 then return "Stop the car first" end
    local w = H.service.whyNot(kind)
    return w and "Nobody can come: " .. w or nil
  end
  function C.word(kind)                          -- for the app: coming, busy, or what it costs
    if job and job.kind == kind then return job.at and "at work" or "coming" end
    if job or H.service.job() then return "busy" end
    return C.price(kind)
  end
  local function away(text)
    local j = job
    job = nil
    if not j then return end
    vh.task_line("carhelp")
    H.service.done(j.id)
    if text then H.say(text) end
  end
  local function mend(j)
    if j.kind == "mechanic" then
      n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", j.car, 1.0)
      for wheel = 0, 5 do pcall(n, "VEHICLE::SET_VEHICLE_TYRE_FIXED", j.car, wheel) end
    elseif (tonumber((n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", j.car))) or 1) < 0.7 then n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", j.car, 0.7) end
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", j.car, true, true, false)
    local how, paid, why = H.bill(NAME[j.kind], j.cost)
    away((j.kind == "mechanic" and "engine and tyres are mended. " or "the car runs again. Take it to a workshop. ") .. H.billSay(how, paid, why))
  end
  function C.call(kind)
    local why = C.why(kind)
    if why then return H.say(why) end
    if byCare(kind) then return vh.emit("contact_call", {from = "car-care", id = "service", act = ACT[kind]}) end
    local car = C.car()
    local at = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", car, {x = 0.0, y = 3.2, z = 0.0})
    count = count + 1
    job = {kind = kind, id = H.ID .. ":car" .. count, car = car, state = "asked", since = vh.ticks(), cost = S.cost(COST[kind])}
    local mine = job
    H.service.send({id = mine.id, from = "City services", kind = kind, at = {x = at.x, y = at.y, z = at.z}, text = NAME[kind]}, function(state, text) if job == mine then C.heard(state, text) end end)
    if job == mine then H.say(kind == "tow" and "a tow truck is on its way" or "a mechanic is on the way") end
  end
  function C.heard(state, text)
    job.state = state
    if state == "none" then away("nobody can come now: " .. tostring(text or "nobody is free"))
    elseif state == "working" then job.at = vh.ticks()
    elseif state == "gone" then away(not job.at and "they had to turn back. It costs nothing" or nil) end
  end
  function C.tick(now)
    local j = job
    if not j then return end
    local me = S.me()
    if not me or not S.alive(me) or H.mission() then return away() end
    if not S.there(j.car) then return away("your car is gone, they drive home") end
    if S.far(S.pos(me), S.pos(j.car)) > 80 or (n("ENTITY::GET_ENTITY_SPEED", j.car) or 0) > 3 then return away("you left, they drive home. It costs nothing") end
    if j.at and now - j.at > WORK then return mend(j) end
    if j.state == "asked" and now - j.since > 2000 or now - j.since > LONG then return away("nobody came. It costs nothing") end
    vh.task_line("carhelp", {left = j.at and "They work on your car" or j.kind == "tow" and "A tow truck is on its way" or "A mechanic is on the way", mid = "Stay with the car", right = "$" .. j.cost})
  end
  vh.every(500, function() if job and not (vh.has("paused") and vh.paused()) then C.tick(vh.ticks()) end end)
  function C.on() return job ~= nil end
  function C.stop() away() end
  return C
end
