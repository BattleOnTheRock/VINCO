-- Speed records: your best top speed, 0-100 kph (0-60 mph) time, quarter mile, braking distance and longest jump,
-- kept per vehicle model and overall. A short note when you beat one. Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you
-- switch it on in MODS > Library. Untested in game.
-- Since 0.4.0: the best of each class (the game names no class to a mod, so its own estimate of the top speed decides: C, B, A, S), the best
-- top speed of each street, medals measured against what the game expects of the car, a task a day, a comparison before and after a rebuild,
-- and the duel at the lights: the car beside you drives off with you, over 300 m, for a stake. Only the duel changes something in the game: the
-- other driver gets a task, and drives on as they like afterwards.

local best = vh.store.get("best", {top = 0, sprint = 0, air = 0})
local perModel = vh.store.get("models", {})
local run = {}      -- {car, model, startAt, inAirAt, airFrom}
local nextTick = 0
local cfg           -- the page's settings

local function n(name, ...) return vh.native(name, ...) end
local function kmh(car) return n("ENTITY::GET_ENTITY_SPEED", car) * 3.6 end
-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
-- Speeds are kept in kph and shown in the menu's units; the sprint is 0-100 kph or 0-60 mph, each its own record.
local function speedText(k) return imperial() and string.format("%d mph", math.floor(k * 0.621371 + 0.5)) or string.format("%d kph", k) end
local SPRINTS = {{to = 100, key = "sprint", label = "0-100 kph"}, {to = 96.5606, key = "sprint60", label = "0-60 mph"}}      -- asked ten times a second: no new table each time
local function sprint() return SPRINTS[imperial() and 2 or 1] end
-- At the wheel: a record is yours only when you drive. False when somebody else sits in the driver's seat: a taxi, a friend, a train.
local function wheel(me, car)
  local d = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1)
  return d == nil or d == 0 or d == me
end
best.sprint60 = best.sprint60 or 0
best.quarter, best.brake = best.quarter or 0, best.brake or 0
local QUARTER = 402.336   -- metres
local DRIVES = {calm = 786603, rush = 1074528293}      -- how somebody drives: by the rules; past the others and red lights
local function lengthText(d) return imperial() and string.format("%d ft", math.floor(d * 3.28084 + 0.5)) or string.format("%.1f m", d) end
local function save() vh.store.set("best", best); vh.store.set("models", perModel) end
local function nameOf(model) return (vh.model_name(model)) or "this vehicle" end

local attempt                      -- further down: medals, the task of the day, the comparison
local function record(kind, value, better, fmt, show)
  attempt(kind, value, better)
  local key = tostring(run.model)
  perModel[key] = perModel[key] or {}
  local m = perModel[key]
  if not m[kind] or better(value, m[kind]) then
    m[kind] = value
    local overall = best[kind] == 0 or better(value, best[kind])
    if overall then best[kind] = value end
    save()
    if cfg.tell then vh.notify(string.format("Record%s: " .. fmt .. " (%s)", overall and " (overall)" or "", show and show(value) or value, nameOf(run.model))) end
  end
end
local higher = function(a, b) return a > b end
local lower = function(a, b) return a < b end

-- ---------------------------------------------------------------------------------------------------- classes, medals, comparison
local CLASSES = {{"S", 70}, {"A", 58}, {"B", 48}, {"C", 0}}      -- from this estimated top speed on, m/s
local classes = vh.store.get("classes", {})                    -- class -> kind -> {value, name}
local streets = vh.store.get("streets", {})                    -- {{road, kph, name}, ...}, the fastest first
local medals = vh.store.get("medals", {gold = 0, silver = 0, bronze = 0})
local before = vh.store.get("before", {})                      -- model -> {was = {kind = value}, now = {kind = value}}
local estimates = {}                                           -- model -> m/s
local function estimate(car, model)                            -- what the game expects of it; nil: it does not say
  if not model then return end                                 -- the game does not name it (2026-12-26: the row "Class" stopped the mod here)
  if estimates[model] == nil then
    local v = tonumber(n("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", car)) or 0
    estimates[model] = v > 5 and v < 200 and v or false
    vh.log(string.format("speed records: %s, estimated top speed %.1f m/s", nameOf(model), v))
  end
  return estimates[model] or nil
end
local function classOf(car, model)
  local v = estimate(car, model)
  if not v then return end
  for _, c in ipairs(CLASSES) do if v >= c[2] then return c[1] end end
