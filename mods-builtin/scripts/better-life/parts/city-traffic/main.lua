-- City traffic: the other drivers get a character. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing.
--   flash to pass   your high beams flash at the driver ahead: most ignore it, some hurry or move over, some brake or get angry
--   in the way      creep along in front of somebody: they flash at you, pass you, or lose their temper
--   accidents       you hit a car: its driver stops and gets out. Settle it on the spot (with the Economy mod your insurance pays
--                   most of it) or drive off, and somebody may have noted your plate. Hit while you stand: they pay you
--   people          you hit somebody on foot: stop and help them (4 s next to them), or drive off. Then somebody may have noted
--                   your plate, and an officer who is near comes after you
--   talk            at an accident you may also report it to the insurance, argue or ask a witness (scene.lua). Somebody badly hurt gets an
--                   ambulance and a patrol car that really come, when City services has them
--   parking         a car left in the road gets a ticket (parking.lua); being towed is a switch that is off
--   jams            in the rush hour one part of town is worse than the rest for a reason, and the news say so
--   siren           with your siren on, the cars ahead move over
--   rush hour       more cars in the morning and the late afternoon, few at night
--   events          a broken-down car, road rage, a hitchhiker, a car thief
-- Natives: SET_VEHICLE_FULLBEAM, SET_DRIVE_TASK_CRUISE_SPEED, BRING_VEHICLE_TO_HALT, TASK_VEHICLE_CHASE, TASK_VEHICLE_DRIVE_TO_COORD,
-- HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, the game's own counters "ms since you hit a vehicle / a person" (confirmed in the game on
-- 2026-12-22), the density multipliers. There is no horn native in this build, so nobody honks. Only drivers
-- who are already there.
-- Events to other mods: "deed" (Street life keeps your reputation), "bill" and "points" (Economy, licence), "offence" (Police Supremacy),
-- "service_ask" (City services), "hospital_ask" (Hospital), "news", "income".

local ID = "city-traffic"
--                    ignore, hurry, move over, brake, angry (per cent)
local MANNERS = {{"Polite", {35, 25, 30, 8, 2}}, {"Vice City", {55, 12, 13, 13, 7}}, {"Rude", {50, 5, 5, 22, 18}}}
local ALL = {                                    -- id, name, what to do
  {"breakdown", "Broken-down cars", "Stand by the car for 5 s to help. Now and then it is a trap."},
  {"rage", "Road rage", "A driver gets out and comes at you."},
  {"hitch", "Hitchhikers", "You drive a car with a free seat: stop next to them, drive 400 m, stop. A few want more than a ride."},
  {"thief", "Car thieves", "Stop the car. An officer nearby takes the thief, and it pays more."},
}
local cfg = {every = 4, limit = 90, pay = 100, events = true}   -- the settings of both pages, filled below
local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z; return math.sqrt(dx * dx + dy * dy + dz * dz) end
local function there(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) end
local function alive(e) return there(e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function carOf(p) return n("PED::GET_VEHICLE_PED_IS_USING", p, false) or nil end
-- The game's IS_PED_ON_FOOT also says no of somebody who only means to get into a car (2026-12-22), so a no alone does not count.
local function onFoot(p) return n("PED::IS_PED_ON_FOOT", p) or not (carOf(p) or n("PED::IS_PED_SWIMMING", p) or n("PED::IS_PED_CLIMBING", p)) end
local function wanted(p) return n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) > 0 end
local function money(low, high) return math.random(low, high) end
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, ID)
local function runs(part) return vh.better ~= nil and vh.better.running(part) == true end
local function helpers() return vh.better == nil or runs("city-services") or runs("hospital") end      -- somebody who could send an ambulance
local function deedOf(points, what) if points and points ~= 0 then S.deed(what or "traffic", {points = points, seen = "witness"}) end end
local function income(what, sum) vh.emit("income", {from = ID, what = what, sum = sum, kind = "prize"}) end

local copModel = {}                              -- model key -> is it a police model
local function isCop(p)
  local key = vh.model_key(p)
  if key == nil then return false end
  if copModel[key] == nil then
    local name = string.lower(vh.model_name(key) or "")
    copModel[key] = not name:find("dispatch") and (name:find("police") ~= nil or name:find("copsc") ~= nil or name:find("mmcops") ~= nil)
  end
  return copModel[key]
end

local reputation = 50                            -- from Street life, when it is on
vh.on("reputation", function(_, v) reputation = type(v) == "table" and tonumber(v.value) or 50 end)
local function bonus() return 0.7 + reputation * 0.006 end
local first

-- ---------------------------------------------------------------------------------------------------- an event and its people
local ev, nextAt, menuOpen = nil, 0, false
local stats = vh.store.get("events", {})
stats.done, stats.earned, stats.missed = stats.done or 0, stats.earned or 0, stats.missed or 0
stats.kinds = type(stats.kinds) == "table" and stats.kinds or {}
local KINDS, STEP = {}, {}                       -- how an event starts (false: nobody suitable), and what it does each frame
local otherAt = -99999                           -- another mod's event is on: one at a time
vh.on("event_running", function(_, v) if type(v) == "table" and v.id ~= ID then otherAt = vh.ticks() end end)
local function schedule() nextAt = vh.ticks() + math.floor(cfg.every * 60000 * (0.7 + math.random() * 0.6)) end
local function hold(p)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
  n("PED::SET_PED_KEEP_TASK", p, true)
