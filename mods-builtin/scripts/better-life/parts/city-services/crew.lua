-- City services, the crews: one emergency vehicle with its people. It is placed on a road out of your sight, drives to where it is
-- needed, the crew gets out, does its work, gets back in, drives off, and the game takes it away once nobody looks (vh.release).
-- main.lua sends an ambulance with it, fire.lua a fire engine, patrol.lua and ownarrest.lua a patrol car, service.lua the vehicles other
-- mods ask for, bus.lua a bus (a driver alone: count = 0). Everything spawned has one way out: over().
--   making > driving > out > walking > working > back > gone          with u.aboard one more step before the end: back > riding > gone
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
  local units, timer = {}, nil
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
    local r, degrees = vh.road_near({x = p.x, y = p.y, z = p.z})
    if not r or flat(r, p) > most then return nil end
    return {x = r.x, y = r.y, z = r.z}, math.rad(degrees or 0)
  end
  -- Where the vehicle begins: S.approach of stage.lua, which the caller hands over as H.approach. Its lane leads to the goal: on a road in two
  -- halves a patrol car was once placed on the lane that leads away and never came (seen on 2026-12-24, US-82). u.way: what the first try
  -- got; the second one looks for another way with it.
  local function start(u, near, far)
    local goal = u.goal()
    if not goal or not H.approach then return nil end
    local last = u.way and flat(goal, u.wayTo) < 300 and u.way or nil      -- far from there it is another road: the first try says nothing about it
    u.wayTo = {x = goal.x, y = goal.y, z = goal.z}
    return H.approach(goal, near, far, last)
  end

  local loose                                    -- the car may roll again
  local pace                                     -- two people who walk together: held at a walk in every frame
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
      if alive(p) then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
        if carOf(p) ~= u.car then n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
      end
      if there(p) then vh.release(p) end
    end
    siren(u, "off")
    loose(u)
    if pace and pace.unit == u then pace = nil end
    if alive(u.driver) then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", u.driver, false)
      if there(u.car) and carOf(u.driver) == u.car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", u.driver, u.car, 14.0, 786603, false)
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
    u.to = road(u.goal(), 90)
    if not u.to then return false end
    loose(u)
    u.toFor, u.held, u.slow, u.taskAt = u.goal(), false, false, vh.ticks()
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
    local left = flat(at, u.goal())
    if left < 75 then u.park = math.max(u.park, left - 6) end      -- near enough: it stops here and the crew walks. On 2026-12-22 it drove on, round the block, and never came
    log("%s: stuck, put onto a road %.0f m from the goal", u.name, left)
    return true
  end

  -- ---------------------------------------------------------------- the crew on foot
  local function walk(u, i, to, body)            -- to: a place; body: a person or thing to go to instead
    local p = u.crew[i]
    if body then n("TASK::TASK_GO_TO_ENTITY", p, body, -1, 1.4, 2.0)
    else n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, {x = to.x, y = to.y, z = to.z}, 2.0, nil, false, 0, -1.0) end
    u.walkAt[i] = vh.ticks()
  end
  local function left(u) local c = 0 for _, p in ipairs(u.crew) do if alive(p) then c = c + 1 end end return c end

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
    if d < 45 and not u.slow then u.slow = true; try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, 8.0) end
    if not u.best or d < u.best - 4 then u.best, u.bestAt, u.again = d, now, nil end
    if now - u.bestAt > 9000 then                -- no nearer for nine seconds
      if u.far < 60 then u.park = u.far + 5 return end            -- near enough to walk
      u.bestAt = now
      if u.best < 60 then u.park = math.max(u.park, u.best + 10) end      -- it drives past the place again and again: next time it stops there
      if not u.again then u.again = true; drive(u)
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
    if u.mode == "loud" then siren(u, "quiet") end
    local inside = 0
    for i, p in ipairs(u.crew) do
      if alive(p) and carOf(p) then
        inside = inside + 1
        if now - (u.walkAt[i] or -9999) > 5000 then u.walkAt[i] = now; n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
      end
    end
    if inside == 0 then u.state, u.since, u.walkAt = "walking", now, {} return end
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
    if now - u.since > 45000 then fail(u, "the crew does not reach the place") end
  end
  function STEP.working(u, now)
    hold(u)
    local dt = math.min(0.6, (now - (u.workAt or now)) / 1000)
    u.workAt = now
    local r = u.work(u, now, dt)                 -- "again": walk to the place once more; true: done
    if u.state ~= "working" then return end
    if r == "again" then u.state, u.since, u.walkAt = "walking", now, {}
    elseif r then homeward(u) end
  end
  function STEP.back(u, now)
    hold(u)
    local out = 0
    for i, p in ipairs(u.crew) do
      if alive(p) and carOf(p) ~= u.car then
        out = out + 1
        if now - (u.walkAt[i] or -9999) > 6000 then
          u.walkAt[i] = now
          n("TASK::TASK_ENTER_VEHICLE", p, u.car, 15000, i - 1, 1.5, 1)
        end
      end
    end
    if out == 0 and now - u.since > 1000 or now - u.since > 20000 then
      if not u.aboard then return over(u) end
      for i, p in ipairs(u.crew) do if alive(p) and carOf(p) ~= u.car then n("PED::SET_PED_INTO_VEHICLE", p, u.car, i - 1) end end
      siren(u, "off")
      u.state, u.since, u.held = "riding", now, false
    end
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
      if u.state ~= "making" then
        if not there(u.car) then fail(u, "the vehicle is gone")
        elseif not alive(u.driver) then fail(u, "the driver is hurt")
        elseif u.count > 0 and left(u) == 0 then fail(u, "the crew is hurt")
        else STEP[u.state](u, now) end
      end
    end
  end

  local function build(u)                        -- in a timer of its own: the game takes a moment for each vehicle and person
    local goal = u.goal()
    local at, way, seen, whole = start(u, u.near, u.away)
    if not at then return fail(u, "no road near you") end
    local car, model, look
    for round = 1, u.tries or 3 do                          -- the game refuses a vehicle now and then, after a big fire for one
      for _, m in ipairs(u.cars) do
        local key = vh.find_model(m[1])
        car, model, look = key and ent(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, way)), m[1], m[2]
        if u.state == "gone" then if car then vh.delete(car) end return end      -- called off while the game made it
        if car then break end
      end
      if car or round == (u.tries or 3) then break end
      vh.wait(1500)
      if u.state == "gone" then return end
    end
    if not car then return fail(u, "no vehicle could be placed") end
    u.car, u.way = car, whole
    n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
    local seats = math.min(u.count, n("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0)
    for seat = -1, seats - 1 do
      vh.wait(150)
      if u.state == "gone" or not there(car) then return fail(u, "the vehicle is gone") end
      local p
      for try_ = 0, #u.people - 1 do
        local key = vh.find_model(u.people[(seat + 1 + try_) % #u.people + 1])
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
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
    if look then try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, look) end      -- its livery and light bar
    u.state, u.since = "driving", vh.ticks()
    if vh.has("marker_add_for") then
      u.mark = vh.marker_add_for(car, "friendly")
      if u.mark then vh.marker_name(u.mark, u.name); vh.marker_colour(u.mark, u.colour or "red") end
    end
    if not drive(u) then return fail(u, "no road to you") end
    log("%s: %s with %d people placed %.0f m away (%s)", u.name, model, #u.crew + 1, flat(at, goal), seen and "in view" or "out of view")
  end

  local M = {me = me, there = there, alive = alive, pos = pos, flat = flat, road = road, carOf = carOf}
  -- o: name, cars ({model, look} each), people (model names), count (crew besides the driver), goal() -> where to, place(i, u) -> a place, an entity to go
  -- to; work(u, now, dt) -> true when done; fail(why); near, away, park, reach, speed, colour, fireproof, siren ("quiet": lights only);
  -- ended(u, why, was): the last word, whatever happened; aboard(u, now): somebody rides along once the crew is back in, see STEP.riding
  -- siren "off": an ordinary vehicle; calm: it keeps to the traffic rules; patience: seconds on the road; tries: how often the game is asked for it
  function M.go(u, to)
    u.held = false
    loose(u)
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", u.driver, u.car, {x = to.x, y = to.y, z = to.z}, u.speed, 1, 0, CALM, 6.0, -1.0)
    try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", u.driver, CALM)
    try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, u.speed)
  end
  M.halt = hold

  -- ---------------------------------------------------------------- somebody in cuffs is taken to the back seat
  -- The officer steps behind them, both set off together, he stays a step behind them all the way, opens the back door, they get in, and he
  -- shuts it. Called four times a second with S, which the caller keeps: S.step says how far it is ("close", "walk", "door", "in"),
  -- S.helped that they were put onto the seat. Answers "no" when nothing helped.
  -- What did not work (seen on 2026-12-23): the task to get in alone made you RUN there, 5.5 m/s, he came after you. A task to follow at an
  -- offset stops and starts again, and held at your walk he never caught up: 8.7 m behind. A task given anew every five seconds stops the
  -- walk each time. So both get the same way once, and only the pace is steered, in every frame (steer).
  local BEHIND, DOOR_MOST, IN_MOST = 0.85, 5000, 7000      -- metres; ms until the door is open; ms until they sit
  local function ahead(a, b, way) local p, q = pos(a), pos(b) return (p.x - q.x) * way.x + (p.y - q.y) * way.y end
  local function between(v, low, high) return math.max(low, math.min(high, v)) end
  local function gait(p, blend, rate, wanted)
    n("PED::SET_PED_MAX_MOVE_BLEND_RATIO", p, blend)
    if wanted then n("TASK::SET_PED_DESIRED_MOVE_BLEND_RATIO", p, blend) end
    n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, rate)
  end
  local function steer()
    if not pace then return end
    local p, cop, s = pace.p, pace.cop, pace.s
    if not alive(p) or not alive(cop) or carOf(p) then pace = nil return end
    n("ENTITY::SET_ENTITY_NO_COLLISION_ENTITY", cop, p, true)       -- so close together one would push the other
    if s.step == "close" then return gait(cop, 1.4, 1.0) end
    if s.step ~= "walk" then gait(p, 1.0, 1.0) return gait(cop, 1.4, 1.0) end
    local a, b = pos(p), s.to
    local d = flat(a, b)
    if d > 0.8 then s.way = {x = (b.x - a.x) / d, y = (b.y - a.y) / d} end
    local late = math.max(ahead(p, cop, s.way), flat(a, pos(cop)) - 0.3) - BEHIND      -- how far he is behind his place
    gait(p, late > 2.5 and 0.6 or 1.0, between(1.0 - (late - 0.5) * 0.25, 0.85, 1.0), true)     -- they wait for him a little
    gait(cop, between(1.0 + late * 0.5, 0.7, 1.9), between(1.0 + late * 0.35, 0.85, 1.15), true)
  end
  local function go(p, to, speed) n("TASK::TASK_GO_TO_COORD_ANY_MEANS", p, {x = to.x, y = to.y, z = to.z}, speed, nil, false, 0, -1.0) end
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
      if fast > 0.8 then s.going = true elseif fast < 0.3 and s.going then s.going = false s.halts = s.halts + 1 end
      if fast < 0.3 and now - s.told > 1800 then s.told = now go(p, s.to, 1.0) end
      if his < 0.3 and gap > 1.6 and now - s.toldCop > 1800 then s.toldCop = now go(cop, s.to, 1.0) end
      return
    end
    if s.step == "door" then
      local handle = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", u.car, {x = s.seat == 1 and -1.3 or 1.3, y = -0.9, z = 0.0}) or pos(u.car)
      local open, d = n("VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN", u.car, s.seat + 1), flat(pos(cop), handle)
      if d < 1.1 then s.there = s.there or now end
      if not open and now - s.since < DOOR_MOST and not (s.there and now - s.there > 900) then return end
      if not open then n("VEHICLE::SET_VEHICLE_DOOR_OPEN", u.car, s.seat + 1, false, false) end
      log("%s: the back door is open after %.1f s, %s, the officer %.1f m from it", u.name, (now - s.since) / 1000, open and "by him" or "by us", d)
      s.step, s.since = "in", now
      M.face(u, i, p)
      n("TASK::TASK_ENTER_VEHICLE", p, u.car, 9000, s.seat, 1.0, 1)
      return
    end
    if now - s.since > IN_MOST and not s.helped then s.helped = true; n("PED::SET_PED_INTO_VEHICLE", p, u.car, s.seat) end
    if now - s.since > IN_MOST * 2 then return "no" end
  end
  function M.led(u, s)                           -- they sit: the door is shut, everybody walks as they like again
    if s.seat and there(u.car) then n("VEHICLE::SET_VEHICLE_DOOR_SHUT", u.car, s.seat + 1, false) end
    pace = nil
    for _, p in ipairs(u.crew) do if alive(p) then n("PED::SET_PED_MOVE_RATE_OVERRIDE", p, 1.0) end end
  end
  vh.on_frame(steer)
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
  M.over, M.back = over, function(u) if u.state ~= "gone" and u.state ~= "making" then homeward(u) else over(u, "called off") end end
  function M.stop() for i = #units, 1, -1 do over(units[i], "switched off") end end
  return M
end
