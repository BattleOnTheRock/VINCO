-- Hospital, the ambulance: a vehicle with its driver and two medics. It is placed on a road out of your sight, drives to somebody hurt, the
-- medics get out and look after them, the hurt one gets in at the back, the medics get in as well, and it drives to the hospital.
--   making > driving > out > walking > working > back > riding > gone      holding: out, and waiting beside the vehicle until it is safe
-- The way of the vehicle and of its crew is that of the crews of City services, seen working in the game on 2026-12-22 and 2026-12-23. New
-- here and not seen yet: how many seats an ambulance has, which of its doors belong to them, and how it looks when somebody hurt gets in.
-- The log says what came of each. Everything spawned has one way out: over(). HEADINGS: the game's are radians, vh.road_near gives degrees.

return function(vh, H)
  local n, S = H.n, H.S
  local function log(...) H.log(string.format(...)) end
  local RUSH, CALM = 1074528293, 786603          -- driving styles: past the traffic and red lights; with somebody on board, by the rules
  local KNEEL = 0x0E726ECF                       -- the scenario kneel_inspect_ground
  local COT, BESIDE = "prop_am_gurney_01a", 0.8  -- the stretcher that stands in our hall as well; metres from the middle of who lies there
  local PATIENCE = 100                           -- seconds on the road, then it has failed
  -- How far from a road somebody may be: the medics run that in half a minute. It was 90: on 2026-12-27 the ambulance was made for somebody
  -- further away than that, and in the same moment there was "no road to you".
  local REACH = 180
  local units, timer = {}, nil
  local M                                        -- what main.lua gets; the steps below use some of it
  local wheels = load(vh.read_file("wheels.lua"), "=wheels")()(vh, function(...) return n(...) end)      -- does it stand, and does it roll
  local walker                                   -- somebody hurt on the way to the back door: held at a walk in every frame

  local function ent(e) return e ~= nil and e ~= 0 and e or nil end
  local function me() return ent(n("PLAYER::PLAYER_PED_ID")) end
  local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) end
  local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
  local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function carOf(p) return ent(n("PED::GET_VEHICLE_PED_IS_USING", p, false)) end
  local function try(name, ...) return pcall(n, name, ...) end    -- something nice to have: this build may lack it
  local function sees(p) return vh.has("world_to_screen") and vh.world_to_screen(p.x, p.y, p.z + 1) ~= nil end

  -- Lights and siren: "loud" on the way, "quiet" (lights only) at the place, "off". The game's driver can switch them off again, so they are
  -- given once more every two seconds on the way.
  local function siren(u, mode)
    if not there(u.car) then return end
    local on = mode ~= "off"
    try("VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", u.car, on)
    try("VEHICLE::_0xBF8DB1700AE93DC1", u.car, on)            -- the siren itself
    try("VEHICLE::_0x1B9107B9A2DDFF65", u.car, on)            -- the light bar
    try("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", u.car, mode ~= "loud")
    try("AUDIO::SET_SIREN_WITH_NO_DRIVER", u.car, on)
    u.mode, u.sirenAt = mode, vh.ticks()
  end

  -- ---------------------------------------------------------------- roads
  local function road(p, most)                   -- the nearest one, with its way in radians
    local r, degrees = vh.road_near({x = p.x, y = p.y, z = p.z}, most)
    if not r or flat(r, p) > most then return nil end
    return {x = r.x, y = r.y, z = r.z}, math.rad(degrees or 0)
  end
  -- Where it begins (build), and where it goes on when it is stuck (closer): S.approach of stage.lua, on a lane that leads to the goal. Each try
  -- hears what the one before got (u.last) and takes another way.

  -- ---------------------------------------------------------------- standing and driving
  local function loose(u)                        -- the vehicle may roll again
    if not u.fixed then return end
    u.fixed = false
    if there(u.car) then n("ENTITY::FREEZE_ENTITY_POSITION", u.car, false) end
  end
  local function hold(u)                         -- brought to a halt, then fixed to its place: else it creeps on while people get in
    if not u.held then u.held = true; n("TASK::CLEAR_PED_TASKS", u.driver, false, false) end
    if u.fixed then return end
    if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) > 0.3 then n("VEHICLE::BRING_VEHICLE_TO_HALT", u.car, 5.0, 2, false, false)
    else u.fixed = true; n("ENTITY::FREEZE_ENTITY_POSITION", u.car, true) end
  end
  local function driveTo(u, to, style)
    loose(u)
    u.held = false
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", u.driver, u.car, {x = to.x, y = to.y, z = to.z}, u.speed, 1, 0, style, 6.0, -1.0)
    try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", u.driver, style)
    try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, u.speed)
  end
  local function drive(u)                        -- to the one who is hurt
    local goal = u.goal()
    u.to = goal and road(goal, REACH)
    if not u.to then return false end
    u.toFor, u.slow, u.taskAt = goal, false, vh.ticks()
    driveTo(u, u.to, RUSH)
    return true
  end
  local function closer(u)                       -- it is stuck somewhere: onto a road near the goal, never before your eyes
    if (u.moved or 0) >= 2 then return false end
    local to = u.goal()
    if u.to and flat(u.to, to) > 60 then to = u.to end      -- the road is far from them: near the end of the way, not near them
    local at, way, seen, got = S.approach(to, 40, 90, u.last)
    local c = pos(u.car)
    if not at or seen or sees(c) and me() and flat(c, pos(me())) < 150 then return false end
    u.moved, u.last = (u.moved or 0) + 1, got
    loose(u)
    n("ENTITY::SET_ENTITY_COORDS", u.car, {x = at.x, y = at.y, z = at.z + 0.5}, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", u.car, way)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", u.car, true, 0, false)
    wheels.wake(u.car)
    local left = flat(at, u.goal())
    if left < 75 then u.park = math.max(u.park, left - 6) end      -- near enough: it stops here and the medics walk
    log("the ambulance is stuck: put onto a road %.0f m from the goal", left)
    return true
  end

  -- ---------------------------------------------------------------- the end, whatever happened
  local function over(u, why)
    if u.state == "gone" then return end
    local was = u.state
    log("the ambulance: %s after %.0f s (it was %s)", why or "done", (vh.ticks() - u.start) / 1000, was)
    u.state = "gone"
    if u.cot and there(u.cot) then vh.delete(u.cot) end
    u.cot = nil
    for i = #units, 1, -1 do if units[i] == u then table.remove(units, i) end end
    if #units == 0 and timer then vh.cancel(timer); timer = nil end
    if walker and walker.unit == u then walker = nil end
    if u.mark then vh.marker_remove(u.mark); u.mark = nil end
    for _, p in ipairs(u.crew) do
      if alive(p) then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
        if carOf(p) ~= u.car then n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
      end
      if there(p) then vh.release(p) end
    end
    siren(u, "off")
    loose(u)
    if alive(u.driver) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", u.driver, false)
      if there(u.car) and carOf(u.driver) == u.car then
        if not u.kept then n("TASK::TASK_VEHICLE_DRIVE_WANDER", u.driver, u.car, 14.0, CALM, false) end      -- kept: you still sit in it
      else n("TASK::TASK_WANDER_STANDARD", u.driver, 10.0, 0) end
    end
    if there(u.driver) then vh.release(u.driver) end
    if there(u.car) then vh.release(u.car) end
    if u.ended then u.ended(why, was) end
  end

  -- ---------------------------------------------------------------- the medics on foot
  local function walk(u, i, to, body)            -- to: a place; body: somebody to go to instead
    local p = u.crew[i]
    local pace = flat(pos(p), to) > 8 and 3.0 or 1.0      -- measured on 2026-12-26: 3 runs (7 m/s), 2 only walks (1.6 to 1.9); the last metres at a walk
    if body then n("TASK::TASK_GO_TO_ENTITY", p, body, -1, 1.4, pace)
    else n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = to.x, y = to.y, z = to.z}, pace, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
    u.walkAt[i] = vh.ticks()
  end
  local function left(u) local c = 0 for _, p in ipairs(u.crew) do if alive(p) then c = c + 1 end end return c end
  local homeward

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
    if (u.changed or 0) >= 2 or sees(c) and me() and flat(c, pos(me())) < 150 then return false end
    u.changing, u.changed = true, (u.changed or 0) + 1
    vh.after(0, function()
      local function gone() return u.state ~= "driving" end
      local at, way, seen, got = S.approach(u.to or u.goal(), u.near, u.away, u.last)
      local car, make
      if at and not seen then
        wheels.await(at, 2000, gone)
        local who = {{u.driver, -1}}
        for i, p in ipairs(u.crew) do who[#who + 1] = {p, i - 1} end
        if not gone() then car, make = wheels.other(u.make, u.changed >= 2 and u.cars or nil, at, way, who, gone) end
      end
      if car then
        local old = u.car
        u.car, u.last, u.fixed, u.held, u.make, u.model = car, got, false, false, make, make[1]
        u.seats = n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0
        if there(old) then vh.delete(old) end
        if u.mark then vh.marker_remove(u.mark); u.mark = nil end
        u.pin()
        local stands = wheels.down(car, at, way)
        u.start, u.best, u.again = vh.ticks(), nil, nil
        log("the ambulance does not roll: another %s put %.0f m from the goal, %s", u.model, u.goal() and flat(at, u.goal()) or -1, stands and "on its wheels" or "NOT on its wheels")
        if not gone() then drive(u) end
      else log("the ambulance does not roll, and there is no place for another one") end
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
    if now - (u.sirenAt or 0) > 2000 then siren(u, "loud") end
    if (flat(u.toFor, goal) > 40 and now - u.taskAt > 3000) or carOf(u.driver) ~= u.car then
      if carOf(u.driver) ~= u.car then return over(u, "its driver is gone") end
      if not drive(u) then return over(u, "no road to you") end
      u.best = nil
    end
    local park = u.waits and u.waits() or 0        -- not safe there yet: it stops further away
    if d < math.max(u.park, park) or u.far < math.max(u.park, park) then
      hold(u)
      u.heldAt = u.heldAt or now
      if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) < 0.6 or now - u.heldAt > 5000 then u.state, u.since = "out", now end
      return
    end
    u.heldAt = nil
    local still = wheels.stands(u, now, function(text) log("the ambulance: %s", text) end)
    if still == "wake" then
      log("the ambulance has not moved: woken, and told to drive once more: %s", how(u, now))
      wheels.wake(u.car)
      drive(u)
    elseif still == "other" and change(u) then return end
    if now - (u.saidAt or u.start) > 5000 then u.saidAt = now log("the ambulance drives: %s", how(u, now)) end
    if d < 45 and not u.slow then u.slow = true; try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, 8.0) end
    if not u.best or d < u.best - 4 then u.best, u.bestAt, u.again = d, now, nil end
    if now - u.bestAt > 9000 then                -- no nearer for nine seconds
      if u.far < 60 then u.park = u.far + 5 return end            -- near enough to walk
      log("the ambulance: no nearer: %s", how(u, now))
      u.bestAt = now
      if u.best < 60 then u.park = math.max(u.park, u.best + 10) end      -- it drives past again and again: next time it stops there
      if not u.again then u.again = true; drive(u)
      elseif closer(u) then u.best = nil; drive(u) end
    end
    if now - u.start > PATIENCE * 1000 then
      if closer(u) then u.start, u.best = now - (PATIENCE - 30) * 1000, nil; drive(u) return end
      over(u, "it does not get through")
    end
  end
  function STEP.out(u, now)
    hold(u)
    if u.mode == "loud" then siren(u, "quiet") end
    local inside = 0
    for i, p in ipairs(u.crew) do
      if alive(p) and carOf(p) then
        inside = inside + 1
        if now - (u.walkAt[i] or -9999) > 5000 then u.walkAt[i] = now; n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
      end
    end
    if inside == 0 then u.state, u.since, u.walkAt = u.waits and u.waits() and "holding" or "walking", now, {} return end
    if now - u.since > 14000 then over(u, "the medics do not get out") end
  end
  function STEP.holding(u, now)                  -- beside the vehicle, looking at the place
    hold(u)
    if not u.goal() then return over(u, "called off") end
    if not u.waits() then u.state, u.since, u.walkAt = "walking", now, {} return end
    if now - (u.looked or 0) > 15000 then
      u.looked = now
      for i, p in ipairs(u.crew) do
        local _, body = u.place(i, u)
        if alive(p) and body then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, body, 1500, 0.0, 0.0, 0.0) end
      end
    end
    if now - u.since > 300000 then over(u, "it does not get safe there") end
  end
  -- It begins again while they walk over or kneel there: back beside the vehicle, and once more from there when it is safe. u.pulled: the case hears it.
  local function pullBack(u, now)
    if not u.waits or not u.waits() then return false end
    log("not safe any more: the medics go back to their ambulance")
    M.fold(u)
    u.cotTried = nil
    for i, p in ipairs(u.crew) do
      M.kneel(u, i)
      local at = alive(p) and n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", u.car, {x = i == 1 and 2.2 or -2.2, y = -1.5, z = 0.0})
      if at then n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = at.x, y = at.y, z = at.z}, 3.0, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
    end
    u.state, u.since, u.walkAt, u.workAt, u.looked = "holding", now, {}, nil, now
    if u.pulled then u.pulled() end
    return true
  end
  function STEP.walking(u, now)
    hold(u)
    if pullBack(u, now) then return end
    if u.bed and u.bed() then M.bed(u) end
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
    if now - u.since > 45000 + (u.to and u.goal() and flat(u.to, u.goal()) or 0) * 200 then over(u, "the medics do not reach the place") end
  end
  function STEP.working(u, now)
    hold(u)
    if pullBack(u, now) then return end
    local dt = math.min(0.6, (now - (u.workAt or now)) / 1000)
    u.workAt = now
    local r = u.work(u, now, dt)                 -- "again": walk to the place once more; "ride": back in, and off; "home": they leave
    if u.state ~= "working" then return end
    if r == "again" then u.state, u.since, u.walkAt = "walking", now, {}
    elseif r then u.home = r == "home"; homeward(u) end
  end
  function STEP.back(u, now)
    hold(u)
    local out = 0
    for i, p in ipairs(u.crew) do
      if alive(p) and carOf(p) ~= u.car then
        out = out + 1
        if now - (u.walkAt[i] or -9999) > 6000 then u.walkAt[i] = now; n("TASK::TASK_ENTER_VEHICLE", p, u.car, 15000, i - 1, 1.5, 1) end
      end
    end
    if out == 0 and now - u.since > 1000 or now - u.since > 20000 then
      if u.home then return over(u) end
      for i, p in ipairs(u.crew) do if alive(p) and carOf(p) ~= u.car then n("PED::SET_PED_INTO_VEHICLE", p, u.car, i - 1) end end
      try("VEHICLE::SET_VEHICLE_DOORS_SHUT", u.car, false)
      u.state, u.since, u.held = "riding", now, false
    end
  end
  function STEP.riding(u, now)                   -- where to and what comes then is main.lua's: u.aboard, four times a second
    if carOf(u.driver) ~= u.car then return over(u, "its driver is gone") end
    if u.mode ~= "off" and now - (u.sirenAt or 0) > 2000 then siren(u, u.mode) end
    u.aboard(u, now)
  end
  function homeward(u)
    M.fold(u)
    u.state, u.since, u.walkAt = "back", vh.ticks(), {}
    for _, p in ipairs(u.crew) do if alive(p) then n("TASK::CLEAR_PED_TASKS", p, true, false) end end
  end

  local function tick()
    if vh.has("paused") and vh.paused() then return end
    local now = vh.ticks()
    for i = #units, 1, -1 do
      local u = units[i]
      if u and u.state ~= "making" and not u.changing then
        if not there(u.car) then over(u, "the vehicle is gone")
        elseif not alive(u.driver) then over(u, "the driver is hurt")
        elseif left(u) == 0 then over(u, "the medics are hurt")
        else STEP[u.state](u, now) end
      end
    end
  end

  -- ---------------------------------------------------------------- placing it, in a timer: the game takes a moment for each of them
  local function build(u)
    local goal = u.goal()
    local at, way, seen
    if goal and not road(goal, REACH) then return over(u, "no road within " .. REACH .. " m of you") end      -- before anything is made
    if goal then at, way, seen, u.last = S.approach(goal, u.near, u.away) end
    if not at then return over(u, "no road near you") end
    local function gone() return u.state == "gone" end
    if not wheels.await(at, 4000, gone) and not gone() then      -- the ground there is not loaded: is it somewhere else?
      local at2, way2, seen2, got = S.approach(goal, u.near, u.away, u.last)
      if at2 and wheels.await(at2, 2000, gone) then at, way, seen, u.last = at2, way2, seen2, got
      else log("the game has not loaded the ground there yet, the ambulance begins there all the same") end
    end
    if gone() then return end
    local car, model, look
    for round = 1, 3 do                          -- the game refuses a vehicle now and then
      for _, m in ipairs(u.cars) do
        local key = vh.find_model(m[1])
        car, model, look = key and ent(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, way)), m[1], m[2]
        if u.state == "gone" then if car then vh.delete(car) end return end      -- called off while the game made it
        if car then u.make = m break end
      end
      if car or round == 3 then break end
      vh.wait(1500)
      if u.state == "gone" then return end
    end
    if not car then return over(u, "no vehicle could be placed") end
    u.car, u.model = car, model
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
    u.seats = n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0
    local most = math.min(2, math.max(1, u.seats - 1))      -- one seat stays free for the hurt one, as long as there are two
    for seat = -1, most - 1 do
      vh.wait(150)
      if u.state == "gone" then return end
      if not there(car) then return over(u, "the vehicle is gone") end
      local p
      for i = 0, #u.people - 1 do
        local key = vh.find_model(u.people[(seat + 1 + i) % #u.people + 1])
        p = key and ent(vh.spawn_ped(key, {x = at.x + 2, y = at.y + 2, z = at.z + 0.6}, way))
        if u.state == "gone" then if p then vh.delete(p) end return end
        if p then break end
      end
      if p then
        n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
        n("PED::SET_PED_INTO_VEHICLE", p, car, seat)
        if seat == -1 then u.driver = p else u.crew[#u.crew + 1] = p end
      elseif seat == -1 then break end
    end
    if not u.driver or #u.crew == 0 then return over(u, "no medics could be placed") end
    n("PED::SET_DRIVER_ABILITY", u.driver, 1.0)
    n("PED::SET_DRIVER_AGGRESSIVENESS", u.driver, 0.5)
    local stands = wheels.down(car, at, way)
    if gone() then return end
    if not there(car) then return over(u, "the vehicle is gone") end
    if look then try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, look) end      -- its livery and light bar
    u.state, u.since = "driving", vh.ticks()
    function u.pin()
      if not vh.has("marker_add_for") then return end
      u.mark = vh.marker_add_for(u.car, "friendly")
      if u.mark then vh.marker_name(u.mark, u.name); vh.marker_colour(u.mark, "green") end
    end
    u.pin()
    if not u.goal() then return over(u, "called off") end      -- who was to be helped may be gone since: making the crew takes a second or more
    if not drive(u) then return over(u, "no road to you") end
    log("%s with a driver and %d medics placed %.0f m away (%s), %d passenger seats, %s", model, #u.crew, flat(at, goal), seen and "in view" or "out of view", u.seats, stands and "on its wheels" or "NOT on its wheels")
  end

  M = {me = me, there = there, alive = alive, pos = pos, flat = flat, road = road, carOf = carOf, siren = siren, halt = hold, over = over}
  function M.busy() return #units > 0 end
  function M.reaches(p) return road(p, REACH) ~= nil end
  function M.can() return vh.has("road_near") and vh.has("release") and vh.has("spawn_vehicle") end
  -- o: name, cars ({model, look} each), people (model names); goal() -> where to; place(i, u) -> a place, somebody to go to;
  -- work(u, now, dt), see STEP.working; aboard(u, now), see STEP.riding; ended(why, was): the last word, whatever happened
  function M.send(o)
    local u = {state = "making", start = vh.ticks(), crew = {}, walkAt = {}, seats = 0, near = 150, away = 280, park = 13, reach = 2.6, speed = 21.0}
    for k, v in pairs(o) do u[k] = v end
    units[#units + 1] = u
    timer = timer or vh.every(250, tick)
    vh.after(0, function() if u.state == "making" then build(u) end end)
    return u
  end
  -- The same crew for somebody else: true when it can. On the road it drives on to them; here already, the medics walk over.
  function M.turnTo(u)
    if u.state ~= "driving" and u.state ~= "out" and u.state ~= "walking" and u.state ~= "holding" and u.state ~= "working" then return u.state == "making" end
    if u.state == "working" or u.state == "walking" then
      for _, p in ipairs(u.crew) do if alive(p) then n("TASK::CLEAR_PED_TASKS", p, true, false) end end
      u.state = "walking"
    end
    u.start, u.since, u.walkAt, u.workAt, u.best = vh.ticks(), vh.ticks(), {}, nil, nil
    return true
  end
  local through                                  -- {car, list, till}: the ones that block the ride
  vh.on_frame(function()
    local t = through
    if not t then return end
    if vh.ticks() > t.till or not there(t.car) then through = nil return end
    for _, v in ipairs(t.list) do if there(v) then n("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", t.car, v, true) end end
  end)
  function M.go(u, to) u.speed = math.min(u.speed, 15.0) driveTo(u, to, CALM) end      -- with somebody hurt in the back: no racing
  -- It stands on the way. On 2026-12-29 it stood for over a minute on a free road, and the same order given anew every twelve seconds did not help.
  -- step 1: woken, and it may drive past what is in its way; 2: a little back first; 3: a push ahead. Then from the beginning.
  function M.again(u, to, step)
    local k = (step - 1) % 3 + 1
    log("the ambulance stands: %s; now: %s", wheels.state(u.car, u.driver), k == 1 and "woken, a freer way of driving" or k == 2 and "a little back" or "a push ahead")
    loose(u)
    wheels.wake(u.car)
    local at, some = pos(u.car), {}              -- whatever stands around it: for twenty seconds it drives through them
    for _, v in ipairs(vh.has("nearby_vehicles") and vh.nearby_vehicles(16, 12) or {}) do if v ~= u.car and there(v) and flat(pos(v), at) < 16 then some[#some + 1] = v end end
    through = #some > 0 and {car = u.car, list = some, till = vh.ticks() + 20000} or nil
    if through then log("%d vehicles are in the way: it gets past them", #some) end
    if k == 2 then try("VEHICLE::SET_VEHICLE_FORWARD_SPEED", u.car, -4.0, false) elseif k == 3 then try("VEHICLE::SET_VEHICLE_FORWARD_SPEED", u.car, 5.0, false) end
    vh.after(k == 2 and 1200 or 0, function() if u.state ~= "gone" and alive(u.driver) and there(u.car) and not u.held then driveTo(u, to, RUSH) end end)
  end
  function M.kneel(u, i, on)
    local p = u.crew[i]
    if not alive(p) then return end
    if not on and u.tend then u.tend[i] = nil end
    if on then n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, KNEEL, 0, true, 0, -1.0, false) else n("TASK::CLEAR_PED_TASKS", p, true, false) end
  end
  -- Beside the chest and looking at them: on 2026-12-30 they knelt where they had stopped, up to two and a half metres off and turned away.
  -- true once this one kneels. The game's headings are radians: 0 is north, and they grow to the left.
  function M.tend(u, i, e, now)
    local p = u.crew[i]
    if not alive(p) or not there(e) then return true end
    u.tend = u.tend or {}
    local t, at, q = u.tend[i], pos(e), pos(p)
    if not t then
      local a = math.atan(q.y - at.y, q.x - at.x)
      for k, o in pairs(u.tend) do if k ~= i and math.cos(o.a - a) > 0.2 then a = o.a + math.pi end end      -- the other side is free
      t = {a = a, since = now, to = {x = at.x + math.cos(a) * BESIDE, y = at.y + math.sin(a) * BESIDE, z = at.z}}
      u.tend[i] = t
      n("TASK::CLEAR_PED_TASKS", p, true, false)
      n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, t.to, 1.0, nil, false, 0, -1.0)
    end
    if t.down then return true end
    if flat(q, t.to) > 0.35 and now - t.since < 4000 then return false end
    t.down = now
    n("TASK::CLEAR_PED_TASKS", p, true, false)
    n("ENTITY::SET_ENTITY_HEADING", p, math.atan(q.x - at.x, at.y - q.y))
    M.kneel(u, i, true)
    log("medic %d kneels %.1f m from them", i, flat(q, at))
    return true
  end
  -- The stretcher: the second medic pushes it from the back of the vehicle to whoever lies there, and it stays beside them until they are lifted.
  function M.bed(u)
    if u.cot or u.cotTried then return end
    u.cotTried = true
    local p = u.crew[2] or u.crew[1]
    vh.after(0, function()
      local key = vh.has("spawn_object") and vh.find_model(COT)
      local from = key and there(u.car) and n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", u.car, {x = 0.0, y = -5.0, z = 0.0})
      local e = from and ent(vh.spawn_object(key, from))
      if not e then return log("no stretcher: %s", key and "it could not be placed" or "its model is not there") end
      if u.state ~= "walking" or not alive(p) then vh.delete(e) return end
      u.cot, u.pusher = e, p
      n("ENTITY::ATTACH_ENTITY_TO_ENTITY", e, p, 0, {x = 0.0, y = 1.3, z = -1.0}, {x = 0.0, y = 0.0, z = 0.0}, false, false, false, false, 2)
      log("a stretcher comes along")
    end)
  end
  function M.park(u)                             -- it stands beside them
    if not there(u.cot) or not u.pusher then return end
    u.pusher = nil
    n("ENTITY::DETACH_ENTITY", u.cot, true, true)
    n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", u.cot, false, false)
    n("ENTITY::FREEZE_ENTITY_POSITION", u.cot, true)
  end
  function M.fold(u) if u.cot and there(u.cot) then vh.delete(u.cot) end u.cot, u.pusher = nil, nil end
  function M.face(u, i, e) if alive(u.crew[i]) then n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", u.crew[i], e, 1500, 0.0, 0.0, 0.0) end end

  -- ---------------------------------------------------------------- somebody hurt gets in at the back
  -- The seats behind those of the medics; taken: how many of the free ones to leave out (the second one is for who rides along).
  function M.seat(u, taken)
    for seat = #u.crew, u.seats - 1 do
      if n("VEHICLE::IS_VEHICLE_SEAT_FREE", u.car, seat) then
        if (taken or 0) == 0 then return seat end
        taken = taken - 1
      end
    end
  end
  -- Called four times a second with s, which the caller keeps. They walk to the back door and get in; who cannot, or does not get in within
  -- eight seconds, is put onto the seat. Answers "in", "full" when there is no seat, or nothing while they are on the way.
  -- The task to get in, alone and from afar, made people run (seen on 2026-12-23): so they walk there first.
  function M.board(u, p, now, s)
    if carOf(p) == u.car then
      if walker and walker.p == p then walker = nil end
      log("%s on seat %s after %.1f s%s", s.who == "you" and "you sit" or (s.who or "somebody") .. " sits", tostring(s.seat), (now - (s.begun or now)) / 1000, s.helped and ", put there" or "")
      return "in"
    end
    if not s.step then
      s.seat, s.begun, s.since = M.seat(u), now, now
      if not s.seat then return "full" end
      if s.lift then s.step = "in"; s.since = now - 8000 return end      -- they cannot walk
      local side = s.seat % 2 == 1 and -1.6 or 1.6
      s.to = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", u.car, {x = side, y = -1.9, z = 0.0}) or pos(u.car)
      s.step, s.most = "walk", 6000 + flat(pos(p), s.to) * 1100
      walker = {unit = u, p = p}
      n("TASK::CLEAR_PED_TASKS", p, false, false)
      -- "Any means" means a car as well: on 2026-12-25 you took one off the street on the way to the ambulance, and had a star for it.
      n("TASK::TASK_FOLLOW_TO_OFFSET_OF_ENTITY", p, u.car, {x = side, y = -1.9, z = 0.0}, 1.0, -1, 0.8, true, false, false, false, false)
      return
    end
    if s.step == "walk" then
      if flat(pos(p), s.to) > 1.4 and now - s.since < s.most then return end
      s.step, s.since = "in", now
      n("TASK::TASK_ENTER_VEHICLE", p, u.car, 9000, s.seat, 1.0, 1)
      return
    end
    if now - s.since > 8000 and (s.tries or 0) < 5 then
      s.tries, s.helped, s.since = (s.tries or 0) + 1, true, now - 7000
      n("PED::SET_PED_INTO_VEHICLE", p, u.car, s.seat)
    elseif (s.tries or 0) >= 5 and now - s.since > 8000 then return "full" end
  end
  function M.unboard()                           -- the pace as it was: it stayed at a walk for good (2026-12-29)
    local w = walker
    walker = nil
    if w and alive(w.p) then n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", w.p, 3.0) end
  end
  vh.on_frame(function()
    if not walker then return end
    local p = walker.p
    if not alive(p) or carOf(p) then return M.unboard() end
    n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, 1.0)
  end)

  function M.stop(why) for i = #units, 1, -1 do if units[i] then over(units[i], why or "switched off") end end end
  return M
end
