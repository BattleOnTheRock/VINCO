-- City traffic: the other drivers get a character. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0). In testing.
--   flash to pass   your high beams flash at the driver ahead: most ignore it, some hurry or move over, some brake or get angry
--   in the way      creep along in front of somebody: they flash at you, pass you, or lose their temper
--   accidents       you hit a car: its driver stops and gets out. Settle it on the spot (with the Economy mod your insurance pays
--                   most of it) or drive off, and somebody may have noted your plate. Hit while you stand: they pay you
--   people          you hit somebody on foot: stop and help them (4 s next to them), or drive off. Then somebody may have noted
--                   your plate, and an officer who is near comes after you
--   talk            at an accident you may also report it to the insurance, argue or ask a witness (scene.lua). Somebody badly hurt gets an
--                   ambulance and a patrol car that really come, when City services has them
--   the days after  whoever you hit writes to you: thanks, or a lawyer's letter (after.lua)
--   parked cars     you hit one with nobody in it: leave a note, or drive on, and somebody on foot may have seen it (after.lua as well)
--   the insurer     hears of every accident it pays for ("car_claim"). Whether THAT car was insured is asked at the moment of the crash
--   a storm         over a scratch nobody quarrels then ("storm_state")
--   parking         a car left in the road gets a ticket (parking.lua); being towed is a switch that is off
--   jams            in the rush hour one part of town is worse than the rest for a reason, and the news say so
--   drivers         calm, as always or hot-headed; slowly past an accident; patience behind you at a light (caution.lua)
--   behind you      at a light, a stop sign, a closed crossing or in a queue they wait: no horn, no pulling out (queue.lua)
--   siren           with your siren on, the cars ahead move over
--   rush hour       more cars in the morning and the late afternoon, few at night
--   events          a broken-down car, road rage, a hitchhiker, a car thief, an accident of others (wreck.lua)
-- Natives: SET_VEHICLE_FULLBEAM, SET_DRIVE_TASK_CRUISE_SPEED, BRING_VEHICLE_TO_HALT, TASK_VEHICLE_CHASE, TASK_VEHICLE_DRIVE_TO_COORD,
-- HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY, the game's own counters "ms since you hit a vehicle / a person" (confirmed in the game on
-- 2026-12-22), the density multipliers. No native lets another driver honk, so they flash. Your own horn is read from the game's control
-- (in testing). Only drivers who are already there.
-- Events to other mods: "deed" (Street life keeps your reputation), "bill" and "points" (Economy, licence), "offence" (Police Supremacy),
-- "service_ask" (City services), "hospital_ask" (Hospital), "news", "income", "car_claim" (Economy), "made_good" (Police Supremacy).
-- An accident an officer saw is theirs: "stop_ask" / "stop_state" and "offence" of the others say so, and driving off costs no second fine.
-- "rush_hour" {from, on} says every 5 s whether the rush hour of this part sets how many cars drive: only then City rhythm and Storm season
-- leave the cars alone. Not in a mission, and in a storm no rush hour. Money for you that neither the wallet nor the account takes waits
-- (store "owed") and is tried again; what is taken from the wallet without Economy is told as an "expense", as much as was really taken.

