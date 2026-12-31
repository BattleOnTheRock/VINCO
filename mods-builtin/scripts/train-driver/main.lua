-- Train driver: drive the train you are on - set its speed (Page Up / Page Down, only while you are on a train), stop at
-- stations or run through, leave a station now, sound the whistle (End) and make the train indestructible
-- ("unstoppable trains" from the community wish lists). "Take me to the nearest train" puts you into one within 120 m.
-- Built-in mod of VINCO (PolyForm Noncommercial 1.0.0), off until you switch it on in MODS > Library. VEHICLE::SET_TRAIN_SPEED and
-- SET_TRAIN_CRUISE_SPEED are corroborated in the native table; the station, whistle and destruction natives are guide
-- names. In testing: whether trains run in the open world of this build is the first thing to check (the page's "Look
-- for trains" row writes what it finds into the log).
-- timetable.lua beside this file: runs between real stations, with a wage. control.lua: what the control room says on the way.
-- ride.lua: you as a passenger; the train is the game's then.

-- the vehicles the model catalogue files under "train" (VINCO_ModelNames.tsv)
local TRAIN_HEX = {"0x0D9CA116D9C1B64A", "0x36D5B35F2DB4DECF", "0x64784D26585B4C19", "0x9C1EF98E53D915CF",
                   "0x9D6CE81487AAFE39", "0xB93E52D4DD9036FF", "0xDDED95FD84DEC483", "0xFC6D3606FCE5C4B4"}
local TRAINS = {}
for _, h in ipairs(TRAIN_HEX) do TRAINS[math.tointeger(tonumber(h))] = true end

local old = vh.store.get("cfg", {})
local cfg                         -- the page's settings
local driven = vh.store.get("metres", 0)
local nextSave = 0
local train, target, current, lastSeen = nil, 0, 0, 0
local seenModels = vh.store.get("seen", {})
local S = load(vh.read_file("stage.lua"), "=stage")()(vh, "train-driver")
local timetable                   -- timetable.lua, further down
local O = load(vh.read_file("onejob.lua"), "=onejob")()(vh, "train-driver")      -- one job at a time: "job_on"
local ride                        -- ride.lua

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
local function max() return cfg.top / 3.6 end
local function faster() if train then target = math.min(max(), target + cfg.step / 3.6) end end
local function slower() if train then target = math.max(0, target - cfg.step / 3.6) end end
local function whistle() if train then n("VEHICLE::_TRIGGER_TRAIN_WHISTLE", train, 0, false, false) end end

local function giveBack(why)   -- the train is the game's again; why: "mission", else you got off
  local t = train
  timetable.off(why)
  train, lastSeen = nil, 0
  if not n("ENTITY::DOES_ENTITY_EXIST", t) then return end
  n("VEHICLE::SET_TRAIN_STOPS_FOR_STATIONS", t, true)
  if cfg.strong then n("VEHICLE::_SET_TRAIN_DESTRUCTION_ENABLED", t, true) end
end
local lookAt, story, lineAt = 0, false, 0        -- the next look whether you sit in a train; a mission runs; the next line at the top
vh.on_frame(function()
  local now = vh.ticks()
  if not train and now < lookAt then return end      -- not at the controls: ten looks a second, not one in every frame
  if now >= lookAt then lookAt, story = now + 100, vh.has("mission") and vh.mission() == true end
  local p = me()
  local v = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false)
  if story or not isTrain(v) then                -- in a mission every train is the game's: nothing is set on it
    if train then
      giveBack(story and "mission" or nil)
      if story then vh.notify("Train driver: a mission has begun - the train is the game's again") end
    end
    return
  end
  if ride.on() then return end    -- a passenger touches nothing
  if train ~= v then
    train = v
    current = n("ENTITY::GET_ENTITY_SPEED", v)
    target = math.min(max(), current)
    apply(v)
    note(v)
    vh.notify("Train driver: you have the controls - the keys are on the mod's panel")
    vh.emit("train_on", {})
  end
  -- ease to the set speed: 1.2 m/s^2 up, 2 m/s^2 down (a train is heavy)
  local dt = math.min(0.5, (now - (lastSeen > 0 and lastSeen or now)) / 1000)
  lastSeen = now
  if current < target then current = math.min(target, current + 1.2 * cfg.pull / 100 * dt)
  elseif current > target then current = math.max(target, current - 2.0 * cfg.pull / 100 * dt) end
  n("VEHICLE::SET_TRAIN_CRUISE_SPEED", v, current)
  n("VEHICLE::SET_TRAIN_SPEED", v, current)
  local real = n("ENTITY::GET_ENTITY_SPEED", v)
  driven = driven + real * dt
  if now >= nextSave then nextSave = now + 30000; vh.store.set("metres", math.floor(driven)) end
  if now < lineAt then return end                -- the line stands for a second: five times a second is enough
  lineAt = now + 200
  local run = timetable.line()
  if not cfg.bar and not run then return end
  vh.task_line("train", {left = run or "Train", mid = speedText(real), right = "Set " .. speedText(target), progress = math.min(1, real / max())})
end)

