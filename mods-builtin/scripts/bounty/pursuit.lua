-- Two people in one car who come for you. The same file lies in Bounty (the hunters) and in Cases (the chase); it needs the mod's own
-- stage.lua, whose people they are (two of the three of all mods). They appear on a road out of your sight, 90 to 170 m away, on a lane
-- that leads to you (S.approach), and stay until they are FAR away. When they do not get to you although you are not driving off, they
-- begin once more from another side.
--   P.send{model, car, weapon, arrived(u), over(why), again(u)} -> u, or nil and why. From a timer: the game stands still for a moment.
--   P.fight(u) they attack, P.back(u) they get in and come after you, P.leave(u, why) they get in and drive off, P.stop(why), P.far(u) metres
--   again(u): they began once more, other people in another car. over: "beaten", "lost" (you got away), "left", "gone" (they never came);
--   called once. Not seen in the game yet: how they drive in traffic.
return function(vh, S, ID)
  local P, u, stops = {}, nil, 0
  local FAR = 500                                -- metres; the stage takes others away at 120, and S.approach may begin beyond that
  local STYLE, CALM = 1074528293, 786603         -- the menu's Auto-drive "rushed"; by the rules
  local function n(name, ...) return vh.native(name, ...) end
  local function log(...) vh.log(ID .. ": pursuit: " .. string.format(...)) end

  local function finish(why)
    if not u then return end
    local was = u
    u = nil
    log("over: %s after %.0f s", why, (vh.ticks() - was.since) / 1000)
    if was.mark then vh.marker_remove(was.mark) end
    for i, q in ipairs(was.people) do
      if not q.over then
        if i == 1 and why ~= "beaten" and S.alive(q.ped) and S.there(was.car) and S.car(q.ped) == was.car then      -- the driver drives on
          n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", q.ped, false)
          n("TASK::TASK_VEHICLE_DRIVE_WANDER", q.ped, was.car, 14.0, CALM, false)
          S.leave(q, why, "stay")
        else S.leave(q, why, S.car(q.ped) and "stay" or "walk") end
      end
    end
    if S.there(was.car) then vh.release(was.car) end
    if was.over then was.over(why) end
  end
  function P.running() return u end
  function P.stop(why) stops = stops + 1 finish(why or "gone") end
  function P.leave(_, why) finish(why or "left") end
  function P.far()
    local me, best = S.me(), nil
    if not u or not me then return nil end
    local here = S.pos(me)
    for _, q in ipairs(u.people) do if S.alive(q.ped) then best = math.min(best or 1e9, S.far(S.pos(q.ped), here)) end end
    return best
  end
  function P.send(o, last)                       -- last: where the first try began (its fourth answer of S.approach)
    if u then return nil, "busy" end
    if S.room() < 2 then return nil, "full" end
    local me = S.me()
    local at, heading, seen, way
    if me then at, heading, seen, way = S.approach(S.pos(me), 90, 170, last) end
    if not at then return nil, "no road" end
    if seen then return nil, "in view" end       -- nobody appears before your eyes
    local key = S.model(o.car or {"buffalo6", "dominator7", "stanierg2"})
    local car = key and vh.spawn_vehicle(key, at, heading) or nil
    if not S.there(car) then return nil, "no car" end
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
    local new = {car = car, people = {}, since = vh.ticks(), state = "driving", arrived = o.arrived, over = o.over, taskAt = -1e9, farSince = nil,
                 order = o, way = way, second = last ~= nil, closest = 1e9, slowSince = vh.ticks()}
    for i = 1, 2 do
      local q = S.person{model = o.model, at = {x = at.x + 2, y = at.y + 2, z = at.z}, heading = heading, far = FAR}
      if q then
        n("PED::SET_PED_INTO_VEHICLE", q.ped, car, #new.people - 1)      -- the first who is there drives
        if o.weapon then vh.give_weapon(q.ped, o.weapon) end
        new.people[#new.people + 1] = q
      end
      if i == 1 then vh.wait(300) end
    end
    if #new.people == 0 then vh.release(car) return nil, "nobody" end
    u = new
    log("%d people in a car, %.0f m away", #u.people, S.far(at, S.pos(me)))
    return u
  end
  function P.fight(o)
    if not u or u ~= o then return end
    u.state = "fighting"
    for _, q in ipairs(u.people) do
      if S.alive(q.ped) then
        if S.car(q.ped) then n("TASK::TASK_LEAVE_ANY_VEHICLE", q.ped, 0, 0) end
        n("TASK::TASK_COMBAT_PED", q.ped, S.me(), 0, 0, 0, 0)
      end
    end
  end
  function P.back(o)                             -- into the car again and after you; 110 metres away for 12 seconds and they give up
    if not u or u ~= o then return end
    u.state, u.chase, u.to, u.letOff = "driving", false, nil, vh.ticks() + 5000      -- you begin to run from a standstill: that is no waiting for them
    vh.after(2500, function()
      if u ~= o or not S.there(o.car) then return end
      for i, q in ipairs(o.people) do if S.alive(q.ped) then n("TASK::TASK_ENTER_VEHICLE", q.ped, o.car, 9000, i - 2, 2.0, 1) end end
    end)
    vh.notify("Get away from them, further than 110 metres")
  end
  local function drive(me, here, now)
    local first = u.people[1]
    if not first or not S.alive(first.ped) or S.car(first.ped) ~= u.car then return end
    local mine = S.car(me)
    local fast = mine and n("ENTITY::GET_ENTITY_SPEED", mine) > 6
    if fast then
      if not u.chase then u.chase = true; n("TASK::TASK_VEHICLE_CHASE", first.ped, me, 0) end
    elseif u.chase or now - u.taskAt > 6000 or not u.to or S.far(u.to, here) > 25 then
      u.chase, u.taskAt, u.to = false, now, here
      n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", first.ped, u.car, vh.road_near(here) or here, 24.0, 1, 0, STYLE, 6.0, -1.0)
    end
  end
  local function astray()                        -- they never came near: once more from another side, then never mind
    local was = u
    log("they do not get here, still %.0f m away%s", P.far() or 0, was.second and "" or ": once more from another side")
    if was.second then return finish("gone") end
    was.over = nil                               -- nobody is told: it goes on
    if not n("ENTITY::IS_ENTITY_ON_SCREEN", was.car) then
      for _, q in ipairs(was.people) do S.leave(q, "astray", "now") end
      if S.there(was.car) then vh.delete(was.car) end
    end
    finish("astray")
    local order, at = was.order, stops
    vh.after(500, function()
      if stops ~= at then return end             -- called off meanwhile
      local new, why = P.send(order, was.way)
      if not new then log("not again: %s", why) if order.over then order.over("gone") end elseif order.again then order.again(new) end
    end)
  end
  vh.every(500, function()
    if not u then return end
    local me, now = S.me(), vh.ticks()
    if not me or vh.paused() then return end
    if vh.has("mission") and vh.mission() == true then return finish("gone") end
    local here, up = S.pos(me), 0
    for _, q in ipairs(u.people) do
      if S.alive(q.ped) and not q.fled then
        up = up + 1
        if u.state == "fighting" and n("ENTITY::GET_ENTITY_HEALTH", q.ped) < 0.35 * n("ENTITY::GET_ENTITY_MAX_HEALTH", q.ped, false) then
          q.fled = true
          S.leave(q, "gives up", "flee")
        end
      end
    end
    if up == 0 then return finish(u.state == "fighting" and "beaten" or "lost") end
    local d = P.far() or 1e9
    u.closest = math.min(u.closest, d)
    local mine = S.car(me)
    if mine and n("ENTITY::GET_ENTITY_SPEED", mine) > 6 then u.slowSince = nil else u.slowSince = u.slowSince or now end
    if d > 110 then u.farSince = u.farSince or now else u.farSince = nil end
    local gone = u.farSince and now - u.farSince > 12000
    if u.closest > 60 and u.slowSince and now - u.slowSince > 12000 and (gone or now - u.since > 40000) then return astray() end
    if gone or now - u.since > 240000 then return finish("lost") end
    if u.state == "driving" then
      drive(me, here, now)
      if d < 16 and now >= (u.letOff or 0) and n("ENTITY::GET_ENTITY_SPEED", mine or me) < 3 then
        u.state, u.outAt = "walking", now
        for i, q in ipairs(u.people) do
          n("TASK::TASK_LEAVE_ANY_VEHICLE", q.ped, 0, 0)
          vh.after(1800 + i * 300, function() if u and u.state == "walking" and S.alive(q.ped) and S.me() then n("TASK::TASK_GO_TO_ENTITY", q.ped, S.me(), -1, 3.0, 2.0) end end)
        end
      end
    elseif u.state == "walking" then
      if d > 25 then u.state, u.chase, u.to = "driving", false, nil      -- you drove off before they had a word with you
        for i, q in ipairs(u.people) do if S.there(u.car) then n("TASK::TASK_ENTER_VEHICLE", q.ped, u.car, 9000, i - 2, 2.0, 1) end end
      elseif now - u.outAt > 2500 and (d < 4.5 or now - u.outAt > 9000) then
        u.state = "here"
        log("they are with you after %.0f s", (now - u.since) / 1000)
        if u.arrived then u.arrived(u) end
      end
    end
  end)
  vh.on("player_spawned", function() finish("gone") end)
  vh.on_stop(function() finish("gone") end)
  return P
end
