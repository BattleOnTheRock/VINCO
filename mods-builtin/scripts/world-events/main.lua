-- World events: small things happen in the street near you every few minutes, with people who are already there
-- (nothing is spawned): a purse snatcher runs off, a car breaks down, two people start a fight, a driver gets out and
-- comes at you, a mugger wants your cash, a hitchhiker needs a ride, a car thief races off, someone lost a wallet. Help and get a small reward through the game's own pay-in (vh.cash_add). Each event lasts at most 90 s
-- and lets its people go again. Never while you are wanted, in a vehicle chase or with the menu open. Built-in mod of
-- VINCO (MIT), off until you switch it on in MODS > Built-in. A first step: bigger events (a survival arena, police that
-- remember you, camping) follow later. In testing.

local cfg = vh.store.get("cfg", {often = 2, kinds = {}})
local ALL = {{"snatch", "Purse snatchers"}, {"breakdown", "Broken-down cars"}, {"fight", "Street fights"}, {"rage", "Road rage"},
             {"mugger", "Muggers"}, {"hitch", "Hitchhikers"}, {"thief", "Car thieves"}, {"wallet", "Lost wallets"}}
for _, k in ipairs(ALL) do if cfg.kinds[k[1]] == nil then cfg.kinds[k[1]] = true end end  -- new kinds start on
local stats = vh.store.get("stats", {done = 0, earned = 0})
local GAPS = {{240, 420}, {120, 240}, {60, 120}}   -- seconds between events: Rare, Normal, Often
local LIMIT = 90000
local ev, nextAt, menuOpen = nil, 0, false

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function dist(a, b) local dx, dy, dz = a.x - b.x, a.y - b.y, a.z - b.z; return math.sqrt(dx * dx + dy * dy + dz * dz) end
local function alive(e) return e and n("ENTITY::DOES_ENTITY_EXIST", e) and not n("ENTITY::IS_ENTITY_DEAD", e) end
local function schedule()
  local g = GAPS[cfg.often] or GAPS[2]
  nextAt = vh.ticks() + math.random(g[1], g[2]) * 1000
end
local function release(p)
  if not alive(p) then return end
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, false)
  n("PED::SET_PED_KEEP_TASK", p, false)
  n("TASK::CLEAR_PED_TASKS", p, false, false)
  n("TASK::TASK_WANDER_STANDARD", p, 10.0, 0)
end
local function finish(text, reward)
  if not ev then return end
  for _, m in ipairs(ev.marks or {}) do vh.marker_remove(m) end
  for _, p in ipairs(ev.people or {}) do release(p) end
  ev = nil
  schedule()
  if reward and reward > 0 then
    local ok, why = vh.cash_add(reward)
    if ok then stats.done = stats.done + 1; stats.earned = stats.earned + reward; vh.store.set("stats", stats) end
    vh.notify(text .. (ok and string.format(" - $%d", reward) or (" (not paid: " .. tostring(why) .. ")")))
  elseif text then
    vh.notify(text)
  end
end
local function hold(p)
  n("PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS", p, true)
  n("PED::SET_PED_KEEP_TASK", p, true)
end
local function mark(e, style)
  local id = vh.marker_add_for(e, style or "objective")
  if id then table.insert(ev.marks, id) end
end
local function onFoot(p) return n("PED::IS_PED_ON_FOOT", p) end
local function candidates()
  local out = {}
  for _, p in ipairs(vh.nearby_people(60, 24)) do
    if n("PED::IS_PED_HUMAN", p) and onFoot(p) and not n("PED::IS_PED_IN_COMBAT", p, me()) then table.insert(out, p) end
  end
  return out
end

