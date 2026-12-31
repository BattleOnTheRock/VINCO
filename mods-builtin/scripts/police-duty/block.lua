-- Police duty: half a roadblock ahead of the car you chase (in testing). One patrol car stands slanted on the half of the road they drive on, six
-- cones lead past it, and the other half stays open, for everybody. Measured on 2026-12-30: a road closed altogether for three minutes made 54 cars
-- turn round, and only a third of them drove on afterwards. So it is half of the road, and short:
--   built      while they are still 100 to 200 m away, once in each chase, not where you look right at it, not on top of somebody
--   they       brake and wind through, swerve past it fast, or give up before it. The dice say which, once
--   others     are led past slowly instead of turning round: six at the most, everybody else drives as the game wants
--   the strip  on the open half when the rules of spikes.lua hold: from a minute of the chase, once, nobody else near, for a moment only
--   gone       ten seconds after they are through, sixty seconds after it was built at the latest, and with the end of the chase
-- The patrol car is held fast (it creeps three metres otherwise) and set free before it is given back (it would stand for ever otherwise): its
-- officer drives it away. For you as the one who flees there is none yet: what the game itself does at three stars has not been measured.
return function(vh, H, S)
  local M = {}
  local P = H.spikes.P
  local HALF, FREE = 3.8, 3.2                     -- metres across the road: the slanted car; what stays open beside it at least
  local PATIENCE, NEAREST = 6000, 75              -- ms for a gap in the traffic; metres they are away at least when it is built
  local SLANT = 22                                -- degrees
  local LEAST, MOST = 100, 200                    -- metres of road between them and the place
  local AFTER, LONG, AGAIN = 10000, 60000, 20000  -- ms: after they are through; at the most; before another try
  local REACT, GUIDED, FAST, SLOW, WALK = 70, 6, 18.0, 9.0, 6.0      -- metres; others steered at once; m/s: swerving, braking, everybody else
  local GIVE_UP, BRAKE = 25, 60                   -- of a hundred: up to here they give up; up to here they brake; the rest swerves
  local CONES = {"prop_am_roadcone_light_01a", "prop_am_roadcone_01a"}
  local x                                         -- {c, car, place, state = "search|build|up|through", since, car_, who, set, open, beyond, guide}
  local function n(name, ...) return vh.native(name, ...) end
  local function try(name, ...) return pcall(n, name, ...) end
  local function log(text, ...) vh.log("police-duty: roadblock: " .. string.format(text, ...)) end
  local function speed(car) return n("ENTITY::GET_ENTITY_SPEED", car) or 0 end
  local function story(p) return vh.has("story_person") and vh.story_person(p) == true end
  local function spot(place, on, side) local p = P.plus(P.plus(place.road, place.side, side), place.way, on) return p end
  function M.shape(place)                         -- where everything stands. on: metres along the way they drive, side: to its right
    local h = math.atan(-place.way.x, place.way.y)
    local open = place.wide - HALF
    local o = {car = spot(place, 0, place.right - HALF / 2), heading = h + math.rad(SLANT), open = spot(place, 6, -place.left + open / 2), beyond = spot(place, 28, -place.left + open / 2), free = open, cones = {}}
    for i = 0, 3 do o.cones[#o.cones + 1] = spot(place, -22 + 5 * i, place.right - 0.5 - (HALF - 0.5) * i / 3) end
    for _, on in ipairs({-2.5, 4}) do o.cones[#o.cones + 1] = spot(place, on, place.right - HALF - 0.1) end
    return o
  end
  local function lights(car, on)
    for _, name in ipairs({"VEHICLE::SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON", "VEHICLE::_0x1B9107B9A2DDFF65", "AUDIO::SET_SIREN_WITH_NO_DRIVER"}) do try(name, car, on) end
    try("VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS", car, true)
  end
  local function drive(who, car, to, v, how) n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", who, car, {x = to.x, y = to.y, z = to.z}, v, 0, 0, how, 4.0, 0.0) end
  local function wander(c)
    if H.call() == c and c.state == "driving" and S.alive(c.suspect) and S.car(c.suspect) == c.car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", c.suspect, c.car, 30.0, H.drives.rush, false) end
  end

  -- ---------------------------------------------------------------- the others
  local function letGo(o, key)
    local g = o.guide[key]
    o.guide[key] = nil
    if not g then return end
    S.claim(g.who, false)
    if S.alive(g.who) and S.there(g.car) and S.car(g.who) == g.car then
      n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", g.who, false)
      n("TASK::TASK_VEHICLE_DRIVE_WANDER", g.who, g.car, 16.0, H.drives.calm, false)
    end
  end
  local function guide(o, now)                    -- once a second
    local place, count, mine = o.place, 0, S.car(S.me())
    for key, g in pairs(o.guide) do
      if not S.there(g.car) or P.of(place, S.pos(g.car)) > 14 or now - g.since > 25000 then letGo(o, key) o.led = (o.led or 0) + 1 else count = count + 1 end
    end
    if o.strip then return end
    for _, v in ipairs(vh.nearby_vehicles(120, 32)) do
      if count >= GUIDED then return end
      local key = tostring(v)
      if v ~= o.car and v ~= mine and v ~= o.unit and not o.guide[key] and not o.seen[key] and S.there(v) then
        local p, h = S.pos(v), n("ENTITY::GET_ENTITY_HEADING", v) or 0
        local on, side = P.of(place, p), (p.x - place.road.x) * place.side.x + (p.y - place.road.y) * place.side.y
        if on < -8 and on > -60 and side > -1 and side < place.right + 2 and math.abs(p.z - place.at.z) < 5 and -math.sin(h) * place.way.x + math.cos(h) * place.way.y > 0.5 then
          local who = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
          if who and who ~= 0 and who ~= S.me() and S.alive(who) and not story(who) and not H.isOfficer(who) and not S.taken(who)
            and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", who) ~= true and n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) ~= true then
            S.claim(who)
            n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who, true)
            o.guide[key], o.seen[key], count = {car = v, who = who, since = now}, true, count + 1
            drive(who, v, o.shape.beyond, WALK, H.drives.calm)
          end
        end
      end
    end
  end

  -- ---------------------------------------------------------------- up and down
  local function down(o, now)                     -- now: nobody drives away, it is simply gone (death, a load, far away)
    P.lift(o.strip)
    for key in pairs(o.guide) do letGo(o, key) end
    local set = o.set
    o.set = nil
    if set then for _, e in ipairs(set) do if S.there(e) then vh.delete(e) end end S.strike(set) end      -- ours: a cone must not be left on the road
    local car, who = o.unit, o.who
    o.unit, o.who = nil, nil
    if car and S.there(car) then
      n("ENTITY::FREEZE_ENTITY_POSITION", car, false)
      lights(car, false)
      if not now and who and S.alive(who.ped) and S.car(who.ped) == car then
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", who.ped, false)
        n("TASK::TASK_VEHICLE_DRIVE_WANDER", who.ped, car, 14.0, H.drives.calm, false)
        S.leave(who, "the roadblock is over", "stay")
        vh.release(car)
        return
      end
      local me = S.me()
      if me and S.car(me) == car then vh.release(car) else vh.delete(car) end      -- you took it: it is not pulled away from under you
    end
    if who then S.leave(who, "the roadblock is over", "now") end
  end
  function M.over(why, now)                       -- the one way out
    local o = x
    if not o then return end
    x = nil
    down(o, now)
    log("over: %s; %d others were led past", why or "the call is over", o.led or 0)
  end
  local function free(o) if o.sent and o.state ~= "through" then wander(o.c) end end      -- the chase goes on: else they drive to the place and stop there
  local function none(why)                        -- not built: the radio says so, and another try is possible
    local o = x
    free(o)
    M.over(why)
    o.c.blockAt = vh.ticks() + AGAIN
    vh.notify("Dispatch: no roadblock. The place does not suit")
  end
  function M.on() return x and x.state end
  function M.why(c, now)                          -- why not just now; nil: go on
    if H.cfg.block == false then return "switched off" end
    if not c or c.state ~= "driving" or not c.car then return "only in a car chase" end
    if c.blocked then return "once in a chase" end
    if x or H.spikes.on() then return "it is on its way" end
    if now < (c.blockAt or 0) then return "a moment, please" end
    if speed(c.car) < 5 then return "they are too slow" end
  end
  -- Ordinary traffic passes the place all the time: on 2026-12-30 nothing was built because one car was within ten metres in that moment. Whoever
  -- drives is waited for, a few seconds. Whoever stands there for a second is a reason, and so is running out of time.
  local function inTheWay(o)                      -- -> a car that is there or will be in a second, and whether it stands
    for _, v in ipairs(vh.nearby_vehicles(120, 32)) do
      if S.there(v) and v ~= o.unit and math.abs(S.pos(v).z - o.shape.car.z) < 4 then
        local p, fast = S.pos(v), speed(v)
        local d = S.far(p, o.shape.car)
        if fast < 0.5 then                        -- parked beside the road is no reason, only where the patrol car would stand
          local dx, dy = p.x - o.shape.car.x, p.y - o.shape.car.y
          if math.abs(dx * o.place.way.x + dy * o.place.way.y) < 6.5 and math.abs(dx * o.place.side.x + dy * o.place.side.y) < 3.2 then return v, true end
        elseif d < 10 or d < 40 and S.far(P.plus(p, P.wayOf(math.deg(n("ENTITY::GET_ENTITY_HEADING", v) or 0)), fast), o.shape.car) < 5 then return v, false end
      end
    end
  end
  function M.clear(o)                             -- in a timer: waits until the place is free. -> nil, or why it is not
    local till, stood = vh.ticks() + PATIENCE, 0
    while true do
      local v, stands = inTheWay(o)
      if not v then return nil end
      stood = stands and stood + 1 or 0
      if stood >= 5 then return "somebody stands there" end
      if vh.ticks() >= till then return "the traffic does not leave a gap" end
      if o.sent and -P.of(o.place, S.pos(o.car)) < NEAREST then return "they are too near already" end
      vh.wait(200)
      if x ~= o then return "it is over" end
    end
  end
  local function build(o)                         -- in a timer: a moment for each of them
    local place, shape = o.place, o.shape
    local bad = M.clear(o)
    if x ~= o then return down(o, true) end
    if bad then return bad end
    local car
    for _, m in ipairs(H.patrols()) do
      local key = vh.find_model(m[1])
      car = key and vh.spawn_vehicle(key, {x = shape.car.x, y = shape.car.y, z = shape.car.z + 0.4}, shape.heading)
      if car then
        o.unit = car
        if x ~= o then return down(o, true) end
        n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
        try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, m[2])
        n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
        n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
        lights(car, true)
        n("ENTITY::FREEZE_ENTITY_POSITION", car, true)
        vh.wait(100)
        if x ~= o then return down(o, true) end
        local who = S.person{model = m[3], at = {x = shape.car.x + place.side.x * 3, y = shape.car.y + place.side.y * 3, z = shape.car.z}, heading = shape.heading}
        o.who = who                               -- without one it stands there empty and is deleted afterwards
        if x ~= o then return down(o, true) end
        if who then n("PED::SET_PED_INTO_VEHICLE", who.ped, car, -1) end
        break
      end
    end
    if not car then return "no car could be placed" end
    local list = {}
    for _, at in ipairs(shape.cones) do list[#list + 1] = {model = CONES, at = {x = at.x, y = at.y, z = at.z + 0.05}, heading = 0} end
    local set = S.things(list)
    o.set = set
    if x ~= o then return down(o, true) end
    for _, e in ipairs(set or {}) do if S.there(e) then n("OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY", e, true, true) n("ENTITY::FREEZE_ENTITY_POSITION", e, true) end end
    o.state, o.since, o.c.blocked = "up", vh.ticks(), true
    log("up, %.1f m of %.1f stay open, they are %.0f m away", shape.free, place.wide, -P.of(place, S.pos(o.car)))
  end
  function M.begin()                              -- the row and the key
    local c, now = H.call(), vh.ticks()
    local why = M.why(c, now)
    if why then return vh.notify("Police duty: no roadblock: " .. vh.translate(why)) end
    if vh.mission() == true or vh.paused() then return end
    local o = {c = c, car = c.car, state = "search", since = now, guide = {}, seen = {}}
    x = o
    vh.notify("Dispatch: we close half of the road ahead of them. Stay behind them")
    vh.after(0, function()
      local h = n("ENTITY::GET_ENTITY_HEADING", o.car) or 0
      local place, no = P.find(S.pos(o.car), {x = -math.sin(h), y = math.cos(h)}, {least = LEAST + 10, most = MOST - 20, free = HALF + FREE - P.ONE, pause = function() vh.wait(0) end})
      if x ~= o then return end
      if not place then return none(no) end
      o.place, o.shape, o.flat = place, M.shape(place), P.flat(o.car)
      if -P.of(place, S.pos(o.car)) < 60 or S.far(S.pos(o.car), place.at) < LEAST - 25 then return none("they are too near already") end      -- they drove on while the road was looked at
      if not S.me() or S.far(S.pos(S.me()), place.at) > 195 then return none("you are too far behind") end
      if P.sees(place.at) then return none("you look right at it") end
      o.state, o.sent = "build", true
      drive(c.suspect, o.car, place.at, math.max(18.0, speed(o.car)), H.drives.rush)
      n("PED::SET_PED_KEEP_TASK", c.suspect, true)
      local bad = build(o)
      if x == o and bad then return none(bad) end
    end)
  end

  -- ---------------------------------------------------------------- they come
  local SAID = {gives = "Dispatch: they stop at the roadblock", brakes = "Dispatch: they slow down at the roadblock", swerves = "Dispatch: they try to get past the roadblock"}
  local function react(o, s)
    local dice = math.random(100)
    o.does = dice <= GIVE_UP and "gives" or dice <= BRAKE and "brakes" or "swerves"
    if o.does == "gives" then n("VEHICLE::BRING_VEHICLE_TO_HALT", o.car, 14.0, 6, false, false)
    else drive(s, o.car, o.shape.beyond, o.does == "brakes" and SLOW or FAST, H.drives.rush) end
    log("they %s, %.0f m before it", o.does, -P.of(o.place, S.pos(o.car)))
    vh.notify(SAID[o.does])
  end
  local function strip(o, c, me, now)             -- on the open half: the same rules as everywhere
    local on, v = -P.of(o.place, S.pos(o.car)), speed(o.car)
    if o.strip then
      if P.flat(o.car) > o.flat and not o.hit then o.hit = true vh.notify("Dispatch: the strip has them, a tyre is flat. Stay on them") end
      if o.strip.set and (o.hit or P.look(o.strip, o.car, S.car(me), now)) then P.lift(o.strip) end
      return
    end
    if H.cfg.spikes == false or c.spiked or now - c.started < 60000 or o.does == "gives" or on < 0 or v < 5 or on / v > 6 or on / v < 3 or next(o.guide) then return end
    if S.far(S.pos(me), o.shape.open) > 118 or P.stranger(o.place, o.car, nil, math.max(P.NEAR, on)) or P.sees(o.shape.open) then return end
    local p = o.place
    o.strip, c.spiked = {at = o.shape.open, road = p.road, way = p.way, side = p.side, deg = p.deg, wide = p.wide, strips = 1}, true
    vh.after(0, function() P.lay(o.strip, false, {o.car, S.car(me)}) end)
    log("and a strip on the open half")
  end
  function M.tick(c, s, me, d, now)               -- four times a second while they drive
    local o = x
    if not o then return end
    if o.c ~= c or not S.there(o.car) then return M.over("another call") end
    if vh.mission() == true then free(o) return M.over("a mission begins") end
    if H.cfg.block == false then free(o) return M.over("switched off") end
    if o.state == "search" or o.state == "build" then return end
    local place = o.place
    if S.far(S.pos(me), place.at) > 200 then free(o) return M.over("far away", true) end
    if now - o.since > LONG then free(o) return M.over("the time is over") end
    if now >= (o.nextGuide or 0) then o.nextGuide = now + 1000 guide(o, now) end
    local on = P.of(place, S.pos(o.car))
    if o.state == "up" then
      if not o.does and on > -REACT and on < 0 then react(o, s) end
      strip(o, c, me, now)
      if o.does == "gives" and speed(o.car) < 2.5 and now >= (o.nextOut or 0) then o.nextOut = now + 2500 n("TASK::TASK_LEAVE_ANY_VEHICLE", s, 0, 0) end
      if on > 5 then
        o.state, o.through = "through", now
        P.lift(o.strip)
        wander(c)
        log("they are through (%s)", tostring(o.does))
      end
      return
    end
    if o.strip and P.flat(o.car) > o.flat and not o.hit then o.hit = true vh.notify("Dispatch: the strip has them, a tyre is flat. Stay on them") end
    local mine = S.car(me)
    if mine and not o.told and speed(mine) < 1 and P.of(place, S.pos(mine)) < 0 and S.far(S.pos(mine), place.at) < 25 then o.told = true vh.notify("Police duty: the other half of the road is open, drive past") end
    if now - o.through > AFTER then return M.over("they are through") end
  end
  vh.on("player_spawned", function() M.over("a load", true) end)
  vh.on("player_died", function() M.over("you died", true) end)
  vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then M.over("in custody", true) end end)
  return M
end
