-- City jobs, what a shift with the fire service gives you: its clothes, your crew, your engine and what is in it. The fire is in blaze.lua, the calls in firejob.lua.
--   clothes    the menu's own uniform of the fire service (vh.wear_uniform), only the clothes. One you wear already stays, also afterwards
--   the crew   one colleague, two from rank 3 on. They get into your engine when it stands and has seats; who is not in it when you arrive is
--              there already. Each carries out one order at a time. They go when the shift is over
--   the engine a fire engine you sat in last, within 45 m of you. At a station it is filled again, a hydrant gives water
-- In testing: not seen in the game yet. The log says who got in by themselves and who had to be put onto the seat.

return function(vh, H, B)                        -- H: S, J, n, log, cfg(), working(), job(), call(), rank(), lastCar(), engineCar(): the same when it is a fire engine
  local S, n = H.S, H.n
  local C = {}
  local MODELS = {{"s_m_x_vd_firefighteruniform_00", "s_m_x_lc_firefighteruniform_00"}, {"s_f_x_vd_firefighteruniform_00", "s_f_x_lc_firefighteruniform_00"}}
  local NAMES = {{"Marco", "Dwight", "Teo", "Ray"}, {"Alma", "Carla", "Joan", "Nell"}}
  local mates = {}                               -- {q = person of stage.lua, name, order = {...}}
  local kit                                      -- the clothes: {worn}
  local turn, making, triedAt = 0, false, -1e9
  local function log(...) H.log("crew: " .. string.format(...)) end

  -- ---------------------------------------------------------------- the clothes (as in Police duty: kit.lua)
  local function clothes(on, tries)              -- the menu may still be reading its list, or something goes on or comes off right now
    if not vh.has("wear_uniform") then return end
    local mine = turn
    local ok, why
    if on then ok, why = vh.wear_uniform("fire") else ok, why = vh.wear_own() end
    if ok then
      if on and kit then kit.worn = true end
      return log("the uniform %s", on and "goes on" or "comes off")
    end
    why = tostring(why)
    if why:find("^busy") and tries > 0 then
      return vh.after(1500, function() if turn == mine and (not on or kit) then clothes(on, tries - 1) end end)
    end
    log("the uniform, %s: %s", on and "on" or "off", why)
  end
  local seenAt, wears = -1e9, false
  function C.dressed()                           -- do you wear the clothes of the fire service, ours or your own
    if vh.ticks() - seenAt > 5000 then
      seenAt = vh.ticks()
      local o = vh.has("outfit") and vh.outfit(S.me())
      wears = type(o) == "table" and o.uniform == "fire"
    end
    return wears or kit ~= nil and kit.worn == true
  end

  -- ---------------------------------------------------------------- the engine
  function C.engine()                            -- your fire engine, when it stands near you
    local car, me = H.engineCar(), S.me()
    if car and me and S.far(S.pos(car), S.pos(me)) < 60 then return car end
  end
  local function driving(car) local me = S.me() return me ~= nil and S.car(me) == car end

  -- ---------------------------------------------------------------- the crew
  local function alive(m) return m.q and not m.q.over and S.alive(m.q.ped) end
  function C.list() for i = #mates, 1, -1 do if not alive(mates[i]) then S.leave(table.remove(mates, i).q, "lost", "stay") end end return mates end
  local function want() return H.cfg().firecrew and H.cfg().alive ~= false and H.working() and H.job() == 1 and (H.rank() >= 3 and 2 or 1) or 0 end
  C.want = want
  local function make(at)                        -- in a timer; at a place, or beside the engine
    local side = #mates % 2 + 1
    local k = math.random(2)
    local names = NAMES[k]
    local q, why = S.person{model = MODELS[k], at = at, guest = true, far = 600, health = "crew"}
    if not q then log("nobody could be made: %s", tostring(why)) return nil end
    n("ENTITY::SET_ENTITY_PROOFS", q.ped, 0xFF, false)      -- in their suits, as the crews of City services
    local name = names[math.random(#names)]
    if mates[1] and mates[1].name == name then name = names[1] == name and names[2] or names[1] end
    local m = {q = q, name = name, side = side}
    q.name = name
    mates[#mates + 1] = m
    return m
  end
  local function seat(car)
    for i = 0, (n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0) - 1 do
      local taken = false
      for _, m in ipairs(mates) do taken = taken or m.seat == i end
      if not taken and n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, i) == true then return i end
    end
  end
  local function getIn(m, car, now)
    if m.order then return end
    if S.car(m.q.ped) then
      if m.asked then log("%s sits in the engine%s", m.name, m.put and ", put onto the seat" or "") m.asked, m.put = nil, nil end
      return
    end
    if not m.asked then
      m.seat = seat(car)
      if not m.seat then return end
      m.asked = now
      n("TASK::TASK_ENTER_VEHICLE", m.q.ped, car, 12000, m.seat, 2.0, 1)
    elseif now - m.asked > 9000 and not m.put and S.far(S.pos(m.q.ped), S.pos(car)) < 25 then
      m.put = true
      n("PED::SET_PED_INTO_VEHICLE", m.q.ped, car, m.seat)
    elseif now - m.asked > 14000 then m.asked, m.put, m.seat = nil, nil, nil end
  end
  local function drop(m, how)
    for i = #mates, 1, -1 do if mates[i] == m then table.remove(mates, i) end end
    if m.order and m.order.gone then m.order.gone() end
    S.leave(m.q, "off duty", how)
  end
  function C.off() for i = #mates, 1, -1 do drop(mates[i]) end end
  -- You come near a call: who did not come along with you is there already, at this place. Far enough away that nobody appears before your eyes.
  function C.arrive(at)
    local list, here = C.list(), S.pos(S.me())
    for i = #list, 1, -1 do                      -- left behind on the road: gone there, and here again
      if S.far(S.pos(list[i].q.ped), here) > 60 then drop(list[i], S.seen(S.pos(list[i].q.ped)) and "walk" or "now") end
    end
    if making or #mates >= want() then return end
    making = true
    vh.after(0, function()
      for i = #mates + 1, want() do
        if not make({x = at.x + i * 1.5, y = at.y, z = at.z}) then break end
        log("they are there already")
        vh.wait(300)
      end
      making = false
    end)
  end
  -- ORDER: {what, at = place or function, ped, seconds, pose, work(dt, m) every look, true ends it, done(m), gone()}. False: they have one, or nobody is there
  function C.order(m, o)
    if not alive(m) then return false end
    if m.order then S.still(m.q.ped) end
    m.order, m.asked = o, nil
    o.since = vh.ticks()
    if S.car(m.q.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", m.q.ped, 0, 0) end
    return true
  end
  function C.free() for _, m in ipairs(C.list()) do if not m.order then return m end end end
  function C.doing(what) for _, m in ipairs(C.list()) do if m.order and m.order.what == what then return m end end end
  function C.release(m) if m and m.order then m.order = nil if alive(m) then S.still(m.q.ped) end end end
  function C.releaseAll() for _, m in ipairs(C.list()) do C.release(m) end end
  local function step(m, now, dt)
    local o, ped = m.order, m.q.ped
    if S.car(ped) then
      if now - o.since > 8000 then o.since = now n("TASK::TASK_LEAVE_ANY_VEHICLE", ped, 0, 0) end
      return
    end
    local at = type(o.at) == "function" and o.at() or o.at
    if not at then return C.release(m) end
    local d = S.far(S.pos(ped), at)
    if not o.there and d > (o.reach or 2.6) and now - o.since < 25000 then
      if now - (o.walked or -1e9) > 5000 then
        o.walked = now
        n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", ped, {x = at.x, y = at.y, z = at.z}, d > 8 and 3.0 or 1.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0)
      end
      return
    end
    if not o.there then
      o.there, o.did = now, 0
      if o.face then n("TASK::TASK_TURN_PED_TO_FACE_COORD", ped, {x = o.face.x, y = o.face.y, z = o.face.z}, 1500) end
      if o.pose then vh.after(1300, function() if m.order == o and alive(m) then S.pose(ped, o.pose) end end) end
      if o.hose then vh.after(1300, function() if m.order == o and alive(m) then n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", ped, 0x15354050, 0, true, 0, -1.0, false) end end) end      -- stand_hose_driveway, as the crews of City services
    end
    o.did = o.did + dt
    local over = o.work and o.work(dt, m)
    if over or o.seconds and o.did >= o.seconds then
      C.release(m)
      if o.done then o.done(m) end
    end
  end
  function C.tick(now, dt)                       -- a few times a second, on and off duty
    if want() == 0 then if #mates > 0 then C.off() end return end
    local car, call = C.engine(), H.call()
    local at = car and S.pos(car)
    for _, m in ipairs(C.list()) do
      if m.order then step(m, now, dt)
      elseif car and (not call or not call.arrived) and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) < 3 and S.far(S.pos(m.q.ped), at) < 40 then getIn(m, car, now) end
    end
    if car and driving(car) and not making and #mates < want() and not (call and call.arrived) and (n("ENTITY::GET_ENTITY_SPEED", car) or 0) < 1 and now - triedAt > 20000 and seat(car) then
      triedAt, making = now, true                -- before you drive off: beside the engine, and in
      vh.after(0, function()
        local s = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", car, {x = #mates % 2 == 0 and 2.6 or -2.6, y = -2.5, z = 0.0})
        if s and S.there(car) then make(s) end
        making = false
      end)
    end
  end
  function C.name() local m = C.list()[1] return m and m.name or "Control room", m and m.q.ped or nil end

  function C.begin()
    turn, kit, seenAt = turn + 1, {}, -1e9
    if H.cfg().firekit then clothes(true, 10) end
  end
  function C.on() return kit ~= nil end
  function C.over()
    C.off()
    triedAt = -1e9
    if not kit then return end
    local worn = kit.worn
    kit, turn, seenAt = nil, turn + 1, -1e9
    if worn then clothes(false, 10) end
  end
  function C.loaded() kit = nil mates, making = {}, false end      -- after a load the game has dressed you itself, and stage.lua let the people go
  return C
end
