-- Traffic stop, the patrol car: it is placed on the road behind you where you do not see it, drives up, keeps behind you with its light
-- on, stands behind you once you stand, and its officers get out. One walks to your window and turns to you, the other stays at the
-- car. main.lua says what is next, four times a second; each function here does its part and answers how far it is. For a checkpoint the same car
-- stands at the side of the road and both are outside from the start (post). Everything has one way out: over().
-- The calls and their values are those of the patrol car of City services (car, siren, drive to a place, getting out, walking, getting back in),
-- which were seen in the game. Driving behind you is the call the mod Crew uses. NOT seen in the game yet: how it looks when it comes up behind you, and the way to
-- the window. So the log says what each step did.
-- HEADINGS: the game's are radians, vh.road_near gives degrees; road() turns them.

return function(vh, H)
  local n, S = H.n, H.S
  local function log(...) H.log(string.format(...)) end
  -- The look 0x8BDE041C is the county's: "SHERIFF, LUMMOX COUNTY" stands on the doors (seen on 2026-12-26 and 27). Its officers are the lx ones;
  -- until then those of two cities sat in it, in one car even. What is on the other look nobody has seen yet.
  local COUNTY = {"s_m_x_lx_policeambient_00", "s_f_x_lx_policeambient_00"}
  local CARS = {{"stanierg2", 0x8BDE041C, COUNTY}, {"buffalo6", 0x845C4327}}      -- the plain car and its police look
  local PEOPLE = {"s_m_x_ca_policeambient_00", "s_f_x_ca_policeambient_00"}
  local FAST, CALM = 1074528293, 786603          -- the ways of driving of City services: overtakes; the traffic rules
  local GAP = 9.0                                -- metres from the middle of your car to the middle of theirs
  local ESCORT, DRIVE, ENTER = "TASK::TASK_VEHICLE_ESCORT", "TASK::TASK_VEHICLE_DRIVE_TO_COORD", "TASK::TASK_ENTER_VEHICLE"
  local M = {}

  local there, alive, pos, flat, carOf = S.there, S.alive, S.pos, S.far, S.car
  local function some(e) return e ~= nil and e ~= 0 and e or nil end
  local function try(name, ...) return pcall(n, name, ...) end    -- something nice to have: this build may lack it
  local function speed(e) return n("ENTITY::GET_ENTITY_SPEED", e) or 0 end
  local function heading(e) return n("ENTITY::GET_ENTITY_HEADING", e) or 0 end
  local function at(car, x, y) return n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", car, {x = x + 0.0, y = y + 0.0, z = 0.0}) or pos(car) end
  local function inside(car, p) return n("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", car, {x = p.x, y = p.y, z = p.z}) or {x = 0, y = 0, z = 0} end
  local function road(p, most)                   -- the nearest point of a road, its way in radians
    local r, degrees = vh.road_near({x = p.x, y = p.y, z = p.z})
    if not r or flat(r, p) > most then return nil end
    return {x = r.x, y = r.y, z = r.z}, math.rad(degrees or 0)
  end
  M.road = road

  -- ---------------------------------------------------------------- light and siren
  -- "loud", "quiet" (the light only) or "off". The game's driver may switch them off again: given once more every two seconds.
  local function light(u, mode)
    if not there(u.car) then return end
    local on = mode ~= "off"
    try("VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", u.car, on)
    try("VEHICLE::_0xBF8DB1700AE93DC1", u.car, on)            -- the siren itself
    try("VEHICLE::_0x1B9107B9A2DDFF65", u.car, on)            -- the light bar
    try("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", u.car, mode ~= "loud")
    try("AUDIO::SET_SIREN_WITH_NO_DRIVER", u.car, on)
    u.mode, u.lightAt = mode, vh.ticks()
  end
  function M.light(u, mode) if u.mode ~= mode or mode ~= "off" and vh.ticks() - (u.lightAt or 0) > 2000 then light(u, mode) end end

  -- ---------------------------------------------------------------- standing means standing
  -- A car that is only brought to a halt creeps on after two seconds (seen on 2026-12-23): once it stands it is fixed until it drives.
  local function loose(u)
    if not u.fixed then return end
    u.fixed = false
    if there(u.car) then n("ENTITY::FREEZE_ENTITY_POSITION", u.car, false) end
  end
  local function hold(u)
    if u.fixed then return true end
    if not u.held then u.held, u.told = true, nil; if alive(u.driver) and carOf(u.driver) == u.car then n("TASK::CLEAR_PED_TASKS", u.driver, false, false) end end
    if speed(u.car) > 0.3 then n("VEHICLE::BRING_VEHICLE_TO_HALT", u.car, 5.0, 2, false, false) return false end
    u.fixed = true
    n("ENTITY::FREEZE_ENTITY_POSITION", u.car, true)
    return true
  end

  -- ---------------------------------------------------------------- the end, whatever happened
  function M.over(u, why)
    if u.state == "gone" then return end
    log("patrol car: %s after %.0f s (it was %s)", why or "done", (vh.ticks() - u.start) / 1000, u.state)
    u.state = "gone"
    loose(u)
    light(u, "off")
    for _, p in ipairs({u.officer or false, u.partner or false}) do
      if p and alive(p) then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
        n("PED::SET_PED_KEEP_TASK", p, false)
        if there(u.car) and carOf(p) == u.car then
          if p == u.driver then n("TASK::TASK_VEHICLE_DRIVE_WANDER", p, u.car, 14.0, CALM, false) end
        elseif u.angry then n("TASK::CLEAR_PED_TASKS", p, true, false)      -- you attacked them: from here on it is the game's business
        else n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0) end
      end
      if p and there(p) then vh.release(p) end
    end
    if there(u.car) then vh.release(u.car) end
  end
  function M.count(u) local c = 0; for _, p in ipairs({u.officer or false, u.partner or false}) do if p and alive(p) then c = c + 1 end end return u.state ~= "gone" and math.max(c, u.state == "making" and u.most or 0) or 0 end
  -- Why it cannot go on, or nil: the car or somebody is gone, hurt or lies on the ground for longer.
  function M.broken(u, now)
    if u.state == "gone" then return "the patrol car is gone" end
    if u.state == "making" then return nil end
    if not there(u.car) then return "the patrol car is gone" end
    for _, p in ipairs({u.officer or false, u.partner or false}) do
      if p then
        if not there(p) then return "an officer is gone" end
        if n("ENTITY::IS_ENTITY_DEAD", p) then return "an officer is dead" end      -- that they are there was asked in the line above
      end
    end
    if n("PED::IS_PED_RAGDOLL", u.officer) then
      u.fell = u.fell or now
      if now - u.fell > 6000 then return "the officer lies on the ground" end
    else u.fell = nil end
  end

  -- ---------------------------------------------------------------- into the world
  -- YOUR HALF. On a road in two halves the nearest point of a road may lie on the other one, whose lane leads away from you: a car put
  -- there never comes (seen in the game on 2026-12-24 with other mods). So a place only counts when its lane leads the way you drive.
  -- Only where the map knows no lane of your direction, at you or up to ten metres to your right, one direction stands for both: there it is turned round.
  local function half(p, h)                      -- the point of your lane beside you, or nil: one direction for both
    for _, side in ipairs({0, 5, 10}) do
      local r, way = road({x = p.x + math.cos(h) * side, y = p.y + math.sin(h) * side, z = p.z}, 25)
      if r and math.cos(way - h) > 0.3 then return r end
    end
  end
  local function along(way, h, lane)             -- the way of a place as you drive it, or nil: not your half
    local same = math.cos(way - h)
    if same > 0.3 then return way end
    if not lane and same < -0.3 then return way + math.pi end
  end
  local TRIES = {{60, 110}, {40, 75}, {90, 150}}      -- metres. A patrol car has one right way only, so another try takes another distance
  -- S.approach looks behind the CAMERA, what counts here is behind your CAR: after a bend those are two streets. Its one proposal was then
  -- refused and no other asked for: four of five times on 2026-12-27, 11:54, while the car fell back to 253 m. So the road straight behind
  -- your car is asked as well, and for a car that was left behind first, the nearest place before the others.
  local function behind(car, try)                -- a place on your half behind you which you do not see: it, its way, how far, how it was found; or nil and why
    local p, h = pos(car), heading(car)
    local lane = half(p, h)
    local why = "no road there"
    local function good(r, way)
      local away = flat(r, p)
      local back = (math.sin(h) * (r.x - p.x) - math.cos(h) * (r.y - p.y)) / math.max(1, away)      -- 1: straight behind you
      way = along(way, h, lane)
      if way and back > 0.5 and away >= 38 and away <= 150 and math.abs(r.z - p.z) < 15 and not S.seen(r) then return r, way, away, lane and "on your half" or "one direction for both" end
      why = string.format("%.0f m away, %s", away, not way and "its lane does not lead your way" or back <= 0.5 and "not behind your car" or (away < 38 or away > 150) and "too near or too far" or math.abs(r.z - p.z) >= 15 and "another level" or "you would see it")
    end
    local near, far = table.unpack(TRIES[try])
    local function straight()
      for _, d in ipairs(try > 1 and {near, (near + far) / 2, far} or {(near + far) / 2, near, far}) do
        local r, way = road({x = p.x + math.sin(h) * d, y = p.y - math.cos(h) * d, z = p.z}, 30)
        if r then
          local a, b, c, how = good(r, way)
          if a then return a, b, c, how end
        end
      end
    end
    local function round()                       -- only with a lane of yours: where the only direction leads to you it would begin ahead of you
      if not lane then return end
      local r, way = S.approach({x = lane.x, y = lane.y, z = p.z}, near, far)
      if r then return good(r, way) end
    end
    for _, look in ipairs(try > 1 and {straight, round} or {round, straight}) do
      local a, b, c, how = look()
      if a then return a, b, c, how end
    end
    return nil, why
  end
  local function person(u, i, place, way)        -- one of them; nil when the game makes none
    local list = u.people or PEOPLE
    for k = 0, #list - 1 do
      local key = vh.find_model(list[(u.first + i + k) % #list + 1])
      local p = key and some(vh.spawn_ped(key, {x = place.x, y = place.y, z = place.z + 0.6}, way))
      if p then
        n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", p, true, true)
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
        n("PED::SET_PED_KEEP_TASK", p, true)
        return p
      end
    end
  end
  local function car(u, place, way)
    for _, m in ipairs(CARS) do
      local key = vh.find_model(m[1])
      local e = key and some(vh.spawn_vehicle(key, {x = place.x, y = place.y, z = place.z + 0.6}, way))
      if e then
        n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", e, true, true)
        try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", e, m[2])
        u.make, u.model, u.people = m, m[1], m[3] and vh.find_model(m[3][1]) and m[3] or nil
        return e
      end
    end
  end
  local wheels = load(vh.read_file("wheels.lua"), "=wheels")()(vh, function(...) return n(...) end)      -- does it stand, and does it roll
  local function fail(u, why)
    u.why = why
    M.over(u, why)
  end
  local function drop(u, ...) for _, e in ipairs({...}) do if e and there(e) then vh.delete(e) end end end      -- called off while the game made it

  -- u.state: making > driving; gone with u.why when it did not work. MOST: how many officers.
  function M.send(target, most)
    local u = {state = "making", start = vh.ticks(), target = target, most = most, first = math.random(#PEOPLE), moved = 0}
    vh.after(0, function()
      local place, way, away, how
      for _ = 1, 8 do                            -- you drive on meanwhile: another look every second and a half
        if u.state == "gone" then return end
        if not there(target) then return fail(u, "your car is gone") end
        place, way, away, how = behind(target, 1)
        if place then
          -- You came along there a moment ago. Where the ground is not loaded all the same, the next two looks may find another place.
          u.bare = (u.bare or 0) + 1
          if u.bare > 2 or wheels.loaded(place) then break end
        end
        vh.wait(1500)
      end
      if u.state == "gone" then return end
      if not place then return fail(u, "no road behind you that you do not see") end
      local e = car(u, place, way)
      if u.state == "gone" then return drop(u, e) end
      if not e then return fail(u, "no patrol car could be placed") end
      u.car = e
      for i = 1, most do
        vh.wait(150)
        if u.state == "gone" then return end
        if not there(e) then return fail(u, "the patrol car is gone") end
        local p = person(u, i, {x = place.x + 2, y = place.y + 2, z = place.z}, way)
        if u.state == "gone" then return drop(u, p) end
        if p then
          n("PED::SET_PED_INTO_VEHICLE", p, e, u.driver and 0 or -1)
          if u.driver then u.partner, u.officer = u.driver, p else u.driver, u.officer = p, p end      -- the second one goes to the window, the driver stays at the car
        end
      end
      if not u.driver then return fail(u, "no officer could be placed") end
      n("PED::SET_DRIVER_ABILITY", u.driver, 1.0)
      n("PED::SET_DRIVER_AGGRESSIVENESS", u.driver, 0.5)
      local stands = wheels.down(e, place, way)
      if u.state == "gone" then return end
      if not there(e) then return fail(u, "the patrol car is gone") end
      local fast = math.min(25.0, speed(target))
      if fast > 3 then n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", e, fast + 0.0, false) end
      u.state = "driving"
      u.begin = {away = away, off = math.deg(math.acos(math.max(-1, math.min(1, math.cos(way - heading(target)))))), how = how}
      log("patrol car: %s with %d officer(s) placed %.0f m behind you, %s, its lane %.0f degrees off your way, you drive %.0f m/s, %s", u.model, u.partner and 2 or 1, away, how, u.begin.off, speed(target), stands and "on its wheels" or "NOT on its wheels")
    end)
    return u
  end

  -- ---------------------------------------------------------------- behind you
  local function closer(u, target)               -- stuck or left behind: once more onto the road behind you, never before your eyes
    if u.moved >= 2 or S.seen(pos(u.car)) and flat(pos(u.car), pos(target)) < 150 then return false end
    local place, way, away, how = behind(target, u.moved + 2)
    if not place then log("patrol car: not put nearer: %s", way) return false end
    u.moved = u.moved + 1
    loose(u)
    n("ENTITY::SET_ENTITY_COORDS", u.car, {x = place.x, y = place.y, z = place.z + 0.5}, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", u.car, way)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", u.car, true, 0, false)
    wheels.wake(u.car)
    local fast = math.min(25.0, speed(target))
    if fast > 3 then n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", u.car, fast + 0.0, false) end
    u.told, u.best = nil, nil
    log("patrol car: left behind, put %.0f m behind you, %s (%d of 2)", away, how, u.moved)
    return true
  end
  local function order(u, what, to, fast, style)
    u.told, u.toldAt, u.fast = what, vh.ticks(), fast
    if what == "escort" then n(ESCORT, u.driver, u.car, to, -1, fast + 0.0, style, 8.0)
    else n(DRIVE, u.driver, u.car, to, fast + 0.0, 1, 0, style, 3.0, -1.0) end
    try("TASK::SET_DRIVE_TASK_DRIVING_STYLE", u.driver, style)
    try("TASK::SET_DRIVE_TASK_CRUISE_SPEED", u.driver, fast + 0.0)
  end
  -- It has not rolled since it was put there: woken, then another one behind you, with the same two in it. True: it is being changed.
  local function rolls(u, now, target)
    local still = wheels.stands(u, now, function(text) log("patrol car: %s", text) end)
    if still == "wake" then
      log("patrol car: has not moved: woken, and told to drive once more: %s", wheels.state(u.car, u.driver))
      wheels.wake(u.car)
      u.told = nil
    elseif still == "other" and (u.changed or 0) < 2 and not (S.seen(pos(u.car)) and flat(pos(u.car), pos(target)) < 150) then
      u.changing, u.changed = true, (u.changed or 0) + 1
      vh.after(0, function()
        local function gone() return u.state ~= "driving" or not there(target) end
        local place, way, away
        if not gone() then place, way, away = behind(target, 2) end
        local who = {{u.driver, -1}}
        if u.officer ~= u.driver then who[2] = {u.officer, 0} end
        local e, make
        if place then e, make = wheels.other(u.make, u.changed >= 2 and CARS or nil, place, way, who, gone) end
        if e then
          local old = u.car
          u.car, u.fixed, u.held, u.make, u.model = e, false, false, make, make[1]
          if there(old) then vh.delete(old) end
          local stands = wheels.down(e, place, way)
          local fast = math.min(25.0, there(target) and speed(target) or 0)
          if fast > 3 and there(e) then n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", e, fast + 0.0, false) end
          u.told, u.best = nil, nil
          log("patrol car: does not roll: another one put %.0f m behind you, %s", away, stands and "on its wheels" or "NOT on its wheels")
        else log("patrol car: does not roll, and there is no place for another one") end
        u.changing = false
      end)
      return true
    end
  end
  function M.tail(u, now, target)                -- answers how far it is behind you
    local d = flat(pos(u.car), pos(target))
    if u.changing or d > 35 and rolls(u, now, target) then return d end
    loose(u)
    u.held = false
    local mine = speed(target)
    local fast = math.max(9, math.min(50, mine + (d > 60 and 14 or d > 25 and 7 or 1.5)))
    u.way = u.way or "escort"
    if not u.best or d < u.best - 6 or d < 35 then u.best, u.bestAt, u.from = d, now, pos(u.car) end
    if now - u.bestAt > 8000 then                -- no nearer for eight seconds: the other way to drive, then another place
      local here = pos(u.car)
      u.way = u.way == "escort" and "drive" or "escort"
      log("patrol car: %.0f m and no nearer, it tries %s; it drives %.1f m/s (told %.0f), you %.1f; %.0f m from where it was %.0f s ago, %s", d, u.way, speed(u.car), u.fast or 0, mine,
        u.from and flat(here, u.from) or 0, (now - u.bestAt) / 1000, carOf(u.driver) == u.car and "its driver is in it" or "NOBODY DRIVES IT")
      u.bestAt, u.from, u.told = now, here, nil
      if d > 110 then closer(u, target) end
    end
    if u.way == "escort" then
      if u.told ~= "escort" or now - u.toldAt > 2000 and math.abs(fast - u.fast) > 4 or now - u.toldAt > 12000 then order(u, "escort", target, fast, FAST) end
    elseif u.told ~= "drive" or now - u.toldAt > 2500 then order(u, "drive", at(target, 0, -GAP), fast, FAST) end
    return d
  end
  function M.park(u, now, target)                -- you stand: up to you and halt. true, nil (on the way) or "no"
    if u.fixed then return true end
    local c = pos(u.car)
    local away = flat(c, pos(target))
    if u.changing or away > 35 and rolls(u, now, target) then return nil end
    local spot = at(target, 0, -GAP)
    local d = flat(c, spot)
    if u.told ~= "park" then u.parkAt, u.best, u.bestAt = u.parkAt or now, nil, now end
    if d < 3.5 or away < GAP + 2.5 or away < (u.near or 0) then
      hold(u)
      if u.fixed then log("patrol car: stands %.1f m behind you after %.0f s", away, (now - u.parkAt) / 1000) return true end
      return nil
    end
    u.held = false
    if not u.best or d < u.best - 1.5 then u.best, u.bestAt = d, now end
    if now - u.bestAt > 7000 then
      u.bestAt = now
      if away < 40 then u.near = away + 3 return nil end      -- near enough to walk
      if not closer(u, target) then u.told = nil end
    end
    if now - u.parkAt > 45000 then
      if away < 70 then u.near = away + 3 return nil end
      return "no"
    end
    local fast = d > 60 and 20 or d > 25 and 12 or 6
    if u.told ~= "park" or fast ~= u.fast or now - u.toldAt > 6000 then order(u, "drive", spot, fast, FAST); u.told = "park" end
  end

  -- ---------------------------------------------------------------- on foot
  local function face(p, to) n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", p, to, 1800, 0.0, 0.0, 0.0) end
  local function walk(p, to) n("TASK::TASK_GO_TO_COORD_ANY_MEANS_EXTRA_PARAMS", p, {x = to.x, y = to.y, z = to.z}, 1.2, nil, false, 0, -1.0, 9999.0, 20.0, 0, -1.0) end
  local function off(p, to)                      -- by how many degrees somebody looks past a place
    local a, h = pos(p), heading(p)
    local want = math.atan(-(to.x - a.x), to.y - a.y)
    return math.abs(math.deg((want - h + math.pi) % (2 * math.pi) - math.pi))
  end
  M.off = off
  function M.out(u, now)                         -- both get out. true, nil or "no"
    hold(u)
    local still = 0
    for _, p in ipairs({u.officer, u.partner}) do
      if carOf(p) then
        still = still + 1
        if now - (u.outAt and u.outAt[p] or -9999) > 5000 then u.outAt = u.outAt or {}; u.outAt[p] = now; n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) end
      end
    end
    u.outSince = u.outSince or now
    if still == 0 then u.walk = nil return true end
    if now - u.outSince > 14000 then return "no" end
  end
  -- Where he stands: beside the driver's window, or in front of you when you got out. The second answer is the window itself.
  local function window(u, target, ped)
    if not (target and carOf(ped) == target) then
      local a, b = pos(ped), pos(u.officer)
      local d = math.max(0.1, flat(a, b))
      return {x = a.x + (b.x - a.x) / d * 1.3, y = a.y + (b.y - a.y) / d * 1.3, z = a.z}, a
    end
    local seat = inside(target, pos(ped))
    local bike = math.abs(seat.x) < 0.15
    local side = seat.x <= 0.15 and -1 or 1      -- where the driver sits
    if u.other then side = -side end
    return at(target, side * (bike and 1.0 or 1.45), seat.y + 0.15), at(target, side * (bike and 0.2 or 0.95), seat.y)
  end
  M.window = window
  function M.come(u, now, target, ped)           -- to your window. true, nil or "no"
    hold(u)
    local spot = window(u, target, ped)
    local d = flat(pos(u.officer), spot)
    u.walk = u.walk or {since = now, best = d, bestAt = now, told = -9999, from = d}
    local w = u.walk
    if d < w.best - 0.4 then w.best, w.bestAt = d, now end
    w.d = d
    if d <= 0.6 or d <= 1.1 and now - w.bestAt > 1500 then
      log("officer: at the window%s after %.0f s, %.1f m from his place", u.other and " of the other side" or "", (now - w.since) / 1000, d)
      n("TASK::CLEAR_PED_TASKS", u.officer, false, false)
      return true
    end
    if now - w.bestAt > 7000 or now - w.since > 40000 then      -- no nearer: round the other side, then it does not work
      if u.other or not (target and carOf(ped) == target) then return "no" end
      log("officer: does not get to your window, %.1f m away. Round the other side", d)
      u.other, u.walk = true, nil
      return nil
    end
    if now - w.told > 4000 or now - w.told > 1500 and speed(u.officer) < 0.2 then w.told = now; walk(u.officer, spot) end
  end
  function M.look(u, now, ped)                   -- he turns to you; answers by how many degrees he looks past you
    local a = off(u.officer, pos(ped))
    if a > 25 and now - (u.turnAt or -9999) > 1900 then u.turnAt, u.turns = now, (u.turns or 0) + 1; face(u.officer, ped) end
    return a
  end
  function M.guard(u, now, ped)                  -- the second one stays at the patrol car and looks over to you
    local p = u.partner
    if not p or u.guarding == "stands" or carOf(p) then return end
    local spot = at(u.car, -1.7, 1.6)
    if not u.guarding then u.guarding, u.guardAt = "walks", now; walk(p, spot) return end
    if u.guarding == "walks" and (flat(pos(p), spot) < 0.9 or now - u.guardAt > 9000) then u.guarding, u.guardAt = "turns", now; face(p, ped) return end
    if u.guarding == "turns" and now - u.guardAt > 2000 then u.guarding = "stands"; S.pose(p, "police") end
  end
  function M.toBoot(u, target) walk(u.officer, at(target, -0.4, -3.1)) end      -- the search: to the back of your car
  function M.away(u, target)                     -- metres between him and the driver's window, for the log and the test
    local ped = S.me()
    local _, glass = window(u, target, ped)
    return flat(pos(u.officer), glass)
  end

  -- ---------------------------------------------------------------- and away
  function M.back(u, now)                        -- both to their car and in. true once they sit
    if not u.fixed and carOf(u.officer) == u.car and (not u.partner or carOf(u.partner) == u.car) then return true end      -- they never got out
    hold(u)
    if not u.backAt then
      u.backAt, u.enterAt = now, {}
      for _, p in ipairs({u.officer, u.partner}) do S.still(p) end
    end
    local out = 0
    for _, p in ipairs({u.officer, u.partner}) do
      if carOf(p) ~= u.car then
        out = out + 1
        local seat = p == u.driver and -1 or 0
        if now - u.backAt > 22000 and not S.seen(pos(p)) or now - u.backAt > 30000 then n("PED::SET_PED_INTO_VEHICLE", p, u.car, seat)
        elseif now - (u.enterAt[p] or -9999) > 7000 then u.enterAt[p] = now; n(ENTER, p, u.car, 15000, seat, 1.0, 1) end
      end
    end
    if out == 0 and now - u.backAt > 1000 then log("patrol car: both are back in after %.0f s", (now - u.backAt) / 1000) return true end
    if now - u.backAt > 34000 then return true end
  end

  -- ---------------------------------------------------------------- the checkpoint: one car at the side of your road, both outside
  function M.post(target)                        -- answers the unit, or nil and why. u.at: where; u.h: the way you come
    local p, h = pos(target), heading(target)
    local lane, place, way = half(p, h), nil, nil
    for _, d in ipairs({215, 240, 190}) do
      local r, w = road({x = p.x - math.sin(h) * d, y = p.y + math.cos(h) * d, z = p.z}, 40)
      local away = r and flat(r, p)
      if away and away > 170 and away < 270 and math.abs(r.z - p.z) < 25 then
        w = along(w, h, lane)                    -- the other half is no place for it: you never get there
        if w and math.cos(w - h) > 0.7 then place, way = r, w break end
      end
    end
    if not place then return nil, "no road straight ahead" end
    local function edge(along, side) return {x = place.x - math.sin(way) * along + math.cos(way) * side, y = place.y + math.cos(way) * along + math.sin(way) * side, z = place.z} end
    local u = {state = "making", start = vh.ticks(), target = target, most = 2, first = math.random(#PEOPLE), moved = 0, post = true, at = edge(-6, 2.2), middle = place, h = way}
    vh.after(0, function()
      local e = car(u, edge(4, 4.2), way)
      if u.state == "gone" then return drop(u, e) end
      if not e then return fail(u, "no patrol car could be placed") end
      u.car = e
      n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", e, true, 0, false)
      n("VEHICLE::SET_VEHICLE_ENGINE_ON", e, true, true, false)
      vh.wait(400)
      if u.state == "gone" then return end
      if not there(e) then return fail(u, "the patrol car is gone") end
      hold(u)
      for i = 1, 2 do
        vh.wait(150)
        if u.state == "gone" then return end
        local q = person(u, i, i == 1 and u.at or edge(1, 6.2), way + math.pi)
        if u.state == "gone" then return drop(u, q) end
        if q then if i == 1 then u.officer = q else u.partner = q end end
      end
      if not u.officer then u.officer, u.partner = u.partner, nil end
      if not u.officer then return fail(u, "no officer could be placed") end
      u.driver, u.guarding = u.partner or u.officer, "stands"
      S.pose(u.officer, "flagger")
      if u.partner then S.pose(u.partner, "police") end
      light(u, "quiet")
      u.state = "driving"
      log("checkpoint: %s with %d officer(s) stands %.0f m ahead of you", u.model, u.partner and 2 or 1, flat(place, p))
    end)
    return u
  end
  M.speed, M.inside, M.heading = speed, inside, heading
  return M
end