-- A match has just ended (the part Match day, "match_over"): for 90 minutes more people get on at the stations within 1.5 km of the stadium.
local crowd                                      -- {x, y, till = game minute}
vh.on("match_over", function(_, v)
  if type(v) == "table" and v.just == true and type(v.x) == "number" and type(v.y) == "number" then crowd = {x = v.x, y = v.y, till = S.minute() + 90} end
end)
local function crowdAt(t)                        -- t: a station
  if not crowd or not cfg.match then return false end
  if S.minute() > crowd.till then crowd = nil return false end
  return S.far(t, crowd) < 1500
end
timetable = load(vh.read_file("timetable.lua"), "=timetable")()(vh, {S = S, crowd = function(t) return crowdAt(t) end, n = function(...) return n(...) end, cfg = function() return cfg end, train = function() return train end, at = function() return lastSeen end, max = max, imperial = imperial, other = function() return O.why() end, look = function() O.look() end})
O.watch(function() return timetable.running() end, "run")
ride = load(vh.read_file("ride.lua"), "=ride")()(vh, {S = S, n = function(...) return n(...) end, stations = timetable.stations, nearest = timetable.nearest, short = timetable.short, announce = timetable.announce,
  say = function(text) vh.notify("Train driver: " .. text) end, talk = function() return cfg.meet end, driving = function() return timetable.running() end, giveBack = function() if train then giveBack() end end,
  train = function() local p = me() local v = p and n("PED::GET_VEHICLE_PED_IS_USING", p, false) return isTrain(v) and v or nil end})
vh.every(500, function() if ride.on() and not vh.paused() then ride.tick(vh.ticks()) end end)
vh.on("player_spawned", function() ride.over("off") end)
local page = vh.page("Train driver")
page:section("Status")
page:status("Train", function() return train and "You have the controls" or "Not on a train" end)
page:status("Speed", function() return train and (speedText(n("ENTITY::GET_ENTITY_SPEED", train)) .. ", set " .. speedText(target)) or "-" end)
page:status("Driven", function() return imperial() and string.format("%.1f mi", driven / 1609.344) or string.format("%.1f km", driven / 1000) end)
page:section("On the train")
page:action("Take me to the nearest train", function()
  if vh.has("mission") and vh.mission() == true then return vh.notify("Train driver: not during a mission") end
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
timetable.page(page)
ride.page(page)
cfg = page:settings({
  {id = "stops", label = "Stop at stations", section = "Settings", default = true, was = old.stops},
  {id = "strong", label = "Indestructible train", default = false, was = old.strong},
  {id = "top", label = "Top speed", min = 60, max = 300, step = 20, default = 160, unit = "kph"},
  {id = "step", label = "One key press", min = 5, max = 40, step = 5, default = 20, unit = "kph"},
  {id = "pull", label = "How quickly it speeds up and brakes", min = 50, max = 400, step = 50, default = 100, unit = "%", help = "100 % is the weight of a real train."},
  {id = "bar", label = "Show the speed bar", default = true},
  {id = "run", label = "Stops of a run", section = "Timetable", min = 2, max = 10, step = 1, default = 3},
  {id = "voice", label = "Announcements as text", default = true},
  {id = "meet", label = "People talk to me when I ride along", default = true},
  {id = "control", label = "The control room calls", default = false, help = "In testing. Slow stretches, signals at danger, somebody on the track. $20 more when you keep to it, $20 less when not."},
  {id = "match", label = "Full platforms after a match", default = true, help = "In testing. For 90 minutes after a match twelve more people get on at the stations within 1.5 km of the stadium. Needs the part Match day: without it nothing changes."},
  {id = "people", label = "People wait at the platform", default = false, help = "In testing. Up to two people stand at the next station. This needs SETTINGS > Labs > experimental spawning."},
}, function(id, on)
  if not train then return end
  if id == "stops" then apply(train) elseif id == "top" then target = math.min(max(), target) elseif id == "strong" then n("VEHICLE::_SET_TRAIN_DESTRUCTION_ENABLED", train, not on) end
end)
page:section("Keys")
page:key("faster", "Faster", "PAGEUP", faster)
page:key("slower", "Slower", "PAGEDOWN", slower)
page:key("whistle", "Whistle", "END", whistle)
page:info("The keys do something only while you are on a train.")
-- The mod ends. "load", "undo", "fresh": another save is there already. Until 2026-12-26 a run was closed as ever: the wage was told and lost,
-- and "job_over" went into the record of the save that had just been loaded.
local function ended(why)
  local loaded = why == "load" or why == "undo" or why == "fresh"
  ride.over(loaded and "loaded" or "off")
  timetable.unlead()
  if loaded then timetable.off("loaded") end
  if train then giveBack("switched off") end
end
vh.on_stop(function(why) ended(why) end)
