-- City services, the crews: one emergency vehicle with its people. It is placed on a road out of your sight, drives to where it is
-- needed, the crew gets out, does its work, gets back in, drives off, and the game takes it away once nobody looks (vh.release).
-- main.lua sends an ambulance with it, fire.lua a fire engine, patrol.lua and ownarrest.lua a patrol car, service.lua the vehicles other
-- mods ask for, bus.lua a bus (a driver alone: count = 0). Everything spawned has one way out: over().
--   making > driving > out > walking > working > back > gone          with u.aboard one more step before the end: back > riding > gone
--   with u.rides (somebody in cuffs in the back, patrol.lua): back > leaving > gone. They are looked after while the crew gets in and for the
--   first seconds of the way: until 2026-12-30 nobody noticed when they climbed out again. You yourself are watched by ownarrest.lua, not here
-- u.allOut: the driver gets out as well and is the last of the crew (join); on the way back they take the wheel again. u.parked = {x, y, z, h}: it
-- stands there from the beginning, for a scene you come back to; h in degrees, and only where nobody sees it appear.
-- The natives and their values are those of the part Rides (the drive task), of the menu's emotes (the scenario) and of the menu's
-- prison probe (walking to a place). Which calls make a siren and its light bar, the looks of the vehicles and the hose have not
-- been seen in the game by us yet, so the log says what came of them. HEADINGS: the game's are radians, vh.road_near gives degrees; road() turns them.

