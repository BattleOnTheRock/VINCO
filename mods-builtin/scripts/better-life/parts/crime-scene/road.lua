-- Crime scene, the road: how wide it is, where it is closed, what stands there, and what becomes of the cars. A mod cannot take a road off the
-- game's map, so each driver is dealt with by himself: he slows down, stops before the barrier, thinks for a moment and turns back.
--   R.plan(at)            what is closed: two lines across the road, or a ring where there is none
--   R.inside(plan, p)     is somebody behind the tape; R.edge(plan, p) how many metres outside, 0 inside
--   R.lay(plan, what)     the things: 1 and 2 the lines, "warn" what stands before them, "ring" what stands round the place itself
--   R.traffic(plan, now)  once a second; R.free() lets go of every driver
--   R.passing(plan)       which of the two lines somebody wants to pass who may: an ambulance, a fire engine, a crew, you on duty
-- HEADINGS are radians in the game, vh.road_near gives degrees. The width comes from IS_POINT_ON_ROAD, metre by metre.
return function(vh, X)
  local S = X.S
  local function n(...) return X.n(...) end
  local R = {}
  local REACH, HALF, GAP = 16, 9, 2.4            -- metres from the place to each line; at most to each side; from barrier to barrier
  local RING = 7
  local MOST, WALK = 6, 786603                   -- drivers at the same time; the game's ordinary way of driving
  local cars, sent, seen = {}, {}, 0

  local function add(p, d, m, e, k) return {x = p.x + d.x * m + (e and e.x * k or 0), y = p.y + d.y * m + (e and e.y * k or 0), z = p.z} end
  local function dot(p, from, d) return (p.x - from.x) * d.x + (p.y - from.y) * d.y end
  local function wayOf(deg) local a = math.rad(deg) return {x = -math.sin(a), y = math.cos(a)} end
  local function heading(d) return math.atan(-d.x, d.y) end      -- of a direction, in radians
  local function road(p) return n("PATHFIND::IS_POINT_ON_ROAD", p, nil) == true end
  R.add, R.heading = add, heading

  local function line(mid, way, sign)
    local want = add(mid, way, sign * REACH)
    local r, deg = vh.road_near(want)
    if not r or S.far(r, want) > 9 or math.abs(r.z - mid.z) > 5 then r, deg = want, nil end      -- another road: straight on then
    local out = deg and wayOf(deg) or way
    local along = out.x * way.x + out.y * way.y
    if math.abs(along) < 0.6 then out, along = way, 1 end                                        -- it turns off there
    if along * sign < 0 then out = {x = -out.x, y = -out.y} end
    local side = {x = out.y, y = -out.x}
    local function wide(s)
      local o = 0
      while o < HALF and (road(add(r, side, s * (o + 1))) or road(add(r, side, s * (o + 2)))) do o = o + 1 end      -- a metre without is a line between two lanes
      return o
    end
    local left, right = wide(-1), wide(1)
    if left + right < 4 then left, right = 3.5, 3.5 end                                          -- the game says nothing about it: two lanes
    return {at = add({x = r.x, y = r.y, z = r.z}, side, (right - left) / 2), out = out, side = side, half = (left + right) / 2}
  end
  function R.plan(at)
    local plan = {at = {x = at.x, y = at.y, z = at.z}, reach = RING}
    local r, deg = vh.road_near(plan.at)
    if not r or S.far(r, at) > 14 or math.abs(r.z - at.z) > 5 then return plan end
    local way = wayOf(deg or 0)
    local mid = add({x = r.x, y = r.y, z = r.z}, way, dot(at, r, way))
    local a, b = line(mid, way, 1), line(mid, way, -1)
    if S.far(a.at, b.at) < REACH then return plan end                                            -- a tight corner: only the ring
    plan.lines, plan.reach, plan.wide, plan.mid = {a, b}, REACH, math.max(a.half, b.half) + 3, mid
    plan.way = way
    return plan
  end
  local function between(plan, p, more)          -- between the two lines, and not further beside the road than its width
    local a, b = plan.lines[1], plan.lines[2]
    if dot(p, a.at, a.out) > (more or 0) or dot(p, b.at, b.out) > (more or 0) then return false end
    return math.abs((p.x - plan.mid.x) * -plan.way.y + (p.y - plan.mid.y) * plan.way.x) < plan.wide
  end
  function R.inside(plan, p)
    if math.abs(p.z - plan.at.z) > 6 then return false end
    return S.far(p, plan.at) < RING - 1 or plan.lines ~= nil and between(plan, p)
  end
  function R.edge(plan, p) return R.inside(plan, p) and 0 or math.max(0.1, S.far(p, plan.at) - plan.reach) end
  function R.nearest(plan, p)                    -- the line somebody stands nearest to, or nil
    if not plan.lines then return nil end
    return S.far(p, plan.lines[1].at) <= S.far(p, plan.lines[2].at) and 1 or 2
  end
  -- Where somebody stands who looks: before the barriers, k steps from the middle.
  function R.view(plan, i, k)
    local l = plan.lines and plan.lines[i]
    if l then return add(l.at, l.out, 2.4, l.side, math.max(-l.half, math.min(l.half, k * 1.4))) end
    local a = (i or 1) * 2.1 + k * 0.28
    return {x = plan.at.x + math.cos(a) * (RING + 2), y = plan.at.y + math.sin(a) * (RING + 2), z = plan.at.z}
  end
  function R.post(plan, i)                       -- where the officer stands, behind the barriers at the edge
    local l = plan.lines and plan.lines[i]
    if l then return add(l.at, l.out, -1.6, l.side, l.half * 0.6), add(l.at, l.out, 12) end
    local a = i * math.pi
    return {x = plan.at.x + math.cos(a) * (RING - 1.2), y = plan.at.y + math.sin(a) * (RING - 1.2), z = plan.at.z}, {x = plan.at.x + math.cos(a) * 20, y = plan.at.y + math.sin(a) * 20, z = plan.at.z}
  end
  function R.across(plan)                        -- where a patrol car stands across the road: behind the first line. h in degrees
    local l = plan.lines and plan.lines[1]
    if not l then return nil end
    local p = add(l.at, l.out, -4.5)
    return {x = p.x, y = p.y, z = p.z, h = math.deg(heading(l.side))}
  end

  function R.kerb(p)                             -- beside the road, where candles do not stand in anybody's way
    local r, deg = vh.road_near(p)
    if not r or S.far(r, p) > 14 then return p end
    return (S.beside({x = r.x, y = r.y, z = r.z}, p, deg, 6))
  end

  -- ---------------------------------------------------------------- the things
  local TAPE = {{"prop_am_barrier_metal_tape_01a", "prop_am_barrier_metal_01a"}, {"prop_am_barrier_metal_tape_01b", "prop_am_barrier_metal_01b"}}
  function R.things(plan, what)
    local list = {}
    local function put(model, at, h) list[#list + 1] = {model = model, at = at, heading = h} end
    local l = plan.lines and plan.lines[what]
    if l then
      local count = math.max(3, math.min(8, math.floor(l.half * 2 / GAP + 0.5) + 1))
      for i = 1, count do put(TAPE[i % 2 + 1], add(l.at, l.side, (i - (count + 1) / 2) * GAP), heading(l.out)) end
    elseif what == "warn" and plan.lines then
      for _, o in ipairs(plan.lines) do
        put({"prop_am_barrier_warning_board_01a", "prop_am_barrier_noentry_01a"}, add(o.at, o.out, 13, o.side, o.half * 0.7), heading(o.out))
        local want = add(o.at, o.out, 28)        -- further out an arrow, where a driver can still choose another way
        local r, deg = vh.road_near(want)
        if r and S.far(r, want) < 9 and math.abs(r.z - o.at.z) < 5 then
          put({"prop_am_barrel_metal_arrow_01a", "prop_am_roadcone_light_01a"}, add({x = r.x, y = r.y, z = r.z}, o.side, o.half * 0.9), heading(o.out))
        end
        for k = 1, 3 do put({"prop_am_roadcone_light_01a", "prop_am_roadcone_01a"}, add(o.at, o.out, 3 + k * 2.6, o.side, o.half * (0.2 + k * 0.25)), 0) end
      end
    elseif what == "ring" then
      local near, model = plan.lines and 4.5 or RING, plan.lines and {"prop_am_roadcone_01a"} or TAPE[1]
      local count = plan.lines and 5 or 8
      for i = 1, count do
        local a = i / count * math.pi * 2
        local d = {x = math.cos(a), y = math.sin(a)}
        put(model, add(plan.at, d, near), heading(d))
      end
    end
    return list
  end
  function R.lay(plan, what)                     -- from a timer: 150 ms for each
    local set = S.things(R.things(plan, what))
    if not set then return nil end
    for _, e in ipairs(set) do if S.there(e) then n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) n("ENTITY::FREEZE_ENTITY_POSITION", e, true) end end
    return set
  end

  -- ---------------------------------------------------------------- the cars
  local function driverOf(v)
    local d = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
    return d and d ~= 0 and d ~= S.me() and S.alive(d) and not n("PED::IS_PED_A_PLAYER", d) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", d) and
      not (vh.has("story_person") and vh.story_person(d)) and not X.isCop(d) and d or nil
  end
  local function coming(plan, v)                 -- the line it drives towards, and how far it is
    local p, h = S.pos(v), n("ENTITY::GET_ENTITY_HEADING", v) or 0
    local f = {x = -math.sin(h), y = math.cos(h)}
    for i, l in ipairs(plan.lines) do
      local out = dot(p, l.at, l.out)
      if out > 0 and out < 48 and math.abs(dot(p, l.at, l.side)) < l.half + 4 and math.abs(p.z - l.at.z) < 6 and f.x * l.out.x + f.y * l.out.y < -0.5 then return i, out end
    end
  end
  local function halt(c, now)
    if now - (c.heldAt or -9e9) < 1000 then return end
    c.heldAt = now
    n("VEHICLE::BRING_VEHICLE_TO_HALT", c.v, 4.0, 2, false, false)
  end
  local function drive(c, to, speed) n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", c.d, c.v, {x = to.x, y = to.y, z = to.z}, speed, 0, 0, WALK, 6.0, 0.0) end
  local function letGo(key, now)
    local c = cars[key]
    cars[key] = nil
    if not c then return end
    sent[key] = now
    S.claim(c.d, false)
    if S.alive(c.d) and S.there(c.v) and S.car(c.d) == c.v then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", c.d, false)
      n("TASK::TASK_VEHICLE_DRIVE_WANDER", c.d, c.v, 18.0, WALK, false)
    end
  end
  local function take(v, d, now, step)
    if S.taken(d) then return end
    S.claim(d)
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", d, true)
    local c = {v = v, d = d, since = now, step = step, wait = 1500 + math.random(0, 2500)}
    cars[tostring(v)] = c
    seen = seen + 1
    return c
  end
  local STEP = {}
  function STEP.slow(c, plan, now)
    local i, out = coming(plan, c.v)
    if not i then return true end
    c.line = i
    if not c.slowed then c.slowed = true n("TASK::SET_DRIVE_TASK_CRUISE_SPEED", c.d, 6.0) end
    if out < 17 then c.step, c.since = "stand", now halt(c, now) end
    return now - c.since > 25000
  end
  function STEP.stand(c, plan, now)
    halt(c, now)
    if now - c.since < c.wait then return end
    local l = plan.lines[c.line]
    local want = add(l.at, l.out, 110)
    local r = vh.road_near(want)
    c.goal = r and S.far(r, want) < 60 and {x = r.x, y = r.y, z = r.z} or want
    c.step, c.since = "turn", now
    drive(c, c.goal, 9.0)
  end
  function STEP.turn(c, plan, now)
    local l = plan.lines[c.line]
    if dot(S.pos(c.v), l.at, l.out) > 50 or S.far(S.pos(c.v), c.goal) < 15 then return true end
    if now - c.since > 12000 and not c.again then c.again, c.since = true, now drive(c, c.goal, 9.0) end      -- somebody stood behind them
    return now - c.since > 20000
  end
  function STEP.leave(c, plan, now)              -- they were behind the line when it was closed
    if not c.goal then
      local p, h = S.pos(c.v), n("ENTITY::GET_ENTITY_HEADING", c.v) or 0
      local l = plan.lines[-math.sin(h) * plan.lines[1].out.x + math.cos(h) * plan.lines[1].out.y > 0 and 1 or 2]
      c.goal = vh.road_near(add(l.at, l.out, 50)) or add(l.at, l.out, 50)
      drive(c, c.goal, 8.0)
    end
    return not between(plan, S.pos(c.v), 4) or now - c.since > 15000
  end
  local roundAt, round                           -- the cars around, asked for once in each second by whoever needs them
  local function around(now)
    if not now or roundAt ~= now then roundAt, round = now, vh.nearby_vehicles(110, 32) end
    return round
  end
  function R.traffic(plan, now, shut)            -- shut: the barriers stand; before that only those inside are asked to leave
    if not plan.lines then return end
    local mine, count = S.me() and S.car(S.me()), 0
    for key, c in pairs(cars) do
      if not S.there(c.v) or not S.alive(c.d) or S.car(c.d) ~= c.v then cars[key] = nil S.claim(c.d, false) break end
      if STEP[c.step](c, plan, now) then letGo(key, now) break end
    end
    for _ in pairs(cars) do count = count + 1 end
    if count >= MOST then return end
    for _, v in ipairs(around(now)) do
      local key = tostring(v)
      if v ~= mine and not cars[key] and now - (sent[key] or -9e9) > 12000 and not X.service(v) then
        local p = S.pos(v)
        local step = between(plan, p) and math.abs(p.z - plan.at.z) < 5 and "leave" or shut and coming(plan, v) and "slow" or nil
        local d = step and driverOf(v)
        if d and take(v, d, now, step) then count = count + 1 if count >= MOST then return end end
      end
    end
  end
  function R.passing(plan, now)
    local want, me = {}, S.me()
    if not plan.lines then return want end
    for _, v in ipairs(around(now)) do
      local d = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
      local may = d and d ~= 0 and S.alive(d) and (d == me and X.duty() or d ~= me and (X.service(v) or n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", d) == true))
      if may then
        local p, h = S.pos(v), n("ENTITY::GET_ENTITY_HEADING", v) or 0
        local fast = (n("ENTITY::GET_ENTITY_SPEED", v) or 0) > 1.2
        for i, l in ipairs(plan.lines) do
          local out, along = dot(p, l.at, l.out), -math.sin(h) * l.out.x + math.cos(h) * l.out.y
          if math.abs(dot(p, l.at, l.side)) < l.half + 4 and math.abs(p.z - l.at.z) < 6 then
            if math.abs(out) < 3.2 or fast and (along < -0.5 and out > 0 and out < 45 or along > 0.5 and out < 0 and out > -12) or along < -0.5 and out > 0 and out < 8 then want[i] = true end
          end
        end
      end
    end
    return want
  end
  function R.busy(plan) for _, c in pairs(cars) do if c.step == "leave" then return true end end return false end      -- somebody is still driving out
  function R.free() while next(cars) do letGo(next(cars), 0) end sent = {} end
  function R.forget() cars, sent, roundAt, round = {}, {}, nil, nil end
  function R.count() local c = 0 for _ in pairs(cars) do c = c + 1 end return c, seen end
  function R.start() seen = 0 end
  return R
end
