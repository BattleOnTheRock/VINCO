-- Cruise control. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0); it also runs as a mod of its own.
-- Numpad 9 holds the speed you drive at (at least 20 kph); braking (S, Space or the pad's left trigger), leaving the car or a crash turns it
-- off. Numpad + and - change the speed. Also a speed limiter: the car never goes faster than the set speed.
-- With VINCO's menu the speedometer has the same cruise control with the same keys, shown in the gauge: this part then
-- switches that on ("In the speedometer") and stands aside, and puts the switch back when it goes off. "On its own" is
-- this file's cruise control, with the limiter and the choice how it speeds up. It can also (both off at first, in testing)
--   keep to the limit of the road: what Traffic rules tells ("road_limit" {limit, road} in m/s, once a second), else what the game answers for the
--   road you are on (_UNNAMED::_0x0E2EAF351DD42328, checked by that part), with as much more or less as you like;
--   keep a distance to the car ahead, down to a standstill. Braking ends all of it at once; "Resume" takes the last speed up again.

local LOWEST, HIGHEST = 20, 290                  -- kph a set speed may have; 290 are the 180 mph of the speedometer
local cfg = {limiter = false, step = 10, pull = 2, road = false, over = 0, gap = false, far = 2}
local on, car = false, nil                       -- it holds, and the vehicle it holds
local target = tonumber(vh.store.get("set_speed", nil) or vh.store.get("target_kmh", nil)) or 80       -- kph; the second key: up to 0.10.0
target = target == target and math.max(LOWEST, math.min(HIGHEST, target)) or 80

local function n(name, ...) return vh.native(name, ...) end
local hosted = vh.has("row") and vh.has("row_state") and vh.has("speedometer_cruise")
-- 1 in the speedometer, 2 on its own. Kept as "cfg.how": a setting stays as it is when a save is loaded ("how" until 2026-12-26, which
-- went back to what it was in that save).
local how = vh.store.get("cfg.how", nil) or vh.store.get("how", 1)
local before = nil                   -- the menu's switch before this part touched it
local function gauge(want)
  if not hosted then return end
  local ok, was = vh.row_state("Handling", "Cruise control keys")
  if not ok then return vh.log("cruise control: " .. tostring(was)) end
  if before == nil then before = was end
  if was ~= want then vh.row("Handling", "Cruise control keys", want) end
end
-- The speedometer handles cruise control: then this part does nothing (older VINCO builds lack the function).
local function aside() return vh.has("speedometer_cruise") and vh.speedometer_cruise() end
local function myCar()
  local me = n("PLAYER::PLAYER_PED_ID")
  local v = me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
  return v and n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", v, -1) == me and v or nil  -- only at the wheel
end
local function kmh(v) return n("ENTITY::GET_ENTITY_SPEED", v) * 3.6 end
-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function shown(k) -- the set speed (kept in kph) in the menu's units
  if imperial() then return math.floor(k * 0.621371 + 0.5) .. " mph" end
  return math.floor(k + 0.5) .. " kph"
end
local function step() return cfg.step * (imperial() and 1.609344 or 1) end  -- 10 mph or 10 kph

local PULL = {{"Gentle", 0.6}, {"Normal", 1.0}, {"Sporty", 1.8}}
-- The arithmetic: metres, seconds, and not one call of the game.
local function known(top) return type(top) == "number" and top > 5 and top < math.huge end       -- not every vehicle says what it can do
local function hold(speed, set, top, pull, dt, drop)   -- the speed of the next frame; drop: how hard it slows down, 3 m/s a second
  local goal = known(top) and math.min(set, top) or set
  if math.abs(speed - goal) <= 1 then return goal end     -- exactly: uphill a gentle pull gives back less than the hill takes
  if speed > goal then return math.max(goal, speed - (drop or 3) * dt) end
  local more = known(top) and math.max(2.5, math.min(6, top / 12)) or 50 / 12
  return math.min(goal, speed + pull * more * dt)
end
local function limit(speed, most, dt)            -- the same for the limiter; nil: slow enough
  if speed <= most then return nil end
  if speed <= most + 1 then return most end
  return math.max(most, speed - 8 * dt)
end
local FAR = {1.0, 1.5, 2.2}                      -- seconds behind the car ahead
local function follow(gap, lead, speed, far)     -- the speed behind a car that drives at lead, gap metres off; nil: it is far enough away
  local want = 5 + far * speed
  if gap > want + 30 then return nil end
  return math.max(0, gap < 4 and 0 or lead + (gap - want) * 0.3)
end
local function sink(peak, speed, dt)             -- the peak follows the speed up at once and sinks by 28 m/s a second: no brake does that
  peak = math.max(speed, (peak or speed) - 28 * dt)
  return peak, peak - speed > 7 - 28 * math.max(0, math.min(dt, 0.25) - 0.1)      -- true: 25 kph gone at once, a crash. In a long frame the peak sinks beside it, so less has to be left
end

-- The engine. A "no" counts only after a "yes" in the same ride: nobody has proven the answer for every vehicle, and one that always says no
-- must not take cruise control away. So the first "yes" is looked for once you have got in, too: up to ten looks, two seconds apart.
local ran, nextAsk, ride = nil, 0, 0             -- the vehicle whose engine was seen running in this ride; ride: counts them
local function dead(v)
  if n("_UNNAMED::_0xD33613CFE552CF8A", v) then ran = v return false end
  return ran == v
end
local function learn()
  ran, ride = nil, ride + 1
  local mine = ride
  local function look(left)
    vh.after(2000, function()
      if mine ~= ride or ran then return end
      local v = myCar()
      if v then dead(v) end
      if left > 1 then look(left - 1) end
    end)
  end
  look(10)
end
vh.on("entered_vehicle", learn)
vh.on("left_vehicle", function() ran, ride = nil, ride + 1 end)
local last                                       -- the speed that a brake ended, for "Resume"
learn()                                          -- the part may start while you sit in a car
local seen, was, peak                            -- time and place of the last frame, the peak of the speed
local story = false                              -- a mission ran when it was switched on, or at the last look
-- Ends nobody pressed a key for: you died at the wheel (the car drove on with you, at the set speed), a load or the other one of the two,
-- an arrest, a cell. Not a word: the game shows what happened.
local function quiet() on, car, seen = false, nil, nil end
vh.on("player_spawned", function() last = nil quiet() end)
vh.on("player_died", quiet)
vh.on("own_arrest", quiet)
vh.on("custody", function(_, v) if type(v) == "table" and v.on == true then quiet() end end)
local function stop(why)
  if not on then return end
  if why == "brake" then last = target end
  on, car = false, nil
  vh.notify("Cruise control off" .. (why and ": " .. why or ""))
end
local function change(by)
  if aside() then return end
  target = math.max(LOWEST, math.min(HIGHEST, target + by))
  vh.store.set("set_speed", target)
  vh.notify("Cruise control: " .. shown(target))
end
local function offRoad(v)                        -- a boat, or in the air; one wheel on the kerb is still the road
  local ok, boat = pcall(n, "VEHICLE::IS_THIS_MODEL_A_BOAT", vh.model_key(v) or 0)
  if ok and boat then return true end
  if n("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) then return false end
  local high, h = pcall(n, "ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND", v, false)
  return high and type(h) == "number" and h > 6
end
-- The game never says "on all wheels" of a motorbike (measured on 2026-12-25): then not in the air and not lying on its side has to do.
local function holds(v)
  if n("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) then return true end
  local ok, up = pcall(n, "ENTITY::GET_ENTITY_UPRIGHT_VALUE", v)
  return n("ENTITY::IS_ENTITY_IN_AIR", v) == false and ok and type(up) == "number" and up > 0.5
end
local function toggle(again)                     -- again == true: at the last speed, not at this one
  if aside() then return end
  if on then if again == true then return end return stop() end
  local v = myCar()
  if not v then return vh.notify("Cruise control: get in a vehicle first") end
  if dead(v) then return vh.notify("Cruise control: the engine stopped") end
  if offRoad(v) then return vh.notify("Cruise control works on the road only") end
  local now = kmh(v)
  if now < LOWEST then
    return vh.notify("Cruise control works from " .. (imperial() and math.ceil(LOWEST * 0.621371) .. " mph" or LOWEST .. " kph") .. " on")
  end
  target = again == true and last or math.min(HIGHEST, math.floor(now + 0.5))
  vh.store.set("set_speed", target)
  on, car, seen, was, peak = true, v, nil, nil, nil
  story = vh.has("mission") and vh.mission() == true      -- switched on in a mission: yours to decide
  vh.notify("Cruise control on: " .. shown(target))
end

local function resume()
  if not aside() and not on and not last then return vh.notify("Cruise control: nothing to go back to, it was not ended by the brake") end
  toggle(true)
end

-- The road's limit in m/s, as Traffic rules told it a moment ago, else as the game says.
local told, toldAt, own, ownAt = nil, -9e9, nil, -9e9
vh.on("road_limit", function(_, v)
  local l = type(v) == "table" and (tonumber(v.road) or tonumber(v.limit))      -- road: without the tolerance
  told, toldAt = l and l > 1 and l < 200 and l or nil, vh.ticks()
end)
local function roadLimit(v)
  local now = vh.ticks()
  local l
  if now - toldAt < 3000 then l = told
  else
    if now - ownAt > 500 then
      ownAt = now
      local ok, r = pcall(n, "_UNNAMED::_0x0E2EAF351DD42328", v, false)
      own = ok and type(r) == "number" and r > 1 and r < 200 and r or nil
    end
    l = own
  end
  return l and math.max(LOWEST / 3.6, l + cfg.over / (imperial() and 2.23694 or 3.6)) or nil
end
-- The car ahead in this lane, looked for four times a second: {gap, speed} or nil.
local ahead, aheadAt = nil, -9e9
local function lookAhead(v)
  local now = vh.ticks()
  if now - aheadAt < 250 then return ahead end
  ahead, aheadAt = nil, now
  local p, f = n("ENTITY::GET_ENTITY_COORDS", v, true), n("ENTITY::GET_ENTITY_FORWARD_VECTOR", v)
  if not p or not f then return end
  for _, o in ipairs(vh.nearby_vehicles(110, 24)) do
    local q = o ~= v and n("ENTITY::GET_ENTITY_COORDS", o, true)
    if q then
      local x, y = q.x - p.x, q.y - p.y
      local along, side = x * f.x + y * f.y, math.abs(x * f.y - y * f.x)
      if along > 3 and side < 1.6 + along * 0.015 and math.abs(q.z - p.z - along * f.z) < 4 then
        local s, g = n("ENTITY::GET_ENTITY_SPEED", o) or 0, n("ENTITY::GET_ENTITY_FORWARD_VECTOR", o)
        local with = g and g.x * f.x + g.y * f.y or 1
        local gap = along - 4.5                  -- from bumper to bumper, more or less
        if (with > 0.5 or s < 1 and side < 1.6) and (not ahead or gap < ahead.gap) then ahead = {gap = gap, speed = s * math.max(0, with)} end
      end
    end
  end
  return ahead
end
local why                                        -- for the page: what sets the speed now

local BRAKES, GAS = {"S", "SPACE", 0xC9}, {"W", 0xCA}      -- 0xC9, 0xCA: the triggers of a pad
local function pressed(keys) for _, k in ipairs(keys) do if vh.key_down(k) then return true end end return false end
local function seconds() return (vh.has("clock") and vh.clock() or vh.ticks()) / 1000 end
local function backwards(v, dt)                  -- the speed has no sign: the way since the last frame has one
  local p, last = n("ENTITY::GET_ENTITY_COORDS", v, true), was
  was = p or nil
  if not p or not last then return nil end       -- the first frame only remembers
  local f = n("ENTITY::GET_ENTITY_FORWARD_VECTOR", v)
  if not f then return nil end
  return ((p.x - last.x) * f.x + (p.y - last.y) * f.y + (p.z - last.z) * f.z) / dt < -1
end
local function limits() return cfg.limiter and not (vh.has("mission") and vh.mission()) end      -- a chase in a mission is not slowed down
vh.on_frame(function()
  if not on and not limits() then seen = nil return end
  if aside() then on, car, seen = false, nil, nil return end                -- the speedometer has the keys: not a word
  local v = myCar()
  if on and v ~= car then stop("you left the vehicle") seen = nil end
  if not v then seen = nil return end
  local now, speed = seconds(), n("ENTITY::GET_ENTITY_SPEED", v)
  if not speed then seen = nil return end
  local dt = seen and now - seen or 0
  if not seen then was, peak = nil, nil end
  seen = now
  if on then
    local crash
    peak, crash = sink(peak, speed, dt)
    if pressed(BRAKES) then return stop("brake") end
    if crash then return stop("crash") end
    if now >= nextAsk then
      nextAsk = now + 0.5
      if dead(v) then return stop("the engine stopped") end
      local runs = vh.has("mission") and vh.mission() == true
      if runs and not story then return stop("a mission begins") end      -- its first scene takes the wheel, and nobody is to push the car through it
      story = runs
    end
  end
  local most = target / 3.6
  why = "the set speed"
  local road = cfg.road and roadLimit(v)
  if road and road < most then most, why = road, "the limit of the road" end
  local front = on and cfg.gap and lookAhead(v)
  local behind = front and follow(front.gap, front.speed, speed, FAR[cfg.far] or 1.5)
  if behind and behind < most then most, why = behind, "the car ahead" else behind = nil end
  if not on and speed <= most then was = nil return end                     -- the limiter has nothing to do
  local back
  if dt > 0 then back = backwards(v, dt) elseif not was then was = n("ENTITY::GET_ENTITY_COORDS", v, true) or nil end
  if on and speed > most and pressed(GAS) then return end                   -- your foot is on it: let go, and it comes back to the set speed
  if back and on then return stop() end
  if back ~= false or not holds(v) then return end
  local step = math.min(dt, 0.25)                 -- slow frames in full, no jump after a hitch
  local new
  if on then new = hold(speed, most, n("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", v), PULL[cfg.pull][2], step, behind and 8) else new = limit(speed, most, step) end
  if new then n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", v, new, false) end
end)

-- The page's button works either way: with the speedometer's cruise control it presses that one.
local function press()
  if hosted and aside() then return vh.row("Handling", "Cruise control on / off") end
  toggle()
end

local page = vh.page("Cruise control")
if hosted then
  page:choice("Cruise control", {"In the speedometer", "On its own"}, how, function(i)
    how = i
    vh.store.set("cfg.how", i)
    stop()
    gauge(i == 1)
  end)
  page:help("In the speedometer: the set speed shows inside the gauge (keep the Speedometer part on), no messages. On its own: with the speed limiter and the choice how it speeds up below. The keys are the same.")
end
if not (page.settings and page.key and page.status) then  -- another host: the page and its keys need VINCO's menu
  cfg = {limiter = false, step = 10, pull = 2, road = false, over = 0, gap = false, far = 2}
  page:action("Cruise control on / off", function() toggle() end)
  page:action("Faster", function() change(step()) end)
  page:action("Slower", function() change(-step()) end)
  return
end
page:section("Status")
page:status("Cruise control", function()
  if aside() then return "The speedometer has it" end
  return on and "ON" or "off"
end)
page:status("Set speed", function() return shown(target) end)
page:status("What sets the speed", function() return on and why or "-" end)
page:status("Limit of this road", function()
  local v = myCar()
  local l = v and roadLimit(v)
  return not v and "Not in a vehicle" or l and shown(l * 3.6) or "not known here"
end)
page:status("You drive", function() local v = myCar(); return v and shown(kmh(v)) or "Not in a vehicle" end)
page:section("Drive")
page:action("Cruise control on / off", press)
page:help("Holds the speed you drive at, from 20 kph. S, Space or the left trigger of a pad, leaving the car or a crash switch it off.")
page:action("Faster", function() change(step()) end)
page:action("Slower", function() change(-step()) end)
page:action("Resume", resume)
page:help("After braking: back to the speed it held before.")
cfg = page:settings({
  {id = "limiter", label = "Speed limiter", section = "Settings", default = false, was = vh.store.get("limiter", nil), help = "You drive yourself, but never faster than the set speed. Works with On its own. It rests during a mission."},
  {id = "step", label = "One step", min = 1, max = 30, step = 1, default = 10, help = "In kph or mph, as the menu shows speeds."},
  {id = "pull", label = "How it speeds up", options = {PULL[1][1], PULL[2][1], PULL[3][1]}, default = 2},
  {id = "road", label = "Keep to the limit of the road", section = "In testing", default = false, help = "The set speed is the most it drives; where the road allows less, it drives that. With Traffic rules on it takes what the officers let pass, else what the game says about the road. Works with On its own."},
  {id = "over", label = "Over the limit by", min = -20, max = 30, step = 5, default = 0, help = "In kph or mph, as the menu shows speeds. Below 0: that much under it."},
  {id = "gap", label = "Keep a distance to the car ahead", default = false, help = "Slows down behind a slower car, to a standstill if it stops, and speeds up again when the way is free. Works with On its own. Keep your foot near the brake: it does not see around bends."},
  {id = "far", label = "How much distance", options = {"Close", "Normal", "Far"}, default = 2},
})
page:section("Keys")
page:key("on", "Cruise control on / off", "NUMPAD9", function() toggle() end)
page:key("faster", "Faster", "ADD", function() change(step()) end)
page:key("slower", "Slower", "SUBTRACT", function() change(-step()) end)
page:key("resume", "Resume", nil, resume)

if hosted then gauge(how == 1) end
if vh.has("on_stop") then
  vh.on_stop(function()
    on, car = false, nil
    if hosted and before ~= nil then gauge(before) end
  end)
end
