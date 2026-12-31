-- Car care, an old car on the road: brakes that take longer, hazard lights, a breakdown at the roadside and a cold morning. Own switches; all but
-- the hazard lights are off, in testing: nobody has seen them in the game yet. The hazard lights were seen on 2026-12-27.
--   brakes      the game has no function for them. While you brake hard with worn ones the tyres hold less (VEHICLE::_0x119635536CC86D8E, SET_VEHICLE_
--               REDUCE_GRIP, as bald tyres do), so the way gets longer. Given back when you let go. From 70 % worn above 80 kph, from 90 % always
--   hazards     the car's own hazard light (vh.hazard_lights). Without one the two sides take turns, a second each
--   breakdown   a worn-out engine (90 %) gives up on the way, at most once in fifteen minutes, never in a mission, with the police after you or on two
--               wheels. The engine health goes to 0, which the game itself shows. Look under the bonnet (two tries), or have it seen to
--   cold start  a weak battery (from 80 %) turns over a few times before the engine runs, longer at night and in the rain
-- H: {n, cfg, me, pos, say, cur, keep, once, GRIP, rain}
return function(vh, H)
  local n, cfg, M = H.n, H.cfg, {}
  local LIGHT, ENGINE, HEALTH = "VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", "VEHICLE::SET_VEHICLE_ENGINE_ON", "VEHICLE::SET_VEHICLE_ENGINE_HEALTH"
  local PAUSE, TRIES = 900000, 2
  local down, haz, crank, prompt, work             -- down: {car, rec, at, tries, parked}; haz: {car, side, at, whole}; crank: {car, till, at, on}
  local nextDown, was, wasAt, less = 0, 0, 0, nil
  M.luck = function(share) return math.random() < share end
  local function there(e) return e ~= nil and n("ENTITY::DOES_ENTITY_EXIST", e) == true end
  local function quiet()                          -- may a car give up now?
    local p = H.me()
    return p and (not vh.has("mission") or vh.mission() == false) and (n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) or 0) == 0
  end

  -- ---------------------------------------------------------------- hazard lights
  function M.hazard(on, car)
    if haz then
      if haz.whole then if there(haz.car) then vh.hazard_lights(haz.car, false) end
      elseif there(haz.car) then n(LIGHT, haz.car, false, false) n(LIGHT, haz.car, true, false) end
      haz = nil
    end
    car = car or H.cur() and H.cur().car
    if on and there(car) then
      haz = {car = car, side = false, at = 0}
      if vh.has("hazard_lights") then haz.whole = vh.hazard_lights(car, true) == true end   -- a no: they take turns here
    end
    return haz ~= nil
  end
  function M.blinking() return haz ~= nil end
  local function blink(now)
    if not haz or now < haz.at then return end
    if not there(haz.car) then haz = nil return end
    if haz.whole then haz.at = now + 1000 return end
    n(LIGHT, haz.car, haz.side, false)
    haz.side, haz.at = not haz.side, now + 1000
    n(LIGHT, haz.car, haz.side, true)
  end

  -- ---------------------------------------------------------------- brakes
  local function grip(car, on)
    if on == (less ~= nil) then return end
    if on then less = car pcall(n, H.GRIP, car, true)
    else local c = less less = nil if there(c) and not (H.cur() and H.cur().applied and H.cur().applied.slip) then pcall(n, H.GRIP, c, false) end end
  end
  local function brakes(now)                      -- ten times a second
    local c = H.cur()
    if not c or not cfg.badbrakes or not cfg.wear or not cfg.parts then return grip(nil, false) end
    if now < wasAt + 100 then return end
    local speed, dt = n("ENTITY::GET_ENTITY_SPEED", c.car) or 0, (now - wasAt) / 1000
    local slower = wasAt > 0 and dt < 0.5 and (was - speed) / dt or 0      -- m/s in a second
    was, wasAt = speed, now
    local worn = c.rec.brakes
    if less then
      if slower < 1 or speed < 3 then grip(nil, false) end
    elseif slower > 3.5 and slower < 40 and (worn >= 0.9 and speed > 5 or worn >= 0.7 and speed > 22) and not (c.applied and c.applied.slip) then
      grip(c.car, true)
      H.once("brakes", string.format("worn brakes (%d %%): less grip while braking at %.0f m/s", math.floor(worn * 100), speed))
    end
  end

  -- ---------------------------------------------------------------- a breakdown
  local function shut() if prompt then vh.note_close(prompt) prompt = nil end end
  local function still() if work then local p = H.me() work = nil vh.task_line("car-care-hood") if p then n("TASK::CLEAR_PED_TASKS", p, true, false) end end end
  function M.down() return down ~= nil end
  function M.fixed(car)                           -- a workshop, the mechanic, or your own hands
    local d = down
    if not d or car and tostring(car) ~= tostring(d.car) then return end
    down = nil
    shut() still()
    if haz and tostring(haz.car) == tostring(d.car) then M.hazard(false) end
    if there(d.car) then n(HEALTH, d.car, 1.0) n("VEHICLE::SET_VEHICLE_UNDRIVEABLE", d.car, false) end
    vh.log("car-care: the breakdown is over")
  end
  function M.fail(c)                              -- the engine gives up; the car rolls on
    if down then return end
    down, nextDown = {car = c.car, rec = c.rec, at = vh.ticks(), tries = 0}, vh.ticks() + PAUSE
    n(HEALTH, c.car, 0.0)
    n(ENGINE, c.car, false, true, true)
    M.hazard(true, c.car)
    vh.log(string.format("car-care: a breakdown, engine worn %d %%, engine health set to 0", math.floor(c.rec.wear * 100)))
    vh.note{kind = "alarm", title = "Car care", text = "The engine gives up. Let it roll to the roadside, then look under the bonnet or call the roadside service", seconds = 10}
  end
  local function hood()
    local d, p = down, H.me()
    if not d or work or not p then return end
    shut()
    work = {at = vh.ticks(), pos = H.pos(p)}
    n("TASK::TASK_START_SCENARIO_IN_PLACE_HASH", p, vh.joaat("vehicle_interact_car_inspectengine"), 0, true, 0, -1.0, false)
  end
  local function fiddle(now)
    local p = H.me()
    if not down or not p or n("ENTITY::IS_ENTITY_DEAD", p) then return still() end
    local a = H.pos(p)
    if math.sqrt((a.x - work.pos.x) ^ 2 + (a.y - work.pos.y) ^ 2) > 2.5 then still() return vh.notify("Car care: you stopped before it was done") end
    local part = (now - work.at) / 7000
    if part < 1 then return vh.task_line("car-care-hood", {left = "Under the bonnet", right = math.floor(part * 100) .. " %", progress = part}) end
    still()
    down.tries = down.tries + 1
    if M.luck(down.tries == 1 and 0.45 or 0.6) then
      down.rec.wear = math.min(down.rec.wear, 0.88)
      M.fixed()
      H.keep()
      vh.notify("Car care: it runs again. It will not hold for long, drive to a workshop")
    elseif down.tries >= TRIES then vh.notify("Car care: that is more than you can mend. The roadside service comes to you")
    else vh.notify("Car care: nothing. Try once more, or call the roadside service") end
  end
  local function broken(now)
    local d, p = down, H.me()
    if not there(d.car) then down = nil shut() still() if haz then haz = nil end return end
    if not cfg.breakdown or not cfg.wear or vh.has("mission") and vh.mission() == true then return M.fixed() end      -- a mission never waits for a car
    n(ENGINE, d.car, false, true, true)
    if work then return fiddle(now) end
    if not p or H.cur() or d.tries >= TRIES or H.lying() then return shut() end
    local at = n("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", d.car, {x = 0.0, y = 2.6, z = 0.0})
    local a = H.pos(p)
    if at and math.sqrt((a.x - at.x) ^ 2 + (a.y - at.y) ^ 2) < 3 then
      prompt = prompt or vh.prompt{text = "Look under the bonnet", at = at, radius = 3, on_use = hood}
    else shut() end
  end
  -- The game never says "on all wheels" of a motorbike (measured on 2026-12-25): what is not in the air and stands upright is on the road too.
  local function grounded(v)
    return n("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) ~= false or n("ENTITY::IS_ENTITY_IN_AIR", v) == false and (n("ENTITY::GET_ENTITY_UPRIGHT_VALUE", v) or 0) > 0.5
  end
  function M.drive(c, km, speed)                  -- twice a second at the wheel
    if not cfg.breakdown or down or c.rec.wear < 0.9 or speed < 10 or vh.ticks() < nextDown then return end
    if not grounded(c.car) or not quiet() then return end
    if M.luck(km * (c.rec.wear >= 0.98 and 0.6 or 0.25)) then M.fail(c) end      -- on average after 1.7 or 4 km
  end

  -- ---------------------------------------------------------------- a cold start
  function M.start(c)                             -- true: this start is ours
    if not cfg.cold or not cfg.parts or c.rec.battery < 0.8 or c.rec.fuel <= 0 or (c.speed or 0) >= 1 then return false end
    local hour = n("CLOCK::GET_CLOCK_HOURS") or 12
    local long = 1500 + (c.rec.battery - 0.8) * 10000 + ((hour >= 22 or hour < 7) and 1200 or 0) + (H.rain() > 0.1 and 800 or 0)      -- up to 5.5 s
    crank = {car = c.car, till = vh.ticks() + long, at = 0, on = true}
    H.say(c.rec.battery >= 0.95 and "the battery is nearly flat, the engine takes a moment" or "the engine turns over, but does not start at once")
    vh.log(string.format("car-care: a cold start, battery worn %d %%, %.1f s", math.floor(c.rec.battery * 100), long / 1000))
    return true
  end
  local function turn(now)                        -- on for a moment, off again: it sounds like trying
    if not there(crank.car) or not H.cur() then crank = nil return end
    if now >= crank.till then n(ENGINE, crank.car, true, false, false) crank = nil return end
    if now < crank.at then
      if not crank.on then n(ENGINE, crank.car, false, true, false) end
      return
    end
    crank.on = not crank.on
    crank.at = now + (crank.on and 220 or 900)
    n(ENGINE, crank.car, crank.on, not crank.on, false)
  end
  function M.cranking() return crank ~= nil end

  local nextLook = 0
  function M.frame(now)
    if haz then blink(now) end
    if crank then turn(now) end
    if cfg.badbrakes or less then brakes(now) end
    if down and now >= nextLook then nextLook = now + 250 broken(now) end
  end
  function M.leave() grip(nil, false) was, wasAt, crank = 0, 0, nil end
  function M.stop() M.leave() M.hazard(false) if down then M.fixed() end shut() still() end
  function M.text() return down and (down.tries >= TRIES and "broken down: call the roadside service" or "broken down: look under the bonnet") or haz and "hazard lights on" or "it runs" end
  return M
end