-- ---------------------------------------------------------------------------------------------------- the events
local KINDS = {}
KINDS.snatch = function()
  local list = candidates()
  if #list < 2 then return false end
  local victim, thief = list[1], list[#list]
  if dist(pos(thief), pos(me())) < 15 then return false end
  ev = {kind = "snatch", people = {thief, victim}, marks = {}, line = "A purse snatcher runs - catch them on foot"}
  hold(thief)
  n("TASK::TASK_FLEE_PED", thief, victim, 150, -1)
  mark(thief, "objective")
  if vh.has("marker_colour") then vh.marker_colour(ev.marks[1], "red") end
  return true
end
KINDS.breakdown = function()
  for _, v in ipairs(vh.nearby_vehicles and vh.nearby_vehicles(60, 16) or {}) do
    local driver = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
    if driver and alive(driver) and not n("PED::IS_PED_A_PLAYER", driver) and dist(pos(v), pos(me())) > 15 then
      ev = {kind = "breakdown", car = v, people = {driver}, marks = {}, line = "A car broke down - stand by it for 5 s to help"}
      n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", v, 250.0)
      n("VEHICLE::SET_VEHICLE_ENGINE_ON", v, false, true, true)
      hold(driver)
      n("TASK::TASK_LEAVE_VEHICLE", driver, v, 0, nil, 0, 0)
      mark(v, "friendly")
      return true
    end
  end
  return false
end
KINDS.fight = function()
  local list = candidates()
  if #list < 3 then return false end
  local a, b = list[2], list[3]
  if dist(pos(a), pos(b)) > 25 then return false end
  ev = {kind = "fight", people = {a, b}, marks = {}, line = "A street fight - aim at a fighter to break it up"}
  hold(a); hold(b)
  n("TASK::TASK_COMBAT_PED", a, b, 0, 0, 0, 0)
  n("TASK::TASK_COMBAT_PED", b, a, 0, 0, 0, 0)
  mark(a, "objective")
  return true
end
KINDS.rage = function()
  for _, v in ipairs(vh.nearby_vehicles and vh.nearby_vehicles(40, 16) or {}) do
    local driver = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
    if driver and alive(driver) and not n("PED::IS_PED_A_PLAYER", driver) and dist(pos(v), pos(me())) > 10 then
      ev = {kind = "rage", people = {driver}, marks = {}, line = "Road rage - a driver comes at you (fists)"}
      hold(driver)
      n("TASK::TASK_LEAVE_VEHICLE", driver, v, 0, nil, 0, 0)
      vh.after(2500, function() if ev and ev.kind == "rage" and alive(driver) then n("TASK::TASK_COMBAT_PED", driver, me(), 0, 0, 0, 0) end end)
      mark(driver, "objective")
      if vh.has("marker_colour") then vh.marker_colour(ev.marks[1], "red") end
      return true
    end
  end
  return false
end

KINDS.mugger = function()
  local list = candidates()
  if #list < 1 or not onFoot(me()) then return false end
  local m = list[1]
  if dist(pos(m), pos(me())) < 8 then return false end
  ev = {kind = "mugger", people = {m}, marks = {}, line = "A mugger comes for your cash - aim at them to scare them off"}
  hold(m)
  n("TASK::TASK_GO_TO_ENTITY", m, me(), -1, 1.5, 2.0)
  mark(m, "objective")
  if vh.has("marker_colour") then vh.marker_colour(ev.marks[1], "red") end
  return true
end
KINDS.hitch = function()
  local car = n("PED::GET_VEHICLE_PED_IS_USING", me(), false)
  if not car or onFoot(me()) or not n("VEHICLE::IS_VEHICLE_SEAT_FREE", car, 0) then return false end
  local list = candidates()
  local h = list[#list]
  if not h or dist(pos(h), pos(me())) < 20 then return false end
  ev = {kind = "hitch", people = {h}, marks = {}, car = car, line = "A hitchhiker needs a ride - stop next to them"}
  hold(h)
  n("TASK::TASK_TURN_PED_TO_FACE_ENTITY", h, me(), -1, 0.0, 0.0, 0.0)
  mark(h, "friendly")
  return true
end
KINDS.thief = function()
  for _, v in ipairs(vh.nearby_vehicles and vh.nearby_vehicles(50, 16) or {}) do
    local driver = n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1)
    if driver and alive(driver) and not n("PED::IS_PED_A_PLAYER", driver) and dist(pos(v), pos(me())) > 15 then
      ev = {kind = "thief", car = v, people = {driver}, marks = {}, line = "A car thief races off - stop the car"}
      hold(driver)
      n("TASK::TASK_VEHICLE_DRIVE_WANDER", driver, v, 30.0, 1074528293, false)
      mark(v, "objective")
      if vh.has("marker_colour") then vh.marker_colour(ev.marks[1], "red") end
      return true
    end
  end
  return false
end
KINDS.wallet = function()
  local list = candidates()
  if #list < 3 then return false end
  local owner, spot = list[1], pos(list[#list])  -- the wallet lies where a person further away stands now
  if dist(spot, pos(owner)) < 20 then return false end
  ev = {kind = "wallet", people = {owner}, marks = {}, spot = spot, line = "Someone lost a wallet - find it (marker) and bring it back"}
  hold(owner)
  n("TASK::TASK_STAND_STILL", owner, 90000)
  mark(owner, "friendly")
  local id = vh.marker_add(spot, "objective")
  if id then table.insert(ev.marks, id); ev.spotMark = id end
  return true
end

local function startEvent(forced)
  local p = me()
  if ev or not p or n("ENTITY::IS_ENTITY_DEAD", p) then return false end
  if n("PLAYER::GET_PLAYER_WANTED_LEVEL", p) > 0 and not forced then return false end
  local order = {}
  for k, on in pairs(cfg.kinds) do if on then table.insert(order, k) end end
  for i = #order, 2, -1 do local j = math.random(i); order[i], order[j] = order[j], order[i] end
  for _, k in ipairs(order) do
    if KINDS[k]() then
      ev.started = vh.ticks()
      vh.log("world events: " .. k)
      vh.notify(ev.line)
      return true
    end
  end
  return false
end

-- ---------------------------------------------------------------------------------------------------- each frame
vh.on_frame(function()
  local now = vh.ticks()
  if not ev then
    if nextAt == 0 then schedule() end
    if now >= nextAt and not menuOpen then
      if not startEvent(false) then nextAt = now + 20000 end  -- nobody suitable around: try again in 20 s
    end
    return
  end
  local p = me()
  if not p or n("ENTITY::IS_ENTITY_DEAD", p) then return finish("The event is over") end
  if now - ev.started > LIMIT then return finish("Too late - the event is over") end
  vh.draw_rect(0.36, 0.035, 0.28, 0.032, 0x0E1118C0)
  vh.draw_text(string.format("%s  (%d s)", ev.line, math.ceil((LIMIT - (now - ev.started)) / 1000)), 0.50, 0.040, 0.018, 0xF2F2F7FF, 1)
  local here = pos(p)
  if ev.kind == "snatch" then
    local thief = ev.people[1]
    if not alive(thief) then return finish("The thief is down", 100) end
    if dist(pos(thief), here) > 200 then return finish("The thief got away") end
    if onFoot(p) and dist(pos(thief), here) < 2.5 then
      n("TASK::CLEAR_PED_TASKS", thief, true, false)
      n("TASK::TASK_HANDS_UP", thief, 4000, p, -1, 0)
      return finish("You caught the purse snatcher", math.random(150, 400))
    end
  elseif ev.kind == "breakdown" then
    if not n("ENTITY::DOES_ENTITY_EXIST", ev.car) then return finish("The car is gone") end
    if onFoot(p) and dist(pos(ev.car), here) < 4 then
      ev.nearSince = ev.nearSince or now
      if now - ev.nearSince >= 5000 then
        n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", ev.car, 1000.0)
        n("VEHICLE::SET_VEHICLE_ENGINE_ON", ev.car, true, true, false)
        return finish("You got the car running again", math.random(100, 250))
      end
    else
      ev.nearSince = nil
    end
  elseif ev.kind == "fight" then
    local a, b = ev.people[1], ev.people[2]
    if not alive(a) or not alive(b) then return finish("The fight is over") end
    local player = n("PLAYER::GET_PLAYER_INDEX")
    if dist(pos(a), here) < 30 and (n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", player, a) or n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", player, b)) then
      n("TASK::CLEAR_PED_TASKS", a, true, false); n("TASK::CLEAR_PED_TASKS", b, true, false)
      n("TASK::TASK_FLEE_PED", a, p, 100, -1); n("TASK::TASK_FLEE_PED", b, p, 100, -1)
      return finish("You broke up the fight", math.random(80, 200))
    end
  elseif ev.kind == "rage" then
    local d = ev.people[1]
    if not alive(d) or n("PED::IS_PED_RAGDOLL", d) then return finish("The angry driver had enough") end
    if dist(pos(d), here) > 120 then return finish("The angry driver is gone") end
  end
  if ev.kind == "mugger" then
    local m = ev.people[1]
    if not alive(m) or n("PED::IS_PED_RAGDOLL", m) then return finish("The mugger is down", 100) end
    local d = dist(pos(m), here)
    if d < 30 and n("PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY", n("PLAYER::GET_PLAYER_INDEX"), m) then
      n("TASK::CLEAR_PED_TASKS", m, true, false)
      n("TASK::TASK_FLEE_PED", m, p, 150, -1)
      return finish("You scared the mugger off", 50)
    end
    if d < 2.5 then
      ev.closeSince = ev.closeSince or now
      if now - ev.closeSince > 4000 then
        local ok = vh.cash_take(100)
        n("TASK::TASK_FLEE_PED", m, p, 150, -1)
        return finish(ok and "You were mugged: $100 gone" or "The mugger found nothing and ran")
      end
    end
  elseif ev.kind == "hitch" then
    local h = ev.people[1]
    if not alive(h) then return finish("The hitchhiker is gone") end
    local car = n("PED::GET_VEHICLE_PED_IS_USING", p, false)
    if not ev.inside then
      if car and dist(pos(h), here) < 8 and n("VEHICLE::IS_VEHICLE_STOPPED", car) and not ev.asked then
        ev.asked, ev.car = true, car
        n("TASK::TASK_ENTER_VEHICLE", h, car, 10000, 0, 1.0, 1)
      end
      if ev.asked and n("PED::IS_PED_SITTING_IN_VEHICLE", h, ev.car) then
        ev.inside, ev.from, ev.started = true, here, now   -- 90 s more for the ride
        ev.line = "Drive the hitchhiker at least 400 m, then stop"
      end
    else
      if not car or car ~= ev.car then return finish("You left the hitchhiker behind") end
      local far = dist(here, ev.from)
      if far >= 400 and n("VEHICLE::IS_VEHICLE_STOPPED", car) then
        n("TASK::TASK_LEAVE_VEHICLE", h, car, 0, nil, 0, 0)
        return finish("The hitchhiker thanks you", math.min(400, 60 + math.floor(far / 10)))
      end
    end
  elseif ev.kind == "thief" then
    local t = ev.people[1]
    if not n("ENTITY::DOES_ENTITY_EXIST", ev.car) then return finish("The stolen car is gone") end
    if not alive(t) then return finish("The car thief is down", 150) end
    if dist(pos(ev.car), here) > 250 then return finish("The car thief got away") end
    if n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", ev.car) < 300 or not n("PED::IS_PED_IN_VEHICLE", t, ev.car, false, false, false) then
      n("TASK::TASK_FLEE_PED", t, p, 150, -1)
      return finish("You stopped the car thief", math.random(200, 400))
    end
  elseif ev.kind == "wallet" then
    local o = ev.people[1]
    if not alive(o) then return finish("The owner is gone") end
    if not ev.found and dist(ev.spot, here) < 4 then
      ev.found = true
      if ev.spotMark then vh.marker_remove(ev.spotMark) end
      ev.line = "You found the wallet - bring it back to its owner"
    end
    if ev.found and dist(pos(o), here) < 3 then return finish("The owner thanks you", math.random(80, 200)) end
  end
end)
vh.on("menu_opened", function() menuOpen = true end)
vh.on("menu_closed", function() menuOpen = false end)
vh.on("wanted_changed", function(_, v) if ev and v.level > 0 and ev.kind ~= "rage" and ev.kind ~= "thief" and ev.kind ~= "mugger" then finish("The police came - the event is over") end end)

-- ---------------------------------------------------------------------------------------------------- page
local page = vh.page("World events")
page:action("Start an event now", function()
  if ev then return vh.notify("World events: one is running - " .. ev.line) end
  if not startEvent(true) then vh.notify("World events: nobody suitable around - try in a busier street") end
end)
page:action("End the event", function() if ev then finish("Event ended") end end)
page:action("My record", function() vh.notify(string.format("World events: %d helped, $%d earned", stats.done, stats.earned)) end)
page:section("Settings")
page:choice("How often", {"Rare (4-7 min)", "Normal (2-4 min)", "Often (1-2 min)"}, cfg.often, function(i) cfg.often = i; vh.store.set("cfg", cfg); schedule() end)
for _, k in ipairs(ALL) do
  page:toggle(k[2], cfg.kinds[k[1]] ~= false, function(on) cfg.kinds[k[1]] = on; vh.store.set("cfg", cfg) end)
end
page:info("Only people already in the street take part; nothing is spawned. Rewards use the game's own pay-in ($50 to $400). A mugger who reaches you takes $100.")
