-- Car care. Part of Better Life (VINCO, PolyForm Noncommercial 1.0.0).
-- The car you drive uses fuel, gets dirty and wears out, and there is something to do about each. Fuel, dirt and wear
-- are this part's own values, kept per model of car (the game hands out a new object for a car each time); the game
-- is told about them through its own functions:
--   fuel       the part's own count by speed and time, written into the game's own tank with _UNNAMED::
--              _0x27AF2B2CB362AC7B (vehicle, 0..1): _SET_PETROL_LEVEL_FRACTION, which by the code of
--              the program fills every tank of the vehicle to that share; the game's scripts call it 141
--              times, mostly with 1.0 after a repair and with 0. The level can't be read back from Lua (it comes
--              through pointers). Empty: VEHICLE::SET_VEHICLE_ENGINE_ON off and SET_VEHICLE_UNDRIVEABLE (both
--              corroborated), given back with the first drop of fuel
--   dirt       VEHICLE::SET_VEHICLE_DIRT_LEVEL (corroborated), 0 to 1 (the scripts pass 1.0, 0 and 0.9). Distance,
--              rain and driving off the road (vh.road_near) add to it. The game's own value is read with VEHICLE::
--              _0x08DEC77710F86AAA (GET_VEHICLE_DIRT_LEVEL, "model-verified"): mud the game put on counts too
--   wear       the engine: distance, driving flat out and crashes. VEHICLE::GET_/SET_VEHICLE_ENGINE_HEALTH run from
--              0 to 1 in this game (checked in the program: 1.0 minus the damage of the part group "engine"; the
--              scripts pass 1.0, 0.9 and 0). From 75 % the engine misfires (VEHICLE::_0xBC58A442E1F84703,
--              SET_VEHICLE_CAN_ENGINE_MISSFIRE, "model-verified, medium", 49 calls) and loses speed
--              (VEHICLE::MODIFY_VEHICLE_TOP_SPEED, corroborated, in per cent). The engine's own health stays as it is: in the game
--              on 2026-12-22 every value below 0.9 became a dead engine (0.0) one frame later
--   tyres      distance and hard braking. Worn tyres lose grip in the rain, bald ones always: VEHICLE::
--              _0x119635536CC86D8E (SET_VEHICLE_REDUCE_GRIP, "model-verified, medium")
--   indicators VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS (vehicle, side, on): side 1 is left, 0 is right, one side at a
--              time, so there are no hazard lights (tested on build 1.0.2.1)
--   service    a bill to the Economy part (event "bill"), without it vh.cash_take
--   stations   the fuel stations of Map markers (events "place_find" / "place_found", kind "gas")
-- In testing: the engine left running when you get out (ped script flag 72, LeaveEngineOnWhenExitingVehicles, from
-- the game's own list of flags).

local ID = "car-care"
local page = vh.page("Car care")
local function n(name, ...) return vh.native(name, ...) end
local DIRT_READ = "VEHICLE::_0x08DEC77710F86AAA"
local TANK, MISFIRE, GRIP, TYRE_BURST, ENGINE_DAMAGE = "_UNNAMED::_0x27AF2B2CB362AC7B", "VEHICLE::_0xBC58A442E1F84703", "VEHICLE::_0x119635536CC86D8E", "VEHICLE::_0xF6EEA69D3C3FC26A", "_UNNAMED::_0xC26C7E69CF94CBB1"
local FLAG_ENGINE = 72
local CAN, CAN_SHARE, WASH, SERVICE, FULL = 60, 0.5, 25, 250, 90

local cfg = vh.store.get("cfg", {})
local function def(k, v) if cfg[k] == nil then cfg[k] = v end end
def("fuel", true); def("dirt", true); def("wear", true); def("bar", true); def("tank", 45); def("life", 150); def("tell", true)
def("engine", false); def("gametank", true); def("tyres", true); def("tyrelife", 120)
def("parts", true); def("person", true); def("plate", false)
if cfg.indicators == nil or cfg.indicators2 == nil then cfg.indicators, cfg.indicators2 = true, true end   -- on since the game's answer is known
local function save() vh.store.set("cfg", cfg) end
local cars = vh.store.get("cars", {})            -- model key as text -> {fuel, dirt, wear, km, t}
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local function me() local p = n("PLAYER::PLAYER_PED_ID"); return p and p ~= 0 and p or nil end
local function pos(e) return n("ENTITY::GET_ENTITY_COORDS", e, true) end
local function say(text) if cfg.tell then vh.notify("Car care: " .. text) end end
local told = {}
local function once(key, text) if not told[key] then told[key] = true; vh.log("car-care: " .. text) end end

local cur                                        -- {car, key, rec, speed}: the car you drive now
local life                                       -- life.lua: history, single parts, workshops, the mechanic
local stuck, engineSet, meterOn = nil, false, false
local economyAt = -99999
vh.on("economy", function() economyAt = vh.ticks() end)
local stations, stationsAt, nextFind, atStation = {}, -99999, 0, nil
vh.on("place_found", function(_, v)
  if type(v) ~= "table" or v["for"] ~= ID or type(v.list) ~= "table" then return end
  stations, stationsAt = {}, vh.ticks()
  for _, s in ipairs(v.list) do
    if type(s) == "table" and type(s.x) == "number" and type(s.y) == "number" then stations[#stations + 1] = {name = tostring(s.name or "Fuel station"), x = s.x, y = s.y} end
  end
end)

local function record(key)
  local r = cars[key]
  if not r then
    r = {fuel = 0.35 + math.random() * 0.5, dirt = math.random() * 0.25, wear = math.random() * 0.3, tyres = math.random() * 0.3, km = 0}
    cars[key] = r
    local count, oldest, oldKey = 0, nil, nil
    for k, c in pairs(cars) do
      count = count + 1
      if k ~= key and (not oldest or (c.t or 0) < oldest) then oldest, oldKey = c.t or 0, k end
    end
    if count > 16 and oldKey then cars[oldKey] = nil end
  end
  r.t = os.time()
  r.tyres = r.tyres or 0
  return life.fill(r)
end
local function call(name, ...)                    -- a function the community named: never let it stop the part
  local ok, v = pcall(n, name, ...)
  if ok then return v end
end
local function tank(car, share, why)              -- the game's own tank follows ours
  if not cfg.gametank then return end
  call(TANK, car, clamp(share, 0, 1) + 0.0)
  if why then once("tank" .. why, string.format("the game's tank set to %.2f (%s, _UNNAMED::_0x27AF2B2CB362AC7B)", share, why)) end
end
local function keep() vh.store.set("cars", cars) end
local function meter()
  if not vh.has("meter") then return end
  local want = cur ~= nil and cfg.fuel and cfg.bar
  if want and cfg.gametank and vh.has("shown") and vh.shown("fuel") then want = false end      -- the speedometer shows the game's tank, and that is ours
  if want then vh.meter("fuel", "Fuel", clamp(cur.rec.fuel, 0, 1), "none"); meterOn = true
  elseif meterOn then vh.meter("fuel", nil); meterOn = false end
end

local function undo(car)                          -- what the wear did to this car
  local a = cur and cur.applied
  if not a or not car or not n("ENTITY::DOES_ENTITY_EXIST", car) then return end
  if a.rough then call(MISFIRE, car, false) end
  if a.slow and a.slow ~= 0.0 then n("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", car, 0.0) end
  if a.slip then call(GRIP, car, false) end
  cur.applied = nil
end
-- ---------------------------------------------------------------------------------------------------- paying
local function pay(amount, what)
  amount = math.floor(amount + 0.5)
  if amount < 1 then return true end
  if vh.ticks() - economyAt < 10000 then
    vh.emit("bill", {from = "Car care", what = what, amount = amount, kind = "car"})
    return true
  end
  local ok, why = vh.cash_take(amount)
  if not ok then vh.notify("Car care: $" .. amount .. " for " .. what .. " not paid: " .. tostring(why)) end
  return ok and true or false
end
local function still() return cur and (n("ENTITY::GET_ENTITY_SPEED", cur.car) or 0) < 1 end
local function drivable(ours)                     -- ours: fuel is no longer counted, the game's tank must not stay empty
  if stuck and n("ENTITY::DOES_ENTITY_EXIST", stuck) then
    n("VEHICLE::SET_VEHICLE_UNDRIVEABLE", stuck, false)
    if ours then tank(stuck, 1, "given back") end
    vh.log("car-care: the car can be driven again")
  end
  stuck = nil
end
local function refuel(share, price, what)
  if not cur then return vh.notify("Car care: sit at the wheel first") end
  if not still() then return vh.notify("Car care: stop the car first") end
  if cur.rec.fuel >= 0.98 then return vh.notify("Car care: the tank is full") end
  if not pay(price, what) then return end
  cur.rec.fuel = clamp(cur.rec.fuel + share, 0, 1)
  tank(cur.car, cur.rec.fuel, "filled")
  drivable()
  keep(); meter()
  vh.notify(string.format("Car care: %s, the tank is at %d %% ($%d)", what, math.floor(cur.rec.fuel * 100 + 0.5), math.floor(price + 0.5)))
end
local function wash()
  if not cur then return vh.notify("Car care: sit at the wheel first") end
  if not still() then return vh.notify("Car care: stop the car first") end
  if not pay(WASH, "a car wash") then return end
  cur.rec.dirt = 0
  n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", cur.car, 0.0)
  keep()
  vh.notify("Car care: washed ($" .. WASH .. ")")
end
local function serviced(c)                        -- c: the car you drive, or the one the mechanic stands at
  if not c then return vh.notify("Car care: sit at the wheel first") end
  if (n("ENTITY::GET_ENTITY_SPEED", c.car) or 0) >= 1 then return vh.notify("Car care: stop the car first") end
  if not pay(SERVICE, "the roadside service") then return end
  c.rec.fuel, c.rec.wear, c.rec.tyres = 1, 0, 0
  life.served(c, "service")
  n("VEHICLE::SET_VEHICLE_ENGINE_HEALTH", c.car, 1.0)
  for wheel = 0, 5 do pcall(n, "VEHICLE::SET_VEHICLE_TYRE_FIXED", c.car, wheel) end
  tank(c.car, 1, "service")
  drivable()
  undo(c.car)                                     -- misfire, speed and grip are put right
  keep(); meter()
  vh.log("car-care: roadside service, fuel full, engine and tyres new, engine health 1.0")
  vh.notify("Car care: the roadside service filled the tank, serviced the engine and fitted new tyres ($" .. SERVICE .. ")")
end
local function service()                         -- a mechanic drives up (City services); without one it is done at once
  if not (still() and life.helper(serviced)) then serviced(cur) end
end
local function nearest()
  if not cur or #stations == 0 then return nil end
  local p, best, far = pos(cur.car), nil, nil
  for _, s in ipairs(stations) do
    local d = math.sqrt((s.x - p.x) ^ 2 + (s.y - p.y) ^ 2)
    if not far or d < far then best, far = s, d end
  end
  return best, far, p
end
local function fillUp()
  local s, d = nearest()
  if s and d <= 30 then return refuel(1, FULL * (1 - (cur and cur.rec.fuel or 0)), "filling up at " .. s.name) end
  refuel(CAN_SHARE, CAN, "a can of fuel")
end

-- ---------------------------------------------------------------------------------------------------- indicators (in testing)
local blink = {side = nil, at = 0, from = 0, turned = false, steady = 0}
local function indicate(side)                     -- "left", "right", nil: off. The game shows one side at a time
  if not cur then return end
  local car = cur.car
  if blink.side == side then side = nil end
  if blink.side then n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", car, blink.side == "left", false) end
  if side then n("VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS", car, side == "left", true) end
  once("blink", "indicator " .. tostring(side) .. " (VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS, side 1 = left, 0 = right)")
  blink = {side = side, at = vh.ticks(), from = math.deg(n("ENTITY::GET_ENTITY_HEADING", car) or 0), turned = false, steady = 0}
end
local function watchBlink(now, dt)
  if not blink.side or not cur then return end
  local h = math.deg(n("ENTITY::GET_ENTITY_HEADING", cur.car) or 0)     -- the native answers in radians
  local d = math.abs((h - blink.from + 180) % 360 - 180)
  if d > 50 then blink.turned = true end
  if blink.turned then
    blink.steady = math.abs((h - (blink.last or h) + 180) % 360 - 180) < 1.5 and blink.steady + dt or 0
    if blink.steady >= 1.5 then indicate(blink.side) end
  elseif now - blink.at > 30000 then indicate(blink.side) end
  blink.last = h
end

-- ---------------------------------------------------------------------------------------------------- twice a second
local nextTick, lastTick, nextApply, nextRoad, nextSave, offRoad, wearStage = 0, 0, 0, 0, 0, false, 0
life = load(vh.read_file("life.lua"), "=life")()(vh, {n = n, cfg = cfg, cars = cars, SERVICE = SERVICE, me = me, pos = pos, say = say, cur = function() return cur end, still = still, pay = pay, keep = keep,
  undo = undo, drivable = drivable})
local pump, pumpPrice                            -- the prompt at a fuel station
local function leave()
  if pump then vh.note_close(pump) end
  pump, pumpPrice = nil, nil
  if cur and blink.side and n("ENTITY::DOES_ENTITY_EXIST", cur.car) then indicate(blink.side) end    -- off: nobody watches it any more
  if cur then
    undo(cur.car); keep()
    if n("ENTITY::DOES_ENTITY_EXIST", cur.car) then life.plate(cur.car, "get out") end
    life.tell(cur.key, cur.rec, cur.model)
  end
  life.leave()
  cur, atStation, wearStage = nil, nil, 0
  blink.side = nil
  meter()
end
local function tick(now)
  local ped = me()
  local dt = clamp((now - lastTick) / 1000, 0, 2)
  lastTick = now
  if ped and cfg.engine ~= engineSet then
    n("PED::SET_PED_CONFIG_FLAG", ped, FLAG_ENGINE, cfg.engine)
    engineSet = cfg.engine
    vh.log("car-care: ped flag 72 (LeaveEngineOnWhenExitingVehicles) " .. (cfg.engine and "on" or "off"))
  end
  local car = ped and n("PED::GET_VEHICLE_PED_IS_USING", ped, false)
  car = car and car ~= 0 and car or nil
  if not car or n("VEHICLE::GET_PED_IN_VEHICLE_SEAT", car, -1) ~= ped or n("ENTITY::IS_ENTITY_DEAD", ped) then
    if cur then leave() end
    return
  end
  local key = life.key(car)
  if not cur or cur.key ~= key or cur.id ~= tostring(car) then       -- another car, also one of the same model
    if cur then leave() end
    cur = {car = car, key = key, id = tostring(car), rec = record(key), speed = 0, model = tostring(vh.model_name(vh.model_key(car)) or "")}
    life.plate(car, "get in"); life.start(cur)
    vh.log(string.format("car-care: at the wheel of %s: fuel %d %%, dirt %d %%, wear %d %%", tostring(vh.model_name(vh.model_key(car)) or key),
      math.floor(cur.rec.fuel * 100), math.floor(cur.rec.dirt * 100), math.floor(cur.rec.wear * 100)))
    nextApply = 0
  end
  cur.car = car
  local rec = cur.rec
  local speed = n("ENTITY::GET_ENTITY_SPEED", car) or 0
  local km = speed * dt / 1000
  local rain = tonumber(n("MISC::GET_RAIN_LEVEL")) or 0
  rec.km = (rec.km or 0) + km

  if cfg.fuel then
    if rec.fuel > 0 then
      local before = rec.fuel
      rec.fuel = math.max(0, rec.fuel - (0.3 + 0.7 * math.min(1.6, speed / 40) ^ 1.5) / (cfg.tank * 60) * dt)
      if before >= 0.15 and rec.fuel < 0.15 then say("fuel is low") end
      if rec.fuel <= 0 then
        n("VEHICLE::SET_VEHICLE_UNDRIVEABLE", car, true)
        stuck = car
        tank(car, 0, "empty")
        vh.log("car-care: out of fuel (the game's tank at 0, VEHICLE::SET_VEHICLE_ENGINE_ON off, SET_VEHICLE_UNDRIVEABLE)")
        vh.note{kind = "error", title = "Car care", text = "Out of fuel. Use a can or call the roadside service (the part's page, or their keys)"}
      end
    end
    if rec.fuel <= 0 then n("VEHICLE::SET_VEHICLE_ENGINE_ON", car, false, true, true) end
  elseif stuck then drivable(true) end

  life.hold(cur, now)
  if cfg.dirt then
    if now >= nextRoad then
      nextRoad = now + 2000
      local p = pos(car)
      local road = speed > 3 and vh.has("road_near") and vh.road_near(p) or nil
      offRoad = speed > 3 and vh.has("road_near") and (not road or math.sqrt((road.x - p.x) ^ 2 + (road.y - p.y) ^ 2) > 15) or false
    end
    rec.dirt = clamp(rec.dirt + km / 40 * (rain > 0.1 and 3 or 1) * (offRoad and 4 or 1), 0, 1)
    if speed < 1 and rain > 0.5 and rec.dirt > 0.3 then rec.dirt = math.max(0.3, rec.dirt - dt / 120) end
  end

  if cfg.wear then
    rec.wear = clamp(rec.wear + km / cfg.life * (speed > 38 and 2 or 1) * life.oil(rec), 0, 1)
    if cfg.tyres then
      rec.tyres = clamp(rec.tyres + km / cfg.tyrelife * life.tyre(rec) + (cur.speed - speed > 4 and cur.speed - speed <= 10 and 0.0015 or 0), 0, 1)   -- hard braking
    end
    life.drive(cur, km, cur.speed - speed, speed)
    if cur.speed - speed > 10 and cur.speed > 14 then
      rec.wear = clamp(rec.wear + 0.03, 0, 1)
      life.crash(cur)
      vh.log(string.format("car-care: a crash (%.0f to %.0f m/s), wear %d %%", cur.speed, speed, math.floor(rec.wear * 100)))
    end
  end
  cur.speed = speed

  if now >= nextApply then
    nextApply = now + 5000
    if cfg.dirt and math.abs(rec.dirt - (cur.dirtSet or -1)) >= 0.02 then
      local ok, was = pcall(n, DIRT_READ, car)
      if not ok or type(was) ~= "number" then was = nil end
      if was and was > rec.dirt + 0.05 and was <= 1 then rec.dirt = was end        -- mud the game put on the car
      if not was or rec.dirt > was + 0.02 or cur.dirtSet then
        n("VEHICLE::SET_VEHICLE_DIRT_LEVEL", car, rec.dirt)
        local ok2, is = pcall(n, DIRT_READ, car)
        once("dirt", string.format("dirt set to %.2f (VEHICLE::SET_VEHICLE_DIRT_LEVEL); the game said %s before and %s after", rec.dirt,
          was and string.format("%.2f", was) or "nothing", ok2 and type(is) == "number" and string.format("%.2f", is) or "nothing"))
        cur.dirtSet = rec.dirt
      end
    end
    if cfg.wear then
      local stage = rec.wear >= 0.9 and 3 or rec.wear >= 0.75 and 2 or rec.wear >= 0.5 and 1 or 0
      local a = cur.applied or {}
      cur.applied = a
      local rough = stage >= 2
      if rough ~= (a.rough or false) then
        call(MISFIRE, car, rough)
        vh.log("car-care: misfiring " .. (rough and "on" or "off") .. " (VEHICLE::_0xBC58A442E1F84703, SET_VEHICLE_CAN_ENGINE_MISSFIRE)")
        a.rough = rough
      end
      local slow = stage == 3 and -25.0 or stage == 2 and -10.0 or 0.0
      if slow ~= (a.slow or 0.0) then
        n("VEHICLE::MODIFY_VEHICLE_TOP_SPEED", car, slow)
        vh.log(string.format("car-care: top speed %+.0f %% (VEHICLE::MODIFY_VEHICLE_TOP_SPEED)", slow))
        a.slow = slow
      end
      if stage > wearStage then say(({"a service is due", "the engine misfires and has lost power: get it serviced", "the engine is about to fail"})[stage]) end
      wearStage = stage
      local slip = cfg.tyres and (rec.tyres >= 0.95 or rec.tyres >= 0.8 and rain > 0.2 and not rec.rain) or false
      if slip ~= (a.slip or false) then
        call(GRIP, car, slip)
        vh.log("car-care: less grip " .. (slip and "on" or "off") .. string.format(" (tyres %d %% worn, rain %.1f; VEHICLE::_0x119635536CC86D8E, SET_VEHICLE_REDUCE_GRIP)", math.floor(rec.tyres * 100), rain))
        if slip then say(rec.tyres >= 0.95 and "the tyres are bald: the car slides" or "worn tyres on a wet road: careful") end
        a.slip = slip
      end
    end
    if cfg.fuel and rec.fuel > 0 and math.abs(rec.fuel - (cur.tankSet or -1)) >= 0.02 then
      tank(car, rec.fuel, "driving")
      cur.tankSet = rec.fuel
    end
    meter()
  end

  -- fuel stations of Map markers
  if cfg.fuel and now >= nextFind and vh.better and vh.better.running("map-markers") then
    nextFind = now + 20000
    vh.emit("place_find", {["for"] = ID, kinds = {"gas"}, from = 0, to = 4000})
    life.wait(now)
  end
  local s, d = nearest()
  local here = s and d <= 30 and s.name or nil
  local price = cfg.fuel and here and speed < 3 and rec.fuel < 0.9 and math.floor(FULL * (1 - rec.fuel) + 0.5) or nil
  if price ~= pumpPrice then                      -- one key at the pump, with what it costs now
    if pump then vh.note_close(pump) end
    pumpPrice, pump = price, price and vh.prompt{text = "Fill up", price = "$" .. price, on_use = fillUp} or nil
  end
  if speed < 3 or not here then atStation = here end
  life.near(cur, now, speed, pump ~= nil)

  if cfg.indicators then watchBlink(now, dt) end
  if now >= nextSave then nextSave = now + 30000; keep() end
end
vh.on_frame(function()
  local now = vh.ticks()
  if now >= nextTick then nextTick = now + 500; tick(now) end
end)
vh.on("player_spawned", function() engineSet = false; leave(); life.stop() end)
vh.on_stop(function()
  local ped = me()
  drivable(true)
  if ped and engineSet then n("PED::SET_PED_CONFIG_FLAG", ped, FLAG_ENGINE, false) end
  engineSet = false
  leave()
  life.stop()
end)

-- ---------------------------------------------------------------------------------------------------- page
local build
local function set(k, v)
  cfg[k] = v
  if not v and cur and k == "wear" then undo(cur.car) end                 -- the engine runs as before
  if not v and cur and k == "indicators" and blink.side then indicate(blink.side) end
  save(); meter(); build()
end
local function pct(v) return math.floor(v * 100 + 0.5) .. " %" end
build = function()
  page:clear()
  page:section("This car")
  page:status("Fuel", function() return not cur and "you are not at a wheel" or not cfg.fuel and "not counted" or pct(cur.rec.fuel) end)
  page:status("Dirt", function() return not cur and "-" or not cfg.dirt and "not counted" or pct(cur.rec.dirt) .. (offRoad and ", off the road" or "") end)
  page:status("Engine wear", function() return not cur and "-" or not cfg.wear and "not counted" or pct(cur.rec.wear) end)
  page:status("Tyre wear", function() return not cur and "-" or not (cfg.wear and cfg.tyres) and "not counted" or pct(cur.rec.tyres) end)
  page:status("What the game says", function()
    if not cur then return "-" end
    local health, damage, burst = n("VEHICLE::GET_VEHICLE_ENGINE_HEALTH", cur.car), call(ENGINE_DAMAGE, cur.car), call(TYRE_BURST, cur.car)
    return string.format("engine health %s of 1, engine damage %s, a tyre burst: %s", type(health) == "number" and string.format("%.2f", health) or "?",
      type(damage) == "number" and string.format("%.2f", damage) or "?", burst == nil and "?" or burst and "yes" or "no")
  end)
  page:status("Driven", function()
    if not cur then return "-" end
    local imperial = vh.has("units") and vh.units() == "imperial"
    return string.format(imperial and "%.1f mi" or "%.1f km", (cur.rec.km or 0) * (imperial and 0.621 or 1))
  end)
  page:status("Fuel station", function()
    if not (vh.better and vh.better.running("map-markers")) then return "needs the Map markers part" end
    local s, d = nearest()
    if not s then return "none found yet" end
    local imperial = vh.has("units") and vh.units() == "imperial"
    return s.name .. ", " .. (imperial and string.format("%.1f mi", d / 1609) or string.format("%.1f km", d / 1000))
  end)
  page:section("Its life")
  page:status("Brakes", function() return not cur and "-" or not (cfg.wear and cfg.parts) and "not counted" or pct(cur.rec.brakes) .. " worn" end)
  page:status("Oil", function() return not cur and "-" or not (cfg.wear and cfg.parts) and "not counted" or pct(cur.rec.oil) .. " used up" end)
  page:status("Battery", function() return not cur and "-" or not (cfg.wear and cfg.parts) and "not counted" or pct(cur.rec.battery) .. " worn" end)
  page:status("Crashes and services", function() return not cur and "-" or cur.rec.crashes .. " and " .. cur.rec.services end)
  page:status("The last things", function() return not cur and "-" or life.seen(cur.rec) end)
  page:status("What it is worth", function() return not cur and "-" or pct(life.worth(cur.rec)) .. " of a new one" end)
  page:help("Distance, wear and crashes make a car cheaper, a service makes up for a little. Car trade goes by it.")
  page:status("Workshop", function()
    if not (vh.better and vh.better.running("map-markers")) then return "needs the Map markers part" end
    local s, d = life.nearest()
    if not s then return "none found yet" end
    local imperial = vh.has("units") and vh.units() == "imperial"
    return s.name .. ", " .. s.quality.name .. ", " .. (imperial and string.format("%.1f mi", d / 1609) or string.format("%.1f km", d / 1000))
  end)
  page:action("Lead me to the nearest workshop", function()
    local s, _, p = life.nearest()
    if not s then return vh.notify("Car care: no workshop known. Switch the Map markers part on and sit at a wheel") end
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = s.z or p.z, from = ID})
  end)
  page:help("There are 41. Stop at one and choose what is done: oil, brakes, battery, tyres, rain tyres or everything. A cheap one leaves a little wear, a first-class one costs a third more.")
  page:status("The mechanic", function() return life.text() end)
  page:section("Do something about it")
  page:action("Fill up, or use a can", fillUp)
  page:help("At a fuel station: a full tank for up to $" .. FULL .. ". Anywhere else: a can, half a tank for $" .. CAN .. ". Stop the car first.")
  page:action("Lead me to the nearest fuel station", function()
    local s, _, p = nearest()
    if not s then return vh.notify("Car care: no fuel station known. Switch the Map markers part on and sit at a wheel") end
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = p.z, from = ID})
  end)
  page:action("Wash the car ($" .. WASH .. ")", wash)
  page:action("Roadside service ($" .. SERVICE .. ")", service)
  page:help("Comes to you anywhere: a full tank, a serviced engine and new tyres. Dents stay: those are for a workshop.")
  page:section("What counts")
  page:toggle("Fuel", cfg.fuel, function(v) set("fuel", v) end)
  page:slider("A full tank lasts", 15, 120, 5, cfg.tank, function(v) cfg.tank = v; save() end, "min")
  page:help("Minutes of fast driving. Slow driving and standing with the engine on use less.")
  page:toggle("Fuel gauge in the Mod meters widget", cfg.bar, function(v) set("bar", v) end)
  page:toggle("Fill the game's own tank the same", cfg.gametank, function(v) set("gametank", v) end)
  page:help("The game has a tank of its own for every car, and the speedometer's fuel gauge shows it. With this on it follows this part's fuel. The menu's rows 'Infinite fuel' and 'Keep the tank full' fill it again: use them or this part.")
  page:toggle("Dirt", cfg.dirt, function(v) set("dirt", v) end)
  page:help("Distance makes the car dirty, rain three times and driving off the road four times as fast.")
  page:toggle("Wear", cfg.wear, function(v) set("wear", v) end)
  page:slider("An engine lasts", 50, 500, 25, cfg.life, function(v) cfg.life = v; save() end, "km")
  page:help("Driving flat out wears twice as fast, a crash costs three per cent. From 75 % the engine misfires and the car is a tenth slower, from 90 % a quarter slower with a damaged engine.")
  page:toggle("Tyres wear too", cfg.tyres, function(v) set("tyres", v) end)
  page:slider("A set of tyres lasts", 40, 400, 20, cfg.tyrelife, function(v) cfg.tyrelife = v; save() end, "km")
  page:help("Hard braking wears them faster. From 80 % the car slides on a wet road, from 95 % always.")
  page:toggle("Brakes, oil and battery wear too", cfg.parts, function(v) set("parts", v) end)
  page:help("Old oil wears the engine faster, a flat battery takes a moment to start. Worn brakes brake as before, the game does not let a mod change that: they count for what the car is worth.")
  page:toggle("Say what happens", cfg.tell, function(v) set("tell", v) end)
  page:section("Keys")
  page:key("fill", "Fill up, or use a can", nil, fillUp)
  page:key("service", "Roadside service", nil, service)
  page:section("Indicators")
  page:toggle("Indicators", cfg.indicators, function(v) set("indicators", v) end)
  page:help("Give the two keys below a key of your choice. An indicator goes off by itself after the turn, or after 30 seconds. The game shows one side at a time, so there are no hazard lights.")
  page:key("left", "Indicator left", nil, function() if cfg.indicators then indicate("left") end end)
  page:key("right", "Indicator right", nil, function() if cfg.indicators then indicate("right") end end)
  page:section("In testing")
  page:toggle("The roadside service comes in person", cfg.person, function(v) set("person", v) end)
  page:help("Needs the City services part. A mechanic drives up in a van and looks into the engine bay; you pay when it is done. When nobody is free it is done at once.")
  page:toggle("Tell cars of one model apart by the kind of plate", cfg.plate, function(v) set("plate", v) leave() end)
  page:help("A car is known by its model: two of the same share their fuel and wear. With this on, a different kind of number plate is a different car.")
  page:toggle("Leave the engine running when you get out", cfg.engine, function(v) set("engine", v) end)
end
build()
-- In the phone's Contacts (Phone apps).
vh.on("contacts_ask", function()
  local still_ = still()
  vh.emit("contacts", {from = ID, list = {{id = "service", name = "Roadside service", sub = "Fuel, engine and tyres, wherever you stand", acts = {
    {act = "service", text = "Send somebody", right = "$" .. SERVICE, confirm = "Call the roadside service for $" .. SERVICE .. "?", why = not cur and "Sit at the wheel first" or not still_ and "Stop the car first" or nil},
    {act = "station", text = "Where is the next fuel station?", why = not nearest() and "Sit at the wheel first" or nil},
    {act = "shop", text = "Where is the next workshop?", why = not life.nearest() and "Sit at the wheel first" or nil}}}}})
end)
vh.on("contact_call", function(_, v)
  if type(v) ~= "table" or v.from ~= ID then return end
  if v.act == "service" then service() elseif v.act == "station" or v.act == "shop" then
    local s, d, p = (v.act == "shop" and life.nearest or nearest)()
    if not s then return end
    vh.emit("guide_to", {name = s.name, x = s.x, y = s.y, z = p.z, from = ID})
    vh.notify(string.format("Car care: %s, %.1f km", s.name, d / 1000))
  end
end)
