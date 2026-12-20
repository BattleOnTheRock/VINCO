-- Cruise control: numpad 9 holds the speed you drive at (at least 20 kph); braking (S or Space), leaving the car or
-- a crash turns it off. Numpad + and - change the speed by 10 kph or 10 mph (as the menu's units). Also a speed limiter: the car never goes faster
-- than the set speed. Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in.
-- After VISE's vehicle_cruise_control.luau (github.com/letilav0/VISE, MIT): SET_VEHICLE_FORWARD_SPEED eased towards the
-- target on all four wheels, off on brake.
-- Since 2026-12-19 the menu's speedometer has the same cruise control with the same keys, shown in the gauge. While
-- its keys are on (VEHICLE > Handling > Cruise control keys), this mod stands aside: no keys, no notifications;
-- the speed limiter and the page buttons hand over too.

local MIN_KMH, MAX_KMH, STEP = 20, 280, 10
local target = vh.store.get("target_kmh", 80)
local limiter = vh.store.get("limiter", false)
local on, car, last = false, nil, 0
local at = nil  -- os.clock() of the last frame that set the speed

local function n(name, ...) return vh.native(name, ...) end
-- The speedometer handles cruise control: then this mod does nothing (older VINCO builds lack the function).
local function aside() return vh.has("speedometer_cruise") and vh.speedometer_cruise() end
local function myCar()
  local me = n("PLAYER::PLAYER_PED_ID")
  return me and n("PED::GET_VEHICLE_PED_IS_USING", me, false)
end
local function kmh(v) return n("ENTITY::GET_ENTITY_SPEED", v) * 3.6 end
-- Units as the menu shows them (vh.units, since 2026-12-20; older builds: metric).
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function shown(k) -- the set speed (kept in kph) in the menu's units
  if imperial() then return math.floor(k * 0.621371 + 0.5) .. " mph" end
  return math.floor(k + 0.5) .. " kph"
end
local function step() return imperial() and 16.09344 or STEP end  -- 10 mph or 10 kph

local function stop(why)
  if not on then return end
  on, car = false, nil
  vh.notify("Cruise control off" .. (why and (": " .. why) or ""))
end

local function toggle()
  if aside() then return end
  if on then return stop() end
  local v = myCar()
  if not v then return vh.notify("Cruise control: get in a vehicle first") end
  local now = kmh(v)
  if now >= MIN_KMH then target = math.min(MAX_KMH, math.floor(now + 0.5)) end
  vh.store.set("target_kmh", target)
  on, car, last, at = true, v, now, nil
  vh.notify("Cruise control on: " .. shown(target))
end

local function change(by)
  if aside() then return end
  target = math.max(MIN_KMH, math.min(MAX_KMH, target + by))
  vh.store.set("target_kmh", target)
  vh.notify("Cruise control: " .. shown(target))
end

vh.on_frame(function()
  if not on and not limiter then return end
  if aside() then on, car = false, nil; return end
  local v = myCar()
  if on and v ~= car then return stop("you left the vehicle") end
  if not v then return end
  local speed = kmh(v)
  if on then
    if vh.key_down("S") or vh.key_down("SPACE") then return stop("brake") end
    if speed < last - 25 then return stop("crash") end  -- a hard stop in one frame
    last = speed
    -- 2026-12-20: accelerates at a normal rate (the car's top speed / 12 s, 2.5 to 6 m/s^2), slows gently and never
    -- asks for more than the car's own top speed. Before, it eased 15 % of the gap per frame: at once.
    local clock = os.clock()
    local dt = at and math.min(0.1, math.max(0, clock - at)) or 0
    at = clock
    if n("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) then
      local ms, top = speed / 3.6, n("VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED", v) or 0
      local known = top == top and top > 5
      local want = math.min(target / 3.6, known and top or 1000)
      local accel = math.max(2.5, math.min(6, (known and top or 50) / 12))
      local nxt = ms < want and math.min(want, ms + accel * dt) or math.max(want, ms - 3 * dt)
      n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", v, nxt, false)
    end
  elseif limiter and speed > target and n("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS", v) then
    n("VEHICLE::SET_VEHICLE_FORWARD_SPEED", v, (speed + (target - speed) * 0.4) / 3.6, false)
  end
end)

vh.hotkey("NUMPAD9", toggle)
vh.hotkey("ADD", function() change(step()) end)
vh.hotkey("SUBTRACT", function() change(-step()) end)
local page = vh.page("Cruise control")
page:action("Cruise control on / off", toggle)
page:action("Faster (+10 kph / mph)", function() change(step()) end)
page:action("Slower (-10 kph / mph)", function() change(-step()) end)
page:toggle("Speed limiter (never faster than the set speed)", limiter, function(x)
  limiter = x
  vh.store.set("limiter", x)
end)
page:info("Keys (menu closed): numpad 9 on/off, numpad + / - speed. S or Space brakes it off.")
page:info("While VEHICLE > Handling > Cruise control keys is on, the speedometer's cruise control has these keys and this mod stands aside.")
page:info("Untested in game: tell us what works.")