return function(vh, H)
  local n = H.n
  local function log(...) H.log(string.format(...)) end
  local STYLE = 1074528293                       -- the menu's Auto-drive "rushed": overtakes, does not wait at red lights
  local CALM = 786603                            -- the ordinary drive of the part Rides: with somebody on board, red lights and all
  local POSE = {kneel = 0x0E726ECF, hose = 0x15354050}      -- the scenarios kneel_inspect_ground and stand_hose_driveway
  local PATIENCE = 100                           -- seconds on the road, then it has failed
  local LOST = 50                                -- metres further away than it was once: this road does not lead here
  local units, timer = {}, nil
  local wheels = load(vh.read_file("wheels.lua"), "=wheels")()(vh, function(...) return n(...) end)      -- does it stand, and does it roll
  local homeward                                 -- the crew goes back to its vehicle

  local function ent(e) return e ~= nil and e ~= 0 and e or nil end
  local function me() return ent(n("PLAYER::PLAYER_PED_ID")) end
  local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) end
  local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function carOf(p) return ent(n("PED::GET_VEHICLE_PED_IS_USING", p, false)) end
  local function try(name, ...) return pcall(n, name, ...) end    -- something nice to have: this build may lack it

  -- Lights and siren: MODE "loud" on the way, "quiet" (lights only) at the place, "off". The game's driver can switch them off
  -- again, so they are given once more every two seconds on the way.
  local function siren(u, mode)
    if not there(u.car) then return end
    if u.siren == "off" then u.mode, u.sirenAt = "off", vh.ticks() return end      -- an ordinary vehicle has none
    local on = mode ~= "off"
    try("VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", u.car, on)
    try("VEHICLE::_0xBF8DB1700AE93DC1", u.car, on)            -- the siren itself
    try("VEHICLE::_0x1B9107B9A2DDFF65", u.car, on)            -- the light bar
    try("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", u.car, mode ~= "loud")
    try("AUDIO::SET_SIREN_WITH_NO_DRIVER", u.car, on)
    u.mode, u.sirenAt = mode, vh.ticks()
  end

  -- The road nearest to a point, with its way in radians.
  local function road(p, most)
    local r, degrees = vh.road_near({x = p.x, y = p.y, z = p.z}, most)
    if not r or flat(r, p) > most then return nil end
    return {x = r.x, y = r.y, z = r.z}, math.rad(degrees or 0)
  end
  -- Where the vehicle begins: S.approach of stage.lua, which the caller hands over as H.approach. Its lane leads to the goal: on a road in two
  -- halves a patrol car was once placed on the lane that leads away and never came (seen on 2026-12-24, US-82). u.way: what the first try
  -- got; the second one looks for another way with it.
  -- How far from a road the place may be, as in the part Hospital: the crew walks the rest. u.roads: less, for somebody who is led to the
  -- car in cuffs, and for the bus, to which you walk yourself.
  local REACH = 180
  local function start(u, near, far)
    local goal = u.goal()
    if not goal or not H.approach then return nil end
    if u.to and flat(u.to, goal) > 60 then goal = u.to end      -- the road is far from it: near the end of the way, not near the place
    local last = u.way and flat(goal, u.wayTo) < 300 and u.way or nil      -- far from there it is another road: the first try says nothing about it
    u.wayTo = {x = goal.x, y = goal.y, z = goal.z}
    return H.approach(goal, near, far, last)
  end
  -- Roads on which one of ours would not roll. In the game on 2026-12-31: a tow truck and a fire engine drove off at once from one road and never from
  -- another, whatever was tried, and the next one was put beside the first. A pickup drove there. So for the rest of the day we begin elsewhere.
  local stood = {}                               -- {x, y}, at most twelve
  local function bad(at) for _, p in ipairs(stood) do if flat(p, at) < 45 then return true end end return false end
  local function heavies(at) for _, p in ipairs(stood) do if p.heavy and flat(p, at) < 400 then return false end end return true end      -- may a heavy one come here?
  local function elsewhere(u)                    -- as start, but not there, and nearer to you if need be
    local at, way, seen, whole = start(u, u.near, u.away)
    if not at or not bad(at) then return at, way, seen, whole end
    for _, r in ipairs({{40, 90}, {u.away, u.away * 1.4}, {25, 60}}) do
      local a, w, s, all = start(u, r[1], r[2])
      if a and not s and not bad(a) then return a, w, s, all end
    end
    return at, way, seen, whole
  end

  local loose                                    -- the car may roll again
  local pace                                     -- two people who walk together: held at a walk in every frame
  local unpace                                   -- both walk as they like again
  -- ---------------------------------------------------------------- the end, whatever happened
  local function over(u, why)
    if u.state == "gone" then return end
    local was = u.state
    log("%s: %s after %.0f s (it was %s)", u.name, why or "done", (vh.ticks() - u.start) / 1000, u.state)
    u.state = "gone"
    for i = #units, 1, -1 do if units[i] == u then table.remove(units, i) end end
    if #units == 0 and timer then vh.cancel(timer); timer = nil end
    if u.mark then vh.marker_remove(u.mark); u.mark = nil end
    for _, p in ipairs(u.crew) do
      if p ~= u.driver and alive(p) then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
        if carOf(p) ~= u.car then n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
      end
      if p ~= u.driver and there(p) then vh.release(p) end
    end
    siren(u, "off")
    loose(u)
    if pace and pace.unit == u then unpace() end      -- not only forgotten: after you broke free you could but walk
    if alive(u.driver) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", u.driver, false)
      if there(u.car) and carOf(u.driver) == u.car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", u.driver, u.car, 14.0, CALM, false)
      else n("TASK::TASK_WANDER_STANDARD", u.driver, 10.0, 0) end
    end
    if there(u.driver) then vh.release(u.driver) end
    if there(u.car) then vh.release(u.car) end
    if u.ended then u.ended(u, why, was) end
  end
  local function fail(u, why)                    -- it cannot do its work: the one who sent it does without
    if u.state == "gone" then return end
    local was = u.state
    over(u, why)
    if u.fail then u.fail(why, was) end
  end

  -- ---------------------------------------------------------------- driving
  local function drive(u)
    local goal = u.goal()
    u.to = goal and road(goal, u.roads or REACH)
    if not u.to then return false end
    loose(u)
    u.toFor, u.held, u.slow, u.taskAt = goal, false, false, vh.ticks()
    local style = u.calm and CALM or STYLE
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", u.driver, u.car, u.to, u.speed, 1, 0, style, 6.0, -1.0)
    try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", u.driver, style)
    try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, u.speed)
    return true
  end
  -- Standing means standing: BRING_VEHICLE_TO_HALT holds for two seconds, then the car crept on and was caught again. On 2026-12-23 it
  -- jumped 3 m forward as soon as you sat in it, before its officer did. So once it stands it is fixed to its place until it drives.
  function loose(u)
    if not u.fixed then return end
    u.fixed = false
    if there(u.car) then n("ENTITY::FREEZE_ENTITY_POSITION", u.car, false) end
  end
  local function hold(u)
    if not u.held then u.held = true; n("TASK::CLEAR_PED_TASKS", u.driver, false, false) end
    if u.fixed then return end
    if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) > 0.3 then n("VEHICLE::BRING_VEHICLE_TO_HALT", u.car, 5.0, 2, false, false)
    else u.fixed = true; n("ENTITY::FREEZE_ENTITY_POSITION", u.car, true) end
  end
  local function closer(u)                       -- it is stuck somewhere: once onto a road near the goal, never before your eyes
    if (u.moved or 0) >= 2 then return false end
    local at, way, seen, whole = start(u, 40, 90)
    local c = pos(u.car)
    if not at or seen or vh.has("world_to_screen") and vh.world_to_screen(c.x, c.y, c.z + 1) and flat(c, pos(me())) < 150 then return false end
    u.moved, u.way = (u.moved or 0) + 1, whole
    loose(u)
    n("ENTITY::SET_ENTITY_COORDS", u.car, {x = at.x, y = at.y, z = at.z + 0.5}, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", u.car, way)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", u.car, true, 0, false)
    wheels.wake(u.car)
    local left = flat(at, u.goal())
    if left < 75 then u.park = math.max(u.park, left - 6) end      -- near enough: it stops here and the crew walks. On 2026-12-22 it drove on, round the block, and never came
    log("%s: stuck, put onto a road %.0f m from the goal", u.name, left)
    return true
  end

  -- ---------------------------------------------------------------- the crew on foot
  local function walk(u, i, to, body)            -- to: a place; body: a person or thing to go to instead
    local p = u.crew[i]
    -- Measured on 2026-12-26: 3 runs (7 m/s), 2 only walks (1.6 to 1.9); the last metres at a walk. A long way everybody runs, siren or not: on
    -- 2026-12-27 the two of the tow truck walked 134 m and were called off after 27 s, half way.
    local pace = flat(pos(p), to) > (u.hurry and 8 or 30) and 3.0 or 1.0
    if body then n("TASK::TASK_GO_TO_ENTITY", p, body, -1, 1.4, pace)
    else n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = to.x, y = to.y, z = to.z}, pace, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
    u.walkAt[i] = vh.ticks()
  end
  local function left(u) local c = 0 for _, p in ipairs(u.crew) do if alive(p) then c = c + 1 end end return c end

  local function join(u)
    if u.whole or not alive(u.driver) then return end
    u.whole = true
    u.crew[#u.crew + 1] = u.driver
  end

  -- For the log: does it stand, creep or drive away? Jams, a wrong lane and a car on top of another look the same from outside.
  local function how(u, now)
    local c = pos(u.car)
    local _, on = try("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", u.car)
    return string.format("%.0f m to go, was %.0f, %.1f m/s of %.0f, %.0f s on this task, %s", flat(c, u.goal()), u.best or -1, n("ENTITY::GET_ENTITY_SPEED", u.car) or 0, u.speed, (now - (u.taskAt or now)) / 1000,
      on == false and "NOT on its wheels" or "on its wheels") .. "; " .. wheels.state(u.car, u.driver)
  end
  -- It has not rolled since it was put there: another one of its kind on another road, never before your eyes. Its people change over.
  local function change(u)
    local c = pos(u.car)
    if (u.changed or 0) >= 2 or vh.has("world_to_screen") and vh.world_to_screen(c.x, c.y, c.z + 1) and flat(c, pos(me())) < 150 then return false end
    u.changing, u.changed = true, (u.changed or 0) + 1
    vh.after(0, function()
      local function gone() return u.state ~= "driving" end
      stood[#stood + 1] = {x = c.x, y = c.y, heavy = u.make and u.make.heavy}
      if #stood > 12 then table.remove(stood, 1) end
      local at, way, seen, got = elsewhere(u)
      local car, make
      if at and not seen then
        wheels.await(at, 2000, gone)
        local who = {{u.driver, -1}}
        for i, p in ipairs(u.crew) do who[#who + 1] = {p, i - 1} end
        if not gone() then car, make = wheels.other(u.make, (u.changed >= 2 or u.make.heavy) and u.cars or nil, at, way, who, gone) end
      end
      if car then
        local old = u.car
        u.car, u.way, u.fixed, u.held, u.make, u.model = car, got, false, false, make, make[1]
        if there(old) then vh.delete(old) end
        if u.mark then vh.marker_remove(u.mark); u.mark = nil end
        u.pin()
        local stands = wheels.down(car, at, way)
        if u.dress then u.dress(u) end
        u.start, u.best, u.again = vh.ticks(), nil, nil
        log("%s: does not roll: another %s put %.0f m from the goal, %s", u.name, u.model, u.goal() and flat(at, u.goal()) or -1, stands and "on its wheels" or "NOT on its wheels")
        if not gone() then drive(u) end
      else log("%s: does not roll, and there is no place for another one", u.name) end
      u.changing = false
    end)
    return true
  end
  local STEP = {}
  function STEP.driving(u, now)
    local goal, c = u.goal(), pos(u.car)
    if not goal then return over(u, "called off") end
    local d = math.min(flat(c, goal), u.to and flat(c, u.to) or math.huge)
    u.far = flat(c, goal)
    if now - (u.sirenAt or 0) > 2000 then
      siren(u, u.siren or "loud")
      if not u.told and now - u.start > 8000 then
        u.told = true
        local _, light = try("VEHICLE::IS_VEHICLE_SIREN_ON", u.car)
        local _, sound = try("VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON", u.car)
        log("%s: on the way, %.0f m to go, siren %s, its sound %s", u.name, u.far, tostring(light), tostring(sound))
      end
    end
    if (flat(u.toFor, goal) > 40 and now - u.taskAt > 3000) or carOf(u.driver) ~= u.car then
      if carOf(u.driver) ~= u.car then return fail(u, "its driver is gone") end
      if not drive(u) then return fail(u, "no road to you") end
      u.best = nil
    end
    if d < u.park or u.far < u.park then
      hold(u)
      if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) < 0.6 or now - (u.heldAt or now) > 5000 then u.state, u.since = u.count == 0 and "riding" or "out", now end
      u.heldAt = u.heldAt or now
      return
    end
    u.heldAt = nil
    local still = wheels.stands(u, now, function(text) log("%s: %s", u.name, text) end)
    if still == "wake" then
      log("%s: has not moved: woken, and told to drive once more: %s", u.name, how(u, now))
      wheels.wake(u.car)
      drive(u)
    elseif still == "other" and change(u) then return end
    if now - (u.saidAt or u.start) > 5000 then u.saidAt = now log("%s drives: %s", u.name, how(u, now)) end
    if d < 45 and not u.slow then u.slow = true; try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, 8.0) end
    if not u.best or d < u.best - 4 then u.best, u.bestAt, u.again = d, now, nil end
    if now - u.bestAt > 9000 then                -- no nearer for nine seconds
      if u.far < 60 then u.park = u.far + 5 return end            -- near enough to walk
      log("%s: no nearer: %s", u.name, how(u, now))
      u.bestAt = now
      if u.best < 60 then u.park = math.max(u.park, u.best + 10) end      -- it drives past the place again and again: next time it stops there
      -- Seen on 2026-12-24, US-82: placed 186 m off, 240 m off nine seconds later, because its half of the road leads away. The same way
      -- once more only costs time then: put closer at once.
      local lost = d > u.best + LOST
      if lost and closer(u) then u.best = nil; drive(u)
      elseif not u.again then u.again = true; drive(u)
      elseif closer(u) then u.best = nil; drive(u) end
    end
    local most = u.patience or PATIENCE
    if now - u.start > most * 1000 then
      if closer(u) then u.start, u.best = now - (most - 30) * 1000, nil; drive(u) return end
      fail(u, "it does not get through")
    end
  end
  function STEP.out(u, now)
    hold(u)
    if u.mode == "loud" then u.hurry = true siren(u, "quiet") end      -- who came with the siren runs the rest
    if u.allOut then join(u) end
    local inside = 0
    for i, p in ipairs(u.crew) do
      if alive(p) and carOf(p) then
        inside = inside + 1
        if now - (u.walkAt[i] or -9999) > 5000 then u.walkAt[i] = now; n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
      end
    end
    if inside == 0 then u.state, u.since, u.walkAt, u.walkMost = "walking", now, {}, nil return end
    if now - u.since > 14000 then fail(u, "the crew does not get out") end
  end
  function STEP.walking(u, now)
    hold(u)
    local near = 0
    for i, p in ipairs(u.crew) do
      if alive(p) then
        local to, body = u.place(i, u)
        if not to then return over(u, "called off") end
        local d = flat(pos(p), to)
        u.far = i == 1 and d or math.min(u.far, d)
        if d <= u.reach then near = near + 1
        elseif now - (u.walkAt[i] or -9999) > 4000 then walk(u, i, to, body) end
      end
    end
    if near > 0 and (near == left(u) or now - u.since > 12000) then u.state, u.since, u.walkAt = "working", now, {} return end
    if now - (u.saidAt or u.start) > 5000 then u.saidAt = now log("%s: the crew is on foot, %.0f m to go, %.0f s so far", u.name, u.far or -1, (now - u.since) / 1000) end
    -- It may stop up to 84 m away (closer): at a walk that is a minute, and round a crash barrier more.
    u.walkMost = u.walkMost or math.max(45000, 25000 + (u.far or 0) * 1000)
    if now - u.since > u.walkMost then fail(u, "the crew does not reach the place") end
  end
  function STEP.working(u, now)
    hold(u)
    local dt = math.min(0.6, (now - (u.workAt or now)) / 1000)
    u.workAt = now
    local r = u.work(u, now, dt)                 -- "again": walk to the place once more; true: done
    if u.state ~= "working" then return end
    if r == "again" then u.state, u.since, u.walkAt, u.walkMost = "walking", now, {}, nil
    elseif r then homeward(u) end
  end
  local function away(u)                         -- off with them, by the rules
    loose(u)
    u.held = false
    n("TASK::TASK_VEHICLE_DRIVE_WANDER", u.driver, u.car, 14.0, CALM, false)
  end
  local LEAVING = 4000                           -- ms on the way before it is handed back with them in it
  function STEP.back(u, now)
    hold(u)
    local ride = u.rides and u.rides(u, now)     -- "in", "wait" (they are put back), "no" (they are not coming along), nil: nobody rides
    if u.state ~= "back" then return end
    if ride == "no" then return over(u, "they are not in the car") end
    local out = 0
    for i, p in ipairs(u.crew) do
      if alive(p) and carOf(p) ~= u.car then
        out = out + 1
        if now - (u.walkAt[i] or -9999) > 6000 then
          u.walkAt[i] = now
          n("TASK::TASK_ENTER_VEHICLE", p, u.car, 15000, p == u.driver and -1 or i - 1, 1.5, 1)
        end
      end
    end
    if out == 0 and now - u.since > 1000 or now - u.since > 20000 then
      if u.whole and alive(u.driver) and carOf(u.driver) ~= u.car then n("PED::SET_PED_INTO_VEHICLE", u.driver, u.car, -1) end      -- no car without a driver stays behind
      if ride == "wait" then return end
      if ride ~= "in" and not u.aboard then return over(u) end
      for i, p in ipairs(u.crew) do if alive(p) and carOf(p) ~= u.car then n("PED::SET_PED_INTO_VEHICLE", p, u.car, p == u.driver and -1 or i - 1) end end
      if ride == "in" then
        siren(u, "off")
        u.state, u.since = "leaving", now
        return away(u)
      end
      siren(u, "off")
      u.state, u.since, u.held = "riding", now, false
    end
  end
  function STEP.leaving(u, now)
    if carOf(u.driver) ~= u.car then return fail(u, "its driver is gone") end
    local ride = u.rides(u, now)
    if u.state ~= "leaving" then return end
    if ride == "no" then return over(u, "they are not in the car") end
    if ride == "wait" then u.since = now return hold(u) end
    if u.held then u.since = now return away(u) end      -- they sit again: on it goes
    if now - u.since > LEAVING then over(u) end
  end
  -- Somebody rides along (ownarrest.lua). Where to, how long and what comes then is told by the one who sent it: u.aboard(u, now),
  -- four times a second, with M.go() and M.halt().
  function STEP.riding(u, now)
    if carOf(u.driver) ~= u.car then return fail(u, "its driver is gone") end
    u.aboard(u, now)
  end
  function homeward(u)
    u.state, u.since, u.walkAt = "back", vh.ticks(), {}
    if u.mark then vh.marker_remove(u.mark); u.mark = nil end
    for _, p in ipairs(u.crew) do if alive(p) then n("TASK::CLEAR_PED_TASKS", p, true, false) end end
  end

  local function tick()
    if vh.has("paused") and vh.paused() then return end
    local now = vh.ticks()
    for i = #units, 1, -1 do
      local u = units[i]
      if u.state ~= "making" and not u.changing then
        if not there(u.car) then fail(u, "the vehicle is gone")
        elseif not alive(u.driver) then fail(u, "the driver is hurt")
        elseif u.count > 0 and left(u) == 0 then fail(u, "the crew is hurt")
        else STEP[u.state](u, now) end
      end
    end
  end

  local function build(u)                        -- in a timer of its own: the game takes a moment for each vehicle and person
    local goal = u.goal()
    local at, way, seen, whole
    if goal and not u.parked and not road(goal, u.roads or REACH) then return fail(u, "no road near you") end      -- before anything is made
    if u.parked then at, way, seen = u.parked, math.rad(u.parked.h or 0), false else at, way, seen, whole = elsewhere(u) end
    if not at then return fail(u, "no road near you") end
    local function gone() return u.state == "gone" end
    if not wheels.await(at, 4000, gone) and not gone() then      -- the ground there is not loaded: is it somewhere else?
      local at2, way2, seen2, whole2
      if not u.parked then u.way = whole; at2, way2, seen2, whole2 = start(u, u.near, u.away) end
      if at2 and wheels.await(at2, 2000, gone) then at, way, seen, whole = at2, way2, seen2, whole2
      else log("%s: the game has not loaded the ground there yet, it begins there all the same", u.name) end
    end
    if gone() then return end
    local car, model, look, people
    local cars = {}
    for _, m in ipairs(u.cars) do if not m.heavy or heavies(at) then cars[#cars + 1] = m end end
    if #cars == 0 then cars = u.cars end
    for round = 1, u.tries or 3 do                          -- the game refuses a vehicle now and then, after a big fire for one
      for _, m in ipairs(cars) do
        local key = vh.find_model(m[1])
        car, model, look = key and ent(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, way)), m[1], m[2]
        people = m[3] and vh.find_model(m[3][1]) and m[3] or u.people      -- a look with people of its own: their uniform is that of the doors
        if u.state == "gone" then if car then vh.delete(car) end return end      -- called off while the game made it
        if car then u.make = m break end
      end
      if car or round == (u.tries or 3) then break end
      vh.wait(1500)
      if u.state == "gone" then return end
    end
    if not car then return fail(u, "no vehicle could be placed") end
    u.car, u.way, u.model = car, whole, model
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
    local seats = math.min(u.count, n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0)
    for seat = -1, seats - 1 do
      vh.wait(150)
      if u.state == "gone" or not there(car) then return fail(u, "the vehicle is gone") end
      local p
      for try_ = 0, #people - 1 do
        local key = vh.find_model(people[(seat + 1 + try_) % #people + 1])
        p = key and ent(vh.spawn_ped(key, {x = at.x + 2, y = at.y + 2, z = at.z + 0.6}, way))
        if u.state == "gone" then if p then vh.delete(p) end return end
        if p then break end
      end
      if p then
        n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
        n("PED::SET_PED_INTO_VEHICLE", p, car, seat)
        if u.fireproof then n("ENTITY::SET_ENTITY_PROOFS", p, 0xFF, false) end       -- in their suits
        if seat == -1 then u.driver = p else u.crew[#u.crew + 1] = p end
      elseif seat == -1 then break end
    end
    if not u.driver or #u.crew == 0 and u.count > 0 then return fail(u, "no crew could be placed") end
    n("PED::SET_DRIVER_ABILITY", u.driver, 1.0)
    n("PED::SET_DRIVER_AGGRESSIVENESS", u.driver, 0.5)
    local stands = wheels.down(car, at, way)
    if gone() or not there(car) then return fail(u, "the vehicle is gone") end
    if look then try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, look) end      -- its livery and light bar
    if u.dress then u.dress(u) end               -- truck.lua: another one is seen than the one that drives
    if gone() or not there(car) then return fail(u, "the vehicle is gone") end
    u.state, u.since = "driving", vh.ticks()
    function u.pin()
      if not vh.has("marker_add_for") then return end
      u.mark = vh.marker_add_for(u.car, "friendly")
      if u.mark then vh.marker_name(u.mark, u.name); vh.marker_colour(u.mark, u.colour or "red") end
    end
    u.pin()
    if not u.goal() then return over(u, "called off") end      -- who was to be helped may be gone since: making the crew takes a second or more
    if u.parked then u.held, u.state, u.toFor = true, "out", goal siren(u, u.siren == "off" and "off" or "quiet")
    elseif not drive(u) then return fail(u, "no road to you") end
    log("%s: %s with %d people placed %.0f m away (%s), %s", u.name, model, #u.crew + 1, flat(at, goal), seen and "in view" or "out of view", stands and "on its wheels" or "NOT on its wheels")
  end

  local M = {me = me, there = there, alive = alive, pos = pos, flat = flat, road = road, carOf = carOf, wheels = wheels}
  -- o: name, cars ({model, look, its own people or nil} each), people (model names), count (crew besides the driver), goal() -> where to, place(i, u) -> a place, an entity to go
  -- to; work(u, now, dt) -> true when done; fail(why); near, away, park, reach, speed, colour, fireproof, siren ("quiet": lights only);
  -- ended(u, why, was): the last word, whatever happened; aboard(u, now): somebody rides along once the crew is back in, see STEP.riding
  -- rides(u, now) -> "in", "wait", "no" or nil: does the one in the back still sit there, see STEP.back
  -- siren "off": an ordinary vehicle; calm: it keeps to the traffic rules; patience: seconds on the road; tries: how often the game is asked for it
  -- With somebody in the back: at town pace and with a calm hand. At 18 m/s the patrol car took every corner too fast and hit something (2026-12-30).
  function M.go(u, to)
    u.held = false
    u.speed = math.min(u.speed, 12.0)
    n("PED::SET_DRIVER_AGGRESSIVENESS", u.driver, 0.0)
    loose(u)
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", u.driver, u.car, {x = to.x, y = to.y, z = to.z}, u.speed, 1, 0, CALM, 6.0, -1.0)
    try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", u.driver, CALM)
    try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, u.speed)
  end
  M.halt, M.wander = hold, away                  -- it stands; off by the rules, nowhere in particular

  -- ---------------------------------------------------------------- somebody in cuffs is taken to the back seat
  -- The officer steps behind them, both set off together, he stays a step behind them all the way, opens the back door, they get in, and he
  -- shuts it. Called four times a second with S, which the caller keeps: S.step says how far it is ("close", "walk", "door", "in"),
  -- S.helped that they were put onto the seat. Answers "no" when nothing helped.
  -- What did not work (seen on 2026-12-23): the task to get in alone made you RUN there, 5.5 m/s, he came after you. A task to follow at an
  -- offset stops and starts again, and held at your walk he never caught up: 8.7 m behind. A task given anew every five seconds stops the
  -- walk each time. So both get the same way once, and only the pace is steered, in every frame (steer).
  local HANDLE = 3000                            -- ms he has for it once he stands at the handle
  local BEHIND, DOOR_MOST, IN_MOST = 0.85, 7000, 7000      -- metres; ms until the door is open; ms until they sit
  local function ahead(a, b, way) local p, q = pos(a), pos(b) return (p.x - q.x) * way.x + (p.y - q.y) * way.y end
  local function between(v, low, high) return math.max(low, math.min(high, v)) end
  local function gait(p, blend, rate, wanted)
    n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, blend)
    if wanted then n("TASK::SET_PED_DESIRED_MOVE_BLEND_RATIO", p, blend) end
    n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, rate)
  end
  function unpace()                              -- both walk and run as they like again: the most of the pace stayed at a walk, and you could not run when you were let go (2026-12-29)
    local o = pace
    pace = nil
    for _, p in ipairs(o and {o.p, o.cop} or {}) do
      if alive(p) then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, 3.0) n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, 1.0) end
    end
  end
  local function steer()
    if not pace then return end
    local p, cop, s = pace.p, pace.cop, pace.s
    if not alive(p) or not alive(cop) or carOf(p) then return unpace() end
    n("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", cop, p, true)       -- so close together one would push the other
    if s.step == "close" then return gait(cop, 1.4, 1.0) end
    if s.step ~= "walk" then gait(p, 1.0, 1.0) return gait(cop, 1.4, 1.0) end
    local a, b = pos(p), s.to
    local d = flat(a, b)
    if pace.walk then                            -- the way to a house has corners: what is in front is where you look
      local h = n("ENTITY::GET_ENTITY_HEADING", p) or 0
      s.way = {x = -math.sin(h), y = math.cos(h)}
    elseif d > 0.8 then s.way = {x = (b.x - a.x) / d, y = (b.y - a.y) / d} end
    -- How far he is behind his place. In front of you the distance is no arrears: he hurried on the further he was ahead (2026-12-30).
    local by = ahead(p, cop, s.way)
    local late = (by < -0.3 and by or math.max(by, flat(a, pos(cop)) - 0.3)) - BEHIND
    gait(p, late > 2.5 and 0.6 or 1.0, between(1.0 - (late - 0.5) * 0.25, 0.85, 1.0), true)     -- they wait for him a little
    gait(cop, between(1.0 + late * 0.5, 0.7, 1.9), between(1.0 + late * 0.35, 0.85, 1.15), true)
  end
  -- On foot only. "By any means" takes a parked car as well when the way is long: with 60 m to go officer and prisoner went for two strange
  -- cars first (the player, 2026-12-31). A car counts from 9999 m on here, measured on foot in question 339.
  local function go(p, to, speed) n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = to.x, y = to.y, z = to.z}, speed, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
  local function gently(p, car, seat)            -- onto the seat; for you in a short dark: you were seen jumping there (2026-12-31)
    if p ~= me() or not vh.has("dim") then return n("PED::SET_PED_INTO_VEHICLE", p, car, seat) end
    vh.dim(1, 350)
    vh.after(450, function()
      if alive(p) and there(car) and carOf(p) ~= car then n("PED::SET_PED_INTO_VEHICLE", p, car, seat) end
      vh.after(350, function() vh.dim(0, 500) end)
    end)
  end
  function M.lead(u, i, p, now, s)
    local cop = u.crew[i]
    if not s.step then
      for _, seat in ipairs({2, 1}) do           -- the back door that is nearer; they wait beside the wheel, clear of the door
        local free = n("VEHICLE::IS_VEHICLE_SEAT_FREE", u.car, seat)
        local to = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", u.car, {x = seat == 1 and -1.6 or 1.6, y = -1.9, z = 0.0}) or pos(u.car)
        local d = flat(pos(p), to)
        if not s.to or free and (not s.free or d < s.far) then s.seat, s.to, s.far, s.free = seat, to, d, free end
      end
      local a, d = pos(p), math.max(0.1, s.far)
      s.way = {x = (s.to.x - a.x) / d, y = (s.to.y - a.y) / d}
      s.step, s.begun, s.since, s.gap, s.top, s.halts = "close", now, now, 0, 0, 0
      n("VEHICLE::SET_VEHICLE_DOORS_LOCKED", u.car, 1)      -- else neither his hand nor ours opens the back door
      s.back = {x = a.x - s.way.x * BEHIND, y = a.y - s.way.y * BEHIND, z = a.z}
      n("TASK::CLEAR_PED_TASKS", p, false, false)
      n("TASK::TASK_TURN_PED_TO_FACE_COORD", p, {x = s.to.x, y = s.to.y, z = s.to.z}, 4000)
      go(cop, s.back, 1.4)
      pace = {unit = u, p = p, cop = cop, s = s}
      return
    end
    if s.step == "close" then
      if now - s.since < 900 or flat(pos(cop), s.back) > 0.9 and now - s.since < 4500 then return end
      s.near = flat(pos(cop), pos(p))
      s.step, s.since, s.most, s.told, s.toldCop = "walk", now, 6000 + s.far * 1100, now, now
      go(p, s.to, 1.0)
      go(cop, s.to, 1.0)
      return
    end
    if s.step == "walk" then
      local d, fast, his = flat(pos(p), s.to), n("ENTITY::GET_ENTITY_SPEED", p) or 0, n("ENTITY::GET_ENTITY_SPEED", cop) or 0
      local gap = flat(pos(cop), pos(p))
      if fast < 20 then s.top = math.max(s.top, fast) end
      s.gap = math.max(s.gap, gap)
      if d < 1.0 or now - s.since > s.most then
        log("%s: led to the back door: %.0f m in %.1f s, at most %.1f m/s, %d halts, the officer %.1f m away at first, never more than %.1f m, %.1f m left", u.name, s.far, (now - s.since) / 1000,
          s.top, s.halts, s.near, s.gap, d)
        s.step, s.since = "door", now
        n("TASK::TASK_STAND_STILL", p, 6000)
        n("TASK::TASK_OPEN_VEHICLE_DOOR", cop, u.car, 5000, s.seat, 1.0)
        return
      end
      -- Told again only when somebody really stands: each order anew is a halt of its own.
      for _, q in ipairs({p, cop}) do             -- whoever sits in a strange car all the same gets out again
        local other = carOf(q)
        if other and other ~= u.car and now - (s.outAt or 0) > 2500 then
          s.outAt, s.told, s.toldCop = now, now - 1000, now - 1000
          log("%s: %s got into a strange car on the way, out again", u.name, q == p and "you" or "the officer")
          n("TASK::TASK_LEAVE_ANY_VEHICLE", q, 0, 0)
        end
      end
      if fast > 0.8 then s.going = true
      elseif fast < 0.3 and s.going then
        s.going, s.halts = false, s.halts + 1
        local at = pos(p)                          -- 2026-12-28: once in two walks of three, about two seconds, and nobody knew where
        log("%s: you stand on the way to the door: at %.1f %.1f %.1f, %.1f s on the way, %.1f m to go, the officer %.1f m away at %.1f m/s, last told %.1f s ago", u.name, at.x, at.y, at.z,
            (now - s.since) / 1000, d, gap, his, (now - s.told) / 1000)
      end
      if fast < 0.3 and now - s.told > 1800 then s.told = now go(p, s.to, 1.0) end
      if his < 0.3 and gap > 1.6 and now - s.toldCop > 1800 then s.toldCop = now go(cop, s.to, 1.0) end
      return
    end
    if s.step == "door" then
      local handle = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", u.car, {x = s.seat == 1 and -1.3 or 1.3, y = -0.9, z = 0.0}) or pos(u.car)
      local open, d = n("VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN", u.car, s.seat + 1), flat(pos(cop), handle)
      if d < 1.1 then s.there = s.there or now end
      -- He opens it, and you get in only once it is open: before, you opened it yourself in your cuffs (2026-12-29).
      if not open and not s.ours and now - s.since < DOOR_MOST and not (s.there and now - s.there > HANDLE) then return end
      if not open and not s.ours then s.ours = now n("VEHICLE::SET_VEHICLE_DOOR_OPEN", u.car, s.seat + 1, false, false) return end
      if not open and now - s.ours < 1500 then     -- once more, at once instead of with a swing
        if not s.again and now - s.ours > 700 then s.again = true n("VEHICLE::SET_VEHICLE_DOOR_OPEN", u.car, s.seat + 1, false, true) end
        return
      end
      if not open and not s.other then            -- it stays shut: the door on the other side, if that seat is free
        s.other = true
        local seat = s.seat == 1 and 2 or 1
        log("%s: the back door %d stays shut, its lock %s; the other side", u.name, s.seat + 1, tostring(select(2, try("VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS", u.car))))
        if n("VEHICLE::IS_VEHICLE_SEAT_FREE", u.car, seat) == true then
          s.seat, s.to = seat, n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", u.car, {x = seat == 1 and -1.6 or 1.6, y = -1.9, z = 0.0}) or s.to
          s.far = flat(pos(p), s.to)
          s.step, s.since, s.most, s.told, s.toldCop, s.ours, s.again, s.there = "walk", now, 12000, now, now, nil, nil, nil
          go(p, s.to, 1.0) go(cop, s.to, 1.0)
          return
        end
      end
      log("%s: the back door is %s after %.1f s, %s, the officer %.1f m from it", u.name, open and "open" or "NOT open", (now - s.since) / 1000, s.ours and "by us" or "by him", d)
      s.step, s.since = "in", now
      M.face(u, i, p)
      n("TASK::TASK_ENTER_VEHICLE", p, u.car, 9000, s.seat, 1.0, 1)
      return
    end
    if now - s.since > IN_MOST and not s.helped then s.helped = true; gently(p, u.car, s.seat) end
    if now - s.since > IN_MOST * 2 then return "no" end
  end
  -- On foot to a place, he a step behind (ownarrest.lua, to the station). Called four times a second; walked() is the end of it.
  function M.walk(u, i, p, to, now)
    local cop = u.crew[i]
    local s = pace and pace.walk and pace.s
    if not s then
      local a = pos(p)
      local d = math.max(0.1, flat(a, to))
      s = {step = "walk", to = to, way = {x = (to.x - a.x) / d, y = (to.y - a.y) / d}, told = now, toldCop = now}
      pace = {unit = u, p = p, cop = cop, s = s, walk = true}
      n("TASK::CLEAR_PED_TASKS", cop, false, false)
      go(p, to, 1.0)
      return go(cop, to, 1.0)
    end
    if (n("ENTITY::GET_ENTITY_SPEED", p) or 0) < 0.3 and now - s.told > 1800 then s.told = now go(p, to, 1.0) end
    -- He stays at your side: ahead of you or away from you he comes back first, and only then goes on.
    local gap = flat(pos(cop), pos(p))
    if now - s.toldCop > 1200 and (gap > 2.4 or gap > 1.2 and ahead(p, cop, s.way) < -1.0) then
      s.toldCop, s.fetch = now, true
      n("TASK::TASK_GO_TO_ENTITY", cop, p, -1, 0.9, 1.4)
    elseif s.fetch and gap < 1.5 and ahead(p, cop, s.way) > -0.3 then s.fetch, s.toldCop = false, now go(cop, to, 1.0)
    elseif not s.fetch and (n("ENTITY::GET_ENTITY_SPEED", cop) or 0) < 0.3 and gap > 1.6 and now - s.toldCop > 1800 then s.toldCop = now go(cop, to, 1.0) end
  end
  function M.walked() if pace and pace.walk then unpace() end end
  function M.led(u, s)                           -- they sit: the door is shut, everybody walks as they like again
    if s.seat and there(u.car) then n("VEHICLE::SET_VEHICLE_DOOR_SHUT", u.car, s.seat + 1, false) end
    unpace()
    for _, p in ipairs(u.crew) do if alive(p) then n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, 1.0) end end
  end
  vh.on_frame(steer)
  function M.reaches(p, most) return p ~= nil and road(p, most or REACH) ~= nil end      -- asked before anybody hears that one is on its way
  function M.can() return vh.has("road_near") and vh.has("release") and vh.has("spawn_vehicle") end
  function M.send(o)
    local u = {state = "making", start = vh.ticks(), crew = {}, walkAt = {}, near = 150, away = 280, park = 14, reach = 2.6, speed = 21.0, count = 2}
    for k, v in pairs(o) do u[k] = v end
    units[#units + 1] = u
    timer = timer or vh.every(250, tick)
    vh.after(0, function() if u.state == "making" then build(u) end end)
    return u
  end
  function M.pose(u, i, what)                    -- crew member i kneels ("kneel"), holds a hose ("hose") or stops it (nil)
    local p = u.crew[i]
    if not alive(p) then return end
    if what then n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, POSE[what], 0, true, 0, -1.0, false) else n("TASK::CLEAR_PED_TASKS", p, true, false) end
  end
  function M.face(u, i, e) if alive(u.crew[i]) then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", u.crew[i], e, 1500, 0.0, 0.0, 0.0) end end
  function M.faceTo(u, i, at) if alive(u.crew[i]) then n("TASK::TASK_TURN_PED_TO_FACE_COORD", u.crew[i], {x = at.x, y = at.y, z = at.z}, 1500) end end
  function M.join(u)                             -- the one at the wheel helps on foot from now on
    if u.whole or not alive(u.driver) then return false end
    join(u)
    n("TASK::TASK_LEAVE_ANY_VEHICLE", u.driver, 0, 0)
    return true
  end
  M.over, M.back = over, function(u) if u.state ~= "gone" and u.state ~= "making" then homeward(u) else over(u, "called off") end end
  function M.stop() for i = #units, 1, -1 do over(units[i], "switched off") end end
  return M
end