end
local function release(p)
  if not alive(p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  n("PED::SET_PED_KEEP_TASK", p, false)
  local car = carOf(p)
  if car then                                    -- somebody at the wheel drives on, at a normal speed
    if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p then n("TASK::TASK_VEHICLE_DRIVE_WANDER", p, car, 18.0, 786603, false) end
    return
  end
  n("TASK::CLEAR_PED_TASKS", p, false, false)
  n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
end
local function flee(p, from)                     -- runs off, and is let go a while later
  for i, q in ipairs(ev.people) do if q == p then table.remove(ev.people, i); break end end
  n("TASK::TASK_FLEE_PED", p, from, 0, 0)
  vh.after(15000, function() release(p) end)
end
local function mark(e, colour)
  local id = e and vh.marker_add_for(e, colour == "red" and "objective" or "friendly")
  if not id then return end
  ev.marks[#ev.marks + 1] = id
  if vh.has("marker_colour") then vh.marker_colour(id, colour) end
end
local function markSpot(at, colour)
  local id = vh.marker_add(at, "objective")
  if not id then return end
  ev.marks[#ev.marks + 1] = id
  if vh.has("marker_colour") then vh.marker_colour(id, colour) end
  return id
end
-- An event ends: its people go their way, its markers go. deed: what the street thinks of it (points of reputation).
local function finish(text, reward, deed)
  if not ev then return end
  for _, m in ipairs(ev.marks) do vh.marker_remove(m) end
  for _, p in ipairs(ev.people) do release(p) end
  local kind = ev.kind
  ev = nil
  schedule()
  deedOf(deed, "event_" .. kind)
  if deed and deed > 0 then
    stats.done, stats.kinds[kind] = stats.done + 1, (stats.kinds[kind] or 0) + 1
    vh.emit("world_event_done", {kind = kind})
  elseif text then stats.missed = stats.missed + 1 end
  if reward and reward > 0 then
    reward = math.max(1, math.min(5000, S.wage(math.floor(reward * cfg.pay / 100 * bonus()))))
    local ok, why = vh.cash_add(reward)
    if ok then stats.earned = stats.earned + reward; income("help on the road", reward) end
    text = text .. (ok and string.format(" - $%d", reward) or (" (not paid: " .. tostring(why) .. ")"))
  end
  if text then vh.notify(text) end
  vh.store.set("events", stats)
end
local function candidates(from, to)              -- people on foot who are not busy with you, nearest first
  local out, p = {}, me()
  local here = pos(p)
  for _, q in ipairs(vh.nearby_people(to or 60, 24)) do
    if n("PED::IS_PED_HUMAN", q) and onFoot(q) and not isCop(q) and not n("PED::IS_PED_IN_COMBAT", q, p) and dist(pos(q), here) >= (from or 0) then out[#out + 1] = q end
  end
  return out
end
local function aimedAt(p) return n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), p) end
local function near(at, here, metres, ms, now)   -- you have stood there long enough
  if dist(at, here) > metres then ev.nearSince = nil; return false end
  ev.nearSince = ev.nearSince or now
  return now - ev.nearSince >= ms
end
-- An officer nearby takes a caught thief: he is arrested, not let go, and it pays more. Then the patrol car of City services fetches
-- him, or the officer leads him off (arrest.lua).
local arrest = load(vh.read_file("arrest.lua"), "=arrest-city")()(vh, {n = function(...) return n(...) end, log = function(text) vh.log("city-traffic: " .. text) end, from = ID})
local function handOver(thief)
  local p = pos(thief)
  for _, c in ipairs(vh.nearby_people(70, 24)) do
    if isCop(c) and alive(c) and onFoot(c) and not arrest.has(c) and dist(pos(c), p) < 70 then
      for i, q in ipairs(ev.people) do if q == thief then table.remove(ev.people, i); break end end
      n("TASK::TASK_HANDS_UP", thief, 15000, c, -1, 0)
      n("TASK::TASK_ARREST_PED", c, thief)
      if not arrest.take(thief, {cops = {c}, back = release}) then vh.after(25000, function() release(thief); release(c) end) end
      return true
    end
  end
  flee(thief, me(), 150)
  return false
end
local function mission() return vh.has("mission") and vh.mission() == true end    -- the game's story needs its road
-- Nothing happens by chance in the two prisons (a street fight began in the yard of Hamlet, 2026-12-22): middle and metres.
local PRISONS = {{-2830, -2880, 230}, {-5070, 1710, 230}}
local function inPrison(p)
  local at = pos(p)
  for _, z in ipairs(PRISONS) do if (at.x - z[1]) ^ 2 + (at.y - z[2]) ^ 2 < z[3] ^ 2 then return true end end
  return false
end
local function startEvent(forced, only)
  local p = me()
  if ev or not p or n("ENTITY::IS_ENTITY_DEAD", p) then return false end
  if not forced and (wanted(p) or vh.ticks() - otherAt < 8000 or mission() or inPrison(p)) then return false end
  local order = {}
  for _, k in ipairs(ALL) do if only == k[1] or (not only and cfg["ev_" .. k[1]]) then order[#order + 1] = k[1] end end
  for i = #order, 2, -1 do local j = math.random(i); order[i], order[j] = order[j], order[i] end
  if first then first(order) end
  for _, k in ipairs(order) do
    ev = {kind = k, people = {}, marks = {}, limit = cfg.limit}
    if KINDS[k](p) then
      ev.started = vh.ticks()
      vh.log("event: " .. k)
      return true
    end
    ev = nil
  end
  return false
end
local nextTell = 0
local function eventFrame(now)
  if not ev then
    if nextAt == 0 then schedule() end
    if now >= nextAt and not menuOpen and cfg.events then
      if not startEvent(false) then nextAt = now + 20000 end   -- nobody suitable around: again in 20 s
    end
    return
  end
  if now >= nextTell then nextTell = now + 3000; vh.emit("event_running", {id = ID}) end
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then return finish("The event is over") end
  local left = ev.limit * 1000 - (now - ev.started)
  if left < 0 then return finish(ev.late or "Too late, the event is over", nil, ev.lateDeed) end
  vh.task_line("event", {left = ev.line, right = math.ceil(left / 1000) .. " s", warn = left < 15000})
  return STEP[ev.kind](p, pos(p), now)
end
vh.on("menu_opened", function() menuOpen = true end)
vh.on("menu_closed", function() menuOpen = false end)
vh.on("wanted_changed", function(_, v)
  if ev and type(v) == "table" and v.level > 0 and not ev.fights then finish("The police came, the event is over") end
end)

-- ---------------------------------------------------------------------------------------------------- drivers
local count = vh.store.get("drivers", {0, 0, 0, 0, 0})   -- how drivers took a flash, in the order of MANNERS
local moods = vh.store.get("moods", {blocked = 0, crashes = 0, paid = 0, ran = 0})
local flashing, nextFlash = false, 0
local seen = {}                                  -- list of {driver, times, at}
local busy = nil                                 -- the driver who does something now: {ped, car, what, till, step, speed}
local crash = nil                                -- an accident not settled yet: {ped, car, cost, mine, at, step}
local function turn(a, b) return math.abs((a - b + 540) % 360 - 180) end
local function driverOf(v)
  local d = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
  return alive(d) and not n("PED::IS_PED_A_PLAYER", d) and n("PED::IS_PED_HUMAN", d) and d or nil
end
-- The nearest car going your way, in front (way 1) or behind (way -1): car, driver, metres.
local function lane(car, way, reach)
  local p, h = pos(car), math.deg(n("ENTITY::GET_ENTITY_HEADING", car))      -- the game says it in radians
  local fx, fy = -math.sin(math.rad(h)) * way, math.cos(math.rad(h)) * way
  local best, who, near
  for _, v in ipairs(vh.nearby_vehicles(reach + 5, 24)) do
    if v ~= car then
      local q = pos(v)
      local dx, dy = q.x - p.x, q.y - p.y
      local along, side = dx * fx + dy * fy, math.abs(dx * fy - dy * fx)
      if along > 3 and along < reach and side < 2.5 + along * 0.06 and math.abs(q.z - p.z) < 6 and
         turn(math.deg(n("ENTITY::GET_ENTITY_HEADING", v)), h) < 40 and (not near or along < near) then
        local d = driverOf(v)
        if d and not isCop(d) then best, who, near = v, d, along end
      end
    end
  end
  return best, who, near
end
local function times(driver)
  local now = vh.ticks()
  for i = #seen, 1, -1 do if now - seen[i].at > 60000 then table.remove(seen, i) end end
  for _, s in ipairs(seen) do
    if s.driver == driver then s.times = s.times + 1; s.at = now; return s.times end
  end
  seen[#seen + 1] = {driver = driver, times = 1, at = now}
  return 1
end
local function driveOn(ped, car, speed)          -- back to normal: at the wheel, or back to it
  if not alive(ped) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", ped, false)
  if not there(car) then return end
  if carOf(ped) == car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", ped, car, math.max(12.0, math.min(speed, 25.0)), 786603, false)
  else n("TASK::TASK_ENTER_VEHICLE", ped, car, 15000, -1, 1.5, 0) end
end
local function letGo()
  local b = busy
  busy = nil
  if not b or not alive(b.ped) then return end
  if b.what == "angry" then n("TASK::CLEAR_PED_TASKS", b.ped, false, false) end
  driveOn(b.ped, b.car, b.speed)
end
local function aside(car, driver, speed, metres, right)   -- that many metres on, a lane's half to the right (or left) of its way
  local h = n("ENTITY::GET_ENTITY_HEADING", car)
  local p = pos(car)
  local goal = {x = p.x - math.sin(h) * metres + math.cos(h) * right, y = p.y + math.cos(h) * metres + math.sin(h) * right, z = p.z}
  n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", driver, car, goal, speed, 0, 0, 786603, 6.0, 0.0)
end
local function act(car, driver, what)            -- a driver does something about you
  if busy then letGo() end
  local speed, now = n("ENTITY::GET_ENTITY_SPEED", car), vh.ticks()
  busy = {ped = driver, car = car, speed = speed, step = 0, what = what}
  if what == "hurry" then
    busy.till = now + 9000
    n("TASK::SET_DRIVE_TASK_MAX_CRUISE_SPEED", driver, speed + 12.0)
    n("TASK::SET_DRIVE_TASK_CRUISE_SPEED", driver, speed + 9.0)
  elseif what == "over" then                     -- to the right edge and slower: you can pass
    busy.till = now + 7000
    aside(car, driver, math.max(6.0, speed * 0.6), 45, 3.2)
  elseif what == "pass" then                     -- out to the left and past you
    busy.till = now + 8000
    aside(car, driver, math.max(16.0, speed + 11.0), 70, -3.6)
  elseif what == "brake" then
    busy.till = now + 2600
    n("VEHICLE::BRING_VEHICLE_TO_HALT", car, 6.0, 1, false, false)
  else
    busy.till = now + 45000
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", driver, true)
    busy.chase = speed > 9
    if busy.chase then n("TASK::TASK_VEHICLE_CHASE", driver, me(), 0); vh.notify("That driver took it personally")
    else n("VEHICLE::BRING_VEHICLE_TO_HALT", car, 3.0, 3, false, false); vh.notify("That driver is getting out") end
  end
end
local function react(car, driver)
  local often = times(driver)
  local odds = {table.unpack(MANNERS[cfg.manners][2])}
  odds[5] = odds[5] + (often - 1) * (4 + cfg.manners * 4)     -- the same driver again: patience runs out
  odds[4] = odds[4] + (often - 1) * 4
  if not cfg.rage then odds[5] = 0 end
  local sum = 0
  for _, o in ipairs(odds) do sum = sum + o end
  local roll, what = math.random() * sum, 1
  for i, o in ipairs(odds) do roll = roll - o; if roll <= 0 then what = i; break end end
  count[what] = (count[what] or 0) + 1
  vh.store.set("drivers", count)
  vh.emit("flash_answer", {})
  if what > 1 then act(car, driver, ({"", "hurry", "over", "brake", "angry"})[what]) end   -- 1: does not care
end
local function beams(car, times_)                -- inside vh.after
  for i = 1, times_ * 2 do
    if not there(car) then return end
    n("VEHICLE::SET_VEHICLE_FULLBEAM", car, i % 2 == 1)
    vh.wait(150)
  end
end
local function atWheel()                         -- your car, when you drive it
  local ped = me()
  local car = ped and carOf(ped)
  if car and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == ped then return car, ped end
end
local function flash()
  local now = vh.ticks()
  if flashing or now < nextFlash then return end
  local car = atWheel()
  if not car then return end
  flashing, nextFlash = true, now + 1200
  vh.after(0, function()
    local target, driver = lane(car, 1, cfg.reach)
    beams(car, cfg.flashes)
    flashing = false
    if target and alive(driver) then vh.wait(math.random(350, 900)); if alive(driver) and not crash then react(target, driver) end end
  end)
end

-- in somebody's way: 2 to 9 m/s with the same car close behind
local block = nil                                -- {ped, car, since, asked}
local function blocking(car, now)
  local speed = n("ENTITY::GET_ENTITY_SPEED", car)
  if not cfg.blocked or busy or crash or ev or speed < 2 or speed > 9 then block = nil; return end
  local v, d = lane(car, -1, 16)
  if not v then block = nil; return end
  if not block or block.car ~= v then block = {ped = d, car = v, since = now}; return end
  local t = now - block.since
  if t > 7000 and not block.asked then
    block.asked = true
    moods.blocked = moods.blocked + 1
    vh.store.set("moods", moods)
    vh.after(0, function() beams(v, 3) end)
    if moods.blocked <= 3 then vh.notify("The driver behind you flashes: you are in the way") end
  elseif t > 14000 then
    block = nil
    local hot = MANNERS[cfg.manners][2][5] * 2
    act(v, d, cfg.rage and math.random(100) <= hot and "angry" or "pass")
  end
end

-- your siren: the cars ahead move over
local nextSiren, moved = 0, {}
local function siren(car, now)
  if not cfg.siren or now < nextSiren or not n("VEHICLE::IS_VEHICLE_SIREN_ON", car) then return end
  nextSiren = now + 1200
  local v, d = lane(car, 1, 60)
  if not v then return end
  local key = tostring(v)
  if (moved[key] or 0) > now then return end
  moved[key] = now + 9000
  aside(v, d, math.max(6.0, n("ENTITY::GET_ENTITY_SPEED", v) * 0.6), 45, 3.4)
  vh.after(8000, function() moved[key] = nil; driveOn(d, v, 15) end)
end

-- accidents
local insured, insuredAt = false, -99999
vh.on("economy", function(_, v)
  insured = type(v) == "table" and type(v.papers) == "table" and v.papers.insured == true
  insuredAt = vh.ticks()
end)
local function hasEconomy() return vh.ticks() - insuredAt < 10000 end
local before, nextCrash = 0, 0                   -- your speed a moment ago
local HIT_CAR, HIT_PERSON = "PLAYER::_0x344BA8917949F47F", "PLAYER::_0xA165B007F6008060"
local function msSince(counter)                  -- nil: the game gives no answer
  local ok, v = pcall(n, counter, n("PLAYER::GET_PLAYER_INDEX"))
  return ok and type(v) == "number" and v >= 0 and v or nil
end
local scene, parking                             -- scene.lua, parking.lua
local function endCrash(text, deed, what)
  local c = crash
  crash = nil
  nextCrash = vh.ticks() + 20000
  driveOn(c.ped, c.car, 15)
  if c.mark then vh.marker_remove(c.mark) end
  if c.panel then vh.note_close(c.panel) end
  deedOf(deed, what or "accident")
  vh.store.set("moods", moods)
  if text then vh.notify(text) end
end
local function hits(car, ped, now)
  local speed, was = n("ENTITY::GET_ENTITY_SPEED", car), before
  before = speed
  if not cfg.crashes or crash or ev or now < nextCrash or wanted(ped) or n("VEHICLE::IS_VEHICLE_SIREN_ON", car) or mission() then return end
  -- The game says when you hit a car; four looks a second at who touches whom missed most of them (one of four in the test drive).
  local ago = msSince(HIT_CAR)
  local fresh = ago ~= nil and ago < 450
  if ago and not fresh and was >= 1.5 then return end      -- on the move and nothing was hit: no need to look around
  for _, v in ipairs(vh.nearby_vehicles(10, 8)) do
    if v ~= car and (fresh or n("ENTITY::IS_ENTITY_TOUCHING_ENTITY", car, v)) and
       (n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", v, car, true, false) or n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", car, v, true, false)) then
      n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", v)
      n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", car)
      local d = driverOf(v)
      local force = math.max(was, math.abs(was - speed), was < 1.5 and n("ENTITY::GET_ENTITY_SPEED", v) or 0)
      if d and not isCop(d) and force > 2.5 then
        if busy then letGo() end
        crash = {ped = d, car = v, mine = was >= 1.5, at = now, step = 0, nextStep = 0, cost = math.floor(math.min(900, 40 + force * 22) / 10) * 10,
          injured = cfg.rescue and helpers() and force > 13 and math.random(100) <= 60 or nil}
        moods.crashes = moods.crashes + 1
        n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", d, true)
        n("VEHICLE::BRING_VEHICLE_TO_HALT", v, 4.0, 3, false, false)
        crash.mark = vh.marker_add_for(v, "friendly")
        vh.notify(crash.mine and string.format("You hit a car: $%d damage. Settle it with the driver, or drive off", crash.cost)
          or string.format("You were hit: $%d for you. Get out and talk to the driver", crash.cost))
      end
      return
    end
  end
end
-- Money changes hands and it is over. BY: the insurance of the other one pays, into the account.
local function settle(c, by)
  if not c.mine then
    local ok = by and vh.bank_add(c.cost) or vh.cash_add(c.cost)
    if ok then moods.paid = moods.paid + 1; income("damages", c.cost) end
    return endCrash(ok and (by and "Reported: their insurance pays $" .. c.cost .. " into your account" or "The driver pays you $" .. c.cost) or "The driver has no money on them", 1)
  end
  local covered = hasEconomy() and insured
  local sum = covered and math.min(50, c.cost) or c.cost
  if vh.cash_take(sum) then
    vh.emit("expense", {from = ID, what = "damage to a car", sum = sum, kind = "car"})
    moods.paid = moods.paid + 1
    return endCrash(covered and string.format("Settled: your insurance pays, $%d are yours to pay", sum) or string.format("Settled: $%d for the driver", sum), 2)
  end
  if hasEconomy() then
    vh.emit("bill", {from = "Another driver", what = "damage to a car", amount = sum, kind = "damage"})
    return endCrash("You have no cash: the driver sends you a bill over $" .. sum, 1)
  end
  local driver, theirs = c.ped, c.car
  endCrash("You can't pay, and the driver does not like it", -1)
  if cfg.rage then act(theirs, driver, "angry") end
end
local function crashTick(ped, now)
  local c = crash
  if not alive(c.ped) or not there(c.car) then return endCrash("Nobody left to settle this with", -4) end
  local d = dist(pos(ped), pos(c.car))
  if d > 90 then
    if not c.mine then return endCrash("You let the driver go") end
    moods.ran = moods.ran + 1
    local officer = false
    for _, q in ipairs(vh.nearby_people(100, 24)) do if isCop(q) then officer = true end end
    if officer or math.random(100) <= 50 then
      vh.emit("points", {points = 2})
      if hasEconomy() then vh.emit("bill", {from = "Police", what = "hit and run", amount = c.cost + 250, kind = "fine"})
      else vh.cash_take(math.max(1, math.min(c.cost + 250, vh.cash() or 0))) end
      return endCrash("Hit and run: somebody noted your plate. $" .. (c.cost + 250), -6)
    end
    return endCrash("You drove off. Nobody saw your plate", -4)
  end
  if c.scene or c.panel then return end            -- something is under way: nobody grows impatient
  if not c.told and now - c.at > 20000 and #vh.nearby_vehicles(60, 8) > 3 then      -- it holds up the traffic
    c.told = true
    S.news("Traffic is held up after an accident", {kind = "traffic"})
  end
  if now - c.at > 90000 then return endCrash(c.mine and "The driver gave up waiting and drives on" or "The driver is gone") end
  if carOf(c.ped) then
    if now < c.nextStep then return end
    c.nextStep, c.step = now + 700, c.step + 1
    if c.step > 14 then return endCrash("The driver just drives on") end
    n("VEHICLE::BRING_VEHICLE_TO_HALT", c.car, 3.0, 2, false, false)
    n("TASK::TASK_LEAVE_VEHICLE", c.ped, c.car, 0, nil, 0, 0)
    return
  end
  if not c.out then c.out = true; n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", c.ped, ped, -1, 0.0, 0.0, 0.0) end
  if not onFoot(ped) or dist(pos(ped), pos(c.ped)) > 3 then c.since = nil; return end
  if c.injured and not c.left and not c.helped then c.since = nil; return scene.hurt(c) end
  if not c.asked then
    c.asked = true
    if scene.talk(c) then return end
  end
  c.since = c.since or now
  if now - c.since < 2000 then return end
  settle(c)
end

-- somebody on foot under your car
local victim, nextVictim = nil, 0                -- {ped, cost, at, since, dead, mark}
local walkers, nextWalkers = {}, 0               -- who was near a moment ago: the scan leaves the dead out, and the hit may have killed them
local function endVictim(text, deed, what)
  local v = victim
  victim, nextVictim = nil, vh.ticks() + 15000
  if v.mark then vh.marker_remove(v.mark) end
  release(v.ped)
  vh.store.set("moods", moods)
  deedOf(deed, what or "person_hit")
  if text then vh.notify(text) end
end
local function hitPerson(car, ped, now)
  if not cfg.victims or victim or ev or now < nextVictim or wanted(ped) or mission() then return end
  local speed = n("ENTITY::GET_ENTITY_SPEED", car)
  local ago = msSince(HIT_PERSON)
  if not ago or ago >= 450 then
    if now >= nextWalkers and speed > 3 then nextWalkers, walkers = now + 750, vh.nearby_people(20 + speed, 24) end
    return
  end
  local list = vh.nearby_people(20, 16)
  for _, q in ipairs(walkers) do list[#list + 1] = q end
  for _, q in ipairs(list) do
    if there(q) and onFoot(q) and not isCop(q) and n("PED::IS_PED_HUMAN", q) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", q) and
       n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", q, car, true, false) then
      n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", q)
      local dead = not alive(q)
      victim = {ped = q, at = now, dead = dead, nextStep = 0, cost = math.floor(math.max(150, math.min(900, 100 + math.max(before, speed) * 30)) / 10) * 10}
      moods.hit = (moods.hit or 0) + 1
      if not dead then hold(q) end
      victim.mark = vh.marker_add_for(q, "objective")
      if victim.mark and vh.has("marker_colour") then vh.marker_colour(victim.mark, "red") end
      vh.log("city traffic: hit a person, " .. (dead and "dead" or "alive"))
      return vh.notify(dead and "You hit somebody, they are dead. Get out and call it in, or drive off" or "You hit somebody. Get out and help them, or drive off")
    end
  end
end
local function leftVictim(ped)                    -- hit and run
  local seen
  for _, q in ipairs(vh.nearby_people(100, 24)) do if isCop(q) and alive(q) and n("ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY", q, ped, true, false) then seen = true; break end end
  local cost = victim.cost + 750
  moods.ran = moods.ran + 1
  if seen then
    endVictim("An officer saw it: hit and run", -10)
    return n("PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL", ped, 1)
  end
  if math.random(100) > 50 then return endVictim("You drove off. Nobody saw your plate", -8) end
  vh.emit("points", {points = 6})
  if hasEconomy() then vh.emit("bill", {from = "Police", what = "hit and run, a person hurt", amount = cost, kind = "fine"})
  else vh.cash_take(math.max(1, math.min(cost, vh.cash() or 0))) end
  endVictim("Hit and run: somebody noted your plate. $" .. cost, -10)
end
local function victimTick(ped, now)
  local v = victim
  if not there(v.ped) then return endVictim() end
  if wanted(ped) then scene.stop(); return endVictim() end      -- now it is the police's
  if v.scene then return end                      -- the ambulance is on its way: scene.lua watches
  if not v.dead and n("ENTITY::IS_ENTITY_DEAD", v.ped) then v.dead = true end
  local d = dist(pos(ped), pos(v.ped))
  if d > 90 or now - v.at > 90000 then return leftVictim(ped) end
  if not v.dead and now >= v.nextStep and onFoot(v.ped) and not n("PED::IS_PED_RAGDOLL", v.ped) then
    v.nextStep = now + 4000
    n("TASK::TASK_STAND_STILL", v.ped, 5000)      -- they wait for what you do
  end
  if d > 3 or carOf(ped) then v.since = nil; return end
  v.since = v.since or now
  if cfg.rescue and helpers() and not v.dead and not v.helped then      -- asked at once: when nobody comes, the four seconds are over as ever
    v.scene = true
    return scene.rescue(v.ped, function(how)
      if victim ~= v then return end
      v.scene, v.helped = nil, how
      if how == "left" then return leftVictim(me() or ped) end
      if how ~= "passer-by" then v.since = vh.ticks() - 5000 end
    end, "You stay with them until somebody comes")
  end
  if now - v.since < 4000 then return end
  moods.helped = (moods.helped or 0) + 1
  local covered = hasEconomy() and insured
  local sum = covered and math.min(50, v.cost) or v.cost
  if hasEconomy() then vh.emit("bill", {from = "Hospital", what = "treatment for somebody you hit", amount = sum, kind = "damage"})
  else vh.cash_take(math.max(1, math.min(sum, vh.cash() or 0))) end
  vh.emit("made_good", {})                        -- Police Supremacy: nobody calls them any more
  if v.dead then vh.emit("points", {points = 6}); return endVictim("You called it in and waited. $" .. sum .. ", and six points on your licence", -4) end
  endVictim(string.format(v.helped and v.helped ~= "passer-by" and "They are in good hands: $%d for the treatment%s" or "You helped them up: $%d for the doctor%s", sum, covered and ", your insurance pays the rest" or ""), 1, "rescue")
end

-- rush hour: how full the streets are by the hour
local function rush(hour)
  if hour >= 7 and hour < 10 or hour >= 16 and hour < 19 then return 1.6 end
  if hour < 5 then return 0.35 elseif hour < 7 or hour >= 22 then return 0.7 end
  return 1.0
end
-- In each rush hour the part of town you are in then is worse than the rest, and there is a reason for it.
local REASONS = {"road works", "an accident", "a broken-down lorry", "a burst water pipe"}
local jam, jamDone = nil, vh.store.get("jam", "")   -- {area, reason, key}
local function jamLook(hour)
  local key = S.day() .. (hour < 12 and "a" or "b")
  if rush(hour) <= 1 or not cfg.jams then jam = nil return end
  if jam and jam.key == key then return end
  jam = nil
  if jamDone == key or mission() then return end
  jamDone = key
  vh.store.set("jam", key)
  jam = {area = S.area(), reason = REASONS[math.random(#REASONS)], key = key}
  S.news("Slow traffic in " .. jam.area .. ": " .. jam.reason, {kind = "traffic", area = jam.area})
end

-- ---------------------------------------------------------------------------------------------------- the events
KINDS.breakdown = function(p)
  for _, v in ipairs(vh.nearby_vehicles(60, 16)) do
    local driver = driverOf(v)
    if driver and not isCop(driver) and dist(pos(v), pos(p)) > 15 then
      ev.car, ev.people, ev.line = v, {driver}, "A car broke down: stand by it for 5 s to help"
      ev.trap = math.random(100) <= cfg.traps
      n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", v, 0.25)   -- 0 to 1 in this game: 1.0 minus the engine's damage
      n("VEHICLE::SET_VEHICLE_ENGINE_ON", v, false, true, true)
      hold(driver)
      n("TASK::TASK_LEAVE_VEHICLE", driver, v, 0, nil, 0, 0)
      mark(v, "green")
      return true
    end
  end
  return false
end
STEP.breakdown = function(p, here, now)
  if not there(ev.car) then return finish("The car is gone") end
  local d = ev.people[1]
  if ev.trap and not ev.sprung and alive(d) and onFoot(p) and dist(pos(d), here) < 8 then
    ev.sprung, ev.fights, ev.line = true, true, "It was a trap: the driver wants your money"
    vh.note{kind = "alarm", text = ev.line}
    n("TASK::TASK_COMBAT_PED", d, p, 0, 2, 0, 0)
  end
  if ev.sprung then
    if not alive(d) or n("PED::IS_PED_RAGDOLL", d) then return finish("The robber is down", 100, 1) end
    if dist(pos(d), here) > 80 then return finish("You got away from the trap") end
    return
  end
  if onFoot(p) and near(pos(ev.car), here, 4, 5000, now) then
    n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", ev.car, 1.0)
    n("VEHICLE::SET_VEHICLE_ENGINE_ON", ev.car, true, true, false)
    ev.people = {}
    driveOn(d, ev.car, 15)
    finish("You got the car running again", money(100, 250), 4)
  end
end
-- The driver is stopped first, told to get out until they stand on the street, and only then comes at you.
KINDS.rage = function(p)
  local best, who, bestD
  for _, v in ipairs(vh.nearby_vehicles(40, 16)) do
    local driver = driverOf(v)
    local d = driver and not isCop(driver) and dist(pos(v), pos(p)) or 0
    if d > 6 and (not bestD or d < bestD) then best, who, bestD = v, driver, d end
  end
  if not best then return false end
  ev.car, ev.people, ev.line, ev.fights, ev.tries, ev.nextStep = best, {who}, "Road rage: a driver gets out and comes at you", true, 0, 0
  hold(who)
  mark(who, "red")
  return true
end
STEP.rage = function(p, here, now)
  local d = ev.people[1]
  if not alive(d) or n("PED::IS_PED_RAGDOLL", d) then return finish("The angry driver had enough") end
  if dist(pos(d), here) > 120 then return finish("The angry driver is gone") end
  if now < ev.nextStep then return end
  ev.nextStep = now + 700
  if not onFoot(d) then
    ev.tries = ev.tries + 1
    if ev.tries > 14 then return finish("The driver calmed down and drives on") end
    if there(ev.car) then n("VEHICLE::BRING_VEHICLE_TO_HALT", ev.car, 3.0, 2, false, false) end
    if ev.tries > 1 and ev.tries % 3 == 2 then
      n("TASK::CLEAR_PED_TASKS", d, false, false)
      n("TASK::TASK_LEAVE_ANY_VEHICLE", d, 0, 0)
    end
  elseif aimedAt(d) and dist(pos(d), here) < 30 then
    n("TASK::CLEAR_PED_TASKS", d, true, false)
    ev.people = {}
    driveOn(d, ev.car, 15)
    finish("The driver thinks better of it", nil, -1)
  elseif not n("PED::IS_PED_IN_COMBAT", d, p) then n("TASK::TASK_COMBAT_PED", d, p, 0, 2, 0, 0) end
end
KINDS.hitch = function(p)
  local car = atWheel()
  if not car or not n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, 0) then return false end
  local list = candidates(20)
  local h = list[#list]
  if not h then return false end
  ev.people, ev.car, ev.line = {h}, car, "A hitchhiker needs a ride: stop next to them"
  ev.robber = math.random(100) <= cfg.traps
  hold(h)
  n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", h, p, -1, 0.0, 0.0, 0.0)
  mark(h, "green")
  return true
end
STEP.hitch = function(p, here, now)
  local h = ev.people[1]
  if not alive(h) then return finish("The hitchhiker is gone", nil, -3) end
  local car = carOf(p)
  if not ev.inside then
    if car and dist(pos(h), here) < 8 and n("VEHICLE::IS_VEHICLE_STOPPED", car) and (ev.asked or 0) < now then
      ev.asked, ev.car = now + 11000, car
      n("TASK::TASK_ENTER_VEHICLE", h, car, 10000, 0, 1.0, 1)
    end
    if ev.asked and n("PED::IS_PED_SITTING_IN_VEHICLE", h, ev.car) then
      ev.inside, ev.from, ev.started = true, here, now         -- the full time again for the ride
      ev.line = "Drive the hitchhiker at least 400 m, then stop"
    end
    return
  end
  if not car or car ~= ev.car then return finish("You left the hitchhiker behind", nil, -1) end
  local far = dist(here, ev.from)
  if ev.robber and far >= 200 and not ev.asks then
    ev.asks, ev.line = now, "The hitchhiker wants your money: stop and throw them out, or lose $150"
    vh.note{kind = "alarm", text = ev.line}
  end
  if ev.asks then
    if n("VEHICLE::IS_VEHICLE_STOPPED", car) then
      n("TASK::TASK_LEAVE_VEHICLE", h, car, 0, nil, 0, 0)
      return finish("You threw the robber out", nil, 1)
    elseif now - ev.asks > 12000 then
      local got = vh.cash_take(math.max(1, math.min(150, vh.cash() or 0)))
      n("TASK::TASK_LEAVE_VEHICLE", h, car, 0, nil, 0, 0)
      return finish(got and "The hitchhiker takes your cash and jumps out" or "The hitchhiker finds nothing and jumps out")
    end
  elseif far >= 400 and n("VEHICLE::IS_VEHICLE_STOPPED", car) then
    n("TASK::TASK_LEAVE_VEHICLE", h, car, 0, nil, 0, 0)
    finish("The hitchhiker thanks you", math.min(400, 60 + math.floor(far / 10)), 3)
  end
end
KINDS.thief = function(p)
  for _, v in ipairs(vh.nearby_vehicles(50, 16)) do
    local driver = driverOf(v)
    if driver and not isCop(driver) and dist(pos(v), pos(p)) > 15 then
      ev.car, ev.people, ev.fights, ev.line = v, {driver}, true, "A car thief races off: stop the car"
      hold(driver)
      n("TASK::TASK_VEHICLE_DRIVE_WANDER", driver, v, 30.0, 1074528293, false)
      mark(v, "red")
      return true
    end
  end
  return false
end
STEP.thief = function(_, here)
  local t = ev.people[1]
  if not there(ev.car) then return finish("The stolen car is gone") end
  if not alive(t) then return finish("The car thief is down", 150, 1) end
  if dist(pos(ev.car), here) > 250 then return finish("The car thief got away") end
  local engine = n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", ev.car) or 1.0    -- the game reports 0 to 1, and is set on the same scale
  if (engine > 1.5 and engine / 1000 or engine) < 0.3 or carOf(t) ~= ev.car then
    local given = handOver(t)
    finish(given and "You stopped the car thief, the police take over" or "You stopped the car thief", money(200, 400) + (given and 150 or 0), given and 6 or 4)
  end
end

-- ---------------------------------------------------------------------------------------------------- each frame
local nextTick, hour, nextHour = 0, 12, 0
vh.on_frame(function()
  local now = vh.ticks()
  eventFrame(now)
  if cfg.rush then
    if now >= nextHour then
      nextHour = now + 5000
      hour = n("CLOCK::GET_CLOCK_HOURS")
      jamLook(hour)
      if jam then jam.here = S.area() == jam.area end
    end
    local f = rush(hour) * (jam and jam.here and 1.3 or 1)
    if f ~= 1.0 then
      n("VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", f)
      n("VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", f)
    end
  end
  if now < nextTick then return end
  nextTick = now + (busy and 400 or 250)
  local car, ped = atWheel()
  if car then hitPerson(car, ped, now); hits(car, ped, now); blocking(car, now); siren(car, now) else ped, before, block = me(), 0, nil end
  if not ped then return end
  if victim then victimTick(ped, now) end
  if crash then return crashTick(ped, now) end
  if not busy then return end
  if not alive(busy.ped) or now > busy.till or n("ENTITY::IS_ENTITY_DEAD", ped) then return letGo() end
  local d = dist(pos(ped), pos(busy.ped))
  if d > 140 then return letGo() end
  if busy.what ~= "angry" then return end
  -- the angry one: chases while you drive, gets out when both of you stand
  local inCar = carOf(busy.ped)
  if inCar and (not busy.chase or (d < 14 and n("ENTITY::GET_ENTITY_SPEED", ped) < 2)) then
    busy.step = busy.step + 1
    if busy.step > 14 then return letGo() end
    n("VEHICLE::BRING_VEHICLE_TO_HALT", busy.car, 3.0, 2, false, false)
    n("TASK::TASK_LEAVE_VEHICLE", busy.ped, busy.car, 0, nil, 0, 0)
  elseif not inCar and not busy.fight then
    busy.fight = true
    n("TASK::TASK_COMBAT_PED", busy.ped, ped, 0, 2, 0, 0)  -- 2: unarmed people fight too
  elseif not inCar and busy.fight and carOf(ped) and d > 30 then letGo() end
end)
vh.on_stop(function()                            -- everybody goes back to normal
  if busy then letGo() end
  if crash then endCrash() end
  if victim then endVictim() end
  finish()
  arrest.stop()
  scene.stop()
  parking.stop()
end)
vh.on("player_spawned", function() arrest.stop("the game was loaded"); scene.stop(); parking.stop("the game was loaded") end)
scene = load(vh.read_file("scene.lua"), "=scene")()(vh, {ID = ID, random = function(...) return math.random(...) end, n = function(...) return n(...) end, S = S, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), me = me, pos = pos, dist = dist, hold = hold,
  release = release, candidates = candidates, crash = function() return crash end, settle = settle, endCrash = endCrash, angry = function(car, driver) act(car, driver, "angry") end, runs = runs,
  reputation = function() return reputation end, covered = function() return hasEconomy() and insured end, moods = function() return moods end})
parking = load(vh.read_file("parking.lua"), "=parking")()(vh, {ID = ID, random = function(...) return math.random(...) end, n = function(...) return n(...) end, S = S, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), runs = runs, mission = mission,
  hasEconomy = hasEconomy, crash = function() return crash end, offence = scene.offence})

-- ---------------------------------------------------------------------------------------------------- pages
local names = {}
for i, m in ipairs(MANNERS) do names[i] = m[1] end
local page = vh.page("City traffic")
page:section("Status")
page:status("Right now", function()
  if crash then return crash.mine and "You hit a car: $" .. crash.cost or "The other driver owes you $" .. crash.cost end
  return busy and ({hurry = "One hurries up", over = "One moves over", pass = "One passes you", brake = "One brakes in front of you", angry = "One is angry with you"})[busy.what] or "All calm"
end)
page:status("At the scene", function() return scene.text() or "nobody is on the way" end)
page:status("Your parked car", function() return parking.text() end)
page:status("Slow traffic", function() return jam and jam.area .. ": " .. jam.reason or "nowhere" end)
page:status("Did not care", function() return count[1] or 0 end)
page:status("Hurried up / moved over", function() return (count[2] or 0) .. " / " .. (count[3] or 0) end)
page:status("Braked / got angry", function() return (count[4] or 0) .. " / " .. (count[5] or 0) end)
page:status("You were in the way", function() return moods.blocked end)
page:status("People hit / helped", function() return (moods.hit or 0) .. " / " .. (moods.helped or 0) end)
page:status("Accidents / settled / drove off", function() return moods.crashes .. " / " .. moods.paid .. " / " .. moods.ran end)
local a = page:settings({
  {id = "manners", label = "Manners in this city", section = "Settings", options = names, default = 2, help = "How polite the drivers are. The same driver flashed again gets angrier every time."},
  {id = "rage", label = "Drivers can get angry", default = true, help = "They chase you or get out to talk about it."},
  {id = "blocked", label = "Drivers mind when I am in the way", default = true, help = "Creep along in front of somebody: they flash at you, then pass or lose their temper."},
  {id = "crashes", label = "Accidents have to be settled", default = true, help = "The driver you hit gets out. Stand by them for 2 s to pay; with the Economy mod your insurance takes most of it. Driving off may cost more. Never while you are wanted."},
  {id = "talk", label = "Talk after an accident", default = true, help = "The other driver asks who pays. Pay on the spot, report it to the insurance, argue, or ask somebody who saw it. Off: standing by them for 2 s pays."},
  {id = "rescue", label = "Ambulance and police at an accident", default = true, help = "In testing. After a hard crash, or when you hit somebody, an ambulance and a patrol car drive up. Needs City services with experimental spawning; without it a passer-by looks after them."},
  {id = "victims", label = "Hitting somebody has consequences", default = true, help = "Get out and stand next to them for 4 s: you pay the doctor, with the Economy mod your car insurance takes most of it. Drive off, and it is a hit and run."},
  {id = "siren", label = "Cars make way for my siren", default = true},
  {id = "rush", label = "Rush hour", default = false, help = "60 % more cars from 7 to 10 and 16 to 19, few at night. Sets the same thing as the menu's own traffic row: use one of them. More cars cost frames."},
  {id = "jams", label = "Slow traffic with a reason", default = true, help = "With Rush hour on: once in each rush hour the part of town you are in is fuller than the rest, and the news say why."},
  {id = "parking", label = "Parking tickets", default = true, help = "A car left standing in the road gets a ticket after some minutes. Beside the road and in the car parks of Map markers it is safe."},
  {id = "parkwait", label = "Ticket after", min = 3, max = 30, step = 1, default = 10, unit = "min"},
  {id = "tow", label = "Being towed", default = false, help = "In testing. After twice that time a tow truck comes, and your car stands locked at the nearest car park until you pay $120 there."},
  {id = "reach", label = "How far my lights reach", min = 20, max = 100, step = 5, default = 55, unit = "m"},
  {id = "flashes", label = "Flashes", min = 1, max = 5, step = 1, default = 2},
})
page:section("Keys")
page:key("flash", "Flash the car ahead", "PAGEUP", flash)
page:info("Uses the drivers who are already there. There is no horn in this build's natives, so nobody honks.")

page = vh.page("Traffic events")
page:section("Status")
page:status("Now", function() return ev and ev.line or "Nothing going on" end)
page:status("Last arrest", arrest.text)
page:status("Helped / missed", function() return stats.done .. " / " .. stats.missed end)
page:status("Earned", function() return "$" .. stats.earned end)
page:status("Most often", function()
  local best, name = 0, "-"
  for _, k in ipairs(ALL) do if (stats.kinds[k[1]] or 0) > best then best, name = stats.kinds[k[1]], k[2] end end
  return name
end)
local function startNow(only)
  if ev then return vh.notify("One is running: " .. ev.line) end
  if not startEvent(true, only) then vh.notify("Nobody suitable around. Try it in a busier street") end
end
page:section("Events")
page:action("Start an event now", function() startNow() end)
page:help("Only people who are already in the street take part; nothing is spawned.")
page:action("End the event", function() if ev then finish("Event ended") end end)
page:section("Start one of them")
for _, k in ipairs(ALL) do page:action(k[2], function() startNow(k[1]) end); page:help(k[3]) end
local b = page:settings({
  {id = "events", label = "Events happen by themselves", section = "Settings", default = true},
  {id = "every", label = "One about every", min = 0.5, max = 15, step = 0.5, default = 4, unit = "min"},
  {id = "limit", label = "Time you have", min = 30, max = 240, step = 10, default = 90, unit = "s"},
  {id = "pay", label = "Reward", min = 25, max = 300, step = 25, default = 100, unit = "%", help = "100 % is $60 to $550, through the game's own pay-in. Your reputation from Street life changes it too."},
  {id = "traps", label = "Chance that it is a trap", min = 0, max = 50, step = 5, default = 10, unit = "%", help = "A broken-down car or a hitchhiker with bad intentions. 0 switches it off."},
  {id = "ev_breakdown", label = "Broken-down cars", section = "Which ones", default = true},
  {id = "ev_rage", label = "Road rage", default = true},
  {id = "ev_hitch", label = "Hitchhikers", default = true},
  {id = "ev_thief", label = "Car thieves", default = true},
}, function(id) if id == "every" then schedule() end end)
cfg = setmetatable({}, {__index = function(_, k) local v = a[k]; if v == nil then v = b[k] end; return v end})
