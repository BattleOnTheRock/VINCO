-- City services, the bus you can see: a real one drives up to the station, you get in, and it drives to the other station by itself, like
-- the cabs of the part Rides. One key skips the rest of the way; then, and whenever it gets stuck, the picture goes dark and you are at the station,
-- as without a bus. The vehicle and its driver are those of crew.lua (a unit without a crew: count = 0).
--   F.start(me, from, to, done)   done("arrived"), done("dark") (go on in the dark) or done("off", why) (called off: the fare goes back)

return function(vh, H)
  local n, crews, S = H.n, H.crews, H.S
  local alive, there, pos, flat, carOf = crews.alive, crews.there, crews.pos, crews.flat, crews.carOf
  local function log(...) H.log(string.format(...)) end
  local CARS = {{"bus2"}, {"airbus"}, {"rentalbus"}, {"coach"}}
  local DRIVERS = {"s_m_x_aa_driverbus_00", "s_f_x_aa_driverbus_00", "s_m_x_aa_drivercoachbus_00"}
  local BOARD, IN, STAND, SLOW = 60000, 14000, 40000, 120000      -- ms: it waits for you; until you sit; standing still; getting no nearer
  local b                                        -- {me, to, done, unit, step = "coming"/"waits"/"boards"/"rides"/"leaves"}
  local F = {}

  local function prompt(id) if b and b.prompt then vh.note_close(b.prompt); b.prompt = nil end if b then b.prompt = id end end
  -- Up from the seat is not out: in a bus you can stand in the aisle, the game says "in no vehicle", and the bus drives off with you
  -- (seen in the ambulance on 2026-12-25). So the place decides. Or it puts you out through the windscreen: 7.5 m ahead of its middle, 1.4 m up, and you
  -- fell on your face (2026-12-26). So the strip before and behind it counts as well.
  local function aisle(p, car)
    if not alive(p) or not there(car) or carOf(p) then return false end
    local o = n("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", car, pos(p))
    return type(o) == "table" and math.abs(o.x) < 1.6 and math.abs(o.y) < 9.5 and o.z > -1.5 and o.z < 2.5
  end
  local function setDown(p, car)                 -- on the side of the kerb
    local to = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", car, {x = 2.8, y = 2.0, z = 0.0})
    if type(to) ~= "table" then return end
    n("TASK::CLEAR_PED_TASKS_IMMEDIATELY", p, true, false)      -- also up again, if it threw you
    local way = n("ENTITY::GET_ENTITY_HEADING", p)              -- setting somebody down seems to turn them to the north
    n("ENTITY::SET_ENTITY_COORDS_NO_OFFSET", p, to, false, false, false, 0.0)
    if type(way) == "number" then n("ENTITY::SET_ENTITY_HEADING", p, way) end
    n("PHYSICS::ACTIVATE_PHYSICS", p) n("ENTITY::SET_ENTITY_VELOCITY", p, {x = 0.0, y = 0.0, z = -0.5})
    log("you still stood in the bus: set down beside it")
  end
  local function finish(how, why)
    local r = b
    if not r then return end
    prompt(nil)
    b = nil
    vh.task_line("bus")
    vh.emit("stage_people", {from = "city-services.bus", n = 0})
    log("bus to %s: %s%s", r.to.name, how, why and ", " .. why or "")
    if r.unit then
      if how ~= "arrived" and alive(r.me) and there(r.unit.car) and carOf(r.me) == r.unit.car then n("PED::_WARP_PED_OUT_OF_VEHICLE", r.me) end
      if how ~= "dark" and aisle(r.me, r.unit.car) then setDown(r.me, r.unit.car) end
      crews.over(r.unit, how)
    end
    r.done(how, why)
  end
  local function goal()                          -- where the bus stops at the other station
    local p = b and H.roadside(b.to, b.to.ground or pos(b.me).z)
    return p or b and {x = b.to.x, y = b.to.y, z = b.to.ground or pos(b.me).z}
  end
  local function aboard(u, now)                  -- four times a second, from the moment it stands at the first station
    local r = b
    if not r or r.unit ~= u then return end
    local inside = carOf(r.me) == u.car
    if r.step == "coming" then
      crews.halt(u)
      r.step, r.since = "waits", now             -- it stops up to 16 m from you, measured to its middle: with 9 m there was no hint where you stood (12 m, 2026-12-28)
      prompt(vh.prompt{text = "Get on the bus", entity = u.car, radius = 16, on_use = function()
        if b ~= r or r.step ~= "waits" then return end
        for _, seat in ipairs({1, 2, 0, 3, 4}) do
          if n("VEHICLE::IS_VEHICLE_SEAT_FREE", u.car, seat) then
            r.step, r.since, r.seat = "boards", vh.ticks(), seat
            prompt(nil)
            n("TASK::TASK_ENTER_VEHICLE", r.me, u.car, 12000, seat, 1.0, 1)
            return
          end
        end
        finish("dark", "no seat is free")
      end})
      log("bus: it stands %.0f m from you", flat(pos(u.car), pos(r.me)))
    elseif r.step == "waits" then
      crews.halt(u)
      if inside then r.step, r.since = "boards", now return end
      if now - r.since > BOARD then finish("off", "you did not get on") end
    elseif r.step == "boards" then
      crews.halt(u)
      if not inside then
        if now - r.since > IN then
          if r.helped then return finish("dark", "you did not get in") end
          r.helped, r.since = true, now          -- the way to the door is blocked: put onto the seat
          n("PED::SET_PED_INTO_VEHICLE", r.me, u.car, r.seat or 1)
        end
        return
      end
      prompt(vh.prompt{text = "Skip the ride", entity = u.car, radius = 12, on_use = function() if b == r then finish("dark", "skipped") end end})
      local g = goal()
      r.step, r.since, r.begun, r.best, r.bestAt, r.stood = "rides", now, now, nil, now, nil
      r.goal, r.len = g, math.max(1, flat(pos(u.car), g))
      u.speed = 15.0
      crews.go(u, g)
      log("bus: you sit in it (%s), %.0f m to %s", r.helped and "put there" or "by yourself", r.len, r.to.name)
    elseif r.step == "rides" then
      if not inside then return finish("off", "you got off") end
      local d = flat(pos(u.car), r.goal)
      r.left = d
      if not r.best or d < r.best - 10 then r.best, r.bestAt = d, now end
      if (n("ENTITY::GET_ENTITY_SPEED", u.car) or 0) > 1 then r.stood = nil else r.stood = r.stood or now end
      if d < 400 and not r.sure then             -- near enough for the game to know its roads
        r.sure = true
        local g = goal()
        if flat(g, r.goal) > 10 then r.goal = g; crews.go(u, g) end
      end
      if d < 18 then r.step, r.since = "leaves", now; crews.halt(u); prompt(nil); n("TASK::TASK_LEAVE_ANY_VEHICLE", r.me, 0, 0) return end
      if r.stood and now - r.stood > STAND or now - r.bestAt > SLOW then finish("dark", "stuck") end
    elseif r.step == "leaves" then
      crews.halt(u)
      if not inside and now - r.since > 800 and (not aisle(r.me, u.car) or now - r.since > 6000) then return finish("arrived") end
      if now - r.since > 8000 then n("PED::_WARP_PED_OUT_OF_VEHICLE", r.me); finish("arrived", "helped out") end
    end
  end
  function F.can() return b == nil and crews.can() and vh.has("prompt") and S.room() > 0 end
  function F.start(me, from, to, done)
    local r = {me = me, to = to, done = done, step = "coming", at = pos(me), start = vh.ticks()}
    b = r
    vh.emit("stage_people", {from = "city-services.bus", n = 1})
    r.unit = crews.send{name = "Bus", cars = CARS, people = DRIVERS, count = 0, roads = 90, near = 90, away = 190, park = 16, speed = 13.0, colour = "light_blue", siren = "off", calm = true, patience = 75, tries = 1,
      goal = function() return b == r and pos(r.me) or r.at end, place = function() end, aboard = aboard,
      ended = function(_, why) if b == r then r.unit = nil; finish(r.step == "coming" and "dark" or "off", why) end end}
  end
  function F.running() return b ~= nil end
  function F.text()
    if not b then return nil end
    if b.step == "rides" and b.left then return b.to.name .. ", " .. H.distText(b.left) end
    return b.step == "coming" and "The bus is on its way" .. (b.unit and b.unit.far and ", " .. H.distText(b.unit.far) or "") or b.step == "leaves" and "You are there" or "The bus is here: get on"
  end
  vh.every(1000, function()
    if not b then return end
    vh.task_line("bus", {left = "Bus", mid = F.text(), progress = b.step == "rides" and b.left and math.max(0, math.min(1, 1 - b.left / b.len)) or nil})
    if vh.ticks() - (b.told or -9e9) > 5000 then b.told = vh.ticks(); vh.emit("stage_people", {from = "city-services.bus", n = 1}) end
    if not alive(b.me) or b.me ~= S.me() then return finish("off", "you are down") end
    if H.mission() then finish("off", "a mission runs") end
  end)
  function F.stop(why) if b then finish("off", why or "called off") end end
  return F
end