local ID = "city-traffic"
local CALM, RUSH = 786603, 1074528293             -- how somebody drives: by the rules; past the others and red lights. The only place in this file for these numbers
--                    ignore, hurry, move over, brake, angry (per cent)
local MANNERS = {{"Polite", {35, 25, 30, 8, 2}}, {"Vice City", {55, 12, 13, 13, 7}}, {"Rude", {50, 5, 5, 22, 18}}}
local ALL = {                                    -- id, name, what to do
  {"breakdown", "Broken-down cars", "Stand by the car for 5 s to help. Now and then it is a trap."},
  {"rage", "Road rage", "A driver gets out and comes at you."},
  {"hitch", "Hitchhikers", "You drive a car with a free seat: stop next to them, drive 400 m, stop. A few want more than a ride."},
  {"thief", "Car thieves", "Stop the car. An officer nearby takes the thief, and it pays more."},
  {"wreck", "Accidents of others", "In testing. A car ahead will not go on: get out, look what is wrong, and call for help or help yourself. Not every accident needs an ambulance."},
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
-- AT: where it was. You may be ninety metres on when it is told, and the people there have seen nothing.
local function deedOf(points, what, at, seen) if points and points ~= 0 then S.deed(what or "traffic", {points = points, seen = seen or "witness", at = at}) end end
local function income(what, sum) vh.emit("income", {from = ID, what = what, sum = sum, kind = "prize", t = S.minute()}) end

local isCop = load(vh.read_file("police.lua"), "=police")()(vh)      -- by the model and by the group COP

local reputation = 50                            -- from Street life, when it is on
local storm = {}                                 -- {at, level} while one is on: nobody quarrels over a scratch
vh.on("storm_state", function(_, v)             -- a warning changes nothing; "calm" is what Storm season says under a clear sky
  if type(v) ~= "table" then return end
  if v.state == "on" then storm = {at = vh.ticks(), level = tonumber(v.level) or 1} elseif v.state == "over" or v.state == "calm" then storm = {} end
end)
local function blows() return storm.at ~= nil and vh.ticks() - storm.at < 5400000 end      -- nobody said that it is over: an hour and a half
local function stormy() return cfg.storm and blows() end
vh.after(5000, function() vh.emit("storm_ask", {from = ID}) end)      -- switched on in the middle of a storm: Storm season says it again
vh.on("reputation", function(_, v) reputation = type(v) == "table" and tonumber(v.value) or 50 end)
local function bonus() return 0.7 + reputation * 0.006 end
local first
-- Money for you: into the wallet, else into the account; refused by both it waits and is tried again every 20 s. True: paid now.
local owed = vh.store.get("owed", nil)
if type(owed) ~= "table" then owed = {} end
local function give(sum, what, kind, bank)
  local ok, why
  if bank then ok, why = vh.bank_add(sum) end
  if not ok then ok, why = vh.cash_add(sum) end
  if not ok and not bank then ok, why = vh.bank_add(sum) end
  if ok then vh.emit("income", {from = ID, what = what, sum = sum, kind = kind or "prize", t = S.minute()}) end
  return ok, why
end
local function owe(sum, what, kind)
  owed[#owed + 1] = {sum = sum, what = what, kind = kind}
  while #owed > 10 do table.remove(owed, 1) end
  vh.store.set("owed", owed)
end
vh.every(20000, function()
  local o = owed[1]
  if not o or vh.has("mission") and vh.mission() == true then return end
  if not (tonumber(o.sum) and o.sum >= 1 and o.sum <= 5000) then table.remove(owed, 1) vh.store.set("owed", owed) return end
  if not give(o.sum, tostring(o.what or "money owed"), o.kind) then return end
  table.remove(owed, 1)
  vh.store.set("owed", owed)
  vh.notify("City traffic: the $" .. o.sum .. " that waited are yours now")
end)
-- Money of yours, without Economy: what the wallet has, at most SUM. Answers what was taken, and the planner's account book hears of it.
local function take(sum, what, kind)
  local part = math.floor(math.max(0, math.min(sum, vh.cash() or 0)))
  if part < 1 or not vh.cash_take(part) then return 0 end
  vh.emit("expense", {from = ID, what = what, sum = part, kind = kind or "car", t = S.minute()})
  return part
end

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
  S.claim(p)                                      -- the other mods leave them alone
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
  n("PED::SET_PED_KEEP_TASK", p, true)
end
local function release(p)
  S.claim(p, false)
  if not alive(p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  n("PED::SET_PED_KEEP_TASK", p, false)
  local car = carOf(p)
  if car then                                    -- somebody at the wheel drives on, at a normal speed
    if n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) == p then n("TASK::TASK_VEHICLE_DRIVE_WANDER", p, car, 18.0, CALM, false) end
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
  if ev.undo then ev.undo() end
  for _, m in ipairs(ev.marks) do vh.marker_remove(m) end
  for _, p in ipairs(ev.people) do release(p) end
  local rider = ev.kind == "hitch" and ev.inside and not ev.out and ev.people[1]      -- stars, a mission, no time left: they get out all the same
  if rider and alive(rider) and there(ev.car) and carOf(rider) == ev.car then n("TASK::TASK_LEAVE_VEHICLE", rider, ev.car, 0, nil, 0, 0) end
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
    local ok = give(reward, "help on the road")           -- a full wallet: into the account. Refused by both: it waits
    stats.earned = stats.earned + reward
    if not ok then owe(reward, "help on the road") end
    text = text .. (ok and string.format(" - $%d", reward) or string.format(" - $%d, they wait until your wallet takes them", reward))
  end
  if text then vh.notify(text) end
  vh.store.set("events", stats)
end
local function candidates(from, to)              -- people on foot who are not busy with you, nearest first
  local out, p = {}, me()
  local here = pos(p)
  for _, q in ipairs(vh.nearby_people(to or 60, 24)) do
    if n("PED::IS_PED_HUMAN", q) and onFoot(q) and not isCop(q) and not S.taken(q) and not (vh.story_person and vh.story_person(q)) and not n("PED::IS_PED_IN_COMBAT", q, p) and dist(pos(q), here) >= (from or 0) then out[#out + 1] = q end
  end
  return out
end
local function aimedAt(p) return n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), p) end
local function threatened(o, p, here, now)       -- your gun on them for half a second: a look over the sights is not a threat. O keeps since when
  if not aimedAt(p) or dist(pos(p), here) > 25 then o.gunAt = nil return false end
  o.gunAt = o.gunAt or now
  return now - o.gunAt >= 500
end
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
local modeAt = -1e9
vh.on("mode_on", function(_, v) if type(v) == "table" then modeAt = v.on == true and vh.ticks() or -1e9 end end)      -- a mode with rules of its own (Outbreak), said every three seconds: the streets are its own
local inMission = false                          -- the same, looked at once a second: for what asks four times a second and more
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
  if not forced and (wanted(p) or vh.ticks() - otherAt < 8000 or inPrison(p) or vh.has("mission") and vh.mission() ~= false) then return false end      -- nil: it cannot be told
  local order = {}
  for _, k in ipairs(ALL) do if only == k[1] or (not only and cfg["ev_" .. k[1]] and not (k[1] == "rage" and stormy())) then order[#order + 1] = k[1] end end
  for i = #order, 2, -1 do local j = math.random(i); order[i], order[j] = order[j], order[i] end
  if first then first(order) end
  for _, k in ipairs(order) do
    ev = {kind = k, people = {}, marks = {}, limit = cfg.limit, wished = forced}
    if KINDS[k](p) then
      ev.started = vh.ticks()
      vh.log("event: " .. k)
      return true
    end
    ev = nil
  end
  return false
end
-- On duty it is your work: Police duty takes whoever did it, and the event ends without a word ("event_take" -> "event_given").
vh.on("event_take", function(_, v)
  if type(v) ~= "table" or v.id ~= ID or not ev or v.kind ~= ev.kind or ev.kind ~= "thief" and ev.kind ~= "rage" or not alive(ev.people[1]) then return end
  local who, car, kind = table.remove(ev.people, 1), ev.car, ev.kind
  finish()
  vh.log("event: " .. kind .. " goes to " .. tostring(v.from))
  vh.emit("event_given", {id = ID, kind = kind, who = tostring(who), car = car and carOf(who) == car and tostring(car) or nil})
end)
-- Is this a moment for something to happen by itself? Not at work, not right after a load, an arrest or a chase, and not while somebody else is with you
-- or has just gone: four minutes, or half of your own "One about every" when that is less. On police duty it is the work.
local function moment()
  local job = S.working()
  if job then return job == "police-duty" end
  return S.settled() and S.lately() >= math.min(240000, cfg.every * 30000)
end
local function harms() return ev.wished or S.mayHarm() end      -- somebody of an event who goes for you: at most one of all mods in 45 minutes
local nextTell, nextStep, stepEvery = 0, 0, 200  -- an event is looked at five times a second, not in every frame
local function eventFrame(now)
  if not ev then
    if nextAt == 0 then schedule() end
    if now >= nextAt and not menuOpen and cfg.events then
      if not moment() or not startEvent(false) then nextAt = now + 20000 end   -- not now, or nobody suitable around: again in 20 s
    end
    return
  end
  if now < nextStep then return end              -- enough for somebody who stands by a car, and for the line at the top (it stays a second)
  nextStep = now + stepEvery
  if now >= nextTell then                        -- what it is, where, who it is about, and the car
    nextTell = now + 3000
    local who = ev.people[1]
    local at = there(ev.car) and pos(ev.car) or alive(who) and pos(who) or pos(me())
    vh.emit("event_running", {id = ID, kind = ev.kind, at = {x = at.x, y = at.y, z = at.z}, who = who and tostring(who) or nil, car = ev.car and tostring(ev.car) or nil})
  end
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
local dent = nil                                 -- a parked car you damaged: {car, cost, at, pos, insured, mark, prompt, people, stop, charged}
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
  if carOf(ped) == car then n("TASK::TASK_VEHICLE_DRIVE_WANDER", ped, car, math.max(12.0, math.min(speed, 25.0)), CALM, false)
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
  n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", driver, car, goal, speed, 0, 0, CALM, 6.0, 0.0)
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
local caution                                    -- what kind of driver, and how careful (caution.lua, loaded below)
local queue                                      -- whoever is behind you waits (queue.lua, loaded below)
local function react(car, driver)
  caution.touch(driver, vh.ticks())
  local often = times(driver)
  local odds = {table.unpack(MANNERS[cfg.manners][2])}
  odds[5] = odds[5] + (often - 1) * (4 + cfg.manners * 4)     -- the same driver again: patience runs out
  odds[4] = odds[4] + (often - 1) * 4
  local heat = caution.heat(driver)
  odds[4], odds[5] = odds[4] * heat, odds[5] * heat
  if not cfg.rage or stormy() then odds[5] = 0 end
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
local function horn()                            -- your own horn: the car ahead hears it like the lights, as long as it is in your way
  local now, car = vh.ticks(), atWheel()
  if flashing or crash or now < nextFlash or not car then return end
  local target, driver = lane(car, 1, 25)
  if not target or n("ENTITY::GET_ENTITY_SPEED", target) > 12 then return end
  nextFlash = now + 2500
  vh.after(math.random(300, 700), function() if alive(driver) and there(target) and not crash then react(target, driver) end end)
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
  if not block or block.car ~= v then block = {ped = d, car = v, since = now}; caution.touch(d, now); return end
  local t = now - block.since
  if t > caution.flash(d) and not block.asked then
    block.asked = true
    moods.blocked = moods.blocked + 1
    vh.store.set("moods", moods)
    vh.after(0, function() beams(v, 3) end)
    if moods.blocked <= 3 then vh.notify("The driver behind you flashes: you are in the way") end
  elseif t > caution.pass(d) then
    block = nil
    local hot = MANNERS[cfg.manners][2][5] * 2
    act(v, d, cfg.rage and not stormy() and math.random(100) <= hot and "angry" or "pass")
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
local policy, insuredAt = nil, -99999             -- what Economy said last, and when
vh.on("economy", function(_, v) policy, insuredAt = type(v) == "table" and v or nil, vh.ticks() end)
local function hasEconomy() return vh.ticks() - insuredAt < 10000 end
-- Is this car insured? "papers" is about the car you sit in, and on foot there is none: so the policy itself is asked, which names the cars
-- it covers. One that is not in your name is not covered.
local function covers(car)
  if not hasEconomy() or not policy then return false end
  local p = type(policy.insured) == "table" and policy.insured or nil
  if p and p.every == true then return true end   -- nobody asks for papers here
  if p and type(p.cars) == "table" then return p.cars[string.format("%X", vh.model_key(car) or 0)] == true end
  if p then return p.car == true end
  return type(policy.papers) == "table" and policy.papers.insured == true
end
-- What a crash remembers of it: true or false, and the car itself while Economy has not said anything yet.
local function paidFor(c)
  if c.insured == nil and c.own and hasEconomy() and there(c.own) then c.insured = covers(c.own) end
  return hasEconomy() and c.insured == true
end
local function known(car) if hasEconomy() then return covers(car) end end
local OWN = 50                                   -- what is yours to pay when the insurance pays the rest
local function claimed(fault, sum, d)             -- the insurer hears of it; d: the crash, for the car and whether it was a slow one with nobody hurt
  if sum <= 0 then return end
  local own = d and d.own and there(d.own) and vh.model_key and vh.model_key(d.own) or nil
  vh.emit("car_claim", {from = ID, fault = fault, sum = sum, car = own and string.format("%X", own) or nil, slow = d and d.force and d.force < 25 / 3.6 and not d.injured or nil})
end
local before, nextCrash = 0, 0                   -- your speed a moment ago
local looked, window = 0, 450                    -- the last look, and how many ms ago a hit is new: since that look. With slow frames 450 ms were too few
local HIT_CAR, HIT_PERSON = "PLAYER::_0x344BA8917949F47F", "PLAYER::_0xA165B007F6008060"
local function msSince(counter)                  -- nil: the game gives no answer
  local ok, v = pcall(n, counter, n("PLAYER::GET_PLAYER_INDEX"))
  return ok and type(v) == "number" and v >= 0 and v or nil
end
local scene, parking, after                      -- scene.lua, parking.lua, after.lua
-- A fine for something the police hear of. A small matter Police Supremacy collects itself; else it is asked for here, and the record knows that.
local function charge(what, grade, sum, o)
  sum = math.floor(sum)
  if grade == 1 and runs("police-supremacy") then return scene.offence(what, grade, sum, nil, o.area, o) end
  if hasEconomy() then
    o.due = sum
    return vh.emit("bill", {from = "Police", what = what, amount = sum, kind = "fine", offence = scene.offence(what, grade, sum, nil, o.area, o), t = S.minute()})
  end
  o.due, o.paid = 0, take(sum, "a fine: " .. what, "fine")
  scene.offence(what, grade, sum, nil, o.area, o)
end
-- What the police take up themselves: an officer who saw the crash stops you for it, or writes it down. Then it is not charged here again.
local ABOUT, asked = {"crash", "hitcar", "reckless driving", "hitting another vehicle"}, nil
local function about(v)
  for _, w in ipairs(ABOUT) do if v.key == w or type(v.what) == "string" and v.what:find(w, 1, true) then return true end end
  return false
end
vh.on("stop_ask", function(_, v)
  if type(v) ~= "table" or v.id == nil or not about(v) then return end
  asked = {id = v.id, at = vh.ticks()}
  local hit = crash and crash.mine and crash or dent
  if hit then hit.stop = v.id end
end)
vh.on("stop_state", function(_, v)
  if type(v) ~= "table" then return end
  if asked and asked.id == v.id and (v.state == "none" or v.state == "over") then asked = nil end
  for _, hit in pairs({crash = crash, dent = dent}) do
    if hit.stop == v.id then
      if v.state == "over" and v.result and v.result ~= "fled" and not v.fled then hit.charged = true end
      if v.state == "none" or v.state == "over" then hit.stop = nil end
    end
  end
end)
vh.on("offence", function(_, v)
  if type(v) ~= "table" or v.from == ID or v.seen ~= "officer" or not about(v) then return end
  local hit = crash and crash.mine and crash or dent
  if hit then hit.charged = true end
end)

-- a parked car: nobody gets out, so it is up to you
local mineOf = {}                                -- the last cars you drove, by their text: whoever backs into one of those owes nobody
local function endDent()
  local d = dent
  dent = nil
  if not d then return end
  if d.mark then vh.marker_remove(d.mark) end
  if d.prompt then vh.note_close(d.prompt) end
end
local function watchers(at)                      -- people on foot who may have seen it
  local c = 0
  for _, q in ipairs(vh.nearby_people(45, 16)) do if onFoot(q) and n("PED::IS_PED_HUMAN", q) and dist(pos(q), at) < 45 then c = c + 1 end end
  return c
end
local function leaveNote(taken)                 -- taken: the police wrote it down, and with it your name
  local d = dent
  if not d then return end
  endDent()
  local sum = paidFor(d) and math.min(OWN, d.cost) or d.cost
  if hasEconomy() then vh.emit("bill", {from = "Owner of a parked car", what = "damage to a parked car", amount = sum, kind = "damage", t = S.minute()})
  else sum = take(sum, "damage to a parked car") end
  if paidFor(d) then claimed("own", d.cost - sum, d) end
  if taken == true then return vh.notify("The police have written the parked car down. $" .. sum .. " for its owner") end
  moods.paid = moods.paid + 1
  vh.store.set("moods", moods)
  vh.emit("made_good", {})
  deedOf(2, "note_left", d.pos)
  vh.notify(string.format("Your note is under the wiper, with your name on it. $%d for the owner%s", sum, d.insured and sum < d.cost and ", your insurance pays the rest" or ""))
end
local function dentTick(ped, now)
  local d = dent
  if not there(d.car) then return endDent() end
  if d.stop and now - d.at < 300000 then return end      -- an officer stops you for it
  if dist(pos(ped), d.pos) < 60 and now - d.at < 120000 then
    if now - d.look > 2000 then d.look = now; d.people = math.max(d.people, watchers(d.pos)) end
    return
  end
  if d.charged then return leaveNote(true) end
  endDent()
  moods.ran = moods.ran + 1
  vh.store.set("moods", moods)
  local seen = d.people > 0 and math.random(100) <= math.min(90, 40 + d.people * 15)
  vh.log(string.format("city-traffic: you left a dented car behind, %d people near, %s", d.people, seen and "one of them wrote down your plate" or "nobody saw it"))
  if seen then after.parked(d.cost, d.area) end
  deedOf(seen and -4 or -2, "parked_car", d.pos, not seen and "nobody" or nil)
end
local function dented(v, force, now, ped, car)
  if dent or not cfg.parked or force < 5 or mineOf[tostring(v)] or n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) then return end
  dent = {force = force, car = v, cost = math.floor(math.min(900, 40 + force * 22) / 10) * 10, at = now, look = now, pos = pos(v), area = S.area(), insured = known(car), own = car, people = 0,
    stop = asked and now - asked.at < 3000 and asked.id or nil}
  dent.people = watchers(dent.pos)
  dent.mark = vh.marker_add_for(v, "friendly")
  dent.prompt = vh.has("prompt") and vh.prompt{text = "Leave a note", price = "$" .. (paidFor(dent) and math.min(OWN, dent.cost) or dent.cost), entity = v, radius = 3.5, on_use = function() leaveNote() end} or nil
  moods.crashes = moods.crashes + 1
  nextCrash = now + 20000
  vh.notify(string.format("You damaged a parked car: $%d. Get out and leave a note, or drive on", dent.cost))
end
local bill = load(vh.read_file("billed.lua"), "=billed")()(vh)      -- without Economy the wallet pays it
local function endCrash(text, deed, what)
  local c = crash
  crash = nil
  nextCrash = vh.ticks() + 20000
  S.claim(c.ped, false)
  driveOn(c.ped, c.car, 15)
  if c.mark then vh.marker_remove(c.mark) end
  if c.panel then vh.note_close(c.panel) end
  deedOf(deed, what or "accident", c.place)
  vh.store.set("moods", moods)
  if text then vh.notify(text) end
end
local WEATHER = {"In this weather? Forget it. Get home before the roof flies past", "It is only a scratch. Look at that sky, drive on", "I can't even see the damage in this rain. Go, go"}
local function hits(car, ped, now)
  local speed, was = n("ENTITY::GET_ENTITY_SPEED", car), before
  before = speed
  if speed > 3 then mineOf[tostring(car)] = now end
  if not cfg.crashes or crash or ev or now < nextCrash or inMission or wanted(ped) or n("VEHICLE::IS_VEHICLE_SIREN_ON", car) then return end
  -- The game says when you hit a car; four looks a second at who touches whom missed most of them (one of four in the test drive).
  local ago = msSince(HIT_CAR)
  local fresh = ago ~= nil and ago < window
  if ago and not fresh and was >= 1.5 then return end      -- on the move and nothing was hit: no need to look around
  for _, v in ipairs(vh.nearby_vehicles(10, 8)) do
    if v ~= car and (fresh or n("ENTITY::IS_ENTITY_TOUCHING_ENTITY", car, v)) and
       (n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", v, car, true, false) or n("ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY", car, v, true, false)) then
      n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", v)
      n("ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY", car)
      local d = driverOf(v)
      local force = math.max(was, math.abs(was - speed), was < 1.5 and n("ENTITY::GET_ENTITY_SPEED", v) or 0)
      if not d and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == nil and was >= 1.5 then dented(v, force, now, ped, car) end
      if d and not isCop(d) and force > 2.5 and not (vh.story_person and vh.story_person(d)) then
        if busy then letGo() end
        if stormy() and force < 8 then             -- a scratch, and everybody wants to be home
          nextCrash = now + 20000
          driveOn(d, v, 12)
          return vh.notify("The other driver: \"" .. WEATHER[math.random(#WEATHER)] .. "\"")
        end
        crash = {force = force, ped = d, car = v, mine = was >= 1.5, at = now, step = 0, nextStep = 0, cost = math.floor(math.min(900, 40 + force * 22) / 10) * 10, insured = known(car), own = car,
          stop = was >= 1.5 and asked and now - asked.at < 3000 and asked.id or nil, injured = cfg.rescue and helpers() and force > 13 and math.random(100) <= 60 or nil}
        crash.place = pos(v)
        moods.crashes = moods.crashes + 1
        S.claim(d)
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
    local ok = give(c.cost, "damages", "prize", by)
    moods.paid = moods.paid + 1
    if by then claimed("other", c.cost) end
    if not ok then owe(c.cost, "damages") end      -- it was your wallet that said no, not theirs
    return endCrash((by and "Reported: their insurance pays $" .. c.cost .. " into your account" or "The driver pays you $" .. c.cost) .. (ok and "" or ". It waits until your wallet takes it"), 1)
  end
  local covered = paidFor(c) and not c.self
  local sum = covered and math.min(OWN, c.cost) or c.cost
  if covered then claimed("own", c.cost - sum, c) end
  if vh.cash_take(sum) then
    vh.emit("made_good", {})                      -- Police Supremacy: nobody calls them any more
    vh.emit("expense", {from = ID, what = "damage to a car", sum = sum, kind = "car", t = S.minute()})
    moods.paid = moods.paid + 1
    return endCrash(covered and string.format("Settled: your insurance pays, $%d are yours to pay", sum) or string.format("Settled: $%d for the driver", sum), 2)
  end
  if hasEconomy() then
    vh.emit("made_good", {})
    vh.emit("bill", {from = "Another driver", what = "damage to a car", amount = sum, kind = "damage", t = S.minute()})
    return endCrash("You have no cash: the driver sends you a bill over $" .. sum, 1)
  end
  local driver, theirs = c.ped, c.car
  endCrash("You can't pay, and the driver does not like it", -1)
  if cfg.rage then act(theirs, driver, "angry") end
end
-- The other driver was badly hurt, and you drove off. That is more than a dent.
local function leftHurt(c, officer)
  local area = S.area(pos(c.car))
  local fine = c.cost + 500
  S.news("Hit and run in " .. area .. ": a driver was left hurt at the wheel", {kind = "crime", area = area})
  if not officer and math.random(100) > 60 then return endCrash("You drove off and left them hurt. Nobody saw your plate", -8, "hit_and_run") end
  vh.emit("points", {points = 4})
  after.keep(c.ped, "claim", c.cost)
  charge("hit and run, a driver hurt", 2, fine, {area = area, seen = officer and "officer" or "witness", evidence = officer and 70 or 50, key = "hitrun"})
  endCrash("Hit and run, and somebody is hurt: your plate was noted. $" .. fine, -10, "hit_and_run")
end
local function crashTick(ped, now)
  local c = crash
  if not alive(c.ped) or not there(c.car) then return endCrash("Nobody left to settle this with", -4) end
  local d = dist(pos(ped), pos(c.car))
  if c.stop then                                  -- an officer stops you for it: they go on when that is over
    if not c.stopped then c.stopped = now end
    if now - c.stopped < 240000 then c.at = math.max(c.at, now - 60000) if d > 90 then return end else c.stop = nil end
  end
  if d > 90 then
    if not c.mine then return endCrash("You let the driver go") end
    if c.charged then                              -- the fine is theirs, the damage is not paid with it
      local sum = paidFor(c) and math.min(OWN, c.cost) or c.cost
      if sum and sum > 0 then bill({from = "Another driver", what = "damage to a car", amount = sum, kind = "damage", t = S.minute()}) end
      if sum and c.insured then claimed("own", c.cost - sum, c) end
      return endCrash("The police have written the accident down. " .. (sum and "The damage comes as a bill: $" .. sum or "The other driver has your name"))
    end
    moods.ran = moods.ran + 1
    local officer = false
    for _, q in ipairs(vh.nearby_people(100, 24)) do if isCop(q) then officer = true end end
    if c.injured and not c.helped then return leftHurt(c, officer) end
    if officer or math.random(100) <= 50 then
      vh.emit("points", {points = 2})
      if hasEconomy() then vh.emit("bill", {from = "Police", what = "hit and run", amount = c.cost + 250, kind = "fine", t = S.minute()})
      else take(c.cost + 250, "a fine: hit and run", "fine") end
      return endCrash("Hit and run: somebody noted your plate. $" .. (c.cost + 250), -6)
    end
    return endCrash("You drove off. Nobody saw your plate", -4)
  end
  if threatened(c, c.ped, pos(ped), now) then      -- a gun is an answer, too: they run, and remember your plate
    local p = c.ped
    if c.panel then vh.note_close(c.panel) c.panel = nil end
    scene.stop()
    if c.mine then after.keep(p, "claim", c.cost) end
    endCrash("The driver runs from your gun", -5, "accident_gun")
    if not alive(p) then return end
    if onFoot(p) then n("TASK::TASK_FLEE_PED", p, ped, 0, 0) vh.after(15000, function() release(p) end) end
    return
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
  deedOf(deed, what or "person_hit", v.place)
  if text then vh.notify(text) end
end
local function hitPerson(car, ped, now)
  if not cfg.victims or victim or ev or now < nextVictim or inMission or wanted(ped) then return end
  local speed = n("ENTITY::GET_ENTITY_SPEED", car)
  local ago = msSince(HIT_PERSON)
  if not ago or ago >= window then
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
      victim = {ped = q, at = now, dead = dead, insured = known(car), own = car, nextStep = 0, cost = math.floor(math.max(150, math.min(900, 100 + math.max(before, speed) * 30)) / 10) * 10}
      victim.place = pos(q)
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
  if not victim.dead then after.keep(victim.ped, "claim", victim.cost) end
  charge("hit and run, a person hurt", 2, cost, {seen = "witness", evidence = 50, key = "hitrun"})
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
  local covered = paidFor(v)
  local sum = covered and math.min(OWN, v.cost) or v.cost
  if covered then claimed("own", v.cost - sum, v) end
  if hasEconomy() then vh.emit("bill", {from = "Hospital", what = "treatment for somebody you hit", amount = sum, kind = "damage", t = S.minute()})
  else take(sum, "treatment for somebody you hit") end
  vh.emit("made_good", {})                        -- Police Supremacy: nobody calls them any more
  if v.dead then vh.emit("points", {points = 6}); return endVictim("You called it in and waited. $" .. sum .. ", and six points on your licence", -4) end
  after.keep(v.ped, "helped", v.cost)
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
  if rush(hour) <= 1 or not cfg.jams or blows() then jam = nil return end      -- in a storm the roads are empty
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
      ev.trap = math.random(100) <= cfg.traps and harms()
      if ev.trap and not ev.wished then S.called(true) end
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
  if alive(d) and onFoot(d) and threatened(ev, d, here, now) then flee(d, p) return finish("They run from your gun", nil, -3) end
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
  if not (ev.wished or atWheel() and S.mayHarm()) then return false end      -- nobody gets out of a car for somebody on foot
  local best, who, bestD
  for _, v in ipairs(vh.nearby_vehicles(40, 16)) do
    local driver = driverOf(v)
    local d = driver and not isCop(driver) and dist(pos(v), pos(p)) or 0
    if d > 6 and (not bestD or d < bestD) then best, who, bestD = v, driver, d end
  end
  if not best then return false end
  if not ev.wished then S.called(true) end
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
  ev.robber = math.random(100) <= cfg.traps and harms()
  if ev.robber and not ev.wished then S.called(true) end
  hold(h)
  n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", h, p, -1, 0.0, 0.0, 0.0)
  mark(h, "green")
  return true
end
STEP.hitch = function(p, here, now)
  local h = ev.people[1]
  if not alive(h) then return finish("The hitchhiker is gone", nil, -3) end
  local car = carOf(p)
  if not ev.inside and threatened(ev, h, here, now) then flee(h, p) return finish("They run from your gun", nil, -3) end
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
      n("TASK::TASK_LEAVE_VEHICLE", h, car, 0, nil, 0, 0) ev.out = true
      return finish("You threw the robber out", nil, 1)
    elseif now - ev.asks > 12000 then
      local got = take(150, "robbed by a hitchhiker", "theft") > 0
      n("TASK::TASK_LEAVE_VEHICLE", h, car, 0, nil, 0, 0) ev.out = true
      return finish(got and "The hitchhiker takes your cash and jumps out" or "The hitchhiker finds nothing and jumps out")
    end
  elseif far >= 400 and n("VEHICLE::IS_VEHICLE_STOPPED", car) then
    n("TASK::TASK_LEAVE_VEHICLE", h, car, 0, nil, 0, 0) ev.out = true
    finish("The hitchhiker thanks you", math.min(400, 60 + math.floor(far / 10)), 3)
  end
end
KINDS.thief = function(p)
  for _, v in ipairs(vh.nearby_vehicles(50, 16)) do
    local driver = driverOf(v)
    if driver and not isCop(driver) and dist(pos(v), pos(p)) > 15 then
      ev.car, ev.people, ev.fights, ev.line = v, {driver}, true, "A car thief races off: stop the car"
      hold(driver)
      n("TASK::TASK_VEHICLE_DRIVE_WANDER", driver, v, 30.0, RUSH, false)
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
  local engine = n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", ev.car) or 1.0    -- the game reports 0 to 1; what is SET counts damage five times (S.engine)
  if (engine > 1.5 and engine / 1000 or engine) < 0.3 or carOf(t) ~= ev.car then
    local given = handOver(t)
    finish(given and "You stopped the car thief, the police take over" or "You stopped the car thief", money(200, 400) + (given and 150 or 0), given and 6 or 4)
  end
end

-- ---------------------------------------------------------------------------------------------------- each frame
local nextTick, hour, nextHour = 0, 12, 0
local function dropAll(why)                      -- a mission begins, or a save is loaded: everything ends without a word and costs nothing
  endDent()
  if not (crash or victim or busy or ev and not ev.wished) then return end
  vh.log("city-traffic: " .. why .. ", what ran is dropped")
  scene.stop()
  if busy then letGo() end
  if crash then endCrash() end
  if victim then endVictim() end
  if ev and not ev.wished then finish() end
end
local hornDown, HORN = false, vh.joaat("INPUT_VEH_HORN")
vh.every(100, function()
  if not cfg.horn_own then return end
  local down = n("PAD::IS_CONTROL_PRESSED", 0, HORN) == true and atWheel() ~= nil      -- the key first: one question ten times a second, not four
  if down and not hornDown and not mission() then horn() end
  hornDown = down
end)
vh.every(1000, function()                        -- the game's story needs its road, and its own number of cars
  local was = inMission
  inMission = mission() or vh.ticks() - modeAt < 10000
  if not inMission then return end
  if not was and ev then ev.wished = nil end      -- one you started by hand ends when a mission begins, too
  dropAll("a mission began")
end)
-- Letters, claims and parking tickets are kept for Jason and for Lucia. Before 0.9 both shared one list: it goes to the one who is played first.
local whose
local function put(name, v) if whose then vh.store.set(name .. "_" .. whose, v) end end
local function kept(name)
  local v = vh.store.get(name .. "_" .. whose, nil)
  if v == nil then
    v = vh.store.get(name, nil)
    if v ~= nil then vh.store.set(name, nil); put(name, v) end
  end
  return type(v) == "table" and v or {}
end
local function whoTurn()                          -- somebody else is played now
  local now = S.who()
  if not now or now == whose then return end
  local first = whose == nil
  whose = now
  after.turn(kept("after"))
  parking.turn(kept("tickets"), first)
  if not first then endDent() end
end
vh.every(2000, function() if not vh.paused() then whoTurn() end end)
vh.every(30000, function() if whose then after.look() end end)
vh.on_frame(function()
  local now = vh.ticks()
  eventFrame(now)
  if now >= nextHour then
    nextHour = now + 5000
    if cfg.rush then
      hour = n("CLOCK::GET_CLOCK_HOURS")
      jamLook(hour)
      if jam then jam.here = S.area() == jam.area end
    end
    vh.emit("rush_hour", {from = ID, on = cfg.rush == true})      -- only then the cars are this part's: City rhythm and Storm season listen
  end
  if cfg.rush and not inMission then
    local f = rush(hour) * (jam and jam.here and 1.3 or 1)
    if blows() then f = math.min(f, 0.4) end       -- no rush hour in a storm: whoever can stays at home
    if f ~= 1.0 then
      n("VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", f)
      n("VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME", f)
    end
  end
  if now < nextTick then return end
  nextTick = now + (busy and 400 or 250)
  looked, window = now, math.min(1500, math.max(450, now - looked + 50))
  local car, ped = atWheel()
  if car then hitPerson(car, ped, now); hits(car, ped, now); blocking(car, now); siren(car, now) else ped, before, block = me(), 0, nil end
  if not ped then return end
  if dent then if wanted(ped) then endDent() else dentTick(ped, now) end end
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
  endDent()
  finish()
  arrest.stop()
  scene.stop()
  parking.stop()
  caution.stop()
  queue.stop()
  vh.emit("rush_hour", {from = ID, on = false})
end)
vh.on("player_spawned", function()
  if ev then ev.wished = nil end
  dropAll("the game was loaded")
  seen, moved, walkers, block, mineOf, asked, storm = {}, {}, {}, nil, {}, nil, {}
  arrest.stop("the game was loaded"); scene.stop(); parking.stop("the game was loaded"); caution.forget(); queue.forget()
  owed = vh.store.get("owed", nil)                -- the store may be that of another save now
  if type(owed) ~= "table" then owed = {} end
  vh.emit("storm_ask", {from = ID})               -- another sky, perhaps: Storm season says it again
end)
scene = load(vh.read_file("scene.lua"), "=scene")()(vh, {ID = ID, sits = function(p) return carOf(p) ~= nil end, random = function(...) return math.random(...) end, n = function(...) return n(...) end, S = S, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), me = me, pos = pos, dist = dist, hold = hold,
  release = release, candidates = candidates, crash = function() return crash end, settle = settle, endCrash = endCrash, angry = function(car, driver) act(car, driver, "angry") end, runs = runs,
  reputation = function() return reputation end, covered = paidFor, claimed = claimed, OWN = OWN, moods = function() return moods end})
caution = load(vh.read_file("caution.lua"), "=caution")()(vh, {n = function(...) return n(...) end, S = S, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), me = me, pos = pos, alive = alive, there = there, isCop = isCop, driverOf = driverOf, atWheel = atWheel,
  driveOn = driveOn, lane = lane, mission = function() return inMission end, crash = function() return crash end, halts = function() return queue.halts() end,
  inUse = function(p)                             -- somebody this part has to do with already
    if busy and busy.ped == p or crash and crash.ped == p then return true end
    for _, q in ipairs(ev and ev.people or {}) do if q == p then return true end end
    return false
  end})
queue = load(vh.read_file("queue.lua"), "=queue")()(vh, {n = function(...) return n(...) end, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), atWheel = atWheel, lane = lane, pos = pos, driverOf = driverOf, may = caution.may, turn = turn, there = there,
  mission = function() return inMission end, wanted = function() return wanted(me()) end})
vh.every(1000, function() if not vh.paused() then queue.tick(vh.ticks()) caution.tick(vh.ticks()) end end)
parking = load(vh.read_file("parking.lua"), "=parking")()(vh, {ID = ID, random = function(...) return math.random(...) end, n = function(...) return n(...) end, S = S, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), runs = runs, mission = mission,
  hasEconomy = hasEconomy, crash = function() return crash end, offence = scene.offence, put = put, take = take})
load(vh.read_file("wreck.lua"), "=wreck")()(vh, {n = function(...) return n(...) end, S = S, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), KINDS = KINDS, STEP = STEP, ev = function() return ev end,
  finish = finish, mark = mark, hold = hold, driverOf = driverOf, dist = dist, pos = pos, alive = alive, there = there, onFoot = onFoot, isCop = isCop, random = function(...) return math.random(...) end,
  letOut = function(p, wreck)                     -- they walk away; whoever still sits in the wreck gets out first
    if not alive(p) then return end
    if carOf(p) == wreck then n("TASK::TASK_LEAVE_ANY_VEHICLE", p, 0, 0) vh.after(4000, function() if alive(p) and onFoot(p) then release(p) end end) else release(p) end
  end})
