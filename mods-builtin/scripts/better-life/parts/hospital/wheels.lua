-- A vehicle that a mod puts on a road far from you: does it stand, and does it roll? Built-in, VINCO (PolyForm Noncommercial 1.0.0), own work.
-- The same file lies in every mod that uses it (tests/stage_copies_test.py).
-- On 2026-12-28 a tow truck stood for 120 s at 0.0 m/s, on two more roads as well, though the same way had worked for an ambulance. What a
-- script makes can sleep where it was made until something wakes it (seen with the cars of the menu), and the ground there may not be loaded
-- yet. So: ask for the ground first, wake it, look whether it rolls, wake it once more, and in the end take another one.
-- W.loaded(p): the game has the ground there. W.await(p, ms, gone): wait for that. W.down(car, at, way): onto its wheels and awake.
-- W.stands(u, now): "wake" or "other" while u.car has not rolled since it was put there. W.other(...): another one of the same kind.
-- W.state(car, driver), W.ready(car, driver): for the log.
-- The run at 01:24 of that day: the third truck stood 78 m away on loaded ground, on its wheels, and slept; waking it did not help. So it is woken
-- in steps, each with a line of its own, and the second replacement is another model.
return function(vh, n)
  local W = {}
  local ROLLS, WAKE, OTHER = 3, 5000, 16000      -- metres that count as rolling; ms after which it is woken, and given up
  local PUSHED = 15                              -- metres after the push: less it may have coasted
  local FAR = 120                                -- further from you the game never said that the ground is loaded, not after 6 s either (160 and 175 m, 2026-12-28)
  local function try(name, ...)
    local ok, v = pcall(n, name, ...)
    if ok then return v end
    return nil                                   -- a value all the same: tostring() wants one
  end
  local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2) end
  local function ent(e) return e ~= nil and e ~= 0 and e or nil end

  function W.loaded(p)                           -- a game that cannot say it counts as yes: then all is as it was before
    local at = {x = p.x, y = p.y, z = p.z}
    try("STREAMING::REQUEST_COLLISION_AT_COORD", at)
    return try("ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION", at) ~= false
  end
  function W.await(p, ms, gone)                  -- in a timer only; far away it is asked for, but not waited for
    local me = ent(try("PLAYER::PLAYER_PED_ID"))
    local at = me and try("ENTITY::GET_ENTITY_COORDS", me, true)
    if at and flat(at, p) > FAR then W.loaded(p) return true end
    local till = vh.ticks() + ms
    while not W.loaded(p) do
      if vh.ticks() >= till or gone() then return false end
      vh.wait(250)
    end
    return true
  end
  function W.wake(car)
    n("ENTITY::FREEZE_ENTITY_POSITION", car, false)
    try("ENTITY::SET_ENTITY_DYNAMIC", car, true)
    try("PHYSICS::ACTIVATE_PHYSICS", car)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, true, true, false)
  end
  -- Answers whether it stands on its wheels; the game's yes to "properly on the ground" proves nothing. In a timer only: it may wait half a second.
  function W.down(car, at, way)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
    W.wake(car)
    if try("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", car) ~= false then return true end
    vh.wait(400)                                 -- awake it falls the last bit by itself
    if not n("ENTITY::DOES_ENTITY_EXIST", car) then return false end
    if try("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", car) ~= false then return true end
    n("ENTITY::SET_ENTITY_COORDS", car, {x = at.x, y = at.y, z = at.z + 0.5}, false, false, false, false, -1.0)
    n("ENTITY::SET_ENTITY_HEADING", car, way)
    n("VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY", car, true, 0, false)
    W.wake(car)
    return try("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", car) ~= false
  end
  local STEPS = {                                -- after the waking, one after the other: ms, what, the call
    {7000, "undriveable off", function(car) try("VEHICLE::SET_VEHICLE_UNDRIVEABLE", car, false) end},
    {9000, "handbrake off", function(car) try("VEHICLE::SET_VEHICLE_HANDBRAKE", car, false) end},
    {11000, "a push of 3 m/s", function(car) try("VEHICLE::SET_VEHICLE_FORWARD_SPEED", car, 3.0, false) end},
  }
  -- Only until it has rolled once: later it may stand in a jam. u.moved: how often it was put onto another road. A red light is no fault.
  -- say(text): a line for the log.
  function W.stands(u, now, say)
    local r = u.rolls
    if r and r.done and r.car == u.car and r.moved == u.moved then return end      -- it has rolled: nothing more is asked of the game
    local c = n("ENTITY::GET_ENTITY_COORDS", u.car, true)
    if not r or r.car ~= u.car or r.moved ~= u.moved then
      r = {car = u.car, moved = u.moved, at = c, since = now, woken = false, done = false}
      u.rolls = r
    end
    local far = flat(c, r.at)
    if far > (r.step == #STEPS and PUSHED or ROLLS) then
      r.done = true
      if r.woken then say(string.format("it rolls, %.0f m by now; the last thing tried: %s", far, r.step and STEPS[r.step][2] or "waking it")) end
      return
    end
    if now - r.since < WAKE then return end
    if try("VEHICLE::IS_VEHICLE_STOPPED_AT_TRAFFIC_LIGHTS", u.car) == true then r.since = now return end
    if not r.woken then r.woken = true say(W.ready(u.car, u.driver)) return "wake" end
    local step = STEPS[(r.step or 0) + 1]
    if step and now - r.since >= step[1] then
      r.step = (r.step or 0) + 1
      say(string.format("still stands, %.1f m from where it was put, %.1f m/s; now: %s", far, try("ENTITY::GET_ENTITY_SPEED", u.car) or 0, step[2]))
      step[3](u.car)
      return
    end
    if now - r.since >= OTHER then r.done = true return "other" end
  end
  -- Another one, with the same people in it. m = {model, look, its own people or nil}: the one that does not roll; who = {{person, seat}, ...}.
  -- cars: given for the second one, then it is another model of the list if there is one, whose doors fit the uniform and which has seats for all.
  -- The old one is left to the caller, who first keeps the new one. Answers the vehicle and what was taken.
  function W.other(m, cars, at, way, who, gone)
    local list = {}
    for _, c in ipairs(cars or {}) do if c[1] ~= m[1] and c[3] == m[3] then list[#list + 1] = c end end
    list[#list + 1] = m
    for _, c in ipairs(list) do
      local key = vh.find_model(c[1])
      local car = key and ent(vh.spawn_vehicle(key, {x = at.x, y = at.y, z = at.z + 0.6}, way))
      if car and gone() then vh.delete(car) return nil end
      if car and c ~= m and (try("VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS", car) or 0) < #who - 1 then vh.delete(car) car = nil end
      if car then
        n("ENTITY::SET_ENTITY_AS_MISSION_ENTITY", car, true, true)
        if c[2] then try("_UNNAMED::_APPLY_VEHICLE_PRESET_BY_HASH", car, c[2]) end
        for _, w in ipairs(who) do n("PED::SET_PED_INTO_VEHICLE", w[1], car, w[2]) end
        return car, c
      end
    end
  end
  -- Could it drive at all, and does our driver sit where it is steered?
  function W.ready(car, driver)
    local function word(v) if v == nil then return "?" end return v and "yes" or "no" end
    local engine, seat = try("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", car), ent(try("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1))
    return string.format("driveable %s, engine %s (1: whole), handbrake %s, at the wheel: %s, that seat free %s, door lock %s",
      word(try("VEHICLE::IS_VEHICLE_DRIVEABLE", car, false, false)), type(engine) == "number" and string.format("%.2f", engine) or "?", word(try("VEHICLE::_0x2BDACD959D4223F0", car)),
      not seat and "nobody" or seat == driver and "our driver" or "somebody else", word(try("VEHICLE::IS_VEHICLE_SEAT_FREE", car, -1)), tostring(try("VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS", car)))
  end
  -- Whether the engine runs the game does not tell: no such function is known to us.
  function W.state(car, driver)
    local function word(v) if v == nil then return "?" end return v and "yes" or "no" end
    local high, kind = try("ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", car, false), try("TASK::GET_ACTIVE_VEHICLE_MISSION_TYPE", car)
    return string.format("frozen %s, asleep %s, waits for the ground %s, ground loaded %s, %s m above it, the driver's task %s (1: runs), kind %s",
      word(try("ENTITY::_IS_ENTITY_FROZEN", car)), word(try("ENTITY::IS_ENTITY_STATIC", car)), word(try("ENTITY::IS_ENTITY_WAITING_FOR_WORLD_COLLISION", car)),
      word(try("ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY", car)), type(high) == "number" and string.format("%.1f", high) or "?",
      tostring(try("TASK::GET_SCRIPT_TASK_STATUS", driver, 0, true)), tostring(kind))
  end
  return W
end
