-- Police duty, the backup that comes by car (in testing, off until you want it): a patrol car with two officers from a road you do not see,
-- siren and lights on the way, to a suspect who may be on the move. Near them both get out, and from there on they are the same two
-- officers as those who come on foot: main.lua has them, arrests with them and lets them go.
--   making > driving > stopping > out > there          the car stays ours until the call is over
--   getting out   within 30 m, or when it is stuck or late (a minute) and nearer than 80 m. While the suspect drives it stays behind them
--   on foot       no road, no car, or it does not get through: H.foot(why), and main.lua sends two officers the old way
--   the end       C.over(why), the only way out: the marker, the siren, whoever still sits in it and the car. main.lua calls it whenever a
--                 call closes, and a call closes when it is handed back, you are down, a mission begins, a save is loaded or the mod stops
-- The car, its police looks and the calls for driving, siren and getting out are those of City services (crew.lua, patrol.lua), which were
-- seen in the game. Not seen yet: how it keeps up with somebody who runs. HEADINGS: the game's are radians, vh.road_near gives degrees.
return function(vh, H, S, F)                      -- H: n, drives, log(text, ...), out(list) they stand beside their car, foot(why) it does not come
  local n = H.n
  local C = {}
  -- The look 0x8BDE041C is the county's: "SHERIFF, LUMMOX COUNTY" stands on the doors (seen on 2026-12-26 and 27). Its officers are the lx ones;
  -- until then those of two cities sat in it, in one car even. What is on the other look nobody has seen yet.
  local COUNTY = {"s_m_x_lx_policeambient_00", "s_f_x_lx_policeambient_00"}
  local CARS = {{"stanierg2", 0x8BDE041C, COUNTY}, {"buffalo6", 0x845C4327}}      -- with their police looks
  local PEOPLE = {"s_m_x_ca_policeambient_00", "s_f_x_ca_policeambient_00"}
  local STYLE = H.drives.rush                      -- overtakes, does not wait at red lights
  local SPEED = 22.0
  local NEAR, WALK = 30, 80                       -- metres to the suspect: they get out; they get out when it goes no further
  local LATE, STUCK = 60000, 9000                 -- ms on the way; ms without coming nearer
  local HELP, OUT_MOST = 8000, 12000              -- ms: put out of the car; whoever sits there now stays in it
  local unit, timer
  local function try(name, ...) return pcall(n, name, ...) end    -- something nice to have: this build may lack it

  local function siren(u, mode)                   -- "loud" on the way, "quiet" (lights only) at the place, "off"
    if not S.there(u.car) then return end
    local on = mode ~= "off"
    try("VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", u.car, on)
    try("VEHICLE::_0xBF8DB1700AE93DC1", u.car, on)            -- the siren itself
    try("VEHICLE::_0x1B9107B9A2DDFF65", u.car, on)            -- the light bar
    try("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", u.car, mode ~= "loud")
    try("AUDIO::SET_SIREN_WITH_NO_DRIVER", u.car, on)
    u.sirenAt = vh.ticks()
  end

  function C.over(why)
    local u = unit
    if not u then return end
    unit = nil
    if timer then vh.cancel(timer); timer = nil end
    if u.mark then vh.marker_remove(u.mark) end
    siren(u, "off")
    for _, p in ipairs(u.crew) do                 -- only those who were not handed over
      if S.alive(p) then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
        if S.car(p) == nil then n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
        elseif p == u.driver then n("TASK::TASK_VEHICLE_DRIVE_WANDER", p, u.car, 14.0, H.drives.calm, false) end
      end
      if S.there(p) then vh.release(p) end
    end
    if S.there(u.car) then vh.release(u.car) end
    H.log("patrol car over: %s, %.0f s after it was asked (it was %s)", why or "done", (vh.ticks() - u.start) / 1000, u.state)
  end
  local function fail(why) C.over(why); H.foot(why) end

  -- A place on a road, out of your sight and free. In your sight only when there is no other, and never nearer than 100 m.
  local function place(goal)
    local me = S.me()
    local my, last, far, why = me and S.pos(me) or goal, nil, nil, "no road out of your sight"
    for _, ring in ipairs({{70, 140}, {110, 190}, {160, 260}}) do
      local at, way, _, whole = S.approach(goal, ring[1], ring[2], last)
      if at then
        last = whole
        local free, h, _, taken = F.near(at, way, 0, 40)
        local d = free and S.far(free, my)
        if not free then why = taken
        elseif d > 40 and not S.seen(free) then return free, h
        elseif d > 100 and (not far or d > far.d) then far = {at = free, way = h, d = d} end
      end
    end
    if far then return far.at, far.way end
    return nil, nil, why
  end

  local function drive(u, goal)
    local r = vh.road_near({x = goal.x, y = goal.y, z = goal.z})
    local to = r and S.far(r, goal) < 60 and r or goal
    u.goal, u.taskAt = {x = goal.x, y = goal.y, z = goal.z}, vh.ticks()
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", u.driver, u.car, {x = to.x, y = to.y, z = to.z}, SPEED, 1, 0, STYLE, 6.0, -1.0)
    try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", u.driver, STYLE)
    try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, SPEED)
  end

  local STEP = {}
  function STEP.driving(u, now)
    if not S.alive(u.driver) or S.car(u.driver) ~= u.car then return fail("its driver is gone") end
    if now - (u.sirenAt or 0) > 2000 then siren(u, "loud") end      -- the game's driver can switch it off again
    local goal = S.pos(u.target)
    local d = S.far(S.pos(u.car), goal)
    local theirs = S.car(u.target)
    local rolls = theirs ~= nil and (n("ENTITY::GET_ENTITY_SPEED", theirs) or 0) > 3
    u.far = d
    if d < WALK then u.nearAt = now end
    if not u.best or d < u.best - 3 then u.best, u.bestAt = d, now end
    local late = now - math.max(u.sent, rolls and u.nearAt or 0) > LATE      -- behind a car it is late only when it has lost them
    local stuck = now - u.bestAt > STUCK
    if not rolls and (d <= NEAR or d < WALK and (late or stuck)) then
      u.state, u.since = "stopping", now
      H.log("patrol car: %s, %.0f m to go after %.0f s", d <= NEAR and "there" or late and "late" or "stuck", d, (now - u.sent) / 1000)
      return n("VEHICLE::BRING_VEHICLE_TO_HALT", u.car, 5.0, 3, false, false)
    end
    if late and d >= WALK then return fail("it does not get through") end
    -- Its lane led away from here: 32 s at up to 22 m/s and never nearer than 74 m (2026-12-26, beside a one-way ramp). Once, unseen, it begins somewhere else.
    if stuck and d >= WALK - 10 and not u.again and not S.seen(S.pos(u.car)) then
      u.again = true
      local at, way = place(goal)
      if at and S.far(at, goal) < d + 40 then
        n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", u.car, {x = at.x, y = at.y, z = at.z + 0.6}, false, false, false, 0.0)
        n("ENTITY::SET_ENTITY_HEADING", u.car, way)
        H.log("patrol car: no nearer than %.0f m, it begins anew %.0f m away", u.best, S.far(at, goal))
        u.best, u.bestAt = nil, now
        return drive(u, goal)
      end
    end
    if stuck then u.best, u.bestAt = d, now end
    if stuck or S.far(goal, u.goal) > 12 and now - u.taskAt > 3000 then drive(u, goal) end
  end
  function STEP.stopping(u, now)
    if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) > 0.6 and now - u.since < 5000 then return end
    siren(u, "quiet")
    u.state, u.since = "out", now
    STEP.out(u, now)
  end
  function STEP.out(u, now)
    local inside, outside, rest = {}, {}, {}
    for _, p in ipairs(u.crew) do
      local out = S.alive(p) and not S.car(p)
      if out then outside[#outside + 1] = p else rest[#rest + 1] = p end
      if not out and S.alive(p) then inside[#inside + 1] = p end
    end
    local waited = now - u.since
    if #inside > 0 and waited < OUT_MOST then
      if waited >= HELP then
        if not u.helped then u.helped = true; for _, p in ipairs(inside) do n("PED::_WARP_PED_OUT_OF_VEHICLE", p) end end
      elseif now - (u.askedAt or -1e9) > 4000 then
        u.askedAt = now
        for _, p in ipairs(inside) do n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
      end
      return
    end
    if #outside == 0 then return fail("nobody got out") end
    u.crew, u.state = rest, "there"             -- the others are main.lua's from here on
    if timer then vh.cancel(timer); timer = nil end
    for _, p in ipairs(outside) do n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false) end
    H.log("patrol car: %d officers out after %.1f s%s", #outside, waited / 1000, u.helped and ", put there" or "")
    H.out(outside)
  end
  local function tick()
    local u = unit
    if not u or vh.paused() or not STEP[u.state] or not S.alive(u.target) then return end      -- a dead suspect: main.lua closes the call
    if not S.there(u.car) then return fail("the car is gone") end
    STEP[u.state](u, vh.ticks())
  end

  local function build(u)                         -- in a timer of its own: the game takes a moment for each of them
    local at, way, why = place(S.pos(u.target))
    if not at then return fail(why) end
    local first = math.random(#CARS)
    for i = 0, #CARS - 1 do
      local m = CARS[(first + i - 1) % #CARS + 1]
      local key = vh.find_model(m[1])
      local car = key and vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, way)
      if car then
        if unit ~= u then vh.delete(car) return end      -- called off while the game made it
        u.car, u.look, u.people = car, m[2], m[3] and vh.find_model(m[3][1]) and m[3] or PEOPLE
        break
      end
    end
    if not u.car then return fail("no car could be placed") end
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", u.car, true, true)
    first = math.random(#u.people)
    for seat = -1, 0 do
      vh.wait(150)
      if unit ~= u then return end
      local key = vh.find_model(u.people[(first + seat) % #u.people + 1])
      local p = key and vh.spawn_ped(key, {x = at.x + 2, y = at.y + 2, z = at.z + 0.6}, way)
      if p and unit ~= u then vh.delete(p) return end
      if not p then return fail("no officer could be placed") end
      u.crew[#u.crew + 1] = p
      if seat == -1 then u.driver = p end
      n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
      n("PED::SET_PED_INTO_VEHICLE", p, u.car, seat)
    end
    if F.under(u.car) then return fail("it stood on another car") end
    n("PED::SET_DRIVER_ABILITY", u.driver, 1.0)
    n("PED::SET_DRIVER_AGGRESSIVENESS", u.driver, 0.5)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", u.car, true, true, false)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", u.car, true, 0, false)
    try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", u.car, u.look)      -- its livery and light bar
    u.mark = vh.marker_add_for(u.car, "friendly")
    if u.mark then vh.marker_name(u.mark, "Patrol car"); vh.marker_colour(u.mark, "light_blue") end
    u.state, u.sent = "driving", vh.ticks()
    if not S.alive(u.target) then return end
    drive(u, S.pos(u.target))
    H.log("patrol car: placed %.0f m from the suspect", S.far(at, S.pos(u.target)))
    timer = vh.every(500, tick)
  end
  function C.send(target)
    C.over("another one is sent")
    local u = {target = target, crew = {}, state = "making", start = vh.ticks()}
    unit = u
    vh.after(0, function() if unit == u then if S.alive(target) then build(u) else C.over("the suspect is gone") end end end)
  end
  function C.unit() return unit end
  function C.patrols()                            -- {model, look, who may sit in it}, one of them first by chance (block.lua)
    local list, first = {}, math.random(#CARS)
    for i = 0, #CARS - 1 do local m = CARS[(first + i - 1) % #CARS + 1] list[#list + 1] = {m[1], m[2], m[3] or PEOPLE} end
    return list
  end
  return C
end
