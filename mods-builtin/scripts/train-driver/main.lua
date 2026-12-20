-- Train driver: drive the train you are on - set its speed (Page Up / Page Down, only while you are on a train), stop at
-- stations or run through, leave a station now, sound the whistle (End) and make the train indestructible
-- ("unstoppable trains" from the community wish lists). "Take me to the nearest train" puts you into one within 120 m.
-- Built-in mod of VINCO (MIT), off until you switch it on in MODS > Built-in. VEHICLE::SET_TRAIN_SPEED and
-- SET_TRAIN_CRUISE_SPEED are corroborated in the native table; the station, whistle and destruction natives are guide
-- names. In testing: whether trains run in the open world of this build is the first thing to check (the page's "Look
-- for trains" row writes what it finds into the log).

-- the vehicles the model catalogue files under "train" (ViceHook_ModelNames.tsv)
local TRAIN_HEX = {"0x0D9CA116D9C1B64A", "0x36D5B35F2DB4DECF", "0x64784D26585B4C19", "0x9C1EF98E53D915CF",
                   "0x9D6CE81487AAFE39", "0xB93E52D4DD9036FF", "0xDDED95FD84DEC483", "0xFC6D3606FCE5C4B4"}
local TRAINS = {}
for _, h in ipairs(TRAIN_HEX) do TRAINS[math.tointeger(tonumber(h))] = true end

local cfg = vh.store.get("cfg", {stops = true, strong = false, step = 2})
local STEPS = {2.5, 5, 10}       -- m/s per key press
local MAX = 45                    -- m/s (about 100 mph)
local train, target, current, keys, lastSeen = nil, 0, 0, {}, 0
local seenModels = vh.store.get("seen", {})

local function n(name, ...) return vh.native(name, ...) end
local function me() return n("PLAYER::PLAYER_PED_ID") end
local function isTrain(v) return v and TRAINS[vh.model_key(v)] == true end
local function imperial() return vh.has("units") and vh.units() == "imperial" end
local function speedText(ms)
  return imperial() and string.format("%d mph", math.floor(ms * 2.23694 + 0.5)) or string.format("%d kph", math.floor(ms * 3.6 + 0.5))
end
local function apply(v)
  n("VEHICLE::SET_TRAIN_STOPS_FOR_STATIONS", v, cfg.stops)
  if cfg.strong then n("VEHICLE::_SET_TRAIN_DESTRUCTION_ENABLED", v, false) end
end
local function note(v)
  local key = string.format("0x%X", vh.model_key(v))
  if not seenModels[key] then
    seenModels[key] = (vh.model_name(vh.model_key(v))) or "?"
    vh.store.set("seen", seenModels)
    vh.log("train driver: on a train for the first time: " .. key .. " " .. seenModels[key])
  end
end
local function pressed(name)
  local down = vh.key_down(name)
  local was = keys[name]
  keys[name] = down
  return down and not was
end

vh.on_frame(function()
  local p = me()
  local v = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false)
  if not isTrain(v) then
    if train then train = nil end
    return
  end
  if train ~= v then
    train = v
    current = n("ENTITY::GET_ENTITY_SPEED", v)
    target = current
    apply(v)
    note(v)
    vh.notify("Train driver: Page Up / Page Down set the speed, End sounds the whistle")
  end
  local step = STEPS[cfg.step] or 5
  if pressed("PAGEUP") then target = math.min(MAX, target + step) end
  if pressed("PAGEDOWN") then target = math.max(0, target - step) end
  if pressed("END") then n("VEHICLE::_TRIGGER_TRAIN_WHISTLE", v, 0, false, false) end
  -- ease to the set speed: 1.2 m/s^2 up, 2 m/s^2 down (a train is heavy)
  local now = vh.ticks()
  local dt = math.min(0.1, (now - (lastSeen > 0 and lastSeen or now)) / 1000)
  lastSeen = now
  if current < target then current = math.min(target, current + 1.2 * dt)
  elseif current > target then current = math.max(target, current - 2.0 * dt) end
  n("VEHICLE::SET_TRAIN_CRUISE_SPEED", v, current)
  n("VEHICLE::SET_TRAIN_SPEED", v, current)
  local real = n("ENTITY::GET_ENTITY_SPEED", v)
  vh.draw_rect(0.40, 0.905, 0.20, 0.045, 0x0E1118C0)
  vh.draw_rect(0.40, 0.944, 0.20 * math.min(1, real / MAX), 0.006, 0x58D6A8FF)
  vh.draw_text(string.format("TRAIN  set %s  |  %s", speedText(target), speedText(real)), 0.50, 0.912, 0.022, 0xF2F2F7FF, 1)
end)

local page = vh.page("Train driver")
page:action("Take me to the nearest train", function()
  local cars = vh.nearby_vehicles and vh.nearby_vehicles(120, 32) or {}
  for _, c in ipairs(cars) do
    if isTrain(c) then
      local seat = n("VEHICLE::IS_VEHICLE_SEAT_FREE", c, -1) and -1 or -2
      n("PED::SET_PED_INTO_VEHICLE", me(), c, seat)
      return vh.notify("Train driver: on board")
    end
  end
  vh.notify("Train driver: no train within 120 m - stand near the tracks and try again")
end)
page:action("Look for trains around me", function()
  local cars = vh.nearby_vehicles and vh.nearby_vehicles(120, 32) or {}
  local found = 0
  for _, c in ipairs(cars) do
    if isTrain(c) then
      found = found + 1
      vh.log(string.format("train driver: train 0x%X (%s) nearby", vh.model_key(c), (vh.model_name(vh.model_key(c))) or "?"))
    end
  end
  vh.notify(string.format("Train driver: %d train car(s) among %d vehicles within 120 m (written to the log)", found, #cars))
end)
page:action("Leave the station now", function()
  if not train then return vh.notify("Train driver: get on a train first") end
  n("VEHICLE::_SET_TRAIN_LEAVE_STATION", train)
end)
page:action("Stop the train", function()
  if not train then return vh.notify("Train driver: get on a train first") end
  target = 0
end)
page:section("Settings")
page:toggle("Stop at stations", cfg.stops, function(on)
  cfg.stops = on; vh.store.set("cfg", cfg); if train then apply(train) end
end)
page:toggle("Indestructible train", cfg.strong, function(on)
  cfg.strong = on; vh.store.set("cfg", cfg)
  if train then n("VEHICLE::_SET_TRAIN_DESTRUCTION_ENABLED", train, not on) end
end)
page:choice("Speed step", {"Small", "Medium", "Large"}, cfg.step, function(i) cfg.step = i; vh.store.set("cfg", cfg) end)
page:info("Page Up, Page Down and End only act while you are on a train; elsewhere they stay the game's.")