end
local MEDALS = {{0.95, "gold"}, {0.82, "silver"}, {0.68, "bronze"}}
local newsAt = 0
local function medalOf(kind, value, est)                       -- 1 is all the game expects: its top speed, and what a car of that top speed should need
  local part
  if kind == "top" then part = value / 3.6 / est
  elseif kind == "sprint" or kind == "sprint60" then part = (kind == "sprint" and 27.8 or 26.8) / (0.115 * est) / value
  elseif kind == "quarter" then part = QUARTER / (0.5 * est) / value end
  for _, m in ipairs(MEDALS) do if part and part >= m[1] then return m[2] end end
end
local RANK = {bronze = 1, silver = 2, gold = 3}
local MEDAL_WORDS = {gold = "Gold medal: %s (%s)", silver = "Silver medal: %s (%s)", bronze = "Bronze medal: %s (%s)"}
local today
attempt = function(kind, value, better)                        -- every run that was measured, a record or not
  local key, name = tostring(run.model), nameOf(run.model)
  local class = classOf(run.car, run.model)
  if class then
    classes[class] = classes[class] or {}
    local c = classes[class][kind]
    if not c or better(value, c[1]) then classes[class][kind] = {value, name}; vh.store.set("classes", classes) end
  end
  local est = estimates[run.model]
  local medal = est and medalOf(kind, value, est)
  perModel[key] = perModel[key] or {}
  local have = perModel[key].medals or {}
  if medal and RANK[medal] > (RANK[have[kind]] or 0) then
    if have[kind] then medals[have[kind]] = math.max(0, medals[have[kind]] - 1) end
    have[kind], perModel[key].medals, medals[medal] = medal, have, medals[medal] + 1
    save() vh.store.set("medals", medals)
    if cfg.medals then vh.notify(string.format(MEDAL_WORDS[medal], ({top = "top speed", sprint = "sprint", sprint60 = "sprint", quarter = "quarter mile"})[kind], name)) end
    if medal == "gold" and vh.ticks() >= newsAt then      -- a line for the paper (City news), one in five minutes: a drive can bring three golds
      newsAt = vh.ticks() + 300000
      vh.emit("news", {text = string.format("Somebody got everything out of a %s on the open road", name), kind = "sport", from = "speed-records"})
    end
  end
  local b = before[key]
  if b and (not b.now[kind] or better(value, b.now[kind])) then b.now[kind] = value; vh.store.set("before", before) end
  today(kind, value)