after = load(vh.read_file("after.lua"), "=after")()(vh, {ID = ID, S = S, cfg = setmetatable({}, {__index = function(_, k) return cfg[k] end}), runs = runs, hasEconomy = hasEconomy, put = put, charge = charge, take = take, random = function(...) return math.random(...) end})
whoTurn()

-- ---------------------------------------------------------------------------------------------------- pages
local names = {}
for i, m in ipairs(MANNERS) do names[i] = m[1] end
local page = vh.page("City traffic")
page:section("Status")
page:status("Right now", function()
  if crash then return crash.mine and "You hit a car: $" .. crash.cost or "The other driver owes you $" .. crash.cost end
  if dent then return "You damaged a parked car: $" .. dent.cost end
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
page:status("Whoever you hit", function() return after.text() end)
page:help("A day later they write to you. In the phone's Contacts you can make it good.")
page:status("Insurance pays", function() local car = atWheel(); if not hasEconomy() then return "without Economy nobody does" end return not car and "sit in your car to see it" or covers(car) and "yes, for this car" or "no, not for this car" end)
page:status("Accidents / settled / drove off", function() return moods.crashes .. " / " .. moods.paid .. " / " .. moods.ran end)
local a = page:settings({
  {id = "manners", label = "Manners in this city", section = "Settings", options = names, default = 2, help = "How polite the drivers are. The same driver flashed again gets angrier every time."},
  {id = "rage", label = "Drivers can get angry", default = true, help = "They chase you or get out to talk about it."},
  {id = "blocked", label = "Drivers mind when I am in the way", default = true, help = "Creep along in front of somebody: they flash at you, then pass or lose their temper."},
  {id = "nature", label = "Every driver has a nature", default = true, help = "In testing. Some are calm and wait long behind you, a few are hot-headed and lose their temper soon. The same driver stays the same."},
  {id = "caution", label = "Slowly past an accident", default = false, help = "In testing, not seen in the game yet. Cars slow down before an accident or a place the police closed off, and drive on behind it."},
  {id = "patience", label = "Patience at a light", default = false, help = "In testing, not seen in the game yet. You stand at a light or in a queue: whoever is behind you waits instead of passing you, 40 s at most."},
  {id = "queue", label = "Cars wait behind me", default = false, help = "In testing, not seen in the game yet. At a red light, a stop sign, a closed crossing or behind a car that stands, the drivers behind you wait: they do not honk and do not pull out. 40 s at most, 20 s where the game does not tell why you stand. Not while you are wanted, not in a mission."},
  {id = "crashes", label = "Accidents have to be settled", default = true, help = "The driver you hit gets out. Stand by them for 2 s to pay; with the Economy mod your insurance takes most of it. Driving off may cost more. Never while you are wanted."},
  {id = "talk", label = "Talk after an accident", default = true, help = "The other driver asks who pays. Pay on the spot, report it to the insurance, argue, or ask somebody who saw it. Off: standing by them for 2 s pays."},
  {id = "rescue", label = "Ambulance and police at an accident", default = true, help = "In testing. After a hard crash, or when you hit somebody, an ambulance and a patrol car drive up. Needs City services with experimental spawning; without it a passer-by looks after them."},
  {id = "victims", label = "Hitting somebody has consequences", default = true, help = "Get out and stand next to them for 4 s: you pay the doctor, with the Economy mod your car insurance takes most of it. Drive off, and it is a hit and run."},
  {id = "days", label = "They write to me afterwards", default = true, help = "A day later: thanks from the hospital when you stayed, a lawyer's letter when you drove off and somebody noted your plate."},
  {id = "parked", label = "Parked cars I hit", default = true, help = "In testing. Hit a parked car hard, and you can leave a note under its wiper and pay for it. Drive on with people near, and the owner and the police write to you a day later."},
  {id = "storm", label = "Nobody quarrels in a storm", default = true, help = "In testing. While a storm is over the city, a scratch is no accident and nobody loses their temper."},
  {id = "siren", label = "Cars make way for my siren", default = true},
  {id = "horn_own", label = "They hear my horn", default = true, help = "In testing. Honk at a slow car ahead of you: it reacts as to your lights. Not seen in the game yet."},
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
page:info("Uses the drivers who are already there. Nothing in the game lets another driver honk on demand, so they flash their lights at you.")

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
  if mission() then return vh.notify("Not during a mission") end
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
  {id = "every", label = "One about every", min = 0.5, max = 30, step = 0.5, default = 10, unit = "min", help = "Never at work, right after an arrest or a load, or beside something else that happens."},
  {id = "limit", label = "Time you have", min = 30, max = 240, step = 10, default = 90, unit = "s"},
  {id = "pay", label = "Reward", min = 25, max = 300, step = 25, default = 100, unit = "%", help = "100 % is $60 to $550, through the game's own pay-in. Your reputation from Street life changes it too."},
  {id = "traps", label = "Chance that it is a trap", min = 0, max = 50, step = 5, default = 10, unit = "%", help = "A broken-down car or a hitchhiker with bad intentions. 0 switches it off."},
  {id = "ev_breakdown", label = "Broken-down cars", section = "Which ones", default = true},
  {id = "ev_rage", label = "Road rage", default = true},
  {id = "ev_hitch", label = "Hitchhikers", default = true},
  {id = "ev_thief", label = "Car thieves", default = true},
  {id = "ev_wreck", label = "Accidents of others", default = true},
}, function(id) if id == "every" then schedule() end end)
cfg = setmetatable({}, {__index = function(_, k) local v = a[k]; if v == nil then v = b[k] end; return v end})
