-- Police duty, the speed radar on patrol (in testing): one line says how fast the car ahead of you is and what is allowed there.
--   which car      always exactly one. You drive: the one ahead in your lane. You stand: the one nearest to where you look, coming or
--                  going. It is kept until it is clearly gone, so the line does not jump between two lanes
--   too fast       over the limit of the road that car is on, plus the margin of the page, for HOLD ms and not for one picture. Then the
--                  value is held with car and limit, one note comes, and a key in your car stops them. Once for each car, with a rest after it
--   the key        holds what is measured now, or clears what is held
--   the stop       duty.lua asks take(car): "too fast" is then a reason of its own there, a warning or a ticket by how much it was
--   somebody fast  drives everybody by the rules for minutes, an ordinary car ahead of you gets faster for a while. Rare, and never twice for one
--   not measured   a car with its siren on, officers, somebody of the story, cars of our own scenes. No limit known: the speed alone, no alarm
--   gone           the held value ends with the car, with your duty and with the stop
-- Nothing is kept but the rows of the page. The limit of a car that is not yours was only read in the program, never seen: the log says for a
-- minute of patrol how many cars were measured, how many had a limit and how fast they were ("speed radar: one minute").
return function(vh, H, S, U)
  local n = H.n
  local M = {}
  local ROAD = "_UNNAMED::_0x0E2EAF351DD42328"     -- as in Traffic rules: m/s, -1 without a road
  local NEAR, FAR, LOST = 60, 85, 110             -- metres ahead while you drive; while you stand; a chosen car is let go
  local HOLD, KEEP, REST = 800, 3000, 25000       -- ms too fast; ms the highest value counts; ms between two alarms
  local LONG, PUSH = 360000, 14000                -- ms of patrol without anybody fast; ms somebody drives faster then
  local MIN, MAX = 4, 70                          -- m/s: a limit outside of it is none

  local car                                       -- {car, who, since, over, top, topAt, speed, limit}
  local held                                      -- {car, who, top, limit, at}
  local told, order = {}, {}                      -- cars that have rung, the oldest first
  local rang, quiet, line = -1e9, 0, false
  local fast                                      -- {car, who, till, was}: somebody we made drive faster
  local stat = {at = 0, cars = 0, limits = 0, over = 0, most = 0}
  local function log(text, ...) vh.log("police-duty: speed radar: " .. string.format(text, ...)) end
  local function say(text) vh.notify("Police duty: " .. text) end
  local function imperial() return vh.units() == "imperial" end
  local function shown(v) return math.floor(v * (imperial() and 2.23694 or 3.6) + 0.5) end
  local function unit() return imperial() and "mph" or "kph" end
  function M.words(x) return string.format("%d %s where %d is the limit", shown(x.top), unit(), shown(x.limit)) end      -- as Traffic stop says it to you
  function M.tell(x, text) return "You measured " .. M.words(x) .. ". " .. text end
  function M.far(x) return x.limit > 0 and x.top > x.limit * 1.35 end      -- by far: as Traffic rules counts it for you
  local function limitOf(c)
    local ok, v = pcall(n, ROAD, c, false)
    return ok and type(v) == "number" and v >= MIN and v <= MAX and v or nil
  end
  local function margin(limit) return limit * (1 + H.cfg.radar_over / 100) + 0.7 end      -- 0.7: what a reading may tremble
  local officer = H.isOfficer
  local function fits(c, me)                      -- the driver, or nil: this car is not measured
    local who = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", c, -1)
    if not who or who == 0 or who == me or not S.alive(who) then return nil end
    if vh.has("story_person") and vh.story_person(who) == true or officer(who) then return nil end
    if n("VEHICLE::IS_VEHICLE_SIREN_ON", c) == true then return nil end
    return who
  end
  local function look(mine, me, stands)           -- the one car that is meant
    local p, h = S.pos(mine), n("ENTITY::GET_ENTITY_HEADING", mine) or 0
    if stands then
      local cam = n("CAM::GET_GAMEPLAY_CAM_ROT", 2)
      if type(cam) == "table" and tonumber(cam.z) then h = cam.z end      -- radians, as every heading
    end
    local best, worth
    for _, c in ipairs(vh.nearby_vehicles(stands and FAR or NEAR, 24)) do
      if c ~= mine and S.there(c) then
        local q = S.pos(c)
        local along = (q.x - p.x) * -math.sin(h) + (q.y - p.y) * math.cos(h)
        local side = math.abs((q.x - p.x) * math.cos(h) + (q.y - p.y) * math.sin(h))
        local ok = along > 3 and math.abs(q.z - p.z) < 6 and (stands and side < along * 0.45 or not stands and side < 7)
        local v = stands and side / along or along
        if ok and (not worth or v < worth) then
          local who = fits(c, me)
          if who then best, worth = {car = c, who = who}, v end
        end
      end
    end
    return best
  end
  local function clearLine() if line then line = false vh.task_line("radar") end end
  local function unprompt() if M.ask then vh.note_close(M.ask) M.ask = nil end end
  function M.clear(why)
    unprompt()
    if held and why then log("the held value is cleared: %s", why) end
    held = nil
  end
  function M.held() return held end
  function M.take(c)                              -- the stop begins: what was measured of this car, and it is cleared
    local x = held and held.car == c and held or nil
    if held then M.clear(x and "the stop" or "another car is stopped") end
    if x then log("a stop with a measured value: %.1f m/s where %.1f is allowed", x.top, x.limit) end
    return x
  end
  local function hold(x)
    held = {car = x.car, who = x.who, top = x.top, limit = x.limit, at = vh.ticks()}
    unprompt()
    if U.why(2) then return end                   -- a traffic stop is not open to you yet
    M.ask = vh.prompt{text = "Stop the car you measured", entity = S.car(S.me()), radius = 6, on_use = function() M.stop() end}
  end
  function M.stop()
    local x = held
    if not x then return say("nothing is held on the radar") end
    U.flash({car = x.car, who = x.who, said = true})
  end
  function M.key()                                -- hold, or clear
    if not H.onDuty() then return say("the radar only works on duty") end
    if not H.cfg.radar then return say("the radar is switched off") end
    if held then M.clear("the key") return say("the held value is cleared") end
    if not car or not car.limit or not car.top then return say("nothing to hold: no car, or no limit is known there") end
    hold(car)
    say("held: " .. M.words(held))
  end

  local function slow()                           -- whoever we made faster drives as before
    local f = fast
    fast = nil
    if not f then return end
    if S.alive(f.who) and S.there(f.car) and S.car(f.who) == f.car then pcall(n, "TASK::SET_DRIVE_TASK_CRUISE_SPEED", f.who, f.was) end
    vh.release(f.who)
    vh.release(f.car)
  end
  M.slow = slow                                   -- before somebody else takes the car: what we hold already nobody can ask for
  function M.reset(why)
    M.clear(why) slow() clearLine()
    car, quiet = nil, 0
    if #order > 0 then told, order, rang = {}, {}, -1e9 end
  end
  local function push(now)                        -- nobody was fast for long: the car ahead is
    if not H.cfg.radar_rare or fast or not car or not car.limit or now - quiet < LONG or told[tostring(car.car)] then return end
    quiet = now + math.random(0, 120000)
    if (car.speed or 0) < 6 or math.random(100) > 60 then return end
    if not vh.adopt(car.car) then return end
    if not vh.adopt(car.who) then vh.release(car.car) return end
    fast = {car = car.car, who = car.who, till = now + PUSH, was = car.limit}
    pcall(n, "TASK::SET_DRIVE_TASK_CRUISE_SPEED", car.who, car.limit * (1.25 + math.random() * 0.35))
    log("nobody was fast for %d min: the car ahead gets faster", LONG // 60000)
  end
  local function count(x, now)                    -- what the first patrol in the game shall say
    if stat.at == 0 then stat.at = now end
    if x and not x.counted and x.speed > 3 then
      x.counted = true
      stat.cars = stat.cars + 1
      if x.limit then stat.limits = stat.limits + 1 end
    end
    if x and x.limit then stat.most = math.max(stat.most, x.speed / x.limit) end
    if now - stat.at < 60000 then return end
    if stat.cars > 0 then log("one minute: %d cars measured, %d with a limit, %d too fast, the fastest at %d %% of its limit", stat.cars, stat.limits, stat.over, math.floor(stat.most * 100 + 0.5)) end
    stat = {at = now, cars = 0, limits = 0, over = 0, most = 0}
  end
  local function works(me) return H.cfg.radar and H.onDuty() and me and S.alive(me) and vh.mission() ~= true and not H.call() and not U.case and not U.stop
    and not (H.scene and H.scene.on()) and not (H.city and H.city.on()) and not H.bringing() end
  function M.tick(now)                            -- every 300 ms
    local me = S.me()
    local mine = me and S.car(me)
    if held and (not S.there(held.car) or not me or S.far(S.pos(held.car), S.pos(me)) > 300) then M.clear("the car is gone") end
    if fast and (now > fast.till or not S.alive(fast.who) or not S.there(fast.car)) then slow() end
    if not works(me) then
      if not H.onDuty() or not me or not S.alive(me) or vh.mission() == true or not H.cfg.radar then return M.reset("off duty") end
      unprompt() slow() clearLine() car = nil
      return
    end
    if not mine or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", mine, -1) ~= me then unprompt() clearLine() car = nil return end
    local stands = (n("ENTITY::GET_ENTITY_SPEED", mine) or 0) < 1
    if car then                                   -- kept until it is clearly gone
      local d = S.there(car.car) and S.far(S.pos(car.car), S.pos(mine)) or 1e9
      if d > LOST or not fits(car.car, me) then car = nil else
        local again = look(mine, me, stands)
        if again and again.car == car.car then car.lost = nil else car.lost = car.lost or now end
        if car.lost and now - car.lost > 1500 then car = nil end
      end
    end
    car = car or look(mine, me, stands)
    if not car then count(nil, now) if not held then return clearLine() end end
    if car then
      local limit = limitOf(car.car)
      if limit ~= car.limit then car.top, car.limit = nil, limit end      -- another road: what was fast there is not fast here
      car.speed = n("ENTITY::GET_ENTITY_SPEED", car.car) or 0
      if not car.top or car.speed >= car.top or now - car.topAt > KEEP then car.top, car.topAt = car.speed, now end
      count(car, now)
      local over = car.limit and car.speed > margin(car.limit)
      car.over = over and (car.over or now) or nil
      local id = tostring(car.car)
      if over and now - car.over >= HOLD and not told[id] and now - rang > REST then
        told[id], rang, quiet = true, now, now
        order[#order + 1] = id
        if #order > 40 then told[table.remove(order, 1)] = nil end
        stat.over = stat.over + 1
        hold(car)
        log("too fast: %.1f m/s where %.1f is allowed, %.0f m away%s", car.top, car.limit, S.far(S.pos(car.car), S.pos(mine)), fast and fast.car == car.car and ", made faster by us" or "")
        vh.note{kind = "alarm", title = "Speed radar", text = "Too fast: " .. M.words(held), seconds = 6}
      end
      push(now)
    end
    if quiet == 0 then quiet = now end
    local x = held or car
    if held and not M.ask and not U.why(2) then hold({car = held.car, who = held.who, top = held.top, limit = held.limit}) end      -- you sit in your car again
    line = true
    vh.task_line("radar", {left = held and "Radar, held" or "Speed radar", mid = string.format("%d %s", shown(held and held.top or x.speed), unit()), right = x.limit and string.format("Limit %d", shown(x.limit)) or "No limit known",
      warn = held ~= nil or car ~= nil and car.over ~= nil})
  end
  vh.every(300, function() if not vh.paused() then M.tick(vh.ticks()) end end)
  return M
end