end
local function compare()                                       -- the row: what the rebuild has brought
  local b = run.car and before[tostring(run.model)]
  if not b then return "nothing remembered" end
  local out = {}
  for _, k in ipairs({{"top", "top speed"}, {sprint().key, "sprint"}, {"quarter", "quarter mile"}}) do
    local was, now = b.was[k[1]], b.now[k[1]]
    if was and now then
      out[#out + 1] = k[2] .. ": " .. (k[1] == "top" and string.format("%+d", math.floor((now - was) * (imperial() and 0.621371 or 1) + 0.5)) or string.format("%+.1f s", now - was))
    end
  end
  return #out > 0 and table.concat(out, "  ·  ") or "drive it again now"
end
local function remember()
  if not run.car then return vh.notify("Speed records: get into the car first") end
  local key, was = tostring(run.model), {}
  for k, v in pairs(perModel[key] or {}) do if type(v) == "number" then was[k] = v end end
  if not next(was) then return vh.notify("Speed records: drive it first, there is nothing to compare yet") end
  before[key] = {was = was, now = {}}
  vh.store.set("before", before)
  vh.notify("Speed records: remembered. Rebuild the car, then drive it again")
end

-- ---------------------------------------------------------------------------------------------------- streets
local here = {}                                                -- {road, top, at}
local function leaveStreet()
  if here.road and here.top >= 60 then
    local e, i
    for k, s in ipairs(streets) do if s[1] == here.road then e, i = s, k end end
    local v = math.floor(here.top)
    if not e or v > e[2] then
      if i then table.remove(streets, i) end
      streets[#streets + 1] = {here.road, v, nameOf(here.model)}
      table.sort(streets, function(a, b) return a[2] > b[2] end)
      while #streets > 40 do table.remove(streets) end
      vh.store.set("streets", streets)
      if cfg.tell and e then vh.notify(string.format("Fastest on %s: %s", here.road, speedText(v))) end
    end
  end
  here = {}
end
local function onStreet(me, v, now)
  if not cfg.roads or not vh.has("street") then return end
  if v < 2 and here.road then leaveStreet() end                -- standing: that was it here
  if now >= (here.at or 0) then
    local p = n("ENTITY::GET_ENTITY_COORDS", me, true)
    local road = p and vh.street(p)
    if road ~= here.road then leaveStreet(); here = {road = road, top = 0, model = run.model} end
    here.at = now + 1000
  end
  if here.road and v > here.top then here.top = v end
end

-- ---------------------------------------------------------------------------------------------------- the task of the day
local TASKS = {                                                -- need: what it takes with a car the game expects e m/s of
  {kind = "top", need = function(e) return math.floor(e * 3.6 * 0.85) end, text = function(x) return "Reach " .. speedText(x) end, ok = function(v, x) return v >= x end},
  {kind = "air", need = function() return 1.8 end, text = function(x) return string.format("Stay %.1f s in the air", x) end, ok = function(v, x) return v >= x end},
  {kind = "sprint", need = function(e) return math.floor(27.8 / (0.115 * e) / 0.8 * 10 + 0.5) / 10 end, text = function(x) return string.format("%s in %.1f s", sprint().label, x) end, ok = function(v, x) return v <= x end},
  {kind = "quarter", need = function(e) return math.floor(QUARTER / (0.5 * e) / 0.8 * 10 + 0.5) / 10 end, text = function(x) return string.format("Quarter mile in %.1f s", x) end, ok = function(v, x) return v <= x end},
  {kind = "brake", need = function() return 45 end, text = function(x) return "Stop within " .. lengthText(x) end, ok = function(v, x) return v <= x end},
}
local daily = vh.store.get("daily", {day = 0, done = 0, row = 0})      -- day: of the last one done; row: days one after the other
local function dayNumber()                                    -- days since a fixed one, without a gap at the end of a month
  local y, m, d = n("CLOCK::GET_CLOCK_YEAR") or 0, (n("CLOCK::GET_CLOCK_MONTH") or 0) + 1, n("CLOCK::GET_CLOCK_DAY_OF_MONTH") or 1
  if m <= 2 then y = y - 1 end                                 -- the game counts months from 0
  local era = y // 400
  local yoe = y - era * 400
  return era * 146097 + yoe * 365 + yoe // 4 - yoe // 100 + (153 * (m + (m > 2 and -3 or 9)) + 2) // 5 + d - 1
end
local function taskOf(day) return TASKS[day % #TASKS + 1] end
today = function(kind, value)
  if not cfg.daily then return end
  local day = dayNumber()
  local t = taskOf(day)
  if daily.day == day or t.kind ~= (kind == "sprint60" and "sprint" or kind) then return end
  local need = t.need(estimates[run.model] or 50)
  if not t.ok(value, need) then return end
  daily.row = daily.day == day - 1 and daily.row + 1 or 1
  daily.day, daily.done = day, daily.done + 1
  vh.store.set("daily", daily)
  vh.notify(string.format("Task of the day done: %s. %d in a row", t.text(need), daily.row))
end

-- The drag strip: 3, 2, 1, go - then the quarter mile runs, with the clock on the screen. Moving early counts as a jump start.
local drag                -- {go, state, best}
local duel                -- further down: the duel at the lights
local function startDrag()
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then return vh.notify("Drag run: get into a vehicle first") end
  if not wheel(me, car) then return vh.notify("Drag run: you are not at the wheel") end
  if duel then return end
  if kmh(car) > 2 then return vh.notify("Drag run: stand still first") end
  drag = {go = vh.ticks() + 3000 + math.random(0, 1500), car = car, m = 0}
end
local function dragStep(now)
  local me = n("PLAYER::PLAYER_PED_ID")
  if not me or n("PED::GET_VEHICLE_PED_IS_USING", me, false) ~= drag.car then drag = nil; return end
  local v = n("ENTITY::GET_ENTITY_SPEED", drag.car)
  if now < drag.go then
    if v > 1 then drag = nil; return vh.notify("Drag run: jump start - try again") end
    local left = drag.go - now
    vh.draw_text(left > 3000 and "READY" or tostring(math.ceil(left / 1000)), 0.5, 0.36, 0.08, 0xFFD65AFF, 1)
    return
  end
  if now - drag.go < 900 then vh.draw_text("GO!", 0.5, 0.36, 0.09, 0x57E2A5FF, 1) end
  if not drag.react and v > 1 then drag.react = (now - drag.go) / 1000 end
  drag.m = drag.m + v * math.min(0.5, (now - (drag.last or now)) / 1000)
  drag.last = now
  local t = (now - drag.go) / 1000
  vh.task_line("drag", {left = "Drag run", mid = string.format("%.1f s", t), right = string.format("%d %%", math.floor(100 * drag.m / QUARTER)), progress = math.min(1, drag.m / QUARTER)})
  if drag.m >= QUARTER then
    local best = vh.store.get("drag", 0)
    local better = best == 0 or t < best
    if better then vh.store.set("drag", t) end
    vh.notify(string.format("Drag run: %.2f s, %s at the line, reaction %.2f s%s", t, speedText(math.floor(v * 3.6)), drag.react or 0, better and " - your best!" or ""))
    drag = nil
  elseif t > 60 then drag = nil; vh.notify("Drag run: called off") end
end

-- ---------------------------------------------------------------------------------------------------- the duel at the lights
local DUEL = 300                                               -- metres
local STAKES = {0, 100, 500, 1000, 2000}
-- duel = {car, them, ped, go, from, m, stake, state = ask, count or run, name, since}
local duels = vh.store.get("duels", {won = 0, lost = 0})
local owed = vh.store.get("owed", 0)                           -- won, and the wallet had no room for it
local function forward(car) local h = n("ENTITY::GET_ENTITY_HEADING", car); return -math.sin(h), math.cos(h) end      -- radians
local function pay()
  if owed < 1 then return end
  vh.after(0, function()
    local part = math.min(5000, owed)
    if part < 1 then return end
    local ok, why = vh.cash_add(part)
    if ok then owed = owed - part; vh.store.set("owed", owed)
    else vh.notify("Duel: your $" .. owed .. " are kept for you. " .. tostring(why)) end
  end)
end
local function beside(me, car)                                 -- the driver next to you: same way, one lane away, both standing
  local p = n("ENTITY::GET_ENTITY_COORDS", car, true)
  local fx, fy = forward(car)
  for _, v in ipairs(vh.nearby_vehicles(12, 8)) do
    if v ~= car then
      local q = n("ENTITY::GET_ENTITY_COORDS", v, true)
      local dx, dy = q.x - p.x, q.y - p.y
      local on, side = dx * fx + dy * fy, math.abs(dx * fy - dy * fx)
      local gx, gy = forward(v)
      local ped = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
      -- nobody of the story, and nobody a mission or another mod has put there: their task would be taken from them
      if ped and ped ~= 0 and ped ~= me and math.abs(on) < 5 and side > 1.5 and side < 7 and fx * gx + fy * gy > 0.94 and n("ENTITY::GET_ENTITY_SPEED", v) < 1
        and not n("ENTITY::IS_ENTITY_DEAD", ped) and not (vh.has("story_person") and vh.story_person(ped))
        and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", v) and not n("ENTITY::IS_ENTITY_A_MISSION_ENTITY", ped) then return v, ped end
    end
  end
end
-- For as long as the duel lasts the game clears neither of the two away. The car first: the menu calls a car one of the story as soon as a mod
-- holds the driver.
local function claim(d)
  local ok, why = vh.adopt(d.them)
  if not ok then return false, why end
  ok, why = vh.adopt(d.ped)
  if not ok then vh.release(d.them) return false, why end
  d.held = true
  return true
end
local function handBack(d)                                     -- they drive on as they like, and are the game's own again
  if d.state == "run" and n("ENTITY::DOES_ENTITY_EXIST", d.ped) and n("ENTITY::DOES_ENTITY_EXIST", d.them) then
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", d.ped, false)
    n("TASK::TASK_VEHICLE_DRIVE_WANDER", d.ped, d.them, 14.0, DRIVES.calm, false)
  end
  if d.held then d.held = nil vh.release(d.ped) vh.release(d.them) end      -- also of who is gone: the menu holds 64 for a mod and no more
end
-- Three duels for money a day at most are won, and a new day has to be lived: 75 minutes of play. Then it is for honour.
local MOST, LIVED = 3, 4500
local won = vh.store.get("won_today", {day = -1, count = 0})
local lived = tonumber(vh.store.get("won_lived", LIVED)) or LIVED
-- once a minute, not every 20 s: each write of the store alone is a write to the disk
vh.every(60000, function() if lived < LIVED and not vh.paused() then lived = lived + 60; vh.store.set("won_lived", lived) end end)
local function wonToday()
  local day = n("CLOCK::GET_CLOCK_DAY_OF_MONTH")
  if won.day ~= day and lived >= LIVED then won, lived = {day = day, count = 0}, 0; vh.store.set("won_today", won); vh.store.set("won_lived", 0) end
  return won.count
end
-- The stake lies in the store while it is out: a save from the middle of a duel would swallow it. It comes back when the wallet is the one it
-- was taken from; an older save has it in the wallet already.
local away = vh.store.get("away", nil)                         -- character -> {sum, cash = the wallet without it}
if type(away) ~= "table" then away = {} end
local function who() local p = n("PLAYER::PLAYER_PED_ID"); return string.format("%X", p and vh.model_key(p) or 0) end      -- Jason or Lucia
local function out(k, a) away[k] = a; vh.store.set("away", away) end
local function lookBack(tries)                                 -- a new start, a load, another body: was one still out?
  local k = who()
  local a, cash = away[k], vh.cash()
  local sum = type(a) == "table" and math.tointeger(tonumber(a.sum))
  if duel or not sum then return end
  if not cash then if tries < 5 then vh.after(3000, function() lookBack(tries + 1) end) end return end
  out(k)
  if cash ~= a.cash then return vh.log("speed records: a stake was out, but this wallet is another one: it has it already") end
  owed = owed + sum
  vh.store.set("owed", owed)
  vh.emit("untaxed", {amount = sum, what = "a stake"})
  vh.notify("Duel: called off, your stake comes back")
  pay()
end
vh.after(6000, function() lookBack(1) end)
vh.on("player_spawned", function() vh.after(3000, function() lookBack(1) end) end)
local function duelOver(how)                                   -- won, lost, void: nobody's fault, the stake comes back
  local d = duel
  duel = nil
  if how == "void" and d.stake > 0 and n("PLAYER::PLAYER_PED_ID") ~= d.me then      -- a load, an arrest, the other one of the two: the wallet tells
    handBack(d)
    return vh.after(3000, function() lookBack(1) end)
  end
  if d.stake > 0 then out(d.who) end
  handBack(d)
  if how == "won" then
    duels.won = duels.won + 1
    if d.stake > 0 then
      wonToday()
      won.count = won.count + 1
      vh.store.set("won_today", won)
      owed = owed + 2 * d.stake
      vh.emit("untaxed", {amount = d.stake, what = "a stake"})
      vh.emit("income", {from = "speed-records", what = "Duel at the lights", sum = d.stake, kind = "prize"})
      vh.notify(string.format("Duel: you win $%d", d.stake))
    else vh.notify("Duel: you win") end
  elseif how == "lost" then
    duels.lost = duels.lost + 1
    if d.stake > 0 then vh.emit("expense", {from = "speed-records", what = "a stake", sum = d.stake, free = true}) end
    vh.notify(d.stake > 0 and string.format("Duel: they were faster. Your $%d are gone", d.stake) or "Duel: they were faster")
  else
    owed = owed + d.stake
    if d.stake > 0 then vh.emit("untaxed", {amount = d.stake, what = "a stake"}) end
    vh.notify(d.stake > 0 and "Duel: called off, your stake comes back" or "Duel: called off")
  end
  vh.store.set("duels", duels) vh.store.set("owed", owed)
  if how ~= "lost" then pay() end
end
local function startDuel()
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then return vh.notify("Duel: get into a car first") end
  if not wheel(me, car) then return vh.notify("Duel: you are not at the wheel") end
  if duel or drag then return end
  if vh.has("mission") and vh.mission() then return vh.notify("Duel: not during a mission") end
  if n("ENTITY::GET_ENTITY_SPEED", car) > 1 then return vh.notify("Duel: stand still beside them, at the lights for example") end
  local them, ped = beside(me, car)
  if not them then return vh.notify("Duel: nobody stands beside you who looks the same way") end
  local name = nameOf(vh.model_key(them))
  local a, b = estimate(car, vh.model_key(car)) or 50, estimate(them, vh.model_key(them)) or 50
  local stake = STAKES[cfg.stake] or 0
  if stake > 0 and wonToday() >= MOST then stake = 0; vh.notify("Duel: you have won three stakes today, nobody bets against you any more. For honour") end
  if b < 38 or math.random() > (b >= a * 0.95 and 0.9 or b >= a * 0.8 and 0.6 or 0.35) then return vh.notify("Duel: the driver beside you only shakes the head") end
  local d = {car = car, them = them, ped = ped, stake = 0, state = "ask", name = name, since = vh.ticks()}
  duel = d
  vh.call{name = name, text = stake > 0 and string.format("To the end of the road, for $%d. Do you dare?", stake) or "To the end of the road. Do you dare?", yes = "Go", no = "Not today", seconds = 15, on_answer = function(id)
    if duel ~= d then return end
    if id ~= "yes" then duel = nil return end
    vh.after(0, function()
      local ours, no = claim(d)
      if not ours then
        if duel == d then duel = nil end
        vh.log("speed records: no duel, the menu does not give us the other driver: " .. tostring(no))
        return vh.notify("Duel: " .. (no == "story" and "not this driver, the story needs them" or (no == "mission" or no == "taken") and "not this driver, they have something else to do"
          or no == "gone" and "the driver beside you has driven off" or "nobody more can be held now - try again in a moment"))
      end
      if stake > 0 then
        local ok, why = vh.cash_take(stake)
        if not ok then handBack(d) if duel == d then duel = nil end return vh.notify("Duel: no stake, no race. " .. tostring(why)) end
        vh.emit("untaxed", {amount = -stake, what = "a stake"})      -- it comes back, or it is lost
      end
      if duel ~= d then handBack(d) owed = owed + stake; vh.emit("untaxed", {amount = stake, what = "a stake"}); vh.store.set("owed", owed) return pay() end
      d.stake, d.state, d.go, d.m = stake, "count", vh.ticks() + 3000, 0
      d.me, d.who = n("PLAYER::PLAYER_PED_ID"), who()
      if stake > 0 then out(d.who, {sum = stake, cash = vh.cash()}) end
      d.from = n("ENTITY::GET_ENTITY_COORDS", them, true)
    end)
  end}
end
local function duelStep(now)
  local d = duel
  if d.state == "ask" then if now - d.since > 20000 then duel = nil end return end
  local me = n("PLAYER::PLAYER_PED_ID")
  if me ~= d.me then return duelOver("void") end
  if now >= (d.lookAt or 0) then                               -- a mission begins: the other driver is let go at once, the stake comes back
    d.lookAt = now + 500
    if vh.has("mission") and vh.mission() == true then return duelOver("void") end
  end
  if not n("ENTITY::DOES_ENTITY_EXIST", d.them) or not n("ENTITY::DOES_ENTITY_EXIST", d.ped) or n("ENTITY::IS_ENTITY_DEAD", d.ped) or n("PED::GET_VEHICLE_PED_IS_USING", d.ped, false) ~= d.them then return duelOver("void") end
  if not me or n("PED::GET_VEHICLE_PED_IS_USING", me, false) ~= d.car then return duelOver(d.state == "run" and "lost" or "void") end
  local v = n("ENTITY::GET_ENTITY_SPEED", d.car)
  local a = away[d.who]
  if a and vh.cash() ~= a.cash then a.cash = vh.cash(); out(d.who, a) end
  if d.state == "count" then
    local left = d.go - now
    if left > 0 then
      if v > 1.5 then vh.notify("Duel: too early") return duelOver("void") end
      return vh.draw_text(tostring(math.ceil(left / 1000)), 0.5, 0.36, 0.08, 0xFFD65AFF, 1)
    end
    d.state = "run"
    local fx, fy = forward(d.them)
    local to = {x = d.from.x + fx * (DUEL + 60), y = d.from.y + fy * (DUEL + 60), z = d.from.z}
    local road = vh.has("road_near") and vh.road_near(to)
    if road and (road.x - to.x) ^ 2 + (road.y - to.y) ^ 2 < 60 ^ 2 then to = {x = road.x, y = road.y, z = road.z} end
    n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", d.ped, true)
    n("TASK::TASK_VEHICLE_DRIVE_TO_COORD", d.ped, d.them, to, (estimate(d.them, vh.model_key(d.them)) or 45) * 0.9, 0, 0, DRIVES.rush, 6.0, 0.0)
    vh.log("speed records: duel against " .. d.name)
  end
  if now - d.go < 900 then vh.draw_text("GO!", 0.5, 0.36, 0.09, 0x57E2A5FF, 1) end
  d.m = d.m + v * math.min(0.5, (now - (d.last or now)) / 1000)
  d.last = now
  local q = n("ENTITY::GET_ENTITY_COORDS", d.them, true)
  local theirs = math.sqrt((q.x - d.from.x) ^ 2 + (q.y - d.from.y) ^ 2)
  vh.task_line("duel", {left = "Duel", mid = string.format("%.1f s", (now - d.go) / 1000), right = string.format(imperial() and "%+d yd" or "%+d m", math.floor((d.m - theirs) * (imperial() and 1.0936 or 1) + 0.5)), progress = math.min(1, d.m / DUEL)})
  if d.m >= DUEL then return duelOver("won") elseif theirs >= DUEL then return duelOver("lost") elseif now - d.go > 45000 then return duelOver(d.m > theirs and "won" or "void") end
end
-- Not your fault: the stake is kept for you. When the mod ends because of another save (why), the wallet and the store are that one's already:
-- nothing is booked, and what its own store says is out comes back with the next start (lookBack).
local function off(why)
  if not duel or duel.state == "ask" then return end
  if why ~= "load" and why ~= "undo" and why ~= "fresh" then
    owed = owed + duel.stake
    if duel.stake > 0 then out(duel.who) end
    vh.store.set("owed", owed)
  end
  handBack(duel)
end
vh.on_stop(function(why) off(why) end)

vh.on_frame(function()
  local now = vh.ticks()
  if drag then dragStep(now) end
  if duel then duelStep(now) end
  if now < nextTick then return end
  nextTick = now + 100
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  if not car then
    if run.car then leaveStreet() end
    run = {}
    return
  end
  if run.car ~= car then run = {car = car, model = vh.model_key(car), top = 0} end
  if now >= (run.seatAt or 0) then run.seatAt, run.rides = now + 2000, not wheel(me, car) end
  if run.rides or not run.model then                           -- somebody else drives, or the game does not say what it is: nothing is measured
    if here.road then leaveStreet() end
    run.top, run.startAt, run.quarterAt, run.brakeM, run.airFrom, run.lastV, run.lastAt = 0, nil, nil, nil, nil, nil, nil
    return
  end
  local v = kmh(car)
  onStreet(me, v, now)
  if v > run.top + 0.5 then run.top = v elseif run.top > 30 and v < run.top - 10 then
    record("top", math.floor(run.top), higher, "top speed %s", speedText); run.top = v
  end
  -- the sprint: from standing (below 2 kph) to 100 kph, or 60 mph
  local s = sprint()
  if v < 2 then run.startAt = now elseif run.startAt and v >= s.to then
    local at, was = run.lastAt, run.lastV                      -- the moment between two looks at which it was reached
    at = at and was and was < s.to and at >= run.startAt and at + (now - at) * (s.to - was) / (v - was) or now
    record(s.key, (at - run.startAt) / 1000, lower, s.label .. " in %.1f s"); run.startAt = nil
  end
  -- distance since the last look: the quarter mile from standing, the braking distance from 100 kph (60 mph)
  local dt = math.min(0.5, (now - (run.lastAt or now)) / 1000)
  run.lastAt = now
  local metres = v / 3.6 * dt
  if v < 2 then run.quarterAt, run.quarterM = now, 0
  elseif run.quarterAt then
    run.quarterM = run.quarterM + metres
    if run.quarterM >= QUARTER then record("quarter", (now - math.min(dt, (run.quarterM - QUARTER) / (v / 3.6)) * 1000 - run.quarterAt) / 1000, lower, "quarter mile in %.1f s"); run.quarterAt = nil end
  end
  -- a crash is no braking: more than 2 g over the time since the last look
  local crash = run.lastV and dt > 0 and (run.lastV - v) / 3.6 / dt > 20
  run.lastV = v
  if v >= s.to then run.brakeM, run.brakeV = 0, v
  elseif run.brakeM then
    if v > run.brakeV + 1 or crash then run.brakeM = nil          -- on the gas again: no braking test
    else
      run.brakeM, run.brakeV = run.brakeM + metres, v
      if v < 2 then
        if run.brakeM > 15 then record("brake", run.brakeM, lower, "stopped in %s from " .. (imperial() and "60 mph" or "100 kph"), lengthText) end
        run.brakeM = nil
      end
    end
  end
  -- airtime: all wheels off the ground
  if n("ENTITY::IS_ENTITY_IN_AIR", car) then
    run.airFrom = run.airFrom or now
  elseif run.airFrom then
    local t = (now - run.airFrom) / 1000
    run.airFrom = nil
    if t >= 1.0 and t < 15 then record("air", t, higher, "jump %.1f s in the air") end    -- longer is flying: a helicopter or a plane
  end
end)

local function secs(v) return v and v > 0 and string.format("%.1f s", v) or "-" end
local function mine()
  local me = n("PLAYER::PLAYER_PED_ID")
  local car = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  return car, car and (perModel[tostring(vh.model_key(car))] or {})
end
local page = vh.page("Speed records")
page:section("Overall")
page:status("Top speed", function() return best.top > 0 and speedText(best.top) or "-" end)
page:status("Sprint", function() local s = sprint(); return (s.to == 100 and "0-100 kph in " or "0-60 mph in ") .. secs(best[s.key]) end)
page:status("Quarter mile", function() return secs(best.quarter) end)
page:status("Shortest braking distance", function() return best.brake > 0 and lengthText(best.brake) or "-" end)
page:status("Longest jump", function() return secs(best.air) end)
page:status("Best drag run", function() local d = vh.store.get("drag", 0); return d > 0 and string.format("%.2f s", d) or "-" end)
page:section("This vehicle")
page:status("Model", function() local car = mine(); return car and nameOf(vh.model_key(car)) or "Not in a vehicle" end)
page:status("Top speed", function() local _, m = mine(); return m and m.top and speedText(m.top) or "-" end)
page:status("Sprint", function() local _, m = mine(); return m and secs(m[sprint().key]) or "-" end)
page:status("Quarter mile", function() local _, m = mine(); return m and secs(m.quarter) or "-" end)
page:status("Braking distance", function() local _, m = mine(); return m and m.brake and lengthText(m.brake) or "-" end)
page:status("Class", function() local car = mine(); return car and classOf(car, vh.model_key(car)) or "-" end)
page:status("Medals of this vehicle", function()
  local _, m = mine()
  local out = {}
  for _, k in ipairs({{"top", "top speed"}, {sprint().key, "sprint"}, {"quarter", "quarter mile"}}) do if m and m.medals and m.medals[k[1]] then out[#out + 1] = k[2] .. ": " .. m.medals[k[1]] end end
  return #out > 0 and table.concat(out, "  ·  ") or "-"
end)
page:help("Bronze, silver and gold are measured against what the game expects of this car, so a van can win gold as well.")
page:section("Before and after the workshop")
page:action("Remember it as it is now", remember)
page:status("Since then", compare)
page:help("Remember the car, rebuild it in the workshop, drive it again: the row says what it has brought.")
page:section("The best of each class")
local CLASS_NAMES, shown = {"S", "A", "B", "C"}, 1
page:choice("Look at class", CLASS_NAMES, shown, function(i) shown = i end)
for _, r in ipairs({{"Fastest", "top"}, {"Quickest sprint", "sprint"}, {"Quickest quarter mile", "quarter"}, {"Stops soonest", "brake"}, {"Highest flyer", "air"}}) do
  page:status(r[1], function()
    local c = classes[CLASS_NAMES[shown]]
    local e = c and c[r[2] == "sprint" and sprint().key or r[2]]
    return e and (r[2] == "top" and speedText(e[1]) or r[2] == "brake" and lengthText(e[1]) or secs(e[1])) .. ", " .. e[2] or "-"
  end)
end
page:help("S from 252 kph of estimated top speed on, A from 209, B from 173, C below.")
page:section("The fastest streets")
for i = 1, 5 do page:status(i .. ".", function() local s = streets[i]; return s and s[1] .. ": " .. speedText(s[2]) .. ", " .. s[3] or "-" end) end
page:section("Medals and the task of the day")
page:status("Medals", function() return string.format("%d gold, %d silver, %d bronze", medals.gold, medals.silver, medals.bronze) end)
page:status("Today", function()
  if not cfg.daily then return "off" end
  local day = dayNumber()
  local t = taskOf(day)
  return t.text(t.need(run.car and estimate(run.car, run.model) or 50)) .. (daily.day == day and " (done)" or "")
end)
page:status("Tasks done", function() return daily.done .. (daily.row > 1 and daily.day >= dayNumber() - 1 and ", " .. daily.row .. " in a row" or "") end)
page:section("Duel at the lights (in testing)")
page:action("Challenge the car beside you", startDuel)
page:help("Both of you stand still side by side, at the lights for example. 3, 2, 1, and 300 m along the road. Not everybody dares.")
page:status("Duels", function() return duels.won .. " won, " .. duels.lost .. " lost" .. (owed > 0 and ", $" .. owed .. " kept for you" or "") end)
page:action("Collect what is kept", function() if owed > 0 then pay() else vh.notify("Duel: nothing is kept for you") end end)
page:section("Drag run")
page:action("Quarter mile from the lights", startDrag)
page:help("Stand still, close the menu, wait for GO. The clock runs from the green light, so your reaction counts. Moving early is a jump start.")
cfg = page:settings({
  {id = "tell", label = "Tell me when I beat a record", section = "Settings", default = true},
  {id = "medals", label = "Tell me of medals", default = true},
  {id = "roads", label = "Keep the fastest streets", default = true},
  {id = "daily", label = "A task each game day", default = true},
  {id = "stake", label = "Stake of a duel", options = {"Honour", "$100", "$500", "$1,000", "$2,000"}, default = 1},
})
page:action("Forget all records", function()
  best = {top = 0, sprint = 0, sprint60 = 0, air = 0, quarter = 0, brake = 0}; perModel = {}; save(); vh.store.set("drag", 0)
  classes, streets, before, medals = {}, {}, {}, {gold = 0, silver = 0, bronze = 0}
  for k, v in pairs({classes = classes, streets = streets, before = before, medals = medals}) do vh.store.set(k, v) end
  vh.notify("Speed records: all forgotten")
end)
page:section("Keys")
page:key("drag", "Drag run", nil, startDrag)
page:key("duel", "Challenge the car beside you", nil, startDuel)
